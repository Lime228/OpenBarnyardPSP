#!/usr/bin/env python3
"""Read the original cooking ingredient and recipe tables."""

import argparse
import json
import math
import struct
import subprocess
import tempfile
from pathlib import Path

from inventory_retail_models import run_export
from inventory_retail_sequence import retail_file
from read_retail_trb import read_sections


COOKING = "Data/MiniGameData/CookingGame/cooking.trb"
INGREDIENT = struct.Struct("<Iifi3i")
RECIPE = struct.Struct("<iIiiiI3I")


def read_cooking(source: Path, symbols: dict) -> dict:
    sections, follow = read_sections(source)
    addresses = {symbol["name"]: (symbol["stream"], symbol["offset"]) for symbol in symbols["symbols"]}

    def integer(name: str) -> int:
        section, offset = addresses[name]
        return struct.unpack_from("<i", sections[section], offset)[0]

    def string(section: int, offset: int) -> str | None:
        if struct.unpack_from("<I", sections[section], offset)[0] == 0:
            return None
        target, start = follow(section, offset)
        name, delimiter, _ = bytes(sections[target][start:start + 128]).partition(b"\0")
        if not delimiter or not name:
            raise ValueError("invalid original cooking name")
        return name.decode("ascii")

    def records(symbol: str, count: int, layout: struct.Struct) -> tuple[int, range]:
        section, start = addresses[symbol]
        end = start + count * layout.size
        if count <= 0 or end > len(sections[section]):
            raise ValueError(f"invalid original cooking table {symbol}")
        return section, range(start, end, layout.size)

    if integer("MaxIngredients") != 3:
        raise ValueError("unsupported recipe ingredient slot count")

    section, offsets = records("AllIngredients", integer("NumberOfIngredients"), INGREDIENT)
    ingredients = {}
    for offset in offsets:
        _, centred, scale, setup, *_ = INGREDIENT.unpack_from(sections[section], offset)
        name = string(section, offset)
        if name is None or name in ingredients or centred not in (0, 1) or not math.isfinite(scale) or scale <= 0:
            raise ValueError(f"invalid original ingredient {name!r}")
        ingredients[name] = {"name": name, "centred": bool(centred), "scale": scale, "setup": setup}

    section, offsets = records("AllRecipes", integer("NumberOfRecipes"), RECIPE)
    recipes = []
    for index, offset in enumerate(offsets):
        title, _, price, _, kind, *_ = RECIPE.unpack_from(sections[section], offset)
        dish = string(section, offset + 4)
        quest = string(section, offset + 20)
        names = [name for slot in range(3) if (name := string(section, offset + 24 + slot * 4)) is not None]
        if not dish or not names or any(name not in ingredients for name in names):
            raise ValueError(f"invalid ingredients for original recipe {index}")
        recipes.append({"index": index, "name": dish, "title_message": title, "price": price,
                        "type": kind, "quest": quest, "ingredients": names})

    return {"version": 1, "source": COOKING, "ingredients": list(ingredients.values()), "recipes": recipes}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    parser.add_argument("install", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    try:
        tool = args.tmdl.resolve(strict=True)
        install = args.install.resolve(strict=True)
        source = retail_file(install, COOKING)
        output = args.output.resolve()
        if output.is_relative_to(install):
            raise ValueError("output must be outside the retail installation")
        output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="cooking-", dir=output.parent) as directory:
            work = Path(directory)
            symbols = run_export(tool, "-psp-symbols", source, work / "symbols.json")
            report = read_cooking(source, symbols)
            pending = work / output.name
            pending.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
            pending.replace(output)
    except (KeyError, OSError, ValueError, struct.error, subprocess.TimeoutExpired) as error:
        parser.exit(1, f"Story cooking inventory failed: {error}\n")
    print(f"Read {len(report['recipes'])} original recipes and {len(report['ingredients'])} ingredients")


if __name__ == "__main__":
    main()
