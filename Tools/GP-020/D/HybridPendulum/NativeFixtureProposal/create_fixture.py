"""H physical map PROPOSAL ONLY. No execution before GP025 exact approval,
D9 exact map gate review and Tester exclusive staging. No spawned pawn.
Uses same reflected editor APIs as actual B039 map creation.
"""
import json,os,stat,importlib.util
from pathlib import Path
import unreal as u

HERE=Path(__file__).resolve().parent
# Explicit sibling path; UE commandlet need not add script directory to sys.path.
_spec=importlib.util.spec_from_file_location("gp020_h_fixture_contract",HERE/"fixture_contract.py")
if _spec is None or _spec.loader is None:raise RuntimeError("missing exact fixture contract")
_contract=importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(_contract)
P=json.loads((HERE/"fixture.json").read_text(encoding="utf-8"))
_contract.validate_spec(P)
def req(ok,why):
    if not ok:raise RuntimeError(why)
def no_reparse(p):
    for x in [p,*p.parents]:
        if x.exists() or x.is_symlink():
            s=x.lstat()
            req(not x.is_symlink() and not (getattr(s,"st_file_attributes",0)&getattr(stat,"FILE_ATTRIBUTE_REPARSE_POINT",0x400)),"reparse "+str(x))
def exact_root(raw):
    p=Path(raw)
    req(p.is_absolute(),"absolute root")
    no_reparse(p)
    return p.resolve()
