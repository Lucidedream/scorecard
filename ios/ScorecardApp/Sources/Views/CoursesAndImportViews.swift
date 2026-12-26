import AVFoundation
import CoreImage
import CoreImage.CIFilterBuiltins
import ScorecardCore
import SwiftUI
import UniformTypeIdentifiers
#if canImport(UIKit)
import UIKit
#endif

private func courseTeeDotColor(_ tee: String) -> Color {
    switch tee.lowercased() {
    case "black", "championship", "tips": return .primary
    case "blue": return .blue
    case "white": return Color(.systemGray2)
    case "gold", "yellow", "senior": return .yellow
    case "red", "forward": return .red
    case "green": return .green
    default: return .accentColor
    }
}

private struct CourseTeePill: View {
    let name: String
    var yards: Int = 0

    var body: some View {
        HStack(spacing: 5) {
            Circle()
                .fill(courseTeeDotColor(name))
                .frame(width: 7, height: 7)
            Text(yards > 0 ? "\(name) \(yards) yd" : name)
                .font(.caption2.weight(.semibold).monospacedDigit())
                .lineLimit(1)
        }
        .foregroundStyle(.secondary)
        .padding(.horizontal, 8)
        .padding(.vertical, 4)
        .background(Color(.tertiarySystemFill), in: Capsule())
    }
}

// MARK: - Courses

struct CoursesView: View {
    @Environment(AppState.self) private var appState
    @State private var searchText = ""
    @State private var showImporter = false
    @State private var notice: String?

    private var filteredCourses: [GolfCourse] {
        let query = searchText.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !query.isEmpty else { return appState.courses }
        return appState.courses.filter { course in
            course.name.localizedCaseInsensitiveContains(query) ||
                course.tees.contains(where: { $0.name.localizedCaseInsensitiveContains(query) })
        }
    }

    var body: some View {
        Group {
            if filteredCourses.isEmpty, !searchText.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
                ContentUnavailableView.search(text: searchText)
            } else {
                List {
                    ForEach(filteredCourses) { course in
                        NavigationLink {
                            CourseTeeInfoView(course: course)
                        } label: {
                            VStack(alignment: .leading, spacing: 8) {
                                HStack(spacing: 8) {
                                    Text(course.name)
                                        .font(.headline)
                                        .lineLimit(1)
                                    Spacer(minLength: 4)
                                    Text(course.isBuiltIn ? "Built-in" : "Custom")
                                        .font(.caption2.weight(.semibold))
                                        .foregroundStyle(course.isBuiltIn ? Color.secondary : Color.accentColor)
                                        .padding(.horizontal, 7)
                                        .padding(.vertical, 2)
                                        .background(
                                            (course.isBuiltIn ? Color(.tertiarySystemFill) : Color.accentColor.opacity(0.14)),
                                            in: Capsule()
                                        )
                                }

                                let parText = course.defaultPar > 0 ? "Par \(course.defaultPar)" : "Par-free"
                                Text("\(course.holeCount) holes · \(parText)")
                                    .font(.subheadline)
                                    .foregroundStyle(.secondary)

                                let defaultNineIndices = Array(0..<min(2, course.nines.count))
                                ScrollView(.horizontal, showsIndicators: false) {
                                    HStack(spacing: 6) {
                                        ForEach(course.tees, id: \.name) { tee in
                                            CourseTeePill(
                                                name: tee.name,
                                                yards: tee.totalYards(for: defaultNineIndices)
                                            )
                                        }
                                    }
                                }
                            }
                            .padding(.vertical, 4)
                        }
                    }
                }
                .listStyle(.insetGrouped)
            }
        }
        .searchable(text: $searchText, prompt: "Search courses or tees")
        .navigationTitle("Courses")
        .toolbar {
            ToolbarItem(placement: .primaryAction) {
                Button {
                    showImporter = true
                } label: {
                    Label("Import JSON", systemImage: "square.and.arrow.down")
                }
            }
        }
        .fileImporter(isPresented: $showImporter, allowedContentTypes: [.json]) { result in
            switch result {
            case .success(let url):
                do {
                    notice = try appState.importJsonFile(from: url)
                } catch {
                    notice = error.localizedDescription
                }
            case .failure(let error):
                notice = error.localizedDescription
            }
        }
        .alert("Import", isPresented: Binding(get: { notice != nil }, set: { if !$0 { notice = nil } })) {
            Button("OK", role: .cancel) {}
        } message: {
            Text(notice ?? "")
        }
    }
}

