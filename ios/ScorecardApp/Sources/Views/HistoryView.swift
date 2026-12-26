import ScorecardCore
import SwiftUI

private func historyToParColor(_ value: Int) -> Color {
    if value < 0 { return .green }
    if value == 0 { return .teal }
    if value >= 10 { return .red }
    return .orange
}

private func historyTeeDotColor(_ tee: String) -> Color {
    switch tee.lowercased() {
    case "black", "championship", "tips": return .primary
    case "blue": return .blue
    case "white": return Color(.systemGray2)
    case "gold", "yellow", "senior": return .yellow
    case "red", "forward": return .red
    case "green": return .green
    default: return .accentColor
    }
}

private struct HistoryTeeBadge: View {
    let tee: String

    var body: some View {
        HStack(spacing: 5) {
            Circle()
                .fill(historyTeeDotColor(tee))
                .frame(width: 7, height: 7)
            Text(tee)
                .font(.caption2.weight(.semibold))
        }
        .foregroundStyle(.secondary)
        .padding(.horizontal, 8)
        .padding(.vertical, 3)
        .background(Color(.tertiarySystemFill), in: Capsule())
    }
}

struct HistoryView: View {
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
                                    .fill(Color.accentColor.opacity(0.16))
                                    .frame(width: 38, height: 38)
                                Text(String(group.name.prefix(1)).uppercased())
                                    .font(.headline.weight(.bold))
                                    .foregroundStyle(Color.accentColor)
                            }
                            VStack(alignment: .leading, spacing: 2) {
                                Text(group.name)
                                    .font(.headline)
                                if let latest = group.rounds.first {
                                    Text("Latest: \(latest.entry.round.courseName)")
                                        .font(.caption)
                                        .foregroundStyle(.secondary)
                                        .lineLimit(1)
                                }
                            }
                            Spacer()
                            Text("\(group.rounds.count) round\(group.rounds.count == 1 ? "" : "s")")
                                .font(.caption.weight(.semibold))
                                .foregroundStyle(.secondary)
                                .padding(.horizontal, 9)
                                .padding(.vertical, 4)
                                .background(Color(.tertiarySystemFill), in: Capsule())
                        }
                        .padding(.vertical, 4)
                    }
                }
                .listStyle(.insetGrouped)
                .navigationTitle("Players")
            }
        }
    }
}

struct PlayerHistoryDetailView: View {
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
            .background(Color(.systemGroupedBackground))

            switch selectedTab {
            case 0:
                roundsList(currentGroup)
            case 1:
                TrendsView(rounds: currentGroup.rounds.map { ($0.entry.round, $0.slot) })
            default:
                CareerStatsView(rounds: currentGroup.rounds.map { ($0.entry.round, $0.slot) })
            }
        }
        .background(Color(.systemGroupedBackground))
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
                        ArchivedRoundMenuView(entry: item.entry, playerSlot: slot, onStartEdit: onStartEdit)
                    } label: {
                        EmptyView()
                    }
                    .opacity(0)

                    HStack(spacing: 12) {
                        VStack(alignment: .leading, spacing: 6) {
                            Text(round.courseName)
                                .font(.headline)
                                .foregroundStyle(.primary)
                                .lineLimit(1)

                            HStack(spacing: 6) {
                                Text(round.dateString ?? "Undated")
                                    .font(.caption.weight(.medium))
                                    .foregroundStyle(.secondary)
                                Text("·")
                                    .foregroundStyle(.tertiary)
                                Text("\(round.holeCount)H")
                                    .font(.caption.weight(.semibold).monospacedDigit())
                                    .foregroundStyle(.secondary)
                                HistoryTeeBadge(tee: player.tee)
                                if isMultiplayer {
                                    Image(systemName: "person.2.fill")
                                        .font(.caption2)
                                        .foregroundStyle(.secondary)
                                }
                            }
                        }

                        Spacer(minLength: 8)

                        VStack(alignment: .trailing, spacing: 4) {
                            Text("\(gross)")
                                .font(.system(size: 26, weight: .heavy, design: .rounded).monospacedDigit())
                                .foregroundStyle(.primary)
                            if hasPar {
                                let color = historyToParColor(toParVal)
                                Text(GolfStats.formatToPar(toParVal))
                                    .font(.caption.weight(.bold).monospacedDigit())
                                    .foregroundStyle(color)
                                    .padding(.horizontal, 8)
                                    .padding(.vertical, 2)
                                    .background(color.opacity(0.14), in: Capsule())
                            } else {
                                Text("Par-free")
                                    .font(.caption2.weight(.medium))
                                    .foregroundStyle(.secondary)
                            }
                        }

                        Image(systemName: "chevron.right")
                            .font(.caption.weight(.semibold))
                            .foregroundStyle(.tertiary)
                    }
                    .padding(.horizontal, 14)
                    .padding(.vertical, 12)
                    .background(
                        Color(.secondarySystemGroupedBackground),
                        in: RoundedRectangle(cornerRadius: 16, style: .continuous)
                    )
                }
                .listRowInsets(EdgeInsets(top: 5, leading: 16, bottom: 5, trailing: 16))
                .listRowSeparator(.hidden)
                .listRowBackground(Color.clear)
                .swipeActions(edge: .trailing, allowsFullSwipe: false) {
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
                }
            }
        }
        .listStyle(.plain)
        .scrollContentBackground(.hidden)
        .background(Color(.systemGroupedBackground))
    }
}

