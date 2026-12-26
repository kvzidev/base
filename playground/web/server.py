import http.server
import os
import socketserver
import subprocess
import tempfile
from pathlib import Path

PORT = 8000

two_up = Path(__file__).resolve().parents[2]
binary_path = os.path.join(two_up, "build/base_viewer")


class ReusableTCPServer(socketserver.TCPServer):
    allow_reuse_address = True


class PlaygroundHandler(http.server.SimpleHTTPRequestHandler):
    def do_POST(self):
        if self.path != "/run":
            self.send_error(404)
            return

        content_length = int(self.headers.get("Content-Length", 0))
        source_code = self.rfile.read(content_length).decode("utf-8", errors="replace")

        tmp_path = None
        try:
            with tempfile.NamedTemporaryFile(
                mode="w", suffix=".base", encoding="utf-8", delete=False
            ) as tmp:
                tmp.write(source_code)
                tmp_path = tmp.name

            result = subprocess.run(
                [binary_path, "--ast-expandido", tmp_path],
                capture_output=True,
                text=True,
                timeout=15,
            )
            if result.returncode == 0:
                output = result.stdout
                status = 200
                content_type = "application/json; charset=utf-8"
            else:
                output = (
                    f"Exit code {result.returncode}\n"
                    f"STDOUT:\n{result.stdout}\n"
                    f"STDERR:\n{result.stderr}"
                )
                status = 500
                content_type = "text/plain; charset=utf-8"
        except FileNotFoundError:
            output = f"Binary not found: {binary_path}"
            status = 404
        except subprocess.TimeoutExpired:
            output = "Binary timed out after 15s"
            status = 504
        except OSError as e:
            output = f"OS error running binary: {e}"
            status = 500
        finally:
            if tmp_path and os.path.exists(tmp_path):
                os.remove(tmp_path)

        body = output.encode("utf-8", errors="replace")
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


with ReusableTCPServer(("127.0.0.1", PORT), PlaygroundHandler) as httpd:
    print(f"Playground running at http://127.0.0.1:{PORT}")
    httpd.serve_forever()
