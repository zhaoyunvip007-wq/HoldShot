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
