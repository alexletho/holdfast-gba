// The scenery and the guide, drawn from scratch for the 3DS in the characters' style: soft shapes, a faint ink edge,
// warm colours. They sit behind the pieces, so they stay paler and softer than the cards (the readability anti-goal):
// edges use a half-strength ink and the colours are muted. Same design space as the characters: 100 units per board
// cell, 0.64 px per unit at the 2x art (a cell is 64 px, drawn at half size on the 3DS). Everything here is static.
//   rug (two checks), wall slot (stone with moss; a round-topped window; a wooden door), shore, sea (two frames),
//   the two 88 px side strips (left: cat tree and lantern; right: yarn basket and bookshelf), and Captain Whiskers.
import CoreGraphics
import Foundation
import HoldfastCore
import HoldfastArt

private let softInk = RGB.ink.alpha(0.4)
private let faintInk = RGB.ink.alpha(0.16)

/// A scenery drawing on a w x h px canvas whose design units are 0.64 px each (so a 64 px canvas is 100 units).
private func scene(_ w: Int, _ h: Int, opaque: Bool, _ draw: (Pen) -> Void) -> Img {
    renderWH(w, h, outline: false, opaque: opaque, smooth: true) { p in
        let k = 64 / CGFloat(w)
        p.ctx.scaleBy(x: k, y: k)
        draw(Pen(ctx: p.ctx, line: 4.5))
    }
}

private typealias Pt = (CGFloat, CGFloat)

/// A soft-shaded shape with a faint ink edge.
private func solid(_ p: Pen, _ path: CGPath, _ c: RGB, edge: CGFloat = 2.6) {
    p.shade(path, c, outline: false, gloss: false)
    p.stroke(path, softInk, width: edge)
}

/// An open line through the points.
private func polyline(_ pts: [Pt]) -> CGPath {
    let m = CGMutablePath()
    m.addLines(between: pts.map { CGPoint(x: $0.0, y: $0.1) })
    return m
}

/// The lower half of an ellipse, left to right (a basket's front rim).
private func lowerHalf(_ cx: CGFloat, _ cy: CGFloat, _ rx: CGFloat, _ ry: CGFloat) -> CGPath {
    let k: CGFloat = 0.5523
    let m = CGMutablePath()
    m.move(to: CGPoint(x: cx - rx, y: cy))
    m.addCurve(to: CGPoint(x: cx, y: cy + ry), control1: CGPoint(x: cx - rx, y: cy + ry * k), control2: CGPoint(x: cx - rx * k, y: cy + ry))
    m.addCurve(to: CGPoint(x: cx + rx, y: cy), control1: CGPoint(x: cx + rx * k, y: cy + ry), control2: CGPoint(x: cx + rx, y: cy + ry * k))
    return m
}

/// A round-topped opening from `bottom` up to a semicircle whose spring line is `spring` and whose crown is `top`.
private func archPath(_ x0: CGFloat, _ x1: CGFloat, top: CGFloat, spring: CGFloat, bottom: CGFloat) -> CGPath {
    let cx = (x0 + x1) / 2, k = 0.5523 * (x1 - x0) / 2
    let m = CGMutablePath()
    m.move(to: CGPoint(x: x0, y: bottom)); m.addLine(to: CGPoint(x: x0, y: spring))
    m.addCurve(to: CGPoint(x: cx, y: top), control1: CGPoint(x: x0, y: spring - k), control2: CGPoint(x: cx - k, y: top))
    m.addCurve(to: CGPoint(x: x1, y: spring), control1: CGPoint(x: cx + k, y: top), control2: CGPoint(x: x1, y: spring - k))
    m.addLine(to: CGPoint(x: x1, y: bottom)); m.closeSubpath()
    return m
}

/// A wave along y = y0 + amp * sin(2 pi (x / period) + phase), left edge to right edge (and past them).
private func wavePath(_ y0: CGFloat, amp: CGFloat, period: CGFloat, phase: CGFloat) -> CGPath {
    let m = CGMutablePath()
    var x: CGFloat = -10
    m.move(to: CGPoint(x: x, y: y0 + amp * sin(2 * .pi * x / period + phase)))
    while x < 110 {
        x += 4
        m.addLine(to: CGPoint(x: x, y: y0 + amp * sin(2 * .pi * x / period + phase)))
    }
    return m
}

// MARK: - Rug

private let rugCheck = [RGB(0xEEDFC2), RGB(0xE4D0A8)]

/// One rug check, a woven look: fine threads, a stitched border. The two differ only a little.
func rugImage(alt: Bool) -> Img {
    scene(64, 64, opaque: true) { p in
        let base = rugCheck[alt ? 1 : 0]
        p.fill(Pen.rect(0, 0, 100, 100), base)
        for y in stride(from: CGFloat(8), to: 100, by: 12) {
            p.stroke(polyline([(0, y), (100, y)]), base.darker(0.045), width: 1.3)
        }
        for (i, y) in stride(from: CGFloat(8), to: 100, by: 12).enumerated() {
            for x in stride(from: CGFloat(i % 2 == 0 ? 6 : 16), to: 100, by: 20) {
                p.stroke(polyline([(x, y - 4), (x, y + 4)]), base.lighter(0.25), width: 1.4)
            }
        }
        p.stroke(Pen.rect(4, 4, 92, 92, r: 9), base.darker(0.085), width: 2.2)
        p.stroke(Pen.rect(7.5, 7.5, 85, 85, r: 7), base.lighter(0.3), width: 1.4)
    }
}

