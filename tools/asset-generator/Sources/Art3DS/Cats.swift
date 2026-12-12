// The cats, drawn from scratch for the 3DS and split into parts for the puppet system (see Rig.swift). Every family
// is the same big-headed cat (one body, head, eyes, ears, tail and paws) on its family-coloured card; a family
// brings its fur and markings, its prop and its level II-IV accessories: II a scarf, III headgear, IV gold trim,
// a gold prop and a glow. Design space: 100 units per board cell.
import CoreGraphics
import Foundation
import HoldfastCore
import HoldfastArt

/// Draws with the context moved by (dx, dy) design units.
func shifted(_ p: Pen, _ dx: CGFloat, _ dy: CGFloat, _ body: () -> Void) {
    p.ctx.saveGState(); p.ctx.translateBy(x: dx, y: dy); body(); p.ctx.restoreGState()
}

/// Draws with the context turned by `angle` (radians, clockwise on screen) around (cx, cy).
func turned(_ p: Pen, _ angle: CGFloat, around c: (CGFloat, CGFloat), _ body: () -> Void) {
    p.ctx.saveGState(); p.ctx.translateBy(x: c.0, y: c.1); p.ctx.rotate(by: angle); p.ctx.translateBy(x: -c.0, y: -c.1)
    body(); p.ctx.restoreGState()
}

/// Where (x, y) lands when turned by `angle` around c.
func turnedPoint(_ x: CGFloat, _ y: CGFloat, _ angle: CGFloat, around c: (CGFloat, CGFloat)) -> (CGFloat, CGFloat) {
    let dx = x - c.0, dy = y - c.1
    return (c.0 + dx * cos(angle) - dy * sin(angle), c.1 + dx * sin(angle) + dy * cos(angle))
}

func radialGlow(_ p: Pen, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat, _ c: RGB, _ a: CGFloat) {
    let g = CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB), colors: [c.alpha(a).cgColor, c.alpha(0).cgColor] as CFArray, locations: [0, 1])!
    p.ctx.drawRadialGradient(g, startCenter: CGPoint(x: x, y: y), startRadius: 0, endCenter: CGPoint(x: x, y: y), endRadius: r, options: [])
}

private func line(_ p: Pen, _ x0: CGFloat, _ y0: CGFloat, _ x1: CGFloat, _ y1: CGFloat, _ c: RGB, _ w: CGFloat) {
    let m = CGMutablePath(); m.move(to: CGPoint(x: x0, y: y0)); m.addLine(to: CGPoint(x: x1, y: y1))
    p.stroke(m, c, width: w)
}

private let cream = RGB(0xFFF1DA), pink = RGB(0xF58BA0), gold = RGB(0xFFD54F)

// MARK: - The shared cat

/// The cat sits 5 units higher than its drawing coordinates, so its paws clear the level stars.
private let catDY: CGFloat = -5

private func catPart(_ name: String, _ role: String, _ parent: String?, _ pivot: (CGFloat, CGFloat), _ draw: @escaping (Pen) -> Void) -> PartSpec {
    PartSpec(name: name, role: role, parent: parent, pivot: (pivot.0, pivot.1 + catDY)) { p in shifted(p, 0, catDY) { draw(p) } }
}

func card(_ kind: Kind, _ tier: Int, _ p: Pen) {
    let fam = ArtPalette.family(kind)
    let fill: [CGFloat] = [0, 0.72, 0.5, 0.28, 0.1]
    p.shade(Pen.rect(4, 4, 92, 92, r: 16), fam.lighter(fill[tier]), gloss: tier >= 3, lineWidth: 5)
    let edge = tier == 1 ? fam.lighter(0.35) : tier == 2 ? fam : fam.darker(0.25)
    p.stroke(Pen.rect(9, 9, 82, 82, r: 12), edge, width: tier >= 3 ? 7 : 5)
    if tier >= 4 { p.stroke(Pen.rect(13, 13, 74, 74, r: 9), gold, width: 3) }   // gold inner trim
    p.ctx.saveGState(); p.ctx.translateBy(x: 68, y: 4); p.ctx.scaleBy(x: 0.28, y: 0.28)
    CatArt.badge(kind, p)
    p.ctx.restoreGState()
    p.fill(Pen.ellipse(50, 84, 25, 5.5), RGB.ink.alpha(0.2))   // the cat's shadow
}

/// The level mark: a dark tag across the bottom of the card with one bright star per level, drawn over the cat so the
/// level reads at a glance (the stars used to sit behind the cat's paws). Star i of `tier` is centred at starX(tier, i).
let starStep: CGFloat = 17, starY: CGFloat = 84
func starX(_ tier: Int, _ i: Int) -> CGFloat { 50 + CGFloat(i) * starStep - CGFloat(tier - 1) * starStep / 2 }
func levelTag(_ tier: Int, _ p: Pen) {
    let w = CGFloat(tier - 1) * starStep + 22
    p.fill(Pen.rect(50 - w / 2, starY - 10, w, 20, r: 10), RGB.ink.alpha(0.78))
}
func star(_ tier: Int, _ i: Int, _ p: Pen) {
    p.shade(Pen.star(starX(tier, i), starY, points: 4, outer: 9.5, inner: 4, rotation: 0), (tier == 1 ? RGB.white : ArtPalette.tier(tier).lighter(0.45)),
            gloss: false, lineWidth: 2.4)
}
/// The tag and its stars as rig parts, appended after the body so they draw on top. `parent` is the card (or nil).
func levelParts(_ tier: Int, parent: String?) -> [PartSpec] {
    var parts = [PartSpec(name: "tag", role: "NONE", parent: parent, pivot: (50, starY)) { p in levelTag(tier, p) }]
    for i in 0..<tier {
        parts.append(PartSpec(name: "star\(i + 1)", role: "STAR\(i + 1)", parent: parent, pivot: (starX(tier, i), starY)) { p in star(tier, i, p) })
    }
    return parts
}

