import ScorecardCore
import SwiftUI
import UIKit

private struct CardShareSheet: UIViewControllerRepresentable, Identifiable {
    let id = UUID()
    let image: UIImage

    func makeUIViewController(context: Context) -> UIActivityViewController {
        UIActivityViewController(activityItems: [image], applicationActivities: nil)
    }

    func updateUIViewController(_ controller: UIActivityViewController, context: Context) {}
}

/// The paper card: holes run across, one row per player.
struct ScorecardTableView: View {
    @Environment(\.clubPalette) private var palette
    let round: GolfRound
    let edition: CardEdition?
    var onSelectHole: ((Int) -> Void)?
    @Environment(\.dismiss) private var dismiss
    @Environment(\.displayScale) private var displayScale

    @State private var shareSheet: CardShareSheet?
    @State private var exportFailed = false

    init(round: GolfRound, edition: CardEdition? = nil, onSelectHole: ((Int) -> Void)? = nil) {
        self.round = round
        self.edition = edition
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
        .foregroundStyle(palette.ink)
        .clubPage(palette)
        .navigationTitle("Scorecard")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar {
            if onSelectHole == nil {
                ToolbarItem(placement: .topBarLeading) {
                    Button("Share Scorecard Image", systemImage: "square.and.arrow.up", action: shareImage)
                }
            }
            ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } }
        }
        .sheet(item: $shareSheet) { $0 }
        .alert("Couldn’t render scorecard", isPresented: $exportFailed) {
            Button("OK", role: .cancel) {}
        }
    }

    private func shareImage() {
        // Render the paper, not the current viewport, so scrolling and rotation never crop the export.
        let print = card(landscape: false)
            .frame(width: 440)
            .fixedSize(horizontal: false, vertical: true)
            .padding(14)
            .foregroundStyle(palette.ink)
            .background(palette.paper)
            .overlay { Rectangle().inset(by: 6).stroke(palette.accent, lineWidth: 1) }
            .environment(\.clubPalette, palette)
            .environment(\.colorScheme, .light)
            .environment(\.dynamicTypeSize, .large)
            .environment(\.displayScale, 3)
        let renderer = ImageRenderer(content: print)
        renderer.scale = 3
        guard let image = renderer.uiImage else {
            exportFailed = true
            return
        }
        shareSheet = CardShareSheet(image: image)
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
        .background {
            if edition != nil { palette.printTexture.opacity(0.38) }
        }
    }

    private var heading: some View {
        VStack(alignment: .leading, spacing: 4) {
            if let edition {
                Text(edition.imprint).clubLabel().foregroundStyle(palette.accent)
            }
            ViewThatFits(in: .horizontal) {
                HStack(alignment: palette.theme.isMajor ? .center : .firstTextBaseline) {
                    palette.emblem(size: 20)
                    Text(round.courseName).font(palette.displayFont(.title2)).foregroundStyle(palette.ink).fixedSize()
                    Spacer()
                    Text(round.dateString ?? "Undated").monospacedDigit().fixedSize()
                }
                VStack(alignment: .leading, spacing: 2) {
                    Text(round.courseName).font(palette.displayFont(.headline)).foregroundStyle(palette.ink)
                    HStack(spacing: 6) {
                        palette.emblem(size: 16)
                        Text(round.dateString ?? "Undated").monospacedDigit()
                    }
                }
            }
            Text(slots.map { "\(round.players[$0].name), \(round.players[$0].tee)" }.joined(separator: " · "))
        }
        .font(.footnote)
        .foregroundStyle(palette.graphite)
        .padding(.horizontal, GolfSpace.margin)
    }

    private var roundTotals: some View {
        Grid(horizontalSpacing: 16, verticalSpacing: 10) {
            GridRow {
                Text("Round Total")
                    .frame(maxWidth: .infinity, alignment: .leading)
                Text("Gross").gridColumnAlignment(.trailing)
                if hasPar { Text("To Par").gridColumnAlignment(.trailing) }
            }
            .clubLabel()
            .foregroundStyle(palette.graphite)
            ForEach(slots, id: \.self) { slot in
                let player = round.players[slot]
                let score = player.score
                let played = GolfStats.thru(round, score) > 0
                Divider().gridCellUnsizedAxes(.horizontal)
                GridRow {
                    Text(player.name)
                        .frame(maxWidth: .infinity, alignment: .leading)
                    Text(played ? "\(GolfStats.score(round, score))" : "—")
                        .font(.club(.title2))
                    if hasPar {
                        Text(played ? GolfStats.toParWords(GolfStats.toPar(round, score)) : "—")
                            .foregroundStyle(played ? palette.scoreInk(GolfStats.toPar(round, score), doubleAt: 10) : palette.graphite)
                    }
                }
                .font(.club(.body))
                .accessibilityElement(children: .combine)
            }
        }
        .monospacedDigit()
        .padding(.horizontal, GolfSpace.margin)
        .padding(.vertical, 10)
        .background {
            if edition != nil {
                palette.emblem(size: 124).opacity(0.07)
            }
        }
        .background(palette.stock)
        .clipped()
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
        case .hole: small("HOLE", heading: true)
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
                    .background(isCurrentHeading(row, column) ? palette.currentHoleFill : band(row))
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
                    .foregroundStyle(isCurrentHeading(row, column) ? palette.currentHoleInk : headingInk)
            case .yards: small("\(yards?[hole] ?? 0)")
            case .si: small(round.si[hole] > 0 ? "\(round.si[hole])" : "·")
            case .par: Text("\(round.par[hole])").font(.footnote.monospacedDigit())
            case .player(let slot):
                let score = round.players[slot].score
                if score.isEntered(hole: hole) {
                    ScoreMark(gross: GolfStats.holeScore(round, score, hole: hole),
                              par: round.par[hole], side: markSide)
                } else {
                    Text("·").foregroundStyle(palette.graphite)
                }
            }
        case .total(let name, let holes):
            switch row {
            case .hole: small(name, heading: true)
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

    private var headingInk: Color { palette.theme.isMajor ? palette.linen : palette.ink }

    private func small(_ text: String, heading: Bool = false) -> some View {
        Text(text)
            .font(.caption2.monospacedDigit())
            .foregroundStyle(heading && palette.theme.isMajor ? palette.linen : palette.graphite)
            .lineLimit(1)
            .minimumScaleFactor(0.7)
    }

    private func isCurrentHeading(_ row: Row, _ column: Column) -> Bool {
        guard onSelectHole != nil, case .hole = row, case .hole(let hole) = column else { return false }
        return hole == round.currentHole
    }

    private func band(_ row: Row) -> Color {
        if case .hole = row, palette.theme.isMajor { return palette.fairway }
        if case .par = row { return palette.accent.opacity(0.09) }
        if case .player = row { return palette.stock }
        return Color.clear
    }

    private var hairline: some View {
        Rectangle().fill(palette.rule).frame(height: 1 / displayScale)
    }

    private var heavyRule: some View {
        Rectangle().fill(palette.accent.opacity(0.75))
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
    @Environment(\.clubPalette) private var palette
    let entry: ArchivedRoundEntry
    let onDone: () -> Void
    @ScaledMetric(relativeTo: .largeTitle) private var scoreSize: CGFloat = 72
    @State private var showShare = false
    @State private var showCard = false

    var body: some View {
        ScrollView {
            VStack(spacing: 20) {
                VStack(spacing: 2) {
                    if palette.theme.isMajor {
                        palette.emblem(size: 36).padding(.bottom, 6)
                    }
                    Text(entry.round.courseName).font(palette.displayFont(.title))
                    Text(entry.round.dateString ?? "Undated").clubLabel().foregroundStyle(palette.graphite)
                    if let edition = entry.edition {
                        Text(edition.imprint).font(.caption).foregroundStyle(palette.accent)
                    }
                }
                ForEach(entry.round.enabledPlayerSlots, id: \.self) { slot in
                    Divider()
                    summary(entry.round, player: entry.round.players[slot])
                    if let major = MajorPassport.stamp(for: entry.round, slot: slot,
                                                        through: GolfDateCodec.today(calendar: Calendar(identifier: .gregorian))) {
                        HStack {
                            MajorStamp(major: major, earned: true, size: 36)
                            Text("\(ClubTheme.forMajor(major).tournamentName) stamp earned")
                                .font(.subheadline.weight(.medium))
                        }
                    }
                }
            }
            .padding()
        }
        .clubPage(palette)
        .foregroundStyle(palette.ink)
        .navigationTitle("Round Complete")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar { Button("Done", action: onDone) }
        .safeAreaInset(edge: .bottom) {
            HStack {
                Button { showCard = true } label: {
                    Label("View Card", systemImage: "tablecells")
                        .frame(maxWidth: .infinity, minHeight: 44)
                }
                .buttonStyle(.borderedProminent)
                .tint(palette.fairway)
                Button { showShare = true } label: {
                    Label("Share Report", systemImage: "square.and.arrow.up")
                        .frame(maxWidth: .infinity, minHeight: 44)
                }
                .buttonStyle(.bordered)
            }
            .font(.subheadline.weight(.semibold))
            .buttonBorderShape(.roundedRectangle(radius: 5))
            .padding()
            .background(palette.paper)
        }
        .fullScreenCover(isPresented: $showCard) {
            NavigationStack { ScorecardTableView(round: entry.round, edition: entry.edition) }
        }
        .sheet(isPresented: $showShare) {
            NavigationStack { ShareRoundSheet(round: entry.round) }
        }
    }

    private func summary(_ round: GolfRound, player: GolfPlayer) -> some View {
        let score = player.score
        return VStack(spacing: 16) {
            VStack(spacing: 0) {
                Text(player.name).font(.club(.title3))
                Text("\(GolfStats.score(round, score))")
                    .font(.system(size: scoreSize, weight: .semibold, design: .serif).monospacedDigit())
                    .foregroundStyle(palette.accent)
                if GolfStats.hasPar(round) {
                    let delta = GolfStats.toPar(round, score)
                    Text(GolfStats.toParWords(delta)).font(.title3)
                        .foregroundStyle(palette.theme.isMajor ? palette.scoreInk(delta) : palette.ink)
                }
                Text("\(player.tee) · Thru \(GolfStats.thru(round, score))/\(round.holeCount)")
                    .font(.caption).foregroundStyle(palette.graphite)
            }
            .accessibilityElement(children: .combine)
            LazyVGrid(columns: Array(repeating: GridItem(.flexible()), count: 3), spacing: 16) {
                GolfMetric(GolfField.out100.displayName, "\(GolfStats.longTotal(round, score))")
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
    @Environment(\.clubPalette) private var palette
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
                        .font(.club(.headline))
                    Group {
                        if entered {
                            Text("Putts \(score.putts[h]) · In 100 \(score.in100[h]) · To Score Zone \(score.out100[h])")
                            let detail = notes(score, hole: h, par: par)
                            if !detail.isEmpty { Text(detail) }
                        } else {
                            Text("Not played")
                        }
                    }
                    .font(.footnote)
                    .foregroundStyle(palette.graphite)
                }
                Spacer()
                if entered {
                    ScoreMark(gross: GolfStats.holeScore(round, score, hole: h), par: par, side: markSide)
                } else {
                    Text("·").foregroundStyle(palette.graphite).frame(width: markSide)
                        .accessibilityHidden(true)
                }
            }
            .listRowBackground(palette.stock)
        }
        .foregroundStyle(palette.ink)
        .clubList(palette)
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
