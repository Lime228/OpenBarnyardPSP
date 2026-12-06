#!/usr/bin/env python3
"""Bake Otis's original objective and the nearby authored farm population."""

import argparse
import json
import math
import struct
import tempfile
from pathlib import Path

from inventory_retail_models import run_export
from inventory_retail_sequence import main_properties, retail_file
from package_retail_apple_pie_items import bake_icon
from package_retail_sim_animals import bake_animal
from read_retail_trb import read_sections


QUEST = "Otis Pest Squirting"
FARM_AREAS = {"BarnyardMain", "the_coop", "the_sty", "behind_tractor_shed", "farm_house_door",
              "behind_farmhouse", "chick_chook_replay", "dandelion_meadow"}


def spawn_sites(network: Path) -> tuple[dict, dict]:
    sections, follow = read_sections(network)
    areas, goals = struct.unpack_from("<2I", sections[0])

    def named_rows(pointer: int, count: int, name_offset: int):
        block, start = follow(0, pointer)
        for i in range(count):
            offset = start + i * 64
            if not struct.unpack_from("<I", sections[block], offset + name_offset)[0]:
                continue
            names, addr = follow(block, offset + name_offset)
            name, _, _ = bytes(sections[names][addr:addr + 96]).partition(b"\0")
            yield name.decode("ascii"), block, offset

    area_sites, goal_sites = {}, {}
    for name, block, offset in named_rows(16, areas, 56):
        cx, cz = struct.unpack_from("<2f", sections[block], offset)
        height, = struct.unpack_from("<f", sections[block], offset + 48)
        count, = struct.unpack_from("<I", sections[block], offset + 32)
        edge_block, first_edge = follow(block, offset + 36)
        corners = [struct.unpack_from("<2f", sections[edge_block], first_edge + i * 28) for i in range(count)]
        area_sites[name] = (cx, cz, -height, corners)
    for name, block, offset in named_rows(20, goals, 52):
        dx, _, dz, _, x, z = struct.unpack_from("<6f", sections[block], offset)
        y, = struct.unpack_from("<f", sections[block], offset + 36)
        goal_sites[name] = (x, y, z, dx, dz)
    return area_sites, goal_sites


def package(tool: Path, install: Path, workspace: Path) -> None:
    main_game = workspace / "EnvMain"
    output = main_game / "OtisPestSquirt"
    output.mkdir(parents=True, exist_ok=True)
    scenes = json.loads((main_game / "StoryScenes/story-scenes.json").read_bytes())
    quest, = [entry for entry in scenes["quests"] if entry["quest"] == QUEST]
    required = [(entry, dict(record["properties"])["numsquirted"])
                for entry in quest["scenes"] for kind, record in entry["requirements"]
                if kind == "squirt"]
    (result, count), = required
    reminder, = [entry for entry in quest["scenes"] if entry.get("pack") and entry is not result
                 and not any(action["type"] == "quest" for action in entry["activities"])]
    offer = json.loads((main_game / "Tier4Introductions/otis/dialogue.json").read_bytes())
    activities = result["activities"]
    boundary = [i for i, action in enumerate(activities) if action["type"] == "fade"]
    complete, = [i for i, action in enumerate(activities)
                 if action["type"] == "quest" and dict(action["properties"]).get("forcestate") == "completed"]
    if complete <= boundary[-1] or not result.get("pack") or not 1 <= count <= 16:
        raise ValueError("unsupported original Otis completion cue")
    population = json.loads((workspace / "Quests/Population/sim_population.json").read_bytes())
    areas, goals = spawn_sites(retail_file(install, "Data/Networks/park2.trb"))
    actors = []
    with tempfile.TemporaryDirectory(prefix="otis-", dir=output) as directory:
        scratch = Path(directory)
        units_path = retail_file(install, "Data/Units/AllUnitTypes.trz")
        units = dict(main_properties(run_export(tool, "-psp-properties", units_path, scratch / "types.json")))
        sections = json.loads((workspace / "GUITextures/gui_sections.inventory.json").read_bytes())["sections"]
        icon, = [section for section in sections if section["name"] == "Animal_Squirted"]
        hud = bake_icon(tool, retail_file(install, "Data/Assets/lib_simact1.trb"), "gui_by_sim_TTL", icon,
                        "count-squirted", scratch)
        visits = {}
        for spawn in population["animals"]:
            name = spawn["name"]
            if (spawn["state"] != 2 or spawn["network"] != "park2" or spawn["type"] != name or spawn["count"] != 1
                    or (spawn["area"] not in FARM_AREAS and spawn["goal"] != "pip_on_corner_post")):
                continue
            props = dict(units[name]["properties"])
            if dict(props["Unit"]["properties"])["TClass"] != "ACharacterUnit":
                continue
            if spawn["goal"]:
                x, y, z, dx, dz = goals[spawn["goal"]]
                snap = 0
            else:
                cx, cz, y, corners = areas[spawn["area"]]
                i = visits.get(spawn["area"], 0)
                visits[spawn["area"]] = i + 1
                corner = corners[i % len(corners)]
                # Sample the original convex area with a stable spread for its residents.
                x, z = cx + (corner[0] - cx) * 0.30, cz + (corner[1] - cz) * 0.30
                dx, dz = cx - x, cz - z
                length = math.hypot(dx, dz)
                dx, dz = (dx / length, dz / length) if length > 0 else (0, -1)
                snap = 1
            collision = dict(props["aunitcollisioncomponentdata"]["properties"])
            assets = bake_animal(tool, install, spawn, output / name, with_marker=False)
            actors.append({"assets": assets, "position": (x, y, z), "facing": (dx, dz), "snap": snap,
                           "radius": collision["CollisionRadius"], "height": collision["Height"]})
        if not count <= len(actors) <= 16:
            raise ValueError("invalid original farm target count")
        payload = struct.pack("<4s8I", b"PSOP", 1, len(actors), count, offer["offer"]["speaker_message"],
                              reminder["source_index"], result["source_index"], hud["width"], hud["height"])
        for actor in actors:
            name = actor["assets"]["spawn"]["name"].encode("ascii")
            payload += struct.pack("<16s7fI", name, *actor["position"], *actor["facing"], actor["radius"],
                                   actor["height"], actor["snap"])
        (output / "pest-squirt.psop").write_bytes(payload)
        (output / hud["file"]).write_bytes((scratch / hud["file"]).read_bytes())
    report = {"version": 1, "actors": actors, "replies": [reminder["pack"], result["pack"]],
              "files": {name: (output / name).stat().st_size for name in ("pest-squirt.psop", hud["file"])}}
    (output / "pest-squirt.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Packaged the original {count}-animal objective and {len(actors)} original farm actors")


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
