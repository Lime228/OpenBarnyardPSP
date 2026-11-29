#!/usr/bin/env python3
"""Package the retail daylight shadow and highlight maps used by EnvMain actors."""

import argparse
import json
import struct
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs
from convert_dds import convert as convert_texture
from inventory_retail_models import run_export, run_tmdl
from inventory_retail_sequence import retail_file
from read_retail_trb import read_sections


def read_skin_lights(source: Path, symbols: dict) -> tuple[list[tuple[str, str]], dict[str, int]]:
    sections, follow = read_sections(source)
    symbol, = [entry for entry in symbols["symbols"] if entry["name"] == "skinlight"]
    section, offset = symbol["stream"], symbol["offset"]
    count, = struct.unpack_from("<I", sections[section], offset)
    records, start = follow(section, offset + 4)
    if not 1 <= count <= 256 or start + 40 * count > len(sections[records]):
        raise ValueError("invalid original SkinLight table")

    def read_name(section: int, offset: int) -> str:
        target, position = follow(section, offset)
        value, terminator, _ = bytes(sections[target][position:]).partition(b"\0")
        if not value or not terminator:
            raise ValueError("invalid original SkinLight name")
        return value.decode("ascii")

    textures = []
    profiles = {}
    for index in range(count):
        record = start + 40 * index
        # SkinLight::szTex1 is the daylight highlight and szTex2 is the daylight shadow.
        textures.append((read_name(records, record + 4), read_name(records, record)))
        model_count, = struct.unpack_from("<I", sections[records], record + 32)
        model_section, model_start = follow(records, record + 36)
        if model_start + 4 * model_count > len(sections[model_section]):
            raise ValueError("invalid original SkinLight material list")
        for material in range(model_count):
            name = read_name(model_section, model_start + 4 * material)
            profiles.setdefault(name.casefold(), index)
    return textures, profiles


def bind_materials(meshes: list[dict], profiles: dict[str, int], costumed_mesh: int = -1,
                   costumes: tuple[str, ...] = ("",)) -> list[tuple[int, ...]]:
    if len(meshes) != 2:
        raise ValueError("EnvMain skin-light bindings require two actor meshes")
    # FindSkinLight falls back to the first original profile for unmatched materials.
    materials = tuple(profiles.get(("ss_" + mesh["material"]).casefold(), 0) for mesh in meshes)
    return [tuple(profiles.get(costume.casefold(), 0) if index == costumed_mesh else material
                  for index, material in enumerate(materials)) for costume in costumes]


def package(tool: Path, install: Path, envmain: Path, output: Path) -> dict:
    player_root = envmain / "Player"
    animal_root = envmain / "Animals"
    players = json.loads((player_root / "sim_players.json").read_text(encoding="utf-8"))["players"]
    animals = json.loads((animal_root / "sim_animals.json").read_text(encoding="utf-8"))["animals"]
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="skin-lighting-", dir=output) as directory:
        scratch = Path(directory)
        source = retail_file(install, "Data/MiscTextures/SkinLighting.trb")
        symbols = run_export(tool, "-psp-symbols", source, scratch / "symbols.json")
        textures, profiles = read_skin_lights(source, symbols)
        bindings = {}
        for player in players:
            costumes = sorted(player["costumes"], key=lambda costume: costume["index"])
            if len(costumes) != 7 or player["costume_mesh"] not in (0, 1):
                raise ValueError("invalid EnvMain player costume slots")
            bindings[player["gender"]] = bind_materials(
                player["meshes"], profiles, player["costume_mesh"], tuple(costume["lighting"] for costume in costumes)
            )
        for animal in animals:
            bindings[animal["spawn"]["name"]] = bind_materials(animal["meshes"], profiles)
        if bindings.keys() != {"male", "female", "miles"}:
            raise ValueError("expected both EnvMain players and Miles")

        actors = [(player_root / player["gender"], player) for player in players]
        actors += [(animal_root / animal["spawn"]["name"], animal) for animal in animals]
        for folder, actor in actors:
            texture_files = [mesh["texture_file"] for mesh in actor["meshes"] if "texture_file" in mesh]
            texture_files.extend(costume["file"] for costume in actor.get("costumes", []))
            for filename in texture_files:
                # Extra GU draws use the opaque base mesh's depth to constrain their coverage.
                if any(alpha != 255 for alpha in (folder / filename).read_bytes()[27::4]):
                    raise ValueError(f"expected an opaque EnvMain actor texture in {folder.name}/{filename}")

        used_profiles = sorted({index for rows in bindings.values() for row in rows for index in row})
        library = retail_file(install, "Data/MiscTextures/SkinLighttex.ttl")
        files = {}
        for index in used_profiles:
            for kind, texture in zip(("shadow", "highlight"), textures[index]):
                dds = scratch / "light.dds"
                filename = f"{kind}-{index:02}.ptex"
                run_tmdl(tool, "-psp-texture", library, dds, "-texture", texture)
                details = convert_texture(dds, scratch / filename)
                if (details["width"], details["height"]) != (32, 32):
                    raise ValueError("expected a 32x32 original SkinLight map")
                files[filename] = details["bytes"]
        for name, slots in bindings.items():
            filename = f"{name}.pslm"
            (scratch / filename).write_bytes(struct.pack("<4sII", b"PSLM", 1, len(slots)) +
                                             bytes(index for slot in slots for index in slot))
            files[filename] = (scratch / filename).stat().st_size
        manifest = {"version": 1, "bindings": bindings, "profiles": used_profiles, "files": files}
        (scratch / "skin_lighting.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        publish_outputs([(scratch / name, output / name) for name in [*files, "skin_lighting.json"]])
    return manifest


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("envmain", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    result = package(args.tmdl.resolve(strict=True), args.install.resolve(strict=True),
                     args.envmain.resolve(strict=True), args.output.resolve())
    print(f"Packaged {len(result['profiles'])} original EnvMain daylight skin-light profiles")