// MARK: - Wall slot: stone with moss; a round-topped window; a wooden door

private let stoneBase = RGB(0xD3C9C6), mossGreen = RGB(0x9CB07C), woodBase = RGB(0xB38A5F)

private func mossPatch(_ p: Pen, _ x: CGFloat, _ y: CGFloat, _ w: CGFloat, _ h: CGFloat) {
    let path = Pen.blob([(x - w, y + h * 0.3), (x - w * 0.6, y - h * 0.6), (x + w * 0.1, y - h), (x + w * 0.7, y - h * 0.5), (x + w, y + h * 0.3), (x + w * 0.4, y + h * 0.8), (x - w * 0.3, y + h * 0.7)])
    p.shade(path, mossGreen, outline: false, gloss: false)
    p.stroke(path, mossGreen.darker(0.3).alpha(0.7), width: 1.6)
    p.fill(Pen.circle(x - w * 0.25, y - h * 0.25, h * 0.28), mossGreen.lighter(0.3))
    p.fill(Pen.circle(x + w * 0.35, y, h * 0.2), mossGreen.lighter(0.25))
}

/// The stone: a coping on top, two courses of blocks, moss at the given places (x, y, half-width, half-height).
private func stoneWall(_ p: Pen, moss: [(CGFloat, CGFloat, CGFloat, CGFloat)]) {
    p.fill(Pen.rect(0, 0, 100, 70), stoneBase)
    let courses: [(CGFloat, CGFloat, [CGFloat])] = [(9, 39, [-30, 30, 70, 130]), (39, 70, [0, 50, 100])]
    var n = 0
    for (y0, y1, edges) in courses {
        for i in 0..<(edges.count - 1) {
            let (a, b) = (edges[i], edges[i + 1])
            let tint = [stoneBase.lighter(0.1), stoneBase, stoneBase.darker(0.05)][n % 3]
            n += 1
            let block = Pen.rect(a + 1.5, y0 + 1.5, b - a - 3, y1 - y0 - 3, r: 6)
            p.fill(block, tint)
            p.stroke(block, faintInk, width: 2.2)
            p.fill(Pen.ellipse(a + 14, y0 + 8, 7, 2.6), RGB.white.alpha(0.16))   // a soft sheen on the top edge
        }
    }
    p.fill(Pen.rect(0, 0, 100, 9), stoneBase.darker(0.09))
    p.stroke(polyline([(0, 9), (100, 9)]), softInk, width: 2)
    for (x, y, w, h) in moss { mossPatch(p, x, y, w, h) }
}

/// Wall slot art: kind 0 plain stone, 1 window, 2 door (WallKind order). 64 x 44 px; the opening of a window or
/// door is transparent so the waiting tile shows through.
func wallImage(_ kind: WallKind) -> Img {
    scene(64, 44, opaque: false) { p in
        switch kind {
        case .wall:
            stoneWall(p, moss: [(20, 56, 15, 6), (82, 24, 12, 6), (52, 35, 7, 3.5), (88, 60, 7, 4)])
            // A little cat-paw print pressed in the stone.
            p.fill(Pen.ellipse(52, 55, 6, 5), faintInk)
            for (dx, dy) in [(-6.5, -6.5), (-2.2, -9.5), (2.2, -9.5), (6.5, -6.5)] as [Pt] { p.fill(Pen.circle(52 + dx, 55 + dy, 2.1), faintInk) }
        case .window:
            stoneWall(p, moss: [(10, 26, 9, 6), (92, 58, 9, 6), (84, 18, 8, 4), (12, 62, 9, 5)])
            let hole = archPath(23, 77, top: 11, spring: 38, bottom: 78)
            p.punch(hole)
            p.stroke(hole, RGB(0xAFA3B5), width: 7.5)
            p.stroke(hole, softInk, width: 1.8)
            p.ctx.saveGState(); p.ctx.addPath(hole); p.ctx.clip()
            p.fill(hole, RGB(0xBFE7F2, 0.16))                                                      // glass over the tile
            p.fill(Pen.poly([(30, 70), (40, 70), (60, 8), (50, 8)]), RGB.white.alpha(0.22))        // a glint
            p.fill(Pen.poly([(45, 70), (49, 70), (64, 20), (60, 20)]), RGB.white.alpha(0.18))
            p.ctx.restoreGState()
            solid(p, Pen.poly([(44, 4), (56, 4), (54, 12), (46, 12)]), RGB(0xC5BBC9), edge: 2)   // keystone
        case .door:
            stoneWall(p, moss: [(10, 30, 8, 7), (91, 50, 8, 6), (50, 5, 16, 3), (8, 62, 8, 5)])
            let hole = Pen.rect(21, 9, 58, 80, r: 15)
            p.punch(hole)
            p.fill(hole, RGB.ink.alpha(0.07))                                                      // a doorway's shade
            for side in [-1.0, 1.0] as [CGFloat] {                                                 // both leaves swung open
                let x = side < 0 ? 21.0 : 79.0, tip = side < 0 ? 5.0 : 95.0
                let leaf = Pen.poly([(tip, 15), (x, 9), (x, 82), (tip, 71)])
                solid(p, leaf, woodBase, edge: 2.4)
                for f in [0.34, 0.67] as [CGFloat] {   // plank seams
                    let px = tip + (x - tip) * f
                    p.stroke(polyline([(px, 15 + (9 - 15) * f), (px, 71 + (82 - 71) * f)]), RGB.ink.alpha(0.28), width: 1.6)
                }
                p.fill(Pen.circle(tip + (x - tip) * 0.5, 26, 2.1), RGB(0x5D4838))                 // hinges
                p.fill(Pen.circle(tip + (x - tip) * 0.5, 60, 2.1), RGB(0x5D4838))
            }
            p.stroke(hole, RGB(0x84603F), width: 7)
            p.stroke(hole, softInk, width: 1.8)
        }
    }
}

