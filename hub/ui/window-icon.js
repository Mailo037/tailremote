// The name and icon of a device for its viewer window. The page there (web/window-identity.js) uses
// them for the title and the taskbar.

import { createIcon } from './icons.js';

const SIZE = 64;
const RADIUS = 14;

function loadImage(src) {
  return new Promise((resolve, reject) => {
    const img = new Image();
    img.onload = () => resolve(img);
    img.onerror = reject;
    img.src = src;
  });
}

/** The glyph in white, as an image. It gets its own styles, because the page's do not apply there. */
function glyphSource(name) {
  const svg = createIcon(name);
  svg.setAttribute('xmlns', 'http://www.w3.org/2000/svg');
  for (const [key, value] of Object.entries({
    width: SIZE,
    height: SIZE,
    fill: 'none',
    stroke: '#fff',
    'stroke-width': '1.5',
    'stroke-linecap': 'round',
    'stroke-linejoin': 'round',
  })) {
    svg.setAttribute(key, value);
  }
  for (const shape of svg.querySelectorAll('.iconFill')) {
    shape.setAttribute('fill', '#fff');
    shape.setAttribute('fill-opacity', '0.25');
  }
  return `data:image/svg+xml,${encodeURIComponent(new XMLSerializer().serializeToString(svg))}`;
}

/** A PNG (base64) that stands out on light and dark taskbars. */
async function drawWindowIcon({ icon, customImage }) {
  const image = await loadImage(customImage || glyphSource(icon));
  const canvas = document.createElement('canvas');
  canvas.width = SIZE;
  canvas.height = SIZE;
  const ctx = canvas.getContext('2d');
  ctx.beginPath();
  ctx.roundRect(0, 0, SIZE, SIZE, RADIUS);
  ctx.clip();
  if (customImage) {
    ctx.drawImage(image, 0, 0, SIZE, SIZE);
  } else {
    // The tile of the TailRemote logo (web/icon.svg).
    const fill = ctx.createLinearGradient(0, 0, SIZE * 0.85, SIZE);
    fill.addColorStop(0, '#39c8f4');
    fill.addColorStop(1, '#0071e1');
    ctx.fillStyle = fill;
    ctx.fillRect(0, 0, SIZE, SIZE);
    // Browsers scale the icon down to 16px, so the glyph fills most of the tile.
    const inset = SIZE * 0.06;
    ctx.drawImage(image, inset, inset, SIZE - 2 * inset, SIZE - 2 * inset);
  }
  return canvas.toDataURL('image/png').split(',')[1] || '';
}

/** Adds name and icon as the fragment, which stays on this computer. Without an icon the name still works. */
export async function viewerWindowUrl(url, name, iconInfo) {
  const params = new URLSearchParams();
  if (name) params.set('name', name);
  try {
    const icon = await drawWindowIcon(iconInfo);
    if (icon) params.set('icon', icon);
  } catch {}
  const fragment = params.toString();
  return fragment ? `${url}#${fragment}` : url;
}
