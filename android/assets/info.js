import { isNewerVersion } from './updates.js';

// The status of a PC in one word and colour, and the Info screen with its memory, storage and Tailscale.

// `tailscale serve --bg`, which the host uses to share the PC, came with this version.
const FIRST_TAILSCALE = '1.52.0';
const TAILSCALE_UPDATE_MS = 5 * 60 * 1000;
const TAILSCALE_POLL_MS = 5000;

/** `{ key, tone }`: `on` and `busy` are blue, `off` is red, nothing is grey. */
export function hostStatus(state, { power = '', updating = false, needsTailscale = false } = {}) {
  if (power) return { key: 'power.running.' + power, tone: 'busy' };
  if (updating) return { key: 'update.installing', tone: 'busy' };
  if (state?.state === 'online') return { key: 'status.online', tone: 'on' };
  if (needsTailscale) return { key: 'status.needsTailscale', tone: '' };
  if (state?.state === 'checking') return { key: 'status.checking', tone: 'busy' };
  return { key: 'status.offline', tone: 'off' };
}

export function formatBytes(bytes, lang) {
  const units = ['MB', 'GB', 'TB'];
  let value = Math.max(0, Number(bytes) || 0) / 1024 ** 2;
  let unit = 0;
  while (value >= 1000 && unit < units.length - 1) {
    value /= 1024;
    unit += 1;
  }
  const number = new Intl.NumberFormat(lang, { maximumFractionDigits: unit && value < 100 ? 1 : 0 });
  return `${number.format(value)} ${units[unit]}`;
}

/** The two largest units of a duration as `[key, vars]` for the dictionary. */
export function uptimeText(seconds) {
  const minutes = Math.floor(Math.max(0, seconds) / 60);
  const hours = Math.floor(minutes / 60);
  if (hours >= 24) return ['info.days', { d: Math.floor(hours / 24), h: hours % 24 }];
  if (hours) return ['info.hours', { h: hours, m: minutes % 60 }];
  return ['info.minutes', { m: minutes }];
}

/** "5 minutes ago" in the given language. Older than a week: the date. */
export function timeAgo(then, now, lang) {
  const seconds = Math.max(0, Math.round((now - then) / 1000));
  if (seconds >= 7 * 86400) return new Date(then).toLocaleDateString(lang, { dateStyle: 'medium' });
  const relative = new Intl.RelativeTimeFormat(lang, { numeric: 'auto' });
  if (seconds < 60) return relative.format(0, 'second');
  if (seconds < 3600) return relative.format(-Math.floor(seconds / 60), 'minute');
  if (seconds < 86400) return relative.format(-Math.floor(seconds / 3600), 'hour');
  return relative.format(-Math.floor(seconds / 86400), 'day');
}

/** Parts of the memory or a drive: `{ total, free, used }` with `used` from 0 to 100, or null. */
export function usage(part) {
  const total = Number(part?.total);
  const free = Number(part?.free);
  if (!(total > 0) || !(free >= 0)) return null;
  return { total, free, used: Math.round((1 - Math.min(free, total) / total) * 100) };
}

const TAILSCALE_STATES = {
  on: { key: 'ts.on', tone: 'on' },
  starting: { key: 'info.tsStarting', tone: 'busy' },
  off: { key: 'ts.off', tone: 'off' },
  signin: { key: 'info.tsSignIn', tone: 'off' },
  missing: { key: 'ts.missing', tone: 'off' },
};

/**
 * What the Info screen says about Tailscale on a PC: `chip` is its state, `text` whether its version
 * is enough. `button` tells if the PC can update it.
 */
export function tailscaleView(tailscale, updating = false) {
  const ver = tailscale?.version || '';
  const latest = tailscale?.latest || '';
  const chip = TAILSCALE_STATES[tailscale?.state] || null;
  if (updating || tailscale?.updating) {
    return { chip: { key: 'info.tsUpdatingChip', tone: 'busy' }, text: { key: 'info.tsUpdating' }, button: false, note: '' };
  }
  if (!ver) return { chip, text: null, button: false, note: '' };
  const newer = isNewerVersion(latest, ver);
  const required = isNewerVersion(FIRST_TAILSCALE, ver);
  const button = Boolean(tailscale.canUpdate) && (newer || required);
  const note = (newer || required) && !tailscale.canUpdate ? 'info.tsByHand' : '';
  let text = { key: latest ? 'info.tsCurrent' : 'info.tsEnough', vars: { ver } };
  if (newer) text = { key: 'info.tsAvailable', vars: { ver, next: latest } };
  if (required) text = { key: 'info.tsRequired', vars: { ver, min: FIRST_TAILSCALE.replace(/\.0$/, '') }, error: true };
  return { chip, text, button, note };
}

