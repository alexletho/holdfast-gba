// The cat theme for the GBA version: cats defend the cattery from mice.
// Square drawings use a 100×100 design space (top-left origin); 24×16 drawings use 100×66.7.
// Board pieces are drawn for 24-pixel tiles, so 1 pixel ≈ 4 units.
import CoreGraphics
import HoldfastCore

public enum CatArt {
    public static let ginger = RGB(0xF2914A), grey = RGB(0xB9B8C8), tabby = RGB(0xC98A55), snow = RGB(0xF2F9FF)
    public static let pink = RGB(0xF4A2B4), gold = RGB(0xFFC83A), steel = RGB(0xA9B2C6)
    /// Set while drawing the blink frame: heads get closed eyes (the game shows the difference as a small overlay).
    public static var closedEyes = false

    // MARK: - Cat parts

    /// A cat's head: wide face with cheek tufts, tall pointed ears, almond eyes with slit pupils,
    /// pink nose and whiskers. `r` is the face half-width.
    public static func head(_ p: Pen, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat, fur: RGB, eye: RGB = RGB(0x9BD34A),
                     stripes: Bool = false, ears: Bool = true, whiskers: Bool = true) {
        if ears {
            for s in [-1.0, 1.0] as [CGFloat] {
                p.shade(Pen.poly([(x + s * r * 1.0, y - r * 0.1), (x + s * r * 0.86, y - r * 1.3), (x + s * r * 0.18, y - r * 0.72)]), fur, gloss: false)
                p.fill(Pen.poly([(x + s * r * 0.8, y - r * 0.3), (x + s * r * 0.8, y - r * 1.0), (x + s * r * 0.38, y - r * 0.66)]), pink)
            }
        }
        let face = Pen.blob([(x - r * 1.18, y + r * 0.3), (x - r * 0.98, y - r * 0.55), (x, y - r * 0.82), (x + r * 0.98, y - r * 0.55),
                             (x + r * 1.18, y + r * 0.3), (x + r * 0.62, y + r * 0.8), (x, y + r * 0.88), (x - r * 0.62, y + r * 0.8)])
        p.shade(face, fur)
        if stripes {
            for dx in [-0.32, 0.0, 0.32] as [CGFloat] {
                p.fill(Pen.poly([(x + dx * r - r * 0.09, y - r * 0.8), (x + dx * r + r * 0.09, y - r * 0.8), (x + dx * r, y - r * 0.42)]), fur.darker(0.4))
            }
        }
        p.fill(Pen.ellipse(x, y + r * 0.5, r * 0.32, r * 0.2), fur.lighter(0.45))
        for s in [-1.0, 1.0] as [CGFloat] {
            let ex = x + s * r * 0.44, ey = y - r * 0.02
            if closedEyes {   // shut: fur over the eye, a sleepy curve where the lids meet
                p.fill(Pen.ellipse(ex, ey, r * 0.3, r * 0.33), fur)
                p.stroke(Pen.poly([(ex - r * 0.26, ey - r * 0.02), (ex - r * 0.1, ey + r * 0.1), (ex + r * 0.1, ey + r * 0.1), (ex + r * 0.26, ey - r * 0.02)]), .ink, width: 3.2)
                continue
            }
            p.shade(Pen.ellipse(ex, ey, r * 0.24, r * 0.27), eye, gloss: false, lineWidth: 2.6)
            p.fill(Pen.ellipse(ex, ey, r * 0.07, r * 0.22), .ink)
            p.fill(Pen.circle(ex - r * 0.08, ey - r * 0.1, r * 0.06), .white)
        }
        p.fill(Pen.poly([(x - r * 0.14, y + r * 0.26), (x + r * 0.14, y + r * 0.26), (x, y + r * 0.42)]), RGB(0xE8607A))
        if whiskers {
            for s in [-1.0, 1.0] as [CGFloat] {
                // Short dark whiskers poking out past the cheeks.
                p.stroke(Pen.poly([(x + s * r * 1.12, y + r * 0.32), (x + s * r * 1.55, y + r * 0.2)]), .ink, width: 2.6)
                p.stroke(Pen.poly([(x + s * r * 1.12, y + r * 0.5), (x + s * r * 1.55, y + r * 0.6)]), .ink, width: 2.6)
            }
        }
    }

    /// A sitting cat body with front paws and a tail curling up one side.
    public static func body(_ p: Pen, _ x: CGFloat, _ y: CGFloat, _ w: CGFloat, _ h: CGFloat, fur: RGB, tail: CGFloat = 1) {
        p.limb([(x + tail * w * 0.7, y + h * 0.45), (x + tail * w * 1.5, y + h * 0.3), (x + tail * w * 1.25, y - h * 0.5)], fur, width: w * 0.28)
        p.shade(Pen.blob([(x - w, y + h * 0.55), (x - w * 0.78, y - h * 0.45), (x, y - h * 0.62), (x + w * 0.78, y - h * 0.45), (x + w, y + h * 0.55), (x, y + h * 0.66)]), fur)
        p.shade(Pen.ellipse(x - w * 0.36, y + h * 0.5, w * 0.27, h * 0.17), fur.lighter(0.3), gloss: false, lineWidth: 2.5)
        p.shade(Pen.ellipse(x + w * 0.36, y + h * 0.5, w * 0.27, h * 0.17), fur.lighter(0.3), gloss: false, lineWidth: 2.5)
    }

