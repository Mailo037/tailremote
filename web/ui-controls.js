const SVG_NS = 'http://www.w3.org/2000/svg';

function svgShapes(shapes, size = 16) {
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

const CONTEXT_ICONS = {
  'top-center': [
    ['rect', { x: '2', y: '2.5', width: '12', height: '11', rx: '2' }],
    ['rect', { x: '4.75', y: '4.5', width: '6.5', height: '2', rx: '0.8', fill: 'currentColor', stroke: 'none' }],
  ],
  'top-left': [
    ['rect', { x: '2', y: '2.5', width: '12', height: '11', rx: '2' }],
    ['rect', { x: '3.25', y: '3.75', width: '5.5', height: '2.2', rx: '0.7', fill: 'currentColor', stroke: 'none' }],
  ],
  'top-right': [
    ['rect', { x: '2', y: '2.5', width: '12', height: '11', rx: '2' }],
    ['rect', { x: '7.25', y: '3.75', width: '5.5', height: '2.2', rx: '0.7', fill: 'currentColor', stroke: 'none' }],
  ],
  'bottom-center': [
    ['rect', { x: '2', y: '2.5', width: '12', height: '11', rx: '2' }],
    ['rect', { x: '4.75', y: '9.5', width: '6.5', height: '2', rx: '0.8', fill: 'currentColor', stroke: 'none' }],
  ],
  'bottom-left': [
    ['rect', { x: '2', y: '2.5', width: '12', height: '11', rx: '2' }],
    ['rect', { x: '3.25', y: '10.05', width: '5.5', height: '2.2', rx: '0.7', fill: 'currentColor', stroke: 'none' }],
  ],
  'bottom-right': [
    ['rect', { x: '2', y: '2.5', width: '12', height: '11', rx: '2' }],
    ['rect', { x: '7.25', y: '10.05', width: '5.5', height: '2.2', rx: '0.7', fill: 'currentColor', stroke: 'none' }],
  ],
  pin: [
    ['path', { d: 'M5.5 2.75h5l-.75 4 1.75 2H4.5l1.75-2-.75-4Z', class: 'iconFill' }],
    ['path', { d: 'M8 8.75v4.5' }],
  ],
  display: [
    ['rect', { x: '1.75', y: '2.5', width: '12.5', height: '8.5', rx: '1.8', class: 'iconFill' }],
    ['path', { d: 'M5.5 13.75h5M8 11v2.75' }],
  ],
  external: [
    ['path', { d: 'M6 4.25h5.75V10M11.75 4.25 4.25 11.75' }],
  ],
  pointer: [
    ['path', { d: 'M3.25 2.75 12.9 6.5 8.9 8.4 7 12.4Z', class: 'iconFill' }],
    ['path', { d: 'm9.25 8.75 3.5 3.5' }],
  ],
  clipboard: [
    ['rect', { x: '3', y: '3', width: '10', height: '11', rx: '2', class: 'iconFill' }],
    ['path', { d: 'M6 3a1 1 0 0 1 1-1h2a1 1 0 0 1 1 1v1.25H6ZM5.75 7.75h4.5M5.75 10.5h3' }],
  ],
  file: [
    ['path', { d: 'M4.75 2h4.5L12.5 5.25v7A1.75 1.75 0 0 1 10.75 14h-6A1.75 1.75 0 0 1 3 12.25v-8.5A1.75 1.75 0 0 1 4.75 2Z', class: 'iconFill' }],
    ['path', { d: 'M9 2.25V5.5h3.25' }],
  ],
  plus: [
    ['path', { d: 'M8 3.5v9M3.5 8h9' }],
  ],
  chevron: [
    ['path', { d: 'M4.25 6.25 8 10l3.75-3.75' }],
  ],
  remove: [
    ['path', { d: 'M4 5.25h8l-.65 7.35a1.5 1.5 0 0 1-1.5 1.4H6.15a1.5 1.5 0 0 1-1.5-1.4Z', class: 'iconFill' }],
    ['path', { d: 'M2.75 5.25h10.5M6.25 5.25V3.5a1 1 0 0 1 1-1h1.5a1 1 0 0 1 1 1v1.75M6.75 8v3.25M9.25 8v3.25' }],
  ],
};

/** A plain icon in front of a panel row. */
export function rowIcon(name, css = 'rowIcon') {
  const icon = svgShapes(CONTEXT_ICONS[name], 18);
  icon.setAttribute('class', css);
  return icon;
}

function svgIcon(paths, size = 14) {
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

export function attachScrollFade(el) {
  if (!el) return () => {};
  const update = () => {
    const overflow = el.scrollHeight - el.clientHeight > 2;
    if (!overflow) {
      el.dataset.scrollFade = 'none';
      return;
    }
    const top = el.scrollTop > 2;
    const bottom = el.scrollTop + el.clientHeight < el.scrollHeight - 2;
    el.dataset.scrollFade = top && bottom ? 'both' : top ? 'top' : bottom ? 'bottom' : 'none';
  };
  el.addEventListener('scroll', update, { passive: true });
  const ro = typeof ResizeObserver === 'function' ? new ResizeObserver(update) : null;
  ro?.observe(el);
  const mo = typeof MutationObserver === 'function' ? new MutationObserver(update) : null;
  mo?.observe(el, { childList: true, subtree: true });
  requestAnimationFrame(update);
  return () => {
    el.removeEventListener('scroll', update);
    ro?.disconnect();
    mo?.disconnect();
  };
}

let activeFloatingMenu = null;

export function closeFloatingMenus() {
  if (activeFloatingMenu) {
    const close = activeFloatingMenu;
    activeFloatingMenu = null;
    close();
  }
}

export function showContextMenu({ x, y, items, anchorEl = null, onClose = null } = {}) {
  closeFloatingMenus();
  const validItems = (items || []).filter(Boolean);
  if (!validItems.length) return () => {};

  const host = document.getElementById('viewer') || document.body;
  const isSheet = window.innerWidth <= 600;
  let closed = false;

  const backdrop = document.createElement('div');
  backdrop.className = 'uiContextBackdrop uiFloatingMenu';
  if (isSheet) backdrop.dataset.sheet = 'true';

  const menu = document.createElement('div');
  menu.className = 'uiContextMenu uiFloatingMenu';
  menu.setAttribute('role', 'menu');
  if (isSheet) menu.dataset.sheet = 'true';

  const buttons = [];
  const finish = () => {
    if (closed) return;
    closed = true;
    if (activeFloatingMenu === finish) activeFloatingMenu = null;
    document.removeEventListener('keydown', onKeyDown, true);
    window.removeEventListener('resize', finish);
    menu.classList.remove('open');
    backdrop.classList.remove('open');
    setTimeout(() => {
      menu.remove();
      backdrop.remove();
    }, 170);
    onClose?.();
  };

  for (const item of validItems) {
    if (item.separator) {
      const gap = document.createElement('div');
      gap.className = 'uiContextGap';
      gap.setAttribute('role', 'separator');
      menu.append(gap);
      continue;
    }
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'uiContextItem' + (item.danger ? ' danger' : '') + (item.active ? ' active' : '');
    btn.setAttribute('role', 'menuitem');
    if (item.disabled) btn.disabled = true;

    const main = document.createElement('span');
    main.className = 'uiContextMain';
    if (item.icon && CONTEXT_ICONS[item.icon]) {
      const iconEl = svgShapes(CONTEXT_ICONS[item.icon], 16);
      iconEl.classList.add('uiContextIcon');
      main.append(iconEl);
    }
    const label = document.createElement('span');
    label.className = 'uiContextLabel';
    label.textContent = item.label;
    main.append(label);
    btn.append(main);

    if (item.active) {
      const check = svgIcon(['M3.5 8.5 6.5 11.5 12.5 5'], 14);
      check.classList.add('uiContextCheck');
      btn.append(check);
    }

    btn.onclick = (e) => {
      e.stopPropagation();
      finish();
      item.onSelect?.();
    };
    buttons.push(btn);
    menu.append(btn);
  }

  backdrop.addEventListener('pointerdown', (e) => {
    if (e.target === backdrop) {
      e.preventDefault();
      e.stopPropagation();
      finish();
    }
  });
  backdrop.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    finish();
  });
  menu.addEventListener('contextmenu', (e) => e.preventDefault());

  const onKeyDown = (e) => {
    if (e.key === 'Escape') {
      e.preventDefault();
      e.stopPropagation();
      finish();
      return;
    }
    const enabled = buttons.filter((b) => !b.disabled);
    if (!enabled.length) return;
    const idx = enabled.indexOf(document.activeElement);
    if (e.key === 'ArrowDown') {
      e.preventDefault();
      enabled[(idx + 1) % enabled.length].focus();
    } else if (e.key === 'ArrowUp') {
      e.preventDefault();
      enabled[(idx - 1 + enabled.length) % enabled.length].focus();
    }
  };

  backdrop.append(menu);
  host.append(backdrop);

  if (!isSheet) {
    const vw = window.innerWidth;
    const vh = window.innerHeight;
    const rect = menu.getBoundingClientRect();
    let left = Number.isFinite(x) ? x : (anchorEl ? anchorEl.getBoundingClientRect().left : vw / 2);
    let top = Number.isFinite(y) ? y : (anchorEl ? anchorEl.getBoundingClientRect().bottom + 6 : vh / 2);
    if (left + rect.width > vw - 12) left = Math.max(12, vw - rect.width - 12);
    if (top + rect.height > vh - 12) {
      const aRect = anchorEl?.getBoundingClientRect?.();
      const anchorTop = aRect && y >= aRect.top && y <= aRect.bottom ? aRect.top : top;
      top = Math.max(12, Math.min(anchorTop - rect.height - 8, vh - rect.height - 12));
    }
    menu.style.left = Math.round(Math.max(12, left)) + 'px';
    menu.style.top = Math.round(Math.max(12, top)) + 'px';
  }

  document.addEventListener('keydown', onKeyDown, true);
  window.addEventListener('resize', finish);
  activeFloatingMenu = finish;
  requestAnimationFrame(() => {
    if (!closed) {
      backdrop.classList.add('open');
      menu.classList.add('open');
    }
  });
  return finish;
}

