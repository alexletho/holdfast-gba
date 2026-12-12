// The mice, drawn from scratch for the 3DS and split into parts for the puppet system (see Rig.swift).
// Design space: 100 units per board cell. All four share one builder (the same tail, legs, body, ears and head);
// each look only changes size, colours and what it wears: the Shrew's long nose, the Rat's helmet and plate, the
// Rat King's cape and crown.
import CoreGraphics
import Foundation
import HoldfastCore
import HoldfastArt

// MARK: - The shared mouse (seen from above, walking up the lane toward the wall)

private struct MouseLook {
    var name: String
    var scale: CGFloat = 1          // the whole mouse, around its body's centre
    var fur: RGB, pink: RGB
    var tailWidth: CGFloat = 3.6
    var snout: CGFloat = 0          // extra nose length, units: the Shrew's
    var earR: CGFloat = 9.5
    var eyeR: CGFloat = 4.4
    var stripe = true               // the paler back stripe
}

private let bodyCentre: (CGFloat, CGFloat) = (50, 60)

/// A part drawn at `k` times its size around the body's centre (pen strokes scale with it).
private func scaled(_ s: PartSpec, _ k: CGFloat) -> PartSpec {
    if k == 1 { return s }
    let (cx, cy) = bodyCentre
    return PartSpec(name: s.name, role: s.role, parent: s.parent,
                    pivot: (cx + (s.pivot.0 - cx) * k, cy + (s.pivot.1 - cy) * k)) { p in
        p.ctx.saveGState()
        p.ctx.translateBy(x: cx, y: cy); p.ctx.scaleBy(x: k, y: k); p.ctx.translateBy(x: -cx, y: -cy)
        s.draw(p)
        p.ctx.restoreGState()
    }
}

/// The parts of a mouse in draw order. `after` slips extra parts in right after the named one (a cape after the
/// body, a helmet after the head).
private func mouseParts(_ look: MouseLook, after extra: [String: [PartSpec]] = [:]) -> [PartSpec] {
    let fur = look.fur, pink = look.pink
    var base: [PartSpec] = []
    base.append(PartSpec(name: "tail", role: "TAIL", parent: "body", pivot: (50, 76)) { p in
        p.limb([(50, 74), (61, 87), (51, 99)], pink, width: look.tailWidth)
    })
    for (name, role, x, y) in [("leg_bl", "LEG_BL", 35.5, 70.0), ("leg_br", "LEG_BR", 64.5, 70.0), ("leg_fl", "LEG_FL", 35.0, 47.0), ("leg_fr", "LEG_FR", 65.0, 47.0)]
        as [(String, String, CGFloat, CGFloat)] {
        base.append(PartSpec(name: name, role: role, parent: "body", pivot: (x, y)) { p in
            p.shade(Pen.ellipse(x, y, 4.6, 3.8), pink, gloss: false, lineWidth: 2.6)
        })
    }
    base.append(PartSpec(name: "body", role: "BODY", parent: nil, pivot: (50, 60)) { p in
        p.shade(Pen.ellipse(50, 60, 17, 19.5), fur)
        if look.stripe { p.fill(Pen.ellipse(50, 63, 6, 11), fur.lighter(0.28)) }
    })
    for (side, x, px) in [("l", 36.5, 41.0), ("r", 63.5, 59.0)] as [(String, CGFloat, CGFloat)] {
        base.append(PartSpec(name: "ear_\(side)", role: side == "l" ? "EAR_L" : "EAR_R", parent: "head", pivot: (px, 35)) { p in
            p.shade(Pen.circle(x, 30, look.earR), fur, gloss: false)
            p.fill(Pen.circle(x, 30, look.earR == 9.5 ? 5.8 : look.earR * 0.61), look.pink)
        })
    }
    base.append(PartSpec(name: "head", role: "HEAD", parent: "body", pivot: (50, 44)) { p in
        let tipY = 13 - look.snout   // the nose
        if look.snout > 0 {          // a long pointed snout, ahead of the head
            p.shade(Pen.poly([(41, 30), (50, tipY), (59, 30)]), fur.lighter(0.12), gloss: false, lineWidth: 3.4)
        }
        p.shade(Pen.blob([(50, 13), (60, 22), (64.5, 35), (59, 46), (50, 48.5), (41, 46), (35.5, 35), (40, 22)]), fur)
        let up = -look.snout * 0.55   // the whiskers sit further up a longer nose
        for (x0, y0, x1, y1) in [(45, 21, 33, 17), (45, 23, 32, 23), (55, 21, 67, 17), (55, 23, 68, 23)] as [(CGFloat, CGFloat, CGFloat, CGFloat)] {
            let m = CGMutablePath(); m.move(to: CGPoint(x: x0, y: y0 + up)); m.addLine(to: CGPoint(x: x1, y: y1 + up))
            p.stroke(m, RGB.ink.alpha(0.55), width: 1.2)
        }
        p.shade(Pen.circle(50, tipY + 2, look.snout > 0 ? 2.8 : 3.2), pink, gloss: false, lineWidth: 2)
        p.eye(44, 32, look.eyeR)
        p.eye(56, 32, look.eyeR)
    })
    var out: [PartSpec] = []
    for s in base {
        out.append(s)
        out += extra[s.name] ?? []
    }
    return out.map { scaled($0, look.scale) }
}

