#!/usr/bin/env python3
"""Runs the Android app in an emulator against a pretend PC.

Covers what the JavaScript tests cannot: the background service, the notification, the reply to an
approval prompt, and updating a PC from the phone. Needs a booted emulator that allows `adb root`.

Usage: emulator_test.py <apk> <folder for screenshots>
"""

from __future__ import annotations

import http.server
import json
import re
import ssl
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path
from urllib.parse import parse_qs, urlsplit
from xml.sax.saxutils import escape

APP = "com.tailremote.viewer"
NAME = "office.tail1234.ts.net"
PORT = 7443
ORIGIN = f"https://{NAME}:{PORT}"
CODE = "geheim12"
# A small JPEG that stands for the picture of the prompt.
PICTURE = (
    "/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDABcQERQRDhcUEhQaGBcbIjklIh8fIkYyNSk5UkhXVVFIUE5bZoNvW2F8Yk5QcptzfIeLkpSSWG2grJ+O"
    "qoOPko3/2wBDARgaGiIeIkMlJUONXlBejY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY2NjY3/wAARCABaAHgD"
    "ASIAAhEBAxEB/8QAFwABAQEBAAAAAAAAAAAAAAAAAAMCBv/EACkQAQABAwMEAAUFAAAAAAAAAAABAgMSE1HREVOSkyExM3LBIkFhssL/xAAUAQEA"
    "AAAAAAAAAAAAAAAAAAAA/8QAFBEBAAAAAAAAAAAAAAAAAAAAAP/aAAwDAQACEQMRAD8A50AAAAAAAAAAAAAAAAaxkxkGRrGTGQZGsZMZBkaxkxkG"
    "RrGTGQZGsZMZBkaxkxkGRrGQGgAAAAAAAAAAAAAAAAUizXNMVfpiJ+XWuI/IJimjXvb9lPJo172/ZTyCYpo172/ZTyaNe9v2U8gmKaNe9v2U8mjX"
    "vb9lPIJimjXvb9lPJo172/ZTyCYpo172/ZTyaNe9v2U8gmKaNe9v2U8mhX0nphPSOvwrifyCYACl36dn7P8AUpq9bVVFEVVVxNMdPhTE/vM7/wAg"
    "kKY2e5c8I5MbPcueEcgmKY2e5c8I5MbPcueEcgmKY2e5c8I5MbPcueEcgmKY2e5c8I5MbPcueEcgmKY2e5c8I5MbPcueEcgmpY+pP2Vf1kxs9y54"
    "Ry1TNqiZmKq5nGYiJoiPnHTcEQAAAAAAAAAAAAAAAAAf/9k="
)


class Pc:
    """The state of the pretend PC."""

    def __init__(self) -> None:
        self.changed = threading.Condition()
        self.revision = 100
        self.id = ""
        self.kind = "none"
        self.replies: list[dict] = []
        self.holds: list[str] = []
        self.calls: list[str] = []
        self.problems: list[str] = []
        self.version = "2.7.0"

    def show(self, kind: str) -> None:
        with self.changed:
            self.revision += 1
            self.kind = kind
            self.id = str(self.revision) if kind != "none" else ""
            self.changed.notify_all()

    def reply(self, body: dict) -> None:
        with self.changed:
            self.replies.append(body)
            # Windows refuses the first code: same prompt, new picture.
            if len(self.replies) == 1:
                self.revision += 1
                self.changed.notify_all()
                return
        self.show("none")


PC = Pc()


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args) -> None:
        pass

    def send(self, status: int, doc: dict) -> None:
        body = json.dumps(doc).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self) -> None:
        url = urlsplit(self.path)
        if url.path == "/api/status":
            update = {"current": PC.version, "state": "idle"}
            if PC.version != "9.9.9":
                update.update(state="available", available="9.9.9")
            return self.send(200, {"name": "Office", "platform": "windows", "update": update})
        if url.path == "/api/uac":
            query = parse_qs(url.query)
            seen = query.get("seen", [""])[0]
            PC.holds.append(query.get("hold", [""])[0])
            with PC.changed:
                PC.changed.wait_for(lambda: str(PC.revision) != seen, timeout=20)
                doc = {"revision": str(PC.revision), "id": PC.id, "prompt": PC.kind}
            return self.send(200, {**doc, "image": PICTURE if doc["id"] else ""})
        self.send(404, {"error": "Not found"})

    def do_POST(self) -> None:
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        PC.calls.append(self.path)
        # The same rule as in registerTailnetAuth.
        if self.headers.get("Origin") != ORIGIN or self.headers.get("Host") != f"{NAME}:{PORT}":
            PC.problems.append(f"{self.path}: Origin {self.headers.get('Origin')}, Host {self.headers.get('Host')}")
            return self.send(403, {"error": "Private same-origin connection required"})
        if self.path == "/api/uac":
            PC.reply(json.loads(body))
            return self.send(200, {"ok": True})
        if self.path == "/api/access/request":
            return self.send(200, {"role": "control"})
        if self.path == "/api/update/check":
            update = {"current": PC.version, "state": "available", "available": "9.9.9"}
            return self.send(200, {"ok": True, "updateAvailable": True, "update": update})
        if self.path == "/api/update/install":
            threading.Timer(4, lambda: setattr(PC, "version", "9.9.9")).start()
            return self.send(200, {"ok": True})
        self.send(404, {"error": "Not found"})


