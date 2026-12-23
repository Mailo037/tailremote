import AppKit
import CoreImage.CIFilterBuiltins
import QuartzCore

// MARK: - QR Code Generator

enum QRCodeImage {
    private static let context = CIContext()

    static func make(from string: String) -> NSImage? {
        let filter = CIFilter.qrCodeGenerator()
        filter.message = string.data(using: .utf8)!
        filter.correctionLevel = "L"
        guard let output = filter.outputImage else { return nil }
        let extent = output.extent.integral
        let n = Int(extent.width)
        guard n >= 21, n == Int(extent.height) else { return nil }

        // Render 1-pixel-per-module bitmap (top-down RGBA8) to read module matrix.
        var pixels = [UInt8](repeating: 255, count: n * n * 4)
        context.render(
            output,
            toBitmap: &pixels,
            rowBytes: n * 4,
            bounds: extent,
            format: .RGBA8,
            colorSpace: CGColorSpaceCreateDeviceRGB()
        )

        // Crop CoreImage's outer quiet zone to the active QR module bounds.
        var minX = n, maxX = -1, minY = n, maxY = -1
        for y in 0..<n {
            for x in 0..<n where pixels[(y * n + x) * 4] < 128 {
                if x < minX { minX = x }
                if x > maxX { maxX = x }
                if y < minY { minY = y }
                if y > maxY { maxY = y }
            }
        }
        let q = maxX - minX + 1
        guard q >= 21, q == (maxY - minY + 1) else { return nil }

        let canvasSize: CGFloat = 352 // 4x of 88pt
        let m = canvasSize / CGFloat(q)
        guard let cgCtx = CGContext(
            data: nil,
            width: Int(canvasSize),
            height: Int(canvasSize),
            bitsPerComponent: 8,
            bytesPerRow: 0,
            space: CGColorSpaceCreateDeviceRGB(),
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue
        ) else { return nil }

        cgCtx.setAllowsAntialiasing(true)
        cgCtx.setShouldAntialias(true)
        let fg = CGColor(srgbRed: 0.11, green: 0.11, blue: 0.13, alpha: 1.0)
        cgCtx.setFillColor(fg)
        cgCtx.setStrokeColor(fg)

        // CIContext.render writes top-down (y=0 is top row).
        // After cropping to [minX...maxX, minY...maxY], the three 7x7 finder patterns
        // sit at top-left (0,0), top-right (q-7,0), and bottom-left (0,q-7).
        func isFinder(_ x: Int, _ y: Int) -> Bool {
            (x < 7 && y < 7) || (x >= q - 7 && y < 7) || (x < 7 && y >= q - 7)
        }

        // Draw non-finder modules cleanly (CGContext is bottom-up, so flip Y).
        let overlap: CGFloat = 0.25
        for y in 0..<q {
            for x in 0..<q {
                if isFinder(x, y) { continue }
                let sx = minX + x
                let sy = minY + y
                if pixels[(sy * n + sx) * 4] < 128 {
                    let rect = CGRect(
                        x: CGFloat(x) * m - overlap * 0.5,
                        y: CGFloat(q - 1 - y) * m - overlap * 0.5,
                        width: m + overlap,
                        height: m + overlap
                    )
                    cgCtx.fill(rect)
                }
            }
        }

        // Draw the three 7x7 finder patterns with only the outer-facing corner rounded.
        enum OuterCorner { case topLeft, topRight, bottomLeft }
        func oneCornerPath(_ r: CGRect, corner: OuterCorner, radius: CGFloat) -> CGPath {
            let p = CGMutablePath()
            let tl: CGFloat = corner == .topLeft ? radius : 0
            let tr: CGFloat = corner == .topRight ? radius : 0
            let bl: CGFloat = corner == .bottomLeft ? radius : 0
            p.move(to: CGPoint(x: r.minX + tl, y: r.maxY))
            p.addArc(tangent1End: CGPoint(x: r.maxX, y: r.maxY), tangent2End: CGPoint(x: r.maxX, y: r.minY), radius: tr)
            p.addArc(tangent1End: CGPoint(x: r.maxX, y: r.minY), tangent2End: CGPoint(x: r.minX, y: r.minY), radius: 0)
            p.addArc(tangent1End: CGPoint(x: r.minX, y: r.minY), tangent2End: CGPoint(x: r.minX, y: r.maxY), radius: bl)
            p.addArc(tangent1End: CGPoint(x: r.minX, y: r.maxY), tangent2End: CGPoint(x: r.maxX, y: r.maxY), radius: tl)
            p.closeSubpath()
            return p
        }

        let finders: [(Int, Int, OuterCorner)] = [
            (0, 0, .topLeft),
            (q - 7, 0, .topRight),
            (0, q - 7, .bottomLeft),
        ]
        cgCtx.setLineJoin(.miter)
        for (fx, fy, corner) in finders {
            let bx = CGFloat(fx) * m
            let by = CGFloat(q - fy - 7) * m
            let ringRect = CGRect(x: bx + 0.5 * m, y: by + 0.5 * m, width: 6 * m, height: 6 * m)
            cgCtx.setLineWidth(m)
            cgCtx.addPath(oneCornerPath(ringRect, corner: corner, radius: 2.0 * m))
            cgCtx.strokePath()

            let coreRect = CGRect(x: bx + 2 * m, y: by + 2 * m, width: 3 * m, height: 3 * m)
            cgCtx.addPath(oneCornerPath(coreRect, corner: corner, radius: 1.0 * m))
            cgCtx.fillPath()
        }

        guard let cg = cgCtx.makeImage() else { return nil }
        return NSImage(cgImage: cg, size: NSSize(width: canvasSize, height: canvasSize))
    }

