import { DEVICE_ICONS, createIcon } from './icons.js';
import { createFlag } from './flags.js';
import { LANGUAGES, getLang, getLangChoice, setLang, setPlatform, t } from './i18n.js';
import { hasWakeRoute } from './power.js';
import { phoneAskStep } from './phone-ask.js';
import { createDeviceMap } from './device-map.js';
import { addSample, autoPath, lanAddresses, lanUrl, linkPaths, loadPreferred, mergeNearby, readNearby, readPeerNetwork, readPeerPaths, rememberSites, savePreferred, sharedNetworks, usedPath, withoutKnownDevices } from './paths.js';
import { hostTheme, isExpectedTailscaleError } from './platform.js';
import { isNewerVersion, isUpdateRunning, peerUpdateTarget, readPeerStatus, versionLabel } from './versions.js';
import { hideSecret, hideSecrets, installSecrets, markSecret, secretText } from './secret.js';
import { makeSwappable } from './row-drag.js';
import { installTooltips } from './tooltip.js';
import { viewerWindowUrl } from './window-icon.js';

const invoke = window.__TAURI__?.core?.invoke;

const STORAGE_PAGE = 'tailremote.hub.page';
const STORAGE_DEVICE_VIEW = 'tailremote.hub.deviceView';
const STORAGE_SIDEBAR_COLLAPSED = 'tailremote.hub.sidebarCollapsed';
/** Icon and label of each choice for new connections. */
const MODE_CHOICES = {
  control: ['pointer', 'accessControl'],
  view: ['eye', 'accessView'],
  ask: ['question', 'accessAsk'],
};
const STORAGE_VIEWER_KEY = 'tailremote.hub.viewerKey';
const STORAGE_OVERRIDES = 'tailremote.hub.deviceOverrides';
const STORAGE_HIDDEN = 'tailremote.hub.hiddenDevices';
const STORAGE_ONBOARDED = 'tailremote.hub.onboarded';

const REPO_URL = 'https://github.com/Mailo037/tailremote';
const PEER_VERSION_MAX_AGE_MS = 5 * 60 * 1000;
const PEER_UPDATE_TIMEOUT_MS = 6 * 60 * 1000;
const PATHS_MAP_MS = 5000;
const PATHS_LIST_MS = 30 * 1000;
/** How long a device that cannot tell its paths is left alone. */
const PATHS_ASK_AGAIN_MS = 60 * 1000;
const PHONE_ASK_POLL_MS = 1000;
const POWER_POLL_MS = 2500;
const SLEEP_TIMEOUT_MS = 45 * 1000;
const SHUTDOWN_TIMEOUT_MS = 2 * 60 * 1000;
/** How long a device says that it connects if its window does not come to the front. */
const CONNECT_FEEDBACK_MS = 4000;
const WAKE_TIMEOUT_MS = 2 * 60 * 1000;

const PAGES = [
  ['share', 'connect', 'navShare'],
  ['devices', 'laptop', 'devicesTitle'],
  ['access', 'shield', 'accessTitle'],
  ['alerts', 'bell', 'alertsTitle'],
  ['settings', 'settings', 'settingsTitle'],
];

const ACCESS_MODES = ['control', 'view', 'ask'];
const DEVICE_ICON_META = [
  ['desktop', 'iconDesktop'],
  ['laptop', 'iconLaptop'],
  ['gaming', 'iconGaming'],
  ['server', 'iconServer'],
  ['terminal', 'iconTerminal'],
  ['home', 'iconHome'],
  ['work', 'iconWork'],
  ['tv', 'iconTv'],
  ['cloud', 'iconCloud'],
  ['phone', 'iconPhone'],
  ['studio', 'iconStudio'],
];

const $ = (id) => document.getElementById(id);

const state = {
  env: { platform: 'windows', port: 17581, hasLocalKey: false },
  localSys: {
    hostInstalled: false,
    hostWebOk: true,
    hostPath: null,
    launchAtLogin: false,
    remoteUnlock: false,
    aiCli: null,
    appVersion: '',
  },
  hasFetched: false,
  reachable: false,
  startingHost: false,
  status: null,
  offlineUpdate: null,
  peers: [],
  discovering: false,
  peersFailed: false,
  peerInfo: new Map(),
  /** Shows the devices as a map instead of a list. */
  mapOpen: loadMapOpen(),
  mapSelected: '',
  /** What `measure_paths` found for each device. */
  peerPaths: new Map(),
  /** The internet connection each device is behind, see `rememberSites`. */
  peerSites: new Map(),
  preferredPaths: loadPreferred(),
  /** The last measurements of each device, and the path chosen from them where that is automatic. */
  pathSamples: new Map(),
  autoPaths: new Map(),
  /** What other devices measured among themselves: `{ paths, nearby, at }`. Without `paths` they cannot tell. */
  peerReports: new Map(),
  /** Devices without Tailscale that the user does not want to see. */
  hiddenDevices: loadHidden(),
  page: loadPage(),
  directAddrIndex: 0,
  onboardingOpen: !loadOnboarded(),
  onboardingStep: 0,
  removingViewerId: 0,
  tailscale: { state: 'unknown', authUrl: null },
  tsTurningOn: false,
  tsTurnOnFailed: false,
  tsCopied: false,
  dirCopied: false,
  tsAiCopied: false,
  dirAiCopied: false,
  directBusy: false,
  settingsBusy: false,
  unlockBusy: false,
  wakingPeers: new Set(),
  connectingPeers: new Set(),
  /** Text under a device name for a while: waking, sleeping, or why it did not work. */
  peerFeedback: new Map(),
  /** Phones that were asked to share their screen, with the text to show while the user answers there. */
  phoneAsks: new Map(),
  /** The newest power action of each device. An older one stops following it. */
  powerRuns: new Map(),
  /** Devices where someone else is signed in. The next Shut down goes ahead anyway. */
  forceShutdown: new Set(),
  overrides: loadOverrides(),
  qrCache: new Map(),
  editingPeerKey: null,
  editingIcon: 'desktop',
  editingCustomImage: '',
  activeModal: null,
  updateChecking: false,
  updateCheckError: '',
  autoUpdateBusy: false,
  detailsCopied: false,
  alertsOn: false,
  alertsBusy: false,
};

let statusTimer = 0;
let peerTimer = 0;
let tsTimer = 0;
let toastTimer = 0;
let popupCleanup = null;
let deviceMap = null;
let pathsTimer = 0;
let toldPreferred = '';

function loadOnboarded() {
  try {
    return localStorage.getItem(STORAGE_ONBOARDED) === '1';
  } catch {
    return false;
  }
}

function saveOnboarded(done) {
  try {
    localStorage.setItem(STORAGE_ONBOARDED, done ? '1' : '0');
  } catch {}
}

function loadPage() {
  try {
    const saved = localStorage.getItem(STORAGE_PAGE);
    if (saved === 'info' || saved === 'updates') return saved === 'info' ? 'settings' : 'devices';
    return PAGES.some(([page]) => page === saved) ? saved : 'share';
  } catch {
    return 'share';
  }
}

function loadMapOpen() {
  try {
    return localStorage.getItem(STORAGE_DEVICE_VIEW) === 'map';
  } catch {
    return false;
  }
}

function saveMapOpen(open) {
  try {
    localStorage.setItem(STORAGE_DEVICE_VIEW, open ? 'map' : 'list');
  } catch {}
}

function savePage(page) {
  try {
    localStorage.setItem(STORAGE_PAGE, page);
  } catch {}
}

/** Identifies this Hub to other hosts, like the viewer does in a browser. */
function viewerKey() {
  let key = '';
  try {
    key = localStorage.getItem(STORAGE_VIEWER_KEY) || '';
  } catch {}
  if (/^[0-9a-f]{32}$/.test(key)) return key;
  key = Array.from(crypto.getRandomValues(new Uint8Array(16)), (b) => b.toString(16).padStart(2, '0')).join('');
  try {
    localStorage.setItem(STORAGE_VIEWER_KEY, key);
  } catch {}
  return key;
}

function loadOverrides() {
  try {
    const raw = localStorage.getItem(STORAGE_OVERRIDES);
    const parsed = raw ? JSON.parse(raw) : {};
    return parsed && typeof parsed === 'object' ? parsed : {};
  } catch {
    return {};
  }
}

function saveOverrides() {
  try {
    localStorage.setItem(STORAGE_OVERRIDES, JSON.stringify(state.overrides));
  } catch {}
}

async function hostApi(method, path, bodyObj = null, timeoutMs = 6000) {
  if (!invoke) {
    return { ok: false, status: 0, json: null, discoveryComplete: true, error: 'Tauri bridge unavailable' };
  }
  const body = bodyObj !== null ? JSON.stringify(bodyObj) : null;
  const res = await invoke('host_request', { method, path, body, timeoutMs });
  let json = null;
  if (res.body) {
    try {
      json = JSON.parse(res.body);
    } catch {}
  }
  return {
    ok: Boolean(res.ok),
    status: res.status || 0,
    json,
    discoveryComplete: res.discoveryComplete ?? true,
    error: res.error || (json && json.error) || null,
  };
}

// The Linux host can find and wake devices from its command line while it is not running.
async function offlineApi(command, args = {}) {
  try {
    const json = JSON.parse(await invoke(command, args));
    return { ok: true, json, discoveryComplete: true, error: null };
  } catch (e) {
    return { ok: false, json: null, discoveryComplete: true, error: String(e || '') };
  }
}

async function getQrSvg(url) {
  if (!url || !invoke) return '';
  if (state.qrCache.has(url)) return state.qrCache.get(url);
  try {
    const svg = await invoke('render_qr_svg', { text: url });
    state.qrCache.set(url, svg);
    return svg;
  } catch {
    return '';
  }
}

function setButtonContent(btn, iconName, label) {
  btn.textContent = '';
  if (iconName) btn.appendChild(createIcon(iconName));
  if (label) {
    const span = document.createElement('span');
    span.textContent = label;
    btn.appendChild(span);
  }
}

function showToast(msg, ms = 2200) {
  const el = $('toast');
  el.textContent = msg;
  el.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => {
    el.hidden = true;
  }, ms);
}

async function copyText(text) {
  if (!text) return false;
  try {
    await navigator.clipboard.writeText(text);
    return true;
  } catch {
    const ta = document.createElement('textarea');
    ta.value = text;
    ta.style.position = 'fixed';
    ta.style.opacity = '0';
    document.body.appendChild(ta);
    ta.select();
    let ok = false;
    try {
      ok = document.execCommand('copy');
    } catch {}
    ta.remove();
    return ok;
  }
}

