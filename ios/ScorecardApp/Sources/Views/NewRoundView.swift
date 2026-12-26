import ScorecardCore
import SwiftUI
import UniformTypeIdentifiers

struct NewRoundView: View {
    @Environment(\.clubPalette) private var palette
    @Environment(AppState.self) private var appState
    let onRoundStarted: () -> Void

    @State private var selectedCourse: GolfCourse?
    @State private var searchText = ""
    @State private var showImporter = false
    @State private var importMessage: String?

    private var matches: [GolfCourse] {
        let query = searchText.trimmingCharacters(in: .whitespacesAndNewlines)
        return appState.courses.filter { query.isEmpty || $0.name.localizedCaseInsensitiveContains(query) }
    }

    var body: some View {
        List {
            if searchText.isEmpty && !appState.recentCourses.isEmpty {
                Section("Recent") {
                    ForEach(appState.recentCourses) { course in
                        courseRow(course)
                    }
                    .listRowBackground(palette.stock)
                }
            }

            if matches.isEmpty {
                ContentUnavailableView.search(text: searchText)
            } else {
                Section("My Courses") {
                    ForEach(matches) { course in
                        courseRow(course)
                    }
                    .listRowBackground(palette.stock)
                }
            }
        }
        .clubList(palette)
        .searchable(text: $searchText, prompt: "Search courses")
        .navigationTitle("New Round")
        .toolbar {
            ToolbarItem(placement: .primaryAction) {
                Button {
                    showImporter = true
                } label: {
                    Label("Import", systemImage: "square.and.arrow.down")
                }
            }
        }
        .navigationDestination(item: $selectedCourse) { course in
            RoundSetupView(course: course, onStart: onRoundStarted)
        }
        .fileImporter(isPresented: $showImporter, allowedContentTypes: [.json]) { result in
            switch result {
            case .success(let url):
                do {
                    importMessage = try appState.importJsonFile(from: url, theme: palette.theme)
                } catch {
                    importMessage = error.localizedDescription
                }
            case .failure(let error):
                importMessage = error.localizedDescription
            }
        }
        .alert("Import", isPresented: Binding(get: { importMessage != nil }, set: { if !$0 { importMessage = nil } })) {
            Button("OK", role: .cancel) {}
        } message: {
            Text(importMessage ?? "")
        }
    }

    private func courseRow(_ course: GolfCourse) -> some View {
        Button {
            selectedCourse = course
        } label: {
            HStack {
                VStack(alignment: .leading, spacing: 3) {
                    Text(course.name)
                        .font(.club(.title3))
                        .foregroundStyle(palette.ink)
                    Text("\(course.holeCount) holes · \(course.tees.map(\.name).joined(separator: " / "))")
                        .font(.subheadline)
                        .foregroundStyle(palette.graphite)
                }
                Spacer()
                if course.defaultPar > 0 && course.nines.count <= 2 {
                    VStack(alignment: .trailing, spacing: 1) {
                        Text("\(course.defaultPar)")
                            .font(.club(.title2).monospacedDigit())
                            .foregroundStyle(palette.accent)
                        Text("par")
                            .font(.caption2)
                            .foregroundStyle(palette.graphite)
                    }
                }
                Image(systemName: "chevron.right")
                    .font(.caption.weight(.semibold))
                    .foregroundStyle(palette.graphite)
            }
            .padding(.vertical, 4)
        }
    }
}

struct RoundSetupView: View {
    @Environment(\.clubPalette) private var palette
    @Environment(AppState.self) private var appState
    let course: GolfCourse
    let onStart: () -> Void

    @State private var frontNine = 0
    @State private var backNine: Int?
    @State private var playerCount = 1
    @State private var names: [String] = GolfLimits.defaultPlayerNames
    @State private var tees: [String]

    init(course: GolfCourse, onStart: @escaping () -> Void) {
        self.course = course
        self.onStart = onStart
        let defaultTee = course.defaultTeeName
        _backNine = State(initialValue: course.nines.count >= 2 ? 1 : nil)
        _tees = State(initialValue: Array(repeating: defaultTee, count: GolfLimits.maxPlayers))
    }

    private var selectedNineIndices: [Int] {
        backNine.map { [frontNine, $0] } ?? [frontNine]
    }