    public static func sparkle(_ p: Pen, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat, _ c: RGB = .white) {
        p.fill(Pen.star(x, y, points: 4, outer: r, inner: r * 0.35, rotation: 0), c)
    }

    // MARK: - Raw tiles (what you match)

    public static func yarn(_ p: Pen) {
        p.groundShadow(50, 86, 30)
        p.shade(Pen.circle(50, 52, 32), ginger)
        for (a, b) in [((26.0, 40.0), (70.0, 76.0)), ((30.0, 30.0), (78.0, 58.0)), ((22.0, 58.0), (56.0, 84.0))] {
            let m = CGMutablePath()
            m.move(to: CGPoint(x: a.0, y: a.1))
            m.addQuadCurve(to: CGPoint(x: b.0, y: b.1), control: CGPoint(x: (a.0 + b.0) / 2 + 12, y: (a.1 + b.1) / 2 - 12))
            p.stroke(m, ginger.darker(0.3), width: 3.5)
        }
        p.limb([(78, 66), (90, 80), (82, 94)], ginger, width: 4)
    }

    public static func catnip(_ p: Pen) {
        let leaf = RGB(0x5FC24E)
        p.limb([(50, 92), (50, 70), (50, 50)], leaf.darker(0.2), width: 5)
        p.shade(Pen.leaf(50, 60, 16, 40, width: 14), leaf)
        p.shade(Pen.leaf(50, 60, 84, 40, width: 14), leaf.lighter(0.1))
        p.shade(Pen.leaf(50, 52, 50, 8, width: 15), leaf.lighter(0.2))
    }

    public static func feather(_ p: Pen) {
        let f = RGB(0x9C86F5)
        p.shade(Pen.leaf(30, 90, 72, 10, width: 22), f)
        p.limb([(26, 96), (50, 52), (72, 12)], f.darker(0.35), width: 3)
        p.stroke(Pen.poly([(40, 60), (30, 52)]), RGB.white.alpha(0.6), width: 3)
        p.stroke(Pen.poly([(56, 38), (48, 30)]), RGB.white.alpha(0.6), width: 3)
    }

    public static func iceCube(_ p: Pen) {
        p.groundShadow(50, 88, 30)
        let ice = RGB(0x7FD6F7)
        p.shade(Pen.rect(18, 22, 64, 62, r: 14), ice)
        p.fill(Pen.rect(26, 30, 20, 10, r: 5), RGB.white.alpha(0.75))
        p.fill(Pen.rect(26, 44, 8, 22, r: 4), RGB.white.alpha(0.5))
    }

    public static func coin(_ p: Pen) {
        p.groundShadow(50, 88, 28)
        p.shade(Pen.circle(50, 50, 34), gold)
        p.stroke(Pen.circle(50, 50, 25), gold.darker(0.3), width: 3)
        // Paw print.
        p.fill(Pen.ellipse(50, 58, 10, 8), gold.darker(0.35))
        for (x, y) in [(37.0, 44.0), (45.0, 38.0), (55.0, 38.0), (63.0, 44.0)] as [(CGFloat, CGFloat)] {
            p.fill(Pen.circle(x, y, 4.2), gold.darker(0.35))
        }
    }

    public static func raw(_ k: Kind, _ p: Pen) {
        switch k {
        case .sentry: yarn(p)
        case .launcher: catnip(p)
        case .lancer: feather(p)
        case .frost: iceCube(p)
        case .cache: coin(p)
        }
    }

    // MARK: - Tower Cat: hits every mouse around it

    public static func towerCat(_ level: Int, _ p: Pen) {
        switch level {
        case 1:   // kitten on a wooden crate
            let wood = RGB(0xB5773E)
            p.shade(Pen.rect(28, 56, 44, 30, r: 3), wood)
            p.stroke(Pen.poly([(28, 70), (72, 70)]), wood.darker(0.3), width: 2.5)
            p.stroke(Pen.poly([(42, 56), (42, 86)]), wood.darker(0.3), width: 2.5)
            body(p, 50, 50, 15, 12, fur: ginger)
            head(p, 50, 34, 17, fur: ginger, stripes: true)
        case 2:   // stone tower
            let stone = RGB(0xB8B2C6)
            p.shade(Pen.rect(22, 54, 56, 34, r: 3), stone)
            for x in [22.0, 44.0, 66.0] as [CGFloat] { p.shade(Pen.rect(x, 46, 12, 12, r: 2), stone, gloss: false, lineWidth: 3) }
            p.stroke(Pen.poly([(22, 72), (78, 72)]), stone.darker(0.25), width: 2.5)
            head(p, 50, 32, 20, fur: ginger, stripes: true)
        case 3:   // knight on a tall tower with a flag
            let stone = RGB(0x9FA8C8)
            p.limb([(84, 50), (84, 26), (84, 4)], RGB(0x7A4A23), width: 3)
            p.shade(Pen.poly([(84, 4), (100, 10), (84, 18)]), RGB(0xE8414E), gloss: false, lineWidth: 2.5)
            p.shade(Pen.rect(20, 50, 60, 40, r: 3), stone)
            for x in [20.0, 44.0, 68.0] as [CGFloat] { p.shade(Pen.rect(x, 42, 12, 12, r: 2), stone, gloss: false, lineWidth: 3) }
            head(p, 48, 30, 20, fur: ginger, stripes: false)
            p.shade(Pen.blob([(30, 22), (34, 8), (48, 4), (62, 8), (66, 22), (48, 16)]), steel, gloss: true, lineWidth: 3)   // helmet
            p.shade(Pen.poly([(46, 4), (50, -4), (54, 4)]), RGB(0xE8414E), gloss: false, lineWidth: 2)
        default:  // royal cat on a crystal tower
            let crystal = RGB(0xC9A4FF)
            p.shade(Pen.poly([(22, 90), (26, 50), (38, 42), (50, 48), (62, 42), (74, 50), (78, 90)]), crystal)
            p.stroke(Pen.poly([(38, 42), (42, 90)]), crystal.lighter(0.4), width: 2.5)
            p.stroke(Pen.poly([(62, 42), (58, 90)]), crystal.lighter(0.4), width: 2.5)
            head(p, 50, 32, 21, fur: ginger, stripes: true)
            p.shade(Pen.poly([(34, 14), (36, 0), (43, 8), (50, -2), (57, 8), (64, 0), (66, 14)]), gold, gloss: false, lineWidth: 2.5)
            sparkle(p, 12, 30, 7); sparkle(p, 90, 24, 6)
        }
    }

