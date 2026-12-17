// Verify local playback and switching using the native Apple media stack.
// Does not open a player window or play sound.
import Foundation
import AVFoundation
import CoreMedia

let args = CommandLine.arguments
precondition(args.count > 1)
let url = URL(fileURLWithPath: args[1])
let asset = AVURLAsset(url: url, options: [AVURLAssetPreferPreciseDurationAndTimingKey: true])
let t = asset.duration.seconds
print("Playable", asset.isPlayable, "seconds", t)
for track in asset.tracks {
    print(track.trackID, track.mediaType.rawValue, track.isEnabled, track.languageCode ?? "-", track.naturalSize, track.nominalFrameRate, track.timeRange.duration.seconds)
}
let item = AVPlayerItem(asset: asset)
for characteristic in [AVMediaCharacteristic.audible, .legible] {
    guard let group = asset.mediaSelectionGroup(forMediaCharacteristic: characteristic) else{
        print("No group",characteristic.rawValue)
        continue
    }
    print(characteristic.rawValue, group.allowsEmptySelection, "options", group.options.count,
          "default",group.defaultOption?.displayName ?? "none")
    for option in group.options {
        item.select(option,in:group)
        let selected=item.currentMediaSelection.selectedMediaOption(in:group)
        let nativeNames = option.commonMetadata.compactMap { $0.stringValue }
        print("Selected", option.displayName, selected == option, option.isPlayable, nativeNames)
        if args.contains("--labels"){
            print("Locale", option.locale?.identifier ?? "none")
            for fmt in option.availableMetadataFormats {
                print(fmt,option.metadata(forFormat:fmt).map { [$0.identifier?.rawValue ?? "-", $0.stringValue ?? "-"] })
            }
        }
    }
    if group.allowsEmptySelection{
        item.select(nil,in:group)
        print("Disabled", item.currentMediaSelection.selectedMediaOption(in:group) == nil)
    }
}
if args.contains("--labels"){exit(0)}
let gen=AVAssetImageGenerator(asset:asset)
gen.maximumSize=CGSize(width:384,height:216)
gen.requestedTimeToleranceBefore=CMTime.zero
gen.requestedTimeToleranceAfter=CMTime.zero
for seconds in [0.02,0.49*t,t-0.022]{
    var actual=CMTime.zero
    do{
        let image=try gen.copyCGImage(at:CMTime(seconds:seconds,preferredTimescale:24000),actualTime:&actual)
        print("Seek", seconds, actual.seconds, image.width,image.height)
    }catch{print(error.localizedDescription)}
}
