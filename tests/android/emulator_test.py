#!/usr/bin/env python3
"""Runs the Android app in an emulator against a pretend PC.

Covers what the JavaScript tests cannot: the background service, the notification, the reply to an
approval prompt, updating a PC, turning it off and on again from the phone, through Tailscale and in
the local network, sharing the screen of the phone, which it then watches itself, and a PC that asks for that screen. Needs a
booted emulator that allows `adb root`, and the Python package `cryptography`.

Usage: emulator_test.py <apk> <folder for screenshots>
"""

from __future__ import annotations

import hashlib
import hmac
import http.server
import json
import os
import re
import ssl
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request
from pathlib import Path
from urllib.parse import parse_qs, urlsplit
from xml.sax.saxutils import escape

from cryptography.exceptions import InvalidTag
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.ciphers.aead import AESGCM
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from e2e.smoke.cdp import CDPClient  # noqa: E402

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
        self.asleep = False
        self.power: list[dict] = []
        self.wakes: list[dict] = []
        self.subnet = "192.168.77.0/24"  # not the network of the emulator
        self.awake = False
        self.tailscale = "1.90.0"

    def lan(self) -> list[dict]:
        return [{"mac": "AA:BB:CC:DD:EE:01", "ip": self.subnet.replace("0/24", "5"),
                 "broadcast": self.subnet.replace("0/24", "255"), "subnet": self.subnet}]

    def turn_off(self, body: dict) -> tuple[int, dict]:
        self.power.append(body)
        if body["action"] == "shutdown" and not body.get("force"):
            return 409, {"error": "Someone else is signed in", "code": "force-needed"}
        self.asleep = True
        return 200, {"ok": True}

    def system(self) -> dict:
        return {"os": "Windows 11 Pro 25H2", "uptime": 7500, "awake": self.awake,
                "memory": {"total": 16 * 2**30, "free": 4 * 2**30}, "cpu": {"name": "Test CPU", "load": 0.25},
                "disks": [{"name": "C:", "total": 500 * 2**30, "free": 100 * 2**30}],
                "tailscale": {"state": "on", "version": self.tailscale, "latest": "1.92.0", "canUpdate": True,
                              "updating": False, "updateFailed": False}}

    def stay_awake(self, on: bool) -> dict:
        self.awake = on
        return {"ok": True, "awake": on}

    def update_tailscale(self) -> dict:
        threading.Timer(3, lambda: setattr(self, "tailscale", "1.92.0")).start()
        return {"ok": True}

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

    def ask(self, seen: str) -> dict:
        with self.changed:
            self.changed.wait_for(lambda: str(self.revision) != seen, timeout=20)
            return {"revision": str(self.revision), "id": self.id, "prompt": self.kind, "image": PICTURE if self.id else ""}

    def status(self) -> dict:
        update = {"current": self.version, "state": "idle"}
        if self.version != "9.9.9":
            update.update(state="available", available="9.9.9")
        return {"name": "Office", "platform": "windows", "update": update, "lan": self.lan(),
                "power": ["sleep", "shutdown"]}

    def install(self) -> dict:
        threading.Timer(4, lambda: setattr(self, "version", "9.9.9")).start()
        return {"ok": True}


PC = Pc()


