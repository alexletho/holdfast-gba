// Drawings both exporters use (board pieces and the small HUD icons), moved out of GBAAssets/main.swift.
import CoreGraphics
import HoldfastCore

/// A cat piece for a board cell: tier 0 = the raw item, 1...4 = a built cat on a family-coloured card.
public func piece(_ size: Int, _ k: Kind, _ tier: Int, smooth: Bool = false) -> Img {
    if tier == 0 { return render(size: size, inset: 1.0, smooth: smooth) { CatArt.raw(k, $0) } }
    // Built pieces sit on a card in their family colour, with a role badge (top right) and level stars (bottom).
    // The card gets deeper and richer each level (pale I -> full colour IV with a glow), so levels read at a glance.
    return render(size: size, inset: 1.0, smooth: smooth) { p in
        let fam = ArtPalette.family(k)
        let fill: [CGFloat] = [0, 0.72, 0.5, 0.28, 0.1], border: [CGFloat] = [0, 0.35, 0, 0, 0]
        if tier >= 4 { p.fill(Pen.rect(0, 0, 100, 100, r: 20), RGB(0xFFE27A, 0.95)) }
        let cardFill = fam.lighter(fill[tier])
        p.shade(Pen.rect(4, 4, 92, 92, r: 16), cardFill, gloss: tier >= 3, lineWidth: 5)
        let edge = border[tier] > 0 ? fam.lighter(border[tier]) : (tier >= 3 ? fam.darker(0.25) : fam)
        p.stroke(Pen.rect(9, 9, 82, 82, r: 12), edge, width: tier >= 3 ? 8 : 6)
        p.ctx.saveGState(); p.ctx.translateBy(x: 9, y: 5); p.ctx.scaleBy(x: 0.82, y: 0.82)
        CatArt.built(k, tier, p)
        p.ctx.restoreGState()
        p.ctx.saveGState(); p.ctx.translateBy(x: 66, y: 2); p.ctx.scaleBy(x: 0.32, y: 0.32)
        CatArt.badge(k, p)
        p.ctx.restoreGState()
        for i in 0..<tier {
            let x = 50 + CGFloat(i) * 15 - CGFloat(tier - 1) * 7.5
            p.shade(Pen.star(x, 91, points: 4, outer: 8.5, inner: 3.6, rotation: 0), ArtPalette.tier(tier).lighter(0.25), gloss: false, lineWidth: 2.2)
        }
    }
}

// Small shared icons (100×100 design space).
public func heartIcon(_ p: Pen) {
    let h = CGMutablePath()
    h.move(to: CGPoint(x: 50, y: 88))
    h.addCurve(to: CGPoint(x: 8, y: 38), control1: CGPoint(x: 30, y: 72), control2: CGPoint(x: 8, y: 58))
    h.addArc(center: CGPoint(x: 29, y: 34), radius: 21, startAngle: .pi, endAngle: 0, clockwise: false)
    h.addArc(center: CGPoint(x: 71, y: 34), radius: 21, startAngle: .pi, endAngle: 0, clockwise: false)
    h.addCurve(to: CGPoint(x: 50, y: 88), control1: CGPoint(x: 92, y: 58), control2: CGPoint(x: 70, y: 72))
    p.shade(h, RGB(0xF2414E), outline: false)
}
public func sunIcon(_ p: Pen) { p.shade(Pen.star(50, 50, points: 8, outer: 48, inner: 30), RGB(0xFFD34E), outline: false) }
public func moonIcon(_ p: Pen) {
    p.fill(Pen.circle(50, 50, 44), RGB(0xFFE07A))
    p.punch(Pen.circle(72, 36, 38))
}
public func swapIcon(_ p: Pen) {
    p.fill(Pen.poly([(8, 34), (40, 8), (40, 24), (92, 24), (92, 44), (40, 44), (40, 60)]), .white)
    p.fill(Pen.poly([(92, 66), (60, 40), (60, 56), (8, 56), (8, 76), (60, 76), (60, 92)]), .white)
}
