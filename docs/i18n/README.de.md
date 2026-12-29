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
- **Android-App:** Computer speichern, QR-Codes scannen, sehen, wer online ist und ob dein Handy mit Tailscale verbunden ist, Admin-Abfragen von Windows beantworten, Computer ausschalten und aufwecken und Computer sowie App aktualisieren.
- **Handy ansehen (Beta):** Gib den Bildschirm eines Android-Handys frei und sieh ihn auf einem anderen Gerät im selben WLAN oder über Tailscale. Klicke in der Liste deines Windows-PCs beim Handy auf **Verbinden**, und das Handy fragt dich, ob du es erlaubst. Nach dem Einschalten der Android-Bedienungshilfe kannst du es auch steuern. Ab Android 10 kann auch der Wiedergabeton geteilt werden.
- **Netzwerkkarte:** Sieh in der Android-App und im Desktop-Hub, welche gespeicherten Computer im selben LAN sind wie das Handy oder dieser PC.
- **Handy anzeigen (Beta):** Gespeicherte Windows-PCs können das Handy in ihrer Geräteliste und Netzwerkkarte zeigen und mit einer Benachrichtigung nach seinem Bildschirm fragen, auch wenn die App geschlossen ist.
- **Neues Viewer-Design:** ruhiges Grau und Schwarz, mit einer Werkzeugleiste, die du verschieben oder an jeden Rand andocken kannst.
- **Eigene Gerätenamen und Symbole:** Wähle für jeden Computer einen Namen, ein Symbol oder dein eigenes Bild.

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
- Deine Computer im Terminal auflisten, öffnen und aktualisieren, auch mit KI-Agenten
- Admin-Abfragen von Windows (UAC) im Viewer oder über eine Benachrichtigung auf deinen anderen Computern und deinem Android-Handy beantworten, auch mit Passwort oder PIN

Manche Funktionen hängen von deinem System und deiner Grafikkarte ab.

Doppelklicke auf ein Gerät, um dich zu verbinden. Ist es aus, weckt TailRemote es zuerst auf und verbindet sich, sobald es an ist. Willst du es nur aufwecken, nutze sein Menü.

Aufwecken nutzt Wake-on-LAN. Am besten klappt es aus dem Energiesparmodus. Nach dem Herunterfahren muss Wake-on-LAN im BIOS des Computers eingeschaltet sein, und viele Computer wachen dann nur über ein Netzwerkkabel auf. Ein heruntergefahrener Mac lässt sich nicht aufwecken. Um einen Computer von einem anderen Ort aus zu wecken, muss in seinem Netzwerk ein weiterer Computer mit TailRemote an sein.

## Tastenkürzel gehen an den anderen Computer

Unter Windows bekommt ein Computer, den du aus dem TailRemote-Fenster öffnest, auch Alt+Tab, die Windows-Taste und ihre Kürzel, Strg+Esc, Alt+F4 und die Druck-Taste. Klicke zuerst in seinen Bildschirm. Um sie wieder auf diesem Computer zu nutzen, klicke auf ein anderes Fenster oder die Taskleiste. Strg+Alt+Entf und die Lautstärketasten bleiben immer auf diesem Computer. Beide Computer brauchen diese Version. In einem Browser-Tab sowie unter macOS und Linux geht das nur im Vollbild in Chrome oder Edge.

## Sieh, wie deine Geräte verbunden sind

Unter **Meine Geräte** wechselt der Knopf oben rechts zwischen Liste und Karte. Die Karte zeigt diesen Computer, deine anderen Geräte und wie lange jedes zum Antworten braucht. Zieh die Geräte dorthin, wo du sie haben willst, oder zieh an der leeren Fläche, um die ganze Karte zu drehen. Klicke auf ein Gerät, um dich zu verbinden oder seinen Namen und sein Symbol zu ändern.

