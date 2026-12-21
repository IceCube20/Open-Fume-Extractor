"""Serve only the public static demo on loopback, not the project workspace."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1] / "demo"


class DemoHandler(SimpleHTTPRequestHandler):
    extensions_map = {**SimpleHTTPRequestHandler.extensions_map,
                      ".js": "application/javascript", ".wasm": "application/wasm"}

    def mapped(self):
        path = urlsplit(self.path).path
        if not path.startswith("/demo/"):
            self.send_response(302)
            self.send_header("Location", "/demo/")
            self.end_headers()
            return False
        self.path = self.path[len("/demo"):]
        return True

    def do_GET(self):
        if self.mapped():
            super().do_GET()

    def do_HEAD(self):
        if self.mapped():
            super().do_HEAD()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8767)
    args = parser.parse_args()
    handler = partial(DemoHandler, directory=str(ROOT))
    print(f"OFE demo: http://127.0.0.1:{args.port}/demo/", flush=True)
    ThreadingHTTPServer(("127.0.0.1", args.port), handler).serve_forever()
