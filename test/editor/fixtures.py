"""Stream the original desktop fixtures to the browser test without extracting them."""
import base64
from collections import Counter
import json
from pathlib import Path
import re
import sys
from zipfile import ZipFile


def name_of(item):
    if item.flag_bits & 0x800 or item.filename != item.orig_filename:
        return item.filename
    return item.filename.encode("cp437").decode("gbk")


def boundary_edges(triangles):
    incidence = Counter(tuple(sorted((a, b))) for face in triangles
                        for a, b in zip(face, face[1:] + face[:1]))
    return {edge: count for edge, count in incidence.items() if count != 2}


def same_controls(source, current):
    if source == current:
        return True
    if source["asset"]["category"] not in ("character", "hat") or source["animations"]:
        return False
    if {k: v for k, v in source.items() if k != "parts"} != {k: v for k, v in current.items() if k != "parts"}:
        return False
    if len(source["parts"]) != len(current["parts"]):
        return False
    for old, new in zip(source["parts"], current["parts"]):
        if old == new:
            continue
        if old["binding"] != 5 or any(old["boneWeights"]):
            return False
        loc = {tuple(node["rest"]): i for i, node in enumerate(old["nodes"])}
        retained = [loc.get(tuple(node["rest"]), -1) for node in new["nodes"]]
        if (len(loc) != len(old["nodes"]) or not 4 <= len(retained) < len(old["nodes"]) or
                -1 in retained or retained != sorted(set(retained))):
            return False
        remap = {index: i for i, index in enumerate(retained)}
        edge = boundary_edges(old["triangles"])
        anchors = {i for i, n in enumerate(old["nodes"]) if n["corner"]}
        anchors.update(i for key in ("contours", "constraints") for loop in old[key] for i in loop)
        anchors.update(i for side in edge for i in side)
        if not anchors.issubset(remap):
            return False
        if edge != boundary_edges([[retained[i] for i in face] for face in new["triangles"]]):
            return False
        expected = dict(old, triangles=new["triangles"], nodes=[old["nodes"][i] for i in retained])
        if old["boneWeights"]:
            expected["boneWeights"] = [old["boneWeights"][i] for i in retained]
        expected["angleKeys"] = [dict(key, offsets=[key["offsets"][i] for i in retained] if key["offsets"] else [])
                                 for key in old["angleKeys"]]
        for key in ("constraints", "contours"):
            expected[key] = [[remap[i] for i in loop] for loop in old[key]]
        if expected != new:
            return False
    return True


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
    # Match art by geometry and paint. Preserve the reference's controls and
    # rendering when interior mesh vertices have been removed.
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
        if not same_controls(source, current):
            raise ValueError("Changed reference controls in " + name)
        result.append({"project":current, "baseline":source if source != current else None,
                       "views":[images[name][str(i)] for i in range(9)]})
    return result


if __name__ == "__main__":
    json.dump(fixtures(Path(sys.argv[1])), sys.stdout)
