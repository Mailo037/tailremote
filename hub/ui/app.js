import { DEVICE_ICONS, createIcon } from './icons.js';
import { LANGUAGES, getLang, getLangChoice, setLang, setPlatform, t } from './i18n.js';
import { hostTheme, isExpectedTailscaleError } from './platform.js';

const invoke = window.__TAURI__?.core?.invoke;

const STORAGE_TAB = 'tailremote.hub.shareTab';
const STORAGE_OVERRIDES = 'tailremote.hub.deviceOverrides';
const STORAGE_ONBOARDED = 'tailremote.hub.onboarded';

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
    appVersion: '2.6.6',
  },
  hasFetched: false,
  reachable: false,
  startingHost: false,
  status: null,
  offlineUpdate: null,
  peers: [],
  discovering: false,
  peersFailed: false,
  shareTab: loadShareTab(),
  directAddrIndex: 0,
  onboardingOpen: !loadOnboarded(),
  onboardingStep: 0,
  accessOpen: false,
  settingsOpen: false,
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
  wakeFeedback: new Map(),
  overrides: loadOverrides(),
  qrCache: new Map(),
  editingPeerKey: null,
  editingIcon: 'desktop',
  editingCustomImage: '',
  activeModal: null,
  updateChecking: false,
  updateCheckError: '',
  updateCheckResult: null,
};

let statusTimer = 0;
let peerTimer = 0;
let tsTimer = 0;
let toastTimer = 0;
let popupCleanup = null;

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

function loadShareTab() {
  try {
    return localStorage.getItem(STORAGE_TAB) === 'direct' ? 'direct' : 'tailscale';
  } catch {
    return 'tailscale';
  }
}