    // MARK: - Gun Cat: fires both ways along its row

    public static func gunCat(_ level: Int, _ p: Pen) {
        let army = RGB(0x4FAE3E)
        switch level {
        case 1:   // kitten with a water pistol
            body(p, 46, 66, 17, 14, fur: grey, tail: -1)
            head(p, 46, 40, 18, fur: grey)
            p.shade(Pen.rect(58, 58, 30, 10, r: 4), RGB(0x4CA6F0), gloss: false, lineWidth: 2.5)
            p.shade(Pen.rect(60, 64, 8, 12, r: 2), RGB(0x4CA6F0), gloss: false, lineWidth: 2.5)
        case 2:   // beret and a long musket
            body(p, 50, 68, 19, 15, fur: grey, tail: -1)
            p.shade(Pen.rect(4, 58, 92, 8, r: 3), RGB(0x8A5A2E), gloss: false, lineWidth: 2.5)
            head(p, 50, 38, 19, fur: grey)
            p.shade(Pen.ellipse(42, 18, 20, 7), army, gloss: false, lineWidth: 3)   // beret
        case 3:   // helmet and a double blaster
            body(p, 50, 70, 20, 15, fur: grey, tail: -1)
            p.shade(Pen.rect(2, 58, 96, 12, r: 5), RGB(0x585C6C), gloss: false)
            p.shade(Pen.circle(4, 64, 6), RGB(0xFFD34E), gloss: false, lineWidth: 2.5)
            p.shade(Pen.circle(96, 64, 6), RGB(0xFFD34E), gloss: false, lineWidth: 2.5)
            head(p, 50, 36, 19, fur: grey)
            p.shade(Pen.blob([(28, 26), (31, 10), (50, 4), (69, 10), (72, 26), (50, 20)]), army, gloss: false, lineWidth: 3)
        default:  // goggles and a gatling
            body(p, 50, 70, 21, 15, fur: grey, tail: -1)
            p.stroke(Pen.poly([(32, 60), (68, 80)]), gold, width: 5)   // bandolier
            for x in [0.0, 70.0] as [CGFloat] {
                p.shade(Pen.rect(x, 54, 30, 18, r: 6), RGB(0x4A4E5E), gloss: false)
                for dy in [58.0, 63.0, 68.0] as [CGFloat] { p.stroke(Pen.poly([(x + 4, dy), (x + 26, dy)]), RGB(0x8A90A4), width: 2) }
            }
            p.shade(Pen.circle(2, 63, 6), RGB(0x9BFF6A), gloss: false, lineWidth: 2)
            p.shade(Pen.circle(98, 63, 6), RGB(0x9BFF6A), gloss: false, lineWidth: 2)
            head(p, 50, 36, 19, fur: grey)
            for s in [-1.0, 1.0] as [CGFloat] { p.shade(Pen.circle(50 + s * 9, 20, 7), RGB(0xFFB84A), gloss: false, lineWidth: 2.5) }   // goggles
        }
    }

    // MARK: - Archer Cat: shoots arrows up and down its column

    public static func bow(_ p: Pen, x: CGFloat, top: CGFloat, bottom: CGFloat, bend: CGFloat, wood: RGB, arrow: Bool) {
        let b = CGMutablePath()
        b.move(to: CGPoint(x: x, y: top)); b.addQuadCurve(to: CGPoint(x: x, y: bottom), control: CGPoint(x: x + bend, y: (top + bottom) / 2))
        p.stroke(b, .ink, width: 10); p.stroke(b, wood, width: 5.5)
        p.stroke(Pen.poly([(x, top), (x, bottom)]), RGB.white, width: 2.2)
        if arrow {
            p.limb([(x - 5, bottom - 6), (x - 5, (top + bottom) / 2), (x - 5, top + 10)], RGB(0xE8D3A8), width: 2.5)
            p.shade(Pen.poly([(x - 5, top - 2), (x - 12, top + 12), (x + 2, top + 12)]), RGB(0xE6E8F2), gloss: false, lineWidth: 2.2)
        }
    }

