import AppKit
import QuartzCore

// MARK: - Core Reusable AppKit Views

/// Single appearance-reactive NSView covering cards, dividers, dots, pills, flipped containers, and root view.
final class ThemedView: NSView {
    enum Style {
        case none
        case windowBackground
        case fill(NSColor, lightAlpha: CGFloat, darkAlpha: CGFloat)

        static func fill(_ color: NSColor, alpha: CGFloat = 1) -> Style {
            .fill(color, lightAlpha: alpha, darkAlpha: alpha)
        }
    }

    var isFlippedView = false
    var isPill = false
    var onRefreshShortcut: (() -> Void)?
    var style: Style {
        didSet { refreshAppearance() }
    }
    var onAppearance: ((ThemedView, Bool) -> Void)? {
        didSet { refreshAppearance() }
    }

    override var isFlipped: Bool { isFlippedView }

    init(
        frame: NSRect = .zero,
        flipped: Bool = false,
        pill: Bool = false,
        translatesMask: Bool = false,
        style: Style = .none,
        onAppearance: ((ThemedView, Bool) -> Void)? = nil
    ) {
        self.isFlippedView = flipped
        self.isPill = pill
        self.style = style
        self.onAppearance = onAppearance
        super.init(frame: frame)
        wantsLayer = true
        translatesAutoresizingMaskIntoConstraints = translatesMask
        refreshAppearance()
    }

    required convenience init?(coder: NSCoder) { fatalError() }

    override func layout() {
        super.layout()
        if isPill {
            layer?.cornerRadius = bounds.height / 2
        }
    }

    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        if let onRefreshShortcut,
           event.modifierFlags.intersection(.deviceIndependentFlagsMask) == .command,
           event.charactersIgnoringModifiers?.lowercased() == "r" {
            onRefreshShortcut()
            return true
        }
        return super.performKeyEquivalent(with: event)
    }

    override func viewDidChangeEffectiveAppearance() {
        super.viewDidChangeEffectiveAppearance()
        refreshAppearance()
    }

    func refreshAppearance() {
        if case .none = style, onAppearance == nil { return }
        let dark = HubTheme.isDark(effectiveAppearance)
        effectiveAppearance.performAsCurrentDrawingAppearance {
            if let layer {
                switch style {
                case .none:
                    break
                case .windowBackground:
                    layer.backgroundColor = HubTheme.bg.cgColor
                case .fill(let color, let lightAlpha, let darkAlpha):
                    let alpha = dark ? darkAlpha : lightAlpha
                    layer.backgroundColor = (alpha < 1 ? color.withAlphaComponent(alpha) : color).cgColor
                }
            }
            onAppearance?(self, dark)
        }
    }
}

/// Lightweight custom-drawn NSView for vector indicators (signal bars, progress ring).
final class CustomDrawView: NSView {
    enum Content {
        case signalBars(active: Int, isRelayed: Bool)
        case progressRing(Double)
    }

    var content: Content {
        didSet { needsDisplay = true }
    }

    init(width: CGFloat, height: CGFloat, content: Content) {
        self.content = content
        super.init(frame: .zero)
        translatesAutoresizingMaskIntoConstraints = false
        pinSize(width: width, height: height)
    }

    required convenience init?(coder: NSCoder) { fatalError() }

    override func draw(_ dirtyRect: NSRect) {
        switch content {
        case .signalBars(let active, let isRelayed):
            let activeColor: NSColor = isRelayed ? HubTheme.warn : HubTheme.good
            let inactiveColor = HubTheme.text.withAlphaComponent(0.18)
            for idx in 0..<3 {
                let rect = NSRect(x: CGFloat(idx) * 4.0, y: 0, width: 2.5, height: CGFloat(4 + idx * 3))
                (idx < active ? activeColor : inactiveColor).setFill()
                NSBezierPath(roundedRect: rect, xRadius: 1, yRadius: 1).fill()
            }
        case .progressRing(let progress):
            let center = CGPoint(x: bounds.midX, y: bounds.midY)
            let radius: CGFloat = 6.5

            let track = NSBezierPath()
            track.appendArc(withCenter: center, radius: radius, startAngle: 0, endAngle: 360)
            track.lineWidth = 2
            HubTheme.s3.setStroke()
            track.stroke()

            let clamped = CGFloat(min(1.0, max(0.04, progress)))
            let arc = NSBezierPath()
            arc.appendArc(withCenter: center, radius: radius, startAngle: 90, endAngle: 90 - clamped * 360, clockwise: true)
            arc.lineWidth = 2
            arc.lineCapStyle = .round
            HubTheme.accent.setStroke()
            arc.stroke()
        }
    }

