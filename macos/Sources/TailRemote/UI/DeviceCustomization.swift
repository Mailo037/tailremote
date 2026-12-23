import AppKit
import ImageIO

/// Name and icon a user gave a device in "My Devices". Display only: host identity, wake, and window
/// matching keep using the original name.
struct DeviceCustomization: Equatable, Sendable {
    var name: String?
    var icon: DeviceIcon?
    /// File name inside the store's image directory.
    var imageFile: String?

    var isEmpty: Bool { name == nil && icon == nil && imageFile == nil }

    init(name: String? = nil, icon: DeviceIcon? = nil, imageFile: String? = nil) {
        self.name = name
        self.icon = icon
        self.imageFile = imageFile
    }

    init(dictionary: [String: String]) {
        name = dictionary["name"].flatMap { $0.isEmpty ? nil : $0 }
        icon = dictionary["icon"].flatMap(DeviceIcon.init(rawValue:))
        // Only a plain file name is accepted, never a path.
        imageFile = dictionary["image"].flatMap { file in
            file.isEmpty || file != (file as NSString).lastPathComponent ? nil : file
        }
    }

    var dictionary: [String: String] {
        var out: [String: String] = [:]
        out["name"] = name
        out["icon"] = icon?.rawValue
        out["image"] = imageFile
        return out
    }
}

/// Stores device names and icons per user on this Mac only. Nothing here is sent to the host or other devices.
@MainActor
final class DeviceCustomizationStore {
    static let shared: DeviceCustomizationStore = {
        #if !TAILREMOTE_RELEASE_APP || TAILREMOTE_UI_TEST
        if UITestHarness.isEnabled(CommandLine.arguments) {
            return .temporary()
        }
        #endif
        return DeviceCustomizationStore(
            defaults: .standard,
            imageDirectory: SettingsStore.defaultURL.deletingLastPathComponent().appendingPathComponent("device-icons", isDirectory: true)
        )
    }()

    static let defaultsKey = "DeviceCustomizations"

    private let defaults: UserDefaults?
    private let imageDirectory: URL
    private(set) var all: [String: DeviceCustomization] = [:]
    private var images: [String: NSImage] = [:]

    /// Pass `nil` defaults to keep everything in memory.
    init(defaults: UserDefaults?, imageDirectory: URL) {
        self.defaults = defaults
        self.imageDirectory = imageDirectory
        let stored = defaults?.dictionary(forKey: Self.defaultsKey) as? [String: [String: String]] ?? [:]
        all = stored.mapValues(DeviceCustomization.init(dictionary:)).filter { !$0.value.isEmpty }
    }

    static func temporary() -> DeviceCustomizationStore {
        DeviceCustomizationStore(
            defaults: nil,
            imageDirectory: FileManager.default.temporaryDirectory
                .appendingPathComponent("tailremote-device-icons-\(UUID().uuidString)", isDirectory: true)
        )
    }

    /// Stable peer ID, or the DNS name for peers without one.
    nonisolated static func key(for peer: DesktopPeer) -> String {
        peer.id.isEmpty ? (peer.url?.host ?? "") : peer.id
    }

    func customization(for peer: DesktopPeer) -> DeviceCustomization {
        all[Self.key(for: peer)] ?? DeviceCustomization()
    }

    func displayName(for peer: DesktopPeer) -> String {
        customization(for: peer).name ?? peer.name
    }

    func image(for customization: DeviceCustomization) -> NSImage? {
        guard let file = customization.imageFile else { return nil }
        if let cached = images[file] { return cached }
        guard let image = NSImage(contentsOf: imageDirectory.appendingPathComponent(file)) else { return nil }
        images[file] = image
        return image
    }

