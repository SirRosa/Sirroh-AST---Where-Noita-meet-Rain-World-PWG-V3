"""DEC-017 exact read-only GETALL candidate; offline only until reviewed.
Adapted from the actually verified RIG R04 bounded native log export.
Never call in a production world, arbitrary console, or automatic retry.
This does not establish shape-owner, solver-clock or calibration proof.
"""
import hashlib
from pathlib import Path
import re
import time

ENGINE = "5.8.1-56057345+++UE5+Release-5.8"
EDITOR = "/Game/__PWGv3_Tester01_B001/L_NativeReference.L_NativeReference"
WORLD = re.compile(r"/Game/__PWGv3_Tester01_B001/UEDPIE_[0-9]{1,4}_L_NativeReference\.L_NativeReference")
NAME = re.compile(r"GameplayDebuggerCategoryReplicator_[0-9]{1,6}")
CLASS = "/Script/GameplayDebugger.GameplayDebuggerCategoryReplicator"
SHORT = "GameplayDebuggerCategoryReplicator"
COMPONENT = "/Script/GameplayDebugger.GameplayDebuggerRenderingComponent"
CONTROL = "bActorEnableCollision"
TARGET = "bIsEnabled"
MAX_WINDOW = 16 * 1024
PREFIX = re.compile(r"^(?:\[[^\]\r\n]{1,60}\]\s*\[\s*[0-9]{1,10}\]\s*)?")
ROW = re.compile(r"^[0-9]+\)\s+")
BAD = re.compile(r"failed to find outer|command not recognized|failed to find class|error:|ambiguous", re.I)

def req(ok, why):
    if not ok:
        raise ValueError(why)

def identity(world, name, actor_path):
    req(type(world) is str and WORLD.fullmatch(world) is not None, "exact isolated PIE world required")
    req(type(name) is str and NAME.fullmatch(name) is not None, "exact debugger instance name required")
    req(actor_path == world + ":PersistentLevel." + name, "exact full actor path required")

def command(world, name, actor_path, field):
    identity(world, name, actor_path)
    req(field in (CONTROL, TARGET), "unapproved field")
    return "GETALL " + CLASS + " " + field + " OUTER=" + world + " NAME=" + name

def parse(window, world, name, actor_path, field):
    identity(world, name, actor_path)
    req(field in (CONTROL, TARGET), "unapproved field")
    req(type(window) is str and len(window.encode("utf-8")) <= MAX_WINDOW, "invalid/big log window")
    req(not BAD.search(window), "native export error")
    rows = []
    for line in window.splitlines():
        # Actual RIG log: [date][ frame]0) PhysicsConstraintTemplate ...
        # Do not accept prefix-spoofed, extra, duplicate or wrong-world rows.
        line = PREFIX.sub("", line, count=1).strip()
        if ROW.match(line):
            rows.append(line)
    req(len(rows) == 1, "one exact native result row required")
    pat = r"0\)\s+(?:" + re.escape(CLASS) + "|" + re.escape(SHORT) + r")\s+" + re.escape(actor_path+"."+field) + r"\s*=\s*(True|False)"
    m = re.fullmatch(pat, rows[0])
    req(m is not None, "exact class, object, property and native bool required")
    return m.group(1) == "True"

def parse_marked(data, begin, end):
    req(type(data) is bytes and len(data) <= MAX_WINDOW, "oversized log window")
    s = data.decode("utf-8-sig", errors="strict")
    req(s.count(begin)==1 and s.count(end)==1, "missing or ambiguous markers")
    i,k=s.index(begin),s.index(end)
    req(i<k, "marker order")
    # Ignore marker-line prefix on the END line.
    body=s[i+len(begin):k]
    return body

def log_read(log, offset, begin, end):
    # Same bounded flush pattern as RIG. Wait for already-issued command,
    # never dispatch it a second time; don't tail other processes or logs.
    for _ in range(10):
        with log.open("rb") as f:
            f.seek(offset)
            data=f.read(MAX_WINDOW+1)
        req(len(data)<=MAX_WINDOW,"oversized property export")
        if end.encode("utf-8") in data:
            return parse_marked(data,begin,end)
        time.sleep(.1)
    raise ValueError("native result markers not flushed")

def control_then_target(reader, known_before, known_after):
    # Known-positive independent getter on the SAME actual object/property.
    req(known_before is True, "positive bool control not observed")
    control=reader(CONTROL)
    req(type(control) is bool and control is known_before, "actual control mismatch")
    result=reader(TARGET)
    req(type(result) is bool, "target not native bool")
    req(known_after() is known_before, "control changed during export")
    return result

