import ScorecardCore
import SwiftUI

struct HomePhotoDeck {
    struct Photo: Identifiable {
        let id: String
        let credit: String
    }

    private static let majors: [ClubTheme: [Photo]] = [
        .augusta: [
            Photo(id: "MastersRedbud", credit: "[Redbud](https://www.flickr.com/photos/gomattolson/124754396/) · Matt (gomattolson) · [CC BY-SA 2.0](https://creativecommons.org/licenses/by-sa/2.0/)"),
            Photo(id: "MastersHoganBridge", credit: "[AGNC-12](https://commons.wikimedia.org/wiki/File:AGNC-12.jpg) · Florian Fritsch, assisted by Mark Anderson · [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/)"),
            Photo(id: "MastersSignpost", credit: "[Augusta National Golf Club](https://www.flickr.com/photos/golf_pictures/8688530075/) · Dan Perry (danperry.com) · [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/)"),
            Photo(id: "MastersWeek", credit: "[Augusta National Golf Club, practice](https://www.flickr.com/photos/71018547@N00/8689649100) · Dan Perry (danperry.com) · [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/)")
        ],
        .pgaChampionship: [
            Photo(id: "PGAFlag", credit: "[Hole 16 at 2010 PGA Championship](https://commons.wikimedia.org/wiki/File:Hole_16_at_2010_PGA_Championship.jpg) · Jhansen23 · [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)"),
            Photo(id: "PGAClubhouse", credit: "[Whistling Straits Clubhouse During 2010 PGA Championship](https://commons.wikimedia.org/wiki/File:Whistling_Straits_Clubhouse_During_2010_PGA_Championship.jpg) · Jhansen23 · [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)"),
            Photo(id: "PGAStraits", credit: "[Whistling Straits Golf Course, Kohler, Wisconsin](https://www.flickr.com/photos/golf_pictures/2871025020/) · Dan Perry (danperry.com) · [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/)"),
            Photo(id: "PgaWeek", credit: "[Whistling Straits Golf Course, Kohler, Wisconsin](https://www.flickr.com/photos/71018547@N00/2871104608) · Dan Perry (danperry.com) · [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/)")
        ],
        .usOpen: [
            Photo(id: "USOpenCliffs", credit: "[Pebble Beach 6th hole](https://commons.wikimedia.org/wiki/File:Pebble_Beach_6th_hole.jpg) · Bernard Gagnon · [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/)"),
            Photo(id: "USOpenGallery", credit: "[US OPEN](https://www.flickr.com/photos/aweigend/4719139240/) · aweigend · [CC BY-SA 2.0](https://creativecommons.org/licenses/by-sa/2.0/)"),
            Photo(id: "USOpenEighteen", credit: "[Pebble Beach Golf Links, 18th green](https://commons.wikimedia.org/wiki/File:Pebble_Beach_Golf_Links,_18th_green.jpg) · WilliamFMeyer · [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)"),
            Photo(id: "UsWeek", credit: "[Putting at US Open Course, Pebble Beach](https://www.flickr.com/photos/72752141@N00/4652485797) · Supermac1961 · [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/)")
        ],
        .theOpen: [
            Photo(id: "OpenSwilcan", credit: "[R&A Clubhouse, Old Course, Swilcan Burn bridge](https://commons.wikimedia.org/wiki/File:R%26A_Clubhouse,_Old_Course,_Swilcan_Burn_bridge.jpg) · Optograph · [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/)"),
            Photo(id: "OpenMist", credit: "[Old Course Bridge in the Fog](https://commons.wikimedia.org/wiki/File:Old_Course_Bridge_in_the_Fog.jpg) · Ally Crockford · [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/)"),
            Photo(id: "OpenHomeEnd", credit: "[Old 18th tee](https://commons.wikimedia.org/wiki/File:Old_18th_tee_lr.jpg) · Standrewslinks · [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)"),
            Photo(id: "LinksWeek", credit: "[Swilcan Bridge, St Andrews](https://commons.wikimedia.org/wiki/File:St-andrews-3188376_1920.jpg) · Noah_Jurik · [CC0](https://creativecommons.org/publicdomain/zero/1.0/)")
        ]
    ]

    private static let originalPhotos = [
        "FairwayPrint", "HomeWaterford", "HomeSeattle", "HomeOlympic", "HomeFairbanks", "HomeWaterton"
    ]
    private static let vintage = originalPhotos + [
        "HomeGrounds", "HomeAugusta", "HomeBoulie", "HomeWells", "HomeAmateur", "HomeFourqueux"
    ]

