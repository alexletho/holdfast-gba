// The board's other pieces, drawn from scratch for the 3DS and split into parts for the puppet system (see
// Rig.swift): the raw tiles (yarn, catnip, feather, ice cube, coin) and the four chests. Design space: 100 units per board cell.
import CoreGraphics
import Foundation
import HoldfastCore
import HoldfastArt

// MARK: - Yarn (the Tower Cat's raw tile)

private let yarnRed = RGB(0xEE6A45)

func yarnRig() -> RigSpec {
    var parts: [PartSpec] = []
    parts.append(PartSpec(name: "shadow", role: "SHADOW", parent: nil, pivot: (50, 86)) { p in
        p.fill(Pen.ellipse(50, 86, 29, 6.5), RGB.ink.alpha(0.22))
    })
    parts.append(PartSpec(name: "thread", role: "THREAD", parent: "ball", pivot: (30, 72)) { p in
        let m = CGMutablePath()
        m.move(to: CGPoint(x: 31, y: 71)); m.addCurve(to: CGPoint(x: 13, y: 90), control1: CGPoint(x: 18, y: 74), control2: CGPoint(x: 6, y: 84))
        m.addQuadCurve(to: CGPoint(x: 27, y: 92), control: CGPoint(x: 21, y: 97))
        p.stroke(m, .ink, width: 6.5)
        p.stroke(m, yarnRed.darker(0.08), width: 3.4)
    })
    parts.append(PartSpec(name: "ball", role: "BALL", parent: nil, pivot: (50, 85)) { p in
        // Knitting needles behind the ball.
        p.limb([(40, 58), (82, 14)], RGB(0xE8C48A), width: 3.2, curved: false)
        p.limb([(46, 60), (90, 26)], RGB(0xE8C48A), width: 3.2, curved: false)
        p.shade(Pen.circle(83, 13, 4), RGB(0x6FC3E8), gloss: false, lineWidth: 2.2)
        p.shade(Pen.circle(91, 25, 4), RGB(0x6FC3E8), gloss: false, lineWidth: 2.2)
        let ball = Pen.circle(50, 54, 31)
        p.shade(ball, yarnRed, outline: false)
        p.ctx.saveGState(); p.ctx.addPath(ball); p.ctx.clip()
        for (cx, cy, r) in [(20.0, 40.0, 34.0), (24.0, 46.0, 40.0), (82.0, 72.0, 30.0), (86.0, 66.0, 38.0), (50.0, 100.0, 34.0)] as [(CGFloat, CGFloat, CGFloat)] {
            p.stroke(Pen.circle(cx, cy, r), yarnRed.darker(0.28), width: 2.6)
        }
        p.ctx.restoreGState()
        p.fill(Pen.ellipse(40, 40, 9, 5.5), RGB.white.alpha(0.35))
        p.stroke(ball, width: 4.5)
    })
    return RigSpec(name: "yarn", pxPerUnit: 0.64, parts: parts)
}

// MARK: - Catnip (the Gun Cat's raw tile): a sprig whose leaves sway

private let catnipGreen = RGB(0x5FC24E)

private func leafPart(_ name: String, _ from: (CGFloat, CGFloat), _ to: (CGFloat, CGFloat), _ width: CGFloat, _ tint: CGFloat) -> PartSpec {
    PartSpec(name: name, role: "LEAF", parent: "stem", pivot: from) { p in
        p.shade(Pen.leaf(from.0, from.1, to.0, to.1, width: width), catnipGreen.lighter(tint))
        // A vein down the middle.
        let mid = ((from.0 + to.0) / 2, (from.1 + to.1) / 2)
        p.limb([from, mid, (from.0 + (to.0 - from.0) * 0.8, from.1 + (to.1 - from.1) * 0.8)], catnipGreen.darker(0.3), width: 1.6, curved: false)
    }
}

func catnipRig() -> RigSpec {
    var parts: [PartSpec] = []
    parts.append(PartSpec(name: "shadow", role: "SHADOW", parent: nil, pivot: (50, 92)) { p in
        p.fill(Pen.ellipse(50, 93, 22, 5), RGB.ink.alpha(0.2))
    })
    parts.append(PartSpec(name: "stem", role: "BODY", parent: nil, pivot: (50, 92)) { p in
        p.limb([(50, 92), (50, 70), (50, 50)], catnipGreen.darker(0.2), width: 5)
    })
    parts.append(leafPart("leaf_l", (50, 60), (16, 40), 14, 0))
    parts.append(leafPart("leaf_r", (50, 60), (84, 40), 14, 0.1))
    parts.append(leafPart("leaf_t", (50, 52), (50, 8), 15, 0.2))
    return RigSpec(name: "catnip", pxPerUnit: 0.64, parts: parts)
}

// MARK: - Feather (the Archer Cat's raw tile): sways around its quill

