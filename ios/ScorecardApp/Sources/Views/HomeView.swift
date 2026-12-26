import ScorecardCore
import SwiftUI

extension Color {
    static let fairway = Color(red: 0.07, green: 0.36, blue: 0.19)
}

extension View {
    func golfSurface() -> some View {
        background(Color(.secondarySystemGroupedBackground), in: RoundedRectangle(cornerRadius: 16))
    }
}

struct GolfMetric: View {
    let title: String
    let value: String

    init(_ title: String, _ value: String) {
        self.title = title
        self.value = value
    }

    var body: some View {
        VStack(spacing: 2) {
            Text(title).font(.caption.weight(.semibold)).foregroundStyle(Color.secondary)
            Text(value).font(.title3.bold().monospacedDigit())
        }
        .lineLimit(1).minimumScaleFactor(0.7)
        .frame(maxWidth: .infinity)
        .accessibilityElement(children: .combine)
    }
}

struct HomeView: View {
    @Environment(AppState.self) private var appState
    @State private var path: [Route] = []
    @State private var showQrScanner = false
    @State private var importedNotice: String?

    private enum Route: Hashable {
        case newRound, setup(GolfCourse), scoring, history, courses
    }

    var body: some View {
        NavigationStack(path: $path) {
            ScrollView {
                VStack(alignment: .leading, spacing: 18) {
                    hero
                    if appState.activeRound == nil && !appState.recentCourses.isEmpty {
                        recentCourses
                    }
                    snapshot
                    HStack(spacing: 10) {
                        shortcut("History", "\(appState.archivedRounds.count) rounds", "clock.arrow.circlepath", .blue) {
                            path.append(.history)
                        }
                        shortcut("Courses", "\(appState.courses.count) saved", "map.fill", .teal) {
                            path.append(.courses)
                        }
                        shortcut("Scan QR", "X4 Pro", "qrcode.viewfinder", .orange) {
                            showQrScanner = true
                        }
                    }
                    if let latest = appState.archivedRounds.first, let slot = latest.round.enabledPlayerSlots.first {
                        latestRound(latest, slot: slot)
                    }
                }
                .padding()
            }
            .background(Color(.systemGroupedBackground))
            .navigationTitle("Scorecard")
            .navigationDestination(for: Route.self) { route in
                switch route {
                case .newRound:
                    NewRoundView { path = [.scoring] }
                case .setup(let course):
                    RoundSetupView(course: course) { path = [.scoring] }
                case .scoring:
                    ScoringView { path = [] }
                case .history:
                    HistoryView { path = [.scoring] }
                case .courses:
                    CoursesView()
                }
            }
            .sheet(isPresented: $showQrScanner) {
                QrScannerView { entry in
                    importedNotice = "Imported \(entry.round.courseName) (\(entry.round.dateString ?? "Undated"))"
                }
            }
            .alert("Scorecard", isPresented: Binding(
                get: { importedNotice != nil || appState.lastError != nil },
                set: { if !$0 { importedNotice = nil; appState.lastError = nil } }
            )) {
                Button("OK", role: .cancel) {}
            } message: {
                Text(importedNotice ?? appState.lastError ?? "")
            }
        }
    }

    private var hero: some View {
        Button {
            path.append(appState.activeRound == nil ? .newRound : .scoring)
        } label: {
            VStack(alignment: .leading, spacing: 14) {
                if let round = appState.activeRound {
                    let player = round.players[round.currentPlayer]
                    let thru = GolfStats.thru(round, player.score)
                    Label(appState.isEditingArchivedRound ? "Resume Editing" : "Resume Round", systemImage: "flag.fill")
                        .font(.headline)
                    HStack {
                        VStack(alignment: .leading, spacing: 4) {
                            Text(round.courseName).font(.title2.bold())
                            Text("\(player.name) · Hole \(round.courseHoleNumber(for: round.currentHole))")
                        }
                        Spacer()
                        VStack(alignment: .trailing) {
                            Text("\(GolfStats.score(round, player.score))").font(.largeTitle.bold())
                            if GolfStats.hasPar(round) {
                                Text(GolfStats.formatToPar(GolfStats.toPar(round, player.score)))
                            }
                        }.monospacedDigit()
                    }
                    ProgressView(value: Double(thru), total: Double(round.holeCount)).tint(.white)
                    HStack {
                        Text("Thru \(thru) of \(round.holeCount)")
                        Spacer()
                        Text("Continue").bold()
                        Image(systemName: "arrow.right")
                    }.font(.subheadline)
                } else {
                    Image(systemName: "flag.fill").font(.largeTitle)
                    HStack {
                        Text("Start New Round").font(.title.bold())
                        Spacer()
                        Image(systemName: "arrow.right.circle.fill").font(.title)
                    }
                }
            }
            .multilineTextAlignment(.leading)
            .padding(20)
            .foregroundStyle(.white)
            .background(Color.fairway.gradient, in: RoundedRectangle(cornerRadius: 22))
        }
        .buttonStyle(.plain)
    }

