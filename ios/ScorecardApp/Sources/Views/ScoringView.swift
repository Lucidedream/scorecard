import ScorecardCore
import SwiftUI

struct ScoringView: View {
    @Environment(AppState.self) private var appState
    let onExitToHome: () -> Void

    private enum Panel: Identifiable, Hashable {
        case card, statistics, holes, share, mark(GolfField), wheel(GolfField), fairway(Int)

        var id: Self { self }
    }

    @ScaledMetric(relativeTo: .largeTitle) private var heroSide: CGFloat = 132
    @ScaledMetric(relativeTo: .footnote) private var stripSide: CGFloat = 30
    @State private var panel: Panel?
    @State private var cardJump: Int?
    @State private var confirmFinish = false
    @State private var confirmAbandon = false
    @State private var finishedEntry: ArchivedRoundEntry?

    var body: some View {
        ZStack {
            Color(.systemBackground)
            if let round = appState.activeRound {
                scoringContent(round)
                    .navigationTitle(round.courseName)
                    .toolbar {
                        ToolbarItem(placement: .primaryAction) { roundMenu }
                    }
                    .sheet(item: $panel, onDismiss: completeCardJump) { selection in
                        panelContent(selection, round: round)
                    }
            }
        }
        .navigationBarTitleDisplayMode(.inline)
        .confirmationDialog(appState.isEditingArchivedRound ? "Save edits to this round?" : "Archive this round?",
                            isPresented: $confirmFinish, titleVisibility: .visible) {
            Button(appState.isEditingArchivedRound ? "Save Changes" : "Finish Round") {
                let editing = appState.isEditingArchivedRound
                guard let entry = appState.finishActiveRound() else { return }
                appState.hapticSuccess()
                if editing { onExitToHome() } else { finishedEntry = entry }
            }
        }
        .confirmationDialog(appState.isEditingArchivedRound ? "Discard these edits?" : "Delete this round and its scores?",
                            isPresented: $confirmAbandon, titleVisibility: .visible) {
            Button(appState.isEditingArchivedRound ? "Discard Changes" : "Abandon Round", role: .destructive) {
                appState.abandonActiveRound()
                onExitToHome()
            }
        }
        .sheet(item: $finishedEntry, onDismiss: onExitToHome) { entry in
            NavigationStack {
                RoundSummaryView(entry: entry) { finishedEntry = nil }
            }
        }
    }

    private var roundMenu: some View {
        Menu {
            Button("View Card", systemImage: "tablecells") { panel = .card }
            Button("Statistics", systemImage: "chart.bar.fill") { panel = .statistics }
            Button("Hole by Hole", systemImage: "list.number") { panel = .holes }
            if !appState.isEditingArchivedRound {
                Button("Share / Export", systemImage: "square.and.arrow.up") { panel = .share }
            }
            Divider()
            Button(appState.isEditingArchivedRound ? "Save Changes" : "Finish Round",
                   systemImage: appState.isEditingArchivedRound ? "checkmark.circle" : "flag.checkered") {
                confirmFinish = true
            }
            Button(role: .destructive) { confirmAbandon = true } label: {
                Label(appState.isEditingArchivedRound ? "Discard Changes" : "Abandon Round", systemImage: "xmark.circle")
            }
        } label: {
            Label("Round Menu", systemImage: "ellipsis")
        }
    }

    @ViewBuilder
    private func panelContent(_ selection: Panel, round: GolfRound) -> some View {
        switch selection {
        case .fairway(let target):
            fairwayPrompt(round, target: target)
        case .mark(let field):
            MarkSheet(round: round, field: field)
        case .wheel(let field):
            wheel(round, field: field)
        default:
            NavigationStack {
                switch selection {
                case .card:
                    ScorecardTableView(round: round) { cardJump = $0 }
                case .statistics:
                    RoundStatisticsView(round: round, playerSlot: round.currentPlayer)
                case .holes:
                    HoleReviewView(round: round, playerSlot: round.currentPlayer)
                case .share:
                    ShareRoundSheet(round: round)
                default:
                    EmptyView()
                }
            }
        }
    }

