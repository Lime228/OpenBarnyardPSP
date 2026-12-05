#!/usr/bin/env python3
"""Package original opening quest conversations, QuestVO and camera staging."""

import argparse
import json
import math
import shutil
import struct
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs
from convert_camera import multiply, quaternion_matrix, read_vector, transform_basis
from convert_placed_terrain_cell import GLOBAL_LOCATOR_TRANSFORM
from inventory_frontend_instances import load_locator_dump
from inventory_retail_models import run_export
from inventory_retail_quest_bindings import build_bindings
from inventory_retail_sequence import main_properties, retail_file
from package_retail_instruction_pictures import original_pictures


STAGING_BONES = ("char_01", "char_02", "cam_c01_a01", "targ_c01_a01", "cam_c01_a02", "targ_c01_a02")
QUEST_NAME = "Miles Welcome"
MAX_LINES = 32


def prepare_completion(quests: Path, unlocks: list[str]) -> dict:
    catalogue = json.loads(quests.read_bytes())
    current, following = catalogue["tiers"][:2]
    if current["quests"] != [QUEST_NAME] or current["absolute_tier"] != 1 or following["absolute_tier"] != 2:
        raise ValueError(f"unexpected original progression after {QUEST_NAME}")
    definitions = {entry["name"]: dict(entry["properties"]) for entry in catalogue["quests"]}
    animals = [definitions[name]["quest_giver"] for name in following["quests"]]
    if not 1 <= len(animals) <= 3 or len(set(animals)) != len(animals):
        raise ValueError("unsupported number of next-tier quest givers")
    if any(not name.isascii() or name != name.lower() or not name.replace("_", "").isalnum() or len(name) >= 16
           for name in animals):
        raise ValueError("invalid next-tier quest giver name")
    loader = Path(__file__).resolve().parents[3] / "OpenBarnyard/Source/Helpers/AGameLoader.cpp"
    pictures = original_pictures(loader)
    if not unlocks or any(name not in pictures for name in unlocks):
        raise ValueError("unknown original loading picture in Miles Welcome")
    mask = sum(1 << pictures.index(name) for name in set(unlocks))
    return {"next_tier": following["absolute_tier"], "animals": animals, "loading_picture_mask": mask}


def prepare_offer(activities: list[dict], quest_name: str, speaker_message: int, quest_index: int) -> dict:
    fade_indices = [i for i, activity in enumerate(activities) if activity["type"] == "fade"]
    speech_indices = [i for i, activity in enumerate(activities) if activity["type"] == "speech"]
    boundaries = (*fade_indices[:2], speech_indices[-1], *fade_indices[2:])
    # These boundaries match the PSP conversation states from the first fade out to the end.
    offer = {"quest_index": quest_index, "speaker_message": speaker_message, "assign_point": 0, "complete_point": 0}
    effects = {}
    for i, activity in enumerate(activities):
        props = dict(activity["properties"])
        point = 1 + sum(i > boundary for boundary in boundaries)
        if (activity["type"] == "gift" and props.get("itemtype") == "sunglasses"
                and props.get("receiver") == "secondary" and props.get("count") == 1 and props.get("genitem") is True):
            effects["sunglasses_point"] = point
        if (activity["type"] == "functioncall" and props.get("table") == "amiscfunctions"
                and props.get("function") == "enableplayersquirt" and props.get("arguments") == [True]):
            effects["enable_squirt_point"] = point
        if activity["type"] != "quest" or props.get("name") != quest_name:
            continue
        if speech_indices[0] <= i <= speech_indices[-1]:
            raise ValueError(f"quest activity within speech requires a line cue in {quest_name}")
        field = {None: "assign_point", "completed": "complete_point"}.get(props.get("forcestate"))
        if not field or offer[field]:
            raise ValueError(f"unsupported or duplicate quest action in {quest_name}")
        offer[field] = point
    if not offer["assign_point"] or (offer["complete_point"] and offer["complete_point"] < offer["assign_point"]):
        raise ValueError(f"invalid assignment or completion in {quest_name}")
    if effects:
        offer["effects"] = effects
    return offer


