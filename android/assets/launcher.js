const DICT = {
  en: {
    'empty.title': 'No hosts yet',
    'empty.sub': 'Scan the QR code in TailRemote on your PC or enter your Tailscale/LAN address.',
    'action.addHost': 'Add host',
    'action.scanQr': 'Scan QR code',
    'action.editHost': 'Edit host',
    'action.cancel': 'Cancel',
    'action.save': 'Save',
    'action.connect': 'Connect',
    'action.edit': 'Edit',
    'action.changeIcon': 'Change icon',
    'action.remove': 'Remove host',
    'action.confirmRemove': 'Tap again to remove',
    'action.setDefault': 'Use for auto-connect',
    'action.retry': 'Retry',
    'field.address': 'Host address',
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
    'error.invalidUrl': 'Enter a valid host address, e.g. my-pc.ts.net:7443',
    'error.unreachable': 'Could not reach {host}',
    'setting.autoConnect': 'Open automatically on launch',
    'status.online': 'Online',
    'status.offline': 'Offline',
    'status.checking': 'Checking…',
    'ts.on': 'Connected',
    'ts.off': 'Off',
    'ts.missing': 'Not installed',
    'ts.onSub': 'Tailnet active',
    'ts.offSub': 'Turn on Tailscale to reach your PCs anywhere',
    'ts.missingSub': 'Install Tailscale for encrypted remote access',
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
    'appUpdate.title': 'TailRemote App',
    'appUpdate.upToDate': 'Up to date',
    'appUpdate.available': 'Version v{ver} available',
    'appUpdate.checking': 'Checking for updates…',
    'appUpdate.downloading': 'Downloading update… {pct}%',
    'appUpdate.verifying': 'Verifying APK…',
    'appUpdate.installing': 'Opening installer…',
    'appUpdate.permission': 'Allow installs from TailRemote in settings, then return',
    'appUpdate.checkBtn': 'Check',
    'appUpdate.updateBtn': 'Update',
    'appUpdate.upToDateToast': 'TailRemote App v{ver} is up to date',
    'appUpdate.failed': 'Could not check for app updates',
  },
  de: {
    'empty.title': 'Noch keine Hosts',
    'empty.sub': 'Scanne den QR-Code in TailRemote auf deinem PC oder gib deine Tailscale-/LAN-Adresse ein.',
    'action.addHost': 'Host hinzufügen',
    'action.scanQr': 'QR-Code scannen',
    'action.editHost': 'Host bearbeiten',
    'action.cancel': 'Abbrechen',
    'action.save': 'Speichern',
    'action.connect': 'Verbinden',
    'action.edit': 'Bearbeiten',
    'action.changeIcon': 'Icon ändern',
    'action.remove': 'Host entfernen',
    'action.confirmRemove': 'Nochmal tippen zum Entfernen',
    'action.setDefault': 'Für automatischen Start nutzen',
    'action.retry': 'Erneut',
    'field.address': 'Host-Adresse',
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
    'setting.autoConnect': 'Beim Start automatisch verbinden',
    'status.online': 'Online',
    'status.offline': 'Offline',
    'status.checking': 'Prüfe…',
    'ts.on': 'Verbunden',
    'ts.off': 'Aus',
    'ts.missing': 'Nicht installiert',
    'ts.onSub': 'Tailnet aktiv',
    'ts.offSub': 'Schalte Tailscale ein, um deine PCs von überall zu erreichen',
    'ts.missingSub': 'Installiere Tailscale für verschlüsselten Fernzugriff',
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
    'appUpdate.title': 'TailRemote App',
    'appUpdate.upToDate': 'Auf dem neuesten Stand',
    'appUpdate.available': 'Version v{ver} verfügbar',
    'appUpdate.checking': 'Suche nach Updates…',
    'appUpdate.downloading': 'Update wird geladen… {pct}%',
    'appUpdate.verifying': 'APK wird geprüft…',
    'appUpdate.installing': 'Installer wird geöffnet…',
    'appUpdate.permission': 'Bitte Installation aus dieser App erlauben und zurückkehren',
    'appUpdate.checkBtn': 'Prüfen',
    'appUpdate.updateBtn': 'Updaten',
    'appUpdate.upToDateToast': 'TailRemote App v{ver} ist aktuell',
    'appUpdate.failed': 'App-Update-Prüfung fehlgeschlagen',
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

export function resolveHostIconKey(host, livePlatform = '') {
  if (host?.icon && HOST_ICONS[host.icon]) return host.icon;
  const plat = String(livePlatform || host?.platform || '').toLowerCase();
  if (plat === 'macos' || plat === 'darwin') return 'laptop';
  if (plat === 'linux') return 'server';
  return 'desktop';
}

const lang = (navigator.language || 'en').toLowerCase().startsWith('de') ? 'de' : 'en';
document.documentElement.lang = lang;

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
let settings = { autoConnect: false, defaultHostId: '' };
const statusById = new Map();
const updateBusyIds = new Set();
let tailscaleStatus = { state: 'unknown', installed: false, ip: '' };
let updatePollTimer = 0;
let editingId = null;
let selectedIcon = '';
let selectedCustomImage = '';
let lastFailedUrl = '';
let toastTimer = 0;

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
    return u.host + (u.pathname && u.pathname !== '/' ? u.pathname : '');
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
    };
  } catch {
    settings = { autoConnect: false, defaultHostId: '' };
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

function showToast(msg) {
  const el = $('toast');
  el.textContent = msg;
  el.hidden = false;
  requestAnimationFrame(() => el.classList.add('visible'));
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => {
    el.classList.remove('visible');
    setTimeout(() => {
      if (!el.classList.contains('visible')) el.hidden = true;
    }, 200);
  }, 2400);
}

