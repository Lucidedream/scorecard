import Charts
import ScorecardCore
import SwiftUI

// MARK: - Shared Formatting & Styling Helpers

private struct MetricCard: View {
    @Environment(\.clubPalette) private var palette
    let title: String
    let value: String
    var subtitle: String?
    var valueColor: Color?

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(title)
                .font(.caption.weight(.semibold))
                .foregroundStyle(palette.graphite)
                .lineLimit(1)
            Text(value)
                .font(.club(.title).monospacedDigit())
                .foregroundStyle(valueColor ?? palette.ink)
                .minimumScaleFactor(0.75)
                .lineLimit(1)
            if let subtitle {
                Text(subtitle)
                    .font(.caption2.weight(.medium))
                    .foregroundStyle(palette.graphite)
                    .lineLimit(1)
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(14)
        .golfSurface(palette)
    }
}

private struct AccuracyProgressCard: View {
    @Environment(\.clubPalette) private var palette
    let title: String
    let systemImage: String
    let made: Int
    let total: Int
    let tint: Color

    private var percent: Int? {
        total > 0 ? GolfStats.nearestPercent(made: made, total: total) : nil
    }

    private var fraction: Double {
        total > 0 ? Double(made) / Double(total) : 0
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 6) {
                Image(systemName: systemImage)
                    .font(.caption.weight(.bold))
                    .foregroundStyle(tint)
                Text(title)
                    .font(.caption.weight(.semibold))
                    .foregroundStyle(palette.graphite)
                    .lineLimit(1)
            }

            HStack(alignment: .firstTextBaseline) {
                Text(percent.map { "\($0)%" } ?? "—")
                    .font(.club(.title2).monospacedDigit())
                    .foregroundStyle(percent == nil ? palette.graphite : palette.ink)
                Spacer(minLength: 4)
                Text(total > 0 ? "\(made)/\(total)" : "No data")
                    .font(.caption.weight(.semibold).monospacedDigit())
                    .foregroundStyle(palette.graphite)
            }

            ProgressView(value: fraction, total: 1.0)
                .progressViewStyle(.linear)
                .tint(total > 0 ? tint : Color(.tertiaryLabel))
        }
        .padding(14)
        .golfSurface(palette)
    }
}

private struct StatDetailRow: View {
    @Environment(\.clubPalette) private var palette
    let label: String
    let value: String
    var valueColor: Color?

    var body: some View {
        HStack {
            Text(label)
                .font(.subheadline)
                .foregroundStyle(palette.ink)
            Spacer()
            Text(value)
                .font(.subheadline.weight(.bold).monospacedDigit())
                .foregroundStyle(valueColor ?? palette.ink)
        }
        .padding(.vertical, 10)
    }
}

private struct InsightCard<Content: View>: View {
    @Environment(\.clubPalette) private var palette
    let title: String
    var trailing: String?
    @ViewBuilder let content: Content

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(alignment: .firstTextBaseline) {
                Text(title)
                    .font(.club(.title3))
                    .foregroundStyle(palette.ink)
                Spacer()
                if let trailing {
                    Text(trailing)
                        .font(.caption.weight(.semibold))
                        .foregroundStyle(palette.graphite)
                }
            }
            Divider()
            content
        }
        .padding(16)
        .golfSurface(palette)
    }
}

// MARK: - Round Statistics

struct RoundStatisticsView: View {
    @Environment(\.clubPalette) private var palette
    let round: GolfRound
    let playerSlot: Int
    @Environment(\.dismiss) private var dismiss

    private struct StrokeSegment: Identifiable {
        let id: String
        let label: String
        let count: Int
        let color: Color
    }

