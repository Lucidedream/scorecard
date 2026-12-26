import Foundation
import XCTest
@testable import ScorecardCore

final class ScorecardCoreTests: XCTestCase {
    func testMovingHolesPromptsOnlyForUnansweredPlayedFairways() {
        var round = GolfRules.makeRound(course: GolfBuiltInCourses.all[0], frontNineIndex: 0,
                                        backNineIndex: 1, playerConfigs: [("A", "Blue"), ("B", "White")])
        func move(_ target: Int, prompted: Set<Int> = []) -> GolfRules.HoleMove {
            GolfRules.holeMove(in: round, to: target, prompted: prompted)
        }
        XCTAssertEqual(move(1), .move)
        GolfRules.seedHoleAtPar(&round.players[0].score, hole: 0, par: 4)
        XCTAssertEqual(move(-1), .stay)
        XCTAssertEqual(move(0), .stay)
        XCTAssertEqual(move(18), .stay)
        XCTAssertEqual(move(9), .askFairway)
        XCTAssertEqual(move(1, prompted: [0]), .move)
        round.currentPlayer = 1
        XCTAssertEqual(move(1), .move)
        round.currentPlayer = 0
        round.players[0].score.fairways[0] = .missed
        XCTAssertEqual(move(1), .move)
        round.currentHole = 1
        GolfRules.seedHoleAtPar(&round.players[0].score, hole: 1, par: 5)
        XCTAssertEqual(move(0), .askFairway)
        round.currentHole = 2
        GolfRules.seedHoleAtPar(&round.players[0].score, hole: 2, par: 3)
        XCTAssertEqual(move(0), .move)
    }

    func testDateCodecRoundTrip() {
        let encoded = GolfDateCodec.encode(year: 2026, month: 12, day: 26)
        XCTAssertNotNil(encoded)
        XCTAssertEqual(GolfDateCodec.format(encoded!), "2026-12-26")
        XCTAssertEqual(GolfDateCodec.parse("2026-12-26"), encoded)
        XCTAssertNil(GolfDateCodec.parse("2025-02-29"))
        XCTAssertNotNil(GolfDateCodec.parse("2024-02-29"))
    }

    func testRulesAndPenalties() {
        var score = GolfPlayerScore(holeCount: 18)
        let r1 = GolfRules.incrementCounter(&score, hole: 0, field: .putts)
        XCTAssertTrue(r1.changed && r1.carriedIn100)
        XCTAssertEqual(score.putts[0], 1)
        XCTAssertEqual(score.in100[0], 1)

        let r2 = GolfRules.decrementCounter(&score, hole: 0, field: .in100)
        XCTAssertTrue(r2.changed && r2.loweredPutts)
        XCTAssertEqual(score.putts[0], 0)
        XCTAssertEqual(score.in100[0], 0)

        XCTAssertTrue(GolfRules.seedHoleAtPar(&score, hole: 0, par: 4))
        XCTAssertEqual(score.out100[0], 2)
        XCTAssertEqual(score.in100[0], 2)
        XCTAssertEqual(score.putts[0], 2)
        XCTAssertFalse(GolfRules.seedHoleAtPar(&score, hole: 0, par: 4))

        XCTAssertEqual(GolfRules.appendPenalty(&score, hole: 0, field: .putts, kind: .hazard), .invalidEvent)
        XCTAssertEqual(GolfRules.appendPenalty(&score, hole: 0, field: .out100, kind: .hazard), .changed)
        XCTAssertEqual(GolfRules.appendPenalty(&score, hole: 0, field: .out100, kind: .ob), .changed)
        XCTAssertEqual(score.out100[0], 4)
        XCTAssertEqual(score.penaltyStrokes(hole: 0), 3)

        XCTAssertTrue(GolfRules.subtractOrUndoPenalty(&score, hole: 0, field: .out100))
        XCTAssertEqual(score.out100[0], 3)
        XCTAssertEqual(score.penaltyStrokes(hole: 0), 1)
    }