    public static func archerCat(_ level: Int, _ p: Pen) {
        let hood = RGB(0x8C78F0)
        switch level {
        case 1:   // kitten with a little bow
            body(p, 42, 66, 16, 14, fur: tabby, tail: -1)
            head(p, 42, 40, 18, fur: tabby, stripes: true)
            bow(p, x: 76, top: 34, bottom: 82, bend: 16, wood: RGB(0xC98A4A), arrow: false)
        case 2:   // purple hood
            p.shade(Pen.blob([(16, 86), (18, 34), (44, 12), (70, 34), (72, 86)]), hood)
            head(p, 44, 44, 19, fur: tabby, ears: false)
            for s in [-1.0, 1.0] as [CGFloat] { p.shade(Pen.poly([(44 + s * 18, 30), (44 + s * 24, 10), (44 + s * 8, 22)]), hood, gloss: false, lineWidth: 3) }
            bow(p, x: 80, top: 8, bottom: 92, bend: 22, wood: RGB(0xC98A4A), arrow: true)
        case 3:   // feathered cap, longbow and quiver
            p.shade(Pen.rect(6, 30, 14, 40, r: 5), RGB(0x8A5A2E), gloss: false, lineWidth: 3)   // quiver
            for x in [9.0, 14.0, 18.0] as [CGFloat] { p.stroke(Pen.poly([(x, 30), (x - 2, 18)]), RGB(0xE8D3A8), width: 2.5) }
            body(p, 44, 70, 18, 15, fur: tabby, tail: -1)
            head(p, 44, 42, 19, fur: tabby, stripes: true)
            p.shade(Pen.blob([(26, 24), (30, 12), (46, 8), (62, 12), (64, 24), (44, 20)]), hood, gloss: false, lineWidth: 3)   // cap
            p.shade(Pen.leaf(60, 16, 76, -2, width: 7), RGB(0xE8414E), gloss: false, lineWidth: 2)   // feather
            bow(p, x: 82, top: 2, bottom: 98, bend: 22, wood: RGB(0xA86B3C), arrow: true)
        default:  // crystal bow and a cape
            p.shade(Pen.blob([(10, 92), (16, 44), (44, 30), (72, 44), (76, 92)]), hood.darker(0.15))
            head(p, 44, 40, 20, fur: tabby, stripes: true)
            p.shade(Pen.poly([(30, 18), (44, 10), (58, 18)]), RGB(0xE9D8FF), gloss: false, lineWidth: 2)   // circlet
            p.fill(Pen.circle(44, 14, 3), RGB(0x9BE7FF))
            bow(p, x: 82, top: 2, bottom: 98, bend: 22, wood: RGB(0xD9B8FF), arrow: true)
            sparkle(p, 94, 30, 6); sparkle(p, 70, 90, 5)
        }
    }

    // MARK: - Ice Cat: mice walking over it slow right down

    public static func iceCat(_ level: Int, _ p: Pen) {
        let ice = RGB(0x4CC3F0), blueEye = RGB(0x6EC8FF)
        switch level {
        case 1:   // kitten with an ice-cube hat
            body(p, 50, 68, 16, 14, fur: snow)
            head(p, 50, 44, 18, fur: snow, eye: blueEye)
            p.shade(Pen.rect(40, 16, 20, 16, r: 4), RGB(0x9FE3FF), gloss: true, lineWidth: 2.5)
        case 2:   // scarf and a snowflake
            body(p, 50, 70, 19, 15, fur: snow)
            p.shade(Pen.star(50, 74, points: 6, outer: 10, inner: 4), ice, gloss: false, lineWidth: 2)
            head(p, 50, 40, 20, fur: snow, eye: blueEye)
            p.shade(Pen.rect(30, 54, 40, 8, r: 4), ice, gloss: false, lineWidth: 2.5)   // scarf
            p.shade(Pen.rect(58, 56, 8, 16, r: 3), ice, gloss: false, lineWidth: 2.5)
        case 3:   // ice mage with a staff
            p.limb([(16, 92), (16, 50), (16, 20)], RGB(0x8A5A2E), width: 4)
            p.shade(Pen.poly([(16, 4), (24, 16), (16, 26), (8, 16)]), RGB(0x9FE3FF), gloss: true, lineWidth: 2.5)
            p.shade(Pen.blob([(22, 90), (26, 40), (54, 24), (80, 40), (82, 90)]), ice.darker(0.1))   // robe
            head(p, 54, 42, 19, fur: snow, eye: blueEye)
            p.shade(Pen.poly([(34, 30), (54, 2), (74, 30)]), ice.darker(0.1), gloss: false, lineWidth: 3)   // wizard hat
        default:  // frost queen
            p.stroke(Pen.circle(50, 46, 42), RGB(0x9FE3FF, 0.6), width: 5)
            body(p, 50, 72, 20, 15, fur: snow)
            head(p, 50, 42, 21, fur: snow, eye: blueEye)
            p.shade(Pen.poly([(30, 22), (34, 2), (42, 16), (50, -4), (58, 16), (66, 2), (70, 22)]), RGB(0x9FE3FF), gloss: false, lineWidth: 2.5)
            sparkle(p, 12, 20, 7, RGB(0xCFF4FF)); sparkle(p, 88, 70, 6, RGB(0xCFF4FF))
        }
    }

    // MARK: - Chest: open it for moves (level III is the 50-move silver chest)

