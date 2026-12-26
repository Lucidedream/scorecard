import ScorecardCore
import SwiftUI

struct GolfScoreBadge: View {
    let gross: Int
    let par: Int?

    static func ink(for difference: Int) -> Color {
        if difference < 0 { return .green }
        if difference == 0 { return .primary }
        return difference == 1 ? .orange : .red
    }

    var body: some View {
        let diff = gross - (par ?? gross)
        let color = Self.ink(for: diff)
        ZStack {
            if diff < 0 {
                Circle().strokeBorder(color, lineWidth: 2)
                if diff <= -2 { Circle().strokeBorder(color, lineWidth: 1.5).padding(4) }
            } else if diff > 0 {
                RoundedRectangle(cornerRadius: 5).strokeBorder(color, lineWidth: 2)
                if diff >= 2 {
                    RoundedRectangle(cornerRadius: 3).strokeBorder(color, lineWidth: 1.5).padding(4)
                }
            }
            Text("\(gross)").font(.body.bold().monospacedDigit())
                .lineLimit(1).minimumScaleFactor(0.55).padding(6)
        }
        .frame(width: 36, height: 36)
        .accessibilityLabel(par == nil ? "\(gross) strokes" : "\(gross) strokes, \(GolfStats.formatToPar(diff))")
    }
}

struct ScorecardTableView: View {
    let round: GolfRound
    var onSelectHole: ((Int) -> Void)? = nil
    @State private var selectedNine: Int
    @Environment(\.dismiss) private var dismiss

    init(round: GolfRound, onSelectHole: ((Int) -> Void)? = nil) {
        self.round = round
        self.onSelectHole = onSelectHole
        _selectedNine = State(initialValue: onSelectHole == nil ? 0 : round.currentHole / 9)
    }

    private var hasPar: Bool { GolfStats.hasPar(round) }
    private var nine: Range<Int> { (selectedNine * 9)..<(selectedNine * 9 + 9) }

    var body: some View {
        VStack(spacing: 10) {
            if round.holeCount == 18 {
                Picker("Nine", selection: $selectedNine) {
                    Text("Front 9").tag(0)
                    Text("Back 9").tag(1)
                }
                .pickerStyle(.segmented)
                .padding(.horizontal)
            }
            ScrollView {
                VStack(spacing: 0) {
                    line("Hole", par: "Par") { player in
                        Text(player.name).lineLimit(1).minimumScaleFactor(0.75)
                    }
                    .font(.caption.bold()).foregroundStyle(.secondary)
                    ForEach(nine, id: \.self) { hole in
                        Divider()
                        if let onSelectHole {
                            Button {
                                onSelectHole(hole)
                                dismiss()
                            } label: {
                                holeRow(hole)
                            }
                            .buttonStyle(.plain)
                            .accessibilityHint("Go to this hole")
                        } else {
                            holeRow(hole)
                        }
                    }
                    Divider()
                    line(selectedNine == 0 ? "Out" : "In", par: "\(round.par[nine].reduce(0, +))") { player in
                        let total = nine.reduce(0) { sum, hole in
                            sum + (player.score.isEntered(hole: hole) ?
                                GolfStats.holeScore(round, player.score, hole: hole) : 0)
                        }
                        Text(total == 0 ? "—" : "\(total)")
                    }
                    if round.holeCount == 18 {
                        line("Total", par: "\(round.par.reduce(0, +))") { player in
                            let total = GolfStats.score(round, player.score)
                            Text(total == 0 ? "—" : "\(total)")
                        }
                        .background(Color.accentColor.opacity(0.12))
                    }
                    if hasPar {
                        line("To Par", par: "") { player in
                            Text(GolfStats.thru(round, player.score) == 0 ? "—" :
                                    GolfStats.formatToPar(GolfStats.toPar(round, player.score)))
                        }
                        .background(Color.accentColor.opacity(0.12))
                    }
                }
                .font(.subheadline.bold().monospacedDigit())
                .golfSurface()
                .clipShape(RoundedRectangle(cornerRadius: 16))
                .padding(.horizontal, 12)
            }
            .simultaneousGesture(DragGesture(minimumDistance: 44).onEnded { drag in
                let delta = drag.translation
                guard round.holeCount == 18, abs(delta.width) > 1.5 * abs(delta.height) else { return }
                selectedNine = delta.width < 0 ? 1 : 0
            })
        }
        .padding(.top, 8)
        .background(Color(.systemGroupedBackground))
        .navigationTitle("Scorecard")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar { Button("Done") { dismiss() } }
    }

    private func line<Cell: View>(_ title: String, par: String,
                                  @ViewBuilder cell: @escaping (GolfPlayer) -> Cell) -> some View {
        HStack(spacing: 2) {
            Text(title).frame(width: 52).lineLimit(1).minimumScaleFactor(0.7)
            if hasPar {
                Text(par).frame(width: 34, height: 44)
                    .background(Color.accentColor.opacity(0.08))
            }
            ForEach(round.enabledPlayerSlots, id: \.self) { slot in
                cell(round.players[slot]).frame(maxWidth: .infinity)
            }
        }
        .frame(minHeight: 44)
        .padding(.horizontal, 6)
    }

