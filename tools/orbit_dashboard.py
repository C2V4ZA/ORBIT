#!/usr/bin/env python3
"""ORBIT operator dashboard for the cloud server (docs/CLOUD.md).

Listens on 127.0.0.1 only: it is reached through an SSH tunnel with the operator's key
(tools/orbit-dashboard.ps1), never from the internet. It shows counts only:
  * apps per day   - from orbit-dird's usage.json (anonymous daily count, see usage_note there)
  * relay          - consoles registered at the relay right now, active connections
  * ORBIT Lounge   - servers of orbit-cloud with members / online
  * Discover       - communities listed by orbit-dird
No address, name or message is shown or stored here.

  orbit_dashboard.py --port 8480 --cloud /var/lib/orbit-cloud --dird /var/lib/orbit-dird
"""
import argparse, html, json, os, socket, threading, time, uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ARGS = None
HISTORY = {}  # hour -> {"hosts": max, "pipes": max}, in memory (restarts start a new curve)


def relay_status(port):
    try:
        with socket.create_connection(('127.0.0.1', port), timeout=3) as s:
            s.sendall(b'ORBIT-RELAY 1 STATUS -\n')
            data = b''
            while not data.endswith(b'\n'):
                chunk = s.recv(65536)
                if not chunk:
                    break
                data += chunk
        st = json.loads(data)
        return {'ok': True, 'hosts': len(st.get('hosts', {})), 'pipes': st.get('pipes', 0)}
    except (OSError, ValueError):
        return {'ok': False, 'hosts': 0, 'pipes': 0}


def cloud_status(path):
    cmd = os.path.join(path, 'cmd')
    name = 'dash-' + uuid.uuid4().hex[:8]
    try:
        with open(os.path.join(cmd, name + '.cmd'), 'w') as f:
            f.write('status\n')
    except OSError:
        return None
    out = os.path.join(cmd, name + '.out')
    for _ in range(60):
        if os.path.exists(out):
            with open(out) as f:
                text = f.read()
            os.unlink(out)
            servers = []
            relay = False
            for line in text.splitlines():
                if line.startswith('relay '):
                    relay = '(online)' in line
                if line.startswith('server '):
                    p = line.split('\t')
                    servers.append({'id': p[0][7:], 'members': int(p[1].split()[1]),
                                    'online': int(p[2].split()[1]), 'name': p[3]})
            return {'relay': relay, 'servers': servers}
        time.sleep(0.1)
    try:
        os.unlink(os.path.join(cmd, name + '.cmd'))
    except OSError:
        pass
    return None


def dird_status(path):
    out = {'days': {}, 'listed': 0, 'hosts': 0}
    try:
        with open(os.path.join(path, 'usage.json')) as f:
            out['days'] = json.load(f).get('days', {})
    except (OSError, ValueError):
        pass
    try:
        with open(os.path.join(path, 'dird.json')) as f:
            st = json.load(f)
        now = time.time()
        live = [h for h in st.get('hosts', []) if now - h.get('last_seen', 0) < 3600]
        out['hosts'] = len(live)
        out['listed'] = sum(len(h.get('communities', [])) for h in live)
    except (OSError, ValueError):
        pass
    return out


def servers_status(port):
    """1.5: the 24/7 servers of players (orbit_cloud_manager.py on this machine)"""
    try:
        import urllib.request
        with urllib.request.urlopen('http://127.0.0.1:%d/v1/status' % port, timeout=3) as r:
            return json.loads(r.read().decode())
    except (OSError, ValueError):
        return None


def collect():
    r = relay_status(ARGS.relay_port)
    hour = time.strftime('%Y-%m-%d %H:00')
    h = HISTORY.setdefault(hour, {'hosts': 0, 'pipes': 0})
    h['hosts'] = max(h['hosts'], r['hosts'])
    h['pipes'] = max(h['pipes'], r['pipes'])
    while len(HISTORY) > 72:
        del HISTORY[min(HISTORY)]
    return {'relay': r, 'cloud': cloud_status(ARGS.cloud), 'dird': dird_status(ARGS.dird),
            'servers': servers_status(ARGS.servers_port),
            'time': time.strftime('%d.%m.%Y %H:%M:%S')}