def prepare_staging(tool: Path, install: Path, locator_source: Path, scratch: Path, locator_name: str,
                    activities: list[dict]) -> dict:
    locators, _ = load_locator_dump(locator_source)
    locator, = [entry for entry in locators if entry["name"].casefold() == locator_name.casefold()]
    cameras = [dict(activity["properties"]) for activity in activities if activity["type"] == "speechseq"]
    rig_names = {props.get("model", "convpoint_01").casefold() for props in cameras if props["action"] == "camera"}
    rig_name, = rig_names or {"convpoint_01"}
    rigs = {"convpoint_01": "ConvPoint_01.trb", "convpoint_pippost": "ConvPoint_PipPost.trb"}
    if rig_name not in rigs:
        raise ValueError(f"unsupported original speech camera rig {rig_name}")
    source = retail_file(install, f"Data/Models/{rigs[rig_name]}")
    rig = run_export(tool, "-psp-animation-info", source, scratch / "convpoint.json")
    bones = {bone["name"].casefold(): bone for bone in rig["skeleton"]}
    original = multiply(GLOBAL_LOCATOR_TRANSFORM, quaternion_matrix(locator["rotation"], locator["position"]))
    # ASpeechSeqActivity takes -locator.up for the heading. SetYaw applies
    # yaw - 90 degrees about Y followed by the rig's +90 degrees about X.
    # The post rig has model index 2. The original helper leaves its yaw at zero.
    yaw = -math.pi / 2.0
    if rig_name == "convpoint_01":
        yaw += math.atan2(-original[1][0], -original[1][2])
    sine, cosine = math.sin(yaw), math.cos(yaw)
    rotation = [[cosine, 0, -sine, 0], [0, 1, 0, 0], [sine, 0, cosine, 0], original[3]]
    matrix = multiply(rotation, GLOBAL_LOCATOR_TRANSFORM)
    positions = {}
    for name in STAGING_BONES:
        translation = read_vector(bones[name]["bind_matrix"][3], 4, name)
        if translation[3] != 1.0:
            raise ValueError(f"invalid original conversation rig bone {name}")
        positions[name] = transform_basis(matrix, translation)[:3]
    if rig_name == "convpoint_pippost":
        # The original inserts Pip in actor slot one, then the player.
        positions["char_01"], positions["char_02"] = positions["char_02"], positions["char_01"]
    return {"locator": locator["name"], "rig": source.relative_to(install).as_posix(), "positions": positions}


