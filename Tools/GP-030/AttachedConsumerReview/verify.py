"""Verify exact CP114 output and extract already-reviewed C adapter.
Only disposable CI paths; no owner code modification or suite invocation.
"""
import hashlib,json,sys
from pathlib import Path
def blob(data):return hashlib.sha1(b"blob "+str(len(data)).encode()+b"\0"+data).hexdigest()
def require(ok,why):
    if not ok:raise SystemExit(why)
def pinned(path,sha):
    data=path.read_bytes()
    require(blob(data)==sha,"pin mismatch "+str(path))
    return data
def main():
    d10,delivery,prior,c,out=map(Path,sys.argv[1:])
    m=delivery/"Docs/Stages/GP-020/Tasks/GP-020-D/J3-D10-CP114-FeatureKeyManifest.json"
    manifest=json.loads(pinned(m,"9d8a69e097227303eff87fb601989c2820a80af9"))
    require(manifest["source"]=="3136c283ac63b0ed12db99a541fb6e2b769f8c8c","wrong CP114 manifest source")
    pinned(d10/"Tools/GP-020/D/J3AttachedFeatureResolver/prepare.py","ec25028659788c3b6031d7f6ebabc9a59f08bf4f")
    rows=json.loads((out/"CP114-generated-manifest.json").read_bytes())
    expected=manifest["files"]
    require(len(rows)==len(expected)==83 and len({x["path"] for x in rows})==83,"row count")
    require({x["path"]:x for x in rows}=={x["path"]:x for x in expected},"generated manifest differs from CP114 delivery")
    for row in rows:pinned(d10/row["path"],row["blob"])
    changed=[x for x in rows if x["blob"]!=x["r07Blob"]]
    require(len(changed)==3 and manifest["counts"]=={"files":83,"changed":3,"unchanged":80},"delta count")
    require({x["path"]:x for x in changed}=={x["path"]:x for x in manifest["delta"]},"delta rows")
    for row in changed:print("DEC022_GENERATED",row["path"],row["blob"])
    query=c/"Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/Traversal/Query.h"
    pinned(query,"941770ae0bf7aec5f451c94a5d976351bf3e4fd7")
    review=pinned(prior/"Tools/GP-030/ResolverReview/Review.cpp","a8431c2ac4bbaa7f7b66d1648868bbd9f6d7a7ce").decode("utf-8")
    a=review.index("static tr::Context context(")
    b=review.index("// Independent oracle:")
    adapter=review[a:b]
    require(a<b and adapter.count("static G gate(")==1,"adapter extraction")
    oracle=review[review.index("static bool pointEq("):review.index("static void allRuns(")]
    gen=out/"generated"
    require((gen/"CP114IndependentOracle.h").read_bytes()==("// Exact C DEC-021 oracle functions, test only.\n"+oracle).encode(),"oracle mismatch")
    (gen/"CConsumerAdapter.h").write_bytes(adapter.encode())
    for name in ("fixture.h","CP114IndependentOracle.h","CConsumerAdapter.h"):
        print("DEC022_TEST_INPUT",name,blob((gen/name).read_bytes()))
    for name in ("J3AttachedFixture32.h","J3FixedProfile32.h"):
        row=next(x for x in rows if x["path"].endswith("/"+name))
        print("DEC022_TEST_INPUT",name,blob((d10/row["path"]).read_bytes()))
    print("DEC022_MANIFEST 83/83 exact bytes; delta=3 unchanged=80; Query/adapter/oracle pinned")
if __name__=="__main__":main()