    @MainActor
    static func makeCrispView(image: NSImage? = nil) -> NSView {
        let view = NSView()
        view.wantsLayer = true
        view.translatesAutoresizingMaskIntoConstraints = false
        view.layer?.magnificationFilter = .linear
        view.layer?.minificationFilter = .trilinear
        view.layer?.contentsGravity = .resizeAspect
        setCrispImage(image, on: view)
        return view
    }

    @MainActor
    static func setCrispImage(_ image: NSImage?, on view: NSView) {
        view.layer?.contents = image?.cgImage(forProposedRect: nil, context: nil, hints: nil)
    }
}

@MainActor
private struct QRCodeBadge {
    static let badgeSize: CGFloat = 88

    let view = ThemedView()
    private let qrView = QRCodeImage.makeCrispView()
    private var currentURL: String?

    init() {
        view.pinSize(width: Self.badgeSize, height: Self.badgeSize)
        view.layer?.cornerRadius = HubTheme.controlRadius
        view.layer?.cornerCurve = .continuous
        view.addSubview(qrView)
        qrView.pinCenter(in: view)
        let qrWidth = qrView.widthAnchor.constraint(equalToConstant: Self.badgeSize)
        let qrHeight = qrView.heightAnchor.constraint(equalToConstant: Self.badgeSize)
        NSLayoutConstraint.activate([qrWidth, qrHeight])
        view.onAppearance = { container, dark in
            container.layer?.backgroundColor = dark ? NSColor.white.cgColor : nil
            let size: CGFloat = dark ? (Self.badgeSize - 8) : Self.badgeSize
            qrWidth.constant = size
            qrHeight.constant = size
        }
    }

    mutating func update(url: String?) {
        if let url {
            if url != currentURL {
                currentURL = url
                let image = QRCodeImage.make(from: url)
                QRCodeImage.setCrispImage(image, on: qrView)
                view.isHidden = (image == nil)
            }
        } else {
            currentURL = nil
            QRCodeImage.setCrispImage(nil, on: qrView)
            view.isHidden = true
        }
    }
}

@MainActor
private func configureShareCopyButton(_ button: ModernButton, copied: Bool, lang: AppLanguage) {
    button.variant = copied ? .success : .secondary
    button.setStableWidth(
        forTitles: [lang.t("share.copyLink"), lang.t("share.copied")],
        leadingSymbols: [HubGlyph.link.symbolName, HubGlyph.check.symbolName]
    )
    button.configure(
        title: copied ? lang.t("share.copied") : lang.t("share.copyLink"),
        leadingSymbol: (copied ? HubGlyph.check : .link).symbolName
    )
}

