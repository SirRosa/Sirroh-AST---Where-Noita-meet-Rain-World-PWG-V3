"""Verify pinned Git blobs; optional external staging, never deploy to UE."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import stat
import subprocess

BASE = "Plugins/AST_PWGv3/Source/AST_PWGv3/"
DEPLOY = {
    BASE + "Public/Persistence/PWGv3PersistenceCore.h",
    BASE + "Public/Persistence/PWGv3SandboxPersistence.h",
    BASE + "Private/Persistence/PWGv3SandboxPersistence.cpp",
}
MANIFEST = "Docs/Stages/GP-010/Tasks/GP-010-D/Manifest.json"
TOOLS = {"Tools/GP-010-D/stage.py", "Tools/GP-010-D/CMakeLists.txt",
         "Tools/GP-010-D/test_persistence.cpp", ".github/workflows/gp010-d-offline.yml"}

def git(*args):
    return subprocess.check_output(["git", *args])

def clean_path(path):
    if not path.is_absolute():
        raise ValueError("absolute path required")
    if ".." in path.parts:
        raise ValueError("traversal")
    for item in [path, *path.parents]:
        try:
            st = item.lstat()
        except FileNotFoundError:
            continue
        if stat.S_ISLNK(st.st_mode) or getattr(st, "st_file_attributes", 0) & 0x400:
            raise ValueError(f"reparse/symlink: {item}")
    return path.resolve()

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--commit", required=True)
    parser.add_argument("--dest", type=Path)
    parser.add_argument("--project", type=Path)
    parser.add_argument("--backup", type=Path)
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9a-f]{40}", args.commit):
        raise ValueError("full pinned commit required")
    if git("rev-parse", "--verify", args.commit + "^{commit}").decode().strip() != args.commit:
        raise ValueError("commit mismatch")
    manifest = json.loads(git("show", args.commit + ":" + MANIFEST))
    if manifest["version"] != 1 or manifest["task"] != "GP-010-D1":
        raise ValueError("manifest identity")
    rows = manifest["files"]
    paths = [row["path"] for row in rows]
    if set(paths) != DEPLOY | TOOLS or len(paths) != len(set(paths)):
        raise ValueError("manifest path allowlist mismatch")
    data = {}
    for row in rows:
        path = row["path"]
        blob = git("rev-parse", args.commit + ":" + path).decode().strip()
        raw = git("cat-file", "blob", blob)
        if (row["git_blob"] != blob or row["bytes"] != len(raw) or
                row["sha256"] != hashlib.sha256(raw).hexdigest()):
            raise ValueError("hash mismatch: " + path)
        if row["change"] != "added" or row["deploy"] != (path in DEPLOY):
            raise ValueError("manifest scope")
        raw.decode("utf-8")
        data[path] = raw
    print(f"MANIFEST PASS {len(data)} pinned Git blobs")
    if args.dest is not None:
        if args.project is None or args.backup is None:
            raise ValueError("external stage needs explicit project and backup roots")
        dest = clean_path(args.dest)
        protected = [clean_path(args.project), clean_path(args.backup),
                     Path(git("rev-parse", "--show-toplevel").decode().strip()).resolve()]
        if any(dest.is_relative_to(root) or root.is_relative_to(dest) for root in protected):
            raise ValueError("stage overlaps protected root")
        if dest.exists() or not dest.parent.is_dir():
            raise ValueError("fresh stage and existing parent required")
        dest.mkdir()
        for path in sorted(DEPLOY):
            target = dest / path
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open("xb") as f:
                f.write(data[path])
        print("EXTERNAL STAGE CREATED; no project deployment")

if __name__ == "__main__":
    main()
