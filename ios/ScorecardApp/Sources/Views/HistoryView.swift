import ScorecardCore
import SwiftUI

private struct HistoryTeeBadge: View {
    @Environment(\.clubPalette) private var palette
    let tee: String

    var body: some View {
        HStack(spacing: 5) {
            Circle()
                .fill(palette.teeDot(tee))
                .frame(width: 7, height: 7)
            Text(tee)
                .font(.caption2.weight(.semibold))
        }
        .foregroundStyle(palette.graphite)
        .padding(.horizontal, 8)
        .padding(.vertical, 3)
        .background(palette.wash, in: Capsule())
    }
}

struct HistoryView: View {
    @Environment(\.clubPalette) private var palette
    @Environment(AppState.self) private var appState
    let onStartEdit: () -> Void

    var body: some View {
        Group {
            if appState.playerGroups.isEmpty {
                ContentUnavailableView(
                    "No Rounds Yet",
                    systemImage: "clock.arrow.circlepath",
                    description: Text("Finished rounds and rounds imported from your X4 Pro will appear here.")
                )
                .clubPage(palette)
                .navigationTitle("History")
            } else if appState.playerGroups.count == 1, let solo = appState.playerGroups.first {
                // Solo golfer auto-opens straight into History Choice (matching X4 Pro).
                PlayerHistoryDetailView(group: solo, onStartEdit: onStartEdit)
            } else {
                List(appState.playerGroups) { group in
                    NavigationLink {
                        PlayerHistoryDetailView(group: group, onStartEdit: onStartEdit)
                    } label: {
                        HStack(spacing: 12) {
                            ZStack {
                                Circle()
                                    .fill(palette.accent.opacity(0.16))
                                    .frame(width: 38, height: 38)
                                Text(String(group.name.prefix(1)).uppercased())
                                    .font(.headline.weight(.bold))
                                    .foregroundStyle(palette.accent)
                            }
                            VStack(alignment: .leading, spacing: 2) {
                                Text(group.name)
                                    .font(.club(.title3))
                                    .foregroundStyle(palette.ink)
                                if let latest = group.rounds.first {
                                    Text("Latest: \(latest.entry.round.courseName)")
                                        .font(.caption)
                                        .foregroundStyle(palette.graphite)
                                        .lineLimit(1)
                                }
                            }
                            Spacer()
                            Text("\(group.rounds.count) round\(group.rounds.count == 1 ? "" : "s")")
                                .font(.caption.weight(.semibold))
                                .foregroundStyle(palette.graphite)
                                .padding(.horizontal, 9)
                                .padding(.vertical, 4)
                                .background(palette.wash, in: Capsule())
                        }
                        .padding(.vertical, 4)
                    }
                    .listRowBackground(palette.stock)
                }
                .clubList(palette)
                .navigationTitle("Players")
            }
        }
    }
}

struct PlayerHistoryDetailView: View {
    @Environment(\.clubPalette) private var palette
    @Environment(AppState.self) private var appState
    let group: PlayerHistoryGroup
    let onStartEdit: () -> Void

    @State private var selectedTab = 0
    @State private var pendingRemoval: PendingRemoval?

    private struct PendingRemoval {
        let entry: ArchivedRoundEntry
        let slot: Int
        let playerName: String
        let isMultiplayer: Bool
    }

