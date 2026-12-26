import ScorecardCore
import SwiftUI

struct ScoringView: View {
    @Environment(\.clubPalette) private var palette
    @Environment(AppState.self) private var appState
    let onExitToHome: () -> Void

    private enum Panel: Identifiable, Hashable {
        case statistics, holes, share, mark(GolfField), fairway(Int)

        var id: Self { self }
    }

    @State private var panel: Panel?
    @State private var showCard = false
    @State private var cardJump: Int?
    @State private var confirmFinish = false
    @State private var confirmAbandon = false
    @State private var finishedEntry: ArchivedRoundEntry?

    var body: some View {
        ZStack {
            palette.paper
            if let round = appState.activeRound {
                scoringContent(round)
                    .navigationTitle(round.courseName)
                    .toolbar {
                        ToolbarItem(placement: .primaryAction) { roundMenu }
                    }
                    .fullScreenCover(isPresented: $showCard, onDismiss: completeCardJump) {
                        NavigationStack {
                            ScorecardTableView(round: round) { cardJump = $0 }
                        }
                    }
                    .sheet(item: $panel) { selection in
                        panelContent(selection, round: round)
                    }
            }
        }
        .navigationBarTitleDisplayMode(.inline)
        .confirmationDialog(appState.isEditingArchivedRound ? "Save edits to this round?" : "Archive this round?",
                            isPresented: $confirmFinish, titleVisibility: .visible) {
            Button(appState.isEditingArchivedRound ? "Save Changes" : "Finish Round") {
                let editing = appState.isEditingArchivedRound
                guard let entry = appState.finishActiveRound(theme: palette.theme) else { return }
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
            let colors = entry.cardPalette(fallback: palette)
            NavigationStack {
                RoundSummaryView(entry: entry) { finishedEntry = nil }
            }
            .environment(\.clubPalette, colors)
            .tint(colors.accent)
        }
    }

    private var roundMenu: some View {
        Menu {
            Button("View Card", systemImage: "tablecells") { showCard = true }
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
            .tint(palette.isMonochrome ? palette.claret : .red)
        } label: {
            Label("Round Menu", systemImage: "ellipsis.circle")
        }
    }

    @ViewBuilder
    private func panelContent(_ selection: Panel, round: GolfRound) -> some View {
        switch selection {
        case .fairway(let target):
            fairwayPrompt(round, target: target)
        case .mark(let field):
            MarkSheet(round: round, field: field)
        default:
            NavigationStack {
                switch selection {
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
        ViewThatFits(in: .vertical) {
            holePage(round)
            ScrollView { holePage(round) }
        }
        .clubPage(palette)
    }

    private func holePage(_ round: GolfRound) -> some View {
        let player = round.players[round.currentPlayer]
        let score = player.score

        return VStack(spacing: 8) {
            if appState.isEditingArchivedRound {
                Label("Editing archived round", systemImage: "pencil").font(.subheadline.bold())
            }
            if round.enabledPlayerSlots.count > 1 {
                playerSwitcher(round).fixedSize(horizontal: false, vertical: true)
            }
            VStack(spacing: 8) {
                holeHeader(round, player: player)
                counter(.putts, in: round)
                counter(.in100, in: round)
                counter(.out100, in: round)
                totals(round, score: score).fixedSize(horizontal: false, vertical: true)
                nineStrip(round, score: score)
            }
            .contentShape(Rectangle())
            .simultaneousGesture(DragGesture(minimumDistance: 44).onEnded { drag in
                let delta = drag.translation
                guard drag.startLocation.x > 12, abs(delta.width) > 1.5 * abs(delta.height) else { return }
                go(to: round.currentHole + (delta.width < 0 ? 1 : -1))
            })
        }
        .padding(.horizontal, 12)
        .padding(.vertical, 8)
    }

    private func playerSwitcher(_ round: GolfRound) -> some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 8) {
                ForEach(round.enabledPlayerSlots, id: \.self) { slot in
                    let player = round.players[slot]
                    let selected = slot == round.currentPlayer
                    Button {
                        appState.updateActiveRound { $0.currentPlayer = slot }
                        appState.hapticLight()
                    } label: {
                        HStack(spacing: 6) {
                            Text(player.name)
                            Text("\(GolfStats.score(round, player.score))")
                            if GolfStats.hasPar(round) {
                                Text(GolfStats.formatToPar(GolfStats.toPar(round, player.score)))
                            }
                        }
                        .font(.subheadline.bold().monospacedDigit())
                        .padding(.horizontal, 14)
                        .frame(minHeight: 40)
                        .foregroundStyle(selected ? palette.paper : palette.ink)
                        .background(selected ? palette.accent : palette.stock, in: RoundedRectangle(cornerRadius: 5))
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(selected ? .isSelected : [])
                }
            }
        }
    }

    private func holeHeader(_ round: GolfRound, player: GolfPlayer) -> some View {
        let hole = round.currentHole
        let par = round.par[hole]
        let fw = player.score.fairways[hole]
        let subtitle = [
            player.yards[hole] > 0 ? "\(player.yards[hole]) yd" : nil,
            round.hasSi && round.si[hole] > 0 ? "SI \(round.si[hole])" : nil,
            player.tee
        ].compactMap { $0 }.joined(separator: " · ")

        return HStack(spacing: 4) {
            arrow("Previous hole", icon: "chevron.left", target: hole - 1)
                .disabled(hole == 0)
            VStack(alignment: .leading, spacing: 3) {
                let title = HStack(spacing: 6) {
                    Text("Hole \(round.courseHoleNumber(for: hole))").font(palette.displayFont(.title2))
                    if par > 0 {
                        Text("Par \(par)").font(.subheadline.bold())
                            .padding(.horizontal, 8).padding(.vertical, 3)
                            .foregroundStyle(palette.theme.isMajor ? palette.currentHoleInk : palette.ink)
                            .background(palette.theme.isMajor ? palette.currentHoleFill : palette.accent.opacity(0.10),
                                        in: RoundedRectangle(cornerRadius: 3))
                    }
                }
                ViewThatFits(in: .horizontal) {
                    if palette.theme.isMajor {
                        HStack(spacing: 6) {
                            palette.emblem(size: 18)
                            title
                        }
                        .fixedSize(horizontal: true, vertical: false)
                    }
                    title
                }
                Text(subtitle).font(.caption.weight(.medium)).foregroundStyle(palette.graphite)
            }
            .foregroundStyle(palette.ink)
            .lineLimit(1).minimumScaleFactor(0.72)
            .frame(maxWidth: .infinity, alignment: .leading)
            if GolfStats.fairwayEligible(round, hole: hole) {
                Button {
                    changeScore { $0.fairways[hole] = fw.next }
                } label: {
                    Text("FW: \(fw.shortLabel)")
                        .font(.subheadline.bold())
                        .frame(minWidth: 78, minHeight: 44)
                        .foregroundStyle(fw == .hit ? palette.paper : palette.ink)
                        .background(fw == .hit ? palette.accent :
                            fw == .missed ? palette.saddle.opacity(0.2) : palette.wash, in: RoundedRectangle(cornerRadius: 5))
                        .overlay { RoundedRectangle(cornerRadius: 5).strokeBorder(palette.rule, lineWidth: 0.6) }
                }
                .buttonStyle(.plain)
                .accessibilityLabel("Fairway")
                .accessibilityValue(fw == .none ? "Unanswered" : fw.shortLabel)
            }
            arrow("Next hole", icon: "chevron.right", target: hole + 1)
                .disabled(hole + 1 == round.holeCount)
        }
        .padding(.vertical, 8)
        .golfSurface(palette)
    }

    private func arrow(_ label: String, icon: String, target: Int) -> some View {
        Button { go(to: target) } label: {
            Image(systemName: icon).font(.title3.bold()).frame(width: 44, height: 48).contentShape(Rectangle())
        }
        .accessibilityLabel(label)
    }

    private func counter(_ field: GolfField, in round: GolfRound) -> some View {
        let hole = round.currentHole
        let score = round.players[round.currentPlayer].score
        let par = round.par[hole]
        let preview = !score.isEntered(hole: hole) && par >= 3
        let value = preview ? (field == .out100 ? par - 2 : 2) : GolfRules.counterValue(score, hole: hole, field: field)
        let events = score.penalties(hole: hole, field: field)
        let canMark = field != .putts
        return VStack(spacing: 0) {
            HStack(spacing: GolfSpace.row) {
                Text(field.displayName).font(.club(.title3)).foregroundStyle(palette.ink)
                    .lineLimit(1).minimumScaleFactor(0.8)
                    .frame(maxWidth: .infinity, minHeight: 44, alignment: .leading)
                    .contentShape(Rectangle())
                    .onLongPressGesture { if canMark { panel = .mark(field) } }
                if canMark {
                    Button { panel = .mark(field) } label: {
                        HStack(spacing: 4) {
                            if field == .in100 && score.bunkers[hole] { marker("B", count: 1, color: palette.saddle) }
                            marker("H", count: events.filter { $0.kind == .hazard }.count, color: palette.saddle)
                            marker("OB", count: events.filter { $0.kind == .ob }.count, color: palette.claret)
                            Label("Mark", systemImage: "plus")
                                .clubLabel()
                                .padding(.horizontal, 10).padding(.vertical, 6)
                                .overlay { Capsule().strokeBorder(palette.accent, lineWidth: 1) }
                        }
                        .frame(minHeight: 44).contentShape(Rectangle())
                    }
                    .accessibilityHint("Mark \(field.displayName) or undo a penalty")
                }
            }
            .padding(.horizontal, GolfSpace.margin)
            GeometryReader { geometry in
                let size = min(80, geometry.size.height * 0.76)
                let centerWidth = max(GolfSpace.target, size * 1.4)
                Text("\(value)")
                    .font(.system(size: size, weight: .semibold, design: .serif).monospacedDigit())
                    .foregroundStyle(preview ? palette.graphite : palette.ink)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                    .contentShape(Rectangle())
                    .gesture(LongPressGesture().exclusively(before: SpatialTapGesture()).onEnded { action in
                        switch action {
                        case .first:
                            if canMark { panel = .mark(field) }
                        case .second(let tap):
                            let offset = tap.location.x - geometry.size.width / 2
                            if abs(offset) > centerWidth / 2 {
                                adjust(field, hole: hole, increase: offset > 0)
                            } else if preview {
                                changeScore()
                            }
                        }
                    })
                    .accessibilityLabel(field.displayName)
                    .accessibilityValue(preview ? "\(value), par preview" : "\(value)")
                    .accessibilityAdjustableAction { direction in
                        switch direction {
                        case .increment: adjust(field, hole: hole, increase: true)
                        case .decrement: adjust(field, hole: hole, increase: false)
                        @unknown default: break
                        }
                    }
                    .accessibilityAction { if preview { changeScore() } }
                    .accessibilityHint(preview ? "Double-tap to record par" : "")
            }
            .frame(minHeight: 56, maxHeight: .infinity)
        }
        .padding(.horizontal, 6)
        .padding(.bottom, 10)
        .golfSurface(palette)
    }

    @ViewBuilder
    private func marker(_ text: String, count: Int, color: Color) -> some View {
        if count > 0 {
            Text(count == 1 ? text : "\(count)\(text)")
                .font(.caption.bold()).foregroundStyle(palette.ink)
                .padding(5).background(color.opacity(0.25), in: Capsule())
        }
    }

    private func totals(_ round: GolfRound, score: GolfPlayerScore) -> some View {
        let hole = round.currentHole
        let delta = GolfStats.toPar(round, score)
        return HStack(spacing: 0) {
            GolfMetric("Hole", score.isEntered(hole: hole) ? "\(GolfStats.holeScore(round, score, hole: hole))" : "—")
            Divider()
            GolfMetric("Total", "\(GolfStats.score(round, score))")
            Divider()
            GolfMetric("To Par", GolfStats.hasPar(round) ? GolfStats.formatToPar(delta) : "—")
                .foregroundStyle(palette.scoreInk(delta, doubleAt: 10))
        }
        .foregroundStyle(palette.ink)
        .padding(.vertical, 8)
        .golfSurface(palette)
    }

    private func nineStrip(_ round: GolfRound, score: GolfPlayerScore) -> some View {
        let page = round.currentHole / 9
        return VStack(spacing: 6) {
            if round.holeCount > 9 {
                Picker("Nine", selection: Binding(get: { page }, set: { go(to: $0 * 9) })) {
                    Text("Front 9").tag(0)
                    Text("Back 9").tag(1)
                }
                .pickerStyle(.segmented)
            }
            HStack(spacing: 3) {
                ForEach((page * 9)..<(page * 9 + 9), id: \.self) { h in
                    let selected = h == round.currentHole
                    let entered = score.isEntered(hole: h)
                    let number = round.courseHoleNumber(for: h)
                    let gross = GolfStats.holeScore(round, score, hole: h)
                    let diff = GolfStats.scoreVsPar(round, score, hole: h)
                    let scoreInk = entered && round.par[h] > 0 ? palette.scoreInk(diff) : palette.ink
                    Button { go(to: h) } label: {
                        VStack(spacing: 3) {
                            Text("\(number)").font(.caption.bold())
                            Text(entered ? "\(gross)" : "·")
                                .font(.body.bold()).lineLimit(1).minimumScaleFactor(0.7)
                                .foregroundStyle(selected ? palette.currentHoleInk : scoreInk)
                        }
                        .monospacedDigit()
                        .frame(maxWidth: .infinity, minHeight: 48)
                        .foregroundStyle(selected ? palette.currentHoleInk : palette.ink)
                        .background(selected ? palette.currentHoleFill : palette.stock, in: RoundedRectangle(cornerRadius: 4))
                    }
                    .buttonStyle(.plain)
                    .accessibilityLabel("Hole \(number)")
                    .accessibilityValue(entered ? GolfScoreMark.spokenScore(gross: gross, par: round.par[h]) : "Not entered")
                    .accessibilityAddTraits(selected ? .isSelected : [])
                }
            }
        }
    }

    private func adjust(_ field: GolfField, hole: Int, increase: Bool) {
        changeScore { score in
            if increase {
                GolfRules.incrementCounter(&score, hole: hole, field: field)
            } else {
                GolfRules.subtractOrUndoPenalty(&score, hole: hole, field: field)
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
            Text("Hole \(round.courseHoleNumber(for: hole)) · Fairway?").font(.club(.title2))
            HStack {
                ForEach([GolfFairwayState.hit, .missed, .none], id: \.rawValue) { answer in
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
                            .font(.headline).frame(maxWidth: .infinity, minHeight: 54)
                            .background(answer == .hit ? palette.accent.opacity(0.16) :
                                answer == .missed ? palette.saddle.opacity(0.2) : palette.stock,
                                in: RoundedRectangle(cornerRadius: 5))
                    }
                    .buttonStyle(.plain)
                }
            }
        }
        .padding()
        .foregroundStyle(palette.ink)
        .presentationBackground(palette.paper)
        .presentationDetents([.height(190), .medium])
        .interactiveDismissDisabled()
    }
}

private struct MarkSheet: View {
    @Environment(\.clubPalette) private var palette
    @Environment(AppState.self) private var appState
    @Environment(\.dismiss) private var dismiss
    let round: GolfRound
    let field: GolfField

    var body: some View {
        let hole = round.currentHole
        let slot = round.currentPlayer
        let score = round.players[slot].score
        let count = field == .in100 ? score.in100[hole] : score.out100[hole]
        let full = score.penalties[hole].count >= GolfLimits.maxPenaltiesPerHole || count >= GolfLimits.maxCounter
        return NavigationStack {
            List {
                Section {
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
                                      systemImage: kind == .hazard ? "drop.fill" : "xmark.octagon.fill")
                                Spacer()
                                Text("+\(kind.strokeCost)").monospacedDigit()
                            }
                            .font(.headline).frame(minHeight: 44).contentShape(Rectangle())
                        }
                        .disabled(full)
                    }
                } header: {
                    Text(field.displayName)
                } footer: {
                    Text(full ? "Limit reached for this hole." : "Adds one shot plus the penalty shown.")
                }
                .listRowBackground(palette.stock)
                if field == .in100 {
                    Toggle(isOn: Binding(
                        get: { appState.activeRound?.players[slot].score.bunkers[hole] ?? false },
                        set: { value in
                            appState.updateActiveRound { r in
                                GolfRules.seedHoleAtPar(&r.players[slot].score, hole: hole, par: r.par[hole])
                                r.players[slot].score.bunkers[hole] = value
                            }
                        }
                    )) {
                        Label("Greenside Bunker", systemImage: "mountain.2.fill")
                    }
                    .tint(palette.isMonochrome ? Color(white: 0.4) : palette.fairway)
                    .listRowBackground(palette.stock)
                }
                // Imported putt marks have no dedicated Mark button.
                ForEach([field, GolfField.putts]) { marked in
                    if let event = score.penalties(hole: hole, field: marked).last {
                        Button(role: .destructive) {
                            appState.updateActiveRound { r in
                                GolfRules.removeLatestPenalty(&r.players[slot].score, hole: hole, field: marked)
                            }
                            dismiss()
                        } label: {
                            Label("Undo \(event.kind.shortTag) on \(marked.shortName)", systemImage: "arrow.uturn.backward")
                        }
                        .tint(palette.isMonochrome ? palette.claret : .red)
                        .listRowBackground(palette.stock)
                    }
                }
            }
            .scrollContentBackground(.hidden)
            .clubPage(palette)
            .navigationTitle("Mark · Hole \(round.courseHoleNumber(for: hole))")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar { Button("Done") { dismiss() } }
        }
        .presentationDetents([.medium, .large])
    }
}
