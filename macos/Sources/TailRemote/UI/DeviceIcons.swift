import AppKit

// Line icons drawn from 16x16 shapes (top-left origin), shared with android/assets/launcher.js and
// windows/panel/PanelPeerEdit.cpp so every platform shows the same set.

enum IconShape {
    case rect(CGFloat, CGFloat, CGFloat, CGFloat, radius: CGFloat, filled: Bool = true)
    case path(String, filled: Bool = false)

    var isFilled: Bool {
        switch self {
        case .rect(_, _, _, _, _, let filled): return filled
        case .path(_, let filled): return filled
        }
    }

    var cgPath: CGPath {
        switch self {
        case .rect(let x, let y, let width, let height, let radius, _):
            return CGPath(
                roundedRect: CGRect(x: x, y: y, width: width, height: height),
                cornerWidth: radius,
                cornerHeight: radius,
                transform: nil
            )
        case .path(let data, _):
            return SVGPath.cgPath(data)
        }
    }
}

/// The 11 device icons a user can pick; raw values match the other platforms.
enum DeviceIcon: String, CaseIterable, Sendable {
    case desktop, laptop, gaming, server, terminal, home, work, tv, cloud, phone, studio

    /// Icon used while the user has not picked one.
    static func automatic(deviceType: String?) -> DeviceIcon {
        deviceType == "desktop" ? .desktop : .laptop
    }

    var symbolName: String { LineIcon.prefix + rawValue }

    var shapes: [IconShape] {
        switch self {
        case .desktop:
            return [.rect(1.75, 2.5, 12.5, 8.5, radius: 2), .path("M5.5 13.75h5M8 11v2.75")]
        case .laptop:
            return [.rect(2.75, 3, 10.5, 7.5, radius: 1.75), .path("M1.5 12.75h13")]
        case .gaming:
            return [
                .path(
                    "M3.5 5.25h9a2.5 2.5 0 0 1 2.4 3.2l-.7 2.6a1.75 1.75 0 0 1-3.1.6l-1-1.3H5.9l-1 1.3a1.75 1.75 0 0 1-3.1-.6l-.7-2.6a2.5 2.5 0 0 1 2.4-3.2Z",
                    filled: true
                ),
                .path("M5.25 7.75v2M4.25 8.75h2M10.75 8h.01M12 9.25h.01")
            ]
        case .server:
            return [
                .rect(2.25, 2.25, 11.5, 4.75, radius: 1.5),
                .rect(2.25, 9, 11.5, 4.75, radius: 1.5),
                .path("M4.75 4.6h.01M4.75 11.4h.01M8.5 4.6h2.75M8.5 11.4h2.75")
            ]
        case .terminal:
            return [.rect(1.75, 2.5, 12.5, 11, radius: 2), .path("M4.5 6.25 6.75 8 4.5 9.75M8 10h3.25")]
        case .home:
            return [
                .path("M2.5 7.5 8 2.75 13.5 7.5v5a1.5 1.5 0 0 1-1.5 1.5H4a1.5 1.5 0 0 1-1.5-1.5Z", filled: true),
                .path("M6.5 14v-3.5h3V14")
            ]
        case .work:
            return [
                .rect(2, 5, 12, 8.5, radius: 2),
                .path("M5.75 5V3.75A1.25 1.25 0 0 1 7 2.5h2a1.25 1.25 0 0 1 1.25 1.25V5M2 9h12")
            ]
        case .tv:
            return [.rect(1.5, 3.25, 13, 8.75, radius: 2), .path("M5 14h6")]
        case .cloud:
            return [
                .path(
                    "M4.75 12.75h7a2.5 2.5 0 0 0 .4-4.97 3.75 3.75 0 0 0-7.2-.93A2.75 2.75 0 0 0 4.75 12.75Z",
                    filled: true
                )
            ]
        case .phone:
            return [.rect(4.25, 1.75, 7.5, 12.5, radius: 1.8), .path("M7 11.75h2")]
        case .studio:
            return [.rect(2, 2.75, 12, 10.5, radius: 2), .path("M6.75 6.25 10.5 8l-3.75 1.75Z")]
        }
    }
}

