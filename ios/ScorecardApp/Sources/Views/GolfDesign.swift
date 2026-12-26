import ScorecardCore
import SwiftUI
import UIKit

enum ClubTheme: String, CaseIterable {
    case warmHeritage, monochrome
    case augusta, pgaChampionship, usOpen, theOpen

    static func closestMajor(on date: Date) -> ClubTheme {
        forMajor(GolfMajor.closest(to: date))
    }

    static func forMajor(_ major: GolfMajor) -> ClubTheme {
        switch major {
        case .masters: .augusta
        case .pgaChampionship: .pgaChampionship
        case .usOpen: .usOpen
        case .theOpen: .theOpen
        }
    }

    var title: String {
        switch self {
        case .warmHeritage: "Warm Heritage"
        case .monochrome: "Monochrome"
        case .augusta: "Augusta"
        case .pgaChampionship: "PGA Championship"
        case .usOpen: "U.S. Open"
        case .theOpen: "The Open"
        }
    }

    var major: GolfMajor? {
        switch self {
        case .warmHeritage, .monochrome: nil
        case .augusta: .masters
        case .pgaChampionship: .pgaChampionship
        case .usOpen: .usOpen
        case .theOpen: .theOpen
        }
    }

    var isMajor: Bool { major != nil }

    var tournamentName: String { self == .augusta ? "The Masters" : title }

    var artwork: String? {
        switch self {
        case .warmHeritage, .monochrome: nil
        case .augusta: "Masters"
        case .pgaChampionship: "Pga"
        case .usOpen: "Us"
        case .theOpen: "Links"
        }
    }

    var emblem: ImageResource? {
        switch self {
        case .warmHeritage, .monochrome: nil
        case .augusta: .azaleaBloom
        case .pgaChampionship: .championshipCup
        case .usOpen: .starShield
        case .theOpen: .linksJug
        }
    }

    var palette: ClubPalette {
        switch self {
        case .warmHeritage: .warmHeritage
        case .monochrome: .monochrome
        case .augusta: .augusta
        case .pgaChampionship: .pgaChampionship
        case .usOpen: .usOpen
        case .theOpen: .theOpen
        }
    }

    func palette(on date: Date) -> ClubPalette {
        var colors = palette
        colors.tournament = major?.currentOrNext(on: date)
        return colors
    }
}

extension ArchivedRoundEntry {
    func cardPalette(fallback: ClubPalette) -> ClubPalette {
        guard let edition, let theme = ClubTheme(rawValue: edition.themeID) else { return fallback }
        return theme.palette
    }
}

extension CardEdition {
    var imprint: String {
        let name = ClubTheme(rawValue: themeID)?.title ?? "Clubhouse"
        return "\(name) · No. \(String(format: "%04d", number))"
    }
}

extension EnvironmentValues {
    @Entry var clubPalette: ClubPalette = .warmHeritage
}

struct ClubPalette {
    let theme: ClubTheme
    var tournament: GolfMajor.Tournament?
    var finalSunday: Bool { tournament?.status == .round(4) }
    var isMonochrome: Bool { theme == .monochrome }
    let accent: Color
    let fairway: Color
    let linen: Color
    let brass: Color
    let paper: Color
    let stock: Color
    let ink: Color
    let graphite: Color
    let saddle: Color
    let claret: Color
    let sage: Color
    let ochre: Color
    let wash: Color
    var rule: Color { ink.opacity(0.22) }
    var currentHoleFill: Color { theme.isMajor ? coverAccent : accent }
    var currentHoleInk: Color {
        if theme == .usOpen && !finalSunday { return linen }
        return theme.isMajor ? fairway : paper
    }
    var coverAccent: Color {
        if finalSunday { return Color(red: 1, green: 0.83, blue: 0.42) }
        return theme.isMajor ? brass : linen
    }

