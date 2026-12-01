"""Read-only package file digest receipts for Tester.
Tester resolves actual mount/package file closure and approved roots first.
No discovery guess, file writes to package directories, or asset loading.
Output excludes host absolute source paths. Package closure completeness
and actual host authorization are independent Tester responsibilities.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys
from native_capture import clean_path

ALLOWED={".uasset",".uexp",".ubulk",".uptnl",".m.ubulk"}
MAX_PACKAGES=128
MAX_FILES=16

def file_hash(p):
    before=p.stat()
    if not p.is_file():
        raise ValueError("not a regular package file")
    digest=hashlib.sha256()
    with p.open("rb") as f:
        for chunk in iter(lambda:f.read(1024*1024),b""):
            digest.update(chunk)
    after=p.stat()
    if (before.st_size,before.st_mtime_ns)!=(after.st_size,after.st_mtime_ns):
        raise ValueError("package changed during hash")
    return {"extension":p.suffix.lower(),"bytes":after.st_size,"sha256":digest.hexdigest()}

def snapshot(plan):
    if not isinstance(plan,dict) or plan.get("schema")!="gp020-rig-package-plan-v1":
        raise ValueError("unsupported package plan")
    roots=plan.get("roots")
    if not isinstance(roots,list) or not roots or len(roots)>16:
        raise ValueError("explicit verified roots required")
    roots=[clean_path(x) for x in roots]
    if any(not x.is_dir() for x in roots):
        raise ValueError("invalid root")
    packages=plan.get("packages")
    if not isinstance(packages,list) or not 1<=len(packages)<=MAX_PACKAGES:
        raise ValueError("explicit bounded package closure required")
    out=[];seen=set()
    for pkg in packages:
        if not isinstance(pkg,dict):
            raise ValueError("invalid package")
        obj=pkg.get("object")
        if not isinstance(obj,str) or not obj.startswith("/") or "." not in obj or obj in seen:
            raise ValueError("exact unique object identity required")
        seen.add(obj)
        files=pkg.get("files")
        if not isinstance(files,list) or not 1<=len(files)<=MAX_FILES:
            raise ValueError("explicit bounded file closure required")
        paths=[clean_path(x) for x in files]
        if len(set(paths))!=len(paths) or any(p.suffix.lower() not in ALLOWED or
            not any(root in p.parents for root in roots) for p in paths):
            raise ValueError("duplicate or unapproved package file")
        if sum(p.suffix.lower()==".uasset" for p in paths)!=1:
            raise ValueError("exactly one uasset required")
        rows=[file_hash(p) for p in paths]
        # Stable digest of ordered extension/byte-count/content hashes.
        # This is explicitly a bundle hash, not the hash of one uasset.
        rows.sort(key=lambda x:(x["extension"],x["sha256"],x["bytes"]))
        data=json.dumps(rows,sort_keys=True,separators=(",",":")).encode()
        out.append({"object":obj,"files":rows,"bundle_sha256":hashlib.sha256(data).hexdigest()})
    return {"schema":"gp020-rig-package-receipt-v1","hash_kind":"SHA256_CANONICAL_FILE_RECEIPTS",
            "packages":sorted(out,key=lambda x:x["object"])}

def compare(before,after):
    if before.get("schema")!="gp020-rig-package-receipt-v1" or after.get("schema")!=before["schema"]:
        raise ValueError("receipt schema mismatch")
    a={x["object"]:x for x in before["packages"]}
    b={x["object"]:x for x in after["packages"]}
    changed=sorted(k for k in a.keys()|b.keys() if a.get(k)!=b.get(k))
    return {"status":"CHANGED" if changed else "UNCHANGED","changed":changed,
            "packages":[{"object":k,"pre_sha256":a[k]["bundle_sha256"],"post_sha256":b[k]["bundle_sha256"]}
                        for k in sorted(a.keys()&b.keys())]}

def load(p):
    p=clean_path(p)
    if not p.is_file() or p.stat().st_size>8*1024*1024:
        raise ValueError("bounded JSON input required")
    return json.loads(p.read_text(encoding="utf-8"))

def main(argv=None):
    ap=argparse.ArgumentParser()
    sub=ap.add_subparsers(dest="action",required=True)
    s=sub.add_parser("snapshot")
    s.add_argument("plan")
    c=sub.add_parser("compare")
    c.add_argument("before");c.add_argument("after")
    args=ap.parse_args(argv)
    # stdout only; Tester redirects to its approved isolated evidence dir.
    try:
        result=snapshot(load(args.plan)) if args.action=="snapshot" else compare(load(args.before),load(args.after))
        print(json.dumps(result,indent=2))
        return 1 if result.get("status")=="CHANGED" else 0
    except Exception as exc:
        print("PACKAGE_RECEIPT_INVALID",type(exc).__name__,file=sys.stderr)
        return 2

if __name__=="__main__":
    sys.exit(main())