// MARK: - Shore and sea

/// The shore under the board's last row: sand and pebbles, a wet edge and foam along the bottom. 64 x 44 px;
/// the foam edge is transparent below it, so the sea shows. It joins its neighbours (periodic in x).
func shoreImage() -> Img {
    scene(64, 44, opaque: false) { p in
        let edge: (CGFloat) -> CGFloat = { x in 53 + 3 * sin(2 * .pi * x / 50) }
        let sand = RGB(0xE9D8B0)
        let m = CGMutablePath()
        m.move(to: CGPoint(x: -2, y: 0)); m.addLine(to: CGPoint(x: 102, y: 0))
        var x: CGFloat = 102
        while x > -3 { m.addLine(to: CGPoint(x: x, y: edge(x))); x -= 3 }
        m.closeSubpath()
        p.fill(m, sand)
        // Wet sand along the water, a faint foam line, then the foam itself.
        let wet = CGMutablePath()
        x = -4; wet.move(to: CGPoint(x: x, y: edge(x) - 5))
        while x < 104 { x += 3; wet.addLine(to: CGPoint(x: x, y: edge(x) - 5)) }
        p.stroke(wet, sand.darker(0.1).alpha(0.7), width: 8)
        let foam = CGMutablePath()
        x = -4; foam.move(to: CGPoint(x: x, y: edge(x) + 1))
        while x < 104 { x += 3; foam.addLine(to: CGPoint(x: x, y: edge(x) + 1)) }
        p.stroke(foam, RGB.white.alpha(0.7), width: 4)
        // Sand grains, a soft shadow under the rug's edge.
        p.fill(Pen.rect(0, 0, 100, 7), RGB.ink.alpha(0.07))
        for (gx, gy) in [(12, 14), (27, 9), (36, 25), (52, 12), (70, 10), (91, 20), (60, 30), (8, 33), (80, 36), (46, 40)] as [Pt] {
            p.fill(Pen.circle(gx, gy, 1.1), sand.darker(0.18))
        }
        // Pebbles: grey, brown and warm white, with a little highlight.
        let pebbles: [(CGFloat, CGFloat, CGFloat, CGFloat, UInt32)] = [
            (18, 22, 6, 4.2, 0xA9A3A0), (41, 34, 5, 3.6, 0xB89E82), (64, 20, 6.5, 4.4, 0xC9C0B4),
            (84, 33, 5, 3.6, 0x9A9494), (30, 8.5, 3.6, 2.6, 0xB9AFA4), (74, 9, 3.4, 2.5, 0xA8826A), (56, 40, 4, 2.8, 0xB5ADA6)]
        for (px, py, rx, ry, c) in pebbles {
            solid(p, Pen.ellipse(px, py, rx, ry), RGB(c), edge: 1.8)
            p.fill(Pen.ellipse(px - rx * 0.3, py - ry * 0.35, rx * 0.35, ry * 0.25), RGB.white.alpha(0.4))
        }
    }
}

/// The sea, one of two frames (soft waves a half step apart). 64 x 64 px; waves run on through the tile's edges.
func seaImage(frame: Int) -> Img {
    scene(64, 64, opaque: true) { p in
        let water = RGB(0x8DBFCD)
        p.fill(Pen.rect(0, 0, 100, 100), water)
        let phase: CGFloat = frame == 0 ? 0 : .pi, shift: CGFloat = frame == 0 ? 0 : 4
        for (i, y0) in ([16, 48, 80] as [CGFloat]).enumerated() {
            let ph = phase + CGFloat(i) * 1.3
            let y = y0 + shift
            p.stroke(wavePath(y + 6, amp: 3, period: 100, phase: ph), water.darker(0.12).alpha(0.55), width: 8)
            p.stroke(wavePath(y, amp: 3, period: 100, phase: ph), RGB.white.alpha(0.42), width: 3.4)
            p.stroke(wavePath(y + 14, amp: 2, period: 50, phase: ph * 2), RGB.white.alpha(0.2), width: 2.2)
        }
    }
}

// MARK: - Side scenery (88 px strips: 176 x 364 px = 275 x 569 units), the room beside the board

private let sideW = 176, sideH = 364
private let floorY: CGFloat = 430