struct CourseTeeInfoView: View {
    let course: GolfCourse
    @State private var selectedNine = 0
    @State private var selectedTeeIndex = 0

    var body: some View {
        let safeNine = min(selectedNine, max(0, course.nines.count - 1))
        let nine = course.nines[safeNine]
        let activeTee: GolfCourseTee? = course.tees.indices.contains(selectedTeeIndex)
            ? course.tees[selectedTeeIndex]
            : course.tees.first
        let allNineIndices = Array(0..<min(2, course.nines.count))

        VStack(spacing: 10) {
            if course.nines.count > 1 {
                Picker("Nine", selection: $selectedNine) {
                    ForEach(0..<course.nines.count, id: \.self) { idx in
                        Text(course.nines[idx].name).tag(idx)
                    }
                }
                .pickerStyle(.segmented)
                .padding(.horizontal)
            }

            List {
                Section("Summary — \(nine.name)") {
                    HStack {
                        Text("Par")
                        Spacer()
                        Text(nine.totalPar > 0 ? "\(nine.totalPar)" : "Par-free")
                            .fontWeight(.bold)
                            .monospacedDigit()
                    }
                    ForEach(Array(course.tees.enumerated()), id: \.element.name) { idx, tee in
                        let nineYds = tee.totalYards(for: [safeNine])
                        let fullYds = course.nines.count > 1 ? tee.totalYards(for: allNineIndices) : 0
                        Button {
                            selectedTeeIndex = idx
                        } label: {
                            HStack(spacing: 10) {
                                Circle()
                                    .fill(courseTeeDotColor(tee.name))
                                    .frame(width: 9, height: 9)
                                Text(tee.name)
                                    .foregroundStyle(.primary)
                                if idx == selectedTeeIndex, course.tees.count > 1 {
                                    Image(systemName: "checkmark")
                                        .font(.caption.weight(.bold))
                                        .foregroundStyle(Color.accentColor)
                                }
                                Spacer()
                                VStack(alignment: .trailing, spacing: 1) {
                                    Text(nineYds > 0 ? "\(nineYds) yd" : "No yardages")
                                        .fontWeight(.bold)
                                        .monospacedDigit()
                                        .foregroundStyle(.primary)
                                    if fullYds > 0, fullYds != nineYds {
                                        Text("\(fullYds) yd total")
                                            .font(.caption2.monospacedDigit())
                                            .foregroundStyle(.secondary)
                                    }
                                }
                            }
                        }
                        .buttonStyle(.plain)
                    }
                }

                Section(activeTee.map { "Holes — \($0.name) Tee" } ?? "Holes") {
                    ForEach(0..<9, id: \.self) { h in
                        HStack {
                            Text("Hole \(safeNine * 9 + h + 1)")
                                .fontWeight(.semibold)
                                .monospacedDigit()
                            Spacer()
                            if nine.par[h] > 0 {
                                Text("Par \(nine.par[h])")
                                    .font(.subheadline.monospacedDigit())
                                    .foregroundStyle(.secondary)
                            }
                            if nine.hasSi && h < nine.si.count {
                                Text("SI \(nine.si[h])")
                                    .font(.caption.monospacedDigit())
                                    .foregroundStyle(.secondary)
                                    .frame(width: 46, alignment: .trailing)
                            }
                            if let tee = activeTee, tee.hasYards, safeNine < tee.yards.count {
                                Text("\(tee.yards[safeNine][h]) yd")
                                    .font(.subheadline.weight(.bold).monospacedDigit())
                                    .frame(width: 64, alignment: .trailing)
                            }
                        }
                    }
                }
            }
            .listStyle(.insetGrouped)
        }
        .padding(.top, 8)
        .background(Color(.systemGroupedBackground))
        .navigationTitle(course.name)
        .navigationBarTitleDisplayMode(.inline)
    }
}

