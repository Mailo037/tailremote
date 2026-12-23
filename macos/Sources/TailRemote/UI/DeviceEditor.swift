import AppKit
import UniformTypeIdentifiers

/// Sheet for changing how a device appears in "My Devices": its name and one of the shared icons or a picture.
@MainActor
final class DeviceEditorController: NSViewController, NSTextFieldDelegate {
    private static let width: CGFloat = 320
    private static let padding: CGFloat = 16
    private static let gap: CGFloat = 12
    private static let tileSize: CGFloat = 43
    private static let tileGap: CGFloat = 6
    private static let columns = 6

    private let peer: DesktopPeer
    private let store: DeviceCustomizationStore
    private let onSaved: () -> Void
    private var draft: DeviceEditDraft
    private var picture: NSImage?

    let nameField = NSTextField()
    private(set) var iconButtons: [IconChoiceButton] = []

    init(peer: DesktopPeer, store: DeviceCustomizationStore, onSaved: @escaping () -> Void) {
        self.peer = peer
        self.store = store
        self.onSaved = onSaved
        let current = store.customization(for: peer)
        self.draft = DeviceEditDraft(peer: peer, current: current)
        self.picture = store.image(for: current)
        super.init(nibName: nil, bundle: nil)
    }

    required convenience init?(coder: NSCoder) { fatalError() }

    static func present(
        for peer: DesktopPeer,
        store: DeviceCustomizationStore,
        on window: NSWindow,
        onSaved: @escaping () -> Void
    ) {
        guard window.attachedSheet == nil else { return }
        let controller = DeviceEditorController(peer: peer, store: store, onSaved: onSaved)
        let sheet = DeviceEditorWindow(contentViewController: controller)
        sheet.styleMask = [.titled, .fullSizeContentView]
        sheet.title = AppLanguage.t("device.edit")
        sheet.titleVisibility = .hidden
        sheet.titlebarAppearsTransparent = true
        sheet.appearance = window.appearance
        sheet.backgroundColor = HubTheme.card
        sheet.setContentSize(controller.view.fittingSize)
        window.beginSheet(sheet)
        sheet.makeFirstResponder(controller.nameField)
        controller.nameField.selectText(nil)
    }

    override func loadView() {
        let lang = AppLanguage.shared
        let root = ThemedView(style: .fill(HubTheme.card))
        root.pinSize(width: Self.width)

        let title = HubTheme.makeLabel(lang.t("device.edit"), size: 14, weight: .semibold)

        let field = ThemedView(style: .fill(HubTheme.bg))
        field.layer?.cornerRadius = HubTheme.controlRadius
        field.layer?.cornerCurve = .continuous
        field.pinSize(height: HubTheme.controlHeight)
        nameField.translatesAutoresizingMaskIntoConstraints = false
        nameField.isBezeled = false
        nameField.isBordered = false
        nameField.drawsBackground = false
        nameField.focusRingType = .none
        nameField.font = .systemFont(ofSize: 14)
        nameField.textColor = HubTheme.text
        nameField.lineBreakMode = .byTruncatingTail
        nameField.cell?.isScrollable = true
        nameField.cell?.usesSingleLineMode = true
        nameField.stringValue = draft.current.name ?? peer.name
        nameField.placeholderString = peer.name
        nameField.setAccessibilityLabel(lang.t("device.edit"))
        nameField.delegate = self
        field.addSubview(nameField)
        NSLayoutConstraint.activate([
            nameField.leadingAnchor.constraint(equalTo: field.leadingAnchor, constant: 10),
            nameField.trailingAnchor.constraint(equalTo: field.trailingAnchor, constant: -10),
            nameField.centerYAnchor.constraint(equalTo: field.centerYAnchor)
        ])

        let grid = makeIconGrid(labels: lang.t("device.iconNames").components(separatedBy: "|"))
        let buttons = makeButtonRow(lang: lang)

        let stack = HubTheme.makeStack([title, field, grid, buttons], orientation: .vertical, alignment: .width, spacing: Self.gap)
        stack.setCustomSpacing(10, after: title)
        root.addSubview(stack)
        stack.pinEdges(to: root, inset: Self.padding)
        view = root
        updateSelection()
    }

    private func makeIconGrid(labels: [String]) -> NSView {
        for (index, icon) in DeviceIcon.allCases.enumerated() {
            let button = IconChoiceButton(size: Self.tileSize, symbol: icon.symbolName, label: index < labels.count ? labels[index] : icon.rawValue)
            button.onClick = { [weak self] in
                self?.draft.select(icon)
                self?.updateSelection()
            }
            iconButtons.append(button)
        }
        let pictureButton = IconChoiceButton(
            size: Self.tileSize,
            symbol: HubGlyph.picture.symbolName,
            label: labels.count > DeviceIcon.allCases.count ? labels[DeviceIcon.allCases.count] : ""
        )
        pictureButton.onClick = { [weak self] in self?.pickPicture() }
        iconButtons.append(pictureButton)

        let rows = stride(from: 0, to: iconButtons.count, by: Self.columns).map { start in
            HubTheme.makeStack(
                Array(iconButtons[start..<min(start + Self.columns, iconButtons.count)]),
                orientation: .horizontal,
                alignment: .centerY,
                spacing: Self.tileGap
            )
        }
        return HubTheme.makeStack(rows, orientation: .vertical, alignment: .leading, spacing: Self.tileGap)
    }