    func displayFont(_ style: Font.TextStyle) -> Font {
        let size: CGFloat = switch style {
        case .title: 28
        case .title2: 22
        case .title3: 20
        default: 17
        }
        switch theme {
        case .augusta: return .custom("Baskerville-SemiBold", size: size + 1, relativeTo: style)
        case .pgaChampionship: return .custom("Georgia-Bold", size: size, relativeTo: style)
        case .usOpen: return .custom("AmericanTypewriter-Bold", size: size, relativeTo: style)
        case .theOpen: return .custom("HoeflerText-Regular", size: size + 2, relativeTo: style)
        case .warmHeritage, .monochrome: return .club(style)
        }
    }

    @ViewBuilder
    var printTexture: some View {
        if let artwork = theme.artwork {
            Image(artwork + "Stock")
                .resizable(resizingMode: .tile)
                .opacity(theme == .theOpen ? 0.24 : 0.14)
                .accessibilityHidden(true)
                .allowsHitTesting(false)
        }
    }
    var puttSegment: Color { isMonochrome ? Self.clubTone(0x333333, 0xCECECE) : ink }
    var penaltySegment: Color { isMonochrome ? Self.clubTone(0x626262, 0xA5A5A5) : claret }

    static let warmHeritage = ClubPalette(
        theme: .warmHeritage, accent: Color("AccentColor"),
        fairway: Color(red: 0.247, green: 0.286, blue: 0.188),
        linen: Color(red: 1, green: 0.976, blue: 0.918),
        brass: Color(red: 0.80, green: 0.69, blue: 0.50),
        paper: clubTone(0xF0EBDF, 0x1D1916), stock: clubTone(0xFCF8EF, 0x2A2520),
        ink: clubTone(0x30251F, 0xF6EEDF), graphite: clubTone(0x64594D, 0xC8BBAB),
        saddle: clubTone(0x794829, 0xE6B68D), claret: clubTone(0x782D36, 0xF2A3A5),
        sage: clubTone(0x5E6942, 0xACBD8F), ochre: clubTone(0xAC7D3D, 0xD5A563),
        wash: clubTone(0xEAE2D4, 0x3C342D)
    )

    static let monochrome = ClubPalette(
        theme: .monochrome, accent: Color("MonochromeAccent"),
        fairway: clubTone(0x121212, 0x383838), linen: .white, brass: Color(white: 0.68),
        paper: clubTone(0xF2F2F2, 0x080808), stock: clubTone(0xFFFFFF, 0x1B1B1B),
        ink: clubTone(0x171717, 0xF5F5F5), graphite: clubTone(0x5C5C5C, 0xBEBEBE),
        saddle: clubTone(0x515151, 0xCCCCCC), claret: clubTone(0x333333, 0xE0E0E0),
        sage: clubTone(0x646464, 0xACACAC), ochre: clubTone(0x909090, 0x797979),
        wash: clubTone(0xE5E5E5, 0x343434)
    )

    static let augusta = ClubPalette(
        theme: .augusta, accent: clubTone(0x006344, 0x83DFAD),
        fairway: Color(red: 0, green: 0.30, blue: 0.20),
        linen: .white, brass: Color(red: 1, green: 0.85, blue: 0.24),
        paper: clubTone(0xF0F5EE, 0x081C15), stock: clubTone(0xFFFFFF, 0x102E23),
        ink: clubTone(0x101C17, 0xF5FBF6), graphite: clubTone(0x475E54, 0xB8D0C2),
        saddle: clubTone(0x80570B, 0xFFD95C), claret: clubTone(0xAE193B, 0xFF92A8),
        sage: clubTone(0x48723A, 0xB4D98E), ochre: clubTone(0xAC7B00, 0xFFDB49),
        wash: clubTone(0xDEEBDF, 0x1C4234)
    )

