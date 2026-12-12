// Art for the 3DS version, drawn in code. The field sheet (3ds/gfx/field + field.t3s) holds the scenery (Scenery.swift) and
// the shots and cursor; the pieces and mice are puppets (parts atlas, below). The ui sheet holds the dashboard icons and the guide.
// Usage: Art3DS <3ds/gfx dir>
// Writes <dir>/field/*.png, <dir>/ui/*.png and the tex3ds lists field.t3s / ui.t3s. File names become the sprite index names
// (field_rug_0 -> field_field_rug_0_idx in field.h).
import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers
import HoldfastCore
import HoldfastArt

let outDir = URL(fileURLWithPath: CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "3ds/gfx")
let fm = FileManager.default

func cgImage(_ img: Img) -> CGImage {
    var bytes = [UInt8](); bytes.reserveCapacity(img.w * img.h * 4)
    for p in img.px {   // premultiplied, as this bitmap info expects
        let a = Int(p.a)
        bytes += [UInt8((Int(p.r) * a + 127) / 255), UInt8((Int(p.g) * a + 127) / 255), UInt8((Int(p.b) * a + 127) / 255), p.a]
    }
    let provider = CGDataProvider(data: Data(bytes) as CFData)!
    return CGImage(width: img.w, height: img.h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: img.w * 4,
                   space: CGColorSpace(name: CGColorSpace.sRGB)!,
                   bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue),
                   provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
}

func writePNG(_ img: Img, to url: URL) {
    let dest = CGImageDestinationCreateWithURL(url as CFURL, UTType.png.identifier as CFString, 1, nil)!
    CGImageDestinationAddImage(dest, cgImage(img), nil)
    guard CGImageDestinationFinalize(dest) else { fatalError("could not write \(url.path)") }
}

/// Writes one sheet's PNGs (sorted by name, so the output is reproducible) and its tex3ds list.
func writeSheet(_ name: String, _ images: [(String, Img)], options: String = "") {
    let dir = outDir.appendingPathComponent(name)
    try? fm.removeItem(at: dir)
    try! fm.createDirectory(at: dir, withIntermediateDirectories: true)
    let sorted = images.sorted { $0.0 < $1.0 }
    precondition(Set(sorted.map { $0.0 }).count == sorted.count, "duplicate image name in \(name)")
    for (n, img) in sorted { writePNG(img, to: dir.appendingPathComponent("\(n).png")) }
    let list = "--atlas -f rgba8888 -z auto\(options)\n" + sorted.map { "\(name)/\($0.0).png\n" }.joined()
    try! list.write(to: outDir.appendingPathComponent("\(name).t3s"), atomically: true, encoding: .utf8)
    print("\(name): \(sorted.count) images")
}

// Sizes at 2× the GBA's (a board cell is 64×64 here; the GBA's was 24×24).
let shotSize = 24, icon = 32

var field: [(String, Img)] = []
func add(_ n: String, _ i: Img) { field.append((n, i)) }

for k in Kind.allCases {
    add("field_shot_\(k.rawValue)", render(size: shotSize, inset: 0.85, outline: false, smooth: true) { CatArt.shot(k, $0) })
}
for (i, w) in WallKind.allCases.enumerated() { add("field_wall_\(i)", wallImage(w)) }
for i in 0..<2 {
    add("field_rug_\(i)", rugImage(alt: i == 1))
    add("field_sea_\(i)", seaImage(frame: i))
}
add("field_shore", shoreImage())
add("field_side_0", sideLeftImage())
add("field_side_1", sideRightImage())
// New placeholder: the GBA cursor is drawn pixel by pixel, so this is a vector version (white corner brackets with an ink edge).
add("field_cursor", render(size: 64, inset: 1, outline: false, smooth: true) { p in
    let m = CGMutablePath()
    for (cx, cy, dx, dy) in [(8.0, 8.0, 1.0, 1.0), (92.0, 8.0, -1.0, 1.0), (8.0, 92.0, 1.0, -1.0), (92.0, 92.0, -1.0, -1.0)] {
        m.move(to: CGPoint(x: cx + dx * 26, y: cy)); m.addLine(to: CGPoint(x: cx, y: cy)); m.addLine(to: CGPoint(x: cx, y: cy + dy * 26))
    }
    p.stroke(m, .ink, width: 13)
    p.stroke(m, .white, width: 7)
})
writeSheet("field", field)