class LanPc(Pc):
    """A PC in the local network. Written from windows/host/HostLink.h, not from the code of the app."""

    PORT = 7444

    def __init__(self) -> None:
        super().__init__()
        self.version = "2.7.3"  # the first one with this feature
        self.passcode = "A3K9M7"
        self.key = ec.generate_private_key(ec.SECP256R1())
        self.sessions: dict[bytes, tuple[str, bytes, bytes, set[bytes]]] = {}
        self.allowed = False
        self.phones: set[tuple[str, str]] = set()
        self.question = ""
        self.seen = ""
        self.declined: list[str] = []
        self.shared: list[dict] = []
        self.subnet = "10.0.2.0/24"

    def want(self, question: str) -> None:
        """The user of the PC clicks Connect at the phone, or the question ends."""
        with self.changed:
            self.question = question
            self.changed.notify_all()

    @staticmethod
    def point(key) -> bytes:
        return key.public_bytes(Encoding.X962, PublicFormat.UncompressedPoint)[1:]

    @staticmethod
    def fingerprint(point: bytes) -> str:
        bits = int.from_bytes(hashlib.sha256(point).digest()[:20], "big")
        return "".join("0123456789ABCDEFGHJKMNPQRSTVWXYZ"[bits >> n & 31] for n in range(155, -1, -5))

    def url(self) -> str:
        return f"http://10.0.2.2:{self.PORT}/T/{self.passcode}.{self.fingerprint(self.point(self.key.public_key()))}"

    def hello(self, body: bytes) -> bytes:
        phone, phone_session = body[:64], body[64:]
        load = lambda raw: ec.EllipticCurvePublicKey.from_encoded_point(ec.SECP256R1(), b"\4" + raw)
        session, sid = ec.generate_private_key(ec.SECP256R1()), os.urandom(16)
        agree = lambda own, other: hashlib.sha256(own.exchange(ec.ECDH(), load(other))).digest()
        pc, pc_session = self.point(self.key.public_key()), self.point(session.public_key())
        salt = hashlib.sha256(b"tailremote-link-1" + pc + phone + phone_session + pc_session + sid).digest()
        secrets = agree(session, phone_session) + agree(self.key, phone_session) + agree(session, phone)
        root = hmac.digest(salt, secrets, "sha256")
        self.sessions[sid] = (self.fingerprint(phone), hmac.digest(root, b"phone\1", "sha256"),
                              hmac.digest(root, b"host\1", "sha256"), set())
        return pc + pc_session + sid

    def message(self, body: bytes) -> bytes | None:
        """The encrypted answer, or None for a session this PC does not know."""
        head, sid, nonce = body[:24], body[:16], bytes(4) + body[16:24]
        if sid not in self.sessions:
            return None
        phone, from_phone, from_host, used = self.sessions[sid]
        try:
            request = json.loads(AESGCM(from_phone).decrypt(nonce, body[24:], head))
        except InvalidTag:
            self.problems.append("A message could not be decrypted")
            return None
        if nonce in used:
            self.problems.append("A number was used twice")
        used.add(nonce)
        status, doc = self.handle(phone, request)
        return AESGCM(from_host).encrypt(nonce, json.dumps({"status": status, "body": doc}).encode(), head)

    def handle(self, phone: str, request: dict) -> tuple[int, dict]:
        action = request["action"]
        if request["token"] != self.passcode:
            return 401, {"error": "Wrong passcode", "code": "wrong-passcode"}
        if action == "status":
            return 200, {**self.status(), "name": "Studio"}
        if action == "asks":
            self.seen = request["seen"]
            with self.changed:
                self.changed.wait_for(lambda: self.question != request["seen"], timeout=20)
                return 200, {"ask": self.question}
        if action == "decline":
            self.declined.append(request["ask"])
            self.want("")
            return 200, {"ok": True}
        if action == "share":
            self.shared.append({"port": request["port"], "code": request.get("code")})
            if request["port"]:
                self.want("")
            return 200, {"ok": True}
        self.phones.add((phone, request["name"]))
        self.calls.append(action)
        if not self.allowed:
            return 403, {"error": "Not allowed", "code": "uac-not-allowed"}
        if action == "uac":
            return 200, self.ask(request["seen"])
        if action == "answer":
            self.reply({key: request[key] for key in ("id", "allow", "code")})
            return 200, {"ok": True}
        if action == "check":
            return 200, {"ok": True, "updateAvailable": True, "update": self.status()["update"]}
        if action == "install":
            return 200, self.install()
        if action == "power":
            return self.turn_off(request["power"])
        if action == "system":
            return 200, self.system()
        if action == "awake":
            return 200, self.stay_awake(request["on"])
        if action == "tailscale":
            return 200, self.update_tailscale()
        return 400, {"error": "Invalid request"}


LAN = LanPc()


