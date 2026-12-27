import { localizeError, localizeUnexpectedResponse, t } from './i18n.js';

const CLIENT_ID_KEY = 'tailremote.clientId';
const CLIENT_ID_RE = /^[a-zA-Z0-9_-]{8,64}$/;
let cachedClientId = '';

function generateClientId() {
  const c = globalThis.crypto;
  if (c?.randomUUID) return c.randomUUID();
  if (c?.getRandomValues) {
    const bytes = new Uint8Array(16);
    c.getRandomValues(bytes);
    return Array.from(bytes, (b) => b.toString(16).padStart(2, '0')).join('');
  }
  return `${Date.now().toString(16)}-${Math.random().toString(16).slice(2, 14)}`;
}

export function getClientId(storage) {
  let store = null;
  try {
    store = storage ?? (typeof localStorage !== 'undefined' ? localStorage : null);
  } catch {}
  if (store) {
    try {
      const existing = store.getItem(CLIENT_ID_KEY)?.trim() || '';
      if (CLIENT_ID_RE.test(existing)) {
        if (!storage) cachedClientId = existing;
        return existing;
      }
    } catch {}
  }
  if (!storage && cachedClientId) return cachedClientId;
  const id = generateClientId();
  if (!storage) cachedClientId = id;
  if (store) {
    try {
      store.setItem(CLIENT_ID_KEY, id);
    } catch {}
  }
  return id;
}

/**
 * A computer without Tailscale is reached through another one: the page is `/via/<id>/...` there, and
 * its requests go to `/api/via/<id>/...`. Returns the id, or an empty string.
 */
export function relayId(pathname) {
  return /^\/via\/([0-9a-f]{16})(?:\/|$)/.exec(pathname)?.[1] || '';
}

const via = typeof location === 'undefined' ? '' : relayId(location.pathname || '');

/** The address of a request, given as `/api/...`. */
export function apiPath(path, id = via) {
  return id ? '/api/via/' + id + path.slice('/api'.length) : path;
}

/** The address of a page of the viewer, given as `/` or `/display/...`. */
export function pagePath(path, id = via) {
  return id ? '/via/' + id + path : path;
}

/** Which page this is, without the way to it. */
export function currentPage(pathname = location.pathname) {
  const id = relayId(pathname);
  return id ? pathname.slice('/via/'.length + id.length) || '/' : pathname;
}

export const isRelayed = Boolean(via);

function randomKey() {
  const bytes = crypto.getRandomValues(new Uint8Array(16));
  return Array.from(bytes, (b) => b.toString(16).padStart(2, '0')).join('');
}

// One random key per page. Never persist it with the device preferences.
let viewerKey = '';
// The computer in between knows this page by a key of its own.
let relayKey = '';
export function viewerHeaders() {
  if (!via) return viewerKey ? { 'X-TailRemote-Viewer': viewerKey } : {};
  return {
    ...(relayKey ? { 'X-TailRemote-Viewer': relayKey } : {}),
    ...(viewerKey ? { 'X-TailRemote-Via': viewerKey } : {}),
  };
}

export function prepareDownload() {
  if (!viewerKey) return;
  const secure = location.protocol === 'https:' ? '; Secure' : '';
  const rest = '; Path=' + apiPath('/api/files/download') + '; SameSite=Strict; Max-Age=15' + secure;
  document.cookie = 'tr_download=' + (via ? relayKey : viewerKey) + rest;
  if (via) document.cookie = 'tr_via_download=' + viewerKey + rest;
}

/** Asks the computer in between to let this page through. Only full control there is enough. */
export async function openRelay(onWaiting = () => {}, stillCurrent = () => true) {
  relayKey = randomKey();
  const ask = async (method) => {
    const response = await fetch('/api/access/request', { method, cache: 'no-store', headers: { 'X-TailRemote-Viewer': relayKey } });
    return response.ok ? response.json() : { role: 'denied' };
  };
  let result = await ask('POST');
  while (stillCurrent() && result.role === 'ask') {
    onWaiting(result.id % 10000);
    await new Promise((resolve) => setTimeout(resolve, 1500));
    if (!stillCurrent()) return false;
    result = await ask('GET');
  }
  return result.role === 'control';
}

export async function requestAccess(onWaiting, stillCurrent) {
  viewerKey = randomKey();
  let result = await api('/api/access/request', 'POST');
  while (stillCurrent() && result.role === 'ask') {
    onWaiting(result.id % 10000);
    await new Promise((resolve) => setTimeout(resolve, 1500));
    if (!stillCurrent()) return null;
    result = await api('/api/access/request');
  }
  return result.role;
}

export async function api(path, method = 'GET', body, { signal } = {}) {
  if (method === 'GET' && path === '/api/status' && body === undefined && window.__trInitialStatus) {
    const initial = window.__trInitialStatus;
    window.__trInitialStatus = null;
    return initial;
  }
  let response;
  let text;
  try {
    if (method === 'GET' && path === '/api/status' && body === undefined && window.__trStatusFetch) {
      const prefetched = window.__trStatusFetch;
      window.__trStatusFetch = null;
      response = await prefetched;
    } else {
      const send = () => fetch(apiPath(path), {
        method,
        cache: 'no-store',
        headers: body === undefined ? viewerHeaders() : { ...viewerHeaders(), 'Content-Type': 'application/json' },
        body: body === undefined ? undefined : JSON.stringify(body),
        signal,
      });
      response = await send();
      // The computer in between forgets a page that is quiet for a while, for example at the passcode.
      if (via && response.status === 403 && !response.headers.get('X-TailRemote-Relayed') && await openRelay()) response = await send();
    }
    text = await response.text();
  } catch (err) {
    if (err instanceof TypeError) {
      const error = new Error(t('conn.lost'));
      error.detail = err.message || String(err);
      error.cause = err;
      throw error;
    }
    throw err;
  }
  let data;
  try {
    data = text ? JSON.parse(text) : {};
  } catch {
    const error = new Error(localizeUnexpectedResponse(response.status));
    error.status = response.status;
    error.detail = `Unexpected response (HTTP ${response.status})`;
    throw error;
  }
  if (!response.ok) {
    const rawError = typeof data.error === 'string' ? data.error.trim() : '';
    const error = new Error(localizeError(rawError, data.code, response.status));
    error.status = response.status;
    error.code = data.code;
    error.authRequired = Boolean(data.authRequired);
    error.detail = rawError || `HTTP ${response.status}`;
    throw error;
  }
  return data;
}
