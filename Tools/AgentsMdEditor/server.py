import argparse
import hashlib
import json
import os
import tempfile
import threading
import webbrowser
from datetime import datetime, timezone
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit


EDITOR_DIRECTORY = Path(__file__).resolve().parent
PROJECT_DIRECTORY = EDITOR_DIRECTORY.parent.parent
AGENTS_FILE = PROJECT_DIRECTORY / "AGENTS.md"
MAX_REQUEST_BYTES = 5 * 1024 * 1024


class DocumentConflictError(Exception):
    def __init__(self, current_document):
        super().__init__("The project AGENTS.md changed outside the editor.")
        self.current_document = current_document


def compute_revision(content):
    return hashlib.sha256(content.encode("utf-8")).hexdigest()


def read_document():
    exists = AGENTS_FILE.exists()
    content = AGENTS_FILE.read_text(encoding="utf-8") if exists else ""
    modified_at = None
    if exists:
        modified_at = datetime.fromtimestamp(AGENTS_FILE.stat().st_mtime, tz=timezone.utc).isoformat()
    return {
        "fileName": "AGENTS.md",
        "content": content,
        "revision": compute_revision(content),
        "modifiedAt": modified_at,
        "exists": exists
    }


def write_document(content):
    temporary_path = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w",
            encoding="utf-8",
            newline="\n",
            dir=PROJECT_DIRECTORY,
            prefix=".AGENTS-",
            suffix=".tmp",
            delete=False
        ) as temporary_file:
            temporary_path = Path(temporary_file.name)
            temporary_file.write(content)
            temporary_file.flush()
            os.fsync(temporary_file.fileno())
        os.replace(temporary_path, AGENTS_FILE)
        temporary_path = None
    finally:
        if temporary_path is not None and temporary_path.exists():
            temporary_path.unlink()
    return read_document()


class EditorRequestHandler(SimpleHTTPRequestHandler):
    server_version = "AgentsMdEditor/1.0"

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(EDITOR_DIRECTORY), **kwargs)

    def send_json(self, status_code, payload):
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status_code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def read_json_body(self):
        content_length = int(self.headers.get("Content-Length", "0"))
        if content_length <= 0 or content_length > MAX_REQUEST_BYTES:
            raise ValueError("Invalid request size.")
        body = self.rfile.read(content_length)
        payload = json.loads(body.decode("utf-8"))
        if not isinstance(payload, dict):
            raise ValueError("Invalid request body.")
        return payload

    def do_GET(self):
        path = urlsplit(self.path).path
        if path == "/api/health":
            self.send_json(200, {
                "ok": True,
                "projectName": PROJECT_DIRECTORY.name,
                "fileName": "AGENTS.md",
                "autoSaveSupported": True
            })
            return
        if path == "/api/document":
            self.send_json(200, read_document())
            return
        super().do_GET()

    def do_PUT(self):
        path = urlsplit(self.path).path
        if path != "/api/document":
            self.send_json(404, {"error": "Not found."})
            return

        try:
            payload = self.read_json_body()
            content = payload.get("content")
            expected_revision = payload.get("revision")
            if not isinstance(content, str):
                raise ValueError("Content must be a string.")
            if not isinstance(expected_revision, str):
                raise ValueError("A document revision is required.")

            current_document = read_document()
            if current_document["revision"] != expected_revision:
                raise DocumentConflictError(current_document)

            self.send_json(200, write_document(content))
        except DocumentConflictError as error:
            self.send_json(409, {
                "error": "conflict",
                "message": "The project AGENTS.md changed outside the editor.",
                "current": error.current_document
            })
        except (ValueError, json.JSONDecodeError) as error:
            self.send_json(400, {"error": "Invalid request.", "message": str(error)})
        except OSError as error:
            self.send_json(500, {"error": "File access failed.", "message": str(error)})

    def log_message(self, format_string, *args):
        return


def main():
    parser = argparse.ArgumentParser(description="Serve the AGENTS.md editor and project file API.")
    parser.add_argument("--port", type=int, default=8766)
    parser.add_argument("--no-browser", action="store_true")
    arguments = parser.parse_args()

    try:
        server = ThreadingHTTPServer(("127.0.0.1", arguments.port), EditorRequestHandler)
    except OSError as error:
        print(f"Unable to start the editor server on port {arguments.port}: {error}")
        raise SystemExit(1) from error

    url = f"http://127.0.0.1:{arguments.port}/"
    print(f"AGENTS.md editor: {url}")
    print(f"Project file: {AGENTS_FILE}")
    if not arguments.no_browser:
        threading.Timer(0.6, lambda: webbrowser.open(url)).start()

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