class LanHandler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args) -> None:
        pass

    def do_POST(self) -> None:
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        if LAN.asleep:
            self.close_connection = True
            return
        for secret in (LAN.passcode, CODE):
            if secret.encode() in body:
                LAN.problems.append(f"{self.path} has a readable secret")
        answer = LAN.hello(body) if self.path == "/api/link/hello" else LAN.message(body)
        self.send_response(200 if answer else 401)
        answer = answer or b'{"code":"link-expired"}'
        self.send_header("Content-Length", str(len(answer)))
        self.end_headers()
        self.wfile.write(answer)

    def do_GET(self) -> None:
        LAN.problems.append(f"Request without encryption: {self.path}")
        self.send_response(401)
        self.send_header("Content-Length", "0")
        self.end_headers()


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
        if PC.asleep:
            self.close_connection = True
            return
        if url.path == "/api/status":
            return self.send(200, PC.status())
        if url.path == "/api/uac":
            query = parse_qs(url.query)
            PC.holds.append(query.get("hold", [""])[0])
            return self.send(200, PC.ask(query.get("seen", [""])[0]))
        if url.path == "/api/system":
            PC.calls.append(self.path)
            return self.send(200, PC.system())
        self.send(404, {"error": "Not found"})

    def do_POST(self) -> None:
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        PC.calls.append(self.path)
        if PC.asleep:
            self.close_connection = True
            return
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
            return self.send(200, {"ok": True, "updateAvailable": True, "update": PC.status()["update"]})
        if self.path == "/api/update/install":
            return self.send(200, PC.install())
        if self.path == "/api/power":
            return self.send(*PC.turn_off(json.loads(body)))
        if self.path == "/api/awake":
            return self.send(200, PC.stay_awake(json.loads(body)["on"]))
        if self.path == "/api/tailscale/update":
            return self.send(200, PC.update_tailscale())
        if self.path == "/api/wake":
            PC.wakes.append(json.loads(body))
            LAN.asleep = False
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
    lan = http.server.ThreadingHTTPServer(("0.0.0.0", LanPc.PORT), LanHandler)
    threading.Thread(target=lan.serve_forever, daemon=True).start()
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


def page_of_the_app() -> CDPClient:
    """The page that the app shows now. The emulator allows debugging every WebView."""
    pid = shell(f"pidof {APP}").strip()
    port = int(adb("forward", "tcp:0", f"localabstract:webview_devtools_remote_{pid}"))
    with urllib.request.urlopen(f"http://127.0.0.1:{port}/json/list", timeout=10) as answer:
        page = next(entry for entry in json.load(answer) if entry["type"] == "page")
    return CDPClient(f"ws://127.0.0.1:{port}/devtools/page/{page['id']}")