    var body: some View {
        let player = round.players[playerSlot]
        let s = player.score
        let hasPar = GolfStats.hasPar(round)
        let gross = GolfStats.score(round, s)
        let toParValue = GolfStats.toPar(round, s)
        let thru = GolfStats.thru(round, s)

        let toScoreZone = GolfStats.longTotal(round, s)
        let in100 = GolfStats.in100Total(round, s)
        let shortGame = max(0, GolfStats.shortTotal(round, s))
        let putts = GolfStats.puttsTotal(round, s)
        let penalties = GolfStats.penaltyTotal(round, s)

        let segments: [StrokeSegment] = [
            StrokeSegment(id: "long", label: "To Score Zone", count: toScoreZone, color: palette.accent),
            StrokeSegment(id: "short", label: "Short Game", count: shortGame, color: palette.ochre),
            StrokeSegment(id: "putts", label: "Putts", count: putts, color: palette.puttSegment),
            StrokeSegment(id: "pen", label: "Penalties", count: penalties, color: palette.penaltySegment),
        ]
        let totalSegments = segments.reduce(0) { $0 + $1.count }

        let firHit = GolfStats.fairwaysHit(round, s)
        let firAns = GolfStats.fairwaysAnswered(round, s)
        let girHit = GolfStats.greensInRegulation(round, s)
        let girElig = GolfStats.greensEligible(round, s)
        let scr = GolfStats.scrambles(round, s)
        let scrCh = GolfStats.scrambleChances(round, s)
        let sand = GolfStats.sandSaves(round, s)
        let sandCh = GolfStats.sandSaveChances(round, s)
        let worst = GolfStats.worstHoles(round, s, limit: 3)

        ScrollView {
            VStack(spacing: 14) {
                // Hero KPI Row
                HStack(spacing: 10) {
                    MetricCard(
                        title: "Gross Score",
                        value: "\(gross)",
                        subtitle: hasPar ? "Par \(GolfStats.parTotal(round, s))" : player.tee
                    )
                    MetricCard(
                        title: "To Par",
                        value: hasPar ? GolfStats.formatToPar(toParValue) : "—",
                        subtitle: hasPar ? (toParValue == 0 ? "Even" : (toParValue < 0 ? "Under par" : "Over par")) : "Par-free",
                        valueColor: hasPar ? palette.scoreInk(toParValue, doubleAt: 10) : palette.graphite
                    )
                    MetricCard(
                        title: "Thru",
                        value: "\(thru)/\(round.holeCount)",
                        subtitle: thru == round.holeCount ? "Complete" : "In progress"
                    )
                }

                // Stroke Breakdown Bar
                InsightCard(title: "Stroke Breakdown", trailing: "In 100: \(in100)") {
                    GeometryReader { geo in
                        let nonZero = segments.filter { $0.count > 0 }
                        if totalSegments > 0, !nonZero.isEmpty {
                            let spacing: CGFloat = 2
                            let usableWidth = max(1, geo.size.width - spacing * CGFloat(max(0, nonZero.count - 1)))
                            HStack(spacing: spacing) {
                                ForEach(nonZero) { seg in
                                    let ratio = CGFloat(seg.count) / CGFloat(totalSegments)
                                    Rectangle()
                                        .fill(seg.color)
                                        .frame(width: max(6, usableWidth * ratio))
                                }
                            }
                            .clipShape(Capsule())
                        } else {
                            Capsule()
                                .fill(palette.wash)
                        }
                    }
                    .frame(height: 16)

                    LazyVGrid(
                        columns: [GridItem(.flexible(), spacing: 10), GridItem(.flexible(), spacing: 10)],
                        spacing: 10
                    ) {
                        ForEach(segments) { seg in
                            HStack(spacing: 8) {
                                Circle()
                                    .fill(seg.color)
                                    .frame(width: 9, height: 9)
                                Text(seg.label)
                                    .font(.caption.weight(.medium))
                                    .foregroundStyle(palette.graphite)
                                    .lineLimit(1)
                                Spacer(minLength: 4)
                                Text("\(seg.count)")
                                    .font(.caption.weight(.bold).monospacedDigit())
                                    .foregroundStyle(palette.ink)
                            }
                        }
                    }
                }

                // Accuracy & Short Game 2x2 Grid
                LazyVGrid(
                    columns: [GridItem(.flexible(), spacing: 10), GridItem(.flexible(), spacing: 10)],
                    spacing: 10
                ) {
                    AccuracyProgressCard(
                        title: "Fairways (FIR)",
                        systemImage: "arrow.up.forward.circle.fill",
                        made: firHit,
                        total: firAns,
                        tint: palette.accent
                    )
                    AccuracyProgressCard(
                        title: "Greens (GIR)",
                        systemImage: "flag.circle.fill",
                        made: girHit,
                        total: girElig,
                        tint: palette.sage
                    )
                    AccuracyProgressCard(
                        title: "Scrambling",
                        systemImage: "figure.golf",
                        made: scr,
                        total: scrCh,
                        tint: palette.ink
                    )
                    AccuracyProgressCard(
                        title: "Sand Saves",
                        systemImage: "beach.umbrella.fill",
                        made: sand,
                        total: sandCh,
                        tint: palette.saddle
                    )
                }

                // Putting & Penalties Card
                InsightCard(title: "Putting & Penalties") {
                    VStack(spacing: 0) {
                        StatDetailRow(label: "Total Putts", value: "\(putts)")
                        Divider()
                        StatDetailRow(label: "1-Putts", value: "\(GolfStats.onePutts(round, s))", valueColor: palette.accent)
                        Divider()
                        let threePutts = GolfStats.threePutts(round, s)
                        StatDetailRow(
                            label: "3+ Putts",
                            value: "\(threePutts)",
                            valueColor: threePutts > 0 ? palette.saddle : palette.ink
                        )
                        Divider()
                        let hazards = GolfStats.hazardsTotal(round, s)
                        StatDetailRow(label: "Hazards", value: "\(hazards)", valueColor: hazards > 0 ? palette.saddle : palette.ink)
                        Divider()
                        let obs = GolfStats.obsTotal(round, s)
                        StatDetailRow(label: "Out of Bounds", value: "\(obs)", valueColor: obs > 0 ? palette.claret : palette.ink)
                        Divider()
                        StatDetailRow(
                            label: "Penalty Strokes",
                            value: "\(penalties)",
                            valueColor: penalties > 0 ? palette.claret : palette.ink
                        )
                    }
                }

                // Worst Holes Pill Badges
                if !worst.isEmpty {
                    InsightCard(title: "Worst Holes") {
                        HStack(spacing: 8) {
                            ForEach(worst, id: \.hole) { item in
                                let badgeColor = palette.scoreInk(item.toPar)
                                HStack(spacing: 5) {
                                    Text("H\(round.courseHoleNumber(for: item.hole))")
                                        .font(.subheadline.weight(.bold).monospacedDigit())
                                    Text(GolfStats.formatToPar(item.toPar))
                                        .font(.subheadline.weight(.heavy).monospacedDigit())
                                }
                                .foregroundStyle(badgeColor)
                                .padding(.horizontal, 12)
                                .padding(.vertical, 7)
                                .background(badgeColor.opacity(0.14), in: Capsule())
                            }
                            Spacer(minLength: 0)
                        }
                    }
                }
            }
            .padding()
        }
        .clubPage(palette)
        .navigationTitle("Statistics — \(player.name)")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar {
            ToolbarItem(placement: .confirmationAction) {
                Button("Done") { dismiss() }
            }
        }
    }
}