export function attachContextMenu(target, getItems, { shouldIgnore = null } = {}) {
  if (!target) return () => {};
  let pressTimer = 0;
  let pressStart = null;
  let suppressClick = false;

  const clearPress = () => {
    if (pressTimer) {
      clearTimeout(pressTimer);
      pressTimer = 0;
    }
    pressStart = null;
  };

  const openAt = (x, y, event) => {
    if (shouldIgnore?.(event)) return;
    const items = getItems(event);
    if (!items || !items.length) return;
    event?.preventDefault?.();
    event?.stopPropagation?.();
    showContextMenu({ x, y, items, anchorEl: target });
  };

  const onContextMenu = (e) => {
    openAt(e.clientX, e.clientY, e);
  };

  const onPointerDown = (e) => {
    if (e.pointerType !== 'touch' && e.pointerType !== 'pen') return;
    if (shouldIgnore?.(e)) return;
    clearPress();
    pressStart = { id: e.pointerId, x: e.clientX, y: e.clientY };
    pressTimer = setTimeout(() => {
      pressTimer = 0;
      if (!pressStart) return;
      const { x, y } = pressStart;
      pressStart = null;
      suppressClick = true;
      setTimeout(() => { suppressClick = false; }, 400);
      navigator.vibrate?.(10);
      openAt(x, y, e);
    }, 460);
  };

  const onPointerMove = (e) => {
    if (!pressStart || e.pointerId !== pressStart.id) return;
    if (Math.hypot(e.clientX - pressStart.x, e.clientY - pressStart.y) > 10) clearPress();
  };

  const onPointerEnd = (e) => {
    if (pressStart && e.pointerId === pressStart.id) clearPress();
  };

  const onClickCapture = (e) => {
    if (suppressClick) {
      e.preventDefault();
      e.stopPropagation();
      suppressClick = false;
    }
  };

  target.addEventListener('contextmenu', onContextMenu);
  target.addEventListener('pointerdown', onPointerDown);
  target.addEventListener('pointermove', onPointerMove);
  target.addEventListener('pointerup', onPointerEnd);
  target.addEventListener('pointercancel', onPointerEnd);
  target.addEventListener('click', onClickCapture, true);

  return () => {
    clearPress();
    target.removeEventListener('contextmenu', onContextMenu);
    target.removeEventListener('pointerdown', onPointerDown);
    target.removeEventListener('pointermove', onPointerMove);
    target.removeEventListener('pointerup', onPointerEnd);
    target.removeEventListener('pointercancel', onPointerEnd);
    target.removeEventListener('click', onClickCapture, true);
  };
}