/// Action and chrome icons in the same style.
enum HubGlyph: String, CaseIterable {
    case logo, network, link, edit, power, download, signIn, picture, check, rotate, arrowUpRight, more

    var symbolName: String { LineIcon.prefix + rawValue }

    var shapes: [IconShape] {
        switch self {
        case .logo:
            return [.rect(1.8, 2.9, 12.4, 8.2, radius: 1.6, filled: false), .path("M8 11.3v2.3M4.6 13.6h6.8")]
        case .network:
            return [
                .path("M8 5.8v2.45M3.45 10.35v-2.1h9.1v2.1"),
                .rect(5.9, 2.05, 4.2, 3.7, radius: 1.2),
                .rect(1.35, 10.35, 4.2, 3.7, radius: 1.2),
                .rect(10.45, 10.35, 4.2, 3.7, radius: 1.2)
            ]
        case .link:
            return [
                .path("M6.5 9.5l3-3M7.5 4.75l1-1a2.65 2.65 0 0 1 3.75 3.75l-1 1M8.5 11.25l-1 1a2.65 2.65 0 0 1-3.75-3.75l1-1")
            ]
        case .edit:
            return [.path("M10.1 3.15l2.75 2.75L6.25 12.5H3.5V9.75Z", filled: true), .path("M8.6 4.65l2.75 2.75")]
        case .power:
            return [.path("M8 2v5.25M4.9 4.1a5 5 0 1 0 6.2 0")]
        case .download:
            return [.path("M8 2.5v7.5M4.75 7L8 10.25 11.25 7M3 13.25h10")]
        case .signIn:
            return [
                .path("M9.75 2.5h2.25a1.5 1.5 0 0 1 1.5 1.5v8a1.5 1.5 0 0 1-1.5 1.5H9.75M2.5 8h7M6.75 5.25L9.5 8l-2.75 2.75")
            ]
        case .picture:
            return [.rect(2.5, 2.5, 11, 11, radius: 1.75), .path("M2.75 11.25L6 8l2.5 2.5l1.75-1.75l3 3M6 5.75h.01")]
        case .check:
            return [.path("M3.4 8.3L6.8 11.6L13 4.6")]
        case .rotate:
            return [.path("M11.98 11.34A5.2 5.2 0 1 1 11.98 4.66M9.29 4.42L11.98 4.66L12.22 1.97")]
        case .arrowUpRight:
            return [.path("M4.8 11.2L11.2 4.8M6 4.8h5.2v5.2")]
        case .more:
            return [.path("M8 3h.01M8 8h.01M8 13h.01")]
        }
    }

    var strokeWidth: CGFloat {
        switch self {
        case .more: return 3.2
        case .check: return 1.75
        default: return LineIcon.strokeWidth
        }
    }
}

enum LineIcon {
    /// Names with this prefix resolve to a line icon in `HubTheme.symbolImage`, all others to SF Symbols.
    static let prefix = "tr."
    static let strokeWidth: CGFloat = 1.35
    private static let fillAlpha: CGFloat = 0.24

    static func image(named name: String, size: CGFloat) -> NSImage? {
        guard name.hasPrefix(prefix) else { return nil }
        let key = String(name.dropFirst(prefix.count))
        if let icon = DeviceIcon(rawValue: key) {
            return image(shapes: icon.shapes, strokeWidth: strokeWidth, size: size)
        }
        if let glyph = HubGlyph(rawValue: key) {
            return image(shapes: glyph.shapes, strokeWidth: glyph.strokeWidth, size: size)
        }
        return nil
    }

    /// Template image, so AppKit tints it for buttons, tiles, and highlighted menu items.
    private static func image(shapes: [IconShape], strokeWidth: CGFloat, size: CGFloat) -> NSImage {
        let paths = shapes.map { (path: $0.cgPath, filled: $0.isFilled) }
        let image = NSImage(size: NSSize(width: size, height: size), flipped: true) { rect in
            guard let ctx = NSGraphicsContext.current?.cgContext else { return false }
            ctx.scaleBy(x: rect.width / 16, y: rect.height / 16)
            ctx.setLineCap(.round)
            ctx.setLineJoin(.round)
            ctx.setLineWidth(strokeWidth)
            ctx.setStrokeColor(CGColor(gray: 0, alpha: 1))
            ctx.setFillColor(CGColor(gray: 0, alpha: fillAlpha))
            for item in paths {
                if item.filled {
                    ctx.addPath(item.path)
                    ctx.fillPath()
                }
                ctx.addPath(item.path)
                ctx.strokePath()
            }
            return true
        }
        image.isTemplate = true
        return image
    }
}