def bars(points, unit):
    if not points:
        return '<p class="dim">Noch keine Daten.</p>'
    top = max(v for _, v in points) or 1
    w = 640
    bw = max(4, w // max(len(points), 1) - 4)
    out = [f'<svg viewBox="0 0 {w} 150" class="chart" role="img">']
    for i, (label, v) in enumerate(points):
        x = i * (bw + 4)
        hgt = int(110 * v / top)
        out.append(f'<rect x="{x}" y="{120 - hgt}" width="{bw}" height="{hgt}" rx="2"><title>'
                   f'{html.escape(label)}: {v} {unit}</title></rect>')
    out.append(f'<text x="0" y="140">{html.escape(points[0][0])}</text>')
    out.append(f'<text x="{w}" y="140" text-anchor="end">{html.escape(points[-1][0])}</text>')
    out.append('</svg>')
    return ''.join(out)


def page(d):
    days = sorted(d['dird']['days'].items())[-30:]
    today = days[-1][1] if days else 0
    week = max((v for _, v in days[-7:]), default=0)
    cloud = d['cloud']
    sv = d.get('servers')
    servers = cloud['servers'] if cloud else []
    members = sum(s['members'] for s in servers)
    online = sum(s['online'] for s in servers)
    rows = ''.join(f'<tr><td>{html.escape(s["name"])}</td><td>{s["members"]}</td><td>{s["online"]}</td>'
                   f'<td>{s["id"]}</td></tr>' for s in servers) or '<tr><td colspan="4">keine</td></tr>'
    ok = lambda b: '<b class="ok">online</b>' if b else '<b class="bad">offline</b>'
    hours = sorted(HISTORY.items())
    tile = lambda v, t, s='': f'<div class="tile"><div class="v">{v}</div><div class="t">{t}</div><div class="s">{s}</div></div>'
    return f'''<!DOCTYPE html><html lang="de"><head><meta charset="utf-8">
<meta http-equiv="refresh" content="60"><title>ORBIT Dashboard</title>
<style>
body{{margin:0;font:15px system-ui,sans-serif;background:#0b0e1a;color:#e8ebf7}}
main{{max-width:980px;margin:auto;padding:28px}}
h1{{font-size:22px;margin:0 0 4px}} h2{{font-size:16px;margin:28px 0 10px;color:#aab3d6}}
.dim{{color:#7c86ad}} .tiles{{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px}}
.tile{{background:#151a2e;border:1px solid #232a47;border-radius:12px;padding:16px}}
.v{{font-size:34px;font-weight:700}} .t{{margin-top:4px}} .s{{color:#7c86ad;font-size:13px}}
table{{width:100%;border-collapse:collapse;background:#151a2e;border-radius:12px;overflow:hidden}}
td,th{{padding:9px 12px;text-align:left;border-bottom:1px solid #232a47}} th{{color:#aab3d6;font-weight:600}}
.chart{{width:100%;background:#151a2e;border-radius:12px;padding:12px;box-sizing:border-box}}
.chart rect{{fill:#6c7cff}} .chart text{{fill:#7c86ad;font-size:11px}}
.ok{{color:#4cd68a}} .bad{{color:#ff6b6b}}
</style></head><body><main>
<h1>ORBIT Dashboard</h1><div class="dim">Stand {d["time"]} · aktualisiert sich jede Minute · nur Zahlen, keine Adressen oder Namen</div>
<h2>Nutzer</h2><div class="tiles">
{tile(today, "ORBIT-Apps heute", "verschiedene Apps, die Discover geladen haben")}
{tile(week, "bester Tag (7 Tage)", "höchste Tageszahl der letzten Woche")}
{tile(members, "Mitglieder auf dem Cloud-Server", f"{online} gerade online")}
{tile(d["relay"]["hosts"], "Konsolen am Relay", f'{d["relay"]["pipes"]} aktive Verbindungen')}
</div>
<h2>24/7-Server der Spieler</h2><div class="tiles">
{tile(sv["servers"] if sv else "–", "24/7-Server", f'von maximal {sv["max"]} · {sv["running"]} laufen' if sv else "Manager nicht erreichbar")}
{tile(f'{sv["ram_kb"] / 1024:.0f} MB' if sv else "–", "RAM zusammen", f'{sv["ram_kb"] / max(1, sv["running"]) / 1024:.1f} MB pro Server' if sv else "")}
{tile(f'{sv["disk_kb"] / 1024:.1f} MB' if sv else "–", "Speicher zusammen", f'{sv["disk_kb"] / max(1, sv["servers"]):.0f} KB pro Server' if sv else "")}
</div>
<h2>ORBIT-Apps pro Tag (30 Tage)</h2>{bars(days, "Apps")}
<h2>Konsolen am Relay pro Stunde (seit Dashboard-Start)</h2>{bars([(k[5:], v["hosts"]) for k, v in hours], "Konsolen")}
<h2>Cloud-Server</h2><table><tr><th>Server</th><th>Mitglieder</th><th>online</th><th>Nr.</th></tr>{rows}</table>
<h2>Dienste</h2><div class="tiles">
{tile(ok(d["relay"]["ok"]), "Relay (Port 31400)")}
{tile(ok(cloud is not None), "ORBIT Cloud", "mit Relay " + ("verbunden" if cloud and cloud["relay"] else "nicht verbunden"))}
{tile(d["dird"]["listed"], "Communities in Discover", f'von {d["dird"]["hosts"]} Hosts')}
</div>
<p class="dim">Zählweise: Jede ORBIT-App mit Discover lädt die Liste etwa alle 10 Minuten. Pro Tag zählt der
Dienst verschiedene Absender mit einem täglich neuen Zufallsschlüssel. Gespeichert wird nur die Zahl. Mehrere
Konsolen im selben Heimnetz zählen als eine.</p>
</main></body></html>'''


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == '/api':
            body, kind = json.dumps(collect()).encode(), 'application/json'
        elif self.path in ('/', '/index.html'):
            body, kind = page(collect()).encode(), 'text/html; charset=utf-8'
        else:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type', kind)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass


def main():
    global ARGS
    ap = argparse.ArgumentParser(description='ORBIT operator dashboard (127.0.0.1 only)')
    ap.add_argument('--servers-port', type=int, default=8471)
    ap.add_argument('--port', type=int, default=8480)
    ap.add_argument('--relay-port', type=int, default=31400)
    ap.add_argument('--cloud', default='/var/lib/orbit-cloud')
    ap.add_argument('--dird', default='/var/lib/orbit-dird')
    ARGS = ap.parse_args()
    def sampler():  # relay curve also while nobody looks at the page
        while True:
            try:
                collect()
            except Exception:
                pass
            time.sleep(300)
    threading.Thread(target=sampler, daemon=True).start()
    srv = ThreadingHTTPServer(('127.0.0.1', ARGS.port), Handler)
    print(f'dashboard on http://127.0.0.1:{ARGS.port}', flush=True)
    srv.serve_forever()


if __name__ == '__main__':
    main()
