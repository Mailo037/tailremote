#!/usr/bin/env node
// Writes the latest.json that the hosts read to find updates.
// `--base` keeps the entries of an earlier file, so macOS can be added once its files are uploaded.
import { createHash } from 'node:crypto';
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { parseArgs } from 'node:util';

const MAX_NOTES_BYTES = 480; // The Linux host keeps 511 bytes.

const { values: args } = parseArgs({
  options: {
    version: { type: 'string' },
    repo: { type: 'string', default: 'Mailo037/tailremote' },
    'artifacts-dir': { type: 'string' },
    platforms: { type: 'string' },
    'notes-file': { type: 'string' },
    base: { type: 'string' },
    output: { type: 'string', default: 'latest.json' },
  },
});
const version = (args.version || '').replace(/^v/, '');
if (!/^\d+\.\d+\.\d+$/.test(version) || !args['artifacts-dir'] || !args.platforms) {
  console.error('Usage: generate-latest-json.mjs --version <x.y.z> --artifacts-dir <dir> --platforms <key,key> ' +
    '[--repo <owner/repo>] [--notes-file <file>] [--base <latest.json>] [--output <file>]');
  process.exit(1);
}

const FILES = {
  'windows-x64-setup': `TailRemote-${version}-windows-x64-setup.exe`,
  'windows-x64': `TailRemote-${version}-windows-x64.zip`,
  'linux-deb-amd64': `tailremote_${version}_amd64.deb`,
  'linux-deb-arm64': `tailremote_${version}_arm64.deb`,
  'macos-arm64': `TailRemote-${version}-macos-arm64.zip`,
};

// The changelog summary, or the titles of its entries, as short plain text.
function shortNotes(markdown) {
  const summary = [...markdown.matchAll(/^> (.+)$/gm)].map((m) => m[1]);
  const lines = summary.length ? summary : [...markdown.matchAll(/^- \*\*(.+?)\*\*/gm)].map((m) => m[1]);
  let text = '';
  for (const line of lines) {
    const next = text ? `${text}\n${line}` : line;
    if (Buffer.byteLength(next) > MAX_NOTES_BYTES) break;
    text = next;
  }
  return text || `TailRemote ${version}`;
}

const releases = `https://github.com/${args.repo}/releases`;
let manifest = {
  version,
  pubDate: new Date().toISOString().slice(0, 10),
  notes: shortNotes(args['notes-file'] && existsSync(args['notes-file']) ? readFileSync(args['notes-file'], 'utf8') : ''),
  releaseUrl: `${releases}/tag/v${version}`,
  platforms: {},
};
if (args.base) {
  manifest = JSON.parse(readFileSync(args.base, 'utf8'));
  if (manifest.version !== version) throw new Error(`${args.base} is for ${manifest.version}, not ${version}`);
}

for (const key of args.platforms.split(',')) {
  const name = FILES[key];
  if (!name) throw new Error(`Unknown platform: ${key}`);
  const path = join(args['artifacts-dir'], name);
  if (!existsSync(path)) throw new Error(`Missing release file: ${name}`);
  manifest.platforms[key] = {
    version,
    urls: [`${releases}/download/v${version}/${name}`],
    sha256: createHash('sha256').update(readFileSync(path)).digest('hex'),
  };
}

writeFileSync(args.output, JSON.stringify(manifest, null, 2) + '\n');
console.log(`Wrote ${args.output} for v${version}: ${Object.keys(manifest.platforms).join(', ')}`);