/// One arm: it hangs from its shoulder (the first point, its pivot) to the paw.
private struct Arm { let pts: [(CGFloat, CGFloat)]; let paw: (CGFloat, CGFloat) }

/// What one family brings to the shared cat.
private struct CatFamily {
    let name: String                     // rig names are "<name><tier>"
    let kind: Kind
    let fur, stripe: RGB
    let tail: (pivot: (CGFloat, CGFloat), draw: (Pen) -> Void)
    let bodyMarks: (Pen) -> Void         // over the body and its pale belly
    let headMarks: (Pen) -> Void         // over the head, under the blush and muzzle
    let arms: (left: Arm, right: Arm)
    let held: (Int) -> [PartSpec]        // by tier: in front of the body, behind the paws (a prop held in them)
    let front: (Int) -> [PartSpec]       // by tier: last, in front of everything (scarf, headgear, effects)
    var sleepy = false                   // half-closed eyes (the Iceberg Cat)
}

private func catRig(_ f: CatFamily, _ tier: Int) -> RigSpec {
    var parts: [PartSpec] = []
    if tier >= 4 {
        parts.append(PartSpec(name: "glow", role: "GLOW", parent: nil, pivot: (50, 50)) { p in radialGlow(p, 50, 50, 66, gold, 0.75) })
    }
    parts.append(PartSpec(name: "card", role: "CARD", parent: nil, pivot: (50, 96)) { p in card(f.kind, tier, p) })
    parts += catBody(f, tier)
    parts += levelParts(tier, parent: "card")
    return RigSpec(name: "\(f.name)\(tier)", pxPerUnit: 0.64, parts: parts)
}

/// The cat itself, tail to headgear: shared by the carded cats and the Iceberg Cat.
private func catBody(_ f: CatFamily, _ tier: Int) -> [PartSpec] {
    var parts: [PartSpec] = []
    parts.append(catPart("tail", "TAIL", "body", f.tail.pivot, f.tail.draw))
    parts.append(catPart("body", "BODY", nil, (50, 88)) { p in
        p.shade(Pen.blob([(30, 90), (27, 74), (35, 61), (50, 57), (65, 61), (73, 74), (70, 90)]), f.fur)
        p.fill(Pen.ellipse(50, 78, 11, 9.5), cream)
        f.bodyMarks(p)
    })
    parts += f.held(tier)
    for (side, arm) in [("l", f.arms.left), ("r", f.arms.right)] {
        parts.append(catPart("arm_\(side)", side == "l" ? "PAW_L" : "PAW_R", "body", arm.pts[0]) { p in
            p.limb(arm.pts, f.fur, width: 8)
            p.shade(Pen.ellipse(arm.paw.0, arm.paw.1, 6.2, 4.6), cream, gloss: false, lineWidth: 3)
        })
    }
    for (side, pts, inner, pivot) in [("l", [(27.0, 40.0), (29.0, 17.0), (45.0, 27.0)], [(31.0, 35.0), (32.0, 23.0), (40.5, 28.5)], (36.0, 33.0)),
                                      ("r", [(73.0, 40.0), (71.0, 17.0), (55.0, 27.0)], [(69.0, 35.0), (68.0, 23.0), (59.5, 28.5)], (64.0, 33.0))]
        as [(String, [(CGFloat, CGFloat)], [(CGFloat, CGFloat)], (CGFloat, CGFloat))] {
        parts.append(catPart("ear_\(side)", side == "l" ? "EAR_L" : "EAR_R", "head", pivot) { p in
            p.shade(Pen.blob(pts), f.fur, gloss: false)
            p.fill(Pen.poly(inner), pink)
        })
    }
    parts.append(catPart("head", "HEAD", "body", (50, 64)) { p in
        p.shade(Pen.blob([(50, 23), (67, 26), (76, 40), (75, 54), (65, 65), (50, 67), (35, 65), (25, 54), (24, 40), (33, 26)]), f.fur)
        f.headMarks(p)
        p.fill(Pen.circle(34.5, 54, 4.2), pink.alpha(0.45))
        p.fill(Pen.circle(65.5, 54, 4.2), pink.alpha(0.45))
        p.fill(Pen.ellipse(45, 57, 6.2, 4.6), cream)
        p.fill(Pen.ellipse(55, 57, 6.2, 4.6), cream)
        p.shade(Pen.poly([(46.5, 52), (53.5, 52), (50, 55.5)]), pink, gloss: false, lineWidth: 1.8)
        let m = CGMutablePath()
        m.move(to: CGPoint(x: 45.5, y: 57.5)); m.addQuadCurve(to: CGPoint(x: 50, y: 57.5), control: CGPoint(x: 47.7, y: 60.5))
        m.addQuadCurve(to: CGPoint(x: 54.5, y: 57.5), control: CGPoint(x: 52.3, y: 60.5))
        p.stroke(m, width: 1.8)
    })
    parts.append(catPart("eyes", "EYES", "head", (50, 45)) { p in
        for x in [41.5, 58.5] as [CGFloat] {
            if f.sleepy {   // big round eyes under a soft domed lid, a large shine
                let lidY: (CGFloat) -> CGFloat = { _ in 40.4 }   // level: tilted either way reads sad or cross
                p.fill(Pen.ellipse(x, 45.5, 5.8, 6.8), .ink)
                p.fill(Pen.circle(x - 1.9, 45.4, 2.7), .white)
                p.fill(Pen.circle(x + 1.8, 49.2, 1.2), .white)
                p.ctx.saveGState(); p.ctx.addPath(Pen.ellipse(x, 45.5, 5.8, 6.8)); p.ctx.clip()
                p.fill(Pen.poly([(x - 8, lidY(x - 8)), (x + 8, lidY(x + 8)), (x + 8, 30), (x - 8, 30)]), f.fur)
                p.ctx.restoreGState()
                let lid = CGMutablePath(); lid.move(to: CGPoint(x: x - 6, y: lidY(x - 6))); lid.addQuadCurve(to: CGPoint(x: x + 6, y: lidY(x + 6)), control: CGPoint(x: x, y: 38.6))
                p.stroke(lid, width: 1.8)
                continue
            }
            p.fill(Pen.ellipse(x, 45, 5.4, 6.6), .ink)
            p.fill(Pen.circle(x - 1.8, 42.2, 2.2), .white)
            p.fill(Pen.circle(x + 1.6, 48, 1.1), .white)
        }
    })
    parts.append(catPart("eyes_shut", "EYES_SHUT", "head", (50, 45)) { p in
        for x in [41.5, 58.5] as [CGFloat] {
            let m = CGMutablePath(); m.move(to: CGPoint(x: x - 5.5, y: 45.5)); m.addQuadCurve(to: CGPoint(x: x + 5.5, y: 45.5), control: CGPoint(x: x, y: 49.5))
            p.stroke(m, width: 3)
        }
    })
    parts += f.front(tier)
    return parts
}