// MARK: - Trends View

struct TrendsView: View {
    @Environment(\.clubPalette) private var palette
    let rounds: [(round: GolfRound, slot: Int)]

    private struct TrendPoint: Identifiable {
        let id: Int
        let date: String
        let shortDate: String
        let course: String
        let score: Int
        let toPar: Int?
    }

    var body: some View {
        let summary = GolfStats.trendSummary(rounds: rounds)
        if summary.complete18Rounds == 0 {
            ContentUnavailableView(
                "No Complete 18-Hole Rounds",
                systemImage: "chart.line.uptrend.xyaxis",
                description: Text("Trends track completed 18-hole rounds.")
            )
        } else {
            let chronological: [TrendPoint] = summary.recentScores.reversed().enumerated().map { idx, item in
                TrendPoint(
                    id: idx,
                    date: item.date,
                    shortDate: Self.compactDateLabel(item.date, fallbackIndex: idx + 1),
                    course: item.course,
                    score: item.score,
                    toPar: item.toPar
                )
            }
            let minScore = chronological.map(\.score).min() ?? 72
            let maxScore = chronological.map(\.score).max() ?? 100
            let yPadding = chronological.count == 1 ? 5 : max(3, (maxScore - minScore) / 4 + 2)
            let average = summary.averageScore ?? Double(minScore)
            let yMin = max(0, min(minScore, Int(average.rounded(.down))) - yPadding)
            let yMax = max(maxScore, Int(average.rounded(.up))) + yPadding

            ScrollView {
                VStack(spacing: 14) {
                    // 2x2 KPI Grid
                    LazyVGrid(
                        columns: [GridItem(.flexible(), spacing: 10), GridItem(.flexible(), spacing: 10)],
                        spacing: 10
                    ) {
                        MetricCard(
                            title: "Avg Score",
                            value: summary.averageScore.map { String(format: "%.1f", $0) } ?? "—",
                            subtitle: summary.averagePutts.map { String(format: "Avg Putts %.1f", $0) }
                        )
                        MetricCard(
                            title: "Best 18",
                            value: summary.bestScore.map { "\($0)" } ?? "—",
                            subtitle: "\(summary.complete18Rounds) round\(summary.complete18Rounds == 1 ? "" : "s")",
                            valueColor: palette.accent
                        )
                        MetricCard(
                            title: "FIR %",
                            value: summary.firPercent.map { "\($0)%" } ?? "—",
                            subtitle: "Fairways Hit",
                            valueColor: summary.firPercent == nil ? palette.graphite : palette.ink
                        )
                        MetricCard(
                            title: "GIR %",
                            value: summary.girPercent.map { "\($0)%" } ?? "—",
                            subtitle: "Greens in Reg",
                            valueColor: summary.girPercent == nil ? palette.graphite : palette.ink
                        )
                    }

                    // Native Swift Charts Score Trend Line Chart
                    InsightCard(
                        title: "Score Trend",
                        trailing: "Last \(chronological.count) round\(chronological.count == 1 ? "" : "s")"
                    ) {
                        Chart {
                            if let avg = summary.averageScore {
                                RuleMark(y: .value("Average", avg))
                                    .foregroundStyle(palette.saddle)
                                    .lineStyle(StrokeStyle(lineWidth: 1.25, dash: [5, 4]))
                                    .annotation(position: .top, alignment: .trailing, spacing: 2) {
                                        Text(String(format: "Avg %.1f", avg))
                                            .font(.caption2.weight(.semibold).monospacedDigit())
                                            .foregroundStyle(palette.graphite)
                                            .padding(.horizontal, 6)
                                            .padding(.vertical, 2)
                                            .background(
                                                palette.stock.opacity(0.9),
                                                in: Capsule()
                                            )
                                    }
                            }

                            ForEach(chronological) { pt in
                                if chronological.count > 1 {
                                    AreaMark(
                                        x: .value("Round", pt.id),
                                        yStart: .value("Floor", yMin),
                                        yEnd: .value("Score", pt.score)
                                    )
                                    .foregroundStyle(
                                        LinearGradient(
                                            colors: [palette.accent.opacity(0.24), palette.accent.opacity(0.01)],
                                            startPoint: .top,
                                            endPoint: .bottom
                                        )
                                    )
                                    .interpolationMethod(.catmullRom)

                                    LineMark(
                                        x: .value("Round", pt.id),
                                        y: .value("Score", pt.score)
                                    )
                                    .foregroundStyle(palette.accent)
                                    .lineStyle(StrokeStyle(lineWidth: 2.5, lineCap: .round, lineJoin: .round))
                                    .interpolationMethod(.catmullRom)
                                }

                                PointMark(
                                    x: .value("Round", pt.id),
                                    y: .value("Score", pt.score)
                                )
                                .foregroundStyle(palette.accent)
                                .symbolSize(52)
                                .annotation(position: .top, spacing: 5) {
                                    Text("\(pt.score)")
                                        .font(.caption2.weight(.bold).monospacedDigit())
                                        .foregroundStyle(palette.ink)
                                }
                            }
                        }
                        .chartYScale(domain: yMin...yMax)
                        .chartXScale(domain: -0.4...(Double(max(chronological.count - 1, 0)) + 0.4))
                        .chartXAxis {
                            let strideStep = chronological.count > 6 ? 2 : 1
                            let values = chronological.map(\.id).filter {
                                $0 % strideStep == 0 || $0 == chronological.count - 1
                            }
                            AxisMarks(values: values) { value in
                                AxisValueLabel {
                                    if let idx = value.as(Int.self), idx >= 0, idx < chronological.count {
                                        Text(chronological[idx].shortDate)
                                            .font(.caption2.monospacedDigit())
                                    }
                                }
                            }
                        }
                        .chartYAxis {
                            AxisMarks(position: .leading, values: .automatic(desiredCount: 4)) {
                                AxisGridLine(stroke: StrokeStyle(lineWidth: 0.5))
                                    .foregroundStyle(palette.rule)
                                AxisValueLabel()
                                    .font(.caption2.monospacedDigit())
                            }
                        }
                        .frame(height: 215)
                    }

                    // Recent 18-Hole Rounds List
                    InsightCard(title: "Recent 18-Hole Rounds") {
                        VStack(spacing: 0) {
                            ForEach(Array(summary.recentScores.enumerated()), id: \.offset) { idx, item in
                                if idx > 0 { Divider() }
                                HStack(spacing: 12) {
                                    VStack(alignment: .leading, spacing: 3) {
                                        Text(item.course)
                                            .font(.subheadline.weight(.semibold))
                                            .foregroundStyle(palette.ink)
                                            .lineLimit(1)
                                        Text(item.date)
                                            .font(.caption)
                                            .foregroundStyle(palette.graphite)
                                    }
                                    Spacer()
                                    HStack(spacing: 8) {
                                        Text("\(item.score)")
                                            .font(.club(.title3).monospacedDigit())
                                            .foregroundStyle(palette.ink)
                                        if let tp = item.toPar {
                                            let color = palette.scoreInk(tp, doubleAt: 10)
                                            Text(GolfStats.formatToPar(tp))
                                                .font(.caption.weight(.bold).monospacedDigit())
                                                .foregroundStyle(color)
                                                .padding(.horizontal, 8)
                                                .padding(.vertical, 4)
                                                .background(color.opacity(0.14), in: Capsule())
                                                .frame(minWidth: 42)
                                        }
                                    }
                                }
                                .padding(.vertical, 10)
                            }
                        }
                    }
                }
                .padding()
            }
            .background(palette.paper)
        }
    }

