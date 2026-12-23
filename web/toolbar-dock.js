import { t } from './i18n.js';
import { attachContextMenu } from './ui-controls.js';

export const TOOLBAR_POS_KEY = 'tailremote.toolbarPos';

export const DOCK_POSITIONS = [
  'top-center',
  'top-left',
  'top-right',
  'bottom-center',
  'bottom-left',
  'bottom-right',
  'free',
];

const FLOAT_MARGIN = 16;
const FREE_MARGIN = 12;
const CORNER_SNAP_X = 88;
const CORNER_SNAP_Y = 72;
const CENTER_SNAP_X = 88;
const EDGE_SNAP_Y = 64;

function clamp(v, lo, hi) {
  return Math.max(lo, Math.min(hi, v));
}

export function resolveDockSnap(rect, viewport) {
  const vw = Math.max(1, Number(viewport?.width) || 1);
  const vh = Math.max(1, Number(viewport?.height) || 1);
  const w = Math.max(0, Number(rect?.width) || 0);
  const h = Math.max(0, Number(rect?.height) || 0);
  const left = clamp(Number(rect?.left) || 0, 0, Math.max(0, vw - w));
  const top = clamp(Number(rect?.top) || 0, 0, Math.max(0, vh - h));
  const distRight = Math.max(0, vw - (left + w));
  const distBottom = Math.max(0, vh - (top + h));
  const centerX = left + w / 2;
  const distCenterX = Math.abs(centerX - vw / 2);

  // On narrow screens where the toolbar nearly spans the viewport, snap cleanly to top or bottom center.
  if (vw - w <= 48) {
    return { dock: top + h / 2 <= vh / 2 ? 'top-center' : 'bottom-center' };
  }

  const nearTop = top <= CORNER_SNAP_Y;
  const nearBottom = distBottom <= CORNER_SNAP_Y;
  const nearLeft = left <= CORNER_SNAP_X;
  const nearRight = distRight <= CORNER_SNAP_X;

  if (nearTop && nearLeft) return { dock: 'top-left' };
  if (nearTop && nearRight) return { dock: 'top-right' };
  if (nearBottom && nearLeft) return { dock: 'bottom-left' };
  if (nearBottom && nearRight) return { dock: 'bottom-right' };

  if (top <= EDGE_SNAP_Y && distCenterX <= CENTER_SNAP_X) return { dock: 'top-center' };
  if (distBottom <= EDGE_SNAP_Y && distCenterX <= CENTER_SNAP_X) return { dock: 'bottom-center' };

  const travelX = Math.max(0, vw - w - FREE_MARGIN * 2);
  const travelY = Math.max(0, vh - h - FREE_MARGIN * 2);
  const clampedX = clamp(left, FREE_MARGIN, Math.max(FREE_MARGIN, vw - w - FREE_MARGIN));
  const clampedY = clamp(top, FREE_MARGIN, Math.max(FREE_MARGIN, vh - h - FREE_MARGIN));
  return {
    dock: 'free',
    rx: travelX > 0 ? Number(((clampedX - FREE_MARGIN) / travelX).toFixed(4)) : 0.5,
    ry: travelY > 0 ? Number(((clampedY - FREE_MARGIN) / travelY).toFixed(4)) : 0,
  };
}

export function computeDockRect(pos, barSize, viewport) {
  const vw = Math.max(1, Number(viewport?.width) || 1);
  const vh = Math.max(1, Number(viewport?.height) || 1);
  const w = Math.min(vw, Math.max(0, Number(barSize?.width) || 0));
  const h = Math.min(vh, Math.max(0, Number(barSize?.height) || 0));
  const dock = pos?.dock || 'top-center';

  switch (dock) {
    case 'top-left':
      return { left: 0, top: 0, width: w, height: h };
    case 'top-right':
      return { left: Math.max(0, vw - w), top: 0, width: w, height: h };
    case 'bottom-left':
      return { left: 0, top: Math.max(0, vh - h), width: w, height: h };
    case 'bottom-right':
      return { left: Math.max(0, vw - w), top: Math.max(0, vh - h), width: w, height: h };
    case 'bottom-center':
      return { left: Math.max(0, (vw - w) / 2), top: Math.max(FLOAT_MARGIN, vh - h - FLOAT_MARGIN), width: w, height: h };
    case 'free': {
      const travelX = Math.max(0, vw - w - FREE_MARGIN * 2);
      const travelY = Math.max(0, vh - h - FREE_MARGIN * 2);
      const rx = clamp(Number.isFinite(pos?.rx) ? pos.rx : 0.5, 0, 1);
      const ry = clamp(Number.isFinite(pos?.ry) ? pos.ry : 0, 0, 1);
      return {
        left: FREE_MARGIN + rx * travelX,
        top: FREE_MARGIN + ry * travelY,
        width: w,
        height: h,
      };
    }
    case 'top-center':
    default:
      return { left: Math.max(0, (vw - w) / 2), top: FLOAT_MARGIN, width: w, height: h };
  }
}