    override func viewDidChangeEffectiveAppearance() {
        super.viewDidChangeEffectiveAppearance()
        needsDisplay = true
    }
}

/// Value-type wrapper combining a themed rounded square and a centered SF Symbol.
@MainActor
struct IconBadge {
    enum Tone {
        case neutral, muted, accent, warning

        var tint: NSColor {
            switch self {
            case .neutral: HubTheme.text
            case .muted: HubTheme.muted
            case .accent: HubTheme.accent
            case .warning: HubTheme.warn
            }
        }
    }

    let view: ThemedView
    private let imageView = NSImageView()
    private let symbolSize: CGFloat
    private let symbolWeight: NSFont.Weight
    private let size: CGFloat

    init(
        size: CGFloat,
        cornerRadius: CGFloat,
        symbol: String,
        symbolSize: CGFloat,
        symbolWeight: NSFont.Weight = .medium,
        tone: Tone
    ) {
        self.size = size
        self.symbolSize = symbolSize
        self.symbolWeight = symbolWeight
        self.view = ThemedView()
        view.layer?.cornerRadius = cornerRadius
        view.layer?.cornerCurve = .continuous
        view.layer?.masksToBounds = true
        view.pinSize(width: size, height: size)

        imageView.translatesAutoresizingMaskIntoConstraints = false
        imageView.imageScaling = .scaleProportionallyDown
        view.addSubview(imageView)
        imageView.pinCenter(in: view)

        configure(symbol: symbol, tone: tone)
    }

    func configure(symbol: String, tone: Tone) {
        imageView.image = HubTheme.symbolImage(symbol, size: symbolSize, weight: symbolWeight)
        imageView.contentTintColor = tone.tint
        imageView.alphaValue = 1
        view.style = .fill(HubTheme.s2)
    }

    /// Fills the tile with a picture the user picked.
    func configure(picture: NSImage, dimmed: Bool) {
        let scaled = picture.copy() as? NSImage ?? picture
        scaled.size = NSSize(width: size, height: size)
        imageView.image = scaled
        imageView.contentTintColor = nil
        imageView.alphaValue = dimmed ? 0.45 : 1
        view.style = .fill(HubTheme.s2)
    }
}

// MARK: - HubActionControl & ModernButton

/// Accessible, keyboard-focusable control used for all custom clickable controls in the Hub.
class HubActionControl: NSControl {
    var onClick: (() -> Void)?
    var customAccessibilityRole: NSAccessibility.Role = .button
    var customAccessibilityLabel: String?
    var customAccessibilityValue: Any?
    var focusRingCornerRadius: CGFloat = 8
    var isPill = false
    var pointingHandCursor = false
    var tracksHover = false
    var hoverFill: (color: NSColor, restAlpha: CGFloat, hoverAlpha: CGFloat)? {
        didSet { refreshAppearance() }
    }
    weak var hoverLabel: NSTextField?
    var onAppearance: ((HubActionControl, Bool, Bool) -> Void)? {
        didSet { refreshAppearance() }
    }

    private(set) var isHovering = false
    private var hoverTrackingArea: NSTrackingArea?

    override var acceptsFirstResponder: Bool { isEnabled }

    override var canBecomeKeyView: Bool {
        isEnabled && !isHiddenOrHasHiddenAncestor
    }

    override var focusRingMaskBounds: NSRect { bounds }

    override func layout() {
        super.layout()
        if isPill {
            let radius = bounds.height / 2
            layer?.cornerRadius = radius
            focusRingCornerRadius = radius
        }
    }