/// The cat of family `kind` at level `tier` (1...4).
func catRig(_ kind: Kind, _ tier: Int) -> RigSpec {
    precondition((1...4).contains(tier), "cat levels are 1...4")
    switch kind {
    case .sentry: return catRig(towerCat, tier)
    case .launcher: return catRig(gunCat, tier)
    case .lancer: return catRig(archerCat, tier)
    case .frost: return catRig(iceCat, tier)
    default: fatalError("no cat drawn yet for \(kind)")
    }
}

/// The families drawn so far.
let catKinds: [Kind] = [.sentry, .launcher, .lancer, .frost]

// MARK: - Tower Cat: an orange cat; a scarf, a castle-turret hat, a gold turret

private let towerFur = RGB(0xF7A048), towerDark = RGB(0xD06A26)

private func scarfColor(_ tier: Int) -> RGB { [RGB(0xE2453C), RGB(0xE2453C), RGB(0xE2453C), RGB(0x3F7FE0), RGB(0x8E5BE8)][tier] }

private func turret(_ gold: Bool, _ p: Pen) {
    let stone = gold ? RGB(0xFFCB45) : RGB(0xB9B3CB)
    p.limb([(50, 16), (50, 4)], RGB(0x8A6A4A), width: 1.6, curved: false)                  // flag pole
    p.shade(Pen.poly([(51, 4), (62, 7.5), (51, 11)]), gold ? RGB(0x9B5CF0) : towerDark, gloss: false, lineWidth: 2.5)
    let t = Pen.poly([(38, 33), (38, 15), (43, 15), (43, 19), (47.5, 19), (47.5, 15), (52.5, 15), (52.5, 19), (57, 19), (57, 15), (62, 15), (62, 33)])
    p.shade(t, stone, lineWidth: 3.5)
    for (x0, x1, y) in [(39.5, 60.5, 24.0), (39.5, 60.5, 29.0)] as [(CGFloat, CGFloat, CGFloat)] {
        let m = CGMutablePath(); m.move(to: CGPoint(x: x0, y: y)); m.addLine(to: CGPoint(x: x1, y: y))
        p.stroke(m, stone.darker(0.3), width: 1.5)
    }
    if gold {
        p.shade(Pen.circle(50, 26.5, 3.6), RGB(0xB86BFF), gloss: true, lineWidth: 2)
    } else {
        let m = CGMutablePath(); m.move(to: CGPoint(x: 50, y: 24)); m.addLine(to: CGPoint(x: 50, y: 29))
        p.stroke(m, stone.darker(0.3), width: 1.5)
    }
    p.shade(Pen.ellipse(50, 33, 14, 3.2), stone.darker(0.2), gloss: false, lineWidth: 3)
}

private let towerCat = CatFamily(
    name: "tower", kind: .sentry, fur: towerFur, stripe: towerDark,
    tail: ((66, 84), { p in
        p.limb([(64, 84), (88, 86), (85, 64)], towerFur, width: 9)
        p.shade(Pen.circle(85, 63, 5.2), towerDark, gloss: false, lineWidth: 3)
    }),
    bodyMarks: { p in
        for (x0, y0, x1, y1) in [(30.5, 72, 36, 70.5), (30, 78, 35.5, 77), (69.5, 72, 64, 70.5), (70, 78, 64.5, 77)] as [(CGFloat, CGFloat, CGFloat, CGFloat)] {
            line(p, x0, y0, x1, y1, towerDark, 3)
        }
    },
    headMarks: { p in
        for (x0, y0, x1, y1) in [(50, 27, 50, 33.5), (44, 28.5, 45, 33.5), (56, 28.5, 55, 33.5)] as [(CGFloat, CGFloat, CGFloat, CGFloat)] {
            line(p, x0, y0, x1, y1, towerDark, 3)
        }
    },
    arms: (Arm(pts: [(39, 70), (37, 79), (39, 86)], paw: (39, 88)), Arm(pts: [(61, 70), (63, 79), (61, 86)], paw: (61, 88))),
    held: { _ in [] },
    front: { tier in
        var parts: [PartSpec] = []
        if tier >= 2 {   // in front of the chin
            parts.append(catPart("scarf", "SCARF", "body", (50, 67)) { p in
                let c = scarfColor(tier)
                p.shade(Pen.poly([(57, 69), (66, 80), (60, 82.5), (53, 71)]), c.darker(0.12), gloss: false, lineWidth: 3)
                p.shade(Pen.rect(33, 62.5, 34, 8.5, r: 4.25), c, lineWidth: 3.5)
                if tier >= 4 { p.dots([(40, 66.75), (50, 66.75), (60, 66.75)], r: 1.6, gold) }
            })
        }
        if tier >= 3 {
            parts.append(catPart("hat", "HAT", "head", (50, 33)) { p in shifted(p, 0, 2.5) { turret(tier >= 4, p) } })
        }
        return parts
    })

// MARK: - Gun Cat: a grey tabby in a green cap with a cork popgun; a cork bandolier, goggles, a gold popgun