@MainActor
func configureAICopyButton(_ button: ModernButton, copied: Bool, lang: AppLanguage) {
    button.variant = copied ? .success : .secondary
    button.configure(
        title: copied ? lang.t("ai.copied") : lang.t("ai.copy"),
        leadingSymbol: copied ? HubGlyph.check.symbolName : "doc.on.doc"
    )
}

// MARK: - Port Editor Popover

final class PortEditorViewController: NSViewController {
    private let initialPort: UInt16
    private let onApplyPort: (UInt16, @escaping @MainActor (String?) -> Void) -> Void
    private let onDismiss: () -> Void

    private let titleLabel = HubTheme.makeLabel("", size: 12.5, weight: .semibold)
    private let textField = NSTextField()
    private let applyButton = ModernButton(variant: .primary, compact: true)
    private let footnoteLabel = HubTheme.makeLabel("", size: 11, color: HubTheme.muted, singleLine: false)
    private var isApplying = false
    private var applyGen: UInt64 = 0

    init(
        initialPort: UInt16,
        onApplyPort: @escaping (UInt16, @escaping @MainActor (String?) -> Void) -> Void,
        onDismiss: @escaping () -> Void
    ) {
        self.initialPort = initialPort
        self.onApplyPort = onApplyPort
        self.onDismiss = onDismiss
        super.init(nibName: nil, bundle: nil)
    }

    required convenience init?(coder: NSCoder) { fatalError() }

    override func loadView() {
        let lang = AppLanguage.shared
        let container = NSView()
        container.translatesAutoresizingMaskIntoConstraints = false

        titleLabel.stringValue = lang.t("direct.portTitle")

        textField.translatesAutoresizingMaskIntoConstraints = false
        textField.bezelStyle = .roundedBezel
        textField.font = NSFont.monospacedSystemFont(ofSize: 12.5, weight: .regular)
        textField.placeholderString = "7444"
        textField.stringValue = String(initialPort)
        textField.target = self
        textField.action = #selector(submitDraftAction(_:))
        (textField.cell as? NSTextFieldCell)?.sendsActionOnEndEditing = false
        textField.pinSize(width: 96)

        applyButton.configure(title: lang.t("direct.portApply"))
        applyButton.onClick = { [weak self] in self?.submitDraft() }

        let inputRow = HubTheme.makeStack([textField, applyButton], orientation: .horizontal, alignment: .centerY, spacing: 8)
        footnoteLabel.stringValue = lang.t("direct.portHint")
        footnoteLabel.preferredMaxLayoutWidth = 196

        let stack = HubTheme.makeStack([titleLabel, inputRow, footnoteLabel], orientation: .vertical, alignment: .leading, spacing: 10)
        container.addSubview(stack)
        container.pinSize(width: 224)
        stack.pinEdges(to: container, inset: 14)

        self.view = container
    }

    override func viewWillDisappear() {
        super.viewWillDisappear()
        applyGen &+= 1
    }

    func setError(_ message: String?) {
        if let message {
            footnoteLabel.stringValue = message
            footnoteLabel.textColor = HubTheme.warn
        } else {
            footnoteLabel.stringValue = AppLanguage.shared.t("direct.portHint")
            footnoteLabel.textColor = HubTheme.muted
        }
    }

    @objc private func submitDraftAction(_ sender: Any?) {
        submitDraft()
    }

    private func submitDraft() {
        guard !isApplying else { return }
        let lang = AppLanguage.shared
        let trimmed = textField.stringValue.trimmingCharacters(in: .whitespacesAndNewlines)
        guard let num = Int(trimmed), (1024...65535).contains(num),
              num != Int(TSAccess.localPort), num != TSAccess.remotePort else {
            setError(lang.t("direct.portInvalid"))
            return
        }
        isApplying = true
        applyButton.isEnabled = false
        applyGen &+= 1
        let gen = applyGen
        onApplyPort(UInt16(num)) { [weak self] err in
            guard let self else { return }
            self.isApplying = false
            self.applyButton.isEnabled = true
            guard self.applyGen == gen, self.isViewLoaded, self.view.window != nil else { return }
            if let err {
                self.setError(err)
            } else {
                self.setError(nil)
                self.onDismiss()
            }
        }
    }
}

// MARK: - Shared Card Grid

