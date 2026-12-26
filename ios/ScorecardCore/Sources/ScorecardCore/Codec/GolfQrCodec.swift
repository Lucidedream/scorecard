import Foundation

public enum GolfQrError: Error, LocalizedError, Equatable, Sendable {
    case invalidLink
    case invalidBase64
    case truncated
    case unsupportedVersion(Int)
    case invalidData(String)
    case payloadTooLarge

    public var errorDescription: String? {
        switch self {
        case .invalidLink: return "Not a valid Scorecard QR link"
        case .invalidBase64: return "Malformed QR payload encoding"
        case .truncated: return "QR payload is truncated"
        case .unsupportedVersion(let v): return "Unsupported QR format version \(v)"
        case .invalidData(let msg): return "Invalid QR payload: \(msg)"
        case .payloadTooLarge: return "Round exceeds QR link capacity"
        }
    }
}

/// Bit-exact Format 1 & 2 QR codec matching `src/golf/GolfQrPayload.cpp` and `site/r/index.html`.
public enum GolfQrCodec {
    public static let baseURL = "https://lucidedream.github.io/scorecard/r/#"
    public static let maxBinaryCapacity = 468
    public static let maxLinkLength = 666

    public static func decode(linkOrFragment: String) throws -> GolfRound {
        let trimmed = linkOrFragment.trimmingCharacters(in: .whitespacesAndNewlines)
        let fragment: String
        if let hashIndex = trimmed.firstIndex(of: "#") {
            fragment = String(trimmed[trimmed.index(after: hashIndex)...])
        } else {
            fragment = trimmed
        }
        guard !fragment.isEmpty, fragment.count <= 624, fragment.count % 4 != 1 else {
            throw GolfQrError.invalidLink
        }
        guard let bytes = decodeBase64URL(fragment) else {
            throw GolfQrError.invalidBase64
        }

        var reader = BitReader(bytes: bytes)
        let version = try reader.byte()
        guard version == 1 || version == 2 else {
            throw GolfQrError.unsupportedVersion(version)
        }
        let flags = try reader.byte()
        if (flags & (version == 1 ? 0xE0 : 0xC0)) != 0 {
            throw GolfQrError.invalidData("flags")
        }
        let hasSi = (flags & 1) != 0
        let hasYards = version == 2 && (flags & 32) != 0

        let dateLo = try reader.byte()
        let dateHi = try reader.byte()
        let dateYmd = UInt16(dateLo | (dateHi << 8))
        let holeCount = try reader.byte()
        let playerCount = try reader.byte()
        guard (holeCount == 9 || holeCount == 18), playerCount >= 1, playerCount <= GolfLimits.maxPlayers else {
            throw GolfQrError.invalidData("size")
        }
        let nine0 = UInt8(try reader.byte())
        let nine1 = UInt8(try reader.byte())
        for n in [nine0, nine1] where n > 3 && n != GolfLimits.noNine {
            throw GolfQrError.invalidData("nines")
        }

        let courseName = try reader.text(maxLength: 39)
        var nineNames: [String] = []
        for _ in 0..<(holeCount / 9) {
            nineNames.append(try reader.text(maxLength: 11))
        }

        var teeNames: [String] = []
        if version == 2 {
            let teeCount = try reader.byte()
            guard teeCount >= 1, teeCount <= playerCount else {
                throw GolfQrError.invalidData("tees")
            }
            for _ in 0..<teeCount {
                let teeName = try reader.text(maxLength: 11)
                guard !teeName.isEmpty, !teeNames.contains(teeName) else {
                    throw GolfQrError.invalidData("tee name")
                }
                teeNames.append(teeName)
            }
        }

        struct DecodedPlayerMeta {
            let slot: Int
            let name: String
            let tee: String
            let teeRef: Int
        }
        var activePlayers: [DecodedPlayerMeta] = []
        for idx in 0..<playerCount {
            let slot = try reader.byte()
            let name = try reader.text(maxLength: 23)
            let tee: String
            let teeRef: Int
            if version == 1 {
                tee = try reader.text(maxLength: 11)
                teeRef = 0
            } else {
                teeRef = try reader.byte()
                guard teeRef < teeNames.count else { throw GolfQrError.invalidData("teeRef") }
                tee = teeNames[teeRef]
            }
            guard slot < GolfLimits.maxPlayers,
                  idx == 0 || slot > activePlayers[idx - 1].slot,
                  !tee.isEmpty else {
                throw GolfQrError.invalidData("player slot")
            }
            activePlayers.append(DecodedPlayerMeta(slot: slot, name: name, tee: tee, teeRef: teeRef))
        }

        var par: [Int] = []
        for _ in 0..<holeCount {
            let p = try reader.count()
            guard p == 0 || (p >= 3 && p <= 6) else { throw GolfQrError.invalidData("par") }
            par.append(p)
        }
        var si: [Int] = []
        for _ in 0..<holeCount {
            let value = hasSi ? try reader.count() : 0
            guard value <= 18 else { throw GolfQrError.invalidData("si") }
            si.append(value)
        }

        var players = (0..<GolfLimits.maxPlayers).map {
            GolfPlayer(name: GolfLimits.defaultPlayerNames[$0], tee: "", holeCount: holeCount)
        }
        for meta in activePlayers {
            var player = GolfPlayer(name: meta.name, tee: meta.tee, holeCount: holeCount)
            for hole in 0..<holeCount {
                let in100 = try reader.count()
                let out100 = try reader.count()
                let putts = try reader.count()
                let hazards = try reader.count()
                let obs = try reader.count()
                let marks = try reader.nibble()
                guard (marks & 8) == 0, (marks & 3) != 3, hazards + obs <= GolfLimits.maxPenaltiesPerHole else {
                    throw GolfQrError.invalidData("marks")
                }
                player.score.in100[hole] = in100
                player.score.out100[hole] = out100
                player.score.putts[hole] = putts
                var events: [GolfPenaltyEvent] = []
                for _ in 0..<hazards {
                    events.append(GolfPenaltyEvent(field: .out100, kind: .hazard))
                }
                for _ in 0..<obs {
                    events.append(GolfPenaltyEvent(field: .out100, kind: .ob))
                }
                player.score.penalties[hole] = events
                player.score.fairways[hole] = GolfFairwayState(rawValue: UInt8(marks & 3)) ?? .none
                player.score.bunkers[hole] = (marks & 4) != 0
            }
            players[meta.slot] = player
        }

        if hasYards {
            var teeYards: [[Int]] = []
            for _ in 0..<teeNames.count {
                var yards: [Int] = []
                for _ in 0..<holeCount {
                    yards.append(try reader.bits(10))
                }
                teeYards.append(yards)
            }
            for meta in activePlayers {
                players[meta.slot].yards = teeYards[meta.teeRef]
            }
        }

        if reader.position % 8 != 0 {
            let pad = try reader.bits(8 - (reader.position % 8))
            guard pad == 0 else { throw GolfQrError.invalidData("padding") }
        }
        guard reader.position == bytes.count * 8 else {
            throw GolfQrError.invalidData("trailing bytes")
        }

        return GolfRound(
            courseName: courseName,
            dateYmd: dateYmd,
            holeCount: holeCount,
            currentHole: 0,
            currentPlayer: activePlayers[0].slot,
            nines: [nine0, nine1],
            nineNames: nineNames,
            par: par,
            si: si,
            hasSi: hasSi,
            players: players
        )
    }