func featherRig() -> RigSpec {
    let f = RGB(0x9C86F5)
    let parts = [PartSpec(name: "feather", role: "BODY", parent: nil, pivot: (28, 94)) { p in
        p.shade(Pen.leaf(30, 90, 72, 10, width: 22), f)
        p.limb([(26, 96), (50, 52), (72, 12)], f.darker(0.35), width: 3)
        p.stroke(Pen.poly([(40, 60), (30, 52)]), RGB.white.alpha(0.6), width: 3)
        p.stroke(Pen.poly([(56, 38), (48, 30)]), RGB.white.alpha(0.6), width: 3)
        p.stroke(Pen.poly([(48, 70), (40, 80)]), f.darker(0.2), width: 2.2)
    }]
    return RigSpec(name: "feather", pxPerUnit: 0.64, parts: parts)
}

// MARK: - Ice cube (the Ice Cat's raw tile): a shine glints across it

func iceCubeRig() -> RigSpec {
    let ice = RGB(0x7FD6F7)
    var parts: [PartSpec] = []
    parts.append(PartSpec(name: "shadow", role: "SHADOW", parent: nil, pivot: (50, 88)) { p in
        p.fill(Pen.ellipse(50, 88, 30, 6), RGB.ink.alpha(0.22))
    })
    parts.append(PartSpec(name: "cube", role: "BODY", parent: nil, pivot: (50, 86)) { p in
        p.shade(Pen.rect(18, 22, 64, 62, r: 14), ice)
        p.fill(Pen.rect(26, 30, 20, 10, r: 5), RGB.white.alpha(0.75))
        p.fill(Pen.rect(26, 44, 8, 22, r: 4), RGB.white.alpha(0.5))
        p.fill(Pen.circle(62, 62, 4), RGB.white.alpha(0.5))   // a bubble frozen in
        p.fill(Pen.circle(70, 52, 2.4), RGB.white.alpha(0.5))
    })
    parts.append(PartSpec(name: "glint", role: "GLINT", parent: "cube", pivot: (68, 34)) { p in
        p.shade(Pen.star(68, 34, points: 4, outer: 12, inner: 4, rotation: 0), RGB.white, gloss: false, lineWidth: 1.8)
    })
    return RigSpec(name: "icecube", pxPerUnit: 0.64, parts: parts)
}

// MARK: - Coin (the chests' raw tile): turns on its edge

private let coinGold = RGB(0xFFD54F)

func coinRig() -> RigSpec {
    var parts: [PartSpec] = []
    parts.append(PartSpec(name: "shadow", role: "SHADOW", parent: nil, pivot: (50, 88)) { p in
        p.fill(Pen.ellipse(50, 88, 28, 6), RGB.ink.alpha(0.22))
    })
    parts.append(PartSpec(name: "coin", role: "ITEM", parent: nil, pivot: (50, 50)) { p in
        p.shade(Pen.circle(50, 50, 34), coinGold)
        p.stroke(Pen.circle(50, 50, 25), coinGold.darker(0.3), width: 3)
        p.fill(Pen.ellipse(50, 58, 10, 8), coinGold.darker(0.35))   // a paw print
        for (x, y) in [(37.0, 44.0), (45.0, 38.0), (55.0, 38.0), (63.0, 44.0)] as [(CGFloat, CGFloat)] {
            p.fill(Pen.circle(x, y, 4.2), coinGold.darker(0.35))
        }
    })
    return RigSpec(name: "coin", pxPerUnit: 0.64, parts: parts)
}

// MARK: - Chests I-IV: not cats, a chest on a gold card
// Wooden (I): planks, iron corners. Iron-banded (II): bands, rivets and a lock plate. Silver (III): silver with a
// gold lock. Gold (IV): gold with gems and a glow. The lid turns around its hinge, the lid's lower left corner.

private let ironGrey = RGB(0x6B7280), silver = RGB(0xC8D0E0), bandSilver = RGB(0x8E97AC), bandGold = RGB(0xD98A1E)

private func chestBody(_ tier: Int) -> RGB { [RGB(0), RGB(0xB5773E), RGB(0xA86B3C), silver, RGB(0xFFD54F)][tier] }
private func chestBand(_ tier: Int) -> RGB { [RGB(0), RGB(0x7A4A23), bandSilver, bandSilver, bandGold][tier] }

/// The lid's outline: a dome from the hinge (22, 56) across to (78, 56).
private func lidPath() -> CGPath {
    let m = CGMutablePath()
    m.move(to: CGPoint(x: 22, y: 56)); m.addLine(to: CGPoint(x: 22, y: 47))
    m.addQuadCurve(to: CGPoint(x: 34, y: 38), control: CGPoint(x: 22, y: 38))
    m.addLine(to: CGPoint(x: 66, y: 38))
    m.addQuadCurve(to: CGPoint(x: 78, y: 47), control: CGPoint(x: 78, y: 38))
    m.addLine(to: CGPoint(x: 78, y: 56)); m.closeSubpath()
    return m
}

private func gem(_ p: Pen, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat, _ c: RGB) {
    p.shade(Pen.circle(x, y, r), c, gloss: true, lineWidth: 2)
}