Ist bei einem Gerät **Direktes Netzwerk** an und es ist im selben Netzwerk, zeigt die Karte eine zweite Linie für **LAN**. Klicke auf eine Linie, um diesen Weg für das Gerät zu bevorzugen, oder klicke auf das Gerät und zieh den Weg nach oben. TailRemote wechselt zurück zu Tailscale, wenn das Gerät nicht über LAN antwortet. Tailscale bleibt der Standard, weil es alles verschlüsselt. Über LAN werden die Seite und der Passcode unverschlüsselt gesendet, bevorzuge es also nur in Netzwerken, denen du vertraust. Schalte **Automatisch** ein, um TailRemote die Wahl zu überlassen: Es nimmt den stabileren und schnelleren Weg, und LAN nur, wenn es deutlich schneller ist.

Sind zwei deiner anderen Geräte im selben Netzwerk, dieser Computer aber nicht, zeigt die Karte auch die Linien für **LAN** und **Tailscale** zwischen ihnen, mit ihren Zeiten. Der genutzte Weg ist durchgezogen. Die Zeiten kommen von einem der beiden, und das muss ein Windows-PC mit dieser Version sein.

## Computer ohne Tailscale erreichen

Hat einer deiner Windows-PCs in seinem lokalen Netzwerk einen Computer, der kein Tailscale nutzt, zeigen deine Liste und die Karte ihn auch, zusammen mit dem PC, hinter dem er steht. Klicke auf **Verbinden**, und der PC dazwischen leitet alles weiter. Du brauchst kein weiteres Konto und keine Webseite.

- Beim Computer ohne Tailscale muss **Direktes Netzwerk** an sein. Er fragt beim ersten Mal nach seinem Zugangscode.
- Der PC dazwischen muss an sein, diese Version haben und dir **Vollzugriff** geben.
- Du willst ihn nicht sehen? Wähle ihn auf der Karte aus und klicke auf **Verbergen**. **Anzeigen** unter den Geräten holt ihn zurück.

Bild, Ton und Eingaben bleiben auf dem ganzen Weg verschlüsselt. Die Seite und der Zugangscode sind zwischen den beiden Computern im lokalen Netzwerk nicht verschlüsselt, nutze das also nur in Netzwerken, denen du vertraust.

## Halte deine Adressen privat

Das TailRemote-Fenster macht QR-Codes und Adressen unscharf. Klicke darauf, um sie zu sehen, und klicke noch einmal, um sie wieder zu verbergen. Auch wenn du eine andere Seite öffnest, sind sie wieder unscharf. Der Knopf neben **Link kopieren** macht einen QR-Code größer.

## Bestimme, wer was darf

Öffne in TailRemote **Zugriff** und wähle, was passiert, wenn sich jemand Neues verbindet.

- **Vollzugriff:** Die Person kann den Computer benutzen. Das ist nach der Installation eingestellt.
- **Nur zuschauen:** Sie kann zusehen und zuhören. Maus, Tastatur, Zwischenablage, Dateien und Bildschirmeinstellungen sind gesperrt.
- **Erst fragen:** Du gibst jeden neuen Zuschauer frei. Vergleiche die Anfragenummer, bevor du zustimmst. Anfragen verfallen nach 90 Sekunden.

Zuschauer können in den eigenen Fenstern von TailRemote nicht klicken oder tippen, auch nicht mit Vollzugriff. Vollzugriff umfasst trotzdem den Rest des Computers, auch das Terminal und den Task-Manager. Wähle **Nur zuschauen** oder **Erst fragen** für Leute, denen du nicht ganz vertraust.

## Windows-Abfragen von einem anderen Gerät beantworten

Fragt Windows nach einer Bestätigung, kann TailRemote die Abfrage auf deinen anderen Computern und auf deinem Android-Handy zeigen. Du gibst das Passwort oder die PIN dort ein, ohne dich erst zu verbinden.

1. Öffne auf dem PC, der fragt, **Benachrichtigungen** und wähle die Geräte, die antworten dürfen. Schalte außerdem **Fernentsperrung** ein.
2. Öffne auf den anderen Computern **Benachrichtigungen** und schalte **Auf diesem PC benachrichtigen** ein. Öffne in der Android-App **Anfragen** und schalte den PC ein.

