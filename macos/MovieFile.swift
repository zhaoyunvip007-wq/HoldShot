import Foundation
import ScreenCaptureKit
import AVFoundation

enum MovieFile {
    static var folder: URL {
        FileManager.default.urls(for:.moviesDirectory,in:.userDomainMask)[0].appendingPathComponent("HoldShot",isDirectory:true)
    }
    static func newURL() throws -> URL {
        try FileManager.default.createDirectory(at:folder,withIntermediateDirectories:true)
        let formatter = DateFormatter()
        formatter.locale = Locale(identifier:"en_US_POSIX")
        formatter.dateFormat = "yyyy-MM-dd HH.mm.ss"
        let base = formatter.string(from:Date())
        var n = 1
        while true {
            let url = folder.appendingPathComponent("HoldShot " + base + (n > 1 ? " (\(n))" : "") + ".mp4")
            if !FileManager.default.fileExists(atPath:url.path) { return url }
            n += 1
        }
    }
    static func configuration(_ region:CGRect,scale:CGFloat,audio:Bool) -> SCStreamConfiguration {
        let c = SCStreamConfiguration()
        let factor = min(scale,4096 / max(region.width,region.height))
        c.sourceRect = region
        c.width = max(2,Int(region.width * factor / 2)*2)
        c.height = max(2,Int(region.height * factor / 2)*2)
        c.minimumFrameInterval = CMTime(value:1,timescale:30)
        c.queueDepth = 5
        c.showsCursor = true
        c.capturesAudio = audio
        c.captureMicrophone = audio
        if audio {
            c.sampleRate = 48000
            c.channelCount = 2
            c.excludesCurrentProcessAudio = true
        }
        return c
    }
    static func output(_ url:URL) -> SCRecordingOutputConfiguration {
        let c = SCRecordingOutputConfiguration()
        c.outputURL = url
        c.videoCodecType = .h264
        c.outputFileType = .mp4
        return c
    }

    enum FileProblem: Error { case video, audio, export }
    // Read only the first two compressed samples. A frozen source can produce
    // a valid MP4 container with a single still frame and a nonzero duration.
    static func hasMultipleFrames(_ url:URL) async throws -> Bool {
        let asset = AVURLAsset(url:url)
        guard let track = try await asset.loadTracks(withMediaType:.video).first else { throw FileProblem.video }
        let reader = try AVAssetReader(asset:asset)
        let output = AVAssetReaderTrackOutput(track:track,outputSettings:nil)
        guard reader.canAdd(output) else { throw FileProblem.video }
        reader.add(output)
        guard reader.startReading() else { throw FileProblem.video }
        defer { reader.cancelReading() }
        var count = 0
        while count < 2, let sample = output.copyNextSampleBuffer() {
            count += CMSampleBufferGetNumSamples(sample)
        }
        guard count > 0, reader.status != .failed else { throw FileProblem.video }
        return count >= 2
    }
    // A system version can return multiple sound tracks. Mix them for players
    // which select only the first audio track. Keep the original on failure.
    static func finish(_ url:URL,audio:Bool) async throws {
        let asset = AVURLAsset(url:url)
        let video = try await asset.loadTracks(withMediaType:.video)
        let tracks = try await asset.loadTracks(withMediaType:.audio)
        guard !video.isEmpty, try await asset.load(.duration).seconds > 0 else { throw FileProblem.video }
        if audio && tracks.isEmpty { throw FileProblem.audio }
        if (audio && tracks.count == 1) || (!audio && tracks.isEmpty) { return }
        let comp = AVMutableComposition()
        for t in video + (audio ? tracks : []) {
            let range = try await t.load(.timeRange)
            guard let dst = comp.addMutableTrack(withMediaType:t.mediaType,preferredTrackID:kCMPersistentTrackID_Invalid) else { throw FileProblem.export }
            try dst.insertTimeRange(range,of:t,at:range.start)
        }
        let preset = audio ? AVAssetExportPresetHighestQuality : AVAssetExportPresetPassthrough
        guard let export = AVAssetExportSession(asset:comp,presetName:preset) else { throw FileProblem.export }
        if audio {
            let mix = AVMutableAudioMix()
            mix.inputParameters = try await comp.loadTracks(withMediaType:.audio).map { track in
                let p = AVMutableAudioMixInputParameters(track:track)
                p.setVolume(0.7,at:.zero)
                return p
            }
            export.audioMix = mix
        }
        let tmp = url.deletingLastPathComponent().appendingPathComponent(".mix-" + UUID().uuidString + ".mp4")
        defer { try? FileManager.default.removeItem(at:tmp) }
        try await export.export(to:tmp,as:.mp4)
        let check = AVURLAsset(url:tmp)
        guard try await check.loadTracks(withMediaType:.audio).count == (audio ? 1 : 0),
              try await check.loadTracks(withMediaType:.video).count == 1,
              try await check.load(.duration).seconds > 0 else { throw FileProblem.export }
        _ = try FileManager.default.replaceItemAt(url,withItemAt:tmp)
    }
}

