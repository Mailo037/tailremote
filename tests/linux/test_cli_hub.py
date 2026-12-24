#!/usr/bin/env python3
"""`tailremote` opens the Hub, falls back to the built-in window, and finds and wakes devices
without a running host. Uses a stand-in for the Hub, so no display is needed."""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import unittest

BIN = Path()


class CliHubTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="tailremote-cli-")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        (self.root / "bin").mkdir()
        self.bin = self.root / "bin/tailremote"
        shutil.copy2(BIN, self.bin)
        self.log = self.root / "hub.log"
        self.env = {
            **os.environ,
            "HOME": str(self.root),
            "XDG_RUNTIME_DIR": str(self.root),
            "TAILREMOTE_SETTINGS_PATH": str(self.root / "settings.json"),
            # No compositor listens here, so the built-in window quits with an error.
            "WAYLAND_DISPLAY": "tailremote-test-none",
        }
        self.env.pop("WAYLAND_SOCKET", None)
        self.env.pop("TAILREMOTE_PANEL_PORT", None)

    def install_hub(self, exit_code=0, wait=0):
        hub = self.root / "lib/tailremote/tailremote-hub"
        hub.parent.mkdir(parents=True)
        hub.write_text(
            f'#!/bin/sh\necho "port=$TAILREMOTE_PANEL_PORT" >> "{self.log}"\n'
            f"sleep {wait}\nexit {exit_code}\n"
        )
        hub.chmod(0o755)

    def run_cli(self, *args, **env):
        return subprocess.run(
            [str(self.bin), *args], env={**self.env, **env}, stdin=subprocess.DEVNULL,
            capture_output=True, text=True, timeout=30,
        )

    def hub_starts(self):
        return self.log.read_text().splitlines() if self.log.exists() else []

    def test_opens_the_hub(self):
        self.install_hub()
        self.assertEqual(self.run_cli().returncode, 0)
        self.assertEqual(self.run_cli("panel").returncode, 0)
        self.assertEqual(self.run_cli("panel", "--port", "7999").returncode, 0)
        self.assertEqual(self.hub_starts(), ["port=", "port=", "port=7999"])

    def test_does_not_wait_for_the_hub_window_to_close(self):
        self.install_hub(wait=5)
        started = time.monotonic()
        self.assertEqual(self.run_cli("panel").returncode, 0)
        self.assertLess(time.monotonic() - started, 4)

    def test_falls_back_when_the_hub_is_missing_or_fails(self):
        missing = self.run_cli("panel")
        self.assertNotEqual(missing.returncode, 0)
        self.install_hub(exit_code=127)
        failed = self.run_cli("panel")
        self.assertEqual(len(self.hub_starts()), 1)
        # Both reached the built-in window, which cannot connect here.
        self.assertEqual(failed.returncode, missing.returncode)
        self.assertEqual(failed.stderr, missing.stderr)

    def test_built_in_window_on_request_or_without_a_desktop(self):
        self.install_hub()
        self.run_cli("panel", "--native")
        self.run_cli("panel", "--port", "80")
        self.run_cli("panel", WAYLAND_DISPLAY="")
        self.assertEqual(self.hub_starts(), [])

    def test_peers_and_wake_answer_without_a_host(self):
        peers = self.run_cli("peers")
        self.assertEqual(peers.returncode, 0, peers.stderr)
        self.assertIsInstance(json.loads(peers.stdout), list)

        unknown = self.run_cli("wake", "--", "no-such-device")
        self.assertEqual(unknown.returncode, 1)
        answer = json.loads(unknown.stdout)
        self.assertFalse(answer["ok"])
        self.assertIn("no-such-device", answer["error"])

        self.assertEqual(self.run_cli("wake").returncode, 1)
        self.assertEqual(self.run_cli("wake", "").returncode, 1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--bin", type=Path, required=True)
    args, rest = parser.parse_known_args()
    BIN = args.bin.resolve()
    unittest.main(argv=[__file__, *rest])