export function normalizeStoredPosition(raw) {
  if (!raw || typeof raw !== 'object') return { dock: 'top-center' };
  const dock = DOCK_POSITIONS.includes(raw.dock) ? raw.dock : 'top-center';
  if (dock !== 'free') return { dock };
  return {
    dock: 'free',
    rx: clamp(Number.isFinite(raw.rx) ? raw.rx : 0.5, 0, 1),
    ry: clamp(Number.isFinite(raw.ry) ? raw.ry : 0, 0, 1),
  };
}

function loadPosition() {
  try {
    const raw = localStorage.getItem(TOOLBAR_POS_KEY);
    if (!raw) return { dock: 'top-center' };
    return normalizeStoredPosition(JSON.parse(raw));
  } catch {
    return { dock: 'top-center' };
  }
}

function savePosition(pos) {
  try {
    localStorage.setItem(TOOLBAR_POS_KEY, JSON.stringify(pos));
  } catch {}
}

export function installToolbarDock({
  viewer,
  toolbar,
  dragHandle,
  revealBar,
  panel,
  isPinned,
  togglePin,
  onDragStart,
  onDragEnd,
}) {
  let state = loadPosition();
  let dragging = false;
  let dragCtx = null;
  let suppressClick = false;

  const snapPreview = document.createElement('div');
  snapPreview.id = 'toolbarSnapPreview';
  snapPreview.setAttribute('aria-hidden', 'true');
  snapPreview.hidden = true;
  viewer.append(snapPreview);

  const getViewport = () => ({
    width: window.innerWidth || document.documentElement.clientWidth || 1,
    height: window.innerHeight || document.documentElement.clientHeight || 1,
  });

  function isBottomDocked(pos = state) {
    if (pos.dock === 'bottom-center' || pos.dock === 'bottom-left' || pos.dock === 'bottom-right') return true;
    if (pos.dock === 'free') return (pos.ry ?? 0) > 0.5;
    return false;
  }

  function syncRevealBar() {
    if (!revealBar) return;
    const bottom = isBottomDocked(state);
    if (state.dock === 'free') {
      revealBar.dataset.dock = bottom ? 'free-bottom' : 'free-top';
      const vw = getViewport().width;
      const rect = toolbar.getBoundingClientRect();
      const cx = rect.width > 0 ? rect.left + rect.width / 2 : vw * (state.rx ?? 0.5);
      revealBar.style.setProperty('--reveal-x', Math.round(clamp(cx, 48, Math.max(48, vw - 48))) + 'px');
    } else {
      revealBar.dataset.dock = state.dock;
      revealBar.style.removeProperty('--reveal-x');
    }
  }

  function applyFreeCoords() {
    if (state.dock !== 'free') {
      toolbar.style.removeProperty('--bar-x');
      toolbar.style.removeProperty('--bar-y');
      return;
    }
    const vp = getViewport();
    const rect = toolbar.getBoundingClientRect();
    const barSize = {
      width: rect.width || toolbar.offsetWidth || 320,
      height: rect.height || toolbar.offsetHeight || 52,
    };
    const next = computeDockRect(state, barSize, vp);
    toolbar.style.setProperty('--bar-x', Math.round(next.left) + 'px');
    toolbar.style.setProperty('--bar-y', Math.round(next.top) + 'px');
  }

  function applyState(nextPos, { persist = false, animateFrom = null } = {}) {
    state = normalizeStoredPosition(nextPos);
    if (persist) savePosition(state);

    toolbar.style.left = '';
    toolbar.style.top = '';
    toolbar.style.right = '';
    toolbar.style.bottom = '';
    toolbar.style.transform = '';

    toolbar.dataset.dock = state.dock;
    toolbar.dataset.edge = isBottomDocked(state) ? 'bottom' : 'top';
    viewer.dataset.toolbarDock = state.dock;

    applyFreeCoords();
    syncRevealBar();

    if (animateFrom && typeof toolbar.animate === 'function' && !matchMedia('(prefers-reduced-motion: reduce)').matches) {
      const targetRect = toolbar.getBoundingClientRect();
      const dx = animateFrom.left - targetRect.left;
      const dy = animateFrom.top - targetRect.top;
      if (Math.abs(dx) > 1 || Math.abs(dy) > 1) {
        const computed = getComputedStyle(toolbar).transform;
        const baseTransform = computed && computed !== 'none' ? computed : '';
        toolbar.animate(
          [
            { transform: `translate3d(${dx.toFixed(1)}px, ${dy.toFixed(1)}px, 0) ${baseTransform}`.trim() },
            { transform: baseTransform || 'translate3d(0, 0, 0)' },
          ],
          { duration: 240, easing: 'cubic-bezier(0.22, 1, 0.36, 1)' },
        );
      }
    }

    if (panel?.open) positionPanel();
  }

  function positionPanel() {
    if (!panel || !panel.open) return;
    const vp = getViewport();
    const tRect = toolbar.getBoundingClientRect();
    const compact = vp.width <= 720;
    const panelWidth = Math.min(400, vp.width - (compact ? 20 : 24));
    panel.style.width = Math.round(panelWidth) + 'px';

    let left;
    let cornerMode = 'floating';
    if (!compact && (state.dock === 'top-left' || state.dock === 'bottom-left')) {
      left = 0;
      cornerMode = 'left';
    } else if (!compact && (state.dock === 'top-right' || state.dock === 'bottom-right')) {
      left = Math.max(0, vp.width - panelWidth);
      cornerMode = 'right';
    } else {
      const center = tRect.left + tRect.width / 2;
      left = clamp(center - panelWidth / 2, compact ? 10 : 12, Math.max(10, vp.width - panelWidth - (compact ? 10 : 12)));
    }

    const gap = 8;
    const spaceBelow = vp.height - tRect.bottom - gap - 12;
    const spaceAbove = tRect.top - gap - 12;
    const preferAbove = isBottomDocked(state) || (spaceBelow < 240 && spaceAbove > spaceBelow);

    panel.dataset.corner = cornerMode;
    panel.style.left = Math.round(left) + 'px';
    panel.style.right = 'auto';
    panel.style.transform = 'none';

    if (preferAbove) {
      panel.dataset.origin = 'bottom';
      panel.style.top = 'auto';
      panel.style.bottom = Math.round(Math.max(12, vp.height - tRect.top + gap)) + 'px';
      panel.style.maxHeight = Math.round(Math.max(180, spaceAbove)) + 'px';
    } else {
      panel.dataset.origin = 'top';
      panel.style.bottom = 'auto';
      panel.style.top = Math.round(Math.max(12, tRect.bottom + gap)) + 'px';
      panel.style.maxHeight = Math.round(Math.max(180, spaceBelow)) + 'px';
    }
  }

  function updateSnapPreview(candidate, barSize, vp) {
    if (!candidate || candidate.dock === 'free') {
      snapPreview.classList.remove('visible');
      snapPreview.hidden = true;
      return;
    }
    const r = computeDockRect(candidate, barSize, vp);
    snapPreview.dataset.dock = candidate.dock;
    snapPreview.style.left = Math.round(r.left) + 'px';
    snapPreview.style.top = Math.round(r.top) + 'px';
    snapPreview.style.width = Math.round(r.width) + 'px';
    snapPreview.style.height = Math.round(r.height) + 'px';
    snapPreview.hidden = false;
    snapPreview.classList.add('visible');
  }

  function hideSnapPreview() {
    snapPreview.classList.remove('visible');
    snapPreview.hidden = true;
  }

  const canStartDrag = (e) => {
    if (e.button !== undefined && e.button !== 0) return false;
    if (dragHandle && (e.target === dragHandle || dragHandle.contains(e.target))) return true;
    return e.target === toolbar;
  };

  toolbar.addEventListener('pointerdown', (e) => {
    if (!canStartDrag(e)) return;
    e.stopPropagation();
    const rect = toolbar.getBoundingClientRect();
    dragCtx = {
      pointerId: e.pointerId,
      startX: e.clientX,
      startY: e.clientY,
      originLeft: rect.left,
      originTop: rect.top,
      width: rect.width,
      height: rect.height,
      moved: false,
      lastCandidate: state,
    };
    try {
      toolbar.setPointerCapture(e.pointerId);
    } catch {}
  });

  toolbar.addEventListener('pointermove', (e) => {
    if (!dragCtx || e.pointerId !== dragCtx.pointerId) return;
    const dx = e.clientX - dragCtx.startX;
    const dy = e.clientY - dragCtx.startY;
    if (!dragCtx.moved) {
      if (Math.hypot(dx, dy) < 5) return;
      dragCtx.moved = true;
      dragging = true;
      toolbar.classList.add('dragging');
      toolbar.style.right = 'auto';
      toolbar.style.bottom = 'auto';
      toolbar.style.transform = 'none';
      onDragStart?.();
    }
    e.preventDefault();
    e.stopPropagation();

    const vp = getViewport();
    const left = clamp(dragCtx.originLeft + dx, 0, Math.max(0, vp.width - dragCtx.width));
    const top = clamp(dragCtx.originTop + dy, 0, Math.max(0, vp.height - dragCtx.height));
    toolbar.style.left = Math.round(left) + 'px';
    toolbar.style.top = Math.round(top) + 'px';

    const candidate = resolveDockSnap({ left, top, width: dragCtx.width, height: dragCtx.height }, vp);
    dragCtx.lastCandidate = candidate;
    updateSnapPreview(candidate, { width: dragCtx.width, height: dragCtx.height }, vp);
  });

  const finishDrag = (e, commit) => {
    if (!dragCtx || (e && e.pointerId !== dragCtx.pointerId)) return;
    const ctx = dragCtx;
    dragCtx = null;
    if (e?.pointerId != null && toolbar.hasPointerCapture?.(e.pointerId)) {
      try {
        toolbar.releasePointerCapture(e.pointerId);
      } catch {}
    }
    hideSnapPreview();
    if (!ctx.moved) return;

    const fromRect = toolbar.getBoundingClientRect();
    dragging = false;
    toolbar.classList.remove('dragging');
    suppressClick = true;
    setTimeout(() => {
      suppressClick = false;
    }, 80);

    applyState(commit ? ctx.lastCandidate : state, {
      persist: commit,
      animateFrom: fromRect,
    });
    onDragEnd?.();
  };

  toolbar.addEventListener('pointerup', (e) => finishDrag(e, true));
  toolbar.addEventListener('pointercancel', (e) => finishDrag(e, false));
  toolbar.addEventListener('lostpointercapture', (e) => finishDrag(e, true));

  toolbar.addEventListener(
    'click',
    (e) => {
      if (suppressClick) {
        e.preventDefault();
        e.stopPropagation();
        suppressClick = false;
      }
    },
    true,
  );

  dragHandle?.addEventListener('dblclick', (e) => {
    e.preventDefault();
    e.stopPropagation();
    const fromRect = toolbar.getBoundingClientRect();
    applyState({ dock: 'top-center' }, { persist: true, animateFrom: fromRect });
  });

  attachContextMenu(
    toolbar,
    () => {
      const setDock = (dock) => {
        const fromRect = toolbar.getBoundingClientRect();
        applyState({ dock }, { persist: true, animateFrom: fromRect });
      };
      const items = [
        { label: t('toolbar.dockTopCenter'), icon: 'top-center', active: state.dock === 'top-center', onSelect: () => setDock('top-center') },
        { label: t('toolbar.dockTopLeft'), icon: 'top-left', active: state.dock === 'top-left', onSelect: () => setDock('top-left') },
        { label: t('toolbar.dockTopRight'), icon: 'top-right', active: state.dock === 'top-right', onSelect: () => setDock('top-right') },
        { label: t('toolbar.dockBottomCenter'), icon: 'bottom-center', active: state.dock === 'bottom-center', onSelect: () => setDock('bottom-center') },
        { label: t('toolbar.dockBottomLeft'), icon: 'bottom-left', active: state.dock === 'bottom-left', onSelect: () => setDock('bottom-left') },
        { label: t('toolbar.dockBottomRight'), icon: 'bottom-right', active: state.dock === 'bottom-right', onSelect: () => setDock('bottom-right') },
      ];
      if (togglePin) {
        items.push({ separator: true });
        items.push({
          label: isPinned?.() ? t('toolbar.unpinTitle') : t('toolbar.pinTitle'),
          icon: 'pin',
          active: Boolean(isPinned?.()),
          onSelect: () => togglePin(),
        });
      }
      return items;
    },
    { shouldIgnore: () => dragging },
  );

  const onViewportResize = () => {
    if (dragging) return;
    applyFreeCoords();
    syncRevealBar();
    if (panel?.open) positionPanel();
  };

  window.addEventListener('resize', onViewportResize);
  screen?.orientation?.addEventListener?.('change', onViewportResize);

  const ro = typeof ResizeObserver === 'function'
    ? new ResizeObserver(() => {
        if (dragging) return;
        applyFreeCoords();
        syncRevealBar();
        if (panel?.open) positionPanel();
      })
    : null;
  ro?.observe(toolbar);

  applyState(state, { persist: false });

  return {
    getState: () => ({ ...state }),
    isDragging: () => dragging,
    setDock: (dock) => {
      const fromRect = toolbar.getBoundingClientRect();
      applyState({ dock }, { persist: true, animateFrom: fromRect });
    },
    positionPanel,
    refresh: onViewportResize,
  };
}
