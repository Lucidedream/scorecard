import ScorecardCore
import SwiftUI

/// The paper card: holes run across, one row per player.
struct ScorecardTableView: View {
    let round: GolfRound
    var onSelectHole: ((Int) -> Void)?
    @Environment(\.dismiss) private var dismiss
    @Environment(\.displayScale) private var displayScale

    init(round: GolfRound, onSelectHole: ((Int) -> Void)? = nil) {
        self.round = round
        self.onSelectHole = onSelectHole
    }

    private enum Row: Hashable {
        case hole, yards, si, par, player(Int)
    }

    private enum Column {
        case hole(Int)
        case total(String, Range<Int>)
    }

    private var hasPar: Bool { GolfStats.hasPar(round) }
    private var yards: [Int]? { GolfStats.sharedYards(round) }
    private var slots: [Int] { round.enabledPlayerSlots }

    private var rows: [Row] {
        var rows: [Row] = [.hole]
        if yards != nil { rows.append(.yards) }
        if round.hasSi { rows.append(.si) }
        if hasPar { rows.append(.par) }
        return rows + slots.map { Row.player($0) }
    }

    var body: some View {
        GeometryReader { proxy in
            let landscape = proxy.size.width > proxy.size.height
            ViewThatFits(in: .vertical) {
                card(landscape: landscape)
                ScrollView { card(landscape: landscape) }
            }
        }
        .navigationTitle("Scorecard")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar { Button("Done") { dismiss() } }
    }

    private func card(landscape: Bool) -> some View {
        let layout = blocks(landscape: landscape)
        return VStack(alignment: .leading, spacing: 10) {
            heading.fixedSize(horizontal: false, vertical: true)
            ForEach(layout.indices, id: \.self) { index in
                block(layout[index], landscape: landscape)
            }
            .dynamicTypeSize(...DynamicTypeSize.xLarge)
            roundTotals.fixedSize(horizontal: false, vertical: true)
        }
        .padding(.horizontal, 6)
        .padding(.vertical, 4)
    }

    private var heading: some View {
        VStack(alignment: .leading, spacing: 0) {
            Text(round.courseName).font(.headline).foregroundStyle(Color.primary)
            Text(round.dateString ?? "Undated")
            Text(slots.map { "\(round.players[$0].name), \(round.players[$0].tee)" }.joined(separator: " · "))
        }
        .font(.footnote)
        .foregroundStyle(.secondary)
    }

    private var roundTotals: some View {
        Grid(horizontalSpacing: 16, verticalSpacing: 10) {
            GridRow {
                Text("Round Total")
                    .frame(maxWidth: .infinity, alignment: .leading)
                Text("Gross").gridColumnAlignment(.trailing)
                if hasPar { Text("To Par").gridColumnAlignment(.trailing) }
            }
            .font(.subheadline.weight(.semibold))
            .foregroundStyle(.secondary)
            ForEach(slots, id: \.self) { slot in
                let player = round.players[slot]
                let score = player.score
                let played = GolfStats.thru(round, score) > 0
                Divider().gridCellUnsizedAxes(.horizontal)
                GridRow {
                    Text(player.name)
                        .frame(maxWidth: .infinity, alignment: .leading)
                    Text(played ? "\(GolfStats.score(round, score))" : "—")
                        .font(.title3.bold())
                    if hasPar {
                        Text(played ? GolfStats.toParWords(GolfStats.toPar(round, score)) : "—")
                    }
                }
                .font(.body.weight(.semibold))
                .accessibilityElement(children: .combine)
            }
        }
        .monospacedDigit()
        .padding(.horizontal, GolfSpace.margin)
        .padding(.vertical, 6)
    }

    private func blocks(landscape: Bool) -> [[Column]] {
        let holes = { (range: Range<Int>) -> [Column] in range.map { Column.hole($0) } }
        guard round.holeCount > 9 else {
            return [holes(0..<round.holeCount)]
        }
        let front = 0..<9
        let back = 9..<round.holeCount
        let out = holes(front) + [Column.total("OUT", front)]
        let inward = holes(back) + [Column.total("IN", back)]
        return landscape ? [out + inward] : [out, inward]
    }

