import struct
import tempfile
import unittest
from pathlib import Path

from package_retail_main_game_trees import bind_locators, read_tree_tables
from package_sequence_terrain import apply_world_lighting
from convert_frontend_terrain_pack import write_model


class EnvMainWorldTests(unittest.TestCase):
    def test_treewall_prefix_priority_and_original_trunk_mapping(self):
        root = Path(__file__).resolve().parents[3]
        families, types = read_tree_tables(root / "OpenBarnyard/Source/Helpers/ATreeManager.cpp")
        locators = [{"index": 0, "name": "TreeWall2_02"}, {"index": 1, "name": "tree02_brn"},
                    {"index": 2, "name": "TREEWALL_SIM_01"}, {"index": 3, "name": "fncp02"}]
        sections = [{"name": "Barn", "first_locator": 0, "locator_count": 4}]
        trees = bind_locators(locators, sections, types)
        self.assertEqual([(loc["index"], family) for loc, _, family in trees], [(2, 6), (1, 3), (0, 6)])
        self.assertTrue(families[types["tree02"]][0].endswith("/tree_bent_trunk.trb"))
        self.assertTrue(families[types["fob_pond"]][1].casefold().endswith("/fob_pond.trb"))

    def test_terrain_dawn_changes_rgb_only(self):
        geometry = struct.pack("<4s5Iff4Bfff3H", b"PMES", 1, 1, 3, 24, 1, 0.25, 0.75,
                               20, 40, 60, 131, 3.0, 4.0, 5.0, 0, 0, 0)
        tables = (bytes(reversed(range(256))), bytes([10] * 256), bytes(range(256)))
        adjusted = apply_world_lighting(geometry, tables)
        self.assertEqual(adjusted[32:36], bytes((235, 10, 60, 131)))
        self.assertEqual(adjusted[:32] + adjusted[35:], geometry[:32] + geometry[35:])

    def test_tree_vertex_layout_keeps_uv_positions_and_indices(self):
        mesh = {
            "vertices": [((0.5, 0.75), (3.0, 4.0, 5.0), 0xFFFFFFFF)],
            "indices": [0, 0, 0],
        }
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory) / "tree.pmes"
            write_model(mesh, target, with_vertex_colour=False)
            data = target.read_bytes()
            self.assertEqual(struct.unpack_from("<4s5I", data), (b"PMES", 1, 1, 3, 20, 3))
            self.assertEqual(struct.unpack_from("<5f3H", data, 24), (0.5, 0.75, 3, 4, 5, 0, 0, 0))


if __name__ == "__main__":
    unittest.main()
