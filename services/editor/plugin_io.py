"""In-memory package editing. The desktop reader validates every incoming and outgoing ZIP."""
import base64
import copy
import io
import json
import re
import subprocess
import sys
import zlib
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED, ZIP_STORED

ROOT = Path(__file__).resolve().parents[2]
KINDS = ("character", "hat", "wok", "spatula")
SLUG = re.compile(r"[a-z0-9][a-z0-9-]{0,47}")
MAX_REQUEST = 112 * 1024 * 1024


class Invalid(ValueError):
    pass


def check(condition, code="badPack"):
    if not condition:
        raise Invalid(code)


def validator():
    platform = {"win32": "win11-amd64", "darwin": "macos-arm64"}.get(sys.platform, "ubuntu-amd64")
    return ROOT / "build" / platform / "tools" / ("plugin_tool.exe" if sys.platform == "win32" else "plugin_tool")


def validate(data):
    check(len(data) <= 72 * 1024 * 1024, "packLimit")
    try:
        result = subprocess.run([str(validator()), "validate"], input=data, capture_output=True, timeout=45)
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise Invalid("needValidator") from exc
    if result.returncode:
        reason = result.stderr.decode("utf8", "replace")
        if "author" in reason:
            raise Invalid("badAuthor")
        if any(word in reason for word in ("limit", "exceeds", "too large", "budget")):
            raise Invalid("packLimit")
        if "mesh" in reason or ".catmesh " in reason:
            raise Invalid("badPackMesh")
        raise Invalid("badPack")
    return result.stdout.decode("ascii").split()[0]


def read(data):
    key = validate(data)
    with ZipFile(io.BytesIO(data)) as archive:
        files = {i.filename: archive.read(i) for i in archive.infolist() if not i.is_dir()}
    return key, files


def encode(files):
    out = io.BytesIO()
    with ZipFile(out, "w", allowZip64=False) as archive:
        for path, data in sorted(files.items()):
            item = ZipInfo(path)
            # A highly repetitive member may exceed the client's expansion budget.
            compressed = len(zlib.compress(data)) - 6
            item.compress_type = ZIP_DEFLATED if compressed < len(data) <= 20 * compressed else ZIP_STORED
            archive.writestr(item, data)
    return out.getvalue()


def catalog(files, locale):
    values = {}
    for line in files.get(f"strings/{locale}.yaml", b"").decode("utf8").splitlines():
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        name, _, value = line.partition(":")
        value = value.strip()
        if value.startswith('"'):
            value = json.loads(value)
        elif value.startswith("'") and value.endswith("'"):
            value = value[1:-1].replace("''", "'")
        values[name.strip()] = value
    return values


def version(text):
    check(isinstance(text, str) and re.fullmatch(r"(?:0|[1-9][0-9]{0,8})(?:\.(?:0|[1-9][0-9]{0,8})){2}", text),
          "badPackVersion")
    return tuple(map(int, text.split(".")))


def entries(manifest):
    for kind in KINDS:
        for entry in manifest.get(kind + "s", []):
            if entry.get("asset", "").endswith(".catmesh"):
                yield kind, entry


def metadata(manifest):
    pack = manifest["pack"]
    return dict(id=pack["id"], version=pack["version"], license=pack["license"],
                author=manifest["author"]["name"], url=manifest["author"]["url"])


def names(project):
    yield "project", project
    for field in ("parts", "bones", "animations"):
        for obj in project[field]:
            yield field + "." + obj["id"], obj


def inspect(data, selected=None):
    key, files = read(data)
    manifest = json.loads(files["manifest.json"])
    en, zh = catalog(files, "en-US"), catalog(files, "zh-CN")
    result = dict(key=key, meta=metadata(manifest), assets=[])
    for kind, item in entries(manifest):
        token = kind + "/" + item["id"]
        label = item["name"]
        desc = item.get("description", "")
        fields = dict(kind=kind, asset=item["id"], en=en[label], zh=zh.get(label, en[label]),
                      descEn=en.get(desc, ""), descZh=zh.get(desc, ""),
                      armMode=item.get("armMode", "builtin-ik"), layerSplit=item.get("layerSplit", "auto-preview"))
        result["assets"].append(dict(token=token, fields=fields))
        if selected == token:
            project = json.loads(files[item["asset"]])
            for _, obj in names(project):
                if obj["name"].startswith("editor."):
                    obj["name"] = en.get(obj["name"], obj["name"])
            result["project"] = project
    if selected is not None:
        check("project" in result, "noEditableAsset")
    return result


