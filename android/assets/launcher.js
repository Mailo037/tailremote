import { installGestures } from './gestures.js';
import { createInfoScreen, hostStatus } from './info.js';
import { createPromptsScreen } from './prompts.js';
import { followRun, hasWakeRoute, readLan, startRun, wakeRelays } from './power.js';
import { createShareCard, readSharedPhones } from './share.js';
import { isDisconnected, isTailnetUrl, needsTailscale, tailscaleNotice } from './tailnet.js';
import { isNewerVersion, lanKey, updateRow, updateTarget } from './updates.js';

export const DICT = {
  en: {
    'empty.title': 'No devices yet',
    'empty.sub': 'Scan the QR code in TailRemote on your PC or enter your Tailscale/LAN address.',
    'action.addHost': 'Add device',
    'action.scanQr': 'Scan QR code',
    'action.editHost': 'Edit device',
    'action.cancel': 'Cancel',
    'action.save': 'Save',
    'action.connect': 'Connect',
    'action.remove': 'Remove device',
    'action.confirmRemove': 'Tap again to remove',
    'action.setDefault': 'Open when the app starts',
    'start.on': '{name} now opens when the app starts',
    'start.off': 'The app starts with the device list again',
    'action.retry': 'Retry',
    'field.address': 'Address',
    'field.name': 'Name (optional)',
    'field.icon': 'Icon',
    'icon.desktop': 'Desktop',
    'icon.laptop': 'Laptop',
    'icon.gaming': 'Gaming',
    'icon.server': 'Server',
    'icon.terminal': 'Terminal',
    'icon.home': 'Home',
    'icon.work': 'Work',
    'icon.tv': 'TV',
    'icon.cloud': 'Cloud',
    'icon.phone': 'Mobile',
    'icon.studio': 'Media',
    'icon.custom': 'Custom image',
    'error.invalidUrl': 'Enter a valid address, e.g. my-pc.ts.net:7443',
    'error.unreachable': 'Could not reach {host}',
    'setting.autoConnect': 'Connect automatically',
    'setting.autoConnectSub': 'As soon as the app opens',
    'setting.device': 'Start device',
    'setting.phonePresence': 'Show this phone (beta)',
    'setting.phonePresenceSub': 'Your PCs list this phone and can ask to see its screen, even when the app is closed',
    'setting.connection': 'Connection',
    'devices.title': 'My devices',
    'network.mapTitle': 'Network',
    'network.legend': 'Blue means same network',
    'network.thisPhone': 'This phone',
    'network.same': 'Same network',
    'network.other': 'Other network',
    'nav.label': 'Main navigation',
    'nav.devices': 'Devices',
    'nav.settings': 'Settings',
    'nav.requests': 'Requests',
    'prompts.empty': 'No open prompts',
    'prompts.emptySub': 'When Windows asks for a password, a PIN, or your approval on one of your PCs, answer it here.',
    'prompts.asks': 'Asks for approval',
    'prompts.asksCode': 'Asks for a password',
    'prompts.title': '{name} asks for approval',
    'prompts.code': 'Enter password or PIN',
    'prompts.codeNote': 'Typed into the prompt on {name}, never saved.',
    'prompts.allow': 'Allow',
    'prompts.deny': 'Deny',
    'prompts.sending': 'Answering on {name}…',
    'prompts.failed': 'Could not answer on {name}. Try again.',
    'prompts.retry': 'Windows is still asking. Check your entry and try again.',
    'prompts.unreachable': 'Turn on Remote Unlock in TailRemote on {name} to answer from here.',
    'prompts.notify': 'Notifications',
    'prompts.notifySub': 'For the PCs you turn on, this phone notifies you even when the app is closed.',
    'prompts.ready': 'Ready',
    'prompts.refused': 'Allow this phone in TailRemote on {name} under Notifications',
    'prompts.old': 'Update TailRemote on {name} first',
    'lan.scan': 'Over LAN this needs a Windows PC with TailRemote 2.7.3. Then scan its QR code again.',
    'lan.passcode': '{name} has a new QR code. Scan it again.',
    'prompts.blocked': 'Notifications are off',
    'prompts.blockedSub': 'Android does not show prompts yet',
    'prompts.battery': 'Run in the background',
    'prompts.batterySub': 'Otherwise Android may delay prompts',
    'prompts.permit': 'Allow',
    'share.group': 'This phone',
    'share.title': 'Share this screen',
    'share.beta': 'Beta',
    'share.idle': 'Your PCs can connect to this phone. Control needs one Android permission.',
    'share.told': 'Now in the list on {names}. Press Connect there.',
    'share.manual': 'Address and code for other devices',
    'share.phone': 'Shares its screen',
    'share.waiting': 'Open the address on the other device and enter the code.',
    'share.watched': '{name} is watching',
    'share.offline': 'Connect this phone to Wi-Fi or Tailscale so that others can reach it.',
    'share.failed': 'Sharing did not start. Try again.',
    'share.code': 'Code',
    'share.kind.lan': 'Wi-Fi / LAN',
    'share.kind.tailscale': 'Tailscale',
    'share.kind.vpn': 'VPN',
    'share.start': 'Share screen',
    'share.control': 'Allow control',
    'share.stop': 'Stop sharing',
    'share.newCode': 'New code',
    'setting.about': 'About',
    'updates.pcs': 'My PCs',
    'updates.all': 'Update all',
    'updates.current': 'v{ver} · Up to date',
    'updates.version': 'v{ver}',
    'updates.available': 'v{ver} · v{next} available',
    'updates.offline': 'v{ver} · Offline',
    'updates.error': 'v{ver} · Update failed',
    'update.preparing': 'Preparing update…',
    'update.restarting': 'Restarting…',
    'update.done': '{name} now runs v{ver}',
    'update.timeout': '{name} did not come back with the new version',
    'power.wake': 'Wake up',
    'power.sleep': 'Sleep',
    'power.shutdown': 'Shut down',
    'power.warning': 'No device was found that can wake this PC remotely. You may need to turn it back on in person.',
    'power.question.sleep': 'Put {name} to sleep anyway?',
    'power.question.shutdown': 'Shut down {name} anyway?',
    'power.confirmShutdown': 'Tap again to shut down',
    'power.running.wake': 'Waking up…',
    'power.running.sleep': 'Going to sleep…',
    'power.running.shutdown': 'Shutting down…',
    'power.force': 'Someone else is signed in on {name}. Shut down again to do it anyway.',
    'power.failed': 'That did not work on {name}',
    'power.otherNetwork': 'To wake {name}, this phone or another PC that is on must be in its network',
    'power.late.wake': '{name} did not wake up. After a shutdown, Wake-on-LAN must be on in its BIOS.',
    'power.late.sleep': '{name} is still online',
    'power.late.shutdown': '{name} is still on. An open program may be holding it up.',
    'action.refresh': 'Refresh',
    'action.close': 'Close',
    'action.more': 'Options for {name}',
    'action.options': 'Options',
    'qr.torch': 'Flashlight',
    'status.online': 'Online',
    'status.offline': 'Offline',
    'status.checking': 'Checking…',
    'status.needsTailscale': 'Needs Tailscale',
    'ts.on': 'Connected',
    'ts.off': 'Off',
    'ts.missing': 'Not installed',
    'ts.onSub': 'Tailnet active',
    'ts.lanOnly': 'Only LAN devices are reachable',
    'ts.openApp': 'Open Tailscale',
    'ts.installApp': 'Install Tailscale',
    'ts.offSub': 'Turn it on to see and reach your PCs',
    'ts.missingSub': 'Install it to see and reach your PCs from anywhere',
    'ts.connectOff': '{name} can only be reached through Tailscale, which is off on this phone.',
    'ts.connectMissing': '{name} can only be reached through Tailscale, which is not installed on this phone.',
    'ts.connectAnyway': 'Connect anyway',
    'ts.open': 'Open',
    'ts.install': 'Install',
    'update.check': 'Check for updates',
    'update.install': 'Update to v{ver}',
    'update.installShort': 'Update',
    'update.available': 'Update v{ver} available',
    'update.downloading': 'Downloading v{ver}… {pct}%',
    'update.verifying': 'Verifying update…',
    'update.installing': 'Installing update…',
    'update.checking': 'Checking for updates…',
    'update.upToDate': '{name} is up to date (v{ver})',
    'update.started': 'Updating {name}…',
    'update.failed': 'Update check failed',
    'update.approvalRequired': 'Approve this device on {name} under Access first',
    'update.accessDenied': 'Full control permission required on {name}',
    'qr.title': 'Scan QR code',
    'qr.hint': 'Point your camera at the QR code in TailRemote on your PC',
    'qr.starting': 'Starting camera…',
    'qr.denied': 'Camera permission denied. Allow camera access or choose a photo.',
    'qr.unsupported': 'Live QR scanning is unavailable on this device. Choose a photo or paste the link.',
    'qr.notFound': 'No TailRemote QR code found in this image',
    'qr.invalid': 'Not a valid TailRemote address',
    'qr.detected': 'QR code scanned',
    'qr.fromPhoto': 'Scan from photo',
    'appUpdate.chipCurrent': 'Up to date',
    'appUpdate.chipUpdate': 'Update',
    'appUpdate.chipError': 'Error',
    'appUpdate.upToDate': 'You have the latest version',
    'appUpdate.available': 'Version v{ver} available',
    'appUpdate.checking': 'Checking for updates…',
    'appUpdate.downloading': 'Downloading update… {pct}%',
    'appUpdate.verifying': 'Verifying APK…',
    'appUpdate.installing': 'Opening installer…',
    'appUpdate.permission': 'Allow installs from TailRemote in settings, then return',
    'appUpdate.updateBtn': 'Update now',
    'appUpdate.upToDateToast': 'TailRemote App v{ver} is up to date',
    'appUpdate.failed': 'Could not check for app updates',
    'info.power': 'Power',
    'info.awake': 'Stay awake',
    'info.awakeSub': 'This PC does not go to sleep by itself. The screen may turn off.',
    'action.back': 'Back',
    'action.info': 'Info',
    'setting.general': 'General',
    'setting.language': 'Language',
    'setting.languageSystem': 'System',
    'info.loading': 'Loading…',
    'info.status': 'Status',
    'info.lastConnected': 'Last connected',
    'info.lastSeen': 'Last online',
    'info.never': 'Never',
    'info.uptime': 'Running for',
    'info.days': '{d} d {h} h',
    'info.hours': '{h} h {m} min',
    'info.minutes': '{m} min',
    'info.system': 'System',
    'info.resources': 'Resources',
    'info.cpu': 'Processor',
    'info.memory': 'Memory',
    'info.storage': 'Storage {name}',
    'info.free': '{free} of {total} free',
    'info.battery': 'Battery',
    'info.percent': '{pct} %',
    'info.charging': '{pct} % · Charging',
    'info.tsStarting': 'Starting…',
    'info.tsSignIn': 'Signed out',
    'info.tsUpdatingChip': 'Updating…',
    'info.tsUpdating': 'The connection can drop for a moment',
    'info.tsCurrent': 'v{ver} · Up to date',
    'info.tsEnough': 'v{ver} is enough',
    'info.tsAvailable': 'v{ver} is enough · v{next} available',
    'info.tsRequired': 'v{ver} is too old. TailRemote needs v{min} or newer.',
    'info.tsUpdate': 'Update Tailscale',
    'info.tsUpdateNote': 'The update interrupts the connection to this PC for a moment.',
    'info.tsByHand': 'You can only update Tailscale on the PC itself.',
    'info.tsDone': 'Tailscale on {name} is now v{ver}',
    'info.tsFailed': '{name} could not update Tailscale',
    'info.tsLate': '{name} did not come back with a newer Tailscale',
  },
  de: {
    'empty.title': 'Noch keine Geräte',
    'empty.sub': 'Scanne den QR-Code in TailRemote auf deinem PC oder gib deine Tailscale-/LAN-Adresse ein.',
    'action.addHost': 'Gerät hinzufügen',
    'action.scanQr': 'QR-Code scannen',
    'action.editHost': 'Gerät bearbeiten',
    'action.cancel': 'Abbrechen',
    'action.save': 'Speichern',
    'action.connect': 'Verbinden',
    'action.remove': 'Gerät entfernen',
    'action.confirmRemove': 'Nochmal tippen zum Entfernen',
    'action.setDefault': 'Beim App-Start öffnen',
    'start.on': '{name} öffnet sich jetzt beim App-Start',
    'start.off': 'Die App startet wieder mit der Geräteliste',
    'action.retry': 'Erneut',
    'field.address': 'Adresse',
    'field.name': 'Name (optional)',
    'field.icon': 'Icon',
    'icon.desktop': 'Desktop',
    'icon.laptop': 'Laptop',
    'icon.gaming': 'Gaming',
    'icon.server': 'Server',
    'icon.terminal': 'Terminal',
    'icon.home': 'Zuhause',
    'icon.work': 'Arbeit',
    'icon.tv': 'Fernseher',
    'icon.cloud': 'Cloud',
    'icon.phone': 'Mobil',
    'icon.studio': 'Medien',
    'icon.custom': 'Eigenes Bild',
    'error.invalidUrl': 'Bitte eine gültige Adresse eingeben, z. B. mein-pc.ts.net:7443',
    'error.unreachable': '{host} nicht erreichbar',
    'setting.autoConnect': 'Automatisch verbinden',
    'setting.autoConnectSub': 'Sobald die App geöffnet wird',
    'setting.device': 'Startgerät',
    'setting.phonePresence': 'Dieses Handy anzeigen (Beta)',
    'setting.phonePresenceSub': 'Deine PCs zeigen dieses Handy und können nach dem Bildschirm fragen, auch wenn die App geschlossen ist',
    'setting.connection': 'Verbindung',
    'devices.title': 'Meine Geräte',
    'network.mapTitle': 'Netzwerk',
    'network.legend': 'Blau bedeutet gleiches Netzwerk',
    'network.thisPhone': 'Dieses Handy',
    'network.same': 'Gleiches Netzwerk',
    'network.other': 'Anderes Netzwerk',
    'nav.label': 'Hauptnavigation',
    'nav.devices': 'Geräte',
    'nav.settings': 'Einstellungen',
    'nav.requests': 'Anfragen',
    'prompts.empty': 'Keine offenen Abfragen',
    'prompts.emptySub': 'Fragt Windows auf einem deiner PCs nach Passwort, PIN oder Bestätigung, antwortest du hier.',
    'prompts.asks': 'Fragt nach Bestätigung',
    'prompts.asksCode': 'Fragt nach Passwort',
    'prompts.title': '{name} fragt nach Bestätigung',
    'prompts.code': 'Passwort oder PIN eingeben',
    'prompts.codeNote': 'Wird auf {name} in die Abfrage getippt und nie gespeichert.',
    'prompts.allow': 'Zulassen',
    'prompts.deny': 'Ablehnen',
    'prompts.sending': 'Antwort geht an {name}…',
    'prompts.failed': 'Antworten auf {name} hat nicht geklappt. Versuche es erneut.',
    'prompts.retry': 'Windows fragt noch immer. Prüfe die Eingabe und versuche es erneut.',
    'prompts.unreachable': 'Aktiviere „Fernentsperrung“ in TailRemote auf {name}, um von hier aus zu antworten.',
    'prompts.notify': 'Benachrichtigungen',
    'prompts.notifySub': 'Bei eingeschalteten PCs meldet sich dieses Handy auch, wenn die App geschlossen ist.',
    'prompts.ready': 'Bereit',
    'prompts.refused': 'Erlaube dieses Handy in TailRemote auf {name} unter Benachrichtigungen',
    'prompts.old': 'Aktualisiere zuerst TailRemote auf {name}',
    'lan.scan': 'Im WLAN braucht das einen Windows-PC mit TailRemote 2.7.3. Scanne danach seinen QR-Code neu.',
    'lan.passcode': '{name} hat einen neuen QR-Code. Scanne ihn neu.',
    'prompts.blocked': 'Benachrichtigungen sind aus',
    'prompts.blockedSub': 'Android zeigt Abfragen noch nicht an',
    'prompts.battery': 'Im Hintergrund laufen',
    'prompts.batterySub': 'Sonst kommen Abfragen eventuell verspätet',
    'prompts.permit': 'Erlauben',
    'share.group': 'Dieses Handy',
    'share.title': 'Bildschirm freigeben',
    'share.beta': 'Beta',
    'share.idle': 'Deine PCs können dieses Handy verbinden. Zum Steuern braucht Android eine Berechtigung.',
    'share.told': 'Steht jetzt in der Liste auf {names}. Klicke dort auf Verbinden.',
    'share.manual': 'Adresse und Code für andere Geräte',
    'share.phone': 'Teilt den Bildschirm',
    'share.waiting': 'Öffne die Adresse auf dem anderen Gerät und gib den Code ein.',
    'share.watched': '{name} schaut zu',
    'share.offline': 'Verbinde dieses Handy mit WLAN oder Tailscale, damit andere es erreichen.',
    'share.failed': 'Die Freigabe ist nicht gestartet. Versuche es erneut.',
    'share.code': 'Code',
    'share.kind.lan': 'WLAN / LAN',
    'share.kind.tailscale': 'Tailscale',
    'share.kind.vpn': 'VPN',
    'share.start': 'Freigeben',
    'share.control': 'Steuern erlauben',
    'share.stop': 'Freigabe beenden',
    'share.newCode': 'Neuer Code',
    'setting.about': 'Über TailRemote',
    'updates.pcs': 'Meine PCs',
    'updates.all': 'Alle updaten',
    'updates.current': 'v{ver} · Aktuell',
    'updates.version': 'v{ver}',
    'updates.available': 'v{ver} · v{next} verfügbar',
    'updates.offline': 'v{ver} · Offline',
    'updates.error': 'v{ver} · Update fehlgeschlagen',
    'update.preparing': 'Update wird vorbereitet…',
    'update.restarting': 'Startet neu…',
    'update.done': '{name} läuft jetzt mit v{ver}',
    'update.timeout': '{name} hat sich nicht mit der neuen Version zurückgemeldet',
    'power.wake': 'Aufwecken',
    'power.sleep': 'Energie sparen',
    'power.shutdown': 'Herunterfahren',
    'power.warning': 'Kein Gerät zum Aufwecken im Netzwerk gefunden. Du musst den PC eventuell vor Ort wieder einschalten.',
    'power.question.sleep': '{name} trotzdem in den Energiesparmodus versetzen?',
    'power.question.shutdown': '{name} trotzdem herunterfahren?',
    'power.confirmShutdown': 'Nochmal tippen zum Herunterfahren',
    'power.running.wake': 'Wacht auf…',
    'power.running.sleep': 'Geht schlafen…',
    'power.running.shutdown': 'Fährt herunter…',
    'power.force': 'Auf {name} ist noch jemand angemeldet. Fahre noch einmal herunter, um es trotzdem zu tun.',
    'power.failed': 'Das hat auf {name} nicht geklappt',
    'power.otherNetwork': 'Zum Aufwecken von {name} muss dieses Handy oder ein anderer eingeschalteter PC in dessen Netzwerk sein',
    'power.late.wake': '{name} ist nicht aufgewacht. Nach dem Herunterfahren muss Wake-on-LAN im BIOS eingeschaltet sein.',
    'power.late.sleep': '{name} ist noch online',
    'power.late.shutdown': '{name} ist noch an. Vielleicht hält ein offenes Programm es auf.',
    'action.refresh': 'Aktualisieren',
    'action.close': 'Schließen',
    'action.more': 'Optionen für {name}',
    'action.options': 'Optionen',
    'qr.torch': 'Taschenlampe',
    'status.online': 'Online',
    'status.offline': 'Offline',
    'status.checking': 'Prüfe…',
    'status.needsTailscale': 'Braucht Tailscale',
    'ts.on': 'Verbunden',
    'ts.off': 'Aus',
    'ts.missing': 'Nicht installiert',
    'ts.onSub': 'Tailnet aktiv',
    'ts.lanOnly': 'Nur Geräte im LAN erreichbar',
    'ts.openApp': 'Tailscale öffnen',
    'ts.installApp': 'Tailscale installieren',
    'ts.offSub': 'Schalte es ein, um deine PCs zu sehen und zu erreichen',
    'ts.missingSub': 'Installiere es, um deine PCs von überall zu sehen und zu erreichen',
    'ts.connectOff': '{name} ist nur über Tailscale erreichbar, und das ist auf diesem Handy aus.',
    'ts.connectMissing': '{name} ist nur über Tailscale erreichbar, und das ist auf diesem Handy nicht installiert.',
    'ts.connectAnyway': 'Trotzdem verbinden',
    'ts.open': 'Öffnen',
    'ts.install': 'Installieren',
    'update.check': 'Nach Updates suchen',
    'update.install': 'Auf v{ver} updaten',
    'update.installShort': 'Updaten',
    'update.available': 'Update v{ver} verfügbar',
    'update.downloading': 'Lädt v{ver}… {pct}%',
    'update.verifying': 'Update wird geprüft…',
    'update.installing': 'Update wird installiert…',
    'update.checking': 'Suche nach Updates…',
    'update.upToDate': '{name} ist aktuell (v{ver})',
    'update.started': '{name} wird aktualisiert…',
    'update.failed': 'Update-Prüfung fehlgeschlagen',
    'update.approvalRequired': 'Bitte dieses Gerät erst auf {name} unter Zugriff erlauben',
    'update.accessDenied': 'Vollzugriff auf {name} erforderlich',
    'qr.title': 'QR-Code scannen',
    'qr.hint': 'Richte die Kamera auf den QR-Code in TailRemote auf deinem PC',
    'qr.starting': 'Kamera wird gestartet…',
    'qr.denied': 'Kamerazugriff verweigert. Erlaube die Kamera oder wähle ein Foto.',
    'qr.unsupported': 'Live-QR-Scan auf diesem Gerät nicht verfügbar. Wähle ein Foto oder füge den Link ein.',
    'qr.notFound': 'Kein TailRemote-QR-Code in diesem Bild gefunden',
    'qr.invalid': 'Keine gültige TailRemote-Adresse im QR-Code',
    'qr.detected': 'QR-Code erkannt',
    'qr.fromPhoto': 'Aus Foto scannen',
    'appUpdate.chipCurrent': 'Aktuell',
    'appUpdate.chipUpdate': 'Update',
    'appUpdate.chipError': 'Fehler',
    'appUpdate.upToDate': 'Du hast die neueste Version',
    'appUpdate.available': 'Version v{ver} verfügbar',
    'appUpdate.checking': 'Suche nach Updates…',
    'appUpdate.downloading': 'Update wird geladen… {pct}%',
    'appUpdate.verifying': 'APK wird geprüft…',
    'appUpdate.installing': 'Installer wird geöffnet…',
    'appUpdate.permission': 'Bitte Installation aus dieser App erlauben und zurückkehren',
    'appUpdate.updateBtn': 'Jetzt aktualisieren',
    'appUpdate.upToDateToast': 'TailRemote App v{ver} ist aktuell',
    'appUpdate.failed': 'App-Update-Prüfung fehlgeschlagen',
    'info.power': 'Energie',
    'info.awake': 'Wach halten',
    'info.awakeSub': 'Der PC geht nicht von selbst in den Energiesparmodus. Der Bildschirm darf ausgehen.',
    'action.back': 'Zurück',
    'action.info': 'Info',
    'setting.general': 'Allgemein',
    'setting.language': 'Sprache',
    'setting.languageSystem': 'System',
    'info.loading': 'Wird geladen…',
    'info.status': 'Status',
    'info.lastConnected': 'Zuletzt verbunden',
    'info.lastSeen': 'Zuletzt online',
    'info.never': 'Noch nie',
    'info.uptime': 'Läuft seit',
    'info.days': '{d} T. {h} Std.',
    'info.hours': '{h} Std. {m} Min.',
    'info.minutes': '{m} Min.',
    'info.system': 'System',
    'info.resources': 'Auslastung',
    'info.cpu': 'Prozessor',
    'info.memory': 'Arbeitsspeicher',
    'info.storage': 'Speicher {name}',
    'info.free': '{free} von {total} frei',
    'info.battery': 'Akku',
    'info.percent': '{pct} %',
    'info.charging': '{pct} % · Lädt',
    'info.tsStarting': 'Startet…',
    'info.tsSignIn': 'Abgemeldet',
    'info.tsUpdatingChip': 'Wird aktualisiert…',
    'info.tsUpdating': 'Die Verbindung kann kurz abbrechen',
    'info.tsCurrent': 'v{ver} · Aktuell',
    'info.tsEnough': 'v{ver} reicht aus',
    'info.tsAvailable': 'v{ver} reicht aus · v{next} verfügbar',
    'info.tsRequired': 'v{ver} ist zu alt. TailRemote braucht mindestens v{min}.',
    'info.tsUpdate': 'Tailscale updaten',
    'info.tsUpdateNote': 'Das Update unterbricht die Verbindung zu diesem PC kurz.',
    'info.tsByHand': 'Tailscale lässt sich nur direkt auf dem PC updaten.',
    'info.tsDone': 'Tailscale auf {name} ist jetzt v{ver}',
    'info.tsFailed': '{name} konnte Tailscale nicht updaten',
    'info.tsLate': '{name} hat sich nicht mit einem neueren Tailscale zurückgemeldet',
  },
};

