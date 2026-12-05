#!/usr/bin/env python3
"""Bake the original roaming milk launcher settings, drop models and texture."""

import argparse
import json
import math
import struct
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs
from convert_dds import convert
from convert_frontend_instance_pack import load_source_meshes
from convert_frontend_terrain_pack import write_model
from inventory_retail_models import run_export, run_tmdl
from inventory_retail_sequence import main_properties, retail_file
from read_retail_trb import read_sections


def package(tool: Path, install: Path, output: Path) -> None:
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="milk-squirt-", dir=output) as directory:
        scratch = Path(directory)
        source = retail_file(install, "Data/MilkParticles/SimMilk.trb")
        symbols = run_export(tool, "-psp-symbols", source, scratch / "milk-symbols.json")
        header, = [symbol for symbol in symbols["symbols"] if symbol["name"] == "MilkParticleData"]
        sections, follow = read_sections(source)
        block, offset = header["stream"], header["offset"]
        speed, side, up, rate, count, model_count = struct.unpack_from("<4f2h", sections[block], offset + 4)
        if not 1 <= model_count <= 5 or count < model_count:
            raise ValueError("invalid original milk particle counts")
        table, start = follow(block, offset + 24)
        models = []
        for i in range(model_count):
            block, offset = follow(table, start + i * 4)
            path, separator, _ = bytes(sections[block][offset:offset + 128]).partition(b"\0")
            if not separator:
                raise ValueError("unterminated original milk model path")
            models.append(path.decode("ascii"))

        units_path = retail_file(install, "Data/Units/AllUnitTypes.trz")
        units = dict(main_properties(run_export(tool, "-psp-properties", units_path, scratch / "units.json")))
        player = dict(units["player"]["properties"])
        props = dict(player["AMilkComponent"]["properties"] if "AMilkComponent" in player else player["amilkcomponent"]["properties"])
        values = (speed, side, up, rate, props["milkrechargerate"], props["milkfiredelay"],
                  props["milkmaxammo"], props["milkfirespeed"], math.radians(props["milkverticalangle"]))
        if not all(math.isfinite(value) for value in values):
            raise ValueError("invalid original milk launcher settings")

        files = ["launcher.psmq", "drops.ptex"]
        (scratch / files[0]).write_bytes(struct.pack("<4sII9f", b"PSMQ", 1, model_count, *values))
        texture = scratch / "drops.dds"
        library = retail_file(install, "Data/Particles/pbarnyard.ttl")
        run_tmdl(tool, "-psp-texture", library, texture, "-texture", r"Particles\milkdrop.tga")
        convert(texture, scratch / files[1], max_width=64)
        for i, path in enumerate(models):
            model, = load_source_meshes(run_export(tool, "-psp-dump", retail_file(install, path), scratch / "model.json"))
            vertices, indices = [], []
            for submesh in model["submeshes"]:
                indices.extend(len(vertices) + index for index in submesh["indices"])
                vertices.extend(submesh["vertices"])
            name = f"drop-{i}.pmes"
            write_model({"vertices": vertices, "indices": indices}, scratch / name)
            files.append(name)

        manifest = {"version": 1, "source": source.relative_to(install).as_posix(), "models": models,
                    "files": {name: (scratch / name).stat().st_size for name in files}}
        (scratch / "launcher.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        publish_outputs([(scratch / name, output / name) for name in [*files, "launcher.json"]])
    print(f"Packaged {model_count} original milk drop models and the roaming player launcher")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    install = args.install.resolve(strict=True)
    output = args.output.resolve()
    if output.is_relative_to(install):
        parser.error("output must be outside the retail installation")
    package(args.tmdl.resolve(strict=True), install, output)
