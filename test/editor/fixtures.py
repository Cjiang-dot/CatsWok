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
    # Match the original art by geometry, then verify every field except localized
    # display names and the explicit semantic ID changes before comparing pixels.
    builtins = [json.loads(p.read_bytes()) for p in (Path(__file__).resolve().parents[2] / "arts/plugins").glob("*.catplugins/assets/*/*/*.catmesh")]
    result = []
    for source in projects:
        name = source["name"]
        matches = [p for p in builtins if p["asset"]["size"] == source["asset"]["size"] and
                   [q["style"] for q in p["parts"]] == [q["style"] for q in source["parts"]]]
        if len(matches)!=1:
            raise ValueError(name)
        current = matches[0]
        source["name"] = current["name"]
        source["asset"]["category"] = current["asset"]["category"]
        rename = dict(zip(["皮肤","皮肤/左眼","皮肤/右眼","皮肤/左手","皮肤/右手","装饰"],
                          ["skin","eye_left","eye_right","arm_left","arm_right","accessory"]))
        for part in source["parts"]:
            for key in ("id","parent"):
                part[key] = rename.get(part[key],part[key])
        for obj in source["parts"]+source["bones"]:
            obj["name"] = obj["id"]
        if source != current:
            raise ValueError("Changed reference geometry in " + name)
        result.append({"project":current,"views":[images[name][str(i)] for i in range(9)]})
    return result


if __name__ == "__main__":
    json.dump(fixtures(Path(sys.argv[1])), sys.stdout)
