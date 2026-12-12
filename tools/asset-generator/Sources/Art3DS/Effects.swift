// Effect art for the 3DS: particles, flipbook frames and the layers for the event effects, in the puppets' style (soft
// shapes, a faint ink edge, 2x art drawn at 0.5). Whatever the game tints (spark, glow, confetti, rain, snow) is drawn white.
//   particles: spark dust coin snow confetti rain firefly leaf glow star heart (one per FXP_* kind)
//   flipbooks: poof_0..5 splash_0..5 merge_0..4 chest_0..5 dust_0..4 (counts match FLIP_TABLE in fx.c)
//   layers: ring (Tower pulse), muzzle (Gun flash), crack (Earthquake), moon, fog, lantern, banner
import CoreGraphics
import Foundation
import HoldfastCore
import HoldfastArt

private let fxInk = RGB.ink.alpha(0.55)
private typealias P2 = (CGFloat, CGFloat)

/// A soft radial blob: colour c at the centre fading to nothing at radius r.
private func radial(_ p: Pen, _ cx: CGFloat, _ cy: CGFloat, _ r: CGFloat, _ c: RGB, core: CGFloat = 0.0) {
    let g = CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB),
                       colors: [c.cgColor, c.alpha(c.a * 0.55).cgColor, c.alpha(0).cgColor] as CFArray, locations: [core, 0.5 + core / 2, 1])!
    p.ctx.drawRadialGradient(g, startCenter: CGPoint(x: cx, y: cy), startRadius: 0, endCenter: CGPoint(x: cx, y: cy), endRadius: r, options: [])
}

private func fxSolid(_ p: Pen, _ path: CGPath, _ c: RGB, edge: CGFloat = 4) {
    p.shade(path, c, outline: false, gloss: false)
    p.stroke(path, fxInk, width: edge)
}

private func heartPath(_ cx: CGFloat, _ cy: CGFloat, _ s: CGFloat) -> CGPath {
    let m = CGMutablePath()
    m.move(to: CGPoint(x: cx, y: cy + s * 0.9))
    m.addCurve(to: CGPoint(x: cx - s, y: cy - s * 0.2), control1: CGPoint(x: cx - s * 0.5, y: cy + s * 0.5), control2: CGPoint(x: cx - s, y: cy + s * 0.3))
    m.addCurve(to: CGPoint(x: cx, y: cy - s * 0.35), control1: CGPoint(x: cx - s, y: cy - s * 0.9), control2: CGPoint(x: cx - s * 0.2, y: cy - s * 0.95))
    m.addCurve(to: CGPoint(x: cx + s, y: cy - s * 0.2), control1: CGPoint(x: cx + s * 0.2, y: cy - s * 0.95), control2: CGPoint(x: cx + s, y: cy - s * 0.9))
    m.addCurve(to: CGPoint(x: cx, y: cy + s * 0.9), control1: CGPoint(x: cx + s, y: cy + s * 0.3), control2: CGPoint(x: cx + s * 0.5, y: cy + s * 0.5))
    m.closeSubpath()
    return m
}

/// A soft cloud: overlapping lobes around the centre, pale with a faint ink edge. `fade` thins it (0 solid .. 1 gone).
private func cloud(_ p: Pen, _ cx: CGFloat, _ cy: CGFloat, _ r: CGFloat, fade: CGFloat, lobes: Int = 7, seed: CGFloat = 0) {
    let a = 1 - fade
    var pts: [P2] = []
    for i in 0..<lobes {
        let t = CGFloat(i) / CGFloat(lobes) * 2 * .pi + seed
        let rr = r * (0.8 + 0.22 * sin(t * 3 + seed * 5))
        pts.append((cx + cos(t) * rr, cy + sin(t) * rr * 0.85))
    }
    let path = Pen.blob(pts)
    p.ctx.saveGState()
    p.ctx.setAlpha(a)
    p.shade(path, RGB(0xF4EEE6), outline: false, gloss: false)
    p.stroke(path, RGB.ink.alpha(0.5), width: 3.5)
    let hi = Pen.ellipse(cx - r * 0.25, cy - r * 0.3, r * 0.35, r * 0.2)
    p.fill(hi, RGB.white.alpha(0.7))
    p.ctx.restoreGState()
}

private func goldStar(_ p: Pen, _ cx: CGFloat, _ cy: CGFloat, _ outer: CGFloat, points: Int = 5) {
    let path = Pen.star(cx, cy, points: points, outer: outer, inner: outer * 0.45)
    fxSolid(p, path, RGB(0xFFD54A), edge: 3.5)
}

private func fxImg(_ size: Int, _ draw: (Pen) -> Void) -> Img {
    render(size: size, inset: 1, outline: false, smooth: true) { p in var q = p; q.line = 4; draw(q) }
}