    private func fixedWidth(_ column: Column) -> CGFloat {
        switch column {
        case .hole: return 0
        case .total: return 30
        }
    }

    private func minimumHeight(_ row: Row) -> CGFloat {
        switch row {
        case .hole: return 28
        case .yards, .si: return 18
        case .par: return 22
        case .player: return 34
        }
    }

    private func block(_ columns: [Column], landscape: Bool) -> some View {
        let labelWidth: CGFloat = landscape ? 60 : 48
        let holesAcross = landscape ? round.holeCount : 9
        let fixed = columns.reduce(CGFloat(0)) { $0 + fixedWidth($1) }
        let minimum = rows.reduce(CGFloat(0)) { $0 + minimumHeight($1) }
        return GeometryReader { space in
            let holeWidth = max(0, (space.size.width - labelWidth - fixed) / CGFloat(holesAcross))
            // Use the same scale for labels, scores and subtotals so their rules stay aligned.
            let scale = max(1, space.size.height / minimum)
            HStack(spacing: 0) {
                labels(scale: scale).frame(width: labelWidth)
                ForEach(columns.indices, id: \.self) { index in
                    column(columns[index], holeWidth: holeWidth, scale: scale)
                }
            }
        }
        .frame(minHeight: minimum, maxHeight: .infinity)
    }

    private func labels(scale: CGFloat) -> some View {
        VStack(spacing: 0) {
            ForEach(rows, id: \.self) { row in
                label(row)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .frame(height: minimumHeight(row) * scale)
                    .background(band(row))
                    .overlay(alignment: .bottom) { hairline }
            }
        }
        .overlay(alignment: .top) { heavyRule.frame(height: 1.5) }
        .accessibilityHidden(true)
    }

    @ViewBuilder
    private func label(_ row: Row) -> some View {
        switch row {
        case .hole: small("HOLE")
        case .yards: small("YARDS")
        case .si: small("SI")
        case .par: small("PAR")
        case .player(let slot):
            Text(round.players[slot].name)
                .font(.caption2.weight(.semibold))
                .lineLimit(1)
                .minimumScaleFactor(0.8)
        }
    }

