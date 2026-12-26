import ScorecardCore
import SwiftUI

struct ClubhouseTabs: View {
    @Environment(AppState.self) private var appState
    let photo: String
    @Binding var theme: ClubTheme?
    let automaticTheme: ClubTheme
    let today: Date

    private enum Section: Hashable {
        case home, history, clubhouse, courses, settings
    }

    @State private var selection = Section.home
    @State private var showingScoring = false

    var body: some View {
        adaptiveTabs
            .fullScreenCover(isPresented: $showingScoring) {
                NavigationStack {
                    ScoringView {
                        selection = .home
                        showingScoring = false
                    }
                    .toolbar {
                        ToolbarItem(placement: .topBarLeading) {
                            Button("Minimize Round", systemImage: "chevron.down") {
                                showingScoring = false
                            }
                        }
                    }
                }
                .modifier(ClubhouseErrors(enabled: true))
            }
            .modifier(ClubhouseErrors(enabled: !showingScoring))
    }

    @ViewBuilder
    private var adaptiveTabs: some View {
        if #available(iOS 26.1, *) {
            tabs
                .tabBarMinimizeBehavior(.onScrollDown)
                .tabViewBottomAccessory(isEnabled: appState.activeRound != nil) {
                    RoundAccessory(openScoring: openScoring)
                }
        } else if #available(iOS 26.0, *) {
            tabs.tabBarMinimizeBehavior(.onScrollDown)
        } else {
            tabs
        }
    }

    private func openScoring() {
        guard appState.activeRound != nil else { return }
        showingScoring = true
    }

    private var tabs: some View {
        TabView(selection: $selection) {
            HomeView(photo: photo, today: today, openScoring: openScoring)
                .modifier(RoundInset(openScoring: openScoring))
                .tabItem { Label("Home", systemImage: "house") }
                .tag(Section.home)

            NavigationStack { HistoryView(onStartEdit: openScoring) }
                .modifier(RoundInset(openScoring: openScoring))
                .tabItem { Label("History", systemImage: "clock.arrow.circlepath") }
                .tag(Section.history)

            NavigationStack { ClubhouseView(today: today) }
                .modifier(RoundInset(openScoring: openScoring))
                .tabItem { Label("Clubhouse", systemImage: "building.columns") }
                .tag(Section.clubhouse)

            NavigationStack { CoursesView() }
                .modifier(RoundInset(openScoring: openScoring))
                .tabItem { Label("Courses", systemImage: "map") }
                .tag(Section.courses)

            NavigationStack { SettingsView(theme: $theme, automaticTheme: automaticTheme) }
                .modifier(RoundInset(openScoring: openScoring))
                .tabItem { Label("Settings", systemImage: "gearshape") }
                .tag(Section.settings)
        }
    }
}

private struct ClubhouseErrors: ViewModifier {
    @Environment(AppState.self) private var appState
    let enabled: Bool

    func body(content: Content) -> some View {
        content.alert("Clubhouse", isPresented: Binding(
            get: { enabled && appState.lastError != nil },
            set: { if !$0 { appState.lastError = nil } }
        )) {
            Button("OK", role: .cancel) {}
        } message: {
            Text(appState.lastError ?? "")
        }
    }
}

@available(iOS 26.0, *)
private struct RoundAccessory: View {
    @Environment(\.tabViewBottomAccessoryPlacement) private var placement
    let openScoring: () -> Void

    var body: some View {
        LiveRoundBar(inline: placement == .inline, openScoring: openScoring)
    }
}

// Earlier iOS versions need an inset inside each tab to keep the last row reachable.
private struct RoundInset: ViewModifier {
    @Environment(AppState.self) private var appState
    let openScoring: () -> Void

    @ViewBuilder
    func body(content: Content) -> some View {
        if #available(iOS 26.1, *) {
            content
        } else {
            content.safeAreaInset(edge: .bottom, spacing: 0) {
                if appState.activeRound != nil {
                    LiveRoundBar(inline: false, openScoring: openScoring)
                        .padding(.vertical, 6)
                        .background(.regularMaterial)
                        .overlay(alignment: .top) { Divider() }
                }
            }
        }
    }
}

private struct LiveRoundBar: View {
    @Environment(AppState.self) private var appState
    @Environment(\.clubPalette) private var palette
    let inline: Bool
    let openScoring: () -> Void

    var body: some View {
        if let round = appState.activeRound {
            let player = round.players[round.currentPlayer]
            let hole = round.courseHoleNumber(for: round.currentHole)
            let gross = GolfStats.score(round, player.score)
            let played = GolfStats.thru(round, player.score) > 0
            let delta = GolfStats.toPar(round, player.score)
            let editing = appState.isEditingArchivedRound

            Button(action: openScoring) {
                HStack(spacing: inline ? 7 : 11) {
                    if !inline {
                        Image(systemName: editing ? "pencil" : "flag.fill")
                            .font(.subheadline.weight(.semibold))
                            .foregroundStyle(palette.coverAccent)
                            .frame(width: 34, height: 34)
                            .background(palette.fairway, in: Circle())
                    }
                    VStack(alignment: .leading, spacing: 1) {
                        Text(round.courseName).font(.club(.subheadline))
                        if !inline {
                            Text("\(player.name) · Hole \(hole)")
                                .font(.caption).foregroundStyle(palette.graphite)
                        }
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    if inline {
                        Text("H\(hole)").font(.caption.bold()).foregroundStyle(palette.accent)
                    }
                    Text(played ? "\(gross)" : "—")
                        .font(.club(inline ? .headline : .title3).monospacedDigit())
                    if !inline && played && GolfStats.hasPar(round) {
                        Text(GolfStats.formatToPar(delta))
                            .font(.caption.bold().monospacedDigit())
                            .foregroundStyle(palette.scoreInk(delta))
                    }
                    Image(systemName: "chevron.up").font(.caption.bold()).foregroundStyle(palette.accent)
                }
                .foregroundStyle(palette.ink)
                .lineLimit(1)
                .padding(.horizontal, inline ? 8 : 16)
                .frame(maxWidth: .infinity, minHeight: 44)
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .accessibilityLabel(editing ? "Resume Editing" : "Resume Round")
            .accessibilityValue("\(round.courseName), \(player.name), hole \(hole), \(gross) strokes")
        }
    }
}