/// Measurements shared by both share cards: 40pt tile, text column, 34pt controls, and an 88pt QR code.
private enum ShareCardGrid {
    static let tileSize: CGFloat = 40
    static let gap: CGFloat = 12
    static let bodyHeight: CGFloat = 88
    static let bodyTop: CGFloat = tileSize + 16
}

// MARK: - Tailscale Share Card

@MainActor
final class TailscaleShareCard {
    let view = NSView()
    var onCopyLink: (() -> Void)? {
        get { copyButton.onClick }
        set { copyButton.onClick = newValue }
    }
    var onCopyErrorForAI: (() -> Void)? {
        get { aiCopyButton.onClick }
        set { aiCopyButton.onClick = newValue }
    }
    /// Turns Tailscale on, signs in, or opens the download page.
    var onTailscaleAction: (() -> Void)? {
        get { powerButton.onClick }
        set { powerButton.onClick = newValue }
    }

    private let iconBadge = IconBadge(
        size: ShareCardGrid.tileSize,
        cornerRadius: HubTheme.controlRadius,
        symbol: DeviceIcon.automatic(deviceType: HostController.localDeviceType).symbolName,
        symbolSize: 17.5,
        tone: .neutral
    )
    private let deviceNameLabel = HubTheme.makeLabel("", size: 15, weight: .semibold)
    private let stateDot = HubTheme.makeDot(size: 6, color: HubTheme.text)
    let stateLabel = HubTheme.makeLabel("", size: 12, color: HubTheme.muted)
    private let subtitleLabel = HubTheme.makeLabel("", size: 12.5, color: HubTheme.muted)
    let powerButton = ModernButton(variant: .accent)
    private let consoleButton = ModernButton(variant: .accent, title: AppLanguage.shared.t("tailscale.openConsole"))
    private let aiCopyButton = ModernButton(variant: .secondary, title: AppLanguage.shared.t("ai.copy"))
    private let copyButton = ModernButton(variant: .secondary)
    private var qrBadge = QRCodeBadge()
    private var heightConstraint: NSLayoutConstraint!
    private var textBesideQR: NSLayoutConstraint!

    init() {
        view.translatesAutoresizingMaskIntoConstraints = false
        deviceNameLabel.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        deviceNameLabel.setContentHuggingPriority(.required, for: .horizontal)
        stateLabel.setContentCompressionResistancePriority(.defaultHigh, for: .horizontal)
        subtitleLabel.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)

        let nameRow = HubTheme.makeStack([deviceNameLabel, stateDot, stateLabel], orientation: .horizontal, alignment: .centerY, spacing: 5)
        nameRow.setCustomSpacing(12, after: deviceNameLabel)
        let titleStack = HubTheme.makeStack([nameRow, subtitleLabel], orientation: .vertical, alignment: .leading, spacing: 2)

        consoleButton.onClick = {
            if let url = URL(string: "https://login.tailscale.com/admin/dns") {
                NSWorkspace.shared.open(url)
            }
        }