    static let pgaChampionship = ClubPalette(
        theme: .pgaChampionship, accent: clubTone(0x735014, 0xE8C476),
        fairway: Color(red: 0.105, green: 0.115, blue: 0.14),
        linen: Color(white: 0.99), brass: Color(red: 0.87, green: 0.72, blue: 0.41),
        paper: clubTone(0xF3F1EC, 0x101115), stock: clubTone(0xFFFEFA, 0x202227),
        ink: clubTone(0x1B1D24, 0xF8F6EF), graphite: clubTone(0x585653, 0xC7C4BE),
        saddle: clubTone(0x744721, 0xEAB68B), claret: clubTone(0x99243D, 0xFF9CAF),
        sage: clubTone(0x4E6373, 0xA5C6DA), ochre: clubTone(0xAF8436, 0xDDA257),
        wash: clubTone(0xEAE5DA, 0x343337)
    )

    static let usOpen = ClubPalette(
        theme: .usOpen, accent: clubTone(0x123E74, 0x99C7FF),
        fairway: Color(red: 0.025, green: 0.085, blue: 0.18),
        linen: .white, brass: Color(red: 0.81, green: 0.14, blue: 0.23),
        paper: clubTone(0xF1F4F9, 0x081321), stock: clubTone(0xFFFFFF, 0x14243B),
        ink: clubTone(0x101928, 0xF8FAFF), graphite: clubTone(0x47566B, 0xB9C8DE),
        saddle: clubTone(0x75421E, 0xEDB082), claret: clubTone(0xB11E34, 0xFF9DA5),
        sage: clubTone(0x406960, 0x97D7CC), ochre: clubTone(0x617E9E, 0xA8B4C6),
        wash: clubTone(0xDFE8F5, 0x253953)
    )

    static let theOpen = ClubPalette(
        theme: .theOpen, accent: clubTone(0x005483, 0x80D5FF),
        fairway: Color(red: 0, green: 0.235, blue: 0.415),
        linen: .white, brass: Color(red: 1, green: 0.9, blue: 0.19),
        paper: clubTone(0xEDF5F7, 0x071B25), stock: clubTone(0xFCFEFF, 0x102D3B),
        ink: clubTone(0x10232C, 0xF2FAFC), graphite: clubTone(0x415C68, 0xB7D0D9),
        saddle: clubTone(0x79511B, 0xF6CE82), claret: clubTone(0x982541, 0xFFA0B4),
        sage: clubTone(0x386F68, 0x85D3BF), ochre: clubTone(0xA57A12, 0xFFE451),
        wash: clubTone(0xDCEAF0, 0x1F4050)
    )

    private static func clubTone(_ light: UInt32, _ dark: UInt32) -> Color {
        Color(uiColor: UIColor { traits in
            let rgb = traits.userInterfaceStyle == .dark ? dark : light
            return UIColor(red: CGFloat(rgb >> 16) / 255,
                           green: CGFloat((rgb >> 8) & 255) / 255,
                           blue: CGFloat(rgb & 255) / 255, alpha: 1)
        })
    }

    func scoreInk(_ difference: Int, doubleAt: Int = 2) -> Color {
        if theme.isMajor { return difference < 0 ? claret : difference == 0 ? accent : ink }
        if difference < 0 { return accent }
        if difference == 0 { return ink }
        return difference >= doubleAt ? claret : saddle
    }

    @ViewBuilder
    func emblem(size: CGFloat, onCover: Bool = false) -> some View {
        if let image = theme.emblem {
            Image(image)
                .resizable()
                .scaledToFit()
                .frame(width: size, height: size)
                .foregroundStyle(onCover ? coverAccent : accent)
                .accessibilityHidden(true)
                .allowsHitTesting(false)
        }
    }

    func teeDot(_ tee: String) -> Color {
        if isMonochrome { return graphite }
        switch tee.lowercased() {
        case "black", "championship", "tips": return .primary
        case "blue": return .blue
        case "white": return Color(.systemGray2)
        case "gold", "yellow", "senior": return .yellow
        case "red", "forward": return .red
        case "green": return .green
        default: return accent
        }
    }
}

extension Font {
    static func club(_ style: TextStyle) -> Font {
        .system(style, design: .serif, weight: .semibold)
    }
}