struct ArchivedRoundMenuView: View {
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
                // Hero Header Card
                VStack(spacing: 14) {
                    HStack(alignment: .top, spacing: 12) {
                        VStack(alignment: .leading, spacing: 6) {
                            Text(round.courseName)
                                .font(.title3.weight(.bold))
                                .foregroundStyle(.primary)
                            Text("\(round.dateString ?? "Undated") · \(player.name)")
                                .font(.subheadline)
                                .foregroundStyle(.secondary)
                            HStack(spacing: 6) {
                                HistoryTeeBadge(tee: player.tee)
                                Text("\(round.holeCount) holes")
                                    .font(.caption2.weight(.semibold))
                                    .foregroundStyle(.secondary)
                                    .padding(.horizontal, 8)
                                    .padding(.vertical, 3)
                                    .background(Color(.tertiarySystemFill), in: Capsule())
                                if isMultiplayer {
                                    Label("\(round.enabledPlayerSlots.count) players", systemImage: "person.2.fill")
                                        .font(.caption2.weight(.semibold))
                                        .foregroundStyle(.secondary)
                                        .padding(.horizontal, 8)
                                        .padding(.vertical, 3)
                                        .background(Color(.tertiarySystemFill), in: Capsule())
                                }
                            }
                        }

                        Spacer(minLength: 8)

                        VStack(alignment: .trailing, spacing: 6) {
                            Text("\(gross)")
                                .font(.system(size: 38, weight: .heavy, design: .rounded).monospacedDigit())
                                .foregroundStyle(.primary)
                            if hasPar {
                                let color = historyToParColor(toParVal)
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
                .background(
                    Color(.secondarySystemGroupedBackground),
                    in: RoundedRectangle(cornerRadius: 18, style: .continuous)
                )

                // 2x2 Icon Tile Grid
                LazyVGrid(
                    columns: [GridItem(.flexible(), spacing: 12), GridItem(.flexible(), spacing: 12)],
                    spacing: 12
                ) {
                    menuTile("View Card", subtitle: "Full scorecard", icon: "tablecells", color: .blue) {
                        showCard = true
                    }
                    menuTile("Hole by Hole", subtitle: "\(round.holeCount) holes", icon: "list.number", color: .teal) {
                        activeModal = .holes
                    }
                    menuTile("Statistics", subtitle: "FIR, GIR & putts", icon: "chart.bar.fill", color: .green) {
                        activeModal = .stats
                    }
                    menuTile("Send / Share", subtitle: "QR, JSON & CSV", icon: "square.and.arrow.up", color: .orange) {
                        activeModal = .share
                    }
                }

                // Bottom Actions
                VStack(spacing: 10) {
                    Button {
                        appState.beginEditingArchivedRound(entry)
                        onStartEdit()
                    } label: {
                        Label("Edit Round", systemImage: "pencil")
                            .font(.headline)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 12)
                    }
                    .buttonStyle(.bordered)

                    Button(role: .destructive) {
                        confirmDelete = true
                    } label: {
                        Label(isMultiplayer ? "Remove Player" : "Delete Round", systemImage: "trash")
                            .font(.headline)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 12)
                    }
                    .buttonStyle(.bordered)
                }
                .padding(.top, 4)
            }
            .padding()
        }
        .background(Color(.systemGroupedBackground))
        .navigationTitle("Archived Round")
        .navigationBarTitleDisplayMode(.inline)
        .fullScreenCover(isPresented: $showCard) {
            NavigationStack { ScorecardTableView(round: round) }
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
                .font(.subheadline.weight(.bold).monospacedDigit())
                .foregroundStyle(.primary)
            Text(label)
                .font(.caption2.weight(.medium))
                .foregroundStyle(.secondary)
        }
        .frame(maxWidth: .infinity)
    }

    private func menuTile(
        _ title: String,
        subtitle: String,
        icon: String,
        color: Color,
        action: @escaping () -> Void
    ) -> some View {
        Button(action: action) {
            VStack(alignment: .leading, spacing: 10) {
                ZStack {
                    RoundedRectangle(cornerRadius: 10, style: .continuous)
                        .fill(color.opacity(0.15))
                        .frame(width: 40, height: 40)
                    Image(systemName: icon)
                        .font(.title3.weight(.semibold))
                        .foregroundStyle(color)
                }
                VStack(alignment: .leading, spacing: 2) {
                    Text(title)
                        .font(.headline)
                        .foregroundStyle(.primary)
                    Text(subtitle)
                        .font(.caption)
                        .foregroundStyle(.secondary)
                        .lineLimit(1)
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .padding(14)
            .background(
                Color(.secondarySystemGroupedBackground),
                in: RoundedRectangle(cornerRadius: 16, style: .continuous)
            )
        }
        .buttonStyle(.plain)
    }
}
