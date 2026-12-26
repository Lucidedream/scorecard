import Foundation
import XCTest
@testable import ScorecardCore

final class ScorecardCoreTests: XCTestCase {
    func testClosestMajorChangesAtRoundMidpointsAcrossSeasons() throws {
        let utc = try XCTUnwrap(TimeZone(secondsFromGMT: 0))
        let dates = ISO8601DateFormatter()
        dates.formatOptions = [.withFullDate]
        let cases: [(String, GolfMajor)] = [
            ("2026-11-27", .theOpen), ("2026-11-28", .masters),
            ("2026-12-26", .masters), ("2027-01-01", .masters),
            ("2027-04-30", .masters), ("2027-05-01", .pgaChampionship),
            ("2027-06-04", .pgaChampionship), ("2027-06-05", .usOpen),
            ("2027-07-02", .usOpen), ("2027-07-03", .theOpen),
            ("2028-07-10", .usOpen), ("2028-07-11", .theOpen),
            ("2028-12-04", .theOpen), ("2028-12-05", .masters)
        ]
        for (day, expected) in cases {
            let date = try XCTUnwrap(dates.date(from: day))
            XCTAssertEqual(GolfMajor.closest(to: date, timeZone: utc), expected, day)
        }
    }

    func testClosestMajorUsesLocalMidnightAndPrefersUpcomingOnTie() throws {
        // April 28 is 16 days after the 2026 Masters and 16 days before the PGA.
        let instant = try XCTUnwrap(ISO8601DateFormatter().date(from: "2026-04-27T16:00:00Z"))
        let local = try XCTUnwrap(TimeZone(identifier: "Asia/Shanghai"))
        let us = try XCTUnwrap(TimeZone(identifier: "America/New_York"))
        XCTAssertEqual(GolfMajor.closest(to: instant.addingTimeInterval(-1), timeZone: local), .masters)
        XCTAssertEqual(GolfMajor.closest(to: instant, timeZone: local), .pgaChampionship)
        XCTAssertEqual(GolfMajor.closest(to: instant, timeZone: us), .masters)
    }

    func testMajorCountdownUsesLocalDaysAndRollsOverAfterSunday() throws {
        let zone = try XCTUnwrap(TimeZone(identifier: "America/New_York"))
        let dates = ISO8601DateFormatter()
        func masters(_ instant: String) throws -> GolfMajor.Tournament {
            let date = try XCTUnwrap(dates.date(from: instant))
            return try XCTUnwrap(GolfMajor.masters.currentOrNext(on: date, timeZone: zone))
        }

        let winter = try masters("2026-12-26T21:00:00Z")
        XCTAssertEqual(winter.status, .countdown(days: 103))
        XCTAssertEqual(winter.openingDay, dates.date(from: "2027-04-08T04:00:00Z"))
        XCTAssertEqual(winter.finalDay, dates.date(from: "2027-04-11T04:00:00Z"))
        XCTAssertEqual(try masters("2027-04-08T03:59:59Z").status, .countdown(days: 1))
        XCTAssertEqual(try masters("2027-04-08T04:00:00Z").status, .round(1))
        XCTAssertEqual(try masters("2027-04-10T12:00:00Z").status, .round(3))
        XCTAssertEqual(try masters("2027-04-12T03:59:59Z").status, .round(4))
        XCTAssertEqual(try masters("2027-04-12T04:00:00Z").openingDay, dates.date(from: "2028-04-06T04:00:00Z"))
    }

    func testMajorVenueFollowsTheCountdownSeason() throws {
        let utc = try XCTUnwrap(TimeZone(secondsFromGMT: 0))
        let dates = ISO8601DateFormatter()
        let winter = try XCTUnwrap(dates.date(from: "2026-12-26T12:00:00Z"))
        let hosts: [(GolfMajor, String, String)] = [
            (.masters, "Augusta National Golf Club", "Augusta, Georgia"),
            (.pgaChampionship, "Fields Ranch East at PGA Frisco", "Frisco, Texas"),
            (.usOpen, "Pebble Beach Golf Links", "Pebble Beach, California"),
            (.theOpen, "Old Course", "St Andrews, Scotland")
        ]
        for (major, course, location) in hosts {
            let venue = try XCTUnwrap(major.currentOrNext(on: winter, timeZone: utc)?.venue)
            XCTAssertEqual(venue.course, course)
            XCTAssertEqual(venue.location, location)
        }

        let monday = try XCTUnwrap(dates.date(from: "2027-06-21T00:00:00Z"))
        let sunday = monday.addingTimeInterval(-1)
        XCTAssertEqual(GolfMajor.usOpen.currentOrNext(on: sunday, timeZone: utc)?.venue?.location, "Pebble Beach, California")
        XCTAssertEqual(GolfMajor.usOpen.currentOrNext(on: monday, timeZone: utc)?.venue?.location, "Mamaroneck, New York")
    }

