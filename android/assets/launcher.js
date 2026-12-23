const DICT = {
  en: {
    'empty.title': 'No hosts yet',
    'empty.sub': 'Add your Tailscale or LAN TailRemote address once to connect with a single tap.',
    'action.addHost': 'Add host',
    'action.editHost': 'Edit host',
    'action.cancel': 'Cancel',
    'action.save': 'Save',
    'action.connect': 'Connect',
    'action.edit': 'Edit',
    'action.remove': 'Remove host',
    'action.confirmRemove': 'Tap again to remove',
    'action.setDefault': 'Use for auto-connect',
    'action.retry': 'Retry',
    'field.address': 'Host address',
    'field.name': 'Name (optional)',
    'error.invalidUrl': 'Enter a valid host address, e.g. my-pc.ts.net:7443',
    'error.unreachable': 'Could not reach {host}',
    'setting.autoConnect': 'Open automatically on launch',
    'status.online': 'Online',
    'status.offline': 'Offline',
    'status.checking': 'Checking…',
  },
  de: {
    'empty.title': 'Noch keine Hosts',
    'empty.sub': 'Füge deine Tailscale- oder LAN-Adresse einmal hinzu, um dich direkt mit einem Tipp zu verbinden.',
    'action.addHost': 'Host hinzufügen',
    'action.editHost': 'Host bearbeiten',
    'action.cancel': 'Abbrechen',
    'action.save': 'Speichern',
    'action.connect': 'Verbinden',
    'action.edit': 'Bearbeiten',
    'action.remove': 'Host entfernen',
    'action.confirmRemove': 'Nochmal tippen zum Entfernen',
    'action.setDefault': 'Für automatischen Start nutzen',
    'action.retry': 'Erneut',
    'field.address': 'Host-Adresse',
    'field.name': 'Name (optional)',
    'error.invalidUrl': 'Bitte eine gültige Adresse eingeben, z. B. mein-pc.ts.net:7443',
    'error.unreachable': '{host} nicht erreichbar',
    'setting.autoConnect': 'Beim Start automatisch verbinden',
    'status.online': 'Online',
    'status.offline': 'Offline',
    'status.checking': 'Prüfe…',
  },
};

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
let editingId = null;
let lastFailedUrl = '';
let toastTimer = 0;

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

function svgEl(paths, size = 16) {
  const ns = 'http://www.w3.org/2000/svg';
  const svg = document.createElementNS(ns, 'svg');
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
    const p = document.createElementNS(ns, 'path');
    p.setAttribute('d', d);
    svg.append(p);
  }
  return svg;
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

    const main = document.createElement('button');
    main.type = 'button';
    main.className = 'hostMain';
    const dot = document.createElement('span');
    dot.className = 'statusDot ' + (state.state || 'offline');
    const info = document.createElement('span');
    info.className = 'hostInfo';
    const title = document.createElement('span');
    title.className = 'hostName';
    title.textContent = host.name || defaultHostName(host.url);
    const meta = document.createElement('span');
    meta.className = 'hostMeta';
    const parts = [displayHostAddress(host.url)];
    const plat = formatPlatform(state.platform || host.platform);
    if (plat) parts.push(plat);
    if (state.state === 'online') parts.push(t('status.online'));
    else if (state.state === 'checking') parts.push(t('status.checking'));
    meta.textContent = parts.join(' · ');
    info.append(title, meta);
    main.append(dot, info);
    main.onclick = () => connectToHost(host);

    const more = document.createElement('button');
    more.type = 'button';
    more.className = 'hostMore';
    more.setAttribute('aria-label', host.name || displayHostAddress(host.url));
    const dotsSvg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    dotsSvg.setAttribute('viewBox', '0 0 16 16');
    dotsSvg.setAttribute('width', '16');
    dotsSvg.setAttribute('height', '16');
    dotsSvg.setAttribute('fill', 'currentColor');
    for (const cy of [4, 8, 12]) {
      const c = document.createElementNS('http://www.w3.org/2000/svg', 'circle');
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
    card.append(main, more);
    list.append(card);
  }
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