    private static func compactDateLabel(_ date: String, fallbackIndex: Int) -> String {
        // Format "YYYY-MM-DD" as "MM/DD" for compact chart labels.
        let parts = date.split(separator: "-")
        if parts.count == 3, parts[1].count == 2, parts[2].count == 2 {
            return "\(parts[1])/\(parts[2])"
        }
        return "R\(fallbackIndex)"
    }
}

// MARK: - Career Stats View

struct CareerStatsView: View {
    @Environment(\.clubPalette) private var palette
    let rounds: [(round: GolfRound, slot: Int)]

    private struct DistributionBucket: Identifiable {
        let id: Int
        let label: String
        let count: Int
        let percent: Int
        let color: Color
    }

    var body: some View {
        let tally: GolfCareerTally = {
            var t = GolfCareerTally()
            for item in rounds {
                GolfStats.foldCareerRound(item.round, slot: item.slot, into: &t)
            }
            return t
        }()

        if tally.rounds == 0 {
            ContentUnavailableView(
                "No Complete 18-Hole Rounds",
                systemImage: "trophy",
                description: Text("Career stats accumulate completed 18-hole rounds.")
            )
        } else {
            let scoringAvg = Double(tally.strokes) / Double(tally.rounds)
            let avgToPar: Double? = tally.parRounds > 0
                ? Double(tally.toParTotal) / Double(tally.parRounds)
                : nil

            let totalDistHoles = tally.distribution.reduce(0, +)
            let labels = ["Eagle+", "Birdie", "Par", "Bogey", "Double", "Triple+"]
            let colors: [Color] = palette.theme.isMajor
                ? (-2...3).map { palette.scoreInk($0) }
                : [palette.sage, palette.accent, palette.ink, palette.ochre, palette.saddle, palette.claret]
            let buckets: [DistributionBucket] = (0..<6).map { idx in
                let count = tally.distribution[idx]
                return DistributionBucket(
                    id: idx,
                    label: labels[idx],
                    count: count,
                    percent: totalDistHoles > 0 ? GolfStats.nearestPercent(made: count, total: totalDistHoles) : 0,
                    color: colors[idx]
                )
            }
            let maxBucket = max(1, buckets.map(\.count).max() ?? 1)

            ScrollView {
                VStack(spacing: 14) {
                    // Overview KPI Row
                    HStack(spacing: 10) {
                        MetricCard(
                            title: "18H Rounds",
                            value: "\(tally.rounds)",
                            subtitle: "\(tally.holesPlayed) holes"
                        )
                        MetricCard(
                            title: "Scoring Avg",
                            value: String(format: "%.1f", scoringAvg),
                            subtitle: "Gross"
                        )
                        MetricCard(
                            title: "Avg To Par",
                            value: avgToPar.map { String(format: "%+.1f", $0) } ?? "—",
                            subtitle: tally.parRounds > 0 ? "\(tally.parRounds) par rds" : "Par-free",
                            valueColor: tally.parRounds > 0 ? palette.scoreInk(tally.toParTotal.signum()) : palette.graphite
                        )
                    }

                    // Score Distribution Chart
                    InsightCard(
                        title: "Score Distribution",
                        trailing: totalDistHoles > 0 ? "\(totalDistHoles) holes" : nil
                    ) {
                        Chart(buckets) { bucket in
                            BarMark(
                                x: .value("Holes", bucket.count),
                                y: .value("Type", bucket.label)
                            )
                            .foregroundStyle(bucket.color)
                            .cornerRadius(6)
                            .annotation(position: .trailing, alignment: .leading, spacing: 6) {
                                Text("\(bucket.count) (\(bucket.percent)%)")
                                    .font(.caption.weight(.semibold).monospacedDigit())
                                    .foregroundStyle(palette.graphite)
                            }
                        }
                        .chartXScale(domain: 0...(Double(maxBucket) * 1.42))
                        .chartXAxis(.hidden)
                        .chartYAxis {
                            AxisMarks(position: .leading) { value in
                                AxisValueLabel {
                                    if let label = value.as(String.self) {
                                        Text(label)
                                            .font(.caption.weight(.semibold))
                                            .foregroundStyle(palette.ink)
                                    }
                                }
                            }
                        }
                        .frame(height: 204)
                    }

                    // Par Type Averages (3 side-by-side cards)
                    HStack(spacing: 10) {
                        ForEach(0..<3, id: \.self) { idx in
                            let holes = tally.parHoles[idx]
                            let val = holes > 0
                                ? String(format: "%.2f", Double(tally.parStrokes[idx]) / Double(holes))
                                : "—"
                            MetricCard(
                                title: "Par \(idx + 3) Avg",
                                value: val,
                                subtitle: holes > 0 ? "\(holes) holes" : "No data",
                                valueColor: holes > 0 ? palette.ink : palette.graphite
                            )
                        }
                    }

                    // Short Game & Putting Progress Rows
                    InsightCard(title: "Short Game & Putting") {
                        VStack(spacing: 14) {
                            careerProgressRow(
                                label: "Scrambling",
                                made: tally.scrambles,
                                total: tally.scrambleChances,
                                tint: palette.ink
                            )
                            careerProgressRow(
                                label: "Sand Saves",
                                made: tally.sandSaves,
                                total: tally.sandSaveChances,
                                tint: palette.saddle
                            )
                            careerPuttsOnGirRow(putts: tally.puttsOnGir, girHoles: tally.girHoles)
                            careerProgressRow(
                                label: "3-Putt Rate",
                                made: tally.threePuttHoles,
                                total: tally.holesPlayed,
                                tint: palette.claret
                            )
                        }
                    }

                    // Personal Records Grid
                    InsightCard(title: "Personal Records") {
                        LazyVGrid(
                            columns: [GridItem(.flexible(), spacing: 10), GridItem(.flexible(), spacing: 10)],
                            spacing: 10
                        ) {
                            recordTile(
                                title: "Lowest 18",
                                value: tally.lowestRound > 0 ? "\(tally.lowestRound)" : "—",
                                detail: tally.lowestRound > 0 ? tally.lowestCourse : "No record",
                                icon: "trophy.fill",
                                tint: palette.saddle
                            )
                            recordTile(
                                title: "Lowest 9",
                                value: tally.lowestNine > 0 ? "\(tally.lowestNine)" : "—",
                                detail: "Single nine",
                                icon: "star.fill",
                                tint: palette.accent
                            )
                            recordTile(
                                title: "Fewest Putts",
                                value: tally.fewestPutts > 0 ? "\(tally.fewestPutts)" : "—",
                                detail: "18-hole round",
                                icon: "flag.fill",
                                tint: palette.sage
                            )
                            recordTile(
                                title: "Most Pars",
                                value: "\(tally.mostPars)",
                                detail: "In one round",
                                icon: "checkmark.seal.fill",
                                tint: palette.ink
                            )
                            recordTile(
                                title: "Bogey-Free",
                                value: "\(tally.longestBogeyFreeRun)",
                                detail: tally.longestBogeyFreeRun == 1 ? "1 hole streak" : "Hole streak",
                                icon: "flame.fill",
                                tint: palette.saddle
                            )
                        }
                    }
                }
                .padding()
            }
            .background(palette.paper)
        }
    }

