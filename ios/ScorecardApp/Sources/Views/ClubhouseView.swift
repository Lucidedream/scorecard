import ScorecardCore
import SwiftUI

struct MajorStamp: View {
    let major: GolfMajor
    let earned: Bool
    var size: CGFloat = 54

    var body: some View {
        let colors = ClubTheme.forMajor(major).palette
        Circle()
            .fill(earned ? colors.fairway : colors.wash)
            .overlay {
                Circle().inset(by: 4)
                    .stroke(earned ? colors.brass : colors.rule, style: StrokeStyle(lineWidth: 1, dash: [2, 2]))
                colors.emblem(size: size * 0.54, onCover: earned).opacity(earned ? 1 : 0.35)
            }
            .frame(width: size, height: size)
            .accessibilityElement(children: .ignore)
            .accessibilityLabel(colors.theme.tournamentName)
            .accessibilityValue(earned ? "Stamp earned" : "Not yet earned")
    }
}

struct ClubhouseView: View {
    @Environment(\.clubPalette) private var palette
    @Environment(AppState.self) private var appState
    @State private var playerName: String?
    let today: Date

    private var player: PlayerHistoryGroup? {
        appState.playerGroups.first { $0.name == playerName } ?? appState.playerGroups.first
    }

    var body: some View {
        let day = GolfDateCodec.today(calendar: Calendar(identifier: .gregorian), now: today)
        let passport = MajorPassport(player: player, through: day)
        List {
            Section {
                if let player, appState.playerGroups.count > 1 {
                    Picker("Player", selection: Binding(get: { player.name }, set: { playerName = $0 })) {
                        ForEach(appState.playerGroups) { group in Text(group.name).tag(group.name) }
                    }
                }
                VStack(spacing: 14) {
                    HStack {
                        ForEach(GolfMajor.allCases, id: \.self) { major in
                            MajorStamp(major: major, earned: passport.stamps.contains(major))
                                .frame(maxWidth: .infinity)
                        }
                    }
                    if passport.hasGrandSlam {
                        Label("Personal Grand Slam", systemImage: "trophy.fill")
                            .font(palette.displayFont(.title3)).foregroundStyle(palette.accent)
                    } else {
                        Text("\(passport.stamps.count) of 4 stamps · Career Grand Slam")
                            .font(.subheadline).foregroundStyle(palette.graphite)
                    }
                }
                .padding(.vertical, 8)
                if !passport.scores.isEmpty {
                    NavigationLink("Major Week Scores") {
                        MajorScoresView(passport: passport)
                    }
                }
            } header: {
                Text("Personal Majors").clubLabel()
            } footer: {
                Text("Finish 9 or 18 holes from Monday through Sunday of a major. Collect all four stamps across any years.")
            }
            .listRowBackground(palette.stock)

            Section {
                NavigationLink {
                    TravelPostersView()
                } label: {
                    Label("Travel Posters", systemImage: "paintpalette")
                }
                NavigationLink {
                    VintageAlbumView()
                } label: {
                    Label("Vintage Photographs", systemImage: "photo.on.rectangle")
                }
            } header: {
                Text("Collection").clubLabel()
            }
            .listRowBackground(palette.stock)

            Section {
                ForEach(GolfMajor.allCases, id: \.self) { major in
                    let theme = ClubTheme.forMajor(major)
                    NavigationLink {
                        MajorArchiveView(major: major, today: today)
                            .environment(\.clubPalette, theme.palette)
                            .tint(theme.palette.accent)
                    } label: {
                        HStack(spacing: 14) {
                            theme.palette.emblem(size: 28)
                            Text(theme.tournamentName).font(theme.palette.displayFont(.headline))
                        }
                        .padding(.vertical, 5)
                    }
                }
            } header: {
                Text("Champions & Courses").clubLabel()
            }
            .listRowBackground(palette.stock)
        }
        .clubList(palette)
        .navigationTitle("Clubhouse")
    }
}

private struct MajorScoresView: View {
    @Environment(\.clubPalette) private var palette
    let passport: MajorPassport
    @State private var selected: ArchivedRoundEntry?

    var body: some View {
        List(passport.scores) { item in
            let round = item.entry.round
            let score = round.players[item.slot].score
            Button { selected = item.entry } label: {
                HStack(spacing: 12) {
                    MajorStamp(major: item.major, earned: true, size: 40)
                    VStack(alignment: .leading, spacing: 3) {
                        Text(ClubTheme.forMajor(item.major).tournamentName).font(.caption).foregroundStyle(palette.accent)
                        Text(round.courseName).font(.club(.headline))
                        Text("\(round.dateString ?? "") · \(round.holeCount) holes")
                            .font(.caption).foregroundStyle(palette.graphite)
                    }
                    Spacer()
                    VStack(alignment: .trailing) {
                        Text("\(GolfStats.score(round, score))").font(.club(.title2))
                        if GolfStats.hasPar(round) {
                            Text(GolfStats.formatToPar(GolfStats.toPar(round, score))).font(.caption)
                        }
                    }
                }
                .foregroundStyle(palette.ink)
                .padding(.vertical, 5)
            }
            .listRowBackground(palette.stock)
        }
        .clubList(palette)
        .navigationTitle("Major Week Scores")
        .fullScreenCover(item: $selected) { entry in
            let colors = entry.cardPalette(fallback: palette)
            NavigationStack { ScorecardTableView(round: entry.round, edition: entry.edition) }
                .environment(\.clubPalette, colors)
                .tint(colors.accent)
        }
    }
}

