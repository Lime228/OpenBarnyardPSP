#!/usr/bin/env python3
"""Bind the original apple pie world objects, replies and kitchen camera."""

import argparse
import json
import struct
from pathlib import Path

from convert_camera import multiply, quaternion_matrix
from convert_placed_terrain_cell import GLOBAL_LOCATOR_TRANSFORM
from inventory_frontend_instances import load_locator_dump
from inventory_retail_models import run_export
from inventory_retail_sequence import retail_file
from read_retail_trb import read_sections


def cooking_area(source: Path) -> list:
    sections, follow = read_sections(source)
    area_count, = struct.unpack_from("<i", sections[0])
    area_section, first = follow(0, 16)
    for i in range(area_count):
        start = first + i * 64
        if struct.unpack_from("<I", sections[area_section], start + 56)[0] == 0:
            continue
        target, offset = follow(area_section, start + 56)
        if bytes(sections[target][offset:offset + 12]) != b"cookinggame\0":
            continue
        points, = struct.unpack_from("<i", sections[area_section], start + 32)
        if not 3 <= points <= 8:
            raise ValueError("unsupported original cooking entrance polygon")
        target, offset = follow(area_section, start + 36)
        return [struct.unpack_from("<2f", sections[target], offset + i * 28) for i in range(points)]
    raise ValueError("original cookinggame entrance was not found")


def reply_indices(followups: dict) -> list[int]:
    requirements = ["Pig Apple Pie Player No Apple", "Pig Apple Pie Player Has Apple",
                    "Pig Apple Pie Player No Flour", "Pig Apple Pie Player Has Flour",
                    "Pig Apple Pie Player No Pie", "Pig Apple Pie Player Has Pie"]
    replies = []
    for name in requirements:
        scene, = [entry["scene"] for entry in followups["scenes"]
                  if name in {condition["name"] for condition in entry["requirements"]}]
        replies.append(scene["source_index"])
    return replies


def package(tool: Path, install: Path, workspace: Path) -> None:
    root = workspace / "EnvMain/ApplePieIngredients"
    items = json.loads((root / "ingredients.json").read_bytes())
    story = json.loads((workspace / "Quests/regrowth.json").read_bytes())
    followups = json.loads((workspace / "EnvMain/PigApplePie/followups.json").read_bytes())
    replies = reply_indices(followups)
    locators, _ = load_locator_dump(workspace / "EnvMain/envmain-locators.json")
    locator_lookup = {entry["index"]: entry for entry in locators}
    points = cooking_area(retail_file(install, "Data/Networks/park2.trb"))
    kit = retail_file(install, "Data/Terrain/kitchen/kitchen_skel.trb")
    cameras = run_export(tool, "-psp-locators", kit, root / "kitchen-locators.json")
    camera, = [entry for entry in cameras["locators"] if entry["name"] == "camera"]
    matrix = multiply(GLOBAL_LOCATOR_TRANSFORM, quaternion_matrix(camera["rotation"], camera["position"]))
    camera_values = (*matrix[3][:3], *(-value for value in matrix[2][:3]), *(-value for value in matrix[1][:3]))
    apple, = [entry for entry in story["types"] if entry["name"] == "apple"]
    schemas = {entry["name"]: entry["contents"] for entry in items["flour_schemas"]}
    dish = items["recipe"]
    recipe = [dish["ingredients"].count(name) for name in ("apple", "flour")]
    if sum(recipe) != 3 or not all(recipe):
        raise ValueError("the apple pie must use three original ingredients")
    data = bytearray(struct.pack("<4s7I6I9f", b"PAPI", 1, len(items["apple_trees"]), len(items["flour_sacks"]),
                                 len(points), apple["fruit_count"], *recipe, *replies, *camera_values))
    for tree in items["apple_trees"]:
        x, z, height = locator_lookup[tree["locator"]]["position"]
        slots = tree["slots"]
        data.extend(struct.pack("<3fI", x, -height, z, len(slots)))
        for slot in slots:
            data.extend(struct.pack("<3f", *slot["position"]))
    for sack in items["flour_sacks"]:
        contents = schemas[sack["schema"]]
        flour, = [entry for entry in contents if entry["unit"] == "flour"]
        coins = next((entry["value"] for entry in contents if entry["unit"] == "coin"), 0)
        matrix = [value * sack["scale"] if column < 3 else value
                  for column, basis in enumerate(sack["world"]) for value in basis]
        data.extend(struct.pack("<17fI", *matrix, flour["chance"], coins))
    for point in points:
        data.extend(struct.pack("<2f", *point))
    pending = root / "gameplay.tmp"
    pending.write_bytes(data)
    pending.replace(root / "gameplay.papi")
    items["files"]["gameplay.papi"] = len(data)
    items["gameplay_replies"] = replies
    pending.write_text(json.dumps(items, indent=2) + "\n", encoding="utf-8")
    pending.replace(root / "ingredients.json")
    print(f"Bound {len(replies)} original replies, the fruit sites, flour sacks and kitchen entrance")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("workspace", type=Path)
    args = parser.parse_args()
    install = args.install.resolve(strict=True)
    workspace = args.workspace.resolve(strict=True)
    if workspace.is_relative_to(install):
        parser.error("workspace must be outside the retail installation")
    package(args.tmdl.resolve(strict=True), install, workspace)