// MARK: particles

func fxParticles() -> [(String, Img)] {
    var out: [(String, Img)] = []
    // white 4-point spark with a soft halo
    out.append(("fx_spark", fxImg(16) { p in
        radial(p, 50, 50, 50, RGB.white.alpha(0.5))
        p.fill(Pen.star(50, 50, points: 4, outer: 46, inner: 10), .white)
    }))
    out.append(("fx_dust", fxImg(16) { p in cloud(p, 50, 50, 36, fade: 0.25, lobes: 6, seed: 1) }))
    out.append(("fx_coin", fxImg(16) { p in
        fxSolid(p, Pen.ellipse(50, 50, 38, 38), RGB(0xF2B83A), edge: 7)
        p.stroke(Pen.ellipse(50, 50, 22, 22), RGB(0xB87A1A), width: 7)
        p.fill(Pen.ellipse(36, 36, 8, 5), RGB.white.alpha(0.8))
    }))
    out.append(("fx_snow", fxImg(8) { p in
        radial(p, 50, 50, 50, .white, core: 0.35)
    }))
    out.append(("fx_confetti", fxImg(8) { p in
        p.fill(Pen.rect(12, 26, 76, 48, r: 8), .white)
    }))
    out.append(("fx_rain", fxImg(16) { p in
        let m = CGMutablePath(); m.move(to: CGPoint(x: 50, y: 8)); m.addLine(to: CGPoint(x: 50, y: 92))
        p.stroke(m, .white, width: 14)
    }))
    out.append(("fx_firefly", fxImg(16) { p in
        radial(p, 50, 50, 50, RGB(0xF4F27A, 0.9), core: 0.15)
        p.fill(Pen.circle(50, 50, 13), RGB(0xFFFFE0))
    }))
    out.append(("fx_leaf", fxImg(16) { p in
        let leaf = Pen.leaf(14, 78, 86, 22, width: 22)
        fxSolid(p, leaf, RGB(0x7DBE5A), edge: 6)
        let v = CGMutablePath(); v.move(to: CGPoint(x: 22, y: 72)); v.addLine(to: CGPoint(x: 70, y: 32))
        p.stroke(v, RGB(0x4E8A3A), width: 5)
    }))
    out.append(("fx_glow", fxImg(32) { p in
        radial(p, 50, 50, 50, .white, core: 0.1)
    }))
    out.append(("fx_star", fxImg(16) { p in goldStar(p, 50, 52, 44) }))
    out.append(("fx_heart", fxImg(16) { p in fxSolid(p, heartPath(50, 48, 38), RGB(0xF0627E), edge: 7) }))
    return out
}

// MARK: flipbooks (64 px frames)

