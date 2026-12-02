#!/usr/bin/env python3
"""Export original sequence cameras and resolve actor animation bindings in bulk."""

import argparse
import json
import re
import subprocess
from collections import Counter
from pathlib import Path

from convert_camera import convert
from convert_retail_model_animations import clip_sample_rate
from inventory_retail_models import run_tmdl
from inventory_retail_sequence import inspect_script, retail_file


# Explicit camera models passed by AChickenFireMinigameState and AHoneyCollectingGame.
CAMERA_MODELS = {
    "cfp_overpwr_failcase": "cfpcamoverpwr",
    "cfp_underpwr_failcase": "cfpcamundrpwr",
    "ssch_main": "ssch_camerab",
}


def original_actor_names(source: Path) -> list[str]:
    text = source.read_text(encoding="utf-8")
    _, table = text.split("ms_aActorNames[ NUM_ACTORS ] = {", 1)
    retail = table.split("};", 1)[0].split("#ifdef BARNYARD_LATEST", 1)[0]
    return re.findall(r'"([^"]+)"', retail)


def export_camera(tool: Path, install: Path, output: Path, model: dict, clip: dict, bone: str, stem: str) -> dict:
    rate = clip_sample_rate(clip)
    if rate <= 0 or model["status"] != "resolved" or not model["key_libraries"]:
        raise ValueError("unresolved camera key library or unsupported sample rate")
    source = retail_file(install, model["source"])
    library = retail_file(install, model["key_libraries"][0])
    dump = output / f"{stem}.json"
    pending = dump.with_suffix(".json.tmp")
    run_tmdl(tool, "-psp-animation", source, pending, "-keylib", str(library),
             "-sequence", clip["name"], "-sample-rate", str(rate))
    sampled = json.loads(pending.read_bytes())
    if sampled["sequence"] != clip["name"] or sampled["sample_rate"] != rate or sampled["loop"] != (clip["mode"] == 0):
        raise ValueError("unexpected camera sequence export")
    bone, = [entry["name"] for entry in sampled["bones"] if entry["name"].casefold() == bone.casefold()]
    binary = f"{stem}.pcam"
    pending.replace(dump)
    convert(dump, output / binary, bone, preserve_roll=True)
    return {"status": "converted", "file": binary, "samples": dump.name, "sample_rate": rate, "frames": len(sampled["frames"])}


def package(tool: Path, install: Path, sequence_batch: Path, animation_report: Path, output: Path,
            actor_names: list[str]) -> dict:
    models = {}
    for model in json.loads(animation_report.read_bytes())["models"]:
        name = Path(model["source"]).stem.casefold()
        if name in models:
            raise ValueError(f"ambiguous retail animation model name {name}")
        models[name] = (model, {clip["name"].casefold(): clip for clip in model.get("sequences", [])})
    totals = {"cameras": Counter(), "animations": Counter()}
    records = []
    for source in sorted((install / "Data/ScriptedSequence").glob("*.tso"), key=lambda path: path.name.casefold()):
        script = inspect_script(source)
        manifest = sequence_batch / source.stem / "Sequence/sequence.json"
        scene_types = json.loads(manifest.read_bytes())["model_types"] if manifest.is_file() else []
        aliases = {entry["type"].casefold(): entry["model"] for entry in scene_types}
        folder = output / source.stem
        folder.mkdir(parents=True, exist_ok=True)
        cameras, animations = [], []
        camera_models = {}
        for track in script["camera_tracks"]:
            actor = actor_names[track["actor"]]
            model_name = CAMERA_MODELS.get(source.stem.casefold(), aliases.get(actor.casefold(), actor))
            camera_models[track["track"]] = model_name
            model, clips = models.get(model_name.casefold(), ({}, {}))
            binding = {"track": track["track"], "actor": actor, "source": model.get("source"), "events": []}
            bind = [None, None, None]
            for event in track["events"]:
                record = dict(event)
                if event["type"] == "command":
                    if event["name"] == "bindCamera":
                        bind = event["arguments"]
                else:
                    record["camera_bones"] = bind
                    clip = clips.get(event["name"].casefold())
                    try:
                        if not clip or not bind[0]:
                            raise ValueError("missing camera clip or bone binding")
                        record.update(export_camera(tool, install, folder, model, clip, bind[0],
                                                    f"camera-{track['track']}-{len(binding['events']):03}"))
                    except (KeyError, OSError, ValueError, subprocess.TimeoutExpired) as error:
                        record.update(status="unresolved", error=str(error))
                    totals["cameras"][record["status"]] += 1
                binding["events"].append(record)
            cameras.append(binding)
        for track in script["animation_tracks"]:
            actor = actor_names[track["actor"]]
            model_name = camera_models.get(track["track"], aliases.get(actor.casefold(), actor))
            model, clips = models.get(model_name.casefold(), ({}, {}))
            bindings = []
            for event in track["clips"]:
                clip = clips.get(event["clip"].casefold(), {})
                record = {**event, "status": "unresolved", "source": model.get("source")}
                if clip.get("status") == "converted":
                    relative = Path(model["directory"]) / clip["path"]
                    if (animation_report.parent / relative).is_file():
                        record.update(status="linked", panm=relative.as_posix())
                bindings.append(record)
                totals["animations"][record["status"]] += 1
            animations.append({"track": track["track"], "actor": actor, "model": model_name, "clips": bindings})
        report = {"version": 1, "sequence": source.stem, "cameras": cameras, "animations": animations,
                  "attachments": script["attachment_tracks"], "visibility": script["visibility_tracks"],
                  "master_timing": script["master_timing"], "master_cues": script["master_cues"]}
        (folder / "bindings.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        records.append(f"{source.stem}/bindings.json")
    summary = {"version": 1, "sequences": records, **totals}
    (output / "sequence-bindings.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    return summary


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("sequence_batch", type=Path)
    parser.add_argument("animation_report", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    install = args.install.resolve(strict=True)
    output = args.output.resolve()
    if output.is_relative_to(install):
        parser.error("output must be outside the retail installation")
    source = Path(__file__).resolve().parents[3] / "OpenBarnyard/Source/Units/ASSeqActorData.cpp"
    result = package(args.tmdl.resolve(strict=True), install, args.sequence_batch.resolve(strict=True),
                     args.animation_report.resolve(strict=True), output, original_actor_names(source))
    print(json.dumps({**result, "sequences": len(result["sequences"])}, sort_keys=True))
