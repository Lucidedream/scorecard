import Foundation
import Observation
import ScorecardCore
import SwiftUI
#if canImport(UIKit)
import UIKit
#endif

@Observable
@MainActor
final class AppState {
    let store: GolfLocalStore

    var activeRound: GolfRound?
    var promptedFairways: Set<Int> = []
    var editingFilename: String?
    var archivedRounds: [ArchivedRoundEntry] = []
    var courses: [GolfCourse] = []
    var recentCourses: [GolfCourse] = []
    var playerGroups: [PlayerHistoryGroup] = []
    var lastError: String?

    var isEditingArchivedRound: Bool { editingFilename != nil }

    init(store: GolfLocalStore = .defaultDocumentsStore()) {
        self.store = store
        reloadAll()
    }

    func reloadAll() {
        if activeRound == nil { activeRound = store.loadActiveRound() }
        archivedRounds = store.listArchivedRounds()
        courses = store.listCourses()
        recentCourses = store.recentCourses(limit: 5, archived: archivedRounds, courses: courses)
        playerGroups = store.playerHistoryGroups(archived: archivedRounds)
    }

    func startNewRound(_ round: GolfRound) {
        promptedFairways.removeAll()
        editingFilename = nil
        activeRound = round
        flushActiveRound()
    }

    func beginEditingArchivedRound(_ entry: ArchivedRoundEntry) {
        promptedFairways.removeAll()
        editingFilename = entry.filename
        var copy = entry.round
        copy.currentHole = 0
        copy.currentPlayer = copy.enabledPlayerSlots.first ?? 0
        activeRound = copy
    }

    func updateActiveRound(_ mutate: (inout GolfRound) -> Void) {
        guard var round = activeRound else { return }
        mutate(&round)
        activeRound = round
        if !isEditingArchivedRound {
            flushActiveRound()
        }
    }

    func flushActiveRound() {
        guard !isEditingArchivedRound, let round = activeRound else { return }
        do {
            try store.saveActiveRound(round)
        } catch {
            lastError = error.localizedDescription
        }
    }

    @discardableResult
    func finishActiveRound(theme: ClubTheme) -> ArchivedRoundEntry? {
        guard let round = activeRound else { return nil }
        do {
            let entry = try store.archiveRound(round, replacingFilename: editingFilename, themeID: theme.rawValue)
            if !isEditingArchivedRound {
                store.clearActiveRound()
            }
            activeRound = nil
            editingFilename = nil
            reloadAll()
            return entry
        } catch {
            lastError = error.localizedDescription
            return nil
        }
    }

    func abandonActiveRound() {
        if !isEditingArchivedRound {
            store.clearActiveRound()
        }
        activeRound = nil
        editingFilename = nil
        reloadAll()
    }

    func deleteArchivedRound(filename: String) {
        do {
            try store.deleteArchivedRound(filename: filename)
            reloadAll()
        } catch {
            lastError = error.localizedDescription
        }
    }

    func removePlayer(slot: Int, from filename: String) {
        do {
            try store.removePlayer(slot: slot, from: filename)
            reloadAll()
        } catch {
            lastError = error.localizedDescription
        }
    }

    @discardableResult
    func importFromQR(_ linkOrFragment: String, theme: ClubTheme) throws -> ArchivedRoundEntry {
        let round = try GolfQrCodec.decode(linkOrFragment: linkOrFragment)
        let entry = try store.archiveRound(round, themeID: theme.rawValue)
        reloadAll()
        return entry
    }

    func importJsonFile(from url: URL, theme: ClubTheme) throws -> String {
        let accessed = url.startAccessingSecurityScopedResource()
        defer { if accessed { url.stopAccessingSecurityScopedResource() } }
        let data = try Data(contentsOf: url)

        if let course = try? GolfJsonCodec.decodeCourse(data) {
            _ = try store.saveCourse(course)
            reloadAll()
            return "Imported course \"\(course.name)\""
        }
        let round = try GolfJsonCodec.decodeRound(data)
        let entry = try store.archiveRound(round, themeID: theme.rawValue)
        reloadAll()
        return "Imported round at \"\(entry.round.courseName)\""
    }

    func hapticLight() {
        #if canImport(UIKit)
        UIImpactFeedbackGenerator(style: .light).impactOccurred()
        #endif
    }

    func hapticSuccess() {
        #if canImport(UIKit)
        UINotificationFeedbackGenerator().notificationOccurred(.success)
        #endif
    }
}