def save(payload):
    fields = payload["fields"]
    kind, slug = fields["kind"], fields["asset"]
    check(kind in KINDS and SLUG.fullmatch(slug) and SLUG.fullmatch(fields["id"]), "badPackId")
    for name in ("author", "url", "license"):
        value = fields[name]
        check(value and value.isascii() and value.isprintable() and value.strip() == value, "badAuthor")
    check(fields["en"].strip() and fields["zh"].strip(), "needNames")
    requested = version(fields["version"])
    original = payload.get("archive")
    if original:
        old_key, files = read(base64.b64decode(original, validate=True))
        manifest = json.loads(files["manifest.json"])
    else:
        files = {}
        manifest = dict(format=1, author={}, pack=dict(name="pack.name", description="pack.description"))
    before = copy.deepcopy(manifest)
    pack = manifest["pack"]
    manifest["author"] = dict(name=fields["author"], url=fields["url"])
    pack.update(id=fields["id"], license=fields["license"])
    items = manifest.setdefault(kind + "s", [])
    item = next((e for e in items if e["id"] == slug), None)
    added = item is None
    prefix = kind + "." + slug
    if added:
        item = dict(id=slug, mode="catmesh", asset=f"assets/{kind}/{slug}/{kind}.catmesh", name=prefix)
        check(item["asset"] not in files, "assetConflict")
        items.append(item)
    check(item.get("asset", "").endswith(".catmesh"), "assetConflict")
    if kind == "hat":
        item.update(slot="hat", layerSplit=fields.get("layerSplit", "auto-preview"))
    if kind == "character":
        item["armMode"] = fields.get("armMode", "builtin-ik")
    if kind == "spatula":
        item.setdefault("gripAnchor", fields.get("gripAnchor") or [190, 179])
    project = copy.deepcopy(payload["project"])
    check(project["version"] == 5 and project["format"] == "CatKitchenMesh", "badPackMesh")
    project["asset"]["category"] = kind
    if kind == "wok":
        item.setdefault("frontStart", next((i for i, part in enumerate(project["parts"])
                                            if part.get("parent") == "accessory_front"), len(project["parts"])))
    en, zh = catalog(files, "en-US"), catalog(files, "zh-CN")
    old_labels = en.copy(), zh.copy()
    if fields.get("descEn") or fields.get("descZh") or item.get("description"):
        item.setdefault("description", prefix + ".description")
    for table, lang, desc in ((en, "en", "descEn"), (zh, "zh", "descZh")):
        table[item["name"]] = fields[lang]
        if "description" in item:
            table[item["description"]] = fields.get(desc, "")
        if not original:
            table[pack["name"]] = fields[lang]
            if fields.get(desc):
                table[pack["description"]] = fields[desc]
    if added and kind == "wok" and isinstance(fields.get("frontStart"), int):
        item["frontStart"] = fields["frontStart"]
    if added and kind == "character" and fields.get("armPalette"):
        item["armPalette"] = fields["armPalette"]
    if not original and not fields.get("descEn"):
        pack.pop("description", None)
    old_project = json.loads(files[item["asset"]]) if not added else None
    # Preserve editable names through the catalog, including custom non-ASCII layer names.
    for path, obj in names(project):
        name = obj["name"]
        key = "editor." + prefix + "." + path
        semantic = name == obj["id"] if "id" in obj else bool(SLUG.fullmatch(name))
        if key in en or not semantic:
            if en.get(key) != name:
                en[key] = zh[key] = name
            obj["name"] = key
    files[item["asset"]] = json.dumps(project, ensure_ascii=False, separators=(",", ":"), allow_nan=False).encode()
    for locale, table in (("en-US", en), ("zh-CN", zh)):
        files[f"strings/{locale}.yaml"] = "".join(
            key + ": " + json.dumps(value, ensure_ascii=False) + "\n" for key, value in table.items()).encode()
    if original:
        major, minor, patch = version(before["pack"]["version"])
        changed = project != old_project or manifest != before or old_labels != (en, zh)
        minimum = (major, minor + 1, 0) if added else (major, minor, patch + int(changed))
        requested = max(requested, minimum)
        if not changed and requested == (major, minor, patch):
            return dict(archive=original, key=old_key, version=before["pack"]["version"])
    pack["version"] = ".".join(map(str, requested))
    files["manifest.json"] = (json.dumps(manifest, indent=2) + "\n").encode("ascii")
    data = encode(files)
    key = validate(data)
    if original and not payload.get("fork"):
        check(key == old_key, "packIdentity")
    return dict(archive=base64.b64encode(data).decode("ascii"), key=key, version=pack["version"])