    var body: some View {
        let currentGroup = appState.playerGroups.first(where: { $0.name == group.name }) ?? group

        VStack(spacing: 0) {
            Picker("Section", selection: $selectedTab) {
                Text("Rounds").tag(0)
                Text("Trends").tag(1)
                Text("Career").tag(2)
            }
            .pickerStyle(.segmented)
            .padding(.horizontal)
            .padding(.vertical, 10)
            .background(palette.paper)

            switch selectedTab {
            case 0:
                roundsList(currentGroup)
            case 1:
                TrendsView(rounds: currentGroup.rounds.map { ($0.entry.round, $0.slot) })
            default:
                CareerStatsView(rounds: currentGroup.rounds.map { ($0.entry.round, $0.slot) })
            }
        }
        .clubPage(palette)
        .navigationTitle(currentGroup.name)
        .navigationBarTitleDisplayMode(.inline)
        .confirmationDialog(
            pendingRemoval.map {
                $0.isMultiplayer
                    ? "Remove \($0.playerName) from this round?"
                    : "Delete this archived round?"
            } ?? "",
            isPresented: Binding(
                get: { pendingRemoval != nil },
                set: { if !$0 { pendingRemoval = nil } }
            ),
            titleVisibility: .visible
        ) {
            if let removal = pendingRemoval {
                Button(removal.isMultiplayer ? "Remove Player" : "Delete Round", role: .destructive) {
                    if removal.isMultiplayer {
                        appState.removePlayer(slot: removal.slot, from: removal.entry.filename)
                    } else {
                        appState.deleteArchivedRound(filename: removal.entry.filename)
                    }
                    pendingRemoval = nil
                }
            }
            Button("Cancel", role: .cancel) { pendingRemoval = nil }
        }
    }

    private func roundsList(_ currentGroup: PlayerHistoryGroup) -> some View {
        List {
            ForEach(Array(currentGroup.rounds.enumerated()), id: \.element.entry.id) { _, item in
                let round = item.entry.round
                let slot = item.slot
                let player = round.players[slot]
                let s = player.score
                let gross = GolfStats.score(round, s)
                let hasPar = GolfStats.hasPar(round)
                let toParVal = GolfStats.toPar(round, s)
                let isMultiplayer = round.enabledPlayerSlots.count > 1

                ZStack {
                    NavigationLink {
                        let colors = item.entry.cardPalette(fallback: palette)
                        ArchivedRoundMenuView(entry: item.entry, playerSlot: slot, onStartEdit: onStartEdit)
                            .environment(\.clubPalette, colors)
                            .tint(colors.accent)
                    } label: {
                        EmptyView()
                    }
                    .opacity(0)

                    HStack(spacing: 12) {
                        VStack(alignment: .leading, spacing: 6) {
                            Text(round.courseName)
                                .font(.club(.title3))
                                .foregroundStyle(palette.ink)
                                .lineLimit(1)

                            HStack(spacing: 6) {
                                Text(round.dateString ?? "Undated")
                                    .font(.caption.weight(.medium))
                                    .foregroundStyle(palette.graphite)
                                Text("·")
                                    .foregroundStyle(palette.graphite)
                                Text("\(round.holeCount)H")
                                    .font(.caption.weight(.semibold).monospacedDigit())
                                    .foregroundStyle(palette.graphite)
                                HistoryTeeBadge(tee: player.tee)
                                if isMultiplayer {
                                    Image(systemName: "person.2.fill")
                                        .font(.caption2)
                                        .foregroundStyle(palette.graphite)
                                }
                            }
                        }

                        Spacer(minLength: 8)

                        VStack(alignment: .trailing, spacing: 4) {
                            Text("\(gross)")
                                .font(.club(.title).monospacedDigit())
                                .foregroundStyle(palette.ink)
                            if hasPar {
                                let color = palette.scoreInk(toParVal, doubleAt: 10)
                                Text(GolfStats.formatToPar(toParVal))
                                    .font(.caption.weight(.bold).monospacedDigit())
                                    .foregroundStyle(color)
                                    .padding(.horizontal, 8)
                                    .padding(.vertical, 2)
                                    .background(color.opacity(0.14), in: Capsule())
                            } else {
                                Text("Par-free")
                                    .font(.caption2.weight(.medium))
                                    .foregroundStyle(palette.graphite)
                            }
                        }

                        Image(systemName: "chevron.right")
                            .font(.caption.weight(.semibold))
                            .foregroundStyle(palette.graphite)
                    }
                    .padding(.horizontal, 14)
                    .padding(.vertical, 12)
                    .golfSurface(palette)
                }
                .listRowInsets(EdgeInsets(top: 5, leading: 16, bottom: 5, trailing: 16))
                .listRowSeparator(.hidden)
                .listRowBackground(Color.clear)
                .swipeActions(edge: .trailing, allowsFullSwipe: false) {
                    if appState.editingFilename != item.entry.filename {
                        Button(role: .destructive) {
                            pendingRemoval = PendingRemoval(
                                entry: item.entry,
                                slot: slot,
                                playerName: player.name,
                                isMultiplayer: isMultiplayer
                            )
                        } label: {
                            Label(isMultiplayer ? "Remove" : "Delete", systemImage: "trash")
                        }
                        .tint(palette.isMonochrome ? palette.claret : .red)
                    }
                }
            }
        }
        .clubList(palette)
    }
}