// MARK: - Share / Export Sheet

struct ShareRoundSheet: View {
    let round: GolfRound
    @Environment(\.dismiss) private var dismiss

    @State private var exportFiles: ExportFiles
    @State private var copiedLink = false
    @State private var showPreview = false

    private struct ExportFiles: Sendable {
        let jsonFilename: String
        let jsonURL: URL?
        let textURL: URL?
        let csvURL: URL?
        let reportText: String
        let qrLink: String?
    }

    init(round: GolfRound) {
        self.round = round
        self._exportFiles = State(initialValue: Self.prepareExportFiles(for: round))
    }

    var body: some View {
        ScrollView {
            VStack(spacing: 16) {
                // On-Screen Scannable Format-2 QR Code Card
                if let qrLink = exportFiles.qrLink {
                    VStack(spacing: 14) {
                        #if canImport(UIKit)
                        if let qrImage = Self.renderQrImage(for: qrLink) {
                            Image(uiImage: qrImage)
                                .interpolation(.none)
                                .resizable()
                                .scaledToFit()
                                .frame(width: 210, height: 210)
                                .padding(16)
                                .background(Color.white, in: RoundedRectangle(cornerRadius: 16, style: .continuous))
                                .shadow(color: .black.opacity(0.08), radius: 8, y: 2)
                        }
                        #endif

                        VStack(spacing: 3) {
                            Text("Format-2 Scorecard QR")
                                .font(.headline)
                            Text("Scan with another iPhone or X4 Pro web viewer")
                                .font(.caption)
                                .foregroundStyle(.secondary)
                                .multilineTextAlignment(.center)
                        }

                        HStack(spacing: 10) {
                            #if canImport(UIKit)
                            Button {
                                UIPasteboard.general.string = qrLink
                                UIImpactFeedbackGenerator(style: .light).impactOccurred()
                                copiedLink = true
                                Task {
                                    try? await Task.sleep(for: .seconds(2))
                                    copiedLink = false
                                }
                            } label: {
                                Label(
                                    copiedLink ? "Copied" : "Copy Link",
                                    systemImage: copiedLink ? "checkmark" : "doc.on.doc"
                                )
                                .font(.subheadline.weight(.semibold))
                                .frame(maxWidth: .infinity)
                                .padding(.vertical, 8)
                            }
                            .buttonStyle(.bordered)
                            #endif

                            if let url = URL(string: qrLink) {
                                ShareLink(item: url) {
                                    Label("Share Link", systemImage: "link")
                                        .font(.subheadline.weight(.semibold))
                                        .frame(maxWidth: .infinity)
                                        .padding(.vertical, 8)
                                }
                                .buttonStyle(.borderedProminent)
                            }
                        }
                    }
                    .frame(maxWidth: .infinity)
                    .padding(16)
                    .background(
                        Color(.secondarySystemGroupedBackground),
                        in: RoundedRectangle(cornerRadius: 18, style: .continuous)
                    )
                }

                // Real File Exports (Save to Files / AirDrop ready for X4 Pro SD card)
                VStack(alignment: .leading, spacing: 10) {
                    Text("Export Files")
                        .font(.headline)
                        .padding(.horizontal, 4)

                    VStack(spacing: 0) {
                        if let jsonURL = exportFiles.jsonURL {
                            ShareLink(
                                item: jsonURL,
                                subject: Text("\(round.courseName) X4 Pro Round JSON")
                            ) {
                                exportRow(
                                    title: "X4 Pro Round JSON (v6)",
                                    filename: exportFiles.jsonFilename,
                                    icon: "curlybraces",
                                    color: .green
                                )
                            }
                            .buttonStyle(.plain)
                            Divider().padding(.leading, 56)
                        }

                        if let textURL = exportFiles.textURL {
                            ShareLink(
                                item: textURL,
                                subject: Text("\(round.courseName) Scorecard Report")
                            ) {
                                exportRow(
                                    title: "Text Report",
                                    filename: "scorecard-round.txt",
                                    icon: "doc.text",
                                    color: .blue
                                )
                            }
                            .buttonStyle(.plain)
                            Divider().padding(.leading, 56)
                        }

                        if let csvURL = exportFiles.csvURL {
                            ShareLink(
                                item: csvURL,
                                subject: Text("\(round.courseName) CSV")
                            ) {
                                exportRow(
                                    title: "CSV Spreadsheet",
                                    filename: "round.csv",
                                    icon: "tablecells",
                                    color: .teal
                                )
                            }
                            .buttonStyle(.plain)
                        }
                    }
                    .background(
                        Color(.secondarySystemGroupedBackground),
                        in: RoundedRectangle(cornerRadius: 16, style: .continuous)
                    )

                    Text("Files export with X4 Pro SD-card filenames for Save to Files and AirDrop.")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                        .padding(.horizontal, 4)
                }

                // Collapsible / Scrollable Text Report Preview
                DisclosureGroup("Text Report Preview", isExpanded: $showPreview) {
                    ScrollView([.horizontal, .vertical]) {
                        Text(exportFiles.reportText)
                            .font(.caption.monospaced())
                            .textSelection(.enabled)
                            .frame(maxWidth: .infinity, alignment: .leading)
                            .padding(.top, 8)
                    }
                    .frame(maxHeight: 280)
                }
                .font(.headline)
                .padding(16)
                .background(
                    Color(.secondarySystemGroupedBackground),
                    in: RoundedRectangle(cornerRadius: 16, style: .continuous)
                )
            }
            .padding()
        }
        .background(Color(.systemGroupedBackground))
        .navigationTitle("Share / Export")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar {
            ToolbarItem(placement: .confirmationAction) {
                Button("Done") { dismiss() }
            }
        }
    }

