#!/usr/bin/env python3
"""Package the original apple pie ingredients, sources and HUD icons."""

import argparse
import json
import struct
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs
from convert_dds import convert, pad_rgba, read_dds
from convert_frontend_instance_pack import load_source_meshes
from convert_frontend_terrain_pack import write_model
from convert_texture import PTEX_FORMAT_RGBA8888_SWIZZLED, PTEX_MAGIC, PTEX_VERSION, swizzle_rgba8888
from inventory_retail_models import run_export, run_tmdl
from inventory_retail_quest_bindings import build_bindings
from inventory_retail_sequence import main_properties, retail_file


def unit_model(tool: Path, install: Path, units: dict, unit: str, scratch: Path) -> str:
    fields = dict(units[unit]["properties"]) if unit in units else None
    if fields is None:
        # The applepie entry declares the inventory unit apple_pie in its Unit data.
        fields, = [properties for entry in units.values() if "properties" in entry
                   and (properties := dict(entry["properties"]))
                   and dict(properties.get("Unit", {}).get("properties", ())).get("Name") == unit]
    animations = dict(fields["Animations"]["properties"])
    descriptor, = animations["Models"]
    source = retail_file(install, f"Data/ModelTypes/{descriptor}.trb")
    root = dict(main_properties(run_export(tool, "-psp-properties", source, scratch / "model-type.json")))
    model = dict(root["AnimatableObjectType"]["properties"])["Model"]
    return f"Data/Models/{model}.trb"


def bake_model(tool: Path, install: Path, model: str, library: str, symbol: str, name: str, scratch: Path) -> dict:
    mesh, = load_source_meshes(run_export(tool, "-psp-dump", retail_file(install, model), scratch / "model.json"))
    vertices, indices = [], []
    for submesh in mesh["submeshes"]:
        indices.extend(len(vertices) + index for index in submesh["indices"])
        vertices.extend(submesh["vertices"])
    model_name = f"{name}.pmes"
    texture_name = f"{name}.ptex"
    write_model({"vertices": vertices, "indices": indices}, scratch / model_name)
    dds = scratch / f"{name}.dds"
    run_tmdl(tool, "-psp-texture", retail_file(install, library), dds, "-texture-symbol", symbol, "-texture", mesh["texture"])
    texture = convert(dds, scratch / texture_name, max_width=128)
    return {"source": model, "library": library, "symbol": symbol, "material": mesh["material"],
            "texture": mesh["texture"], "alpha": texture["alpha_mode"], "mesh_file": model_name, "texture_file": texture_name}


def bake_icon(tool: Path, library: Path, symbol: str, section: dict, name: str, scratch: Path) -> dict:
    dds = scratch / f"{name}.dds"
    run_tmdl(tool, "-psp-texture", library, dds, "-texture-symbol", symbol, "-texture", section["texture"])
    width, height, pixels = read_dds(dds)
    left, top = section["point1"]
    right, bottom = section["point2"]
    if not (0 <= left < right <= width and 0 <= top < bottom <= height):
        raise ValueError(f"original HUD section {section['name']} exceeds its atlas")
    cropped = b"".join(pixels[(y * width + left) * 4:(y * width + right) * 4] for y in range(top, bottom))
    width, height = right - left, bottom - top
    stride = max(4, 1 << (width - 1).bit_length())
    rows = max(8, 1 << (height - 1).bit_length())
    swizzled = swizzle_rgba8888(pad_rgba(cropped, width, height, stride, rows), stride, rows)
    header = struct.pack("<6I", PTEX_MAGIC, PTEX_VERSION, stride, rows, stride, PTEX_FORMAT_RGBA8888_SWIZZLED)
    filename = f"{name}.ptex"
    (scratch / filename).write_bytes(header + swizzled)
    return {"file": filename, "width": width, "height": height, "section": section["name"]}


def bake_counter(catalogue: dict, interaction: dict, quest: str, icons: dict, scratch: Path) -> None:
    bindings = build_bindings(catalogue, interaction)
    record, = [entry for entry in bindings["quests"] if entry["name"] == quest]
    scenes = {entry["interaction"] for entry in record["bindings"]}
    indices = {index for entry in interaction["interactions"] if entry["source_index"] in scenes
               for index in entry["activity_indices"]}
    actual = [dict(interaction["activities"][i]["properties"]) for i in indices
              if interaction["activities"][i]["type"] == "itemcounthud"]
    backing = icons["count-backing"]
    payload = bytearray(struct.pack("<4sIII", b"PSIH", 1, backing["width"], backing["height"]))
    for name in ("rock", "apple", "flour"):
        value = icons[f"count-{name}"]
        counts = {props["setrequired"] for props in actual if "setrequired" in props and
                   props.get("texture", "").casefold() == value["section"].casefold()}
        required, = counts
        payload.extend(struct.pack("<III", value["width"], value["height"], required))
    (scratch / "counter.psih").write_bytes(payload)


