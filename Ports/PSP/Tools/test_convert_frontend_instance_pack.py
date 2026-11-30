#!/usr/bin/env python3

import json
import math
import pathlib
import struct
import tempfile
import unittest

from convert_frontend_instance_pack import convert, load_instance_lighting


def source_vertex(position: list[float], uv: list[float]) -> dict[str, object]:
    return {
        "position": position,
        "uv": uv,
        "bones": [0, 0, 0, 0],
        "weights": [255, 0, 0, 0],
    }


class FrontendInstancePackTests(unittest.TestCase):
    def write_fixture(self, root: pathlib.Path) -> tuple[pathlib.Path, pathlib.Path]:
        inventory = root / "inventory.json"
        inventory.write_text(
            json.dumps(
                {
                    "version": 1,
                    "resident_section_names": ["Barn"],
                    "instances": [
                        {
                            "index": 4,
                            "name": "fncw02_0",
                            "model_index": 9,
                            "model_name": "fncw02",
                            "model_path": "data/models/fncw02.trb",
                            "vis_section_name": "Barn",
                            "rotation": [0.0, 0.0, 0.0, 1.0],
                            "position": [10.0, 20.0, 30.0],
                            "scale": 2.0,
                        },
                        {
                            "index": 5,
                            "name": "fncw02_1",
                            "model_index": 9,
                            "model_name": "fncw02",
                            "model_path": "data/models/fncw02.trb",
                            "vis_section_name": "Hillbase",
                            "rotation": [0.0, 0.0, 0.0, 1.0],
                            "position": [100.0, 0.0, 0.0],
                            "scale": 1.0,
                        },
                    ],
                }
            ),
            encoding="utf-8",
        )
        model = root / "model.json"
        model.write_text(
            json.dumps(
                {
                    "version": 1,
                    "skeleton": [{"name": "root", "parent": None}],
                    "lods": [
                        {
                            "shader": "skin",
                            "meshes": [
                                {
                                    "material": "fencewhite",
                                    "texture": "World\\fencewhite.tga",
                                    "submeshes": [
                                        {
                                            "bone_palette": [0],
                                            "vertices": [
                                                source_vertex([0.0, 0.0, 0.0], [0.0, 0.0]),
                                                source_vertex([1.0, 0.0, 0.0], [1.0, 0.0]),
                                                source_vertex([0.0, 1.0, 0.0], [0.0, 1.0]),
                                            ],
                                            "triangle_strip": [0, 1, 2],
                                        }
                                    ],
                                }
                            ],
                        }
                    ],
                }
            ),
            encoding="utf-8",
        )
        return inventory, model

    def test_bakes_only_resident_instances_with_exact_transform(self) -> None:
        with tempfile.TemporaryDirectory() as temporary_name:
            root = pathlib.Path(temporary_name)
            inventory, model = self.write_fixture(root)
            output = root / "output"
            manifest = convert(inventory, model, output, "fncw02", "frontend_instances_fncw02")
            self.assertEqual(manifest["source_instances"], 1)
            self.assertEqual(manifest["resident_sections"], ["Barn"])
            self.assertEqual(len(manifest["models"]), 1)
            self.assertEqual(len(manifest["textures"]), 1)
            payload = (output / "frontend_instances_fncw02_model_0.pmes").read_bytes()
            magic, version, vertices, indices, vertex_size, vertex_format = struct.unpack_from("<6I", payload)
            self.assertEqual((magic, version, vertices, indices, vertex_size, vertex_format), (0x53454D50, 1, 3, 3, 24, 1))
            positions = [struct.unpack_from("<3f", payload, 24 + index * 24 + 12) for index in range(3)]
            self.assertEqual(positions, [(10.0, 20.0, 30.0), (12.0, 20.0, 30.0), (10.0, 22.0, 30.0)])

    def test_envmain_bakes_retail_light_with_locator_rotation(self) -> None:
        with tempfile.TemporaryDirectory() as temporary_name:
            root = pathlib.Path(temporary_name)
            inventory, model = self.write_fixture(root)
            instances = json.loads(inventory.read_text(encoding="utf-8"))
            instances["instances"][0]["rotation"] = [0.0, math.sqrt(0.5), 0.0, math.sqrt(0.5)]
            inventory.write_text(json.dumps(instances), encoding="utf-8")
            document = json.loads(model.read_text(encoding="utf-8"))
            vertices = document["lods"][0]["meshes"][0]["submeshes"][0]["vertices"]
            for vertex, normal in zip(vertices, [[1, 0, 0], [-1, 0, 0], [0, 0, 0]], strict=True):
                vertex["normal"] = normal
            model.write_text(json.dumps(document), encoding="utf-8")
            profile = root / "sky.json"
            profile.write_text(json.dumps({"time_fx": "dawn", "character_lighting": {
                "direction": [0, 1, 0], "ambient": [0.2, 0.3, 0.4], "diffuse": [0.8, 0.6, 0.0],
            }}), encoding="utf-8")

            unlit, lit = root / "unlit", root / "lit"
            filename = "envmain_instances_fncw02_model_0.pmes"
            convert(inventory, model, unlit, "fncw02", "envmain_instances_fncw02")
            convert(inventory, model, lit, "fncw02", "envmain_instances_fncw02",
                    lighting=load_instance_lighting(profile))
            original = (unlit / filename).read_bytes()
            shaded = bytearray((lit / filename).read_bytes())
            self.assertEqual(shaded[32:36], bytes((204, 153, 0, 255)))
            self.assertEqual(shaded[56:60], bytes((51, 76, 102, 255)))
            self.assertEqual(shaded[80:84], bytes((51, 76, 102, 255)))
            for channel in range(3):
                shaded[32 + channel:96:24] = original[32 + channel:96:24]
            self.assertEqual(shaded, original)

    def test_rejects_model_absent_from_resident_sections(self) -> None:
        with tempfile.TemporaryDirectory() as temporary_name:
            root = pathlib.Path(temporary_name)
            inventory, model = self.write_fixture(root)
            document = json.loads(inventory.read_text(encoding="utf-8"))
            document["resident_section_names"] = ["Meadowsouth"]
            inventory.write_text(json.dumps(document), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "no instances"):
                convert(inventory, model, root / "output", "fncw02", "frontend_instances_fncw02")


if __name__ == "__main__":
    unittest.main()