struct ArchivedRoundMenuView: View {
    @Environment(\.clubPalette) private var palette
    @Environment(AppState.self) private var appState
    @Environment(\.dismiss) private var dismiss

    let entry: ArchivedRoundEntry
    let playerSlot: Int
    let onStartEdit: () -> Void

    @State private var confirmDelete = false
    @State private var showCard = false
    @State private var activeModal: Modal?

    enum Modal: Identifiable {
        case stats, holes, share
        var id: Int { hashValue }
    }

    var body: some View {
        let round = entry.round
        let player = round.players[playerSlot]
        let s = player.score
        let gross = GolfStats.score(round, s)
        let hasPar = GolfStats.hasPar(round)
        let toParVal = GolfStats.toPar(round, s)
        let thru = GolfStats.thru(round, s)
        let putts = GolfStats.puttsTotal(round, s)
        let penalties = GolfStats.penaltyTotal(round, s)
        let isMultiplayer = round.enabledPlayerSlots.count > 1

        ScrollView {
            VStack(spacing: 16) {
                VStack(spacing: 14) {
                    HStack(alignment: .top, spacing: 12) {
                        VStack(alignment: .leading, spacing: 6) {
                            Text(round.courseName)
                                .font(palette.displayFont(.title2))
                                .foregroundStyle(palette.ink)
                            Text("\(round.dateString ?? "Undated") · \(player.name)")
                                .font(.subheadline)
                                .foregroundStyle(palette.graphite)
                            HStack(spacing: 6) {
                                HistoryTeeBadge(tee: player.tee)
                                Text("\(round.holeCount) holes")
                                    .font(.caption2.weight(.semibold))
                                    .foregroundStyle(palette.graphite)
                                    .padding(.horizontal, 8)
                                    .padding(.vertical, 3)
                                    .background(palette.wash, in: Capsule())
                                if isMultiplayer {
                                    Label("\(round.enabledPlayerSlots.count) players", systemImage: "person.2.fill")
                                        .font(.caption2.weight(.semibold))
                                        .foregroundStyle(palette.graphite)
                                        .padding(.horizontal, 8)
                                        .padding(.vertical, 3)
                                        .background(palette.wash, in: Capsule())
                                }
                            }
                        }

                        Spacer(minLength: 8)

                        VStack(alignment: .trailing, spacing: 6) {
                            Text("\(gross)")
                                .font(.club(.largeTitle).monospacedDigit())
                                .foregroundStyle(palette.ink)
                            if hasPar {
                                let color = palette.scoreInk(toParVal, doubleAt: 10)
                                Text(GolfStats.formatToPar(toParVal))
                                    .font(.subheadline.weight(.bold).monospacedDigit())
                                    .foregroundStyle(color)
                                    .padding(.horizontal, 10)
                                    .padding(.vertical, 3)
                                    .background(color.opacity(0.15), in: Capsule())
                            }
                        }
                    }

                    Divider()

                    HStack {
                        heroStat(label: "Thru", value: "\(thru)/\(round.holeCount)")
                        Spacer()
                        heroStat(label: "Putts", value: "\(putts)")
                        Spacer()
                        heroStat(label: "Penalties", value: "\(penalties)")
                    }
                }
                .padding(16)
                .golfSurface(palette)

                // 2x2 Icon Tile Grid
                LazyVGrid(
                    columns: [GridItem(.flexible(), spacing: 12), GridItem(.flexible(), spacing: 12)],
                    spacing: 12
                ) {
                    menuTile("View Card", subtitle: entry.edition?.imprint ?? "Full scorecard", icon: "tablecells") {
                        showCard = true
                    }
                    menuTile("Hole by Hole", subtitle: "\(round.holeCount) holes", icon: "list.number") {
                        activeModal = .holes
                    }
                    menuTile("Statistics", subtitle: "FIR, GIR & putts", icon: "chart.bar") {
                        activeModal = .stats
                    }
                    menuTile("Send / Share", subtitle: "QR, JSON & CSV", icon: "square.and.arrow.up") {
                        activeModal = .share
                    }
                }

                // Bottom Actions
                VStack(spacing: 10) {
                    Button {
                        if !appState.isEditingArchivedRound {
                            appState.beginEditingArchivedRound(entry)
                        }
                        dismiss()
                        onStartEdit()
                    } label: {
                        Label(appState.editingFilename == entry.filename ? "Resume Editing" : "Edit Round", systemImage: "pencil")
                            .font(.headline)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 12)
                    }
                    .buttonStyle(.bordered)
                    .disabled(appState.isEditingArchivedRound && appState.editingFilename != entry.filename)

                    Button(role: .destructive) {
                        confirmDelete = true
                    } label: {
                        Label(isMultiplayer ? "Remove Player" : "Delete Round", systemImage: "trash")
                            .font(.headline)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 12)
                    }
                    .buttonStyle(.bordered)
                    .tint(palette.isMonochrome ? palette.claret : .red)
                    .disabled(appState.editingFilename == entry.filename)
                }
                .padding(.top, 4)
            }
            .padding()
        }
        .clubPage(palette)
        .navigationTitle("Archived Round")
        .navigationBarTitleDisplayMode(.inline)
        .fullScreenCover(isPresented: $showCard) {
            NavigationStack { ScorecardTableView(round: round, edition: entry.edition) }
        }
        .sheet(item: $activeModal) { modal in
            NavigationStack {
                switch modal {
                case .stats: RoundStatisticsView(round: round, playerSlot: playerSlot)
                case .holes: HoleReviewView(round: round, playerSlot: playerSlot)
                case .share: ShareRoundSheet(round: round)
                }
            }
        }
        .confirmationDialog(
            isMultiplayer ? "Remove \(player.name) from this round?" : "Delete this archived round?",
            isPresented: $confirmDelete,
            titleVisibility: .visible
        ) {
            Button(isMultiplayer ? "Remove Player" : "Delete Round", role: .destructive) {
                if isMultiplayer {
                    appState.removePlayer(slot: playerSlot, from: entry.filename)
                } else {
                    appState.deleteArchivedRound(filename: entry.filename)
                }
                dismiss()
            }
            Button("Cancel", role: .cancel) {}
        }
    }

    private func heroStat(label: String, value: String) -> some View {
        VStack(spacing: 2) {
            Text(value)
                .font(.club(.headline).monospacedDigit())
                .foregroundStyle(palette.ink)
            Text(label)
                .font(.caption2.weight(.medium))
                .foregroundStyle(palette.graphite)
        }
        .frame(maxWidth: .infinity)
    }

    private func menuTile(
        _ title: String,
        subtitle: String,
        icon: String,
        action: @escaping () -> Void
    ) -> some View {
        Button(action: action) {
            VStack(alignment: .leading, spacing: 10) {
                Image(systemName: icon)
                    .font(.title3)
                    .frame(height: 30)
                    .foregroundStyle(palette.accent)
                VStack(alignment: .leading, spacing: 2) {
                    Text(title)
                        .font(.club(.headline))
                        .foregroundStyle(palette.ink)
                    Text(subtitle)
                        .font(.caption)
                        .foregroundStyle(palette.graphite)
                        .lineLimit(1)
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .padding(14)
            .golfSurface(palette)
        }
        .buttonStyle(.plain)
    }
}