function connectToHost(host) {
  if (!host?.url) return;
  host.lastConnectedAt = Date.now();
  if (!settings.defaultHostId) settings.defaultHostId = host.id;
  saveData();
  if (nativeBridge?.connectHost) {
    nativeBridge.connectHost(host.url);
  } else {
    location.href = host.url;
  }
}

function formatPlatform(p) {
  if (!p) return '';
  const s = String(p).toLowerCase();
  if (s === 'windows') return 'Windows';
  if (s === 'macos' || s === 'darwin') return 'macOS';
  if (s === 'linux') return 'Linux';
  return p;
}

function createHostIconSvg(key, size = 20) {
  const shapes = HOST_ICONS[key] || HOST_ICONS.desktop;
  const svg = document.createElementNS(SVG_NS, 'svg');
  svg.setAttribute('viewBox', '0 0 16 16');
  svg.setAttribute('width', String(size));
  svg.setAttribute('height', String(size));
  svg.setAttribute('fill', 'none');
  svg.setAttribute('stroke', 'currentColor');
  svg.setAttribute('stroke-width', '1.5');
  svg.setAttribute('stroke-linecap', 'round');
  svg.setAttribute('stroke-linejoin', 'round');
  svg.setAttribute('aria-hidden', 'true');
  for (const [tag, attrs] of shapes) {
    const node = document.createElementNS(SVG_NS, tag);
    for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, v);
    svg.append(node);
  }
  return svg;
}

function svgEl(paths, size = 16) {
  const svg = document.createElementNS(SVG_NS, 'svg');
  svg.setAttribute('viewBox', '0 0 16 16');
  svg.setAttribute('width', String(size));
  svg.setAttribute('height', String(size));
  svg.setAttribute('fill', 'none');
  svg.setAttribute('stroke', 'currentColor');
  svg.setAttribute('stroke-width', '1.6');
  svg.setAttribute('stroke-linecap', 'round');
  svg.setAttribute('stroke-linejoin', 'round');
  svg.setAttribute('aria-hidden', 'true');
  for (const d of paths) {
    const p = document.createElementNS(SVG_NS, 'path');
    p.setAttribute('d', d);
    svg.append(p);
  }
  return svg;
}

