import Foundation

public enum GolfExportFormatter {
    public static func textReport(_ round: GolfRound) -> String {
        let slots = round.enabledPlayerSlots
        var sections: [String] = []
        for slot in slots {
            sections.append(playerTextReport(round, slot: slot))
        }
        return sections.joined(separator: "\n========================================\n\n")
    }

    public static func playerTextReport(_ round: GolfRound, slot: Int) -> String {
        let p = round.players[slot]
        let s = p.score
        let hasPar = GolfStats.hasPar(round)
        let gross = GolfStats.score(round, s)
        let playedPar = GolfStats.parTotal(round, s)
        let toPar = GolfStats.toPar(round, s)
        let putts = GolfStats.puttsTotal(round, s)
        let in100 = GolfStats.in100Total(round, s)
        let out100 = GolfStats.longTotal(round, s)
        let short = GolfStats.shortTotal(round, s)
        let pen = GolfStats.penaltyTotal(round, s)
        let hazards = GolfStats.hazardsTotal(round, s)
        let obs = GolfStats.obsTotal(round, s)
        let thru = GolfStats.thru(round, s)
        let firHit = GolfStats.fairwaysHit(round, s)
        let firAns = GolfStats.fairwaysAnswered(round, s)
        let girHit = GolfStats.greensInRegulation(round, s)
        let girElig = GolfStats.greensEligible(round, s)

        var lines: [String] = []
        lines.append("Clubhouse Round Report")
        lines.append("Course: \(round.courseName)")
        lines.append("Date: \(round.dateString ?? "Undated")")
        lines.append("Player: \(p.name) (Tee: \(p.tee))")
        lines.append("Holes: \(thru)/\(round.holeCount)")
        lines.append("")
        lines.append("Summary")
        if hasPar {
            lines.append("Score: \(gross) (Par \(playedPar), \(GolfStats.formatToPar(toPar)))")
        } else {
            lines.append("Score: \(gross)")
        }
        lines.append("To Score Zone: \(out100)  |  In 100: \(in100) (Short: \(short), Putts: \(putts))")
        lines.append("1-Putts: \(GolfStats.onePutts(round, s))  |  3+ Putts: \(GolfStats.threePutts(round, s))")
        lines.append("Penalties: \(pen) (Hazards: \(hazards), OB: \(obs))")
        if firAns > 0 {
            lines.append("Fairways: \(firHit)/\(firAns) (\(GolfStats.nearestPercent(made: firHit, total: firAns))%)")
        }
        if girElig > 0 {
            lines.append("Greens in Regulation: \(girHit)/\(girElig) (\(GolfStats.nearestPercent(made: girHit, total: girElig))%)")
        }

        let worst = GolfStats.worstHoles(round, s, limit: 3)
        if !worst.isEmpty {
            let formatted = worst.map { "H\(round.courseHoleNumber(for: $0.hole)) (\(GolfStats.formatToPar($0.toPar)))" }
                .joined(separator: ", ")
            lines.append("Worst Holes: \(formatted)")
        }

        lines.append("")
        lines.append("Hole-by-Hole")
        lines.append("Hole  Par  Yds  Out  In100  Putts  Pen  Score  FW    GIR  Marks")
        for h in 0..<round.holeCount {
            let num = round.courseHoleNumber(for: h)
            let parStr = round.par[h] > 0 ? "\(round.par[h])" : "-"
            let ydStr = p.yards[h] > 0 ? "\(p.yards[h])" : "-"
            if !s.isEntered(hole: h) {
                lines.append(String(format: "%4d  %3@  %3@    -      -      -    -      -  -     -    -", num, parStr, ydStr))
                continue
            }
            let hScore = GolfStats.holeScore(round, s, hole: h)
            let hPen = s.penaltyStrokes(hole: h)
            let girStr = hasPar && round.par[h] >= 3 && round.par[h] <= 5
                ? (GolfStats.greenInRegulation(round, s, hole: h) ? "Y" : "N")
                : "-"
            var marks: [String] = []
            if s.bunkers[h] { marks.append("B") }
            let hCount = s.hazards(hole: h)
            let obCount = s.obs(hole: h)
            if hCount > 0 { marks.append("\(hCount)H") }
            if obCount > 0 { marks.append("\(obCount)OB") }
            let markStr = marks.isEmpty ? "-" : marks.joined(separator: " ")
            lines.append(
                String(
                    format: "%4d  %3@  %3@  %3d  %5d  %5d  %3d  %5d  %-4@  %-3@  %@",
                    num, parStr, ydStr, s.out100[h], s.in100[h], s.putts[h], hPen, hScore,
                    s.fairways[h].shortLabel, girStr, markStr
                )
            )
        }
        return lines.joined(separator: "\n") + "\n"
    }

    public static func csv(_ round: GolfRound) -> String {
        var rows: [String] = [
            "course,date,player,tee,hole,par,si,yards,out100,in100,putts,hazards,ob,penalty_strokes,score,fairway,gir,bunker",
        ]
        let dateStr = round.dateString ?? ""
        let hasPar = GolfStats.hasPar(round)
        for slot in round.enabledPlayerSlots {
            let p = round.players[slot]
            let s = p.score
            for h in 0..<round.holeCount {
                let entered = s.isEntered(hole: h)
                let gir = entered && hasPar && round.par[h] >= 3 && round.par[h] <= 5
                    ? (GolfStats.greenInRegulation(round, s, hole: h) ? "1" : "0")
                    : ""
                let fields: [String] = [
                    csvCell(round.courseName),
                    csvCell(dateStr),
                    csvCell(p.name),
                    csvCell(p.tee),
                    "\(round.courseHoleNumber(for: h))",
                    round.par[h] > 0 ? "\(round.par[h])" : "",
                    round.hasSi && round.si[h] > 0 ? "\(round.si[h])" : "",
                    p.yards[h] > 0 ? "\(p.yards[h])" : "",
                    entered ? "\(s.out100[h])" : "",
                    entered ? "\(s.in100[h])" : "",
                    entered ? "\(s.putts[h])" : "",
                    entered ? "\(s.hazards(hole: h))" : "",
                    entered ? "\(s.obs(hole: h))" : "",
                    entered ? "\(s.penaltyStrokes(hole: h))" : "",
                    entered ? "\(GolfStats.holeScore(round, s, hole: h))" : "",
                    s.fairways[h] == .none ? "" : (s.fairways[h] == .hit ? "hit" : "missed"),
                    gir,
                    s.bunkers[h] ? "1" : "0",
                ]
                rows.append(fields.joined(separator: ","))
            }
        }
        return rows.joined(separator: "\n") + "\n"
    }

    /// Mirrors `GolfRoundExport.cpp` CSV formula-injection guarding.
    public static func csvCell(_ value: String) -> String {
        var guarded = value
        if let first = guarded.first, ["=", "+", "-", "@", "\t", "\r", "\n"].contains(first) {
            guarded = "'" + guarded
        }
        let escaped = guarded.replacingOccurrences(of: "\"", with: "\"\"")
        return "\"\(escaped)\""
    }
}
