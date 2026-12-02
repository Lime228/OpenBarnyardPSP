#!/usr/bin/env python3
"""Package EnvMain tree meshes, visibility-row placements and collision capsules."""

import argparse
import json
import math
import re
import struct
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs
from convert_dds import convert as convert_texture
from convert_frontend_instance_pack import load_source_meshes
from convert_frontend_terrain_pack import write_model
from convert_retail_sequence_models import texture_key
from inventory_frontend_instances import load_locator_dump, main_game_residency
from inventory_retail_models import run_export, run_tmdl
from inventory_retail_sequence import retail_file


MAX_INSTANCES = 1302
MAX_MESHES = 48
MAX_TEXTURES = 32
TREE_COLLISION_FILE = "tree-collision.pstc"
IDENTITY = ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))


def read_tree_tables(source: Path) -> tuple[list, dict]:
    engine = source.read_text(encoding="utf-8")

    def array(name: str) -> str:
        match = re.search(rf"\b{name}\s*\[[^]]*\]\s*=\s*\{{(.*?)\}};", engine, re.S)
        if match is None:
            raise ValueError(f"original ATreeManager table {name} is missing")
        return match[1]

    trunks = re.findall(r'\{\s*"([^"]*)"\s*,\s*(\d+)\s*\}', array("aModels"))
    foliage = re.findall(r'"([^"]*)"|\bTNULL\b', array("aFOBModelNames"))
    families = [(trunk.replace("\\\\", "/"), foliage[2 * int(index)].replace("\\\\", "/")) for trunk, index in trunks]
    names = re.findall(r'"([^"]+)"', array("aLocatorNames"))
    types = [int(index) for index in re.findall(r"\d+", array("aTrunkIndices"))]
    if len(families) != 8 or any(not canopy for _, canopy in families) or any(index >= len(families) for index in types):
        raise ValueError("invalid original ATreeManager family tables")
    return families, dict(zip(names, types, strict=True))


def bind_locators(locators: list, sections: list, prefixes: dict[str, int]) -> list[tuple]:
    trees = []
    for section in sections:
        start = section["first_locator"]
        end = start + section["locator_count"]
        for locator in locators[start:end]:
            name = locator["name"].casefold()
            family = next((index for prefix, index in prefixes.items() if name.startswith(prefix)), None)
            if family is not None:
                trees.append((locator, section["name"], family))
    trees.sort(key=lambda tree: tree[0]["index"], reverse=True)  # ATreeManager pushes each new tree to the front.
    if not trees or len(trees) > MAX_INSTANCES or len({locator["index"] for locator, _, _ in trees}) != len(trees):
        raise ValueError("invalid original EnvMain tree placements")
    return trees


def pack_tree_collision(trees: list[tuple]) -> tuple[bytes, int]:
    capsules = []
    for locator, _, _ in trees:
        # ATreeManager::CreateInstances uses simple capsules in EnvMain.
        if locator["flags2"] < 0:
            continue
        x, z, height = locator["position"]
        y = 0.7 - height
        scale = locator["scale"]
        name = locator["name"].casefold()
        if name.startswith("treelittle"):
            radius, length = 0.3 * scale, 3.7 * scale
        elif name.startswith("busha"):
            y += 0.5
            radius, length = 1.1 * scale, 0.6 * scale + 0.5
        else:
            radius, length = 1.3 * scale, 5.7 * scale
        if not (all(math.isfinite(value) for value in (x, y, z)) and
                0.0 < radius <= 100.0 and 0.0 < length <= 100.0):
            raise ValueError(f"invalid EnvMain tree capsule for locator {locator['index']}")
        capsules.append((x, y, z, radius, length, locator["index"]))
    # Keep one map-wide list, sorted by X for the PSP broad phase.
    capsules.sort(key=lambda capsule: capsule[0])
    header = struct.pack("<4sII", b"PSTC", 1, len(capsules))
    return header + b"".join(struct.pack("<5fI", *capsule) for capsule in capsules), len(capsules)


def merge_mesh(mesh: dict, attachments: list) -> dict:
    vertices, indices = [], []
    for matrix in attachments:
        for submesh in mesh["submeshes"]:
            base = len(vertices)
            for uv, position, colour in submesh["vertices"]:
                point = (*position, 1.0)
                transformed = [sum(matrix[column][axis] * point[column] for column in range(4)) for axis in range(3)]
                vertices.append((uv, transformed, colour))
            indices.extend(base + index for index in submesh["indices"])
    return {"vertices": vertices, "indices": indices}