const SVG_NS = 'http://www.w3.org/2000/svg';

export const HOST_ICONS = {
  desktop: [
    ['rect', { x: '1.75', y: '2.5', width: '12.5', height: '8.5', rx: '2', class: 'iconFill' }],
    ['path', { d: 'M5.5 13.75h5M8 11v2.75' }],
  ],
  laptop: [
    ['rect', { x: '2.75', y: '3', width: '10.5', height: '7.5', rx: '1.75', class: 'iconFill' }],
    ['path', { d: 'M1.5 12.75h13' }],
  ],
  gaming: [
    ['path', { d: 'M3.5 5.25h9a2.5 2.5 0 0 1 2.4 3.2l-.7 2.6a1.75 1.75 0 0 1-3.1.6l-1-1.3H5.9l-1 1.3a1.75 1.75 0 0 1-3.1-.6l-.7-2.6a2.5 2.5 0 0 1 2.4-3.2Z', class: 'iconFill' }],
    ['path', { d: 'M5.25 7.75v2M4.25 8.75h2M10.75 8h.01M12 9.25h.01' }],
  ],
  server: [
    ['rect', { x: '2.25', y: '2.25', width: '11.5', height: '4.75', rx: '1.5', class: 'iconFill' }],
    ['rect', { x: '2.25', y: '9', width: '11.5', height: '4.75', rx: '1.5', class: 'iconFill' }],
    ['path', { d: 'M4.75 4.6h.01M4.75 11.4h.01M8.5 4.6h2.75M8.5 11.4h2.75' }],
  ],
  terminal: [
    ['rect', { x: '1.75', y: '2.5', width: '12.5', height: '11', rx: '2', class: 'iconFill' }],
    ['path', { d: 'M4.5 6.25 6.75 8 4.5 9.75M8 10h3.25' }],
  ],
  home: [
    ['path', { d: 'M2.5 7.5 8 2.75 13.5 7.5v5a1.5 1.5 0 0 1-1.5 1.5H4a1.5 1.5 0 0 1-1.5-1.5Z', class: 'iconFill' }],
    ['path', { d: 'M6.5 14v-3.5h3V14' }],
  ],
  work: [
    ['rect', { x: '2', y: '5', width: '12', height: '8.5', rx: '2', class: 'iconFill' }],
    ['path', { d: 'M5.75 5V3.75A1.25 1.25 0 0 1 7 2.5h2a1.25 1.25 0 0 1 1.25 1.25V5M2 9h12' }],
  ],
  tv: [
    ['rect', { x: '1.5', y: '3.25', width: '13', height: '8.75', rx: '2', class: 'iconFill' }],
    ['path', { d: 'M5 14h6' }],
  ],
  cloud: [
    ['path', { d: 'M4.75 12.75h7a2.5 2.5 0 0 0 .4-4.97 3.75 3.75 0 0 0-7.2-.93A2.75 2.75 0 0 0 4.75 12.75Z', class: 'iconFill' }],
  ],
  phone: [
    ['rect', { x: '4.25', y: '1.75', width: '7.5', height: '12.5', rx: '1.8', class: 'iconFill' }],
    ['path', { d: 'M7 11.75h2' }],
  ],
  studio: [
    ['rect', { x: '2', y: '2.75', width: '12', height: '10.5', rx: '2', class: 'iconFill' }],
    ['path', { d: 'M6.75 6.25 10.5 8l-3.75 1.75Z' }],
  ],
};