    private func exportRow(title: String, filename: String, icon: String, color: Color) -> some View {
        HStack(spacing: 12) {
            ZStack {
                RoundedRectangle(cornerRadius: 9, style: .continuous)
                    .fill(color.opacity(0.15))
                    .frame(width: 36, height: 36)
                Image(systemName: icon)
                    .font(.body.weight(.semibold))
                    .foregroundStyle(color)
            }
            VStack(alignment: .leading, spacing: 2) {
                Text(title)
                    .font(.subheadline.weight(.semibold))
                    .foregroundStyle(.primary)
                Text(filename)
                    .font(.caption.monospaced())
                    .foregroundStyle(.secondary)
                    .lineLimit(1)
            }
            Spacer()
            Image(systemName: "square.and.arrow.up")
                .font(.subheadline.weight(.semibold))
                .foregroundStyle(Color.accentColor)
        }
        .padding(.horizontal, 14)
        .padding(.vertical, 12)
        .contentShape(Rectangle())
    }

    private static func prepareExportFiles(for round: GolfRound) -> ExportFiles {
        let reportText = GolfExportFormatter.textReport(round)
        let csvText = GolfExportFormatter.csv(round)
        let qrLink = try? GolfQrCodec.encodeFormat2(round)
        let jsonData = try? GolfJsonCodec.encodeRoundV6(round)
        let jsonFilename = round.filename ?? "round-0001-\(GolfLocalStore.slug(for: round.courseName)).json"

        let exportDir = FileManager.default.temporaryDirectory
            .appendingPathComponent("scorecard-share", isDirectory: true)
        try? FileManager.default.createDirectory(at: exportDir, withIntermediateDirectories: true)

        var jsonURL: URL?
        if let jsonData {
            let dest = exportDir.appendingPathComponent(jsonFilename)
            if (try? jsonData.write(to: dest, options: .atomic)) != nil {
                jsonURL = dest
            }
        }

        var textURL: URL?
        if let data = reportText.data(using: .utf8) {
            let dest = exportDir.appendingPathComponent("scorecard-round.txt")
            if (try? data.write(to: dest, options: .atomic)) != nil {
                textURL = dest
            }
        }

        var csvURL: URL?
        if let data = csvText.data(using: .utf8) {
            let dest = exportDir.appendingPathComponent("round.csv")
            if (try? data.write(to: dest, options: .atomic)) != nil {
                csvURL = dest
            }
        }

        return ExportFiles(
            jsonFilename: jsonFilename,
            jsonURL: jsonURL,
            textURL: textURL,
            csvURL: csvURL,
            reportText: reportText,
            qrLink: qrLink
        )
    }

