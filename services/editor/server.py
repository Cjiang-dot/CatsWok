"""Run with python3 services/editor/server.py [--library path/to/projects.zip]."""

import argparse
import json
import re
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit
from uuid import UUID
from zipfile import ZipFile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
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


def compile_messages():
    template = (HERE / "messages.mjs").read_text(encoding="utf-8")
    catalogs = {p.stem: catalog(p) for p in sorted((ROOT / "strings/editor").glob("*.yaml"))}
    base = catalogs["en-US"]
    token = re.compile(r'"([0-9a-f-]{36})"')
    if set(token.findall(template)) != set(base):
        raise ValueError("Editor message IDs and en-US.yaml must match")
    tables = []
    for locale, entries in catalogs.items():
        if entries.keys() - base.keys():
            raise ValueError(f"Unknown editor message ID in {locale}")
        table = token.sub(lambda m: json.dumps(entries.get(m[1]) or base[m[1]]), template)
        tables.append(f"{json.dumps(locale)}: {table}")
    return ("const tables = {\n" + ",\n".join(tables) + r"""
};
function language(preferences) {
    const normalize = tag => tag.replace(/_/g,"-").toLowerCase();
    const locales = Object.keys(tables);
    for (const tag of preferences) {
        const wanted = normalize(tag);
        const exact = locales.find(key => normalize(key) === wanted);
        if (exact) return exact;
        const nearby = locales.find(key => normalize(key).split("-")[0] === wanted.split("-")[0]);
        if (nearby) return nearby;
    }
    return "en-US";
}
const locale = language(navigator.languages?.length ? navigator.languages : [navigator.language || "en-US"]);
document.documentElement.lang = locale;
export const t = tables[locale];
""").encode()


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
    paths = (ROOT / "arts/character").glob("*/*.catmesh")
    for path in sorted(paths, key=lambda p: (p.parent.name != "black-cat", p)):
        if path.is_file() and not path.is_symlink():
            data = path.read_bytes()
            projects[json.loads(data)["name"]] = data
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


def routes(extra):
    files = {}
    types = {".html": "text/html", ".mjs": "text/javascript", ".css": "text/css"}
    for path in HERE.iterdir():
        if path.suffix in types and path.is_file():
            files["/" + path.name] = (types[path.suffix], path.read_bytes())
    files["/"] = files["/index.html"]
    files["/messages.mjs"] = ("text/javascript", compile_messages())
    for i, folder in enumerate(FITTING_SKINS):
        path = ROOT / "arts/character" / folder / "character.catmesh"
        files[f"/models/{i}"] = ("application/json", path.read_bytes())
    projects = library(extra)
    files["/projects"] = ("application/json", json.dumps(list(projects)).encode())
    for index, data in enumerate(projects.values()):
        files[f"/projects/{index}"] = ("application/json", data)
    return files


class Handler(BaseHTTPRequestHandler):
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
        server.files = routes(args.library)
        print(f"http://127.0.0.1:{server.server_port}/", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
