import AppKit

// MARK: - Appearance & Theme Helpers

enum HubTheme {
    static let windowWidth: CGFloat = 520
    static let initialHeight: CGFloat = 420
    static let minHeight: CGFloat = 400
    static let maxAutoHeight: CGFloat = 680
    static let maxManualHeight: CGFloat = 680
    static let titlebarHeight: CGFloat = 48

    static let cardRadius: CGFloat = 16
    static let controlRadius: CGFloat = 10
    static let smallRadius: CGFloat = 6
    static let controlHeight: CGFloat = 34
    static let bodyInset: CGFloat = 20
    static let cardInset: CGFloat = 16
    static let rowHeight: CGFloat = 60
    /// Half the 6pt gap around and between row hover surfaces.
    static let rowInset: CGFloat = 3

    // Design tokens (DESIGN.md): neutral surfaces; the accent only marks what is selected or connected.
    static let bg = token(light: 0xF6F6F8, dark: 0x0E0E0F)
    static let card = token(light: 0xFFFFFF, dark: 0x1A1A1C)
    static let s2 = token(light: 0xECEEF3, dark: 0x27272A)
    static let s3 = token(light: 0xE0E2E8, dark: 0x343438)
    static let rowHover = token(light: 0xF4F5F8, dark: 0x27272A)
    static let segmentTrack = token(light: 0xECEEF3, dark: 0x1A1A1C)
    static let segmentSelected = token(light: 0xFFFFFF, dark: 0x343438)
    static let toggleOff = token(light: 0xDADCE2, dark: 0x27272A)
    static let text = token(light: 0x141416, dark: 0xF1F1F2)
    static let muted = token(light: 0x6E7078, dark: 0x96969C)
    static let good = token(light: 0x46484E, dark: 0xB5B5B8)
    static let accent = token(light: 0x4076CC, dark: 0x8FB4E8)
    static let accentHover = token(light: 0x3468BC, dark: 0xA4C4F0)
    static let accentText = token(light: 0xFFFFFF, dark: 0x101113)
    static let danger = token(light: 0xE5686A, dark: 0xE5686A)
    static let warn = token(light: 0xCC8228, dark: 0xE0B46A)
    /// Text colour at reduced strength for the title bar status; keeps AAA contrast on the window background.
    static let quietText = token(light: 0x141416, dark: 0xF1F1F2, lightAlpha: 0.78, darkAlpha: 0.74)
    /// Looks like `muted` on a card.
    static let inactiveDot = token(light: 0x141416, dark: 0xF1F1F2, lightAlpha: 0.62, darkAlpha: 0.58)

    private static func token(
        light: UInt32,
        dark: UInt32,
        lightAlpha: CGFloat = 1,
        darkAlpha: CGFloat = 1
    ) -> NSColor {
        func rgb(_ hex: UInt32, _ alpha: CGFloat) -> NSColor {
            NSColor(
                srgbRed: CGFloat((hex >> 16) & 0xFF) / 255,
                green: CGFloat((hex >> 8) & 0xFF) / 255,
                blue: CGFloat(hex & 0xFF) / 255,
                alpha: alpha
            )
        }
        let lightColor = rgb(light, lightAlpha)
        let darkColor = rgb(dark, darkAlpha)
        return NSColor(name: nil) { isDark($0) ? darkColor : lightColor }
    }

    static var reduceMotion: Bool { NSWorkspace.shared.accessibilityDisplayShouldReduceMotion }

    static func isDark(_ appearance: NSAppearance) -> Bool {
        appearance.bestMatch(from: [.darkAqua, .aqua]) == .darkAqua
    }

    static func makeLabel(
        _ text: String = "",
        size: CGFloat,
        weight: NSFont.Weight = .regular,
        monospaced: Bool = false,
        color: NSColor = HubTheme.text,
        singleLine: Bool = true
    ) -> NSTextField {
        let label = NSTextField(labelWithString: text)
        label.font = monospaced
            ? NSFont.monospacedSystemFont(ofSize: size, weight: weight)
            : NSFont.systemFont(ofSize: size, weight: weight)
        label.textColor = color
        label.isEditable = false
        label.isSelectable = false
        label.isBezeled = false
        label.drawsBackground = false
        label.translatesAutoresizingMaskIntoConstraints = false
        if singleLine {
            label.maximumNumberOfLines = 1
            label.lineBreakMode = .byTruncatingTail
            label.cell?.usesSingleLineMode = true
            label.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        } else {
            label.maximumNumberOfLines = 0
            label.lineBreakMode = .byWordWrapping
            label.cell?.wraps = true
        }
        return label
    }