    override func resetCursorRects() {
        if pointingHandCursor {
            addCursorRect(bounds, cursor: .pointingHand)
        }
    }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        guard tracksHover else { return }
        if let hoverTrackingArea { removeTrackingArea(hoverTrackingArea) }
        let area = NSTrackingArea(
            rect: bounds,
            options: [.mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect],
            owner: self,
            userInfo: nil
        )
        addTrackingArea(area)
        hoverTrackingArea = area
    }

    override func mouseEntered(with event: NSEvent) {
        guard tracksHover else { return }
        if !isHovering {
            isHovering = true
            refreshAppearance()
        }
    }

    override func mouseExited(with event: NSEvent) {
        guard tracksHover else { return }
        if isHovering {
            isHovering = false
            refreshAppearance()
        }
    }

    override func mouseDown(with event: NSEvent) {
        guard isEnabled else { return }
        performPrimaryAction()
    }

    override func viewDidChangeEffectiveAppearance() {
        super.viewDidChangeEffectiveAppearance()
        refreshAppearance()
    }

    func refreshAppearance() {
        if let hoverLabel {
            hoverLabel.textColor = isHovering ? HubTheme.text : HubTheme.muted
        }
        guard hoverFill != nil || onAppearance != nil else { return }
        let dark = HubTheme.isDark(effectiveAppearance)
        effectiveAppearance.performAsCurrentDrawingAppearance {
            if let hoverFill {
                let alpha = isHovering ? hoverFill.hoverAlpha : hoverFill.restAlpha
                layer?.backgroundColor = (alpha > 0 ? hoverFill.color.withAlphaComponent(alpha) : .clear).cgColor
            }
            onAppearance?(self, dark, isHovering)
        }
    }

    override func drawFocusRingMask() {
        let radius = focusRingCornerRadius > 0 ? focusRingCornerRadius : bounds.height / 2
        NSBezierPath(roundedRect: bounds, xRadius: radius, yRadius: radius).fill()
    }

    func performPrimaryAction() {
        guard isEnabled else { return }
        onClick?()
    }

    override func keyDown(with event: NSEvent) {
        guard isEnabled else {
            super.keyDown(with: event)
            return
        }
        if let chars = event.charactersIgnoringModifiers,
           chars == " " || chars == "\r" || chars == "\u{0003}" {
            performPrimaryAction()
            return
        }
        super.keyDown(with: event)
    }

    override func isAccessibilityElement() -> Bool { true }

    override func accessibilityRole() -> NSAccessibility.Role? {
        customAccessibilityRole
    }

    override func accessibilityLabel() -> String? {
        if let customAccessibilityLabel, !customAccessibilityLabel.isEmpty {
            return customAccessibilityLabel
        }
        if let tip = toolTip, !tip.isEmpty {
            return tip
        }
        return nil
    }

    override func accessibilityValue() -> Any? {
        customAccessibilityValue
    }

    override func accessibilityPerformPress() -> Bool {
        guard isEnabled else { return false }
        performPrimaryAction()
        return true
    }
}

final class ModernButton: HubActionControl {
    enum Variant: Equatable {
        /// `accent` is only for the one button the user must press before things work.
        case accent, primary, success, secondary, icon
    }

    var variant: Variant {
        didSet { if variant != oldValue { updateVisuals() } }
    }
    let compact: Bool

    var isLoading: Bool = false {
        didSet { if isLoading != oldValue { updateLoadingState() } }
    }

    override var isEnabled: Bool {
        didSet { updateVisuals() }
    }

    /// Shows the hover surface while the row around the button is hovered.
    var emphasized = false {
        didSet { if emphasized != oldValue { updateVisuals() } }
    }
    var titleTint: NSColor?
    var hoverTint: NSColor?

    private var pressed = false {
        didSet { if pressed != oldValue { updateVisuals() } }
    }

    private let contentStack = NSStackView()
    private let leadingIconView = NSImageView()
    private let titleLabel: NSTextField
    private let trailingIconView = NSImageView()
    private let spinner = NSProgressIndicator()
    private var minWidthConstraint: NSLayoutConstraint?
    private let hPad: CGFloat