function renderAutoConnect() {
  const row = $('autoConnectRow');
  if (hosts.length === 0) {
    row.hidden = true;
    return;
  }
  row.hidden = false;
  const target = hosts.find((h) => h.id === settings.defaultHostId) || hosts[0];
  $('autoConnectTarget').textContent = target ? target.name || defaultHostName(target.url) : '';
  $('autoConnectToggle').setAttribute('aria-checked', String(Boolean(settings.autoConnect)));
}

function renderTailscaleCard() {
  const card = $('tailscaleCard');
  if (!card) return;
  const st = tailscaleStatus?.state || 'unknown';
  if (st === 'unknown') {
    card.hidden = true;
    return;
  }
  card.hidden = false;
  const tile = $('tsIconTile');
  const chip = $('tsChip');
  const sub = $('tsSub');
  const btn = $('tsActionBtn');

  if (st === 'on') {
    tile?.classList?.add('online');
    chip?.classList?.add('online');
    if (chip) chip.textContent = t('ts.on');
    if (sub) sub.textContent = tailscaleStatus.ip || t('ts.onSub');
    if (btn) btn.hidden = true;
  } else if (st === 'off') {
    tile?.classList?.remove('online');
    chip?.classList?.remove('online');
    if (chip) chip.textContent = t('ts.off');
    if (sub) sub.textContent = t('ts.offSub');
    if (btn) {
      btn.textContent = t('ts.open');
      btn.hidden = false;
    }
  } else {
    tile?.classList?.remove('online');
    chip?.classList?.remove('online');
    if (chip) chip.textContent = t('ts.missing');
    if (sub) sub.textContent = t('ts.missingSub');
    if (btn) {
      btn.textContent = t('ts.install');
      btn.hidden = false;
    }
  }
}

function triggerHostUpdate(host, action) {
  if (!host?.id || !host?.url) return;
  if (!nativeBridge?.hostUpdateAction) {
    showToast(t('update.failed'));
    return;
  }
  updateBusyIds.add(host.id);
  if (action === 'check') showToast(t('update.checking'));
  else showToast(t('update.started', { name: host.name || defaultHostName(host.url) }));
  renderHosts();
  nativeBridge.hostUpdateAction(host.id, host.url, action);
}

function scheduleUpdatePollIfNeeded() {
  clearTimeout(updatePollTimer);
  const active = hosts.filter((h) => {
    const st = statusById.get(h.id);
    const u = st?.updateState;
    return u === 'downloading' || u === 'verifying' || u === 'installing';
  });
  if (!active.length) return;
  updatePollTimer = setTimeout(() => {
    for (const h of active) {
      nativeBridge?.pingHost?.(h.id, h.url);
    }
  }, 1800);
}