        // Only one of these buttons is visible at a time.
        let buttons: [NSView] = [powerButton, consoleButton, aiCopyButton, copyButton]
        let subviews: [NSView] = [iconBadge.view, titleStack, qrBadge.view] + buttons
        for subview in subviews { view.addSubview(subview) }
        heightConstraint = view.heightAnchor.constraint(equalToConstant: ShareCardGrid.bodyHeight)
        textBesideQR = titleStack.trailingAnchor.constraint(lessThanOrEqualTo: qrBadge.view.leadingAnchor, constant: -ShareCardGrid.gap)
        NSLayoutConstraint.activate([
            heightConstraint,
            iconBadge.view.topAnchor.constraint(equalTo: view.topAnchor),
            iconBadge.view.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            titleStack.leadingAnchor.constraint(equalTo: iconBadge.view.trailingAnchor, constant: ShareCardGrid.gap),
            titleStack.centerYAnchor.constraint(equalTo: iconBadge.view.centerYAnchor),
            titleStack.trailingAnchor.constraint(lessThanOrEqualTo: view.trailingAnchor),
            qrBadge.view.topAnchor.constraint(equalTo: view.topAnchor),
            qrBadge.view.trailingAnchor.constraint(equalTo: view.trailingAnchor)
        ])
        for button in buttons {
            NSLayoutConstraint.activate([
                button.leadingAnchor.constraint(equalTo: view.leadingAnchor),
                button.topAnchor.constraint(equalTo: view.topAnchor, constant: ShareCardGrid.bodyHeight - HubTheme.controlHeight)
            ])
        }
    }

    func update(state: HubState, lang: AppLanguage) {
        let tailscale = state.tailscale
        let needsAction = tailscale.needsAction
        // Right after Tailscale came on the host still reports the old "not connected" error until it syncs.
        let error = state.networkError.flatMap { error -> String? in
            let settling = tailscale.state == .on || tailscale.state == .starting
            let isStale = AITroubleshoot.isSimpleTailscalePrerequisite(error) && !error.contains("login.tailscale.com/admin/dns")
            return needsAction || (settling && isStale) ? nil : error
        }
        let httpsRequired = error?.contains("login.tailscale.com/admin/dns") == true
        let showAI = error.map { !AITroubleshoot.isSimpleTailscalePrerequisite($0) } ?? false
        let shareURL = needsAction ? nil : state.remoteURL

        deviceNameLabel.stringValue = state.deviceName
        iconBadge.configure(
            symbol: DeviceIcon.automatic(deviceType: HostController.localDeviceType).symbolName,
            tone: needsAction ? .muted : .neutral
        )
        let stateKey = tailscale.stateKey(remoteURL: state.remoteURL)
        stateLabel.stringValue = stateKey.map { lang.t($0) } ?? ""
        stateLabel.isHidden = stateKey == nil
        stateDot.isHidden = stateKey == nil
        stateDot.style = .fill(tailscale.isOn(remoteURL: state.remoteURL) ? HubTheme.text : HubTheme.inactiveDot)

        subtitleLabel.textColor = HubTheme.muted
        if needsAction {
            subtitleLabel.stringValue = lang.t(tailscale.hintKey)
            if tailscale.showsFailure { subtitleLabel.textColor = HubTheme.warn }
        } else if let error {
            let tunRequired = error == TSAccess.AccessError.tunRequired.errorDescription
            subtitleLabel.stringValue = httpsRequired
                ? lang.t("tailscale.httpsRequired")
                : (tunRequired ? lang.t("tailscale.tunRequired") : (showAI ? lang.t("ai.tailscaleFailed") : error))
            subtitleLabel.textColor = HubTheme.warn
        } else {
            subtitleLabel.stringValue = lang.t(shareURL != nil ? "share.scanOrCopy" : "share.connecting")
        }
        subtitleLabel.toolTip = subtitleLabel.stringValue

        powerButton.isHidden = !needsAction
        if needsAction {
            powerButton.configure(title: lang.t(tailscale.buttonKey), leadingSymbol: tailscale.buttonGlyph.symbolName)
            powerButton.isEnabled = !tailscale.turningOn
        }
        consoleButton.isHidden = !httpsRequired
        if httpsRequired {
            consoleButton.configure(title: lang.t("tailscale.openConsole"), trailingSymbol: HubGlyph.arrowUpRight.symbolName)
        }
        aiCopyButton.isHidden = !showAI
        if showAI {
            configureAICopyButton(aiCopyButton, copied: state.aiCopiedTarget == .tailscale, lang: lang)
        }
        copyButton.isHidden = shareURL == nil || httpsRequired || showAI
        if !copyButton.isHidden {
            configureShareCopyButton(copyButton, copied: state.copied, lang: lang)
        }
        qrBadge.update(url: shareURL)

        let hasQR = !qrBadge.view.isHidden
        textBesideQR.isActive = hasQR
        let hasButton = needsAction || httpsRequired || showAI || hasQR || shareURL != nil
        heightConstraint.constant = hasButton ? ShareCardGrid.bodyHeight : ShareCardGrid.tileSize
    }
}

// MARK: - Direct Share Card

@MainActor
final class DirectShareCard: NSObject {
    let view = NSView()
    var onToggleEnabled: ((Bool) -> Void)?
    var onSelectAddress: ((String) -> Void)?
    var onCopyLink: (() -> Void)?
    var onRotateToken: (() -> Void)?
    var onSetPort: ((UInt16, @escaping @MainActor (String?) -> Void) -> Void)?
    var onCopyErrorForAI: (() -> Void)? {
        get { aiCopyButton.onClick }
        set { aiCopyButton.onClick = newValue }
    }

