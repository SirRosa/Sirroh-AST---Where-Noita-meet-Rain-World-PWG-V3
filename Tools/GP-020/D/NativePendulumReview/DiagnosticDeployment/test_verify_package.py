import json
import os
from pathlib import Path
import tempfile
import unittest
from verify_package import *

# Exact actual B012 generated descriptor, reconstructed from read-only evidence,
# byte identity confirmed by original SHA256. No UE/AST binaries copied.
RAW_BYTES="{\r\n\t\"FileVersion\": 3,\r\n\t\"Version\": 1,\r\n\t\"VersionName\": \"0.1-offline-candidate\",\r\n\t\"FriendlyName\": \"GP020 Measurement (Disposable Diagnostic)\",\r\n\t\"Description\": \"Explicitly opted-in editor-only native observation candidate. No game mechanism changes.\",\r\n\t\"Category\": \"Developer\",\r\n\t\"CreatedBy\": \"\",\r\n\t\"CreatedByURL\": \"\",\r\n\t\"DocsURL\": \"\",\r\n\t\"MarketplaceURL\": \"\",\r\n\t\"SupportURL\": \"\",\r\n\t\"EngineVersion\": \"5.8.0\",\r\n\t\"CanContainContent\": false,\r\n\t\"IsBetaVersion\": true,\r\n\t\"Installed\": true,\r\n\t\"Modules\": [\r\n\t\t{\r\n\t\t\t\"Name\": \"GP020Measurement\",\r\n\t\t\t\"Type\": \"Editor\",\r\n\t\t\t\"LoadingPhase\": \"Default\",\r\n\t\t\t\"PlatformAllowList\": [\r\n\t\t\t\t\"Win64\"\r\n\t\t\t]\r\n\t\t}\r\n\t]\r\n}".encode('ascii')

class TestB012(unittest.TestCase):
    def test_exact_actual_raw_hash_and_patch(self):
        self.assertEqual(len(RAW_BYTES),647)
        self.assertEqual(digest(RAW_BYTES),RAW)
        fixed=normalize(RAW_BYTES)
        self.assertEqual(len(fixed),676)
        self.assertEqual(digest(fixed),NORMAL)
        self.assertIs(json_object(fixed)["EnabledByDefault"],False)
        self.assertEqual(json_object(fixed),{**json_object(RAW_BYTES),"EnabledByDefault":False})
    def test_exact_patch_non_idempotent_by_design(self):
        fixed=normalize(RAW_BYTES)
        self.assertEqual(descriptor(fixed,True)["Modules"],[EXPECTED_MODULE])
        with self.assertRaises(ValueError):normalize(fixed)
        with self.assertRaises(ValueError):descriptor(RAW_BYTES,True)
    def test_no_semantic_or_line_ending_substitution(self):
        for v in [RAW_BYTES+b"\r\n",RAW_BYTES.replace(b"\r\n",b"\n"),
                  RAW_BYTES.replace(b'"Installed": true',b'"Installed": false'),
                  RAW_BYTES.replace(b'"Editor"',b'"Runtime"'),
                  RAW_BYTES.replace(b'"EngineVersion": "5.8.0"',b'"EngineVersion": "5.8.1"')]:
            with self.assertRaises(ValueError):normalize(v)
    def test_exact_false_not_true_or_int_or_duplicate(self):
        fixed=normalize(RAW_BYTES)
        for v in [b"true",b"0",b'"false"',b"null"]:
            with self.assertRaises(ValueError):descriptor(fixed.replace(b'"EnabledByDefault": false',b'"EnabledByDefault": '+v),True)
        with self.assertRaises(ValueError):json_object(b'{"EnabledByDefault":false,"EnabledByDefault":true}')
    def test_manifest_single_change_and_preserved_dll(self):
        p=manifest();self.assertEqual(len(p["original"]),13)
        self.assertEqual([k for k in p["original"] if p["original"][k]!=p["normalized"][k]],[DESCRIPTOR])
        self.assertEqual(p["normalized"][DLL],DLL_SHA)
        self.assertEqual(p["normalized"][MODULES],p["original"][MODULES])
    def test_module_identity_and_build_id(self):
        ok={"BuildId":BUILD_ID,"Modules":{"GP020Measurement":"UnrealEditor-GP020Measurement.dll"}}
        self.assertEqual(validate_modules(json.dumps(ok)),ok)
        for v in [{**ok,"BuildId":"56057345"},{**ok,"Modules":{"Other":"other.dll"}},{**ok,"Modules":{**ok["Modules"],"Extra":"extra.dll"}}]:
            with self.assertRaises(ValueError):validate_modules(json.dumps(v))
    def test_path_aliases_and_escapes(self):
        for paths in [{"../evil":RAW},{"x/../y":RAW},{"/root":RAW},{"C:/foo":RAW},{"x\\y":RAW},
                      {"a":RAW,"A":NORMAL},{"x/a":RAW,"X/b":NORMAL},{"a":RAW,"a/b":NORMAL},{"a.":RAW}]:
            with self.assertRaises(ValueError):expected_paths(paths)
    def test_verify_tree_exact_and_missing(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t);(p/"Dir").mkdir();(p/"a").write_bytes(b"one");(p/"Dir"/"b").write_bytes(b"two")
            hashes={"a":digest(b"one"),"Dir/b":digest(b"two")}
            self.assertEqual(verify_tree(p,hashes),{"files":2,"directories":1})
            (p/"Dir"/"b").unlink()
            with self.assertRaises(ValueError):verify_tree(p,hashes)
    def test_verify_tree_hash_drift_and_extras(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t);(p/"a").write_bytes(b"one");hashes={"a":digest(b"one")}
            (p/"a").write_bytes(b"two")
            with self.assertRaises(ValueError):verify_tree(p,hashes)
            (p/"a").write_bytes(b"one");(p/"extra").mkdir()
            with self.assertRaises(ValueError):verify_tree(p,hashes)
            (p/"extra").rmdir();(p/"extra").write_bytes(b"two")
            with self.assertRaises(ValueError):verify_tree(p,hashes)
    def test_hardlink_rejected(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t);(p/"a").write_bytes(b"one")
            try:os.link(p/"a",p/"b")
            except OSError:self.skipTest("hardlinks unavailable")
            with self.assertRaises(ValueError):verify_tree(p,{"a":digest(b"one"),"b":digest(b"one")})
    def test_symlink_rejected_when_supported(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t);(p/"a").write_bytes(b"one")
            try:(p/"b").symlink_to(p/"a")
            except OSError:self.skipTest("symlink permission unavailable")
            with self.assertRaises(ValueError):verify_tree(p,{"a":digest(b"one"),"b":digest(b"one")})
if __name__=="__main__":unittest.main(verbosity=2)
