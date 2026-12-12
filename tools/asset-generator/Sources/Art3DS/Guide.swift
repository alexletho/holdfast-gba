// Captain Whiskers, the guide, and the title logo: both drawn from scratch for the 3DS.
// The guide is a puppet (Rig.swift): a silver cat in a navy captain's coat and cap, bushy white brows and a brass
// spyglass, the same character as the GBA's guide, redrawn upright with a rounder head and loose parts so it can blink,
// talk and bob. It is drawn at 64 x 64 px on the bottom screen (1.28 px per unit at the 2x art), so its lines are thinner
// in design units than the 32 px cats'. The logo is "Holdfast" in chunky hand-built lettering on a castle wall.
import CoreGraphics
import Foundation
import HoldfastCore
import HoldfastArt

private typealias Pt = (CGFloat, CGFloat)

private let fur = RGB(0xB8C0CF), stripe = RGB(0x8F99AE), cream = RGB(0xFFF1DA), pink = RGB(0xF58BA0)
private let coat = RGB(0x35426F), gold = RGB(0xFFD54F), brass = RGB(0xC9A24E)

/// A guide part: its pen has the thinner outline (units are bigger on screen than the cats').
private func gpart(_ name: String, _ role: String, _ parent: String?, _ pivot: (CGFloat, CGFloat), _ draw: @escaping (Pen) -> Void) -> PartSpec {
    PartSpec(name: name, role: role, parent: parent, pivot: pivot) { p0 in
        var p = p0; p.line = 2.5
        draw(p)
    }
}

private func path(_ pts: [Pt]) -> CGPath {
    let m = CGMutablePath(); m.addLines(between: pts.map { CGPoint(x: $0.0, y: $0.1) }); return m
}