/// The room: wallpaper, a wooden wainscot, the baseboard and floor boards. `edgeLeft` puts the soft shade on the side
/// that meets the board.
private func room(_ p: Pen, boardOnRight: Bool) {
    let paper = RGB(0xDFCDBE), wood = RGB(0xC9AE8E), board = RGB(0xD6BF9B)
    p.fill(Pen.rect(0, 0, 275, 570), paper)
    for x in stride(from: CGFloat(10), to: 275, by: 34) {
        p.fill(Pen.rect(x, 0, 14, floorY, r: 0), paper.darker(0.035))
    }
    for (i, y) in stride(from: CGFloat(24), to: 290, by: 52).enumerated() {   // small diamonds in the paper
        for x in stride(from: CGFloat(i % 2 == 0 ? 17 : 34), to: 275, by: 68) {
            p.fill(Pen.poly([(x, y - 5), (x + 4, y), (x, y + 5), (x - 4, y)]), paper.darker(0.07))
        }
    }
    // Wainscot: a rail and panels.
    p.fill(Pen.rect(0, 296, 275, 134), wood)
    for x in stride(from: CGFloat(6), to: 275, by: 62) {
        let panel = Pen.rect(x, 330, 50, 80, r: 6)
        p.fill(panel, wood.darker(0.05)); p.stroke(panel, faintInk, width: 2.2)
    }
    solid(p, Pen.rect(-4, 290, 283, 16, r: 4), wood.lighter(0.12), edge: 2.2)
    // Baseboard and the floor.
    p.fill(Pen.rect(0, floorY, 275, 140), board)
    for (i, y) in [468, 506, 544].map({ CGFloat($0) }).enumerated() {
        p.stroke(polyline([(0, y), (275, y)]), board.darker(0.1), width: 2)
        for x in stride(from: CGFloat(i % 2 == 0 ? 40 : 100), to: 275, by: 120) { p.stroke(polyline([(x, y - 38), (x, y)]), board.darker(0.1), width: 2) }
    }
    solid(p, Pen.rect(-4, floorY - 14, 283, 18, r: 4), wood.darker(0.12), edge: 2.2)
    // Shade where the room meets the board, and a lighter strip at the screen's edge.
    let g = CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB), colors: [RGB.ink.alpha(0).cgColor, RGB.ink.alpha(0.12).cgColor] as CFArray, locations: [0, 1])!
    p.ctx.saveGState()
    p.ctx.clip(to: CGRect(x: boardOnRight ? 215 : 0, y: 0, width: 60, height: 570))
    p.ctx.drawLinearGradient(g, start: CGPoint(x: boardOnRight ? 215 : 275, y: 0), end: CGPoint(x: boardOnRight ? 275 : 215, y: 0), options: [])
    p.ctx.restoreGState()
}

private func shadowOnFloor(_ p: Pen, _ x: CGFloat, _ y: CGFloat, _ rx: CGFloat) {
    p.fill(Pen.ellipse(x, y, rx, rx * 0.17), RGB.ink.alpha(0.16))
}

/// A hanging lantern at (x, 0): a chain, a brass frame, a warm glass and a flame, with a faint glow behind it.
private func lantern(_ p: Pen, _ x: CGFloat) {
    let brass = RGB(0xB99C5C)
    radialGlow(p, x, 108, 78, RGB(0xFFE29A), 0.42)
    for y in stride(from: CGFloat(-6), to: 56, by: 11) {   // chain links
        let link = Pen.rect(x - 3.6, y, 7.2, 13, r: 3.6)
        p.stroke(link, brass.darker(0.2), width: 2.6)
    }
    solid(p, Pen.circle(x, 58, 6.5), brass, edge: 2.2)
    solid(p, Pen.poly([(x - 14, 78), (x + 14, 78), (x + 8, 62), (x - 8, 62)]), brass, edge: 2.4)       // cap
    let glass = Pen.rect(x - 18, 78, 36, 54, r: 5)
    p.shade(glass, RGB(0xF7DC92), outline: false, gloss: false)
    p.fill(Pen.ellipse(x, 104, 11, 18), RGB(0xFFF1BF).alpha(0.8))                                       // the lit middle
    let flame = Pen.blob([(x, 90), (x + 6.5, 104), (x + 4, 116), (x - 4, 116), (x - 6.5, 104)])
    p.shade(flame, RGB(0xF5A640), outline: false, gloss: false)
    p.fill(Pen.ellipse(x, 110, 2.8, 5), RGB(0xFFE08A))
    p.stroke(glass, softInk, width: 2.4)
    for dx in [-6.0, 6.0] as [CGFloat] { p.stroke(polyline([(x + dx, 78), (x + dx, 132)]), brass.darker(0.1), width: 2.4) }   // frame bars
    solid(p, Pen.rect(x - 21, 130, 42, 10, r: 4), brass, edge: 2.4)                                      // base
    solid(p, Pen.poly([(x - 8, 140), (x + 8, 140), (x, 150)]), brass, edge: 2)
}

