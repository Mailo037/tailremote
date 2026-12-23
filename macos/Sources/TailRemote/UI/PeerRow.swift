import AppKit

private func signalBarCount(isRelayed: Bool, latencyMs: Int?) -> Int {
    if let ms = latencyMs {
        return ms < 60 ? 3 : (ms < 150 ? 2 : 1)
    }
    return isRelayed ? 2 : 3
}

@MainActor
private func makeSignalBarsView(isRelayed: Bool, latencyMs: Int?) -> CustomDrawView {
    CustomDrawView(
        width: 10.5,
        height: 10,
        content: .signalBars(active: signalBarCount(isRelayed: isRelayed, latencyMs: latencyMs), isRelayed: isRelayed)
    )
}

/// Row container with the hover surface; right-click opens the device menu.
final class PeerRowView: NSView {
    var makeMenu: (() -> NSMenu)?
    var onHover: ((Bool) -> Void)?

    private let surface = ThemedView(style: .fill(HubTheme.rowHover))
    private var hoverTrackingArea: NSTrackingArea?

    var isHovered = false {
        didSet {
            guard isHovered != oldValue else { return }
            surface.isHidden = !isHovered
            onHover?(isHovered)
        }
    }

    init() {
        super.init(frame: .zero)
        translatesAutoresizingMaskIntoConstraints = false
        surface.layer?.cornerRadius = HubTheme.controlRadius
        surface.layer?.cornerCurve = .continuous
        surface.isHidden = true
        addSubview(surface)
        surface.pinEdges(to: self, horizontal: HubTheme.rowInset * 2, vertical: HubTheme.rowInset)
    }

    required convenience init?(coder: NSCoder) { fatalError() }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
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

    override func mouseEntered(with event: NSEvent) { isHovered = true }
    override func mouseExited(with event: NSEvent) { isHovered = false }

    override func menu(for event: NSEvent) -> NSMenu? { makeMenu?() }
}

@MainActor
final class PeerRow {
    let view = PeerRowView()
    private var currentPeer: DesktopPeer
    private let onConnect: (DesktopPeer) -> Void
    private let onWake: (DesktopPeer) -> Void
    private let onCopyURL: (DesktopPeer) -> Void
    private let onEdit: (DesktopPeer) -> Void

    private let badge: IconBadge
    private let nameLabel: NSTextField

    let statusDot: ThemedView
    private let nameButton = HubActionControl()
    private let statusLabel = HubTheme.makeLabel("", size: 12, color: HubTheme.muted)
    private let statusSubtitleStack: NSStackView
    private var lastStableWidthLang: String?

    private let relayBars: CustomDrawView
    private let relayLabel = HubTheme.makeLabel("DERP", size: 12, color: HubTheme.warn)
    private let relaySubtitleButton = HubActionControl()

    private let directBars: CustomDrawView
    private let directLabel = HubTheme.makeLabel("", size: 12, color: HubTheme.muted)
    private let directSubtitleStack: NSStackView

    private static let actionMinWidth: CGFloat = 88

    let moreButton = HubActionControl()
    private let connectButton: ModernButton
    private let wakeButton: ModernButton

