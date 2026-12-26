import ScorecardCore
import SwiftUI
import UniformTypeIdentifiers

struct NewRoundView: View {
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
                }
            }

            if matches.isEmpty {
                ContentUnavailableView.search(text: searchText)
            } else {
                Section("My Courses") {
                    ForEach(matches) { course in
                        courseRow(course)
                    }
                }
            }
        }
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
                    importMessage = try appState.importJsonFile(from: url)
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
                        .font(.headline)
                        .foregroundStyle(.primary)
                    Text("\(course.holeCount) holes · \(course.tees.map(\.name).joined(separator: " / "))")
                        .font(.subheadline)
                        .foregroundStyle(.secondary)
                }
                Spacer()
                if course.defaultPar > 0 && course.nines.count <= 2 {
                    VStack(alignment: .trailing, spacing: 1) {
                        Text("\(course.defaultPar)")
                            .font(.title3.weight(.bold).monospacedDigit())
                            .foregroundStyle(.primary)
                        Text("par")
                            .font(.caption2)
                            .foregroundStyle(.secondary)
                    }
                }
                Image(systemName: "chevron.right")
                    .font(.caption.weight(.semibold))
                    .foregroundStyle(.tertiary)
            }
            .padding(.vertical, 4)
        }
    }
}

struct RoundSetupView: View {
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
                    Text(course.name).font(.title.bold())
                    Text(selectedNineIndices.map { course.nines[$0].name }.joined(separator: " → "))
                    Text("\(selectedNineIndices.count * 9) holes · \(roundPar == 0 ? "Par-free" : "Par \(roundPar)")")
                        .font(.headline)
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding()
                .foregroundStyle(.white)
                .background(Color.fairway.gradient, in: RoundedRectangle(cornerRadius: 18))
                if course.nines.count > 1 {
                    VStack(alignment: .leading, spacing: 10) {
                        nineChoices(front: true)
                        Divider()
                        nineChoices(front: false)
                    }
                    .padding().golfSurface()
                }
                Text("Players").font(.headline)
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
                                .foregroundStyle(.secondary)
                                .frame(width: 24, alignment: .leading)
                            TextField(GolfLimits.defaultPlayerNames[slot], text: $names[slot])
                                .textInputAutocapitalization(.words)
                                .autocorrectionDisabled()
                                .font(.headline)
                            Image(systemName: "pencil").foregroundStyle(.secondary)
                        }
                        if nameTooLong(slot) {
                            Text("Use a shorter name (23 UTF-8 bytes maximum for X4 Pro).")
                                .font(.caption).foregroundStyle(.red)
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
                    .padding().golfSurface()
                }
            }
            .padding()
        }
        .scrollDismissesKeyboard(.interactively)
        .background(Color(.systemGroupedBackground))
        .navigationTitle("Round Setup")
        .navigationBarTitleDisplayMode(.inline)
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
                    .font(.headline).frame(maxWidth: .infinity, minHeight: 44)
            }
            .buttonStyle(.borderedProminent)
            .tint(.fairway)
            .disabled((0..<playerCount).contains(where: nameTooLong) || appState.activeRound != nil)
            .padding()
            .background(.bar)
        }
    }

    private func nameTooLong(_ slot: Int) -> Bool {
        names[slot].trimmingCharacters(in: .whitespacesAndNewlines).utf8.count > 23
    }

    private func nineChoices(front: Bool) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(front ? "Front 9" : "Back 9").font(.headline)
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
                .foregroundStyle(selected ? Color.white : Color.primary)
                .background(selected ? Color.fairway : Color(.tertiarySystemFill), in: Capsule())
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(selected ? .isSelected : [])
    }
}