def as_vec(v):return u.Vector(*v)
def as_rot(v):return u.Rotator(pitch=v[0],yaw=v[1],roll=v[2])
def path(o):return o.get_path_name() if o else None
def vec(o):return [o.x,o.y,o.z]
def main():
    req(os.environ.get("GP020_H_PHYSICAL_FIXTURE_PREPARE")=="R01_REVIEWED","explicit fixture preparation scope")
    project=exact_root(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
    saved=exact_root(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
    req(project==exact_root(os.environ["GP020_H_PHYSICAL_EXPECTED_PROJECT"]) and saved==exact_root(os.environ["GP020_H_PHYSICAL_EXPECTED_SAVED"]),"isolated project/Saved binding")
    root=project/"Saved"/"ChatGPT"/"PWGv3"/"GP-020"
    req(root in saved.parents and saved.name=="Saved","isolated run Saved root")
    report=exact_root(os.environ["GP020_H_PHYSICAL_FIXTURE_REPORT"])
    req(saved in report.parents and report.parent.is_dir() and not report.exists(),"new bounded local report")
    content=exact_root(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))
    req(content==project/"Content","exact content root")
    dest=content/"__PWGv3_Tester03_H_Physical_R01"
    no_reparse(dest)
    req(not dest.exists() and not u.EditorAssetLibrary.does_asset_exist(P["map"]),"new temporary fixture path only")
    gm=u.load_class(None,P["gameMode"])
    pawn=u.load_class(None,P["pawnClass"])
    cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
    bg=u.load_asset(P["background"]["material"])
    gi=u.load_class(None,P["gameInstance"])
    req(path(gi)==P["gameInstance"],"exact AST GameInstance class")
    req(path(gm)==P["gameMode"] and path(pawn)==P["pawnClass"] and path(cube)=="/Engine/BasicShapes/Cube.Cube" and path(bg)==P["background"]["material"],"exact required classes/assets")
    levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
    actors=u.get_editor_subsystem(u.EditorActorSubsystem)
    editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
    req(levels and actors and editor,"actual reflected editor subsystems")
    # new_level only after all guards; never load/modify the archived neutral map.
    req(levels.new_level(P["map"]),"new isolated map failed")
    world=editor.get_editor_world()
    req(path(world)==P["map"]+".L_HybridPendulumPhysical","exact editor world")
    ws=world.get_world_settings()
    ws.set_editor_property("default_game_mode",gm)
    req(path(ws.get_editor_property("default_game_mode"))==P["gameMode"],"game mode readback")
    made={}
    def actor(cls,label,pos,rot):
        a=actors.spawn_actor_from_class(cls,as_vec(pos),as_rot(rot))
        req(a is not None and path(a.get_class())==path(cls.static_class()),"exact actor "+label)
        req(a.get_world()==world,"actor world")
        a.set_actor_label(label);made[label]=a;return a
    def block(row):
        a=actor(u.StaticMeshActor,row["label"],row["location"],[0,0,0])
        a.set_actor_scale3d(as_vec([x/100 for x in row["sizeCm"]]))
        c=a.static_mesh_component;c.set_static_mesh(cube)
        c.set_collision_enabled(u.CollisionEnabled.QUERY_AND_PHYSICS if row["collision"] else u.CollisionEnabled.NO_COLLISION)
        if "material" in row:c.set_material(0,bg)
        req(path(c.get_editor_property("static_mesh"))==path(cube),"geometry readback")
        req(c.get_collision_enabled()==(u.CollisionEnabled.QUERY_AND_PHYSICS if row["collision"] else u.CollisionEnabled.NO_COLLISION),"collision readback")
        if "material" in row:req(path(c.get_material(0))==row["material"],"backdrop readback")
    block(P["floor"]);block(P["background"])
    for row in P["playerStarts"]:
        s=actor(u.PlayerStart,row["label"],row["location"],[0,0,0])
        s.set_editor_property("player_start_tag",u.Name(row["tag"]))
        req(str(s.get_editor_property("player_start_tag"))==row["tag"],"PlayerStart readback")
        req(all(abs(x-y)<.01 for x,y in zip(vec(s.get_actor_location()),row["location"])),"PlayerStart location readback")
    row=P["camera"];cam=actor(u.CameraActor,row["label"],row["location"],row["rotationPitchYawRoll"])
    cam.set_editor_property("tags",[u.Name(row["tag"])])
    req([str(x) for x in cam.get_editor_property("tags")]==[row["tag"]],"exact camera tag readback")
    cc=cam.get_component_by_class(u.CameraComponent)
    cc.set_editor_property("projection_mode",u.CameraProjectionMode.ORTHOGRAPHIC)
    cc.set_editor_property("ortho_width",row["orthoWidthCm"])
    pp=cc.get_editor_property("post_process_settings")
    pp.set_editor_property("override_auto_exposure_method",True)
    pp.set_editor_property("auto_exposure_method",u.AutoExposureMethod.AEM_MANUAL)
    pp.set_editor_property("override_auto_exposure_apply_physical_camera_exposure",True)
    pp.set_editor_property("auto_exposure_apply_physical_camera_exposure",False)
    pp.set_editor_property("override_auto_exposure_bias",True)
    pp.set_editor_property("auto_exposure_bias",0.)
    cc.set_editor_property("post_process_settings",pp)
    cc.set_editor_property("post_process_blend_weight",1.)
    req(cc.get_editor_property("projection_mode")==u.CameraProjectionMode.ORTHOGRAPHIC and abs(cc.get_editor_property("ortho_width")-row["orthoWidthCm"])<.01,"camera projection readback")
    for row in P["lights"]:
        light=actor(u.DirectionalLight,row["label"],row["location"],row["rotationPitchYawRoll"])
        lc=light.get_component_by_class(u.DirectionalLightComponent)
        lc.set_editor_property("intensity",row["intensity"])
        req(abs(lc.get_editor_property("intensity")-row["intensity"])<.01,"light readback")
    all_actors=actors.get_all_level_actors()
    req(set(made)==set(P["expectedActors"]) and all(sum(x.get_actor_label()==label for x in all_actors)==1 for label in made),"exact unique fixture actors")
    req(not any(isinstance(x,u.Pawn) for x in all_actors),"no preplaced pawn")
    req(levels.save_current_level(),"save only new map")
    # All other asset/package hashes checked by separate supervisor, not here.
    result={"scope":"EDITOR_FIXTURE_CREATED_REVIEW_REQUIRED","map":path(world),"gameMode":path(gm),"pawnClass":path(pawn),
            "gameInstance":path(gi),"placedPawnCount":0,"actors":[{"label":k,"path":path(v),"class":path(v.get_class()),"location":vec(v.get_actor_location())} for k,v in sorted(made.items())],
            "visibility":"NOT_RUN","runtimePawnCount":None,"solverAdmission":False}
    with report.open("x",encoding="utf-8") as out:json.dump(result,out,indent=2,allow_nan=False)
    u.log("GP020_H_PHYSICAL_FIXTURE_CREATED "+str(report))
if __name__=="__main__":main()