    private var recentCourses: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("Recent Courses").font(.headline)
            ScrollView(.horizontal, showsIndicators: false) {
                HStack(spacing: 10) {
                    ForEach(appState.recentCourses) { course in
                        Button { path.append(.setup(course)) } label: {
                            VStack(alignment: .leading, spacing: 6) {
                                Text(course.name).font(.headline).lineLimit(1)
                                HStack {
                                    Text("\(course.holeCount) holes").foregroundStyle(.secondary)
                                    Spacer()
                                    Image(systemName: "arrow.up.right").foregroundStyle(Color.accentColor)
                                }.font(.subheadline)
                            }
                            .frame(width: 180, alignment: .leading)
                            .padding(14)
                            .golfSurface()
                        }
                        .buttonStyle(.plain)
                    }
                }
            }
        }
    }

    @ViewBuilder
    private var snapshot: some View {
        if let primary = appState.playerGroups.first {
            let year = GolfDateCodec.format(GolfDateCodec.today())?.prefix(4)
            let rounds = primary.rounds.filter { $0.entry.round.dateString?.prefix(4) == year }
            let stats = GolfStats.trendSummary(rounds: rounds.map { ($0.entry.round, $0.slot) })
            if let average = stats.averageScore, let best = stats.bestScore {
                VStack(alignment: .leading, spacing: 12) {
                    Text("Season Snapshot · \(primary.name)").font(.headline)
                    HStack {
                        GolfMetric("Avg", String(format: "%.1f", average))
                        GolfMetric("Best", "\(best)")
                        GolfMetric("FIR", stats.firPercent.map { "\($0)%" } ?? "—")
                        GolfMetric("GIR", stats.girPercent.map { "\($0)%" } ?? "—")
                    }
                }
                .padding(14)
                .golfSurface()
            }
        }
    }

    private func shortcut(_ title: String, _ subtitle: String, _ icon: String, _ color: Color,
                          action: @escaping () -> Void) -> some View {
        Button(action: action) {
            VStack(spacing: 5) {
                Image(systemName: icon).font(.title2.bold()).foregroundStyle(color).padding(.bottom, 4)
                Text(title).font(.subheadline.bold())
                Text(subtitle).font(.caption).foregroundStyle(.secondary)
            }
            .lineLimit(1).minimumScaleFactor(0.75)
            .frame(maxWidth: .infinity, minHeight: 108)
            .golfSurface()
        }
        .buttonStyle(.plain)
    }

    private func latestRound(_ entry: ArchivedRoundEntry, slot: Int) -> some View {
        let round = entry.round
        let player = round.players[slot]
        return VStack(alignment: .leading, spacing: 8) {
            Text("Last Round").font(.headline)
            HStack {
                VStack(alignment: .leading, spacing: 4) {
                    Text(round.courseName).font(.headline)
                    Text("\(round.dateString ?? "Undated") · \(player.name) · \(player.tee)")
                        .font(.subheadline).foregroundStyle(.secondary)
                }
                Spacer()
                Text("\(GolfStats.score(round, player.score))").font(.title.bold().monospacedDigit())
                if GolfStats.hasPar(round) {
                    Text(GolfStats.formatToPar(GolfStats.toPar(round, player.score)))
                        .font(.subheadline.bold()).padding(8)
                        .background(Color.accentColor.opacity(0.15), in: Capsule())
                }
            }
            .padding()
            .golfSurface()
        }
    }
}
