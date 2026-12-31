"""Loopback-only adapter for the same MOCD Studio UI and --source worker as Windows."""
import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import re
import secrets
import subprocess
import threading
import webbrowser

ROOT = Path(__file__).resolve().parents[1]
UI = ROOT / "MOCD/Studio"
CLI = ROOT / ".work/linux/bin/mocd"


def page():
    def asset(name):
        return (UI / name).read_text(encoding="utf-8-sig")

    cases = json.dumps(json.loads(asset("Cases.json")), ensure_ascii=False).replace("<", "\\u003c")
    script = ("const verify=false;\nconst cases=" + cases + ";\n"
              + Path(__file__).with_name("bridge.js").read_text("utf8") + "\n" + asset("Quick.js"))
    return (asset("Quick.html").replace("default-src 'none';", "default-src 'none'; connect-src 'self';")
            .replace("@STYLE@", asset("Quick.css")).replace("@SCRIPT@", script)).encode()


class Studio(ThreadingHTTPServer):
    def __init__(self):
        super().__init__(("127.0.0.1", 0), Handler)
        self.host = f"127.0.0.1:{self.server_port}"
        self.path = "/" + secrets.token_urlsafe(32) + "/"
        self.url = "http://" + self.host + self.path
        self.html = page()
        self.lock = threading.Lock()
        self.jobs = {}

    def stop(self, key):
        with self.lock:
            if key in self.jobs:
                self.jobs[key].kill()

    def diagnose(self, key, data):
        with self.lock:
            if self.jobs:
                return {"error": "另一个诊断正在运行，请稍后再试。"}
            proc = subprocess.Popen([CLI, "--source"], cwd=ROOT, stdin=subprocess.PIPE,
                                    stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
            self.jobs[key] = proc
        try:
            result, _ = proc.communicate(data, timeout=60)
            if proc.returncode:
                return {"error": "本次诊断已停止，未产生完整结果。"}
            return json.loads(result)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.communicate()
            return {"error": "运行超过 60 秒，已停止。"}
        finally:
            with self.lock:
                self.jobs.pop(key, None)

    def server_close(self):
        with self.lock:
            for job in self.jobs.values():
                job.kill()
        super().server_close()


class Handler(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(10)

    def log_message(self, *args):
        pass  # Never log the private page URL or program text.

    def reply(self, content, kind):
        self.send_response(200)
        self.send_header("Content-Type", kind + "; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("X-Frame-Options", "DENY")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Length", str(len(content)))
        self.end_headers()
        self.wfile.write(content)

    def do_GET(self):
        if self.headers.get("Host") != self.server.host or self.path != self.server.path:
            return self.send_error(404)
        self.reply(self.server.html, "text/html")

    def do_POST(self):
        if (self.headers.get("Host") != self.server.host
                or self.headers.get("Origin") != "http://" + self.server.host
                or not self.path.startswith(self.server.path)):
            return self.send_error(403)
        route = re.fullmatch(r"(run|cancel)/([0-9a-f]{32})", self.path[len(self.server.path):])
        if not route:
            return self.send_error(404)
        action, key = route.groups()
        if action == "cancel":
            self.server.stop(key)
            return self.reply(b"{}", "application/json")
        size = self.headers.get("Content-Length", "")
        if not re.fullmatch(r"[0-9]{1,6}", size) or not 0 < int(size) <= 131072:
            return self.send_error(413)
        data = self.rfile.read(int(size))
        if not re.match(rb"(mocd|alg[123]) (cpp|c) 32 5 0\.25 0\.1 1 1 1 1\n-\n", data):
            return self.send_error(400)
        try:
            result = self.server.diagnose(key, data)
        except (OSError, ValueError):
            result = {"error": "无法运行诊断，请检查 Linux 运行库和输入。"}
        result["sourceJob"] = True
        self.reply(json.dumps(result).encode(), "application/json")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--no-browser", action="store_true")
    args = parser.parse_args()
    with Studio() as server:
        print("MOCD Studio  " + server.url, flush=True)
        print("按 Ctrl+C 结束本机服务。", flush=True)
        if not args.no_browser:
            threading.Thread(target=webbrowser.open, args=(server.url,), daemon=True).start()
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