func guideRig() -> RigSpec {
    var parts: [PartSpec] = []
    parts.append(gpart("tail", "TAIL", "body", (31, 93)) { p in
        p.limb([(31, 93), (11, 92), (13, 70)], fur, width: 6.5)
        p.stroke(path([(12, 80), (14.5, 78)]), stripe, width: 2.2)
        p.stroke(path([(12.5, 74), (15.5, 73)]), stripe, width: 2.2)
    })
    parts.append(gpart("body", "BODY", nil, (50, 90)) { p in
        p.shade(Pen.blob([(23, 101), (25, 81), (35, 67), (50, 63), (65, 67), (75, 81), (77, 101)]), coat, lineWidth: 2.6)
        p.shade(Pen.poly([(42, 66), (58, 66), (50, 83)]), cream, gloss: false, lineWidth: 1.6)
        for (bx, by) in [(40, 87), (60, 87), (40, 95), (60, 95)] as [Pt] { p.shade(Pen.circle(bx, by, 2.9), gold, gloss: false, lineWidth: 1.4) }
        for ex in [28.0, 72.0] as [CGFloat] {
            p.shade(Pen.ellipse(ex, 76, 7.5, 4), gold, gloss: false, lineWidth: 1.6)
            p.dots([(ex - 4.5, 81), (ex, 82), (ex + 4.5, 81)], r: 1.3, gold.darker(0.12))
        }
        p.shade(Pen.ellipse(37, 96, 6.2, 4.6), cream, gloss: false, lineWidth: 2)   // the resting paw
    })
    // The right arm, with the spyglass held up, turns at the shoulder.
    parts.append(gpart("arm_r", "PAW_R", "body", (68, 78)) { p in
        p.limb([(68, 78), (76, 85)], coat, width: 8.5)
        p.limb([(80, 82), (92, 59)], brass, width: 6.5, curved: false)
        p.shade(Pen.circle(93, 57, 5.6), brass.lighter(0.15), gloss: false, lineWidth: 1.8)
        p.fill(Pen.circle(93, 57, 3.1), RGB(0x8FDDF2))
        p.stroke(path([(83, 77), (88, 69)]), gold, width: 1.8)
        p.shade(Pen.ellipse(79, 83, 6, 4.8), cream, gloss: false, lineWidth: 2.2)   // the paw
    })
    for (side, tip, inner, pivot) in [("l", [(23.0, 40.0), (19.0, 5.0), (44.0, 22.0)], [(26.5, 33.0), (24.0, 14.0), (38.0, 23.5)], (31.0, 28.0)),
                                      ("r", [(77.0, 40.0), (81.0, 5.0), (56.0, 22.0)], [(73.5, 33.0), (76.0, 14.0), (62.0, 23.5)], (69.0, 28.0))]
        as [(String, [Pt], [Pt], Pt)] {
        parts.append(gpart("ear_\(side)", side == "l" ? "EAR_L" : "EAR_R", "head", pivot) { p in
            p.shade(Pen.blob(tip), fur, gloss: false, lineWidth: 2.4)
            p.fill(Pen.poly(inner), pink)
        })
    }
    parts.append(gpart("head", "HEAD", "body", (50, 62)) { p in
        p.shade(Pen.blob([(50, 14), (68, 17), (79, 30), (80, 45), (72, 58), (50, 64), (28, 58), (20, 45), (21, 30), (32, 17)]), fur)
        for (a, b) in [((41.0, 18.0), (43.0, 26.0)), ((50.0, 16.5), (50.0, 25.0)), ((59.0, 18.0), (57.0, 26.0))] as [(Pt, Pt)] {
            p.stroke(path([a, b]), stripe, width: 2.4)
        }
        p.fill(Pen.circle(29.5, 49, 4.4), pink.alpha(0.45))   // blush
        p.fill(Pen.circle(70.5, 49, 4.4), pink.alpha(0.45))
        // Long white whiskers with a soft ink edge so they read on any background.
        for (sx, side) in [(40.0, -1.0), (60.0, 1.0)] as [(CGFloat, CGFloat)] {
            for (dy, ey) in [(49.5, 44.0), (52.0, 52.0), (54.5, 60.0)] as [(CGFloat, CGFloat)] {
                let w = path([(sx, dy), (50 + side * 44, ey)])
                p.stroke(w, RGB.ink.alpha(0.55), width: 3.2)
                p.stroke(w, RGB.white, width: 1.5)
            }
        }
        p.fill(Pen.ellipse(44.5, 51, 6.4, 5), cream)   // the muzzle
        p.fill(Pen.ellipse(55.5, 51, 6.4, 5), cream)
        p.shade(Pen.poly([(46.3, 45.8), (53.7, 45.8), (50, 49.6)]), pink, gloss: false, lineWidth: 1.5)
        // Bushy white brows, tilted a little: kind, not cross.
        for (x, tilt) in [(38.5, -0.2), (61.5, 0.2)] as [(CGFloat, CGFloat)] {
            p.shade(Pen.rotated(Pen.ellipse(x, 31.5, 6.6, 2.9), by: tilt, around: (x, 31.5)), RGB.white, gloss: false, lineWidth: 1.6)
        }
    })
    parts.append(gpart("eyes", "EYES", "head", (50, 40)) { p in
        for x in [38.5, 61.5] as [CGFloat] {
            p.fill(Pen.ellipse(x, 40, 5.6, 6.9), .ink)
            p.fill(Pen.circle(x - 1.9, 37.3, 2.3), .white)
            p.fill(Pen.circle(x + 1.7, 43.3, 1.15), .white)
        }
    })
    parts.append(gpart("eyes_shut", "EYES_SHUT", "head", (50, 40)) { p in
        for x in [38.5, 61.5] as [CGFloat] {
            let m = CGMutablePath(); m.move(to: CGPoint(x: x - 5.5, y: 40)); m.addQuadCurve(to: CGPoint(x: x + 5.5, y: 40), control: CGPoint(x: x, y: 44.5))
            p.stroke(m, width: 2.6)
        }
    })
    parts.append(gpart("mouth", "MOUTH", "head", (50, 54)) { p in
        let m = CGMutablePath()
        m.move(to: CGPoint(x: 50, y: 49.6)); m.addLine(to: CGPoint(x: 50, y: 52))
        m.move(to: CGPoint(x: 43.5, y: 52.5)); m.addQuadCurve(to: CGPoint(x: 50, y: 52), control: CGPoint(x: 46.5, y: 57.5))
        m.addQuadCurve(to: CGPoint(x: 56.5, y: 52.5), control: CGPoint(x: 53.5, y: 57.5))
        p.stroke(m, width: 1.8)
    })
    parts.append(gpart("mouth_open", "MOUTH_OPEN", "head", (50, 54)) { p in
        p.shade(Pen.blob([(43.5, 52), (50, 51.2), (56.5, 52), (55, 58), (50, 61), (45, 58)]), RGB(0x7A2E3A), gloss: false, lineWidth: 1.9)
        p.fill(Pen.ellipse(50, 58.2, 3.8, 2.1), RGB(0xF27A8A))   // the tongue
    })
    parts.append(gpart("cap", "HAT", "head", (50, 28)) { p in
        // A navy crown, a white band with gold braid, a dark peak and a gold star badge.
        p.shade(Pen.blob([(34, 24), (33.5, 13), (39.5, 6.5), (50, 4.5), (60.5, 6.5), (66.5, 13), (66, 24)]), coat, lineWidth: 2.6)
        p.shade(Pen.rect(32.5, 17.5, 35, 8, r: 3.2), RGB(0xF4EEE0), gloss: false, lineWidth: 1.8)
        p.stroke(path([(34, 21.5), (66, 21.5)]), gold, width: 1.5)
        p.shade(Pen.blob([(31.5, 27), (50, 24.8), (68.5, 27), (65.5, 31.5), (50, 30.2), (34.5, 31.5)]), coat.darker(0.35), gloss: false, lineWidth: 2.2)
        p.shade(Pen.star(50, 11.5, points: 5, outer: 5.4, inner: 2.5), gold, gloss: false, lineWidth: 1.5)
    })
    return RigSpec(name: "guide", pxPerUnit: 1.28, parts: parts)
}

