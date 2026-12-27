const SVG_NS = 'http://www.w3.org/2000/svg';

// Device icon set matching android/assets/launcher.js & windows/panel/PanelPeerEdit.cpp
export const DEVICE_ICONS = {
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

export const UI_ICONS = {
  brand: [
    ['rect', { x: '2', y: '3', width: '12', height: '8.2', rx: '1.8', class: 'iconFill' }],
    ['path', { d: 'M5.75 13.5h4.5M8 11.2v2.3' }],
  ],
  lan: [
    ['circle', { cx: '8', cy: '8', r: '5.8', class: 'iconFill' }],
    ['path', { d: 'M2.5 8h11M8 2.2c1.7 1.6 2.5 3.6 2.5 5.8S9.7 12.2 8 13.8C6.3 12.2 5.5 10.2 5.5 8S6.3 3.8 8 2.2Z' }],
  ],
  list: [
    ['path', { d: 'M6 4.25h7.25M6 8h7.25M6 11.75h7.25M2.9 4.25h.01M2.9 8h.01M2.9 11.75h.01' }],
  ],
  map: [
    ['path', { d: 'M7 6.9 4.6 5.1M9.3 7 11.6 4.9M8.2 9.6l.3 1.6' }],
    ['circle', { cx: '8', cy: '7.9', r: '1.75', class: 'iconFill' }],
    ['circle', { cx: '3.4', cy: '4.2', r: '1.5', class: 'iconFill' }],
    ['circle', { cx: '12.7', cy: '3.9', r: '1.5', class: 'iconFill' }],
    ['circle', { cx: '8.8', cy: '12.7', r: '1.5', class: 'iconFill' }],
  ],
  shield: [
    ['path', { d: 'M8 2.1 13 4.2v3.6c0 3.1-2 5.2-5 6.1-3-.9-5-3-5-6.1V4.2L8 2.1Z', class: 'iconFill' }],
  ],
  pointer: [
    ['path', { d: 'M3.25 2.75 12.9 6.5 8.9 8.4 7 12.4Z', class: 'iconFill' }],
    ['path', { d: 'm9.25 8.75 3.5 3.5' }],
  ],
  eye: [
    ['path', { d: 'M1.75 8S4 3.75 8 3.75 14.25 8 14.25 8 12 12.25 8 12.25 1.75 8 1.75 8Z', class: 'iconFill' }],
    ['circle', { cx: '8', cy: '8', r: '1.9' }],
  ],
  question: [
    ['circle', { cx: '8', cy: '8', r: '6', class: 'iconFill' }],
    ['path', { d: 'M6.3 6.3a1.75 1.75 0 1 1 2.6 1.55c-.55.3-.9.65-.9 1.2M8 11.2h.01' }],
  ],
  sidebar: [
    ['rect', { x: '1.75', y: '2.75', width: '12.5', height: '10.5', rx: '2' }],
    ['path', { d: 'M3.75 2.75H6.25v10.5H3.75a2 2 0 0 1-2-2v-6.5a2 2 0 0 1 2-2Z', class: 'iconFill' }],
  ],
  grip: [
    ['path', { d: 'M6 4.25h.01M10 4.25h.01M6 8h.01M10 8h.01M6 11.75h.01M10 11.75h.01' }],
  ],
  minimize: [
    ['path', { d: 'M3.5 8h9' }],
  ],
  close: [
    ['path', { d: 'M4.25 4.25 11.75 11.75M11.75 4.25 4.25 11.75' }],
  ],
  code: [
    ['path', { d: 'M5.5 4.5 2 8l3.5 3.5M10.5 4.5 14 8l-3.5 3.5' }],
  ],
  undo: [
    ['path', { d: 'M5.5 2.75 2.75 5.5 5.5 8.25M3 5.5h6.5a3.75 3.75 0 0 1 0 7.5H6' }],
  ],
  back: [
    ['path', { d: 'M9.75 3.75 5.5 8l4.25 4.25' }],
  ],
  copy: [
    ['rect', { x: '5.5', y: '5.5', width: '8', height: '8', rx: '1.6', class: 'iconFill' }],
    ['path', { d: 'M10.5 5.5V3.9a1.4 1.4 0 0 0-1.4-1.4H3.9a1.4 1.4 0 0 0-1.4 1.4v5.2a1.4 1.4 0 0 0 1.4 1.4h1.6' }],
  ],
  check: [
    ['path', { d: 'M3.25 8.5 6.5 11.75 12.75 4.75' }],
  ],
  refresh: [
    ['path', { d: 'M13.25 8A5.25 5.25 0 1 1 11.7 4.3M13.25 2.75v2.5h-2.5' }],
  ],
  chevronDown: [
    ['path', { d: 'M4.25 6.25 8 10l3.75-3.75' }],
  ],
  more: [
    ['circle', { cx: '3.75', cy: '8', r: '1', fill: 'currentColor', stroke: 'none' }],
    ['circle', { cx: '8', cy: '8', r: '1', fill: 'currentColor', stroke: 'none' }],
    ['circle', { cx: '12.25', cy: '8', r: '1', fill: 'currentColor', stroke: 'none' }],
  ],
  edit: [
    ['path', { d: 'M10.8 2.8a1.5 1.5 0 0 1 2.1 2.1l-6.6 6.6-2.9.8.8-2.9 6.6-6.6Z', class: 'iconFill' }],
  ],
  power: [
    ['path', { d: 'M8 2.25v5.25M5 4.1a5.25 5.25 0 1 0 6 0' }],
  ],
  sleep: [
    ['path', { d: 'M13.2 9.6A5.6 5.6 0 0 1 6.4 2.8a5.6 5.6 0 1 0 6.8 6.8Z', class: 'iconFill' }],
  ],
  connect: [
    ['path', { d: 'M6 3.75h6.25V10M12.25 3.75 5.25 10.75M4.5 6.25H3.75a1.5 1.5 0 0 0-1.5 1.5v4.5a1.5 1.5 0 0 0 1.5 1.5h4.5a1.5 1.5 0 0 0 1.5-1.5v-.75' }],
  ],
  expand: [
    ['path', { d: 'M9.75 3H13v3.25M13 3 9.25 6.75M6.25 13H3V9.75M3 13l3.75-3.75' }],
  ],
  download: [
    ['path', { d: 'M8 2.5v7.5M5 7.25 8 10.25 11 7.25M3 12.75h10' }],
  ],
  signIn: [
    ['path', { d: 'M6.5 4.25 10.25 8 6.5 11.75M2.5 8h7.75M9.5 2.75h2.25a1.5 1.5 0 0 1 1.5 1.5v7.5a1.5 1.5 0 0 1-1.5 1.5H9.5' }],
  ],
  image: [
    ['rect', { x: '2', y: '3', width: '12', height: '10', rx: '1.8', class: 'iconFill' }],
    ['circle', { cx: '5.5', cy: '6.25', r: '1' }],
    ['path', { d: 'M2.75 11.5 6 8.25 8.5 10.75 10.75 8.5 13.25 11' }],
  ],
  block: [
    ['circle', { cx: '8', cy: '8', r: '5.75' }],
    ['path', { d: 'M4 4l8 8' }],
  ],
  settings: [
    ['path', { d: 'M6.34 3.6L6.73 1.73L9.27 1.73L9.66 3.6A4.7 4.7 0 0 1 10.98 4.37L12.8 3.76L14.07 5.96L12.64 7.23A4.7 4.7 0 0 1 12.64 8.77L14.07 10.04L12.8 12.24L10.98 11.63A4.7 4.7 0 0 1 9.66 12.4L9.27 14.27L6.73 14.27L6.34 12.4A4.7 4.7 0 0 1 5.02 11.63L3.2 12.24L1.93 10.04L3.36 8.77A4.7 4.7 0 0 1 3.36 7.23L1.93 5.96L3.2 3.76L5.02 4.37A4.7 4.7 0 0 1 6.34 3.6Z', class: 'iconFill' }],
    ['circle', { cx: '8', cy: '8', r: '1.9' }],
  ],
  language: [
    ['circle', { cx: '8', cy: '8', r: '5.8', class: 'iconFill' }],
    ['path', { d: 'M2.6 8h10.8M8 2.2c1.6 1.6 2.4 3.6 2.4 5.8S9.6 12.2 8 13.8C6.4 12.2 5.6 10.2 5.6 8S6.4 3.8 8 2.2Z' }],
  ],
  bell: [
    ['path', { d: 'M4 7a4 4 0 0 1 8 0c0 3 1.25 3.75 1.25 4.5H2.75C2.75 10.75 4 10 4 7Z', class: 'iconFill' }],
    ['path', { d: 'M6.75 13.75h2.5' }],
  ],
  info: [
    ['circle', { cx: '8', cy: '8', r: '5.8', class: 'iconFill' }],
    ['path', { d: 'M8 7.5v3.25M8 5.25h.01' }],
  ],
  sparkle: [
    ['path', { d: 'M8 2.2 9.4 6.6 13.8 8 9.4 9.4 8 13.8 6.6 9.4 2.2 8 6.6 6.6Z', class: 'iconFill' }],
  ],
};

export function createIcon(name) {
  const shapes = DEVICE_ICONS[name] || UI_ICONS[name] || DEVICE_ICONS.desktop;
  const svg = document.createElementNS(SVG_NS, 'svg');
  svg.setAttribute('viewBox', '0 0 16 16');
  svg.setAttribute('class', 'ic');
  svg.setAttribute('aria-hidden', 'true');
  for (const [tag, attrs] of shapes) {
    const el = document.createElementNS(SVG_NS, tag);
    for (const [k, v] of Object.entries(attrs)) {
      el.setAttribute(k, v);
    }
    svg.appendChild(el);
  }
  return svg;
}