    public static func chest(_ level: Int, _ p: Pen) {
        let body: RGB, band: RGB
        switch level {
        case 1: body = RGB(0xB5773E); band = RGB(0x7A4A23)
        case 2: body = RGB(0xA86B3C); band = RGB(0x8E97AC)
        case 3: body = RGB(0xC8D0E0); band = RGB(0x8E97AC)
        default: body = gold; band = RGB(0xD98A1E)
        }
        if level >= 4 { for (x, y) in [(36.0, 18.0), (52.0, 14.0), (66.0, 20.0)] as [(CGFloat, CGFloat)] { p.shade(Pen.circle(x, y, 7), gold, gloss: false, lineWidth: 2.5) } }
        p.shade(Pen.rect(14, 24, 72, 26, r: 12), body)                 // lid
        p.shade(Pen.rect(14, 46, 72, 36, r: 4), body.darker(0.05))      // box
        if level >= 2 { for x in [26.0, 74.0] as [CGFloat] { p.shade(Pen.rect(x - 5, 26, 10, 56, r: 2), band, gloss: false, lineWidth: 2.5) } }
        else { p.stroke(Pen.poly([(14, 64), (86, 64)]), band, width: 3) }
        p.shade(Pen.rect(42, 40, 16, 18, r: 4), level >= 3 ? gold : band.lighter(0.3), gloss: false, lineWidth: 2.5)   // latch
        p.fill(Pen.circle(50, 50, 3), .ink)
        if level >= 3 { sparkle(p, 26, 34, 7); sparkle(p, 78, 70, 6) }
        if level >= 4 { p.shade(Pen.circle(26, 64, 5), RGB(0xE8414E), gloss: false, lineWidth: 2); p.shade(Pen.circle(74, 64, 5), RGB(0x4CC3F0), gloss: false, lineWidth: 2) }
    }

    public static func built(_ k: Kind, _ level: Int, _ p: Pen) {
        switch k {
        case .sentry: towerCat(level, p)
        case .launcher: gunCat(level, p)
        case .lancer: archerCat(level, p)
        case .frost: iceCat(level, p)
        case .cache: chest(level, p)
        }
    }

    // MARK: - Iceberg Cat (a full sea cell), floating with a cat on top

    public static func icebergCat(_ level: Int, _ p: Pen) {
        let ice = level >= 4 ? RGB(0xD7E6FF) : RGB(0xE6F7FF), shadow = level >= 4 ? RGB(0xB8A8F2) : RGB(0xA9DCF5)
        let eye = RGB(0x6EC8FF)
        let w: CGFloat = [0, 30, 36, 42, 46][min(level, 4)]
        let top: CGFloat = [0, 62, 50, 42, 34][min(level, 4)]
        // Ice block: wider and taller each level; shadowed right side.
        let peaks: [(CGFloat, CGFloat)] = [(50 - w, 92), (50 - w * 0.8, top + 12), (50 - w * 0.3, top), (50 + w * 0.2, top + 8),
                                           (50 + w * 0.7, top - 2), (50 + w, top + 20), (50 + w, 92)]
        p.shade(Pen.poly(peaks), ice)
        p.fill(Pen.poly([(50 + w * 0.2, top + 8), (50 + w * 0.7, top - 2), (50 + w, top + 20), (50 + w, 92), (50 + w * 0.3, 92)]), shadow)
        p.fill(Pen.rect(50 - w - 4, 84, 2 * w + 8, 10, r: 5), RGB(0x2F86C8, 0.9))   // waterline
        let hy = top - 2, hr: CGFloat = 13 + CGFloat(level)
        head(p, 46, hy, hr, fur: snow, eye: eye)
        if level >= 3 { p.shade(Pen.rect(46 - hr * 0.8, hy + hr * 0.7, hr * 1.6, 6, r: 3), RGB(0x4CC3F0), gloss: false, lineWidth: 2) }
        if level >= 4 {
            p.shade(Pen.poly([(34, hy - hr - 2), (36, hy - hr - 14), (41, hy - hr - 6), (46, hy - hr - 16), (51, hy - hr - 6), (56, hy - hr - 14), (58, hy - hr - 2)]), gold, gloss: false, lineWidth: 2)
            sparkle(p, 14, 40, 7); sparkle(p, 88, 30, 6)
        }
    }

    // MARK: - Mice (16×16)

    public static func mouseBody(_ p: Pen, fur: RGB, scale s: CGFloat, angry: Bool) {
        p.limb([(50, 70 + 18 * s), (60, 84 + 8 * s), (50, 98)], pink, width: 3)
        p.shade(Pen.ellipse(50, 62, 22 * s, 26 * s), fur)
        for x in [-1.0, 1.0] as [CGFloat] {
            p.shade(Pen.circle(50 + x * 17 * s, 26 + (1 - s) * 18, 11 * s), fur, gloss: false)
            p.fill(Pen.circle(50 + x * 17 * s, 26 + (1 - s) * 18, 6 * s), pink)
        }
        p.shade(Pen.ellipse(50, 38 + (1 - s) * 14, 17 * s, 15 * s), fur.lighter(0.08))
        p.eye(50 - 7 * s, 36 + (1 - s) * 14, 4.5 * s, angry: angry)
        p.eye(50 + 7 * s, 36 + (1 - s) * 14, 4.5 * s, angry: angry)
        p.fill(Pen.circle(50, 26 + (1 - s) * 14, 3 * s), RGB(0xE8607A))
    }

