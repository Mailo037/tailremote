import AppKit
import XCTest
@testable import TailRemote

@MainActor
final class DevicePanelTests: XCTestCase {
    private var directory: URL!
    private var suiteName: String!
    private var defaults: UserDefaults!

    override func setUpWithError() throws {
        _ = NSApplication.shared
        directory = FileManager.default.temporaryDirectory
            .appendingPathComponent("DevicePanelTests-\(UUID().uuidString)", isDirectory: true)
        suiteName = "DevicePanelTests-\(UUID().uuidString)"
        defaults = try XCTUnwrap(UserDefaults(suiteName: suiteName))
    }

    override func tearDownWithError() throws {
        defaults.removePersistentDomain(forName: suiteName)
        try? FileManager.default.removeItem(at: directory)
    }

    private let peer = DesktopPeer(
        id: "node-1", name: "MacBook Pro", available: true, deviceType: "laptop",
        url: URL(string: "https://macbook.example.ts.net:7443")
    )

    private func makeStore() -> DeviceCustomizationStore {
        DeviceCustomizationStore(defaults: defaults, imageDirectory: directory)
    }

    private func makePicture(width: Int, height: Int) throws -> CGImage {
        let ctx = try XCTUnwrap(CGContext(
            data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 0,
            space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue
        ))
        ctx.setFillColor(CGColor(srgbRed: 1, green: 0, blue: 0, alpha: 1))
        ctx.fill(CGRect(x: 0, y: 0, width: width, height: height))
        return try XCTUnwrap(ctx.makeImage())
    }

    private var storedFiles: [String] {
        (try? FileManager.default.contentsOfDirectory(atPath: directory.path)) ?? []
    }

    // MARK: Storage

    func testCustomizationRoundTripsThroughDefaults() {
        XCTAssertEqual(makeStore().displayName(for: peer), "MacBook Pro")
        makeStore().save(DeviceCustomization(name: "Mein MacBook", icon: .gaming), for: peer)

        let reloaded = makeStore()
        XCTAssertEqual(reloaded.customization(for: peer), DeviceCustomization(name: "Mein MacBook", icon: .gaming))
        XCTAssertEqual(reloaded.displayName(for: peer), "Mein MacBook")

        reloaded.reset(peer)
        XCTAssertTrue(makeStore().all.isEmpty)
    }

    func testPictureIsStoredReplacedAndRemoved() throws {
        let store = makeStore()
        let png = try XCTUnwrap(DeviceImage.png(from: makePicture(width: 300, height: 200)))
        XCTAssertTrue(store.save(DeviceCustomization(), newImage: png, for: peer))
        let first = try XCTUnwrap(store.customization(for: peer).imageFile)
        XCTAssertEqual(storedFiles, [first])
        XCTAssertNotNil(makeStore().image(for: makeStore().customization(for: peer)))

        XCTAssertTrue(store.save(DeviceCustomization(name: "A"), newImage: png, for: peer))
        XCTAssertEqual(storedFiles.count, 1)
        XCTAssertNotEqual(storedFiles, [first])

        store.reset(peer)
        XCTAssertEqual(storedFiles, [])
    }

    func testKeyFallsBackToDNSNameAndIgnoresUnusableValues() {
        let noID = DesktopPeer(id: "", name: "X", available: true, url: URL(string: "https://box.example.ts.net:7443"))
        XCTAssertEqual(DeviceCustomizationStore.key(for: noID), "box.example.ts.net")
        XCTAssertEqual(DeviceCustomizationStore.key(for: peer), "node-1")
        XCTAssertFalse(makeStore().save(DeviceCustomization(name: "Y"), for: DesktopPeer(id: "", name: "X", available: true)))
        XCTAssertTrue(DeviceCustomization(dictionary: ["name": "", "icon": "toaster", "image": "../secret.png"]).isEmpty)
    }

    func testPictureIsCentreCroppedTo128Pixels() throws {
        XCTAssertEqual(DeviceImage.centreCrop(width: 300, height: 200), CGRect(x: 50, y: 0, width: 200, height: 200))
        XCTAssertEqual(DeviceImage.centreCrop(width: 200, height: 301), CGRect(x: 0, y: 50, width: 200, height: 200))
        let png = try XCTUnwrap(DeviceImage.png(from: makePicture(width: 640, height: 90)))
        let rep = try XCTUnwrap(NSBitmapImageRep(data: png))
        XCTAssertEqual([rep.pixelsWide, rep.pixelsHigh], [128, 128])

        let file = FileManager.default.temporaryDirectory.appendingPathComponent("\(UUID().uuidString).png")
        try Data("not an image".utf8).write(to: file)
        defer { try? FileManager.default.removeItem(at: file) }
        XCTAssertNil(DeviceImage.png(contentsOf: file))
    }

