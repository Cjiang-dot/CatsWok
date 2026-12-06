"""Stream the original desktop fixtures to the browser test without extracting them."""
import base64
import json
from pathlib import Path
import re
import sys
from zipfile import ZipFile


def name_of(item):
    if item.flag_bits & 0x800 or item.filename != item.orig_filename:
        return item.filename
    return item.filename.encode("cp437").decode("gbk")


def fixtures(directory):
    with ZipFile(directory / "原始头套.zip") as archive:
        projects = [json.loads(archive.read(item)) for item in archive.infolist()
                    if item.filename.endswith(".catmesh") and not item.filename.startswith("__MACOSX/")]
    images = {}
    with ZipFile(directory / "v0.1.9.zip") as archive:
        for item in archive.infolist():
            if not item.filename.endswith(".png"):
                continue
            match = re.fullmatch(r"工程检查/(.+)_([0-8])\.png", name_of(item))
            if match:
                name, view = match.groups()
                images.setdefault(name, {})[view] = base64.b64encode(archive.read(item)).decode("ascii")
    return [{"project": project, "views": [images[project["name"]][str(i)] for i in range(9)]}
            for project in projects]


if __name__ == "__main__":
    json.dump(fixtures(Path(sys.argv[1])), sys.stdout)