def package(inventory: Path, encoded_audio: Path, output: Path,
            *, staging_sources: tuple[Path, Path, Path] | None = None, quests: Path | None = None,
            quest_name: str = QUEST_NAME, locator_name: str = "ql_a1t01_conv_miles",
            speaker_message: int = 0, quest_index: int = 0, source_index: int | None = None) -> dict:
    data = json.loads(inventory.read_bytes())
    if source_index is None:
        offer_requirements = {f"{quest_name} Not Given", f"{quest_name} Quest Not Given"}
        interaction, = [entry for entry in data["interactions"]
                        if offer_requirements.intersection(dict(entry["properties"]).get("requirements", ()))
                        and dict(entry["properties"]).get("trigger") == "player"]
    else:
        interaction, = [entry for entry in data["interactions"] if entry["source_index"] == source_index]
    activities = [data["activities"][i] for i in interaction["activity_indices"]]
    speech = []
    fades_before_speech = []
    fades_after_speech = []
    loading_picture_unlocks = []
    completes_quest = False
    for index, activity in zip(interaction["activity_indices"], activities, strict=True):
        props = dict(activity["properties"])
        if activity["type"] == "fade":
            duration = float(props["time"])
            if not math.isfinite(duration) or duration <= 0.0:
                raise ValueError(f"invalid original fade duration in activity {index}")
            fades = fades_after_speech if speech else fades_before_speech
            fades.append({"direction": props["fade"], "seconds": duration})
            continue
        if (activity["type"] == "functioncall" and props.get("table") == "amiscfunctions"
                and props.get("function") == "enableinstructionscreen"):
            picture, = props["arguments"]
            loading_picture_unlocks.append(picture)
            continue
        if (activity["type"] == "quest" and props.get("name") == QUEST_NAME
                and props.get("forcestate") == "completed" and len(fades_after_speech) == 1):
            completes_quest = True
        if activity["type"] != "speech":
            continue
        if fades_after_speech:
            raise ValueError(f"unexpected fade between original speech activities at {index}")
        if props["category"] not in ("primary", "secondary") or props["wait"] != 1 or props.get("camera", 1) != 1:
            raise ValueError(f"unsupported original speech activity {index}")
        message = props["message"]
        cue = props.get("sfx", -1)
        if type(message) is not int or type(cue) is not int:
            raise ValueError(f"unresolved original dialogue message or voice cue in activity {index}")
        speech.append((message, cue, int(props["category"] == "secondary")))
    if not speech or len(speech) > MAX_LINES:
        raise ValueError(f"unsupported original speech line count {len(speech)}")
    for fades in (fades_before_speech, fades_after_speech):
        if [fade["direction"] for fade in fades] != ["out", "in"]:
            raise ValueError("expected a fade out and in on each side of the original conversation")
    fades = fades_before_speech + fades_after_speech
    completion = None
    if quests:
        if not staging_sources or not completes_quest:
            raise ValueError("quest completion requires staging and the original completion activity")
        completion = prepare_completion(quests, loading_picture_unlocks)
    offer = None
    if speaker_message:
        if not staging_sources or completion:
            raise ValueError("a quest offer requires authored staging and its own catalogue version")
        offer = prepare_offer(activities, quest_name, speaker_message, quest_index)

    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="miles-welcome-", dir=output) as name:
        scratch = Path(name)
        staging = prepare_staging(*staging_sources, scratch, locator_name, activities) if staging_sources else None
        version = 3 if staging else 1
        if completion:
            version = 4
        if offer:
            version = 6 if offer.get("effects") else 5
        payload = struct.pack("<4sII", b"PSMW", version, len(speech))
        payload += b"".join(struct.pack("<IiI", *entry) for entry in speech)
        if staging:
            payload += b"".join(struct.pack("<3f", *staging["positions"][bone]) for bone in STAGING_BONES)
            payload += struct.pack("<4f", *(fade["seconds"] for fade in fades))
        if completion:
            animals = completion["animals"]
            payload += struct.pack("<III", completion["loading_picture_mask"], completion["next_tier"], len(animals))
            payload += struct.pack("<16s16s16s", *(name.encode("ascii") for name in animals + [""] * (3 - len(animals))))
        if offer:
            payload += struct.pack("<IIII", offer["quest_index"], offer["speaker_message"],
                                   offer["assign_point"], offer["complete_point"])
            if effects := offer.get("effects"):
                payload += struct.pack("<II", effects.get("sunglasses_point", 0), effects.get("enable_squirt_point", 0))
        (scratch / "dialogue.psmw").write_bytes(payload)
        files = {"dialogue.psmw": len(payload)}
        for cue in sorted({cue for _, cue, _ in speech if cue >= 0}):
            filename = f"{cue}.padp"
            source = encoded_audio / f"Data/Sound/FSB/QuestVO.fsb/{cue:06}-00-0.padp"
            shutil.copyfile(source, scratch / filename)
            files[filename] = source.stat().st_size
        report = {"version": 1, "quest": quest_name, "source_index": interaction["source_index"],
                  "lines": len(speech), "files": files,
                  "loading_picture_unlocks": loading_picture_unlocks, "fades": fades}
        if staging:
            report["staging"] = staging
        if completion:
            report["completion"] = completion
        if offer:
            report["offer"] = offer
        (scratch / "dialogue.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        publish_outputs([(scratch / filename, output / filename) for filename in [*files, "dialogue.json"]])
    return report


def package_tier_introductions(args: argparse.Namespace, staging: tuple[Path, Path, Path]) -> None:
    catalogue = json.loads(args.quests.read_bytes())
    selected, = [tier for tier in catalogue["tiers"] if tier["absolute_tier"] == args.introductions_tier]
    definitions = {entry["name"]: entry for entry in catalogue["quests"]}
    tool, install, _ = staging
    unit_types = retail_file(install, "Data/Units/AllUnitTypes.trz")
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="quest-unit-types-", dir=args.output) as directory:
        units = dict(main_properties(run_export(tool, "-psp-properties", unit_types, Path(directory) / "units.json")))
    actors = []
    for quest in selected["quests"]:
        definition = definitions[quest]
        actor = dict(definition["properties"])["quest_giver"]
        if not actor.isascii() or actor != actor.lower() or not actor.replace("_", "").isalnum() or len(actor) > 15:
            raise ValueError(f"invalid quest giver folder name {actor!r}")
        locator = f"ql_a{selected['act']}t{selected['tier']:02}_conv_{actor}"
        unit = dict(units[actor]["properties"])["Unit"]
        speaker_message = dict(unit["properties"])["ScreenName"]["locale_index"]
        report = package(args.inventory, args.encoded_audio, args.output / actor, staging_sources=staging,
                         quest_name=quest, locator_name=locator, speaker_message=speaker_message,
                         quest_index=definition["source_index"])
        print(f"Packaged {report['lines']} original lines for {quest}")
        actors.append(actor)
    if not 1 <= len(actors) <= 3 or len(actors) != len(set(actors)):
        raise ValueError("the PSP tier needs one to three distinct original quest givers")
    index = struct.pack("<4sII", b"PSQT", 1, len(actors))
    index += b"".join(struct.pack("<16s", actor.encode("ascii")) for actor in actors)
    with tempfile.TemporaryDirectory(prefix="story-tier-", dir=args.output) as directory:
        pending = Path(directory) / "tier.psqt"
        pending.write_bytes(index)
        manifest = {"version": 1, "tier": args.introductions_tier, "animals": actors, "bytes": len(index)}
        (pending.parent / "tier.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        publish_outputs([(pending, args.output / pending.name), (pending.parent / "tier.json", args.output / "tier.json")])


def package_quest_followups(args: argparse.Namespace, staging: tuple[Path, Path, Path]) -> None:
    catalogue = json.loads(args.quests.read_bytes())
    data = json.loads(args.inventory.read_bytes())
    quest_name = args.followups_of
    quest, = [entry for entry in catalogue["quests"] if entry["name"] == quest_name]
    selected, = [tier for tier in catalogue["tiers"] if quest_name in tier["quests"]]
    actor = dict(quest["properties"])["quest_giver"]
    locator = f"ql_a{selected['act']}t{selected['tier']:02}_conv_{actor}"
    bindings = build_bindings(catalogue, data)
    quest_bindings, = [entry["bindings"] for entry in bindings["quests"] if entry["name"] == quest_name]
    sequences = {entry["source_index"]: entry for entry in bindings["interactions"]}
    followups = []
    for binding in quest_bindings:
        index = binding["interaction"]
        sequence = sequences[index]
        if sequence["trigger"] != "player":
            continue
        requirements = [data["requirements"][i] for ref in sequence["requirements"] for i in ref["source_indices"]]
        fields = [(kind, dict(record["properties"])) for kind, record in requirements]
        if not any(kind == "quest" and props.get("quest") == quest_name and props.get("given") is True
                   for kind, props in fields):
            continue
        if not any(kind == "unittype" and props.get("category") == "primary" and props.get("match") == actor
                   for kind, props in fields):
            continue
        report = package(args.inventory, args.encoded_audio, args.output / str(index), staging_sources=staging,
                         quest_name=quest_name, locator_name=locator, source_index=index)
        followups.append({"scene": report, "requirements": sequence["requirements"], "operations": sequence["operations"]})
    if not followups:
        raise ValueError(f"no player-triggered follow-up conversations for {quest_name}")
    report_path = args.output / "followups.json"
    report_path.write_text(json.dumps({"version": 1, "quest": quest_name, "scenes": followups}, indent=2) + "\n",
                           encoding="utf-8")
    print(f"Packaged {len(followups)} original follow-up conversations for {quest_name}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--locators", type=Path)
    parser.add_argument("--quests", type=Path, help="original story quest catalogue for the tier transition")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--introductions-tier", type=int, help="batch the original tier quest offers by actor")
    mode.add_argument("--followups-of", help="batch supported conversation packs for an assigned quest")
    parser.add_argument("inventory", type=Path)
    parser.add_argument("encoded_audio", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    staging_sources = (args.tmdl, args.install, args.locators)
    if any(staging_sources) and not all(staging_sources):
        parser.error("camera staging needs --tmdl, --install and --locators")
    staging = tuple(path.resolve(strict=True) for path in staging_sources) if all(staging_sources) else None
    if args.introductions_tier or args.followups_of:
        if not staging or not args.quests:
            parser.error("quest batches require camera staging and --quests")
        if args.introductions_tier:
            package_tier_introductions(args, staging)
        else:
            package_quest_followups(args, staging)
    else:
        report = package(args.inventory, args.encoded_audio, args.output, staging_sources=staging, quests=args.quests)
        print(f"Packaged {report['lines']} original Miles Welcome dialogue lines")
