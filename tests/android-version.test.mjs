import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

test('Android manifest leaves the version to the build script', () => {
  // aapt2 ignores --version-name/--version-code when the manifest already sets them.
  const manifest = readFileSync(new URL('../android/AndroidManifest.xml', import.meta.url), 'utf8');
  assert.doesNotMatch(manifest, /android:version(Code|Name)/);
});