    /// Names starting with `LineIcon.prefix` give our own line icons, all others SF Symbols.
    static func symbolImage(
        _ name: String,
        size: CGFloat,
        weight: NSFont.Weight = .regular
    ) -> NSImage? {
        if name.hasPrefix(LineIcon.prefix) {
            // Line icons keep a small margin inside their box, so they need a larger one to match SF Symbols.
            return LineIcon.image(named: name, size: (size * 1.2).rounded())
        }
        let config = NSImage.SymbolConfiguration(pointSize: size, weight: weight)
        return NSImage(systemSymbolName: name, accessibilityDescription: nil)?
            .withSymbolConfiguration(config)
    }

    @MainActor
    static func makeSymbolView(
        _ name: String,
        size: CGFloat,
        weight: NSFont.Weight = .regular,
        tint: NSColor
    ) -> NSImageView {
        let iv = NSImageView()
        iv.translatesAutoresizingMaskIntoConstraints = false
        iv.image = symbolImage(name, size: size, weight: weight)
        iv.contentTintColor = tint
        return iv
    }

    private final class FullWidthStackView: NSStackView {
        private let trackedViews = NSHashTable<NSView>.weakObjects()
        private let pinnedConstraints = NSMapTable<NSView, NSArray>.weakToStrongObjects()

        private func pinFullWidth(_ view: NSView) {
            guard view.superview === self else { return }
            if let existing = pinnedConstraints.object(forKey: view) as? [NSLayoutConstraint] {
                if existing.allSatisfy(\.isActive) { return }
                NSLayoutConstraint.deactivate(existing)
            }
            let constraints = [
                view.leadingAnchor.constraint(equalTo: leadingAnchor),
                view.trailingAnchor.constraint(equalTo: trailingAnchor),
            ]
            NSLayoutConstraint.activate(constraints)
            pinnedConstraints.setObject(constraints as NSArray, forKey: view)
        }

        override func addArrangedSubview(_ view: NSView) {
            trackedViews.add(view)
            super.addArrangedSubview(view)
            pinFullWidth(view)
        }

        override func insertArrangedSubview(_ view: NSView, at index: Int) {
            trackedViews.add(view)
            super.insertArrangedSubview(view, at: index)
            pinFullWidth(view)
        }

        override func removeArrangedSubview(_ view: NSView) {
            trackedViews.remove(view)
            if let existing = pinnedConstraints.object(forKey: view) as? [NSLayoutConstraint] {
                NSLayoutConstraint.deactivate(existing)
                pinnedConstraints.removeObject(forKey: view)
            }
            super.removeArrangedSubview(view)
        }

        override func didAddSubview(_ subview: NSView) {
            super.didAddSubview(subview)
            if trackedViews.contains(subview) {
                pinFullWidth(subview)
            }
        }
    }

    static func makeStack(
        _ views: [NSView] = [],
        orientation: NSUserInterfaceLayoutOrientation,
        alignment: NSLayoutConstraint.Attribute,
        spacing: CGFloat = 0
    ) -> NSStackView {
        if orientation == .vertical && alignment == .width {
            let stack = FullWidthStackView()
            stack.orientation = .vertical
            stack.alignment = .leading
            stack.spacing = spacing
            stack.translatesAutoresizingMaskIntoConstraints = false
            for view in views {
                stack.addArrangedSubview(view)
            }
            return stack
        }
        let stack = NSStackView(views: views)
        stack.orientation = orientation
        stack.alignment = alignment
        stack.spacing = spacing
        stack.translatesAutoresizingMaskIntoConstraints = false
        return stack
    }

    static func makeSpacer(
        minWidth: CGFloat = 0,
        priority: NSLayoutConstraint.Priority = .defaultLow
    ) -> NSView {
        let spacer = NSView()
        spacer.translatesAutoresizingMaskIntoConstraints = false
        spacer.setContentHuggingPriority(priority, for: .horizontal)
        spacer.setContentCompressionResistancePriority(priority, for: .horizontal)
        if minWidth > 0 {
            spacer.widthAnchor.constraint(greaterThanOrEqualToConstant: minWidth).isActive = true
        }
        return spacer
    }

    @MainActor
    static func makeCard(cornerRadius: CGFloat = cardRadius) -> ThemedView {
        let card = ThemedView(style: .fill(HubTheme.card))
        card.layer?.cornerRadius = cornerRadius
        card.layer?.cornerCurve = .continuous
        return card
    }

