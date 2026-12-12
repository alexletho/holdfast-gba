// swift-tools-version:5.9
// Generates source/assets.c and source/assets.h (GBAAssets) and the 3DS placeholder sprite sheets (Art3DS).
// HoldfastArt holds the drawings both share. macOS only (CoreGraphics).
import PackageDescription

let package = Package(
    name: "HoldfastAssets",
    platforms: [.macOS(.v14)],
    targets: [
        .target(name: "HoldfastCore"),
        .target(name: "HoldfastArt", dependencies: ["HoldfastCore"]),
        .executableTarget(name: "GBAAssets", dependencies: ["HoldfastCore", "HoldfastArt"]),
        .executableTarget(name: "Art3DS", dependencies: ["HoldfastCore", "HoldfastArt"]),
    ]
)