    let suffix: String
    let photos: [String]
    let credits: [Photo]

    init(theme: ClubTheme, tournamentWeek: Bool = false) {
        if let album = Self.majors[theme], let artwork = theme.artwork {
            suffix = ".\(theme.rawValue)" + (tournamentWeek ? ".week" : "")
            let regular = album.map(\.id).filter { !$0.hasSuffix("Week") }
            photos = (tournamentWeek ? [artwork + "Week"] : []) + [artwork + "Poster"] + regular
            credits = album
        } else {
            suffix = ""
            photos = Self.vintage
            credits = []
        }
    }

    func draw(defaults: UserDefaults = .standard) -> String {
        // Keep the current photo first so a cold launch can resume the same shuffle.
        let key = "homePhotoDeck" + suffix
        let saved = defaults.stringArray(forKey: key) ?? []
        var remaining = saved.dropFirst().filter { photos.contains($0) }
        // Earlier installations saved the remaining queue but not the catalog.
        let catalogKey = "homePhotoCatalog" + suffix
        let previous = defaults.stringArray(forKey: catalogKey) ?? Self.originalPhotos
        if previous != photos {
            if !saved.isEmpty {
                let additions = photos.filter { !previous.contains($0) }
                remaining.insert(contentsOf: additions.shuffled(), at: 0)
            }
            defaults.set(photos, forKey: catalogKey)
        }
        if remaining.isEmpty {
            remaining = photos.shuffled()
            if saved.isEmpty, !suffix.isEmpty, let first = remaining.firstIndex(of: photos[0]) {
                remaining.swapAt(0, first)
            }
            if remaining.count > 1, remaining.first == saved.first {
                remaining.swapAt(0, Int.random(in: 1..<remaining.count))
            }
        }
        defaults.set(remaining, forKey: key)
        return remaining[0]
    }
}

struct GolfMetric: View {
    @Environment(\.clubPalette) private var palette
    let title: String
    let value: String

    init(_ title: String, _ value: String) {
        self.title = title
        self.value = value
    }

    var body: some View {
        VStack(spacing: 2) {
            Text(title).clubLabel().foregroundStyle(palette.graphite)
            Text(value).font(.club(.title2).monospacedDigit())
        }
        .lineLimit(1).minimumScaleFactor(0.7)
        .frame(maxWidth: .infinity)
        .accessibilityElement(children: .combine)
    }
}

struct HomeView: View {
    @Environment(\.clubPalette) private var palette
    let photo: String
    @Binding var theme: ClubTheme?
    let automaticTheme: ClubTheme
    let today: Date
    @Environment(AppState.self) private var appState
    @State private var path: [Route] = []
    @State private var showQrScanner = false
    @State private var importedNotice: String?
    @State private var result: (date: String, champion: MajorFinal.Champion)?

    private enum Route: Hashable {
        case newRound, setup(GolfCourse), scoring, history, courses, settings
    }