    private let iconBadge = IconBadge(
        size: ShareCardGrid.tileSize,
        cornerRadius: HubTheme.controlRadius,
        symbol: HubGlyph.network.symbolName,
        symbolSize: 17.5,
        tone: .neutral
    )
    private let titleLabel = HubTheme.makeLabel("", size: 15, weight: .semibold)
    /// Quiet port text next to the title; its surface only appears on hover.
    let portPill = HubActionControl()
    private let portLabel = HubTheme.makeLabel("", size: 12, color: HubTheme.muted)
    private let subtitleLabel = HubTheme.makeLabel("", size: 12.5, color: HubTheme.muted)
    let enableSwitch = HubToggle()

    private let expandedStack = HubTheme.makeStack(orientation: .vertical, alignment: .width)
    private let noInterfaceLabel = HubTheme.makeLabel("", size: 12, color: HubTheme.muted)
    private let interfacePicker = HubActionControl()
    private let interfaceLabel = HubTheme.makeLabel("", size: 13)
    private let interfaceChevron = HubTheme.makeSymbolView("chevron.down", size: 10, weight: .semibold, tint: HubTheme.muted)
    private let copyButton = ModernButton(variant: .secondary)
    private let rotateButton = ModernButton(variant: .icon, leadingSymbol: HubGlyph.rotate.symbolName)
    private let aiCopyButton = ModernButton(variant: .secondary, title: AppLanguage.shared.t("ai.copy"))
    private let aiRow = HubTheme.makeStack(orientation: .horizontal, alignment: .centerY, spacing: 8)
    private var qrBadge = QRCodeBadge()

    private var currentInterfaces: [DirectNetworkInterface] = []
    private var selectedInterfaceAddress: String?
    private var currentPort: UInt16 = DirectNetworkConfig.defaultPort
    private var portPopover: NSPopover?

