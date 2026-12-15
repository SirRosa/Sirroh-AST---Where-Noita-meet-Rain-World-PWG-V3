"""CP230 inert unit tests; no game, network, grants or protected files."""
import copy
import unittest
from unittest.mock import patch
import OperatorDeveloperConfigCP230 as C

RUN = "CP230-OP-UNIT-DRY"
PORT = 17830

class PreparationTests(unittest.TestCase):
    def setUp(self):
        self.plan = C.make_plan(RUN, PORT)

    def test_exact_canonical(self):
        self.assertTrue(C.check_plan(self.plan))
        self.assertIs(self.plan["launchAllowed"], False)
        self.assertEqual(self.plan["status"], "PREPARED_NOT_AUTHORIZED")

    def test_invalid_parameters(self):
        for run in (None, "", "prior-run", "CP230-OP-../escape",
                    "CP230-OP-abc?x", "CP230-OP-" + "a"*49):
            with self.subTest(run=run), self.assertRaises(ValueError):
                C.make_plan(run, PORT)
        for port in (None, True, 0, 1023, 65536, "17830"):
            with self.subTest(port=port), self.assertRaises(ValueError):
                C.make_plan(RUN, port)

    def test_distinct_roles(self):
        h, c = (self.plan["roles"][role] for role in ("host", "client"))
        self.assertNotEqual(h["savedDir"], c["savedDir"])
        self.assertNotEqual(h["bridgeDir"], c["bridgeDir"])
        for role, item in (("host",h),("client",c)):
            directory = C.EVIDENCE / RUN / "GP-010-B/roles" / role / "1"
            self.assertEqual(item["userDir"], str(directory))
            self.assertEqual(item["savedDir"], str(directory / "Saved"))
            self.assertIn("-PWGv3Role="+role,item["argumentsTemplate"])
            self.assertIn("-MULTIHOME=127.0.0.1",item["argumentsTemplate"])
            self.assertIn("-PWGv3GP050Product",item["argumentsTemplate"])
            self.assertIn("-PWGv3GP040TraversalNP",item["argumentsTemplate"])
            self.assertIn("-Multiprocess",item["argumentsTemplate"])

    def test_host_only_writer_and_registry(self):
        h, c = (self.plan["roles"][role]["argumentsTemplate"] for role in ("host", "client"))
        self.assertIn("-PWGv3DeveloperAdmission",h)
        self.assertNotIn("-PWGv3DeveloperAdmission",c)
        self.assertEqual(sum(a.startswith("-PWGv3GP031F5Root=") for a in h),1)
        self.assertFalse(any(a.startswith("-PWGv3GP031F5Root=") for a in c))
        self.assertEqual(self.plan["hostGrantRegistryPath"],str(C.EVIDENCE/RUN/"GP-010-B/roles/host/1/Saved/GP050/DeveloperGrants.json"))
        self.assertEqual(self.plan["hostOnlyJournal"],str(C.TESTER/RUN/"F5-Isolated/TerrainJournal"))

    def test_unresolved_operator_slots(self):
        h,c = (self.plan["roles"][r] for r in ("host","client"))
        self.assertIn(C.GRANT,c["travelTemplate"])
        self.assertIn(C.PROFILE,c["travelTemplate"])
        self.assertTrue(c["travelTemplate"].startswith("127.0.0.1:17830?"))
        self.assertIn("-PWGv3Nonce="+C.HOST_NONCE,h["argumentsTemplate"])
        self.assertIn("-PWGv3Nonce="+C.CLIENT_NONCE,c["argumentsTemplate"])

    def test_no_protected_modes(self):
        for role in self.plan["roles"].values():
            for a in role["argumentsTemplate"]:
                self.assertFalse(any(x in a for x in ("GP050R3","F5Replay","F5Resume","GP050R4",
                    "GP050J2Host","GP050StepCourseAuto","DeveloperAllowLAN","ExecCmds","TraversalOwnersNP")))

    def test_tampering_rejected(self):
        for field,value in (("launchAllowed",True),("endpoint","192.0.2.1:17830"),
                             ("hostOnlyJournal","D:/PWG/Saved/SaveGames"),("extra",{})):
            altered=copy.deepcopy(self.plan);altered[field]=value
            with self.subTest(field=field),self.assertRaises(ValueError):
                C.check_plan(altered)
        for change in ("grant","path","flag"):
            altered=copy.deepcopy(self.plan)
            c=altered["roles"]["client"]
            if change=="grant":c["travelTemplate"]=c["travelTemplate"].replace(C.GRANT,"INERT-TEST")
            if change=="path":c["userDir"]=altered["roles"]["host"]["userDir"]
            if change=="flag":c["argumentsTemplate"].append("-PWGv3DeveloperAllowLAN")
            with self.subTest(change=change),self.assertRaises(ValueError):
                C.check_plan(altered)

    def test_existing_namespace_rejected(self):
        with patch.object(C,"safe"), patch.object(C.Path,"lstat",return_value=object()):
            with self.assertRaisesRegex(ValueError,"run already exists"):
                C.absent(C.EVIDENCE/RUN)

    def test_reparse_rejected(self):
        with patch.object(C.Path,"lstat",return_value=type("S",(),{
                "st_mode":0,"st_file_attributes":0x400})()):
            with self.assertRaisesRegex(ValueError,"reparse"):
                C.safe(C.EVIDENCE/RUN)

if __name__=="__main__":
    unittest.main(verbosity=2)