    /// Checkbox graphic: neutral box, accent only on the check mark.
    static func checkboxImage(checked: Bool) -> NSImage {
        let box = NSRect(x: 0, y: 0, width: 15, height: 15)
        let image = NSImage(size: NSSize(width: 19, height: 15), flipped: true) { _ in
            (checked ? s3 : s2).setFill()
            NSBezierPath(roundedRect: box, xRadius: smallRadius, yRadius: smallRadius).fill()
            if checked {
                let mark = NSBezierPath()
                mark.move(to: NSPoint(x: 3.7, y: 7.8))
                mark.line(to: NSPoint(x: 6.5, y: 10.7))
                mark.line(to: NSPoint(x: 11.5, y: 4.6))
                mark.lineWidth = 1.7
                mark.lineCapStyle = .round
                mark.lineJoinStyle = .round
                accent.setStroke()
                mark.stroke()
            }
            return true
        }
        // Redraw every time so the colours follow the current appearance.
        image.cacheMode = .never
        return image
    }

    @MainActor
    static func makeDot(size: CGFloat, color: NSColor) -> ThemedView {
        let dot = ThemedView(style: .fill(color))
        dot.layer?.cornerRadius = size / 2
        dot.pinSize(width: size, height: size)
        return dot
    }
}

extension NSView {
    func pinEdges(
        to other: NSView,
        top: CGFloat = 0,
        leading: CGFloat = 0,
        bottom: CGFloat = 0,
        trailing: CGFloat = 0
    ) {
        NSLayoutConstraint.activate([
            leadingAnchor.constraint(equalTo: other.leadingAnchor, constant: leading),
            trailingAnchor.constraint(equalTo: other.trailingAnchor, constant: -trailing),
            topAnchor.constraint(equalTo: other.topAnchor, constant: top),
            bottomAnchor.constraint(equalTo: other.bottomAnchor, constant: -bottom)
        ])
    }

    func pinEdges(to other: NSView, horizontal: CGFloat, vertical: CGFloat) {
        pinEdges(to: other, top: vertical, leading: horizontal, bottom: vertical, trailing: horizontal)
    }

    func pinEdges(to other: NSView, inset: CGFloat) {
        pinEdges(to: other, top: inset, leading: inset, bottom: inset, trailing: inset)
    }

    func pinSize(width: CGFloat? = nil, height: CGFloat? = nil) {
        if let width {
            widthAnchor.constraint(equalToConstant: width).isActive = true
        }
        if let height {
            heightAnchor.constraint(equalToConstant: height).isActive = true
        }
    }

    func pinCenter(in other: NSView) {
        NSLayoutConstraint.activate([
            centerXAnchor.constraint(equalTo: other.centerXAnchor),
            centerYAnchor.constraint(equalTo: other.centerYAnchor)
        ])
    }
}

// MARK: - Pure-Swift Composite Hub Components

@MainActor
struct ShareTabButton {
    let control = HubActionControl()
    /// Connection state of this tab. Not shown: the title bar status covers it.
    let dot = HubTheme.makeDot(size: 6, color: HubTheme.text)
    private let label: NSTextField

    init(title: String, onSelect: @escaping () -> Void) {
        self.label = HubTheme.makeLabel(title, size: 12, weight: .medium, color: HubTheme.muted)
        label.setContentHuggingPriority(.required, for: .horizontal)
        label.setContentCompressionResistancePriority(.required, for: .horizontal)
        control.wantsLayer = true
        control.translatesAutoresizingMaskIntoConstraints = false
        control.customAccessibilityRole = .radioButton
        control.customAccessibilityLabel = title
        control.customAccessibilityValue = 0
        control.focusRingCornerRadius = HubTheme.smallRadius
        control.layer?.cornerRadius = HubTheme.smallRadius
        control.layer?.cornerCurve = .continuous
        control.tracksHover = true
        control.onClick = onSelect

        dot.isHidden = true
        control.addSubview(dot)
        dot.pinCenter(in: control)
        control.addSubview(label)
        label.pinCenter(in: control)
        control.pinSize(width: 86, height: 22)

        control.onAppearance = { ctrl, dark, hovering in
            let selected = (ctrl.customAccessibilityValue as? Int) == 1
            let hoverFill = dark ? HubTheme.s2 : HubTheme.s3
            ctrl.layer?.backgroundColor = (selected ? HubTheme.segmentSelected : (hovering ? hoverFill : .clear)).cgColor
        }
    }

