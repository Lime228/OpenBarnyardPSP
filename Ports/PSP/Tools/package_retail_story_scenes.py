#!/usr/bin/env python3
"""Batch the original story scenes and bake conversations the PSP player supports."""

import argparse
import json
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs
from inventory_frontend_instances import load_locator_dump
from inventory_retail_models import run_export
from inventory_retail_quest_bindings import build_bindings
from inventory_retail_sequence import main_properties, retail_file
from package_retail_miles_welcome import package


def conversation_blocker(sequence: dict, activities: list[dict], actor: str,
                         requirements: list[tuple], has_locator: bool) -> str | None:
    if sequence["trigger"] != "player" or not any(
        kind == "unittype" and props.get("category") == "primary" and props.get("match") == actor
        for kind, props in requirements
    ):
        return "requires its original event or actor selection"

    for activity in activities:
        if activity["type"] != "speechseq":
            continue
        props = dict(activity["properties"])
        if props.get("model", "convpoint_01").casefold() not in ("convpoint_01", "convpoint_pippost"):
            return f"requires camera rig {props['model']}"
        if (props.get("goal") not in (None, "pip_on_corner_post")
                or props["action"] not in ("camera", "setupactors", "bubble", "resetactors")):
            return f"requires speech staging {props.get('goal', props['action'])}"
    if not has_locator:
        return "requires a conversation locator outside the current EnvMain export"
    return None


def batch(tool: Path, install: Path, workspace: Path) -> dict:
    main_game = workspace / "EnvMain"
    locator_source = main_game / "envmain-locators.json"
    inventory = main_game / "interactions.json"
    encoded_audio = workspace / "AudioBanks/Encoded"
    story = json.loads((workspace / "Quests/story-quests.json").read_bytes())
    source = json.loads(inventory.read_bytes())
    bindings = build_bindings(story, source)
    sequences = {entry["source_index"]: entry for entry in source["interactions"]}
    bound_requirements = {entry["source_index"]: entry["requirements"] for entry in bindings["interactions"]}
    quests = {entry["name"]: entry for entry in story["quests"]}
    tiers = {quest: tier for tier in story["tiers"] for quest in tier["quests"]}
    locators, _ = load_locator_dump(locator_source)
    locator_names = {entry["name"].casefold() for entry in locators}
    output = main_game / "StoryScenes"
    output.mkdir(parents=True, exist_ok=True)

    unit_types = retail_file(install, "Data/Units/AllUnitTypes.trz")
    with tempfile.TemporaryDirectory(prefix="story-scenes-", dir=output) as directory:
        unit_export = run_export(tool, "-psp-properties", unit_types, Path(directory) / "units.json")
        units = {name.casefold(): entry for name, entry in main_properties(unit_export)}
    grouped = []
    for entry in bindings["quests"]:
        quest = entry["name"]
        actor = dict(quests[quest]["properties"]).get("quest_giver", "").casefold()
        tier = tiers.get(quest)
        locator = f"ql_a{tier['act']}t{tier['tier']:02}_conv_{actor}" if tier else ""
        unit = dict(units.get(actor, {}).get("properties", ())).get("Unit", {})
        screen_name = dict(unit.get("properties", ())).get("ScreenName", {}).get("locale_index", 0)
        scenes = []
        for binding in entry["bindings"]:
            index = binding["interaction"]
            original = sequences[index]
            activities = [source["activities"][i] for i in original["activity_indices"]]
            properties = dict(original["properties"])
            requirements = [source["requirements"][i] for requirement in bound_requirements[index]
                            for i in requirement["source_indices"]]
            fields = [(kind, dict(requirement["properties"])) for kind, requirement in requirements]
            scene = {"source_index": index, "trigger": properties.get("trigger"), "bindings": binding["sources"],
                     "requirements": requirements, "activity_indices": original["activity_indices"],
                     "activities": activities}
            scenes.append(scene)
            if not any(activity["type"] == "speech" for activity in activities):
                continue
            blocker = conversation_blocker(scene, activities, actor, fields, locator in locator_names)
            if blocker:
                scene["blocked_by"] = blocker
                continue

            quest_actions = [dict(activity["properties"]) for activity in activities if activity["type"] == "quest"]
            assigns_quest = any(props.get("name") == quest and not props.get("forcestate") for props in quest_actions)
            if assigns_quest and not screen_name:
                scene["blocked_by"] = "missing original quest giver screen name"
                continue
            destination = Path(f"Tier{tier['absolute_tier']}", str(entry["source_index"]), str(index))
            try:
                report = package(inventory, encoded_audio, output / destination,
                                 staging_sources=(tool, install, locator_source), quest_name=quest,
                                 locator_name=locator, source_index=index,
                                 speaker_message=screen_name if assigns_quest else 0,
                                 quest_index=entry["source_index"])
            except ValueError as error:
                scene["blocked_by"] = str(error)
            except FileNotFoundError as error:
                scene["blocked_by"] = f"missing original source {Path(error.filename).name}" if error.filename else str(error)
            else:
                scene["pack"] = destination.as_posix()
                scene["speaker_message"] = screen_name
                scene["dialogue"] = report
        grouped.append({"quest": quest, "source_index": entry["source_index"],
                        "tier": tier["absolute_tier"] if tier else None, "actor": actor, "scenes": scenes})

    result = {"version": 1, "quests": grouped}
    with tempfile.TemporaryDirectory(prefix="story-scenes-index-", dir=output) as directory:
        pending = Path(directory) / "story-scenes.json"
        pending.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        publish_outputs([(pending, output / pending.name)])
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("workspace", type=Path)
    args = parser.parse_args()
    install = args.install.resolve(strict=True)
    workspace = args.workspace.resolve(strict=True)
    if workspace.is_relative_to(install):
        parser.error("workspace must be outside the retail installation")
    result = batch(args.tmdl.resolve(strict=True), install, workspace)
    scenes = [scene for quest in result["quests"] for scene in quest["scenes"]]
    baked = sum("pack" in scene for scene in scenes)
    speech = sum("pack" in scene or "blocked_by" in scene for scene in scenes)
    print(f"Recorded {len(scenes)} story bindings across {len(result['quests'])} quest definitions")
    print(f"Baked {baked}/{speech} original story dialogue bindings")


if __name__ == "__main__":
    main()