def package(tool: Path, install: Path, workspace: Path, source: Path) -> dict:
    families, prefixes = read_tree_tables(source)
    locators, sections = load_locator_dump(workspace / "envmain-locators.json")
    trees = bind_locators(locators, sections, prefixes)
    vis = workspace / "envmain.vis.json"
    rows = [row["name"] for row in json.loads(vis.read_text(encoding="utf-8"))["sections"] if row["collision"]]
    output = workspace / "Trees"
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="tree-pack-", dir=output) as directory:
        scratch = Path(directory)
        startup = retail_file(install, "Data/Assets/lib_startup.trb")
        library_textures = {}
        for path, options in (("Data/Assets/lib_startup.trb", ("-texture-symbol", "instances_TTL")),
                              ("Data/Terrain/EnvMain/envmain_Common.ttl", ()), ("Data/Matlibs/trees.ttl", ())):
            library = retail_file(install, path)
            atlas = run_export(tool, "-psp-textures", library, scratch / "atlas.json", *options)
            for texture in atlas["textures"]:
                library_textures[texture_key(texture["name"])] = (library, texture["name"], options)
        properties = run_export(tool, "-psp-material-properties",
                                retail_file(install, "Data/MiscTextures/MaterialProperties.trb"), scratch / "material.json")
        clamp = {item["material"].casefold(): (int(item["address_u"] > 0), int(item["address_v"] > 0))
                 for item in properties["clamped"]}

        meshes, family_entries, textures, files = [], [], {}, {}

        def add_meshes(document: dict, attachments: list, lods: int) -> None:
            for mesh in load_source_meshes(document):
                name = texture_key(mesh["texture"])
                if name not in textures:
                    library, original, options = library_textures[name]
                    texture_index = len(textures)
                    texture_file = f"texture_{texture_index}.ptex"
                    dds = scratch / "texture.dds"
                    run_tmdl(tool, "-psp-texture", library, dds, "-texture", original, *options)
                    files[texture_file] = convert_texture(dds, scratch / texture_file, max_width=128,
                                                          resample_to_power_of_two=True)["bytes"]
                    textures[name] = texture_index
                filename = f"mesh_{len(meshes)}.pmes"
                files[filename] = write_model(merge_mesh(mesh, attachments), scratch / filename,
                                              with_vertex_colour=False)["bytes"]
                meshes.append((textures[name], lods, *clamp.get(mesh["material"].casefold(), (0, 0))))

        for family, (trunk, canopy) in enumerate(families):
            first = len(meshes)
            attachments = [IDENTITY]
            ground, radius = 0.0, 1.6 if family == 1 else 4.4
            if trunk:
                name = Path(trunk).stem.casefold()
                near = run_export(tool, "-psp-dump", startup, scratch / "near.json", "-model-name", name)
                had_low = near["lod_count"] > 1
                add_meshes(near, [IDENTITY], 1 if had_low else 3)
                if had_low:
                    add_meshes(run_export(tool, "-psp-dump", startup, scratch / "far.json", "-model-name", name, "-psp-low-lod"),
                               [IDENTITY], 2)
                attachments = [bone["bind_matrix"] for bone in near["skeleton"] if bone["name"].casefold().startswith("fob")]
                _, _, height, reach = near["render_sphere"]
                ground, radius = -height, reach * 1.5
                if not attachments or not math.isfinite(ground) or not 0.0 < radius <= 100.0:
                    raise ValueError(f"invalid original ATreeManager trunk {trunk}")
            add_meshes(run_export(tool, "-psp-dump", startup, scratch / "canopy.json", "-model-name", Path(canopy).stem.casefold()),
                       attachments, 3)
            family_entries.append((first, len(meshes) - first, ground, radius))

        if len(meshes) > MAX_MESHES or len(textures) > MAX_TEXTURES:
            raise ValueError("PSP tree resources exceed the shared model or texture table")
        library = struct.pack("<4sIII", b"PSTM", 1, len(meshes), len(textures))
        library += b"".join(struct.pack("<HHff", *family) for family in family_entries)
        library += b"".join(struct.pack("<4B", *mesh) for mesh in meshes)
        (scratch / "trees.pstm").write_bytes(library)
        files["trees.pstm"] = len(library)
        collision, collision_count = pack_tree_collision(trees)
        (scratch / TREE_COLLISION_FILE).write_bytes(collision)
        files[TREE_COLLISION_FILE] = len(collision)

        row_counts = {}
        for row in rows:
            visible = set(main_game_residency(vis, sections, row))
            selected = [(locator, family) for locator, section, family in trees if section in visible]
            payload = bytearray(struct.pack("<4sII", b"PSTR", 1, len(selected)))
            for locator, family in selected:
                payload.extend(struct.pack("<8fI", *locator["rotation"], *locator["position"], locator["scale"], family))
            filename = f"{row}.pstr"
            (scratch / filename).write_bytes(payload)
            files[filename] = len(payload)
            row_counts[row] = len(selected)
        report = {"version": 1, "locators": len(trees), "collision_capsules": collision_count,
                  "families": families, "meshes": len(meshes),
                  "textures": len(textures), "rows": row_counts, "files": files}
        (scratch / "trees.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        publish_outputs([(scratch / name, output / name) for name in [*files, "trees.json"]])
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("workspace", type=Path)
    args = parser.parse_args()
    source = Path(__file__).resolve().parents[3] / "OpenBarnyard/Source/Helpers/ATreeManager.cpp"
    report = package(args.tmdl.resolve(strict=True), args.install.resolve(strict=True),
                     args.workspace.resolve(strict=True), source)
    print(f"Packaged {report['locators']} original trees and bushes across {len(report['rows'])} visibility rows")
