"""Byte-exact archive transformation only. NEVER executes the output runner.
The Tester must supply a fresh candidate manifest, new DLL and isolated roots.
"""
from pathlib import Path
import argparse,ast,hashlib
SOURCE_SHA="4268259b47ca4499413f836d726c050a304000bc6345a457b2c989e57116262e"
OUTPUT_SHA="bd3ead2c345151cf6dbcbfe15ab26518e11cc9bbde1589c4788bbd0def15877e"
OLD_RUN="20261203-TESTER03-B045-CP110-H03Pulse"
PATCHES=[
  [
    "a=ap.parse_args()\n",
    "ap.add_argument(\"--h03-jump-trace\",action=\"store_true\",required=True)\na=ap.parse_args()\nrequire(a.h03_jump_trace and a.attempt==1,\"one explicit CP113 diagnostic attempt required\")\nrequire(a.run.endswith(\"-CP113-H03JumpTrace\"),\"fresh CP113 run namespace required\")\nrequire(a.commit==\"cb7df576d8b9809bec6d71e26319932f9fdc0afc\",\"exact CP111 generated source required\")\nrequire(re.fullmatch(r\"[0-9a-f]{64}\",a.dll_sha) and a.dll_sha not in (\"f856536d091da50178f15e524c78e8fe0552d2ed4feb86cb6ac9ad5d0b120dc7\",\"b0cf22314563360ae3204e46dd04982ee370dc3c6628a6586dd6c8560ca10690\"),\"new diagnostic DLL hash required\")\n",
    1
  ],
  [
    "Path(r\"D:\\0 Sirro\\Unreal Projects\\AST_V1_18\\Saved\\ChatGPT\\PWGv3\\GP-020\\20261203-TESTER03-B045-CP110-H03Pulse\\resource.stop\")",
    "(P/\"Saved\"/\"ChatGPT\"/\"PWGv3\"/\"GP-020\"/a.run/\"resource.stop\")",
    3
  ],
  [
    "    if role!=\"client\":args+=[\"-PWGv3D2Pilot\"]\n",
    "    if role!=\"client\":args+=[\"-PWGv3D2Pilot\"]\n    require(role in (\"host\",\"client\") and args.count(\"-PWGv3J3AttachedPilot\")==1 and \"-PWGv3H03JumpTrace\" not in args,\"exact H03 attached launch scope\")\n    args+=[\"-PWGv3H03JumpTrace\"]\n",
    1
  ]
]
def digest(raw):return hashlib.sha256(raw).hexdigest()
def transform(raw):
    for a,b,n in PATCHES:
        a,b=a.encode("ascii"),b.encode("ascii")
        if raw.count(a)!=n:raise ValueError("archive anchor mismatch")
        raw=raw.replace(a,b)
    if OLD_RUN.encode() in raw:raise ValueError("old run reference")
    ast.parse(raw.decode("utf-8"))
    return raw
def prepare(src,dst):
    src,dst=src.resolve(),dst.resolve()
    if dst.exists() or src==dst or src.parent in dst.parents or OLD_RUN in dst.parts:
        raise ValueError("new nonarchive output required")
    raw=src.read_bytes()
    if digest(raw)!=SOURCE_SHA:raise ValueError("archive SHA256 mismatch")
    result=transform(raw)
    if digest(result)!=OUTPUT_SHA:raise ValueError("transformed SHA256 mismatch")
    with dst.open("xb") as f:f.write(result)
    if digest(dst.read_bytes())!=OUTPUT_SHA:raise ValueError("output readback mismatch")
    print("CP113_LAUNCHER_SHA256",OUTPUT_SHA)
if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("archive_runner",type=Path);p.add_argument("new_runner",type=Path)
    a=p.parse_args();prepare(a.archive_runner,a.new_runner)
