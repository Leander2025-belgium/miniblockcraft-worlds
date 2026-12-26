#!/usr/bin/env python3
"""Runs genesis_setup.py with a stand-in for the `unreal` module (unittest.mock).

What this proves: the script's own Python is sound (no typos, missing names or wrong control
flow), every step runs and is reported, a failing step is reported as FAILED while the others
still run, the expected assets and material parameters are requested, and a missing C++ module is
reported clearly. What it does NOT prove: that the Unreal Python API accepts these calls - that
needs a run inside the editor (see Docs/03-handmatige-stappen.md).
Run: python3 Tools/Editor/test_genesis_setup.py
"""
import os
import shutil
import sys
import tempfile
import unittest
from unittest import mock

SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "genesis_setup.py")


class FakeClass:
    """isinstance() needs real classes; MagicMock attributes are instances."""


class GenesisSetupTest(unittest.TestCase):
    def setUp(self):
        self.proj = tempfile.mkdtemp()
        self.u = mock.MagicMock(name="unreal")
        self.u.Paths.convert_relative_path_to_full.return_value = self.proj
        self.u.EditorAssetLibrary.does_asset_exist.return_value = False
        self.logs = []
        self.u.log.side_effect = self.logs.append
        self.u.log_error.side_effect = lambda m: self.logs.append("ERROR " + m)
        for name in ("DirectionalLight", "PlayerStart", "GenesisDistrictBuilder"):
            setattr(self.u, name, type(name, (FakeClass,), {}))

    def tearDown(self):
        shutil.rmtree(self.proj, ignore_errors=True)

    def run_script(self):
        with mock.patch.dict(sys.modules, {"unreal": self.u}), mock.patch.dict(os.environ, {"GENESIS_QUIT": ""}):
            with open(SCRIPT, encoding="utf-8") as f:
                exec(compile(f.read(), SCRIPT, "exec"), {"__name__": "__main__"})
        with open(os.path.join(self.proj, "Saved", "genesis_setup_report.txt"), encoding="utf-8") as f:
            return [line.rstrip("\n").split("\t") for line in f]

    def created_assets(self):
        return [c.args[0] for c in self.u.AssetToolsHelpers.get_asset_tools.return_value.create_asset.call_args_list]

    def parameter_names(self):
        names = set()
        for c in self.u.MaterialEditingLibrary.create_material_expression.return_value.set_editor_property.call_args_list:
            if c.args[0] == "parameter_name":
                names.add(c.args[1])
        return names

    def test_all_steps_run_and_report_ok(self):
        report = self.run_script()
        self.assertEqual([r[1] for r in report], ["Material Parameter Collection", "Mastermaterialen", "CC0-texturen importeren", "Level Munkbay_Centraal"])
        self.assertTrue(all(r[0] == "OK" for r in report), report)
        self.assertEqual(self.created_assets(), ["MPC_GenesisWorld", "M_GenesisFacade", "M_GenesisGlass", "M_GenesisSurface", "M_GenesisVehicle", "M_GenesisTraffic"])
        self.assertIn("AssetSource/ ontbreekt", report[2][2])

    def test_material_parameters_match_what_the_cpp_sets(self):
        self.run_script()
        # Names the C++ writes with SetScalarParameterValue / SetVectorParameterValue(OnMaterials)
        cpp = {"Tint", "Roughness", "Reflectivity", "Headlights", "BrakeLights", "ReverseLights", "FogLights",
               "IndicatorLeft", "IndicatorRight", "Damage", "Smoke"}
        self.assertTrue(cpp <= self.parameter_names(), cpp - self.parameter_names())
        mpc_names = {c.args[1] for c in self.u.CollectionScalarParameter.return_value.set_editor_property.call_args_list if c.args[0] == "parameter_name"}
        self.assertEqual(mpc_names, {"Wetness", "Puddles", "SnowCover", "Rain", "CloudCover", "FogDensity", "WindSpeed", "WindGust",
                                     "WindDirection", "Temperature", "NightFactor", "LightningFlash"})

    def test_textures_are_imported_and_normal_maps_flagged(self):
        d = os.path.join(self.proj, "AssetSource", "Textures", "Road", "road_asphalt")
        os.makedirs(d)
        for n in ("a_Diffuse_2k.jpg", "a_nor_gl_2k.jpg", "readme.txt"):
            open(os.path.join(d, n), "w").close()
        task = self.u.AssetImportTask.return_value
        task.get_editor_property.return_value = ["/Game/Genesis/Textures/Road/road_asphalt/a_nor_gl_2k"]
        report = self.run_script()
        self.assertEqual(report[2][0], "OK")
        self.assertIn("2 bestanden aangeboden", report[2][2])
        props = [c.args for c in self.u.EditorAssetLibrary.load_asset.return_value.set_editor_property.call_args_list]
        self.assertIn(("flip_green_channel", True), props)

    def test_a_failing_step_is_reported_and_the_rest_still_runs(self):
        self.u.MaterialEditingLibrary.recompile_material.side_effect = RuntimeError("shader compile failed")
        report = self.run_script()
        status = {r[1]: r[0] for r in report}
        self.assertEqual(status["Mastermaterialen"], "FAILED")
        self.assertEqual(status["Level Munkbay_Centraal"], "OK")
        self.assertTrue(any("shader compile failed" in m for m in self.logs))

    def test_missing_cpp_module_is_explained(self):
        del self.u.GenesisDistrictBuilder
        self.u.GenesisDistrictBuilder = None
        report = self.run_script()
        self.assertEqual(report[3][0], "FAILED")
        self.assertIn("GenesisDistrictBuilder niet gevonden", report[3][2])

    def test_existing_assets_are_kept(self):
        self.u.EditorAssetLibrary.does_asset_exist.return_value = True
        report = self.run_script()
        self.assertEqual(self.created_assets(), [])
        self.assertIn("bestond al", report[0][2])


if __name__ == "__main__":
    unittest.main(verbosity=2)
