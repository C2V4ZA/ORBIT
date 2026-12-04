#!/usr/bin/env python3
"""ORBIT 1.5 cloud manager: 24/7 servers for every player (docs/CLOUD.md).

A console asks for a server over HTTP; the manager starts one small orbit-cloud host for it
(about 7 MB RAM, a few KB on disk, pictures limited per server), lets it create the server in
the player's language and answers with the invitation code. The console joins with it at once
and the host makes that first person the server's Admin. The manager keeps every host running
(restart after a crash, start after a reboot) and removes servers nobody ever joined.

  POST /v1/create  {"name": "...", "lang": "de", "full": true}
       -> {"ok": true, "invite": "XXXXX-XXXXX-XXXXX-XXXXX"}
       -> {"ok": false, "error": "full" | "limit" | "name" | "busy" | "failed"}
  GET  /v1/status  -> {"servers": n, "max": m, "running": r}

Privacy: no IP address is stored or logged. The per-day limit counts requests per address with
a random key that is replaced every day and kept only in memory.
Python standard library only.
"""
import argparse
import hashlib
import hmac
import json
import logging
import os
import re
import secrets
import shutil
import signal
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

log = logging.getLogger("orbit-cloud-manager")
NAME_RE = re.compile(r"^[^\x00-\x1f\x7f]{1,64}$")
LANG_RE = re.compile(r"^[A-Za-z]{2,3}(-[A-Za-z]{2,4})?$")