// ui_guide is Captain Whiskers, drawn in the characters' style (Scenery.swift).
let logo = logoImage()   // Guide.swift: the title logo, 600 x 180 px (300 x 90 at 1x)
writeSheet("ui", [
    ("ui_heart", render(size: icon, inset: 0.9, outline: false, smooth: true, heartIcon)),
    ("ui_moves", render(size: icon, inset: 0.9, outline: false, smooth: true, swapIcon)),
    ("ui_sun", render(size: icon, inset: 0.95, outline: false, smooth: true, sunIcon)),
    ("ui_moon", render(size: icon, inset: 0.95, outline: false, smooth: true, moonIcon)),
    ("ui_guide", guideImage()),
    ("ui_logo", logo),
])

// Milestone 3 effects (Effects.swift): particles, flipbook frames and event layers; fx_fx_<name>_idx in fx.h.
let fxImages = fxSheet()
writeSheet("fx", fxImages)

// Milestone 2 puppets: characters in parts (Rig.swift; Cats.swift, Mice.swift, Tiles.swift). The parts atlas, and the
// rig tables in 3ds/source/rigdata.c and rigdata.h. ART3DS_PREVIEW=<file.png> also writes a sheet of the whole characters.
let rigs = catKinds.flatMap { k in (1...4).map { catRig(k, $0) } } + chestRigs + rawTileRigs + icebergRigs + [mouseRig(), shrewRig(), ratRig(), ratKingRig(), guideRig()]
let rendered = rigs.map { ($0, renderRig($0)) }
let partImages = rendered.flatMap { rig, parts in parts.map { (atlasName(rig, $0.spec), $0.image) } }
// A transparent border between the atlas's images: a turned part's edge, linearly filtered, otherwise picks up a
// neighbour's pixels (thin lines beside the puppets). tex3ds 2.3 takes only the long form of the option.
writeSheet("parts", partImages, options: " --border=transparent")
let rigFiles = rigC(rendered, atlasOrder: partImages.map { $0.0 }.sorted())   // writeSheet lists them sorted by name
let srcDir = outDir.deletingLastPathComponent().appendingPathComponent("source")
try! rigFiles.c.write(to: srcDir.appendingPathComponent("rigdata.c"), atomically: true, encoding: .utf8)
try! rigFiles.h.write(to: srcDir.appendingPathComponent("rigdata.h"), atomically: true, encoding: .utf8)
print("rigs: \(rigs.count) (\(rendered.reduce(0) { $0 + $1.1.count }) parts)")
if let preview = ProcessInfo.processInfo.environment["ART3DS_PREVIEW"] {
    writePNG(previewSheet(rigs, perRow: 4), to: URL(fileURLWithPath: preview))
}
if let path = ProcessInfo.processInfo.environment["ART3DS_FX_PREVIEW"] {
    writePNG(fxPreview(fxImages), to: URL(fileURLWithPath: path))
}
if let path = ProcessInfo.processInfo.environment["ART3DS_SCENERY_PREVIEW"] {   // a mock top screen: day and night
    writePNG(sceneryPreview(Dictionary(uniqueKeysWithValues: field)), to: URL(fileURLWithPath: path))
}
if let path = ProcessInfo.processInfo.environment["ART3DS_GUIDE_PREVIEW"] {   // the guide (idle, blinking, talking) and the logo
    writePNG(guideLogoPreview(guideRig(), logo: logo), to: URL(fileURLWithPath: path))
}
if let path = ProcessInfo.processInfo.environment["ART3DS_BANNER"] {   // the .cia home-menu banner (Banner.swift), 256 x 128
    writePNG(bannerImage(scenery: sceneryPreview(Dictionary(uniqueKeysWithValues: field)), logo: logo), to: URL(fileURLWithPath: path))
}