private func catTree(_ p: Pen, _ cx: CGFloat) {
    let carpet = RGB(0xB8A596), sisal = RGB(0xD9C591), cushion = RGB(0xD9A6A0)
    shadowOnFloor(p, cx, 528, 100)
    // The post.
    let post = Pen.rect(cx - 17, 222, 34, 290, r: 6)
    solid(p, post, sisal)
    p.ctx.saveGState(); p.ctx.addPath(post); p.ctx.clip()
    for y in stride(from: CGFloat(226), to: 512, by: 11) { p.stroke(polyline([(cx - 20, y + 5), (cx + 20, y - 2)]), sisal.darker(0.22), width: 2.4) }
    p.ctx.restoreGState()
    // A little house under the middle platform.
    let house = Pen.rect(cx - 62, 372, 60, 76, r: 8)
    solid(p, house, carpet.lighter(0.1))
    p.fill(Pen.ellipse(cx - 32, 436, 17, 24), RGB.ink.alpha(0.3))
    p.shade(archPath(cx - 49, cx - 15, top: 390, spring: 410, bottom: 448), carpet.darker(0.35), outline: false, gloss: false)
    p.stroke(archPath(cx - 49, cx - 15, top: 390, spring: 410, bottom: 448), softInk, width: 2.2)
    // Platforms.
    solid(p, Pen.rect(cx - 82, 338, 164, 24, r: 10), carpet)
    p.fill(Pen.rect(cx - 74, 342, 148, 6, r: 3), RGB.white.alpha(0.16))
    solid(p, Pen.rect(cx - 74, 222, 148, 22, r: 10), carpet)
    // The bed on top: a cushion in a round rim.
    solid(p, Pen.ellipse(cx, 216, 50, 17), cushion.darker(0.08), edge: 2.4)
    p.fill(Pen.ellipse(cx, 217, 38, 11), cushion.darker(0.2))
    p.fill(Pen.ellipse(cx - 12, 211, 14, 3.4), RGB.white.alpha(0.18))
    // The base.
    solid(p, Pen.rect(cx - 96, 502, 192, 28, r: 11), carpet.darker(0.04))
    p.fill(Pen.rect(cx - 88, 506, 176, 6, r: 3), RGB.white.alpha(0.16))
    // A toy on a string from the middle platform.
    p.stroke(polyline([(cx + 62, 360), (cx + 62, 408)]), RGB(0x6B5A63), width: 2)
    solid(p, Pen.circle(cx + 62, 418, 11), RGB(0xE2A96F), edge: 2.2)
    p.stroke(polyline([(cx + 55, 414), (cx + 62, 410), (cx + 69, 414)]), RGB(0xC98650), width: 1.6)
    // The platform's feathered toy up top.
    p.stroke(polyline([(cx - 66, 236), (cx - 66, 262)]), RGB(0x6B5A63), width: 2)
    solid(p, Pen.leaf(cx - 66, 262, cx - 66, 292, width: 6), RGB(0x9FB7CF), edge: 1.8)
}

private func yarnBall(_ p: Pen, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat, _ c: RGB) {
    let ball = Pen.circle(x, y, r)
    p.shade(ball, c, outline: false, gloss: false)
    p.ctx.saveGState(); p.ctx.addPath(ball); p.ctx.clip()
    for (dx, dy, k) in [(-0.9, -0.5, 1.15), (-0.6, -0.9, 1.3), (0.8, 0.6, 1.0), (1.0, 0.3, 1.25)] as [(CGFloat, CGFloat, CGFloat)] {
        p.stroke(Pen.circle(x + dx * r, y + dy * r, r * k), c.darker(0.24), width: 2)
    }
    p.ctx.restoreGState()
    p.fill(Pen.ellipse(x - r * 0.3, y - r * 0.4, r * 0.3, r * 0.2), RGB.white.alpha(0.3))
    p.stroke(ball, softInk, width: 2.2)
}

private func basket(_ p: Pen, _ cx: CGFloat) {
    let wicker = RGB(0xD0AA72)
    shadowOnFloor(p, cx, 530, 70)
    // Inside, then the yarn, then the front of the basket.
    solid(p, Pen.ellipse(cx, 456, 53, 14), wicker.darker(0.32), edge: 2.2)
    p.stroke(polyline([(cx + 6, 452), (cx + 80, 530), (cx + 118, 536)]), RGB(0xD98E8E), width: 3)       // a strand trailing out
    yarnBall(p, cx - 24, 440, 22, RGB(0xD98E8E))
    yarnBall(p, cx + 20, 438, 20, RGB(0x82B7B2))
    yarnBall(p, cx - 2, 424, 17, RGB(0xDDBE6E))
    p.limb([(cx + 6, 438), (cx + 34, 396)], RGB(0xE9D1A4), width: 3, curved: false)                       // needles
    p.limb([(cx + 14, 440), (cx + 48, 408)], RGB(0xE9D1A4), width: 3, curved: false)
    p.shade(Pen.circle(cx + 35, 394, 4), RGB(0x82B7B2), outline: false, gloss: false)
    p.shade(Pen.circle(cx + 49, 406, 4), RGB(0xD98E8E), outline: false, gloss: false)
    let body = CGMutablePath()
    body.move(to: CGPoint(x: cx - 53, y: 456)); body.addLine(to: CGPoint(x: cx - 42, y: 512))
    body.addQuadCurve(to: CGPoint(x: cx + 42, y: 512), control: CGPoint(x: cx, y: 540))
    body.addLine(to: CGPoint(x: cx + 53, y: 456)); body.addQuadCurve(to: CGPoint(x: cx - 53, y: 456), control: CGPoint(x: cx, y: 474))
    solid(p, body, wicker)
    p.ctx.saveGState(); p.ctx.addPath(body); p.ctx.clip()
    for y in stride(from: CGFloat(466), to: 540, by: 11) { p.stroke(wavePathLocal(cx - 60, cx + 60, y, 3.2, 22), wicker.darker(0.2), width: 2) }
    for x in stride(from: cx - 44, to: cx + 46, by: 14) { p.stroke(polyline([(x, 466), (x + (x - cx) * 0.18, 534)]), wicker.darker(0.13), width: 1.6) }
    p.ctx.restoreGState()
    p.stroke(lowerHalf(cx, 456, 53, 14), wicker.lighter(0.12), width: 7)
    p.stroke(lowerHalf(cx, 456, 53, 14), softInk, width: 1.8)
}