    private func holeRow(_ hole: Int) -> some View {
        let current = onSelectHole != nil && hole == round.currentHole
        return line("\(round.courseHoleNumber(for: hole))", par: "\(round.par[hole])") { player in
            if player.score.isEntered(hole: hole) {
                GolfScoreBadge(gross: GolfStats.holeScore(round, player.score, hole: hole),
                               par: hasPar ? round.par[hole] : nil)
                    .accessibilityHint(player.name)
            } else {
                Text("—").foregroundStyle(.secondary)
            }
        }
        .background(current ? Color.accentColor.opacity(0.15) : Color.primary.opacity(hole % 2 == 0 ? 0.035 : 0))
        .contentShape(Rectangle())
    }
}

struct RoundSummaryView: View {
    let entry: ArchivedRoundEntry
    let onDone: () -> Void
    @State private var showShare = false

    var body: some View {
        ScrollView {
            VStack(spacing: 16) {
                ForEach(entry.round.enabledPlayerSlots, id: \.self) { slot in
                    summary(entry.round, player: entry.round.players[slot])
                }
            }
            .padding()
        }
        .background(Color(.systemGroupedBackground))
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
            VStack(alignment: .leading, spacing: 6) {
                Label(round.courseName, systemImage: "flag.checkered").font(.headline)
                Text("\(round.dateString ?? "Undated") · \(player.tee) · Thru \(GolfStats.thru(round, score))/\(round.holeCount)")
                    .font(.subheadline)
                HStack(alignment: .firstTextBaseline) {
                    Text(player.name).font(.title2.bold())
                    Spacer()
                    Text("\(GolfStats.score(round, score))")
                        .font(.system(size: 42, weight: .heavy, design: .rounded))
                    if GolfStats.hasPar(round) {
                        Text(GolfStats.formatToPar(GolfStats.toPar(round, score))).font(.title2.bold())
                    }
                }
            }
            .padding()
            .foregroundStyle(.white)
            .background(Color.fairway.gradient)
            LazyVGrid(columns: Array(repeating: GridItem(.flexible()), count: 3), spacing: 16) {
                GolfMetric("To Score Zone", "\(GolfStats.longTotal(round, score))")
                GolfMetric("In 100", "\(GolfStats.in100Total(round, score))")
                GolfMetric("Putts", "\(GolfStats.puttsTotal(round, score))")
                GolfMetric("FIR", ratio(GolfStats.fairwaysHit(round, score), GolfStats.fairwaysAnswered(round, score)))
                GolfMetric("GIR", ratio(GolfStats.greensInRegulation(round, score), GolfStats.greensEligible(round, score)))
                GolfMetric("Penalties", "\(GolfStats.penaltyTotal(round, score))")
            }
            .padding([.horizontal, .bottom])
        }
        .golfSurface()
        .clipShape(RoundedRectangle(cornerRadius: 16))
    }

    private func ratio(_ made: Int, _ attempts: Int) -> String {
        attempts == 0 ? "—" : "\(made)/\(attempts)"
    }
}

struct HoleReviewView: View {
    let round: GolfRound
    let playerSlot: Int
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        let player = round.players[playerSlot]
        let score = player.score
        List(0..<round.holeCount, id: \.self) { h in
            let par = round.par[h]
            HStack {
                VStack(alignment: .leading, spacing: 6) {
                    Text("Hole \(round.courseHoleNumber(for: h))\(par > 0 ? " · Par \(par)" : "")").font(.headline)
                    if score.isEntered(hole: h) {
                        Text("Putts \(score.putts[h]) · In 100 \(score.in100[h]) · Out \(score.out100[h])")
                            .font(.subheadline).foregroundStyle(.secondary)
                        HStack(spacing: 4) {
                            if score.fairways[h] != .none { tag("FW \(score.fairways[h].shortLabel)", .teal) }
                            if (3...5).contains(par) {
                                tag(GolfStats.greenInRegulation(round, score, hole: h) ? "GIR ✓" : "GIR ×", .blue)
                            }
                            if score.bunkers[h] { tag("B", .brown) }
                            if score.hazards(hole: h) > 0 { tag("H ×\(score.hazards(hole: h))", .orange) }
                            if score.obs(hole: h) > 0 { tag("OB ×\(score.obs(hole: h))", .red) }
                        }
                    } else {
                        Text("Not entered").font(.caption).foregroundStyle(.secondary)
                    }
                }
                Spacer()
                if score.isEntered(hole: h) {
                    GolfScoreBadge(gross: GolfStats.holeScore(round, score, hole: h), par: par > 0 ? par : nil)
                }
            }
            .padding(.vertical, 4)
        }
        .navigationTitle("Hole by Hole · \(player.name)")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar { Button("Done") { dismiss() } }
    }

    private func tag(_ label: String, _ color: Color) -> some View {
        Text(label).font(.caption2.bold()).padding(5).background(color.opacity(0.18), in: Capsule())
    }
}
