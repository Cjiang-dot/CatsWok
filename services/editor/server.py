"""Run with python3 services/editor/server.py [--library path/to/projects.zip]."""

import argparse
import base64
from threading import BoundedSemaphore
import json
import re
from http.cookies import CookieError, SimpleCookie
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit
from uuid import UUID
from zipfile import ZipFile

if __package__:
    from . import plugin_io
    from .error_ids import ERROR_IDS
else:
    import plugin_io
    from error_ids import ERROR_IDS

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CORE = ROOT / "arts/plugins/core.catplugins"
MAX_PROJECT_BYTES = 16 * 1024 * 1024
# The numeric skin field in older hood projects uses this order.
FITTING_SKINS = ("black-cat", "orange-white-cat", "alien-cat", "blue-cream-cat", "siamese-cat")


def catalog(path):
    result = {}
    for line in path.read_text(encoding="utf-8-sig").splitlines():
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        key, _, value = line.partition(":")
        key = str(UUID(key.strip()))
        if key in result:
            raise ValueError(f"{path}: duplicate {key}")
        result[key] = json.loads(value)
    return result


def catalogs():
    sources = {p.stem: catalog(p) for p in sorted((ROOT / "strings/editor").glob("*.yaml"))}
    base = sources["en-US"]
    result = {}
    for locale, entries in sources.items():
        if entries.keys() - base.keys():
            raise ValueError(f"Unknown editor message ID in {locale}")
        nearby = sources.get("zh-CN", {}) if locale.lower().startswith("zh-") else {}
        result[locale] = {key: entries.get(key) or nearby.get(key) or value for key, value in base.items()}
    return result


def compile_messages(translations=None):
    template = (HERE / "messages.mjs").read_text(encoding="utf-8")
    translations = translations or catalogs()
    token = re.compile(r'"([0-9a-f-]{36})"')
    if (set(token.findall(template)) | set(ERROR_IDS.values())) != set(translations["en-US"]):
        raise ValueError("Editor message IDs and en-US.yaml must match")
    tables = []
    for locale, entries in translations.items():
        labels = token.sub(lambda m: json.dumps(entries[m[1]]), template)
        errors = {name: entries[key] for name, key in ERROR_IDS.items()}
        tables.append(f"{json.dumps(locale)}: {{labels: {labels}, errors: {json.dumps(errors)}}}")
    return ("export const tables = {\n" + ",\n".join(tables) + "\n};\n").encode()


def request_locale(headers, locales):
    # Direct HTTP failures can occur before the editor loads. Honor its saved choice.
    try:
        selected = SimpleCookie(headers.get("Cookie", "")).get("catswok_editor_locale")
        if selected and selected.value in locales:
            return selected.value
    except CookieError:
        pass
    choices = []
    for entry in headers.get("Accept-Language", "").split(","):
        tag, _, weight = entry.strip().partition(";")
        try:
            quality = float(weight.strip().partition("=")[2]) if weight else 1
        except ValueError:
            continue
        if 0 < quality <= 1:
            choices.append((quality, tag.strip().replace("_", "-").lower()))
    for _, tag in sorted(choices, key=lambda item: -item[0]):
        for locale in locales:
            if locale.lower() == tag:
                return locale
        for locale in locales:
            if locale.lower().split("-")[0] == tag.split("-")[0]:
                return locale
    return "en-US"


def entry_name(item):
    # Older Windows archives store GBK bytes in the legacy ZIP name field.
    # Newer Python versions may already have applied the Unicode path extra field.
    name = item.filename
    if not item.flag_bits & 0x800 and name == item.orig_filename:
        try:
            name = name.encode("cp437").decode("gbk")
        except UnicodeError:
            pass
    return name


def library(extra):
    # Open only explicitly selected archives. Browser requests address entries by index.
    projects = {}
    paths = (ROOT / "arts/plugins").glob("*.catplugins/assets/*/*/*.catmesh")
    for path in sorted(paths, key=lambda p: (p.parent.name != "apple-hood", p)):
        if path.is_file() and not path.is_symlink():
            data = path.read_bytes()
            projects[path.stem + "/" + json.loads(data)["name"]] = data
    if extra:
        with ZipFile(extra) as archive:
            for item in archive.infolist():
                if not item.filename.endswith(".catmesh") or item.filename.startswith("__MACOSX/"):
                    continue
                if item.file_size > MAX_PROJECT_BYTES:
                    raise ValueError(f"Oversized project: {item.filename}")
                data = archive.read(item)
                name = json.loads(data)["name"]
                if name in projects and projects[name] != data:
                    base = entry_name(item)[:-len(".catmesh")]
                    name = base
                    suffix = 2
                    while name in projects and projects[name] != data:
                        name = f"{base} ({suffix})"
                        suffix += 1
                projects[name] = data
    return projects