func fxFlips() -> [(String, Img)] {
    var out: [(String, Img)] = []
    // poof: a cloud that swells and thins, with small puffs
    for i in 0..<6 {
        let t = CGFloat(i) / 5
        out.append(("fx_poof_\(i)", fxImg(64) { p in
            let r = 18 + 26 * (1 - pow(1 - t, 2))
            cloud(p, 50, 52, r, fade: t * t * 0.9, lobes: 8, seed: 0.3)
            for k in 0..<4 {
                let a = CGFloat(k) * 1.57 + 0.5, d = r * 0.85
                cloud(p, 50 + cos(a) * d, 52 + sin(a) * d * 0.8, r * 0.34, fade: min(0.95, t * 1.1), lobes: 5, seed: CGFloat(k))
            }
        }))
    }
    // splash: a crown of droplets round a spreading ring
    let water = RGB(0x7CC4EE)
    for i in 0..<6 {
        let t = CGFloat(i) / 5
        out.append(("fx_splash_\(i)", fxImg(64) { p in
            p.ctx.saveGState(); p.ctx.setAlpha(1 - t * 0.8)
            let rx = 14 + 30 * t, ry = rx * 0.4
            p.stroke(Pen.ellipse(50, 66, rx, ry), fxInk, width: 9)
            p.stroke(Pen.ellipse(50, 66, rx, ry), water.lighter(0.4), width: 5)
            let n = 7
            for k in 0..<n {
                let a = CGFloat(k) / CGFloat(n - 1) * .pi + .pi   // fan across the top
                let h = (30 * sin(t * .pi) + 6) * (0.7 + 0.3 * cos(CGFloat(k) * 2.1))
                let x = 50 + cos(a) * rx * 0.9, y = 66 - h - sin(-a) * 0
                let base = (x, 66 + sin(a) * ry * 0.6)
                let drop = Pen.leaf(base.0, base.1, x + cos(a) * 3, y, width: 5 + 3 * (1 - t))
                fxSolid(p, drop, water, edge: 3.5)
            }
            p.ctx.restoreGState()
        }))
    }
    // merge: a white-gold star burst
    for i in 0..<5 {
        let t = CGFloat(i) / 4
        out.append(("fx_merge_\(i)", fxImg(64) { p in
            let grow = 0.5 + 0.45 * sin(min(1, t * 1.1) * .pi * 0.6)
            p.ctx.saveGState(); p.ctx.setAlpha(1 - pow(t, 2.5) * 0.85)
            radial(p, 50, 50, 50 * grow, RGB(0xFFF3B0, 0.85))
            p.fill(Pen.star(50, 50, points: 8, outer: 46 * grow, inner: 9), RGB(0xFFE27A))
            p.fill(Pen.star(50, 50, points: 8, outer: 34 * grow, inner: 8, rotation: -.pi / 2 + .pi / 8), .white)
            p.fill(Pen.circle(50, 50, 10 * grow), .white)
            for k in 0..<6 {   // small sparkle points flying out
                let a = CGFloat(k) * 1.047 + 0.2, d = 18 + 28 * t
                goldStar(p, 50 + cos(a) * d, 50 + sin(a) * d, 6 * (1 - t * 0.5), points: 4)
            }
            p.ctx.restoreGState()
        }))
    }
    // chest: a coin burst, coins rising and falling
    for i in 0..<6 {
        let t = CGFloat(i) / 5
        out.append(("fx_chest_\(i)", fxImg(64) { p in
            p.ctx.saveGState(); p.ctx.setAlpha(1 - pow(t, 3) * 0.7)
            radial(p, 50, 56, 40, RGB(0xFFE9A0, 0.6 * (1 - t)))
            for k in 0..<7 {
                let a = -.pi + CGFloat(k) / 6 * .pi
                let v = 30 + CGFloat(k % 3) * 8
                let x = 50 + cos(a) * v * t * 0.8
                let y = 56 + sin(a) * v * t * 0.9 + 40 * t * t * 0.7
                fxSolid(p, Pen.ellipse(x, y, 9, 9 * (0.55 + 0.45 * abs(cos(t * 6 + CGFloat(k))))), RGB(0xF2B83A), edge: 3.5)
            }
            p.ctx.restoreGState()
        }))
    }
    // dust: a low puff drifting out sideways
    for i in 0..<5 {
        let t = CGFloat(i) / 4
        out.append(("fx_dust_\(i)", fxImg(64) { p in
            let spread = 12 + 26 * t
            for (k, dx) in [-1.0, 0.0, 1.0].enumerated() {
                cloud(p, 50 + CGFloat(dx) * spread, 60 - 10 * t, 12 + 8 * t, fade: min(0.95, t * 1.05), lobes: 6, seed: CGFloat(k) * 2)
            }
        }))
    }
    return out
}

// MARK: layers