Deine Computer brauchen dafür Tailscale. Die Android-App geht auch ohne, im selben WLAN oder LAN wie ein Windows-PC: Stell TailRemote auf dem PC auf **LAN / VPN**, scanne den QR-Code mit der App, öffne in der App **Anfragen** und erlaube dann das Handy auf dem PC unter **Benachrichtigungen**. Der QR-Code enthält den Schlüssel des PCs, deshalb kann niemand sonst im Netzwerk deine Antworten lesen oder ändern. Den PC vom Handy aus zu aktualisieren, geht genauso.

Wähle nur deine eigenen Geräte: Sie können dann Änderungen am ganzen PC bestätigen. Erlaube eine Abfrage nur, wenn du sie selbst ausgelöst hast.

## Updates

Öffne in TailRemote **Einstellungen → Über TailRemote**, um zu sehen, welche Version auf diesem Computer und auf deinen anderen Geräten läuft, und um sie zu aktualisieren. In der Android-App findest du das unter **Einstellungen → Über TailRemote**. Unter Windows kannst du dort **Automatisch aktualisieren** einschalten. Dann werden Updates installiert, wenn niemand verbunden ist. Ist TailRemote installiert, schalte auch **Fernentsperrung** ein, weil Windows sonst nach einer Bestätigung fragt.

TailRemote sucht in den Releases dieses Forks nach neuen Versionen. Version 2.6.6 und älter fragen noch beim Originalprojekt nach, installiere deshalb 2.7.0 oder neuer einmal von Hand. Unter Arch Linux baust du das Paket selbst, daher gibt es dort keine automatischen Updates.

## Befehlszeile

`tailremote` funktioniert in jedem Terminal unter Windows, macOS und Linux.

```sh
tailremote devices             # Computer auflisten, wer online ist und welche Version läuft
tailremote info <device>       # Version, Adresse und Bildschirme eines Computers zeigen
tailremote connect <device>    # Seinen Bildschirm öffnen
tailremote ssh <device>        # Dort ein Terminal öffnen (mit Befehl wird nur dieser ausgeführt)
tailremote update --check      # Nach einem Update suchen (mit Gerät: dort)
tailremote update <device>     # Auf diesem Gerät installieren (ohne Namen: hier)
tailremote wake <device>       # Schlafenden Computer aufwecken
tailremote status              # Zeigen, wie das Teilen auf diesem Computer läuft
tailremote start               # Host starten (Linux: tailremote up)
tailremote stop                # Host stoppen
```

Unter Linux stoppst du den Host mit `systemctl --user stop tailremote-host.service`.

`<device>` ist der Name, den `tailremote devices` anzeigt. Diese Befehle finden andere Computer über Tailscale.

`tailremote ssh` nutzt das `ssh`-Programm deines Systems und deine vorhandenen Schlüssel oder dein Passwort. Der andere Computer muss SSH annehmen: **OpenSSH-Server** unter Windows, **Entfernte Anmeldung** unter macOS, ein SSH-Server oder `tailscale set --ssh` unter Linux.

**Für KI-Agenten und Skripte:** Häng `--json` an `devices`, `info`, `connect`, `update` oder `status` an. Die Antwort hat auf jedem System dieselben Felder. Exit-Code 0 heißt erledigt, 1 fehlgeschlagen, 2 falsch benutzt. [SKILL.md](../../SKILL.md) ist eine fertige Anleitung für Agenten.

## Danksagung und Lizenz

TailRemote wurde von [Lewis Orton](https://github.com/LewisOrton) erschaffen. Dieser Fork wird von [Mailo037](https://github.com/Mailo037) gepflegt und steht in keiner Verbindung zum Originalprojekt oder zu Tailscale Inc. Bitte melde Probleme mit diesem Fork nicht beim Originalprojekt.

Die ursprünglichen Benchmarks, die Website und die nativen Apps findest du auf [tailremote.com](https://tailremote.com). Sie beschreiben die Originalversion, nicht diesen Fork.

Lizenziert unter [AGPL-3.0](../../LICENSE), wie das Original. Siehe auch [Lizenzen von Drittanbietern](../../THIRD_PARTY_LICENSES.md), [Sicherheit](../../SECURITY.md) und [wie du es selbst baust](../../BUILD.md).