    public static func enemy(_ e: EnemyType, _ p: Pen) {
        switch e {
        case .grunt: mouseBody(p, fur: RGB(0xB3AFC2), scale: 1, angry: false)
        case .runner:
            for (x, y) in [(22.0, 70.0), (78.0, 74.0), (30.0, 88.0)] as [(CGFloat, CGFloat)] {
                p.stroke(Pen.poly([(x, y), (x, y + 10)]), RGB.white.alpha(0.7), width: 3)
            }
            mouseBody(p, fur: RGB(0xB9824F), scale: 0.78, angry: true)
        case .brute:
            mouseBody(p, fur: RGB(0x7C6E78), scale: 1.1, angry: true)
            p.shade(Pen.blob([(30, 34), (34, 16), (50, 10), (66, 16), (70, 34), (50, 28)]), RGB(0x9AA3B5), lineWidth: 3.5)
            p.shade(Pen.rect(34, 58, 32, 22, r: 6), RGB(0x9AA3B5), lineWidth: 3)
        case .boss:   // Rat King
            p.shade(Pen.blob([(16, 92), (22, 50), (50, 40), (78, 50), (84, 92)]), RGB(0xC2324A))
            p.fill(Pen.rect(20, 50, 60, 8, r: 4), RGB.white.alpha(0.85))
            mouseBody(p, fur: RGB(0x6E5F6B), scale: 1.15, angry: true)
            p.shade(Pen.poly([(32, 20), (34, 2), (42, 12), (50, 0), (58, 12), (66, 2), (68, 20)]), gold, lineWidth: 3)
            p.dots([(50, 12)], r: 3, RGB(0xE8414E))
        }
    }

    // MARK: - Guide, wall, ground, sea, shots

    /// Captain Whiskers, the guide (32×32).
    public static func guide(talking: Bool, _ p: Pen) {
        let coat = RGB(0x34406E)
        p.shade(Pen.blob([(12, 100), (18, 78), (50, 70), (82, 78), (88, 100)]), coat)
        p.dots([(50, 84), (50, 94)], r: 3, RGB(0xFFD34E))
        head(p, 50, 52, 26, fur: ginger, stripes: false)
        p.shade(Pen.ellipse(50, 28, 30, 7), coat.darker(0.2))
        p.shade(Pen.blob([(26, 28), (28, 12), (50, 6), (72, 12), (74, 28)]), coat)
        p.shade(Pen.star(50, 18, points: 5, outer: 6, inner: 3), RGB(0xFFD34E), gloss: false, lineWidth: 2)
        p.mouth(50, 70, width: 10, open: talking)
    }

    /// One wall slot (24×16 → 100×66.7). Windows and doors are see-through so the next tile shows.
    public static func wall(_ k: WallKind, _ p: Pen) {
        let stone = RGB(0xD8CDE0), H: CGFloat = 66.7
        p.fill(Pen.rect(0, 8, 100, H - 8), stone)
        for (y, off) in [(30.0, 0.0), (50.0, 25.0)] as [(CGFloat, CGFloat)] {
            p.stroke(Pen.poly([(0, y), (100, y)]), stone.darker(0.15), width: 2)
            for x in stride(from: off + 25, to: 100, by: 50) { p.stroke(Pen.poly([(x, y - 20), (x, y)]), stone.darker(0.15), width: 2) }
        }
        switch k {
        case .wall:
            p.shade(Pen.ellipse(50, 44, 10, 8), ginger, gloss: false, lineWidth: 2.5)
            for (x, y) in [(37.0, 31.0), (46.0, 26.0), (54.0, 26.0), (63.0, 31.0)] as [(CGFloat, CGFloat)] {
                p.shade(Pen.circle(x, y, 4.5), ginger, gloss: false, lineWidth: 2)
            }
        case .window:
            let hole = Pen.rect(18, 10, 64, 54, r: 14)
            p.punch(hole)
            p.fill(hole, RGB(0xBFE7F2, 0.25))
            p.stroke(hole, RGB(0x6A5A8E), width: 5)
        case .door:
            let hole = Pen.rect(18, 8, 64, 58.7, r: 12)
            p.punch(hole)
            p.shade(Pen.poly([(2, 12), (18, 8), (18, 66.7), (2, 62)]), RGB(0xA86B3C), gloss: false, lineWidth: 2.5)
            p.shade(Pen.poly([(98, 12), (82, 8), (82, 66.7), (98, 62)]), RGB(0xA86B3C), gloss: false, lineWidth: 2.5)
            p.stroke(hole, RGB(0x7A4A23), width: 5)
        }
        // Battlements with little cat ears.
        p.shade(Pen.rect(-2, 2, 104, 9, r: 3), RGB(0x8E7FB0), gloss: false, lineWidth: 3)
        for x in [12.0, 37.0, 62.0, 87.0] as [CGFloat] {
            p.shade(Pen.poly([(x - 7, 4), (x - 4, -6), (x, 2), (x + 4, -6), (x + 7, 4)]), RGB(0x8E7FB0), gloss: false, lineWidth: 2)
        }
    }

    /// Cozy rug (24×24): two shades for the checkerboard.
    public static func ground(alt: Bool, _ p: Pen) {
        let rug = alt ? RGB(0xE9D8BC) : RGB(0xF1E3C9)
        p.fill(Pen.rect(0, 0, 100, 100), rug)
        p.dots([(25, 25), (75, 75)], r: 4, rug.darker(0.07))
        p.dots([(75, 25), (25, 75)], r: 2.5, rug.darker(0.05))
    }

