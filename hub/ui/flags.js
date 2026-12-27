// Flags for the language menu. Windows has no flag emojis and shows letters instead, so they are drawn here.

const SVG_NS = 'http://www.w3.org/2000/svg';

const rect = (x, y, width, height, fill) => ['rect', { x, y, width, height, fill }];
const path = (d, fill) => ['path', { d, fill }];
const line = (d, stroke, width) => ['path', { d, fill: 'none', stroke, 'stroke-width': width }];
const dot = (cx, cy, r, fill) => ['circle', { cx, cy, r, fill }];

function star(cx, cy, r, fill, points = 5, inner = 0.4) {
  const at = Array.from({ length: points * 2 }, (_, i) => {
    const angle = (i * Math.PI) / points - Math.PI / 2;
    const size = i % 2 ? r * inner : r;
    return `${(cx + size * Math.cos(angle)).toFixed(2)} ${(cy + size * Math.sin(angle)).toFixed(2)}`;
  });
  return path(`M${at.join('L')}Z`, fill);
}

// Every flag fills a box of 20 x 14.
const FLAGS = {
  en: [
    rect(0, 0, 20, 14, '#1f3f8f'),
    line('M0 0 20 14M20 0 0 14', '#fff', 3),
    line('M0 0 20 14M20 0 0 14', '#d0263c', 1.1),
    line('M10 0V14M0 7H20', '#fff', 4.6),
    line('M10 0V14M0 7H20', '#d0263c', 2.6),
  ],
  'zh-Hans': [
    rect(0, 0, 20, 14, '#de2b22'),
    star(4.6, 4.8, 2.7, '#ffd93b'),
    ...[[8.6, 1.9], [10.2, 3.7], [10.2, 6.1], [8.6, 7.9]].map(([x, y]) => star(x, y, 0.95, '#ffd93b')),
  ],
  'zh-Hant': [
    rect(0, 0, 20, 14, '#e0252f'),
    rect(0, 0, 10, 7, '#1d3a9a'),
    star(5, 3.5, 2.7, '#fff', 12, 0.6),
    dot(5, 3.5, 1.65, '#1d3a9a'),
    dot(5, 3.5, 1.35, '#fff'),
  ],
  ja: [rect(0, 0, 20, 14, '#f4f4f5'), dot(10, 7, 4, '#d0263c')],
  ko: [
    rect(0, 0, 20, 14, '#f4f4f5'),
    ['g', { transform: 'rotate(33 10 7)' }, [
      dot(10, 7, 3.4, '#1d4f9f'),
      path('M6.6 7a3.4 3.4 0 0 1 6.8 0 1.7 1.7 0 0 1-3.4 0 1.7 1.7 0 0 0-3.4 0Z', '#d0263c'),
    ]],
    line('M3 4.6 4.9 1.8M4 5.3 5.9 2.5M15.1 1.8 17 4.6M14.1 2.5 16 5.3M3 9.4 4.9 12.2M4 8.7 5.9 11.5M15.1 12.2 17 9.4M14.1 11.5 16 8.7', '#27272a', 0.7),
  ],
  de: [rect(0, 0, 20, 5, '#2b2b2e'), rect(0, 4.67, 20, 5, '#dc2a2a'), rect(0, 9.33, 20, 4.67, '#fbcb3a')],
  fr: [rect(0, 0, 7, 14, '#2348a5'), rect(6.67, 0, 7, 14, '#f4f4f5'), rect(13.33, 0, 6.67, 14, '#e23a45')],
  es: [
    rect(0, 0, 20, 14, '#c8202f'),
    rect(0, 3.5, 20, 7, '#fbc531'),
    rect(4.4, 5.2, 3, 3.6, '#b5472f'),
  ],
  // The Portuguese texts are Brazilian.
  pt: [
    rect(0, 0, 20, 14, '#23964a'),
    path('M10 1.6 18 7 10 12.4 2 7Z', '#fbd034'),
    dot(10, 7, 2.9, '#27408f'),
    line('M7.4 6.3Q10.2 5.9 12.6 8.2', '#fff', 0.7),
  ],
};

function build([tag, attrs, children = []]) {
  const el = document.createElementNS(SVG_NS, tag);
  for (const [k, v] of Object.entries(attrs)) el.setAttribute(k, String(v));
  el.append(...children.map(build));
  return el;
}

export const FLAG_CODES = Object.keys(FLAGS);

export function createFlag(code) {
  return build(['svg', { viewBox: '0 0 20 14', class: 'flag', 'aria-hidden': 'true' }, FLAGS[code]]);
}