private func wavePathLocal(_ x0: CGFloat, _ x1: CGFloat, _ y: CGFloat, _ amp: CGFloat, _ period: CGFloat) -> CGPath {
    let m = CGMutablePath()
    var x = x0
    m.move(to: CGPoint(x: x, y: y))
    while x < x1 { x += 3; m.addLine(to: CGPoint(x: x, y: y + amp * sin(2 * .pi * (x - x0) / period))) }
    return m
}

private func bookshelf(_ p: Pen, _ x0: CGFloat) {
    let frame = RGB(0xAF8A60), back = RGB(0x937656)
    let palette = [0xB87068, 0x7694AB, 0x93AA78, 0xCDAC6A, 0x9585AF, 0xC9936F, 0x6F9690].map { RGB(UInt32($0)) }
    let widths: [CGFloat] = [13, 17, 12, 19, 14, 11, 16, 15, 12, 18], heights: [CGFloat] = [58, 66, 52, 70, 60, 64, 56, 72]
    let x1 = x0 + 150
    let boards: [CGFloat] = [136, 231, 326, 421, 506]
    shadowOnFloor(p, (x0 + x1) / 2, 520, 82)
    p.fill(Pen.rect(x0, boards[0], 150, boards[4] + 10 - boards[0]), back)
    // A plant on top.
    let potX = x0 + 108
    for (dx, dy) in [(-16, -34), (0, -46), (16, -32), (-6, -22), (8, -22)] as [Pt] {
        solid(p, Pen.leaf(potX, boards[0] - 6, potX + dx, boards[0] + dy - 6, width: 7), RGB(0x8FAA74), edge: 1.8)
    }
    solid(p, Pen.poly([(potX - 14, boards[0] - 22), (potX + 14, boards[0] - 22), (potX + 10, boards[0]), (potX - 10, boards[0])]), RGB(0xC98A6A), edge: 2.2)
    for r in 0..<4 {
        let floorOfRow = boards[r + 1]
        var x = x0 + 13, i = r * 3
        while x < x1 - 13 {
            let w = widths[i % widths.count], h = heights[(i + r) % heights.count]
            if x + w > x1 - 12 { break }
            if r == 2 && i % 10 == 7 {   // a gap with a little jar
                solid(p, Pen.rect(x, floorOfRow - 30, 26, 30, r: 7), RGB(0xA9C4C7), edge: 2)
                x += 34; i += 1; continue
            }
            let color = palette[(i + r * 2) % palette.count]
            let book = Pen.rect(x, floorOfRow - h, w, h, r: 2.5)
            solid(p, book, color, edge: 2)
            p.fill(Pen.rect(x + 1, floorOfRow - h + 9, w - 2, 4, r: 1), color.lighter(0.4))
            p.fill(Pen.rect(x + 1, floorOfRow - 14, w - 2, 3, r: 1), color.lighter(0.4))
            x += w + 1.5; i += 1
        }
        if r == 1 {   // one book lying on the last row's end
            solid(p, Pen.rect(x1 - 52, floorOfRow - 66, 40, 14, r: 3), palette[4], edge: 2)
        }
    }
    for y in boards { solid(p, Pen.rect(x0 - 4, y, 158, 10, r: 3), frame, edge: 2.2) }
    solid(p, Pen.rect(x0 - 8, boards[0] - 2, 12, boards[4] + 12 - boards[0], r: 4), frame, edge: 2.2)
    solid(p, Pen.rect(x1 - 4, boards[0] - 2, 12, boards[4] + 12 - boards[0], r: 4), frame, edge: 2.2)
}

/// The left strip: a cat tree and a hanging lantern.
func sideLeftImage() -> Img {
    scene(sideW, sideH, opaque: true) { p in
        room(p, boardOnRight: true)
        lantern(p, 206)
        catTree(p, 112)
    }
}

/// The right strip: a bookshelf and a yarn basket.
func sideRightImage() -> Img {
    scene(sideW, sideH, opaque: true) { p in
        room(p, boardOnRight: false)
        bookshelf(p, 118)
        basket(p, 62)
    }
}

// MARK: - Captain Whiskers, the guide (64 px)

