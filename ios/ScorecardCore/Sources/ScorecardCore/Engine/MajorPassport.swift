import Foundation

/// Derived from one player's archive so edits, imports and removals always agree with History.
public struct MajorPassport: Sendable {
    public struct Score: Identifiable, Sendable {
        public var id: String { "\(entry.filename):\(slot)" }
        public let major: GolfMajor
        public let entry: ArchivedRoundEntry
        public let slot: Int
    }

    public let scores: [Score]
    public let stamps: Set<GolfMajor>
    public var hasGrandSlam: Bool { stamps.count == GolfMajor.allCases.count }

    public init(player: PlayerHistoryGroup?, through today: UInt16) {
        scores = (player?.rounds ?? []).compactMap { entry, slot -> Score? in
            guard let major = Self.stamp(for: entry.round, slot: slot, through: today) else { return nil }
            return Score(major: major, entry: entry, slot: slot)
        }.sorted { $0.entry.round.dateYmd > $1.entry.round.dateYmd }
        stamps = Set(scores.map(\.major))
    }

    public static func stamp(for round: GolfRound, slot: Int, through today: UInt16) -> GolfMajor? {
        guard round.dateYmd <= today, round.holeCount == 9 || round.holeCount == 18,
              round.enabledPlayerSlots.contains(slot),
              GolfStats.thru(round, round.players[slot].score) == round.holeCount else { return nil }
        return GolfMajor.week(containing: round.dateYmd)
    }
}