private func mouseRigOf(_ look: MouseLook, after extra: [String: [PartSpec]] = [:]) -> RigSpec {
    RigSpec(name: look.name, pxPerUnit: 0.8, parts: mouseParts(look, after: extra))
}

private let steel = RGB(0xAEBBC9), gold = RGB(0xFFD54F)

// MARK: - Mouse

func mouseRig() -> RigSpec {
    mouseRigOf(MouseLook(name: "mouse", fur: RGB(0xA89EC2), pink: RGB(0xF4A3BA)))
}

// MARK: - Shrew: smaller, brown, a long pointed nose, small ears and beady eyes

func shrewRig() -> RigSpec {
    mouseRigOf(MouseLook(name: "shrew", scale: 0.8, fur: RGB(0x9C6A42), pink: RGB(0xE8938C), tailWidth: 2.8,
                         snout: 17, earR: 7.5, eyeR: 3.6, stripe: false))
}

// MARK: - Rat: bigger, dark blue-grey, a dented helmet and a shoulder plate that catches the light

func ratRig() -> RigSpec {
    let plate = PartSpec(name: "plate", role: "ARMOR", parent: "body", pivot: (50, 60)) { p in
        p.shade(Pen.rect(36, 55, 28, 13, r: 6), steel)
        p.fill(Pen.ellipse(56, 62, 4, 2.6), steel.darker(0.25))   // a dent
        for x in [40.5, 59.5] as [CGFloat] { p.fill(Pen.circle(x, 61.5, 1.5), steel.darker(0.45)) }
    }
    let glint = PartSpec(name: "glint", role: "GLINT", parent: "body", pivot: (42, 59)) { p in
        p.shade(Pen.star(42, 59, points: 4, outer: 9, inner: 2.8, rotation: 0), RGB.white, gloss: false, lineWidth: 1.5)
    }
    let helmet = PartSpec(name: "helmet", role: "ARMOR", parent: "head", pivot: (50, 44)) { p in
        p.shade(Pen.ellipse(50, 45, 13, 8), steel)
        p.fill(Pen.ellipse(45, 42.5, 4, 2.4), steel.darker(0.28))   // the dent
        let m = CGMutablePath(); m.move(to: CGPoint(x: 50, y: 38)); m.addLine(to: CGPoint(x: 50, y: 53))
        p.stroke(m, steel.darker(0.5), width: 2.2)   // the ridge
        for x in [39.5, 60.5] as [CGFloat] { p.fill(Pen.circle(x, 47, 1.4), steel.darker(0.5)) }
    }
    return mouseRigOf(MouseLook(name: "rat", scale: 1.15, fur: RGB(0x6D7686), pink: RGB(0xD98C98), tailWidth: 4.6),
                      after: ["body": [plate, glint], "head": [helmet]])
}

// MARK: - Rat King: big, a purple cape and a gold crown

func ratKingRig() -> RigSpec {
    let purple = RGB(0x8E3FCB)
    let cape = PartSpec(name: "cape", role: "CAPE", parent: "body", pivot: (50, 54)) { p in
        let path = Pen.blob([(38, 54), (62, 54), (69, 70), (65, 85), (58, 81), (50, 86), (42, 81), (35, 85), (31, 70)])
        p.shade(path, purple)
        let hem = CGMutablePath()
        hem.move(to: CGPoint(x: 35, y: 83)); hem.addQuadCurve(to: CGPoint(x: 50, y: 84), control: CGPoint(x: 42, y: 78))
        hem.addQuadCurve(to: CGPoint(x: 65, y: 83), control: CGPoint(x: 58, y: 78))
        p.stroke(hem, gold, width: 3)
        p.shade(Pen.circle(50, 56, 3.2), gold, gloss: false, lineWidth: 2)   // the clasp
    }
    let crown = PartSpec(name: "crown", role: "CROWN", parent: "head", pivot: (50, 21)) { p in
        // On top of the head, points up (the head end is the top of the picture), over the forehead above the eyes.
        let band = Pen.poly([(38, 28), (38, 14), (44, 20), (50, 9), (56, 20), (62, 14), (62, 28)])
        p.shade(band, gold, lineWidth: 3.4)
        p.fill(Pen.rect(38.5, 24, 23, 3.4), gold.darker(0.25))   // the rim
        p.shade(Pen.circle(50, 17.5, 2.4), RGB(0xE23B4E), gloss: false, lineWidth: 1.3)   // a ruby
    }
    return mouseRigOf(MouseLook(name: "ratking", scale: 1.4, fur: RGB(0x7A5A48), pink: RGB(0xE0909A), tailWidth: 5, earR: 10.5),
                      after: ["body": [cape], "head": [crown]])
}