export const HOST_ICON_KEYS = Object.keys(HOST_ICONS);

// Same shapes as UI_ICONS in hub/ui/icons.js, plus the ones only the phone needs.
const UI_ICONS = {
  brand: [
    ['rect', { x: '2', y: '3', width: '12', height: '8.2', rx: '1.8', class: 'iconFill' }],
    ['path', { d: 'M5.75 13.5h4.5M8 11.2v2.3' }],
  ],
  lan: [
    ['circle', { cx: '8', cy: '8', r: '5.8', class: 'iconFill' }],
    ['path', { d: 'M2.5 8h11M8 2.2c1.7 1.6 2.5 3.6 2.5 5.8S9.7 12.2 8 13.8C6.3 12.2 5.5 10.2 5.5 8S6.3 3.8 8 2.2Z' }],
  ],
  close: [
    ['path', { d: 'M4.25 4.25 11.75 11.75M11.75 4.25 4.25 11.75' }],
  ],
  check: [
    ['path', { d: 'M3.25 8.5 6.5 11.75 12.75 4.75' }],
  ],
  refresh: [
    ['path', { d: 'M13.25 8A5.25 5.25 0 1 1 11.7 4.3M13.25 2.75v2.5h-2.5' }],
  ],
  chevronDown: [
    ['path', { d: 'M4.25 6.25 8 10l3.75-3.75' }],
  ],
  chevronLeft: [
    ['path', { d: 'M9.75 4.25 6 8l3.75 3.75' }],
  ],
  info: [
    ['circle', { cx: '8', cy: '8', r: '5.8', class: 'iconFill' }],
    ['path', { d: 'M8 7.5v3.25M8 5.25h.01' }],
  ],
  language: [
    ['path', { d: 'M3.5 2.25h9A1.5 1.5 0 0 1 14 3.75v6a1.5 1.5 0 0 1-1.5 1.5H8.25L5 13.75v-2.5H3.5A1.5 1.5 0 0 1 2 9.75v-6a1.5 1.5 0 0 1 1.5-1.5Z', class: 'iconFill' }],
    ['path', { d: 'M6 9l2-4.5L10 9M6.7 7.5h2.6' }],
  ],
  more: [
    ['circle', { cx: '3.75', cy: '8', r: '1', fill: 'currentColor', stroke: 'none' }],
    ['circle', { cx: '8', cy: '8', r: '1', fill: 'currentColor', stroke: 'none' }],
    ['circle', { cx: '12.25', cy: '8', r: '1', fill: 'currentColor', stroke: 'none' }],
  ],
  edit: [
    ['path', { d: 'M10.8 2.8a1.5 1.5 0 0 1 2.1 2.1l-6.6 6.6-2.9.8.8-2.9 6.6-6.6Z', class: 'iconFill' }],
  ],
  power: [
    ['path', { d: 'M8 2.25v5.25M5 4.1a5.25 5.25 0 1 0 6 0' }],
  ],
  sleep: [
    ['path', { d: 'M13.2 9.6A5.6 5.6 0 0 1 6.4 2.8a5.6 5.6 0 1 0 6.8 6.8Z', class: 'iconFill' }],
  ],
  connect: [
    ['path', { d: 'M6 3.75h6.25V10M12.25 3.75 5.25 10.75M4.5 6.25H3.75a1.5 1.5 0 0 0-1.5 1.5v4.5a1.5 1.5 0 0 0 1.5 1.5h4.5a1.5 1.5 0 0 0 1.5-1.5v-.75' }],
  ],
  download: [
    ['path', { d: 'M8 2.5v7.5M5 7.25 8 10.25 11 7.25M3 12.75h10' }],
  ],
  image: [
    ['rect', { x: '2', y: '3', width: '12', height: '10', rx: '1.8', class: 'iconFill' }],
    ['circle', { cx: '5.5', cy: '6.25', r: '1' }],
    ['path', { d: 'M2.75 11.5 6 8.25 8.5 10.75 10.75 8.5 13.25 11' }],
  ],
  settings: [
    ['path', { d: 'M6.34 3.6L6.73 1.73L9.27 1.73L9.66 3.6A4.7 4.7 0 0 1 10.98 4.37L12.8 3.76L14.07 5.96L12.64 7.23A4.7 4.7 0 0 1 12.64 8.77L14.07 10.04L12.8 12.24L10.98 11.63A4.7 4.7 0 0 1 9.66 12.4L9.27 14.27L6.73 14.27L6.34 12.4A4.7 4.7 0 0 1 5.02 11.63L3.2 12.24L1.93 10.04L3.36 8.77A4.7 4.7 0 0 1 3.36 7.23L1.93 5.96L3.2 3.76L5.02 4.37A4.7 4.7 0 0 1 6.34 3.6Z', class: 'iconFill' }],
    ['circle', { cx: '8', cy: '8', r: '1.9' }],
  ],
  bell: [
    ['path', { d: 'M4 7a4 4 0 0 1 8 0c0 3 1.25 3.75 1.25 4.5H2.75C2.75 10.75 4 10 4 7Z', class: 'iconFill' }],
    ['path', { d: 'M6.75 13.75h2.5' }],
  ],
  shield: [
    ['path', { d: 'M8 2.1 13 4.2v3.6c0 3.1-2 5.2-5 6.1-3-.9-5-3-5-6.1V4.2L8 2.1Z', class: 'iconFill' }],
  ],
  auto: [
    ['path', { d: 'M9 2 3.75 9H8l-1 5 5.25-7H8Z', class: 'iconFill' }],
  ],
  remove: [
    ['path', { d: 'M4 5.25h8l-.65 7.35a1.5 1.5 0 0 1-1.5 1.4H6.15a1.5 1.5 0 0 1-1.5-1.4Z', class: 'iconFill' }],
    ['path', { d: 'M2.75 5.25h10.5M6.25 5.25V3.5a1 1 0 0 1 1-1h1.5a1 1 0 0 1 1 1v1.75M6.75 8v3.25M9.25 8v3.25' }],
  ],
  plus: [
    ['path', { d: 'M8 3.25v9.5M3.25 8h9.5' }],
  ],
  scan: [
    ['path', { d: 'M2.5 5.5V4a1.5 1.5 0 0 1 1.5-1.5h1.5M10.5 2.5H12A1.5 1.5 0 0 1 13.5 4v1.5M13.5 10.5V12a1.5 1.5 0 0 1-1.5 1.5h-1.5M5.5 13.5H4A1.5 1.5 0 0 1 2.5 12v-1.5' }],
    ['rect', { x: '5.25', y: '5.25', width: '2.25', height: '2.25', rx: '0.4' }],
    ['rect', { x: '8.5', y: '8.5', width: '2.25', height: '2.25', rx: '0.4' }],
  ],
  torch: [
    ['path', { d: 'M9.25 1.75 4 8.75h3.75L6.75 14.25 12 7.25H8.25Z', class: 'iconFill' }],
  ],
};

export function resolveHostIconKey(host, livePlatform = '') {
  if (host?.icon && HOST_ICONS[host.icon]) return host.icon;
  const plat = String(livePlatform || host?.platform || '').toLowerCase();
  if (plat === 'macos' || plat === 'darwin') return 'laptop';
  if (plat === 'linux') return 'server';
  return 'desktop';
}

/** The language of the app: the chosen one, or the one of the phone if the app has it. */
export function pickLanguage(chosen, system) {
  if (DICT[chosen]) return chosen;
  return String(system || '').toLowerCase().startsWith('de') ? 'de' : 'en';
}

const LANGUAGE_NAMES = { en: 'English', de: 'Deutsch' };
const LANGUAGE_FLAGS = { en: '🇬🇧', de: '🇩🇪' };
let lang = pickLanguage('', navigator.language);

function t(key, vars) {
  let str = DICT[lang]?.[key] ?? DICT.en[key] ?? key;
  if (vars) {
    for (const [k, v] of Object.entries(vars)) str = str.replaceAll('{' + k + '}', String(v));
  }
  return str;
}

const $ = (id) => document.getElementById(id);
const nativeBridge = window.TailRemoteNative || null;

const STORAGE_HOSTS = 'tailremote.mobile.hosts';
const STORAGE_SETTINGS = 'tailremote.mobile.settings';

let hosts = [];
let settings = { autoConnect: false, defaultHostId: '', language: '', phonePresence: false, mapClosed: false };
const statusById = new Map();
const updateBusyIds = new Set();
let tailscaleStatus = { state: 'unknown', installed: false, ip: '' };
// PCs that answered although Tailscale is off here, for example through a router. They do not need it.
const reachedWithoutTailscale = new Set();
// Right after Tailscale connects, its names and routes need a moment. Silence means nothing until then.
const TAILSCALE_SETTLE_MS = 8000;
const TAILSCALE_RETRY_MS = 1500;
let tailscaleSettledAt = 0;
// The PC to open as soon as it answers: { id, until }. Any touch cancels it.
const CONNECT_WAIT_MS = 2 * 60 * 1000;
let connectWhenReached = null;
let updatePollTimer = 0;
// PCs that install an update right now: id -> { from: version before, until: time limit }.
const updatesRunning = new Map();
const UPDATE_TIMEOUT_MS = 10 * 60 * 1000;
// PCs that wake up or turn off right now: id -> the run from startRun().
const powerRuns = new Map();
// PCs where someone else is signed in. The next Shut down goes ahead anyway.
const forceShutdown = new Set();
let editingId = null;
let selectedIcon = '';
let selectedCustomImage = '';
let lastFailedUrl = '';
let toastTimer = 0;
const SCREENS = { devices: 'Devices', requests: 'Requests', settings: 'Settings' };
const SCREEN_ORDER = Object.keys(SCREENS);
let activeScreen = 'devices'; // or `info`, which belongs to the Devices tab
let gestures = null;
// PCs that have not answered the last check yet, and who waits for all of them.
const pendingPings = new Set();
let pingWaiters = [];
const REFRESH_MIN_MS = 600;
const REFRESH_MAX_MS = 6000;
// When a PC went on or off: id -> time. Its status blinks for a moment.
const changedAt = new Map();
const CHANGE_MS = 1800;
let openPrompts = 0;
let openSwipeRow = null;
// Answers of the PCs build the lists anew. While a finger is down that would swallow its tap or swipe.
let fingerDown = false;
let staleLists = false;
let flushTimer = 0;
const TAP_MS = 60; // the click comes shortly after the finger lifts
const SWIPE_CLOSE_MS = 240;
const CONFIRM_MS = 2400;

let appUpdateState = {
  currentVersion: '',
  latestVersion: '',
  updateAvailable: false,
  apkUrl: '',
  phase: 'idle', // idle | checking | available | downloading | verifying | installing | permission | error
  progress: 0,
  error: '',
};

let qrState = {
  open: false,
  mode: 'connect', // connect | fill
  stream: null,
  track: null,
  torchOn: false,
  detector: null,
  rafId: 0,
  lastScanAt: 0,
  scanning: false,
};

export function normalizeHostUrl(raw) {
  const trimmed = String(raw || '').trim();
  if (!trimmed) return null;
  let candidate = trimmed;
  if (!/^https?:\/\//i.test(candidate)) {
    const isLanIp = /^(?:10\.|192\.168\.|172\.(?:1[6-9]|2\d|3[01])\.|127\.|localhost\b|\[?::1\]?)/i.test(candidate);
    candidate = (isLanIp ? 'http://' : 'https://') + candidate;
  }
  try {
    const u = new URL(candidate);
    if (!u.hostname) return null;
    if (!u.port) u.port = '7443';
    return u.toString().replace(/\/$/, '');
  } catch {
    return null;
  }
}

export function extractScannedHostUrl(raw) {
  const text = String(raw || '').trim();
  if (!text) return null;
  const trMatch = text.match(/tailremote:\/\/[^\s]+/i);
  if (trMatch) {
    try {
      const u = new URL(trMatch[0]);
      const inner = u.searchParams.get('url');
      if (inner) return normalizeHostUrl(inner);
    } catch {}
  }
  const httpMatch = text.match(/https?:\/\/[^\s]+/i);
  if (httpMatch) {
    return normalizeHostUrl(httpMatch[0]);
  }
  if (!/\s/.test(text) && (text.includes('.') || text.includes(':') || /^localhost\b/i.test(text))) {
    return normalizeHostUrl(text);
  }
  return null;
}

function originOfUrl(url) {
  try {
    const u = new URL(url);
    return u.origin;
  } catch {
    return '';
  }
}

function displayHostAddress(url) {
  try {
    const u = new URL(url);
    return u.host + (u.pathname !== '/' && !lanKey(url) ? u.pathname : '');
  } catch {
    return url;
  }
}

function defaultHostName(url) {
  try {
    const u = new URL(url);
    return u.hostname.replace(/\.ts\.net$/i, '');
  } catch {
    return url;
  }
}

function loadData() {
  try {
    const rawHosts = nativeBridge?.getHosts ? nativeBridge.getHosts() : localStorage.getItem(STORAGE_HOSTS);
    const parsed = rawHosts ? JSON.parse(rawHosts) : [];
    hosts = Array.isArray(parsed) ? parsed.filter((h) => h && h.id && h.url) : [];
  } catch {
    hosts = [];
  }
  try {
    const rawSettings = nativeBridge?.getSettings ? nativeBridge.getSettings() : localStorage.getItem(STORAGE_SETTINGS);
    const parsed = rawSettings ? JSON.parse(rawSettings) : {};
    settings = {
      autoConnect: Boolean(parsed?.autoConnect),
      defaultHostId: typeof parsed?.defaultHostId === 'string' ? parsed.defaultHostId : '',
      language: DICT[parsed?.language] ? parsed.language : '',
      phonePresence: Boolean(parsed?.phonePresence),
      mapClosed: Boolean(parsed?.mapClosed),
    };
  } catch {
    settings = { autoConnect: false, defaultHostId: '', language: '', phonePresence: false, mapClosed: false };
  }
}