    func testOpenCountdownUsesRescheduledAugustDates() throws {
        let utc = try XCTUnwrap(TimeZone(secondsFromGMT: 0))
        let dates = ISO8601DateFormatter()
        let july = try XCTUnwrap(dates.date(from: "2028-07-15T00:00:00Z"))
        let event = try XCTUnwrap(GolfMajor.theOpen.currentOrNext(on: july, timeZone: utc))
        XCTAssertEqual(event.venue?.course, "Royal Lytham & St Annes")
        XCTAssertEqual(event.status, .countdown(days: 19))
        XCTAssertEqual(event.openingDay, dates.date(from: "2028-08-03T00:00:00Z"))
        XCTAssertEqual(event.finalDay, dates.date(from: "2028-08-06T00:00:00Z"))
    }

    func testTournamentWeekAndResultWindowInLocalTime() throws {
        let zone = try XCTUnwrap(TimeZone(identifier: "Asia/Shanghai"))
        let dates = ISO8601DateFormatter()
        let start = try XCTUnwrap(dates.date(from: "2027-03-31T16:00:00Z"))
        let masters = GolfMajor.masters
        XCTAssertEqual(masters.currentOrNext(on: start.addingTimeInterval(-1), timeZone: zone)?.status.isTournamentWeek, false)
        XCTAssertEqual(masters.currentOrNext(on: start, timeZone: zone)?.status.isTournamentWeek, true)
        let localMonday = try XCTUnwrap(dates.date(from: "2027-04-11T16:00:00Z"))
        XCTAssertNil(masters.recentFinal(on: localMonday, timeZone: zone))
        let wednesday = try XCTUnwrap(dates.date(from: "2027-04-14T15:59:59Z"))
        XCTAssertEqual(masters.recentFinal(on: wednesday, timeZone: zone)?.finalDate, "2027-04-11")
        XCTAssertNil(masters.recentFinal(on: wednesday.addingTimeInterval(1), timeZone: zone))
    }

    func testOnlyConfirmedMatchingFinalUsesPlayoffOrder() throws {
        let date = try XCTUnwrap(ISO8601DateFormatter().date(from: "2025-04-14T16:00:00Z"))
        let final = try XCTUnwrap(GolfMajor.masters.recentFinal(on: date, timeZone: TimeZone(secondsFromGMT: 0)!))
        let json = """
        {"events":[{"name":"Masters Tournament","endDate":"2025-04-13T04:00Z",
          "status":{"type":{"completed":true,"name":"STATUS_FINAL"}},
          "competitions":[{"competitors":[
            {"order":2,"score":"-11","athlete":{"displayName":"Runner-up"}},
            {"order":1,"score":"-11","athlete":{"displayName":"Winner"}}]}]}]}
        """
        let winner = try XCTUnwrap(final.champion(from: Data(json.utf8)))
        XCTAssertEqual(winner.name, "Winner")
        XCTAssertEqual(winner.score, "-11")
        for (original, change) in [("true", "false"), ("STATUS_FINAL", "STATUS_IN_PROGRESS"),
                                   ("2025-04-13", "2024-04-13"), ("Masters Tournament", "Another event"),
                                   ("\"order\":2", "\"order\":1")] {
            let modified = json.replacingOccurrences(of: original, with: change)
            XCTAssertNil(try final.champion(from: Data(modified.utf8)))
        }
    }

    func testMajorStampsUseThePlayedMondayThroughSunday() throws {
        let cases: [(String, GolfMajor?)] = [
            ("2027-04-04", nil), ("2027-04-05", .masters), ("2027-04-11", .masters), ("2027-04-12", nil),
            ("2016-07-31", .pgaChampionship), ("2018-08-06", .pgaChampionship), ("2019-05-19", .pgaChampionship),
            ("2020-04-12", nil), ("2020-07-19", nil), ("2020-08-09", .pgaChampionship),
            ("2020-09-14", .usOpen), ("2020-11-15", .masters),
            ("2028-07-30", nil), ("2028-07-31", .theOpen), ("2028-08-06", .theOpen), ("2028-08-07", nil)
        ]
        for (date, expected) in cases {
            XCTAssertEqual(GolfMajor.week(containing: try XCTUnwrap(GolfDateCodec.parse(date))), expected, date)
        }
        XCTAssertNil(GolfMajor.week(containing: 0))
    }

