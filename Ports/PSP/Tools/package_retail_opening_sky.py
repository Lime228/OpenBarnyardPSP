#!/usr/bin/env python3
"""Bake the original normal-weather dome and cloud layer."""

import argparse
import json
import math
import struct
from pathlib import Path

from convert_dds import convert as convert_texture
from convert_frontend_terrain_pack import write_model
from convert_mesh import PMES_COLOUR_VERTEX_SIZE, PMES_FORMAT_COLOUR_XYZ, PMES_MAGIC, PMES_VERSION
from inventory_retail_models import run_export, run_tmdl
from inventory_retail_sequence import retail_file
from read_retail_trb import read_sections


# Order in AWeatherManager and AGameTimeManager.
WEATHER_TYPES = ("normal", "heatwave", "lightrain", "heavyrain", "rainbow", "lightningstorm")
DAY_PHASES = ("dawn", "morning", "afternoon", "dusk", "night")


def read_character_lighting(sections, follow, symbols, weather_section, weather_offset, fx) -> dict:
    # AGameTimeFXManager uses the normal afternoon direction in every weather phase.
    direction_section, direction_offset = follow(weather_section, weather_offset + 4 * 2)
    direction = struct.unpack_from("<3f", sections[direction_section], direction_offset)
    length = math.hypot(*direction)
    scale, = [symbol for symbol in symbols["symbols"] if symbol["name"] == "lightscale"]
    shadow_scale = struct.unpack_from("<3f", sections[scale["stream"]], scale["offset"])
    ambient_scale = struct.unpack_from("<3f", sections[scale["stream"]], scale["offset"] + 16)
    shadow = struct.unpack_from("<3f", fx, 0x20)
    ambient = struct.unpack_from("<3f", fx, 0x30)
    darkening, intensity = struct.unpack_from("<2f", fx, 0x150)
    if length == 0.0 or not all(math.isfinite(value) for value in
                               (length, *shadow_scale, *ambient_scale, *shadow, *ambient, darkening, intensity)):
        raise ValueError("invalid original character lighting profile")

    def unit(value: float) -> float:
        return min(1.0, max(0.0, value))

    shadow = tuple(unit(channel * multiplier / 255.0) for channel, multiplier in zip(shadow, shadow_scale))
    ambient = tuple(unit(channel * multiplier / 255.0) for channel, multiplier in zip(ambient, ambient_scale))
    return {"direction": tuple(component / length for component in direction),
            "world_shadow": shadow, "world_ambient": ambient,
            "ambient": tuple(unit(channel * darkening) for channel in shadow),
            "diffuse": tuple(unit((bright - dark) * unit(intensity)) for bright, dark in zip(ambient, shadow))}


def read_time_fx(source: Path, symbols: dict, phase: int = 1, *, include_lighting: bool = False,
                 weather_index: int = 0) -> dict:
    if not 0 <= weather_index < len(WEATHER_TYPES) or not 0 <= phase < len(DAY_PHASES):
        raise ValueError("invalid original weather type or day phase")
    sections, follow = read_sections(source)

    weather, = [symbol for symbol in symbols["symbols"] if symbol["name"] == "weathersettings"]
    # The first weather is normal. SS01 uses morning (1); LoadMainGameImpl uses dawn (0).
    normal_section, normal_offset = follow(weather["stream"], weather["offset"])
    weather_section, weather_offset = follow(weather["stream"], weather["offset"] + 4 * weather_index)
    fx_section, fx_offset = follow(weather_section, weather_offset + 4 * phase)
    fx = sections[fx_section][fx_offset:fx_offset + 0x178]
    if len(fx) != 0x178:
        raise ValueError("truncated AGameTimeFX record")
    name_section, name_offset = follow(fx_section, fx_offset + 0x114)
    name = bytes(sections[name_section][name_offset:]).split(b"\0", 1)[0].decode("ascii")
    colour_matrix = list(struct.iter_unpack("<4f", fx[0x90:0xD0]))
    light_matrix = list(struct.iter_unpack("<4f", fx[0xD0:0x110]))
    index, = struct.unpack_from("<i", fx, 0x124)
    rotation_speed, = struct.unpack_from("<f", fx, 0x144)
    if index not in (0, 1) or not 0.0 <= rotation_speed <= 10.0:
        raise ValueError("invalid original sky texture index or rotation speed")
    if any(not 0.0 <= channel <= 255.0 for row in colour_matrix + light_matrix for channel in row[:3]):
        raise ValueError("invalid original sky colour")
    fog_colour = struct.unpack_from("<3f", fx, 0x40)
    fog_start, fog_end = struct.unpack_from("<2f", fx, 0x11C)
    if not 0.0 <= fog_start < fog_end or not math.isfinite(fog_end) or any(
        not 0.0 <= channel <= 255.0 for channel in fog_colour
    ):
        raise ValueError("invalid original fog profile")
    profile = {"name": name, "colour_matrix": colour_matrix, "light_matrix": light_matrix,
               "texture_index": index, "rotation_speed": rotation_speed,
               "fog_start": fog_start, "fog_end": fog_end, "fog_colour": tuple(round(channel) for channel in fog_colour)}
    if include_lighting:
        profile["character_lighting"] = read_character_lighting(sections, follow, symbols, normal_section, normal_offset, fx)
    return profile


