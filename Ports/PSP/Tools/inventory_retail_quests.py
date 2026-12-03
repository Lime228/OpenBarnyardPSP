#!/usr/bin/env python3
"""Inventory the original PC quest definitions and progression tiers."""

import argparse
import json
import subprocess
import tempfile
from pathlib import Path

from inventory_retail_models import run_export
from inventory_retail_sequence import main_properties, retail_file


QUESTS = "Data/Quests/editor_quests__1.trb"
TIERS = "Data/Quests/tier_data.trb"


def inventory_quests(tool: Path, install: Path, scratch: Path) -> dict:
    quest_properties = main_properties(run_export(tool, "-psp-properties", retail_file(install, QUESTS),
                                                  scratch / "quest-properties.json"))
    tier_properties = main_properties(run_export(tool, "-psp-properties", retail_file(install, TIERS),
                                                 scratch / "tier-properties.json"))

    definitions = {}
    for source_index, (key, entry) in enumerate(quest_properties):
        if key != "quest":
            continue
        properties = entry["properties"]
        name = dict(properties)["name"]
        if not name or name in definitions:
            raise ValueError(f"missing or duplicate quest name at source record {source_index}: {name!r}")
        definitions[name] = {"name": name, "source_index": source_index, "properties": properties}

    tier_quests = {}
    for source_index, (key, entry) in enumerate(tier_properties):
        if key != "tier_quest":
            continue
        fields = dict(entry["properties"])
        act, tier, quest = fields["act"], fields["tier"], fields["quest"]
        if type(act) is not int or type(tier) is not int or not 1 <= act <= 3 or tier < 1:
            raise ValueError(f"invalid act or tier at source record {source_index}")
        if quest not in definitions:
            raise ValueError(f"tier {act}.{tier} references unknown quest {quest!r}")
        tier_quests.setdefault((act, tier), []).append(quest)

    tiers = []
    for act in (1, 2, 3):
        act_tiers = sorted(tier for row_act, tier in tier_quests if row_act == act)
        if not act_tiers or act_tiers != list(range(1, len(act_tiers) + 1)):
            raise ValueError(f"missing original progression tiers in act {act}")
        for tier in act_tiers:
            tiers.append({"absolute_tier": len(tiers) + 1, "act": act, "tier": tier,
                          "quests": tier_quests[act, tier]})

    return {"version": 1, "sources": [QUESTS, TIERS], "quests": list(definitions.values()), "tiers": tiers}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        tool = args.tmdl.resolve(strict=True)
        install = args.install.resolve(strict=True)
        output = args.output.resolve()
        if output.is_relative_to(install):
            raise ValueError("output must be outside the retail installation")
        output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="quests-", dir=output.parent) as directory:
            scratch = Path(directory)
            report = inventory_quests(tool, install, scratch)
            pending = scratch / output.name
            pending.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
            pending.replace(output)
    except (KeyError, OSError, ValueError, subprocess.TimeoutExpired) as error:
        parser.exit(1, f"Story quest inventory failed: {error}\n")
    print(f"Read {len(report['quests'])} original quests and {len(report['tiers'])} progression tiers")


if __name__ == "__main__":
    main()