private let gunFur = RGB(0xCFCAC4), gunStripe = RGB(0x6E6878)
private let capGreen = RGB(0x2F8F3F), cork = RGB(0xD9A35E), leather = RGB(0x8B5A3C), brass = RGB(0xC8963E)

/// The popgun rests tilted up a little, turning around its grip (under the right paw).
private let grip: (CGFloat, CGFloat) = (53, 78), gunTilt: CGFloat = -0.14

/// A toy popgun held across the body: a wooden stock, a fat red barrel, a flared muzzle with a cork in it.
/// Bold and simple, so its shape reads at game size.
private func popgun(_ golden: Bool, _ p: Pen) {
    let wood = golden ? RGB(0xE0A033) : RGB(0xB7793F), barrel = golden ? RGB(0xFFCB45) : RGB(0xEA4E3A)
    let flare = golden ? RGB(0xB86BFF) : brass
    turned(p, gunTilt, around: grip) {
        p.shade(Pen.blob([(22, 73), (36, 72.5), (46, 74), (48, 79), (44, 85.5), (32, 87.5), (22.5, 86.5), (19.5, 80)]), wood, gloss: false, lineWidth: 3.5)
        line(p, 25, 79.5, 40, 78.5, wood.darker(0.25), 1.8)   // wood grain
        p.shade(Pen.rect(41, 72, 38, 12, r: 4), barrel, lineWidth: 3.5)
        p.shade(Pen.poly([(76, 72.5), (86, 68.5), (86, 87.5), (76, 83.5)]), flare, gloss: false, lineWidth: 3)   // the flared muzzle
        p.shade(Pen.rect(85, 72.5, 6.5, 11, r: 2.5), cork, gloss: false, lineWidth: 2.5)                          // the cork
        p.dots([(87.6, 75.8), (89.2, 79.8)], r: 0.9, cork.darker(0.35))
    }
}

/// The cork-pop star at the muzzle, shown for a few frames when the Gun Cat fires.
private let muzzleAt = turnedPoint(98, 78, gunTilt, around: grip)
private func corkPop(_ p: Pen) {
    let (x, y) = muzzleAt
    p.shade(Pen.star(x, y, points: 8, outer: 12, inner: 5.5, rotation: 0.2), RGB(0xFFE66B), gloss: false, lineWidth: 2.5)
    p.fill(Pen.circle(x, y, 4), .white)
}

/// The green cap: II-IV keep it; III adds goggles on it; IV gives the goggles and the button gold.
private func cap(_ tier: Int, _ p: Pen) {
    p.shade(Pen.blob([(31, 32), (32, 21), (40, 14.5), (50, 12.5), (60, 14.5), (68, 21), (69, 32), (50, 33)]), capGreen, lineWidth: 3.5)
    line(p, 50, 14, 50, 31, capGreen.darker(0.3), 1.6)                                                 // the seam
    p.shade(Pen.circle(50, 13.2, 2.6), tier >= 4 ? gold : capGreen.darker(0.2), gloss: false, lineWidth: 2)
    p.shade(Pen.blob([(29, 33.5), (50, 30), (75, 31.5), (77, 35), (52, 37.5), (30, 36.5)]), capGreen.darker(0.22), gloss: false, lineWidth: 3)   // the peak
    if tier >= 3 {
        let rim = tier >= 4 ? gold : brass
        let strap = CGMutablePath(); strap.move(to: CGPoint(x: 32, y: 24)); strap.addQuadCurve(to: CGPoint(x: 68, y: 24), control: CGPoint(x: 50, y: 20))
        p.stroke(strap, .ink, width: 5.5)
        p.stroke(strap, RGB(0x5A4636), width: 3)
        for x in [42.5, 57.5] as [CGFloat] {
            p.shade(Pen.circle(x, 22.5, 6), rim, gloss: false, lineWidth: 2.5)
            p.shade(Pen.circle(x, 22.5, 3.6), RGB(0x8FDDF2), outline: false, gloss: false)
            p.fill(Pen.circle(x - 1.3, 21.2, 1.2), .white)
        }
    }
}

/// The cork bandolier worn as a scarf: a leather band with corks in its loops (gold-capped at IV).
private func bandolier(_ tier: Int, _ p: Pen) {
    p.shade(Pen.rect(33, 62.5, 34, 8.5, r: 4.25), leather, lineWidth: 3.5)
    for x in [39.0, 46.0, 54.0, 61.0] as [CGFloat] {
        p.shade(Pen.rect(x - 2.3, 61, 4.6, 11.5, r: 1.8), cork, gloss: false, lineWidth: 1.8)
        if tier >= 4 { p.fill(Pen.rect(x - 1.4, 61.8, 2.8, 2.4, r: 1), gold) }
    }
}

