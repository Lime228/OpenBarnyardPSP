#!/usr/bin/env python3
"""Package the original Miles Welcome dialogue and its referenced QuestVO."""

import argparse
import json
import shutil
import struct
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs


def package(inventory: Path, encoded_audio: Path, output: Path) -> dict:
    data = json.loads(inventory.read_bytes())
    interaction, = [entry for entry in data["interactions"]
                    if "Miles Welcome Quest Not Given" in dict(entry["properties"]).get("requirements", ())]
    speech = []
    for index in interaction["activity_indices"]:
        activity = data["activities"][index]
        if activity["type"] != "speech":
            continue
        props = dict(activity["properties"])
        if props["category"] not in ("primary", "secondary") or props["wait"] != 1:
            raise ValueError(f"unsupported original speech activity {index}")
        speech.append((props["message"], props.get("sfx", -1), int(props["category"] == "secondary")))
    if not speech or len(speech) > 16:
        raise ValueError("invalid original Miles Welcome line count")

    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="miles-welcome-", dir=output) as name:
        scratch = Path(name)
        payload = struct.pack("<4sII", b"PSMW", 1, len(speech))
        payload += b"".join(struct.pack("<IiI", *entry) for entry in speech)
        (scratch / "dialogue.psmw").write_bytes(payload)
        files = {"dialogue.psmw": len(payload)}
        for cue in sorted({cue for _, cue, _ in speech if cue >= 0}):
            filename = f"{cue}.padp"
            source = encoded_audio / f"Data/Sound/FSB/QuestVO.fsb/{cue:06}-00-0.padp"
            shutil.copyfile(source, scratch / filename)
            files[filename] = source.stat().st_size
        report = {"version": 1, "source_index": interaction["source_index"], "lines": len(speech), "files": files}
        (scratch / "dialogue.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        publish_outputs([(scratch / filename, output / filename) for filename in [*files, "dialogue.json"]])
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inventory", type=Path)
    parser.add_argument("encoded_audio", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    report = package(args.inventory, args.encoded_audio, args.output)
    print(f"Packaged {report['lines']} original Miles Welcome dialogue lines")