    func testStatsAndCareerTally() {
        let course = GolfBuiltInCourses.all[0]
        var round = GolfRules.makeRound(
            course: course,
            frontNineIndex: 0,
            backNineIndex: 1,
            playerConfigs: [("Noah", "Blue")],
            dateYmd: GolfDateCodec.parse("2026-12-26")!
        )
        for h in 0..<18 {
            _ = GolfRules.seedHoleAtPar(&round.players[0].score, hole: h, par: round.par[h])
            if GolfStats.fairwayEligible(round, hole: h) {
                round.players[0].score.fairways[h] = h % 2 == 0 ? .hit : .missed
            }
        }
        round.players[0].score.out100[0] = 2
        round.players[0].score.in100[0] = 2
        round.players[0].score.putts[0] = 1
        round.players[0].score.bunkers[0] = true

        round.players[0].score.out100[1] = 3
        round.players[0].score.in100[1] = 1
        round.players[0].score.putts[1] = 1

        let s = round.players[0].score
        XCTAssertEqual(GolfStats.thru(round, s), 18)
        XCTAssertEqual(GolfStats.score(round, s), 71)
        XCTAssertEqual(GolfStats.toPar(round, s), -1)
        XCTAssertFalse(GolfStats.greenInRegulation(round, s, hole: 0))
        XCTAssertTrue(GolfStats.greenInRegulation(round, s, hole: 1))
        XCTAssertEqual(GolfStats.scrambles(round, s), 1)
        XCTAssertEqual(GolfStats.scrambleChances(round, s), 1)
        XCTAssertEqual(GolfStats.sandSaves(round, s), 1)
        XCTAssertEqual(GolfStats.sandSaveChances(round, s), 1)

        var tally = GolfCareerTally()
        GolfStats.foldCareerRound(round, slot: 0, into: &tally)
        XCTAssertEqual(tally.rounds, 1)
        XCTAssertEqual(tally.lowestRound, 71)
        XCTAssertEqual(tally.lowestCourse, "Sanyang Golf Club")
        XCTAssertEqual(tally.distribution[1], 1)
        XCTAssertEqual(tally.distribution[2], 17)
        XCTAssertEqual(tally.longestBogeyFreeRun, 18)
    }

    func testJsonAndQrRoundTrip() throws {
        let course = GolfBuiltInCourses.all[0]
        var round = GolfRules.makeRound(
            course: course,
            frontNineIndex: 0,
            backNineIndex: 1,
            playerConfigs: [("Noah", "Blue"), ("Alex", "White")],
            dateYmd: GolfDateCodec.parse("2026-12-26")!
        )
        for h in 0..<18 {
            _ = GolfRules.seedHoleAtPar(&round.players[0].score, hole: h, par: round.par[h])
            _ = GolfRules.seedHoleAtPar(&round.players[1].score, hole: h, par: round.par[h])
            if GolfStats.fairwayEligible(round, hole: h) {
                round.players[0].score.fairways[h] = .hit
                round.players[1].score.fairways[h] = .missed
            }
        }
        _ = GolfRules.appendPenalty(&round.players[0].score, hole: 3, field: .out100, kind: .hazard)
        _ = GolfRules.appendPenalty(&round.players[1].score, hole: 7, field: .in100, kind: .ob)
        round.players[0].score.bunkers[5] = true

        let jsonData = try GolfJsonCodec.encodeRoundV6(round, includeCursor: true)
        let decodedJson = try GolfJsonCodec.decodeRound(jsonData)
        XCTAssertEqual(decodedJson.courseName, round.courseName)
        XCTAssertEqual(decodedJson.dateYmd, round.dateYmd)
        XCTAssertEqual(decodedJson.holeCount, 18)
        XCTAssertTrue(decodedJson.hasSi)
        XCTAssertEqual(decodedJson.players[0], round.players[0])
        XCTAssertEqual(decodedJson.players[1], round.players[1])
        XCTAssertFalse(decodedJson.players[2].isEnabled)

        let qrLink = try GolfQrCodec.encodeFormat2(round)
        XCTAssertTrue(qrLink.hasPrefix(GolfQrCodec.baseURL))
        let decodedQr = try GolfQrCodec.decode(linkOrFragment: qrLink)
        XCTAssertEqual(decodedQr.courseName, round.courseName)
        XCTAssertEqual(decodedQr.dateYmd, round.dateYmd)
        XCTAssertEqual(decodedQr.players[0].yards, round.players[0].yards)
        XCTAssertEqual(decodedQr.players[1].yards, round.players[1].yards)
        XCTAssertTrue(decodedQr.players[0].score.bunkers[5])
        XCTAssertEqual(GolfStats.score(decodedQr, decodedQr.players[0].score), GolfStats.score(round, round.players[0].score))
        XCTAssertEqual(GolfStats.score(decodedQr, decodedQr.players[1].score), GolfStats.score(round, round.players[1].score))
    }