    var body: some View {
        NavigationStack(path: $path) {
            ScrollView {
                VStack(alignment: .leading, spacing: 22) {
                    calendarHeader
                    hero
                    if appState.activeRound == nil && !appState.recentCourses.isEmpty {
                        recentCourses
                    }
                    snapshot
                    VStack(spacing: 0) {
                        shortcut("History", "\(appState.archivedRounds.count) rounds", "book.closed") {
                            path.append(.history)
                        }
                        Divider().overlay(palette.rule)
                        shortcut("Courses", "\(appState.courses.count) saved", "map") {
                            path.append(.courses)
                        }
                        Divider().overlay(palette.rule)
                        shortcut("Scan QR", "X4 Pro", "qrcode.viewfinder") {
                            showQrScanner = true
                        }
                        Divider().overlay(palette.rule)
                        shortcut("Settings", theme?.title ?? "Auto · \(automaticTheme.title)", "gearshape") {
                            path.append(.settings)
                        }
                    }
                    if let latest = appState.archivedRounds.first, let slot = latest.round.enabledPlayerSlots.first {
                        latestRound(latest, slot: slot)
                    }
                }
                .padding(.horizontal, 20)
                .padding(.vertical, 16)
                .frame(maxWidth: 620)
                .frame(maxWidth: .infinity)
            }
            .background(palette.paper)
            .toolbar(.hidden, for: .navigationBar)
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
                case .settings:
                    SettingsView(theme: $theme, automaticTheme: automaticTheme, today: today)
                }
            }
            .sheet(isPresented: $showQrScanner) {
                QrScannerView { entry in
                    importedNotice = "Imported \(entry.round.courseName) (\(entry.round.dateString ?? "Undated"))"
                }
            }
            .alert("Clubhouse", isPresented: Binding(
                get: { importedNotice != nil || appState.lastError != nil },
                set: { if !$0 { importedNotice = nil; appState.lastError = nil } }
            )) {
                Button("OK", role: .cancel) {}
            } message: {
                Text(importedNotice ?? appState.lastError ?? "")
            }
        }
    }

    @ViewBuilder
    private var calendarHeader: some View {
        if let major = palette.theme.major, let tournament = palette.tournament {
            let dates = (tournament.openingDay..<tournament.finalDay).formatted(.interval.year().month(.abbreviated).day())
            let final = major.recentFinal(on: today)
            let champion = result?.date == final?.finalDate ? result?.champion : nil
            VStack(alignment: .leading, spacing: 4) {
                Text(palette.theme.tournamentName)
                    .font(palette.displayFont(.headline)).foregroundStyle(palette.ink)
                HStack(spacing: 6) {
                    if let champion {
                        Text("Champion")
                        Text("\(champion.name) · \(champion.score)").fontWeight(.medium).foregroundStyle(palette.accent)
                    } else {
                        Text(dates)
                        Text("·").accessibilityHidden(true)
                        tournamentStatus(tournament.status).fontWeight(.medium)
                    }
                }
                .font(.caption)
                if let venue = champion == nil ? tournament.venue : final?.venue {
                    ViewThatFits(in: .horizontal) {
                        Text("\(venue.course) · \(venue.location)")
                        VStack(alignment: .leading, spacing: 2) {
                            Text(venue.course)
                            Text(venue.location)
                        }
                    }
                    .font(.footnote)
                }
            }
            .foregroundStyle(palette.graphite)
            .frame(maxWidth: .infinity, alignment: .leading)
            .accessibilityElement(children: .combine)
            .task(id: today) {
                guard let final, let winner = await final.loadChampion(), !Task.isCancelled else { return }
                result = (final.finalDate, winner)
            }
            .id(major)
        } else {
            Text(today, format: .dateTime.weekday(.wide).day().month(.wide).year())
                .clubLabel()
                .foregroundStyle(palette.graphite)
                .frame(maxWidth: .infinity)
        }
    }

    private func tournamentStatus(_ status: GolfMajor.Tournament.Status) -> some View {
        Group {
            switch status {
            case .countdown(days: 1): Text("Tomorrow")
            case .countdown(let days): Text("In \(days) days")
            case .round(let number):
                HStack(spacing: 4) {
                    HStack(spacing: 2) {
                        ForEach(1...4, id: \.self) { day in
                            Image(systemName: day <= number ? "flag.fill" : "flag")
                                .font(.caption2)
                        }
                    }
                    .accessibilityHidden(true)
                    Text(number == 4 ? "Final round" : "Round \(number)")
                }
            }
        }
        .foregroundStyle(palette.accent)
    }

    private var hero: some View {
        let frameInset: CGFloat = 10
        return Button {
            path.append(appState.activeRound == nil ? .newRound : .scoring)
        } label: {
            VStack(spacing: 0) {
                Image(photo)
                    .resizable().scaledToFit()
                    .grayscale(palette.isMonochrome ? 1 : 0)
                    .contrast(palette.isMonochrome ? 1.08 : 1)
                    // The poster already has a fine printed border just inside the artwork.
                    .padding(photo.hasSuffix("Poster") ? frameInset - 2 : 0)
                    .accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 12) {
                    if let round = appState.activeRound {
                        let player = round.players[round.currentPlayer]
                        let thru = GolfStats.thru(round, player.score)
                        HStack {
                            palette.emblem(size: 24, onCover: true)
                            Text(appState.isEditingArchivedRound ? "Resume Editing" : "Resume Round")
                                .clubLabel()
                        }
                        HStack {
                            VStack(alignment: .leading, spacing: 4) {
                                Text(round.courseName).font(palette.displayFont(.title2))
                                Text("\(player.name) · Hole \(round.courseHoleNumber(for: round.currentHole))")
                                    .font(.subheadline)
                            }
                            Spacer()
                            VStack(alignment: .trailing) {
                                Text("\(GolfStats.score(round, player.score))").font(.club(.largeTitle))
                                if GolfStats.hasPar(round) {
                                    Text(GolfStats.formatToPar(GolfStats.toPar(round, player.score)))
                                }
                            }.monospacedDigit()
                        }
                        ProgressView(value: Double(thru), total: Double(round.holeCount)).tint(palette.coverAccent)
                        HStack {
                            Text("Thru \(thru) of \(round.holeCount)")
                            Spacer()
                            Text("Continue").bold()
                            Image(systemName: "arrow.right")
                        }.font(.subheadline)
                    } else {
                        HStack {
                            palette.emblem(size: 28, onCover: true)
                            Text("Start New Round").font(palette.displayFont(.title2))
                            Spacer()
                            Image(systemName: "arrow.right").font(.title3)
                        }
                    }
                }
                .padding(frameInset + 13)
                .clubCover(palette, frameInset: frameInset)
            }
            .multilineTextAlignment(.leading)
            .background(palette.fairway)
            .clipShape(RoundedRectangle(cornerRadius: 5))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }

    private var recentCourses: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("Recent Courses").clubLabel().foregroundStyle(palette.graphite)
            ScrollView(.horizontal, showsIndicators: false) {
                HStack(spacing: 10) {
                    ForEach(appState.recentCourses) { course in
                        Button { path.append(.setup(course)) } label: {
                            VStack(alignment: .leading, spacing: 6) {
                                Text(course.name).font(.club(.headline)).lineLimit(1).foregroundStyle(palette.ink)
                                HStack {
                                    Text("\(course.holeCount) holes").foregroundStyle(palette.graphite)
                                    Spacer()
                                    Image(systemName: "arrow.up.right").foregroundStyle(palette.accent)
                                }.font(.subheadline)
                            }
                            .frame(width: 180, alignment: .leading)
                            .padding(14)
                            .golfSurface(palette)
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
                    Text("Season Snapshot · \(primary.name)").clubLabel().foregroundStyle(palette.graphite)
                    HStack {
                        GolfMetric("Avg", String(format: "%.1f", average))
                        GolfMetric("Best", "\(best)")
                        GolfMetric("FIR", stats.firPercent.map { "\($0)%" } ?? "—")
                        GolfMetric("GIR", stats.girPercent.map { "\($0)%" } ?? "—")
                    }
                }
                .foregroundStyle(palette.ink)
                .padding(14)
                .golfSurface(palette)
            }
        }
    }

    private func shortcut(_ title: String, _ subtitle: String, _ icon: String,
                          action: @escaping () -> Void) -> some View {
        Button(action: action) {
            HStack(spacing: 14) {
                Image(systemName: icon).font(.body).frame(width: 22).foregroundStyle(palette.accent)
                Text(title).font(.club(.title3)).foregroundStyle(palette.ink)
                Spacer(minLength: 4)
                Text(subtitle).font(.subheadline.monospacedDigit()).foregroundStyle(palette.graphite)
                Image(systemName: "arrow.up.right").font(.footnote).foregroundStyle(palette.accent)
            }
            .padding(.horizontal, 4)
            .frame(minHeight: 60)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }

    private func latestRound(_ entry: ArchivedRoundEntry, slot: Int) -> some View {
        let round = entry.round
        let player = round.players[slot]
        return VStack(alignment: .leading, spacing: 8) {
            Text("Last Round").clubLabel().foregroundStyle(palette.graphite)
            HStack {
                VStack(alignment: .leading, spacing: 4) {
                    Text(round.courseName).font(.club(.headline))
                    Text("\(round.dateString ?? "Undated") · \(player.name) · \(player.tee)")
                        .font(.subheadline).foregroundStyle(palette.graphite)
                }
                Spacer()
                Text("\(GolfStats.score(round, player.score))").font(.club(.title).monospacedDigit())
                if GolfStats.hasPar(round) {
                    let delta = GolfStats.toPar(round, player.score)
                    let color = palette.scoreInk(delta, doubleAt: 10)
                    Text(GolfStats.formatToPar(delta))
                        .font(.subheadline.bold()).foregroundStyle(color).padding(8)
                        .background(color.opacity(0.12), in: Capsule())
                }
            }
            .foregroundStyle(palette.ink)
            .padding()
            .golfSurface(palette)
        }
    }
}

