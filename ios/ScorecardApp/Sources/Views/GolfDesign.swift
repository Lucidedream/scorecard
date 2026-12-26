import ScorecardCore
import SwiftUI

extension Color {
    /// The only accent. Used for the main action and the current selection.
    static let fairway = Color(red: 0.07, green: 0.36, blue: 0.19)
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
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(GolfScoreMark.spokenScore(gross: gross, par: par))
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