private let gunCat = CatFamily(
    name: "gun", kind: .launcher, fur: gunFur, stripe: gunStripe,
    // A ringed tail, curling up on the left (the popgun reaches out to the right).
    tail: ((34, 84), { p in
        let m = CGMutablePath(); m.move(to: CGPoint(x: 36, y: 84)); m.addQuadCurve(to: CGPoint(x: 15, y: 64), control: CGPoint(x: 12, y: 86))
        p.limb([(36, 84), (12, 86), (15, 64)], gunFur, width: 9)
        p.ctx.saveGState(); p.ctx.setLineDash(phase: 2, lengths: [2.8, 5.6]); p.ctx.setLineCap(.butt)
        p.ctx.setStrokeColor(gunStripe.cgColor); p.ctx.setLineWidth(9); p.ctx.addPath(m); p.ctx.strokePath(); p.ctx.restoreGState()
        p.shade(Pen.circle(15, 63, 5.2), gunStripe, gloss: false, lineWidth: 3)
    }),
    bodyMarks: { p in
        for (x0, y0, x1, y1) in [(29.5, 69, 35, 68), (28.5, 74.5, 34.5, 74), (28.5, 80, 34, 80),
                                 (70.5, 69, 65, 68), (71.5, 74.5, 65.5, 74), (71.5, 80, 66, 80)] as [(CGFloat, CGFloat, CGFloat, CGFloat)] {
            line(p, x0, y0, x1, y1, gunStripe, 2.4)
        }
    },
    headMarks: { p in   // tabby cheek stripes (the cap covers the forehead)
        for (x0, y0, x1, y1) in [(24.5, 43.5, 31, 44.5), (25, 48.5, 31.5, 48.5), (75.5, 43.5, 69, 44.5), (75, 48.5, 68.5, 48.5)] as [(CGFloat, CGFloat, CGFloat, CGFloat)] {
            line(p, x0, y0, x1, y1, gunStripe, 2.4)
        }
        line(p, 50, 35, 50, 39, gunStripe, 2.4)
    },
    // Both paws on the popgun: the left on the stock, the right on the grip.
    arms: (Arm(pts: [(39, 70), (33, 75), (37, 79)], paw: (37, 79.5)), Arm(pts: [(61, 70), (61, 76), (54, 78)], paw: (53, 78.5))),
    held: { tier in
        [catPart("gun", "GUN", "body", grip) { p in popgun(tier >= 4, p) }]
    },
    front: { tier in
        var parts: [PartSpec] = []
        if tier >= 2 { parts.append(catPart("scarf", "SCARF", "body", (50, 67)) { p in bandolier(tier, p) }) }
        parts.append(catPart("hat", "HAT", "head", (50, 33)) { p in cap(tier, p) })
        parts.append(catPart("muzzle", "MUZZLE", "gun", muzzleAt) { p in corkPop(p) })
        return parts
    })

// MARK: - Archer Cat: a slate-grey cat with a white face and chest in a feathered purple cap, a short bow held upright;
// II a purple scarf, III a quiver over the shoulder, IV a gold bow, gold trim and glow

private let archerFur = RGB(0x8C93A8), archerDark = RGB(0x5D6479)
private let capPurple = RGB(0x7A4FD6), scarfPurple = RGB(0xA46BF2), bowWood = RGB(0x9B6A3C), quiverBrown = RGB(0x7A4B2E)

/// The bow stands at the body's left edge, held by the left paw at its grip (the part's pivot); the right paw rests on
/// the string. The string is two parts, split where the paw rests, each turning around its nock when the paw draws
/// (puppet.c's string_follows_paw uses these numbers: string x 40, nocks y 44 and 92, paw at (40, 77)).
private let bowGrip: (CGFloat, CGFloat) = (21, 68)
private let stringX: CGFloat = 40, stringTop: CGFloat = 44, stringMid: CGFloat = 77, stringBottom: CGFloat = 92

/// A short recurve bow, upright: thick wooden limbs bowing out to the left, a wrapped grip. Chunky, so it reads at
/// game size; IV is gold with a purple gem. It keeps clear of the card's edge.
private func bow(_ golden: Bool, _ p: Pen) {
    let wood = golden ? RGB(0xFFCB45) : bowWood
    let limbs: [(CGFloat, CGFloat)] = [(41, 43), (29, 49), (22, 58), (20.5, 68), (22, 78), (29, 87), (41, 93)]
    p.limb(limbs, wood, width: 7)
    p.shade(Pen.rect(16.5, 61.5, 9, 13, r: 3), golden ? RGB(0xB86BFF) : capPurple, gloss: golden, lineWidth: 2.5)   // the grip wrap
    for (x, y) in [(41.0, 43.0), (41.0, 93.0)] as [(CGFloat, CGFloat)] { p.shade(Pen.circle(x, y, 3.4), golden ? gold : cream, gloss: false, lineWidth: 2) }   // the nocks
}

/// One half of the string, from `y0` to `y1`.
private func bowString(_ y0: CGFloat, _ y1: CGFloat, _ p: Pen) {
    line(p, stringX, y0, stringX, y1, RGB.ink, 4.6)
    line(p, stringX, y0, stringX, y1, cream, 2.4)
}

/// The quiver on the cat's back: it shows over the right shoulder with its arrows' feathers, held by a strap across the chest.
private func quiver(_ golden: Bool, _ p: Pen) {
    let trim = golden ? gold : quiverBrown.darker(0.25)
    for (x0, y0, x1, y1, c) in [(70.0, 58.0, 76.0, 46.0, cream), (74.0, 61.0, 83.0, 51.0, scarfPurple), (78.0, 65.0, 88.0, 57.0, cream)] as [(CGFloat, CGFloat, CGFloat, CGFloat, RGB)] {
        line(p, x0, y0, x1, y1, RGB.ink, 6)
        line(p, x0, y0, x1, y1, c, 3.4)
    }
    p.shade(Pen.blob([(64, 66), (74, 59), (86, 70), (90, 80), (80, 90), (68, 88), (62, 78)]), quiverBrown, lineWidth: 3.5)
    p.shade(Pen.rect(62, 76, 28, 4.5, r: 1.5), trim, gloss: false, lineWidth: 2)
    p.limb([(35, 60), (50, 74), (66, 84)], leather, width: 5, curved: false)                  // the strap across the chest
}

/// The cap: a soft purple crown with a curled tip, a pale band, and a long feather (IV: gold band and feather).
private func archerCap(_ tier: Int, _ p: Pen) {
    let gilt = tier >= 4
    p.shade(Pen.blob([(31, 33), (29, 20), (26, 10), (36, 14), (50, 12.5), (62, 15.5), (69, 23), (70, 34), (50, 35)]), capPurple, lineWidth: 3.5)
    p.shade(Pen.blob([(29, 33.5), (50, 31), (72, 32.5), (73, 36.5), (50, 38), (30, 37)]), gilt ? gold : capPurple.lighter(0.45), gloss: false, lineWidth: 3)
    let plume = gilt ? gold : RGB(0xF2547A)
    p.shade(Pen.blob([(38, 22), (34, 12), (24, 7), (14, 10), (11, 19), (15, 29), (22, 25), (30, 27)]), plume, gloss: false, lineWidth: 2.6)
    p.limb([(35, 23), (24, 16), (15, 14)], plume.darker(0.32), width: 1.8)
}