    init(
        variant: Variant,
        compact: Bool = false,
        minWidth: CGFloat? = nil,
        horizontalPadding: CGFloat? = nil,
        title: String = "",
        leadingSymbol: String? = nil,
        trailingSymbol: String? = nil,
        onClick: (() -> Void)? = nil
    ) {
        self.variant = variant
        self.compact = compact
        self.hPad = horizontalPadding ?? (variant == .icon ? 0 : (compact ? 11 : 14))
        self.titleLabel = HubTheme.makeLabel(
            title,
            size: compact ? 12.5 : 13,
            weight: .semibold,
            color: HubTheme.text,
            singleLine: true
        )
        super.init(frame: .zero)
        self.onClick = onClick
        self.tracksHover = true
        wantsLayer = true
        translatesAutoresizingMaskIntoConstraints = false

        focusRingCornerRadius = HubTheme.controlRadius
        layer?.cornerRadius = HubTheme.controlRadius
        layer?.cornerCurve = .continuous

        contentStack.orientation = .horizontal
        contentStack.alignment = .centerY
        contentStack.spacing = trailingSymbol != nil ? 4 : 6
        contentStack.setHuggingPriority(.required, for: .horizontal)
        contentStack.translatesAutoresizingMaskIntoConstraints = false
        addSubview(contentStack)

        for iv in [leadingIconView, trailingIconView] {
            iv.translatesAutoresizingMaskIntoConstraints = false
            iv.imageScaling = .scaleProportionallyDown
            iv.setContentHuggingPriority(.required, for: .horizontal)
        }

        contentStack.addArrangedSubview(leadingIconView)
        contentStack.addArrangedSubview(titleLabel)
        contentStack.addArrangedSubview(trailingIconView)

        spinner.style = .spinning
        spinner.controlSize = .mini
        spinner.translatesAutoresizingMaskIntoConstraints = false
        spinner.isHidden = true
        addSubview(spinner)

        titleLabel.setContentHuggingPriority(.required, for: .horizontal)
        titleLabel.setContentCompressionResistancePriority(.required, for: .horizontal)

        let height: CGFloat = compact ? 28 : HubTheme.controlHeight
        let hugLeading = contentStack.leadingAnchor.constraint(equalTo: leadingAnchor, constant: hPad)
        hugLeading.priority = NSLayoutConstraint.Priority(999)
        let hugTrailing = contentStack.trailingAnchor.constraint(equalTo: trailingAnchor, constant: -hPad)
        hugTrailing.priority = NSLayoutConstraint.Priority(999)
        var constraints: [NSLayoutConstraint] = [
            heightAnchor.constraint(equalToConstant: height),
            contentStack.centerXAnchor.constraint(equalTo: centerXAnchor),
            contentStack.centerYAnchor.constraint(equalTo: centerYAnchor),
            contentStack.leadingAnchor.constraint(greaterThanOrEqualTo: leadingAnchor, constant: hPad),
            contentStack.trailingAnchor.constraint(lessThanOrEqualTo: trailingAnchor, constant: -hPad),
            hugLeading,
            hugTrailing,
            spinner.centerXAnchor.constraint(equalTo: centerXAnchor),
            spinner.centerYAnchor.constraint(equalTo: centerYAnchor)
        ]
        if let mw = minWidth ?? (variant == .icon ? HubTheme.controlHeight : nil) {
            let c = widthAnchor.constraint(greaterThanOrEqualToConstant: mw)
            minWidthConstraint = c
            constraints.append(c)
        }
        NSLayoutConstraint.activate(constraints)

        setContentHuggingPriority(.required, for: .horizontal)
        setContentCompressionResistancePriority(.required, for: .horizontal)

        configure(title: title, leadingSymbol: leadingSymbol, trailingSymbol: trailingSymbol)
        updateVisuals()
    }

    required convenience init?(coder: NSCoder) { fatalError() }

    @discardableResult
    func setStableWidth(
        forTitles titles: [String],
        leadingSymbols: [String] = [],
        trailingSymbols: [String] = [],
        minWidth: CGFloat = 0
    ) -> CGFloat {
        let font = titleLabel.font ?? NSFont.systemFont(ofSize: compact ? 12.5 : 13, weight: .semibold)
        let maxTextWidth = titles
            .map { ceil(($0 as NSString).size(withAttributes: [.font: font]).width) }
            .max() ?? 0
        let maxLeadingWidth = leadingSymbols
            .compactMap { HubTheme.symbolImage($0, size: compact ? 12.5 : 13, weight: .semibold)?.size.width }
            .max() ?? 0
        let maxTrailingWidth = trailingSymbols
            .compactMap { HubTheme.symbolImage($0, size: 10, weight: .bold)?.size.width }
            .max() ?? 0
        let leadingPart: CGFloat = maxLeadingWidth > 0 ? ceil(maxLeadingWidth) + contentStack.spacing : 0
        let trailingPart: CGFloat = maxTrailingWidth > 0 ? ceil(maxTrailingWidth) + contentStack.spacing : 0
        let target = max(minWidth, maxTextWidth + leadingPart + trailingPart + hPad * 2 + 2)
        if let minWidthConstraint {
            minWidthConstraint.constant = target
        } else {
            let c = widthAnchor.constraint(greaterThanOrEqualToConstant: target)
            c.isActive = true
            minWidthConstraint = c
        }
        return target
    }

    func configure(
        title: String,
        leadingSymbol: String? = nil,
        trailingSymbol: String? = nil
    ) {
        titleLabel.stringValue = title
        titleLabel.isHidden = title.isEmpty

        if let leadingSymbol {
            leadingIconView.image = HubTheme.symbolImage(leadingSymbol, size: compact ? 12.5 : 13, weight: .semibold)
            leadingIconView.isHidden = false
        } else {
            leadingIconView.isHidden = true
        }

        if let trailingSymbol {
            trailingIconView.image = HubTheme.symbolImage(trailingSymbol, size: 10, weight: .bold)
            trailingIconView.isHidden = false
        } else {
            trailingIconView.isHidden = true
        }
        updateVisuals()
    }