/// The roles that stay hidden at rest in a preview: the shut eyes and the open mouth.
let guideHiddenRoles: Set<String> = ["EYES_SHUT", "MOUTH_OPEN"]

// MARK: - The title logo

/// A letter's centre line, in 1x px with (0, 0) at the left end of the baseline; strokes are `logoStroke` wide.
private let logoStroke: CGFloat = 10.5
private let asc: CGFloat = 54, xh: CGFloat = 34   // letter heights above the baseline

private func curve(_ pts: [(Pt, Pt, Pt)], from start: Pt) -> CGPath {
    let m = CGMutablePath(); m.move(to: CGPoint(x: start.0, y: start.1))
    for (c1, c2, e) in pts { m.addCurve(to: CGPoint(x: e.0, y: e.1), control1: CGPoint(x: c1.0, y: c1.1), control2: CGPoint(x: c2.0, y: c2.1)) }
    return m
}

private func lineP(_ pts: [Pt]) -> CGPath {
    let m = CGMutablePath(); m.move(to: CGPoint(x: pts[0].0, y: pts[0].1))
    for q in pts.dropFirst() { m.addLine(to: CGPoint(x: q.0, y: q.1)) }
    return m
}

/// One letter: its width (advance), centre-line paths and a small turn, so the word bounces along.
private struct Letter { let advance: CGFloat; let paths: [CGPath] }

private func letters() -> [Letter] {
    let b: CGFloat = 0   // baseline
    let r = logoStroke / 2
    func bowl(_ cx: CGFloat, _ w: CGFloat) -> CGPath {   // a round x-height bowl (centre line)
        Pen.ellipse(cx, b - xh / 2 + r * 0.2, w / 2 - r, xh / 2 - r)
    }
    return [
        Letter(advance: 36, paths: [lineP([(r, b - r), (r, b - asc + r)]), lineP([(36 - r - 6, b - r), (36 - r - 6, b - asc + r)]),
                                    curve([((12, b - 31), (20, b - 35), (30 - r + 0, b - 29))], from: (r, b - 28))]),   // H
        Letter(advance: 31, paths: [bowl(15.5, 31)]),                                                                // o
        Letter(advance: 13, paths: [curve([((r, b - 20), (r, b - r), (r + 7, b - r))], from: (r, b - asc + r))]),    // l (a little foot)
        Letter(advance: 33, paths: [bowl(14.5, 29), lineP([(33 - r - 1, b - r), (33 - r - 1, b - asc + r)])]),       // d
        Letter(advance: 25, paths: [curve([((r, b - 40), (r, b - asc + r), (17, b - asc + r))], from: (r, b - r)),
                                    lineP([(r - 6, b - 31), (21, b - 31)])]),                                        // f
        Letter(advance: 31, paths: [bowl(14.5, 29), lineP([(31 - r - 1, b - r), (31 - r - 1, b - xh + r + 2)])]),    // a
        Letter(advance: 27, paths: [curve([((22, b - xh + 3), (4, b - xh - 2), (6, b - 25)), ((8, b - 18), (23, b - 18), (22, b - 9)), ((20, b - 1), (3, b - 1), (3, b - 7))], from: (22, b - xh + 7))]),   // s
        Letter(advance: 25, paths: [curve([((r, b - 12), (r + 3, b - r), (19, b - r))], from: (r, b - asc + 4)),
                                    lineP([(r - 5, b - 36), (20, b - 36)])]),                                        // t
    ]
}

