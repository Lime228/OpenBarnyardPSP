#!/usr/bin/env python3
"""Inventory original growth objects, crate contents and EnvMain fruit slots."""

import argparse
import json
import math
import struct
import tempfile
from pathlib import Path

from convert_camera import multiply, quaternion_matrix
from convert_placed_terrain_cell import GLOBAL_LOCATOR_TRANSFORM
from inventory_frontend_instances import load_locator_dump
from inventory_retail_models import run_export
from inventory_retail_sequence import retail_file
from package_retail_main_game_trees import IDENTITY, bind_locators, read_tree_tables
from read_retail_trb import read_sections


REGROWTH = "Data/TreeRegrowth/treeregrowth.trb"
GROWTH_MAPPING = struct.Struct("<fii4Ii5B3x")
FLAG_FRUIT = 1 << 0
FLAG_DAYRESPAWN = 1 << 5


def read_regrowth(source: Path, symbols: dict) -> dict:
    sections, follow = read_sections(source)
    addresses = {entry["name"]: (entry["stream"], entry["offset"]) for entry in symbols["symbols"]}

    def text(section: int, offset: int) -> str | None:
        if struct.unpack_from("<I", sections[section], offset)[0] == 0:
            return None
        target, start = follow(section, offset)
        name, delimiter, _ = bytes(sections[target][start:start + 128]).partition(b"\0")
        if not delimiter:
            raise ValueError("unterminated original growth table name")
        return name.decode("ascii")

    section, offset = addresses["NumberModels"]
    count, = struct.unpack_from("<i", sections[section], offset)
    if not 1 <= count <= 200:
        raise ValueError("invalid original growth model count")
    section, offset = addresses["ModelNames"]
    models = [text(section, offset + i * 4) for i in range(count)]

    enum_section, enum_start = addresses["EnumNames"]
    bone_section, bone_start = addresses["BoneNames"]
    section, start = addresses["GrowthMapping"]
    types = []
    for index in range(64):
        name = text(enum_section, enum_start + index * 4)
        if name is None:
            break
        offset = start + index * GROWTH_MAPPING.size
        rate, stages, title, *_, sound, first, style, flags, fruits, regrow = GROWTH_MAPPING.unpack_from(sections[section], offset)
        if not math.isfinite(rate) or first != 255 and not 0 <= first < count:
            raise ValueError(f"invalid original growth type {name}")
        types.append({"index": index, "name": name, "prefix": text(bone_section, bone_start + index * 4),
                      "unit": text(section, offset + 12), "interaction": text(section, offset + 16),
                      "effect1": text(section, offset + 20), "effect2": text(section, offset + 24),
                      "first_model": first, "growth_style": style, "flags": flags, "sound": sound,
                      "screen_name": title, "stages": stages, "stages_per_second": rate,
                      "fruit_count": fruits, "regrow_count": regrow})
    else:
        raise ValueError("unterminated original growth type table")

    section, start = addresses["CrateSchema"]
    schemas = []
    for index in range(32):
        offset = start + index * 8
        name = text(section, offset)
        if name is None:
            break
        contents = []
        content_section, first = follow(section, offset + 4)
        for i in range(100):
            row = first + i * 12
            item = text(content_section, row)
            if item is None:
                break
            value, chance = struct.unpack_from("<if", sections[content_section], row + 4)
            if not math.isfinite(chance) or not 0.0 <= chance <= 1.0:
                raise ValueError(f"invalid original crate chance for {name}/{item}")
            contents.append({"unit": item, "value": value, "chance": chance})
        else:
            raise ValueError(f"unterminated original crate content table {name}")
        schemas.append({"name": name, "contents": contents})
    else:
        raise ValueError("unterminated original crate schema table")
    if not types or not schemas:
        raise ValueError("the original growth and crate tables must be present")
    return {"version": 1, "source": REGROWTH, "models": models, "types": types, "crate_schemas": schemas}


def add_placements(report: dict, tool: Path, install: Path, locator_path: Path, scratch: Path) -> None:
    locators, sections = load_locator_dump(locator_path)
    section_names = {locator["index"]: section["name"] for section in sections
                     for locator in locators[section["first_locator"]:section["first_locator"] + section["locator_count"]]}
    tree_source = Path(__file__).resolve().parents[3] / "OpenBarnyard/Source/Helpers/ATreeManager.cpp"
    families, prefixes = read_tree_tables(tree_source)
    startup = retail_file(install, "Data/Assets/lib_startup.trb")
    fruit_types = {entry["index"]: entry for entry in report["types"] if entry["flags"] & FLAG_FRUIT}
    family_slots = {}
    fruit_trees = []
    for locator, section, family in bind_locators(locators, sections, prefixes):
        fruit = fruit_types.get(locator["flags2"] & 0x7f)
        if fruit is None:
            continue
        if family not in family_slots:
            trunk, canopy = families[family]
            attachments = [IDENTITY]
            if trunk:
                document = run_export(tool, "-psp-dump", startup, scratch / "trunk.json", "-model-name", Path(trunk).stem.casefold())
                attachments = [bone["bind_matrix"] for bone in document["skeleton"] if bone["name"].casefold().startswith("fob")]
            document = run_export(tool, "-psp-dump", startup, scratch / "canopy.json", "-model-name", Path(canopy).stem.casefold())
            bones = [bone for bone in document["skeleton"] if bone["name"].casefold().startswith("fruit")]
            family_slots[family] = [(bone["name"], multiply(attachment, bone["bind_matrix"])) for attachment in attachments for bone in bones]
        world = multiply(GLOBAL_LOCATOR_TRANSFORM, quaternion_matrix(locator["rotation"], locator["position"]))
        fruit_trees.append({"locator": locator["index"], "name": locator["name"], "section": section, "fruit": fruit["name"],
                            "slots": [{"bone": name, "position": multiply(world, matrix)[3][:3]} for name, matrix in family_slots[family]]})

    prefixes = [entry for entry in report["types"] if entry["prefix"]]
    schemas = report["crate_schemas"]
    containers = []
    for locator in locators:
        name = locator["name"]
        growth = next((entry for entry in prefixes if name.casefold().startswith(entry["prefix"].casefold())), None)
        if not growth or not growth["flags"] & FLAG_DAYRESPAWN:
            continue
        schema = next((entry for entry in schemas if entry["name"] in name), schemas[0])
        world = multiply(GLOBAL_LOCATOR_TRANSFORM, quaternion_matrix(locator["rotation"], locator["position"]))
        containers.append({"locator": locator["index"], "name": name, "section": section_names.get(locator["index"]),
                           "type": growth["name"], "schema": schema["name"], "world": world, "scale": locator["scale"]})
    report.update(fruit_trees=fruit_trees, containers=containers)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("locators", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    tool = args.tmdl.resolve(strict=True)
    install = args.install.resolve(strict=True)
    output = args.output.resolve()
    if output.is_relative_to(install):
        parser.error("output must be outside the retail installation")
    source = retail_file(install, REGROWTH)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="regrowth-", dir=output.parent) as directory:
        scratch = Path(directory)
        report = read_regrowth(source, run_export(tool, "-psp-symbols", source, scratch / "symbols.json"))
        add_placements(report, tool, install, args.locators, scratch)
        pending = scratch / output.name
        pending.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        pending.replace(output)
    print(f"Read {len(report['types'])} growth types, {len(report['fruit_trees'])} fruit trees and {len(report['containers'])} containers")