    private func makeButtonRow(lang: AppLanguage) -> NSView {
        let reset = ModernButton(variant: .secondary, horizontalPadding: 6, title: lang.t("device.reset")) { [weak self] in
            guard let self else { return }
            self.store.reset(self.peer)
            self.onSaved()
            self.close()
        }
        reset.titleTint = HubTheme.danger
        reset.configure(title: lang.t("device.reset"))
        reset.pinSize(width: 104)
        reset.isHidden = draft.current.isEmpty
        let cancel = ModernButton(variant: .secondary, horizontalPadding: 6, title: lang.t("device.cancel")) { [weak self] in self?.close() }
        cancel.pinSize(width: 86)
        let save = ModernButton(variant: .primary, horizontalPadding: 6, title: lang.t("device.save")) { [weak self] in self?.save() }
        save.pinSize(width: 86)
        return HubTheme.makeStack(
            [reset, HubTheme.makeSpacer(priority: .init(1)), cancel, save],
            orientation: .horizontal,
            alignment: .centerY,
            spacing: Self.tileGap
        )
    }

    private func updateSelection() {
        for (icon, button) in zip(DeviceIcon.allCases, iconButtons) {
            button.isSelected = draft.selection == .icon(icon)
        }
        iconButtons.last?.picture = picture
        iconButtons.last?.isSelected = draft.selection == .image
    }

    private func pickPicture() {
        guard let window = view.window else { return }
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.image]
        panel.allowsMultipleSelection = false
        panel.canChooseDirectories = false
        panel.beginSheetModal(for: window) { [weak self] response in
            MainActor.assumeIsolated {
                guard response == .OK, let url = panel.url else { return }
                self?.usePicture(at: url)
            }
        }
    }

    func usePicture(at url: URL) {
        guard let data = DeviceImage.png(contentsOf: url), let image = NSImage(data: data) else {
            NSSound.beep()
            return
        }
        draft.select(image: data)
        picture = image
        updateSelection()
    }

    func save() {
        let result = draft.result(name: nameField.stringValue)
        guard store.save(result.value, newImage: result.newImage, for: peer) else {
            NSSound.beep()
            return
        }
        onSaved()
        close()
    }

    func close() {
        guard let window = view.window else { return }
        if let parent = window.sheetParent {
            parent.endSheet(window)
        } else {
            window.close()
        }
    }

    override func cancelOperation(_ sender: Any?) { close() }

    // MARK: NSTextFieldDelegate

    func controlTextDidChange(_ notification: Notification) {
        guard nameField.stringValue.count > DeviceEditDraft.maxNameLength,
              (nameField.currentEditor() as? NSTextView)?.hasMarkedText() != true else { return }
        nameField.stringValue = String(nameField.stringValue.prefix(DeviceEditDraft.maxNameLength))
    }

    func control(_ control: NSControl, textView: NSTextView, doCommandBy selector: Selector) -> Bool {
        switch selector {
        case #selector(NSResponder.insertNewline(_:)):
            save()
            return true
        case #selector(NSResponder.cancelOperation(_:)):
            close()
            return true
        default:
            return false
        }
    }
}

/// The app has no Edit menu, so the sheet handles the usual text shortcuts itself.
final class DeviceEditorWindow: NSWindow {
    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        let modifiers = event.modifierFlags.intersection([.command, .shift, .option, .control])
        let key = event.charactersIgnoringModifiers?.lowercased() ?? ""
        let action: Selector?
        switch (modifiers, key) {
        case (.command, "x"): action = #selector(NSText.cut(_:))
        case (.command, "c"): action = #selector(NSText.copy(_:))
        case (.command, "v"): action = #selector(NSText.paste(_:))
        case (.command, "a"): action = #selector(NSResponder.selectAll(_:))
        case (.command, "z"): action = Selector(("undo:"))
        case ([.command, .shift], "z"): action = Selector(("redo:"))
        default: action = nil
        }
        if let action, NSApp.sendAction(action, to: nil, from: self) { return true }
        return super.performKeyEquivalent(with: event)
    }
}

/// One tile of the icon grid.
final class IconChoiceButton: HubActionControl {
    private let imageView = NSImageView()
    private let symbol: String

    var isSelected = false { didSet { refreshAppearance() } }
    var picture: NSImage? { didSet { refreshAppearance() } }

    init(size: CGFloat, symbol: String, label: String) {
        self.symbol = symbol
        super.init(frame: .zero)
        wantsLayer = true
        translatesAutoresizingMaskIntoConstraints = false
        tracksHover = true
        customAccessibilityRole = .radioButton
        customAccessibilityLabel = label
        toolTip = label
        focusRingCornerRadius = HubTheme.controlRadius
        layer?.cornerRadius = HubTheme.controlRadius
        layer?.cornerCurve = .continuous
        pinSize(width: size, height: size)
        imageView.translatesAutoresizingMaskIntoConstraints = false
        imageView.wantsLayer = true
        imageView.layer?.cornerRadius = HubTheme.smallRadius
        imageView.layer?.cornerCurve = .continuous
        imageView.layer?.masksToBounds = true
        addSubview(imageView)
        imageView.pinCenter(in: self)
        refreshAppearance()
    }

    required convenience init?(coder: NSCoder) { fatalError() }

    override func refreshAppearance() {
        super.refreshAppearance()
        customAccessibilityValue = isSelected ? 1 : 0
        effectiveAppearance.performAsCurrentDrawingAppearance {
            layer?.backgroundColor = (isSelected || isHovering ? HubTheme.s3 : HubTheme.s2).cgColor
        }
        if let picture {
            let scaled = picture.copy() as? NSImage ?? picture
            let side: CGFloat = isSelected ? 33 : 29
            scaled.size = NSSize(width: side, height: side)
            imageView.image = scaled
            imageView.contentTintColor = nil
        } else {
            imageView.image = LineIcon.image(named: symbol, size: 20)
            imageView.contentTintColor = isSelected ? HubTheme.accent : HubTheme.text
        }
    }
}