/// Minimal SVG path reader for the commands used above: M L H V A Z, absolute and relative, circular arcs only.
enum SVGPath {
    static func cgPath(_ data: String) -> CGPath {
        let path = CGMutablePath()
        let bytes = Array(data.utf8)
        var index = 0
        var at = CGPoint.zero
        var start = CGPoint.zero

        func isDigit(_ byte: UInt8) -> Bool { byte >= 48 && byte <= 57 }
        func skipSeparators() {
            while index < bytes.count, bytes[index] == 32 || bytes[index] == 44 { index += 1 }
        }
        func hasNumber() -> Bool {
            skipSeparators()
            guard index < bytes.count else { return false }
            return bytes[index] == 45 || bytes[index] == 46 || isDigit(bytes[index])
        }
        func number() -> CGFloat {
            skipSeparators()
            let first = index
            var seenDot = false
            if index < bytes.count, bytes[index] == 45 { index += 1 }
            while index < bytes.count {
                if bytes[index] == 46, !seenDot {
                    seenDot = true
                } else if !isDigit(bytes[index]) {
                    break
                }
                index += 1
            }
            return CGFloat(Double(String(decoding: bytes[first..<index], as: UTF8.self)) ?? 0)
        }

        while index < bytes.count {
            let command = bytes[index]
            index += 1
            let relative = command >= 97
            switch relative ? command - 32 : command {
            case 77: // M; further pairs are implicit lines
                var isFirst = true
                while hasNumber() {
                    let base = relative ? at : .zero
                    at = CGPoint(x: base.x + number(), y: base.y + number())
                    if isFirst {
                        path.move(to: at)
                        start = at
                        isFirst = false
                    } else {
                        path.addLine(to: at)
                    }
                }
            case 76: // L
                while hasNumber() {
                    let base = relative ? at : .zero
                    at = CGPoint(x: base.x + number(), y: base.y + number())
                    path.addLine(to: at)
                }
            case 72: // H
                while hasNumber() {
                    at.x = (relative ? at.x : 0) + number()
                    path.addLine(to: at)
                }
            case 86: // V
                while hasNumber() {
                    at.y = (relative ? at.y : 0) + number()
                    path.addLine(to: at)
                }
            case 65: // A
                while hasNumber() {
                    let radius = number()
                    _ = number() // ry equals rx in this icon set
                    _ = number() // rotation has no effect on a circle
                    let large = number() != 0
                    let sweep = number() != 0
                    let base = relative ? at : .zero
                    let end = CGPoint(x: base.x + number(), y: base.y + number())
                    addArc(to: path, from: at, to: end, radius: radius, large: large, sweep: sweep)
                    at = end
                }
            case 90: // Z
                path.closeSubpath()
                at = start
            default:
                break
            }
        }
        return path
    }

    private static func addArc(
        to path: CGMutablePath,
        from p0: CGPoint,
        to p1: CGPoint,
        radius: CGFloat,
        large: Bool,
        sweep: Bool
    ) {
        let dx = (p0.x - p1.x) / 2
        let dy = (p0.y - p1.y) / 2
        let half = (dx * dx + dy * dy).squareRoot()
        guard half > 0 else { return }
        let r = max(radius, half)
        let distance = max(0, r * r - half * half).squareRoot() / half
        let factor = large == sweep ? -distance : distance
        let center = CGPoint(x: (p0.x + p1.x) / 2 + factor * dy, y: (p0.y + p1.y) / 2 - factor * dx)
        path.addArc(
            center: center,
            radius: r,
            startAngle: atan2(p0.y - center.y, p0.x - center.x),
            endAngle: atan2(p1.y - center.y, p1.x - center.x),
            clockwise: !sweep
        )
    }
}