    private var roundPar: Int {
        selectedNineIndices.reduce(0) { $0 + course.nines[$1].totalPar }
    }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 14) {
                VStack(alignment: .leading, spacing: 6) {
                    Text(course.name).font(.club(.title))
                    Text(selectedNineIndices.map { course.nines[$0].name }.joined(separator: " → ")).clubLabel()
                    Text("\(selectedNineIndices.count * 9) holes · \(roundPar == 0 ? "Par-free" : "Par \(roundPar)")")
                        .font(.headline)
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(20)
                .clubCover(palette)
                if course.nines.count > 1 {
                    VStack(alignment: .leading, spacing: 10) {
                        nineChoices(front: true)
                        Divider()
                        nineChoices(front: false)
                    }
                    .padding().golfSurface(palette)
                }
                Text("Players").font(.club(.title3)).foregroundStyle(palette.ink)
                Picker("Player Count", selection: $playerCount) {
                    ForEach(1...GolfLimits.maxPlayers, id: \.self) { count in
                        Text("\(count)").tag(count)
                    }
                }
                .pickerStyle(.segmented)

                ForEach(0..<playerCount, id: \.self) { slot in
                    VStack(alignment: .leading, spacing: 10) {
                        HStack {
                            Text("P\(slot + 1)")
                                .font(.caption.weight(.bold))
                                .foregroundStyle(palette.saddle)
                                .frame(width: 24, alignment: .leading)
                            TextField(GolfLimits.defaultPlayerNames[slot], text: $names[slot])
                                .textInputAutocapitalization(.words)
                                .autocorrectionDisabled()
                                .font(.club(.headline))
                                .foregroundStyle(palette.ink)
                            Image(systemName: "pencil").foregroundStyle(palette.graphite)
                        }
                        if nameTooLong(slot) {
                            Text("Use a shorter name (23 UTF-8 bytes maximum for X4 Pro).")
                                .font(.caption).foregroundStyle(palette.claret)
                        }
                        ScrollView(.horizontal, showsIndicators: false) {
                            HStack {
                                ForEach(course.tees, id: \.name) { tee in
                                    let yds = tee.totalYards(for: selectedNineIndices)
                                    pill(yds > 0 ? "\(tee.name) · \(yds.formatted()) yd" : tee.name,
                                         selected: tees[slot] == tee.name) {
                                        tees[slot] = tee.name
                                    }
                                }
                            }
                        }
                    }
                    .padding().golfSurface(palette)
                }
            }
            .padding()
        }
        .scrollDismissesKeyboard(.interactively)
        .clubPage(palette)
        .navigationTitle("Round Setup")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar(.hidden, for: .tabBar)
        .safeAreaInset(edge: .bottom) {
            Button {
                let configs = (0..<playerCount).map { (name: names[$0], tee: tees[$0]) }
                let round = GolfRules.makeRound(course: course, frontNineIndex: frontNine,
                                                backNineIndex: backNine, playerConfigs: configs)
                appState.startNewRound(round)
                appState.hapticSuccess()
                onStart()
            } label: {
                Label("Start Round", systemImage: "flag.fill")
                    .font(.club(.title3)).frame(maxWidth: .infinity, minHeight: 44)
            }
            .buttonStyle(.borderedProminent)
            .buttonBorderShape(.roundedRectangle(radius: 5))
            .tint(palette.fairway)
            .disabled((0..<playerCount).contains(where: nameTooLong) || appState.activeRound != nil)
            .padding()
            .background(palette.paper)
        }
    }

    private func nameTooLong(_ slot: Int) -> Bool {
        names[slot].trimmingCharacters(in: .whitespacesAndNewlines).utf8.count > 23
    }

    private func nineChoices(front: Bool) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(front ? "Front 9" : "Back 9").clubLabel().foregroundStyle(palette.graphite)
            ScrollView(.horizontal, showsIndicators: false) {
                HStack {
                    if !front {
                        pill("9 holes only", selected: backNine == nil) { backNine = nil }
                    }
                    ForEach(course.nines.indices, id: \.self) { index in
                        if front || index != frontNine {
                            pill(course.nines[index].name, selected: front ? frontNine == index : backNine == index) {
                                if front {
                                    if backNine == index { backNine = frontNine }
                                    frontNine = index
                                } else {
                                    backNine = index
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    private func pill(_ text: String, selected: Bool, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(text).font(.subheadline.bold()).monospacedDigit()
                .padding(.horizontal, 14).frame(minHeight: 44)
                .foregroundStyle(selected ? palette.paper : palette.ink)
                .background(selected ? palette.accent : palette.wash, in: RoundedRectangle(cornerRadius: 5))
                .overlay { RoundedRectangle(cornerRadius: 5).strokeBorder(palette.rule, lineWidth: 0.6) }
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(selected ? .isSelected : [])
    }
}