    private func scoringContent(_ round: GolfRound) -> some View {
        let hole = round.currentHole
        let player = round.players[round.currentPlayer]
        let score = player.score
        let par = round.par[hole]
        let preview = !score.isEntered(hole: hole) && par >= 3

        return ScrollView {
            VStack(spacing: GolfSpace.row) {
                if appState.isEditingArchivedRound {
                    Label("Editing archived round", systemImage: "pencil").font(.footnote.weight(.semibold))
                }
                if round.enabledPlayerSlots.count > 1 { playerSwitcher(round) }
                VStack(spacing: GolfSpace.row) {
                    holeHeader(round)
                    Divider()
                    hero(round, score: score)
                    totalLine(round, score: score)
                    Divider()
                    counter(.putts, score: score, hole: hole, preview: preview ? 2 : nil)
                    counter(.in100, score: score, hole: hole, preview: preview ? 2 : nil)
                    counter(.out100, score: score, hole: hole, preview: preview ? par - 2 : nil)
                    Divider()
                    detailRow(round, score: score)
                    Divider()
                    nineStrip(round, score: score)
                }
                .contentShape(Rectangle())
                .simultaneousGesture(DragGesture(minimumDistance: 44).onEnded { drag in
                    let delta = drag.translation
                    guard drag.startLocation.x > 12, abs(delta.width) > 1.5 * abs(delta.height) else { return }
                    go(to: hole + (delta.width < 0 ? 1 : -1))
                })
            }
            .padding(.horizontal, GolfSpace.margin)
        }
        .scrollBounceBehavior(.basedOnSize)
    }