    // MARK: Editor rules

    func testUnchangedDraftKeepsNameAndIconAutomatic() {
        let draft = DeviceEditDraft(peer: peer, current: DeviceCustomization())
        XCTAssertEqual(draft.selection, .icon(.laptop))
        XCTAssertTrue(draft.result(name: "  MacBook Pro ").value.isEmpty)
        XCTAssertTrue(draft.result(name: "   ").value.isEmpty)
        XCTAssertEqual(draft.result(name: " Work ").value, DeviceCustomization(name: "Work"))
        XCTAssertEqual(draft.result(name: String(repeating: "a", count: 90)).value.name?.count, 64)
    }

    func testDraftIconAndPictureSelection() {
        var draft = DeviceEditDraft(peer: peer, current: DeviceCustomization(icon: .tv))
        XCTAssertEqual(draft.result(name: "").value, DeviceCustomization(icon: .tv))
        draft.select(.cloud)
        XCTAssertEqual(draft.result(name: "").value, DeviceCustomization(icon: .cloud))
        draft.select(image: Data([1]))
        XCTAssertEqual(draft.result(name: "").value, DeviceCustomization())
        XCTAssertEqual(draft.result(name: "").newImage, Data([1]))
        draft.select(.home)
        XCTAssertNil(draft.result(name: "").newImage)

        let picture = DeviceEditDraft(peer: peer, current: DeviceCustomization(imageFile: "a.png"))
        XCTAssertEqual(picture.selection, .image)
        XCTAssertEqual(picture.result(name: "").value, DeviceCustomization(imageFile: "a.png"))
    }

    // MARK: Icons and strings

    func testIconPathsStayInsideTheirGrid() {
        let grid = CGRect(x: 0, y: 0, width: 16, height: 16)
        let sets = DeviceIcon.allCases.map { ($0.rawValue, $0.shapes) } + HubGlyph.allCases.map { ($0.rawValue, $0.shapes) }
        for (name, shapes) in sets {
            for shape in shapes {
                XCTAssertFalse(shape.cgPath.isEmpty, name)
                XCTAssertTrue(grid.contains(shape.cgPath.boundingBoxOfPath), "\(name): \(shape.cgPath.boundingBoxOfPath)")
            }
            XCTAssertNotNil(HubTheme.symbolImage(LineIcon.prefix + name, size: 15), name)
        }
        XCTAssertEqual(DeviceIcon.allCases.count, 11)
    }

    func testArcFollowsTheRequestedSide() {
        let up = SVGPath.cgPath("M4 8a4 4 0 0 1 8 0").boundingBoxOfPath
        XCTAssertEqual(up.minY, 4, accuracy: 0.05)
        XCTAssertEqual(up.maxY, 8, accuracy: 0.05)
        let down = SVGPath.cgPath("M4 8A4 4 0 0 0 12 8").boundingBoxOfPath
        XCTAssertEqual(down.maxY, 12, accuracy: 0.05)
        let large = SVGPath.cgPath("M4.9 4.1a5 5 0 1 0 6.2 0").boundingBoxOfPath
        XCTAssertGreaterThan(large.height, 8)
    }

    func testEveryLanguageHasAllStringsAndIconNames() throws {
        let english = try XCTUnwrap(AppLanguage.strings["en"])
        XCTAssertEqual(AppLanguage.strings.count, 9)
        for (code, table) in AppLanguage.strings {
            for key in ["device.edit", "device.cancel", "ts.on", "ts.turnOnFailed", "status.lanOnly", "time.dayAgo"] {
                XCTAssertFalse(try XCTUnwrap(table[key], "\(code) \(key)").isEmpty)
            }
            XCTAssertEqual(table["device.iconNames"]?.components(separatedBy: "|").count, 12, code)
            XCTAssertTrue(try XCTUnwrap(table["time.dayAgo"]).contains("{n}"), code)
        }
        XCTAssertEqual(english["device.cancel"], "Cancel")
    }

