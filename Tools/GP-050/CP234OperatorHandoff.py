"""Read-only CP234 handoff after operator-approved directory preparation.

No native process, network action, grants, file writes, ACL or registry access.
Print a HOST-ONLY inert argument template and verify the prepared namespace.
The authorized operator owns actual startup, scope and issuance.
"""
import argparse
import json
from pathlib import Path
import OperatorDeveloperConfigCP230 as C

RUN = "CP230-OP-CP234-20261215"
PORT = 17830
J2 = "-PWGv3GP050J2Host"


def host_template(plan):
    C.check_plan(plan)
    host = plan["roles"]["host"]
    args = list(host["argumentsTemplate"])
    C.need(J2 not in args and "-PWGv3DeveloperAdmission" in args, "host template mismatch")
    C.need("-PWGv3DeveloperAdmission" not in plan["roles"]["client"]["argumentsTemplate"],
           "client cannot own admission")
    C.need(not any("GrantId=" in a or "M1Profile=" in a or
                   "DeveloperAllowLAN" in a for a in args), "unexpected host switch")
    return {"executable": host["executable"], "workingDirectory": host["workingDirectory"],
            "argvTemplate": [host["travelTemplate"], *args, J2],
            "nonceUnresolved": C.HOST_NONCE}


def verify_prepared(plan):
    C.check_plan(plan)
    leaves = [Path(p) for role in plan["roles"].values()
              for p in role["requiredFreshDirectories"]]
    leaves.append(Path(plan["hostOnlyJournal"]))
    roots = [C.EVIDENCE / plan["run"], C.TESTER / plan["run"]]
    expected = set(leaves)
    for root in roots:
        for path in leaves:
            if root in path.parents:
                expected.update(p for p in path.parents if root in p.parents or p == root)
    # Inspect only this new run namespace, never prior run data.
    actual = set()
    for root in roots:
        C.need(C.safe(root).is_dir(), "prepared root missing")
        pending = [root]
        while pending:
            p = pending.pop()
            C.need(p in expected and C.safe(p).is_dir(), "unexpected path in prepared namespace")
            actual.add(p)
            pending.extend(p.iterdir())
    C.need(actual == expected, "prepared directory inventory mismatch")
    C.absent(Path(plan["hostGrantRegistryPath"]))
    return {"emptyLeafDirectories": len(leaves), "directoryInventory": len(actual),
            "registryAbsent": True, "package": C.package_check()}


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.parse_args()
    plan = C.make_plan(RUN, PORT)
    ready = verify_prepared(plan)
    print(json.dumps({"status": "HOST_NOT_STARTED", "launchAllowed": False,
                      "operatorAuthorization": "PENDING_LIVE_CONFIRMATION",
                      "run": RUN, "endpoint": plan["endpoint"],
                      "product": "NP9", "terrain": "128/10",
                      "prepared": ready, "hostOnly": host_template(plan),
                      "operatorRegistryPath": plan["hostGrantRegistryPath"],
                      "hostLog": str(Path(plan["roles"]["host"]["userDir"]) / "UE.log"),
                      "scopeMarker": "GP050_DEV_SCOPE",
                      "note": "No launch, no port reservation, no grant issuance; CP230 remains inert."},
                     indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