    func testCourseJsonParse() throws {
        let course = GolfBuiltInCourses.all[0]
        let data = try GolfJsonCodec.encodeCourseV2(course)
        let decoded = try GolfJsonCodec.decodeCourse(data)
        XCTAssertEqual(decoded.name, "Sanyang Golf Club")
        XCTAssertEqual(decoded.nines.count, 2)
        XCTAssertEqual(decoded.tees.count, 2)
        XCTAssertEqual(decoded.tees[0].totalYards(for: [0, 1]), 6466)

        let badJson = Data(#"{"v":2,"name":"Bad","nines":[{"name":"Out","par":[2,4,4,4,4,4,4,4,4]}]}"#.utf8)
        XCTAssertThrowsError(try GolfJsonCodec.decodeCourse(badJson))
    }

    func testExportFormatting() {
        let course = GolfBuiltInCourses.all[0]
        var round = GolfRules.makeRound(
            course: course,
            frontNineIndex: 0,
            backNineIndex: nil,
            playerConfigs: [("=Evil", "Blue")],
            dateYmd: GolfDateCodec.parse("2026-12-26")!
        )
        _ = GolfRules.seedHoleAtPar(&round.players[0].score, hole: 0, par: round.par[0])
        let csv = GolfExportFormatter.csv(round)
        XCTAssertTrue(csv.contains("\"'=Evil\""))
        let report = GolfExportFormatter.textReport(round)
        XCTAssertTrue(report.contains("Sanyang Golf Club"))
        XCTAssertTrue(report.contains("Hole-by-Hole"))
    }

    func testPersistenceAndRecent() throws {
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent("scorecard-test-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: tmp) }
        let store = GolfLocalStore(rootURL: tmp)

        let sanyang = GolfBuiltInCourses.all[0]
        let pebble = GolfBuiltInCourses.all[2]

        var r1 = GolfRules.makeRound(course: pebble, frontNineIndex: 0, backNineIndex: 1, playerConfigs: [("Noah", "Blue")])
        _ = GolfRules.seedHoleAtPar(&r1.players[0].score, hole: 0, par: r1.par[0])
        _ = try store.archiveRound(r1)

        var r2 = GolfRules.makeRound(
            course: sanyang,
            frontNineIndex: 0,
            backNineIndex: 1,
            playerConfigs: [("Noah", "Blue"), ("Alex", "White")]
        )
        _ = GolfRules.seedHoleAtPar(&r2.players[0].score, hole: 0, par: r2.par[0])
        let e2 = try store.archiveRound(r2)

        let recent = store.recentCourses()
        XCTAssertEqual(recent.map(\.name), ["Sanyang Golf Club", "Pebble Beach"])

        try store.removePlayer(slot: 1, from: e2.filename)
        let afterRemove = store.listArchivedRounds().first { $0.filename == e2.filename }
        XCTAssertEqual(afterRemove?.round.enabledPlayerSlots, [0])

        try store.removePlayer(slot: 0, from: e2.filename)
        XCTAssertEqual(store.listArchivedRounds().count, 1)
    }
}