export function enhanceSelect(selectEl) {
  if (!selectEl || selectEl.dataset.enhanced === 'true') return null;
  selectEl.dataset.enhanced = 'true';

  const wrap = document.createElement('div');
  wrap.className = 'customSelect';
  selectEl.classList.add('nativeSelectHidden');
  selectEl.tabIndex = -1;

  const trigger = document.createElement('button');
  trigger.type = 'button';
  trigger.className = 'customSelectTrigger';
  trigger.setAttribute('aria-haspopup', 'listbox');
  trigger.setAttribute('aria-expanded', 'false');
  const labelSpan = document.createElement('span');
  labelSpan.className = 'customSelectLabel';
  const chevron = svgIcon(['M4 6.25 8 10 12 6.25'], 13);
  chevron.classList.add('customSelectChevron');
  trigger.append(labelSpan, chevron);

  if (selectEl.parentNode) {
    selectEl.parentNode.insertBefore(wrap, selectEl);
  }
  wrap.append(selectEl, trigger);

  let openCloseFn = null;

  const isDisabled = () => selectEl.disabled || Boolean(selectEl.closest('fieldset:disabled'));

  const sync = () => {
    const selected = selectEl.selectedOptions?.[0] || selectEl.options?.[selectEl.selectedIndex] || selectEl.options?.[0];
    labelSpan.textContent = selected ? selected.textContent : '';
    const aria = selectEl.getAttribute('aria-label');
    if (aria) trigger.setAttribute('aria-label', aria);
    trigger.disabled = isDisabled();
  };

  const closeMenu = () => {
    if (openCloseFn) {
      const fn = openCloseFn;
      openCloseFn = null;
      fn();
    }
  };

  const openMenu = () => {
    if (isDisabled()) return;
    if (openCloseFn) {
      closeMenu();
      return;
    }
    closeFloatingMenus();

    const host = document.getElementById('viewer') || document.body;
    const menu = document.createElement('div');
    menu.className = 'customSelectMenu uiFloatingMenu';
    menu.setAttribute('role', 'listbox');
    const aria = selectEl.getAttribute('aria-label');
    if (aria) menu.setAttribute('aria-label', aria);

    const optButtons = [];
    let closed = false;
    let detachFade = () => {};

    const finish = () => {
      if (closed) return;
      closed = true;
      if (activeFloatingMenu === finish) activeFloatingMenu = null;
      if (openCloseFn === finish) openCloseFn = null;
      trigger.setAttribute('aria-expanded', 'false');
      document.removeEventListener('pointerdown', onDocPointerDown, true);
      document.removeEventListener('keydown', onKeyDown, true);
      window.removeEventListener('resize', finish);
      detachFade();
      menu.classList.remove('open');
      setTimeout(() => menu.remove(), 170);
    };

    const options = Array.from(selectEl.options || []);
    for (let i = 0; i < options.length; i++) {
      const opt = options[i];
      const selected = i === selectEl.selectedIndex;
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'customSelectOption' + (selected ? ' active' : '');
      btn.setAttribute('role', 'option');
      btn.setAttribute('aria-selected', String(selected));
      btn.disabled = opt.disabled;

      const text = document.createElement('span');
      text.className = 'customSelectOptionText';
      text.textContent = opt.textContent;
      btn.append(text);

      if (selected) {
        const check = svgIcon(['M3.5 8.5 6.5 11.5 12.5 5'], 14);
        check.classList.add('customSelectCheck');
        btn.append(check);
      }

      btn.onclick = (e) => {
        e.stopPropagation();
        const changed = selectEl.selectedIndex !== i;
        selectEl.selectedIndex = i;
        sync();
        finish();
        if (changed) {
          selectEl.dispatchEvent(new Event('change', { bubbles: true }));
        }
        trigger.focus({ preventScroll: true });
      };
      optButtons.push(btn);
      menu.append(btn);
    }

    host.append(menu);
    const tRect = trigger.getBoundingClientRect();
    const vw = window.innerWidth;
    const vh = window.innerHeight;
    const width = Math.max(tRect.width, 168);
    const spaceBelow = vh - tRect.bottom - 14;
    const spaceAbove = tRect.top - 14;
    const openUp = spaceBelow < 180 && spaceAbove > spaceBelow;
    const maxH = Math.max(120, Math.min(260, Math.floor(openUp ? spaceAbove : spaceBelow)));
    menu.style.minWidth = Math.round(width) + 'px';
    menu.style.maxHeight = maxH + 'px';

    const mRect = menu.getBoundingClientRect();
    let left = tRect.right - mRect.width;
    if (left < 12) left = Math.min(tRect.left, vw - mRect.width - 12);
    left = Math.max(12, Math.min(left, vw - mRect.width - 12));
    menu.style.left = Math.round(left) + 'px';
    if (openUp) {
      menu.style.bottom = Math.round(vh - tRect.top + 6) + 'px';
      menu.dataset.origin = 'bottom';
    } else {
      menu.style.top = Math.round(tRect.bottom + 6) + 'px';
      menu.dataset.origin = 'top';
    }

    detachFade = attachScrollFade(menu);
    trigger.setAttribute('aria-expanded', 'true');

    const onDocPointerDown = (e) => {
      if (menu.contains(e.target) || trigger.contains(e.target)) return;
      finish();
    };
    const onKeyDown = (e) => {
      if (e.key === 'Escape') {
        e.preventDefault();
        e.stopPropagation();
        finish();
        trigger.focus({ preventScroll: true });
        return;
      }
      const enabled = optButtons.filter((b) => !b.disabled);
      if (!enabled.length) return;
      const idx = enabled.indexOf(document.activeElement);
      if (e.key === 'ArrowDown') {
        e.preventDefault();
        enabled[(idx + 1) % enabled.length].focus();
      } else if (e.key === 'ArrowUp') {
        e.preventDefault();
        enabled[(idx - 1 + enabled.length) % enabled.length].focus();
      }
    };

    document.addEventListener('pointerdown', onDocPointerDown, true);
    document.addEventListener('keydown', onKeyDown, true);
    window.addEventListener('resize', finish);
    openCloseFn = finish;
    activeFloatingMenu = finish;

    requestAnimationFrame(() => {
      if (closed) return;
      menu.classList.add('open');
      const activeBtn = optButtons[selectEl.selectedIndex];
      activeBtn?.scrollIntoView?.({ block: 'nearest' });
    });
  };

  trigger.onclick = (e) => {
    e.preventDefault();
    e.stopPropagation();
    openMenu();
  };

  selectEl.addEventListener('change', sync);
  const mo = typeof MutationObserver === 'function' ? new MutationObserver(sync) : null;
  mo?.observe(selectEl, { childList: true, subtree: true, attributes: true, characterData: true });
  const fieldset = selectEl.closest('fieldset');
  const fmo = fieldset && typeof MutationObserver === 'function' ? new MutationObserver(sync) : null;
  fmo?.observe(fieldset, { attributes: true, attributeFilter: ['disabled'] });

  sync();

  return {
    wrap,
    trigger,
    sync,
    destroy() {
      closeMenu();
      mo?.disconnect();
      fmo?.disconnect();
      selectEl.removeEventListener('change', sync);
    },
  };
}