function renderHosts() {
  const list = $('hostList');
  const empty = $('emptyState');
  list.replaceChildren();
  empty.hidden = hosts.length > 0;
  renderAutoConnect();

  for (const host of hosts) {
    const state = statusById.get(host.id) || { state: 'offline' };
    const card = document.createElement('div');
    card.className = 'hostCard';

    const topRow = document.createElement('div');
    topRow.className = 'hostCardTop';

    const main = document.createElement('button');
    main.type = 'button';
    main.className = 'hostMain';

    const tile = document.createElement('span');
    tile.className = 'hostIconTile' + (state.state === 'online' ? ' online' : '');
    if (host.customIcon && typeof host.customIcon === 'string' && host.customIcon.startsWith('data:image/')) {
      const img = document.createElement('img');
      img.className = 'hostIconImg';
      img.src = host.customIcon;
      img.alt = '';
      tile.append(img);
    } else {
      tile.append(createHostIconSvg(resolveHostIconKey(host, state.platform), 20));
    }
    const dot = document.createElement('span');
    dot.className = 'statusDot ' + (state.state || 'offline');
    tile.append(dot);

    const info = document.createElement('span');
    info.className = 'hostInfo';
    const nameRow = document.createElement('span');
    nameRow.className = 'hostNameRow';
    const title = document.createElement('span');
    title.className = 'hostName';
    title.textContent = host.name || defaultHostName(host.url);
    nameRow.append(title);

    const ver = state.version || host.version || '';
    if (ver && state.state === 'online') {
      const vChip = document.createElement('span');
      vChip.className = 'versionChip' + (state.updateState === 'available' ? ' updateAvail' : '');
      vChip.textContent = `v${ver}`;
      nameRow.append(vChip);
    }

    const meta = document.createElement('span');
    meta.className = 'hostMeta';
    const parts = [displayHostAddress(host.url)];
    const plat = formatPlatform(state.platform || host.platform);
    if (plat) parts.push(plat);
    if (state.state === 'online') parts.push(t('status.online'));
    else if (state.state === 'checking') parts.push(t('status.checking'));
    meta.textContent = parts.join(' · ');
    info.append(nameRow, meta);
    main.append(tile, info);
    main.onclick = () => connectToHost(host);

    const more = document.createElement('button');
    more.type = 'button';
    more.className = 'hostMore';
    more.setAttribute('aria-label', host.name || displayHostAddress(host.url));
    const dotsSvg = document.createElementNS(SVG_NS, 'svg');
    dotsSvg.setAttribute('viewBox', '0 0 16 16');
    dotsSvg.setAttribute('width', '16');
    dotsSvg.setAttribute('height', '16');
    dotsSvg.setAttribute('fill', 'currentColor');
    for (const cy of [4, 8, 12]) {
      const c = document.createElementNS(SVG_NS, 'circle');
      c.setAttribute('cx', '8');
      c.setAttribute('cy', String(cy));
      c.setAttribute('r', '1.3');
      dotsSvg.append(c);
    }
    more.append(dotsSvg);
    more.onclick = (e) => {
      e.stopPropagation();
      openHostMenu(host);
    };

    attachLongPress(card, () => openHostMenu(host));
    topRow.append(main, more);
    card.append(topRow);

    // Inline remote update bar when an update is available or actively installing
    const uState = state.updateState || 'idle';
    const uAvail = state.updateAvailable || '';
    if (state.state === 'online' && (uState === 'available' || uState === 'downloading' || uState === 'verifying' || uState === 'installing')) {
      const bar = document.createElement('div');
      bar.className = 'hostUpdateBar';
      const uInfo = document.createElement('div');
      uInfo.className = 'hostUpdateInfo';
      const uText = document.createElement('span');
      uText.className = 'hostUpdateText' + (uState === 'available' ? ' isAccent' : '');
      if (uState === 'available') {
        uText.textContent = t('update.available', { ver: uAvail || '' });
      } else if (uState === 'downloading') {
        const pct = Math.round(Math.max(0, Math.min(1, Number(state.updateProgress || 0))) * 100);
        uText.textContent = t('update.downloading', { ver: uAvail || '', pct });
      } else if (uState === 'verifying') {
        uText.textContent = t('update.verifying');
      } else {
        uText.textContent = t('update.installing');
      }
      uInfo.append(uText);

      if (uState === 'downloading') {
        const track = document.createElement('div');
        track.className = 'hostUpdateProgress';
        const fill = document.createElement('div');
        fill.className = 'hostUpdateProgressFill';
        fill.style.width = `${Math.round(Math.max(0, Math.min(1, Number(state.updateProgress || 0))) * 100)}%`;
        track.append(fill);
        uInfo.append(track);
      }

      bar.append(uInfo);
      if (uState === 'available') {
        const uBtn = document.createElement('button');
        uBtn.type = 'button';
        uBtn.className = 'hostUpdateBtn';
        uBtn.disabled = updateBusyIds.has(host.id);
        uBtn.textContent = t('update.installShort');
        uBtn.onclick = (e) => {
          e.stopPropagation();
          triggerHostUpdate(host, 'install');
        };
        bar.append(uBtn);
      }
      card.append(bar);
    }

    list.append(card);
  }
}

