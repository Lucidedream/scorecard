import Foundation
import ScorecardCore

@main
struct ScorecardCoreCheck {
    static func assertEqual<T: Equatable>(_ a: T, _ b: T, _ msg: String) {
        if a != b {
            fputs("FAIL: \(msg) — expected \(b), got \(a)\n", stderr)
            exit(1)
        }
    }

    static func assertTrue(_ cond: Bool, _ msg: String) {
        if !cond {
            fputs("FAIL: \(msg)\n", stderr)
            exit(1)
        }
    }

    static func main() throws {
        // 1. Date codec
        let encoded = GolfDateCodec.encode(year: 2026, month: 12, day: 26)
        assertTrue(encoded != nil, "date encode")
        assertEqual(GolfDateCodec.format(encoded!), "2026-12-26", "date format")
        assertEqual(GolfDateCodec.parse("2026-12-26"), encoded, "date parse")
        assertTrue(GolfDateCodec.parse("2025-02-29") == nil, "non-leap feb 29")
        assertTrue(GolfDateCodec.parse("2024-02-29") != nil, "leap feb 29")

        // 2. Rules & penalties
        var score = GolfPlayerScore(holeCount: 18)
        let r1 = GolfRules.incrementCounter(&score, hole: 0, field: .putts)
        assertTrue(r1.changed && r1.carriedIn100, "putts carries in100")
        assertEqual(score.putts[0], 1, "putts 1")
        assertEqual(score.in100[0], 1, "in100 1")
        let r2 = GolfRules.decrementCounter(&score, hole: 0, field: .in100)
        assertTrue(r2.changed && r2.loweredPutts, "in100 lowers putts")
        assertEqual(score.putts[0], 0, "putts 0")
        assertTrue(GolfRules.seedHoleAtPar(&score, hole: 0, par: 4), "seed par 4")
        assertEqual(score.out100[0], 2, "seed out100")
        assertEqual(GolfRules.appendPenalty(&score, hole: 0, field: .putts, kind: .hazard), .invalidEvent, "putts rejects penalty")
        assertEqual(GolfRules.appendPenalty(&score, hole: 0, field: .out100, kind: .hazard), .changed, "hazard append")
        assertEqual(GolfRules.appendPenalty(&score, hole: 0, field: .out100, kind: .ob), .changed, "ob append")
        assertEqual(score.penaltyStrokes(hole: 0), 3, "penalty strokes 3")
        assertTrue(GolfRules.subtractOrUndoPenalty(&score, hole: 0, field: .out100), "undo ob")
        assertEqual(score.penaltyStrokes(hole: 0), 1, "penalty strokes 1")

        // 3. Stats & career tally
        let sanyang = GolfBuiltInCourses.all[0]
        var round = GolfRules.makeRound(
            course: sanyang,
            frontNineIndex: 0,
            backNineIndex: 1,
            playerConfigs: [("Noah", "Blue"), ("Alex", "White")],
            dateYmd: GolfDateCodec.parse("2026-12-26")!
        )
        for h in 0..<18 {
            _ = GolfRules.seedHoleAtPar(&round.players[0].score, hole: h, par: round.par[h])
            _ = GolfRules.seedHoleAtPar(&round.players[1].score, hole: h, par: round.par[h])
            if GolfStats.fairwayEligible(round, hole: h) {
                round.players[0].score.fairways[h] = h % 2 == 0 ? .hit : .missed
                round.players[1].score.fairways[h] = .missed
            }
        }
        round.players[0].score.out100[0] = 2
        round.players[0].score.in100[0] = 2
        round.players[0].score.putts[0] = 1
        round.players[0].score.bunkers[0] = true
        round.players[0].score.out100[1] = 3
        round.players[0].score.in100[1] = 1
        round.players[0].score.putts[1] = 1
        _ = GolfRules.appendPenalty(&round.players[0].score, hole: 3, field: .out100, kind: .hazard)
        _ = GolfRules.appendPenalty(&round.players[1].score, hole: 7, field: .in100, kind: .ob)

        let p0 = round.players[0].score
        assertEqual(GolfStats.thru(round, p0), 18, "thru 18")
        assertEqual(GolfStats.score(round, p0), 73, "gross 73 (72 - 1 birdie + 1 out100 + 1 hazard)")
        assertEqual(GolfStats.scrambles(round, p0), 1, "scrambles 1")
        assertEqual(GolfStats.sandSaves(round, p0), 1, "sand saves 1")

        var tally = GolfCareerTally()
        GolfStats.foldCareerRound(round, slot: 0, into: &tally)
        assertEqual(tally.rounds, 1, "career rounds 1")
        assertEqual(tally.lowestRound, 73, "career lowest 73")

        // 4. JSON v6 + QR Format 2 round-trip
        let json = try GolfJsonCodec.encodeRoundV6(round, includeCursor: true)
        let decodedJson = try GolfJsonCodec.decodeRound(json)
        assertEqual(decodedJson.players[0], round.players[0], "json player 0")
        assertEqual(decodedJson.players[1], round.players[1], "json player 1")

        let qrLink = try GolfQrCodec.encodeFormat2(round)
        assertTrue(qrLink.hasPrefix(GolfQrCodec.baseURL), "qr prefix")
        let decodedQr = try GolfQrCodec.decode(linkOrFragment: qrLink)
        assertEqual(decodedQr.courseName, round.courseName, "qr course")
        assertEqual(decodedQr.players[0].yards, round.players[0].yards, "qr p0 yards")
        assertEqual(decodedQr.players[1].yards, round.players[1].yards, "qr p1 yards")
        assertEqual(GolfStats.score(decodedQr, decodedQr.players[0].score), 73, "qr p0 gross")
        assertEqual(GolfStats.score(decodedQr, decodedQr.players[1].score), GolfStats.score(round, round.players[1].score), "qr p1 gross")

        // 5. Real firmware course JSON example
        let examplePath = "../../docs/golf/examples/sanyang-golf-club.json"
        if FileManager.default.fileExists(atPath: examplePath) {
            let exData = try Data(contentsOf: URL(fileURLWithPath: examplePath))
            let exCourse = try GolfJsonCodec.decodeCourse(exData)
            assertEqual(exCourse.name, "Sanyang Golf Club", "example course name")
            assertEqual(exCourse.nines.count, 2, "example course nines")
        }

        // 6. Export CSV + Text
        let csv = GolfExportFormatter.csv(round)
        assertTrue(csv.contains("\"Sanyang Golf Club\""), "csv course")
        let report = GolfExportFormatter.textReport(round)
        assertTrue(report.contains("Hole-by-Hole"), "text report")

        // 7. Persistence + Recent 5 + Remove Player
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent("scorecard-check-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: tmp) }
        let store = GolfLocalStore(rootURL: tmp)
        let pebble = GolfBuiltInCourses.all[2]
        let rPebble = GolfRules.makeRound(course: pebble, frontNineIndex: 0, backNineIndex: 1, playerConfigs: [("Noah", "Blue")])
        _ = try store.archiveRound(rPebble)
        let eSanyang = try store.archiveRound(round)
        assertEqual(store.recentCourses().map(\.name), ["Sanyang Golf Club", "Pebble Beach"], "recent order")
        try store.removePlayer(slot: 1, from: eSanyang.filename)
        assertEqual(store.listArchivedRounds().first(where: { $0.filename == eSanyang.filename })?.round.enabledPlayerSlots, [0], "remove player 1")
        try store.removePlayer(slot: 0, from: eSanyang.filename)
        assertEqual(store.listArchivedRounds().count, 1, "delete round when last player removed")

        print("ALL SCORECARD CORE CHECKS PASSED! QR_LINK=\(qrLink)")
    }
}
