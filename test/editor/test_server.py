"""Run with python3 -B -m unittest discover -s test/editor."""
import base64
import io
import json
import re
from pathlib import Path
import sys
import unittest
from zipfile import ZipFile, ZipInfo

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "services/editor"))
import server
import plugin_io as packs


class EditorServer(unittest.TestCase):
    def test_legacy_windows_names_and_unicode(self):
        name = "鲨鱼头套.catmesh"
        legacy = ZipInfo(name.encode("gbk").decode("cp437"))
        self.assertEqual(server.entry_name(legacy), name)
        legacy.flag_bits = 0x800
        self.assertEqual(server.entry_name(legacy), legacy.filename)
        unicode_path = ZipInfo("legacy.catmesh")
        unicode_path.filename = name
        self.assertEqual(server.entry_name(unicode_path), name)

    def test_colliding_project_names_preserve_all_distinct_files(self):
        archive = io.BytesIO()
        name = "斗笠"
        with ZipFile(archive, "w") as z:
            for i, file in enumerate(["first", "abcd", name]):
                z.writestr(file + ".catmesh", json.dumps({"name": "test", "index": i}))
        # A legacy entry and a UTF-8 entry have the same decoded name.
        data = archive.getvalue().replace(b"abcd.catmesh", name.encode("gbk") + b".catmesh")
        projects = server.library(io.BytesIO(data))
        self.assertEqual([json.loads(projects[key])["index"] for key in ["test", name, name + " (2)"]], [0, 1, 2])

    def test_routes_only_publish_editor_resources(self):
        routes = server.routes(None)
        self.assertIn("/messages.mjs", routes)
        self.assertNotIn("/server.py", routes)
        self.assertNotIn("/../AGENTS.md", routes)
        self.assertTrue(all("/models/" + str(i) in routes for i in range(5)))
        for name in server.library(None):
            self.assertTrue(name)

    def test_catalogs_share_complete_uuid_keys(self):
        root = server.ROOT / "strings/editor"
        zh, en = (server.catalog(root / f"{locale}.yaml") for locale in ["zh-CN", "en-US"])
        self.assertEqual(zh.keys(), en.keys())
        for key in zh:
            self.assertTrue(zh[key] and en[key], key)
            self.assertCountEqual(re.findall(r"\{\d+\}", zh[key]), re.findall(r"\{\d+\}", en[key]), key)
        server.compile_messages()

    def test_http_errors_follow_manual_choice_and_language_priority(self):
        locales = ["en-US", "zh-CN"]
        headers = {"Accept-Language": "en;q=0.2, ZH_hant_TW;q=0.9"}
        self.assertEqual(server.request_locale(headers, locales), "zh-CN")
        headers["Cookie"] = "catswok_editor_locale=en-US"
        self.assertEqual(server.request_locale(headers, locales), "en-US")
        headers["Cookie"] = "catswok_editor_locale=unknown"
        self.assertEqual(server.request_locale(headers, locales), "zh-CN")
        self.assertEqual(server.request_locale({"Accept-Language": "fr,zh;q=0"}, locales), "en-US")


class PluginEditing(unittest.TestCase):
    def setUp(self):
        root = server.ROOT / "arts/plugins/alien-cat.catplugins"
        files = {path.relative_to(root).as_posix(): path.read_bytes()
                 for path in root.rglob("*") if path.is_file()}
        manifest = json.loads(files["manifest.json"])
        manifest["pack"]["version"] = "1.0.0"
        files["manifest.json"] = json.dumps(manifest).encode("ascii")
        data = packs.encode(files)
        info = packs.inspect(data, "character/alien-cat")
        self.payload = dict(archive=base64.b64encode(data).decode("ascii"), project=info["project"],
                            fields={**info["meta"], **info["assets"][0]["fields"]})

    def test_round_trip_versions_and_independent_assets(self):
        same = packs.save(self.payload)
        self.assertEqual(same["archive"], self.payload["archive"])
        self.payload["project"]["parts"][0]["name"] = "新图层"
        patch = packs.save(self.payload)
        self.assertEqual(patch["version"], "1.0.1")
        self.payload["archive"] = patch["archive"]
        self.payload["fields"]["asset"] = "second"
        self.payload["project"]["parts"][0]["name"] = "Another layer"
        minor = packs.save(self.payload)
        self.assertEqual(minor["version"], "1.1.0")
        data = base64.b64decode(minor["archive"])
        self.assertEqual(packs.inspect(data, "character/alien-cat")["project"]["parts"][0]["name"], "新图层")
        self.assertEqual(packs.inspect(data, "character/second")["project"]["parts"][0]["name"], "Another layer")
        with ZipFile(io.BytesIO(data)) as z:
            self.assertIsNone(z.testzip())
            self.assertTrue(z.read("manifest.json").isascii())
            self.assertNotIn("新图层", z.read("assets/character/alien-cat/character.catmesh").decode())
            self.assertIn("新图层", z.read("strings/zh-CN.yaml").decode())

    def test_identity_and_native_validation(self):
        self.payload["fields"]["author"] = "Another Artist"
        with self.assertRaisesRegex(packs.Invalid, "packIdentity"):
            packs.save(self.payload)
        self.payload["fork"] = True
        self.assertNotEqual(packs.save(self.payload)["key"], "9567d56f144e/alien-cat")
        self.payload["fields"]["url"] = "file:///bad"
        with self.assertRaisesRegex(packs.Invalid, "badAuthor"):
            packs.save(self.payload)
        self.payload["fields"]["url"] = "https://example.org"
        self.payload["project"]["parts"][0]["id"] = "旧名称"
        with self.assertRaises(packs.Invalid):
            packs.save(self.payload)
        with self.assertRaises(packs.Invalid):
            packs.read(packs.encode({"assets/script.js": b"", "manifest.json": b"{}"}))


if __name__ == "__main__":
    unittest.main()
