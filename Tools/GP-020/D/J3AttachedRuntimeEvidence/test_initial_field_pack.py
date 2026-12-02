"""CP104 synthetic R06 marker controls only, not actual runtime."""
import unittest
from review import analyze
from test_review import logs
PACK="LogTemp: Display: J3_INITIAL_FIELD_PACK tx=1 raw=394508 packed=9539 envelope=1"
UNPACK="LogTemp: Display: J3_INITIAL_FIELD_UNPACK tx=1 packed=9539 raw=394508"
TRANSFER="LogTemp: Display: J3_SERVER_TRANSFER player=257 tx=1 serial=1 parts=1 bytes=9539 snapshot=1"
ENCODE="LogTemp: Display: J3_FIELD_ENCODE serial=1 elapsed_ms=4.5 window=4"
SHOWN="LogTemp: Display: J3_CUTOVER_PRESENTED serial=1 tx=1 prepared_frame=5 np_tx=0 stage_to_display_ms=1.5"
def pair():
    h,c=logs()
    h=h.replace("LogTemp: Display: J3_SERVER_CLIENT_INSTALLED",PACK+"\n"+ENCODE+"\n"+TRANSFER+"\nLogTemp: Display: J3_SERVER_CLIENT_INSTALLED")
    c=c.replace("LogGP020C: Display: J3_CLIENT_CONTENT",UNPACK+"\n"+SHOWN+"\nLogGP020C: Display: J3_CLIENT_CONTENT")
    return h,c
def run(h,c):
    return analyze(h,c,9,256,257,1,2,send_trace=True)["initial_field_pack"]
class FieldPackReview(unittest.TestCase):
    def test_exact(self):
        r=run(*pair());self.assertEqual(r["region"],"PACK_UNPACK_DIGEST_INSTALL_MARKERS_MATCH")
        self.assertTrue(r["matched_install_markers"])
        self.assertEqual(r["application_payload_saved_bytes"],384969)
    def test_missing_pack(self):
        h,c=pair();self.assertEqual(run(h.replace(PACK,""),c)["region"],"NO_INITIAL_PACK_OBSERVED")
    def test_missing_unpack(self):
        h,c=pair();self.assertEqual(run(h,c.replace(UNPACK,""))["region"],"PACK_OBSERVED_UNPACK_MISSING")
    def test_raw_fallback(self):
        h,c=pair();h=h.replace(PACK,PACK.replace("packed=9539 envelope=1","packed=394508 envelope=0")).replace(TRANSFER,TRANSFER.replace("parts=1 bytes=9539","parts=25 bytes=394508"))
        self.assertEqual(run(h,c.replace(UNPACK,""))["region"],"RAW_FALLBACK_OBSERVED")
    def test_wrong_unpack(self):
        h,c=pair();self.assertEqual(run(h,c.replace("packed=9539 raw=394508","packed=9538 raw=394508"))["region"],"UNPACK_SIZE_MISMATCH_OR_AMBIGUOUS")
    def test_bad_transfer_size(self):
        h,c=pair();self.assertEqual(run(h.replace("bytes=9539 snapshot","bytes=9538 snapshot"),c)["region"],"PACK_TRANSFER_SIZE_OR_KIND_MISMATCH")
    def test_wrong_part_count(self):
        h,c=pair()
        with self.assertRaises(ValueError):run(h.replace("parts=1 bytes=9539","parts=2 bytes=9539"),c)
    def test_over_cap(self):
        h,c=pair()
        with self.assertRaises(ValueError):run(h.replace("raw=394508 packed=9539","raw=1048577 packed=9539"),c)
    def test_duplicate_transfer_serial(self):
        h,c=pair();r=run(h+"\n"+TRANSFER.replace("serial=1","serial=2"),c)
        self.assertEqual(r["region"],"AMBIGUOUS_OR_MISSING_INITIAL_TRANSFER")
    def test_duplicate_pack(self):
        h,c=pair();self.assertFalse(run(h+"\n"+PACK,c)["matched_install_markers"])
    def test_digest_mismatch(self):
        h,c=pair();self.assertFalse(run(h,c.replace("a"*64,"b"*64))["matched_install_markers"])
    def test_missing_ack(self):
        h,c=pair();h="\n".join(x for x in h.splitlines() if "J3_SERVER_CLIENT_INSTALLED" not in x)
        self.assertFalse(run(h,c)["matched_install_markers"])
    def test_wrong_local_order(self):
        h,c=pair();self.assertFalse(run(h.replace(PACK,"")+"\n"+PACK,c)["matched_install_markers"])
    def test_echo_not_telemetry(self):
        h,c=pair();self.assertEqual(run(h.replace("LogTemp: Display: J3_INITIAL_FIELD_PACK","echo J3_INITIAL_FIELD_PACK"),c)["region"],"NO_INITIAL_PACK_OBSERVED")
    def test_no_gameplay_claim(self):
        h,c=pair();c=c.replace("LogTemp: Display: J3_CUTOVER_NP_ALIGNED tx=1 frame=10","")
        r=analyze(h,c,9,256,257,1,2,send_trace=True)
        self.assertTrue(r["initial_field_pack"]["matched_install_markers"])
        self.assertEqual(r["status"],"PARTIAL_EVIDENCE")
    def test_opt_in_only(self):
        self.assertIsNone(analyze(*pair(),9,256,257,1,2)["initial_field_pack"])
if __name__=="__main__":unittest.main(verbosity=2)