    /// Shoreline under each column (24×16 → 100×66.7): the rug's edge drops down a short earth cliff into the sea,
    /// so the ground reads higher than the water and the iceberg lane sits lower, in front of it.
    public static func shore(_ p: Pen) {
        let earth = RGB(0x9A6A45), sea = RGB(0x2F7FC0)
        p.fill(Pen.rect(0, 0, 100, 66.7), sea)
        p.fill(Pen.rect(0, 0, 100, 26), earth)
        p.fill(Pen.rect(0, 0, 100, 5), RGB(0xD9A070))            // lit lip of the ledge
        p.fill(Pen.rect(0, 17, 100, 9), earth.darker(0.3))        // shadowed foot of the cliff
        p.dots([(14, 11), (48, 13), (80, 10)], r: 2.5, earth.darker(0.4))
        p.fill(Pen.rect(0, 26, 100, 4), RGB(0xE8F6FF, 0.9))      // foam where the water meets the cliff
        p.fill(Pen.rect(0, 30, 100, 5), sea.darker(0.2))
        let w = CGMutablePath()
        w.move(to: CGPoint(x: 20, y: 52))
        w.addQuadCurve(to: CGPoint(x: 42, y: 52), control: CGPoint(x: 31, y: 45))
        w.addQuadCurve(to: CGPoint(x: 64, y: 52), control: CGPoint(x: 53, y: 45))
        p.stroke(w, sea.lighter(0.45), width: 5)
    }
    /// Stone floor behind the wall row (16×16).
    public static func stone(_ p: Pen) {
        let c = RGB(0x8E7FB0)
        p.fill(Pen.rect(0, 0, 100, 100), c.darker(0.25))
        for (x, y, w) in [(2.0, 2.0, 46.0), (52.0, 2.0, 46.0), (-22.0, 52.0, 46.0), (27.0, 52.0, 46.0), (77.0, 52.0, 46.0)] as [(CGFloat, CGFloat, CGFloat)] {
            p.fill(Pen.rect(x, y, w, 44, r: 6), c)
            p.fill(Pen.rect(x + 4, y + 4, w - 8, 8, r: 4), c.lighter(0.2))
        }
    }

    /// Sea: `wide` is the 24×24 iceberg cell; otherwise a 16×24 strip of open water (100×150).
    public static func sea(_ p: Pen, wide: Bool, phase: Int = 0) {
        let base = RGB(0x2F7FC0), h: CGFloat = wide ? 100 : 150
        p.fill(Pen.rect(0, 0, 100, h), base)
        let rows: [(CGFloat, CGFloat)] = phase == 1 ? [(34, 40), (78, 2)] : wide ? [(26, 10), (70, 46)] : [(30, 10), (80, 40), (126, 6)]
        for (y, x0) in rows {
            let w = CGMutablePath()
            w.move(to: CGPoint(x: x0, y: y))
            w.addQuadCurve(to: CGPoint(x: x0 + 22, y: y), control: CGPoint(x: x0 + 11, y: y - 9))
            w.addQuadCurve(to: CGPoint(x: x0 + 44, y: y), control: CGPoint(x: x0 + 33, y: y - 9))
            p.stroke(w, base.lighter(0.45), width: wide ? 5 : 7)
        }
    }

    /// Shots (8×8): yarn for tower cats, bullets for gun cats, arrows for archer cats.
    public static func shot(_ k: Kind, _ p: Pen) {
        switch k {
        case .sentry:
            p.shade(Pen.circle(50, 50, 38), ginger, gloss: false, lineWidth: 8)
            p.stroke(Pen.poly([(26, 40), (74, 62)]), ginger.darker(0.35), width: 9)
        case .launcher: p.shade(Pen.rect(8, 32, 84, 36, r: 18), RGB(0xFFD34E), gloss: false, lineWidth: 8)
        case .lancer:
            p.stroke(Pen.poly([(50, 4), (50, 96)]), RGB(0xE8D3A8), width: 14)
            p.fill(Pen.poly([(50, 100), (24, 64), (76, 64)]), RGB(0xD9DCE8))
        case .frost: p.fill(Pen.circle(50, 50, 36), RGB(0x9FE3FF))
        case .cache: p.fill(Pen.circle(50, 50, 36), gold)
        }
    }

    // MARK: - Hit effects (8×8 unless noted)

    /// Impact spark: small (frame 0) and big (frame 1).
    public static func spark(_ big: Bool, _ p: Pen) {
        p.fill(Pen.star(50, 50, points: 8, outer: big ? 48 : 30, inner: big ? 16 : 10, rotation: 0.2), RGB(0xFFF3B0))
        p.fill(Pen.circle(50, 50, big ? 14 : 10), .white)
    }
    /// Muzzle flash for Gun Cats.
    public static func flash(_ p: Pen) {
        p.fill(Pen.star(50, 50, points: 6, outer: 46, inner: 20), RGB(0xFFD34E))
        p.fill(Pen.circle(50, 50, 16), RGB(0xFFF8D8))
    }
    /// Snowflake shown on a slowed mouse.
    public static func snowflake(_ p: Pen) {
        for i in 0..<3 {
            let a = CGFloat(i) * .pi / 3 + .pi / 2
            p.stroke(Pen.poly([(50 + cos(a) * 42, 50 + sin(a) * 42), (50 - cos(a) * 42, 50 - sin(a) * 42)]), RGB(0xBDEBFF), width: 13)
        }
        p.fill(Pen.circle(50, 50, 12), .white)
    }
    /// Puff of smoke when a mouse is beaten (16×16): frame 0 tight, frame 1 spreading out.
    public static func poof(_ frame: Int, _ p: Pen) {
        let spread: CGFloat = frame == 0 ? 0 : 12, c = RGB(0xF4F0FA, frame == 0 ? 1 : 0.85)
        for (x, y, r) in [(50.0, 50.0, 22.0), (30.0, 40.0, 16.0), (70.0, 40.0, 16.0), (36.0, 66.0, 15.0), (66.0, 66.0, 15.0)] as [(CGFloat, CGFloat, CGFloat)] {
            p.shade(Pen.circle(50 + (x - 50) * (1 + spread / 20), 50 + (y - 50) * (1 + spread / 20), r - spread / 3), c, gloss: false, lineWidth: 3)
        }
    }

