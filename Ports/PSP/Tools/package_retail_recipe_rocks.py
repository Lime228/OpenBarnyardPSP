#!/usr/bin/env python3
"""Package the original EnvMain recipe rocks and the apple pie discovery."""

import argparse
import json
import math
import struct
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs
from convert_camera import multiply, quaternion_matrix, read_vector
from convert_dds import convert as convert_texture
from convert_frontend_instance_pack import load_source_meshes
from convert_frontend_terrain_pack import write_model
from convert_placed_terrain_cell import GLOBAL_LOCATOR_TRANSFORM
from inventory_frontend_instances import load_locator_dump
from inventory_retail_models import run_export, run_tmdl
from inventory_retail_sequence import main_properties, retail_file
from read_retail_trb import read_sections


REGROWTH = "Data/TreeRegrowth/treeregrowth.trb"


def rock_source(source: Path, symbols: dict) -> tuple[str, str]:
    sections, follow = read_sections(source)
    addresses = {entry["name"]: (entry["stream"], entry["offset"]) for entry in symbols["symbols"]}

    def text(section: int, offset: int) -> str:
        target, start = follow(section, offset)
        name, delimiter, _ = bytes(sections[target][start:start + 128]).partition(b"\0")
        if not delimiter or not name:
            raise ValueError("invalid original growth table name")
        return name.decode("ascii")

    enum_section, enum_start = addresses["EnumNames"]
    for index in range(64):
        pointer = enum_start + index * 4
        if struct.unpack_from("<I", sections[enum_section], pointer)[0] == 0:
            break
        if text(enum_section, pointer) == "rock":
            break
    else:
        raise ValueError("missing original rock growth type")
    if struct.unpack_from("<I", sections[enum_section], pointer)[0] == 0:
        raise ValueError("missing original rock growth type")

    bone_section, bone_start = addresses["BoneNames"]
    mapping_section, mapping_start = addresses["GrowthMapping"]
    model_index = sections[mapping_section][mapping_start + index * 40 + 0x20]
    model_section, model_start = addresses["ModelNames"]
    return text(bone_section, bone_start + index * 4), text(model_section, model_start + model_index * 4).replace("\\", "/")


def recipe_activities(data: dict, followups: dict) -> tuple[float, dict, dict, int]:
    requirements = {dict(entry["properties"]).get("name"): (kind, dict(entry["properties"]))
                    for kind, entry in data["requirements"]}
    _, pickup = requirements["instance_rock_close_to_secondary"]
    radius = float(pickup["maxradius"])
    if not math.isfinite(radius) or not 0 < radius < 2 or pickup["type"] != "rock":
        raise ValueError("invalid original recipe rock interaction radius")

    event, = [name for name, (kind, props) in requirements.items()
              if kind == "specialevent" and props.get("type") == "got_apple_pie_rock"]
    absent, = [name for name, (kind, props) in requirements.items()
               if kind == "group" and props.get("invert") and props.get("requirements") == [event]]
    found, = [row for row in followups["scenes"] if event in {ref["name"] for ref in row["requirements"]}]
    missing, = [row for row in followups["scenes"] if absent in {ref["name"] for ref in row["requirements"]}]
    operations = [row["index"] for row in found["operations"]]
    kinds = [data["activities"][i]["type"] for i in operations]
    position, = [i for i, kind in enumerate(kinds) if kind == "questelement"]
    props = dict(data["activities"][operations[position]]["properties"])
    if (props.get("quest") != "Pig Apple Pie" or props.get("elementnum") != 1 or not props.get("completed")
            or position <= max(i for i, kind in enumerate(kinds) if kind == "speech")
            or sum(kind == "fade" for kind in kinds[:position]) != 2):
        raise ValueError("apple pie rock reply has an unsupported original quest cue")
    return radius, found["scene"], missing["scene"], props["elementnum"]


