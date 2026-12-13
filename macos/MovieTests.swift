import AVFoundation
import ScreenCaptureKit
@main struct MovieTests {
    static func main() async throws {
        let rect = CGRect(x:30,y:70,width:641,height:379)
        for audio in [true,false] {
            let c = MovieFile.configuration(rect,scale:1,audio:audio)
            precondition(c.width == 640 && c.height == 378 && c.sourceRect == rect)
            precondition(c.captureMicrophone == audio && c.capturesAudio == audio)
            let large = MovieFile.configuration(CGRect(x:0,y:0,width:3000,height:2000),scale:2,audio:audio)
            precondition(large.width == 4096 && large.height % 2 == 0)
            let out = MovieFile.output(URL(fileURLWithPath:"/tmp/unused.mp4"))
            precondition(out.outputFileType == .mp4 && out.videoCodecType == .h264 && out.availableOutputFileTypes.contains(.mp4))
        }
        for path in CommandLine.arguments.dropFirst() {
            let url = URL(fileURLWithPath:path)
            let audio = !path.hasSuffix("silent.mp4")
            try await MovieFile.finish(url,audio:audio)
            let n = try await AVURLAsset(url:url).loadTracks(withMediaType:.audio).count
            precondition(n == (audio ? 1 : 0))
            print(path,n,"audio track(s)")
        }
        print("Recording configuration and file checks passed")
    }
}
