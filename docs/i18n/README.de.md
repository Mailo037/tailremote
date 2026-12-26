<div align="center">

<br />

<img src="../assets/logo.png" width="88" height="88" alt="TailRemote" />

# TailRemote (Fork)

**Sieh und steuere deinen Computer aus jedem Browser, über Tailscale oder dein lokales Netzwerk.**

Ein inoffizieller Fork von [TailRemote von Lewis Orton](https://github.com/LewisOrton/tailremote), mit einem gemeinsamen Desktop-Fenster, Zugriffskontrolle für Zuschauer und einer Android-App.

**[Download](https://github.com/Mailo037/tailremote/releases/latest)** &nbsp;·&nbsp; **[Änderungsprotokoll](../../CHANGELOG.md)** &nbsp;·&nbsp; **[Originalprojekt](https://github.com/LewisOrton/tailremote)**

<sub>
<a href="../../README.md">English</a> · <b>Deutsch</b> · <a href="README.fr.md">Français</a> · <a href="README.es.md">Español</a> · <a href="README.pt.md">Português</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.zh-CN.md">简体中文</a> · <a href="README.zh-TW.md">繁體中文</a>
</sub>

</div>

<br />

Installiere TailRemote auf dem Computer, den du steuern willst. Öffne dann seinen Link oder scanne seinen QR-Code auf einem anderen Computer, Tablet oder Smartphone. Bild und Ton gehen direkt zwischen den beiden Geräten hin und her, ohne TailRemote-Konto und ohne Cloud-Server dazwischen.

## Was dieser Fork neu bringt

Dieser Fork basiert auf TailRemote 2.4.0.

- **Ein Desktop-Fenster:** Der Hub hat unter Windows, macOS und Linux das gleiche Design und den gleichen Code.
- **Zugriff für Zuschauer:** Wähle zwischen Vollzugriff, Nur zuschauen und Erst fragen. Du kannst einen Zuschauer jederzeit ändern oder trennen.
- **Android-App:** Computer speichern, QR-Codes scannen, sehen, wer online ist, Admin-Abfragen von Windows beantworten, Computer ausschalten und aufwecken und Computer sowie App aktualisieren.
- **Handy ansehen (Beta):** Gib den Bildschirm eines Android-Handys frei und sieh ihn im Browser eines anderen Geräts im selben WLAN oder über Tailscale. Vorerst nur zum Ansehen und ohne Ton.
- **Neues Viewer-Design:** ruhiges Grau und Schwarz, mit einer Werkzeugleiste, die du verschieben oder an jeden Rand andocken kannst.
- **Eigene Gerätenamen und Symbole:** Gib jedem Computer einen Namen, ein Symbol oder dein eigenes Bild.

Der schnelle Kern für Video, Audio und Netzwerk stammt aus dem Originalprojekt.

## Download

Die Dateien findest du in der [neuesten Version](https://github.com/Mailo037/tailremote/releases/latest).

| System | Braucht | Datei | Größe |
| :--- | :--- | :--- | ---: |
| **Windows** | Windows 10 oder 11 (x64) | `windows-x64-setup.exe` oder die portable `.zip` | 2,5 MB |
| **macOS** | macOS 13 oder neuer, Apple Silicon | `macos-arm64.dmg` | 4,1 MB |
| **Linux** | Ubuntu 24.04+ oder Debian mit Wayland (amd64, arm64) | `.deb` | 2,5 MB |
| **Android** (Viewer, Bildschirmfreigabe in Beta) | Android 8 oder neuer | `android.apk` | 0,6 MB |

Die Größen stammen von Version 2.11.0.

## Erste Schritte

1. **Installiere den Host** auf dem Computer, den du steuern willst.
   - **Windows:** Führe die Setup-Datei aus.
   - **macOS:** Zieh TailRemote in den Ordner „Programme“ und erlaube dann **Bildschirmaufnahme** und **Bedienungshilfen**.
   - **Linux:** Installiere die `.deb` und führe `systemctl --user enable --now tailremote-host.service` aus. Welche Desktops unterstützt werden, steht in [linux/README.md](../../linux/README.md).
2. **Wähle eine Verbindung.**
   - **Tailscale:** Aktiviere HTTPS-Zertifikate in der [Tailscale-Admin-Konsole](https://login.tailscale.com/admin/dns). Beide Geräte brauchen Zugang zu deinem Tailnet.
   - **LAN / VPN:** Stell TailRemote auf diesen Modus für dein Heimnetz, Headscale, NetBird, ZeroTier oder WireGuard.
3. **Verbinde dich.** Öffne den Link, den TailRemote anzeigt, oder scanne den QR-Code. Jeder moderne Browser funktioniert.

Wenn die Verbindung bei strengen Tailscale-Regeln oder einer Firewall hängen bleibt, erlaube `tcp:7443` und `udp:*` vom Viewer zum Host.

## Was es kann

- Den Bildschirm mit Hardware-HEVC oder H.264 streamen, mit bis zu 120 fps
- Den Ton des Computers abspielen
- Die Zwischenablage teilen und Dateien per Drag-and-drop senden
- Touch-Steuerung für Smartphones und Tablets
- Virtuelle Bildschirme hinzufügen, auch für Computer ohne Monitor
- Andere Computer in den Energiesparmodus versetzen, herunterfahren und wieder aufwecken, vom Desktop-Fenster und der Android-App aus
- Den Sperrbildschirm unter Windows und macOS aus der Ferne entsperren

Manche Funktionen hängen von deinem System und deiner Grafikkarte ab.

Aufwecken nutzt Wake-on-LAN. Am besten klappt es aus dem Energiesparmodus. Nach dem Herunterfahren muss Wake-on-LAN im BIOS des Computers eingeschaltet sein, und viele Computer wachen dann nur über ein Netzwerkkabel auf. Ein heruntergefahrener Mac lässt sich nicht aufwecken. Um einen Computer von einem anderen Ort aus zu wecken, muss in seinem Netzwerk ein weiterer Computer mit TailRemote an sein.

## Bestimme, wer was darf

Öffne in TailRemote **Zugriff** und wähle, was passiert, wenn sich jemand Neues verbindet.

- **Vollzugriff:** Die Person kann den Computer benutzen. Das ist nach der Installation eingestellt.
- **Nur zuschauen:** Sie kann zusehen und zuhören. Maus, Tastatur, Zwischenablage, Dateien und Bildschirmeinstellungen sind gesperrt.
- **Erst fragen:** Du gibst jeden neuen Zuschauer frei. Vergleiche die Anfragenummer, bevor du zustimmst. Anfragen verfallen nach 90 Sekunden.

Zuschauer können in den eigenen Fenstern von TailRemote nicht klicken oder tippen, auch nicht mit Vollzugriff. Vollzugriff umfasst trotzdem den Rest des Computers, auch das Terminal und den Task-Manager. Wähle **Nur zuschauen** oder **Erst fragen** für Leute, denen du nicht ganz vertraust.

## Updates

TailRemote sucht in den Releases dieses Forks nach neuen Versionen. Version 2.6.6 und älter fragen noch beim Originalprojekt nach, installiere deshalb 2.7.0 oder neuer einmal von Hand. Unter Arch Linux baust du das Paket selbst, daher gibt es dort keine automatischen Updates.

## Befehlszeile

```sh
tailremote status              # Adresse, Bildschirme und Geräte anzeigen
tailremote start               # Host starten (Linux: tailremote up)
tailremote stop                # Host stoppen (Linux: systemctl --user stop tailremote-host.service)
tailremote wake <device>       # Schlafenden Computer aufwecken
```

## Selbst bauen

Siehe [docs/DEVELOPMENT.md](../../docs/DEVELOPMENT.md) für den Host, [hub/README.md](../../hub/README.md) für das Desktop-Fenster und [tailrtc/README.md](../../tailrtc/README.md) für die Videoverbindung.

## Danksagung und Lizenz

TailRemote wurde von [Lewis Orton](https://github.com/LewisOrton) erschaffen. Dieser Fork wird von [Mailo037](https://github.com/Mailo037) gepflegt und steht in keiner Verbindung zum Originalprojekt oder zu Tailscale Inc. Bitte melde Probleme mit diesem Fork nicht beim Originalprojekt.

Die ursprünglichen Benchmarks, die Website und die nativen Apps findest du auf [tailremote.com](https://tailremote.com). Sie beschreiben die Originalversion, nicht diesen Fork.

Lizenziert unter [AGPL-3.0](../../LICENSE), wie das Original. Siehe auch [Lizenzen von Drittanbietern](../../THIRD_PARTY_LICENSES.md) und [Sicherheit](../../SECURITY.md).