func fxLayers() -> [(String, Img)] {
    var out: [(String, Img)] = []
    // ring: a pulse ring, white so it can be tinted
    out.append(("fx_ring", fxImg(64) { p in
        radial(p, 50, 50, 50, RGB.white.alpha(0.25), core: 0.6)
        p.stroke(Pen.circle(50, 50, 38), .white.alpha(0.55), width: 14)
        p.stroke(Pen.circle(50, 50, 38), .white, width: 6)
    }))
    // muzzle: a small flash, white-hot
    out.append(("fx_muzzle", fxImg(32) { p in
        radial(p, 50, 50, 50, RGB(0xFFE9A0, 0.9), core: 0.2)
        p.fill(Pen.star(50, 50, points: 6, outer: 46, inner: 14), RGB(0xFFD25A))
        p.fill(Pen.star(50, 50, points: 6, outer: 28, inner: 10, rotation: -.pi / 3), .white)
    }))
    // crack: a jagged fissure with an ink edge, for the floor
    out.append(("fx_crack", fxImg(64) { p in
        let pts: [P2] = [(8, 20), (30, 38), (24, 52), (50, 62), (46, 78), (74, 90)]
        let m = CGMutablePath(); m.addLines(between: pts.map { CGPoint(x: $0.0, y: $0.1) })
        p.stroke(m, RGB.ink.alpha(0.8), width: 11)
        p.stroke(m, RGB(0x120D22), width: 6)
        let b = CGMutablePath(); b.addLines(between: [CGPoint(x: 50, y: 62), CGPoint(x: 78, y: 56), CGPoint(x: 92, y: 40)])
        p.stroke(b, RGB.ink.alpha(0.8), width: 8); p.stroke(b, RGB(0x120D22), width: 4)
    }))
    // moon: a pale crescent with a soft halo
    out.append(("fx_moon", fxImg(48) { p in
        radial(p, 50, 50, 50, RGB(0xCFE0FF, 0.5), core: 0.3)
        let moon = Pen.circle(50, 50, 30)
        p.ctx.saveGState()
        p.ctx.addPath(moon); p.ctx.clip()
        p.fill(moon, RGB(0xF4F1D8))
        p.punch(Pen.circle(63, 42, 27))
        p.ctx.restoreGState()
    }))
    // fog: a wide bank of soft cloud, white
    out.append(("fx_fog", renderWH(128, 64, outline: false, smooth: true) { p in
        for (x, y, r) in [(18, 60, 24), (40, 48, 28), (62, 58, 26), (82, 46, 28), (104, 56, 24), (50, 70, 26), (90, 72, 26)] as [(CGFloat, CGFloat, CGFloat)] {
            radial(p, x, y * 0.5, r * 0.9, RGB.white.alpha(0.75), core: 0.2)
        }
    }))
    // lantern: a small paper lantern with a warm glow
    out.append(("fx_lantern", fxImg(32) { p in
        radial(p, 50, 56, 50, RGB(0xFFC866, 0.6), core: 0.1)
        let body = Pen.ellipse(50, 56, 22, 28)
        fxSolid(p, body, RGB(0xE8503A), edge: 5)
        p.fill(Pen.ellipse(44, 48, 8, 12), RGB(0xFFD08A).alpha(0.7))
        p.fill(Pen.rect(38, 26, 24, 6, r: 3), RGB(0x6B4A2A))
        p.fill(Pen.rect(38, 80, 24, 6, r: 3), RGB(0x6B4A2A))
        let s = CGMutablePath(); s.move(to: CGPoint(x: 50, y: 6)); s.addLine(to: CGPoint(x: 50, y: 26))
        p.stroke(s, RGB(0x6B4A2A), width: 4)
    }))
    // banner: a bunting pennant strip
    out.append(("fx_banner", renderWH(64, 32, outline: false, smooth: true) { p in
        let line = CGMutablePath(); line.move(to: CGPoint(x: 0, y: 14)); line.addQuadCurve(to: CGPoint(x: 100, y: 14), control: CGPoint(x: 50, y: 40))
        p.stroke(line, RGB(0x6B4A2A), width: 3)
        let cols = [RGB(0xE8503A), RGB(0xF2B83A), RGB(0x5AA8E0), RGB(0x7DBE5A), RGB(0xE86AA0)]
        for (i, c) in cols.enumerated() {
            let t = (CGFloat(i) + 0.5) / 5, x = 100 * t, y = 14 + 26 * sin(t * .pi) * 0.5 + 0
            fxSolid(p, Pen.poly([(x - 9, y), (x + 9, y), (x, y + 22)]), c, edge: 3)
        }
    }))
    return out
}

func fxSheet() -> [(String, Img)] { fxParticles() + fxFlips() + fxLayers() }

/// A preview: the images on a paper background, cells of 2x scale.
func fxPreview(_ images: [(String, Img)], perRow: Int = 8) -> Img {
    let cell = 150, rows = (images.count + perRow - 1) / perRow, w = cell * perRow, h = cell * rows
    let ctx = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.setFillColor(RGB(0x8FB070).cgColor); ctx.fill(CGRect(x: 0, y: 0, width: w, height: h))
    for (i, (_, img)) in images.enumerated() {
        let ox = i % perRow * cell, oy = i / perRow * cell
        if i % 2 == 0 { ctx.setFillColor(RGB(0x3A3560).cgColor) } else { ctx.setFillColor(RGB(0xE9DCC4).cgColor) }
        ctx.fill(CGRect(x: ox, y: h - oy - cell, width: cell, height: cell))
        let sc = max(1, min(cell / img.w, cell / img.h, 4))
        var bytes = [UInt8]()
        for p in img.px { let a = Int(p.a); bytes += [UInt8((Int(p.r) * a + 127) / 255), UInt8((Int(p.g) * a + 127) / 255), UInt8((Int(p.b) * a + 127) / 255), p.a] }
        let cg = CGImage(width: img.w, height: img.h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: img.w * 4,
                         space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue),
                         provider: CGDataProvider(data: Data(bytes) as CFData)!, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
        ctx.draw(cg, in: CGRect(x: ox + (cell - img.w * sc) / 2, y: h - oy - cell + (cell - img.h * sc) / 2, width: img.w * sc, height: img.h * sc))
    }
    let data = ctx.data!.assumingMemoryBound(to: UInt8.self)
    var out = Img(w: w, h: h)
    for i in 0..<(w * h) { out.px[i] = Px(r: data[i * 4], g: data[i * 4 + 1], b: data[i * 4 + 2], a: 255) }
    return out
}
