// The home-menu banner for the .cia build (256 x 128, read by bannertool): the title logo over the day field, as on the
// title screen. Written only when ART3DS_BANNER names an output path; the sprite sheets are not affected.
import CoreGraphics
import Foundation
import HoldfastArt

/// `scenery` is sceneryPreview's output (day half at x 0..<800, 800 x 480 at 2x); `logo` is the 600 x 180 title logo.
func bannerImage(scenery: Img, logo: Img) -> Img {
    let w = 256, h = 128
    let ctx = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.interpolationQuality = .high
    // The day field: a 2:1 window over the board and wall (x 80..<720, y 0..<320 of the 2x preview), scaled to 256 x 128.
    let crop = cgImage(scenery).cropping(to: CGRect(x: 80, y: 0, width: 640, height: 320))!
    ctx.draw(crop, in: CGRect(x: 0, y: 0, width: w, height: h))
    // The logo across the upper half, with a little room at the sides (CG's origin is bottom-left).
    let lw = 232.0, lh = lw * Double(logo.h) / Double(logo.w)
    ctx.draw(cgImage(logo), in: CGRect(x: (Double(w) - lw) / 2, y: Double(h) - lh - 10, width: lw, height: lh))
    var out = Img(w: w, h: h)
    let data = ctx.data!.assumingMemoryBound(to: UInt8.self)
    for i in 0..<(w * h) { out.px[i] = Px(r: data[i * 4], g: data[i * 4 + 1], b: data[i * 4 + 2], a: 255) }
    return out
}