    public static func encodeFormat2(_ round: GolfRound, archived: Bool = true) throws -> String {
        let enabledSlots = round.enabledPlayerSlots
        guard (round.holeCount == 9 || round.holeCount == 18), !enabledSlots.isEmpty else {
            throw GolfQrError.invalidData("round size")
        }

        var teeSlots: [Int] = []
        var teeRefs = Array(repeating: 0, count: GolfLimits.maxPlayers)
        var yardsFit = true
        for slot in enabledSlots {
            let p = round.players[slot]
            if let existing = teeSlots.firstIndex(where: { round.players[$0].tee == p.tee }) {
                teeRefs[slot] = existing
            } else {
                teeRefs[slot] = teeSlots.count
                teeSlots.append(slot)
            }
            let canonical = round.players[teeSlots[teeRefs[slot]]].yards
            for h in 0..<round.holeCount {
                if p.yards[h] > 1023 || p.yards[h] != canonical[h] {
                    yardsFit = false
                }
            }
        }

        for withYards in (yardsFit ? [true, false] : [false]) {
            var writer = BitWriter(capacity: maxBinaryCapacity)
            writer.byte(2)
            let flags = (round.hasSi ? 1 : 0) | (archived ? 2 : 0) | 4 | 8 | (withYards ? 32 : 0)
            writer.byte(flags)
            writer.byte(Int(round.dateYmd & 0xFF))
            writer.byte(Int(round.dateYmd >> 8))
            writer.byte(round.holeCount)
            writer.byte(enabledSlots.count)
            writer.byte(Int(round.nines[0]))
            writer.byte(Int(round.nines[1]))
            writer.text(round.courseName, maxLength: 39)
            for n in 0..<(round.holeCount / 9) {
                let nineName = n < round.nineNames.count ? round.nineNames[n] : ""
                writer.text(nineName, maxLength: 11)
            }
            writer.byte(teeSlots.count)
            for slot in teeSlots {
                writer.text(round.players[slot].tee, maxLength: 11)
            }
            for slot in enabledSlots {
                writer.byte(slot)
                writer.text(round.players[slot].name, maxLength: 23)
                writer.byte(teeRefs[slot])
            }
            for h in 0..<round.holeCount { writer.count(round.par[h]) }
            if round.hasSi {
                for h in 0..<round.holeCount { writer.count(round.si[h]) }
            }
            for slot in enabledSlots {
                let s = round.players[slot].score
                for h in 0..<round.holeCount {
                    writer.count(s.in100[h])
                    writer.count(s.out100[h])
                    writer.count(s.putts[h])
                    writer.count(s.hazards(hole: h))
                    writer.count(s.obs(hole: h))
                    let marks = Int(s.fairways[h].rawValue) | (s.bunkers[h] ? 4 : 0)
                    writer.nibble(marks)
                }
            }
            if withYards {
                for slot in teeSlots {
                    for h in 0..<round.holeCount {
                        writer.bits(round.players[slot].yards[h], length: 10)
                    }
                }
            }
            if writer.ok {
                let encoded = encodeBase64URL(writer.bytes())
                let link = baseURL + encoded
                if link.count <= maxLinkLength {
                    return link
                }
            }
        }
        throw GolfQrError.payloadTooLarge
    }

