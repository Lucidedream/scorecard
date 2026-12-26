import SwiftUI
import UIKit

@main
struct ScorecardApp: App {
    // An absent override follows the calendar; stored manual themes keep their existing raw values.
    @AppStorage("scorecardTheme") private var theme: ClubTheme?
    @AppStorage("seasonalIcons") private var seasonalIcons = true
    @State private var updatingIcon = false
    @State private var today = Date.now
    @State private var appState = AppState()
    @State private var homePhotos: [String: String] = [:]
    @Environment(\.scenePhase) private var scenePhase

    init() {
        let bar = UINavigationBar.appearance()
        bar.titleTextAttributes = Self.titleAttributes(.headline)
        bar.largeTitleTextAttributes = Self.titleAttributes(.largeTitle)
    }

    private static func titleAttributes(_ style: UIFont.TextStyle) -> [NSAttributedString.Key: Any] {
        let font = UIFont.preferredFont(forTextStyle: style)
        let serif = font.fontDescriptor.withDesign(.serif) ?? font.fontDescriptor
        return [.font: UIFont(descriptor: serif, size: 0)]
    }

    @MainActor
    private func syncIcon() async {
        let app = UIApplication.shared
        guard app.supportsAlternateIcons, !updatingIcon else { return }
        updatingIcon = true
        defer { updatingIcon = false }
        while scenePhase == .active {
            let effective = theme ?? ClubTheme.closestMajor(on: today)
            let icon = seasonalIcons ? effective.artwork.map { $0 + "Icon" } : nil
            guard app.alternateIconName != icon else { return }
            do {
                try await app.setAlternateIconName(icon)
                guard app.alternateIconName == icon else { return }
            } catch {
                if scenePhase == .active { appState.lastError = "Couldn’t change the app icon. \(error.localizedDescription)" }
                return
            }
        }
    }

    var body: some Scene {
        WindowGroup {
            let automaticTheme = ClubTheme.closestMajor(on: today)
            let palette = (theme ?? automaticTheme).palette(on: today)
            let deck = HomePhotoDeck(theme: palette.theme, tournamentWeek: palette.tournament?.status.isTournamentWeek == true)
            ClubhouseTabs(photo: homePhotos[deck.suffix] ?? deck.photos[0],
                          theme: $theme, automaticTheme: automaticTheme, today: today)
                .environment(appState)
                .environment(\.clubPalette, palette)
                .tint(palette.accent)
                .onChange(of: seasonalIcons ? palette.theme.artwork : nil, initial: true) {
                    Task { await syncIcon() }
                }
                .onChange(of: deck.suffix, initial: true) {
                    if homePhotos[deck.suffix] == nil {
                        homePhotos[deck.suffix] = deck.draw()
                    }
                }
                .onReceive(NotificationCenter.default.publisher(for: UIApplication.significantTimeChangeNotification)) { _ in
                    today = .now
                }
                .onChange(of: scenePhase) { oldPhase, newPhase in
                    if oldPhase == .background {
                        homePhotos = [deck.suffix: deck.draw()]
                    }
                    if newPhase == .active {
                        today = .now
                        Task { await syncIcon() }
                    } else if newPhase == .inactive || newPhase == .background {
                        appState.flushActiveRound()
                    }
                }
        }
    }
}
