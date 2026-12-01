"""Independent cross-language receipt check for C++ synthetic fixture only."""
import sys
from pathlib import Path
from completed_step import validate
expected={"world":"/Game/__PWGv3_Tester01_B001/UEDPIE_0_L_NativeReference.L_NativeReference","run":"cpp-synthetic","nonce":"cpp-nonce","solver_token":"s7","body_tokens":{"rod":"b11","payload":"b12"}}
r=validate(Path(sys.argv[1]).read_bytes(),expected)
assert r["completedIntervals"]==3
assert abs(r["elapsedIntegrationS"]-(1/60+.0125+.01))<1e-12
assert r["samples"][-1]["endFrame"]==13
assert r["samples"][0]["bodyVelocities"]["payload"]["linearCmS"]==[-50,0,0]
assert not r["nativeAttestationVerified"] and not r["admission"] and r["calibratedDamping"] is None
print("CROSS_LANGUAGE_SYNTHETIC_RECEIPT 1/1 PASS")