    override init() {
        super.init()
        view.translatesAutoresizingMaskIntoConstraints = false

        portPill.wantsLayer = true
        portPill.translatesAutoresizingMaskIntoConstraints = false
        portPill.tracksHover = true
        portPill.customAccessibilityLabel = AppLanguage.shared.t("direct.portTitle")
        portPill.focusRingCornerRadius = HubTheme.smallRadius
        portPill.layer?.cornerRadius = HubTheme.smallRadius
        portPill.layer?.cornerCurve = .continuous
        portLabel.font = NSFont.monospacedDigitSystemFont(ofSize: 12, weight: .regular)
        portLabel.setContentCompressionResistancePriority(.required, for: .horizontal)
        portPill.addSubview(portLabel)
        portLabel.pinEdges(to: portPill, horizontal: 6, vertical: 2)
        portPill.hoverLabel = portLabel
        portPill.onAppearance = { control, _, hovering in
            control.layer?.backgroundColor = (hovering ? HubTheme.s2 : .clear).cgColor
        }
        portPill.onClick = { [weak self] in self?.togglePortPopover() }

        titleLabel.setContentHuggingPriority(.required, for: .horizontal)
        let titleRow = HubTheme.makeStack([titleLabel, portPill], orientation: .horizontal, alignment: .centerY, spacing: 4)
        subtitleLabel.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        let headerTextStack = HubTheme.makeStack([titleRow, subtitleLabel], orientation: .vertical, alignment: .leading, spacing: 2)

        enableSwitch.onToggle = { [weak self] in self?.onToggleEnabled?($0) }

        let header = NSView()
        header.translatesAutoresizingMaskIntoConstraints = false
        let headerViews: [NSView] = [iconBadge.view, headerTextStack, enableSwitch]
        for subview in headerViews { header.addSubview(subview) }

        interfacePicker.wantsLayer = true
        interfacePicker.translatesAutoresizingMaskIntoConstraints = false
        interfacePicker.tracksHover = true
        interfacePicker.customAccessibilityRole = .popUpButton
        interfacePicker.layer?.cornerRadius = HubTheme.controlRadius
        interfacePicker.layer?.cornerCurve = .continuous
        interfacePicker.focusRingCornerRadius = HubTheme.controlRadius
        interfaceLabel.font = NSFont.monospacedDigitSystemFont(ofSize: 13, weight: .regular)
        interfaceLabel.setContentCompressionResistancePriority(.defaultLow, for: .horizontal)
        interfaceChevron.setContentHuggingPriority(.required, for: .horizontal)
        interfacePicker.addSubview(interfaceLabel)
        interfacePicker.addSubview(interfaceChevron)
        interfacePicker.onAppearance = { control, _, hovering in
            control.layer?.backgroundColor = (hovering ? HubTheme.s3 : HubTheme.s2).cgColor
        }
        interfacePicker.onClick = { [weak self] in self?.showInterfaceMenu() }

        copyButton.onClick = { [weak self] in self?.onCopyLink?() }
        rotateButton.customAccessibilityLabel = AppLanguage.shared.t("direct.rotateHelp")
        rotateButton.hoverTint = HubTheme.danger
        rotateButton.onClick = { [weak self] in self?.onRotateToken?() }

        // The address row lines up with the top of the QR code, the buttons with its bottom.
        let body = NSView()
        body.translatesAutoresizingMaskIntoConstraints = false
        let bodyViews: [NSView] = [noInterfaceLabel, interfacePicker, copyButton, rotateButton, qrBadge.view]
        for subview in bodyViews { body.addSubview(subview) }
        expandedStack.addArrangedSubview(body)

        aiRow.addArrangedSubview(aiCopyButton)
        aiRow.addArrangedSubview(HubTheme.makeSpacer(priority: .init(1)))
        aiRow.isHidden = true

        let rootStack = HubTheme.makeStack([header, aiRow, expandedStack], orientation: .vertical, alignment: .width, spacing: ShareCardGrid.bodyTop - ShareCardGrid.tileSize)
        view.addSubview(rootStack)
        rootStack.pinEdges(to: view)

        NSLayoutConstraint.activate([
            header.heightAnchor.constraint(equalToConstant: ShareCardGrid.tileSize),
            iconBadge.view.topAnchor.constraint(equalTo: header.topAnchor),
            iconBadge.view.leadingAnchor.constraint(equalTo: header.leadingAnchor),
            headerTextStack.leadingAnchor.constraint(equalTo: iconBadge.view.trailingAnchor, constant: ShareCardGrid.gap),
            headerTextStack.centerYAnchor.constraint(equalTo: iconBadge.view.centerYAnchor),
            headerTextStack.trailingAnchor.constraint(lessThanOrEqualTo: enableSwitch.leadingAnchor, constant: -ShareCardGrid.gap),
            enableSwitch.trailingAnchor.constraint(equalTo: header.trailingAnchor),
            enableSwitch.centerYAnchor.constraint(equalTo: header.centerYAnchor),

            body.heightAnchor.constraint(equalToConstant: ShareCardGrid.bodyHeight),
            interfacePicker.topAnchor.constraint(equalTo: body.topAnchor),
            interfacePicker.leadingAnchor.constraint(equalTo: body.leadingAnchor),
            interfacePicker.widthAnchor.constraint(equalToConstant: 220),
            interfacePicker.heightAnchor.constraint(equalToConstant: HubTheme.controlHeight),
            interfaceLabel.leadingAnchor.constraint(equalTo: interfacePicker.leadingAnchor, constant: 10),
            interfaceLabel.centerYAnchor.constraint(equalTo: interfacePicker.centerYAnchor),
            interfaceLabel.trailingAnchor.constraint(lessThanOrEqualTo: interfaceChevron.leadingAnchor, constant: -8),
            interfaceChevron.trailingAnchor.constraint(equalTo: interfacePicker.trailingAnchor, constant: -10),
            interfaceChevron.centerYAnchor.constraint(equalTo: interfacePicker.centerYAnchor),
            noInterfaceLabel.leadingAnchor.constraint(equalTo: body.leadingAnchor),
            noInterfaceLabel.centerYAnchor.constraint(equalTo: interfacePicker.centerYAnchor),
            noInterfaceLabel.trailingAnchor.constraint(lessThanOrEqualTo: qrBadge.view.leadingAnchor, constant: -ShareCardGrid.gap),
            copyButton.leadingAnchor.constraint(equalTo: body.leadingAnchor),
            copyButton.bottomAnchor.constraint(equalTo: body.bottomAnchor),
            rotateButton.leadingAnchor.constraint(equalTo: copyButton.trailingAnchor, constant: 8),
            rotateButton.bottomAnchor.constraint(equalTo: body.bottomAnchor),
            qrBadge.view.topAnchor.constraint(equalTo: body.topAnchor),
            qrBadge.view.trailingAnchor.constraint(equalTo: body.trailingAnchor)
        ])
    }