function openHostMenu(host) {
  const backdrop = $('menuBackdrop');
  const menu = $('contextMenu');
  menu.replaceChildren();
  let confirmDelete = false;

  const close = () => {
    backdrop.classList.remove('open');
    setTimeout(() => { backdrop.hidden = true; }, 190);
  };

  const addItem = (label, { active = false, danger = false, onClick }) => {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'menuItem' + (active ? ' active' : '') + (danger ? ' danger' : '');
    const span = document.createElement('span');
    span.textContent = label;
    btn.append(span);
    if (active) {
      const check = svgEl(['M3.5 8.5 6.5 11.5 12.5 5'], 15);
      check.classList.add('menuCheck');
      btn.append(check);
    }
    btn.onclick = () => onClick(btn, span, close);
    menu.append(btn);
  };

  addItem(t('action.connect'), {
    onClick: (_, __, done) => {
      done();
      connectToHost(host);
    },
  });
  addItem(t('action.edit'), {
    onClick: (_, __, done) => {
      done();
      openHostSheet(host);
    },
  });
  const isDefault = (settings.defaultHostId || hosts[0]?.id) === host.id;
  addItem(t('action.setDefault'), {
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
  requestAnimationFrame(() => backdrop.classList.add('open'));
}

function closeHostMenu() {
  const backdrop = $('menuBackdrop');
  if (backdrop.hidden) return;
  backdrop.classList.remove('open');
  setTimeout(() => { backdrop.hidden = true; }, 190);
}

function openHostSheet(host = null) {
  editingId = host?.id || null;
  $('sheetTitle').textContent = host ? t('action.editHost') : t('action.addHost');
  $('hostUrlInput').value = host ? host.url : '';
  $('hostNameInput').value = host ? host.name || '' : '';
  $('sheetError').hidden = true;
  const backdrop = $('sheetBackdrop');
  backdrop.hidden = false;
  requestAnimationFrame(() => {
    backdrop.classList.add('open');
    $('hostUrlInput').focus();
  });
}

function closeHostSheet() {
  const backdrop = $('sheetBackdrop');
  if (backdrop.hidden) return;
  backdrop.classList.remove('open');
  setTimeout(() => { backdrop.hidden = true; }, 190);
}

window.__onHostPingResult = (id, rawJson) => {
  try {
    const res = JSON.parse(rawJson);
    const host = hosts.find((h) => h.id === id);
    if (!host) return;
    if (res?.online) {
      statusById.set(id, { state: 'online', platform: res.platform || '' });
      let changed = false;
      if (res.name && !host.customName && host.name !== res.name) {
        host.name = res.name;
        changed = true;
      }
      if (res.platform && host.platform !== res.platform) {
        host.platform = res.platform;
        changed = true;
      }
      if (changed) saveData();
    } else {
      statusById.set(id, { state: 'offline' });
    }
    renderHosts();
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

function pingAllHosts() {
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
  $('refreshBtn').onclick = () => pingAllHosts();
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
      }
    } else {
      const item = {
        id: 'h-' + Date.now().toString(36) + '-' + Math.random().toString(36).slice(2, 6),
        url,
        name: enteredName || defaultHostName(url),
        customName: Boolean(enteredName),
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
      closeHostMenu();
      closeHostSheet();
    }
  });

  loadData();
  renderHosts();
  pingAllHosts();

  const params = new URLSearchParams(location.search);
  const failed = params.get('failed');
  if (failed) window.__onConnectionError(failed);

  if (!failed && params.get('manual') !== '1' && settings.autoConnect && hosts.length > 0) {
    const target = hosts.find((h) => h.id === settings.defaultHostId) || hosts[0];
    if (target) connectToHost(target);
  }
}

init();