function renderIconPicker() {
  const picker = $('iconPicker');
  if (!picker) return;
  picker.replaceChildren();

  for (const key of HOST_ICON_KEYS) {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'iconChoice';
    btn.setAttribute('role', 'radio');
    btn.setAttribute('aria-label', t('icon.' + key));
    btn.title = t('icon.' + key);
    const active = !selectedCustomImage && selectedIcon === key;
    btn.setAttribute('aria-checked', String(active));
    btn.append(createHostIconSvg(key, 20));
    btn.onclick = () => {
      selectedCustomImage = '';
      selectedIcon = key;
      renderIconPicker();
    };
    picker.append(btn);
  }

  const customBtn = document.createElement('button');
  customBtn.type = 'button';
  customBtn.className = 'iconChoice';
  customBtn.setAttribute('role', 'radio');
  customBtn.setAttribute('aria-label', t('icon.custom'));
  customBtn.title = t('icon.custom');
  customBtn.setAttribute('aria-checked', String(Boolean(selectedCustomImage)));
  if (selectedCustomImage) {
    const img = document.createElement('img');
    img.src = selectedCustomImage;
    img.alt = '';
    customBtn.append(img);
  } else {
    customBtn.append(svgEl(['M2.5 4.25A1.75 1.75 0 0 1 4.25 2.5h7.5a1.75 1.75 0 0 1 1.75 1.75v7.5a1.75 1.75 0 0 1-1.75 1.75h-7.5A1.75 1.75 0 0 1 2.5 11.75Z', 'M2.75 11.25 6 8l2.5 2.5 1.75-1.75 3 3', 'M6 5.75h.01'], 18));
  }
  customBtn.onclick = () => {
    const input = $('customIconInput');
    if (input) {
      input.value = '';
      input.click();
    }
  };
  picker.append(customBtn);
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

const MENU_ICONS = {
  connect: [
    ['rect', { x: '2', y: '2.75', width: '12', height: '8.25', rx: '2', class: 'iconFill' }],
    ['path', { d: 'M5.5 13.75h5M8 11v2.75' }],
  ],
  edit: [
    ['path', { d: 'M9.75 3.5 12.5 6.25 6.25 12.5H3.5V9.75Z', class: 'iconFill' }],
    ['path', { d: 'M8.75 4.5 11.5 7.25' }],
  ],
  icon: [
    ['rect', { x: '2.25', y: '2.25', width: '11.5', height: '11.5', rx: '2', class: 'iconFill' }],
    ['path', { d: 'M2.75 11 5.75 8l2.5 2.5 1.75-1.75 3.25 3.25M5.75 5.75h.01' }],
  ],
  auto: [
    ['path', { d: 'M9 2 3.75 9H8l-1 5 5.25-7H8Z', class: 'iconFill' }],
  ],
  update: [
    ['path', { d: 'M8 2.5v7.5M5 7.25 8 10.25 11 7.25M3 12.75h10' }],
  ],
  remove: [
    ['path', { d: 'M4 5.25h8l-.65 7.35a1.5 1.5 0 0 1-1.5 1.4H6.15a1.5 1.5 0 0 1-1.5-1.4Z', class: 'iconFill' }],
    ['path', { d: 'M2.75 5.25h10.5M6.25 5.25V3.5a1 1 0 0 1 1-1h1.5a1 1 0 0 1 1 1v1.75M6.75 8v3.25M9.25 8v3.25' }],
  ],
};

function createMenuIconSvg(key) {
  const shapes = MENU_ICONS[key];
  if (!shapes) return null;
  const svg = document.createElementNS(SVG_NS, 'svg');
  svg.setAttribute('viewBox', '0 0 16 16');
  svg.setAttribute('width', '18');
  svg.setAttribute('height', '18');
  svg.setAttribute('fill', 'none');
  svg.setAttribute('stroke', 'currentColor');
  svg.setAttribute('stroke-width', '1.5');
  svg.setAttribute('stroke-linecap', 'round');
  svg.setAttribute('stroke-linejoin', 'round');
  svg.setAttribute('aria-hidden', 'true');
  svg.setAttribute('class', 'menuIcon');
  for (const [tag, attrs] of shapes) {
    const node = document.createElementNS(SVG_NS, tag);
    for (const [k, v] of Object.entries(attrs)) node.setAttribute(k, v);
    svg.append(node);
  }
  return svg;
}

function openHostMenu(host) {
  const backdrop = $('menuBackdrop');
  const menu = $('contextMenu');
  menu.replaceChildren();
  let confirmDelete = false;

  const close = () => {
    backdrop.classList.remove('open');
    setTimeout(() => { backdrop.hidden = true; }, 190);
  };

  const addItem = (label, { icon = '', active = false, danger = false, onClick }) => {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'menuItem' + (active ? ' active' : '') + (danger ? ' danger' : '');
    const main = document.createElement('span');
    main.className = 'menuItemMain';
    const iconSvg = createMenuIconSvg(icon);
    if (iconSvg) main.append(iconSvg);
    const span = document.createElement('span');
    span.textContent = label;
    main.append(span);
    btn.append(main);
    if (active) {
      const check = svgEl(['M3.5 8.5 6.5 11.5 12.5 5'], 15);
      check.classList.add('menuCheck');
      btn.append(check);
    }
    btn.onclick = () => onClick(btn, span, close);
    menu.append(btn);
  };

  addItem(t('action.connect'), {
    icon: 'connect',
    onClick: (_, __, done) => {
      done();
      connectToHost(host);
    },
  });
  const hostSt = statusById.get(host.id);
  if (hostSt?.state === 'online') {
    if (hostSt.updateState === 'available' && hostSt.updateAvailable) {
      addItem(t('update.install', { ver: hostSt.updateAvailable }), {
        icon: 'update',
        active: true,
        onClick: (_, __, done) => {
          done();
          triggerHostUpdate(host, 'install');
        },
      });
    } else {
      addItem(t('update.check'), {
        icon: 'update',
        onClick: (_, __, done) => {
          done();
          triggerHostUpdate(host, 'check');
        },
      });
    }
  }
  addItem(t('action.edit'), {
    icon: 'edit',
    onClick: (_, __, done) => {
      done();
      openHostSheet(host);
    },
  });
  addItem(t('action.changeIcon'), {
    icon: 'icon',
    onClick: (_, __, done) => {
      done();
      openHostSheet(host, { focusIcon: true });
    },
  });
  const isDefault = (settings.defaultHostId || hosts[0]?.id) === host.id;
  addItem(t('action.setDefault'), {
    icon: 'auto',
    active: isDefault,
    onClick: (_, __, done) => {
      settings.defaultHostId = host.id;
      saveData();
      renderAutoConnect();
      done();
    },
  });

  const gap = document.createElement('div');
  gap.className = 'menuGap';
  menu.append(gap);

  addItem(t('action.remove'), {
    icon: 'remove',
    danger: true,
    onClick: (_, span, done) => {
      if (!confirmDelete) {
        confirmDelete = true;
        span.textContent = t('action.confirmRemove');
        return;
      }
      hosts = hosts.filter((h) => h.id !== host.id);
      if (settings.defaultHostId === host.id) settings.defaultHostId = hosts[0]?.id || '';
      if (hosts.length === 0) settings.autoConnect = false;
      saveData();
      renderHosts();
      done();
    },
  });

  backdrop.hidden = false;
  syncNativeOverlayFlag();
  requestAnimationFrame(() => backdrop.classList.add('open'));
}

function syncNativeOverlayFlag() {
  const anyOpen = qrState.open
    || !$('sheetBackdrop')?.hidden
    || !$('menuBackdrop')?.hidden;
  nativeBridge?.setOverlayOpen?.(anyOpen);
}

function renderAppUpdateCard() {
  const card = $('appUpdateCard');
  if (!card) return;
  const verChip = $('appUpdateVersion');
  const sub = $('appUpdateSub');
  const btn = $('appUpdateBtn');
  const icon = $('appUpdateIcon');
  const track = $('appUpdateProgressTrack');
  const bar = $('appUpdateProgressBar');

  const cur = appUpdateState.currentVersion || '1.0.0';
  const latest = appUpdateState.latestVersion || cur;
  const phase = appUpdateState.phase;
  const avail = appUpdateState.updateAvailable && Boolean(appUpdateState.apkUrl);

  if (verChip) {
    verChip.textContent = avail ? `v${cur} → v${latest}` : `v${cur}`;
    verChip.classList.toggle('online', avail);
  }
  if (icon) {
    icon.classList.toggle('online', avail || phase === 'downloading' || phase === 'verifying' || phase === 'installing');
  }

  const showProgress = phase === 'downloading' || phase === 'verifying';
  if (track) track.hidden = !showProgress;
  if (bar && showProgress) {
    const pct = Math.round(Math.max(0, Math.min(1, Number(appUpdateState.progress || 0))) * 100);
    bar.style.width = `${pct}%`;
  }

  if (sub) {
    if (phase === 'checking') {
      sub.textContent = t('appUpdate.checking');
    } else if (phase === 'downloading') {
      const pct = Math.round(Math.max(0, Math.min(1, Number(appUpdateState.progress || 0))) * 100);
      sub.textContent = t('appUpdate.downloading', { pct });
    } else if (phase === 'verifying') {
      sub.textContent = t('appUpdate.verifying');
    } else if (phase === 'installing') {
      sub.textContent = t('appUpdate.installing');
    } else if (phase === 'permission') {
      sub.textContent = t('appUpdate.permission');
    } else if (phase === 'error') {
      sub.textContent = appUpdateState.error || t('appUpdate.failed');
    } else if (avail) {
      sub.textContent = t('appUpdate.available', { ver: latest });
    } else {
      sub.textContent = t('appUpdate.upToDate');
    }
  }

  if (btn) {
    const busy = phase === 'checking' || phase === 'downloading' || phase === 'verifying';
    btn.disabled = busy;
    if (avail && phase !== 'checking') {
      btn.textContent = t('appUpdate.updateBtn');
      btn.classList.add('isAccent');
    } else {
      btn.textContent = t('appUpdate.checkBtn');
      btn.classList.remove('isAccent');
    }
  }
}

function checkAppUpdate(manual = false) {
  if (!nativeBridge?.checkAppUpdate) {
    if (manual) showToast(t('appUpdate.failed'));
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
  let target = hosts.find((h) => h.url === url || (origin && originOfUrl(h.url) === origin));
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
    backdrop.hidden = true;
    syncNativeOverlayFlag();
  }, 190);
}

