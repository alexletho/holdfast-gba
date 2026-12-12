import CoreGraphics
import HoldfastCore

/// GBA only. The blocker that sits on the board and stops enemies in its column:
/// a mossy boulder (garden), an asteroid (outpost) or an iceberg (reef). `cracked` = nearly broken.
public enum ObstacleArt {
    public static func draw(_ theme: ArtTheme, cracked: Bool, _ p: Pen) {
        switch theme {
        case .garden: boulder(cracked, p)
        case .outpost: asteroid(cracked, p)
        case .reef: iceberg(cracked, p)
        }
    }

    private static func crack(_ p: Pen, _ pts: [(CGFloat, CGFloat)], glow: RGB? = nil) {
        let m = CGMutablePath()
        m.move(to: CGPoint(x: pts[0].0, y: pts[0].1))
        for q in pts.dropFirst() { m.addLine(to: CGPoint(x: q.0, y: q.1)) }
        p.stroke(m, .ink, width: glow == nil ? 6 : 10)
        if let g = glow { p.stroke(m, g, width: 5) }
    }

    public static func boulder(_ cracked: Bool, _ p: Pen) {
        p.groundShadow(50, 88, 42, 8)
        let rock = RGB(0x9C9AA8)
        p.shade(Pen.blob([(10, 84), (8, 56), (22, 30), (48, 16), (76, 24), (92, 50), (90, 84)]), rock)
        p.fill(Pen.blob([(18, 82), (14, 64), (30, 70), (60, 74), (84, 66), (84, 82)]), rock.darker(0.25))
        // Moss cap.
        p.shade(Pen.blob([(22, 34), (44, 18), (72, 24), (74, 36), (54, 40), (32, 44)]), RGB(0x6DB24C), outline: false)
        p.dots([(30, 58), (62, 52), (72, 66), (44, 68)], r: 3.5, rock.darker(0.35))
        if cracked {
            crack(p, [(52, 26), (44, 46), (58, 60), (48, 84)])
            crack(p, [(44, 46), (26, 56)])
        }
    }

    public static func asteroid(_ cracked: Bool, _ p: Pen) {
        p.fill(Pen.circle(50, 52, 46), RGB(0x8FD8FF, 0.18))
        let rock = RGB(0xA98E7C)
        p.shade(Pen.blob([(14, 70), (10, 44), (26, 20), (54, 12), (82, 26), (92, 54), (78, 84), (44, 90)]), rock)
        for (x, y, r) in [(36.0, 40.0, 10.0), (66.0, 58.0, 12.0), (40.0, 72.0, 6.0), (70.0, 30.0, 5.0)] {
            p.fill(Pen.circle(CGFloat(x), CGFloat(y), CGFloat(r)), rock.darker(0.35))
            p.fill(Pen.circle(CGFloat(x) + 2, CGFloat(y) + 2, CGFloat(r) * 0.6), rock.darker(0.15))
        }
        if cracked {
            crack(p, [(54, 14), (48, 38), (60, 52), (50, 88)], glow: RGB(0xFF8A3C))
            crack(p, [(48, 38), (24, 50)], glow: RGB(0xFF8A3C))
        }
    }

    public static func iceberg(_ cracked: Bool, _ p: Pen) {
        let ice = RGB(0xE4F6FF)
        p.shade(Pen.poly([(10, 80), (18, 50), (32, 40), (42, 14), (56, 28), (68, 20), (84, 46), (90, 80)]), ice)
        // Shadowed facets on the right.
        p.fill(Pen.poly([(56, 28), (68, 20), (84, 46), (90, 80), (62, 80), (58, 50)]), RGB(0xA9DCF5))
        p.fill(Pen.poly([(32, 40), (42, 14), (46, 44), (30, 62)]), .white)
        // Waterline.
        p.fill(Pen.rect(4, 74, 92, 18, r: 8), RGB(0x2F86C8, 0.85))
        let w = CGMutablePath()
        w.move(to: CGPoint(x: 8, y: 76))
        for i in 0..<4 { w.addQuadCurve(to: CGPoint(x: 30 + CGFloat(i) * 21, y: 76), control: CGPoint(x: 19 + CGFloat(i) * 21, y: 70)) }
        p.stroke(w, .white, width: 4)
        if cracked {
            crack(p, [(44, 18), (40, 40), (54, 52), (46, 72)])
            crack(p, [(54, 52), (72, 58)])
        }
    }
}