private func archerScarf(_ tier: Int, _ p: Pen) {
    p.shade(Pen.poly([(43, 69), (34, 80), (40, 82.5), (47, 71)]), scarfPurple.darker(0.12), gloss: false, lineWidth: 3)
    p.shade(Pen.rect(33, 62.5, 34, 8.5, r: 4.25), scarfPurple, lineWidth: 3.5)
    if tier >= 4 { p.dots([(40, 66.75), (50, 66.75), (60, 66.75)], r: 1.6, gold) }
}

private let archerCat = CatFamily(
    name: "archer", kind: .lancer, fur: archerFur, stripe: archerDark,
    // A plain tail curling up on the right (the bow is on the left).
    tail: ((66, 84), { p in
        p.limb([(64, 84), (88, 86), (85, 62)], archerFur, width: 10)
    }),
    bodyMarks: { p in   // a white chest bib over the pale belly
        p.fill(Pen.blob([(40, 62), (50, 60), (60, 62), (62, 76), (50, 86), (38, 76)]), .white)
    },
    headMarks: { p in   // a white mask: a blaze down the forehead widening over the cheeks and muzzle
        p.fill(Pen.blob([(50, 30), (56, 38), (64, 48), (73, 56), (63, 65), (50, 66.5), (37, 65), (27, 56), (36, 48), (44, 38)]), .white)
    },
    arms: (Arm(pts: [(39, 70), (32, 72), (24, 69.5)], paw: (23, 69)),
           // The string arm turns around its top end, hidden under the chin, so the paw swings back along the draw.
           Arm(pts: [(47, 64), (45, 71), (41, 77)], paw: (40, 77.5))),
    held: { tier in
        var parts: [PartSpec] = []
        if tier >= 3 { parts.append(catPart("quiver", "NONE", "body", (60, 70)) { p in quiver(tier >= 4, p) }) }
        parts.append(catPart("bow", "BOW", "body", bowGrip) { p in bow(tier >= 4, p) })
        parts.append(catPart("string_u", "STRING_U", "bow", (stringX, stringTop)) { p in bowString(stringTop, stringMid, p) })
        parts.append(catPart("string_l", "STRING_L", "bow", (stringX, stringBottom)) { p in bowString(stringMid, stringBottom, p) })
        return parts
    },
    front: { tier in
        var parts: [PartSpec] = []
        if tier >= 2 { parts.append(catPart("scarf", "SCARF", "body", (50, 67)) { p in archerScarf(tier, p) }) }
        parts.append(catPart("hat", "HAT", "head", (50, 33)) { p in archerCap(tier, p) })
        return parts
    })

// MARK: - Ice Cat: a fluffy white cat with pale-blue shading and scalloped cheeks and chest, in blue earmuffs; II a knitted
// scarf, III a snowflake headband, IV a gold snowflake, gold trim and glow. Its shot blows a frost puff.

private let iceFur = RGB(0xF2F8FF), iceShade = RGB(0xA9CDEB), iceBlue = RGB(0x3E86DA), iceDeep = RGB(0x2D63B8), frostPale = RGB(0xDDF3FF)

/// A fur tuft: a round bump whose outline breaks the silhouette; the inside edge is covered again by `cover`.
private func tufts(_ p: Pen, _ cs: [(CGFloat, CGFloat, CGFloat)]) {
    for (x, y, r) in cs { p.shade(Pen.circle(x, y, r), iceFur, gloss: false, lineWidth: 3) }
}

/// A snowflake: six arms with a pair of side branches each, ink-edged so it reads on fur and on the card.
private func snowflake(_ p: Pen, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat, _ c: RGB, edge: CGFloat = 2.2) {
    var arms: [(CGFloat, CGFloat, CGFloat, CGFloat)] = []
    for i in 0..<6 {
        let a = CGFloat(i) * .pi / 3 + .pi / 2
        let ex = x + r * cos(a), ey = y + r * sin(a)
        arms.append((x, y, ex, ey))
        for sgn in [-1.0, 1.0] as [CGFloat] {
            let mx = x + r * 0.62 * cos(a), my = y + r * 0.62 * sin(a), b = a + sgn * 0.9
            arms.append((mx, my, mx + r * 0.38 * cos(b), my + r * 0.38 * sin(b)))
        }
    }
    for (x0, y0, x1, y1) in arms { line(p, x0, y0, x1, y1, .ink, 1.6 + edge) }
    for (x0, y0, x1, y1) in arms { line(p, x0, y0, x1, y1, c, 1.6) }
    p.fill(Pen.circle(x, y, 1.9), c)
}

/// The earmuffs: a blue band over the head to a cup on each cheek side; IV has gold cup rims and band studs. III adds
/// the snowflake headband across the forehead.
private func earmuffs(_ tier: Int, _ p: Pen) {
    let band = CGMutablePath(); band.move(to: CGPoint(x: 21, y: 47))   // a wide arch over the ears
    band.addCurve(to: CGPoint(x: 79, y: 47), control1: CGPoint(x: 17, y: -2), control2: CGPoint(x: 83, y: -2))
    p.stroke(band, .ink, width: 8.5)
    p.stroke(band, iceBlue, width: 5)
    if tier >= 3 {   // the headband, across the forehead below the muffs' band
        let hb = CGMutablePath(); hb.move(to: CGPoint(x: 26.5, y: 36)); hb.addQuadCurve(to: CGPoint(x: 73.5, y: 36), control: CGPoint(x: 50, y: 29))
        let bandCol = tier >= 4 ? RGB(0xFFE08A) : RGB(0x7FD0F5)
        p.stroke(hb, .ink, width: 8)
        p.stroke(hb, bandCol, width: 4.6)
        snowflake(p, 50, 32, 9.5, tier >= 4 ? gold : .white)
    }
    for x in [22.0, 78.0] as [CGFloat] {
        p.shade(Pen.ellipse(x, 49, 7.8, 10), iceBlue, lineWidth: 3.5)
        p.shade(Pen.ellipse(x + (x < 50 ? 1.2 : -1.2), 49, 4.2, 6.2), tier >= 4 ? RGB(0xFFF2C0) : frostPale, outline: false, gloss: false)
        if tier >= 4 { p.stroke(Pen.ellipse(x, 49, 7.8, 10), gold, width: 1.6) }
    }
}

