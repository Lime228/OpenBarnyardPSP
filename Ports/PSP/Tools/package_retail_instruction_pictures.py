#!/usr/bin/env python3
"""Convert the original Barnyard loading instruction pictures for PSP."""

import argparse
import json
import re
import subprocess
import tempfile
from pathlib import Path

from convert_barnyard_skin import publish_outputs
from convert_dds import convert
from inventory_retail_models import run_tmdl
from inventory_retail_sequence import retail_file


LANGUAGE_SUFFIXES = {"english": "", "german": "D", "spanish": "E", "french": "F", "italian": "I", "dutch": "N"}
LIBRARY_NAMES = {"bkg_SIM_milkweedD": "bkg_SIM_MilkweedD16"}  # Contains the original MilkweedD tile names.


def original_pictures(source: Path) -> list[str]:
    text = source.read_text(encoding="utf-8")
    _, table = text.split("s_aSimLoadingPictures[] = {", 1)
    pictures = re.findall(r"TPS8\(\s*(\w+)\s*\)", table.split("};", 1)[0])
    if not pictures or len(pictures) != len(set(pictures)):
        raise ValueError("invalid original loading picture table")
    return pictures


def package(tool: Path, install: Path, output: Path, pictures: list[str]) -> dict:
    output.mkdir(parents=True, exist_ok=True)
    entries = []
    with tempfile.TemporaryDirectory(prefix="instruction-pictures-", dir=output) as directory:
        scratch = Path(directory)
        dds = scratch / "tile.dds"
        for index, picture in enumerate(pictures):
            for language, suffix in LANGUAGE_SUFFIXES.items():
                name = picture + suffix
                library_name = LIBRARY_NAMES.get(name, name)
                entry = {"index": index, "picture": picture, "language": language, "name": name,
                         "library": f"Data/Matlibs/{library_name}.ttl"}
                entries.append(entry)
                files = {}
                try:
                    library = retail_file(install, entry["library"])
                    for tile in range(1, 7):
                        filename = f"{name}_{tile}.ptex"
                        dds.unlink(missing_ok=True)
                        run_tmdl(tool, "-psp-texture", library, dds, "-texture", f"{name}_{tile}.tga")
                        details = convert(dds, scratch / filename, pad_to_power_of_two=True)
                        # The PSP picture renderer uses the authored 640x480 crop.
                        min_width = 128 if tile in (3, 6) else 256
                        min_height = 256 if tile < 4 else 224
                        if details["source_width"] < min_width or details["source_height"] < min_height:
                            raise ValueError(f"{filename} is smaller than the original picture crop")
                        files[filename] = details["bytes"]
                    publish_outputs([(scratch / filename, output / filename) for filename in files])
                    entry.update(status="converted", files=files)
                except (OSError, ValueError, subprocess.TimeoutExpired) as error:
                    entry.update(status="unresolved", error=str(error))
        report = {"version": 1, "pictures": entries}
        (scratch / "instruction-pictures.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        (scratch / "instruction-pictures.json").replace(output / "instruction-pictures.json")
    return report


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
    source = Path(__file__).resolve().parents[3] / "OpenBarnyard/Source/Helpers/AGameLoader.cpp"
    result = package(args.tmdl.resolve(strict=True), install, output, original_pictures(source))
    entries = result["pictures"]
    done = sum(entry["status"] == "converted" for entry in entries)
    print(f"Packaged {done}/{len(entries)} original instruction picture variants")
    raise SystemExit(int(done != len(entries)))