function saveData() {
  const hJson = JSON.stringify(hosts);
  const sJson = JSON.stringify(settings);
  try {
    if (nativeBridge?.saveHosts) nativeBridge.saveHosts(hJson);
    else localStorage.setItem(STORAGE_HOSTS, hJson);
    if (nativeBridge?.saveSettings) nativeBridge.saveSettings(sJson);
    else localStorage.setItem(STORAGE_SETTINGS, sJson);
  } catch {}
}

/** `kind` is `error`, `busy` for something that runs or worked, or empty. */
function showToast(msg, kind = '', ms = 2400) {
  const el = $('toast');
  el.textContent = msg;
  el.className = 'toast' + (kind ? ' ' + kind : '') + (el.classList.contains('visible') ? ' visible' : '');
  el.hidden = false;
  requestAnimationFrame(() => el.classList.add('visible'));
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => {
    el.classList.remove('visible');
    setTimeout(() => {
      if (!el.classList.contains('visible')) el.hidden = true;
    }, 200);
  }, ms);
}

function waitsForTailscale(host) {
  return needsTailscale(host, statusById.get(host.id), tailscaleStatus, reachedWithoutTailscale.has(host.id));
}

function connectWhenOnline(host) {
  connectWhenReached = { id: host.id, until: Date.now() + CONNECT_WAIT_MS };
}

/** Asks first when the connection would only fail, because Tailscale is off on this phone. */
function connectToHost(host) {
  if (!host?.url) return;
  if (waitsForTailscale(host)) openTailscaleMenu(host);
  else openSession(host);
}

function openSession(host) {
  connectWhenReached = null;
  host.lastConnectedAt = Date.now();
  if (!settings.defaultHostId) settings.defaultHostId = host.id;
  saveData();
  if (nativeBridge?.connectHost) {
    nativeBridge.connectHost(host.url);
  } else {
    location.href = host.url;
  }
}

function createIcon(name) {
  const svg = document.createElementNS(SVG_NS, 'svg');
  svg.setAttribute('viewBox', '0 0 16 16');
  svg.setAttribute('class', 'icon');
  svg.setAttribute('aria-hidden', 'true');
  for (const [tag, attrs] of HOST_ICONS[name] || UI_ICONS[name] || HOST_ICONS.desktop) {
    const node = document.createElementNS(SVG_NS, tag);
    for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, v);
    svg.append(node);
  }
  return svg;
}

function setButton(btn, icon, label) {
  btn.replaceChildren(createIcon(icon), element('span', '', label));
}

function createHostIcon(host) {
  if (typeof host.customIcon === 'string' && host.customIcon.startsWith('data:image/')) {
    const img = document.createElement('img');
    img.src = host.customIcon;
    img.alt = '';
    return img;
  }
  return createIcon(resolveHostIconKey(host, statusById.get(host.id)?.platform));
}

function hostLabel(host) {
  return host.name || defaultHostName(host.url);
}

function autoConnectHost() {
  return hosts.find((h) => h.id === settings.defaultHostId) || hosts[0] || null;
}

function showScreen(name) {
  if (!SCREENS[name] && name !== 'info') return;
  closeSwipeRow();
  const tab = name === 'info' ? 'devices' : name;
  const before = screenElement(activeScreen);
  activeScreen = name;
  for (const [key, id] of Object.entries(SCREENS)) $('tab' + id).setAttribute('aria-current', key === tab ? 'page' : 'false');
  const next = screenElement(name);
  if (next !== before) {
    before.hidden = true;
    // After a swipe the screen is already in its place.
    next.classList.toggle('enter', next.hidden);
    next.hidden = false;
  }
  gestures?.reset();
  syncNativeOverlayFlag();
}

function screenElement(name) {
  return $(name === 'info' ? 'screenInfo' : 'screen' + SCREENS[name]);
}

/** The screen a swipe leads to. From the Info screen that is only the device list. */
function screenBeside(step) {
  if (activeScreen === 'info') return step < 0 ? 'devices' : '';
  return SCREEN_ORDER[SCREEN_ORDER.indexOf(activeScreen) + step] || '';
}

function element(tag, className, text = '') {
  const el = document.createElement(tag);
  if (className) el.className = className;
  if (text) el.textContent = text;
  return el;
}

function hostStatusOf(host) {
  return hostStatus(statusById.get(host.id), {
    power: powerRuns.get(host.id)?.action,
    updating: updatesRunning.has(host.id),
    needsTailscale: waitsForTailscale(host),
  });
}

const infoScreen = createInfoScreen({
  t,
  $,
  native: nativeBridge,
  language: () => lang,
  getHost: (id) => hosts.find((h) => h.id === id),
  getStatus: (host) => statusById.get(host?.id),
  statusOf: hostStatusOf,
  hostLabel,
  hostAddress: displayHostAddress,
  errorText: hostErrorText,
  createAction: (host) => (waitsForTailscale(host) ? createTailscaleButton() : createHostAction(host)),
  showToast,
  element,
});

function openInfo(host) {
  infoScreen.open(host.id);
  screenElement('info').scrollTop = 0;
  showScreen('info');
}

const promptsScreen = createPromptsScreen({
  t,
  $,
  native: nativeBridge,
  getHosts: () => hosts,
  waitsForTailscale,
  hostLabel,
  hostVersion: (host) => statusById.get(host.id)?.version || host.version || '',
  createHostIcon,
  createIcon,
  saveData,
  runsInBackground: () => settings.phonePresence,
  onCount(count) {
    $('requestsBadge').hidden = count === 0;
    // On this screen the prompt itself appears. Elsewhere only the dot would tell.
    if (count > openPrompts && activeScreen !== 'requests') showScreen('requests');
    openPrompts = count;
  },
});

const shareCard = createShareCard({ t, $, native: nativeBridge });

function renderAutoConnect() {
  const target = autoConnectHost();
  $('autoConnectRow').hidden = !target;
  $('autoConnectDevice').hidden = !target || !settings.autoConnect;
  $('autoConnectToggle').setAttribute('aria-checked', String(Boolean(settings.autoConnect)));
  if (!target) return;
  $('autoConnectTarget').textContent = hostLabel(target);
  $('autoConnectIcon').replaceChildren(createHostIcon(target));
}

function renderPhonePresence() {
  const toggle = $('phonePresenceToggle');
  if (!toggle) return;
  toggle.setAttribute('aria-checked', String(Boolean(settings.phonePresence)));
}

function renderTailscale() {
  const st = tailscaleStatus?.state || 'unknown';
  const known = st !== 'unknown';
  const on = st === 'on';
  const off = st === 'off';

  $('tailscaleRow').hidden = !known;
  const notice = tailscaleNotice(tailscaleStatus, hosts.some(waitsForTailscale), hosts.length === 0);
  for (const id of ['tsChip', 'tsNoticeChip', 'tsLineChip']) {
    $(id).className = `stateText ${notice.chip?.tone || ''}`;
    $(id).textContent = notice.chip ? t(notice.chip.key) : '';
  }
  $('tsSub').textContent = on ? tailscaleStatus.ip || t('ts.onSub') : t('ts.lanOnly');
  setButton($('tsActionBtn'), off ? 'connect' : 'download', t(off ? 'ts.open' : 'ts.install'));
  $('tsActionBtn').hidden = on;
  // Without Tailscale status and without devices the group has no rows left.
  $('connectionGroup').hidden = !known && hosts.length === 0;

  // The state is always in one place on Devices: in the line below the title, or in the card.
  $('tsLine').hidden = !notice.line;
  $('tsNotice').hidden = !notice.card;
  $('tsNoticeSub').textContent = t(off ? 'ts.offSub' : 'ts.missingSub');
  setButton($('tsNoticeBtn'), off ? 'connect' : 'download', t(off ? 'ts.openApp' : 'ts.installApp'));
  // Only one accent button at a time: Tailscale first, then scanning.
  $('emptyScanBtn').classList.toggle('btnAccent', !notice.card);
  $('emptyScanBtn').classList.toggle('btnNeutral', notice.card);
}

function requestHostUpdate(host, action) {
  updateBusyIds.add(host.id);
  nativeBridge.hostUpdateAction(host.id, host.url, action);
}

function triggerHostUpdate(host, action) {
  if (!host?.id || !host?.url) return;
  if (!nativeBridge?.hostUpdateAction) {
    showToast(t('update.failed'), 'error');
    return;
  }
  if (action === 'install') {
    if (updatesRunning.has(host.id)) return;
    updatesRunning.set(host.id, {
      from: statusById.get(host.id)?.version || host.version || '',
      until: Date.now() + UPDATE_TIMEOUT_MS,
    });
    // The PC installs what its own last check found, and that can be hours old.
    requestHostUpdate(host, 'check');
  } else {
    showToast(t('update.checking'), 'busy');
    requestHostUpdate(host, 'check');
  }
  renderHosts();
}

/** Ends updates that arrived, failed, or took too long. */
function settleUpdate(host) {
  const running = updatesRunning.get(host.id);
  if (!running || updateBusyIds.has(host.id)) return;
  const status = statusById.get(host.id);
  const name = hostLabel(host);
  let message = '';
  let kind = 'error';
  if (status?.state === 'online' && isNewerVersion(status.version, running.from)) {
    message = t('update.done', { name, ver: status.version });
    kind = 'busy';
  } else if (status?.state === 'online' && status.updateState === 'error') {
    message = status.updateError || t('update.failed');
  } else if (Date.now() > running.until) {
    message = t('update.timeout', { name });
  }
  if (!message) return;
  updatesRunning.delete(host.id);
  showToast(message, kind);
}

function scheduleUpdatePollIfNeeded() {
  clearTimeout(updatePollTimer);
  const active = hosts.filter((h) => {
    const st = statusById.get(h.id);
    return updatesRunning.has(h.id) || powerRuns.has(h.id) || ['downloading', 'verifying', 'installing'].includes(st?.updateState);
  });
  if (!active.length) return;
  updatePollTimer = setTimeout(() => {
    for (const h of active) {
      nativeBridge?.pingHost?.(h.id, h.url);
    }
  }, 1800);
}

/** `action` is `wake`, `sleep` or `shutdown`. */
function powerHost(host, action) {
  if (powerRuns.has(host.id) || !nativeBridge?.powerHost) return;
  powerRuns.set(host.id, startRun(action, Date.now()));
  if (action === 'wake') {
    const relays = wakeRelays(host, hosts, (h) => statusById.get(h.id)?.state === 'online');
    nativeBridge.wakeHost(host.id, JSON.stringify(host.lan),
      JSON.stringify(relays.map((h) => ({ url: h.url, name: hostLabel(h) }))));
  } else {
    nativeBridge.powerHost(host.id, host.url, action, action === 'shutdown' && forceShutdown.delete(host.id));
  }
  renderHosts();
}

function hostErrorText(res, name) {
  // When another PC was asked to wake this one, that PC is the one that refused.
  const asked = res.via || name;
  switch (res.code) {
    case 'force-needed': return t('power.force', { name });
    case 'other-network': return t('power.otherNetwork', { name });
    case 'approval_required': return t('update.approvalRequired', { name: asked });
    case 'access_denied':
    case 'access-denied': return t('update.accessDenied', { name: asked });
    case 'uac-not-allowed': return t('prompts.refused', { name });
    case 'wrong-passcode': return t('lan.passcode', { name });
    default: return res.error || t('power.failed', { name });
  }
}

/** Ends a power action when the PC is on or off as wanted, or takes too long. */
function settlePower(host) {
  const run = powerRuns.get(host.id);
  if (!run) return;
  const outcome = followRun(run, statusById.get(host.id)?.state === 'online', Date.now());
  if (outcome === 'wait') return;
  powerRuns.delete(host.id);
  if (outcome === 'late') showToast(t('power.late.' + run.action, { name: hostLabel(host) }), 'error', 6000);
}

function canWake(host) {
  const state = statusById.get(host.id);
  return Boolean(host.lan?.length && nativeBridge?.wakeHost && !updatesRunning.has(host.id)
    && (state?.state === 'offline' || state?.wasOffline));
}

function createTailscaleButton() {
  const off = tailscaleStatus.state === 'off';
  const btn = element('button', 'btn btnAccent');
  btn.type = 'button';
  setButton(btn, off ? 'connect' : 'download', t(off ? 'ts.openApp' : 'ts.installApp'));
  btn.onclick = () => nativeBridge?.openTailscale?.();
  return btn;
}

/** The button for what a PC can do right now: Connect or Wake up. Null when there is nothing. */
function createHostAction(host, online = statusById.get(host.id)?.state === 'online') {
  // Without Tailscale nobody knows whether the PC is off. Its menu can still wake it.
  if (!online && (!canWake(host) || (waitsForTailscale(host) && !powerRuns.has(host.id)))) return null;
  const btn = element('button', 'btn btnNeutral' + (online ? ' connectBtn' : ''));
  btn.type = 'button';
  setButton(btn, online ? 'connect' : 'power', t(online ? 'action.connect' : 'power.wake'));
  btn.disabled = !online && powerRuns.has(host.id);
  btn.onclick = () => (online ? connectToHost(host) : powerHost(host, 'wake'));
  return btn;
}

/** The line below the name. A status can blink; everything else is plain text. */
function hostSubLine(host, state, status, updateView, updateBusy) {
  if (powerRuns.has(host.id) || (state.state !== 'online' && !updatesRunning.has(host.id))) return { status };
  if (updateView.error || updateBusy) {
    return {
      text: t(updateView.key, { name: hostLabel(host), ...updateView.vars }),
      tone: updateView.error ? 'isError' : 'isAccent',
    };
  }
  if (updateView.canUpdate) return { text: `v${updateView.vars.ver} → v${updateView.vars.next}` };
  return {
    // Blue means the same network, here and in the map.
    status: !state.networkKnown ? status
      : state.sameNetwork ? { ...status, key: 'network.same' } : { key: 'network.other', tone: '' },
    more: state.version ? `v${state.version}` : '',
  };
}