/// A friendly silver cat in a navy captain's coat and cap, bushy white brows, a brass spyglass under one paw.
func guideImage() -> Img {
    render(size: 64, inset: 1, outline: false, smooth: true) { p0 in
        var p = p0; p.line = 4.5
        let fur = RGB(0xB8C0CF), stripe = RGB(0x8F99AE), cream = RGB(0xFFF1DA), pink = RGB(0xF58BA0)
        let coat = RGB(0x35426F), gold = RGB(0xFFD54F), brass = RGB(0xC9A24E)
        // The spyglass first, behind the coat.
        p.limb([(70, 92), (87, 67)], brass, width: 7.5, curved: false)
        p.shade(Pen.circle(88, 65, 6.5), brass.lighter(0.15), gloss: false, lineWidth: 2.4)
        p.fill(Pen.circle(88, 65, 3.6), RGB(0x8FDDF2))
        // The coat, a shirt front, buttons and epaulettes.
        p.shade(Pen.blob([(20, 101), (24, 79), (37, 66), (50, 63), (63, 66), (76, 79), (80, 101)]), coat)
        p.shade(Pen.poly([(43, 67), (57, 67), (50, 82)]), cream, gloss: false, lineWidth: 2)
        for (bx, by) in [(41, 86), (59, 86), (41, 95), (59, 95)] as [Pt] { p.shade(Pen.circle(bx, by, 3.1), gold, gloss: false, lineWidth: 1.8) }
        for ex in [27.0, 73.0] as [CGFloat] {
            p.shade(Pen.ellipse(ex, 75, 8, 4.3), gold, gloss: false, lineWidth: 2.2)
            p.dots([(ex - 5, 80), (ex, 81), (ex + 5, 80)], r: 1.5, gold.darker(0.12))
        }
        p.shade(Pen.ellipse(70, 93, 6.6, 5), cream, gloss: false, lineWidth: 3)   // the paw on the spyglass
        // Ears, head, markings.
        for (pts, inner) in [([(22.0, 46.0), (19.0, 11.0), (44.0, 26.0)], [(26.0, 39.0), (25.0, 19.0), (38.0, 28.0)]),
                             ([(78.0, 46.0), (81.0, 11.0), (56.0, 26.0)], [(74.0, 39.0), (75.0, 19.0), (62.0, 28.0)])] as [([Pt], [Pt])] {
            p.shade(Pen.blob(pts), fur, gloss: false)
            p.fill(Pen.poly(inner), pink)
        }
        p.shade(Pen.blob([(50, 23), (67, 26), (76, 40), (75, 54), (65, 65), (50, 67), (35, 65), (25, 54), (24, 40), (33, 26)]), fur)
        for (a, b) in [((41.0, 27.0), (43.0, 35.0)), ((50.0, 25.5), (50.0, 34.0)), ((59.0, 27.0), (57.0, 35.0))] as [(Pt, Pt)] {
            p.stroke(polyline([a, b]), stripe, width: 2.8)
        }
        p.fill(Pen.circle(34.5, 54, 4.2), pink.alpha(0.45))
        p.fill(Pen.circle(65.5, 54, 4.2), pink.alpha(0.45))
        // Whiskers: long and white, with a soft edge so they read on any background.
        for (sx, side) in [(40.0, -1.0), (60.0, 1.0)] as [(CGFloat, CGFloat)] {
            for (dy, ey) in [(55.0, 50.0), (58.0, 58.0), (61.0, 66.0)] as [(CGFloat, CGFloat)] {
                let w = polyline([(sx, dy), (50 + side * 42, ey)])
                p.stroke(w, RGB.ink.alpha(0.6), width: 4)
                p.stroke(w, RGB.white, width: 2.1)
            }
        }
        p.fill(Pen.ellipse(45, 57, 6.2, 4.6), cream)
        p.fill(Pen.ellipse(55, 57, 6.2, 4.6), cream)
        p.shade(Pen.poly([(46.5, 52), (53.5, 52), (50, 55.5)]), pink, gloss: false, lineWidth: 1.8)
        let m = CGMutablePath()
        m.move(to: CGPoint(x: 44, y: 59)); m.addQuadCurve(to: CGPoint(x: 50, y: 59.5), control: CGPoint(x: 47, y: 64))
        m.addQuadCurve(to: CGPoint(x: 56, y: 59), control: CGPoint(x: 53, y: 64))
        p.stroke(m, width: 1.9)
        // Eyes, with bushy white brows above them.
        for x in [41.5, 58.5] as [CGFloat] {
            p.fill(Pen.ellipse(x, 46, 5.4, 6.6), .ink)
            p.fill(Pen.circle(x - 1.8, 43.2, 2.2), .white)
            p.fill(Pen.circle(x + 1.6, 49, 1.1), .white)
        }
        for (x, tilt) in [(40.5, -0.18), (59.5, 0.18)] as [(CGFloat, CGFloat)] {
            let brow = Pen.rotated(Pen.ellipse(x, 37.6, 5.6, 2.4), by: tilt, around: (x, 37.6))
            p.shade(brow, RGB.white, gloss: false, lineWidth: 1.8)
        }
        // The cap: a navy crown, a white band with gold braid, a dark peak and a gold badge.
        p.shade(Pen.blob([(34, 28), (34, 16), (39.5, 10), (50, 8.5), (60.5, 10), (66, 16), (66, 28)]), coat, lineWidth: 3.5)
        p.shade(Pen.rect(32.5, 22, 35, 8, r: 3.5), RGB(0xF4EEE0), gloss: false, lineWidth: 2.4)
        p.stroke(polyline([(34, 26), (66, 26)]), gold, width: 2)
        p.shade(Pen.blob([(32, 31), (50, 28.5), (68, 31), (65, 36), (50, 34.5), (35, 36)]), coat.darker(0.35), gloss: false, lineWidth: 3)
        p.shade(Pen.star(50, 16, points: 5, outer: 6.2, inner: 2.9), gold, gloss: false, lineWidth: 2)
    }
}