extension View {
    func clubPage(_ palette: ClubPalette) -> some View {
        background(palette.paper)
            .toolbar(.visible, for: .navigationBar)
            .toolbarBackground(palette.paper, for: .navigationBar)
            .toolbarBackground(.visible, for: .navigationBar)
    }

    func clubList(_ palette: ClubPalette) -> some View {
        listStyle(.plain)
            .scrollContentBackground(.hidden)
            .clubPage(palette)
    }

    func golfSurface(_ palette: ClubPalette) -> some View {
        let shape = RoundedRectangle(cornerRadius: 5, style: .continuous)
        return background(palette.stock, in: shape)
            .overlay { shape.strokeBorder(palette.rule, lineWidth: 0.6).allowsHitTesting(false) }
    }

    func clubCover(_ palette: ClubPalette, frameInset: CGFloat = 5) -> some View {
        foregroundStyle(palette.linen)
            .background(palette.fairway)
            .overlay { palette.printTexture.blendMode(.overlay) }
            .overlay {
                Rectangle().inset(by: frameInset).stroke(palette.theme.isMajor ? palette.coverAccent : palette.brass,
                                                         lineWidth: palette.finalSunday ? 1.5 : 0.75)
                    .allowsHitTesting(false)
            }
    }

    func clubLabel() -> some View {
        font(.caption.weight(.semibold))
            .textCase(.uppercase)
            .tracking(1.3)
    }
}

enum GolfSpace {
    static let margin: CGFloat = 8
    static let row: CGFloat = 4
    static let target: CGFloat = 44
}

extension GolfField {
    var shortName: String {
        switch self {
        case .putts: return "Putts"
        case .in100: return "In 100"
        case .out100: return "Out 100"
        }
    }
}

extension GolfPlayerScore {
    /// Penalties and bunker on a hole as plain words: "H", "OB ×2", "Bunker".
    func markNotes(hole: Int) -> [String] {
        var notes: [String] = [(GolfPenaltyKind.hazard, hazards(hole: hole)), (.ob, obs(hole: hole))]
            .filter { $0.1 > 0 }
            .map { $0.1 == 1 ? $0.0.shortTag : "\($0.0.shortTag) ×\($0.1)" }
        if hole < bunkers.count && bunkers[hole] { notes.append("Bunker") }
        return notes
    }
}

/// A hole score inside its outlines. Outlines mean score and nothing else.
struct ScoreMark: View {
    @Environment(\.clubPalette) private var palette
    let gross: Int
    let par: Int?
    let side: CGFloat

    var body: some View {
        let mark = GolfScoreMark(gross: gross, par: par)
        let line = max(1, side / 40)
        let pitch = max(line + 1, side * (mark.count == GolfScoreMark.maxOutlines ? 0.07 : 0.09))
        let inner = mark.count == 0 ? side : side - 2 * (CGFloat(mark.count - 1) * pitch + line)
        // Two digits must clear the corners of the innermost outline.
        let fit: CGFloat = gross < 10 ? 0.9 : mark.shape == .circle ? 0.68 : 0.74
        ZStack {
            ForEach(0..<mark.count, id: \.self) { ring in
                outline(mark.shape, inset: CGFloat(ring) * pitch, width: line)
            }
            Text("\(gross)")
                .font(.system(size: min(side * 0.5, inner * fit), weight: .semibold).monospacedDigit())
                .lineLimit(1)
                .fixedSize()
        }
        .frame(width: side, height: side)
        .foregroundStyle(markInk)
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(GolfScoreMark.spokenScore(gross: gross, par: par))
    }

    private var markInk: Color {
        guard palette.theme.isMajor, let par, (3...6).contains(par) else { return palette.ink }
        return palette.scoreInk(gross - par)
    }

    @ViewBuilder
    private func outline(_ shape: GolfScoreMark.Shape, inset: CGFloat, width: CGFloat) -> some View {
        switch shape {
        case .circle: Circle().inset(by: inset).strokeBorder(lineWidth: width)
        case .square: Rectangle().inset(by: inset).strokeBorder(lineWidth: width)
        case .plain: EmptyView()
        }
    }
}