function saveShareTab(tab) {
  try {
    localStorage.setItem(STORAGE_TAB, tab);
  } catch {}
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

function buildAiPrompt(context, rawError, statusText) {
  const ver = state.status?.update?.current || '2.6.6';
  const plat = state.env.platform === 'macos' ? 'macOS' : state.env.platform === 'linux' ? 'Linux' : 'Windows';
  return [
    'Troubleshoot this issue using https://raw.githubusercontent.com/Mailo037/tailremote/main/SKILL.md:',
    `Platform: ${plat}`,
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
  return { icon: peer.deviceType === 'desktop' ? 'desktop' : 'laptop' };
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
  $('accessNavIcon').replaceChildren(createIcon('shield'));
  $('settingsNavIcon').replaceChildren(createIcon('settings'));
  $('winMinBtn').replaceChildren(createIcon('minimize'));
  $('winCloseBtn').replaceChildren(createIcon('close'));
  $('accessBackBtn').replaceChildren(createIcon('back'));
  $('settingsBackBtn').replaceChildren(createIcon('back'));
  $('dirIconTile').replaceChildren(createIcon('lan'));
  $('dirAddrChevron').replaceChildren(createIcon('chevronDown'));
  $('dirResetBtn').replaceChildren(createIcon('refresh'));
  $('refreshPeersBtn').replaceChildren(createIcon('refresh'));

  $('shareSectionTitle').textContent = t('shareTitle');
  $('dirTitle').textContent = t('directTitle');
  $('dirNoInterface').textContent = t('directNoIface');
  $('dirResetBtn').title = t('directResetTip');
  $('devicesTitle').textContent = t('devicesTitle');
  $('updatesSectionTitle').textContent = t('updateTitle');
  $('updateCardIcon').replaceChildren(createIcon('download'));
  $('accessNavLabel').textContent = t('accessTitle');
  $('settingsNavBtn').title = t('settingsTitle');
  $('settingsNavBtn').setAttribute('aria-label', t('settingsTitle'));
  $('accessPageTitle').textContent = t('accessTitle');
  $('accessBackBtn').title = t('accessBack');
  $('settingsBackBtn').title = t('accessBack');
  $('settingsPageTitle').textContent = t('settingsTitle');
  $('settingsGeneralLabel').textContent = t('settingsGeneral');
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
  $('settingsSetupLabel').textContent = t('settingsSetup');
  $('setOnboardIcon').replaceChildren(createIcon('sparkle'));
  $('setOnboardTitle').textContent = t('settingsOnboarding');
  $('setOnboardSub').textContent = t('settingsOnboardingSub');
  $('setOnboardBtn').textContent = t('settingsOnboardingBtn');
  $('accessNewLabel').textContent = t('accessNew');
  $('modeControlBtn').textContent = t('accessControl');
  $('modeViewBtn').textContent = t('accessView');
  $('modeAskBtn').textContent = t('accessAsk');
  $('accessConnectedLabel').textContent = t('accessConnected');
  $('accessBlockedLabel').textContent = t('accessBlocked');

  // Onboarding static icons & labels
  $('onboardBrandIcon').replaceChildren(createIcon('brand'));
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
  $('obModeControl').textContent = t('accessControl');
  $('obModeView').textContent = t('accessView');
  $('obModeAsk').textContent = t('accessAsk');
  $('obLoginTitle').textContent = t('launchAtLogin');
  $('obLoginSub').textContent = t('onboardLoginSub');
  $('onboardBackBtn').textContent = t('onboardBack');

  $('portModalTitle').textContent = t('directPortTitle');
  $('portModalSub').textContent = t('directPortHint');
  $('portCancelBtn').textContent = t('cancel');
  $('portApplyBtn').textContent = t('apply');
  $('editDeviceTitle').textContent = t('editDevice');
  $('editDeviceResetBtn').textContent = t('reset');
  $('editDeviceCancelBtn').textContent = t('cancel');
  $('editDeviceSaveBtn').textContent = t('save');
  $('qrModalTitle').textContent = t('qrTitle');
  $('qrModalCopyBtn').textContent = t('copyLink');
  $('qrModalCloseBtn').textContent = t('close');
  $('updateCloseBtn').textContent = t('close');
  $('updateInstallBtn').textContent = t('updateNow');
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
  const tsActive = !tsAction && Boolean(s?.url) && !s?.networkError;
  const dirEnabled = Boolean(s?.direct?.enabled);
  const dirError = s?.direct?.error || '';
  const dirActive = dirEnabled && !dirError;

  $('tabTailscale').setAttribute('aria-selected', String(state.shareTab === 'tailscale'));
  $('tabDirect').setAttribute('aria-selected', String(state.shareTab === 'direct'));
  $('dotTailscale').classList.toggle('active', tsActive);
  $('dotDirect').classList.toggle('active', dirActive);
  positionThumb($('shareSeg'), $('shareSegThumb'), state.shareTab === 'direct' ? 1 : 0, 2);

  $('tailscaleCard').hidden = state.shareTab !== 'tailscale';
  $('directCard').hidden = state.shareTab !== 'direct';

  // Tailscale card
  const devIcon = s?.deviceType === 'laptop' ? 'laptop' : 'desktop';
  $('tsDeviceTile').replaceChildren(createIcon(devIcon));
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

  const tsStartHostBtn = $('tsStartHostBtn');
  const hostIncomplete = state.localSys.hostInstalled && !state.localSys.hostWebOk;
  const showStartHost = state.hasFetched && !state.reachable && !tsAction && (state.localSys.hostInstalled || hostIncomplete);
  tsStartHostBtn.hidden = !showStartHost;
  tsStartHostBtn.disabled = state.startingHost;
  tsStartHostBtn.className = state.startingHost ? 'btn btn-neutral' : 'btn btn-accent';
  if (hostIncomplete) {
    setButtonContent(tsStartHostBtn, 'download', t('downloadSetupBtn'));
  } else {
    setButtonContent(tsStartHostBtn, 'power', state.startingHost ? t('startingHostBtn') : t('startHostBtn'));
  }

  const tsPowerBtn = $('tsPowerBtn');
  tsPowerBtn.hidden = !tsAction;
  tsPowerBtn.disabled = state.tsTurningOn;
  tsPowerBtn.className = state.tsTurningOn ? 'btn btn-neutral' : 'btn btn-accent';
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
  setButtonContent(tsPowerBtn, powerIcon, powerLabel);

  const tsConsoleBtn = $('tsConsoleBtn');
  tsConsoleBtn.hidden = !httpsReq;
  setButtonContent(tsConsoleBtn, 'connect', t('tsOpenConsole'));

  const tsAiBtn = $('tsAiBtn');
  tsAiBtn.hidden = !unexpected;
  setButtonContent(tsAiBtn, state.tsAiCopied ? 'check' : 'copy', aiButtonLabel(state.tsAiCopied));

  $('tsActions').hidden =
    tsCopyBtn.hidden && tsStartHostBtn.hidden && tsPowerBtn.hidden && tsConsoleBtn.hidden && tsAiBtn.hidden;

  const tsQrBox = $('tsQrBox');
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

  // Direct Network card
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
  if (activeAddr) {
    $('dirAddrLabel').textContent = activeAddr.label || activeAddr.url || activeAddr.address;
  }

  const dirShareUrl = activeAddr ? (activeAddr.shareUrl || activeAddr.url || '') : '';
  const dirQrUrl = activeAddr ? (activeAddr.qrUrl || activeAddr.shareUrl || activeAddr.url || '') : '';
  const dirCopyBtn = $('dirCopyBtn');
  dirCopyBtn.disabled = !dirShareUrl;
  setButtonContent(dirCopyBtn, state.dirCopied ? 'check' : 'copy', state.dirCopied ? t('copied') : t('copyLink'));
  $('dirResetBtn').disabled = !state.reachable || state.directBusy;

  const dirQrBox = $('dirQrBox');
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

function renderHeaderAndFooter() {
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

  // Access nav button in titlebar (always visible!)
  const viewers = activeViewers();
  const pendingCount = viewers.filter((v) => v.role === 'ask').length;
  const accessBtn = $('accessNavBtn');
  accessBtn.classList.toggle('active', state.accessOpen);
  accessBtn.classList.toggle('has-pending', pendingCount > 0);
  $('accessPendingDot').hidden = pendingCount === 0;
  const countBadge = $('accessCountBadge');
  if (pendingCount > 0) {
    countBadge.hidden = false;
    countBadge.textContent = String(pendingCount);
  } else if (viewers.length > 0) {
    countBadge.hidden = false;
    countBadge.textContent = String(viewers.length);
  } else {
    countBadge.hidden = true;
  }

  // Settings nav button in titlebar
  const updState = state.status?.update?.state || (state.offlineUpdate?.updateAvailable ? 'available' : 'idle');
  $('settingsNavBtn').classList.toggle('active', state.settingsOpen);
  $('settingsUpdateDot').hidden = updState === 'idle';
}

function renderDevices() {
  const listEl = $('devicesList');
  const emptyEl = $('devicesEmpty');
  $('refreshPeersBtn').classList.toggle('spinning', state.discovering);

  if (!state.peers.length) {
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
  const controlling = controllingPeerIds();
  const frag = document.createDocumentFragment();

  for (const peer of state.peers) {
    const key = peerKey(peer);
    const isOnline = peer.available !== false;
    const isControlling = Boolean(peer.id && controlling.has(peer.id));
    const isWaking = state.wakingPeers.has(key);
    const feedback = state.wakeFeedback.get(key);

    const row = document.createElement('div');
    row.className = 'device-row';
    row.addEventListener('contextmenu', (ev) => {
      ev.preventDefault();
      openPeerContextMenu(peer, ev.clientX, ev.clientY);
    });

    const tile = document.createElement('div');
    tile.className = 'icon-tile';
    if (isControlling) tile.classList.add('is-controlling');
    else if (!isOnline) tile.classList.add('is-offline');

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
    info.className = 'device-info';
    const nameEl = document.createElement('div');
    nameEl.className = 'device-name';
    nameEl.textContent = peerDisplayName(peer);
    info.appendChild(nameEl);

    const subEl = document.createElement('div');
    subEl.className = 'device-sub';
    if (feedback && feedback.expiresAt > Date.now()) {
      subEl.textContent = feedback.text;
      if (feedback.isError) subEl.style.color = 'var(--danger)';
    } else if (isControlling) {
      subEl.classList.add('is-accent');
      subEl.textContent = t('controllingThisPc');
    } else if (isOnline) {
      const parts = [];
      if (peer.networkPath) parts.push(peer.networkPath);
      if (typeof peer.latencyMs === 'number') parts.push(`${peer.latencyMs} ms`);
      subEl.textContent = parts.length ? parts.join(' · ') : t('online');
    } else {
      const ago = formatLastSeen(peer.lastSeen);
      subEl.textContent = ago ? `${t('offline')} · ${ago}` : t('offline');
    }
    info.appendChild(subEl);
    row.appendChild(info);

    const actions = document.createElement('div');
    actions.className = 'row-actions';

    if (isOnline) {
      const actBtn = document.createElement('button');
      actBtn.type = 'button';
      actBtn.className = 'btn btn-neutral';
      actBtn.textContent = peer.viewing ? t('show') : t('connect');
      actBtn.addEventListener('click', () => connectPeer(peer));
      actions.appendChild(actBtn);
    } else if (peer.canWake) {
      const wakeBtn = document.createElement('button');
      wakeBtn.type = 'button';
      wakeBtn.className = 'btn btn-neutral';
      wakeBtn.disabled = isWaking;
      wakeBtn.textContent = isWaking ? t('waking') : t('wake');
      wakeBtn.addEventListener('click', () => wakePeer(peer));
      actions.appendChild(wakeBtn);
    }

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

    row.appendChild(actions);
    frag.appendChild(row);
  }

  listEl.replaceChildren(frag);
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
  row.className = 'onboard-check-row';

  const tile = document.createElement('div');
  tile.className = 'icon-tile';
  if (r.badgeClass === 'ok') tile.classList.add('is-controlling');
  tile.appendChild(createIcon(r.icon));
  row.appendChild(tile);

  const info = document.createElement('div');
  info.className = 'device-info';
  const titleEl = document.createElement('div');
  titleEl.className = 'device-name';
  titleEl.textContent = r.title;
  const subEl = document.createElement('div');
  subEl.className = 'device-sub';
  subEl.textContent = r.sub;
  info.append(titleEl, subEl);
  row.appendChild(info);

  if (r.onAction) {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'btn btn-accent';
    btn.textContent = r.badge;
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
  $('setLangValue').textContent = languageLabel(getLangChoice());

  const loginBtn = $('setLoginToggle');
  loginBtn.setAttribute('aria-checked', String(effectiveLaunchAtLogin()));
  loginBtn.disabled = !canToggleLaunchAtLogin();

  // Linux hosts have no lock screen service.
  $('setUnlockRow').hidden = state.env.platform === 'linux';
  const unlockOn = effectiveRemoteUnlock();
  $('setUnlockIcon').classList.toggle('is-controlling', unlockOn);
  $('setUnlockSub').textContent = unlockOn ? t('onboardUnlockOn') : t('onboardUnlockOff');
  const unlockBtn = $('setUnlockToggle');
  unlockBtn.setAttribute('aria-checked', String(unlockOn));
  const canToggleUnlock =
    state.env.platform === 'macos'
      ? state.reachable && typeof state.status?.remoteUnlock === 'boolean'
      : state.localSys.hostInstalled;
  unlockBtn.disabled = state.unlockBusy || !canToggleUnlock;

  renderUpdateSection();
}

function renderAccessPage() {
  const onboardingPage = $('onboardingPage');
  const mainPage = $('mainPage');
  const settingsPage = $('settingsPage');
  const accessPage = $('accessPage');
  onboardingPage.hidden = !state.onboardingOpen;
  settingsPage.hidden = state.onboardingOpen || !state.settingsOpen;
  accessPage.hidden = state.onboardingOpen || state.settingsOpen || !state.accessOpen;
  mainPage.hidden = state.onboardingOpen || state.settingsOpen || state.accessOpen;
  if (state.onboardingOpen) {
    renderOnboarding();
    return;
  }
  if (state.settingsOpen) {
    renderSettingsPage();
    return;
  }
  if (!state.accessOpen) return;

  const supported = hasViewerAccessApi();
  const ver = state.status?.update?.current || '2.6.6';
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
      row.className = 'device-row';

      const tile = document.createElement('div');
      tile.className = 'icon-tile';
      if (v.role === 'control') tile.classList.add('is-controlling');
      tile.appendChild(createIcon('laptop'));
      row.appendChild(tile);

      const info = document.createElement('div');
      info.className = 'device-info';

      const addr = document.createElement('div');
      addr.className = 'device-name';
      addr.textContent = v.address || `#${v.id}`;
      info.appendChild(addr);

      const sub = document.createElement('div');
      sub.className = 'device-sub';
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
          kickBtn.textContent = isWaiting ? t('accessDeny') : t('accessKick');
          kickBtn.addEventListener('click', () => sendAccessChange({ id: v.id, role: 'denied' }));
          actions.appendChild(kickBtn);

          const blockBtn = document.createElement('button');
          blockBtn.type = 'button';
          blockBtn.className = 'btn btn-danger';
          blockBtn.textContent = t('accessBlock');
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
        } else if (isWaiting) {
          const ctrlBtn = document.createElement('button');
          ctrlBtn.type = 'button';
          ctrlBtn.className = 'btn btn-accent';
          ctrlBtn.textContent = t('accessControl');
          ctrlBtn.addEventListener('click', () => sendAccessChange({ id: v.id, role: 'control' }));
          actions.appendChild(ctrlBtn);

          const viewBtn = document.createElement('button');
          viewBtn.type = 'button';
          viewBtn.className = 'btn btn-neutral';
          viewBtn.textContent = t('accessView');
          viewBtn.addEventListener('click', () => sendAccessChange({ id: v.id, role: 'view' }));
          actions.appendChild(viewBtn);

          const denyBtn = document.createElement('button');
          denyBtn.type = 'button';
          denyBtn.className = 'btn btn-icon btn-icon-danger';
          denyBtn.title = t('accessDeny');
          denyBtn.appendChild(createIcon('close'));
          denyBtn.addEventListener('click', () => {
            state.removingViewerId = v.id;
            renderAccessPage();
          });
          actions.appendChild(denyBtn);
        } else {
          const roleSwitch = document.createElement('div');
          roleSwitch.className = 'role-switch';

          for (const [roleVal, labelKey] of [
            ['control', 'accessControl'],
            ['view', 'accessView'],
          ]) {
            const opt = document.createElement('button');
            opt.type = 'button';
            opt.className = 'role-opt' + (v.role === roleVal ? ' selected' : '');
            opt.textContent = t(labelKey);
            opt.addEventListener('click', () => {
              if (v.role !== roleVal) sendAccessChange({ id: v.id, role: roleVal });
            });
            roleSwitch.appendChild(opt);
          }
          actions.appendChild(roleSwitch);

          const rmBtn = document.createElement('button');
          rmBtn.type = 'button';
          rmBtn.className = 'btn btn-icon btn-icon-danger';
          rmBtn.title = t('accessKick');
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
      row.className = 'device-row';

      const tile = document.createElement('div');
      tile.className = 'icon-tile is-offline';
      tile.appendChild(createIcon('block'));
      row.appendChild(tile);

      const info = document.createElement('div');
      info.className = 'device-info';
      const name = document.createElement('div');
      name.className = 'device-name';
      name.textContent = addr;
      info.appendChild(name);
      row.appendChild(info);

      const unblockBtn = document.createElement('button');
      unblockBtn.type = 'button';
      unblockBtn.className = 'btn btn-neutral';
      unblockBtn.textContent = t('accessUnblock');
      unblockBtn.addEventListener('click', () => sendAccessChange({ unblock: addr }));
      row.appendChild(unblockBtn);

      frag.appendChild(row);
    }
    bList.replaceChildren(frag);
  }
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
      const unlockOn = Boolean(s?.remoteUnlock);
      rows.push({
        icon: 'shield',
        title: t('onboardUnlockRow'),
        sub: unlockOn ? t('onboardUnlockOn') : t('onboardUnlockOff'),
        badge: unlockOn ? t('onboardOk') : t('onboardOptional'),
        badgeClass: unlockOn ? 'ok' : '',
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
  }

  // Step 3: Access & startup
  if (step === 2) {
    const supported = hasViewerAccessApi();
    const ver = s?.update?.current || '2.6.6';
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

function renderUpdateSection() {
  const hostUpd = state.reachable ? state.status?.update : null;
  const offUpd = state.offlineUpdate;
  const currentVer = hostUpd?.current || offUpd?.currentVersion || state.localSys.appVersion || '2.6.6';
  const phase = hostUpd?.state && hostUpd.state !== 'idle'
    ? hostUpd.state
    : offUpd?.updateAvailable
      ? 'available'
      : hostUpd?.state || 'idle';
  const availVer = hostUpd?.available || offUpd?.available || '';
  const notes = hostUpd?.notes || offUpd?.notes || '';
  const pct = Math.round(Math.max(0, Math.min(1, Number(hostUpd?.progress || 0))) * 100);

  $('updateCardVersion').textContent = `TailRemote v${currentVer}`;

  const iconTile = $('updateCardIcon');
  const chip = $('updateCardChip');
  const sub = $('updateCardSub');
  const progTrack = $('updateCardProgressTrack');
  const progBar = $('updateCardProgressBar');
  const checkBtn = $('updateCardCheckBtn');
  const installBtn = $('updateCardInstallBtn');

  iconTile.classList.toggle('is-controlling', phase === 'available' || phase === 'downloading');
  sub.classList.remove('is-error');
  progTrack.hidden = true;
  installBtn.hidden = true;

  if (state.updateChecking) {
    chip.classList.remove('on');
    chip.textContent = t('updateChecking');
    sub.textContent = t('updateChecking');
  } else if (phase === 'available' && availVer) {
    chip.classList.add('on');
    chip.textContent = t('updateAvailShort', { ver: availVer });
    sub.textContent = notes ? notes.split('\n')[0] : t('updateAvailable', { ver: availVer });
    installBtn.hidden = false;
  } else if (phase === 'downloading') {
    chip.classList.add('on');
    chip.textContent = `${pct}%`;
    sub.textContent = t('updateDownloadingPct', { pct });
    progTrack.hidden = false;
    progBar.style.width = `${pct}%`;
  } else if (phase === 'verifying') {
    chip.classList.add('on');
    chip.textContent = t('updateVerifying');
    sub.textContent = t('updateVerifying');
  } else if (phase === 'installing') {
    chip.classList.add('on');
    chip.textContent = t('updateInstalling');
    sub.textContent = t('updateInstalling');
  } else if (phase === 'error' || state.updateCheckError) {
    chip.classList.remove('on');
    chip.textContent = t('updateErrorShort');
    sub.textContent = hostUpd?.error || state.updateCheckError || t('updateCheckFailed');
    sub.classList.add('is-error');
    if (availVer) installBtn.hidden = false;
  } else {
    chip.classList.remove('on');
    chip.textContent = t('updateUpToDateShort');
    sub.textContent = t('updateUpToDate', { ver: `v${currentVer}` });
  }

  const busy = state.updateChecking || phase === 'downloading' || phase === 'verifying' || phase === 'installing';
  checkBtn.disabled = busy;
  setButtonContent(checkBtn, 'refresh', state.updateChecking ? t('updateChecking') : t('updateCheckBtn'));
  installBtn.disabled = busy;
  setButtonContent(
    installBtn,
    state.reachable ? 'download' : 'connect',
    state.reachable ? t('updateNow') : t('updateDownloadBtn')
  );
}

async function runUpdateCheck() {
  if (state.updateChecking) return;
  state.updateChecking = true;
  state.updateCheckError = '';
  renderUpdateSection();

  if (state.reachable) {
    const res = await hostApi('POST', '/api/update/check', { manual: true }, 18000);
    if (res.ok && res.json) {
      state.updateChecking = false;
      state.offlineUpdate = null;
      if (res.json.updateAvailable && res.json.update?.available) {
        showToast(t('updateAvailable', { ver: res.json.update.available }));
      } else {
        showToast(t('updateUpToDate', { ver: `v${res.json.currentVersion || state.status?.update?.current || '2.6.6'}` }));
      }
      await fetchStatus();
      return;
    }
  }

  // Offline / host-unavailable fallback: query GitHub Releases directly from Rust
  try {
    const curVer = state.status?.update?.current || state.localSys.appVersion || '2.6.6';
    const gh = await invoke?.('check_github_update', { currentVersion: curVer });
    state.updateChecking = false;
    if (!gh || !gh.ok) {
      state.updateCheckError = gh?.error || t('updateCheckFailed');
      showToast(state.updateCheckError);
    } else {
      state.offlineUpdate = gh;
      if (gh.updateAvailable && gh.available) {
        showToast(t('updateAvailable', { ver: gh.available }));
      } else {
        showToast(t('updateUpToDate', { ver: `v${gh.currentVersion || curVer}` }));
      }
    }
  } catch (err) {
    state.updateChecking = false;
    state.updateCheckError = String(err || t('updateCheckFailed'));
    showToast(state.updateCheckError);
  }
  renderHeaderAndFooter();
  renderUpdateSection();
}

async function runUpdateInstall() {
  if (state.reachable) {
    const res = await hostApi('POST', '/api/update/install', { manual: true, relaunchPanel: false }, 20000);
    if (res.ok) {
      showToast(t('updateDownloading'));
      await fetchStatus();
      return;
    }
    if (!state.offlineUpdate?.releaseUrl) {
      showToast(res.error || 'Could not start update');
      await fetchStatus();
      return;
    }
  }
  const url = state.offlineUpdate?.releaseUrl || 'https://github.com/Mailo037/tailremote/releases/latest';
  await invoke?.('open_url', { url, appMode: false });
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
  renderSettingsPage();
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
    showToast(String(e || 'Could not start host'));
    renderShareCards();
  }
}

async function renderAll() {
  applyHostTheme();
  renderPermissions();
  renderHeaderAndFooter();
  await renderShareCards();
  renderDevices();
  renderAccessPage();
}

// Actions
async function fetchStatus() {
  const res = await hostApi('GET', '/api/status', null, 4000);
  state.hasFetched = true;
  if (res.ok && res.json) {
    const prevUrl = state.status?.url || '';
    state.reachable = true;
    state.status = res.json;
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
    state.accessOpen;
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

async function connectPeer(peer) {
  const url = peer.url || (peer.dns ? `https://${peer.dns}:7443` : '');
  if (!url || !invoke) return;
  // The macOS host brings an open viewer window to the front instead of opening a second one.
  if (state.env.platform === 'macos' && state.reachable && peer.id) {
    const res = await hostApi('POST', '/api/peers/open', { id: peer.id, name: peer.name }, 8000);
    if (res.ok) return;
  }
  try {
    await invoke('open_url', { url, appMode: true });
  } catch {
    showToast('Could not open browser');
  }
}

async function wakePeer(peer) {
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
    state.wakeFeedback.set(key, {
      text: t('wakeSent', { host: res.json.via || 'LAN' }),
      isError: false,
      expiresAt: Date.now() + 4500,
    });
  } else {
    state.wakeFeedback.set(key, {
      text: res.error || t('wakeFailed'),
      isError: true,
      expiresAt: Date.now() + 4500,
    });
  }
  renderDevices();
  setTimeout(renderDevices, 4600);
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
    if (item.icon) btn.appendChild(createIcon(item.icon));
    const lbl = document.createElement('span');
    lbl.className = 'popup-item-label';
    lbl.textContent = item.label;
    btn.appendChild(lbl);
    if (item.selected) btn.appendChild(createIcon('check'));
    btn.addEventListener('click', () => {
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
  const url = peer.url || (peer.dns ? `https://${peer.dns}:7443` : '');
  if (url) {
    items.push({
      icon: 'copy',
      label: t('copyLink'),
      onSelect: async () => {
        if (await copyText(url)) showToast(t('copied'));
      },
    });
  }
  items.push({
    icon: 'edit',
    label: t('editDevice'),
    onSelect: () => openEditDeviceModal(peer),
  });
  openPopupMenu(items, x, y, alignRight);
}

// Modals
function closeModal() {
  state.activeModal = null;
  $('modalBackdrop').hidden = true;
  for (const id of ['portModal', 'editDeviceModal', 'qrModal', 'updateModal']) {
    $(id).hidden = true;
  }
}

function openModal(id) {
  closePopupMenu();
  state.activeModal = id;
  $('modalBackdrop').hidden = false;
  for (const mid of ['portModal', 'editDeviceModal', 'qrModal', 'updateModal']) {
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

async function openUpdateModal() {
  openModal('updateModal');
  $('updateModalTitle').textContent = t('updateTitle');
  $('updateInstallBtn').hidden = true;
  $('updateProgressTrack').hidden = true;

  const upd = state.status?.update;
  if (upd && upd.state === 'available' && upd.available) {
    $('updateModalBody').textContent = `${t('updateAvailable', { ver: upd.available })}${upd.notes ? `\n\n${upd.notes}` : ''}`;
    $('updateInstallBtn').hidden = false;
    return;
  }
  if (upd && (upd.state === 'downloading' || upd.state === 'verifying' || upd.state === 'installing')) {
    $('updateModalBody').textContent =
      upd.state === 'downloading'
        ? t('updateDownloading')
        : upd.state === 'verifying'
          ? t('updateVerifying')
          : t('updateInstalling');
    if (upd.state === 'downloading') {
      $('updateProgressTrack').hidden = false;
      $('updateProgressBar').style.width = `${Math.round((upd.progress || 0) * 100)}%`;
    }
    return;
  }

  $('updateModalBody').textContent = t('updateChecking');
  const res = await hostApi('POST', '/api/update/check', { manual: true }, 18000);
  if (!res.ok || !res.json) {
    $('updateModalBody').textContent = res.error || t('updateCheckFailed');
    return;
  }
  const info = res.json;
  const nextUpd = info.update || {};
  if (info.updateAvailable && nextUpd.available) {
    $('updateModalBody').textContent = `${t('updateAvailable', { ver: nextUpd.available })}${nextUpd.notes ? `\n\n${nextUpd.notes}` : ''}`;
    $('updateInstallBtn').hidden = false;
  } else {
    $('updateModalBody').textContent = t('updateUpToDate', {
      ver: `v${info.currentVersion || state.status?.update?.current || '2.6.6'}`,
    });
  }
  await fetchStatus();
}

function wireEvents() {
  // Window controls
  $('winMinBtn').addEventListener('click', () => invoke?.('window_minimize'));
  $('winCloseBtn').addEventListener('click', () => invoke?.('window_close'));

  // Access page navigation
  $('accessNavBtn').addEventListener('click', () => {
    if (state.onboardingOpen) {
      state.onboardingOpen = false;
      saveOnboarded(true);
    }
    state.settingsOpen = false;
    state.accessOpen = !state.accessOpen;
    state.removingViewerId = 0;
    $('contentScroll').scrollTop = 0;
    renderHeaderAndFooter();
    renderAccessPage();
    fetchStatus();
  });

  // Settings page navigation
  $('settingsNavBtn').addEventListener('click', () => {
    if (state.onboardingOpen) {
      state.onboardingOpen = false;
      saveOnboarded(true);
    }
    state.accessOpen = false;
    state.removingViewerId = 0;
    state.settingsOpen = !state.settingsOpen;
    $('contentScroll').scrollTop = 0;
    renderHeaderAndFooter();
    renderAccessPage();
    fetchStatus();
  });

  $('settingsBackBtn').addEventListener('click', () => {
    state.settingsOpen = false;
    $('contentScroll').scrollTop = 0;
    renderHeaderAndFooter();
    renderAccessPage();
  });

  $('setLangBtn').addEventListener('click', (ev) => {
    ev.stopPropagation();
    const rect = $('setLangBtn').getBoundingClientRect();
    const choices = [['system', t('settingsLanguageSystem')], ...LANGUAGES];
    openPopupMenu(
      choices.map(([code, label]) => ({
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
    state.accessOpen = false;
    state.settingsOpen = false;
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

  $('accessBackBtn').addEventListener('click', () => {
    state.accessOpen = false;
    state.removingViewerId = 0;
    $('contentScroll').scrollTop = 0;
    renderHeaderAndFooter();
    renderAccessPage();
  });

  for (const btn of $('accessModeSeg').querySelectorAll('.seg-btn')) {
    btn.addEventListener('click', () => {
      const mode = btn.dataset.mode;
      if (mode && mode !== state.status?.accessMode) {
        sendAccessChange({ mode });
      }
    });
  }

  // Share tab switch
  $('tabTailscale').addEventListener('click', () => {
    state.shareTab = 'tailscale';
    saveShareTab('tailscale');
    renderShareCards();
  });
  $('tabDirect').addEventListener('click', () => {
    state.shareTab = 'direct';
    saveShareTab('direct');
    renderShareCards();
  });

  // Tailscale actions
  $('tsStartHostBtn').addEventListener('click', handleStartHost);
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
  $('tsQrBox').addEventListener('click', () => openQrModal(state.status?.url));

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
    const rect = $('dirAddrBtn').getBoundingClientRect();
    openPopupMenu(
      list.map((a, idx) => ({
        label: a.label || a.url || a.address,
        selected: idx === state.directAddrIndex,
        onSelect: () => {
          state.directAddrIndex = idx;
          renderShareCards();
        },
      })),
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
  $('dirQrBox').addEventListener('click', () => {
    const addr = currentDirectAddr();
    const url = addr ? (addr.qrUrl || addr.shareUrl || addr.url || '') : '';
    openQrModal(url);
  });

  // Peers refresh
  $('refreshPeersBtn').addEventListener('click', discoverPeers);

  // Updates section
  $('updateCardCheckBtn').addEventListener('click', runUpdateCheck);
  $('updateCardInstallBtn').addEventListener('click', runUpdateInstall);

  // Modals
  $('modalBackdrop').addEventListener('click', (ev) => {
    if (ev.target === $('modalBackdrop')) closeModal();
  });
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
  $('updateCloseBtn').addEventListener('click', closeModal);
  $('updateInstallBtn').addEventListener('click', async () => {
    $('updateInstallBtn').hidden = true;
    $('updateModalBody').textContent = t('updateDownloading');
    const res = await hostApi('POST', '/api/update/install', { manual: true, relaunchPanel: false }, 20000);
    if (!res.ok) {
      $('updateModalBody').textContent = res.error || 'Could not start update';
    } else {
      showToast(t('updateDownloading'));
    }
    await fetchStatus();
  });

  // Only text fields keep the web view's own context menu.
  document.addEventListener('contextmenu', (ev) => {
    if (!ev.target.closest?.('input')) ev.preventDefault();
  });

  // Keyboard shortcuts
  document.addEventListener('keydown', (ev) => {
    const mod = state.env.platform === 'macos' ? ev.metaKey : ev.ctrlKey;
    const key = ev.key.toLowerCase();
    if (ev.key === 'F5' || (mod && key === 'r')) {
      ev.preventDefault();
      fetchStatus();
      discoverPeers();
      return;
    }
    if (mod && key === 'c' && !$('mainPage').hidden && !state.activeModal && !ev.target.closest?.('input')) {
      const copyBtn = $(state.shareTab === 'direct' ? 'dirCopyBtn' : 'tsCopyBtn');
      if (copyBtn.offsetParent && !copyBtn.disabled) copyBtn.click();
      return;
    }
    if (ev.key !== 'Escape') return;
    if (!$('popupMenu').hidden) {
      closePopupMenu();
    } else if (state.activeModal) {
      closeModal();
    } else if (state.settingsOpen) {
      state.settingsOpen = false;
      renderHeaderAndFooter();
      renderAccessPage();
    } else if (state.accessOpen) {
      state.accessOpen = false;
      state.removingViewerId = 0;
      renderHeaderAndFooter();
      renderAccessPage();
    }
  });
}

async function init() {
  if (invoke) {
    try {
      state.env = await invoke('get_env_info');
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

  peerTimer = setInterval(discoverPeers, 25000);
  tsTimer = setInterval(probeTailscale, 8000);
}

init();