def share_screen(save, shot) -> None:
    """The phone shares its screen and watches itself, because nothing outside the emulator reaches it."""
    code = "A3K9M7"
    ip = until("the phone is in the Wi-Fi",
               lambda: re.search(r"inet (10\.0\.2\.\d+)", shell("ip -4 addr show wlan0", check=False))).group(1)
    url = f"http://{ip}:7444"
    shell(f"am force-stop {APP}")
    save({"id": "h-3", "url": f"{url}/t/{code}", "name": "This phone", "customName": True}, share_code=code)
    shell(f"am start -W -n {APP}/.MainActivity")
    sharing = lambda: "ScreenShareService" in shell(f"dumpsys activity services {APP}")
    notes = lambda: shell("dumpsys notification --noredact")

    tap("Settings")
    until("sharing is marked as beta", lambda: shows("Share this screen") and shows("Beta"))
    assert not sharing(), "The screen may only be shared after the user started it"
    tap("Share screen", "Button")
    # The button of Android is "START NOW" or "Start", depending on the version.
    answer = until("Android asks", lambda: next(
        (n for n in nodes() if re.fullmatch("start( now)?", n[0], re.I) and "Button" in n[1]), None))
    shot("15-share-question")
    shell(f"input tap {answer[2]} {answer[3]}")
    until("the app shows its address", lambda: shows(url) and shows(code), 20)
    assert sharing()
    shot("16-sharing")

    tap("Devices")
    tap("Refresh", "Button")
    tap("Connect", "Button")
    until("the phone knows that someone is watching", lambda: f"{ip} is watching" in notes(), 40)
    page = page_of_the_app()
    video = lambda: page.evaluate(
        "(() => { const v = document.querySelector('video'); return v ? [v.videoWidth, v.videoHeight, v.currentTime] : [0, 0, 0]; })()", "")
    first = until("the picture arrives", lambda: (lambda v: v if v[0] and v[2] > 0 else None)(video()), 30)
    assert first[0] < first[1], f"The phone stands upright, the picture is {first}"
    # Everything black would mean that Android hides the screen.
    bright = page.evaluate("""(() => { const v = document.querySelector('video'), c = document.createElement('canvas');
        c.width = c.height = 64; const g = c.getContext('2d'); g.drawImage(v, 0, 0, 64, 64);
        const d = g.getImageData(0, 0, 64, 64).data; let most = 0;
        for (let i = 0; i < d.length; i += 4) most = Math.max(most, d[i], d[i + 1], d[i + 2]); return most; })()""", "")
    assert bright > 60, f"The picture is black ({bright})"
    until("the picture moves on", lambda: video()[2] > first[2] + 1)
    assert page.evaluate("document.getElementById('viewOnly').hidden === false && document.getElementById('sound').hidden", "")
    shot("17-watching")

    # Android explains the full screen once, on top of everything.
    hint = next((n for n in nodes() if n[0].lower() == "got it"), None)
    if hint:
        # Its blue is a good place to compare the colours of the picture with those of the screen.
        raw = subprocess.run(["adb", "exec-out", "screencap"], check=True, capture_output=True).stdout
        width, height = struct.unpack("<II", raw[:8])
        x, y = hint[2] - 300, hint[3]
        real = list(raw[len(raw) - (width * height - y * width - x) * 4:][:3])
        seen = page.evaluate(f"""(() => {{ const v = document.querySelector('video'), c = document.createElement('canvas');
            c.width = c.height = 1; const g = c.getContext('2d');
            g.drawImage(v, {x / width} * v.videoWidth, {y / height} * v.videoHeight, 1, 1, 0, 0, 1, 1);
            return [...g.getImageData(0, 0, 1, 1).data].slice(0, 3); }})()""", "")
        print(f"The screen is {real} there, the picture {seen}")
        # The decoder of the emulator reads BT.709 as BT.601, which makes this blue up to 9 steps greener.
        assert max(abs(a - b) for a, b in zip(real, seen)) <= 12, "The colours of the picture are wrong"
        shell(f"input tap {hint[2]} {hint[3]}")
    shell("settings put system accelerometer_rotation 0 && settings put system user_rotation 1")
    until("the picture turns with the phone", lambda: (lambda v: v[0] > v[1])(video()), 20)
    shot("18-turned")
    shell("settings put system user_rotation 0")
    until("and back", lambda: (lambda v: 0 < v[0] < v[1])(video()), 20)
    page.close()

    # Turning the phone while another app is open is the usual case.
    size = lambda: (re.findall(r"screen (\d+)x(\d+)", shell("logcat -d -s TailRemote")) or [(0, 0)])[-1]
    shell("am start -W -a android.settings.SETTINGS")
    shell("settings put system user_rotation 1")
    until("the picture turns with another app", lambda: int(size()[0]) > int(size()[1]), 20)
    shell("settings put system user_rotation 0")
    until("and back with another app", lambda: 0 < int(size()[0]) < int(size()[1]), 20)

    shell("input keyevent KEYCODE_HOME")
    shell("cmd statusbar expand-notifications")
    shot("19-share-notification")
    # Android writes the buttons of notifications in capitals, depending on the version.
    stop = until("the notification can stop the sharing", lambda: next(
        (n for n in nodes() if n[0].lower() == "stop" and "Button" in n[1]), None))
    shell(f"input tap {stop[2]} {stop[3]}")
    until("Stop ends the sharing", lambda: not sharing(), 15)
    shell("cmd statusbar collapse")


def asked_by_pc(save, shot) -> None:
    """Connect on the PC brings up the question of Android, or a notification while the app is closed."""
    shell(f"am force-stop {APP}")
    LAN.allowed, LAN.asleep, LAN.passcode = False, False, "A3K9M7"
    save({"id": "h-2", "url": LAN.url(), "name": "Studio", "customName": True, "platform": "windows"},
         settings=json.dumps({"phonePresence": True}))
    shell(f"am start -W -n {APP}/.MainActivity")
    until("the app is open", lambda: find("Settings"), 60)
    sharing = lambda: "ScreenShareService" in shell(f"dumpsys activity services {APP}")
    note = lambda: "Studio wants to see this screen" in shell("dumpsys notification --noredact")
    button = lambda pattern: next((n for n in nodes() if re.fullmatch(pattern, n[0], re.I) and "Button" in n[1]), None)

    LAN.want("101")
    until("the open app shows the question of Android", lambda: button("start( now)?"), 20)
    until("the PC knows that the question arrived", lambda: LAN.seen == "101", 10)
    shot("20-asked")
    cancel = button("cancel")
    shell(f"input tap {cancel[2]} {cancel[3]}")
    until("a no reaches the PC", lambda: LAN.declined == ["101"], 15)
    assert not sharing() and not note()

    LAN.want("102")
    until("the question comes again", lambda: button("start( now)?"), 20)
    LAN.want("")
    until("and goes when the PC gives up", lambda: not button("start( now)?"), 20)

    shell("input keyevent KEYCODE_HOME")
    time.sleep(2)
    LAN.want("103")
    until("the closed app shows a notification", note, 20)
    shell("cmd statusbar expand-notifications")
    shot("21-asked-notification")
    decline = until("it can be declined there", lambda: button("decline"))
    shell(f"input tap {decline[2]} {decline[3]}")
    until("that no reaches the PC", lambda: LAN.declined[-1] == "103", 15)
    until("the notification is gone", lambda: not note(), 10)
    shell("cmd statusbar collapse")

    LAN.want("104")
    until("the next notification", note, 20)
    shell("cmd statusbar expand-notifications")
    tap("Studio wants to see this screen")
    start = until("one tap leads to the question of Android", lambda: button("start( now)?"), 30)
    shell(f"input tap {start[2]} {start[3]}")
    until("the phone tells the PC where to connect", lambda: any(s["port"] for s in LAN.shared), 20)
    assert sharing() and not note()
    shot("22-asked-sharing")
    # A second click while the phone shares needs no question.
    before = len(LAN.shared)
    LAN.want("105")
    until("a phone that shares answers by itself", lambda: len(LAN.shared) > before and not LAN.question, 15)
    assert not button("start( now)?")
    shell(f"am force-stop {APP}")