    private func playerSwitcher(_ round: GolfRound) -> some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 4) {
                ForEach(round.enabledPlayerSlots, id: \.self) { slot in
                    let player = round.players[slot]
                    let selected = slot == round.currentPlayer
                    Button {
                        appState.updateActiveRound { $0.currentPlayer = slot }
                        appState.hapticLight()
                    } label: {
                        VStack(spacing: 0) {
                            Text(player.name).font(.body.weight(selected ? .bold : .regular))
                            Text(standing(round, score: player.score)).font(.footnote.monospacedDigit())
                        }
                        .lineLimit(1)
                        .padding(.horizontal, 12)
                        .frame(minHeight: GolfSpace.target)
                        .foregroundStyle(selected ? Color.white : Color.primary)
                        .background(selected ? Color.fairway : Color.clear, in: RoundedRectangle(cornerRadius: 10))
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(selected ? .isSelected : [])
                }
            }
        }
    }

    private func standing(_ round: GolfRound, score: GolfPlayerScore) -> String {
        let total = "\(GolfStats.score(round, score))"
        guard GolfStats.hasPar(round) else { return total }
        return "\(total) · \(GolfStats.toParWords(GolfStats.toPar(round, score)))"
    }

    private func holeHeader(_ round: GolfRound) -> some View {
        let hole = round.currentHole
        let player = round.players[round.currentPlayer]
        let par = round.par[hole]
        let details = [
            par > 0 ? "Par \(par)" : nil,
            player.yards[hole] > 0 ? "\(player.yards[hole]) yd" : nil,
            round.hasSi && round.si[hole] > 0 ? "SI \(round.si[hole])" : nil,
            player.tee
        ].compactMap { $0 }.joined(separator: " · ")

        return HStack(spacing: 4) {
            arrow("Previous hole", icon: "chevron.left", target: hole - 1, enabled: hole > 0)
            VStack(spacing: 0) {
                Text("Hole \(round.courseHoleNumber(for: hole))").font(.title3.weight(.bold))
                Text(details).font(.footnote).foregroundStyle(.secondary)
            }
            .lineLimit(1).minimumScaleFactor(0.72)
            .frame(maxWidth: .infinity)
            .accessibilityElement(children: .combine)
            arrow("Next hole", icon: "chevron.right", target: hole + 1, enabled: hole + 1 < round.holeCount)
        }
    }

    private func arrow(_ label: String, icon: String, target: Int, enabled: Bool) -> some View {
        Button { go(to: target) } label: {
            Image(systemName: icon).font(.title3.weight(.semibold))
                .frame(width: GolfSpace.target, height: GolfSpace.target)
                .foregroundStyle(enabled ? Color.primary : Color.primary.opacity(0.2))
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .disabled(!enabled)
        .accessibilityLabel(label)
    }

    private func hero(_ round: GolfRound, score: GolfPlayerScore) -> some View {
        let hole = round.currentHole
        let par = round.par[hole]
        let entered = score.isEntered(hole: hole)
        let preview = !entered && par >= 3
        // Several players need room for the switcher.
        let side = min(heroSide, 200) * (round.enabledPlayerSlots.count > 1 ? 0.85 : 1)
        let gross = GolfStats.holeScore(round, score, hole: hole)
        let spoken = entered ? GolfScoreMark.spokenScore(gross: gross, par: par)
            : preview ? "Not played, par \(par)" : "Not played"

        return Group {
            if entered {
                ScoreMark(gross: gross, par: par, side: side)
            } else {
                Text(preview ? "\(par)" : "·")
                    .font(.system(size: side * 0.5, weight: .semibold).monospacedDigit())
                    .foregroundStyle(.tertiary)
                    .frame(width: side, height: side)
            }
        }
        .frame(maxWidth: .infinity)
        .contentShape(Rectangle())
        .gesture(LongPressGesture().exclusively(before: TapGesture()).onEnded { action in
            switch action {
            case .first: panel = .mark(.out100)
            case .second: if preview { changeScore() }
            }
        })
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("Hole score \(spoken)")
        .accessibilityHint(preview ? "Tap to record par" : "")
        .accessibilityAddTraits(preview ? .isButton : [])
        .accessibilityAction { if preview { changeScore() } }
    }

    private func totalLine(_ round: GolfRound, score: GolfPlayerScore) -> some View {
        Text("Total \(standing(round, score: score))")
            .font(.footnote.monospacedDigit())
            .foregroundStyle(.secondary)
    }

    private func counter(_ field: GolfField, score: GolfPlayerScore, hole: Int, preview: Int?) -> some View {
        let value = preview ?? GolfRules.counterValue(score, hole: hole, field: field)
        let shown = preview != nil || score.isEntered(hole: hole)
        let minimum = GolfRules.minimumCounter(score, hole: hole, field: field)
        let other = shown && value > 6
        let title = field.shortName

        return VStack(spacing: 0) {
            Text(title)
                .font(.footnote.weight(.semibold))
                .foregroundStyle(.secondary)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(.leading, 14)
                .contentShape(Rectangle())
                .onLongPressGesture { if field != .putts { panel = .mark(field) } }
                .accessibilityAddTraits(.isHeader)
            HStack(spacing: 0) {
                ForEach(0...6, id: \.self) { number in
                    GolfChoice(selected: shown && value == number, faint: preview != nil) {
                        changeScore { GolfRules.setCounter(&$0, hole: hole, field: field, to: number) }
                    } label: {
                        Text("\(number)")
                    }
                    .disabled(number < minimum)
                    .accessibilityLabel("\(title) \(number)")
                }
                GolfChoice(selected: other, faint: preview != nil) {
                    panel = .wheel(field)
                } label: {
                    if other {
                        Text("\(value)")
                    } else {
                        Image(systemName: "ellipsis")
                    }
                }
                .accessibilityLabel(other ? "\(title) \(value)" : "\(title), other number")
            }
        }
    }

    private func wheel(_ round: GolfRound, field: GolfField) -> some View {
        let hole = round.currentHole
        let score = round.players[round.currentPlayer].score
        let minimum = GolfRules.minimumCounter(score, hole: hole, field: field)
        let par = round.par[hole]
        let preview = !score.isEntered(hole: hole) && par >= 3
        let current = preview ? (field == .out100 ? par - 2 : 2)
            : GolfRules.counterValue(score, hole: hole, field: field)
        return CounterWheel(title: field.shortName, range: minimum...GolfLimits.maxCounter,
                            selection: max(minimum, current)) { value in
            changeScore { GolfRules.setCounter(&$0, hole: hole, field: field, to: value) }
        }
    }

    private func detailRow(_ round: GolfRound, score: GolfPlayerScore) -> some View {
        let hole = round.currentHole
        let notes = score.markNotes(hole: hole).joined(separator: ", ")
        return HStack(spacing: 4) {
            Button { panel = .mark(.out100) } label: {
                VStack(alignment: .leading, spacing: 0) {
                    Label("Penalty · Bunker", systemImage: "exclamationmark.triangle").font(.body)
                    if !notes.isEmpty {
                        Text(notes).font(.footnote).foregroundStyle(.secondary)
                    }
                }
                .lineLimit(1).minimumScaleFactor(0.7)
                .frame(minHeight: GolfSpace.target)
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            Spacer(minLength: 0)
            if GolfStats.fairwayEligible(round, hole: hole) {
                Text("Fairway").font(.footnote).foregroundStyle(.secondary).lineLimit(1)
                fairwayChoice(.hit, hole: hole, current: score.fairways[hole]).frame(width: 52)
                fairwayChoice(.missed, hole: hole, current: score.fairways[hole]).frame(width: 70)
            }
        }
        .padding(.horizontal, 6)
    }

    private func fairwayChoice(_ answer: GolfFairwayState, hole: Int, current: GolfFairwayState) -> some View {
        let selected = current == answer
        let title = answer == .hit ? "Hit" : "Missed"
        return GolfChoice(selected: selected) {
            // Tapping the current answer clears it.
            changeScore { $0.fairways[hole] = selected ? GolfFairwayState.none : answer }
        } label: {
            Text(title)
        }
        .accessibilityLabel("Fairway \(title)")
    }

    private func nineStrip(_ round: GolfRound, score: GolfPlayerScore) -> some View {
        let page = round.currentHole / 9
        let side = min(stripSide, 36)
        return VStack(spacing: 0) {
            if round.holeCount > 9 {
                HStack(spacing: 24) {
                    ForEach(0..<2, id: \.self) { nine in
                        Button {
                            if nine != page { go(to: nine * 9) }
                        } label: {
                            Text(nine == 0 ? "Front 9" : "Back 9")
                                .font(.footnote.weight(nine == page ? .bold : .regular))
                                .foregroundStyle(nine == page ? Color.primary : Color.secondary)
                                .frame(minWidth: 72, minHeight: GolfSpace.target)
                                .contentShape(Rectangle())
                        }
                        .buttonStyle(.plain)
                        .accessibilityAddTraits(nine == page ? .isSelected : [])
                    }
                }
            }
            HStack(spacing: 0) {
                ForEach((page * 9)..<(page * 9 + 9), id: \.self) { h in
                    let selected = h == round.currentHole
                    let entered = score.isEntered(hole: h)
                    let number = round.courseHoleNumber(for: h)
                    let gross = GolfStats.holeScore(round, score, hole: h)
                    Button { go(to: h) } label: {
                        VStack(spacing: 2) {
                            Text("\(number)")
                                .font(.footnote.weight(selected ? .bold : .regular).monospacedDigit())
                                .frame(minWidth: 24, minHeight: 20)
                                .foregroundStyle(selected ? Color.white : Color.secondary)
                                .background(selected ? Color.fairway : Color.clear,
                                            in: RoundedRectangle(cornerRadius: 5))
                            if entered {
                                ScoreMark(gross: gross, par: round.par[h], side: side)
                            } else {
                                Text("·").foregroundStyle(.secondary).frame(width: side, height: side)
                            }
                        }
                        .frame(maxWidth: .infinity, minHeight: GolfSpace.target)
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityLabel("Hole \(number)")
                    .accessibilityValue(entered
                        ? GolfScoreMark.spokenScore(gross: gross, par: round.par[h]) : "Not played")
                    .accessibilityAddTraits(selected ? .isSelected : [])
                }
            }
        }
    }

    private func changeScore(_ change: (inout GolfPlayerScore) -> Void = { _ in }) {
        appState.updateActiveRound { round in
            let hole = round.currentHole
            let slot = round.currentPlayer
            GolfRules.seedHoleAtPar(&round.players[slot].score, hole: hole, par: round.par[hole])
            change(&round.players[slot].score)
        }
        appState.hapticLight()
    }

    private func completeCardJump() {
        guard let target = cardJump else { return }
        cardJump = nil
        go(to: target)
    }

    private func go(to target: Int) {
        guard panel == nil, let round = appState.activeRound else { return }
        switch GolfRules.holeMove(in: round, to: target, prompted: appState.promptedFairways) {
        case .stay: return
        case .askFairway: panel = .fairway(target)
        case .move:
            appState.updateActiveRound { $0.currentHole = target }
            appState.hapticLight()
        }
    }

    private func fairwayPrompt(_ round: GolfRound, target: Int) -> some View {
        let hole = round.currentHole
        return VStack(spacing: 18) {
            Text("Hole \(round.courseHoleNumber(for: hole)) · Fairway?").font(.title2.bold())
            HStack {
                ForEach([GolfFairwayState.hit, .missed, GolfFairwayState.none], id: \.rawValue) { answer in
                    Button {
                        appState.promptedFairways.insert(hole)
                        appState.updateActiveRound { r in
                            r.players[round.currentPlayer].score.fairways[hole] = answer
                            r.currentHole = target
                        }
                        panel = nil
                        appState.hapticLight()
                    } label: {
                        Text(answer == .hit ? "Hit" : answer == .missed ? "Missed" : "Skip")
                            .font(.title3.weight(.semibold)).frame(maxWidth: .infinity, minHeight: 54)
                            .background(answer == GolfFairwayState.none ? Color.clear : Color(.secondarySystemFill),
                                        in: RoundedRectangle(cornerRadius: 14))
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                }
            }
        }
        .padding()
        .presentationDetents([.height(190), .medium])
        .interactiveDismissDisabled()
    }
}

private struct CounterWheel: View {
    let title: String
    let range: ClosedRange<Int>
    let onDone: (Int) -> Void
    @State private var selection: Int
    @Environment(\.dismiss) private var dismiss

    init(title: String, range: ClosedRange<Int>, selection: Int, onDone: @escaping (Int) -> Void) {
        self.title = title
        self.range = range
        self.onDone = onDone
        _selection = State(initialValue: selection)
    }

    var body: some View {
        NavigationStack {
            Picker(title, selection: $selection) {
                ForEach(range, id: \.self) { Text("\($0)").tag($0) }
            }
            .pickerStyle(.wheel)
            .navigationTitle(title)
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button("Cancel") { dismiss() }
                }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Done") {
                        onDone(selection)
                        dismiss()
                    }
                }
            }
        }
        .presentationDetents([.height(280)])
    }
}