class Manager:
    def __init__(self, a):
        self.a = a
        self.root = a.root
        self.lock = threading.Lock()          # state + process table
        self.create_lock = threading.Lock()   # one creation at a time
        self.procs = {}                       # id -> (Popen, started_at)
        self.fails = {}                       # id -> recent crash count
        self.day = None
        self.day_key = b""
        self.day_count = {}
        self.stopping = False
        os.makedirs(self.root, mode=0o700, exist_ok=True)
        self.state_path = os.path.join(self.root, "servers.json")
        self.state = self.load()

    # ---------- state ----------
    def load(self):
        try:
            with open(self.state_path) as f:
                s = json.load(f)
            if isinstance(s, dict) and isinstance(s.get("servers"), dict):
                return s
        except (OSError, ValueError):
            pass
        return {"next": 1, "servers": {}}

    def save(self):
        tmp = self.state_path + ".tmp"
        with open(tmp, "w") as f:
            json.dump(self.state, f)
        os.replace(tmp, self.state_path)

    def dir_of(self, sid):
        return os.path.join(self.root, str(sid))

    # ---------- processes ----------
    def start(self, sid):
        info = self.state["servers"][str(sid)]
        d = self.dir_of(sid)
        env = dict(os.environ)
        if self.a.lang_dir:
            env["ORBIT_LANG_DIR"] = self.a.lang_dir
        lp = os.path.join(d, "host.log")
        if os.path.exists(lp) and os.path.getsize(lp) > 64 * 1024:  # keep the disk use in KB
            os.truncate(lp, 0)
        logf = open(lp, "ab")
        p = subprocess.Popen([self.a.bin, d, self.a.relay, self.a.host_name, str(info["port"]),
                              str(self.a.picture_kb)], stdout=logf, stderr=logf,
                             stdin=subprocess.DEVNULL, env=env, close_fds=True)
        logf.close()
        self.procs[sid] = (p, time.time())

    def stop(self, sid):
        entry = self.procs.pop(sid, None)
        if entry:
            p = entry[0]
            p.terminate()
            try:
                p.wait(10)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()

    def supervise(self):
        """start every known host; restart crashed ones (backoff), remove unclaimed old ones"""
        last_clean = 0
        while not self.stopping:
            with self.lock:
                for key in list(self.state["servers"]):
                    sid = int(key)
                    entry = self.procs.get(sid)
                    if entry and entry[0].poll() is None:
                        continue
                    if entry:  # crashed
                        n = self.fails.get(sid, 0) + 1
                        self.fails[sid] = n
                        log.warning("host %d stopped (exit %s), restart %d", sid, entry[0].returncode, n)
                        if time.time() - entry[1] < min(300, 5 * n):
                            continue  # back off a little
                    if os.path.isdir(self.dir_of(sid)):
                        self.start(sid)
                self.removals()
                if time.time() - last_clean > 3600:
                    last_clean = time.time()
                    self.clean()
            time.sleep(2)

    def removals(self):
        """operator: an empty file ROOT/remove/<id> deletes that 24/7 server (orbit-servers-ctl)"""
        rd = os.path.join(self.root, "remove")
        try:
            names = os.listdir(rd)
        except OSError:
            return
        for name in names:
            os.unlink(os.path.join(rd, name))
            if name.isdigit() and name in self.state["servers"]:
                log.info("removing server %s (operator)", name)
                self.stop(int(name))
                shutil.rmtree(self.dir_of(int(name)), ignore_errors=True)
                del self.state["servers"][name]
                self.save()

    def clean(self):
        """servers nobody joined within a day are removed (the code went to one console only)"""
        now = time.time()
        for key, info in list(self.state["servers"].items()):
            sid = int(key)
            claimed = not os.path.exists(os.path.join(self.dir_of(sid), "claim"))
            if not claimed and now - info["created"] > self.a.unclaimed_hours * 3600:
                log.info("removing unclaimed server %d", sid)
                self.stop(sid)
                shutil.rmtree(self.dir_of(sid), ignore_errors=True)
                del self.state["servers"][key]
                self.save()

    # ---------- spool commands ----------
    def ask(self, sid, line, timeout=20):
        cmd = os.path.join(self.dir_of(sid), "cmd")
        name = "m%d%s" % (os.getpid(), secrets.token_hex(4))
        tmp = os.path.join(cmd, name + ".part")
        with open(tmp, "w") as f:
            f.write(line + "\n")
        os.replace(tmp, os.path.join(cmd, name + ".cmd"))
        out = os.path.join(cmd, name + ".out")
        end = time.time() + timeout
        while time.time() < end:
            if os.path.exists(out):
                with open(out) as f:
                    text = f.read()
                os.unlink(out)
                return text
            time.sleep(0.1)
        return ""

    # ---------- requests ----------
    def allowed(self, addr):
        today = time.strftime("%Y-%m-%d", time.gmtime())
        if today != self.day:
            self.day, self.day_key, self.day_count = today, secrets.token_bytes(32), {}
        h = hmac.new(self.day_key, addr.encode(), hashlib.sha256).digest()[:8]
        n = self.day_count.get(h, 0)
        if n >= self.a.per_day:
            return False
        self.day_count[h] = n + 1
        return True

    def create(self, name, lang, full, addr):
        if not NAME_RE.match(name) or len(name.encode()) > 64 or not name.strip():
            return {"ok": False, "error": "name"}
        if not LANG_RE.match(lang):
            lang = "en"
        if not self.create_lock.acquire(timeout=30):
            return {"ok": False, "error": "busy"}
        try:
            with self.lock:
                if len(self.state["servers"]) >= self.a.max_servers:
                    return {"ok": False, "error": "full"}
                if not self.allowed(addr):
                    return {"ok": False, "error": "limit"}
                sid = self.state["next"]
                self.state["next"] = sid + 1
                port = self.a.port_base + sid
                d = self.dir_of(sid)
                os.makedirs(os.path.join(d, "cmd"), mode=0o700, exist_ok=True)
                if self.a.directory_cfg and os.path.exists(self.a.directory_cfg):
                    shutil.copy(self.a.directory_cfg, os.path.join(d, "directory.cfg"))
                self.state["servers"][str(sid)] = {"port": port, "created": int(time.time())}
                self.save()
                self.start(sid)
            ready = self.ask(sid, "status", 15)
            made = ready and self.ask(sid, "create-for %s %s %s" % (lang, "full" if full else "simple", name), 20)
            m = re.match(r"OK server (\d+)", made or "")
            code = self.ask(sid, "invite %s" % m.group(1), 25) if m else ""
            c = re.match(r"OK ([A-Z0-9-]{23}) ", code or "")
            if not c:
                log.warning("server %d could not be prepared", sid)
                with self.lock:
                    self.stop(sid)
                    shutil.rmtree(d, ignore_errors=True)
                    self.state["servers"].pop(str(sid), None)
                    self.save()
                return {"ok": False, "error": "failed"}
            log.info("server %d created (%s, %s)", sid, lang, "full" if full else "simple")
            return {"ok": True, "invite": c.group(1)}
        finally:
            self.create_lock.release()

    def status(self):
        """numbers only: how many 24/7 servers, RAM and disk they use together"""
        with self.lock:
            pids = [p.pid for p, _ in self.procs.values() if p.poll() is None]
            count = len(self.state["servers"])
        ram = 0
        for pid in pids:
            try:
                with open("/proc/%d/status" % pid) as f:
                    ram += next((int(l.split()[1]) for l in f if l.startswith("VmRSS:")), 0)
            except OSError:
                pass
        disk = 0
        for base, _, files in os.walk(self.root):
            for name in files:
                try:
                    disk += os.path.getsize(os.path.join(base, name))
                except OSError:
                    pass
        return {"servers": count, "max": self.a.max_servers, "running": len(pids),
                "ram_kb": ram, "disk_kb": disk // 1024}


def make_handler(m):
    class H(BaseHTTPRequestHandler):
        server_version = "orbit-cloud-manager"
        sys_version = ""

        def log_message(self, *args):  # never log addresses
            pass

        def reply(self, code, obj):
            body = json.dumps(obj).encode()
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Connection", "close")
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            if self.path == "/v1/status":
                self.reply(200, m.status())
            else:
                self.reply(404, {"ok": False})

        def do_POST(self):
            if self.path != "/v1/create":
                return self.reply(404, {"ok": False})
            try:
                n = int(self.headers.get("Content-Length", "0"))
                if n <= 0 or n > 2048:
                    raise ValueError
                q = json.loads(self.rfile.read(n).decode("utf-8"))
                name, lang, full = str(q.get("name", "")), str(q.get("lang", "en")), bool(q.get("full", True))
            except (ValueError, UnicodeDecodeError, AttributeError):
                # 1.5.1: logged (never the address) - a console with a broken request is visible now
                log.warning("create refused: unreadable request (Content-Length %r)",
                            self.headers.get("Content-Length", "")[:12])
                return self.reply(400, {"ok": False, "error": "name"})
            try:
                r = m.create(name, lang, full, self.client_address[0])
            except Exception:  # noqa: BLE001 - one bad request must not take the manager down
                log.exception("create failed")
                r = {"ok": False, "error": "failed"}
            if not r.get("ok"):
                log.warning("create refused: %s", r.get("error"))
            try:
                self.reply(200, r)
            except OSError:
                log.warning("create: the console closed the connection before the reply")
    return H


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--bin", default="/opt/orbit/bin/orbit-cloud")
    ap.add_argument("--root", default="/var/lib/orbit-servers")
    ap.add_argument("--relay", required=True, help="RELAY_HOST:PORT the hosts register at")
    ap.add_argument("--listen", default="0.0.0.0")
    ap.add_argument("--port", type=int, default=8471)
    ap.add_argument("--host-name", default="ORBIT Cloud")
    ap.add_argument("--max-servers", type=int, default=150)
    ap.add_argument("--per-day", type=int, default=3, help="new servers per address per day")
    ap.add_argument("--picture-kb", type=int, default=16384, help="picture storage per server")
    ap.add_argument("--unclaimed-hours", type=float, default=24)
    ap.add_argument("--port-base", type=int, default=32000)
    ap.add_argument("--lang-dir", default="")
    ap.add_argument("--directory-cfg", default="", help="directory.cfg copied into every host (Discover)")
    a = ap.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s")
    m = Manager(a)
    threading.Thread(target=m.supervise, daemon=True).start()
    srv = ThreadingHTTPServer((a.listen, a.port), make_handler(m))
    srv.daemon_threads = True

    def bye(*_):
        m.stopping = True
        threading.Thread(target=srv.shutdown, daemon=True).start()
    signal.signal(signal.SIGTERM, bye)
    signal.signal(signal.SIGINT, bye)
    log.info("orbit-cloud-manager ready on %s:%d (%d servers)", a.listen, a.port, len(m.state["servers"]))
    srv.serve_forever()
    with m.lock:
        for sid in list(m.procs):
            m.stop(sid)


if __name__ == "__main__":
    main()