private struct TravelPostersView: View {
    @Environment(\.clubPalette) private var palette

    var body: some View {
        ScrollView {
            LazyVStack(spacing: 22) {
                ForEach(GolfMajor.allCases, id: \.self) { major in
                    let theme = ClubTheme.forMajor(major)
                    if let art = theme.artwork {
                        VStack(alignment: .leading, spacing: 8) {
                            Image(art + "Poster").resizable().scaledToFit().accessibilityHidden(true)
                            HStack {
                                theme.palette.emblem(size: 22)
                                Text(theme.tournamentName).font(theme.palette.displayFont(.headline))
                            }
                        }
                    }
                }
            }
            .foregroundStyle(palette.ink)
            .padding()
        }
        .clubPage(palette)
        .navigationTitle("Travel Posters")
    }
}

private struct VintageAlbumView: View {
    @Environment(\.clubPalette) private var palette
    private let captions = [
        "FairwayPrint": "Pebble Beach · Seventh hole",
        "HomeWaterford": "Waterford · Ninth tee, 1929",
        "HomeSeattle": "Seattle Golf Club · The Highlands, c. 1925",
        "HomeOlympic": "Olympic Golf and Country Club · c. 1925",
        "HomeFairbanks": "Adelaide Fairbanks · Seattle, c. 1923",
        "HomeWaterton": "Waterton Lakes · First tee, 1920–25",
        "HomeGrounds": "Seattle Golf and Country Club · c. 1910",
        "HomeAugusta": "Forest Hill Hotel · Augusta, 1920",
        "HomeBoulie": "La Boulie · Versailles, 1920",
        "HomeWells": "Brown’s Wells · Hazlehurst, 1920",
        "HomeAmateur": "U.S. Amateur · St Louis, 1921",
        "HomeFourqueux": "Arnaud Massy · Fourqueux, 1929"
    ]

    var body: some View {
        ScrollView {
            LazyVStack(alignment: .leading, spacing: 18) {
                ForEach(HomePhotoDeck(theme: .warmHeritage).photos, id: \.self) { name in
                    VStack(alignment: .leading, spacing: 6) {
                        Image(name).resizable().scaledToFit().accessibilityHidden(true)
                        Text(captions[name] ?? "From the archive").font(.footnote).foregroundStyle(palette.graphite)
                    }
                }
            }
            .padding()
        }
        .clubPage(palette)
        .navigationTitle("Vintage Photographs")
    }
}

private struct MajorArchiveView: View {
    @Environment(\.clubPalette) private var palette
    let major: GolfMajor
    let today: Date

    private var finals: [MajorFinal] {
        let cal = Calendar(identifier: .gregorian)
        let day = GolfDateCodec.today(calendar: cal, now: today)
        return stride(from: cal.component(.year, from: today), through: 2021, by: -1)
            .compactMap { major.scheduledFinal(year: $0) }
            .filter { $0.finalDate < (GolfDateCodec.format(day) ?? "") }
    }

    var body: some View {
        List {
            HStack(spacing: 14) {
                palette.emblem(size: 56)
                Text(palette.theme.tournamentName).font(palette.displayFont(.title2))
            }
            .padding(.vertical, 8)
            .listRowBackground(palette.stock)
            Section {
                ForEach(finals, id: \.finalDate) { final in
                    let winner = final.recordedChampion()
                    if winner != nil || final.venue != nil {
                        VStack(alignment: .leading, spacing: 5) {
                            HStack {
                                Text(String(final.finalDate.prefix(4))).font(.caption.monospacedDigit())
                                    .foregroundStyle(palette.accent)
                                if let winner {
                                    Text(winner.name).font(palette.displayFont(.headline))
                                    Spacer()
                                    Text(winner.score).monospacedDigit()
                                }
                            }
                            if let venue = final.venue {
                                Text("\(venue.course) · \(venue.location)").font(.footnote).foregroundStyle(palette.graphite)
                            }
                        }
                        .padding(.vertical, 5)
                    }
                }
            } header: {
                Text("Champions & Courses").clubLabel()
            }
            .listRowBackground(palette.stock)
            Section {
                ForEach(HomePhotoDeck(theme: palette.theme).credits) { photo in
                    VStack(alignment: .leading, spacing: 6) {
                        Image(photo.id).resizable().scaledToFit().accessibilityHidden(true)
                        Text(LocalizedStringKey(photo.credit)).font(.caption)
                    }
                }
            } header: {
                Text("Photographs").clubLabel()
            }
            .listRowBackground(palette.stock)
        }
        .clubList(palette)
        .navigationTitle("The Majors")
    }
}