/// "Holdfast" on a castle wall: warm gold-to-orange letters with an ink outline and a bevel, two cat ears on the H,
/// a tail curling up out of the wall's far end, a crenellated stone plinth. 300 x 90 px at 1x, drawn at 2x.
func logoImage() -> Img {
    renderWH(600, 180, outline: false, smooth: true) { p0 in
        let ctx = p0.ctx
        ctx.scaleBy(x: 1.0 / 3.0, y: 1.0 / 3.0)   // renderWH's 100-unit width -> 300 px units
        var p = p0; p.line = 3
        let stone = RGB(0xD6B98C), mortar = RGB(0xA8855A)
        // A cat's tail curls up out of the wall's far end in an S (drawn first: the stones hide its base): grey like the
        // guide's, thick at the base, tapering to a rounded tip, ink outline, two stripes.
        do {
            let c0 = (CGFloat(262), CGFloat(80)), c1 = (CGFloat(299), CGFloat(72)), c2 = (CGFloat(258), CGFloat(44)), c3 = (CGFloat(287), CGFloat(30))
            func at(_ t: CGFloat) -> CGPoint {
                let u = 1 - t
                return CGPoint(x: u*u*u*c0.0 + 3*u*u*t*c1.0 + 3*u*t*t*c2.0 + t*t*t*c3.0, y: u*u*u*c0.1 + 3*u*u*t*c1.1 + 3*u*t*t*c2.1 + t*t*t*c3.1)
            }
            let steps = 48
            func radius(_ t: CGFloat) -> CGFloat { 6.2 - 3.0 * t }
            for (grey, extra) in [(false, CGFloat(2.8)), (true, CGFloat(0))] {
                for i in 0...steps {
                    let t = CGFloat(i) / CGFloat(steps), q = at(t)
                    p.fill(Pen.circle(q.x, q.y, radius(t) + extra), grey ? RGB(0xB8C0CF) : .ink)
                }
            }
            for t in [0.55, 0.75] as [CGFloat] {
                let a = at(t), b = at(t + 0.02), nx = -(b.y - a.y), ny = b.x - a.x, n = max(0.001, hypot(nx, ny))
                let r = radius(t) * 0.9
                p.stroke(lineP([(a.x - nx / n * r, a.y - ny / n * r), (a.x + nx / n * r, a.y + ny / n * r)]), RGB(0x8F99AE), width: 2)
            }
        }
        // The wall: crenellations along the top, courses of bricks.
        let top: CGFloat = 71, bottom: CGFloat = 87, rise: CGFloat = 9
        let wall = CGMutablePath()
        wall.move(to: CGPoint(x: 12, y: bottom))
        wall.addLine(to: CGPoint(x: 12, y: top - rise))
        var x: CGFloat = 12
        while x < 288 {
            let w: CGFloat = min(16, 288 - x)
            wall.addLine(to: CGPoint(x: x, y: top - rise)); wall.addLine(to: CGPoint(x: x + w, y: top - rise))
            wall.addLine(to: CGPoint(x: x + w, y: top))
            if x + w < 288 { wall.addLine(to: CGPoint(x: min(x + w + 9, 288), y: top)); wall.addLine(to: CGPoint(x: min(x + w + 9, 288), y: top - rise)) }
            x += w + 9
        }
        wall.addLine(to: CGPoint(x: 288, y: bottom)); wall.closeSubpath()
        ctx.saveGState(); ctx.translateBy(x: 2, y: 3); p.fill(wall, RGB.ink.alpha(0.3)); ctx.restoreGState()   // its shadow
        p.shade(wall, stone, gloss: false, lineWidth: 3)
        ctx.saveGState(); ctx.addPath(wall); ctx.clip()
        for (i, y) in [top + 5.5, top + 11.5].enumerated() {
            p.stroke(lineP([(8, y), (292, y)]), mortar, width: 1.5)
            var bx: CGFloat = i == 0 ? 30 : 18
            while bx < 290 { p.stroke(lineP([(bx, y - 5.5), (bx, y)]), mortar, width: 1.5); bx += 24 }
        }
        ctx.restoreGState()
        // The letters, standing on the wall top, each a little off the line.
        let ls = letters()
        let gap: CGFloat = 3
        let total = ls.reduce(0) { $0 + $1.advance } + gap * CGFloat(ls.count - 1)
        var lx = (300 - total) / 2 - 9   // left of centre: the tail takes the right
        let colours = [RGB(0xFFC83D), RGB(0xF58E2B), RGB(0xFFC83D), RGB(0xF58E2B), RGB(0xFFC83D), RGB(0xF58E2B), RGB(0xFFC83D), RGB(0xF58E2B)]
        let drop: [CGFloat] = [0, 1.5, -1, 0.5, -1.5, 1, -0.5, 0.5], tilt: [CGFloat] = [-0.02, 0.03, 0.0, -0.03, 0.04, -0.02, 0.03, -0.03]
        let baseY = top + 1.5
        for (i, l) in ls.enumerated() {
            ctx.saveGState()
            ctx.translateBy(x: lx + l.advance / 2, y: baseY + drop[i]); ctx.rotate(by: tilt[i]); ctx.translateBy(x: -l.advance / 2, y: 0)
            for pth in l.paths {   // a drop shadow, an ink outline, then the body with a bevel
                ctx.saveGState(); ctx.translateBy(x: 2, y: 2.5)
                p.stroke(pth, RGB.ink.alpha(0.3), width: logoStroke + 6.5)
                ctx.restoreGState()
            }
            for pth in l.paths { p.stroke(pth, .ink, width: logoStroke + 6) }
            for pth in l.paths {
                ctx.saveGState()
                ctx.addPath(pth); ctx.setLineWidth(logoStroke); ctx.setLineCap(.round); ctx.setLineJoin(.round)
                ctx.replacePathWithStrokedPath(); ctx.clip()
                let box = ctx.boundingBoxOfClipPath
                let g = CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB),
                                   colors: [colours[i].lighter(0.35).cgColor, colours[i].cgColor, colours[i].darker(0.3).cgColor] as CFArray, locations: [0, 0.45, 1])!
                ctx.drawLinearGradient(g, start: CGPoint(x: 0, y: box.minY), end: CGPoint(x: 0, y: box.maxY), options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
                ctx.translateBy(x: -1.6, y: -2.2)
                p.stroke(pth, RGB.white.alpha(0.5), width: 2.6)
                ctx.restoreGState()
            }
            if i == 0 {   // the H wears a cat's ears: two triangles on its tops (the strokes are the ears' bases)
                for (ex, dir) in [(r0(), -1.0), (36 - r0() - 6, 1.0)] as [(CGFloat, CGFloat)] {
                    let tip: Pt = (ex + dir * 4, -asc - 11)
                    let ear = Pen.blob([(ex - 8.5, -asc + 5), tip, (ex + 8.5, -asc + 5)])
                    p.shade(ear, RGB(0xFFC83D).darker(0.1), gloss: false, lineWidth: 3)
                    p.fill(Pen.poly([(ex - 3.4, -asc + 2), (ex + dir * 2.4, -asc - 5.5), (ex + 3.4, -asc + 2)]), pink)
                }
            }
            ctx.restoreGState()
            lx += l.advance + gap
        }
    }
}