def package_weather_profiles(tool: Path, install: Path, output: Path) -> dict:
    source = retail_file(install, "Data/GameTimeFXSettings.trb")
    symbols = run_export(tool, "-psp-symbols", source, output / "timefx-symbols.json")
    weather = {name: {phase: read_time_fx(source, symbols, phase_index, include_lighting=True, weather_index=weather_index)
                      for phase_index, phase in enumerate(DAY_PHASES)}
               for weather_index, name in enumerate(WEATHER_TYPES)}
    report = {"version": 1, "source": source.relative_to(install).as_posix(), "weather": weather}
    pending = output / "weather_profiles.json.tmp"
    pending.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    pending.replace(output / "weather_profiles.json")
    return report


def bake_dome(matrix: list) -> dict:
    # Match ASkyDome::GenerateDomeVertices and the original Windows dimensions.
    sides, rings = 14, 6
    radius, height = 180.0, 75.0
    vertices, indices = [], []
    stride = sides + 1
    for vertical_sign in (1, -1):
        base = len(vertices)
        for ring in range(rings):
            ratio = ring / (rings - 1)
            ring_radius = math.cos(ratio * math.pi / 2.0) * radius
            for side in range(stride):
                angle = math.tau * (side % sides) / sides
                horizontal = 2.0 * min(side, sides - side) / sides
                position = (math.sin(angle) * ring_radius, math.cos(angle) * ring_radius, vertical_sign * ratio * height)
                colour = 0xff000000
                for channel in range(3):
                    low = matrix[2][channel] + horizontal * (matrix[3][channel] - matrix[2][channel])
                    high = matrix[0][channel] + horizontal * (matrix[1][channel] - matrix[0][channel])
                    colour |= int(low + ratio * (high - low)) << (8 * channel)
                uv = (side / sides - 0.00390625, min(0.994140625, max(0.005859375, 1.2 - 1.5 * ratio)))
                vertices.append((uv, position, colour))
                if ring < rings - 1 and side < sides:
                    a = base + ring * stride + side
                    indices.extend((a, a + stride, a + 1, a + 1, a + stride, a + stride + 1))
    return {"vertices": vertices, "indices": indices}


def package(tool: Path, install: Path, output: Path, phase: int = 1) -> dict:
    source = retail_file(install, "Data/GameTimeFXSettings.trb")
    symbols = run_export(tool, "-psp-symbols", source, output / "timefx-symbols.json")
    fx = read_time_fx(source, symbols, phase, include_lighting=phase == 0)
    sky_library = retail_file(install, "Data/Sky/sky.ttl")
    texture_name = ("sky_sunny_16.tga", "sky_night_16.tga")[fx["texture_index"]]
    dds = output / "sky-clouds.dds"
    run_tmdl(tool, "-psp-texture", sky_library, dds, "-texture", texture_name)
    texture = convert_texture(dds, output / "sky-clouds.ptex", max_width=256)

    base = bake_dome(fx["colour_matrix"])
    vertices, indices = base["vertices"], base["indices"]
    payload = bytearray(struct.pack("<6I", PMES_MAGIC, PMES_VERSION, len(vertices), len(indices),
                                    PMES_COLOUR_VERTEX_SIZE, PMES_FORMAT_COLOUR_XYZ))
    for _, position, colour in vertices:
        payload.extend(struct.pack("<I3f", colour, *position))
    payload.extend(struct.pack(f"<{len(indices)}H", *indices))
    (output / "sky-base.pmes").write_bytes(payload)
    clouds = write_model(bake_dome(fx["light_matrix"]), output / "sky-clouds.pmes")
    (output / "sky.psky").write_bytes(struct.pack("<4sIf", b"PSKY", 1, fx["rotation_speed"]))
    red, green, blue = fx["fog_colour"]
    fog_argb = 0xFF000000 | (red << 16) | (green << 8) | blue
    (output / "fog.psfg").write_bytes(struct.pack("<4sIffI", b"PSFG", 1, fx["fog_start"], fx["fog_end"], fog_argb))
    report = {"time_fx": fx["name"], "texture": texture_name, "colour_matrix": fx["colour_matrix"],
              "rotation_speed": fx["rotation_speed"], "texture_width": texture["width"],
              "texture_height": texture["height"], "fog_start": fx["fog_start"], "fog_end": fx["fog_end"],
              "fog_colour": fx["fog_colour"], "bytes": len(payload) + clouds["bytes"] + texture["bytes"]}
    if "character_lighting" in fx:
        light = fx["character_lighting"]
        (output / "light.pslt").write_bytes(struct.pack("<4sI9f", b"PSLT", 1, *light["direction"], *light["ambient"], *light["diffuse"]))
        report["character_lighting"] = light
    (output / "sky.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tmdl", type=Path, required=True)
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument("--phase", choices=DAY_PHASES[:2])
    modes.add_argument("--all-weather-profiles", action="store_true")
    parser.add_argument("install", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    tool, install, output = args.tmdl.resolve(strict=True), args.install.resolve(strict=True), args.output.resolve()
    if output.is_relative_to(install):
        parser.error("output must be outside the retail installation")
    if args.all_weather_profiles:
        result = package_weather_profiles(tool, install, output)
        print(f"Packaged {sum(len(phases) for phases in result['weather'].values())} original weather and day phase bindings")
    else:
        result = package(tool, install, output, phase=DAY_PHASES.index(args.phase))
        print(f"Packaged the original {result['time_fx']} sky")