def swipe(x1: float, y1: float, x2: float, y2: float) -> None:
    """A quick swipe between two points, given as parts of the screen."""
    width, height = map(int, re.findall(r"(\d+)x(\d+)", shell("wm size"))[-1])
    # Reading the screen keeps the page busy for a moment, and Android takes a touch away from a busy page.
    time.sleep(1)
    shell(f"input swipe {int(x1 * width)} {int(y1 * height)} {int(x2 * width)} {int(y2 * height)} 200")


def info_page(pc: Pc, name: str, call: str, shot) -> None:
    """Opens the Info page of a PC and uses everything on it."""
    tap("Devices")
    tap(f"Options for {name}")
    tap("Info")
    until("the PC tells about itself", lambda: shows("Windows 11 Pro 25H2"), 20)
    shot("info")
    switch = until("the Stay awake switch", lambda: find("Stay awake", "Switch") or find("Stay awake", "Toggle"))
    shell(f"input tap {switch[2]} {switch[3]}")
    until("the PC stays awake", lambda: pc.awake, 15)
    asked = pc.calls.count(call)
    swipe(0.5, 0.25, 0.5, 0.75)
    until("pulling down asks the PC again", lambda: pc.calls.count(call) > asked, 15)
    for _ in range(2):
        swipe(0.5, 0.75, 0.5, 0.25)
    tap("Update Tailscale", "Button")
    until("Tailscale is up to date", lambda: shows("v1.92.0 · Up to date"), 40)
    shot("info-tailscale")
    shell("input keyevent KEYCODE_BACK")
    until("Back returns to the devices", lambda: find(f"Options for {name}") and not shows("Windows 11 Pro 25H2"))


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
        (folder / "hosts").write_text(f"127.0.0.1 localhost\n10.0.2.2 {NAME}\n", newline="\n")
        adb("push", str(folder / "hosts"), "/data/local/tmp/hosts")
        shell("chcon u:object_r:system_file:s0 /data/local/tmp/hosts && chmod 644 /data/local/tmp/hosts"
              " && mount -o bind /data/local/tmp/hosts /system/etc/hosts")
        added = "/data/misc/user/0/cacerts-added"
        shell(f"mkdir -p {added}")
        adb("push", str(folder / "cert.pem"), f"{added}/{cert_name}")
        shell(f"chown -R system:system {added} && chmod 755 {added} && chmod 644 {added}/{cert_name}")

        adb("install", "-r", apk)
        shell(f"pm grant {APP} android.permission.POST_NOTIFICATIONS")
        data = f"/data/data/{APP}"

        def save(*hosts: dict, **more: str) -> None:
            prefs = folder / "prefs.xml"
            prefs.write_text("<?xml version='1.0' encoding='utf-8' standalone='yes' ?>\n<map>"
                             + "".join(f'<string name="{name}">{escape(text)}</string>'
                                       for name, text in {"hosts": json.dumps(hosts), **more}.items()) + "</map>")
            shell(f"mkdir -p {data}/shared_prefs")
            adb("push", str(prefs), f"{data}/shared_prefs/tailremote_viewer.xml")
            shell(f"chown -R $(stat -c %u:%g {data}) {data}/shared_prefs && restorecon -R {data}")

        save({"id": "h-1", "url": ORIGIN, "name": "Office", "customName": True, "platform": "windows"})

        service = lambda: "isForeground=true" in shell(f"dumpsys activity services {APP}")

        shell(f"am start -W -n {APP}/.MainActivity")
        until("the app asks the PC for prompts", lambda: "110" in PC.holds, 60)

        def online() -> bool:
            if shows("v2.7.0 → v9.9.9"):
                return True
            # The first question can take too long while the emulator still starts, and the app asks only once.
            # Tailscale is not installed here, so a PC that did not answer yet needs it.
            if shows("Offline") or shows("Needs Tailscale"):
                tap("Refresh", "Button")
            return False

        until("the PC is online", online, 60)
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
        tap("Office asks for approval", "Button")  # the cards are closed at first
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
        tap("Office asks for approval", "Button")
        tap("Deny", "Button")
        until("Deny arrived", lambda: len(PC.replies) == 3, 15)
        assert PC.replies[2]["allow"] is False and PC.replies[2]["code"] == "", PC.replies[2]

        tap("Devices")
        shot("8-updates")
        tap("Options for Office")
        tap("Update to v9.9.9")
        until("the PC installs the update", lambda: "/api/update/install" in PC.calls, 20)
        # Without internet the app cannot say whether this is the newest version.
        until("the app shows the new version", lambda: shows("network · v9.9.9"), 40)
        shot("9-updated")

        info_page(PC, "Office", "/api/system", lambda name: shot(f"9-{name}"))
        swipe(0.85, 0.8, 0.15, 0.8)  # below the devices, which have their own swipe
        until("a swipe opens the next page", lambda: shows("No open prompts"))
        swipe(0.15, 0.8, 0.85, 0.8)
        until("and back", lambda: find("Options for Office"))

        tap("Settings")
        language = lambda text: until(f"'{text}' is on screen", lambda: next((n for n in nodes() if n[0].startswith(text)), None))
        row = language("Language")
        shell(f"input tap {row[2]} {row[3]}")
        tap("Deutsch")
        until("the app speaks German", lambda: find("Geräte") and find("Einstellungen"))
        shot("9-german")
        row = language("Sprache")
        shell(f"input tap {row[2]} {row[3]}")
        tap("English")
        until("the app speaks English again", lambda: find("Devices"))

        # Installing over the running app must not end the notifications.
        adb("install", "-r", apk)
        until("the service is back after an app update", service, 40)

        # The same without Tailscale. The app only knows what the QR code of the PC has.
        shell(f"am force-stop {APP}")
        save({"id": "h-2", "url": LAN.url(), "name": "10.0.2.2", "customName": False})
        shell(f"am start -W -n {APP}/.MainActivity")
        until("the PC in the local network is online", lambda: shows("Studio") and shows("v2.7.3 → v9.9.9"), 60)
        tap("Requests")
        until("the PC has to allow the phone", lambda: shows("Allow this phone in TailRemote on Studio"), 20)
        shot("10-lan-refused")
        assert len(LAN.phones) == 1 and next(iter(LAN.phones))[1], LAN.phones
        LAN.allowed = True
        until("the PC in the local network may be answered", lambda: shows("Ready"), 20)
        LAN.show("credentials")
        until("its prompt appears", lambda: shows("Studio asks for approval"), 20)
        tap("Studio asks for approval", "Button")
        LAN.replies.append({})  # accept the first code
        LAN.sessions.clear()  # as after a restart of the PC
        field = until("the field for the code", lambda: next((n for n in nodes() if "EditText" in n[1]), None))
        shell(f"input tap {field[2]} {field[3]}")
        time.sleep(1.5)
        shell(f"input text {CODE}")
        shell("input keyevent KEYCODE_ENTER")
        until("the reply arrived over LAN", lambda: len(LAN.replies) == 2, 15)
        assert LAN.replies[1]["allow"] is True and LAN.replies[1]["code"] == CODE, LAN.replies
        until("the prompt closes", lambda: shows("No open prompts"), 20)
        tap("Devices")
        tap("Options for Studio")
        tap("Update to v9.9.9")
        until("the PC installs the update over LAN", lambda: "install" in LAN.calls, 20)
        until("the app shows the new version", lambda: shows("network · v9.9.9"), 40)

        info_page(LAN, "Studio", "system", lambda name: shot(f"10-lan-{name}"))

        # Turning the PC off and on again.
        tap("Devices")
        tap("Options for Studio")
        tap("Shut down")
        shot("11-lan-shutdown")
        tap("Tap again to shut down")
        until("the PC says that someone else is signed in", lambda: shows("Someone else is signed in on Studio"), 15)
        tap("Options for Studio")
        tap("Shut down")
        tap("Tap again to shut down")
        until("the PC shuts down anyway", lambda: LAN.asleep, 15)
        until("it can be woken", lambda: find("Wake up", "Button"), 40)
        assert [r["force"] for r in LAN.power] == [False, True], LAN.power
        shot("12-lan-off")
        # The emulator is in this network, so the phone wakes the PC itself.
        tap("Wake up", "Button")
        until("the phone waits for the PC", lambda: shows("Waking up"), 15)
        LAN.asleep = False
        until("the PC is back", lambda: shows("Same network · v9.9.9"), 40)
        assert not PC.wakes, PC.wakes

        LAN.passcode = "B4M7N9"
        tap("Devices")
        tap("Options for Studio")
        tap("Check for updates")
        until("the app asks for the new QR code", lambda: shows("Studio has a new QR code"), 20)
        shot("13-lan-passcode")
        assert len(LAN.phones) == 1, LAN.phones

        # A PC in another network is woken by a PC that is on there.
        shell(f"am force-stop {APP}")
        LAN.passcode, LAN.subnet, LAN.asleep = "A3K9M7", PC.subnet, True
        save({"id": "h-1", "url": ORIGIN, "name": "Office", "customName": True, "platform": "windows"},
             {"id": "h-2", "url": LAN.url(), "name": "Studio", "customName": True, "lan": LAN.lan()})
        shell(f"am start -W -n {APP}/.MainActivity")
        until("one PC is online", lambda: shows("Other network · v9.9.9"), 60)
        tap("Wake up", "Button")
        until("the other PC sends the packet", lambda: len(PC.wakes) == 1, 20)
        assert PC.wakes[0] == {"mac": "AA:BB:CC:DD:EE:01", "broadcast": "192.168.77.255"}, PC.wakes
        tap("Options for Office")
        tap("Sleep")
        until("the app warns that nothing here can wake it", lambda: shows("Put Office to sleep anyway?"), 20)
        tap("Sleep", "Button")
        until("the PC goes to sleep", lambda: PC.asleep, 15)
        until("it can be woken", lambda: find("Wake up", "Button"), 40)
        shot("14-asleep")

        share_screen(save, shot)
        asked_by_pc(save, shot)

        stored = shell(f"grep -r {CODE} {data} || true")
        assert not stored.strip(), f"The code was saved: {stored}"
        assert not PC.problems and not LAN.problems, PC.problems + LAN.problems
        crash = [line for line in adb("logcat", "-d").splitlines()
                 # The app itself in Java and in native code. The tools of this test may crash too.
                 if f"AndroidRuntime: Process: {APP}," in line or f">>> {APP} <<<" in line
                 or f"ANR in {APP}" in line or ("chromium" in line and "Uncaught" in line)]
        assert not crash, crash
    print("Android emulator test: OK")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (SystemExit, AssertionError) as error:
        if not isinstance(error, SystemExit) or error.code:
            print(f"{error}\nReplies: {PC.replies}\nCalls: {PC.calls}\nProblems: {PC.problems}\n"
                  f"LAN replies: {LAN.replies}\nCalls: {LAN.calls}\nProblems: {LAN.problems}", file=sys.stderr)
            Path(sys.argv[2]).mkdir(parents=True, exist_ok=True)
            with open(Path(sys.argv[2]) / "failure.png", "wb") as f:
                f.write(subprocess.run(["adb", "exec-out", "screencap", "-p"], capture_output=True).stdout)
            print("\n".join(str(n) for n in nodes()), file=sys.stderr)
            print(adb("logcat", "-d", "-s", "TailRemote", check=False)[-3000:], file=sys.stderr)
            print("\n".join(line for line in adb("logcat", "-d", check=False).splitlines()
                            if re.search(r"tailremote|AndroidRuntime: |chromium", line, re.I) and " D " not in line)[-6000:], file=sys.stderr)
            sys.exit(1)
        raise