def player_actions(workspace: Path) -> dict:
    root = workspace / "EnvMain/Player"
    players = json.loads((root / "sim_players.json").read_bytes())["players"]
    actions = {}
    for player in players:
        gender = player["gender"]
        clips = {clip["name"].casefold(): clip for clip in player["clips"]}
        actions[gender] = {}
        for name, named_set in (("kick", "default"), ("pickup", "default"), ("pickup_rock", "default"),
                                ("putaway", "default"), ("drop_rock", "carrylarge")):
            animations = next(entry["animations"] for entry in player["animation_sets"] if entry["name"] == named_set)
            declaration, = [animation for animation in animations if animation["Name"] == name]
            clip = clips[declaration["ExportedName"].casefold()]
            path = root / gender / clip["path"]
            if not path.is_file() or path.stat().st_size != clip["bytes"]:
                raise ValueError(f"missing original {gender} animation {name}")
            actions[gender][name] = {"set": named_set, "declaration": declaration, "clip": clip,
                                     "path": path.relative_to(workspace).as_posix()}
    return actions


def package(tool: Path, install: Path, workspace: Path) -> dict:
    story = json.loads((workspace / "Quests/regrowth.json").read_bytes())
    kitchen = json.loads((workspace / "Quests/recipes.json").read_bytes())
    interaction = json.loads((workspace / "EnvMain/interactions.json").read_bytes())
    recipe, = [entry for entry in kitchen["recipes"] if entry["quest"] == "Pig Apple Pie"]
    types = {entry["name"]: entry for entry in story["types"]}
    apple, sack = types["apple"], types["grainsack"]
    apples = [entry for entry in story["fruit_trees"] if entry["fruit"] == apple["name"]]
    schemas = [entry for entry in story["crate_schemas"] if any(item["unit"] == "flour" for item in entry["contents"])]
    sacks = [entry for entry in story["containers"] if entry["type"] == sack["name"]
             and any(entry["schema"] == schema["name"] for schema in schemas)]
    if not apples or not sacks or any(not entry["slots"] for entry in apples):
        raise ValueError("missing original apple or flour sources")

    def stage_model(info: dict, offset: int) -> str:
        return story["models"][info["first_model"] + offset].replace("\\", "/")

    source_sim = "Data/Assets/lib_simact1.trb"
    source_startup = "Data/Assets/lib_startup.trb"
    source_units = retail_file(install, "Data/Units/AllUnitTypes.trz")
    hud = json.loads((workspace / "GUITextures/gui_sections.inventory.json").read_bytes())
    output = workspace / "EnvMain/ApplePieIngredients"
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="apple-pie-items-", dir=output) as directory:
        scratch = Path(directory)
        units = dict(main_properties(run_export(tool, "-psp-properties", source_units, scratch / "units.json")))
        entries = (
            ("apple-unripe", stage_model(apple, apple["stages"] - 3), source_sim, "miscobj_TTL"),
            ("apple", stage_model(apple, apple["stages"] - 2), source_startup, "instances_TTL"),
            ("flour-sack", stage_model(sack, sack["stages"] - 2), source_startup, "instances_TTL"),
            ("flour", unit_model(tool, install, units, "flour", scratch), source_sim, "cooking_obj_TTL"),
            ("apple-pie", unit_model(tool, install, units, recipe["name"], scratch), source_sim, "cooking_obj_TTL"),
        )
        models = {name: bake_model(tool, install, model, library, symbol, name, scratch)
                  for name, model, library, symbol in entries}
        icons = {}
        sections = (("count-backing", "Score_Wood_Thin", source_startup, "gui_hud_TTL"),
                    ("count-rock", "Recipe_Rock", source_sim, "gui_by_sim_TTL"),
                    ("count-apple", "Apple", source_sim, "gui_by_sim_TTL"),
                    ("count-flour", "flour", source_sim, "gui_by_sim_TTL"))
        for name, section_name, library, symbol in sections:
            section, = [record for record in hud["sections"] if record["name"] == section_name]
            icons[name] = bake_icon(tool, retail_file(install, library), symbol, section, name, scratch)
        catalogue = json.loads((workspace / "Quests/story-quests.json").read_bytes())
        bake_counter(catalogue, interaction, recipe["quest"], icons, scratch)

        triggers = (apple["interaction"], sack["interaction"] or "defaulttree")
        bindings = [{"source_index": entry["source_index"], "trigger": dict(entry["properties"])["trigger"],
                     "activities": [interaction["activities"][i] for i in entry["activity_indices"]]}
                    for entry in interaction["interactions"] if dict(entry["properties"]).get("trigger") in triggers]
        if {binding["trigger"] for binding in bindings} != set(triggers):
            raise ValueError("missing original apple tree or grain sack interaction")
        names = [name for entry in models.values() for name in (entry["mesh_file"], entry["texture_file"])]
        names.extend(entry["file"] for entry in icons.values())
        names.append("counter.psih")
        report = {"version": 1, "recipe": recipe, "models": models, "icons": icons, "apple_trees": apples,
                  "flour_sacks": sacks, "flour_schemas": schemas, "source_interactions": bindings,
                  "player_actions": player_actions(workspace),
                  "files": {name: (scratch / name).stat().st_size for name in names}}
        (scratch / "ingredients.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        publish_outputs([(scratch / name, output / name) for name in [*names, "ingredients.json"]])
    return report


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
    report = package(args.tmdl.resolve(strict=True), install, workspace)
    print(f"Packaged {len(report['apple_trees'])} apple trees, {len(report['flour_sacks'])} flour sacks, "
          f"{len(report['models'])} original models, and {len(report['icons'])} HUD sections")
