"""CP13: edit the ORIGINAL CR_ParkourIK using its native RigVM controller.
Execute in the one authorized D:/PWG editor/commandlet after integrating the
CP13 native bridge delta. No GASP, AnimBP, skeleton or other asset is edited.
The controller transaction is saved only after exact structural verification.
No launch, no network, no repeat of the historical graph export operation.
"""
import hashlib
import json
import os
from pathlib import Path
import shutil

import unreal

PROJECT = Path("D:/PWG")
ASSET = "/AST_ParkourSystem/Character/Animation/Rigs/CR_ParkourIK.CR_ParkourIK"
PACKAGE = PROJECT / "Plugins/AST_ParkourSystem/Content/Character/Animation/Rigs/CR_ParkourIK.uasset"
BACKUP = Path("D:/0 Sirro/Reports/GP-040-C/CP13")
PREIMAGE = "b205293c41d4887e57140d7fed2358ddfe1758693fd0fa27e3283fcdc5f1ad1c"
GATE = "PWGv3PreserveFootIK"
PREFIX = "PWGv3FootOutput_"


def require(condition, reason):
    if not condition:
        raise RuntimeError(reason)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def pin(node, name):
    p = node.find_pin(name)
    require(p is not None, "missing pin " + node.get_name() + "." + name)
    return p


def path(node, name):
    return pin(node, name).get_pin_path()


def script_struct(node):
    # This is the unit identity needed by the targeted edit, not a graph dump.
    method = getattr(node, "get_script_struct", None)
    if callable(method):
        obj = method()
        if obj:
            return obj.get_path_name()
    # URigVMUnitNode stores its UScriptStruct as ScriptStruct.
    try:
        obj = node.get_editor_property("script_struct")
    except Exception:
        return ""
    return obj.get_path_name() if obj else ""


def get_model(rig):
    model = rig.get_model()
    require(model is not None, "original root RigVM model unavailable")
    return model


def get_controller(rig, model):
    # UE5.8 native controller accepts the model; no generic Blueprint export.
    controller = rig.get_controller(model)
    require(controller is not None, "original RigVM controller unavailable")
    return controller


def ensure_bone(hierarchy, name):
    key = unreal.RigElementKey(name=name, type=unreal.RigElementType.BONE)
    require(hierarchy.get_index(key) >= 0, "missing actual rig bone " + name)


