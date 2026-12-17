// Play the packaged HLS stream in real time via AVFoundation. Constrain the
// input to the local test server. This path also works without Safari UI.
import Foundation
import AVFoundation
import CoreVideo

struct StreamError: Error, CustomStringConvertible {
    let description: String
    init(_ message: String) {description = message}
}

@main struct PlaybackProbe {
    static func light(_ buffer: CVPixelBuffer) throws -> Double {
        let w = CVPixelBufferGetWidth(buffer), h = CVPixelBufferGetHeight(buffer)
        guard w == 1920 && h == 1080 else {throw StreamError("Wrong resolution \(w) × \(h)")}
        guard CVPixelBufferLockBaseAddress(buffer,.readOnly) == kCVReturnSuccess else {
            throw StreamError("Inaccessible video buffer")
        }
        defer {CVPixelBufferUnlockBaseAddress(buffer,.readOnly)}
        guard let base = CVPixelBufferGetBaseAddressOfPlane(buffer,0) else {
            throw StreamError("Missing luminance plane")
        }
        let plane = base.assumingMemoryBound(to: UInt8.self)
        let size = CVPixelBufferGetBytesPerRowOfPlane(buffer,0)
        var brightness = 0.0
        for j in 1...8 {for i in 1...8 {
            brightness += Double(plane[(j*h/9)*size + i*w/9])
        }}
        return brightness
    }
    static func sample(_ output: AVPlayerItemVideoOutput, at time: CMTime) throws -> (CMTime,Double)? {
        #if compiler(>=6.4)
        if #available(macOS 27, *) {
            let pair = output.pixelBufferAndDisplayTime(forItemTime: time)
            guard let buffer = pair.pixelBuffer else {return nil}
            let sum = try buffer.withUnsafeBuffer {try light($0)}
            return (pair.itemTimeForDisplay,sum)
        }else{
            var shown = CMTime.invalid
            guard let buffer = output.copyPixelBuffer(forItemTime:time, itemTimeForDisplay:&shown) else {return nil}
            return (shown,try light(buffer))
        }
        #else
        var shown = CMTime.invalid
        guard let buffer = output.copyPixelBuffer(forItemTime:time, itemTimeForDisplay:&shown) else {return nil}
        return (shown,try light(buffer))
        #endif
    }
    static func makeOutput() -> AVPlayerItemVideoOutput {
        let key = kCVPixelBufferPixelFormatTypeKey as String
        let format = kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange
        #if compiler(>=6.4)
        if #available(macOS 27, *) {
            return AVPlayerItemVideoOutput(pixelBufferAttributes: CVPixelBufferAttributes(rawAttributes:[key:format]))
        }else{
            return AVPlayerItemVideoOutput(pixelBufferAttributes:[key:format])
        }
        #else
        return AVPlayerItemVideoOutput(pixelBufferAttributes:[key:format])
        #endif
    }
    @MainActor static func main() async throws {
        let args = CommandLine.arguments
        guard args.count == 3, let url = URL(string: args[1]),
              ["127.0.0.1", "localhost"].contains(url.host ?? ""),
              url.scheme == "http", url.pathExtension == "m3u8",
              let duration = Double(args[2]), duration > 0, duration <= 120 else {
            throw StreamError("Expected local HLS playlist URL and duration in seconds")
        }
        let item = AVPlayerItem(url: url)
        if url.lastPathComponent.hasSuffix("ambient.m3u8") {
            guard let audio = try await item.asset.loadMediaSelectionGroup(for: .audible),
                  let selected = item.currentMediaSelection.selectedMediaOption(in: audio),
                  selected.isPlayable, selected.extendedLanguageTag == "zxx" else {
                throw StreamError("Native player did not select the exterior recording")
            }
            print("Exterior soundtrack selected")
        }
        let output = makeOutput()
        item.add(output)
        item.preferredForwardBufferDuration = 8
        let player = AVPlayer(playerItem: item)
        player.isMuted = true
        player.volume = 0
        let start = ProcessInfo.processInfo.systemUptime
        var last = -1.0, firstPicture: Double?, lastPicture = -1.0
        var count = 0, waiting = 0, brightness = 0.0
        var next = 0.0
        var nextReport = 10.0
        player.play()
        defer {player.pause()}
        while true {
            try await Task.sleep(for: .milliseconds(100))
            if let error = item.error ?? player.error {throw error}
            let elapsed = ProcessInfo.processInfo.systemUptime - start
            guard elapsed < duration + 35 else {throw StreamError("Stream stopped at \(last) seconds")}
            let time = item.currentTime(), seconds = time.seconds
            if !seconds.isFinite {continue}
            guard seconds >= last - 0.05 else {throw StreamError("Playback time reversed")}
            if seconds >= next && output.hasNewPixelBuffer(forItemTime: time) {
                if let (shown,sum) = try sample(output,at:time) {
                    guard shown.seconds > lastPicture && abs(shown.seconds - seconds) < 0.4 else {
                        throw StreamError("Unexpected decoded time \(shown.seconds) at \(seconds)")
                    }
                    brightness += sum
                    if firstPicture == nil {firstPicture = seconds}
                    lastPicture = shown.seconds
                    count += 1
                    next = seconds + 0.35
                }
            }
            if seconds >= nextReport {
                print("Playback", Int(seconds), "s, sampled pictures", count)
                nextReport += 10
            }
            if last > 0.1 && seconds == last && seconds < duration - 0.2 {waiting += 1}
            last = seconds
            if seconds >= duration - 0.015 {break}
        }
        guard abs(item.duration.seconds - duration) < 0.055, count > Int(duration),
              (firstPicture ?? duration) < 1.5, lastPicture > duration - 1.5,
              brightness > 17 * Double(count * 64) else {
            throw StreamError("Invalid picture range from \(firstPicture ?? -1) to \(lastPicture) across \(count) samples")
        }
        let records: [AVPlayerItemAccessLogEvent]
        #if compiler(>=6.4)
        if #available(macOS 27, *) {
            records = await item.accessLog?.events ?? []
        }else{
            records = item.accessLog()?.events ?? []
        }
        #else
        records = item.accessLog()?.events ?? []
        #endif
        let dropped = records.reduce(0) {$0 + max(0, $1.numberOfDroppedVideoFrames)}
        let stalls = records.reduce(0) {$0 + max(0, $1.numberOfStalls)}
        let elapsed = ProcessInfo.processInfo.systemUptime - start
        print("PASS",url.lastPathComponent,"wall seconds",elapsed,"samples",count,
              "held ticks",waiting,"access records",records.count,"reported stalls",stalls,
              "reported drops",dropped,"average luma",brightness / Double(count * 64))
    }
}