private extension MajorFinal {
    func loadChampion() async -> Champion? {
        let defaults = UserDefaults.standard
        let key = cacheKey
        if let cached = recordedChampion(defaults: defaults) { return cached }
        let lastAttempt = defaults.object(forKey: key + ".attempt") as? Date
        if let lastAttempt, Date.now.timeIntervalSince(lastAttempt) < 1800 { return nil }
        let day = finalDate.replacingOccurrences(of: "-", with: "")
        guard let url = URL(string: "https://site.api.espn.com/apis/site/v2/sports/golf/pga/scoreboard?dates=\(day)") else {
            return nil
        }
        defaults.set(Date.now, forKey: key + ".attempt")
        let session = URLSession(configuration: .ephemeral)
        defer { session.finishTasksAndInvalidate() }
        do {
            let (data, response) = try await session.data(for: URLRequest(url: url, timeoutInterval: 10))
            guard (response as? HTTPURLResponse)?.statusCode == 200,
                  let winner = try champion(from: data) else { return nil }
            defaults.set(try JSONEncoder().encode(winner), forKey: key)
            return winner
        } catch {
            if Task.isCancelled { defaults.removeObject(forKey: key + ".attempt") }
            return nil
        }
    }
}

private struct SettingsView: View {
    @Environment(\.clubPalette) private var palette
    @AppStorage("seasonalIcons") private var seasonalIcons = true
    @Binding var theme: ClubTheme?
    let automaticTheme: ClubTheme
    let today: Date