private struct MarkSheet: View {
    @Environment(AppState.self) private var appState
    @Environment(\.dismiss) private var dismiss
    let round: GolfRound
    @State private var field: GolfField

    init(round: GolfRound, field: GolfField) {
        self.round = round
        _field = State(initialValue: field)
    }

    var body: some View {
        let hole = round.currentHole
        let slot = round.currentPlayer
        let score = round.players[slot].score
        let count = field == .in100 ? score.in100[hole] : score.out100[hole]
        let full = score.penalties[hole].count >= GolfLimits.maxPenaltiesPerHole || count >= GolfLimits.maxCounter
        return NavigationStack {
            List {
                Section {
                    Picker("Shot", selection: $field) {
                        Text(GolfField.out100.shortName).tag(GolfField.out100)
                        Text(GolfField.in100.shortName).tag(GolfField.in100)
                    }
                    .pickerStyle(.segmented)
                    ForEach(GolfPenaltyKind.allCases, id: \.rawValue) { kind in
                        Button {
                            appState.updateActiveRound { r in
                                GolfRules.seedHoleAtPar(&r.players[slot].score, hole: hole, par: r.par[hole])
                                GolfRules.appendPenalty(&r.players[slot].score, hole: hole, field: field, kind: kind)
                            }
                            appState.hapticLight()
                            dismiss()
                        } label: {
                            HStack {
                                Label(kind == .hazard ? "Hazard" : "Out of Bounds",
                                      systemImage: kind == .hazard ? "drop" : "xmark.octagon")
                                Spacer()
                                Text(kind.strokeCost == 1 ? "1 penalty stroke" : "\(kind.strokeCost) penalty strokes")
                                    .font(.footnote).foregroundStyle(.secondary)
                            }
                            .foregroundStyle(Color.primary)
                            .frame(minHeight: GolfSpace.target).contentShape(Rectangle())
                        }
                        .disabled(full)
                    }
                } footer: {
                    Text(full ? "Limit reached for this hole." : "Adds the shot and its penalty strokes.")
                }
                Toggle(isOn: Binding(
                    get: { appState.activeRound?.players[slot].score.bunkers[hole] ?? false },
                    set: { value in
                        appState.updateActiveRound { r in
                            GolfRules.seedHoleAtPar(&r.players[slot].score, hole: hole, par: r.par[hole])
                            r.players[slot].score.bunkers[hole] = value
                        }
                    }
                )) {
                    Label("Greenside Bunker", systemImage: "mountain.2")
                }
                .tint(.fairway)
                // Putts marks only come from imported rounds, but they must stay removable.
                ForEach(GolfField.allCases) { marked in
                    if let event = score.penalties(hole: hole, field: marked).last {
                        Button(role: .destructive) {
                            appState.updateActiveRound { r in
                                GolfRules.removeLatestPenalty(&r.players[slot].score, hole: hole, field: marked)
                            }
                            dismiss()
                        } label: {
                            Label("Undo \(event.kind.shortTag) on \(marked.shortName)",
                                  systemImage: "arrow.uturn.backward")
                        }
                    }
                }
            }
            .navigationTitle("Penalties · Hole \(round.courseHoleNumber(for: hole))")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar { Button("Done") { dismiss() } }
        }
        .presentationDetents([.medium, .large])
    }
}
