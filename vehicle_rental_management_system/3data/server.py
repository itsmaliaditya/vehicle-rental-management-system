from http.server import HTTPServer, BaseHTTPRequestHandler
from pathlib import Path
from urllib.parse import unquote
import html
import socket

BASE = Path(__file__).parent
SHARED = BASE / "shared"
UPLOADS = BASE / "uploads"

SHARED.mkdir(exist_ok=True)
UPLOADS.mkdir(exist_ok=True)

class CyberLab(BaseHTTPRequestHandler):

    def do_GET(self):
        if self.path == "/":
            files = "".join(
                f"<li>{html.escape(p.name)}</li>"
                for p in SHARED.iterdir() if p.is_file()
            )

            page = f"""
            <html>
            <head>
            <meta name="viewport" content="width=device-width">
            <title>CyberLab</title>
            <style>
            body{{background:#101827;color:white;font-family:Arial;padding:25px}}
            .box{{background:#1e293b;padding:20px;border-radius:12px}}
            a{{color:#38bdf8}}
            </style>
            </head>
            <body>
            <h1>🔐 CyberLab</h1>
            <div class="box">
            <h2>Shared Files</h2>
            <ul>{files}</ul>
            <p>Local server is running!</p>
            </div>
            </body>
            </html>
            """

            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.end_headers()
            self.wfile.write(page.encode())

        elif self.path.startswith("/download/"):
            name = unquote(self.path[len("/download/"):])
            if not name or Path(name).name != name:
                self.send_error(400)
                return

            file = SHARED / name
            if not file.is_file():
                self.send_error(404)
                return

            self.send_response(200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header(
                "Content-Disposition",
                f'attachment; filename="{name}"'
            )
            self.end_headers()
            with file.open("rb") as f:
                while chunk := f.read(65536):
                    self.wfile.write(chunk)

        else:
            self.send_error(404)

    def do_POST(self):
        if self.path != "/upload":
            self.send_error(404)
            return

        name = self.headers.get("X-Filename", "")
        if not name or Path(name).name != name or name in (".", ".."):
            self.send_error(400)
            return

        size = int(self.headers.get("Content-Length", "0"))
        if size < 1 or size > 5 * 1024 * 1024:
            self.send_error(413)
            return

        data = self.rfile.read(size)
        (UPLOADS / name).write_bytes(data)

        self.send_response(200)
        self.end_headers()
        self.wfile.write(b"Upload successful")

    def log_message(self, format, *args):
        print("Request:", args)

server = HTTPServer(("0.0.0.0", 8000), CyberLab)
print("CyberLab running on port 8000")
server.serve_forever()