/// The knitted scarf: a band with knit ribs, a tail hanging at the cat's right (IV: gold stripes).
private func knitScarf(_ tier: Int, _ p: Pen) {
    let c = tier >= 4 ? RGB(0x2D63B8) : iceBlue
    p.shade(Pen.poly([(58, 69), (67, 81), (60.5, 83.5), (53, 71)]), c.darker(0.1), gloss: false, lineWidth: 3)
    for (x0, y0, x1, y1) in [(58.5, 76, 63.5, 78.5), (56.5, 73, 61.5, 75.5)] as [(CGFloat, CGFloat, CGFloat, CGFloat)] { line(p, x0, y0, x1, y1, tier >= 4 ? gold : .white, 1.8) }
    p.shade(Pen.rect(33, 62.5, 34, 8.5, r: 4.25), c, lineWidth: 3.5)
    for x in [38.0, 44.0, 50.0, 56.0, 62.0] as [CGFloat] { line(p, x, 64.2, x - 1.2, 69.4, tier >= 4 ? gold : frostPale, 1.7) }   // the knit ribs
}

/// The frost puff blown in front of the mouth: a bold cloud with a bright rim and frost crystals, about 30 units
/// across (a bit over half the head at scale 1.1), kept below the eyes so the face stays clear.
private func frostPuff(_ p: Pen) {
    let bumps: [(CGFloat, CGFloat, CGFloat)] = [(50, 68, 10.5), (39, 67, 8), (61, 67, 8), (44, 60, 7.5), (56, 60, 7.5), (32, 71, 5.5), (68, 71, 5.5), (50, 76, 7.5)]
    for (x, y, r) in bumps { p.fill(Pen.circle(x, y, r + 4), .ink) }                   // a heavy ink rim, so it holds at game size
    for (x, y, r) in bumps { p.fill(Pen.circle(x, y, r), .white) }
    for (x, y, r) in bumps { p.fill(Pen.circle(x + r * 0.18, y + r * 0.3, r * 0.62), RGB(0xBFE8FF)) }   // pale-blue shading low in each puff
    snowflake(p, 42, 66, 7, RGB(0x2F9BE8), edge: 1.6)
    snowflake(p, 58, 71, 5.5, RGB(0x2F9BE8), edge: 1.5)
}

private let iceCat = CatFamily(
    name: "ice", kind: .frost, fur: iceFur, stripe: iceShade,
    // A big fluffy tail curling up on the right, with a pale-blue tip.
    tail: ((66, 84), { p in
        p.limb([(64, 84), (88, 86), (85, 62)], iceFur, width: 13)
        p.shade(Pen.circle(85, 62, 7.2), iceShade.lighter(0.25), gloss: false, lineWidth: 3)
    }),
    bodyMarks: { p in   // a pale-blue shadow under the chin, and a scalloped, fluffy chest ruff
        p.fill(Pen.ellipse(50, 84, 15, 5.5), iceShade.alpha(0.5))
        tufts(p, [(27.5, 78, 4.8), (28.5, 85.5, 4.8), (72.5, 78, 4.8), (71.5, 85.5, 4.8), (43, 90, 4.2), (57, 90, 4.2)])
        p.fill(Pen.blob([(32, 84), (31, 74), (37, 64), (50, 61.5), (63, 64), (69, 74), (68, 84), (50, 89)]), iceFur)   // covers the tufts' inner edges
        p.fill(Pen.ellipse(50, 78, 11, 9.5), RGB(0xFFFFFF))
        for (x0, y0, x1, y1) in [(34, 73, 38, 72), (66, 73, 62, 72)] as [(CGFloat, CGFloat, CGFloat, CGFloat)] { line(p, x0, y0, x1, y1, iceShade, 2.2) }
    },
    headMarks: { p in   // scalloped cheek fluff and a few pale-blue shading strokes on the brow
        tufts(p, [(24.5, 44, 4.4), (23.5, 51, 4.6), (25.5, 58, 4.8), (31, 63.5, 4.6), (75.5, 44, 4.4), (76.5, 51, 4.6), (74.5, 58, 4.8), (69, 63.5, 4.6),
                  (41, 66, 4.2), (59, 66, 4.2)])
        p.fill(Pen.blob([(50, 26), (65, 29), (72, 41), (71, 53), (63, 62), (50, 64.5), (37, 62), (29, 53), (28, 41), (35, 29)]), iceFur)   // covers the tufts' inner edges
        for (x0, y0, x1, y1) in [(50, 28, 50, 33), (44.5, 29, 45.5, 33), (55.5, 29, 54.5, 33)] as [(CGFloat, CGFloat, CGFloat, CGFloat)] { line(p, x0, y0, x1, y1, iceShade, 2.6) }
        p.fill(Pen.ellipse(50, 63, 17, 3.2), iceShade.alpha(0.5))
    },
    arms: (Arm(pts: [(39, 70), (37, 79), (39, 86)], paw: (39, 88)), Arm(pts: [(61, 70), (61, 79), (61, 86)], paw: (61, 88))),
    held: { _ in [] },
    front: { tier in
        var parts: [PartSpec] = []
        if tier >= 2 { parts.append(catPart("scarf", "SCARF", "body", (50, 67)) { p in knitScarf(tier, p) }) }
        parts.append(catPart("hat", "HAT", "head", (50, 33)) { p in earmuffs(tier, p) })
        parts.append(catPart("puff", "PUFF", "head", (50, 68)) { p in frostPuff(p) })
        return parts
    })


// MARK: - Iceberg Cat: a small sleepy cat on an iceberg in the sea row (no card; it sits on the water). The berg grows
// and gets bluer from I to IV; II-III add peaks, IV a gold crown and glow. The berg is the root part (ROLE_ITEM), the
// cat rides it, so the idle bob moves both.

