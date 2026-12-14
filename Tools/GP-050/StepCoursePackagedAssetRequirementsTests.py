import unittest
from pathlib import Path
import StepCoursePackagedLaunch as P
from StepCoursePackagedAssetRequirements import CP188_DIRS,CP188_ASSETS,relative,requirements
class RuntimeRequirements(unittest.TestCase):
    def test_candidate_roots_are_distinct(self):
        roots=[P.candidate(name) for name in P.CANDIDATES]
        self.assertEqual(len(set(roots)),12)
        self.assertEqual(len(set(x[0] for x in roots)),12)
        self.assertEqual(len(set(x[1] for x in roots)),12)
        with self.assertRaises(ValueError):P.candidate("arbitrary")
    def test_required_terrain_and_instance(self):
        self.assertIn("Plugins/AST_PWGv3/Content/GP030A3/M_TerrainA3.uasset",requirements())
        self.assertEqual(relative("/AST_StateManager/Blueprints/Instance/AST_GameInstance"),P.INSTANCE)
    def test_unique_exact_paths(self):
        self.assertEqual(len(set(requirements())),23)
        self.assertTrue(all(any(x.startswith(d+"/") for d in CP188_DIRS) for x in CP188_ASSETS))
        self.assertEqual(relative("/Game/POIPrototype/M_POIImage"),"Content/POIPrototype/M_POIImage.uasset")
    def test_local_config_and_sources(self):
        config=(P.M.P/"Config/DefaultGame.ini").read_text(encoding="utf-8-sig")
        self.assertTrue(all(config.count('+DirectoriesToAlwaysCook=(Path="'+d+'")')==1 for d in CP188_DIRS))
        self.assertTrue(all((P.M.P/x).is_file() for x in requirements()))
if __name__=="__main__":unittest.main()
