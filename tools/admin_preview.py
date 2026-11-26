#!/usr/bin/env python3
"""Serves the board's admin page with made-up data, to check its layout
without a board. Usage: python3 tools/admin_preview.py [port]"""
import json
import os
import re
import sys
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

PAGE_HEADER = os.path.join(os.path.dirname(__file__), "..", "firmware", "larose", "AdminPage.h")

saved = [
    {"ssid": "Alex’s iPhone", "builtin": False},
    {"ssid": "Home_2.4G", "builtin": False},
    {"ssid": "Studio", "builtin": True},
]


def page():
    with open(PAGE_HEADER, encoding="utf-8") as f:
        return re.search(r'R"HTML\((.*)\)HTML"', f.read(), re.S).group(1)


def info():
    return {
        "id": "xiao-000000", "fw": "preview", "uptime": 4321, "heap": 200000,
        "battery": {"percent": 62, "estimated": True, "external": False, "usedMah": 380,
                    "capacityMah": 1000, "drawMa": 118, "hoursLeft": "5.3", "brownouts": 0},
        "wifi": {"mode": "sta", "ssid": "Home_2.4G", "ip": "192.168.0.50", "rssi": -58,
                 "wanted": "Home_2.4G", "joinError": "", "saved": saved},
        "mqtt": {"host": "example.invalid", "connected": True},
        "imu": {"present": True, "address": 104, "whoAmI": 104, "resets": 0},
        "camera": {"present": False},
        "mic": {"present": False},
        "media": {"enabled": False},
    }


class Handler(BaseHTTPRequestHandler):
    def reply(self, body, content_type="application/json"):
        data = body if isinstance(body, bytes) else json.dumps(body).encode()
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path == "/":
            return self.reply(page().encode(), "text/html; charset=utf-8")
        if self.path == "/api/info":
            return self.reply(info())
        if self.path == "/api/wifi/scan":
            return self.reply({"ok": True, "networks": [{"ssid": "Home_2.4G", "rssi": -58, "secure": True}]})
        self.reply({})

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers.get("Content-Length", 0))) or b"{}")
        if self.path == "/api/wifi/forget":
            saved[:] = [n for n in saved if n["ssid"] != body.get("ssid")]
        self.reply({"ok": True})

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8931
    ThreadingHTTPServer(("127.0.0.1", port), Handler).serve_forever()