    func testCareerStampsArePerPlayerAndRequireAllHoles() throws {
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: tmp) }
        let store = GolfLocalStore(rootURL: tmp)
        let today = try XCTUnwrap(GolfDateCodec.parse("2026-12-26"))
        func passport(_ name: String) -> MajorPassport {
            MajorPassport(player: store.playerHistoryGroups().first { $0.name == name }, through: today)
        }
        for date in ["2026-07-16", "2023-04-09", "2024-05-13", "2025-06-15", "2025-06-14", "2027-04-08"] {
            var round = GolfRules.makeRound(course: GolfBuiltInCourses.all[0], frontNineIndex: 0,
                                            backNineIndex: date == "2026-07-16" ? 1 : nil,
                                            playerConfigs: [("A", "Blue"), ("B", "Blue")],
                                            dateYmd: try XCTUnwrap(GolfDateCodec.parse(date)))
            for hole in 0..<round.holeCount {
                _ = GolfRules.seedHoleAtPar(&round.players[0].score, hole: hole, par: round.par[hole])
                if hole != 3 {
                    _ = GolfRules.seedHoleAtPar(&round.players[1].score, hole: hole, par: round.par[hole])
                }
            }
            try store.archiveRound(round)
        }
        let career = passport("A")
        XCTAssertTrue(career.hasGrandSlam)
        XCTAssertEqual(career.scores.map(\.major), [.theOpen, .usOpen, .usOpen, .pgaChampionship, .masters])
        XCTAssertTrue(passport("B").stamps.isEmpty)
        let latest = try XCTUnwrap(career.scores.first)
        try store.removePlayer(slot: latest.slot, from: latest.entry.filename)
        XCTAssertFalse(passport("A").hasGrandSlam)
    }

    func testClubhouseIncludesHistoricalHostsAndNewCachedWinners() throws {
        let id = UUID().uuidString
        let defaults = try XCTUnwrap(UserDefaults(suiteName: id))
        defer { defaults.removePersistentDomain(forName: id) }
        let previous = try XCTUnwrap(GolfMajor.theOpen.scheduledFinal(year: 2022))
        XCTAssertEqual(previous.venue?.location, "St Andrews, Scotland")
        XCTAssertEqual(previous.recordedChampion(defaults: defaults)?.name, "Cameron Smith")
        let next = try XCTUnwrap(GolfMajor.theOpen.scheduledFinal(year: 2028))
        XCTAssertNil(next.recordedChampion(defaults: defaults))
        let winner = MajorFinal.Champion(name: "Winner", score: "-8")
        defaults.set(try JSONEncoder().encode(winner), forKey: next.cacheKey)
        XCTAssertEqual(next.recordedChampion(defaults: defaults), winner)
    }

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

    func testScoreMarkShapeAndCount() {
        let cases: [(difference: Int, shape: GolfScoreMark.Shape, count: Int, name: String)] = [
            (-4, .circle, 4, "condor"),
            (-3, .circle, 3, "albatross"),
            (-2, .circle, 2, "eagle"),
            (-1, .circle, 1, "birdie"),
            (0, .plain, 0, "par"),
            (1, .square, 1, "bogey"),
            (2, .square, 2, "double bogey"),
            (3, .square, 3, "triple bogey"),
            (4, .square, 4, "quadruple bogey"),
            (7, .square, 4, "7 over par"),
        ]
        for item in cases {
            let gross = 5 + item.difference
            let mark = GolfScoreMark(gross: gross, par: 5)
            XCTAssertEqual(mark.shape, item.shape, "difference \(item.difference)")
            XCTAssertEqual(mark.count, item.count, "difference \(item.difference)")
            XCTAssertEqual(GolfScoreMark.spokenScore(gross: gross, par: 5), "\(gross), \(item.name)")
        }
        for par in [nil, 0] {
            XCTAssertEqual(GolfScoreMark(gross: 6, par: par).count, 0)
            XCTAssertEqual(GolfScoreMark(gross: 6, par: par).shape, .plain)
            XCTAssertEqual(GolfScoreMark.spokenScore(gross: 6, par: par), "6")
        }
    }

    func testSetCounterMatchesSteppingAndKeepsPuttsLinked() {
        var seeded = GolfPlayerScore(holeCount: 18)
        GolfRules.seedHoleAtPar(&seeded, hole: 0, par: 4)

        for field in GolfField.allCases {
            for value in [0, 1, 2, 5, 9, 99] {
                var direct = seeded
                GolfRules.setCounter(&direct, hole: 0, field: field, to: value)
                var stepped = seeded
                for _ in 0..<100 where GolfRules.counterValue(stepped, hole: 0, field: field) != value {
                    if GolfRules.counterValue(stepped, hole: 0, field: field) < value {
                        GolfRules.incrementCounter(&stepped, hole: 0, field: field)
                    } else {
                        GolfRules.decrementCounter(&stepped, hole: 0, field: field)
                    }
                }
                XCTAssertEqual(direct, stepped, "\(field) \(value)")
            }
        }

        var score = seeded
        XCTAssertTrue(GolfRules.setCounter(&score, hole: 0, field: .putts, to: 4))
        XCTAssertEqual(score.in100[0], 4)
        XCTAssertTrue(GolfRules.setCounter(&score, hole: 0, field: .in100, to: 1))
        XCTAssertEqual(score.putts[0], 1)
        XCTAssertFalse(GolfRules.setCounter(&score, hole: 0, field: .in100, to: 1))
        XCTAssertFalse(GolfRules.setCounter(&score, hole: 18, field: .in100, to: 3))
        GolfRules.setCounter(&score, hole: 0, field: .out100, to: 200)
        XCTAssertEqual(score.out100[0], GolfLimits.maxCounter)
    }

    func testSetCounterKeepsPenaltyShots() {
        var score = GolfPlayerScore(holeCount: 18)
        GolfRules.seedHoleAtPar(&score, hole: 0, par: 4)
        GolfRules.appendPenalty(&score, hole: 0, field: .out100, kind: .ob)
        GolfRules.appendPenalty(&score, hole: 0, field: .out100, kind: .hazard)
        XCTAssertEqual(GolfRules.minimumCounter(score, hole: 0, field: .out100), 2)
        GolfRules.setCounter(&score, hole: 0, field: .out100, to: 0)
        XCTAssertEqual(score.out100[0], 2)
        XCTAssertEqual(score.penalties[0].count, 2)

        // An imported putt penalty also holds an In 100 shot.
        score.penalties[0].append(GolfPenaltyEvent(field: .putts, kind: .hazard))
        GolfRules.setCounter(&score, hole: 0, field: .in100, to: 0)
        XCTAssertEqual(score.in100[0], 1)
        XCTAssertEqual(score.putts[0], 1)
        GolfRules.setCounter(&score, hole: 0, field: .putts, to: 0)
        XCTAssertEqual(score.putts[0], 1)
    }

    func testToParWordsAndSharedYards() {
        XCTAssertEqual(GolfStats.toParWords(0), "Even")
        XCTAssertEqual(GolfStats.toParWords(2), "2 over")
        XCTAssertEqual(GolfStats.toParWords(-3), "3 under")

        let course = GolfBuiltInCourses.all[0]
        let same = GolfRules.makeRound(course: course, frontNineIndex: 0, backNineIndex: nil,
                                       playerConfigs: [("A", "Blue"), ("B", "Blue")])
        XCTAssertEqual(GolfStats.sharedYards(same), course.tees[0].yards[0])
        let mixed = GolfRules.makeRound(course: course, frontNineIndex: 0, backNineIndex: nil,
                                        playerConfigs: [("A", "Blue"), ("B", "White")])
        XCTAssertNil(GolfStats.sharedYards(mixed))
        let unknown = GolfRules.makeRound(course: GolfBuiltInCourses.all[2], frontNineIndex: 0,
                                          backNineIndex: 1, playerConfigs: [("A", "Blue")])
        XCTAssertNil(GolfStats.sharedYards(unknown))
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

    func testCardEditionSurvivesReloadAndEditsWithoutChangingFirmwareJSON() throws {
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: tmp) }
        let store = GolfLocalStore(rootURL: tmp)
        let round = GolfRules.makeRound(course: GolfBuiltInCourses.all[0], frontNineIndex: 0, backNineIndex: 1,
                                        playerConfigs: [("A", "Blue"), ("B", "Blue")])
        let entry = try store.archiveRound(round, themeID: "augusta")
        let edition = try XCTUnwrap(entry.edition)
        XCTAssertEqual(edition.themeID, "augusta")
        let file = store.roundsDirectory.appendingPathComponent(entry.filename)
        let json = try JSONSerialization.jsonObject(with: Data(contentsOf: file)) as? NSDictionary
        let expected = try GolfJsonCodec.encodeRoundV6(round, includeCursor: false)
        XCTAssertEqual(json, try JSONSerialization.jsonObject(with: expected) as? NSDictionary)
        let reloaded = GolfLocalStore(rootURL: tmp)
        let edit = try reloaded.archiveRound(round, replacingFilename: entry.filename, themeID: "theOpen")
        XCTAssertEqual(edit.edition, edition)
        try reloaded.removePlayer(slot: 1, from: entry.filename)
        XCTAssertEqual(reloaded.listArchivedRounds().first?.edition, edition)
        try reloaded.removePlayer(slot: 0, from: entry.filename)
        let replacement = try reloaded.archiveRound(round, themeID: "usOpen")
        XCTAssertEqual(replacement.filename, entry.filename)
        XCTAssertGreaterThan(try XCTUnwrap(replacement.edition).number, edition.number)
        XCTAssertEqual(reloaded.listArchivedRounds().first?.edition?.themeID, "usOpen")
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