def routes(extra, translations=None):
    files = {}
    types = {".html": "text/html", ".mjs": "text/javascript", ".css": "text/css"}
    for path in HERE.iterdir():
        if path.suffix in types and path.is_file():
            files["/" + path.name] = (types[path.suffix], path.read_bytes())
    files["/"] = files["/index.html"]
    files["/messages.mjs"] = ("text/javascript", compile_messages(translations))
    for i, folder in enumerate(FITTING_SKINS):
        pack = CORE if folder == "black-cat" else ROOT / "arts/plugins" / (folder + ".catplugins")
        path = pack / "assets/character" / folder / "character.catmesh"
        files[f"/models/{i}"] = ("application/json", path.read_bytes())
    metadata = {}
    for path in sorted((ROOT / "arts/plugins").glob("*.catplugins/manifest.json")):
        manifest = json.loads(path.read_bytes())
        strings = {lang: plugin_io.catalog({"strings/" + lang + ".yaml": (path.parent / "strings" / (lang + ".yaml")).read_bytes()}, lang)
                   for lang in ("en-US", "zh-CN")}
        for kind, item in plugin_io.entries(manifest):
            key = kind + "/" + Path(item["asset"]).parent.name
            metadata[key] = dict(en=strings["en-US"][item["name"]], zh=strings["zh-CN"][item["name"]],
                                 author=manifest["author"]["name"], url=manifest["author"]["url"],
                                 license=manifest["pack"]["license"], kind=kind,
                                 frontStart=item.get("frontStart"), gripAnchor=item.get("gripAnchor"),
                                 armPalette=item.get("armPalette"))
    files["/project-labels"] = ("application/json", json.dumps(metadata).encode())
    projects = library(extra)
    files["/projects"] = ("application/json", json.dumps(list(projects)).encode())
    for index, data in enumerate(projects.values()):
        files[f"/projects/{index}"] = ("application/json", data)
    return files


class Handler(BaseHTTPRequestHandler):
    def send_error(self, code, message=None, explain=None):
        key = {403: "forbidden", 404: "notFound"}.get(code, "requestFailed")
        locale = request_locale(getattr(self, "headers", {}), self.server.translations)
        body = self.server.translations[locale][ERROR_IDS[key]].encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Language", locale)
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    workers = BoundedSemaphore(2)

    def do_POST(self):
        host = self.headers.get("Host")
        port = self.server.server_port
        if (host not in (f"127.0.0.1:{port}", f"localhost:{port}") or
                self.headers.get("Origin") != "http://" + host or
                self.headers.get_content_type() != "application/json"):
            return self.send_error(403)
        if self.path not in ("/plugin/open", "/plugin/save"):
            return self.send_error(404)
        status = 200
        with self.workers:
            try:
                size = int(self.headers.get("Content-Length", "0"))
                plugin_io.check(0 < size <= plugin_io.MAX_REQUEST, "packLimit")
                self.connection.settimeout(30)
                payload = json.loads(self.rfile.read(size))
                if self.path == "/plugin/save":
                    result = plugin_io.save(payload)
                else:
                    data = base64.b64decode(payload["archive"], validate=True)
                    result = plugin_io.inspect(data, payload.get("selected"))
            except plugin_io.Invalid as error:
                status, result = 400, {"error": str(error)}
            except Exception:
                status, result = 400, {"error": "badPack"}
            body = json.dumps(result, separators=(",", ":")).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        port = self.server.server_port
        if self.headers.get("Host") not in (f"127.0.0.1:{port}", f"localhost:{port}"):
            return self.send_error(403)
        entry = self.server.files.get(urlsplit(self.path).path)
        if not entry:
            return self.send_error(404)
        mime, data = entry
        self.send_response(200)
        self.send_header("Content-Type", mime + "; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy",
                         "default-src 'self'; img-src 'self' data: blob:; style-src 'self' 'unsafe-inline'; "
                         "object-src 'none'; base-uri 'none'; frame-ancestors 'none'")
        self.end_headers()
        self.wfile.write(data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--library", type=Path, help="ZIP containing additional .catmesh projects")
    parser.add_argument("--port", type=int, default=8765)
    args = parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1", args.port), Handler) as server:
        server.translations = catalogs()
        server.files = routes(args.library, server.translations)
        print(f"http://127.0.0.1:{server.server_port}/", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