    @ViewBuilder
    private func column(_ column: Column, holeWidth: CGFloat, scale: CGFloat) -> some View {
        switch column {
        case .hole(let hole):
            let stack = cells(column, width: holeWidth, scale: scale)
            if let onSelectHole {
                Button {
                    onSelectHole(hole)
                    dismiss()
                } label: {
                    stack.contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityLabel(spoken(hole))
                .accessibilityHint("Go to this hole")
                .accessibilityAddTraits(hole == round.currentHole ? .isSelected : [])
            } else {
                stack
                    .accessibilityElement(children: .ignore)
                    .accessibilityLabel(spoken(hole))
            }
        case .total(let name, let holes):
            cells(column, width: fixedWidth(column), scale: scale)
                .overlay(alignment: .leading) { heavyRule.frame(width: 1.5) }
                .overlay(alignment: .trailing) { heavyRule.frame(width: 1.5) }
                .accessibilityElement(children: .ignore)
                .accessibilityLabel(spokenTotal(name, holes: holes))
        }
    }

    private func cells(_ column: Column, width: CGFloat, scale: CGFloat) -> some View {
        VStack(spacing: 0) {
            ForEach(rows, id: \.self) { row in
                let height = minimumHeight(row) * scale
                // The margin keeps outlines in neighbouring holes apart.
                cell(row, column, markSide: max(0, min(width - 3, height - 4, 48)))
                    .frame(width: width, height: height)
                    .background(isCurrentHeading(row, column) ? Color.fairway : band(row))
                    .overlay(alignment: .bottom) { hairline }
            }
        }
        .overlay(alignment: .top) { heavyRule.frame(height: 1.5) }
    }

    @ViewBuilder
    private func cell(_ row: Row, _ column: Column, markSide: CGFloat) -> some View {
        switch column {
        case .hole(let hole):
            switch row {
            case .hole:
                Text("\(round.courseHoleNumber(for: hole))")
                    .font(.footnote.weight(.bold).monospacedDigit())
                    .foregroundStyle(isCurrentHeading(row, column) ? Color.white : Color.primary)
            case .yards: small("\(yards?[hole] ?? 0)")
            case .si: small(round.si[hole] > 0 ? "\(round.si[hole])" : "·")
            case .par: Text("\(round.par[hole])").font(.footnote.monospacedDigit())
            case .player(let slot):
                let score = round.players[slot].score
                if score.isEntered(hole: hole) {
                    ScoreMark(gross: GolfStats.holeScore(round, score, hole: hole),
                              par: round.par[hole], side: markSide)
                } else {
                    Text("·").foregroundStyle(.secondary)
                }
            }
        case .total(let name, let holes):
            switch row {
            case .hole: small(name)
            case .yards: small("\(holes.reduce(0) { $0 + (yards?[$1] ?? 0) })")
            case .si: Color.clear
            case .par:
                Text("\(holes.reduce(0) { $0 + round.par[$1] })").font(.footnote.monospacedDigit())
            case .player(let slot):
                Text(total(slot, holes: holes))
                    .font(.footnote.weight(.bold).monospacedDigit())
                    .lineLimit(1)
                    .minimumScaleFactor(0.7)
            }
        }
    }

    private func small(_ text: String) -> some View {
        Text(text)
            .font(.caption2.monospacedDigit())
            .foregroundStyle(.secondary)
            .lineLimit(1)
            .minimumScaleFactor(0.7)
    }

    private func isCurrentHeading(_ row: Row, _ column: Column) -> Bool {
        guard onSelectHole != nil, case .hole = row, case .hole(let hole) = column else { return false }
        return hole == round.currentHole
    }

    private func band(_ row: Row) -> Color {
        if case .par = row { return Color.primary.opacity(0.07) }
        return Color.clear
    }

    private var hairline: some View {
        Rectangle().fill(Color(.separator)).frame(height: 1 / displayScale)
    }

    private var heavyRule: some View {
        Rectangle().fill(Color.primary.opacity(0.55))
    }

    private func total(_ slot: Int, holes: Range<Int>) -> String {
        let score = round.players[slot].score
        let strokes = holes.reduce(0) { result, hole in
            result + (score.isEntered(hole: hole) ? GolfStats.holeScore(round, score, hole: hole) : 0)
        }
        return strokes == 0 ? "·" : "\(strokes)"
    }

    private func spoken(_ hole: Int) -> String {
        var parts = ["Hole \(round.courseHoleNumber(for: hole))"]
        if hasPar { parts.append("par \(round.par[hole])") }
        if let yards { parts.append("\(yards[hole]) yards") }
        if round.hasSi && round.si[hole] > 0 { parts.append("SI \(round.si[hole])") }
        for slot in slots {
            let player = round.players[slot]
            let score = player.score.isEntered(hole: hole)
                ? GolfScoreMark.spokenScore(gross: GolfStats.holeScore(round, player.score, hole: hole),
                                            par: round.par[hole])
                : "not played"
            parts.append("\(player.name) \(score)")
        }
        return parts.joined(separator: ", ")
    }

    private func spokenTotal(_ name: String, holes: Range<Int>) -> String {
        let title = "\(name.capitalized) total"
        let players = slots.map { slot in
            let sum = total(slot, holes: holes)
            return "\(round.players[slot].name) \(sum == "·" ? "not played" : sum)"
        }
        return ([title] + players).joined(separator: ", ")
    }
}

struct RoundSummaryView: View {
    let entry: ArchivedRoundEntry
    let onDone: () -> Void
    @ScaledMetric(relativeTo: .largeTitle) private var scoreSize: CGFloat = 72
    @State private var showShare = false

    var body: some View {
        ScrollView {
            VStack(spacing: 20) {
                VStack(spacing: 2) {
                    Text(entry.round.courseName).font(.title3.weight(.semibold))
                    Text(entry.round.dateString ?? "Undated").font(.caption).foregroundStyle(.secondary)
                }
                ForEach(entry.round.enabledPlayerSlots, id: \.self) { slot in
                    Divider()
                    summary(entry.round, player: entry.round.players[slot])
                }
            }
            .padding()
        }
        .navigationTitle("Round Complete")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar { Button("Done", action: onDone) }
        .safeAreaInset(edge: .bottom) {
            Button { showShare = true } label: {
                Label("Share Report", systemImage: "square.and.arrow.up")
                    .font(.headline).frame(maxWidth: .infinity, minHeight: 44)
            }
            .buttonStyle(.borderedProminent)
            .tint(.fairway)
            .padding()
            .background(.bar)
        }
        .sheet(isPresented: $showShare) {
            NavigationStack { ShareRoundSheet(round: entry.round) }
        }
    }

