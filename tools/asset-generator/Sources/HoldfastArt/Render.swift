// Shared by the GBA and 3DS exporters: renders a vector drawing (100-unit design space) into a pixel image.
import CoreGraphics
import Foundation
import HoldfastCore

public struct Px {
    public var r, g, b, a: UInt8
    public init(r: UInt8, g: UInt8, b: UInt8, a: UInt8) { self.r = r; self.g = g; self.b = b; self.a = a }
}
public struct Img {
    public let w, h: Int
    public var px: [Px]
    public init(w: Int, h: Int) { self.w = w; self.h = h; px = Array(repeating: Px(r: 0, g: 0, b: 0, a: 0), count: w * h) }
    public subscript(x: Int, y: Int) -> Px {
        get { px[y * w + x] }
        set { px[y * w + x] = newValue }
    }
}

public let ink = Px(r: 42, g: 33, b: 64, a: 255)

/// Supersample 4×, box-filter down. Default (GBA): threshold alpha, then add a crisp 1-px ink outline so it reads at tiny sizes.
/// `smooth` (3DS): keep the averaged alpha (soft anti-aliased edges) and add no outline.
private func downsample(_ ctx: CGContext, _ w: Int, _ h: Int, _ ss: Int, opaque: Bool, outline: Bool, smooth: Bool) -> Img {
    let bw = w * ss
    let data = ctx.data!.assumingMemoryBound(to: UInt8.self)
    var out = Img(w: w, h: h)
    for y in 0..<h {
        for x in 0..<w {
            var r = 0, g = 0, b = 0, a = 0
            for dy in 0..<ss { for dx in 0..<ss {
                let i = ((y * ss + dy) * bw + (x * ss + dx)) * 4
                r += Int(data[i]); g += Int(data[i + 1]); b += Int(data[i + 2]); a += Int(data[i + 3])
            } }
            let n = ss * ss
            if smooth {
                if a == 0 { continue }
                // Premultiplied sums: divide by the alpha sum to get the colour, average the alpha for coverage.
                out[x, y] = Px(r: UInt8(min(255, r * 255 / a)), g: UInt8(min(255, g * 255 / a)), b: UInt8(min(255, b * 255 / a)),
                               a: opaque ? 255 : UInt8(min(255, a / n)))
            } else if opaque || a / n >= 110 {
                let aa = max(1, a)
                out[x, y] = Px(r: UInt8(min(255, r * 255 / aa)), g: UInt8(min(255, g * 255 / aa)), b: UInt8(min(255, b * 255 / aa)), a: 255)
            }
        }
    }
    if outline && !smooth {
        let src = out
        for y in 0..<h { for x in 0..<w where src[x, y].a == 0 {
            let near = [(1, 0), (-1, 0), (0, 1), (0, -1)].contains { (dx, dy) in
                let nx = x + dx, ny = y + dy
                return nx >= 0 && ny >= 0 && nx < w && ny < h && src[nx, ny].a > 0
            }
            if near { out[x, y] = ink }
        } }
    }
    return out
}

private func makeContext(_ bw: Int, _ bh: Int) -> CGContext {
    CGContext(data: nil, width: bw, height: bh, bitsPerComponent: 8, bytesPerRow: bw * 4,
              space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
}

/// Render a drawing (100×100 design space) at `size` px.
public func render(size: Int, inset: CGFloat = 0.9, outline: Bool = true, opaque: Bool = false, smooth: Bool = false, _ draw: (Pen) -> Void) -> Img {
    let ss = 4, big = size * ss
    let ctx = makeContext(big, big)
    let s = CGFloat(big) / 100
    ctx.translateBy(x: 0, y: CGFloat(big))
    ctx.scaleBy(x: s, y: -s)
    if inset < 1 {
        ctx.translateBy(x: 50 * (1 - inset), y: 50 * (1 - inset))
        ctx.scaleBy(x: inset, y: inset)
    }
    var pen = Pen(ctx: ctx)
    pen.line = 6
    draw(pen)
    return downsample(ctx, size, size, ss, opaque: opaque, outline: outline, smooth: smooth)
}

/// Like render, for any size: the design space is 100 units wide and 100·h/w tall.
public func renderWH(_ w: Int, _ h: Int, outline: Bool = true, opaque: Bool = false, smooth: Bool = false, _ draw: (Pen) -> Void) -> Img {
    let ss = 4, bw = w * ss, bh = h * ss
    let ctx = makeContext(bw, bh)
    let s = CGFloat(bw) / 100
    ctx.translateBy(x: 0, y: CGFloat(bh))
    ctx.scaleBy(x: s, y: -s)
    var pen = Pen(ctx: ctx)
    pen.line = 6
    draw(pen)
    return downsample(ctx, w, h, ss, opaque: opaque, outline: outline, smooth: smooth)
}