    func update(state: HubState, lang: AppLanguage) {
        titleLabel.stringValue = lang.t("direct.title")
        currentPort = state.directPort
        portLabel.stringValue = ":\(state.directPort)"
        portPill.customAccessibilityLabel = "\(lang.t("direct.portTitle")) :\(state.directPort)"
        portPill.toolTip = lang.t("direct.portTooltip")
        iconBadge.configure(symbol: HubGlyph.network.symbolName, tone: state.directEnabled ? .neutral : .muted)
        enableSwitch.customAccessibilityLabel = lang.t("direct.title")

        if state.directError != nil {
            subtitleLabel.stringValue = lang.t("ai.directFailed")
            subtitleLabel.textColor = HubTheme.warn
            aiRow.isHidden = false
            configureAICopyButton(aiCopyButton, copied: state.aiCopiedTarget == .direct, lang: lang)
        } else {
            aiRow.isHidden = true
            if state.directEnabled {
                subtitleLabel.stringValue = lang.t("direct.active")
                subtitleLabel.textColor = HubTheme.muted
            } else {
                subtitleLabel.stringValue = lang.t("direct.inactive")
                subtitleLabel.textColor = HubTheme.muted
            }
        }

        enableSwitch.isOn = state.directEnabled
        expandedStack.isHidden = !state.directEnabled

        if !state.directEnabled {
            return
        }

        currentInterfaces = state.directInterfaces
        if state.directInterfaces.isEmpty {
            noInterfaceLabel.stringValue = lang.t("direct.noInterface")
            noInterfaceLabel.isHidden = false
            interfacePicker.isHidden = true
            selectedInterfaceAddress = nil
        } else {
            noInterfaceLabel.isHidden = true
            interfacePicker.isHidden = false
            let selected = state.directInterfaces.first(where: { $0.address == state.selectedDirectAddress })
                ?? state.directInterfaces[0]
            selectedInterfaceAddress = selected.address
            interfaceLabel.stringValue = selected.label
            interfacePicker.customAccessibilityLabel = selected.label
            interfaceChevron.isHidden = state.directInterfaces.count <= 1
        }

        let shareURL = state.directShareURL
        configureShareCopyButton(copyButton, copied: state.directCopied, lang: lang)
        copyButton.isEnabled = (shareURL != nil)
        let rotateHelp = lang.t("direct.rotateHelp")
        rotateButton.toolTip = rotateHelp
        rotateButton.customAccessibilityLabel = rotateHelp
        qrBadge.update(url: state.directQRURL)
    }

    private func showInterfaceMenu() {
        guard !currentInterfaces.isEmpty else { return }
        let menu = NSMenu()
        for iface in currentInterfaces {
            let item = NSMenuItem(title: iface.label, action: #selector(interfaceSelected(_:)), keyEquivalent: "")
            item.target = self
            item.representedObject = iface.address
            item.state = (iface.address == selectedInterfaceAddress) ? .on : .off
            menu.addItem(item)
        }
        menu.popUp(positioning: nil, at: NSPoint(x: 0, y: interfacePicker.bounds.maxY + 4), in: interfacePicker)
    }

    @objc private func interfaceSelected(_ sender: NSMenuItem) {
        guard let address = sender.representedObject as? String else { return }
        onSelectAddress?(address)
    }

    func togglePortPopover() {
        if let popover = portPopover, popover.isShown {
            popover.close()
            return
        }
        let popover = NSPopover()
        popover.behavior = .transient
        popover.contentViewController = PortEditorViewController(
            initialPort: currentPort,
            onApplyPort: { [weak self] port, done in
                guard let self, let handler = self.onSetPort else { done(nil); return }
                handler(port, done)
            },
            onDismiss: { [weak popover] in popover?.close() }
        )
        popover.show(relativeTo: portPill.bounds, of: portPill, preferredEdge: .maxY)
        portPopover = popover
    }

    func closePortPopover() {
        portPopover?.close()
    }
}