private let bergFur = RGB(0xC5D0E0), bergStripe = RGB(0x8F9DB8)
private let bergTint: [RGB] = [RGB(0xF0F9FF), RGB(0xD3EBFB), RGB(0xADD6F4), RGB(0x84BDEE)]
private let catScale: CGFloat = 0.7, seatY: CGFloat = 62

/// Where a point of the carded cat's drawing lands when it sits on the berg (feet at the seat).
private func seated(_ x: CGFloat, _ y: CGFloat) -> (CGFloat, CGFloat) { (50 + (x - 50) * catScale, seatY + (y - 83) * catScale) }

private func bergHalfWidth(_ tier: Int) -> CGFloat { [27, 32, 37, 42][tier - 1] }

private func berg(_ tier: Int, _ p: Pen) {
    let hw = bergHalfWidth(tier), tint = bergTint[tier - 1]
    let l = 50 - hw, r = 50 + hw
    let t = tier - 1
    let top = CGFloat([55, 47, 39, 30][t])   // the dominant peak, behind the cat's left shoulder
    p.stroke(Pen.ellipse(50, 80, hw + 7, 5), RGB.white.alpha(0.6), width: 3)                                    // the ripple
    p.shade(Pen.blob([(l + 4, 76), (l + 9, 86), (r - 9, 86), (r - 4, 76)]), tint.darker(0.1).alpha(0.7), gloss: false)   // under the water
    var pts: [(CGFloat, CGFloat)] = [(l, 78), (l + 2, 68), (l + 6, top + 11), (l + 12, top), (l + 17, top + 9), (l + 21, top + 6), (l + 25, seatY - 1)]
    pts += [(r - 18, seatY)]
    if tier >= 3 { pts += [(r - 13, seatY - 4), (r - 8, seatY - CGFloat(tier == 3 ? 10 : 15)), (r - 4, seatY - 3)] }
    else { pts += [(r - 6, seatY + 2)] }
    pts += [(r - 1, 71), (r, 78)]
    p.shade(Pen.poly(pts), tint, lineWidth: 3.5)
    p.fill(Pen.poly([(l + 6, top + 11), (l + 12, top), (l + 14, seatY + 6), (l + 5, 74)]), RGB.white.alpha(0.6))     // the lit face of the peak
    p.fill(Pen.poly([(l + 12, top), (l + 17, top + 9), (l + 21, top + 6), (l + 27, 78), (l + 15, 78)]), tint.darker(0.2).alpha(0.75))   // its shaded face
    p.fill(Pen.poly([(r - 18, 74), (r - 8, 72), (r - 2, 78), (r - 14, 78)]), tint.darker(0.15).alpha(0.7))
}

private func crown(_ p: Pen) {
    p.shade(Pen.poly([(38, 27), (36.5, 12), (44, 19.5), (50, 10), (56, 19.5), (63.5, 12), (62, 27)]), gold, lineWidth: 3)
    p.dots([(38.5, 13.5), (50, 11.5), (61.5, 13.5)], r: 2.2, RGB(0xE2453C))
    p.fill(Pen.rect(38.5, 23, 23, 2.4, r: 1), RGB(0xE0A033))
}

private let bergCat = CatFamily(
    name: "berg", kind: .frost, fur: bergFur, stripe: bergStripe,
    tail: ((66, 84), { p in
        p.limb([(64, 84), (86, 86), (84, 68)], bergFur, width: 9)
        p.shade(Pen.circle(84, 67, 5), bergStripe, gloss: false, lineWidth: 3)
    }),
    bodyMarks: { p in
        for (x0, y0, x1, y1) in [(30.5, 72, 36, 70.5), (30, 78, 35.5, 77), (69.5, 72, 64, 70.5), (70, 78, 64.5, 77)] as [(CGFloat, CGFloat, CGFloat, CGFloat)] {
            line(p, x0, y0, x1, y1, bergStripe, 3)
        }
    },
    headMarks: { p in   // no forehead stripes: a soft face (a pair of faint ones on the cheeks)
        line(p, 27, 47, 31, 48, bergStripe, 2); line(p, 73, 47, 69, 48, bergStripe, 2)
    },
    arms: (Arm(pts: [(39, 70), (37, 79), (39, 86)], paw: (39, 88)), Arm(pts: [(61, 70), (61, 79), (61, 86)], paw: (61, 88))),
    held: { _ in [] },
    front: { tier in tier >= 4 ? [catPart("hat", "HAT", "head", (50, 33)) { p in crown(p) }] : [] },
    sleepy: true)

func icebergRig(_ tier: Int) -> RigSpec {
    precondition((1...4).contains(tier), "iceberg levels are 1...4")
    var parts: [PartSpec] = []
    if tier >= 4 { parts.append(PartSpec(name: "glow", role: "GLOW", parent: nil, pivot: (50, 50)) { p in radialGlow(p, 50, 50, 66, gold, 0.75) }) }
    parts.append(PartSpec(name: "berg", role: "ITEM", parent: nil, pivot: (50, 80)) { p in berg(tier, p) })
    // The carded cat's parts, shrunk onto the seat; the body rides the berg.
    for c in catBody(bergCat, tier) {
        let (px, py) = seated(c.pivot.0, c.pivot.1)
        parts.append(PartSpec(name: c.name, role: c.role, parent: c.parent ?? "berg", pivot: (px, py)) { p in
            p.ctx.saveGState(); p.ctx.translateBy(x: 50, y: seatY); p.ctx.scaleBy(x: catScale, y: catScale); p.ctx.translateBy(x: -50, y: -83)
            c.draw(p)
            p.ctx.restoreGState()
        })
    }
    parts += levelParts(tier, parent: nil)
    return RigSpec(name: "berg\(tier)", pxPerUnit: 0.64, parts: parts)
}

let icebergRigs: [RigSpec] = (1...4).map { icebergRig($0) }