function createHostRow(host) {
  const state = statusById.get(host.id) || { state: 'offline' };
  const online = state.state === 'online';
  const status = hostStatusOf(host);
  const updateView = updateRow(host, state, appUpdateState.latestVersion, updatesRunning.has(host.id));
  const updateBusy = updatesRunning.has(host.id)
    || ['checking', 'downloading', 'verifying', 'installing'].includes(state.updateState);

  const swipe = document.createElement('div');
  swipe.className = 'deviceSwipe';
  const startActions = document.createElement('div');
  startActions.className = 'deviceActions deviceActionsStart';
  const endActions = document.createElement('div');
  endActions.className = 'deviceActions deviceActionsEnd';

  const editAction = createDeviceAction(t('action.editHost'), 'edit', '', () => openHostSheet(host));
  const removeAction = createDeviceAction(t('action.remove'), 'remove', 'danger', (btn) => {
    if (!btn.classList.contains('confirm')) {
      btn.classList.add('confirm');
      setTimeout(() => btn.classList.remove('confirm'), CONFIRM_MS);
      showToast(t('action.confirmRemove'), 'error', CONFIRM_MS);
      return false;
    }
    removeHost(host);
  });
  startActions.append(editAction, removeAction);

  endActions.append(createDeviceAction(t('action.info'), 'info', '', () => openInfo(host)));
  if (online) {
    endActions.append(createDeviceAction(t('action.connect'), 'connect', 'accent', () => connectToHost(host)));
  } else if (canWake(host) && !waitsForTailscale(host)) {
    endActions.append(createDeviceAction(t('power.wake'), 'power', 'accent', () => powerHost(host, 'wake')));
  }

  const row = document.createElement('div');
  row.className = 'deviceRow';

  const main = document.createElement('button');
  main.type = 'button';
  main.className = 'deviceMain';
  const tile = document.createElement('span');
  tile.className = 'iconTile' + (online ? '' : ' isOffline');
  tile.append(createHostIcon(host));
  // The update itself is in the menu of the PC.
  if (updateView.canUpdate && !updateBusy) {
    const badge = element('span', 'updateBadge');
    badge.append(createIcon('download'));
    tile.append(badge);
  }
  const info = document.createElement('span');
  info.className = 'rowInfo';
  const title = document.createElement('span');
  title.className = 'rowTitle';
  title.textContent = hostLabel(host);
  const line = hostSubLine(host, state, status, updateView, updateBusy);
  const sub = document.createElement('span');
  sub.className = 'rowSub statusLine' + (line.tone ? ' ' + line.tone : '');
  if (line.status) {
    const word = element('span', `stateText ${line.status.tone}`, t(line.status.key));
    const changed = Date.now() - (changedAt.get(host.id) || 0);
    if (changed < CHANGE_MS) {
      // The list is built anew with every answer. The delay lets the blinking go on where it was.
      word.classList.add('changed');
      word.style.animationDelay = `-${changed}ms`;
    }
    sub.append(word);
    if (line.more) sub.append(element('span', 'statusMore', `· ${line.more}`));
  } else {
    sub.append(element('span', 'statusMore', line.text));
  }
  info.append(title, sub);
  main.append(tile, info);
  main.setAttribute('aria-label', `${hostLabel(host)}, ${line.status ? [t(line.status.key), line.more].filter(Boolean).join(' · ') : line.text}`);
  main.onclick = () => connectToHost(host);
  row.append(main);

  const action = createHostAction(host, online);
  if (action) row.append(action);

  const more = document.createElement('button');
  more.type = 'button';
  more.className = 'btn btnIcon';
  more.setAttribute('aria-label', t('action.more', { name: hostLabel(host) }));
  more.append(createIcon('more'));
  more.onclick = () => openHostMenu(host);
  row.append(more);

  attachLongPress(row, () => openHostMenu(host));
  swipe.append(startActions, row, endActions);
  attachSwipeActions(swipe, row, startActions, endActions);
  return swipe;
}

/** Another phone that shares its screen, as one of the PCs reported it. */
function createPhoneRow(phone) {
  const connect = () => nativeBridge?.connectHost?.(phone.url);
  const row = element('div', 'deviceRow sharedPhone');
  const main = element('button', 'deviceMain');
  main.type = 'button';
  const tile = element('span', 'iconTile');
  tile.append(createIcon('phone'));
  const info = element('span', 'rowInfo');
  info.append(element('span', 'rowTitle', phone.name), element('span', 'rowSub', t('share.phone')));
  main.append(tile, info);
  main.onclick = connect;
  const btn = element('button', 'btn btnNeutral connectBtn');
  btn.type = 'button';
  setButton(btn, 'connect', t('action.connect'));
  btn.onclick = connect;
  row.append(main, btn);
  return row;
}

function createDeviceAction(label, icon, variant, onClick) {
  const button = document.createElement('button');
  button.type = 'button';
  button.className = 'deviceAction' + (variant ? ' ' + variant : '');
  button.setAttribute('aria-label', label);
  button.append(createIcon(icon));
  button.addEventListener('pointerdown', (event) => event.stopPropagation());
  button.onclick = (event) => {
    event.stopPropagation();
    if (onClick(button) !== false) closeSwipeRow();
  };
  return button;
}

function removeHost(host) {
  hosts = hosts.filter((h) => h.id !== host.id);
  if (settings.defaultHostId === host.id) {
    settings.defaultHostId = hosts[0]?.id || '';
    // Another PC must not open by itself in its place.
    settings.autoConnect = false;
  }
  saveData();
  renderHosts();
}

/** Builds the lists that had to wait for a finger or an open row. */
function flushLists(ms) {
  clearTimeout(flushTimer);
  flushTimer = setTimeout(() => { if (staleLists) renderHosts(); }, ms);
}

function renderHosts() {
  staleLists = fingerDown || Boolean(openSwipeRow);
  if (staleLists) return;
  $('emptyState').hidden = hosts.length > 0;
  $('deviceSection').hidden = hosts.length === 0;
  renderAutoConnect();
  renderPhonePresence();
  renderTailscale();

  const list = $('hostList');
  list.replaceChildren();
  renderNetworkMap(hosts);
  for (const host of hosts) {
    list.append(createHostRow(host));
  }
  const reported = hosts.map((host) => statusById.get(host.id)?.phones || []);
  for (const phone of readSharedPhones(reported)) list.append(createPhoneRow(phone));
  promptsScreen.render();
  if (activeScreen === 'info') infoScreen.render();
}

/**
 * Where everything stands, in percent: the phone in a row of its own, up to three devices in a row
 * below it, and with more devices another row above it.
 */
export function networkMapLayout(count) {
  const above = count > 3 ? Math.ceil(count / 2) : 0;
  const rows = above ? 3 : 2;
  const line = (n, row) => Array.from({ length: n }, (_, i) => [
    n === 1 ? 50 : n === 2 ? 25 + i * 50 : 17 + i * 33,
    ((row + 0.5) * 100) / rows,
  ]);
  return {
    rows,
    phone: line(1, above ? 1 : 0)[0],
    devices: [...line(above, 0), ...line(count - above, rows - 1)],
  };
}

function createMapNode(tag, className, [x, y], icon, name, state = '') {
  const node = document.createElement(tag);
  node.className = 'networkMapNode' + className;
  node.style.left = `${x}%`;
  node.style.top = `${y}%`;
  for (const [part, content] of [['nodeIcon', icon], ['nodeName', name], ['nodeState', state]]) {
    if (!content) continue;
    const el = document.createElement('span');
    el.className = part;
    el.append(content);
    node.append(el);
  }
  return node;
}

function renderNetworkMap(allHosts) {
  const map = $('devicesNetworkMap');
  const canvas = $('networkMapCanvas');
  if (!map || !canvas) return;
  const shown = (Array.isArray(allHosts) ? allHosts : []).slice(0, 6);
  map.hidden = shown.length === 0;
  map.classList.toggle('isClosed', settings.mapClosed);
  $('networkMapToggle').setAttribute('aria-expanded', String(!settings.mapClosed));
  canvas.replaceChildren();
  if (!shown.length) return;
  $('networkMapLegend').textContent = t('network.legend');
  const { rows, phone, devices } = networkMapLayout(shown.length);
  canvas.classList.toggle('isTall', rows === 3);

  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  svg.setAttribute('viewBox', '0 0 100 100');
  svg.setAttribute('preserveAspectRatio', 'none'); // so the lines meet the boxes, which stand in percent
  const nodes = [createMapNode('div', ' isLocal', phone, createIcon('phone'), t('network.thisPhone'))];
  for (const [index, host] of shown.entries()) {
    const [x, y] = devices[index];
    const live = statusById.get(host.id) || { state: 'offline' };
    const online = live.state === 'online';
    const same = online && live.networkKnown && live.sameNetwork;
    const line = document.createElementNS('http://www.w3.org/2000/svg', 'line');
    line.setAttribute('x1', String(phone[0]));
    line.setAttribute('y1', String(phone[1]));
    line.setAttribute('x2', String(x));
    line.setAttribute('y2', String(y));
    line.setAttribute('class', `networkMapEdge${same ? ' isSame' : ''}${online ? '' : ' isOffline'}`);
    svg.append(line);
    const state = online
      ? (live.latencyMs ? `${live.latencyMs} ms` : t('status.online'))
      : t(hostStatusOf(host).key);
    const node = createMapNode('button', online ? '' : ' isOffline', [x, y], createHostIcon(host), hostLabel(host), state);
    node.type = 'button';
    node.onclick = () => connectToHost(host);
    nodes.push(node);
  }
  canvas.append(svg, ...nodes);
}

function renderIconPicker() {
  const picker = $('iconPicker');
  if (!picker) return;
  picker.replaceChildren();

  const addChoice = (labelKey, icon, checked, onClick) => {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'iconChoice';
    btn.setAttribute('role', 'radio');
    btn.setAttribute('aria-checked', String(checked));
    const label = document.createElement('span');
    label.textContent = t(labelKey);
    btn.append(icon, label);
    btn.onclick = onClick;
    picker.append(btn);
  };

  for (const key of HOST_ICON_KEYS) {
    addChoice('icon.' + key, createIcon(key), !selectedCustomImage && selectedIcon === key, () => {
      selectedCustomImage = '';
      selectedIcon = key;
      renderIconPicker();
    });
  }

  let customIcon = createIcon('image');
  if (selectedCustomImage) {
    customIcon = document.createElement('img');
    customIcon.src = selectedCustomImage;
    customIcon.alt = '';
  }
  addChoice('icon.custom', customIcon, Boolean(selectedCustomImage), () => {
    const input = $('customIconInput');
    if (input) {
      input.value = '';
      input.click();
    }
  });
}

function resizeCustomImage(file) {
  return new Promise((resolve, reject) => {
    const reader = new FileReader();
    reader.onerror = reject;
    reader.onload = () => {
      const img = new Image();
      img.onerror = reject;
      img.onload = () => {
        const size = 128;
        const canvas = document.createElement('canvas');
        canvas.width = size;
        canvas.height = size;
        const ctx = canvas.getContext('2d');
        const minSide = Math.min(img.width, img.height);
        const sx = (img.width - minSide) / 2;
        const sy = (img.height - minSide) / 2;
        ctx.drawImage(img, sx, sy, minSide, minSide, 0, 0, size, size);
        resolve(canvas.toDataURL('image/webp', 0.86));
      };
      img.src = String(reader.result || '');
    };
    reader.readAsDataURL(file);
  });
}

function attachLongPress(el, onTrigger) {
  let timer = 0;
  let start = null;
  let suppress = false;
  const cancel = () => {
    if (timer) clearTimeout(timer);
    timer = 0;
    start = null;
  };
  el.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    onTrigger();
  });
  el.addEventListener('pointerdown', (e) => {
    if (e.pointerType !== 'touch' && e.pointerType !== 'pen') return;
    start = { id: e.pointerId, x: e.clientX, y: e.clientY };
    timer = setTimeout(() => {
      timer = 0;
      start = null;
      suppress = true;
      setTimeout(() => { suppress = false; }, 350);
      navigator.vibrate?.(10);
      onTrigger();
    }, 460);
  });
  el.addEventListener('pointermove', (e) => {
    if (!start || e.pointerId !== start.id) return;
    if (Math.hypot(e.clientX - start.x, e.clientY - start.y) > 10) cancel();
  });
  el.addEventListener('pointerup', cancel);
  el.addEventListener('pointercancel', cancel);
  el.addEventListener('click', (e) => {
    if (suppress) {
      e.preventDefault();
      e.stopPropagation();
      suppress = false;
    }
  }, true);
}

function closeSwipeRow() {
  if (!openSwipeRow) return;
  const { row, swipe } = openSwipeRow;
  row.classList.remove('isDragging');
  row.classList.remove('isOpen');
  row.style.transform = '';
  swipe.classList.remove('isOpen');
  swipe.classList.remove('showStart', 'showEnd');
  openSwipeRow = null;
  flushLists(SWIPE_CLOSE_MS);
}