private func r0() -> CGFloat { logoStroke / 2 }

// MARK: - Preview

/// The guide idle, blinking and talking beside the logo, on the field's rug tint, at 2x (what the atlas holds).
func guideLogoPreview(_ rig: RigSpec, logo: Img) -> Img {
    let w = 640, logoH = 190
    let h = 190 + logoH
    let ctx = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.setFillColor(RGB(0xE9DCC4).cgColor); ctx.fill(CGRect(x: 0, y: 0, width: w, height: h))
    ctx.translateBy(x: 0, y: CGFloat(h)); ctx.scaleBy(x: 1, y: -1)
    for (i, hide) in [["EYES_SHUT", "MOUTH_OPEN"], ["EYES", "MOUTH_OPEN"], ["EYES_SHUT", "MOUTH"]].enumerated() {
        ctx.saveGState()
        ctx.translateBy(x: CGFloat(60 + i * 190), y: 30)
        ctx.scaleBy(x: rig.pxPerUnit, y: rig.pxPerUnit)
        let pen = Pen(ctx: ctx)
        for part in rig.parts where !hide.contains(part.role) { part.draw(pen) }
        ctx.restoreGState()
    }
    var out = Img(w: w, h: h)
    let data = ctx.data!.assumingMemoryBound(to: UInt8.self)
    for i in 0..<(w * h) { out.px[i] = Px(r: data[i * 4], g: data[i * 4 + 1], b: data[i * 4 + 2], a: 255) }
    // The logo composited on top at its 2x size, centred in the lower band.
    let ox = (w - logo.w) / 2 , oy = 190 + (logoH - logo.h) / 2
    for y in 0..<logo.h { for x in 0..<logo.w where ox + x >= 0 && ox + x < w {
        let s = logo[x, y]; let a = Int(s.a)
        if a == 0 { continue }
        var d = out[ox + x, oy + y]
        d.r = UInt8((Int(s.r) * a + Int(d.r) * (255 - a)) / 255)
        d.g = UInt8((Int(s.g) * a + Int(d.g) * (255 - a)) / 255)
        d.b = UInt8((Int(s.b) * a + Int(d.b) * (255 - a)) / 255)
        out[ox + x, oy + y] = d
    } }
    return out
}
