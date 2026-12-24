import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';

const script = fileURLToPath(new URL('../scripts/generate-latest-json.mjs', import.meta.url));
const MAIN = {
  'windows-x64-setup': 'TailRemote-3.1.4-windows-x64-setup.exe',
  'windows-x64': 'TailRemote-3.1.4-windows-x64.zip',
  'linux-deb-amd64': 'tailremote_3.1.4_amd64.deb',
  'linux-deb-arm64': 'tailremote_3.1.4_arm64.deb',
};
const MAC = 'TailRemote-3.1.4-macos-arm64.zip';
const sha = (text) => createHash('sha256').update(text).digest('hex');

function setup(t, files) {
  const dir = mkdtempSync(join(tmpdir(), 'latest-json-'));
  t.after(() => rmSync(dir, { recursive: true, force: true }));
  for (const name of files) writeFileSync(join(dir, name), name);
  const output = join(dir, 'latest.json');
  const run = (platforms, ...extra) => spawnSync(process.execPath, [script, '--version', '3.1.4',
    '--artifacts-dir', dir, '--platforms', platforms, '--output', output, ...extra], { encoding: 'utf8' });
  return { dir, output, run, read: () => JSON.parse(readFileSync(output, 'utf8')) };
}

test('lists the release files without macOS, then adds macOS', (t) => {
  const { output, run, read } = setup(t, [...Object.values(MAIN), MAC]);
  assert.equal(run(Object.keys(MAIN).join(',')).status, 0);
  const first = read();
  assert.equal(first.version, '3.1.4');
  assert.equal(first.releaseUrl, 'https://github.com/Mailo037/tailremote/releases/tag/v3.1.4');
  assert.deepEqual(Object.keys(first.platforms), Object.keys(MAIN));
  for (const [key, name] of Object.entries(MAIN)) {
    assert.deepEqual(first.platforms[key], {
      version: '3.1.4',
      urls: [`https://github.com/Mailo037/tailremote/releases/download/v3.1.4/${name}`],
      sha256: sha(name),
    });
  }

  assert.equal(run('macos-arm64', '--base', output).status, 0);
  const { 'macos-arm64': mac, ...rest } = read().platforms;
  assert.deepEqual(rest, first.platforms);
  assert.equal(mac.sha256, sha(MAC));
  assert.equal(read().notes, first.notes);
});

test('fails without writing when a file is missing or the base is another version', (t) => {
  const { dir, output, run } = setup(t, [MAIN['windows-x64']]);
  assert.notEqual(run('windows-x64,linux-deb-amd64').status, 0);
  assert.equal(existsSync(output), false);
  const base = join(dir, 'old.json');
  writeFileSync(base, JSON.stringify({ version: '3.0.0', platforms: {} }));
  assert.notEqual(run('windows-x64', '--base', base).status, 0);
  assert.equal(existsSync(output), false);
});

test('keeps notes short enough for every host', (t) => {
  const { dir, run, read } = setup(t, [MAIN['windows-x64']]);
  const notes = join(dir, 'notes.md');
  const withNotes = (text) => {
    writeFileSync(notes, text);
    assert.equal(run('windows-x64', '--notes-file', notes).status, 0);
    return read().notes;
  };
  assert.equal(withNotes('## TailRemote v3.1.4\n\n> One summary.\n\n### Fixes\n- **Title**: Text\n'), 'One summary.');
  assert.equal(withNotes('### Fixes\n- **First**: Text\n- **Second**: Text\n'), 'First\nSecond');
  const long = withNotes('### Fixes\n' + '- **Überlänge mit Umlauten**: Text\n'.repeat(60));
  assert.ok(long.length > 0 && Buffer.byteLength(long) <= 480);
  assert.equal(withNotes(''), 'TailRemote 3.1.4');
});