    #if canImport(UIKit)
    private static func renderQrImage(for text: String) -> UIImage? {
        let filter = CIFilter.qrCodeGenerator()
        filter.message = Data(text.utf8)
        filter.correctionLevel = "L"
        guard let outputImage = filter.outputImage else { return nil }
        let context = CIContext()
        guard let cgImage = context.createCGImage(outputImage, from: outputImage.extent) else { return nil }
        return UIImage(cgImage: cgImage)
    }
    #endif
}

// MARK: - QR Scanner

struct QrScannerView: View {
    @Environment(AppState.self) private var appState
    @Environment(\.dismiss) private var dismiss
    let onImported: (ArchivedRoundEntry) -> Void

    @State private var manualLink = ""
    @State private var errorMessage: String?

    var body: some View {
        NavigationStack {
            VStack(spacing: 16) {
                #if os(iOS) && !targetEnvironment(simulator)
                ZStack {
                    CameraQrPreview { code in
                        importScanned(code)
                    }

                    // Clean viewfinder frame overlay
                    QrViewfinderOverlay()
                }
                .frame(height: 310)
                .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
                .overlay(
                    RoundedRectangle(cornerRadius: 20, style: .continuous)
                        .stroke(Color.accentColor.opacity(0.6), lineWidth: 1.5)
                )
                .padding(.horizontal)
                #else
                ContentUnavailableView(
                    "Camera Preview on Device",
                    systemImage: "qrcode.viewfinder",
                    description: Text("Point your iPhone camera at an X4 Pro QR code, or paste a report link below.")
                )
                .frame(height: 210)
                #endif

                VStack(alignment: .leading, spacing: 10) {
                    Text("Or paste an X4 Pro QR report link")
                        .font(.subheadline.weight(.semibold))
                        .foregroundStyle(.secondary)

                    HStack(spacing: 8) {
                        TextField("https://lucidedream.github.io/scorecard/r/#...", text: $manualLink)
                            .textFieldStyle(.roundedBorder)
                            .autocorrectionDisabled()
                            .textInputAutocapitalization(.never)

                        #if canImport(UIKit)
                        Button {
                            if let pasted = UIPasteboard.general.string {
                                manualLink = pasted.trimmingCharacters(in: .whitespacesAndNewlines)
                                errorMessage = nil
                                appState.hapticLight()
                            }
                        } label: {
                            Label("Paste", systemImage: "doc.on.clipboard")
                                .font(.subheadline.weight(.semibold))
                        }
                        .buttonStyle(.bordered)
                        #endif
                    }

                    Button {
                        importScanned(manualLink)
                    } label: {
                        Text("Import Round")
                            .font(.headline)
                            .frame(maxWidth: .infinity)
                            .padding(.vertical, 6)
                    }
                    .buttonStyle(.borderedProminent)
                    .disabled(manualLink.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                }
                .padding(.horizontal)

                if let errorMessage {
                    Text(errorMessage)
                        .font(.footnote)
                        .foregroundStyle(.red)
                        .padding(.horizontal)
                }

                Spacer()
            }
            .padding(.top)
            .navigationTitle("Scan X4 Pro QR")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button("Cancel") { dismiss() }
                }
            }
        }
    }

    private func importScanned(_ code: String) {
        do {
            let entry = try appState.importFromQR(code)
            appState.hapticSuccess()
            onImported(entry)
            dismiss()
        } catch {
            errorMessage = error.localizedDescription
        }
    }
}

private struct QrViewfinderOverlay: View {
    var body: some View {
        VStack {
            Spacer()
            ViewfinderCorners()
                .stroke(Color.white, style: StrokeStyle(lineWidth: 3.5, lineCap: .round, lineJoin: .round))
                .frame(width: 196, height: 196)
                .shadow(color: .black.opacity(0.45), radius: 4)
            Spacer()
            Text("Align X4 Pro QR code inside frame")
                .font(.caption.weight(.semibold))
                .foregroundStyle(.white)
                .padding(.horizontal, 12)
                .padding(.vertical, 6)
                .background(.black.opacity(0.55), in: Capsule())
                .padding(.bottom, 14)
        }
    }
}