    /// Arrow in flight (16×16), pointing down; the game flips it to point up.
    public static func arrow(_ p: Pen) {
        p.stroke(Pen.poly([(50, 4), (50, 78)]), .ink, width: 13)
        p.stroke(Pen.poly([(50, 4), (50, 78)]), RGB(0xE8D3A8), width: 7)
        p.shade(Pen.poly([(50, 100), (30, 70), (70, 70)]), RGB(0xE6E8F2), gloss: false, lineWidth: 4)
        p.shade(Pen.poly([(50, 18), (34, 2), (34, 20)]), RGB(0xE8414E), gloss: false, lineWidth: 3)
        p.shade(Pen.poly([(50, 18), (66, 2), (66, 20)]), RGB(0xE8414E), gloss: false, lineWidth: 3)
    }
    /// Rat King warning (16×16): a chunky red arrow pointing up the lane it will come up, outlined in gold.
    public static func warnArrow(_ p: Pen) {
        let shape = Pen.poly([(50, 3), (97, 50), (69, 50), (69, 97), (31, 97), (31, 50), (3, 50)])
        p.stroke(shape, .ink, width: 14)
        p.stroke(shape, RGB(0xFFD21F), width: 7)
        p.shade(shape, RGB(0xE8414E), outline: false, gloss: true)
    }
    /// Bullet in flight (16×16), flying right with a speed streak; the game flips it to fly left.
    public static func bullet(_ p: Pen) {
        p.fill(Pen.rect(2, 44, 50, 12, r: 6), RGB(0xFFF3B0, 0.7))
        p.shade(Pen.rect(40, 36, 52, 28, r: 14), RGB(0xFFD34E), gloss: true, lineWidth: 5)
    }
    /// Boss health bar pieces (8×8): filled and empty.
    public static func barPiece(_ full: Bool, _ p: Pen) {   // vertical: the bar stands in the side panel
        p.fill(Pen.rect(12, 0, 76, 100), .ink)
        p.fill(Pen.rect(24, 0, 52, 100), full ? RGB(0xE8414E) : RGB(0x4A3A5E))
        if full { p.fill(Pen.rect(28, 0, 14, 100), RGB(0xFF9A9A)) }
    }
    /// Role badge for the cards: Tower burst, Gun up-down, Archer left-right, Ice snowflake, Chest plus.
    public static func badge(_ k: Kind, _ p: Pen) {
        // Gun Cats shoot left-right across the rows, Archer Cats up-down along the lanes.
        switch k {
        case .launcher:
            let w = RGB.white, bg = ArtPalette.family(.launcher)
            p.shade(Pen.circle(50, 50, 44), bg, gloss: false, lineWidth: 7)
            for dir in [-1.0, 1.0] as [CGFloat] {
                p.stroke(Pen.poly([(50 + dir * 8, 50), (50 + dir * 26, 50)]), w, width: 9)
                p.fill(Pen.poly([(50 + dir * 36, 50), (50 + dir * 22, 38), (50 + dir * 22, 62)]), w)
            }
            p.fill(Pen.circle(50, 50, 7), w)
        case .lancer:
            let w = RGB.white, bg = ArtPalette.family(.lancer)
            p.shade(Pen.circle(50, 50, 44), bg, gloss: false, lineWidth: 7)
            for dir in [-1.0, 1.0] as [CGFloat] {
                p.stroke(Pen.poly([(50, 50 + dir * 8), (50, 50 + dir * 26)]), w, width: 9)
                p.fill(Pen.poly([(50, 50 + dir * 36), (38, 50 + dir * 22), (62, 50 + dir * 22)]), w)
            }
            p.fill(Pen.circle(50, 50, 7), w)
        default: Sprite.badge(k).draw(in: p)
        }
    }

    /// Top-left corner marking a tile you can merge with (8×8): a bright-gold bracket with a dark edge.
    public static func matchCorner(_ p: Pen) {
        p.fill(Pen.poly([(0, 0), (100, 0), (100, 38), (38, 38), (38, 100), (0, 100)]), .ink)
        p.fill(Pen.poly([(12, 12), (88, 12), (88, 26), (26, 26), (26, 88), (12, 88)]), RGB(0xFFD21F))
    }
    /// Top-left corner of the cursor (8×8); the game flips it for the other corners.
    public static func cursorCorner(_ p: Pen) {
        p.fill(Pen.poly([(0, 0), (100, 0), (100, 34), (34, 34), (34, 100), (0, 100)]), .ink)
        p.fill(Pen.poly([(12, 12), (100, 12), (100, 24), (24, 24), (24, 100), (12, 100)]), .white)
    }
}