function attachSwipeActions(swipe, row, startActions, endActions) {
  let start = null;
  let dragging = false;
  let suppressClick = false;
  let offset = 0;

  const widthFor = (actions) => {
    const count = actions.children.length;
    if (!count) return 0;
    const buttonWidth = actions.children[0].getBoundingClientRect?.().width || 84;
    return count * buttonWidth + (count - 1) * 4 + 8;
  };
  const clampOffset = (value) => {
    const left = widthFor(startActions);
    const right = widthFor(endActions);
    return Math.max(-right, Math.min(left, value));
  };
  const setOffset = (value) => {
    offset = clampOffset(value);
    swipe.classList.toggle('showStart', offset > 0);
    swipe.classList.toggle('showEnd', offset < 0);
    row.style.transform = `translate3d(${offset}px, 0, 0)`;
  };
  const finish = () => {
    if (!start) return;
    const wasDragging = dragging;
    const left = widthFor(startActions);
    const right = widthFor(endActions);
    start = null;
    dragging = false;
    row.classList.remove('isDragging');
    if (!wasDragging) return;
    const snap = offset > 0
      ? (offset > left * 0.35 ? left : 0)
      : (offset < -right * 0.35 ? -right : 0);
    if (snap === 0) {
      closeSwipeRow();
    } else {
      if (openSwipeRow && openSwipeRow.swipe !== swipe) closeSwipeRow();
      openSwipeRow = { swipe, row };
      swipe.classList.add('isOpen');
      row.classList.add('isOpen');
      setOffset(snap);
    }
    suppressClick = true;
    setTimeout(() => { suppressClick = false; }, 250);
  };

  swipe.addEventListener('pointerdown', (event) => {
    if (openSwipeRow && openSwipeRow.swipe !== swipe) closeSwipeRow();
    if (openSwipeRow?.swipe === swipe) {
      closeSwipeRow();
      suppressClick = true;
      setTimeout(() => { suppressClick = false; }, 250);
      return;
    }
    start = { id: event.pointerId, x: event.clientX, y: event.clientY };
    offset = 0;
  });

  swipe.addEventListener('pointermove', (event) => {
    if (!start || event.pointerId !== start.id) return;
    const dx = event.clientX - start.x;
    const dy = event.clientY - start.y;
    if (!dragging) {
      if (Math.hypot(dx, dy) < 10) return;
      if (Math.abs(dy) > Math.abs(dx)) {
        start = null;
        return;
      }
      dragging = true;
      row.classList.add('isDragging');
      swipe.setPointerCapture?.(event.pointerId);
    }
    event.preventDefault();
    setOffset(dx);
  });

  swipe.addEventListener('pointerup', (event) => {
    if (start?.id === event.pointerId) finish();
  });
  swipe.addEventListener('pointercancel', (event) => {
    if (start?.id === event.pointerId) {
      start = null;
      dragging = false;
      row.classList.remove('isDragging');
      closeSwipeRow();
    }
  });
  swipe.addEventListener('click', (event) => {
    if (!suppressClick) return;
    event.preventDefault();
    event.stopPropagation();
    suppressClick = false;
  }, true);
}

// Fills the shared bottom menu through build(addItem, menu) and opens it.
function openMenu(build) {
  const backdrop = $('menuBackdrop');
  const menu = $('contextMenu');
  $('powerWarning').hidden = true;
  menu.hidden = false;
  menu.replaceChildren();

  const addItem = (label, { icon = null, accent = false, active = false, danger = false, onClick }) => {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'menuItem' + (accent || active ? ' accent' : '') + (danger ? ' danger' : '');
    btn.setAttribute('role', 'menuitem');
    if (icon) btn.append(icon);
    const span = document.createElement('span');
    span.className = 'menuItemLabel';
    span.textContent = label;
    btn.append(span);
    if (active) btn.append(createIcon('check'));
    btn.onclick = () => onClick(btn, span, closeHostMenu);
    menu.append(btn);
  };

  build(addItem, menu);

  backdrop.hidden = false;
  syncNativeOverlayFlag();
  requestAnimationFrame(() => backdrop.classList.add('open'));
}

/** Turning on Tailscale here leads back to the PC: it opens by itself once it answers. */
function openTailscaleMenu(host) {
  const off = tailscaleStatus.state === 'off';
  openMenu((addItem, menu) => {
    menu.append(element('p', 'menuNote', t(off ? 'ts.connectOff' : 'ts.connectMissing', { name: hostLabel(host) })));
    addItem(t(off ? 'ts.openApp' : 'ts.installApp'), {
      icon: createIcon(off ? 'lan' : 'download'),
      accent: true,
      onClick: (_, __, done) => {
        done();
        connectWhenOnline(host);
        nativeBridge?.openTailscale?.();
      },
    });
    addItem(t('ts.connectAnyway'), {
      icon: createIcon('connect'),
      onClick: (_, __, done) => {
        done();
        openSession(host);
      },
    });
  });
}

function openAutoConnectMenu() {
  const current = autoConnectHost();
  openMenu((addItem) => {
    for (const host of hosts) {
      addItem(hostLabel(host), {
        icon: createHostIcon(host),
        active: host === current,
        onClick: (_, __, done) => {
          settings.defaultHostId = host.id;
          saveData();
          renderAutoConnect();
          done();
        },
      });
    }
  });
}

function openLanguageMenu() {
  const choices = [['', t('setting.languageSystem')], ...Object.entries(LANGUAGE_NAMES)];
  openMenu((addItem) => {
    for (const [value, label] of choices) {
      const flag = value ? element('span', 'menuFlag', LANGUAGE_FLAGS[value]) : createIcon('phone');
      flag.setAttribute('aria-hidden', 'true');
      addItem(label, {
        icon: flag,
        active: settings.language === value,
        onClick: (_, __, done) => {
          settings.language = value;
          saveData();
          applyLanguage();
          done();
        },
      });
    }
  });
}

/** Writes every text of the page in the chosen language. */
function applyLanguage() {
  lang = pickLanguage(settings.language, navigator.language);
  document.documentElement.lang = lang;
  for (const el of document.querySelectorAll('[data-i18n]')) el.textContent = t(el.dataset.i18n);
  for (const el of document.querySelectorAll('[data-i18n-label]')) el.setAttribute('aria-label', t(el.dataset.i18nLabel));
  $('languageValue').textContent = settings.language ? LANGUAGE_NAMES[settings.language] : t('setting.languageSystem');
  promptsScreen.relabel();
  shareCard.relabel();
  if (!$('errorBanner').hidden) window.__onConnectionError(lastFailedUrl);
  renderHosts();
  renderAppUpdateCard();
}

function openHostMenu(host) {
  openMenu((addItem, menu) => fillHostMenu(host, addItem, menu));
}

// A unique ping ID keeps an old or timed-out reply out of a new wake check.
const relayChecks = new Map();
let nextRelayCheck = 0;

function probeRelay(host) {
  if (!nativeBridge?.pingHost || powerRuns.has(host.id) || updatesRunning.has(host.id)) return [];
  return new Promise((resolve) => {
    const id = 'relay-' + ++nextRelayCheck;
    const finish = (res) => {
      clearTimeout(timer);
      relayChecks.delete(id);
      if (res?.online) window.__onHostPingResult(host.id, JSON.stringify(res));
      resolve(res?.online ? res.lan : []);
    };
    const timer = setTimeout(finish, 3500);
    relayChecks.set(id, finish);
    nativeBridge.pingHost(id, host.url);
  });
}

async function checkPowerAction(host, action, btn, label) {
  const menu = $('contextMenu');
  const buttons = menu.querySelectorAll('button');
  buttons.forEach((item) => { item.disabled = true; });
  label.textContent = t('status.checking');
  const local = (cards) => nativeBridge?.canWakeLocally?.(JSON.stringify(cards));
  const live = statusById.get(host.id);
  const target = { ...host, platform: live?.platform || host.platform, lan: live?.lan || host.lan };
  const ready = await hasWakeRoute(target, action, hosts, local, probeRelay).catch(() => false);
  buttons.forEach((item) => { item.disabled = false; });
  if (!menu.contains(btn) || !$('menuBackdrop').classList.contains('open')) return;

  const proceed = () => {
    closeHostMenu();
    powerHost(host, action);
  };
  if (!ready) {
    menu.hidden = true;
    $('powerQuestion').textContent = t('power.question.' + action, { name: hostLabel(host) });
    setButton($('powerConfirm'), action === 'sleep' ? 'sleep' : 'power', t('power.' + action));
    $('powerConfirm').onclick = proceed;
    $('powerWarning').hidden = false;
    $('powerCancel').focus();
  } else if (action === 'shutdown') {
    label.textContent = t('power.confirmShutdown');
    btn.onclick = proceed;
  } else {
    proceed();
  }
}

function fillHostMenu(host, addItem, menu) {
  const onInfo = activeScreen === 'info';
  let confirmDelete = false;
  const addGap = () => {
    const gap = document.createElement('div');
    gap.className = 'menuDivider';
    gap.setAttribute('role', 'separator');
    menu.append(gap);
  };

  const addConnect = () => addItem(t('action.connect'), {
    icon: createIcon('connect'),
    onClick: (_, __, done) => {
      done();
      connectToHost(host);
    },
  });
  const wakes = canWake(host) && !powerRuns.has(host.id);
  // What helps right now comes first.
  const wakeFirst = wakes && !waitsForTailscale(host);
  if (!wakeFirst) addConnect();
  if (wakes) {
    addItem(t('power.wake'), {
      icon: createIcon('power'),
      onClick: (_, __, done) => {
        done();
        powerHost(host, 'wake');
      },
    });
  }
  if (wakeFirst) addConnect();
  if (!onInfo) addItem(t('action.info'), {
    icon: createIcon('info'),
    onClick: (_, __, done) => {
      done();
      openInfo(host);
    },
  });
  const hostSt = statusById.get(host.id);
  if (hostSt?.state === 'online') {
    const target = updatesRunning.has(host.id) ? '' : updateTarget(hostSt, appUpdateState.latestVersion);
    if (target) {
      addItem(t('update.install', { ver: target }), {
        icon: createIcon('download'),
        accent: true,
        onClick: (_, __, done) => {
          done();
          triggerHostUpdate(host, 'install');
        },
      });
    } else {
      addItem(t('update.check'), {
        icon: createIcon('download'),
        onClick: (_, __, done) => {
          done();
          triggerHostUpdate(host, 'check');
        },
      });
    }
  }
  addItem(t('action.editHost'), {
    icon: createIcon('edit'),
    onClick: (_, __, done) => {
      done();
      openHostSheet(host);
    },
  });
  const isDefault = settings.autoConnect && autoConnectHost() === host;
  addItem(t('action.setDefault'), {
    icon: createIcon('auto'),
    active: isDefault,
    onClick: (_, __, done) => {
      settings.defaultHostId = host.id;
      settings.autoConnect = !isDefault;
      saveData();
      renderAutoConnect();
      showToast(t(isDefault ? 'start.off' : 'start.on', { name: hostLabel(host) }));
      done();
    },
  });

  const power = hostSt?.state === 'online' && !powerRuns.has(host.id) ? hostSt.power || [] : [];
  const actions = ['sleep', 'shutdown'].filter((action) => power.includes(action));
  if (actions.length) addGap();
  for (const action of actions) {
    addItem(t('power.' + action), {
      icon: createIcon(action === 'sleep' ? 'sleep' : 'power'),
      danger: action === 'shutdown',
      onClick: (btn, span) => checkPowerAction(host, action, btn, span),
    });
  }

  addGap();
  addItem(t('action.remove'), {
    icon: createIcon('remove'),
    danger: true,
    onClick: (_, span, done) => {
      if (!confirmDelete) {
        confirmDelete = true;
        span.textContent = t('action.confirmRemove');
        return;
      }
      if (onInfo) showScreen('devices');
      removeHost(host);
      done();
    },
  });
}

function syncNativeOverlayFlag() {
  // Back leaves settings for the device list before it leaves the app.
  const anyOpen = activeScreen !== 'devices'
    || qrState.open
    || !$('sheetBackdrop')?.hidden
    || !$('menuBackdrop')?.hidden;
  nativeBridge?.setOverlayOpen?.(anyOpen);
}

function renderAppUpdateCard() {
  const { phase, error } = appUpdateState;
  const cur = appUpdateState.currentVersion || '1.0.0';
  const latest = appUpdateState.latestVersion || cur;
  const avail = appUpdateState.updateAvailable && Boolean(appUpdateState.apkUrl);
  const pct = Math.round(Math.max(0, Math.min(1, Number(appUpdateState.progress || 0))) * 100);
  const busy = phase === 'checking' || phase === 'downloading' || phase === 'verifying';

  let chip = '';
  let sub = '';
  if (phase === 'error') {
    chip = t('appUpdate.chipError');
    sub = error || t('appUpdate.failed');
  } else if (['checking', 'downloading', 'verifying', 'installing', 'permission'].includes(phase)) {
    if (phase === 'downloading') chip = `${pct}%`;
    sub = t('appUpdate.' + phase, { pct });
  } else {
    chip = t(avail ? 'appUpdate.chipUpdate' : 'appUpdate.chipCurrent');
    sub = avail ? t('appUpdate.available', { ver: latest }) : t('appUpdate.upToDate');
  }

  $('appUpdateVersion').textContent = `TailRemote v${cur}`;
  $('appUpdateChip').textContent = chip;
  $('appUpdateChip').hidden = !chip;
  $('appUpdateChip').className = 'stateText' + (phase === 'error' ? ' off' : phase === 'downloading' ? ' busy' : avail ? ' on' : '');
  $('appUpdateSub').textContent = sub;
  $('appUpdateSub').classList.toggle('isError', phase === 'error');
  $('appUpdateSub').classList.toggle('isAccent', busy || phase === 'installing');
  $('appUpdateIcon').classList.toggle('isActive', avail);
  $('appUpdateProgressTrack').hidden = phase !== 'downloading' && phase !== 'verifying';
  $('appUpdateProgressBar').style.width = `${pct}%`;
  $('appUpdateActions').hidden = !avail;
  $('appUpdateInstallBtn').disabled = busy;
  $('appUpdateCheckBtn').disabled = busy;
  $('appUpdateCheckBtn').classList.toggle('spinning', phase === 'checking');
  $('settingsBadge').hidden = !(appUpdateState.updateAvailable && appUpdateState.apkUrl);
  renderHosts();
}

function checkAppUpdate(manual = false) {
  if (['checking', 'downloading', 'verifying', 'installing'].includes(appUpdateState.phase)) return;
  if (!nativeBridge?.checkAppUpdate) {
    if (manual) showToast(t('appUpdate.failed'), 'error');
    return;
  }
  appUpdateState.phase = 'checking';
  appUpdateState.error = '';
  renderAppUpdateCard();
  nativeBridge.checkAppUpdate(Boolean(manual));
}