def read_debug_preflight(u, editor_world, game_world, actor, render, run_root, log_path):
    """Proposed single bounded call in Tester-owned exact neutral fixture.
    NO auto-launch and no repeat on failure. Cannot prove remaining gaps.
    Source-confirmed method names with any new live bindings checked here.
    Caller must independently check pinned source, actual candidate, fixture,
    slot and protected baseline, plus -FORCELOGFLUSH / exact owned log path.
    """
    req(u.SystemLibrary.get_engine_version()==ENGINE,"engine mismatch")
    ep=editor_world.get_path_name()
    wp=game_world.get_path_name()
    name=actor.get_name()
    path=actor.get_path_name()
    identity(wp,name,path)
    req(ep==EDITOR and ep!=wp,"exact dispatch editor world")
    req(callable(getattr(u.SystemLibrary,"execute_console_command",None)),"RIG native command binding unavailable")
    req(callable(getattr(u.GameplayStatics,"get_player_controller",None)),"dispatch controller check unavailable")
    req(u.GameplayStatics.get_player_controller(editor_world,0) is None,"editor world has controller: unexpected dispatch path")
    req(u.SystemLibrary.is_server(game_world) is True and u.SystemLibrary.is_dedicated_server(game_world) is False,"isolated authority required")
    worlds=list(u.EditorLevelLibrary.get_pie_worlds(True))
    req(len(worlds)==1 and worlds[0].get_path_name()==wp,"exact isolated PIE roster")
    req(u.GameplayStatics.get_game_mode(game_world).get_class().get_path_name()=="/Script/Engine.GameModeBase","neutral mode")
    req(actor.get_class().get_path_name()==CLASS and actor.get_world().get_path_name()==wp,"debugger identity")
    req(callable(getattr(actor,"get_outer",None)),"outer getter unavailable")
    outer=actor.get_outer()
    req(outer is not None and outer.get_path_name()==wp+":PersistentLevel","actual level outer")
    req(render.get_class().get_path_name()==COMPONENT and render.get_owner()==actor and render.get_path_name()==path+".RenderingComp","actual render owner/component identity")
    req([c.get_class().get_path_name() for c in actor.get_components_by_class(u.ActorComponent)]==[COMPONENT],"unexpected component")
    matches=[a.get_path_name() for a in u.GameplayStatics.get_all_actors_of_class(game_world,u.Actor) if a.get_class().get_path_name()==CLASS]
    req(matches==[path],"unique exact debugger")
    req(actor.is_actor_tick_enabled() is False,"debug actor tick active")
    req(callable(getattr(actor,"get_actor_enable_collision",None)),"independent positive-control getter unavailable")
    known=actor.get_actor_enable_collision()
    req(type(known) is bool and known is True,"known positive bool unavailable")
    root=Path(run_root).resolve(strict=True)
    log=Path(log_path).resolve(strict=True)
    req(log.parent==root and log.name=="ue.log" and log.is_file(),"exact owned Tester log required")
    receipts={}
    def one(field):
        cmd=command(wp,name,path,field)
        tag="GP020_DRAG_R04_"+field
        begin,end=tag+"_BEGIN",tag+"_END"
        offset=log.stat().st_size
        u.log(begin)
        # RIG used the editor world: no player controller -> GEngine->Exec.
        # Exact PIE world outer + object name and exact result row, not
        # implicit global class lookup or PlayerController console output.
        u.SystemLibrary.execute_console_command(editor_world,cmd,None)
        u.log(end)
        window=log_read(log,offset,begin,end)
        value=parse(window,wp,name,path,field)
        receipts[field]={"command":cmd,"value":value,"window_sha256":hashlib.sha256(window.encode("utf-8")).hexdigest()}
        return value
    value=control_then_target(one,known,actor.get_actor_enable_collision)
    req(actor.get_world().get_path_name()==wp and actor.get_path_name()==path and actor.is_actor_tick_enabled() is False,"identity/tick drift")
    return {"scope":"NATIVE_EXACT_GETALL_PREFLIGHT_ONLY","engine":ENGINE,"world":wp,"actor":path,
            "debug_enabled":value,"render_candidate":value is False,"receipts":receipts,
            "isolation_authorized":False,"clock_verified":False}
