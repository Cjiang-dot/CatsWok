"""Run with python3 -B -m unittest discover -s test/editor."""
import io
import json
import re
from pathlib import Path
import sys
import unittest
from zipfile import ZipFile, ZipInfo

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "services/editor"))
import server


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


if __name__ == "__main__":
    unittest.main()