/** True when the PC runs a TailRemote that does not know the question for this information. */
export function isTooOld(res) {
  return res?.status === 404 || (res?.status === 400 && res.code === 'invalid');
}

export function createInfoScreen({
  t, $, native, language, getHost, getStatus, statusOf, hostLabel, hostAddress, errorText, createAction, showToast, element,
}) {
  let hostId = '';
  const answers = new Map(); // host id -> the last answer
  const loading = new Set();
  const updates = new Map(); // Tailscale updates: host id -> { from, until, timer }
  const switching = new Set(); // hosts that turn Stay awake on or off right now
  let waiting = [];

  function load(id = hostId) {
    const host = getHost(id);
    if (!host || !native?.hostInfo || loading.has(id)) return;
    loading.add(id);
    native.hostInfo(id, host.url);
  }

  function row(label, value) {
    const el = element('div', 'infoRow');
    const right = element('span', 'infoValue');
    right.append(value);
    el.append(element('span', 'infoLabel', label), right);
    return el;
  }

  function meter(label, value, percent, sub = '') {
    const el = element('div', 'infoMeter');
    const head = element('div', 'infoRow');
    head.append(element('span', 'infoLabel', label), element('span', 'infoValue', value));
    const track = element('div', 'progressTrack');
    const fill = element('div', 'progressFill' + (percent >= 90 ? ' isFull' : ''));
    fill.style.width = `${percent}%`;
    track.append(fill);
    el.append(head, track);
    if (sub) el.append(element('span', 'rowSub', sub));
    return el;
  }

  function chip({ key, tone }) {
    return element('span', `stateText ${tone}`, t(key));
  }

  function overview(host, status, info) {
    const lang = language();
    const now = Date.now();
    const rows = [row(t('info.status'), chip(statusOf(host)))];
    rows.push(row(t('info.lastConnected'), host.lastConnectedAt ? timeAgo(host.lastConnectedAt, now, lang) : t('info.never')));
    if (status?.state !== 'online' && host.lastSeenAt) rows.push(row(t('info.lastSeen'), timeAgo(host.lastSeenAt, now, lang)));
    if (info?.uptime) rows.push(row(t('info.uptime'), t(...uptimeText(info.uptime))));
    if (info?.os) rows.push(row(t('info.system'), info.os));
    const version = status?.version || host.version;
    if (version) rows.push(row('TailRemote', `v${version}`));
    rows.push(row(t('field.address'), hostAddress(host.url)));
    return rows;
  }

  function resources(info) {
    const lang = language();
    const rows = [];
    if (typeof info.cpu?.load === 'number') {
      const percent = Math.round(info.cpu.load * 100);
      rows.push(meter(t('info.cpu'), `${percent} %`, percent, info.cpu.name));
    }
    const free = (label, part) => {
      const use = usage(part);
      if (use) rows.push(meter(label, t('info.free', { free: formatBytes(use.free, lang), total: formatBytes(use.total, lang) }), use.used));
    };
    free(t('info.memory'), info.memory);
    for (const disk of Array.isArray(info.disks) ? info.disks : []) free(t('info.storage', { name: disk.name }), disk);
    if (info.battery) {
      const { percent, charging } = info.battery;
      rows.push(row(t('info.battery'), t(charging ? 'info.charging' : 'info.percent', { pct: percent })));
    }
    return rows;
  }

  function renderTailscale(tailscale) {
    $('infoTailscale').hidden = !tailscale?.state;
    if (!tailscale?.state) return;
    const view = tailscaleView(tailscale, updates.has(hostId));
    $('infoTsChip').hidden = !view.chip;
    if (view.chip) {
      $('infoTsChip').className = `stateText ${view.chip.tone}`;
      $('infoTsChip').textContent = t(view.chip.key);
    }
    $('infoTsSub').hidden = !view.text;
    $('infoTsSub').textContent = view.text ? t(view.text.key, view.text.vars) : '';
    $('infoTsSub').classList.toggle('isError', Boolean(view.text?.error));
    $('infoTsNote').hidden = !view.note && !view.button;
    $('infoTsNote').textContent = t(view.note || 'info.tsUpdateNote');
    $('infoTsActions').hidden = !view.button;
  }

  function render() {
    const host = getHost(hostId);
    if (!host) return;
    const name = hostLabel(host);
    const status = getStatus(host);
    const online = status?.state === 'online';
    const answer = answers.get(hostId);
    // What a PC said before it went off is no longer true.
    const info = online && answer?.ok ? answer.info : null;
    $('infoTitle').textContent = name;
    $('infoMoreBtn').setAttribute('aria-label', t('action.more', { name }));
    $('infoOverview').replaceChildren(...overview(host, status, info));
    const action = createAction(host);
    $('infoActions').replaceChildren(...(action ? [action] : []));
    $('infoActions').hidden = !action;
    $('infoResources').hidden = !info;
    if (info) $('infoResourceList').replaceChildren(...resources(info));
    // Only PCs that can do it report it.
    $('infoPower').hidden = typeof info?.awake !== 'boolean';
    $('infoAwakeToggle').setAttribute('aria-checked', String(Boolean(info?.awake)));
    $('infoAwakeToggle').disabled = switching.has(hostId);
    renderTailscale(updates.has(hostId) ? { ...answer?.info?.tailscale, state: 'starting' } : info?.tailscale);

    let note = '';
    let failed = false;
    if (online && !info) {
      failed = Boolean(answer);
      if (!answer) note = t('info.loading');
      else note = isTooOld(answer) ? t('prompts.old', { name }) : errorText(answer, name);
    }
    $('infoNote').hidden = !note;
    $('infoNote').textContent = note;
    $('infoNote').classList.toggle('isError', failed);
    if (online && !answer) load();
  }

  function finishUpdate(id, message, kind) {
    clearTimeout(updates.get(id)?.timer);
    updates.delete(id);
    showToast(message, kind, 6000);
  }

  /** Tailscale restarts for its update, so a PC that does not answer is normal for a while. */
  function followUpdate(id, res) {
    const run = updates.get(id);
    const host = getHost(id);
    if (!run?.sent) return;
    if (!host) return updates.delete(id);
    const name = hostLabel(host);
    const tailscale = res.ok ? res.info?.tailscale : null;
    if (tailscale?.version && tailscale.version !== run.from) {
      finishUpdate(id, t('info.tsDone', { name, ver: tailscale.version }), 'busy');
    } else if (tailscale?.updateFailed) {
      finishUpdate(id, t('info.tsFailed', { name }), 'error');
    } else if (Date.now() > run.until) {
      finishUpdate(id, t('info.tsLate', { name }), 'error');
    } else {
      clearTimeout(run.timer);
      run.timer = setTimeout(() => load(id), TAILSCALE_POLL_MS);
    }
  }

  function updateTailscale() {
    const host = getHost(hostId);
    const from = answers.get(hostId)?.info?.tailscale?.version;
    if (!host || !from || updates.has(hostId) || !native?.updateTailscale) return;
    updates.set(hostId, { from, until: Date.now() + TAILSCALE_UPDATE_MS, sent: false, timer: 0 });
    native.updateTailscale(hostId, host.url);
    render();
  }

  function switchAwake() {
    const host = getHost(hostId);
    const info = answers.get(hostId)?.info;
    if (!host || !info || switching.has(hostId) || !native?.keepAwake) return;
    switching.add(hostId);
    info.awake = !info.awake;
    native.keepAwake(hostId, host.url, info.awake);
    render();
  }

  window.__onKeepAwake = (rawJson) => {
    try {
      const res = JSON.parse(rawJson);
      switching.delete(res.host);
      const host = getHost(res.host);
      const info = answers.get(res.host)?.info;
      if (!res.ok && host) {
        if (info) info.awake = !res.on;
        showToast(errorText(res, hostLabel(host)), 'error', 6000);
      }
    } catch {}
    render();
  };

  window.__onHostInfo = (rawJson) => {
    try {
      const res = JSON.parse(rawJson);
      loading.delete(res.host);
      // During the update an answer that got lost must not replace the last good one.
      if (res.ok || !updates.has(res.host)) answers.set(res.host, res);
      followUpdate(res.host, res);
    } catch {
      loading.clear();
    }
    for (const done of waiting) done();
    waiting = [];
    render();
  };

  window.__onTailscaleUpdate = (rawJson) => {
    try {
      const res = JSON.parse(rawJson);
      const run = updates.get(res.host);
      const host = getHost(res.host);
      if (!run || !host) return;
      if (res.status && !res.ok || res.code) {
        const name = hostLabel(host);
        finishUpdate(res.host, isTooOld(res) ? t('prompts.old', { name }) : errorText(res, name), 'error');
      } else {
        // No answer at all: the update may already have cut the connection.
        run.sent = true;
        followUpdate(res.host, { ok: false });
      }
    } catch {}
    render();
  };

  return {
    render,
    hostId: () => hostId,
    open(id) {
      hostId = id;
      render();
      load();
    },
    /** The PC went on or off, so its last answer is old. */
    forget(id) {
      if (!updates.has(id)) answers.delete(id);
    },
    /** Resolves with the next answer. */
    refresh() {
      if (!native?.hostInfo || getStatus(getHost(hostId))?.state !== 'online') return Promise.resolve();
      const answered = new Promise((resolve) => { waiting.push(resolve); });
      load();
      return answered;
    },
    start() {
      $('infoTsUpdate').onclick = updateTailscale;
      $('infoAwakeToggle').onclick = switchAwake;
    },
  };
}
