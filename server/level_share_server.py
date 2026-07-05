#!/usr/bin/env python3
## Mini-service de PARTAGE DE NIVEAUX RICOCHEY — un fichier, stdlib seulement.
##   POST /api/levels        (JSON du pack, 512 Ko max)  -> {"code": "K4TZ9W"}
##   GET  /api/levels/<code>                             -> le pack JSON
## Stockage : un fichier par code dans $RICOCHEY_STORE (défaut ~/ricochey-levels).
## Usage : python3 level_share_server.py [--local]   (PORT env, défaut 8787 ; --local = 127.0.0.1)
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json, os, random, sys

STORE = os.environ.get("RICOCHEY_STORE", os.path.expanduser("~/ricochey-levels"))
PORT = int(os.environ.get("PORT", "8787"))
MAX = 512 * 1024
ALPHA = "ABCDEFGHJKMNPQRSTUVWXYZ23456789"   # pas de I/L/O/0/1 (codes lisibles à voix haute)
os.makedirs(STORE, exist_ok=True)

class H(BaseHTTPRequestHandler):
    def _send(self, code, obj=None, raw=None):
        body = raw if raw is not None else json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        p = self.path.rstrip("/").split("/")
        if len(p) >= 3 and p[-2] == "levels":
            code = "".join(c for c in p[-1].upper() if c.isalnum())[:12]
            f = os.path.join(STORE, code + ".json")
            if code and os.path.isfile(f):
                return self._send(200, raw=open(f, "rb").read())
        return self._send(404, {"error": "not found"})

    def do_POST(self):
        if not self.path.rstrip("/").endswith("/levels"):
            return self._send(404, {"error": "not found"})
        n = int(self.headers.get("Content-Length", "0"))
        if n <= 0 or n > MAX:
            return self._send(413, {"error": "too big"})
        try:
            data = json.loads(self.rfile.read(n))
            assert isinstance(data, dict) and isinstance(data.get("levels"), list) and len(data["levels"]) > 0
        except Exception:
            return self._send(400, {"error": "bad pack"})
        f = None
        for _ in range(50):
            code = "".join(random.choice(ALPHA) for _ in range(6))
            f = os.path.join(STORE, code + ".json")
            if not os.path.exists(f):
                break
        with open(f, "w") as fh:
            json.dump(data, fh)
        return self._send(200, {"code": code})

    def log_message(self, *a):
        pass

print("ricochey level-share sur :%d store=%s" % (PORT, STORE), flush=True)
ThreadingHTTPServer(("127.0.0.1" if "--local" in sys.argv else "0.0.0.0", PORT), H).serve_forever()