def adb(*args: str, check: bool = True) -> str:
    out = subprocess.run(["adb", *args], capture_output=True, text=True, timeout=120)
    if check and out.returncode:
        raise SystemExit(f"adb {' '.join(args)}: {out.stdout}{out.stderr}")
    return out.stdout


def shell(command: str, check: bool = True) -> str:
    return adb("shell", command, check=check)


def until(what: str, test, seconds: float = 40):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        found = test()
        if found:
            print(f"ok: {what}", flush=True)
            return found
        time.sleep(0.7)
    raise SystemExit(f"FAILED: {what}")


def serve(folder: Path) -> str:
    """Starts the pretend PC. Returns the file name Android expects for its certificate."""
    cert, key = folder / "cert.pem", folder / "key.pem"
    subprocess.run(
        ["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", f"/CN={NAME}",
         "-addext", f"subjectAltName=DNS:{NAME}", "-keyout", key, "-out", cert],
        check=True, capture_output=True)
    digest = subprocess.run(["openssl", "x509", "-subject_hash_old", "-noout", "-in", cert],
                            check=True, capture_output=True, text=True).stdout.strip()
    server = http.server.ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(cert, key)
    server.socket = context.wrap_socket(server.socket, server_side=True)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return f"{digest}.0"


def nodes() -> list[tuple[str, str, int, int]]:
    """Everything on screen as (text, class, x, y)."""
    shell("uiautomator dump /data/local/tmp/ui.xml", check=False)
    raw = shell("cat /data/local/tmp/ui.xml", check=False)
    out = []
    for tag in re.findall(r"<node [^>]*>", raw):
        value = lambda key: (re.search(rf'\b{key}="([^"]*)"', tag) or [None, ""])[1]
        box = [int(n) for n in re.findall(r"\d+", value("bounds"))]
        if len(box) == 4 and box[2] > box[0] and box[3] > box[1]:
            out.append((value("text") or value("content-desc"), value("class"), (box[0] + box[2]) // 2, (box[1] + box[3]) // 2))
    return out


def find(text: str, kind: str = ""):
    return next((n for n in nodes() if n[0] == text and kind in n[1]), None)


def shows(text: str) -> bool:
    """True if the text is part of anything on screen. Android merges the texts inside a button."""
    return any(text in n[0] for n in nodes())


def tap(text: str, kind: str = "") -> None:
    node = until(f"'{text}' is on screen", lambda: find(text, kind))
    shell(f"input tap {node[2]} {node[3]}")


def main() -> int:
    apk, shots = sys.argv[1], Path(sys.argv[2])
    shots.mkdir(parents=True, exist_ok=True)

    def shot(name: str) -> None:
        time.sleep(1)
        (shots / f"{name}.png").write_bytes(
            subprocess.run(["adb", "exec-out", "screencap", "-p"], check=True, capture_output=True).stdout)

    with tempfile.TemporaryDirectory() as td:
        folder = Path(td)
        cert_name = serve(folder)
        adb("root")
        adb("wait-for-device")
        adb("logcat", "-c")

        # The emulator reaches this machine as 10.0.2.2. The app trusts certificates the user added.
        (folder / "hosts").write_text(f"127.0.0.1 localhost\n10.0.2.2 {NAME}\n")
        adb("push", str(folder / "hosts"), "/data/local/tmp/hosts")
        shell("chcon u:object_r:system_file:s0 /data/local/tmp/hosts && chmod 644 /data/local/tmp/hosts"
              " && mount -o bind /data/local/tmp/hosts /system/etc/hosts")
        added = "/data/misc/user/0/cacerts-added"
        shell(f"mkdir -p {added}")
        adb("push", str(folder / "cert.pem"), f"{added}/{cert_name}")
        shell(f"chown -R system:system {added} && chmod 755 {added} && chmod 644 {added}/{cert_name}")

        adb("install", "-r", apk)
        shell(f"pm grant {APP} android.permission.POST_NOTIFICATIONS")
        hosts = [{"id": "h-1", "url": ORIGIN, "name": "Office", "customName": True, "platform": "windows"}]
        prefs = folder / "prefs.xml"
        prefs.write_text("<?xml version='1.0' encoding='utf-8' standalone='yes' ?>\n<map>"
                         f'<string name="hosts">{escape(json.dumps(hosts))}</string></map>')
        data = f"/data/data/{APP}"
        shell(f"mkdir -p {data}/shared_prefs")
        adb("push", str(prefs), f"{data}/shared_prefs/tailremote_viewer.xml")
        shell(f"chown -R $(stat -c %u:%g {data}) {data}/shared_prefs && restorecon -R {data}")

        service = lambda: "isForeground=true" in shell(f"dumpsys activity services {APP}")

        shell(f"am start -W -n {APP}/.MainActivity")
        until("the app asks the PC for prompts", lambda: "110" in PC.holds, 60)
        until("the PC is online", lambda: shows("Online · v2.7.0"), 60)
        shot("1-devices")
        assert not service(), "Nothing may run in the background before the user turns it on"

        tap("Requests")
        until("the PC may be answered", lambda: shows("Ready"))
        shot("2-requests")
        switch = until("the switch of the PC", lambda: next(
            (n for n in nodes() if n[0] == "Office" and re.search("Switch|Toggle|CheckBox", n[1])), None))
        shell(f"input tap {switch[2]} {switch[3]}")
        until("the background service runs", service)
        shot("3-notifications-on")

        shell("input keyevent KEYCODE_HOME")
        time.sleep(2)
        PC.show("credentials")
        note = lambda: "Office asks for approval" in shell("dumpsys notification --noredact")
        until("the notification appears with the app closed", note, 15)
        shell("cmd statusbar expand-notifications")
        shot("4-notification")
        tap("Office asks for approval")
        until("the notification opens the prompt", lambda: find("Allow", "Button"))
        until("the notification is gone while the prompt is on screen", lambda: not note())
        shot("5-prompt")

        for attempt in (1, 2):
            field = until("the field for the code", lambda: next((n for n in nodes() if "EditText" in n[1]), None))
            shell(f"input tap {field[2]} {field[3]}")
            time.sleep(1.5)
            shell(f"input text {CODE}")
            if attempt == 1:
                shot("6-keyboard")
            shell("input keyevent KEYCODE_ENTER")
            until(f"reply {attempt} arrived", lambda: len(PC.replies) == attempt, 15)
            if attempt == 1:
                until("a refused code asks again",
                      lambda: shows("Windows is still asking. Check your entry and try again."))
                shot("7-again")
        assert all(r["allow"] is True and r["code"] == CODE for r in PC.replies), PC.replies
        until("the prompt closes", lambda: shows("No open prompts"))

        PC.show("confirm")
        tap("Deny", "Button")
        until("Deny arrived", lambda: len(PC.replies) == 3, 15)
        assert PC.replies[2]["allow"] is False and PC.replies[2]["code"] == "", PC.replies[2]

        tap("Updates")
        shot("8-updates")
        tap("Update", "Button")
        until("the PC installs the update", lambda: "/api/update/install" in PC.calls, 20)
        until("the app shows the new version", lambda: shows("v9.9.9 · Up to date"), 40)
        shot("9-updated")

        # Installing over the running app must not end the notifications.
        adb("install", "-r", apk)
        until("the service is back after an app update", service, 40)

        stored = shell(f"grep -r {CODE} {data} || true")
        assert not stored.strip(), f"The code was saved: {stored}"
        assert not PC.problems, PC.problems
        crash = [line for line in adb("logcat", "-d").splitlines()
                 if "FATAL EXCEPTION" in line or f"ANR in {APP}" in line or ("chromium" in line and "Uncaught" in line)]
        assert not crash, crash
    print("Android emulator test: OK")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (SystemExit, AssertionError) as error:
        if not isinstance(error, SystemExit) or error.code:
            print(f"{error}\nReplies: {PC.replies}\nCalls: {PC.calls}\nProblems: {PC.problems}", file=sys.stderr)
            Path(sys.argv[2]).mkdir(parents=True, exist_ok=True)
            with open(Path(sys.argv[2]) / "failure.png", "wb") as f:
                f.write(subprocess.run(["adb", "exec-out", "screencap", "-p"], capture_output=True).stdout)
            print("\n".join(str(n) for n in nodes()), file=sys.stderr)
            print("\n".join(line for line in adb("logcat", "-d", check=False).splitlines()
                            if re.search(r"tailremote|AndroidRuntime: |chromium", line, re.I) and " D " not in line)[-6000:], file=sys.stderr)
            sys.exit(1)
        raise