function openHostSheet(host = null, { focusIcon = false } = {}) {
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
    if (focusIcon) $('iconPicker')?.querySelector('.iconChoice[aria-checked="true"]')?.focus?.();
    else $('hostUrlInput').focus();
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
  }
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
      if (res?.manual) showToast(t('appUpdate.failed'));
    } else {
      appUpdateState.latestVersion = res.latestVersion || appUpdateState.currentVersion;
      appUpdateState.apkUrl = res.apkUrl || '';
      appUpdateState.updateAvailable = Boolean(res.updateAvailable && res.apkUrl);
      appUpdateState.phase = appUpdateState.updateAvailable ? 'available' : 'idle';
      appUpdateState.error = '';
      if (res.manual) {
        if (appUpdateState.updateAvailable) {
          showToast(t('appUpdate.available', { ver: appUpdateState.latestVersion }));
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
      showToast(appUpdateState.error);
    } else if (appUpdateState.phase === 'permission') {
      showToast(t('appUpdate.permission'));
    }
  } catch {}
  renderAppUpdateCard();
};

window.__onTailscaleStatus = (rawJson) => {
  try {
    const parsed = JSON.parse(rawJson);
    if (parsed && typeof parsed.state === 'string') {
      tailscaleStatus = parsed;
      renderTailscaleCard();
    }
  } catch {}
};