def apply():
    require(Path(unreal.Paths.project_dir()).resolve() == PROJECT.resolve(), "wrong project")
    require(os.environ.get("PWG_CP13_APPLY") == "1", "slot-owner invocation required")
    require(digest(PACKAGE) == PREIMAGE, "original rig preimage changed; do not overwrite")
    bridge = PROJECT / "Plugins/AST_PWGv3/Source/AST_PWGv3/Private/Traversal/NativeAstBlueprintBridge.cpp"
    source = bridge.read_text(encoding="utf-8-sig")
    require("NativeFootOutputScope" in source and "SetNativeFootRigOutput(*Anim,false)" in source
            and "SetNativeFootRigOutput(*Anim,true)" in source, "integrate CP13 native owner guard first")
    rig = unreal.load_asset(ASSET)
    require(rig and rig.get_class().get_name().startswith("ControlRigBlueprint"), "wrong rig asset")
    dirty = unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
    require(not any(p.get_path_name() == ASSET.split(".")[0] for p in dirty),
            "original rig has unsaved changes")
    model = get_model(rig)
    controller = get_controller(rig, model)
    hierarchy = rig.get_hierarchy()
    for name in ("foot_l", "foot_r", "ik_foot_l", "ik_foot_r"):
        ensure_bone(hierarchy, name)
    nodes = list(model.get_nodes())
    require(not any(n.get_name().startswith(PREFIX) for n in nodes), "CP13 nodes already exist")
    fbik = [n for n in nodes if script_struct(n).endswith(".RigUnit_PBIK")]
    require(len(fbik) == 1, "unique original Full Body IK unit not established")
    solve = fbik[0]
    execute = pin(solve, "ExecuteContext")
    old_targets = [p.get_pin_path() for p in execute.get_linked_target_pins()]
    require(len(old_targets) <= 1, "ambiguous original FBIK exec continuation")
    source_exec = execute.get_pin_path()
    # Verify existing actual member variable types from the authored graph.
    curves = {}
    for side, variable in (("l", "LeftFootCurve"), ("r", "RightFootCurve")):
        existing = [n for n in nodes if isinstance(n, unreal.RigVMVariableNode)
                    and str(n.get_variable_name()) == variable]
        require(existing, "original foot curve getter absent: " + variable)
        cpp_types = {pin(n, "Value").get_cpp_type() for n in existing}
        require(len(cpp_types) == 1 and cpp_types <= {"float", "double"},
                "unexpected original foot curve type " + str(cpp_types))
        curves[side] = (variable, cpp_types.pop())
    BACKUP.mkdir(parents=True, exist_ok=True)
    backup = BACKUP / "CR_ParkourIK.uasset.preimage"
    require(not backup.exists() or digest(backup) == PREIMAGE, "different existing backup")
    if not backup.exists():
        shutil.copy2(PACKAGE, backup)
    require(digest(backup) == PREIMAGE, "backup verification failed")
    # Controller undo bracket covers the graph changes; package is saved
    # only when structural checks succeed. No other package is saved.
    require(controller.open_undo_bracket("PWGv3 CP13 Preserve solved foot translations"), "undo unavailable")
    committed = False
    try:
        name = rig.add_member_variable(GATE, "bool", False, False, "False")
        require(str(name) == GATE, "failed to add exact private default-false rig member")
        x = float(solve.get_position().x) + 360.0
        y = float(solve.get_position().y) + 100.0
        made = []
        links = []

        def unit(struct, suffix, px, py):
            n = controller.add_unit_node_from_struct_path(struct, "Execute",
                unreal.Vector2D(px, py), PREFIX + suffix, True, False)
            require(n and n.get_name() == PREFIX + suffix, "failed to add " + suffix)
            made.append(n)
            return n

        def getter(name, ctype, suffix, px, py, default):
            n = controller.add_variable_node(name, ctype, None, True, default,
                unreal.Vector2D(px, py), PREFIX + suffix, True, False)
            require(n and n.get_name() == PREFIX + suffix, "failed getter " + suffix)
            made.append(n)
            return n

        def default(n, p, v):
            require(controller.set_pin_default_value(path(n, p), v, True, True, False, False),
                    "failed default " + path(n, p))

        def link(a, b, cast=False):
            # Numeric curve cast double -> float is explicitly requested only
            # when required by the original curve's actual pin type.
            require(controller.add_link(a, b, True, False, unreal.RigVMPinDirection.OUTPUT, cast),
                    "failed link " + a + " -> " + b)
            links.append((a, b))

        gate = getter(GATE, "bool", "Gate", x - 300, y - 180, "False")
        previous = source_exec
        if old_targets:
            require(controller.break_link(source_exec, old_targets[0], True, False), "cannot splice original continuation")
        for index, side in enumerate(("l", "r")):
            xx = x + index * 480
            variable, cpp_type = curves[side]
            foot = getter(variable, cpp_type, side + "_Curve", xx - 300, y + 100, "0.0")
            active = unit("/Script/RigVM.RigVMFunction_MathFloatGreaterEqual", side + "_Active", xx - 70, y + 100)
            default(active, "B", "0.999")
            link(path(foot, "Value"), path(active, "A"), cpp_type == "double")
            both = unit("/Script/RigVM.RigVMFunction_MathBoolAnd", side + "_Scope", xx + 80, y + 100)
            link(path(gate, "Value"), path(both, "A"))
            link(path(active, "Result"), path(both, "B"))
            weight = unit("/Script/RigVM.RigVMFunction_MathFloatSelectBool", side + "_Weight", xx + 220, y + 100)
            default(weight, "IfTrue", "1.0")
            default(weight, "IfFalse", "0.0")
            link(path(both, "Result"), path(weight, "Condition"))
            read = unit("/Script/ControlRig.RigUnit_GetTransform", side + "_SolvedFK", xx - 300, y + 320)
            default(read, "Item", '(Type=Bone,Name="foot_' + side + '")')
            default(read, "Space", "GlobalSpace")
            default(read, "bInitial", "False")
            write = unit("/Script/ControlRig.RigUnit_SetTranslation", side + "_PublishIK", xx + 360, y)
            default(write, "Item", '(Type=Bone,Name="ik_foot_' + side + '")')
            default(write, "Space", "GlobalSpace")
            default(write, "bInitial", "False")
            default(write, "bPropagateToChildren", "False")
            link(path(read, "Transform.Translation"), path(write, "Value"))
            link(path(weight, "Result"), path(write, "Weight"))
            link(previous, path(write, "ExecuteContext"))
            previous = path(write, "ExecuteContext")
        if old_targets:
            link(previous, old_targets[0])
        # Exact node/edge readback. No broad graph export.
        actual = {(ln.get_source_pin().get_pin_path(), ln.get_target_pin().get_pin_path())
                  for ln in model.get_links()}
        require(all(edge in actual for edge in links), "CP13 exact edge readback mismatch")
        require(not old_targets or (source_exec, old_targets[0]) not in actual,
                "original continuation still bypasses CP13")
        rig.recompile_vm()
        generated = unreal.load_class(None, ASSET + "_C")
        require(generated is not None, "original rig class not generated")
        cdo = unreal.get_default_object(generated)
        require(cdo.get_editor_property(GATE) is False, "gate missing or not default false")
        require(controller.close_undo_bracket(), "graph transaction failed")
        committed = True
        require(unreal.EditorAssetLibrary.save_loaded_asset(rig, only_if_is_dirty=False), "save original rig failed")
        after = digest(PACKAGE)
        require(after != PREIMAGE, "asset not changed")
        receipt = dict(asset=ASSET, before=PREIMAGE, after=after, nodes=[n.get_name() for n in made],
                       exact_edges=len(links), original_continuation=old_targets, guard_default=False,
                       status="ASSET_EDIT_SAVED_STRUCTURAL_ONLY", build="NOT_RUN", runtime="NOT_RUN")
        (BACKUP / "receipt.json").write_text(json.dumps(receipt, indent=2), encoding="utf-8")
        unreal.log("CP13_RIG_EDIT_SAVED " + json.dumps(receipt))
    except BaseException:
        if not committed:
            controller.cancel_undo_bracket()
        # Member-variable operations may not belong to the controller undo
        # bracket. Never save a partially changed asset. Close this editor
        # without saving if an exception occurs; retain verified preimage.
        raise


if __name__ == "__main__":
    apply()