    private struct BitReader {
        let bytes: [UInt8]
        var position = 0

        mutating func bits(_ count: Int) throws -> Int {
            var value = 0
            for _ in 0..<count {
                guard position < bytes.count * 8 else { throw GolfQrError.truncated }
                let bit = Int((bytes[position >> 3] >> (7 - (position & 7))) & 1)
                value = (value << 1) | bit
                position += 1
            }
            return value
        }

        mutating func nibble() throws -> Int { try bits(4) }
        mutating func byte() throws -> Int { try bits(8) }

        mutating func count() throws -> Int {
            let n = try nibble()
            if n != 15 { return n }
            let b = try byte()
            guard b >= 15 else { throw GolfQrError.invalidData("escape count") }
            return b
        }

        mutating func text(maxLength: Int) throws -> String {
            let len = try byte()
            guard len <= maxLength else { throw GolfQrError.invalidData("text length") }
            var raw: [UInt8] = []
            raw.reserveCapacity(len)
            for _ in 0..<len {
                raw.append(UInt8(try byte()))
            }
            guard let string = String(bytes: raw, encoding: .utf8) else {
                throw GolfQrError.invalidData("utf8")
            }
            return string
        }
    }

    private struct BitWriter {
        var buffer: [UInt8]
        let capacity: Int
        var position = 0
        var ok = true

        init(capacity: Int) {
            self.capacity = capacity
            self.buffer = Array(repeating: 0, count: capacity)
        }

        mutating func bits(_ value: Int, length: Int) {
            for bit in stride(from: length - 1, through: 0, by: -1) {
                if position / 8 >= capacity {
                    ok = false
                    return
                }
                if position % 8 == 0 { buffer[position / 8] = 0 }
                let v = UInt8((value >> bit) & 1)
                buffer[position / 8] |= v << (7 - (position % 8))
                position += 1
            }
        }

        mutating func nibble(_ value: Int) { bits(value, length: 4) }
        mutating func byte(_ value: Int) { bits(value, length: 8) }

        mutating func count(_ value: Int) {
            nibble(value < 15 ? value : 15)
            if value >= 15 { byte(value) }
        }

        mutating func text(_ value: String, maxLength: Int) {
            let utf8 = Array(value.utf8.prefix(maxLength))
            byte(utf8.count)
            for b in utf8 { byte(Int(b)) }
        }

        func bytes() -> [UInt8] {
            let count = (position + 7) / 8
            return Array(buffer.prefix(count))
        }
    }

    private static func decodeBase64URL(_ string: String) -> [UInt8]? {
        var b64 = string.replacingOccurrences(of: "-", with: "+").replacingOccurrences(of: "_", with: "/")
        let rem = b64.count % 4
        if rem > 0 { b64 += String(repeating: "=", count: 4 - rem) }
        guard let data = Data(base64Encoded: b64) else { return nil }
        return Array(data)
    }

    private static func encodeBase64URL(_ bytes: [UInt8]) -> String {
        Data(bytes).base64EncodedString()
            .replacingOccurrences(of: "+", with: "-")
            .replacingOccurrences(of: "/", with: "_")
            .replacingOccurrences(of: "=", with: "")
    }
}