function installAppUpdate() {
  if (!appUpdateState.apkUrl || !nativeBridge?.installAppUpdate) {
    checkAppUpdate(true);
    return;
  }
  appUpdateState.phase = 'downloading';
  appUpdateState.progress = 0;
  appUpdateState.error = '';
  renderAppUpdateCard();
  nativeBridge.installAppUpdate(appUpdateState.apkUrl);
}

function setQrStatus(msg, isError = false) {
  const el = $('qrStatusText');
  if (!el) return;
  el.textContent = msg;
  el.classList.toggle('error', Boolean(isError));
}

function stopQrCamera() {
  if (qrState.rafId) {
    cancelAnimationFrame(qrState.rafId);
    qrState.rafId = 0;
  }
  qrState.scanning = false;
  qrState.torchOn = false;
  if (qrState.stream) {
    for (const track of qrState.stream.getTracks()) {
      try { track.stop(); } catch {}
    }
    qrState.stream = null;
  }
  qrState.track = null;
  const video = $('qrVideo');
  if (video) {
    try { video.pause(); } catch {}
    video.srcObject = null;
  }
  const torchBtn = $('qrTorchBtn');
  if (torchBtn) {
    torchBtn.hidden = true;
    torchBtn.classList.remove('active');
  }
}

function closeQrScanner() {
  stopQrCamera();
  if (!qrState.open) return;
  qrState.open = false;
  const backdrop = $('qrScannerBackdrop');
  if (backdrop) {
    backdrop.classList.remove('open');
    setTimeout(() => {
      if (!qrState.open) backdrop.hidden = true;
      syncNativeOverlayFlag();
    }, 180);
  }
  syncNativeOverlayFlag();
}

function handleScannedQrValue(rawValue) {
  const url = extractScannedHostUrl(rawValue);
  if (!url) {
    setQrStatus(t('qr.invalid'), true);
    return false;
  }
  navigator.vibrate?.(20);
  const mode = qrState.mode;
  closeQrScanner();

  if (mode === 'fill') {
    const urlInput = $('hostUrlInput');
    const nameInput = $('hostNameInput');
    if (urlInput) urlInput.value = url;
    if (nameInput && !nameInput.value.trim()) {
      nameInput.placeholder = defaultHostName(url);
    }
    const err = $('sheetError');
    if (err) err.hidden = true;
    showToast(t('qr.detected'));
    return true;
  }

  const origin = originOfUrl(url);
  // The address of a PC in the local network can change, its key stays.
  const key = lanKey(url);
  let target = hosts.find((h) => h.url === url || (key && lanKey(h.url) === key))
    || hosts.find((h) => origin && originOfUrl(h.url) === origin);
  if (target) {
    target.url = url;
  } else {
    target = {
      id: 'h-' + Date.now().toString(36) + '-' + Math.random().toString(36).slice(2, 6),
      url,
      name: defaultHostName(url),
      customName: false,
    };
    hosts.unshift(target);
    if (!settings.defaultHostId) settings.defaultHostId = target.id;
  }
  saveData();
  renderHosts();
  showToast(t('qr.detected'));
  connectToHost(target);
  return true;
}

async function ensureBarcodeDetector() {
  if (qrState.detector) return qrState.detector;
  if (typeof window.BarcodeDetector !== 'function') return null;
  try {
    if (typeof window.BarcodeDetector.getSupportedFormats === 'function') {
      const formats = await window.BarcodeDetector.getSupportedFormats();
      if (Array.isArray(formats) && !formats.includes('qr_code')) return null;
    }
    qrState.detector = new window.BarcodeDetector({ formats: ['qr_code'] });
    return qrState.detector;
  } catch {
    return null;
  }
}

function runQrScanLoop() {
  if (!qrState.open || !qrState.detector) return;
  const video = $('qrVideo');
  const step = async (ts) => {
    if (!qrState.open) return;
    if (video && video.readyState >= 2 && !qrState.scanning && ts - qrState.lastScanAt >= 140) {
      qrState.scanning = true;
      qrState.lastScanAt = ts;
      try {
        const codes = await qrState.detector.detect(video);
        if (codes && codes.length > 0) {
          for (const code of codes) {
            if (code?.rawValue && handleScannedQrValue(code.rawValue)) {
              qrState.scanning = false;
              return;
            }
          }
        }
      } catch {}
      qrState.scanning = false;
    }
    if (qrState.open) {
      qrState.rafId = requestAnimationFrame(step);
    }
  };
  qrState.rafId = requestAnimationFrame(step);
}

async function openQrScanner(mode = 'connect') {
  qrState.mode = mode;
  qrState.open = true;
  const backdrop = $('qrScannerBackdrop');
  if (backdrop) {
    backdrop.hidden = false;
    requestAnimationFrame(() => backdrop.classList.add('open'));
  }
  syncNativeOverlayFlag();
  setQrStatus(t('qr.starting'), false);

  const detector = await ensureBarcodeDetector();
  if (!detector) {
    setQrStatus(t('qr.unsupported'), true);
    return;
  }
  if (!navigator.mediaDevices?.getUserMedia) {
    setQrStatus(t('qr.unsupported'), true);
    return;
  }
  try {
    const stream = await navigator.mediaDevices.getUserMedia({
      video: {
        facingMode: { ideal: 'environment' },
        width: { ideal: 1280 },
        height: { ideal: 720 },
      },
      audio: false,
    });
    if (!qrState.open) {
      for (const tr of stream.getTracks()) tr.stop();
      return;
    }
    qrState.stream = stream;
    const video = $('qrVideo');
    if (video) {
      video.srcObject = stream;
      await video.play().catch(() => {});
    }
    const [track] = stream.getVideoTracks();
    qrState.track = track || null;
    const torchBtn = $('qrTorchBtn');
    if (track && torchBtn && typeof track.getCapabilities === 'function') {
      try {
        const caps = track.getCapabilities();
        if (caps?.torch) {
          torchBtn.hidden = false;
          torchBtn.classList.remove('active');
        }
      } catch {}
    }
    setQrStatus(t('qr.hint'), false);
    runQrScanLoop();
  } catch {
    if (qrState.open) {
      setQrStatus(t('qr.denied'), true);
    }
  }
}

async function toggleQrTorch() {
  if (!qrState.track || typeof qrState.track.applyConstraints !== 'function') return;
  const next = !qrState.torchOn;
  try {
    await qrState.track.applyConstraints({ advanced: [{ torch: next }] });
    qrState.torchOn = next;
    $('qrTorchBtn')?.classList.toggle('active', next);
  } catch {}
}

async function scanQrFromPhotoFile(file) {
  if (!file) return;
  const detector = await ensureBarcodeDetector();
  if (!detector) {
    setQrStatus(t('qr.unsupported'), true);
    return;
  }
  try {
    let source = null;
    if (typeof createImageBitmap === 'function') {
      source = await createImageBitmap(file);
    } else {
      source = await new Promise((resolve, reject) => {
        const img = new Image();
        img.onload = () => resolve(img);
        img.onerror = reject;
        img.src = URL.createObjectURL(file);
      });
    }
    const codes = await detector.detect(source);
    if (typeof source.close === 'function') source.close();
    if (codes && codes.length > 0) {
      for (const code of codes) {
        if (code?.rawValue && handleScannedQrValue(code.rawValue)) {
          return;
        }
      }
      setQrStatus(t('qr.invalid'), true);
    } else {
      setQrStatus(t('qr.notFound'), true);
    }
  } catch {
    setQrStatus(t('qr.notFound'), true);
  }
}

function closeHostMenu() {
  const backdrop = $('menuBackdrop');
  if (backdrop.hidden) return;
  backdrop.classList.remove('open');
  setTimeout(() => {
    if (backdrop.classList.contains('open')) return;
    backdrop.hidden = true;
    syncNativeOverlayFlag();
  }, 190);
}

function openHostSheet(host = null) {
  editingId = host?.id || null;
  selectedCustomImage = host?.customIcon || '';
  selectedIcon = host ? resolveHostIconKey(host, statusById.get(host.id)?.platform) : 'desktop';
  $('sheetTitle').textContent = host ? t('action.editHost') : t('action.addHost');
  $('hostUrlInput').value = host ? host.url : '';
  $('hostNameInput').value = host ? host.name || '' : '';
  $('sheetError').hidden = true;
  renderIconPicker();
  const backdrop = $('sheetBackdrop');
  backdrop.hidden = false;
  syncNativeOverlayFlag();
  requestAnimationFrame(() => {
    backdrop.classList.add('open');
    if (!host) $('hostUrlInput').focus();
  });
}

function closeHostSheet() {
  const backdrop = $('sheetBackdrop');
  if (backdrop.hidden) return;
  backdrop.classList.remove('open');
  setTimeout(() => {
    backdrop.hidden = true;
    syncNativeOverlayFlag();
  }, 190);
}

window.__closeLauncherOverlay = () => {
  if (qrState.open) {
    closeQrScanner();
    return;
  }
  if (!$('menuBackdrop')?.hidden) {
    closeHostMenu();
    return;
  }
  if (!$('sheetBackdrop')?.hidden) {
    closeHostSheet();
    return;
  }
  if (activeScreen !== 'devices') showScreen('devices');
};

window.__pauseQrScanner = () => {
  if (qrState.open) {
    closeQrScanner();
  }
};

window.__onAppUpdateResult = (rawJson) => {
  try {
    const res = JSON.parse(rawJson);
    if (res?.currentVersion) appUpdateState.currentVersion = res.currentVersion;
    if (!res?.ok) {
      appUpdateState.phase = 'error';
      appUpdateState.error = res?.error || t('appUpdate.failed');
      if (res?.manual) showToast(t('appUpdate.failed'), 'error');
    } else {
      appUpdateState.latestVersion = res.latestVersion || appUpdateState.currentVersion;
      appUpdateState.apkUrl = res.apkUrl || '';
      appUpdateState.updateAvailable = Boolean(res.updateAvailable && res.apkUrl);
      appUpdateState.phase = appUpdateState.updateAvailable ? 'available' : 'idle';
      appUpdateState.error = '';
      if (res.manual) {
        if (appUpdateState.updateAvailable) {
          showToast(t('appUpdate.available', { ver: appUpdateState.latestVersion }), 'busy');
        } else {
          showToast(t('appUpdate.upToDateToast', { ver: appUpdateState.currentVersion }));
        }
      }
    }
  } catch {
    appUpdateState.phase = 'error';
    appUpdateState.error = t('appUpdate.failed');
  }
  renderAppUpdateCard();
};

window.__onAppUpdateProgress = (rawJson) => {
  try {
    const res = JSON.parse(rawJson);
    appUpdateState.phase = res?.state || 'idle';
    appUpdateState.progress = Number(res?.progress || 0);
    appUpdateState.error = res?.error || '';
    if (appUpdateState.phase === 'error' && appUpdateState.error) {
      showToast(appUpdateState.error, 'error');
    } else if (appUpdateState.phase === 'permission') {
      showToast(t('appUpdate.permission'));
    }
  } catch {}
  renderAppUpdateCard();
};

window.__onTailscaleStatus = (rawJson) => {
  try {
    // Everything known about the PCs is out of date once Tailscale goes on or off.
    if (takeTailscaleStatus(rawJson)) pingAllHosts();
    else renderTailscale();
  } catch {}
};

window.__onHostUpdateResult = (id, rawJson) => {
  updateBusyIds.delete(id);
  try {
    const res = JSON.parse(rawJson);
    const host = hosts.find((h) => h.id === id);
    const name = host ? (hostLabel(host)) : '';
    const prev = statusById.get(id) || { state: 'online' };

    if (res?.version || res?.updateState) {
      statusById.set(id, {
        ...prev,
        version: res.version || prev.version || '',
        updateState: res.updateState || prev.updateState || 'idle',
        updateAvailable: res.updateAvailable || prev.updateAvailable || '',
        updateProgress: Number(res.updateProgress || 0),
        updateNotes: res.updateNotes || prev.updateNotes || '',
        updateError: res.updateError || '',
      });
    }

    const running = updatesRunning.has(id);
    if (running && res?.ok && res.action === 'check' && host && res.updateState === 'available') {
      requestHostUpdate(host, 'install');
    } else if (running && res?.ok && res.action === 'install') {
      showToast(t('update.started', { name }), 'busy');
    } else if (running && res?.ok) {
      updatesRunning.delete(id);
      showToast(t('update.upToDate', { name, ver: res.version || prev.version || '—' }));
    } else if (!res?.ok) {
      updatesRunning.delete(id);
      if (res?.code === 'approval_required') {
        showToast(t('update.approvalRequired', { name }), 'error');
      } else if (res?.code === 'access_denied') {
        showToast(t('update.accessDenied', { name }), 'error');
      } else if (res?.code === 'uac-not-allowed') {
        showToast(t('prompts.refused', { name }), 'error');
      } else if (res?.code === 'wrong-passcode') {
        showToast(t('lan.passcode', { name }), 'error');
      } else {
        showToast(res?.error || t('update.failed'), 'error');
      }
    } else if (res.action === 'check') {
      if (res.updateState === 'available' && res.updateAvailable) {
        showToast(t('update.available', { ver: res.updateAvailable }), 'busy');
      } else {
        showToast(t('update.upToDate', { name, ver: res.version || prev.version || '—' }));
      }
    }
    renderHosts();
    scheduleUpdatePollIfNeeded();
  } catch {
    showToast(t('update.failed'), 'error');
    renderHosts();
  }
};

window.__onPowerResult = (rawJson) => {
  try {
    const res = JSON.parse(rawJson);
    const host = hosts.find((h) => h.id === res?.host);
    const run = powerRuns.get(res?.host);
    if (!host || !run) return;
    if (res.ok) {
      run.sent = true;
    } else {
      powerRuns.delete(host.id);
      if (res.code === 'force-needed') forceShutdown.add(host.id);
      showToast(hostErrorText(res, hostLabel(host)), 'error', 6000);
    }
    renderHosts();
    scheduleUpdatePollIfNeeded();
  } catch {}
};