    var body: some View {
        List {
            Section {
                NavigationLink {
                    ClubhouseView(today: today)
                } label: {
                    Label("Clubhouse", systemImage: "building.columns")
                        .font(palette.displayFont(.headline))
                }
                .listRowBackground(palette.stock)
            }
            Section {
                themeRow(nil)
                ForEach(ClubTheme.allCases.filter { !$0.isMajor }, id: \.self) { option in
                    themeRow(option)
                }
            } header: {
                Text("Theme").clubLabel().foregroundStyle(palette.graphite)
            }
            Section {
                ForEach(ClubTheme.allCases.filter(\.isMajor), id: \.self) { option in
                    themeRow(option)
                }
            } header: {
                Text("The Majors").clubLabel().foregroundStyle(palette.graphite)
            }
            Section {
                Toggle("Match App Icon to Theme", isOn: $seasonalIcons)
                    .listRowBackground(palette.stock)
            } footer: {
                Text("iOS announces icon changes. Warm Heritage and Monochrome use the original icon.")
            }
            Section {
                NavigationLink("Major Photo Credits") {
                    List {
                        Section {
                            Text("Home photos are cropped and color graded. Each adaptation retains the license linked below.")
                        }
                        ForEach(ClubTheme.allCases.filter(\.isMajor), id: \.self) { option in
                            Section(option.title) {
                                ForEach(HomePhotoDeck(theme: option).credits) { photo in
                                    Text(LocalizedStringKey(photo.credit))
                                }
                            }
                        }
                    }
                    .font(.subheadline)
                    .clubList(palette)
                    .navigationTitle("Major Photo Credits")
                }
                .foregroundStyle(palette.ink)
                .listRowBackground(palette.stock)
            }
        }
        .clubList(palette)
        .navigationTitle("Settings")
        .navigationBarTitleDisplayMode(.inline)
    }

    private func themeRow(_ option: ClubTheme?) -> some View {
        Button {
            theme = option
        } label: {
            HStack(spacing: 14) {
                swatch((option ?? automaticTheme).palette)
                VStack(alignment: .leading, spacing: 3) {
                    Text(option?.title ?? "Automatic").font(.club(.headline)).foregroundStyle(palette.ink)
                    if option == nil {
                        Text("Closest major · \(automaticTheme.title)")
                            .font(.subheadline).foregroundStyle(palette.graphite)
                    }
                }
                Spacer(minLength: 0)
                if theme == option {
                    Image(systemName: "checkmark")
                        .font(.headline).foregroundStyle(palette.accent)
                        .accessibilityHidden(true)
                }
            }
            .frame(minHeight: GolfSpace.target)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(theme == option ? .isSelected : [])
        .listRowBackground(palette.stock)
    }

    private func swatch(_ colors: ClubPalette) -> some View {
        HStack(spacing: 0) {
            if colors.theme.isMajor {
                colors.fairway
                    .frame(width: 28)
                    .overlay { colors.emblem(size: 21, onCover: true) }
            } else {
                colors.fairway
            }
            colors.brass
            colors.linen
        }
        .frame(width: 48, height: 28)
        .clipShape(RoundedRectangle(cornerRadius: 4))
        .overlay { RoundedRectangle(cornerRadius: 4).strokeBorder(palette.rule, lineWidth: 0.6) }
        .accessibilityHidden(true)
    }
}