    func update(selected: Bool, active: Bool) {
        control.customAccessibilityValue = selected ? 1 : 0
        label.font = NSFont.systemFont(ofSize: 12, weight: selected ? .semibold : .medium)
        label.textColor = selected ? HubTheme.text : HubTheme.muted
        dot.style = .fill(active ? HubTheme.text : HubTheme.inactiveDot)
        control.refreshAppearance()
    }
}

@MainActor
private struct PermissionRow {
    let view = NSView()
    private let iconName: String
    private let badge: IconBadge
    private let titleLabel = HubTheme.makeLabel("", size: 13, weight: .semibold)
    private let subtitleLabel = HubTheme.makeLabel("", size: 12, color: HubTheme.muted)
    private let grantedStack: NSStackView
    private let grantedText = HubTheme.makeLabel("", size: 12, weight: .medium, color: HubTheme.muted)
    private let grantButton = ModernButton(variant: .accent, title: AppLanguage.shared.t("perm.grant"))

    init(icon: String, onGrant: @escaping () -> Void) {
        self.iconName = icon
        self.badge = IconBadge(
            size: 34,
            cornerRadius: HubTheme.controlRadius,
            symbol: icon,
            symbolSize: 15,
            symbolWeight: .semibold,
            tone: .warning
        )

        let grantedIcon = HubTheme.makeSymbolView(HubGlyph.check.symbolName, size: 12, tint: HubTheme.accent)
        grantedText.setContentHuggingPriority(.required, for: .horizontal)
        grantedText.setContentCompressionResistancePriority(.required, for: .horizontal)
        self.grantedStack = HubTheme.makeStack([grantedIcon, grantedText], orientation: .horizontal, alignment: .centerY, spacing: 4)
        grantedStack.edgeInsets = NSEdgeInsets(top: 0, left: 6, bottom: 0, right: 6)

        view.translatesAutoresizingMaskIntoConstraints = false
        titleLabel.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        subtitleLabel.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        grantButton.onClick = onGrant

        let textStack = HubTheme.makeStack([titleLabel, subtitleLabel], orientation: .vertical, alignment: .leading, spacing: 1.5)
        let spacer = HubTheme.makeSpacer(minWidth: 8, priority: .init(1))
        let row = HubTheme.makeStack([badge.view, textStack, spacer, grantedStack, grantButton], orientation: .horizontal, alignment: .centerY, spacing: 12)
        view.addSubview(row)
        row.pinEdges(to: view)
    }

    func update(title: String, subtitle: String, granted: Bool, primaryCTA: Bool, grantedLabel: String, grantLabel: String) {
        badge.configure(symbol: iconName, tone: granted ? .muted : .warning)
        titleLabel.stringValue = title
        titleLabel.textColor = granted ? HubTheme.muted : HubTheme.text
        subtitleLabel.stringValue = subtitle
        grantedText.stringValue = grantedLabel
        grantButton.variant = primaryCTA ? .accent : .secondary
        grantButton.configure(title: grantLabel)
        grantedStack.isHidden = !granted
        grantButton.isHidden = granted
    }
}

@MainActor
struct PermissionsBanner {
    let view = HubTheme.makeCard()
    private let headerTitle = HubTheme.makeLabel("", size: 14, weight: .semibold)
    private let screenRow: PermissionRow
    private let accessRow: PermissionRow

    init(onRequestPermission: @escaping (String) -> Void) {
        self.screenRow = PermissionRow(icon: "record.circle") { onRequestPermission("screen") }
        self.accessRow = PermissionRow(icon: "cursorarrow.click.2") { onRequestPermission("control") }

        let mainStack = HubTheme.makeStack([headerTitle, screenRow.view, accessRow.view], orientation: .vertical, alignment: .width, spacing: 14)
        view.addSubview(mainStack)
        mainStack.pinEdges(to: view, inset: HubTheme.cardInset)
    }

    func update(state: HubState, lang: AppLanguage) {
        headerTitle.stringValue = lang.t("perm.title")
        screenRow.update(
            title: lang.t("perm.screenName"),
            subtitle: lang.t("perm.screenDesc"),
            granted: state.screenRecording,
            primaryCTA: !state.screenRecording,
            grantedLabel: lang.t("perm.granted"),
            grantLabel: lang.t("perm.grant")
        )
        accessRow.update(
            title: lang.t("perm.accessibilityName"),
            subtitle: lang.t("perm.accessibilityDesc"),
            granted: state.accessibility,
            primaryCTA: state.screenRecording && !state.accessibility,
            grantedLabel: lang.t("perm.granted"),
            grantLabel: lang.t("perm.grant")
        )
    }
}
