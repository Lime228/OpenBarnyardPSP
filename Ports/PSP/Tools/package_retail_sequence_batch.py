#!/usr/bin/env python3
"""Batch-convert original sequence models and their declared textures."""

import argparse
import json
import struct
import subprocess
from collections import Counter
from pathlib import Path

from convert_retail_sequence_models import convert_models
from inventory_retail_sequence import inspect_script, write_inventory


def original_files(root: Path, extension: str) -> dict[str, Path]:
    return {path.stem.casefold(): path for path in root.iterdir()
            if path.is_file() and path.suffix.casefold() == extension}


def package(tool: Path, install: Path, output: Path, max_width: int) -> dict:
    scripts = install / "Data/ScriptedSequence"
    model_types = install / "Data/ModelTypes/Libs/ScriptedSequence"
    descriptors = original_files(scripts, ".trb")
    types = original_files(model_types, ".trb")
    records = []
    model_counts = Counter()
    for key, script in sorted(original_files(scripts, ".tso").items()):
        stem = script.stem
        record = {"sequence": stem}
        records.append(record)
        missing = [category for category, matches in (("descriptor", descriptors), ("model-types", types)) if key not in matches]
        try:
            if missing:
                record.update(status="missing-declarations", missing=missing, tracks=inspect_script(script)["tracks"])
                continue
            folder = output / stem
            inventory = write_inventory(tool, install, stem, folder / "Sequence")
            models = convert_models(tool, install, inventory, folder / "SequenceModels", max_width, include_standalone=True)
        except (KeyError, OSError, ValueError, struct.error, subprocess.TimeoutExpired) as error:
            record.update(status="error", error=str(error))
            continue
        model_counts.update(models["status_counts"])
        record.update(status="processed", tracks=inventory["script"]["tracks"],
                      model_report=f"{stem}/SequenceModels/sequence_models.json",
                      model_counts=models["status_counts"], missing_material_libraries=models["missing_material_libraries"],
                      geometry_bytes=models["geometry_bytes"], texture_bytes=models["texture_bytes"])
    report = {"version": 1, "sequence_counts": dict(sorted(Counter(row["status"] for row in records).items())),
              "model_counts": dict(sorted(model_counts.items())), "sequences": records}
    pending = output / "sequence-batch.json.tmp"
    pending.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    pending.replace(output / "sequence-batch.json")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("--max-width", type=int, choices=(32, 64, 128, 256, 512), default=128)
    parser.add_argument("install", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    install = args.install.resolve(strict=True)
    output = args.output.resolve()
    if output.is_relative_to(install):
        parser.error("output must be outside the retail installation")
    tool = args.tmdl.resolve(strict=True)
    (tool.parent / "Logs").mkdir(exist_ok=True)
    output.mkdir(parents=True, exist_ok=True)
    report = package(tool, install, output, args.max_width)
    print(json.dumps({"sequences": report["sequence_counts"], "models": report["model_counts"]}, sort_keys=True))
    raise SystemExit(int("error" in report["sequence_counts"]))
