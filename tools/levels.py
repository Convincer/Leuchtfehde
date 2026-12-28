"""Encode Leuchtfehde's fixed maps and update an existing LFA1 archive."""
import json
from pathlib import Path
import struct
import sys

SOURCE = Path(__file__).resolve().parents[1] / "assets" / "levels.json"


def level_data(level):
    nodes = level["Nodes"]
    starts = level.get("AdditionalStartNodes", [])
    edges = [other for node in nodes for other in node["Neighbours"]]
    ids = {node["Id"] for node in nodes}
    if len(ids) != len(nodes) or not set(edges) <= ids:
        raise ValueError("Invalid node references")
    if any(start["NodeId"] not in ids for start in starts):
        raise ValueError("Invalid additional start")
    camera = level["CameraPosition"]
    data = struct.pack("<II4f4I", level["Id"], level["AiDifficulty"],
                       camera["x"], camera["y"], camera["z"], level["CameraSize"],
                       len(nodes), len(edges), len(starts),
                       "AdditionalStartNodes" in level)
    first = 0
    for node in nodes:
        position = node["Position"]
        count = len(node["Neighbours"])
        data += struct.pack("<Iff6I", node["Id"], position["x"], position["y"],
                            node["StartUnitsCount"], node["Player"], node["Disabled"],
                            node.get("Bonus", 0xffffffff), first, count)
        first += count
    return data + struct.pack(f"<{len(edges)}I", *edges) + b"".join(
        struct.pack("<II", start["NodeId"], start["Player"]) for start in starts)


def fixed_levels():
    levels = json.loads(SOURCE.read_text(encoding="utf-8"))
    if [level["Id"] for level in levels] != list(range(1, 51)):
        raise ValueError("Expected fixed levels 1 through 50 in order")
    return {level["Id"]: (1, level_data(level)) for level in levels}


def replace_levels(path):
    data = path.read_bytes()
    magic, count = struct.unpack_from("<4sI", data)
    if magic != b"LFA1":
        raise ValueError("Invalid LFA1")
    records = {}
    position = 8
    for _ in range(count):
        key, kind, name, size = struct.unpack_from("<4I", data, position)
        end = position + 16 + name + size
        if end > len(data) or key in records:
            raise ValueError("Invalid archive record")
        if kind != 1:
            records[key] = data[position:end]
        position = end
    if position != len(data):
        raise ValueError("Trailing LFA1 bytes")
    for key, (kind, payload) in fixed_levels().items():
        if key in records:
            raise ValueError("Level key conflicts with artwork")
        records[key] = struct.pack("<4I", key, kind, 0, len(payload)) + payload
    path.write_bytes(struct.pack("<4sI", magic, len(records)) + b"".join(
        records[key] for key in sorted(records)))
    print(path, "50 fixed levels updated")


if __name__ == "__main__":
    replace_levels(Path(sys.argv[1]))