window.__onHostPingResult = (id, rawJson) => {
  try {
    const res = JSON.parse(rawJson);
    const relay = relayChecks.get(id);
    if (relay) return relay(res);
    const host = hosts.find((h) => h.id === id);
    if (host && !res?.online && Date.now() < tailscaleSettledAt && isTailnetUrl(host.url)) {
      setTimeout(() => nativeBridge?.pingHost?.(id, host.url), TAILSCALE_RETRY_MS);
      return;
    }
    pendingPings.delete(id);
    if (!pendingPings.size) {
      for (const done of pingWaiters) done();
      pingWaiters = [];
    }
    if (!host) return;
    const before = statusById.get(id);
    const wasOnline = before?.state === 'online';
    if (before && wasOnline !== Boolean(res?.online)) {
      infoScreen.forget(id);
      // Right after the start the app only finds out what was already true.
      if (wasOnline || before.wasOffline || before.state === 'offline') changedAt.set(id, Date.now());
    }
    if (res?.online) {
      if (isDisconnected(tailscaleStatus) && isTailnetUrl(host.url)) reachedWithoutTailscale.add(id);
      if (originOfUrl(lastFailedUrl) === originOfUrl(host.url)) window.__onConnectionError('');
      const lan = readLan(res.lan);
      statusById.set(id, {
        state: 'online',
        platform: res.platform || '',
        version: res.version || '',
        updateState: res.updateState || 'idle',
        updateAvailable: res.updateAvailable || '',
        updateProgress: Number(res.updateProgress || 0),
        updateNotes: res.updateNotes || '',
        updateError: res.updateError || '',
        power: Array.isArray(res.power) ? res.power : [],
        phones: Array.isArray(res.phones) ? res.phones : [],
        latencyMs: Number.isFinite(Number(res.latencyMs)) ? Number(res.latencyMs) : 0,
        lan,
        sameNetwork: Boolean(res.sameNetwork),
        networkKnown: Boolean(res.networkKnown),
      });
      let changed = false;
      if (Date.now() - (host.lastSeenAt || 0) > 60000) {
        host.lastSeenAt = Date.now();
        changed = true;
      }
      if (lan.length && JSON.stringify(lan) !== JSON.stringify(host.lan)) {
        host.lan = lan;
        changed = true;
      }
      if (res.name && !host.customName && host.name !== res.name) {
        host.name = res.name;
        changed = true;
      }
      if (res.platform && host.platform !== res.platform) {
        host.platform = res.platform;
        changed = true;
      }
      if (res.version && host.version !== res.version) {
        host.version = res.version;
        changed = true;
      }
      if (changed) saveData();
    } else {
      statusById.set(id, { state: 'offline' });
    }
    settleUpdate(host);
    settlePower(host);
    renderHosts();
    scheduleUpdatePollIfNeeded();
    if (res?.online && connectWhenReached?.id === id && document.visibilityState === 'visible') {
      if (Date.now() < connectWhenReached.until) openSession(host);
      connectWhenReached = null;
    }
  } catch {}
};

window.__onShare = (rawJson) => {
  try {
    shareCard.update(JSON.parse(rawJson));
  } catch {}
};

window.__showScreen = showScreen;

/** The parts of the page below the system bars. The WebView itself only knows the camera cutout. */
window.__onInsets = (rawJson) => {
  try {
    const insets = JSON.parse(rawJson);
    for (const side of ['top', 'right', 'bottom', 'left']) {
      document.documentElement.style.setProperty(`--inset-${side}`, `${Number(insets[side]) || 0}px`);
    }
  } catch {}
};

window.__onExternalUrl = (rawUrl) => {
  const normalized = normalizeHostUrl(rawUrl);
  if (!normalized) return;
  let existing = hosts.find((h) => h.url === normalized);
  if (!existing) {
    existing = {
      id: 'h-' + Date.now().toString(36) + '-' + Math.random().toString(36).slice(2, 6),
      url: normalized,
      name: defaultHostName(normalized),
      customName: false,
    };
    hosts.unshift(existing);
    saveData();
    renderHosts();
  }
  connectToHost(existing);
};

window.__onConnectionError = (failedUrl) => {
  lastFailedUrl = failedUrl || '';
  if (!lastFailedUrl) {
    $('errorBanner').hidden = true;
    return;
  }
  $('errorBannerText').textContent = t('error.unreachable', { host: displayHostAddress(lastFailedUrl) });
  setButton($('errorRetryBtn'), 'refresh', t('action.retry'));
  $('errorBanner').hidden = false;
};

/** Returns true when Tailscale went on or off since the last time. */
function takeTailscaleStatus(rawJson) {
  const next = JSON.parse(rawJson);
  if (typeof next?.state !== 'string') return false;
  const before = tailscaleStatus.state;
  tailscaleStatus = next;
  if (next.state === before) return false;
  reachedWithoutTailscale.clear();
  // Silence from before says nothing about whether a PC is off.
  for (const host of hosts) {
    if (isTailnetUrl(host.url) && statusById.get(host.id)?.state !== 'online') statusById.delete(host.id);
  }
  tailscaleSettledAt = next.state === 'on' && before !== 'unknown' ? Date.now() + TAILSCALE_SETTLE_MS : 0;
  return true;
}

function refreshTailscaleStatus() {
  if (nativeBridge?.getTailscaleStatus) {
    try {
      takeTailscaleStatus(nativeBridge.getTailscaleStatus());
    } catch {}
  }
  renderTailscale();
}

const REFRESH_BUTTONS = ['refreshBtn', 'wideRefreshBtn', 'infoRefreshBtn'];

function pingAllHosts() {
  refreshTailscaleStatus();
  for (const id of REFRESH_BUTTONS) {
    const btn = $(id);
    btn.classList.add('spinning');
    setTimeout(() => btn.classList.remove('spinning'), 700);
  }
  for (const host of hosts) {
    // Keep a device usable while it is being re-checked.
    const before = statusById.get(host.id);
    if (before?.state !== 'online') {
      statusById.set(host.id, { state: 'checking', wasOffline: before?.state === 'offline' || before?.wasOffline });
    }
    if (nativeBridge?.pingHost) {
      pendingPings.add(host.id);
      nativeBridge.pingHost(host.id, host.url);
    }
  }
  renderHosts();
}

/** What pulling down does on every screen. Resolves when all PCs have answered, or after a while. */
async function refreshAll() {
  const wait = (ms) => new Promise((resolve) => { setTimeout(resolve, ms); });
  pingAllHosts();
  checkAppUpdate(false);
  const answers = [infoScreen.refresh(activeScreen === 'info')];
  if (pendingPings.size) answers.push(new Promise((resolve) => { pingWaiters.push(resolve); }));
  await Promise.all([wait(REFRESH_MIN_MS), Promise.race([Promise.all(answers), wait(REFRESH_MAX_MS)])]);
}

function init() {
  if (nativeBridge?.getInsets) window.__onInsets(nativeBridge.getInsets());
  for (const el of document.querySelectorAll('[data-icon]')) {
    el.replaceChildren(createIcon(el.dataset.icon));
  }
  for (const [name, id] of Object.entries(SCREENS)) $('tab' + id).onclick = () => showScreen(name);
  $('autoConnectDevice').onclick = () => openAutoConnectMenu();
  $('languageRow').onclick = () => openLanguageMenu();
  $('infoMoreBtn').onclick = () => {
    const host = hosts.find((h) => h.id === infoScreen.hostId());
    if (host) openHostMenu(host);
  };
  $('infoBackBtn').onclick = () => showScreen('devices');
  $('addBtn').onclick = () => openHostSheet();
  $('emptyAddBtn').onclick = () => openHostSheet();
  const scanBtn = $('scanBtn');
  if (scanBtn) scanBtn.onclick = () => openQrScanner('connect');
  const emptyScanBtn = $('emptyScanBtn');
  if (emptyScanBtn) emptyScanBtn.onclick = () => openQrScanner('connect');
  const sheetScanBtn = $('sheetScanBtn');
  if (sheetScanBtn) sheetScanBtn.onclick = () => openQrScanner('fill');
  const qrCloseBtn = $('qrCloseBtn');
  if (qrCloseBtn) qrCloseBtn.onclick = () => closeQrScanner();
  const qrTorchBtn = $('qrTorchBtn');
  if (qrTorchBtn) qrTorchBtn.onclick = () => toggleQrTorch();
  const qrPhotoBtn = $('qrPhotoBtn');
  if (qrPhotoBtn) {
    qrPhotoBtn.onclick = () => {
      const input = $('qrPhotoInput');
      if (input) {
        input.value = '';
        input.click();
      }
    };
  }
  $('qrPhotoInput')?.addEventListener('change', (e) => {
    const file = e.target.files?.[0];
    if (file) scanQrFromPhotoFile(file);
  });
  $('appUpdateCheckBtn').onclick = () => checkAppUpdate(true);
  $('appUpdateInstallBtn').onclick = () => installAppUpdate();
  for (const id of REFRESH_BUTTONS) $(id).onclick = () => refreshAll();
  document.addEventListener('pointerdown', (e) => {
    connectWhenReached = null;
    fingerDown = true;
    if (openSwipeRow && !openSwipeRow.swipe.contains(e.target)) closeSwipeRow();
  }, true);
  for (const type of ['pointerup', 'pointercancel']) {
    document.addEventListener(type, () => {
      setTimeout(() => {
        fingerDown = false;
        // An open row waits until it closes, and a closing one until it is back in place.
        if (!openSwipeRow) flushLists(SWIPE_CLOSE_MS);
      }, TAP_MS);
    }, true);
  }
  for (const id of ['tsActionBtn', 'tsNoticeBtn']) {
    $(id).onclick = () => nativeBridge?.openTailscale?.();
  }
  $('sheetCancelBtn').onclick = () => closeHostSheet();
  $('sheetBackdrop').addEventListener('pointerdown', (e) => {
    if (e.target === $('sheetBackdrop')) closeHostSheet();
  });
  $('powerCancel').onclick = closeHostMenu;
  $('menuBackdrop').addEventListener('pointerdown', (e) => {
    if (e.target === $('menuBackdrop')) closeHostMenu();
  });
  $('errorRetryBtn').onclick = () => {
    if (!lastFailedUrl) return;
    $('errorBanner').hidden = true;
    if (nativeBridge?.connectHost) nativeBridge.connectHost(lastFailedUrl);
  };
  $('autoConnectToggle').onclick = () => {
    settings.autoConnect = !settings.autoConnect;
    if (settings.autoConnect && !settings.defaultHostId && hosts[0]) {
      settings.defaultHostId = hosts[0].id;
    }
    saveData();
    renderAutoConnect();
  };
  $('networkMapToggle').onclick = () => {
    settings.mapClosed = !settings.mapClosed;
    saveData();
    renderNetworkMap(hosts);
  };
  $('phonePresenceToggle').onclick = () => {
    settings.phonePresence = !settings.phonePresence;
    saveData();
    renderPhonePresence();
    if (settings.phonePresence) promptsScreen.askForNotifications();
    promptsScreen.render();
  };

  $('customIconInput')?.addEventListener('change', async (e) => {
    const file = e.target.files?.[0];
    if (!file) return;
    try {
      selectedCustomImage = await resizeCustomImage(file);
      selectedIcon = '';
      renderIconPicker();
    } catch {}
  });

  $('hostSheet').onsubmit = (e) => {
    e.preventDefault();
    const url = normalizeHostUrl($('hostUrlInput').value);
    if (!url) {
      $('sheetError').textContent = t('error.invalidUrl');
      $('sheetError').hidden = false;
      return;
    }
    const enteredName = $('hostNameInput').value.trim();
    if (editingId) {
      const target = hosts.find((h) => h.id === editingId);
      if (target) {
        // Another address can be another PC. Its next answer brings its own network cards.
        if (target.url !== url) delete target.lan;
        target.url = url;
        target.name = enteredName || defaultHostName(url);
        target.customName = Boolean(enteredName);
        target.icon = selectedCustomImage ? '' : selectedIcon;
        target.customIcon = selectedCustomImage || '';
      }
    } else {
      const item = {
        id: 'h-' + Date.now().toString(36) + '-' + Math.random().toString(36).slice(2, 6),
        url,
        name: enteredName || defaultHostName(url),
        customName: Boolean(enteredName),
        icon: selectedCustomImage ? '' : selectedIcon,
        customIcon: selectedCustomImage || '',
      };
      hosts.unshift(item);
      if (!settings.defaultHostId) settings.defaultHostId = item.id;
    }
    saveData();
    closeHostSheet();
    pingAllHosts();
  };

  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
      closeQrScanner();
      closeHostMenu();
      closeHostSheet();
    }
  });

  if (nativeBridge?.getAppVersion) {
    try {
      appUpdateState.currentVersion = nativeBridge.getAppVersion() || '1.0.0';
    } catch {}
  } else {
    appUpdateState.currentVersion = '2.12.0';
  }

  loadData();
  infoScreen.start();
  promptsScreen.start();
  shareCard.start();
  applyLanguage();
  gestures = installGestures({
    pager: $('pager'),
    indicator: $('pullIndicator'),
    current: () => screenElement(activeScreen),
    neighbour: (step) => (screenBeside(step) ? screenElement(screenBeside(step)) : null),
    show: (step) => showScreen(screenBeside(step)),
    refresh: refreshAll,
  });
  // A PC can go on or off while the app is in the background.
  document.addEventListener('visibilitychange', () => {
    if (document.visibilityState === 'visible') pingAllHosts();
  });
  pingAllHosts();
  checkAppUpdate(false);

  const params = new URLSearchParams(location.search);
  if (params.get('screen')) showScreen(params.get('screen'));
  const failed = params.get('failed');
  if (failed) window.__onConnectionError(failed);

  if (!failed && params.get('manual') !== '1' && settings.autoConnect && hosts.length > 0) {
    const host = autoConnectHost();
    // Without Tailscale the start would only end in an error. The PC opens once it answers.
    if (waitsForTailscale(host)) connectWhenOnline(host);
    else openSession(host);
  }
}

init();
