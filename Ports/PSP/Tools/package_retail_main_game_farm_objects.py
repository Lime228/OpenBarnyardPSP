#!/usr/bin/env python3
"""Package the EnvMain scenery owned by the original AWindmillHelper."""

import argparse
import json
import math
import struct
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs
from convert_camera import multiply, quaternion_matrix, read_vector, transform_basis
from convert_dds import convert as convert_texture
from convert_frontend_instance_pack import InstanceLighting, load_instance_lighting, load_source_meshes, shade_instance_vertices
from convert_frontend_terrain_pack import parse_mesh, write_model
from convert_placed_terrain_cell import GLOBAL_LOCATOR_TRANSFORM
from convert_retail_sequence_models import texture_key
from finalize_frontend_terrain_pack import ALPHA_MODES
from inventory_frontend_instances import load_locator_dump
from inventory_retail_models import run_export, run_tmdl
from inventory_retail_sequence import retail_file
from package_sequence_terrain import apply_world_lighting, load_world_lighting
from read_retail_trb import read_sections


MODELS = ("windmill_tail", "windmill_blades", "weathervane_base", "weathervane_pointer", "waterwheel", "barnsign")
PLACEMENTS = (("wmill_01", 1.0), ("wmill_02", 0.7), ("wvane_01", 1.0), ("wwheel", 1.0), ("loc_barnsign", 1.0))
MAX_MESHES = 24
MAX_TEXTURES = 12
MAX_COLLISION_VERTICES = 32
MAX_COLLISION_TRIANGLES = 64


def collect_placements(locators: list) -> list:
    placements = []
    for name, scale in PLACEMENTS:
        # FindLocator chooses the first matching retail locator.
        locator = next((entry for entry in locators if entry["name"].casefold() == name), None)
        if locator is None:
            raise ValueError(f"missing original EnvMain locator {name}")
        local = quaternion_matrix(read_vector(locator["rotation"], 4, name),
                                  read_vector(locator["position"], 3, name))
        placements.append((local, scale))
    return placements


def attachment(model: dict, name: str) -> list:
    for bone in model.get("skeleton", ()):
        if bone["name"].casefold() == name:
            columns = bone["bind_matrix"]
            if len(columns) == 4:
                return [read_vector(column, 4, name) for column in columns]
    raise ValueError(f"missing original farm object attachment {name}")


def load_vane_base(document: dict, local: list, lighting: InstanceLighting) -> list:
    dx, dy, dz = lighting.direction
    direction = [x * dx + y * dy + z * dz for x, y, z, _ in local[:3]]
    meshes = load_source_meshes(document, include_normals=True)
    for mesh in meshes:
        vertices, indices = [], []
        for submesh in mesh["submeshes"]:
            indices.extend(len(vertices) + index for index in submesh["indices"])
            colours = shade_instance_vertices(submesh["normals"], direction, lighting)
            vertices.extend((uv, pos, colour) for (uv, pos, _), colour in zip(submesh["vertices"], colours, strict=True))
        mesh.update(vertices=vertices, indices=indices)
    return meshes


def pack_vane_collision(source: Path, symbols: list, locator: list) -> tuple[bytes, int]:
    sections, follow = read_sections(source)
    collision = next((symbol for symbol in symbols if symbol["name"] == "Collision"), None)
    if collision is None:
        raise ValueError("the original weather vane base has no collision symbol")
    stream, offset = collision["stream"], collision["offset"]
    mesh_count, = struct.unpack_from("<i", sections[stream], offset)
    if mesh_count != 1:
        raise ValueError("expected one original weather vane collision mesh")
    stream, mesh = follow(stream, offset + 4)
    bone, _, vertex_count, _, index_count, group_count, _ = struct.unpack_from("<i6I", sections[stream], mesh)
    if (bone != -1 or not 3 <= vertex_count <= MAX_COLLISION_VERTICES or
            not 3 <= index_count <= 3 * MAX_COLLISION_TRIANGLES or index_count % 3 or group_count != 1):
        raise ValueError("expected one root-level weather vane collider with a default surface")
    group_stream, group = follow(stream, mesh + 24)
    name_stream, name = follow(group_stream, group)
    face_count, = struct.unpack_from("<I", sections[group_stream], group + 12)
    if face_count * 3 != index_count or sections[name_stream][name:name + 8] != b"default\0":
        raise ValueError("unexpected weather vane collision surface")
    vertex_stream, offset = follow(stream, mesh + 4)
    vertices = struct.unpack_from(f"<{vertex_count * 3}f", sections[vertex_stream], offset)
    index_stream, offset = follow(stream, mesh + 12)
    indices = struct.unpack_from(f"<{index_count}H", sections[index_stream], offset)
    if max(indices) >= vertex_count or not all(math.isfinite(value) for value in vertices):
        raise ValueError("invalid weather vane collision geometry")

    # The PSP sweep converts back to the original Z-up terrain space before testing.
    placed = [transform_basis(locator, [*vertices[i:i + 3], 1.0]) for i in range(0, len(vertices), 3)]
    header = struct.pack("<4s3I", b"PSFC", 1, vertex_count, index_count)
    payload = b"".join(struct.pack("<3f", *vertex[:3]) for vertex in placed)
    return header + payload + struct.pack(f"<{index_count}H", *indices), face_count