    // MARK: Layout

    private func makeState(
        tailscale: TailscalePanelState,
        url: String? = nil,
        directEnabled: Bool = false,
        tab: HubViewModel.ShareTab = .tailscale,
        peers: [DesktopPeer] = [],
        customizations: [String: DeviceCustomization] = [:]
    ) -> HubState {
        HubState(
            languageCode: "en", deviceName: "Test Mac", remoteURL: url, networkError: nil, displayError: nil,
            screenRecording: true, accessibility: true, launchAtLogin: false, lockScreenAccess: false,
            connections: 0, peers: peers, incomingPeerIDs: [], connectingPeerIDs: [], wakingPeerIDs: [],
            peerWakeFeedback: [:], copiedPeerID: nil, discovering: false, discoveryError: nil, copied: false,
            directEnabled: directEnabled, directPort: 7444, directToken: "tok123",
            directInterfaces: [DirectNetworkInterface(name: "en0", address: "192.168.1.10", label: "Wi-Fi")],
            selectedDirectAddress: "192.168.1.10", directError: nil, directCopied: false, shareTab: tab,
            aiCopiedTarget: nil, updaterState: .idle, appVersion: "1.0.0",
            tailscale: tailscale, customizations: customizations
        )
    }

    func testCardAndRowMeasurements() throws {
        let model = HubViewModel(
            host: HostController(), onSyncTailnet: { $0() }, onOpenPeer: { _ in },
            onPeersUpdated: { _ in }, readRecent: { [:] }
        )
        let vc = HubViewController(model: model)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: HubTheme.windowWidth, height: 600), styleMask: [.titled], backing: .buffered, defer: false)
        window.contentViewController = vc
        let peers = [peer, DesktopPeer(id: "node-2", name: "Server", available: false, deviceType: "desktop")]
        let url = "https://test.example.ts.net:7443"

        func cardHeight(_ state: HubState) -> CGFloat {
            vc.render(state, force: true)
            window.layoutIfNeeded()
            return vc.shareCard.frame.height
        }
        XCTAssertEqual(cardHeight(makeState(tailscale: .init(state: .on), url: url, peers: peers)), 120)
        XCTAssertTrue(vc.tailscaleCard.powerButton.isHidden)
        XCTAssertEqual(vc.statusLabel.stringValue, AppLanguage.t("status.ready"))
        XCTAssertEqual(vc.peersCard.frame.height, 60 * 2 + 6)
        XCTAssertEqual(vc.shareCard.frame.width, 480)

        XCTAssertEqual(cardHeight(makeState(tailscale: .init(state: .off), url: url, directEnabled: true)), 120)
        XCTAssertFalse(vc.tailscaleCard.powerButton.isHidden)
        XCTAssertEqual(vc.tailscaleCard.powerButton.frame.height, 34)
        XCTAssertEqual(vc.statusLabel.stringValue, AppLanguage.t("status.lanOnly"))

        XCTAssertEqual(cardHeight(makeState(tailscale: .init(state: .on), url: url, directEnabled: true, tab: .direct)), 176)
        XCTAssertEqual(cardHeight(makeState(tailscale: .init(state: .on), url: url, tab: .direct)), 72)
    }

    func testDeviceMenuItemsFollowTheRowAction() {
        func titles(_ peer: DesktopPeer) -> [String] {
            let row = PeerRow(
                peer: peer, incoming: false, isConnecting: false,
                onConnect: { _ in }, onWake: { _ in }, onCopyURL: { _ in }, onOpenTroubleshooting: {}
            )
            return row.makeMenu().items.map(\.title)
        }
        let edit = AppLanguage.t("device.edit"), copy = AppLanguage.t("share.copyLink")
        XCTAssertEqual(titles(peer), [AppLanguage.t("devices.connect"), copy, edit])
        let lan = LANInterface(name: "en0", mac: "AA:BB:CC:DD:EE:FF", ip: "192.168.1.50", broadcast: "192.168.1.255", subnet: "192.168.1.0/24")
        XCTAssertEqual(titles(DesktopPeer(id: "a", name: "A", available: false, url: peer.url, lan: [lan])), [AppLanguage.t("devices.wake"), copy, edit])
        XCTAssertEqual(titles(DesktopPeer(id: "b", name: "B", available: false)), [edit])
    }
}