private struct ViewfinderCorners: Shape {
    func path(in rect: CGRect) -> Path {
        let len: CGFloat = 28
        var p = Path()
        // Top-left
        p.move(to: CGPoint(x: rect.minX, y: rect.minY + len))
        p.addLine(to: CGPoint(x: rect.minX, y: rect.minY))
        p.addLine(to: CGPoint(x: rect.minX + len, y: rect.minY))
        // Top-right
        p.move(to: CGPoint(x: rect.maxX - len, y: rect.minY))
        p.addLine(to: CGPoint(x: rect.maxX, y: rect.minY))
        p.addLine(to: CGPoint(x: rect.maxX, y: rect.minY + len))
        // Bottom-right
        p.move(to: CGPoint(x: rect.maxX, y: rect.maxY - len))
        p.addLine(to: CGPoint(x: rect.maxX, y: rect.maxY))
        p.addLine(to: CGPoint(x: rect.maxX - len, y: rect.maxY))
        // Bottom-left
        p.move(to: CGPoint(x: rect.minX + len, y: rect.maxY))
        p.addLine(to: CGPoint(x: rect.minX, y: rect.maxY))
        p.addLine(to: CGPoint(x: rect.minX, y: rect.maxY - len))
        return p
    }
}

#if os(iOS) && !targetEnvironment(simulator)
private struct CameraQrPreview: UIViewControllerRepresentable {
    let onCode: (String) -> Void

    func makeUIViewController(context: Context) -> QrScannerViewController {
        let vc = QrScannerViewController()
        vc.onCode = onCode
        return vc
    }

    func updateUIViewController(_ uiViewController: QrScannerViewController, context: Context) {}
}

private final class QrScannerViewController: UIViewController, AVCaptureMetadataOutputObjectsDelegate {
    var onCode: ((String) -> Void)?
    private let session = AVCaptureSession()
    private var previewLayer: AVCaptureVideoPreviewLayer?
    private var didDeliver = false

    override func viewDidLoad() {
        super.viewDidLoad()
        view.backgroundColor = .black
        guard let device = AVCaptureDevice.default(for: .video),
              let input = try? AVCaptureDeviceInput(device: device),
              session.canAddInput(input) else { return }
        session.addInput(input)

        let output = AVCaptureMetadataOutput()
        guard session.canAddOutput(output) else { return }
        session.addOutput(output)
        output.setMetadataObjectsDelegate(self, queue: .main)
        output.metadataObjectTypes = [.qr]

        let layer = AVCaptureVideoPreviewLayer(session: session)
        layer.videoGravity = .resizeAspectFill
        layer.frame = view.bounds
        view.layer.addSublayer(layer)
        previewLayer = layer

        nonisolated(unsafe) let captureSession = session
        DispatchQueue.global(qos: .userInitiated).async {
            captureSession.startRunning()
        }
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        previewLayer?.frame = view.bounds
    }

    override func viewWillDisappear(_ animated: Bool) {
        super.viewWillDisappear(animated)
        if session.isRunning {
            nonisolated(unsafe) let captureSession = session
            DispatchQueue.global(qos: .userInitiated).async {
                captureSession.stopRunning()
            }
        }
    }

    nonisolated func metadataOutput(
        _ output: AVCaptureMetadataOutput,
        didOutput metadataObjects: [AVMetadataObject],
        from connection: AVCaptureConnection
    ) {
        let text = (metadataObjects.first as? AVMetadataMachineReadableCodeObject)?.stringValue
        guard let text else { return }
        MainActor.assumeIsolated {
            guard !didDeliver else { return }
            didDeliver = true
            nonisolated(unsafe) let captureSession = session
            DispatchQueue.global(qos: .userInitiated).async {
                captureSession.stopRunning()
            }
            onCode?(text)
        }
    }
}
#endif