    private func summary(_ round: GolfRound, player: GolfPlayer) -> some View {
        let score = player.score
        return VStack(spacing: 16) {
            VStack(spacing: 0) {
                Text(player.name).font(.title3.weight(.semibold))
                Text("\(GolfStats.score(round, score))")
                    .font(.system(size: scoreSize, weight: .semibold).monospacedDigit())
                if GolfStats.hasPar(round) {
                    Text(GolfStats.toParWords(GolfStats.toPar(round, score))).font(.title3)
                }
                Text("\(player.tee) · Thru \(GolfStats.thru(round, score))/\(round.holeCount)")
                    .font(.caption).foregroundStyle(.secondary)
            }
            .accessibilityElement(children: .combine)
            LazyVGrid(columns: Array(repeating: GridItem(.flexible()), count: 3), spacing: 16) {
                GolfMetric("Out 100", "\(GolfStats.longTotal(round, score))")
                GolfMetric("In 100", "\(GolfStats.in100Total(round, score))")
                GolfMetric("Putts", "\(GolfStats.puttsTotal(round, score))")
                GolfMetric("FIR", ratio(GolfStats.fairwaysHit(round, score), GolfStats.fairwaysAnswered(round, score)))
                GolfMetric("GIR", ratio(GolfStats.greensInRegulation(round, score), GolfStats.greensEligible(round, score)))
                GolfMetric("Penalties", "\(GolfStats.penaltyTotal(round, score))")
            }
        }
    }

    private func ratio(_ made: Int, _ attempts: Int) -> String {
        attempts == 0 ? "—" : "\(made)/\(attempts)"
    }
}

struct HoleReviewView: View {
    let round: GolfRound
    let playerSlot: Int
    @Environment(\.dismiss) private var dismiss
    @ScaledMetric(relativeTo: .body) private var markSide: CGFloat = 36

    var body: some View {
        let player = round.players[playerSlot]
        let score = player.score
        List(0..<round.holeCount, id: \.self) { h in
            let par = round.par[h]
            let entered = score.isEntered(hole: h)
            HStack(spacing: 12) {
                VStack(alignment: .leading, spacing: 2) {
                    Text("Hole \(round.courseHoleNumber(for: h))\(par > 0 ? " · Par \(par)" : "")")
                        .font(.body.weight(.semibold))
                    Group {
                        if entered {
                            Text("Putts \(score.putts[h]) · In 100 \(score.in100[h]) · Out 100 \(score.out100[h])")
                            let detail = notes(score, hole: h, par: par)
                            if !detail.isEmpty { Text(detail) }
                        } else {
                            Text("Not played")
                        }
                    }
                    .font(.footnote)
                    .foregroundStyle(.secondary)
                }
                Spacer()
                if entered {
                    ScoreMark(gross: GolfStats.holeScore(round, score, hole: h), par: par, side: markSide)
                } else {
                    Text("·").foregroundStyle(.secondary).frame(width: markSide)
                        .accessibilityHidden(true)
                }
            }
        }
        .listStyle(.plain)
        .navigationTitle("Hole by Hole · \(player.name)")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar { Button("Done") { dismiss() } }
    }

    private func notes(_ score: GolfPlayerScore, hole: Int, par: Int) -> String {
        var notes: [String] = []
        switch score.fairways[hole] {
        case .hit: notes.append("Fairway hit")
        case .missed: notes.append("Fairway missed")
        case GolfFairwayState.none: break
        }
        if (3...5).contains(par) {
            notes.append(GolfStats.greenInRegulation(round, score, hole: hole) ? "GIR" : "GIR missed")
        }
        return (notes + score.markNotes(hole: hole)).joined(separator: " · ")
    }
}