    init(
        peer: DesktopPeer,
        incoming: Bool,
        isConnecting: Bool,
        isWaking: Bool = false,
        wakeFeedback: HubViewModel.WakeFeedback? = nil,
        copiedURL: Bool = false,
        customization: DeviceCustomization = DeviceCustomization(),
        picture: NSImage? = nil,
        onConnect: @escaping (DesktopPeer) -> Void,
        onWake: @escaping (DesktopPeer) -> Void,
        onCopyURL: @escaping (DesktopPeer) -> Void,
        onEdit: @escaping (DesktopPeer) -> Void = { _ in },
        onOpenTroubleshooting: @escaping () -> Void
    ) {
        self.currentPeer = peer
        self.onConnect = onConnect
        self.onWake = onWake
        self.onCopyURL = onCopyURL
        self.onEdit = onEdit

        self.badge = IconBadge(
            size: 34,
            cornerRadius: HubTheme.controlRadius,
            symbol: DeviceIcon.laptop.symbolName,
            symbolSize: 15,
            tone: .neutral
        )
        self.nameLabel = HubTheme.makeLabel(peer.name, size: 14, weight: .semibold)
        self.statusDot = HubTheme.makeDot(size: 6, color: HubTheme.accent)
        self.statusSubtitleStack = HubTheme.makeStack([statusDot, statusLabel], orientation: .horizontal, alignment: .centerY, spacing: 5)

        self.relayBars = makeSignalBarsView(isRelayed: true, latencyMs: peer.latencyMs)
        let qIcon = HubTheme.makeSymbolView("questionmark.circle", size: 11, weight: .medium, tint: HubTheme.warn)
        qIcon.alphaValue = 0.85
        qIcon.setContentHuggingPriority(.required, for: .horizontal)
        qIcon.setContentCompressionResistancePriority(.required, for: .horizontal)
        relaySubtitleButton.translatesAutoresizingMaskIntoConstraints = false
        relaySubtitleButton.focusRingCornerRadius = 4
        relaySubtitleButton.pointingHandCursor = true
        relaySubtitleButton.onClick = onOpenTroubleshooting
        let relayStack = HubTheme.makeStack([relayBars, relayLabel, qIcon], orientation: .horizontal, alignment: .centerY, spacing: 5)
        relaySubtitleButton.addSubview(relayStack)
        relayStack.pinEdges(to: relaySubtitleButton)

        self.directBars = makeSignalBarsView(isRelayed: false, latencyMs: peer.latencyMs)
        self.directSubtitleStack = HubTheme.makeStack([directBars, directLabel], orientation: .horizontal, alignment: .centerY, spacing: 5)

        self.connectButton = ModernButton(
            variant: .secondary,
            minWidth: Self.actionMinWidth,
            title: AppLanguage.shared.t("devices.connect")
        )
        self.wakeButton = ModernButton(
            variant: .secondary,
            minWidth: Self.actionMinWidth,
            title: AppLanguage.shared.t("devices.wake")
        )

        nameLabel.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        nameButton.translatesAutoresizingMaskIntoConstraints = false
        nameButton.focusRingCornerRadius = 4
        nameButton.addSubview(nameLabel)
        nameLabel.pinEdges(to: nameButton)
        nameButton.onClick = { [weak self] in
            guard let self else { return }
            self.onCopyURL(self.currentPeer)
        }
        connectButton.onClick = { [weak self] in
            guard let self else { return }
            self.onConnect(self.currentPeer)
        }
        wakeButton.onClick = { [weak self] in
            guard let self else { return }
            self.onWake(self.currentPeer)
        }
        setUpMoreButton()

        view.makeMenu = { [weak self] in self?.makeMenu() ?? NSMenu() }
        view.onHover = { [weak self] hovered in
            self?.connectButton.emphasized = hovered
            self?.wakeButton.emphasized = hovered
        }

        let textStack = HubTheme.makeStack([
            nameButton,
            statusSubtitleStack,
            relaySubtitleButton,
            directSubtitleStack
        ], orientation: .vertical, alignment: .leading, spacing: 2)
        let actionStack = HubTheme.makeStack([moreButton, connectButton, wakeButton], orientation: .horizontal, alignment: .centerY, spacing: 4)
        actionStack.setHuggingPriority(.required, for: .horizontal)
        let subviews: [NSView] = [badge.view, textStack, actionStack]
        for subview in subviews { view.addSubview(subview) }
        NSLayoutConstraint.activate([
            view.heightAnchor.constraint(equalToConstant: HubTheme.rowHeight),
            badge.view.leadingAnchor.constraint(equalTo: view.leadingAnchor, constant: HubTheme.cardInset),
            badge.view.centerYAnchor.constraint(equalTo: view.centerYAnchor),
            textStack.leadingAnchor.constraint(equalTo: badge.view.trailingAnchor, constant: 12),
            textStack.centerYAnchor.constraint(equalTo: view.centerYAnchor),
            textStack.trailingAnchor.constraint(lessThanOrEqualTo: actionStack.leadingAnchor, constant: -8),
            actionStack.trailingAnchor.constraint(equalTo: view.trailingAnchor, constant: -HubTheme.cardInset),
            actionStack.centerYAnchor.constraint(equalTo: view.centerYAnchor)
        ])

        update(
            peer: peer, incoming: incoming, isConnecting: isConnecting, isWaking: isWaking,
            wakeFeedback: wakeFeedback, copiedURL: copiedURL,
            customization: customization, picture: picture, lang: AppLanguage.shared
        )
    }