extension MovieFile {
    // Mix only enabled intervals, padding muted sections with silence. The final
    // export copies the original H.264 video without another encoding pass.
    static func attach(_ clips:[AudioClip],to url:URL) async throws {
        guard !clips.isEmpty else { throw FileProblem.audio }
        let video = AVURLAsset(url:url)
        guard let picture = try await video.loadTracks(withMediaType:.video).first else { throw FileProblem.video }
        let duration = try await video.load(.duration)
        let mix = AVMutableComposition()
        var params:[AVAudioMixInputParameters] = []
        for mic in [false,true] {
            guard let track = mix.addMutableTrack(withMediaType:.audio,preferredTrackID:kCMPersistentTrackID_Invalid) else { throw FileProblem.audio }
            var tail = 0.0
            for clip in clips.filter({ $0.mic == mic }).sorted(by: { $0.offset < $1.offset }) {
                let asset = AVURLAsset(url:clip.url)
                guard let source = try await asset.loadTracks(withMediaType:.audio).first else { throw FileProblem.audio }
                let range = try await source.load(.timeRange)
                let offset = max(0,tail,clip.offset)
                let skip = offset - clip.offset
                let length = min(range.duration.seconds-skip,clip.length-skip,duration.seconds-offset)
                guard length > 0 else { continue }
                let part = CMTimeRange(start:range.start + CMTime(seconds:skip,preferredTimescale:48000),
                                       duration:CMTime(seconds:length,preferredTimescale:48000))
                try track.insertTimeRange(part,of:source,at:CMTime(seconds:offset,preferredTimescale:48000))
                tail = offset + length
            }
            if tail == 0 { mix.removeTrack(track); continue }
            let p = AVMutableAudioMixInputParameters(track:track)
            p.setVolume(0.7,at:.zero)
            params.append(p)
        }
        guard !params.isEmpty,let audio = AVAssetExportSession(asset:mix,presetName:AVAssetExportPresetAppleM4A) else { throw FileProblem.audio }
        let settings = AVMutableAudioMix()
        settings.inputParameters = params
        audio.audioMix = settings
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString+".m4a")
        let out = url.deletingLastPathComponent().appendingPathComponent(".join-"+UUID().uuidString+".mp4")
        defer { try? FileManager.default.removeItem(at:tmp); try? FileManager.default.removeItem(at:out) }
        try await audio.export(to:tmp,as:.m4a)
        let sound = AVURLAsset(url:tmp)
        let result = AVMutableComposition()
        guard let mixed = try await sound.loadTracks(withMediaType:.audio).first,
              let v = result.addMutableTrack(withMediaType:.video,preferredTrackID:kCMPersistentTrackID_Invalid),
              let a = result.addMutableTrack(withMediaType:.audio,preferredTrackID:kCMPersistentTrackID_Invalid) else { throw FileProblem.audio }
        let videoRange = try await picture.load(.timeRange)
        try v.insertTimeRange(videoRange,of:picture,at:videoRange.start)
        let audioRange = try await mixed.load(.timeRange)
        try a.insertTimeRange(audioRange,of:mixed,at:audioRange.start)
        guard let mux = AVAssetExportSession(asset:result,presetName:AVAssetExportPresetPassthrough) else { throw FileProblem.export }
        mux.timeRange = CMTimeRange(start:.zero,duration:duration)
        try await mux.export(to:out,as:.mp4)
        let check = AVURLAsset(url:out)
        guard try await check.loadTracks(withMediaType:.video).count == 1,
              try await check.loadTracks(withMediaType:.audio).count == 1,
              try await check.load(.duration).seconds >= duration.seconds - 0.1 else { throw FileProblem.export }
        _ = try FileManager.default.replaceItemAt(url,withItemAt:out)
    }
}
