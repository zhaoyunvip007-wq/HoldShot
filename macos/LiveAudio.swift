import AVFoundation
import ScreenCaptureKit

// Keep the video stream immutable. ScreenCaptureKit finalizes its recording
// output if its configuration changes. Only the audio stream comes and goes.
struct AudioClip {
    let url: URL
    let offset: Double
    let length: Double
    let mic: Bool
}

private final class AudioTrack {
    private let file = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".m4a")
    private var writer: AVAssetWriter?
    private var input: AVAssetWriterInput?
    private var first = 0.0
    private var failed = false

    // Called on the serial sample queue, never on the main thread.
    func write(_ sample: CMSampleBuffer, since origin: Double, enabledAt: Double) {
        guard !failed, sample.isValid, sample.dataReadiness == .ready, sample.numSamples > 0 else { return }
        let pts = sample.presentationTimeStamp
        let now = CMClockGetTime(CMClockGetHostTimeClock()).seconds
        let hostTime = abs(pts.seconds - now) < 2 ? pts.seconds : now
        guard hostTime >= enabledAt else { return }
        if writer == nil {
            do {
                let out = try AVAssetWriter(outputURL:file,fileType:.m4a)
                let channels = sample.formatDescription?.audioStreamBasicDescription?.mChannelsPerFrame ?? 1
                let settings:[String:Any] = [AVFormatIDKey:kAudioFormatMPEG4AAC,AVSampleRateKey:48000,
                                             AVNumberOfChannelsKey:min(2,Int(channels)),AVEncoderBitRateKey:128000]
                let track = AVAssetWriterInput(mediaType:.audio,outputSettings:settings,sourceFormatHint:sample.formatDescription)
                track.expectsMediaDataInRealTime = true
                guard out.canAdd(track) else { failed = true; return }
                out.add(track)
                guard out.startWriting() else { failed = true; return }
                out.startSession(atSourceTime:pts)
                writer = out
                input = track
                first = hostTime-origin
            } catch { failed = true }
        }
        if let input, input.isReadyForMoreMediaData, !input.append(sample) { failed = true }
    }
    func finish(end:Double,mic:Bool) async -> AudioClip? {
        if let writer, writer.status == .writing {
            input?.markAsFinished()
            await writer.finishWriting()
            if writer.status == .completed, end > first {
                return AudioClip(url:file,offset:first,length:end-first,mic:mic)
            }
        }
        try? FileManager.default.removeItem(at:file)
        return nil
    }
}

final class LiveAudio: NSObject, SCStreamOutput, SCStreamDelegate, @unchecked Sendable {
    private let queue = DispatchQueue(label:"HoldShot.audio")
    private let system = AudioTrack(), mic = AudioTrack()
    private var capture: SCStream?
    private let origin:Double
    private let enabledAt:Double
    private var accepting = true
    var interrupted:(()->Void)?
    static var now: Double { CMClockGetTime(CMClockGetHostTimeClock()).seconds }
    init(origin:Double) {
        self.origin = origin
        enabledAt = Self.now
    }
    func start(_ filter:SCContentFilter) async throws {
        let config = SCStreamConfiguration()
        config.capturesAudio = true
        config.captureMicrophone = true
        config.sampleRate = 48000
        config.channelCount = 2
        config.excludesCurrentProcessAudio = true
        let stream = SCStream(filter:filter,configuration:config,delegate:self)
        try stream.addStreamOutput(self,type:.audio,sampleHandlerQueue:queue)
        try stream.addStreamOutput(self,type:.microphone,sampleHandlerQueue:queue)
        capture = stream
        try await stream.startCapture()
    }
    func stream(_ stream:SCStream, didOutputSampleBuffer sample:CMSampleBuffer, of type:SCStreamOutputType) {
        guard accepting else { return }
        switch type {
        case .audio: system.write(sample,since:origin,enabledAt:enabledAt)
        case .microphone: mic.write(sample,since:origin,enabledAt:enabledAt)
        default: break
        }
    }
    func stream(_ stream:SCStream,didStopWithError error:Error) {
        DispatchQueue.main.async { self.interrupted?() }
    }
    func finish(at time:Double) async -> [AudioClip] {
        queue.sync { accepting = false }
        if let capture { try? await capture.stopCapture() }
        capture = nil
        let a = await system.finish(end:time-origin,mic:false)
        let b = await mic.finish(end:time-origin,mic:true)
        return [a,b].compactMap { $0 }
    }
}
