import AVFoundation
@main struct AudioTests {
    static func main() async throws {
        let files = CommandLine.arguments.dropFirst().map { URL(fileURLWithPath:$0) }
        guard files.count == 4 else { fatalError("Pass a disposable silent 6s MP4 and two 1s M4A files and a one-frame MP4") }
        let single = try await MovieFile.hasMultipleFrames(files[3])
        let multiple = try await MovieFile.hasMultipleFrames(files[0])
        precondition(!single && multiple)
        print("Still frame and moving video checks passed")
        let clips = [AudioClip(url:files[1],offset:1,length:1,mic:false),
                     AudioClip(url:files[2],offset:1,length:1,mic:true),
                     AudioClip(url:files[2],offset:4,length:1,mic:true)]
        try await MovieFile.attach(clips,to:files[0])
        let output = AVURLAsset(url:files[0])
        let streams = try await output.loadTracks(withMediaType:.audio)
        let length = try await output.load(.duration)
        precondition(streams.count == 1 && abs(length.seconds-6) < 0.1)
        print("Audio timeline and video duration passed")
    }
}