function redactTokens(input) {
  return String(input || '').replace(/\btoken=[^\s&'"`,;)\]]+/gi, 'token=<redacted>');
}

// With an AI command line tool installed (Linux), the button opens it instead of only copying.
function aiButtonLabel(copied) {
  const cli = state.localSys.aiCli;
  if (cli) return copied ? t('openedAi', { cli }) : t('fixWithAi');
  return copied ? t('copiedAi') : t('copyAi');
}

async function sendPromptToAi(prompt) {
  const copied = await copyText(prompt);
  if (!state.localSys.aiCli) return copied;
  try {
    await invoke('open_ai_cli', { prompt });
    return true;
  } catch {
    return copied;
  }
}

function platformName() {
  return { macos: 'macOS', linux: 'Linux' }[state.env.platform] || 'Windows';
}

/** Version of the running host, or of this app while the host is not reachable. */
function hostVersion() {
  return (state.reachable && state.status?.update?.current) || state.localSys.appVersion;
}

function buildAiPrompt(context, rawError, statusText) {
  const ver = hostVersion();
  return [
    'Troubleshoot this issue using https://raw.githubusercontent.com/Mailo037/tailremote/main/SKILL.md:',
    `Platform: ${platformName()}`,
    `Version: ${ver}`,
    `Context: ${redactTokens(context)}`,
    `Error: ${redactTokens(rawError)}`,
    `Status: ${redactTokens(statusText)}`,
  ].join('\n');
}

function hasViewerAccessApi() {
  return Boolean(
    state.status &&
    (state.status.viewerAccess === true || typeof state.status.accessMode === 'string')
  );
}

function activeViewers() {
  if (hasViewerAccessApi()) {
    return Array.isArray(state.status.viewers) ? state.status.viewers : [];
  }
  const sessions = Array.isArray(state.status?.sessions) ? state.status.sessions : [];
  return sessions.map((s, idx) => ({
    id: idx + 1,
    address: s.peerId || s.id || `Session ${idx + 1}`,
    direct: Boolean(s.direct),
    role: 'control',
    legacy: true,
  }));
}

function blockedDevices() {
  return Array.isArray(state.status?.blocked) ? state.status.blocked : [];
}

function tailscaleNeedsAction() {
  return (
    state.tsTurningOn ||
    state.tailscale.state === 'missing' ||
    state.tailscale.state === 'off' ||
    state.tailscale.state === 'signin'
  );
}

function isTailscaleHttpsRequired() {
  const err = state.status?.networkError || '';
  return !state.status?.url && err.includes('login.tailscale.com/admin/dns');
}

function isTailscaleUnexpectedError() {
  const err = state.status?.networkError || '';
  if (state.status?.url || !err || isTailscaleHttpsRequired()) return false;
  return !isExpectedTailscaleError(err);
}

function directAddresses() {
  return Array.isArray(state.status?.direct?.addresses) ? state.status.direct.addresses : [];
}

function currentDirectAddr() {
  const list = directAddresses();
  if (!list.length) return null;
  const idx = Math.max(0, Math.min(state.directAddrIndex, list.length - 1));
  state.directAddrIndex = idx;
  return list[idx];
}

function peerKey(peer) {
  return peer.dns || peer.id || peer.name || '';
}

function isSelfPeer(peer) {
  const ownName = String(state.status?.name || '').trim().toLocaleLowerCase();
  return Boolean(ownName) && String(peer?.name || '').trim().toLocaleLowerCase() === ownName;
}

function peerOverride(peer) {
  return state.overrides[peerKey(peer)] || null;
}

function peerDisplayName(peer) {
  const ov = peerOverride(peer);
  return (ov?.name || '').trim() || peer.name || peer.dns || peer.id;
}

function peerIconInfo(peer) {
  const ov = peerOverride(peer);
  if (ov?.customImage) return { customImage: ov.customImage };
  if (ov?.icon && DEVICE_ICONS[ov.icon]) return { icon: ov.icon };
  if (DEVICE_ICONS[peer.deviceType]) return { icon: peer.deviceType };
  return { icon: 'laptop' };
}

function loadHidden() {
  try {
    const saved = JSON.parse(localStorage.getItem(STORAGE_HIDDEN) || '[]');
    return new Set(Array.isArray(saved) ? saved.filter((key) => typeof key === 'string') : []);
  } catch {
    return new Set();
  }
}

/** Computers without Tailscale that this one or another device of the user finds in its local network. */
function nearbyPeers({ hidden = false } = {}) {
  const online = new Map(state.peers.filter((peer) => peer.available !== false).map((peer) => [peerKey(peer), peer]));
  const reports = [...state.peerReports]
    .filter(([key]) => !key || online.has(key))
    .map(([key, { nearby }]) => ({ key, nearby }));
  return withoutKnownDevices(mergeNearby(reports), [...state.peers, { name: state.status?.name }])
    .map(({ id, name, ms, url, relay }) => ({
      id: `via:${id}`,
      name,
      nearby: true,
      relay,
      deviceType: 'desktop',
      available: true,
      online: true,
      latencyMs: ms,
      url: relay ? `${peerUrl(online.get(relay)).replace(/\/$/, '')}/via/${id}` : url,
    }))
    .filter((peer) => peer.url && state.hiddenDevices.has(peer.id) === hidden);
}

function setHidden(keys) {
  state.hiddenDevices = new Set(keys);
  try {
    localStorage.setItem(STORAGE_HIDDEN, JSON.stringify([...keys]));
  } catch {}
  renderDevices();
}

/** Phones announce themselves to the local PC when the beta presence switch is on. */
function devicePeers() {
  const phones = Array.isArray(state.status?.uacPhones)
    ? state.status.uacPhones
      .filter((phone) => phone && phone.id)
      .map((phone) => ({
        ...phone,
        phone: true,
        deviceType: 'phone',
        available: true,
        online: true,
        networkPath: phone.lan ? 'LAN' : 'Tailscale',
      }))
    : [];
  // A phone that shares its screen has an address to connect to. It may be new to this PC.
  for (const shared of state.status?.sharedPhones || []) {
    const listed = phones.find((phone) => phone.id === shared.id);
    if (listed) listed.url = shared.url;
    else phones.push({ ...shared, phone: true, deviceType: 'phone', available: true, online: true, networkPath: shared.lan ? 'LAN' : 'Tailscale' });
  }
  const known = new Set(state.peers.map((peer) => peerKey(peer)));
  return [...state.peers.filter((peer) => !isSelfPeer(peer)), ...nearbyPeers(), ...phones.filter((phone) => !known.has(peerKey(phone)))];
}

function controllingPeerIds() {
  const set = new Set();
  for (const s of state.status?.sessions || []) {
    if (s.peerId) set.add(s.peerId);
  }
  return set;
}

function formatLastSeen(iso) {
  if (!iso || iso.startsWith('0001-')) return '';
  const ts = Date.parse(iso);
  if (!Number.isFinite(ts)) return '';
  const diffSec = Math.max(0, Math.floor((Date.now() - ts) / 1000));
  if (diffSec < 60) return t('justNow');
  const mins = Math.floor(diffSec / 60);
  if (mins < 60) return t('minAgo', { n: mins });
  const hrs = Math.floor(mins / 60);
  if (hrs < 24) return t('hrAgo', { n: hrs });
  return t('dayAgo', { n: Math.floor(hrs / 24) });
}

function applyStaticIconsAndLabels() {
  $('brandIcon').replaceChildren(createIcon('brand'));
  for (const [page, icon, label] of PAGES) {
    const btn = document.getElementById(`${page}NavBtn`);
    btn.title = t(label);
    btn.querySelector('.icon-slot').replaceChildren(createIcon(icon));
    btn.querySelector('.nav-label').textContent = t(label);
  }
  $('sidebarToggle').replaceChildren(createIcon('sidebar'));
  renderSidebarWidth();
  $('winMinBtn').replaceChildren(createIcon('minimize'));
  $('winCloseBtn').replaceChildren(createIcon('close'));
  $('dirIcon').replaceChildren(createIcon('lan'));
  $('dirAddrChevron').replaceChildren(createIcon('chevronDown'));
  $('dirResetBtn').replaceChildren(createIcon('refresh'));
  for (const id of ['tsZoomBtn', 'dirZoomBtn']) $(id).replaceChildren(createIcon('expand'));
  $('refreshPeersBtn').replaceChildren(createIcon('refresh'));
  $('refreshPeersBtn').title = t('devicesRefresh');
  $('devicesMapEl').setAttribute('aria-label', t('devicesMap'));

  $('dirTitle').textContent = t('directTitle');
  $('dirNoInterface').textContent = t('directNoIface');
  $('dirResetBtn').title = t('directResetTip');
  for (const id of ['tsZoomBtn', 'dirZoomBtn']) $(id).title = t('enlargeQr');
  $('setLangIcon').replaceChildren(createIcon('language'));
  $('setLangTitle').textContent = t('settingsLanguage');
  $('setLangSub').textContent = t('settingsLanguageSub');
  $('setLangChevron').replaceChildren(createIcon('chevronDown'));
  $('permTitle').textContent = t('permTitle');
  $('setLoginIcon').replaceChildren(createIcon('power'));
  $('setLoginTitle').textContent = t('launchAtLogin');
  $('setLoginSub').textContent = t('onboardLoginSub');
  $('setUnlockIcon').replaceChildren(createIcon('shield'));
  $('setUnlockTitle').textContent = t('remoteUnlock');
  $('setOnboardIcon').replaceChildren(createIcon('sparkle'));
  $('setOnboardTitle').textContent = t('settingsOnboarding');
  $('setOnboardSub').textContent = t('settingsOnboardingSub');
  setButtonContent($('setOnboardBtn'), 'sparkle', t('settingsOnboardingBtn'));
  $('accessNewLabel').textContent = t('accessNew');
  for (const id of ['accessModeSeg', 'obAccessSeg']) {
    for (const btn of $(id).querySelectorAll('.seg-btn')) {
      const [icon, label] = MODE_CHOICES[btn.dataset.mode];
      btn.replaceChildren(createIcon(icon), t(label));
    }
  }
  $('accessConnectedLabel').textContent = t('accessConnected');
  $('accessBlockedLabel').textContent = t('accessBlocked');

  $('alertsIcon').replaceChildren(createIcon('bell'));
  $('alertsReceiveTitle').textContent = t('alertsReceive');
  $('alertsReceiveSub').textContent = t('alertsReceiveSub');
  setButtonContent($('alertsTestBtn'), 'bell', t('alertsTest'));
  $('alertsSendTitle').textContent = t('alertsSend');
  $('alertsSendSub').textContent = t('alertsSendSub');
  $('alertsUnlockIcon').replaceChildren(createIcon('shield'));
  $('alertsUnlockTitle').textContent = t('remoteUnlock');
  $('alertsUnlockSub').textContent = t('alertsNeedsUnlock');
  setButtonContent($('alertsUnlockBtn'), 'power', t('turnOn'));

  $('aboutTitle').textContent = t('aboutTitle');
  $('updateIcon').replaceChildren(createIcon('download'));
  $('autoUpdateIcon').replaceChildren(createIcon('refresh'));
  $('autoUpdateTitle').textContent = t('autoUpdate');
  $('infoThisTitle').textContent = t('thisPc');
  setButtonContent($('infoReleasesBtn'), 'connect', t('infoReleases'));
  setButtonContent($('infoSourceBtn'), 'code', t('infoSource'));

  // Onboarding static icons & labels
  $('obTsIcon').replaceChildren(createIcon('desktop'));
  $('obDirIcon').replaceChildren(createIcon('lan'));
  $('onboardSkipBtn').textContent = t('onboardSkip');
  $('onboardTitle0').textContent = t('onboardTitle0');
  $('onboardSub0').textContent = t('onboardSub0');
  $('onboardTitle1').textContent = t('onboardTitle1');
  $('onboardSub1').textContent = t('onboardSub1');
  $('onboardTitle2').textContent = t('onboardTitle2');
  $('onboardSub2').textContent = t('onboardSub2');
  $('obDirTitle').textContent = t('directTitle');
  $('obAccessLabel').textContent = t('accessNew');
  $('obLoginTitle').textContent = t('launchAtLogin');
  $('obLoginSub').textContent = t('onboardLoginSub');
  setButtonContent($('onboardBackBtn'), 'back', t('onboardBack'));

  $('portModalTitle').textContent = t('directPortTitle');
  $('portModalSub').textContent = t('directPortHint');
  $('portCancelBtn').textContent = t('cancel');
  setButtonContent($('portApplyBtn'), 'check', t('apply'));
  $('editDeviceTitle').textContent = t('editDevice');
  setButtonContent($('editDeviceResetBtn'), 'undo', t('reset'));
  $('editDeviceCancelBtn').textContent = t('cancel');
  setButtonContent($('editDeviceSaveBtn'), 'check', t('save'));
  $('qrModalTitle').textContent = t('qrTitle');
  setButtonContent($('qrModalCopyBtn'), 'copy', t('copyLink'));
  $('qrModalCloseBtn').textContent = t('close');
}

function positionThumb(trackEl, thumbEl, activeIndex, count) {
  if (!trackEl || !thumbEl || count <= 0) return;
  const idx = Math.max(0, Math.min(activeIndex, count - 1));
  const widthPct = 100 / count;
  thumbEl.style.width = `calc(${widthPct}% - ${(6 / count).toFixed(2)}px)`;
  thumbEl.style.transform = `translateX(${idx * 100}%)`;
}

async function renderShareCards() {
  const s = state.status;
  const tsAction = tailscaleNeedsAction();
  const dirEnabled = Boolean(s?.direct?.enabled);
  const dirError = s?.direct?.error || '';

  const devIcon = s?.deviceType === 'laptop' ? 'laptop' : 'desktop';
  $('tsDeviceIcon').replaceChildren(createIcon(devIcon));
  $('tsHostName').textContent = s?.name || t('thisPc');

  const chip = $('tsStateChip');
  let chipText = '';
  let chipOn = false;
  if (state.tsTurningOn) {
    chipText = t('tsStateStarting');
  } else if (state.tailscale.state === 'on' || (state.tailscale.state === 'unknown' && s?.url)) {
    chipText = t('tsStateOn');
    chipOn = true;
  } else if (state.tailscale.state === 'off') {
    chipText = t('tsStateOff');
  } else if (state.tailscale.state === 'missing') {
    chipText = t('tsStateMissing');
  } else if (state.tailscale.state === 'signin') {
    chipText = t('tsStateSignIn');
  } else if (state.tailscale.state === 'starting') {
    chipText = t('tsStateStarting');
  }
  chip.hidden = !chipText;
  chip.textContent = chipText;
  chip.classList.toggle('on', chipOn);

  let hint = '';
  let hintErr = false;
  if (!state.hasFetched) hint = t('hintStarting');
  else if (tsAction) {
    hint = state.tsTurnOnFailed ? t('tsTurnOnFailed') : t('tsOffHint');
    hintErr = state.tsTurnOnFailed;
  } else if (!state.reachable) {
    if (state.localSys.hostInstalled && !state.localSys.hostWebOk) {
      hint = t('hintHostIncomplete');
      hintErr = true;
    } else {
      hint = t('hintWaiting');
    }
  } else if (s?.url && !(s.displays?.length)) hint = t('hintNoDisplay');
  else if (s?.url) hint = t('hintScanOrCopy');
  else if (isTailscaleHttpsRequired()) hint = t('tsHttpsRequired');
  else if (isTailscaleUnexpectedError()) {
    hint = s.networkError;
    hintErr = true;
  } else if (s?.networkError) {
    hint = s.networkError;
    hintErr = true;
  } else hint = t('hintConnectingTs');

  const hintEl = $('tsHint');
  hintEl.textContent = hint;
  hintEl.classList.toggle('is-error', hintErr);

  const httpsReq = !tsAction && isTailscaleHttpsRequired();
  const unexpected = !tsAction && isTailscaleUnexpectedError();

  const tsCopyBtn = $('tsCopyBtn');
  tsCopyBtn.hidden = tsAction || !s?.url;
  setButtonContent(tsCopyBtn, state.tsCopied ? 'check' : 'copy', state.tsCopied ? t('copied') : t('copyLink'));

  $('tsZoomBtn').hidden = tsCopyBtn.hidden;

  const hostIncomplete = state.localSys.hostInstalled && !state.localSys.hostWebOk;
  const showStartHost = state.hasFetched && !state.reachable && !tsAction && (state.localSys.hostInstalled || hostIncomplete);
  // Devices shows the same two buttons while it has nothing to list.
  const tsStartHostBtn = $('tsStartHostBtn');
  for (const btn of [tsStartHostBtn, $('devicesStartHostBtn')]) {
    btn.hidden = !showStartHost;
    btn.disabled = state.startingHost;
    btn.className = state.startingHost ? 'btn btn-neutral' : 'btn btn-accent';
    if (hostIncomplete) setButtonContent(btn, 'download', t('downloadSetupBtn'));
    else setButtonContent(btn, 'power', state.startingHost ? t('startingHostBtn') : t('startHostBtn'));
  }

  const tsPowerBtn = $('tsPowerBtn');
  const powerIcon = state.tailscale.state === 'missing'
    ? 'download'
    : state.tailscale.state === 'signin'
      ? 'signIn'
      : 'power';
  const powerLabel = state.tsTurningOn
    ? t('tsTurningOn')
    : state.tailscale.state === 'missing'
      ? t('tsInstall')
      : state.tailscale.state === 'signin'
        ? t('tsSignIn')
        : t('tsTurnOn');
  for (const btn of [tsPowerBtn, $('devicesPowerBtn')]) {
    btn.hidden = !tsAction;
    btn.disabled = state.tsTurningOn;
    btn.className = state.tsTurningOn ? 'btn btn-neutral' : 'btn btn-accent';
    setButtonContent(btn, powerIcon, powerLabel);
  }

  const tsConsoleBtn = $('tsConsoleBtn');
  tsConsoleBtn.hidden = !httpsReq;
  setButtonContent(tsConsoleBtn, 'connect', t('tsOpenConsole'));

  const tsAiBtn = $('tsAiBtn');
  tsAiBtn.hidden = !unexpected;
  setButtonContent(tsAiBtn, state.tsAiCopied ? 'check' : 'copy', aiButtonLabel(state.tsAiCopied));

  $('tsActions').hidden =
    tsCopyBtn.hidden && tsStartHostBtn.hidden && tsPowerBtn.hidden && tsConsoleBtn.hidden && tsAiBtn.hidden;

  const tsQrBox = $('tsQrBox');
  markSecret(tsQrBox, 'tsQr');
  if (!tsAction && s?.url) {
    const svg = await getQrSvg(s.url);
    if (svg) {
      tsQrBox.hidden = false;
      if (tsQrBox.dataset.url !== s.url) {
        tsQrBox.dataset.url = s.url;
        tsQrBox.innerHTML = svg;
      }
    } else {
      tsQrBox.hidden = true;
    }
  } else {
    tsQrBox.hidden = true;
  }

  // Direct Network
  const directPort = s?.direct?.port || 7444;
  $('dirPortBtn').textContent = `:${directPort}`;
  $('dirPortBtn').disabled = !state.reachable;

  const dirSub = $('dirSubtitle');
  dirSub.textContent = dirError
    ? dirError
    : dirEnabled
      ? t('directSubActive')
      : t('directSubInactive');
  dirSub.classList.toggle('is-error', Boolean(dirError));

  const dirToggle = $('dirToggle');
  dirToggle.setAttribute('aria-checked', String(dirEnabled));
  dirToggle.disabled = !state.reachable || state.directBusy;

  $('dirErrorActions').hidden = !dirError;
  setButtonContent($('dirAiBtn'), state.dirAiCopied ? 'check' : 'copy', aiButtonLabel(state.dirAiCopied));

  $('dirExpanded').hidden = !dirEnabled;
  const addrs = directAddresses();
  const activeAddr = currentDirectAddr();
  $('dirAddrBtn').hidden = addrs.length === 0;
  $('dirNoInterface').hidden = addrs.length > 0;
  // With several addresses it is a menu, which has an entry to hide them again.
  markSecret($('dirAddrBtn'), 'dirAddr', { keepsClick: true });
  if (activeAddr) {
    $('dirAddrLabel').textContent = activeAddr.label || activeAddr.url || activeAddr.address;
  }

  const dirShareUrl = activeAddr ? (activeAddr.shareUrl || activeAddr.url || '') : '';
  const dirQrUrl = activeAddr ? (activeAddr.qrUrl || activeAddr.shareUrl || activeAddr.url || '') : '';
  const dirCopyBtn = $('dirCopyBtn');
  dirCopyBtn.disabled = !dirShareUrl;
  setButtonContent(dirCopyBtn, state.dirCopied ? 'check' : 'copy', state.dirCopied ? t('copied') : t('copyLink'));
  $('dirZoomBtn').disabled = !dirQrUrl;
  $('dirResetBtn').disabled = !state.reachable || state.directBusy;

  const dirQrBox = $('dirQrBox');
  markSecret(dirQrBox, 'dirQr');
  if (dirEnabled && dirQrUrl) {
    const svg = await getQrSvg(dirQrUrl);
    if (svg) {
      dirQrBox.hidden = false;
      if (dirQrBox.dataset.url !== dirQrUrl) {
        dirQrBox.dataset.url = dirQrUrl;
        dirQrBox.innerHTML = svg;
      }
    } else {
      dirQrBox.hidden = true;
    }
  } else {
    dirQrBox.hidden = true;
  }
}

function renderSidebar() {
  const s = state.status;
  const tsAction = tailscaleNeedsAction();
  const tsActive = !tsAction && Boolean(s?.url) && !s?.networkError;
  const dirActive = Boolean(s?.direct?.enabled) && !s?.direct?.error;
  const online = tsActive || dirActive;
  const connections = Number(s?.connections || 0);
  const displays = Array.isArray(s?.displays) ? s.displays.length : 0;

  let badgeState = 'starting';
  let badgeText = t('statusStarting');
  if (state.hasFetched) {
    if (!state.reachable || !online) {
      badgeState = 'offline';
      badgeText = t('statusOffline');
    } else if (!displays) {
      badgeState = 'offline';
      badgeText = t('statusNoDisplay');
    } else if (connections > 0) {
      badgeState = 'connected';
      badgeText = t('statusConnectedFmt', { n: connections });
    } else if (!tsActive) {
      badgeState = 'ready';
      badgeText = t('statusLanOnly');
    } else {
      badgeState = 'ready';
      badgeText = t('statusReady');
    }
  }
  $('statusBadge').dataset.state = badgeState;
  $('statusText').textContent = badgeText;

  $('statusBadge').title = badgeText;

  for (const [page] of PAGES) {
    const active = !state.onboardingOpen && state.page === page;
    const btn = document.getElementById(`${page}NavBtn`);
    btn.classList.toggle('active', active);
    if (active) btn.setAttribute('aria-current', 'page');
    else btn.removeAttribute('aria-current');
  }

  const viewers = activeViewers();
  const pendingCount = viewers.filter((v) => v.role === 'ask').length;
  const countBadge = $('accessCountBadge');
  countBadge.hidden = viewers.length === 0;
  countBadge.classList.toggle('is-pending', pendingCount > 0);
  countBadge.textContent = String(pendingCount || viewers.length);

  $('settingsUpdateDot').hidden = localUpdate().phase === 'idle';
}

/**
 * Pages are rebuilt all the time. A button that is replaced while it is held down never gets its
 * click, so drawing waits until it is let go.
 */
let buttonHeld = false;
const heldRenders = new Set();

function waitsForButton(render) {
  if (buttonHeld) heldRenders.add(render);
  return buttonHeld;
}

function watchHeldButtons() {
  document.addEventListener('pointerdown', (ev) => {
    buttonHeld = Boolean(ev.target.closest?.('.content button, .content .is-draggable'));
  }, true);
  // The click comes right after this event.
  const release = () => setTimeout(() => {
    buttonHeld = false;
    const renders = [...heldRenders];
    heldRenders.clear();
    for (const render of renders) render();
  }, 0);
  for (const type of ['pointerup', 'pointercancel']) window.addEventListener(type, release, true);
  // Not while capturing: that would also be every field that loses the focus.
  window.addEventListener('blur', release);
}

function renderDevices() {
  if (waitsForButton(renderDevices)) return;
  const listEl = $('devicesList');
  const emptyEl = $('devicesEmpty');
  $('refreshPeersBtn').classList.toggle('spinning', state.discovering);
  const peers = devicePeers();
  $('devicesFix').hidden = peers.length > 0;

  const nearby = nearbyPeers();
  const hiddenCount = nearbyPeers({ hidden: true }).length;
  $('hiddenDevices').hidden = hiddenCount === 0;
  $('hiddenDevicesText').textContent = t('nearbyHidden', { n: hiddenCount });
  $('hiddenDevicesBtn').textContent = t('show');
  const mapOpen = state.mapOpen && state.peers.length + nearby.length > 0;
  $('devicesPage').classList.toggle('is-map', mapOpen);
  $('devicesMapEl').hidden = !mapOpen;
  $('devicesList').hidden = mapOpen;
  if (!mapOpen) $('mapDetails').hidden = true;
  deviceMap?.show(isMapVisible());

  if (!peers.length) {
    emptyEl.hidden = false;
    emptyEl.textContent = state.discovering
      ? t('devicesLooking')
      : state.peersFailed
        ? t('devicesFailed')
        : t('devicesEmpty');
    listEl.textContent = '';
    return;
  }

  emptyEl.hidden = true;
  if (mapOpen) renderDeviceMap();
  else listEl.replaceChildren(...peers.map((peer) => buildDeviceRow(peer)));
}

function buildDeviceRow(peer, { edit = false } = {}) {
  const key = peerKey(peer);
  const controlling = controllingPeerIds();
  const isOnline = peer.available !== false;
  const isControlling = Boolean(peer.id && controlling.has(peer.id));
  const isWaking = state.wakingPeers.has(key);
  const feedback = state.peerFeedback.get(key);
  const peerInfo = state.peerInfo.get(key);
  const version = versionLabel(peerInfo?.version);
  const updateRunning = Boolean(peerInfo?.busy) || isUpdateRunning(peerInfo?.phase);
  const updateTargetVersion = !peer.phone && isOnline && !updateRunning ? peerUpdateVersion(peer) : '';
  const updateError = peerInfo?.message || peerInfo?.error || '';

  const row = document.createElement('div');
  row.className = 'row';
  row.dataset.key = key;
  if (!peer.phone) {
    row.addEventListener('contextmenu', (ev) => {
      ev.preventDefault();
      openPeerContextMenu(peer, ev.clientX, ev.clientY);
    });
  }

  const tile = document.createElement('div');
  tile.className = 'row-icon';
  if (isControlling) tile.classList.add('is-active');
  if (!isOnline) row.classList.add('is-offline');

  const iconInfo = peerIconInfo(peer);
  if (iconInfo.customImage) {
    const img = document.createElement('img');
    img.src = iconInfo.customImage;
    img.alt = '';
    tile.appendChild(img);
  } else {
    tile.appendChild(createIcon(iconInfo.icon));
  }
  row.appendChild(tile);

  const info = document.createElement('div');
  info.className = 'row-text';
  const nameEl = document.createElement('div');
  nameEl.className = 'row-title';
  nameEl.textContent = peerDisplayName(peer);
  info.appendChild(nameEl);

  const subEl = document.createElement('div');
  subEl.className = 'row-sub';
  const phoneAsk = state.phoneAsks.get(key);
  if (phoneAsk) {
    subEl.classList.add('is-accent', 'is-wrapped');
    subEl.setAttribute('role', 'status');
    subEl.textContent = phoneAsk.text;
  } else if (peer.phone && !(feedback && feedback.expiresAt > Date.now())) {
    subEl.classList.add('is-accent');
    const way = peer.lan ? t('networkLan') : t('networkMapTailscale');
    subEl.textContent = peer.url ? `${way} · ${t('phoneSharing')}` : peer.lan ? `${way} · ${t('networkSame')}` : way;
  } else if (peer.nearby && !(feedback && feedback.expiresAt > Date.now())) {
    const relay = state.peers.find((item) => peerKey(item) === peer.relay);
    subEl.textContent = [relay ? t('nearbyThrough', { name: peerDisplayName(relay) }) : 'LAN', formatMs(peer.latencyMs)].join(' · ');
  } else if (feedback && feedback.expiresAt > Date.now()) {
    subEl.textContent = feedback.text;
    subEl.classList.toggle('is-error', feedback.isError);
    subEl.classList.add('is-wrapped');
  } else if (isControlling) {
    subEl.classList.add('is-accent');
    subEl.textContent = [t('controllingThisPc'), version].filter(Boolean).join(' · ');
  } else if (isOnline) {
    const parts = [];
    const lan = pathOf(peer) === 'lan' ? state.peerPaths.get(key).lan : null;
    if (lan) parts.push('LAN', formatMs(lan.ms));
    else {
      if (peer.networkPath) parts.push(peer.networkPath);
      const ms = state.peerPaths.get(key)?.tailscale?.ms ?? peer.latencyMs;
      if (typeof ms === 'number') parts.push(formatMs(ms));
    }
    if (!parts.length) parts.push(t('online'));
    if (version) parts.push(version);
    subEl.textContent = parts.join(' · ');
  } else {
    const ago = formatLastSeen(peer.lastSeen);
    subEl.textContent = ago ? `${t('offline')} · ${ago}` : t('offline');
  }
  info.appendChild(subEl);
  if (updateRunning || updateError || updateTargetVersion) {
    const updateEl = document.createElement('div');
    updateEl.className = 'row-sub';
    if (updateTargetVersion) updateEl.classList.add('is-accent');
    if (updateError && !updateRunning) updateEl.classList.add('is-error', 'is-wrapped');
    updateEl.textContent = updateRunning
      ? (isUpdateRunning(peerInfo?.phase)
        ? updatePhaseText(peerInfo.phase, peerInfo.progress)
        : t('updateChecking'))
      : updateError || t('updateAvailable', { ver: updateTargetVersion });
    info.appendChild(updateEl);
  }
  if (peer.subnet) {
    const onLocalNetwork = peerOnLocalNetwork(peer);
    const networkEl = document.createElement('div');
    networkEl.className = `row-sub network-sub${onLocalNetwork ? ' is-same' : ''}`;
    networkEl.textContent = `${t('networkLan')} · ${t(onLocalNetwork ? 'networkSame' : 'networkOther')}`;
    info.appendChild(networkEl);
  }
  row.appendChild(info);

  const actions = document.createElement('div');
  actions.className = 'row-actions';

  if (phoneAsk) {
    const cancelBtn = document.createElement('button');
    cancelBtn.type = 'button';
    cancelBtn.className = 'btn btn-neutral';
    setButtonContent(cancelBtn, '', t('cancel'));
    cancelBtn.addEventListener('click', () => cancelPhoneAsk(peer));
    actions.appendChild(cancelBtn);
  } else if (isOnline) {
    const actBtn = document.createElement('button');
    actBtn.type = 'button';
    actBtn.className = 'btn btn-neutral';
    const connecting = state.connectingPeers.has(key);
    actBtn.disabled = connecting;
    setButtonContent(actBtn, 'connect', connecting ? t('connecting') : peer.viewing ? t('show') : t('connect'));
    actBtn.addEventListener('click', () => connectPeer(peer));
    actions.appendChild(actBtn);
  } else if (!peer.phone && peer.canWake) {
    const wakeBtn = document.createElement('button');
    wakeBtn.type = 'button';
    wakeBtn.className = 'btn btn-neutral';
    wakeBtn.disabled = isWaking;
    setButtonContent(wakeBtn, 'power', isWaking ? t('waking') : t('wakeConnect'));
    wakeBtn.addEventListener('click', () => wakePeer(peer, { connect: true }));
    actions.appendChild(wakeBtn);
  }

  if (updateTargetVersion) {
    const updateBtn = document.createElement('button');
    updateBtn.type = 'button';
    updateBtn.className = 'btn btn-accent';
    setButtonContent(updateBtn, 'download', t('updateNow'));
    updateBtn.addEventListener('click', () => updatePeer(peer));
    actions.appendChild(updateBtn);
  }

  if (edit && peer.nearby) {
    const hideBtn = document.createElement('button');
    hideBtn.type = 'button';
    hideBtn.className = 'btn btn-neutral';
    hideBtn.textContent = t('hide');
    hideBtn.addEventListener('click', () => setHidden([...state.hiddenDevices, key]));
    actions.appendChild(hideBtn);
  }

  if (edit) {
    const editBtn = document.createElement('button');
    editBtn.type = 'button';
    editBtn.className = 'btn btn-icon';
    editBtn.title = t('editDevice');
    editBtn.setAttribute('aria-label', t('editDevice'));
    editBtn.appendChild(createIcon('edit'));
    editBtn.addEventListener('click', () => openEditDeviceModal(peer));
    actions.appendChild(editBtn);
  }

  if (!peer.phone) {
    const moreBtn = document.createElement('button');
    moreBtn.type = 'button';
    moreBtn.className = 'btn btn-icon';
    moreBtn.appendChild(createIcon('more'));
    moreBtn.addEventListener('click', (ev) => {
      ev.stopPropagation();
      const rect = moreBtn.getBoundingClientRect();
      openPeerContextMenu(peer, rect.right, rect.bottom + 4, true);
    });
    actions.appendChild(moreBtn);
  }

  row.appendChild(actions);
  return row;
}

/** `0.4` becomes `<1 ms`: below one millisecond the number says nothing. */
function formatMs(ms) {
  return ms < 1 ? '<1 ms' : `${Math.round(ms)} ms`;
}

/** The path a connection to this device takes right now: `lan` or `tailscale`. */
function pathOf(peer) {
  const key = peerKey(peer);
  return usedPath(state.preferredPaths.get(key), state.peerPaths.get(key), state.autoPaths.get(key));
}

function isMapVisible() {
  return state.mapOpen && !state.onboardingOpen && state.page === 'devices' && state.peers.length > 0;
}

function renderDeviceViewButton() {
  const label = t(state.mapOpen ? 'devicesList' : 'devicesMap');
  const btn = $('devicesViewBtn');
  if (btn.title === label) return;
  btn.title = label;
  btn.setAttribute('aria-label', label);
  btn.replaceChildren(createIcon(state.mapOpen ? 'list' : 'map'));
}

/** How Tailscale itself reaches a device, or why there is no time to show. */
function tailscaleDetail(measured) {
  if (!measured) return t('pathMeasuring');
  if (!measured.tailscale) return t('pathNoAnswer');
  const { ms, route } = measured.tailscale;
  const how = route === 'lan'
    ? t('pathOverLan')
    : route?.startsWith('relay:')
      ? t('pathRelay', { region: route.slice(6) })
      : route === 'direct'
        ? t('pathDirect')
        : '';
  return [formatMs(ms), how].filter(Boolean).join(' · ');
}

function lanDetail(peer, measured) {
  const network = state.peerInfo.get(peerKey(peer))?.network;
  if (measured?.lan) return formatMs(measured.lan.ms);
  if (!network || !measured) return t('pathMeasuring');
  const name = peerDisplayName(peer);
  if (!network.direct) return t('pathLanOff', { name });
  if (state.reachable && !lanAddresses(network, state.status?.lan).length) return t('pathLanOther', { name });
  return t('pathNoAnswer');
}

function mapPaths(peer) {
  // Through another device, the line starts there, see `mapLinks`.
  if (peer.nearby) return peer.relay ? [] : [{ id: 'lan', label: `LAN ${formatMs(peer.latencyMs)}`, title: t('networkSame'), used: true, dead: false }];
  const key = peerKey(peer);
  const measured = state.peerPaths.get(key);
  if (peer.available === false) return [{ id: 'tailscale', label: '', title: '', used: false, dead: true }];
  const used = pathOf(peer);
  const paths = [{
    id: 'tailscale',
    label: ['Tailscale', measured?.tailscale && formatMs(measured.tailscale.ms)].filter(Boolean).join(' '),
    title: tailscaleDetail(measured),
    used: used === 'tailscale',
    dead: Boolean(measured) && !measured.tailscale,
  }];
  // A preferred path stays on the map while it does not answer, so that it can be changed there.
  if (measured?.lan || state.preferredPaths.get(key) === 'lan') {
    paths.unshift({
      id: 'lan',
      label: ['LAN', measured?.lan && formatMs(measured.lan.ms)].filter(Boolean).join(' '),
      title: lanDetail(peer, measured),
      used: used === 'lan',
      dead: !measured?.lan,
    });
  }
  return paths;
}

/** Two lines between other devices that are in one network with each other, but not with this computer. */
function mapLinks() {
  const nearby = nearbyPeers().filter((peer) => peer.relay).map((peer) => ({
    from: peer.relay,
    to: peerKey(peer),
    paths: [{ id: 'lan', label: `LAN ${formatMs(peer.latencyMs)}`, title: t('networkSame'), used: true, dead: false }],
  }));
  const devices = state.peers.filter((peer) => peer.available !== false && !isSelfPeer(peer)).map((peer) => {
    const key = peerKey(peer);
    return { key, network: state.peerInfo.get(key)?.network, sites: state.peerSites.get(key) };
  });
  return [...nearby, ...sharedNetworks(devices).map(({ from, to }) => ({
    from,
    to,
    paths: linkPaths(toldPath(from, to), Boolean(state.peerPaths.get(from)?.tailscale && state.peerPaths.get(to)?.tailscale))
      .map((path) => ({
        ...path,
        label: [path.id === 'lan' ? 'LAN' : 'Tailscale', path.ms && formatMs(path.ms)].filter(Boolean).join(' '),
        title: [path.id === 'lan' && t('networkSame'), path.dead && t('pathNoAnswer'), path.used && t('pathPreferred')].filter(Boolean).join(' · '),
      })),
  }))];
}

/** What one of two other devices measured to the other one. */
function toldPath(from, to) {
  return state.peerReports.get(from)?.paths?.get(to) || state.peerReports.get(to)?.paths?.get(from);
}

function renderDeviceMap() {
  const controlling = controllingPeerIds();
  const peers = [...state.peers.filter((peer) => !isSelfPeer(peer)), ...nearbyPeers()];
  const selected = peers.find((peer) => peerKey(peer) === state.mapSelected);
  const details = $('mapDetails');
  details.hidden = !selected;
  if (selected) {
    const body = $('mapDetailsBody');
    details.replaceChildren($('mapDetailsGrip'), body);
    body.replaceChildren(buildDeviceRow(selected, { edit: true }), ...(selected.available === false || selected.nearby ? [] : buildPathRows(selected)));
  }
  deviceMap?.update(
    {
      name: state.status?.name || t('thisPc'),
      sub: state.status?.name ? t('thisPc') : '',
      icon: { icon: DEVICE_ICONS[state.status?.deviceType] ? state.status.deviceType : 'desktop' },
    },
    peers.map((peer) => ({
      key: peerKey(peer),
      name: peerDisplayName(peer),
      sub: peer.available === false ? t('offline') : '',
      icon: peerIconInfo(peer),
      offline: peer.available === false,
      active: Boolean(peer.id && controlling.has(peer.id)),
      selected: peer === selected,
      paths: mapPaths(peer),
    })),
    mapLinks()
  );
}

/** The switch that leaves the choice of the path to TailRemote. */
function buildAutoRow(peer, on) {
  const row = document.createElement('div');
  row.className = 'row';
  const icon = document.createElement('div');
  icon.className = 'row-icon';
  icon.append(createIcon('sparkle'));
  const text = document.createElement('div');
  text.className = 'row-text';
  const title = document.createElement('div');
  title.className = 'row-title';
  title.textContent = t('pathAuto');
  const sub = document.createElement('div');
  sub.className = 'row-sub is-wrapped';
  sub.textContent = t('pathAutoSub');
  text.append(title, sub);
  const toggle = document.createElement('button');
  toggle.type = 'button';
  toggle.className = 'switch';
  toggle.setAttribute('role', 'switch');
  toggle.setAttribute('aria-checked', String(on));
  toggle.setAttribute('aria-label', t('pathAuto'));
  toggle.append(Object.assign(document.createElement('span'), { className: 'switch-knob' }));
  // Turned off, the path in use stays.
  toggle.addEventListener('click', () => preferPath(peer, on ? pathOf(peer) : 'auto'));
  row.append(icon, text, toggle);
  return row;
}

/** The ways to reach a device, the preferred one first. Dragging the other one to the top prefers it. */
function buildPathRows(peer) {
  const key = peerKey(peer);
  const measured = state.peerPaths.get(key);
  const auto = state.preferredPaths.get(key) === 'auto';
  const preferred = auto ? pathOf(peer) : state.preferredPaths.get(key) || 'tailscale';
  const lanSub = lanDetail(peer, measured);
  const paths = [
    { id: 'lan', icon: 'lan', title: 'LAN', sub: measured?.lan ? `${lanSub} · ${t('pathLanNote')}` : lanSub },
    { id: 'tailscale', icon: 'shield', title: 'Tailscale', sub: tailscaleDetail(measured) },
  ].sort((a, b) => Number(b.id === preferred) - Number(a.id === preferred));
  const rows = paths.map((path) => {
    const row = document.createElement('div');
    row.className = 'row';
    const icon = document.createElement('div');
    icon.className = 'row-icon';
    icon.append(createIcon(path.icon));
    const text = document.createElement('div');
    text.className = 'row-text';
    const title = document.createElement('div');
    title.className = 'row-title';
    title.textContent = path.title;
    const sub = document.createElement('div');
    sub.className = 'row-sub is-wrapped';
    sub.textContent = path.sub;
    if (path.id === 'lan' && measured?.lan) sub.append(' · ', secretText(measured.lan.ip));
    text.append(title, sub);
    row.append(icon, text);
    if (preferred === path.id) {
      const value = document.createElement('span');
      value.className = 'row-value';
      value.textContent = t(auto ? 'pathInUse' : 'pathPreferred');
      row.append(value);
    } else {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'btn btn-neutral';
      btn.textContent = t('pathPrefer');
      btn.addEventListener('click', () => preferPath(peer, path.id));
      row.append(btn);
    }
    const grip = document.createElement('span');
    grip.className = 'icon-slot row-grip';
    grip.title = t('pathDrag');
    grip.append(createIcon('grip'));
    row.append(grip);
    return row;
  });
  makeSwappable(rows, () => preferPath(peer, paths[1].id));
  return [buildAutoRow(peer, auto), ...rows];
}

function preferPath(peer, path) {
  if (!peer || peer.nearby) return;
  if (path === 'lan' || path === 'auto') state.preferredPaths.set(peerKey(peer), path);
  else state.preferredPaths.delete(peerKey(peer));
  savePreferred(state.preferredPaths);
  tellPreferred();
  // While LAN does not answer, its row says why instead of what to know about it.
  if (path === 'lan' && !state.peerPaths.get(peerKey(peer))?.lan) showToast(t('pathLanNote'), 5000);
  renderDevices();
}

/** Measures how long each device takes to answer, through Tailscale and in the local network. */
async function measurePaths(peers = state.peers) {
  const online = peers.filter((peer) => peer.available !== false && peer.dns);
  if (!invoke || !online.length) return;
  const cards = state.reachable ? state.status?.lan : [];
  const targets = online.map((peer) => {
    const network = state.peerInfo.get(peerKey(peer))?.network;
    return { key: peerKey(peer), dns: peer.dns, lan: lanAddresses(network, cards), port: network?.port || 0 };
  });
  try {
    for (const { key, tailscale, lan } of await invoke('measure_paths', { targets })) {
      state.peerPaths.set(key, { tailscale, lan });
      state.peerSites.set(key, rememberSites(state.peerSites.get(key), tailscale));
      state.pathSamples.set(key, addSample(state.pathSamples.get(key), { tailscale, lan }));
      state.autoPaths.set(key, autoPath(state.pathSamples.get(key), state.autoPaths.get(key)));
    }
  } catch {
    // An old time must not send a connection to a path nobody checked.
    for (const { key } of targets) state.peerPaths.delete(key);
  }
  tellPreferred();
  renderDevices();
}

/** This computer cannot measure between two others, nor see into their local networks, so they tell it. */
async function askForPaths() {
  if (!invoke) return;
  const read = (res) => {
    try {
      const json = res?.ok ? JSON.parse(res.body) : null;
      return json && { paths: readPeerPaths(json), nearby: readNearby(json) };
    } catch {
      return null;
    }
  };
  const ask = async (key, request) => {
    const known = state.peerReports.get(key);
    if (known && !known.paths && Date.now() - known.at < PATHS_ASK_AGAIN_MS) return;
    const res = await request().catch(() => null);
    // Silence can be over the next time. A refusal means that its version does not know the question.
    state.peerReports.set(key, { paths: null, nearby: [], ...read(res), at: res?.status ? Date.now() : 0 });
  };
  await Promise.all([
    state.reachable && ask('', () => invoke('host_request', { method: 'GET', path: '/api/paths', body: null, timeoutMs: 12000 })),
    ...state.peers.filter((peer) => peer.available !== false && peerUrl(peer))
      .map((peer) => ask(peerKey(peer), () => invoke('peer_request', { url: peerUrl(peer), action: 'paths', viewerKey: null }))),
  ]);
  renderDevices();
}

/** The host tells others which path this computer prefers, for their maps. */
async function tellPreferred() {
  if (!state.reachable || !Array.isArray(state.status?.lanPeers)) return;
  const wanted = [...state.preferredPaths]
    .filter(([key, path]) => (path === 'auto' ? state.autoPaths.get(key) : path) === 'lan')
    .map(([key]) => key)
    .sort();
  const text = JSON.stringify(wanted);
  if (text === JSON.stringify([...state.status.lanPeers].sort()) || text === toldPreferred) return;
  toldPreferred = text;
  await hostApi('POST', '/api/settings', { lanPeers: wanted }, 5000);
}

/** Keeps the times on the map fresh for as long as it is open. */
async function followPaths() {
  clearTimeout(pathsTimer);
  if (state.page !== 'devices') return;
  const next = () => {
    clearTimeout(pathsTimer);
    pathsTimer = setTimeout(followPaths, state.mapOpen ? PATHS_MAP_MS : PATHS_LIST_MS);
  };
  if (document.hidden) return next();
  // The list has no times that need to be fresh.
  if (isMapVisible()) await measurePaths();
  await askForPaths();
  next();
}

function canonicalSubnet(value) {
  const [ip, bitsText] = String(value || '').split('/');
  const bits = Number(bitsText);
  const parts = ip?.split('.').map(Number);
  if (!parts || parts.length !== 4 || !parts.every((part) => Number.isInteger(part) && part >= 0 && part <= 255)
    || !Number.isInteger(bits) || bits < 1 || bits > 30) return '';
  const address = parts.reduce((out, part) => (out * 256) + part, 0) >>> 0;
  const mask = (0xffffffff << (32 - bits)) >>> 0;
  return `${(address & mask) >>> 0}/${bits}`;
}

function peerOnLocalNetwork(peer) {
  if (peer?.phone && peer?.lan) return true;
  const wanted = canonicalSubnet(peer?.subnet);
  if (!wanted) return false;
  return (state.status?.lan || []).some((card) => canonicalSubnet(card?.subnet) === wanted);
}

/** Narrow windows have no room for the labels. The same width is in style.css. */
const narrowWindow = matchMedia('(max-width: 619px)');
let sidebarCollapsed = false;
try {
  sidebarCollapsed = localStorage.getItem(STORAGE_SIDEBAR_COLLAPSED) === '1';
} catch {}

function renderSidebarWidth() {
  document.querySelector('.shell').classList.toggle('is-rail', sidebarCollapsed || narrowWindow.matches);
  const btn = $('sidebarToggle');
  btn.title = t(sidebarCollapsed ? 'sidebarExpand' : 'sidebarCollapse');
  btn.setAttribute('aria-label', btn.title);
  btn.setAttribute('aria-expanded', String(!sidebarCollapsed));
}

function toggleSidebar() {
  if (narrowWindow.matches) return;
  sidebarCollapsed = !sidebarCollapsed;
  try {
    localStorage.setItem(STORAGE_SIDEBAR_COLLAPSED, sidebarCollapsed ? '1' : '0');
  } catch {}
  renderSidebarWidth();
}

/** The flag of a language, or a screen for "same as the system". */
function languageMark(code) {
  const mark = document.createElement('span');
  mark.className = 'lang-mark';
  mark.appendChild(code === 'system' ? createIcon('desktop') : createFlag(code));
  return mark;
}

function languageLabel(code) {
  return LANGUAGES.find(([lang]) => lang === code)?.[1] || t('settingsLanguageSystem');
}

// On macOS only the running host can read and change its login item.
function canToggleLaunchAtLogin() {
  return !state.settingsBusy && (state.env.platform !== 'macos' || state.reachable);
}

// Permissions the macOS host still needs or already has. Empty on other systems.
function macPermissions() {
  if (state.env.platform !== 'macos' || !state.reachable) return [];
  return [
    { kind: 'screen', icon: 'desktop', title: t('permScreen'), sub: t('permScreenSub'), granted: Boolean(state.status?.screenRecording) },
    { kind: 'control', icon: 'shield', title: t('permControl'), sub: t('permControlSub'), granted: Boolean(state.status?.accessibility) },
  ];
}

async function requestPermission(kind) {
  const res = await hostApi('POST', '/api/permissions', { request: kind }, 5000);
  if (!res.ok) showToast(res.error || t('onboardPermMissing'));
  await fetchStatus();
}

function buildCheckRow(r) {
  const row = document.createElement('div');
  row.className = 'row';

  const tile = document.createElement('div');
  tile.className = 'row-icon';
  if (r.badgeClass === 'ok') tile.classList.add('is-active');
  tile.appendChild(createIcon(r.icon));
  row.appendChild(tile);

  const info = document.createElement('div');
  info.className = 'row-text';
  const titleEl = document.createElement('div');
  titleEl.className = 'row-title';
  titleEl.textContent = r.title;
  const subEl = document.createElement('div');
  subEl.className = 'row-sub';
  subEl.textContent = r.sub;
  info.append(titleEl, subEl);
  row.appendChild(info);

  if (r.onAction) {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'btn btn-accent';
    setButtonContent(btn, 'check', r.badge);
    btn.disabled = Boolean(r.disabled);
    btn.addEventListener('click', r.onAction);
    row.appendChild(btn);
  } else {
    const badge = document.createElement('span');
    badge.className = 'onboard-badge' + (r.badgeClass ? ` ${r.badgeClass}` : '');
    badge.textContent = r.badge;
    row.appendChild(badge);
  }
  return row;
}

function permissionRow(perm) {
  return {
    icon: perm.icon,
    title: perm.title,
    sub: perm.sub,
    badge: perm.granted ? t('permGranted') : t('permGrant'),
    badgeClass: perm.granted ? 'ok' : '',
    onAction: perm.granted ? null : () => requestPermission(perm.kind),
  };
}

function renderPermissions() {
  const perms = macPermissions();
  $('permSection').hidden = perms.every((p) => p.granted);
  $('permList').replaceChildren(...perms.map((p) => buildCheckRow(permissionRow(p))));
}

// Linux desktops running Omarchy report their theme colours. Everything else uses style.css.
function applyHostTheme() {
  const root = document.documentElement.style;
  for (const [name, value] of Object.entries(hostTheme(state.status?.omarchy))) {
    if (value) root.setProperty(name, value);
    else root.removeProperty(name);
  }
}

function effectiveLaunchAtLogin() {
  // On Linux the Hub reads the systemd unit itself, so it is right even without the host.
  if (state.env.platform !== 'linux' && state.reachable && typeof state.status?.launchAtLogin === 'boolean') {
    return state.status.launchAtLogin;
  }
  return Boolean(state.localSys.launchAtLogin);
}

function effectiveRemoteUnlock() {
  if (state.reachable && typeof state.status?.remoteUnlock === 'boolean') {
    return state.status.remoteUnlock;
  }
  return Boolean(state.localSys.remoteUnlock);
}

function renderSettingsPage() {
  $('setLangMark').replaceChildren(languageMark(getLangChoice()));
  $('setLangValue').textContent = languageLabel(getLangChoice());

  const loginBtn = $('setLoginToggle');
  loginBtn.setAttribute('aria-checked', String(effectiveLaunchAtLogin()));
  loginBtn.disabled = !canToggleLaunchAtLogin();

  // Linux hosts have no lock screen service.
  $('setUnlockRow').hidden = state.env.platform === 'linux';
  const unlockOn = effectiveRemoteUnlock();
  $('setUnlockIcon').classList.toggle('is-active', unlockOn);
  $('setUnlockSub').textContent = unlockOn ? t('onboardUnlockOn') : t('onboardUnlockOff');
  const unlockBtn = $('setUnlockToggle');
  unlockBtn.setAttribute('aria-checked', String(unlockOn));
  const canToggleUnlock =
    state.env.platform === 'macos'
      ? state.reachable && typeof state.status?.remoteUnlock === 'boolean'
      : state.localSys.hostInstalled;
  unlockBtn.disabled = state.unlockBusy || !canToggleUnlock;
}

function renderPage() {
  if (waitsForButton(renderPage)) return;
  $('onboardingPage').hidden = !state.onboardingOpen;
  for (const [page, , label] of PAGES) {
    const open = !state.onboardingOpen && state.page === page;
    document.getElementById(`${page}Page`).hidden = !open;
    if (open) $('pageTitle').textContent = page === 'share' ? t('shareTitle') : t(label);
  }
  $('refreshPeersBtn').hidden = state.onboardingOpen || state.page !== 'devices';
  $('devicesViewBtn').hidden = state.onboardingOpen || state.page !== 'devices';
  renderDeviceViewButton();
  deviceMap?.show(isMapVisible());
  if (state.onboardingOpen) {
    $('pageTitle').textContent = t('settingsOnboarding');
    renderOnboarding();
  } else if (state.page === 'access') {
    renderAccessPage();
  } else if (state.page === 'alerts') {
    renderAlertsPage();
  } else if (state.page === 'settings') {
    renderSettingsPage();
    renderAbout();
  }
}

function openPage(page) {
  if (state.onboardingOpen) {
    state.onboardingOpen = false;
    saveOnboarded(true);
  }
  if (state.page !== page) hideSecrets();
  state.page = page;
  savePage(page);
  state.removingViewerId = 0;
  $('contentScroll').scrollTop = 0;
  renderSidebar();
  renderPage();
  renderDevices();
  followPaths();
  fetchStatus();
}

function renderAccessPage() {
  const supported = hasViewerAccessApi();
  const ver = hostVersion();
  const notice = $('accessUnsupportedBanner');
  notice.hidden = !state.reachable || supported;
  if (!notice.hidden) {
    $('accessUnsupportedTitle').textContent = t('accessUnsupportedTitle');
    $('accessUnsupportedText').textContent = t('accessUnsupportedText', { ver: `v${ver}` });
  }

  const mode = state.status?.accessMode || 'control';
  const modeIdx = Math.max(0, ACCESS_MODES.indexOf(mode));
  const seg = $('accessModeSeg');
  positionThumb(seg, $('accessModeThumb'), modeIdx, 3);
  for (const btn of seg.querySelectorAll('.seg-btn')) {
    const active = btn.dataset.mode === mode;
    btn.setAttribute('aria-checked', String(active));
    btn.disabled = !state.reachable || !supported;
  }

  // Viewers list
  const viewers = activeViewers();
  const vList = $('viewersList');
  const vEmpty = $('viewersEmpty');
  vEmpty.textContent = t('accessEmpty');
  vEmpty.hidden = viewers.length > 0;

  if (!viewers.length) {
    vList.textContent = '';
  } else {
    const frag = document.createDocumentFragment();
    for (const v of viewers) {
      const isWaiting = v.role === 'ask';
      const isRemoving = state.removingViewerId === v.id;
      const row = document.createElement('div');
      row.className = 'row can-wrap';

      const tile = document.createElement('div');
      tile.className = 'row-icon';
      if (v.role === 'control') tile.classList.add('is-active');
      tile.appendChild(createIcon('laptop'));
      row.appendChild(tile);

      const info = document.createElement('div');
      info.className = 'row-text';

      const addr = document.createElement('div');
      addr.className = 'row-title';
      addr.textContent = v.address || `#${v.id}`;
      // Whoever waits for an answer has to be readable at once.
      if (v.address && !isWaiting) addr.replaceChildren(secretText(v.address));
      info.appendChild(addr);

      const sub = document.createElement('div');
      sub.className = 'row-sub';
      if (isWaiting) {
        sub.classList.add('is-pending');
        const dot = document.createElement('span');
        dot.className = 'sub-dot';
        sub.appendChild(dot);
      }
      const numLabel = v.legacy
        ? t('accessLegacySession')
        : `#${Number(v.id) % 10000} · ${isWaiting ? t('accessPending') : v.direct ? 'LAN / VPN' : 'Tailscale'}`;
      sub.appendChild(document.createTextNode(numLabel));
      info.appendChild(sub);
      row.appendChild(info);

      if (!v.legacy && supported) {
        const actions = document.createElement('div');
        actions.className = 'row-actions';

        if (isRemoving) {
          const kickBtn = document.createElement('button');
          kickBtn.type = 'button';
          kickBtn.className = 'btn btn-danger';
          setButtonContent(kickBtn, 'close', isWaiting ? t('accessDeny') : t('accessKick'));
          kickBtn.addEventListener('click', () => sendAccessChange({ id: v.id, role: 'denied' }));
          actions.appendChild(kickBtn);

          const blockBtn = document.createElement('button');
          blockBtn.type = 'button';
          blockBtn.className = 'btn btn-danger';
          setButtonContent(blockBtn, 'block', t('accessBlock'));
          blockBtn.addEventListener('click', () => sendAccessChange({ id: v.id, role: 'blocked' }));
          actions.appendChild(blockBtn);

          const backBtn = document.createElement('button');
          backBtn.type = 'button';
          backBtn.className = 'btn btn-icon';
          backBtn.title = t('accessBack');
          backBtn.appendChild(createIcon('back'));
          backBtn.addEventListener('click', () => {
            state.removingViewerId = 0;
            renderAccessPage();
          });
          actions.appendChild(backBtn);
        } else {
          // A waiting device has no role yet, so nothing is selected and either choice lets it in.
          const roleSwitch = document.createElement('div');
          roleSwitch.className = 'role-switch' + (isWaiting ? ' is-open' : '');
          roleSwitch.setAttribute('role', 'group');
          roleSwitch.setAttribute('aria-label', v.address || `#${v.id}`);

          for (const role of ['control', 'view']) {
            const [icon, label] = MODE_CHOICES[role];
            const opt = document.createElement('button');
            opt.type = 'button';
            opt.className = 'role-opt' + (v.role === role ? ' selected' : '');
            opt.setAttribute('aria-pressed', String(v.role === role));
            opt.append(createIcon(icon), t(label));
            opt.addEventListener('click', () => {
              if (v.role !== role) sendAccessChange({ id: v.id, role });
            });
            roleSwitch.appendChild(opt);
          }
          actions.appendChild(roleSwitch);

          const rmBtn = document.createElement('button');
          rmBtn.type = 'button';
          rmBtn.className = 'btn btn-icon btn-icon-danger';
          rmBtn.title = isWaiting ? t('accessDeny') : t('accessKick');
          rmBtn.appendChild(createIcon('close'));
          rmBtn.addEventListener('click', () => {
            state.removingViewerId = v.id;
            renderAccessPage();
          });
          actions.appendChild(rmBtn);
        }

        row.appendChild(actions);
      }

      frag.appendChild(row);
    }
    vList.replaceChildren(frag);
  }

  // Blocked devices list
  const blocked = blockedDevices();
  $('blockedSection').hidden = blocked.length === 0;
  const bList = $('blockedList');
  if (!blocked.length) {
    bList.textContent = '';
  } else {
    const frag = document.createDocumentFragment();
    for (const addr of blocked) {
      const row = document.createElement('div');
      row.className = 'row';

      const tile = document.createElement('div');
      tile.className = 'row-icon';
      tile.appendChild(createIcon('block'));
      row.appendChild(tile);

      const info = document.createElement('div');
      info.className = 'row-text';
      const name = document.createElement('div');
      name.className = 'row-title';
      name.append(secretText(addr));
      info.appendChild(name);
      row.appendChild(info);

      const unblockBtn = document.createElement('button');
      unblockBtn.type = 'button';
      unblockBtn.className = 'btn btn-neutral';
      setButtonContent(unblockBtn, 'undo', t('accessUnblock'));
      unblockBtn.addEventListener('click', () => sendAccessChange({ unblock: addr }));
      row.appendChild(unblockBtn);

      frag.appendChild(row);
    }
    bList.replaceChildren(frag);
  }
}

function peerSwitchRow(peer, on) {
  const row = document.createElement('div');
  row.className = 'row';
  const icon = document.createElement('div');
  icon.className = 'row-icon';
  icon.appendChild(createIcon(peerIconInfo(peer).icon || 'laptop'));
  const title = document.createElement('div');
  title.className = 'row-text row-title';
  title.textContent = peer.lan ? `${peerDisplayName(peer)} · LAN` : peerDisplayName(peer);
  const toggle = document.createElement('button');
  toggle.type = 'button';
  toggle.className = 'switch';
  toggle.disabled = state.alertsBusy;
  toggle.setAttribute('role', 'switch');
  toggle.setAttribute('aria-checked', String(on));
  toggle.setAttribute('aria-label', peerDisplayName(peer));
  toggle.appendChild(document.createElement('span')).className = 'switch-knob';
  toggle.addEventListener('click', () => allowPeerToAnswer(peer, !on));
  row.append(icon, title, toggle);
  return row;
}

function renderAlertsPage() {
  $('alertsReceiveToggle').setAttribute('aria-checked', String(state.alertsOn));
  $('alertsReceiveToggle').disabled = state.alertsBusy;

  // Only Windows hosts have these prompts and report who may answer them.
  const chosen = state.reachable ? state.status?.uacPeers : null;
  $('alertsSendSection').hidden = !Array.isArray(chosen);
  if (!Array.isArray(chosen)) return;
  // The device list only has computers. The Android app can answer prompts as well.
  const phones = (state.status.uacPhones || []).map((phone) => ({ ...phone, deviceType: 'phone' }));
  const peers = [...state.peers, ...phones].filter((peer) => peer.id);
  $('alertsUnlockRow').hidden = effectiveRemoteUnlock() || !chosen.length;
  $('alertsUnlockBtn').disabled = state.unlockBusy;
  $('alertsPeersEmpty').hidden = peers.length > 0;
  $('alertsPeersEmpty').textContent = state.discovering ? t('devicesLooking') : t('devicesEmpty');
  $('alertsPeers').hidden = !peers.length;
  $('alertsPeers').replaceChildren(...peers.map((peer) => peerSwitchRow(peer, chosen.includes(peer.id))));
}

function renderOnboarding() {
  const step = Math.max(0, Math.min(2, state.onboardingStep));
  state.onboardingStep = step;

  for (const bar of $('onboardSteps').querySelectorAll('.step-bar')) {
    const idx = Number(bar.dataset.step);
    bar.classList.toggle('done', idx < step);
    bar.classList.toggle('active', idx === step);
  }
  for (let i = 0; i < 3; i += 1) {
    $(`onboardStep${i}`).hidden = i !== step;
  }
  $('onboardBackBtn').hidden = step === 0;
  $('onboardNextBtn').textContent = step === 2 ? t('onboardFinish') : t('onboardNext');

  const s = state.status;
  // Step 1: System checks
  if (step === 0) {
    const rows = [];
    rows.push({
      icon: 'desktop',
      title: t('onboardHostRow'),
      sub: state.reachable
        ? t('onboardHostOk', { name: s?.name || t('thisPc') })
        : t('onboardHostWait', { port: state.env.port || 17581 }),
      badge: state.reachable ? t('onboardOk') : t('onboardWait'),
      badgeClass: state.reachable ? 'ok' : 'warn',
    });

    const displays = Array.isArray(s?.displays) ? s.displays.length : 0;
    rows.push({
      icon: 'tv',
      title: t('onboardDisplayRow'),
      sub: displays > 0 ? t('onboardDisplayOk', { n: displays }) : t('onboardDisplayNone'),
      badge: displays > 0 ? t('onboardOk') : t('onboardWait'),
      badgeClass: displays > 0 ? 'ok' : '',
    });

    if (state.env.platform === 'macos') {
      rows.push(...macPermissions().map(permissionRow));
    } else if (state.env.platform === 'windows') {
      const unlockOn = effectiveRemoteUnlock();
      const canEnableUnlock = state.localSys.hostInstalled;
      rows.push({
        icon: 'shield',
        title: t('onboardUnlockRow'),
        sub: unlockOn ? t('onboardUnlockOn') : t('onboardUnlockOff'),
        badge: unlockOn ? t('onboardOk') : canEnableUnlock ? t('turnOn') : t('onboardOptional'),
        badgeClass: unlockOn ? 'ok' : '',
        onAction: !unlockOn && canEnableUnlock
          ? () => toggleRemoteUnlock(true)
          : null,
        disabled: state.unlockBusy,
      });
    }

    $('onboardCheckList').replaceChildren(...rows.map(buildCheckRow));
  }

  // Step 2: Network cards
  if (step === 1) {
    const tsAction = tailscaleNeedsAction();
    const tsOn = !tsAction && Boolean(s?.url);
    const chip = $('obTsChip');
    chip.hidden = false;
    chip.classList.toggle('on', tsOn);
    chip.textContent = state.tsTurningOn
      ? t('tsStateStarting')
      : tsOn
        ? t('tsStateOn')
        : state.tailscale.state === 'missing'
          ? t('tsStateMissing')
          : state.tailscale.state === 'signin'
            ? t('tsStateSignIn')
            : t('tsStateOff');

    $('obTsSub').textContent = tsOn
      ? s.url
      : state.tsTurnOnFailed
        ? t('tsTurnOnFailed')
        : isTailscaleHttpsRequired()
          ? t('tsHttpsRequired')
          : t('tsOffHint');
    markSecret($('obTsSub'), tsOn ? s.url : '');

    const btn = $('obTsActionBtn');
    btn.hidden = tsOn && !isTailscaleHttpsRequired();
    btn.disabled = state.tsTurningOn;
    if (isTailscaleHttpsRequired() && !tsAction) {
      btn.className = 'btn btn-accent';
      setButtonContent(btn, 'connect', t('tsOpenConsole'));
    } else {
      btn.className = state.tsTurningOn ? 'btn btn-neutral' : 'btn btn-accent';
      const label = state.tsTurningOn
        ? t('tsTurningOn')
        : state.tailscale.state === 'missing'
          ? t('tsInstall')
          : state.tailscale.state === 'signin'
            ? t('tsSignIn')
            : t('tsTurnOn');
      setButtonContent(btn, 'power', label);
    }

    const dirEnabled = Boolean(s?.direct?.enabled);
    $('obDirPortChip').textContent = `:${s?.direct?.port || 7444}`;
    $('obDirToggle').setAttribute('aria-checked', String(dirEnabled));
    $('obDirToggle').disabled = !state.reachable || state.directBusy;
    const firstAddr = directAddresses()[0];
    $('obDirSub').textContent = dirEnabled && firstAddr
      ? firstAddr.label || firstAddr.url || firstAddr.address
      : t('directSubInactive');
    markSecret($('obDirSub'), dirEnabled && firstAddr ? $('obDirSub').textContent : '');
  }

  // Step 3: Access & startup
  if (step === 2) {
    const supported = hasViewerAccessApi();
    const ver = hostVersion();
    const notice = $('obAccessUnsupported');
    notice.hidden = !state.reachable || supported;
    if (!notice.hidden) {
      $('obAccessUnsupportedTitle').textContent = t('accessUnsupportedTitle');
      $('obAccessUnsupportedText').textContent = t('accessUnsupportedText', { ver: `v${ver}` });
    }

    const mode = s?.accessMode || 'control';
    const modeIdx = Math.max(0, ACCESS_MODES.indexOf(mode));
    const seg = $('obAccessSeg');
    positionThumb(seg, $('obAccessThumb'), modeIdx, 3);
    for (const btn of seg.querySelectorAll('.seg-btn')) {
      btn.setAttribute('aria-checked', String(btn.dataset.mode === mode));
      btn.disabled = !state.reachable || !supported;
    }
    $('obModeDesc').textContent =
      mode === 'view'
        ? t('onboardModeViewDesc')
        : mode === 'ask'
          ? t('onboardModeAskDesc')
          : t('onboardModeControlDesc');

    $('obLoginCheck').checked = effectiveLaunchAtLogin();
    $('obLoginCheck').disabled = !canToggleLaunchAtLogin();
    $('obLoginWrap').classList.toggle('is-disabled', !canToggleLaunchAtLogin());
  }
}

function finishOnboarding() {
  state.onboardingOpen = false;
  saveOnboarded(true);
  $('contentScroll').scrollTop = 0;
  renderAll();
}

/** What is known about updates for this computer, from the host or from GitHub while it is not running. */
function localUpdate() {
  const host = state.reachable ? state.status?.update : null;
  const offline = state.offlineUpdate;
  const phase = host?.state && host.state !== 'idle'
    ? host.state
    : offline?.updateAvailable
      ? 'available'
      : 'idle';
  return {
    phase,
    available: host?.available || offline?.available || '',
    notes: host?.notes || (offline?.updateAvailable && offline.notes) || '',
    progress: Math.max(0, Math.min(1, Number(host?.progress) || 0)),
    error: host?.error || '',
  };
}

function updatePhaseText(phase, progress) {
  if (phase === 'downloading') return t('updateDownloadingPct', { pct: Math.round(progress * 100) });
  if (phase === 'verifying') return t('updateVerifying');
  return t('updateInstalling');
}

function renderUpdateSection() {
  const upd = localUpdate();
  const running = isUpdateRunning(upd.phase);
  const error = running || state.updateChecking ? '' : upd.phase === 'error' ? upd.error || t('updateFailed') : state.updateCheckError;

  let headline = t('updateUpToDateShort');
  if (state.updateChecking) headline = t('updateChecking');
  else if (running) headline = updatePhaseText(upd.phase, upd.progress);
  else if (upd.available) headline = t('updateAvailable', { ver: upd.available });
  else if (error) headline = t('updateErrorShort');
  $('updateHeadline').textContent = headline;
  $('updateIcon').classList.toggle('is-active', upd.phase !== 'idle' && !error);

  const sub = $('updateSub');
  sub.textContent = error;
  sub.hidden = !error;
  sub.classList.toggle('is-error', Boolean(error));
  sub.classList.toggle('is-wrapped', Boolean(error));

  $('updateProgressTrack').hidden = upd.phase !== 'downloading';
  $('updateProgressBar').style.width = `${Math.round(upd.progress * 100)}%`;

  const notes = $('updateNotes');
  notes.hidden = !upd.available || !upd.notes;
  if (notes.textContent !== upd.notes) notes.textContent = upd.notes;

  const checkBtn = $('updateCheckBtn');
  checkBtn.disabled = state.updateChecking || running;
  setButtonContent(checkBtn, 'refresh', t('updateCheckBtn'));
  const installBtn = $('updateInstallBtn');
  installBtn.hidden = !upd.available || running;
  installBtn.disabled = state.updateChecking;
  setButtonContent(installBtn, 'download', state.reachable ? t('updateNow') : t('updateDownloadBtn'));

  // Only hosts that can install updates on their own report this setting.
  const canAuto = state.reachable && typeof state.status?.autoUpdate === 'boolean';
  $('autoUpdateRow').hidden = !canAuto;
  if (canAuto) {
    const on = state.status.autoUpdate;
    const blocked = on && state.status.autoUpdateSilent === false;
    $('autoUpdateToggle').setAttribute('aria-checked', String(on));
    $('autoUpdateToggle').disabled = state.autoUpdateBusy;
    $('autoUpdateSub').textContent = blocked ? t('autoUpdateNeedsUnlock') : t('autoUpdateSub');
    $('autoUpdateSub').classList.toggle('is-wrapped', blocked);
  }
}

function buildVersionRow({ icon, title, sub, isError, version, action }) {
  const row = document.createElement('div');
  row.className = 'row';
  const iconEl = document.createElement('div');
  iconEl.className = 'row-icon';
  iconEl.appendChild(createIcon(icon));
  const text = document.createElement('div');
  text.className = 'row-text';
  const titleEl = document.createElement('div');
  titleEl.className = 'row-title';
  titleEl.textContent = title;
  text.appendChild(titleEl);
  if (sub) {
    const subEl = document.createElement('div');
    subEl.className = 'row-sub';
    subEl.classList.toggle('is-error', Boolean(isError));
    subEl.classList.toggle('is-wrapped', Boolean(isError));
    subEl.textContent = sub;
    text.appendChild(subEl);
  }
  const value = document.createElement('div');
  value.className = 'row-value';
  value.textContent = version;
  row.append(iconEl, text, value);
  if (action) {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'btn btn-neutral';
    setButtonContent(btn, 'download', action.label);
    btn.disabled = Boolean(action.disabled);
    btn.addEventListener('click', action.onClick);
    row.appendChild(btn);
  }
  return row;
}

function peerUpdateVersion(peer) {
  const host = state.reachable ? state.status?.update : null;
  const newest = localUpdate().available || host?.current || state.localSys.appVersion;
  return peerUpdateTarget(state.peerInfo.get(peerKey(peer)), newest);
}

function renderLocalVersions() {
  const hostVer = state.reachable ? versionLabel(state.status?.update?.current) : '';
  const appVer = versionLabel(state.localSys.appVersion);
  const rows = [
    buildVersionRow({
      icon: 'server',
      title: t('onboardHostRow'),
      sub: hostVer && appVer && hostVer !== appVer ? t('infoVersionMismatch') : '',
      isError: true,
      version: hostVer || t('statusOffline'),
    }),
    buildVersionRow({ icon: 'brand', title: t('infoDesktopApp'), version: appVer }),
  ];
  $('localVersions').replaceChildren(...rows);
}

function displayFact(d) {
  const size = `${d.pixelWidth || d.width} × ${d.pixelHeight || d.height}`;
  return [d.name, size, d.refreshRate ? `${Math.round(d.refreshRate)} Hz` : '', d.hdr ? 'HDR' : ''].filter(Boolean).join(' · ');
}

/** Everything known about TailRemote on this computer: label, value, and whether it is an address. */
function localFacts() {
  const s = state.reachable ? state.status : null;
  const onOff = (on) => (on ? t('on') : t('off'));
  const sessions = Array.isArray(s?.sessions) ? s.sessions : [];
  const direct = s?.direct?.enabled ? directAddresses().map((a) => a.url || a.address) : [];
  return [
    [t('infoName'), s?.name],
    [t('infoSystem'), platformName()],
    ['Tailscale', s?.url, true],
    [t('directTitle'), s && (direct.join('\n') || onOff(s.direct?.enabled)), direct.length > 0],
    [t('infoLocalAddress'), `127.0.0.1:${state.env.port}`],
    [t('onboardDisplayRow'), s?.displays?.map(displayFact).join('\n')],
    [t('infoCodecs'), s?.codecs?.join(', ')],
    [t('infoEncoder'), [...new Set(sessions.map((x) => x.encoder).filter(Boolean))].join(', ')],
    [t('infoConnections'), s && String(s.connections || 0)],
    [t('launchAtLogin'), onOff(effectiveLaunchAtLogin())],
    [t('remoteUnlock'), state.env.platform === 'linux' ? '' : onOff(effectiveRemoteUnlock())],
    [t('infoLastError'), s?.lastSessionError || s?.networkError],
    [t('infoPath'), state.localSys.hostPath],
    [t('infoLicense'), 'AGPL-3.0'],
  ].filter(([, value]) => value);
}

function renderAbout() {
  renderUpdateSection();
  renderLocalVersions();
  // Rebuilding the list would drop a text selection, so only do it for new values.
  const list = $('infoFacts');
  const facts = localFacts();
  const signature = JSON.stringify(facts);
  if (list.dataset.signature !== signature) {
    list.dataset.signature = signature;
    list.replaceChildren(...facts.flatMap(([label, value, secret]) => {
      const dt = document.createElement('dt');
      dt.textContent = label;
      const dd = document.createElement('dd');
      if (secret) dd.append(...value.split('\n').map((line) => secretText(line)));
      else dd.textContent = value;
      return [dt, dd];
    }));
  }
  setButtonContent($('infoCopyBtn'), state.detailsCopied ? 'check' : 'copy', state.detailsCopied ? t('copied') : t('infoCopy'));
}

async function runUpdateCheck() {
  if (state.updateChecking) return;
  state.updateChecking = true;
  state.updateCheckError = '';
  renderAbout();

  if (state.reachable) {
    const res = await hostApi('POST', '/api/update/check', { manual: true }, 18000);
    if (res.ok && res.json) {
      state.updateChecking = false;
      state.offlineUpdate = null;
      if (res.json.ok === false) state.updateCheckError = res.json.error || t('updateCheckFailed');
      await fetchStatus();
      refreshPeerVersions(true);
      return;
    }
  }

  // Without a running host, ask GitHub directly.
  try {
    const gh = await invoke?.('check_github_update', { currentVersion: hostVersion() });
    if (gh?.ok) state.offlineUpdate = gh;
    else state.updateCheckError = gh?.error || t('updateCheckFailed');
  } catch (err) {
    state.updateCheckError = String(err || t('updateCheckFailed'));
  }
  state.updateChecking = false;
  renderSidebar();
  renderPage();
}

async function runUpdateInstall() {
  if (state.reachable) {
    const res = await hostApi('POST', '/api/update/install', { manual: true, relaunchPanel: true }, 20000);
    if (!res.ok) showToast(res.error || t('updateFailed'));
    await fetchStatus();
    return;
  }
  const url = state.offlineUpdate?.releaseUrl || `${REPO_URL}/releases/latest`;
  await invoke?.('open_url', { url, appMode: false });
}

async function toggleAutoUpdate() {
  if (state.autoUpdateBusy) return;
  state.autoUpdateBusy = true;
  renderUpdateSection();
  const res = await hostApi('POST', '/api/settings', { autoUpdate: !state.status?.autoUpdate }, 5000);
  state.autoUpdateBusy = false;
  if (!res.ok) showToast(res.error || t('settingFailed'));
  await fetchStatus();
}

async function toggleAlerts() {
  if (state.alertsBusy || !invoke) return;
  state.alertsBusy = true;
  renderAlertsPage();
  try {
    state.alertsOn = await invoke('alerts_set_enabled', { enabled: !state.alertsOn });
  } catch (e) {
    showToast(String(e || t('settingFailed')));
  }
  state.alertsBusy = false;
  renderPage();
}

/** Lets another device answer the approval prompts of this PC, or stops that. */
async function allowPeerToAnswer(peer, allow) {
  if (state.alertsBusy) return;
  state.alertsBusy = true;
  renderAlertsPage();
  const others = (state.status?.uacPeers || []).filter((id) => id !== peer.id);
  const res = await hostApi('POST', '/api/settings', { uacPeers: allow ? [...others, peer.id] : others }, 5000);
  state.alertsBusy = false;
  if (!res.ok) showToast(res.error || t('settingFailed'));
  await fetchStatus();
}

function peerUrl(peer) {
  return peer.url || (peer.dns ? `https://${peer.dns}:7443` : '');
}

function setPeerInfo(peer, patch) {
  const key = peerKey(peer);
  state.peerInfo.set(key, { ...state.peerInfo.get(key), ...patch });
}

async function fetchPeerVersion(peer) {
  try {
    const res = await invoke('peer_request', { url: peerUrl(peer), action: 'status', viewerKey: null });
    if (!res.ok) return false;
    const json = JSON.parse(res.body);
    setPeerInfo(peer, { ...readPeerStatus(json), network: readPeerNetwork(json), checkedAt: Date.now(), message: '' });
    return true;
  } catch {
    return false;
  }
}

/** Reads which version the other devices run. Hosts answer this without viewer access. */
async function refreshPeerVersions(force = false) {
  if (!invoke) return;
  const due = state.peers.filter((peer) => {
    if (peer.available === false || !peerUrl(peer)) return false;
    const checkedAt = state.peerInfo.get(peerKey(peer))?.checkedAt || 0;
    return force || Date.now() - checkedAt > PEER_VERSION_MAX_AGE_MS;
  });
  if (!due.length) return;
  await Promise.all(due.map(fetchPeerVersion));
  renderDevices();
  renderSidebar();
}

/** Follows an update on another device until it runs a new version, fails, or takes too long. */
async function watchPeerUpdate(peer, before, deadline) {
  const answered = await fetchPeerVersion(peer);
  const info = state.peerInfo.get(peerKey(peer));
  if (answered && isNewerVersion(info.version, before)) {
    setPeerInfo(peer, { busy: false, phase: 'idle', message: '' });
  } else if (answered && info.phase === 'error') {
    setPeerInfo(peer, { busy: false, message: info.error || t('updateFailed') });
  } else if (Date.now() > deadline) {
    setPeerInfo(peer, { busy: false, phase: 'idle', message: t('updateFailed') });
  } else {
    // The device does not answer while it replaces its files, so keep showing the install step.
    if (!answered) setPeerInfo(peer, { phase: 'installing' });
    setTimeout(() => watchPeerUpdate(peer, before, deadline), 2000);
  }
  renderSidebar();
  if (state.page === 'devices') renderDevices();
}

/** Sends a request to another device as this Hub, which that device may have to allow first. */
async function askPeer(peer, action) {
  const res = await invoke('peer_request', { url: peerUrl(peer), action, viewerKey: viewerKey() });
  let json = null;
  try {
    json = JSON.parse(res.body);
  } catch {}
  return { ...res, json };
}

async function updatePeer(peer) {
  const key = peerKey(peer);
  const before = state.peerInfo.get(key)?.version;
  if (!invoke || !before || state.peerInfo.get(key).busy) return;
  const fail = (message) => {
    setPeerInfo(peer, { busy: false, message });
    renderDevices();
  };
  setPeerInfo(peer, { busy: true, message: '' });
  renderDevices();
  try {
    const name = peerDisplayName(peer);
    const access = await askPeer(peer, 'access');
    // Hosts from before viewer access answer 404 and let every tailnet device update them.
    if (access.status !== 404) {
      const role = access.json?.role;
      if (role === 'ask') return fail(t('peerUpdateAsk', { name }));
      if (role !== 'control') return fail(access.json?.role ? t('peerUpdateDenied', { name }) : access.json?.error || access.error || t('updateFailed'));
    }
    const check = await askPeer(peer, 'check');
    if (!check.ok || !check.json?.updateAvailable) {
      return fail(check.json?.error || check.error || t('updateNoneForPeer', { name }));
    }
    const install = await askPeer(peer, 'install');
    if (!install.ok) return fail(install.json?.error || install.error || t('updateFailed'));
  } catch (err) {
    return fail(String(err || t('updateFailed')));
  }
  watchPeerUpdate(peer, before, Date.now() + PEER_UPDATE_TIMEOUT_MS);
}

async function refreshLocalSystemState() {
  if (!invoke) return;
  try {
    const sys = await invoke('get_local_system_state');
    if (sys && typeof sys === 'object') {
      state.localSys = sys;
    }
  } catch {}
}

async function toggleLaunchAtLogin(want) {
  if (state.settingsBusy) return;
  state.settingsBusy = true;
  renderAll();
  let ok = false;
  let errMsg = '';
  if (state.reachable) {
    const res = await hostApi('POST', '/api/settings', { launchAtLogin: want }, 5000);
    ok = res.ok;
    errMsg = res.json?.needsApproval ? t('loginItemApproval') : res.error || '';
  }
  if (!ok && invoke && state.env.platform !== 'macos') {
    try {
      const actual = await invoke('set_launch_at_login', { enabled: want });
      state.localSys.launchAtLogin = Boolean(actual);
      ok = true;
    } catch (e) {
      errMsg = String(e || '');
    }
  }
  await refreshLocalSystemState();
  state.settingsBusy = false;
  if (!ok || errMsg) showToast(errMsg || t('settingFailed'), errMsg ? 5000 : undefined);
  await fetchStatus();
}

async function toggleRemoteUnlock(want) {
  if (state.unlockBusy || !invoke) return;
  state.unlockBusy = true;
  renderAll();
  if (state.env.platform === 'macos') {
    const res = await hostApi('POST', '/api/settings', { remoteUnlock: want }, 15000);
    if (res.json?.needsApproval) showToast(t('loginItemApproval'), 5000);
    else if (!res.ok) showToast(res.error || t('settingFailed'));
  } else {
    try {
      const actual = await invoke('set_remote_unlock', { enabled: want });
      state.localSys.remoteUnlock = Boolean(actual);
    } catch (e) {
      showToast(String(e || t('settingFailed')));
    }
  }
  await refreshLocalSystemState();
  state.unlockBusy = false;
  await fetchStatus();
}

async function handleStartHost() {
  if (state.startingHost || !invoke) return;
  if (state.localSys.hostInstalled && !state.localSys.hostWebOk) {
    await invoke('open_url', {
      url: 'https://github.com/Mailo037/tailremote/releases/latest',
      appMode: false,
    });
    return;
  }
  state.startingHost = true;
  renderShareCards();
  try {
    await invoke('start_host_process');
    setTimeout(async () => {
      state.startingHost = false;
      await fetchStatus();
      discoverPeers();
    }, 1800);
  } catch (e) {
    state.startingHost = false;
    showToast(String(e || t('startHostFailed')));
    renderShareCards();
  }
}

async function renderAll() {
  applyHostTheme();
  renderPermissions();
  renderSidebar();
  renderPage();
  renderDevices();
  await renderShareCards();
}

// Actions
async function fetchStatus() {
  const res = await hostApi('GET', '/api/status', null, 4000);
  state.hasFetched = true;
  if (res.ok && res.json) {
    const prevUrl = state.status?.url || '';
    state.reachable = true;
    state.status = res.json;
    tellPreferred();
    if (Boolean(prevUrl) !== Boolean(res.json.url)) {
      discoverPeers();
    }
  } else {
    state.reachable = false;
  }
  await renderAll();
  scheduleNextStatusPoll();
}

function scheduleNextStatusPoll() {
  clearTimeout(statusTimer);
  const upd = state.status?.update?.state || 'idle';
  const fast =
    (state.reachable && !state.status?.url && !state.status?.networkError) ||
    upd === 'downloading' ||
    upd === 'verifying' ||
    upd === 'installing' ||
    state.page === 'access';
  statusTimer = setTimeout(fetchStatus, fast ? 1000 : 2200);
}

function hasOfflinePeers() {
  return Boolean(invoke) && !state.reachable && state.env.platform === 'linux';
}

async function discoverPeers() {
  if (state.discovering) return;
  state.discovering = true;
  renderDevices();

  const progressive = state.peers.length === 0;
  let seen = 0;
  let failed = false;

  for (let i = 0; i < 16; i += 1) {
    const path = progressive ? `/api/peers?progressive=1&seen=${seen}` : '/api/peers';
    const res = hasOfflinePeers()
      ? await offlineApi('offline_peers')
      : await hostApi('GET', path, null, 20000);
    if (!res.ok || !Array.isArray(res.json)) {
      failed = true;
      break;
    }
    state.peers = res.json;
    state.peersFailed = false;
    seen = res.json.length;
    renderDevices();
    if (!progressive || res.discoveryComplete) break;
  }

  state.discovering = false;
  if (failed && !state.peers.length) state.peersFailed = true;
  renderDevices();
  if (state.page === 'alerts') renderPage();
  await refreshPeerVersions();
  measurePaths();
}

async function probeTailscale() {
  if (!invoke || state.tsTurningOn) return;
  try {
    const res = await invoke('tailscale_status');
    if (res && res.state && res.state !== 'unknown') {
      state.tailscale = res;
      if (res.state === 'on') state.tsTurnOnFailed = false;
      await renderAll();
    }
  } catch {}
}

async function handleTailscalePower() {
  if (!invoke || state.tsTurningOn) return;
  if (state.tailscale.state === 'missing') {
    const url =
      state.env.platform === 'macos'
        ? 'https://tailscale.com/download/mac'
        : state.env.platform === 'linux'
          ? 'https://tailscale.com/download/linux'
          : 'https://tailscale.com/download/windows';
    await invoke('open_url', { url, appMode: false });
    return;
  }
  state.tsTurningOn = true;
  state.tsTurnOnFailed = false;
  await renderAll();
  try {
    const res = await invoke('tailscale_turn_on');
    state.tsTurningOn = false;
    if (res && res.state) state.tailscale = res;
    state.tsTurnOnFailed = res?.state !== 'on' && !res?.authUrl;
  } catch {
    state.tsTurningOn = false;
    state.tsTurnOnFailed = true;
  }
  await fetchStatus();
  discoverPeers();
}

async function sendAccessChange(payload) {
  state.removingViewerId = 0;
  if (payload.mode && state.status) {
    state.status.accessMode = payload.mode;
    renderAccessPage();
  }
  const res = await hostApi('POST', '/api/access', payload, 5000);
  if (!res.ok) {
    showToast(res.error || t('accessError'));
  }
  await fetchStatus();
}

async function updateDirect(payload, successToast = '') {
  if (state.directBusy) return false;
  state.directBusy = true;
  renderShareCards();
  const res = await hostApi('POST', '/api/direct', payload, 8000);
  state.directBusy = false;
  if (!res.ok) {
    showToast(res.error || 'Request failed');
    await fetchStatus();
    return false;
  }
  if (successToast) showToast(successToast);
  await fetchStatus();
  return true;
}

/** The main action of a device: connect, and wake it before if it is off. */
function openPeer(peer) {
  if (!peer) return;
  if (peer.available !== false) connectPeer(peer);
  else if (!peer.phone && peer.canWake) wakePeer(peer, { connect: true });
}

/** Opens the viewer. The device says so until the new window is in front. */
/** Asks a phone to share its screen, and opens it as soon as the user agreed there. */
async function askPhone(peer) {
  const key = peerKey(peer);
  if (!invoke || state.phoneAsks.has(key)) return;
  const ask = { id: '', text: t('phoneAsking') };
  const isOpen = () => state.phoneAsks.get(key) === ask;
  const end = (text) => {
    state.phoneAsks.delete(key);
    if (text) showPeerFeedback(peer, text, { isError: true, ms: 15000 });
    else renderDevices();
  };
  state.phoneAsks.set(key, ask);
  state.peerFeedback.delete(key);
  renderDevices();
  const res = await hostApi('POST', '/api/phone/ask', { id: peer.id }, 5000).catch(() => null);
  ask.id = res?.json?.ask || '';
  if (!isOpen()) {
    if (ask.id) hostApi('POST', '/api/phone/ask', { cancel: ask.id }, 5000).catch(() => {});
    return;
  }
  if (!ask.id) return end(res?.error || t('phoneAskFailed'));

  const started = Date.now();
  let failures = 0;
  while (isOpen()) {
    const answer = await hostApi('GET', `/api/phone/ask?ask=${ask.id}`, null, 4000).catch(() => null);
    if (!isOpen()) return;
    failures = answer?.ok ? 0 : failures + 1;
    const step = phoneAskStep(answer?.json, Date.now() - started);
    if (step.url) {
      end();
      await openViewer(peer, step.url);
      fetchStatus();
      return;
    }
    if (step.failed || failures >= 5) return end(t(step.failed || 'phoneAskFailed'));
    if (ask.text !== t(step.text)) {
      ask.text = t(step.text);
      renderDevices();
    }
    await new Promise((resolve) => setTimeout(resolve, PHONE_ASK_POLL_MS));
  }
}

function cancelPhoneAsk(peer) {
  const key = peerKey(peer);
  const ask = state.phoneAsks.get(key);
  state.phoneAsks.delete(key);
  renderDevices();
  if (ask?.id) hostApi('POST', '/api/phone/ask', { cancel: ask.id }, 5000).catch(() => {});
}

async function connectPeer(peer) {
  if (peer.phone && !peer.url) return askPhone(peer);
  const key = peerKey(peer);
  if (!invoke || !peerUrl(peer) || state.connectingPeers.has(key)) return;
  state.connectingPeers.add(key);
  renderDevices();
  const inFront = new Promise((resolve) => window.addEventListener('blur', resolve, { once: true }));
  if (await openPeerWindow(peer)) {
    await Promise.race([inFront, new Promise((resolve) => setTimeout(resolve, CONNECT_FEEDBACK_MS))]);
  }
  state.connectingPeers.delete(key);
  renderDevices();
}

async function openPeerWindow(peer) {
  const url = peerUrl(peer);
  if (state.preferredPaths.has(peerKey(peer))) {
    // Measured again, because this computer may be in another network by now.
    await measurePaths([peer]);
    if (pathOf(peer) === 'lan') {
      return openViewer(peer, lanUrl(state.peerPaths.get(peerKey(peer)).lan));
    }
  }
  // The macOS host brings an open viewer window to the front instead of opening a second one.
  if (state.env.platform === 'macos' && state.reachable && peer.id && !peer.nearby) {
    const res = await hostApi('POST', '/api/peers/open', { id: peer.id, name: peer.name }, 8000);
    if (res.ok) return true;
  }
  return openViewer(peer, url);
}

async function openViewer(peer, address) {
  try {
    const url = await viewerWindowUrl(address, peerDisplayName(peer), peerIconInfo(peer));
    await invoke('open_url', { url, appMode: true });
    return true;
  } catch {
    showToast(t('connectFailed'));
    return false;
  }
}

async function wakePeer(peer, { connect = false } = {}) {
  const key = peerKey(peer);
  if (!key || state.wakingPeers.has(key)) return;
  state.wakingPeers.add(key);
  renderDevices();
  const target = peer.id || peer.dns || peer.mac;
  const res = hasOfflinePeers()
    ? await offlineApi('offline_wake', { peer: target })
    : await hostApi('POST', '/api/wake', { peer: target }, 12000);
  state.wakingPeers.delete(key);
  if (res.ok && res.json?.ok) {
    const text = connect ? t('wakeConnecting') : t('wakeSent', { host: res.json.via || 'LAN' });
    showPeerFeedback(peer, text, { ms: WAKE_TIMEOUT_MS + 10000 });
    const awake = await followPower(peer, true, WAKE_TIMEOUT_MS, t('wakeLate', { name: peerDisplayName(peer) }));
    if (awake && connect) connectPeer(peer);
  } else {
    showPeerFeedback(peer, res.error || t('wakeFailed'), { isError: true });
  }
}

function showPeerFeedback(peer, text, { isError = false, ms = 9000 } = {}) {
  state.peerFeedback.set(peerKey(peer), { text, isError, expiresAt: Date.now() + ms });
  renderDevices();
  setTimeout(renderDevices, ms + 100);
}

/** Waits until a device answers again, or no longer does. True once it is so. */
async function followPower(peer, wantOnline, timeoutMs, lateText) {
  const key = peerKey(peer);
  const run = {};
  state.powerRuns.set(key, run);
  const deadline = Date.now() + timeoutMs;
  let missed = 0;
  while (Date.now() < deadline) {
    await new Promise((resolve) => setTimeout(resolve, POWER_POLL_MS));
    const answered = Boolean(invoke) && (await fetchPeerVersion(peer));
    if (state.powerRuns.get(key) !== run) return false;
    missed = answered ? 0 : missed + 1;
    // One lost answer is not enough to call a device off.
    if (wantOnline ? answered : missed >= 2) {
      state.powerRuns.delete(key);
      state.peerFeedback.delete(key);
      const shown = state.peers.find((p) => peerKey(p) === key);
      if (shown) shown.available = wantOnline;
      renderDevices();
      discoverPeers();
      return true;
    }
  }
  state.powerRuns.delete(key);
  showPeerFeedback(peer, lateText, { isError: true, ms: 15000 });
  return false;
}

/** Puts another device to sleep or shuts it down. */
async function turnOffPeer(peer, action) {
  const key = peerKey(peer);
  if (!invoke || state.powerRuns.has(key)) return;
  state.powerRuns.set(key, {});
  const name = peerDisplayName(peer);
  const sleep = action === 'sleep';
  const fail = (message) => {
    state.powerRuns.delete(key);
    showPeerFeedback(peer, message, { isError: true });
  };
  const timeoutMs = sleep ? SLEEP_TIMEOUT_MS : SHUTDOWN_TIMEOUT_MS;
  showPeerFeedback(peer, sleep ? t('sleeping') : t('shuttingDown'), { ms: timeoutMs + 30000 });
  try {
    const access = await askPeer(peer, 'access');
    const role = access.json?.role;
    if (role === 'ask') return fail(t('peerUpdateAsk', { name }));
    if (role !== 'control') return fail(role ? t('powerDenied', { name }) : access.json?.error || access.error || t('powerFailed'));
    const force = !sleep && state.forceShutdown.delete(key);
    const res = await askPeer(peer, force ? 'shutdown-force' : action);
    if (res.json?.code === 'force-needed') {
      state.forceShutdown.add(key);
      return fail(t('shutDownForce', { name }));
    }
    if (!res.ok) return fail(res.json?.error || res.error || t('powerFailed'));
  } catch (err) {
    return fail(String(err || t('powerFailed')));
  }
  followPower(peer, false, timeoutMs, sleep ? t('sleepLate', { name }) : t('shutDownLate', { name }));
}

async function checkWakeRoute(peer, action) {
  const others = state.peers.filter((other) => {
    const key = peerKey(other);
    return key !== peerKey(peer) && !state.powerRuns.has(key) && !state.peerInfo.get(key)?.busy;
  });
  const local = state.reachable ? state.status?.lan : [];
  return hasWakeRoute(peer, action, local, others, async (other) => {
    const reply = await askPeer(other, 'status');
    return reply.ok ? reply.json?.lan : [];
  });
}

function warnBeforePower(peer, action) {
  const name = peerDisplayName(peer);
  $('powerQuestion').textContent = t(action === 'sleep' ? 'sleepQuestion' : 'shutDownQuestion', { name });
  $('powerWarning').textContent = t('wakeWarning', { name });
  $('powerCancelBtn').textContent = t('cancel');
  setButtonContent($('powerConfirmBtn'), action === 'sleep' ? 'sleep' : 'power', t(action === 'sleep' ? 'sleep' : 'shutDown'));
  $('powerConfirmBtn').onclick = () => {
    closeModal();
    turnOffPeer(peer, action);
  };
  openModal('powerModal');
  $('powerCancelBtn').focus();
}

// Custom Popup Menu (zero native dropdowns or context menus)
function closePopupMenu() {
  const menu = $('popupMenu');
  menu.hidden = true;
  menu.textContent = '';
  if (popupCleanup) {
    popupCleanup();
    popupCleanup = null;
  }
}

function openPopupMenu(items, x, y, alignRight = false) {
  closePopupMenu();
  const menu = $('popupMenu');
  for (const item of items) {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'popup-item';
    if (item.selected) btn.classList.add('is-selected');
    if (item.danger) btn.classList.add('is-danger');
    if (item.separated && menu.childElementCount) {
      const divider = document.createElement('div');
      divider.className = 'popup-divider';
      divider.setAttribute('role', 'separator');
      menu.append(divider);
    }
    if (item.mark) btn.appendChild(item.mark);
    else if (item.icon) btn.appendChild(createIcon(item.icon));
    const lbl = document.createElement('span');
    lbl.className = 'popup-item-label';
    lbl.textContent = item.label;
    btn.appendChild(lbl);
    if (item.selected) btn.appendChild(createIcon('check'));
    btn.addEventListener('click', async () => {
      if (item.power && lbl.textContent !== item.confirm) {
        const buttons = menu.querySelectorAll('button');
        buttons.forEach((button) => { button.disabled = true; });
        lbl.textContent = '…';
        const { peer, action } = item.power;
        const ready = await checkWakeRoute(peer, action).catch(() => false);
        if (!menu.contains(btn)) return;
        buttons.forEach((button) => { button.disabled = false; });
        if (!ready) return warnBeforePower(peer, action);
      }
      if (item.confirm && lbl.textContent !== item.confirm) {
        lbl.textContent = item.confirm;
        return;
      }
      closePopupMenu();
      item.onSelect();
    });
    menu.appendChild(btn);
  }
  menu.hidden = false;

  const rect = menu.getBoundingClientRect();
  const left = Math.max(8, Math.min(alignRight ? x - rect.width : x, window.innerWidth - rect.width - 8));
  const top = Math.max(8, Math.min(y, window.innerHeight - rect.height - 8));
  menu.style.left = `${left}px`;
  menu.style.top = `${top}px`;

  const onDown = (ev) => {
    if (!menu.contains(ev.target)) closePopupMenu();
  };
  setTimeout(() => document.addEventListener('pointerdown', onDown), 0);
  popupCleanup = () => document.removeEventListener('pointerdown', onDown);
}

function openPeerContextMenu(peer, x, y, alignRight = false) {
  const isOnline = peer.available !== false;
  const items = [];
  if (isOnline) {
    items.push({
      icon: 'connect',
      label: peer.viewing ? t('show') : t('connect'),
      onSelect: () => connectPeer(peer),
    });
  } else if (peer.canWake) {
    items.push({
      icon: 'power',
      label: t('wake'),
      onSelect: () => wakePeer(peer),
    });
  }
  const url = peerUrl(peer);
  if (url) {
    items.push({
      icon: 'copy',
      label: t('copyLink'),
      onSelect: async () => {
        if (await copyText(url)) showToast(t('copied'));
      },
    });
  }
  if (isOnline && peerUpdateVersion(peer)) {
    items.push({
      icon: 'download',
      label: t('updateNow'),
      onSelect: () => updatePeer(peer),
    });
  }
  items.push({
    icon: 'edit',
    label: t('editDevice'),
    onSelect: () => openEditDeviceModal(peer),
  });
  if (peer.nearby) items.push({ icon: 'eye', label: t('hide'), onSelect: () => setHidden([...state.hiddenDevices, peerKey(peer)]) });
  const power = isOnline ? state.peerInfo.get(peerKey(peer))?.power || [] : [];
  if (power.includes('sleep')) {
    items.push({
      icon: 'sleep', label: t('sleep'), separated: true,
      power: { peer, action: 'sleep' },
      onSelect: () => turnOffPeer(peer, 'sleep'),
    });
  }
  if (power.includes('shutdown')) {
    items.push({
      icon: 'power',
      label: t('shutDown'),
      confirm: t('shutDownConfirm'),
      power: { peer, action: 'shutdown' },
      danger: true,
      separated: !power.includes('sleep'),
      onSelect: () => turnOffPeer(peer, 'shutdown'),
    });
  }
  openPopupMenu(items, x, y, alignRight);
}

// Modals
function closeModal() {
  state.activeModal = null;
  $('modalBackdrop').hidden = true;
  for (const id of ['portModal', 'editDeviceModal', 'qrModal', 'powerModal']) {
    $(id).hidden = true;
  }
}

function openModal(id) {
  closePopupMenu();
  state.activeModal = id;
  $('modalBackdrop').hidden = false;
  for (const mid of ['portModal', 'editDeviceModal', 'qrModal', 'powerModal']) {
    $(mid).hidden = mid !== id;
  }
}

function openPortModal() {
  $('portInput').value = String(state.status?.direct?.port || 7444);
  $('portError').hidden = true;
  openModal('portModal');
  setTimeout(() => {
    $('portInput').focus();
    $('portInput').select();
  }, 20);
}

function renderIconPicker() {
  const wrap = $('iconPicker');
  const frag = document.createDocumentFragment();
  for (const [key, labelKey] of DEVICE_ICON_META) {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'icon-pick-btn' + (!state.editingCustomImage && state.editingIcon === key ? ' selected' : '');
    btn.appendChild(createIcon(key));
    const lbl = document.createElement('span');
    lbl.textContent = t(labelKey);
    btn.appendChild(lbl);
    btn.addEventListener('click', () => {
      state.editingCustomImage = '';
      state.editingIcon = key;
      renderIconPicker();
    });
    frag.appendChild(btn);
  }
  const customBtn = document.createElement('button');
  customBtn.type = 'button';
  customBtn.className = 'icon-pick-btn' + (state.editingCustomImage ? ' selected' : '');
  customBtn.appendChild(createIcon('image'));
  const customLbl = document.createElement('span');
  customLbl.textContent = t('iconCustom');
  customBtn.appendChild(customLbl);
  customBtn.addEventListener('click', () => $('customIconFile').click());
  frag.appendChild(customBtn);

  wrap.replaceChildren(frag);
}

function openEditDeviceModal(peer) {
  const key = peerKey(peer);
  const ov = state.overrides[key] || {};
  state.editingPeerKey = key;
  state.editingIcon = ov.icon || (peer.deviceType === 'desktop' ? 'desktop' : 'laptop');
  state.editingCustomImage = ov.customImage || '';
  $('editDeviceName').value = ov.name || peer.name || peer.dns || '';
  $('editDeviceName').placeholder = peer.name || peer.dns || '';
  renderIconPicker();
  openModal('editDeviceModal');
  setTimeout(() => $('editDeviceName').focus(), 20);
}

async function openQrModal(url) {
  if (!url) return;
  const svg = await getQrSvg(url);
  if (!svg) return;
  $('qrModalSvg').innerHTML = svg;
  $('qrModalUrl').textContent = url;
  $('qrModalCopyBtn').onclick = async () => {
    if (await copyText(url)) showToast(t('copied'));
  };
  openModal('qrModal');
}


function wireEvents() {
  // Window controls
  $('winMinBtn').addEventListener('click', () => invoke?.('window_minimize'));
  $('winCloseBtn').addEventListener('click', () => invoke?.('window_close'));

  for (const [page] of PAGES) {
    document.getElementById(`${page}NavBtn`).addEventListener('click', () => openPage(page));
  }

  $('setLangBtn').addEventListener('click', (ev) => {
    ev.stopPropagation();
    const rect = $('setLangBtn').getBoundingClientRect();
    const choices = [['system', t('settingsLanguageSystem')], ...LANGUAGES];
    openPopupMenu(
      choices.map(([code, label]) => ({
        mark: languageMark(code),
        label,
        selected: code === getLangChoice(),
        onSelect: () => {
          setLang(code);
          applyStaticIconsAndLabels();
          renderAll();
        },
      })),
      rect.right,
      rect.bottom + 6,
      true
    );
  });

  $('setLoginToggle').addEventListener('click', () => {
    toggleLaunchAtLogin(!effectiveLaunchAtLogin());
  });

  $('setUnlockToggle').addEventListener('click', () => {
    toggleRemoteUnlock(!effectiveRemoteUnlock());
  });

  // Onboarding controls
  $('setOnboardBtn').addEventListener('click', () => {
    state.onboardingOpen = true;
    state.onboardingStep = 0;
    $('contentScroll').scrollTop = 0;
    renderAll();
  });
  $('onboardSkipBtn').addEventListener('click', finishOnboarding);
  $('onboardBackBtn').addEventListener('click', () => {
    state.onboardingStep = Math.max(0, state.onboardingStep - 1);
    $('contentScroll').scrollTop = 0;
    renderOnboarding();
  });
  $('onboardNextBtn').addEventListener('click', () => {
    if (state.onboardingStep < 2) {
      state.onboardingStep += 1;
      $('contentScroll').scrollTop = 0;
      renderOnboarding();
    } else {
      finishOnboarding();
    }
  });
  $('obTsActionBtn').addEventListener('click', () => {
    if (isTailscaleHttpsRequired() && !tailscaleNeedsAction()) {
      invoke?.('open_url', { url: 'https://login.tailscale.com/admin/dns', appMode: false });
    } else {
      handleTailscalePower();
    }
  });
  $('obDirToggle').addEventListener('click', () => {
    const next = !state.status?.direct?.enabled;
    updateDirect({ enabled: next });
  });
  for (const btn of $('obAccessSeg').querySelectorAll('.seg-btn')) {
    btn.addEventListener('click', () => {
      const mode = btn.dataset.mode;
      if (mode && mode !== state.status?.accessMode) {
        sendAccessChange({ mode });
      }
    });
  }
  $('obLoginCheck').addEventListener('change', (ev) => {
    toggleLaunchAtLogin(ev.target.checked);
  });

  for (const btn of $('accessModeSeg').querySelectorAll('.seg-btn')) {
    btn.addEventListener('click', () => {
      const mode = btn.dataset.mode;
      if (mode && mode !== state.status?.accessMode) {
        sendAccessChange({ mode });
      }
    });
  }

  // Tailscale actions
  $('tsStartHostBtn').addEventListener('click', handleStartHost);
  $('devicesStartHostBtn').addEventListener('click', handleStartHost);
  $('devicesPowerBtn').addEventListener('click', handleTailscalePower);
  $('tsCopyBtn').addEventListener('click', async () => {
    if (await copyText(state.status?.url)) {
      state.tsCopied = true;
      renderShareCards();
      setTimeout(() => {
        state.tsCopied = false;
        renderShareCards();
      }, 1600);
    }
  });
  $('tsPowerBtn').addEventListener('click', handleTailscalePower);
  $('tsConsoleBtn').addEventListener('click', () => {
    invoke?.('open_url', { url: 'https://login.tailscale.com/admin/dns', appMode: false });
  });
  $('tsAiBtn').addEventListener('click', async () => {
    const prompt = buildAiPrompt('Tailscale host sharing', state.status?.networkError || '', $('statusText').textContent);
    if (await sendPromptToAi(prompt)) {
      state.tsAiCopied = true;
      renderShareCards();
      setTimeout(() => {
        state.tsAiCopied = false;
        renderShareCards();
      }, 2000);
    }
  });
  $('tsZoomBtn').addEventListener('click', () => openQrModal(state.status?.url));

  // Direct Network actions
  $('dirToggle').addEventListener('click', () => {
    const next = !state.status?.direct?.enabled;
    updateDirect({ enabled: next });
  });
  $('dirPortBtn').addEventListener('click', openPortModal);
  $('dirAddrBtn').addEventListener('click', (ev) => {
    ev.stopPropagation();
    const list = directAddresses();
    if (!list.length) return;
    const hide = () => hideSecret('dirAddr');
    if (list.length === 1) return hide();
    const rect = $('dirAddrBtn').getBoundingClientRect();
    openPopupMenu(
      [...list.map((a, idx) => ({
        icon: 'lan',
        label: a.label || a.url || a.address,
        selected: idx === state.directAddrIndex,
        onSelect: () => {
          state.directAddrIndex = idx;
          renderShareCards();
        },
      })), { icon: 'eye', label: t('hide'), onSelect: hide }],
      rect.left,
      rect.bottom + 6
    );
  });
  $('dirCopyBtn').addEventListener('click', async () => {
    const addr = currentDirectAddr();
    const url = addr ? (addr.shareUrl || addr.url || '') : '';
    if (await copyText(url)) {
      state.dirCopied = true;
      renderShareCards();
      setTimeout(() => {
        state.dirCopied = false;
        renderShareCards();
      }, 1600);
    }
  });
  $('dirResetBtn').addEventListener('click', () => {
    updateDirect({ rotateToken: true }, t('directTokenReset'));
  });
  $('dirAiBtn').addEventListener('click', async () => {
    const prompt = buildAiPrompt('Direct Network (LAN / VPN)', state.status?.direct?.error || '', $('statusText').textContent);
    if (await sendPromptToAi(prompt)) {
      state.dirAiCopied = true;
      renderShareCards();
      setTimeout(() => {
        state.dirAiCopied = false;
        renderShareCards();
      }, 2000);
    }
  });
  $('dirZoomBtn').addEventListener('click', () => {
    const addr = currentDirectAddr();
    const url = addr ? (addr.qrUrl || addr.shareUrl || addr.url || '') : '';
    openQrModal(url);
  });

  // Peers refresh
  $('refreshPeersBtn').addEventListener('click', () => {
    discoverPeers();
    refreshPeerVersions(true);
  });

  $('devicesViewBtn').addEventListener('click', () => {
    state.mapOpen = !state.mapOpen;
    saveMapOpen(state.mapOpen);
    $('contentScroll').scrollTop = 0;
    renderPage();
    renderDevices();
    followPaths();
  });
  // On the lists, because their rows are rebuilt all the time, also between two clicks.
  for (const id of ['devicesList', 'mapDetails']) {
    $(id).addEventListener('dblclick', (ev) => {
      if (ev.target.closest('button, [data-secret]')) return;
      const key = ev.target.closest('.row[data-key]')?.dataset.key;
      openPeer(devicePeers().find((peer) => peerKey(peer) === key));
    });
  }
  const mapPeer = (key) => [...state.peers, ...nearbyPeers()].find((peer) => peerKey(peer) === key);
  $('hiddenDevicesBtn').addEventListener('click', () => setHidden([]));
  deviceMap = createDeviceMap($('devicesMapEl'), {
    onSelect(key) {
      state.mapSelected = state.mapSelected === key ? '' : key;
      renderDevices();
    },
    onOpen(key) {
      openPeer(mapPeer(key));
    },
    onMenu(key, x, y) {
      const peer = mapPeer(key);
      if (peer) openPeerContextMenu(peer, x, y);
      else openPopupMenu([{ icon: 'refresh', label: t('mapReset'), onSelect: () => deviceMap.reset() }], x, y);
    },
    onPath(key, path) {
      state.mapSelected = key;
      preferPath(mapPeer(key), path);
    },
  });

  const sheet = $('mapDetails');
  const grip = $('mapDetailsGrip');
  let sheetDrag = null;
  grip.addEventListener('pointerdown', (ev) => {
    if (ev.button !== 0) return;
    ev.preventDefault();
    grip.setPointerCapture(ev.pointerId);
    sheetDrag = { startY: ev.clientY, startHeight: sheet.offsetHeight };
    const move = (next) => {
      if (!sheetDrag) return;
      const page = $('devicesPage');
      const max = Math.max(180, page.clientHeight - 120);
      const height = Math.max(120, Math.min(max, sheetDrag.startHeight + sheetDrag.startY - next.clientY));
      sheet.style.height = `${height}px`;
    };
    const end = () => {
      sheetDrag = null;
      grip.removeEventListener('pointermove', move);
      grip.removeEventListener('pointerup', end);
      grip.removeEventListener('pointercancel', end);
    };
    grip.addEventListener('pointermove', move);
    grip.addEventListener('pointerup', end);
    grip.addEventListener('pointercancel', end);
  });

  // Notifications
  $('alertsReceiveToggle').addEventListener('click', toggleAlerts);
  $('alertsTestBtn').addEventListener('click', () => invoke?.('alerts_test', { name: t('alertsTestName') }));
  $('alertsUnlockBtn').addEventListener('click', () => toggleRemoteUnlock(true));

  // Settings > About
  $('updateCheckBtn').addEventListener('click', runUpdateCheck);
  $('updateInstallBtn').addEventListener('click', runUpdateInstall);
  $('autoUpdateToggle').addEventListener('click', toggleAutoUpdate);
  $('infoReleasesBtn').addEventListener('click', () => {
    invoke?.('open_url', { url: `${REPO_URL}/releases`, appMode: false });
  });
  $('infoSourceBtn').addEventListener('click', () => {
    invoke?.('open_url', { url: REPO_URL, appMode: false });
  });
  $('infoCopyBtn').addEventListener('click', async () => {
    const versions = [`TailRemote Host ${versionLabel(state.status?.update?.current)}`, `Hub ${versionLabel(state.localSys.appVersion)}`];
    const facts = localFacts().map(([label, value]) => `${label}: ${value.replaceAll('\n', ', ')}`);
    if (!(await copyText(redactTokens([...versions, ...facts].join('\n'))))) return;
    state.detailsCopied = true;
    renderPage();
    setTimeout(() => {
      state.detailsCopied = false;
      renderPage();
    }, 1600);
  });

  // Modals
  $('modalBackdrop').addEventListener('click', (ev) => {
    if (ev.target === $('modalBackdrop')) closeModal();
  });
  $('powerCancelBtn').addEventListener('click', closeModal);
  $('portCancelBtn').addEventListener('click', closeModal);
  $('portApplyBtn').addEventListener('click', async () => {
    const port = Number.parseInt($('portInput').value, 10);
    if (!Number.isInteger(port) || port < 1024 || port > 65535 || port === 7443 || port === 17581) {
      $('portError').textContent = t('directPortInvalid');
      $('portError').hidden = false;
      return;
    }
    const ok = await updateDirect({ port });
    if (ok) closeModal();
  });
  $('portInput').addEventListener('keydown', (ev) => {
    if (ev.key === 'Enter') $('portApplyBtn').click();
  });

  $('customIconFile').addEventListener('change', (ev) => {
    const file = ev.target.files?.[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = () => {
      const img = new Image();
      img.onload = () => {
        const size = 96;
        const canvas = document.createElement('canvas');
        canvas.width = size;
        canvas.height = size;
        const ctx = canvas.getContext('2d');
        const minSide = Math.min(img.width, img.height);
        const sx = (img.width - minSide) / 2;
        const sy = (img.height - minSide) / 2;
        ctx.drawImage(img, sx, sy, minSide, minSide, 0, 0, size, size);
        state.editingCustomImage = canvas.toDataURL('image/png');
        renderIconPicker();
      };
      img.src = String(reader.result || '');
    };
    reader.readAsDataURL(file);
    ev.target.value = '';
  });

  $('editDeviceCancelBtn').addEventListener('click', closeModal);
  $('editDeviceResetBtn').addEventListener('click', () => {
    if (state.editingPeerKey) {
      delete state.overrides[state.editingPeerKey];
      saveOverrides();
      renderDevices();
    }
    closeModal();
  });
  $('editDeviceSaveBtn').addEventListener('click', () => {
    if (state.editingPeerKey) {
      state.overrides[state.editingPeerKey] = {
        name: $('editDeviceName').value.trim(),
        icon: state.editingIcon,
        customImage: state.editingCustomImage,
      };
      saveOverrides();
      renderDevices();
    }
    closeModal();
  });

  $('qrModalCloseBtn').addEventListener('click', closeModal);
  // Only text fields keep the web view's own context menu.
  document.addEventListener('contextmenu', (ev) => {
    if (!ev.target.closest?.('input')) ev.preventDefault();
  });

  // Keyboard shortcuts
  document.addEventListener('keydown', (ev) => {
    const mod = state.env.platform === 'macos' ? ev.metaKey : ev.ctrlKey;
    const key = ev.key.toLowerCase();
    if (mod && key === 'b' && !ev.shiftKey && !ev.altKey) {
      ev.preventDefault();
      toggleSidebar();
      return;
    }
    if (ev.key === 'F5' || (mod && key === 'r')) {
      ev.preventDefault();
      fetchStatus();
      discoverPeers();
      return;
    }
    if (mod && key === 'c' && !$('sharePage').hidden && !state.activeModal && !ev.target.closest?.('input')) {
      const copyBtn = [$('tsCopyBtn'), $('dirCopyBtn')].find((btn) => btn.offsetParent && !btn.disabled);
      copyBtn?.click();
      return;
    }
    if (ev.key !== 'Escape') return;
    if (!$('popupMenu').hidden) {
      closePopupMenu();
    } else if (state.activeModal) {
      closeModal();
    } else if (state.removingViewerId) {
      state.removingViewerId = 0;
      renderPage();
    }
  });
}

async function init() {
  installTooltips();
  watchHeldButtons();
  installSecrets();
  renderSidebarWidth();
  narrowWindow.addEventListener('change', renderSidebarWidth);
  $('sidebarToggle').addEventListener('click', toggleSidebar);
  if (invoke) {
    try {
      state.env = await invoke('get_env_info');
      state.alertsOn = await invoke('alerts_enabled');
    } catch {}
  }
  document.documentElement.dataset.platform = state.env.platform;
  document.documentElement.lang = getLang();
  setPlatform(state.env.platform);
  applyStaticIconsAndLabels();
  wireEvents();
  await refreshLocalSystemState();

  await renderAll();
  fetchStatus();
  discoverPeers();
  probeTailscale();

  followPaths();

  peerTimer = setInterval(discoverPeers, 25000);
  tsTimer = setInterval(probeTailscale, 8000);
}

init();