def package(tool: Path, install: Path, workspace: Path) -> dict:
    locators, _ = load_locator_dump(workspace / "envmain-locators.json")
    placements = collect_placements(locators)
    profile = workspace / "Sky/sky.json"
    world_lighting = load_world_lighting(profile)
    skin_lighting = load_instance_lighting(profile)
    library = retail_file(install, "Data/Matlibs/windmillhelper.ttl")
    output = workspace / "FarmObjects"
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="farm-objects-", dir=output) as directory:
        scratch = Path(directory)
        atlas = run_export(tool, "-psp-textures", library, scratch / "textures.json")
        source_textures = {texture_key(item["name"]): item["name"] for item in atlas["textures"]}
        properties = run_export(tool, "-psp-material-properties",
                                retail_file(install, "Data/MiscTextures/MaterialProperties.trb"), scratch / "materials.json")
        addresses = {entry["material"].casefold(): (int(entry["address_u"] > 0), int(entry["address_v"] > 0))
                     for entry in properties["clamped"]}
        families, materials, textures, files, attachments = [], [], {}, {}, {}

        for name in MODELS:
            source = retail_file(install, f"Data/Models/{name}.trb")
            is_skin = name == "weathervane_base"
            document = run_export(tool, "-psp-dump" if is_skin else "-psp-terrain-cell", source,
                                  scratch / f"{name}.json", version=1 if is_skin else 2)
            if name == "windmill_tail" or is_skin:
                bone = "windmill_blades" if name == "windmill_tail" else "weathervane_pointer"
                attachments[bone] = attachment(document, bone)
            meshes = (load_vane_base(document, placements[2][0], skin_lighting) if is_skin else
                      [parse_mesh(mesh, i) for i, mesh in enumerate(document["meshes"])])
            families.append((len(materials), len(meshes)))
            for mesh in meshes:
                key = texture_key(mesh["texture"])
                if key not in textures:
                    index = len(textures)
                    dds = scratch / "texture.dds"
                    filename = f"texture_{index}.ptex"
                    run_tmdl(tool, "-psp-texture", library, dds, "-texture", source_textures[key])
                    info = convert_texture(dds, scratch / filename, max_width=128, resample_to_power_of_two=True)
                    files[filename] = info["bytes"]
                    textures[key] = (index, ALPHA_MODES[info["alpha_mode"]])
                texture, alpha = textures[key]
                materials.append((texture, alpha, *addresses.get(mesh["material"].casefold(), (0, 0))))
                filename = f"mesh_{len(materials) - 1}.pmes"
                mesh_path = scratch / filename
                files[filename] = write_model(mesh, mesh_path)["bytes"]
                if not is_skin:
                    mesh_path.write_bytes(apply_world_lighting(mesh_path.read_bytes(), world_lighting))

        if not 0 < len(materials) <= MAX_MESHES or not 0 < len(textures) <= MAX_TEXTURES:
            raise ValueError("EnvMain farm objects exceed the PSP model or texture table")
        catalog = bytearray(struct.pack("<4s3I", b"PFAO", 1, len(materials), len(textures)))
        for matrix, scale in placements:
            world = multiply(GLOBAL_LOCATOR_TRANSFORM, matrix)
            catalog.extend(struct.pack("<17f", *(value for column in world for value in column), scale))
        for name in ("windmill_blades", "weathervane_pointer"):
            catalog.extend(struct.pack("<16f", *(value for column in attachments[name] for value in column)))
        catalog.extend(b"".join(struct.pack("<HH", *family) for family in families))
        catalog.extend(b"".join(struct.pack("<4B", *material) for material in materials))
        (scratch / "farm-objects.pfao").write_bytes(catalog)
        files["farm-objects.pfao"] = len(catalog)
        vane = retail_file(install, "Data/Models/weathervane_base.trb")
        symbols = run_export(tool, "-psp-symbols", vane, scratch / "weathervane-symbols.json")
        collision, triangles = pack_vane_collision(vane, symbols["symbols"], placements[2][0])
        (scratch / "farm-collision.psfc").write_bytes(collision)
        files["farm-collision.psfc"] = len(collision)
        report = {"version": 1, "locators": [name for name, _ in PLACEMENTS], "models": dict(zip(MODELS, families, strict=True)),
                  "meshes": len(materials), "textures": len(textures), "collision_triangles": triangles, "files": files}
        (scratch / "farm-objects.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        publish_outputs([(scratch / name, output / name) for name in [*files, "farm-objects.json"]])
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("workspace", type=Path)
    args = parser.parse_args()
    report = package(args.tmdl.resolve(strict=True), args.install.resolve(strict=True), args.workspace.resolve(strict=True))
    print(f"Packaged {len(report['locators'])} original EnvMain farm objects, {report['meshes']} meshes, "
          f"{report['textures']} textures and {report['collision_triangles']} collision triangles")
