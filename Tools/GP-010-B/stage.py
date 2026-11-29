"""Verify pinned Git objects and optionally stage own harness into a new external directory."""
import argparse, hashlib, json, re, subprocess
from pathlib import Path
from core import clean_path, require

MANIFEST = "Docs/Stages/GP-010/Tasks/GP-010-B/B2a/Manifest.json"
ALLOWED = {"Tools/GP-010-B/" + n for n in
           ("core.py", "win.py", "harness.py", "test_offline.py", "stage.py",
            "b2_bridge.py","b2_runtime.py","test_b2.py")}
WORKFLOW = ".github/workflows/gp010-b-offline.yml"

def git(repo, *args):
    return subprocess.check_output(["git", "-C", str(repo), *args], timeout=30)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", default=str(Path(__file__).resolve().parents[2]))
    parser.add_argument("--commit", required=True)
    parser.add_argument("--b2b-guardfix", action="store_true", help="explicitly verify the B2b guardfix manifest")
    parser.add_argument("--dest")
    parser.add_argument("--project")
    args = parser.parse_args()
    require(re.fullmatch(r"[a-f0-9]{40}", args.commit), "full pinned commit required")
    repo = clean_path(args.repo)
    require(git(repo, "rev-parse", "HEAD").decode().strip() == args.commit, "checkout HEAD mismatch")
    manifest_path = MANIFEST
    allowed = ALLOWED
    if args.b2b_guardfix:
        manifest_path = "Docs/Stages/GP-010/Tasks/GP-010-B/B2b/GuardFixManifest.json"
        allowed = ALLOWED | {"Tools/GP-010-B/test_guard_b2b.py"}
    manifest = json.loads(git(repo, "show", args.commit + ":" + manifest_path))
    entries = manifest["files"]
    require(len(entries) == len(allowed) + 1 and
            {e["repo_path"] for e in entries} == allowed | {WORKFLOW}, "unexpected manifest scope")
    verified = {}
    for entry in entries:
        name = entry["repo_path"]
        data = git(repo, "show", args.commit + ":" + name)
        sha256 = hashlib.sha256(data).hexdigest()
        blob = hashlib.sha1(("blob %d\0" % len(data)).encode("ascii") + data).hexdigest()
        require(sha256 == entry["sha256"] and blob == entry["git_blob"] and
                len(data) == entry["bytes"], "manifest mismatch: " + name)
        data.decode("utf-8")
        verified[name] = data
        print("VERIFIED", name, sha256)
    if args.dest:
        require(args.project, "--project required for external staging")
        dest = clean_path(args.dest)
        project = clean_path(args.project)
        require(not dest.is_relative_to(project) and not project.is_relative_to(dest)
                and not dest.is_relative_to(repo) and not repo.is_relative_to(dest)
                and not any("backup" in p.lower() for p in dest.parts),
                "stage must be a new directory outside the project, checkout and backup")
        dest.mkdir(parents=True, exist_ok=False)
        for name in sorted(allowed):
            target = dest / Path(name).name
            with target.open("xb") as f:
                f.write(verified[name])
            require(hashlib.sha256(target.read_bytes()).hexdigest() ==
                    hashlib.sha256(verified[name]).hexdigest(), "staging write mismatch")
        print("STAGED", dest)
    print("MANIFEST PASS", args.commit, len(verified))

if __name__ == "__main__":
    main()