    override func accessibilityLabel() -> String? {
        if let customAccessibilityLabel, !customAccessibilityLabel.isEmpty {
            return customAccessibilityLabel
        }
        if !titleLabel.stringValue.isEmpty {
            return titleLabel.stringValue
        }
        return super.accessibilityLabel()
    }

    override func mouseDown(with event: NSEvent) {
        guard isEnabled else { return }
        pressed = true
        guard let window else { return }
        while let next = window.nextEvent(matching: [.leftMouseDragged, .leftMouseUp]) {
            let inside = bounds.contains(convert(next.locationInWindow, from: nil))
            if next.type == .leftMouseUp {
                pressed = false
                if inside && isEnabled { performPrimaryAction() }
                break
            } else {
                pressed = inside
            }
        }
    }

    override func refreshAppearance() {
        if !isHovering { pressed = false }
        updateVisuals()
    }

    private func updateLoadingState() {
        contentStack.isHidden = isLoading
        spinner.isHidden = !isLoading
        if isLoading { spinner.startAnimation(nil) } else { spinner.stopAnimation(nil) }
        updateVisuals()
    }

    private func updateVisuals() {
        let highlighted = isHovering || pressed || emphasized
        effectiveAppearance.performAsCurrentDrawingAppearance {
            let fill: NSColor
            var foreground = titleTint ?? HubTheme.text
            if !isEnabled {
                fill = HubTheme.s2
                foreground = HubTheme.muted
            } else if variant == .accent {
                fill = isHovering && !pressed ? HubTheme.accentHover : HubTheme.accent
                foreground = HubTheme.accentText
            } else {
                fill = highlighted || variant == .primary || variant == .success ? HubTheme.s3 : HubTheme.s2
                if isHovering, let hoverTint { foreground = hoverTint }
            }
            titleLabel.textColor = foreground
            leadingIconView.contentTintColor = variant == .success && isEnabled ? HubTheme.accent : foreground
            trailingIconView.contentTintColor = foreground
            CATransaction.begin()
            CATransaction.setDisableActions(true)
            layer?.backgroundColor = fill.cgColor
            CATransaction.commit()
        }
    }
}

// MARK: - HubToggle

/// Neutral on/off switch: text-coloured track with a card-coloured knob while on.
final class HubToggle: HubActionControl {
    static let size = NSSize(width: 38, height: 22)
    private static let knobInset: CGFloat = 2.5

    var onToggle: ((Bool) -> Void)?
    var isOn = false {
        didSet {
            guard isOn != oldValue else { return }
            customAccessibilityValue = isOn ? 1 : 0
            updateToggle(animated: window != nil && !HubTheme.reduceMotion)
        }
    }

    private let knob = CALayer()

    init() {
        super.init(frame: .zero)
        wantsLayer = true
        translatesAutoresizingMaskIntoConstraints = false
        tracksHover = true
        customAccessibilityRole = .checkBox
        customAccessibilityValue = 0
        focusRingCornerRadius = HubTheme.controlRadius
        layer?.cornerRadius = HubTheme.controlRadius
        layer?.cornerCurve = .continuous
        knob.cornerRadius = HubTheme.smallRadius
        knob.cornerCurve = .continuous
        layer?.addSublayer(knob)
        pinSize(width: Self.size.width, height: Self.size.height)
        onClick = { [weak self] in
            guard let self else { return }
            self.onToggle?(!self.isOn)
        }
        updateToggle(animated: false)
    }

    required convenience init?(coder: NSCoder) { fatalError() }

    override func accessibilitySubrole() -> NSAccessibility.Subrole? { .switch }

    override func refreshAppearance() {
        super.refreshAppearance()
        updateToggle(animated: false)
    }

    private func updateToggle(animated: Bool) {
        let diameter = Self.size.height - Self.knobInset * 2
        let x = isOn ? Self.size.width - diameter - Self.knobInset : Self.knobInset
        effectiveAppearance.performAsCurrentDrawingAppearance {
            CATransaction.begin()
            CATransaction.setDisableActions(!animated)
            CATransaction.setAnimationDuration(0.18)
            knob.frame = CGRect(x: x, y: Self.knobInset, width: diameter, height: diameter)
            knob.backgroundColor = (isOn ? HubTheme.card : HubTheme.muted).cgColor
            layer?.backgroundColor = (isOn ? (isHovering ? HubTheme.good : HubTheme.text) : HubTheme.toggleOff).cgColor
            CATransaction.commit()
        }
    }
}
