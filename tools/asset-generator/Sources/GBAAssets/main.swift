// Converts Holdfast's vector art into GBA graphics: 8bpp tiles + one 256-colour palette per theme.
// Usage: GBAAssets <output-dir> [preview.png]
// Writes assets.h / assets.c. Image order is documented in assets.h and must match the game code.
import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers
import HoldfastCore

// MARK: - Pixel images

struct Px { var r, g, b, a: UInt8 }
struct Img {
    let w, h: Int
    var px: [Px]
    init(w: Int, h: Int) { self.w = w; self.h = h; px = Array(repeating: Px(r: 0, g: 0, b: 0, a: 0), count: w * h) }
    subscript(x: Int, y: Int) -> Px {
        get { px[y * w + x] }
        set { px[y * w + x] = newValue }
    }
}

let ink = Px(r: 42, g: 33, b: 64, a: 255)

/// Render a drawing (100×100 design space) at `size` px: supersample 4×, box-filter down,
/// threshold alpha, then add a crisp 1-px ink outline so it reads at tiny sizes.
func render(size: Int, inset: CGFloat = 0.9, outline: Bool = true, opaque: Bool = false, _ draw: (Pen) -> Void) -> Img {
    let ss = 4, big = size * ss
    let ctx = CGContext(data: nil, width: big, height: big, bitsPerComponent: 8, bytesPerRow: big * 4,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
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
    let data = ctx.data!.assumingMemoryBound(to: UInt8.self)
    var out = Img(w: size, h: size)
    for y in 0..<size {
        for x in 0..<size {
            var r = 0, g = 0, b = 0, a = 0
            for dy in 0..<ss {
                for dx in 0..<ss {
                    let i = ((y * ss + dy) * big + (x * ss + dx)) * 4
                    r += Int(data[i]); g += Int(data[i + 1]); b += Int(data[i + 2]); a += Int(data[i + 3])
                }
            }
            let n = ss * ss
            if opaque || a / n >= 110 {
                let aa = max(1, a)
                out[x, y] = Px(r: UInt8(min(255, r * 255 / aa)), g: UInt8(min(255, g * 255 / aa)), b: UInt8(min(255, b * 255 / aa)), a: 255)
            }
        }
    }
    if outline {
        let src = out
        for y in 0..<size {
            for x in 0..<size where src[x, y].a == 0 {
                let near = [(1, 0), (-1, 0), (0, 1), (0, -1)].contains { (dx, dy) in
                    let nx = x + dx, ny = y + dy
                    return nx >= 0 && ny >= 0 && nx < size && ny < size && src[nx, ny].a > 0
                }
                if near { out[x, y] = ink }
            }
        }
    }
    return out
}

/// Like render, for any size: the design space is 100 units wide and 100·h/w tall.
func renderWH(_ w: Int, _ h: Int, outline: Bool = true, opaque: Bool = false, _ draw: (Pen) -> Void) -> Img {
    let ss = 4, bw = w * ss, bh = h * ss
    let ctx = CGContext(data: nil, width: bw, height: bh, bitsPerComponent: 8, bytesPerRow: bw * 4,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    let s = CGFloat(bw) / 100
    ctx.translateBy(x: 0, y: CGFloat(bh))
    ctx.scaleBy(x: s, y: -s)
    var pen = Pen(ctx: ctx)
    pen.line = 6
    draw(pen)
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
            if opaque || a / n >= 110 {
                let aa = max(1, a)
                out[x, y] = Px(r: UInt8(min(255, r * 255 / aa)), g: UInt8(min(255, g * 255 / aa)), b: UInt8(min(255, b * 255 / aa)), a: 255)
            }
        }
    }
    if outline {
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

func sprite(_ s: Sprite, size: Int = 16, inset: CGFloat = 0.9, outline: Bool = true, opaque: Bool = false) -> Img {
    render(size: size, inset: inset, outline: outline, opaque: opaque) { s.draw(in: $0) }
}

/// A built piece standing on its level pedestal.
func builtPiece(_ theme: ArtTheme, _ k: Kind, tier: Int) -> Img {
    render(size: 16, inset: 0.94) { p in
        Sprite.pedestal(tier: tier).draw(in: p)
        p.ctx.saveGState(); p.ctx.translateBy(x: 6, y: -2); p.ctx.scaleBy(x: 0.88, y: 0.88)
        Sprite.piece(theme, k, built: true).draw(in: p)
        p.ctx.restoreGState()
    }
}

func solid(_ c: Px, size: Int = 16) -> Img {
    var i = Img(w: size, h: size)
    for k in i.px.indices { i.px[k] = c }
    return i
}

func pxColor(_ r: Double, _ g: Double, _ b: Double) -> Px { Px(r: UInt8(r * 255), g: UInt8(g * 255), b: UInt8(b * 255), a: 255) }

// Small shared icons (100×100 design space).
func heartIcon(_ p: Pen) {
    let h = CGMutablePath()
    h.move(to: CGPoint(x: 50, y: 88))
    h.addCurve(to: CGPoint(x: 8, y: 38), control1: CGPoint(x: 30, y: 72), control2: CGPoint(x: 8, y: 58))
    h.addArc(center: CGPoint(x: 29, y: 34), radius: 21, startAngle: .pi, endAngle: 0, clockwise: false)
    h.addArc(center: CGPoint(x: 71, y: 34), radius: 21, startAngle: .pi, endAngle: 0, clockwise: false)
    h.addCurve(to: CGPoint(x: 50, y: 88), control1: CGPoint(x: 92, y: 58), control2: CGPoint(x: 70, y: 72))
    p.shade(h, RGB(0xF2414E), outline: false)
}
func sunIcon(_ p: Pen) { p.shade(Pen.star(50, 50, points: 8, outer: 48, inner: 30), RGB(0xFFD34E), outline: false) }
func moonIcon(_ p: Pen) {
    p.fill(Pen.circle(50, 50, 44), RGB(0xFFE07A))
    p.punch(Pen.circle(72, 36, 38))
}
func swapIcon(_ p: Pen) {
    p.fill(Pen.poly([(8, 34), (40, 8), (40, 24), (92, 24), (92, 44), (40, 44), (40, 60)]), .white)
    p.fill(Pen.poly([(92, 66), (60, 40), (60, 56), (8, 56), (8, 76), (60, 76), (60, 92)]), .white)
}
func arrowIcon(_ p: Pen) {
    let m = CGMutablePath()
    m.move(to: CGPoint(x: 18, y: 66)); m.addLine(to: CGPoint(x: 50, y: 34)); m.addLine(to: CGPoint(x: 82, y: 66))
    p.stroke(m, .ink, width: 26)
    p.stroke(m, RGB(0xFF4A4A), width: 14)
}
func cursorImage() -> Img {
    var i = Img(w: 16, h: 16)
    let white = Px(r: 255, g: 255, b: 255, a: 255)
    for k in 0..<16 {
        for (x, y) in [(k, 0), (k, 15), (0, k), (15, k)] { i[x, y] = ink }
        for (x, y) in [(k, 1), (k, 14), (1, k), (14, k)] where k >= 1 && k <= 14 { i[x, y] = white }
    }
    // Open the middle of each side so the piece stays visible: corner brackets.
    for k in 5...10 {
        for (x, y) in [(k, 0), (k, 1), (k, 14), (k, 15), (0, k), (1, k), (14, k), (15, k)] { i[x, y] = Px(r: 0, g: 0, b: 0, a: 0) }
    }
    return i
}
func dot(_ c: RGB) -> Img { render(size: 8, inset: 0.75) { $0.shade(Pen.circle(50, 50, 40), c, outline: false) } }

/// Iceberg (boulder / asteroid by theme) with its level shown as gems along the bottom.
func icebergImage(_ art: ArtTheme, tier: Int) -> Img {
    render(size: 16, inset: 0.98) { p in
        p.ctx.saveGState(); p.ctx.translateBy(x: 4, y: -4); p.ctx.scaleBy(x: 0.92, y: 0.92)
        ObstacleArt.draw(art, cracked: false, p)
        p.ctx.restoreGState()
        for i in 0..<tier {
            let x = 50 + CGFloat(i) * 15 - CGFloat(tier - 1) * 7.5
            p.shade(Pen.star(x, 90, points: 4, outer: 9, inner: 4, rotation: 0), ArtPalette.tier(tier).lighter(0.2), gloss: false, lineWidth: 2.5)
        }
    }
}
/// One cell of the water row under the board: pond / open space / sea.
func waterImage(_ art: ArtTheme) -> Img {
    render(size: 16, inset: 1, outline: false, opaque: true) { p in
        switch art {
        case .garden, .reef:
            let base = art == .garden ? RGB(0x3E9CB8) : RGB(0x2F7FC0)
            p.fill(Pen.rect(0, 0, 100, 100), base)
            for (y, x0) in [(30.0, 8.0), (72.0, 52.0)] {
                let w = CGMutablePath()
                w.move(to: CGPoint(x: x0, y: y))
                w.addQuadCurve(to: CGPoint(x: x0 + 20, y: y), control: CGPoint(x: x0 + 10, y: y - 8))
                w.addQuadCurve(to: CGPoint(x: x0 + 40, y: y), control: CGPoint(x: x0 + 30, y: y - 8))
                p.stroke(w, base.lighter(0.45), width: 6)
            }
        case .outpost:
            p.fill(Pen.rect(0, 0, 100, 100), RGB(0x141634))
            p.dots([(18, 22), (70, 14), (48, 58), (86, 70), (24, 84)], r: 3.5, RGB(0xCFE6FF))
        }
    }
}

// MARK: - Theme image sets (order matters: see assets.h)

struct ThemeSet {
    let name: String
    let art: ArtTheme
    let background: Px
    let accent: Px
    var bg16: [Img] = []
    var obj16: [Img] = []
    var obj32: [Img] = []
    var obj8: [Img] = []
}

func buildSet(_ name: String, _ art: ArtTheme, bg: Px, accent: Px) -> ThemeSet {
    var t = ThemeSet(name: name, art: art, background: bg, accent: accent)
    var pieces: [Img] = Kind.allCases.map { sprite(.piece(art, $0, built: false), inset: 1.02) }  // 0..4 raw
    for k in Kind.allCases { for tier in 1...4 { pieces.append(builtPiece(art, k, tier: tier)) } }  // 5..24 built
    t.bg16 = pieces
    t.bg16.append(sprite(.ground(art, alt: false), inset: 1, outline: false, opaque: true))   // 25
    t.bg16.append(sprite(.ground(art, alt: true), inset: 1, outline: false, opaque: true))    // 26
    for w in WallKind.allCases { t.bg16.append(sprite(.wall(art, w), inset: 1, outline: false)) } // 27..29
    t.bg16.append(solid(bg))                                                                  // 30 sky/sea
    t.bg16.append(solid(Px(r: 30, g: 24, b: 46, a: 255)))                                     // 31 dark backing
    let icebergs = (1...4).map { icebergImage(art, tier: $0) }
    t.bg16 += icebergs                                                                        // 32..35 iceberg I-IV
    t.bg16.append(waterImage(art))                                                            // 36 water

    t.obj16 = pieces                                                                          // 0..24 same as board
    for e in [EnemyType.grunt, .runner, .brute] { t.obj16.append(sprite(.enemy(art, e))) }    // 25..27
    t.obj16.append(cursorImage())                                                             // 28
    t.obj16.append(render(size: 16, inset: 1, outline: false, arrowIcon))                    // 29
    for k in Kind.allCases { t.obj16.append(sprite(.badge(k), inset: 0.85)) }                // 30..34
    t.obj16 += icebergs                                                                       // 35..38 iceberg I-IV

    t.obj32 = [sprite(.enemy(art, .boss), size: 32),                                          // 0 boss
               sprite(.guide(art, talking: false), size: 32, inset: 0.95),                    // 1 guide
               sprite(.guide(art, talking: true), size: 32, inset: 0.95)]                     // 2 guide talking

    t.obj8 = [render(size: 8, inset: 0.9, outline: false, heartIcon),                         // 0 heart
              render(size: 8, inset: 0.9, outline: false, swapIcon),                          // 1 moves
              render(size: 8, inset: 0.95, outline: false, sunIcon),                          // 2 sun
              render(size: 8, inset: 0.95, outline: false, moonIcon)]                         // 3 moon
    for k in Kind.allCases { t.obj8.append(dot(ArtPalette.family(k).lighter(0.3))) }         // 4..8 shots
    return t
}

// MARK: - Palette (median cut over 15-bit colours)

func rgb15(_ p: Px) -> Int { (Int(p.r) >> 3) | ((Int(p.g) >> 3) << 5) | ((Int(p.b) >> 3) << 10) }
func comps(_ c: Int) -> (Int, Int, Int) { (c & 31, (c >> 5) & 31, (c >> 10) & 31) }

func medianCut(_ counts: [Int: Int], colors maxColors: Int) -> [Int] {
    if counts.count <= maxColors { return Array(counts.keys).sorted() }
    var boxes: [[(Int, Int)]] = [counts.map { ($0.key, $0.value) }]
    while boxes.count < maxColors {
        // Split the box with the largest (range × weight).
        var bestI = -1, bestScore = -1
        for (i, b) in boxes.enumerated() where b.count > 1 {
            var lo = [31, 31, 31], hi = [0, 0, 0], w = 0
            for (c, n) in b {
                let v = comps(c); let a = [v.0, v.1, v.2]
                for k in 0..<3 { lo[k] = min(lo[k], a[k]); hi[k] = max(hi[k], a[k]) }
                w += n
            }
            let range = (0..<3).map { hi[$0] - lo[$0] }.max()!
            let score = range * Int(Double(w).squareRoot())
            if score > bestScore { bestScore = score; bestI = i }
        }
        if bestI < 0 { break }
        let b = boxes.remove(at: bestI)
        var lo = [31, 31, 31], hi = [0, 0, 0]
        for (c, _) in b { let v = comps(c); let a = [v.0, v.1, v.2]; for k in 0..<3 { lo[k] = min(lo[k], a[k]); hi[k] = max(hi[k], a[k]) } }
        let axis = (0..<3).max { hi[$0] - lo[$0] < hi[$1] - lo[$1] }!
        let sorted = b.sorted { let x = comps($0.0), y = comps($1.0); return [x.0, x.1, x.2][axis] < [y.0, y.1, y.2][axis] }
        let total = sorted.reduce(0) { $0 + $1.1 }
        var acc = 0, cut = 1
        for (i, e) in sorted.enumerated() { acc += e.1; if acc * 2 >= total { cut = max(1, min(sorted.count - 1, i + 1)); break } }
        boxes.append(Array(sorted[..<cut])); boxes.append(Array(sorted[cut...]))
    }
    return boxes.map { b in
        var r = 0, g = 0, bl = 0, w = 0
        for (c, n) in b { let v = comps(c); r += v.0 * n; g += v.1 * n; bl += v.2 * n; w += n }
        return (r / w) | ((g / w) << 5) | ((bl / w) << 10)
    }
}

func nearest(_ c: Int, _ pal: [Int]) -> Int {
    let a = comps(c)
    var best = 0, bestD = Int.max
    for (i, p) in pal.enumerated() {
        let b = comps(p)
        let d = (a.0 - b.0) * (a.0 - b.0) * 3 + (a.1 - b.1) * (a.1 - b.1) * 4 + (a.2 - b.2) * (a.2 - b.2) * 2
        if d < bestD { bestD = d; best = i }
    }
    return best
}

/// Index 0 = transparent/backdrop, 1..239 art colours, 240..255 reserved for the game's text colours.
func buildPalette(_ t: ThemeSet) -> [Int] {
    var counts: [Int: Int] = [:]
    for img in t.bg16 + t.obj16 + t.obj32 + t.obj8 { for p in img.px where p.a > 0 { counts[rgb15(p), default: 0] += 1 } }
    let art = medianCut(counts, colors: 239)
    var pal = [rgb15(t.background)] + art
    while pal.count < 256 { pal.append(0) }
    return pal
}

/// 8bpp tiles: each image becomes (w/8)×(h/8) tiles, row-major, 64 bytes per tile.
func tiles(_ img: Img, _ pal: [Int], cache: inout [Int: UInt8]) -> [UInt8] {
    var out: [UInt8] = []
    for ty in 0..<(img.h / 8) {
        for tx in 0..<(img.w / 8) {
            for y in 0..<8 {
                for x in 0..<8 {
                    let p = img[tx * 8 + x, ty * 8 + y]
                    if p.a == 0 { out.append(0); continue }
                    let c = rgb15(p)
                    if let i = cache[c] { out.append(i); continue }
                    let artPal = Array(pal[1..<240])
                    let i = UInt8(1 + nearest(c, artPal))
                    cache[c] = i
                    out.append(i)
                }
            }
        }
    }
    return out
}

// MARK: - Font (ASCII 32..126 as 8×8 one-bit rows, bit 7 = leftmost pixel)

func fontMask() -> [UInt8] {
    precondition(FONT_5X7.count == 95)
    var out: [UInt8] = []
    for glyph in FONT_5X7 {
        let rows = glyph.split(separator: " ")
        precondition(rows.count == 8 && rows.allSatisfy { $0.count == 5 })
        for r in rows {
            var row: UInt8 = 0
            for (x, ch) in r.enumerated() where ch == "#" { row |= UInt8(0x80 >> x) }
            out.append(row)
        }
    }
    return out
}

// MARK: - Output

func cArray<T>(_ name: String, _ type: String, _ values: [T], perLine: Int = 16, fmt: (T) -> String) -> String {
    var s = "const \(type) \(name)[\(values.count)] __attribute__((aligned(4))) = {\n"
    for i in stride(from: 0, to: values.count, by: perLine) {
        s += "    " + values[i..<min(values.count, i + perLine)].map(fmt).joined(separator: ",") + ",\n"
    }
    return s + "};\n"
}

let args = CommandLine.arguments
let outDir = URL(fileURLWithPath: args[1])

// ---- The cat set (the GBA version has one theme; see CatArt.swift) ----
let background = pxColor(0.30, 0.24, 0.42), accent = pxColor(1.0, 0.62, 0.25)
func piece(_ size: Int, _ k: Kind, _ tier: Int) -> Img {
    if tier == 0 { return render(size: size, inset: 1.0) { CatArt.raw(k, $0) } }
    // Built pieces sit on a card in their family colour, with a role badge (top right) and level stars (bottom).
    // The card gets deeper and richer each level (pale I -> full colour IV with a glow), so levels read at a glance.
    return render(size: size, inset: 1.0) { p in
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
// The board art is drawn (vector art in CatArt.swift), rendered at 24x24: one cell = 3x3 background tiles.
var pieces: [Img] = Kind.allCases.map { piece(24, $0, 0) }                                       // 0..4 raw
for k in Kind.allCases { for t in 1...4 { pieces.append(piece(24, k, t)) } }                    // 5..24 built
let icebergs = (1...4).map { t in render(size: 24, inset: 1.0) { CatArt.icebergCat(t, $0) } }
let cells = pieces + icebergs                                                                    // 0..24 pieces, 25..28 icebergs
// Wall slots are 24x16 (the wall art is drawn 100 x 66.7).
let walls = WallKind.allCases.map { w in renderWH(24, 16, outline: false) { CatArt.wall(w, $0) } }
// Background textures: two rug shades (24x24, a checkerboard under the cells), 16x16 sea and stone, 24x16 shore.
let rugs = [false, true].map { alt in render(size: 24, inset: 1, outline: false, opaque: true) { CatArt.ground(alt: alt, $0) } }
let textures = [render(size: 16, inset: 1, outline: false, opaque: true) { CatArt.sea($0, wide: true) },
                render(size: 16, inset: 1, outline: false, opaque: true) { CatArt.stone($0) },
                render(size: 16, inset: 1, outline: false, opaque: true) { CatArt.sea($0, wide: true, phase: 1) },
                renderWH(24, 16, outline: false, opaque: true) { CatArt.shore($0) }]
let solids = [solid(background, size: 8), solid(Px(r: 30, g: 24, b: 46, a: 255), size: 8)]
// Sprites. 32x32: Rat King, guide, guide talking, then mouse/shrew/rat (about 23 px, a bit bigger than a cell's cat).
let obj32 = [render(size: 32) { CatArt.enemy(.boss, $0) },
             render(size: 32, inset: 0.95) { CatArt.guide(talking: false, $0) },
             render(size: 32, inset: 0.95) { CatArt.guide(talking: true, $0) }]
    + [EnemyType.grunt, .runner, .brute].map { e in render(size: 32, inset: 0.72) { CatArt.enemy(e, $0) } }
let obj16 = (0..<2).map { f in render(size: 16, inset: 0.95) { CatArt.poof(f, $0) } }
    + [render(size: 16, inset: 1, outline: false) { CatArt.arrow($0) }, render(size: 16, inset: 1, outline: false) { CatArt.bullet($0) },
       render(size: 16, inset: 1, outline: false) { CatArt.warnArrow($0) }]
// 8x8: heart, moves, sun, moon, shots by kind (Tower, Gun, Archer, Ice, Chest), cursor corner, sparks, flash, snowflake, bar.
let obj8 = [render(size: 8, inset: 0.9, outline: false, heartIcon), render(size: 8, inset: 0.9, outline: false, swapIcon),
            render(size: 8, inset: 0.95, outline: false, sunIcon), render(size: 8, inset: 0.95, outline: false, moonIcon)]
    + Kind.allCases.map { k in render(size: 8, inset: 0.85, outline: false) { CatArt.shot(k, $0) } }
    + [render(size: 8, inset: 1, outline: false) { CatArt.cursorCorner($0) }]
    + [render(size: 8, inset: 1, outline: false) { CatArt.spark(false, $0) }, render(size: 8, inset: 1, outline: false) { CatArt.spark(true, $0) },
       render(size: 8, inset: 1, outline: false) { CatArt.flash($0) }, render(size: 8, inset: 1, outline: false) { CatArt.snowflake($0) },
       render(size: 8, inset: 1, outline: false) { CatArt.barPiece(true, $0) }, render(size: 8, inset: 1, outline: false) { CatArt.barPiece(false, $0) },
       render(size: 8, inset: 1, outline: false) { CatArt.matchCorner($0) }]

// Blinks: each cat cell drawn again with closed eyes. Only the pixels that change are kept, as one small sprite
// (16x8, 32x8, 16x16 or 32x16) placed over the cell; the game shows it for a few frames now and then.
struct Blink { let img: Img; let x: Int; let y: Int; let shape: Int }   // shape: the game's SZ16x8=3, SZ32x8=5, SZ16=1, SZ32x16=6
func blinkCell(_ i: Int) -> Blink? {
    let isCat = (5..<21).contains(i) || (25..<29).contains(i)   // Tower/Gun/Archer/Ice cats I-IV and iceberg cats
    guard isCat else { return nil }
    CatArt.closedEyes = true
    let shut = i >= 25 ? render(size: 24, inset: 1.0) { CatArt.icebergCat(i - 24, $0) }
                       : piece(24, Kind.allCases[(i - 5) / 4], (i - 5) % 4 + 1)
    CatArt.closedEyes = false
    let open = cells[i]
    var x0 = 99, y0 = 99, x1 = -1, y1 = -1
    for y in 0..<24 { for x in 0..<24 where rgb15(open[x, y]) != rgb15(shut[x, y]) || open[x, y].a != shut[x, y].a {
        x0 = min(x0, x); y0 = min(y0, y); x1 = max(x1, x); y1 = max(y1, y)
    } }
    guard x1 >= 0 else { return nil }
    let bw = x1 - x0 + 1, bh = y1 - y0 + 1
    let (w, h, shape) = bw <= 16 && bh <= 8 ? (16, 8, 3) : bh <= 8 ? (32, 8, 5) : bw <= 16 && bh <= 16 ? (16, 16, 1) : (32, 16, 6)
    precondition(bh <= 16, "blink overlay too tall for cell \(i)")
    let ox = max(0, min(x0, 24 - w)), oy = max(0, min(y0, 24 - h))
    var img = Img(w: w, h: h)
    for y in 0..<h { for x in 0..<w {
        let sx = ox + x, sy = oy + y
        guard sx < 24, sy < 24, sx >= x0, sx <= x1, sy >= y0, sy <= y1 else { continue }
        if rgb15(open[sx, sy]) != rgb15(shut[sx, sy]) || open[sx, sy].a != shut[sx, sy].a { img[x, y] = shut[sx, sy] }
    } }
    return Blink(img: img, x: ox, y: oy, shape: shape)
}
let blinks = (0..<cells.count).map(blinkCell)

let all = cells + walls + rugs + textures + solids + obj32 + obj16 + obj8 + blinks.compactMap { $0?.img }
var counts: [Int: Int] = [:]
for img in all { for p in img.px where p.a > 0 { counts[rgb15(p), default: 0] += 1 } }
var pal = [rgb15(background)] + medianCut(counts, colors: 239)
while pal.count < 256 { pal.append(0) }
var cache: [Int: UInt8] = [:]
/// A 24x24 image as sprite chunks for the GBA's 1D mapping: 16x16 (top left), 8x16 (right), 16x8 (bottom), 8x8 (corner).
func chunked(_ img: Img) -> [UInt8] {
    let t = tiles(img, pal, cache: &cache)
    func tile(_ i: Int) -> ArraySlice<UInt8> { t[(i * 64)..<(i * 64 + 64)] }
    return [0, 1, 3, 4, 2, 5, 6, 7, 8].flatMap { Array(tile($0)) }
}
let bgBlob = (cells + walls + rugs + textures + solids).flatMap { tiles($0, pal, cache: &cache) }
let objBase = cells.flatMap(chunked) + (obj32 + obj16 + obj8).flatMap { tiles($0, pal, cache: &cache) }
var blinkTable: [String] = []
var blinkBlob: [UInt8] = []
for b in blinks {
    guard let b = b else { blinkTable.append("{-1, 0, 0, 0}"); continue }
    blinkTable.append("{OT_BLINK0 + \(blinkBlob.count / 32), \(b.x), \(b.y), \(b.shape)}")
    blinkBlob += tiles(b.img, pal, cache: &cache)
}
let objBlob = objBase + blinkBlob
precondition(bgBlob.count / 64 + 1 <= 384, "BG tiles must fit charblocks 2-3 below the screen maps")
precondition(objBlob.count <= 32768, "sprite tiles must fit in 32 KB")

let h = """
// Generated by GBAAssets (HoldfastCore). Do not edit.
// One theme: cats vs mice. 24x24 cells; wall on top, mice come up from the sea.
#ifndef HOLDFAST_ASSETS_H
#define HOLDFAST_ASSETS_H
#include <stdint.h>

// BG tiles (8bpp, loaded at tile 1). Cell images, 24x24 (3x3 tiles): 0..4 raw, 5..24 built (5 + kind*4 + tier-1),
// 25..28 iceberg cat I-IV. Walls 24x16 (3x2): wall, window, door. Rugs 24x24: plain, alt. Textures 16x16 (2x2):
// sea, stone, sea (second frame of the waves). Shore 24x16 (the ledge under each column). Single tiles: sky, backing.
#define CI_BUILT(kind, tier) (5 + (kind) * 4 + (tier) - 1)
#define CI_ICEBERG(tier) (25 + (tier) - 1)
#define CELL_COUNT 29
#define TEX_SEA 0
#define TEX_STONE 1
#define TEX_SEA2 2
#define SOLID_SKY 0
#define SOLID_BACKING 1
#define BGT_CELL(i) (1 + (i) * 9)
#define BGT_WALL(w) (1 + CELL_COUNT * 9 + (w) * 6)
#define BGT_RUG(alt) (BGT_WALL(3) + (alt) * 9)
#define BGT_TEX(i) (BGT_RUG(2) + (i) * 4)
#define BGT_SHORE BGT_TEX(3)
#define BGT_SOLID(i) (BGT_SHORE + 6 + (i))

// Sprites, in 32-byte units (an 8bpp 8x8 tile is 2 units).
// OBJ24: cells 0..28 as above, each in 4 chunks: +0 16x16 top left, +8 8x16 right, +12 16x8 bottom, +16 8x8 corner.
// OBJ32: 0 Rat King (walking up), 1 guide, 2 guide talking, 3..5 mouse/shrew/rat (walking up).
// OBJ16: 0,1 puff, 2 arrow (down), 3 bullet (right), 4 Rat King warning arrow (up).
// OBJ8: 0 heart, 1 moves, 2 sun, 3 moon, 4..8 shots by kind, 9 cursor corner, 10/11 spark, 12 flash, 13 snowflake,
//       14/15 boss bar full/empty, 16 merge-partner corner (green).
#define OBJ32_COUNT 6
#define OBJ16_COUNT 5
#define OBJ8_COUNT 17
#define OT_24(i) ((i) * 18)
#define OT_32(i) (OT_24(CELL_COUNT) + (i) * 32)
#define OT_16(i) (OT_32(OBJ32_COUNT) + (i) * 8)
#define OT_8(i) (OT_16(OBJ16_COUNT) + (i) * 2)
#define O32_BOSS 0
#define O32_GUIDE 1
#define O32_GUIDE_TALK 2
#define O32_MOUSE(type) (3 + (type))
#define O16_POOF(frame) (frame)
#define O16_ARROW 2
#define O16_BULLET 3
#define O16_WARN 4
#define O8_HEART 0
#define O8_MOVES 1
#define O8_SUN 2
#define O8_MOON 3
#define O8_SHOT(kind) (4 + (kind))
#define O8_CORNER 9
#define O8_SPARK 10
#define O8_SPARK_BIG 11
#define O8_FLASH 12
#define O8_SNOW 13
#define O8_BAR_FULL 14
#define O8_BAR_EMPTY 15
#define O8_MATCH 16
// Blink overlays (after OBJ8): for each cell image, where its closed-eyes sprite is (ot < 0 = none), its offset in
// the cell and its size (the game's SZ_ value).
#define OT_BLINK0 OT_8(OBJ8_COUNT)
typedef struct { int16_t ot; int8_t x, y; uint8_t size; } BlinkOverlay;
extern const BlinkOverlay BLINKS[CELL_COUNT];

typedef struct {
    const uint16_t *pal;            // 256 colours (0 = backdrop, 240..255 free for text)
    const uint8_t *bg;              // BG tiles, loaded at BG tile 1
    uint32_t bgBytes;
    const uint8_t *obj;             // sprite tiles, loaded at sprite tile 0
    uint32_t objBytes;
    uint16_t accent, background, panel;
} ThemeAssets;

extern const ThemeAssets THEMES[1];
extern const uint8_t FONT_MASK[95 * 8];   // ASCII 32..126, 8 rows each, bit 7 = leftmost

#endif

"""
var c = "// Generated by GBAAssets (HoldfastCore). Do not edit.\n#include \"assets.h\"\n\n"
c += cArray("pal_cats", "uint16_t", pal, perLine: 12) { String(format: "0x%04X", $0) }
c += cArray("bg_cats", "uint8_t", bgBlob, perLine: 32) { String($0) }
c += cArray("obj_cats", "uint8_t", objBlob, perLine: 32) { String($0) }
c += "const BlinkOverlay BLINKS[CELL_COUNT] = {\n    " + blinkTable.joined(separator: ", ") + "\n};\n"
c += cArray("FONT_MASK", "uint8_t", fontMask(), perLine: 16) { String(format: "0x%02X", $0) }
let bgc = comps(rgb15(background))
let panel = (bgc.0 * 6 / 10) | ((bgc.1 * 6 / 10) << 5) | ((bgc.2 * 6 / 10) << 10)
c += "const ThemeAssets THEMES[1] = {\n    {pal_cats, bg_cats, \(bgBlob.count), obj_cats, \(objBlob.count), \(rgb15(accent)), \(rgb15(background)), \(panel)},\n};\n"
try! h.write(to: outDir.appendingPathComponent("assets.h"), atomically: true, encoding: .utf8)
try! c.write(to: outDir.appendingPathComponent("assets.c"), atomically: true, encoding: .utf8)
print("cats: \(counts.count) colours -> 239; BG \(bgBlob.count / 64 + 1) tiles, sprites \(objBlob.count / 64) tiles (blinks \(blinkBlob.count / 64))")
print("wrote assets.h / assets.c")
func back(_ img: Img) -> Img {
    var o = img
    for i in o.px.indices where o.px[i].a > 0 {
        let v = comps(pal[Int(cache[rgb15(o.px[i])]!)])
        o.px[i] = Px(r: UInt8(v.0 * 255 / 31), g: UInt8(v.1 * 255 / 31), b: UInt8(v.2 * 255 / 31), a: 255)
    }
    return o
}
let previewRows: [[Img]] = [Array(cells[0..<5]) + Array(cells[25...]) + walls, Array(pieces[5..<25]), obj32 + obj16 + obj8]

// Optional preview sheet (4× scale).
if args.count > 2 {
    let scale = 4, cols = 34
    let W = cols * 32 * scale / 2, H = previewRows.count * 32 * scale
    let ctx = CGContext(data: nil, width: W, height: H, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.setFillColor(CGColor(srgbRed: 0.3, green: 0.3, blue: 0.35, alpha: 1)); ctx.fill(CGRect(x: 0, y: 0, width: W, height: H))
    ctx.interpolationQuality = .none
    for (r, row) in previewRows.enumerated() {
        var x = 0
        for img in row {
            var bytes = [UInt8](); for p in img.px { bytes += [p.r, p.g, p.b, p.a] }
            let provider = CGDataProvider(data: Data(bytes) as CFData)!
            let cg = CGImage(width: img.w, height: img.h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: img.w * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.last.rawValue), provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
            ctx.draw(cg, in: CGRect(x: x, y: H - (r + 1) * 32 * scale, width: img.w * scale, height: img.h * scale))
            x += img.w * scale + 4
        }
    }
    let dest = CGImageDestinationCreateWithURL(URL(fileURLWithPath: args[2]) as CFURL, UTType.png.identifier as CFString, 1, nil)!
    CGImageDestinationAddImage(dest, ctx.makeImage()!, nil)
    CGImageDestinationFinalize(dest)
    print("wrote preview")
}