def package(tool: Path, install: Path, workspace: Path) -> dict:
    output = workspace / "EnvMain/RecipeRocks"
    output.mkdir(parents=True, exist_ok=True)
    kitchen = json.loads((workspace / "Quests/recipes.json").read_bytes())
    recipe = kitchen["recipes"][0]
    if recipe["quest"] != "Pig Apple Pie" or len(recipe["ingredients"]) != 3:
        raise ValueError("the first original rock must unlock the apple pie recipe")
    followup_root = workspace / "EnvMain/PigApplePie"
    followups = json.loads((followup_root / "followups.json").read_bytes())
    data = json.loads((workspace / "EnvMain/interactions.json").read_bytes())
    radius, found, missing, element = recipe_activities(data, followups)
    locators, _ = load_locator_dump(workspace / "EnvMain/envmain-locators.json")

    with tempfile.TemporaryDirectory(prefix="recipe-rocks-", dir=output) as directory:
        scratch = Path(directory)
        source = retail_file(install, REGROWTH)
        symbols = run_export(tool, "-psp-symbols", source, scratch / "growth.json")
        prefix, model_path = rock_source(source, symbols)
        rocks = [locator for locator in locators if locator["name"].casefold().startswith(prefix.casefold())]
        if not rocks or len(rocks) > 64:
            raise ValueError("invalid recipe rock placement count")

        model = retail_file(install, model_path)
        mesh, = load_source_meshes(run_export(tool, "-psp-dump", model, scratch / "rock.json"))
        vertices, indices = [], []
        for submesh in mesh["submeshes"]:
            indices.extend(len(vertices) + index for index in submesh["indices"])
            vertices.extend(submesh["vertices"])
        write_model({"vertices": vertices, "indices": indices}, scratch / "rock.pmes")

        for library, texture, output_name in (("Instances", mesh["texture"], "rock.ptex"),
                                               ("gui_BY_Sim", r"HUD\Recipie.tga", "page.ptex")):
            dds = scratch / f"{output_name}.dds"
            run_tmdl(tool, "-psp-texture", retail_file(install, f"Data/Matlibs/{library}.ttl"), dds, "-texture", texture)
            convert_texture(dds, scratch / output_name, max_width=256)

        units = retail_file(install, "Data/Units/AllUnitTypes.trz")
        types = dict(main_properties(run_export(tool, "-psp-properties", units, scratch / "units.json")))

        def screen_name(name: str) -> int:
            unit = dict(types[name]["properties"])["Unit"]
            return dict(unit["properties"])["ScreenName"]["locale_index"]

        count = sum(entry["type"] == recipe["type"] for entry in kitchen["recipes"])
        config = bytearray(struct.pack("<4sIf10I", b"PSRR", 1, radius, len(rocks), count,
                                       found["source_index"], missing["source_index"], element, screen_name("pig"),
                                       recipe["title_message"], *(screen_name(ingredient) for ingredient in recipe["ingredients"])))
        for locator in rocks:
            name = locator["name"]
            local = quaternion_matrix(read_vector(locator["rotation"], 4, name), read_vector(locator["position"], 3, name))
            world = multiply(GLOBAL_LOCATOR_TRANSFORM, local)
            scale = float(locator["scale"])
            if not math.isfinite(scale) or scale <= 0:
                raise ValueError(f"invalid recipe rock scale at {name}")
            config.extend(struct.pack("<17f", *(value for column in world for value in column), scale))
        (scratch / "rocks.psrr").write_bytes(config)
        files = {name: (scratch / name).stat().st_size for name in ("rock.pmes", "rock.ptex", "page.ptex", "rocks.psrr")}
        report = {"version": 1, "model": model_path, "locators": [r["name"] for r in rocks],
                  "replies": [found["source_index"], missing["source_index"]], "files": files}
        (scratch / "recipe-rocks.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        publish_outputs([(scratch / name, output / name) for name in [*files, "recipe-rocks.json"]])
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
    result = package(args.tmdl.resolve(strict=True), install, workspace)
    print(f"Packaged {len(result['locators'])} original recipe rocks and two apple pie replies")
