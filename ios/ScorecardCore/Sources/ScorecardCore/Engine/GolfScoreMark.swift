/// The outlines drawn around a hole score (CONTRACTS-V2 §5.1): one circle per stroke under par,
/// one square per stroke over, four meaning four or more.
public struct GolfScoreMark: Equatable, Sendable {
    public enum Shape: Equatable, Sendable {
        case plain, circle, square
    }

    public static let maxOutlines = 4

    public let shape: Shape
    public let count: Int

    public init(gross: Int, par: Int?) {
        let difference = Self.difference(gross: gross, par: par) ?? 0
        shape = difference < 0 ? .circle : difference > 0 ? .square : .plain
        count = min(abs(difference), Self.maxOutlines)
    }

    /// The score as VoiceOver reads it, for example "6, double bogey".
    public static func spokenScore(gross: Int, par: Int?) -> String {
        guard let difference = difference(gross: gross, par: par) else { return "\(gross)" }
        return "\(gross), \(name(for: difference))"
    }

    private static func difference(gross: Int, par: Int?) -> Int? {
        guard let par, (3...6).contains(par) else { return nil }
        return gross - par
    }

    private static func name(for difference: Int) -> String {
        switch difference {
        case ...(-5): return "\(-difference) under par"
        case -4: return "condor"
        case -3: return "albatross"
        case -2: return "eagle"
        case -1: return "birdie"
        case 0: return "par"
        case 1: return "bogey"
        case 2: return "double bogey"
        case 3: return "triple bogey"
        case 4: return "quadruple bogey"
        default: return "\(difference) over par"
        }
    }
}