    /// Saves `value`; `newImage` (PNG data) replaces the stored picture. Returns false if the picture could not be written.
    @discardableResult
    func save(_ value: DeviceCustomization, newImage: Data? = nil, for peer: DesktopPeer) -> Bool {
        let key = Self.key(for: peer)
        guard !key.isEmpty else { return false }
        var next = value
        if let newImage {
            let file = "\(UUID().uuidString).png"
            do {
                try FileManager.default.createDirectory(at: imageDirectory, withIntermediateDirectories: true)
                try newImage.write(to: imageDirectory.appendingPathComponent(file), options: .atomic)
            } catch {
                NSLog("TailRemote device icon: %@", error.localizedDescription)
                return false
            }
            next.imageFile = file
        }
        if let old = all[key]?.imageFile, old != next.imageFile {
            try? FileManager.default.removeItem(at: imageDirectory.appendingPathComponent(old))
            images[old] = nil
        }
        all[key] = next.isEmpty ? nil : next
        defaults?.set(all.mapValues(\.dictionary), forKey: Self.defaultsKey)
        return true
    }

    func reset(_ peer: DesktopPeer) {
        save(DeviceCustomization(), for: peer)
    }
}

enum DeviceImage {
    static let pixelSize = 128

    /// Largest centred square inside an image.
    static func centreCrop(width: Int, height: Int) -> CGRect {
        let side = min(width, height)
        return CGRect(x: (width - side) / 2, y: (height - side) / 2, width: side, height: side)
    }

    /// Decodes an image file, crops it to a centred square, and returns it as a 128x128 PNG.
    static func png(contentsOf url: URL) -> Data? {
        let options: [CFString: Any] = [
            kCGImageSourceCreateThumbnailFromImageAlways: true,
            kCGImageSourceCreateThumbnailWithTransform: true,
            kCGImageSourceThumbnailMaxPixelSize: 1024
        ]
        guard let source = CGImageSourceCreateWithURL(url as CFURL, nil),
              let image = CGImageSourceCreateThumbnailAtIndex(source, 0, options as CFDictionary) else { return nil }
        return png(from: image)
    }

    static func png(from image: CGImage) -> Data? {
        guard let square = image.cropping(to: centreCrop(width: image.width, height: image.height)),
              let ctx = CGContext(
                data: nil,
                width: pixelSize,
                height: pixelSize,
                bitsPerComponent: 8,
                bytesPerRow: 0,
                space: CGColorSpace(name: CGColorSpace.sRGB)!,
                bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue
              ) else { return nil }
        ctx.interpolationQuality = .high
        ctx.draw(square, in: CGRect(x: 0, y: 0, width: pixelSize, height: pixelSize))
        guard let scaled = ctx.makeImage() else { return nil }
        return NSBitmapImageRep(cgImage: scaled).representation(using: .png, properties: [:])
    }
}

/// What the device editor has selected, separate from its window so the save rules can be tested.
struct DeviceEditDraft: Equatable {
    enum Selection: Equatable {
        case icon(DeviceIcon)
        case image
    }

    static let maxNameLength = 64

    let originalName: String
    let current: DeviceCustomization
    private(set) var selection: Selection
    private(set) var newImage: Data?
    private var iconTouched = false

    init(peer: DesktopPeer, current: DeviceCustomization) {
        self.originalName = peer.name
        self.current = current
        self.selection = current.imageFile != nil
            ? .image
            : .icon(current.icon ?? .automatic(deviceType: peer.deviceType))
    }

    mutating func select(_ icon: DeviceIcon) {
        selection = .icon(icon)
        iconTouched = true
    }

    mutating func select(image: Data) {
        selection = .image
        newImage = image
    }

    /// An empty or unchanged name and an untouched automatic icon stay without an override.
    func result(name rawName: String) -> (value: DeviceCustomization, newImage: Data?) {
        let name = String(rawName.trimmingCharacters(in: .whitespacesAndNewlines).prefix(Self.maxNameLength))
        var value = DeviceCustomization(name: name.isEmpty || name == originalName ? nil : name)
        switch selection {
        case .image:
            value.imageFile = newImage == nil ? current.imageFile : nil
            return (value, newImage)
        case .icon(let icon):
            value.icon = iconTouched || current.icon != nil ? icon : nil
            return (value, nil)
        }
    }
}
