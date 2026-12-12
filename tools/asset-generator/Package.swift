// swift-tools-version:5.9
// Generates source/assets.c and source/assets.h (all of Holdfast's pixel art, palettes and font). macOS only (CoreGraphics).
import PackageDescription

let package = Package(
    name: "HoldfastAssets",
    platforms: [.macOS(.v14)],
    targets: [
        .target(name: "HoldfastCore"),
        .executableTarget(name: "GBAAssets", dependencies: ["HoldfastCore"]),
    ]
)
