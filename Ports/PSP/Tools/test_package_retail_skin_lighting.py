import unittest

from package_retail_skin_lighting import bind_materials


class SkinLightBindingTests(unittest.TestCase):
    def test_costume_overrides_its_material_only(self):
        profiles = {"ss_blue_eye": 5, "ss_americanf": 0, "ss_avatarm4": 3}
        meshes = [{"material": "AmericanF"}, {"material": "Blue_Eye"}]
        self.assertEqual(bind_materials(meshes, profiles, 0, ("ss_AmericanF", "SS_AVATARM4")),
                         [(0, 5), (3, 5)])

    def test_unmatched_material_uses_first_retail_profile(self):
        meshes = [{"material": "Miles"}, {"material": "unknown_eye"}]
        self.assertEqual(bind_materials(meshes, {"ss_miles": 9}), [(9, 0)])


if __name__ == "__main__":
    unittest.main()
