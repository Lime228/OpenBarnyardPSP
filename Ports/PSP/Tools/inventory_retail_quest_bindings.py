#!/usr/bin/env python3
"""Join original quests, named requirements and interaction activities."""

import argparse
import json
import tempfile
from collections import defaultdict
from pathlib import Path


def build_bindings(story: dict, interactions: dict) -> dict:
    quests = {record["name"].casefold(): record for record in story["quests"]}
    requirements = defaultdict(list)
    for index, (kind, record) in enumerate(interactions["requirements"]):
        name = dict(record["properties"]).get("name")
        if name:
            requirements[name.casefold()].append(index)

    quest_events = defaultdict(set)
    for quest, record in quests.items():
        properties = dict(record["properties"])
        groups = [properties, *(dict(value["properties"]) for _, value in properties.get("elements", {}).get("properties", []))]
        for group in groups:
            for field in ("startseq", "endseq", "failseq"):
                if event := group.get(field):
                    quest_events[event.casefold()].add(quest)

    bound_quests = defaultdict(list)
    triggers = []
    unresolved_requirements = set()
    for interaction in interactions["interactions"]:
        properties = dict(interaction["properties"])
        trigger = properties.get("trigger", "")
        quests_in_sequence = defaultdict(set)
        for quest in quest_events.get(trigger.casefold(), ()):
            quests_in_sequence[quest].add("quest_event")

        requirement_bindings = []
        for name in properties.get("requirements", ()):
            indices = requirements.get(name.casefold(), [])
            requirement_bindings.append({"name": name, "source_indices": indices})
            if not indices:
                unresolved_requirements.add(name)
            for index in indices:
                kind, record = interactions["requirements"][index]
                if kind == "quest":
                    quest = dict(record["properties"]).get("quest", "").casefold()
                    if quest in quests:
                        quests_in_sequence[quest].add("requirement")

        operations = []
        for index in interaction["activity_indices"]:
            activity = interactions["activities"][index]
            kind = activity["type"]
            args = dict(activity["properties"])
            operation = {"index": index, "type": kind}
            if kind in ("quest", "questelement"):
                quest = args.get("name" if kind == "quest" else "quest", "").casefold()
                if quest in quests:
                    quests_in_sequence[quest].add(kind)
            if kind == "functioncall":
                operation.update(table=args.get("table"), function=args.get("function"))
            operations.append(operation)

        record_index = interaction["source_index"]
        for quest, sources in quests_in_sequence.items():
            bound_quests[quest].append({"interaction": record_index, "sources": sorted(sources)})
        triggers.append({"source_index": record_index, "trigger": trigger,
                         "requirements": requirement_bindings, "operations": operations})

    return {"version": 1,
            "quests": [{"name": record["name"], "source_index": record["source_index"],
                        "bindings": bound_quests[quest]} for quest, record in quests.items()],
            "interactions": triggers, "unresolved_requirements": sorted(unresolved_requirements)}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("quests", type=Path)
    parser.add_argument("interactions", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        result = build_bindings(json.loads(args.quests.read_bytes()), json.loads(args.interactions.read_bytes()))
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="quest-bindings-", dir=args.output.parent) as directory:
            pending = Path(directory) / args.output.name
            pending.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
            pending.replace(args.output)
    except (KeyError, OSError, ValueError) as error:
        parser.exit(1, f"Story quest binding failed: {error}\n")
    assigned = sum(bool(quest["bindings"]) for quest in result["quests"])
    print(f"Matched {assigned}/{len(result['quests'])} quest definitions to {len(result['interactions'])} original interactions")


if __name__ == "__main__":
    main()