/// What a tier lays over the lid or over the box front (`lid`): planks and iron corners (I), bands and rivets (II-IV).
private func chestTrim(_ p: Pen, _ tier: Int, lid: Bool) {
    let top: CGFloat = lid ? 36 : 56, h: CGFloat = lid ? 20 : 28, band = chestBand(tier)
    if tier == 1 {
        for x in [36.0, 50.0, 64.0] as [CGFloat] { p.stroke(Pen.poly([(x, lid ? 40 : 59), (x, lid ? 55 : 81)]), band.alpha(0.7), width: 2) }
        for x in [22.0, 69.0] as [CGFloat] { p.shade(Pen.rect(x, top, 9, h, r: 2), ironGrey, gloss: false, lineWidth: 2.4) }   // iron corners
        for x in [26.5, 73.5] as [CGFloat] {
            p.fill(Pen.circle(x, top + 4.5, 1.4), RGB.white.alpha(0.6)); p.fill(Pen.circle(x, top + h - 4.5, 1.4), RGB.white.alpha(0.6))
        }
    } else {
        for x in [31.0, 60.0] as [CGFloat] {
            p.shade(Pen.rect(x, top, 9, h, r: 1.5), band, gloss: false, lineWidth: 2.4)
            p.fill(Pen.circle(x + 4.5, top + 5, 1.5), RGB.white.alpha(0.7))
            p.fill(Pen.circle(x + 4.5, top + h - 5, 1.5), RGB.white.alpha(0.7))
        }
    }
}

func chestRig(_ tier: Int) -> RigSpec {
    precondition((1...4).contains(tier), "chest levels are 1...4")
    var parts: [PartSpec] = []
    let body = chestBody(tier), band = chestBand(tier)
    if tier >= 4 {
        parts.append(PartSpec(name: "glow", role: "GLOW", parent: nil, pivot: (50, 50)) { p in radialGlow(p, 50, 50, 66, coinGold, 0.75) })
    }
    parts.append(PartSpec(name: "card", role: "CARD", parent: nil, pivot: (50, 96)) { p in card(.cache, tier, p) })
    parts.append(PartSpec(name: "body", role: "BODY", parent: nil, pivot: (50, 84)) { p in
        // The inside, seen once the lid is open: dark, with coins heaped in it.
        p.shade(Pen.rect(24, 49, 52, 12, r: 3), RGB(0x3A2A24), gloss: false, lineWidth: 3)
        for (x, y, r) in [(35.0, 54.0, 5.0), (50.0, 51.5, 5.5), (64.0, 54.0, 5.0)] as [(CGFloat, CGFloat, CGFloat)] {
            p.shade(Pen.circle(x, y, r), coinGold, gloss: false, lineWidth: 2)
        }
        p.shade(Pen.rect(22, 56, 56, 28, r: 5), body.darker(0.05))
        chestTrim(p, tier, lid: false)
        if tier == 1 { p.shade(Pen.rect(45, 60, 10, 12, r: 3), band.lighter(0.3), gloss: false, lineWidth: 2.2) }   // latch
        else {   // lock plate
            p.shade(Pen.rect(43, 60, 14, 15, r: 3.5), tier >= 3 ? coinGold : band.lighter(0.3), gloss: false, lineWidth: 2.4)
            p.fill(Pen.circle(50, 66, 2.2), .ink)
            p.fill(Pen.poly([(49, 67), (51, 67), (51.6, 72), (48.4, 72)]), .ink)
        }
        if tier == 4 { gem(p, 35.5, 70, 4.6, RGB(0xE8414E)); gem(p, 64.5, 70, 4.6, RGB(0x4CC3F0)) }
    })
    parts.append(PartSpec(name: "lid", role: "LID", parent: "body", pivot: (22, 56)) { p in
        let lid = lidPath()
        p.shade(lid, body.lighter(0.06), outline: false)
        p.ctx.saveGState(); p.ctx.addPath(lid); p.ctx.clip()
        chestTrim(p, tier, lid: true)
        if tier >= 3 { p.fill(Pen.ellipse(50, 40, 22, 2.4), RGB.white.alpha(0.45)) }   // a shine along the top
        p.ctx.restoreGState()
        if tier == 4 { gem(p, 50, 45, 5.2, RGB(0x9B5CF0)) }
        p.stroke(lid, width: 4.5)
    })
    parts.append(PartSpec(name: "glint", role: "GLINT", parent: "body", pivot: (33, 43)) { p in
        p.shade(Pen.star(33, 43, points: 4, outer: 10, inner: 3.4, rotation: 0), RGB.white, gloss: false, lineWidth: 1.8)
    })
    parts += levelParts(tier, parent: "card")
    return RigSpec(name: "chest\(tier)", pxPerUnit: 0.64, parts: parts)
}

/// The chests (levels I-IV) and the raw tiles drawn here, the Yarn included.
let chestRigs: [RigSpec] = (1...4).map { chestRig($0) }
let rawTileRigs: [RigSpec] = [yarnRig(), catnipRig(), featherRig(), iceCubeRig(), coinRig()]
