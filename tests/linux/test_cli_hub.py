#!/usr/bin/env python3
"""`tailremote` opens the Hub or says why it cannot, and finds and wakes devices without a
running host. Uses a stand-in for the Hub, so no display is needed."""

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

    def notifications(self):
        """Stands in for notify-send and returns what it was given."""
        log = self.root / "notify.log"
        script = self.root / "bin/notify-send"
        script.write_text(f'#!/bin/sh\nfor last; do :; done\necho "$last" >> "{log}"\n')
        script.chmod(0o755)
        self.env["PATH"] = f"{script.parent}:{self.env['PATH']}"

        def read():
            deadline = time.monotonic() + 5
            while not (log.exists() and log.read_text()) and time.monotonic() < deadline:
                time.sleep(0.05)
            return log.read_text() if log.exists() else ""

        return read

    @unittest.skipIf(Path("/usr/lib/tailremote/tailremote-hub").exists(), "TailRemote is installed")
    def test_explains_a_missing_hub(self):
        notified = self.notifications()
        missing = self.run_cli("panel")
        self.assertEqual(missing.returncode, 1)
        self.assertIn("not installed", missing.stderr)
        # From the app menu there is no terminal to read the message in.
        self.assertIn("not installed", notified())

    def test_explains_a_hub_that_does_not_start(self):
        self.install_hub(exit_code=127)
        notified = self.notifications()
        failed = self.run_cli()
        self.assertEqual(failed.returncode, 1)
        self.assertEqual(len(self.hub_starts()), 1)
        self.assertIn("did not start", failed.stderr)
        self.assertIn("tailremote-hub", failed.stderr)
        self.assertIn("did not start", notified())

    def test_rejects_bad_options_and_a_missing_desktop(self):
        self.install_hub()
        for args in (["--port", "80"], ["--port", "70000"], ["--native"], ["--port"]):
            self.assertEqual(self.run_cli("panel", *args).returncode, 1, args)
        no_desktop = self.run_cli("panel", WAYLAND_DISPLAY="")
        self.assertEqual(no_desktop.returncode, 1)
        self.assertIn("Wayland", no_desktop.stderr)
        self.assertEqual(self.hub_starts(), [])

    def test_device_commands_run_in_the_hub(self):
        self.install_hub()
        hub = self.root / "lib/tailremote/tailremote-hub"
        hub.write_text('#!/bin/sh\nprintf "%s|" "$@"\necho problem >&2\nexit 7\n')
        for args, passed_on in (
            (["devices", "--json"], "cli|devices|--json|"),
            (["info", "My box"], "cli|info|My box|"),
            (["ssh", "me@box", "-p", "22", "echo 'a b'"], "cli|ssh|me@box|-p|22|echo 'a b'|"),
            (["status", "--json"], "cli|info|--json|"),
        ):
            result = self.run_cli(*args)
            self.assertEqual((result.stdout, result.stderr, result.returncode), (passed_on, "problem\n", 7))

    @unittest.skipIf(Path("/usr/lib/tailremote/tailremote-hub").exists(), "TailRemote is installed")
    def test_device_commands_explain_a_missing_hub(self):
        result = self.run_cli("devices")
        self.assertEqual((result.stdout, result.returncode), ("", 1))
        self.assertIn("not installed", result.stderr)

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