    private func setUpMoreButton() {
        moreButton.wantsLayer = true
        moreButton.translatesAutoresizingMaskIntoConstraints = false
        moreButton.pinSize(width: 28, height: 28)
        moreButton.tracksHover = true
        moreButton.customAccessibilityRole = .menuButton
        moreButton.focusRingCornerRadius = HubTheme.controlRadius
        moreButton.layer?.cornerRadius = HubTheme.controlRadius
        moreButton.layer?.cornerCurve = .continuous
        let dots = HubTheme.makeSymbolView(HubGlyph.more.symbolName, size: 13.5, tint: HubTheme.muted)
        moreButton.addSubview(dots)
        dots.pinCenter(in: moreButton)
        moreButton.onAppearance = { [weak dots] control, _, hovering in
            control.layer?.backgroundColor = (hovering ? HubTheme.s3 : .clear).cgColor
            dots?.contentTintColor = hovering ? HubTheme.text : HubTheme.muted
        }
        moreButton.onClick = { [weak self] in self?.showMenu() }
    }

    private func showMenu() {
        let below = moreButton.isFlipped ? moreButton.bounds.maxY + 4 : -4
        makeMenu().popUp(positioning: nil, at: NSPoint(x: 0, y: below), in: moreButton)
    }

    /// Connect or Wake, Copy link, and Edit device. Used by the three dots and by right-click.
    func makeMenu() -> NSMenu {
        let lang = AppLanguage.shared
        let peer = currentPeer
        let menu = NSMenu()
        menu.autoenablesItems = false
        if peer.available {
            let item = ClosureMenuItem(
                title: lang.t(isViewing ? "devices.show" : "devices.connect"),
                symbol: DeviceIcon.desktop.symbolName
            ) { [onConnect] in onConnect(peer) }
            item.isEnabled = connectButton.isEnabled
            menu.addItem(item)
        } else if peer.canWake {
            let item = ClosureMenuItem(title: lang.t("devices.wake"), symbol: HubGlyph.power.symbolName) { [onWake] in onWake(peer) }
            item.isEnabled = wakeButton.isEnabled
            menu.addItem(item)
        }
        if peer.url != nil {
            menu.addItem(ClosureMenuItem(title: lang.t("share.copyLink"), symbol: HubGlyph.link.symbolName) { [onCopyURL] in onCopyURL(peer) })
        }
        menu.addItem(ClosureMenuItem(title: lang.t("device.edit"), symbol: HubGlyph.edit.symbolName) { [onEdit] in onEdit(peer) })
        return menu
    }

    private var isViewing = false

