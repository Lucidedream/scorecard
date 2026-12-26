// swift-tools-version: 6.0
import PackageDescription

let package = Package(
    name: "ScorecardCore",
    platforms: [
        .iOS(.v17),
        .macOS(.v14),
    ],
    products: [
        .library(name: "ScorecardCore", targets: ["ScorecardCore"]),
    ],
    targets: [
        .target(name: "ScorecardCore"),
        .executableTarget(name: "ScorecardCoreCheck", dependencies: ["ScorecardCore"]),
        .testTarget(name: "ScorecardCoreTests", dependencies: ["ScorecardCore"]),
    ]
)