// MARK: - A preview of the whole top screen

/// A mock top screen at 2x (800 x 480): the strips laid out as fieldview.c does, with some pieces on the board, a cat
/// behind a window and a door (clipped to the wall slot), and a second copy under the night tint with mice.
func sceneryPreview(_ images: [String: Img]) -> Img {
    let w = 800, h = 480, gap = 10
    let ctx = CGContext(data: nil, width: w * 2 + gap, height: h, bitsPerComponent: 8, bytesPerRow: 0,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.setFillColor(RGB(0x201A30).cgColor); ctx.fill(CGRect(x: 0, y: 0, width: w * 2 + gap, height: h))
    ctx.translateBy(x: 0, y: CGFloat(h)); ctx.scaleBy(x: 1, y: -1)
    func blit(_ name: String, _ x: Int, _ y: Int) {
        let img = images[name]!
        ctx.saveGState()
        ctx.translateBy(x: CGFloat(x), y: CGFloat(y + img.h)); ctx.scaleBy(x: 1, y: -1)
        ctx.draw(cgImage(img), in: CGRect(x: 0, y: 0, width: img.w, height: img.h))
        ctx.restoreGState()
    }
    func draw(_ rig: RigSpec, atX x: CGFloat, y: CGFloat, scale: CGFloat = 1) {
        ctx.saveGState()
        ctx.translateBy(x: x, y: y); ctx.scaleBy(x: scale * 0.64, y: scale * 0.64)
        var pen = Pen(ctx: ctx); pen.line = 4.5
        for part in rig.parts where part.role != "EYES_SHUT" && part.role != "MUZZLE" && part.role != "PUFF" { part.draw(pen) }
        ctx.restoreGState()
    }
    let walls: [WallKind] = [.wall, .window, .wall, .door, .wall, .window, .wall]
    let behind: [Int: RigSpec] = [1: catRig(.launcher, 2), 3: catRig(.frost, 1), 5: catRig(.sentry, 3)]
    let board: [(Int, Int, RigSpec)] = [(0, 1, catRig(.sentry, 1)), (1, 3, catRig(.launcher, 2)), (2, 5, catRig(.lancer, 3)), (3, 0, catRig(.frost, 4)),
                                       (4, 2, rawTileRigs[0]), (0, 4, rawTileRigs[4]), (2, 1, catRig(.lancer, 1)), (3, 4, chestRigs[1]), (1, 6, rawTileRigs[2]), (4, 5, catRig(.sentry, 2))]
    for night in [false, true] {
        let ox = night ? w + gap : 0
        ctx.saveGState()
        ctx.clip(to: CGRect(x: ox, y: 0, width: w, height: h))
        let shoreY = (22 + 5 * 32) * 2
        for y in stride(from: shoreY, to: h, by: 64) { for x in stride(from: 0, to: w, by: 64) { blit("field_sea_0", ox + x, y) } }
        blit("field_side_0", ox, 0); blit("field_side_1", ox + 624, 0)
        for r in 0..<5 { for c in 0..<7 { blit("field_rug_\((r + c) & 1)", ox + 176 + c * 64, 44 + r * 64) } }
        for (r, c, rig) in board { draw(rig, atX: CGFloat(ox + 176 + c * 64), y: CGFloat(44 + r * 64)) }
        for c in 0..<7 {
            if let rig = behind[c] {
                ctx.saveGState(); ctx.clip(to: CGRect(x: ox + 176 + c * 64, y: 0, width: 64, height: 44))
                draw(rig, atX: CGFloat(ox + 176 + c * 64), y: 0)
                ctx.restoreGState()
            }
            let k = walls[c] == .wall ? 0 : walls[c] == .window ? 1 : 2
            blit("field_wall_\(k)", ox + 176 + c * 64, 0)
            blit("field_shore", ox + 176 + c * 64, shoreY)
        }
        if night {
            let mice: [(Int, Int, RigSpec)] = [(1, 300, mouseRig()), (3, 220, shrewRig()), (4, 330, ratRig()), (5, 160, mouseRig()), (2, 410, ratKingRig())]
            for (c, y, rig) in mice { draw(rig, atX: CGFloat(ox + 176 + c * 64 + 32 - 40), y: CGFloat(y - 40)) }
            ctx.setFillColor(CGColor(srgbRed: 40 / 255, green: 50 / 255, blue: 120 / 255, alpha: 90 / 255))
            ctx.fill(CGRect(x: ox, y: 0, width: w, height: h))
        }
        ctx.restoreGState()
    }
    let data = ctx.data!.assumingMemoryBound(to: UInt8.self)
    let outW = w * 2 + gap
    var out = Img(w: outW, h: h)
    let rowBytes = ctx.bytesPerRow
    for y in 0..<h { for x in 0..<outW {
        let i = y * rowBytes + x * 4
        out[x, y] = Px(r: data[i], g: data[i + 1], b: data[i + 2], a: 255)
    } }
    return out
}