    private func careerProgressRow(label: String, made: Int, total: Int, tint: Color) -> some View {
        let fraction = total > 0 ? Double(made) / Double(total) : 0
        let detail = total > 0
            ? "\(made)/\(total) (\(GolfStats.nearestPercent(made: made, total: total))%)"
            : "—"
        return VStack(alignment: .leading, spacing: 6) {
            HStack {
                Text(label)
                    .font(.subheadline.weight(.medium))
                Spacer()
                Text(detail)
                    .font(.subheadline.weight(.bold).monospacedDigit())
                    .foregroundStyle(total > 0 ? palette.ink : palette.graphite)
            }
            ProgressView(value: fraction, total: 1.0)
                .progressViewStyle(.linear)
                .tint(total > 0 ? tint : Color(.tertiaryLabel))
        }
    }

    private func careerPuttsOnGirRow(putts: Int, girHoles: Int) -> some View {
        let avg = girHoles > 0 ? Double(putts) / Double(girHoles) : nil
        // Scale 1.0..3.0 putts per GIR into a visual gauge (lower is better; 2.0 sits mid-bar).
        let fraction = avg.map { min(1.0, max(0.0, ($0 - 1.0) / 2.0)) } ?? 0
        return VStack(alignment: .leading, spacing: 6) {
            HStack {
                Text("Putts per GIR")
                    .font(.subheadline.weight(.medium))
                Spacer()
                Text(avg.map { String(format: "%.2f (%d GIR)", $0, girHoles) } ?? "—")
                    .font(.subheadline.weight(.bold).monospacedDigit())
                    .foregroundStyle(avg == nil ? palette.graphite : palette.ink)
            }
            ProgressView(value: fraction, total: 1.0)
                .progressViewStyle(.linear)
                .tint(avg == nil ? Color(.tertiaryLabel) : palette.accent)
        }
    }

    private func recordTile(title: String, value: String, detail: String, icon: String, tint: Color) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 6) {
                Image(systemName: icon)
                    .font(.caption.weight(.bold))
                    .foregroundStyle(tint)
                Text(title)
                    .font(.caption.weight(.semibold))
                    .foregroundStyle(palette.graphite)
                    .lineLimit(1)
            }
            Text(value)
                .font(.club(.title2).monospacedDigit())
                .foregroundStyle(palette.ink)
            Text(detail)
                .font(.caption2)
                .foregroundStyle(palette.graphite)
                .lineLimit(1)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(12)
        .background(palette.paper, in: RoundedRectangle(cornerRadius: 4))
    }
}