window.__onHostUpdateResult = (id, rawJson) => {
  updateBusyIds.delete(id);
  try {
    const res = JSON.parse(rawJson);
    const host = hosts.find((h) => h.id === id);
    const name = host ? (host.name || defaultHostName(host.url)) : '';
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

    if (!res?.ok) {
      if (res?.code === 'approval_required') {
        showToast(t('update.approvalRequired', { name }));
      } else if (res?.code === 'access_denied') {
        showToast(t('update.accessDenied', { name }));
      } else {
        showToast(res?.error || t('update.failed'));
      }
    } else if (res.action === 'check') {
      if (res.updateState === 'available' && res.updateAvailable) {
        showToast(t('update.available', { ver: res.updateAvailable }));
      } else {
        showToast(t('update.upToDate', { name, ver: res.version || prev.version || '—' }));
      }
    } else if (res.action === 'install') {
      showToast(t('update.started', { name }));
    }
    renderHosts();
    scheduleUpdatePollIfNeeded();
  } catch {
    showToast(t('update.failed'));
    renderHosts();
  }
};

window.__onHostPingResult = (id, rawJson) => {
  try {
    const res = JSON.parse(rawJson);
    const host = hosts.find((h) => h.id === id);
    if (!host) return;
    if (res?.online) {
      statusById.set(id, {
        state: 'online',
        platform: res.platform || '',
        version: res.version || '',
        updateState: res.updateState || 'idle',
        updateAvailable: res.updateAvailable || '',
        updateProgress: Number(res.updateProgress || 0),
        updateNotes: res.updateNotes || '',
        updateError: res.updateError || '',
      });
      let changed = false;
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
    renderHosts();
    scheduleUpdatePollIfNeeded();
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
  $('errorRetryBtn').textContent = t('action.retry');
  $('errorBanner').hidden = false;
};

function refreshTailscaleStatus() {
  if (nativeBridge?.getTailscaleStatus) {
    try {
      const parsed = JSON.parse(nativeBridge.getTailscaleStatus());
      if (parsed && typeof parsed.state === 'string') {
        tailscaleStatus = parsed;
      }
    } catch {}
  }
  renderTailscaleCard();
}

function pingAllHosts() {
  refreshTailscaleStatus();
  const btn = $('refreshBtn');
  btn.classList.add('spinning');
  setTimeout(() => btn.classList.remove('spinning'), 700);
  for (const host of hosts) {
    statusById.set(host.id, { state: 'checking' });
    if (nativeBridge?.pingHost) {
      nativeBridge.pingHost(host.id, host.url);
    }
  }
  renderHosts();
}

function init() {
  for (const el of document.querySelectorAll('[data-i18n]')) {
    el.textContent = t(el.dataset.i18n);
  }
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
  const appUpdateBtn = $('appUpdateBtn');
  if (appUpdateBtn) {
    appUpdateBtn.onclick = () => {
      if (appUpdateState.updateAvailable && appUpdateState.apkUrl && appUpdateState.phase !== 'error') {
        installAppUpdate();
      } else {
        checkAppUpdate(true);
      }
    };
  }
  $('refreshBtn').onclick = () => {
    pingAllHosts();
    checkAppUpdate(false);
  };
  const tsBtn = $('tsActionBtn');
  if (tsBtn) tsBtn.onclick = () => nativeBridge?.openTailscale?.();
  $('sheetCancelBtn').onclick = () => closeHostSheet();
  $('sheetBackdrop').addEventListener('pointerdown', (e) => {
    if (e.target === $('sheetBackdrop')) closeHostSheet();
  });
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
    appUpdateState.currentVersion = '2.6.5';
  }

  loadData();
  renderHosts();
  renderAppUpdateCard();
  pingAllHosts();
  checkAppUpdate(false);

  const params = new URLSearchParams(location.search);
  const failed = params.get('failed');
  if (failed) window.__onConnectionError(failed);

  if (!failed && params.get('manual') !== '1' && settings.autoConnect && hosts.length > 0) {
    const target = hosts.find((h) => h.id === settings.defaultHostId) || hosts[0];
    if (target) connectToHost(target);
  }
}

init();