    func update(
        peer: DesktopPeer,
        incoming: Bool,
        isConnecting: Bool,
        isWaking: Bool = false,
        wakeFeedback: HubViewModel.WakeFeedback? = nil,
        copiedURL: Bool = false,
        customization: DeviceCustomization = DeviceCustomization(),
        picture: NSImage? = nil,
        lang: AppLanguage
    ) {
        currentPeer = peer
        let displayName = customization.name ?? peer.name

        isViewing = peer.available && peer.viewing && !incoming
        let isRelayed = peer.networkPath?.hasPrefix("relay:") == true
        let relayRegion = isRelayed
            ? String(peer.networkPath!.dropFirst(6)).trimmingCharacters(in: .whitespacesAndNewlines)
            : ""
        let relayTag = relayRegion.isEmpty ? "DERP" : "DERP (\(relayRegion))"
        let baseSubtitle: String
        if incoming {
            baseSubtitle = lang.t("devices.controlling")
        } else if !peer.available {
            if let lastSeen = peer.lastSeen {
                baseSubtitle = "\(lang.t("devices.offline")) · \(lang.relativeTime(from: lastSeen))"
            } else {
                baseSubtitle = lang.t("devices.offline")
            }
        } else if isViewing {
            if let ms = peer.latencyMs {
                baseSubtitle = "\(lang.t("devices.connected")) · \(ms) ms"
            } else {
                baseSubtitle = lang.t("devices.connected")
            }
        } else if let ms = peer.latencyMs {
            baseSubtitle = "\(ms) ms"
        } else {
            baseSubtitle = isRelayed ? "" : lang.t("devices.online")
        }
        let relayText = baseSubtitle.isEmpty ? relayTag : "\(baseSubtitle) · \(relayTag)"

        if let picture {
            badge.configure(picture: picture, dimmed: !peer.available)
        } else {
            badge.configure(
                symbol: (customization.icon ?? .automatic(deviceType: peer.deviceType)).symbolName,
                tone: !peer.available ? .muted : (incoming ? .accent : .neutral)
            )
        }
        nameLabel.stringValue = displayName
        nameButton.isEnabled = peer.url != nil
        nameButton.pointingHandCursor = peer.url != nil
        nameButton.toolTip = peer.url?.absoluteString
        nameButton.customAccessibilityLabel = displayName
        moreButton.customAccessibilityLabel = displayName

        enum SubtitleMode { case status, relay, direct }
        let mode: SubtitleMode
        var statusToolTip: String? = nil
        if copiedURL {
            statusDot.style = .fill(HubTheme.good)
            statusLabel.textColor = HubTheme.good
            statusLabel.stringValue = lang.t("share.copied")
            mode = .status
        } else if !peer.available, let wakeFeedback {
            let color = wakeFeedback.isError ? HubTheme.warn : HubTheme.good
            statusDot.style = .fill(color)
            statusLabel.textColor = color
            statusLabel.stringValue = wakeFeedback.message
            statusToolTip = wakeFeedback.detail ?? wakeFeedback.message
            mode = .status
        } else if incoming || !peer.available {
            statusDot.style = .fill(incoming ? HubTheme.accent : HubTheme.inactiveDot)
            statusLabel.textColor = HubTheme.muted
            statusLabel.stringValue = baseSubtitle
            mode = .status
        } else if isRelayed {
            relayBars.content = .signalBars(active: signalBarCount(isRelayed: true, latencyMs: peer.latencyMs), isRelayed: true)
            relayLabel.stringValue = relayText
            relaySubtitleButton.customAccessibilityLabel = relayText
            mode = .relay
        } else {
            directBars.content = .signalBars(active: signalBarCount(isRelayed: false, latencyMs: peer.latencyMs), isRelayed: false)
            directLabel.textColor = isViewing ? HubTheme.good : HubTheme.muted
            directLabel.stringValue = baseSubtitle
            mode = .direct
        }
        statusLabel.toolTip = statusToolTip
        statusSubtitleStack.isHidden = mode != .status
        relaySubtitleButton.isHidden = mode != .relay
        directSubtitleStack.isHidden = mode != .direct

        if lastStableWidthLang != lang.resolvedCode {
            lastStableWidthLang = lang.resolvedCode
            let allActionTitles = [
                lang.t("devices.connect"),
                lang.t("devices.show"),
                lang.t("devices.wake")
            ]
            let unifiedWidth = connectButton.setStableWidth(
                forTitles: allActionTitles,
                minWidth: Self.actionMinWidth
            )
            wakeButton.setStableWidth(forTitles: allActionTitles, minWidth: unifiedWidth)
        }

        let showWake = !peer.available && peer.canWake
        connectButton.isHidden = !peer.available
        wakeButton.isHidden = !showWake
        if peer.available {
            connectButton.configure(
                title: lang.t(isViewing ? "devices.show" : "devices.connect")
            )
            connectButton.isLoading = isConnecting
            connectButton.isEnabled = !isConnecting
        } else if showWake {
            wakeButton.configure(title: lang.t("devices.wake"))
            wakeButton.isLoading = isWaking
            wakeButton.isEnabled = !isWaking
        }
    }
}

/// Menu item with a 16pt line icon and a closure action.
final class ClosureMenuItem: NSMenuItem {
    private let handler: () -> Void

    init(title: String, symbol: String, handler: @escaping () -> Void) {
        self.handler = handler
        super.init(title: title, action: #selector(ClosureMenuItem.run), keyEquivalent: "")
        target = self
        image = LineIcon.image(named: symbol, size: 16)
    }

    required init(coder: NSCoder) { fatalError() }

    @objc private func run() { handler() }
}
