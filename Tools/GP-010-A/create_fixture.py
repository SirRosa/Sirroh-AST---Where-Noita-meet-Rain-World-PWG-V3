"""Run only in isolated UE editor commandlet; creates new plugin assets, never updates existing."""
import unreal as u
import os, json
from pathlib import Path

ROOT = "/AST_PWGv3"
MAP = ROOT + "/Maps/L_PWGv3_Sandbox"
saved = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())).resolve()
expected = Path(os.environ["PWGV3_EXPECTED_SAVED"]).resolve()
if saved != expected or "GP-010-A" not in saved.parts or "isolated" not in saved.parts:
    raise RuntimeError(f"Unexpected Saved root: {saved}")
assets = u.EditorAssetLibrary
palette = {
    "Back": (0.025, 0.045, 0.054),
    "Deep": (0.045, 0.075, 0.080),
    "Rock": (0.095, 0.13, 0.13),
    "Edge": (0.30, 0.40, 0.35),
    "Accent": (0.58, 0.42, 0.23),
}
targets = [MAP] + [ROOT + "/Materials/M_" + n for n in palette]
if any(assets.does_asset_exist(p) for p in targets):
    raise RuntimeError("Refusing to overwrite any existing package")
gm = u.load_class(None, "/Script/AST_PWGv3.PWGv3SandboxGameMode")
cube = u.load_asset("/Engine/BasicShapes/Cube.Cube")
if not gm or not cube:
    raise RuntimeError("Missing native GameMode or engine cube")
tools = u.AssetToolsHelpers.get_asset_tools()
mat = {}
for n, rgb in palette.items():
    m = tools.create_asset("M_" + n, ROOT + "/Materials", u.Material, u.MaterialFactoryNew())
    m.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    expr = u.MaterialEditingLibrary.create_material_expression(m, u.MaterialExpressionConstant3Vector, -200, 0)
    expr.set_editor_property("constant", u.LinearColor(*rgb, 1))
    u.MaterialEditingLibrary.connect_material_property(expr, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
    u.MaterialEditingLibrary.recompile_material(m)
    if not assets.save_loaded_asset(m, only_if_is_dirty=False):
        raise RuntimeError("Material save failed: " + n)
    mat[n] = m
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
if not levels.new_level(MAP):
    raise RuntimeError("new_level failed")
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property("default_game_mode", gm)
def block(label, x, y, z, sx, sy, sz, color, collision=True):
    a = actors.spawn_actor_from_class(u.StaticMeshActor, u.Vector(x,y,z), u.Rotator())
    a.set_actor_label(label)
    a.set_actor_scale3d(u.Vector(sx/100,sy/100,sz/100))
    c = a.static_mesh_component
    c.set_static_mesh(cube)
    c.set_material(0,mat[color])
    c.set_collision_enabled(u.CollisionEnabled.QUERY_AND_PHYSICS if collision else u.CollisionEnabled.NO_COLLISION)
    return a
# Gameplay collision is in a narrow strip centered on Y=0.
block("A_FloorLeft",-710,0,-60,980,240,120,"Rock")
block("A_FloorRight",530,0,-60,1060,240,120,"Rock")
block("A_JumpPitBottom",-110,0,-230,220,240,80,"Rock")
block("A_Step",350,0,45,200,240,90,"Rock")
block("A_Platform",760,0,215,310,240,55,"Rock")
block("A_Ceiling",-780,0,650,840,240,100,"Rock")
block("A_LeftWall",-1170,0,270,60,240,660,"Rock")
block("A_RightWall",1080,0,270,60,240,660,"Rock")
# High-contrast noncolliding strips, entirely decorative.
for label,x,z,sx in [("Left",-710,2,980),("Right",530,2,1060),("Step",350,92,200),("Platform",760,244,310)]:
    block("V_Edge"+label,x,122,z,sx,4,8,"Edge",False)
block("V_Back",0,-420,290,2450,25,1450,"Back",False)
for i,(x,z,w,h) in enumerate([(-970,470,260,770),(-810,470,120,520),(-1070,590,160,650),(-430,620,170,490),(-530,720,160,300),(-340,750,100,260),(140,820,460,220),(620,450,280,860),(760,590,170,610),(540,690,130,410),(1030,720,230,400)]):
    block("V_Relief_"+str(i),x,-260,z,w,15,h,"Deep",False)
for i,(x,z,w) in enumerate([(-920,430,210),(-690,320,140),(-370,540,95),(150,655,280),(550,330,170),(900,590,110)]):
    block("V_Strata_"+str(i),x,-240,z,w,10,12,"Deep",False)
for i,x in enumerate([-960,-760]):
    p = actors.spawn_actor_from_class(u.PlayerStart,u.Vector(x,0,115),u.Rotator())
    p.set_actor_label("PWGv3_Start_"+str(i+1))
    p.set_editor_property("player_start_tag",u.Name("PWGv3_P"+str(i+1)))
    block("V_Start_"+str(i+1),x,125,15,28,5,28,"Accent",False)
cam = actors.spawn_actor_from_class(u.CameraActor,u.Vector(0,3000,330),u.Rotator(pitch=0,yaw=-90,roll=0))
cam.set_actor_label("PWGv3_Orthographic")
cam.set_editor_property("tags",[u.Name("PWGv3FixtureCamera")])
cc = cam.get_component_by_class(u.CameraComponent)
cc.set_editor_property("projection_mode",u.CameraProjectionMode.ORTHOGRAPHIC)
cc.set_editor_property("ortho_width",2550.0)
pp = cc.get_editor_property("post_process_settings")
pp.set_editor_property("override_auto_exposure_method",True)
pp.set_editor_property("auto_exposure_method",u.AutoExposureMethod.AEM_MANUAL)
pp.set_editor_property("override_auto_exposure_apply_physical_camera_exposure",True)
pp.set_editor_property("auto_exposure_apply_physical_camera_exposure",False)
pp.set_editor_property("override_auto_exposure_bias",True)
pp.set_editor_property("auto_exposure_bias",-0.6)
cc.set_editor_property("post_process_settings",pp)
cc.set_editor_property("post_process_blend_weight",1.0)
if not levels.save_current_level():
    raise RuntimeError("Map save failed")
report = {"map":MAP,"gm":gm.get_path_name(),"saved":str(saved),"actors":len(actors.get_all_level_actors()),"packages":targets}
(Path(os.environ["PWGV3_EVIDENCE"]) / "fixture-created.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
u.log("PWGv3_FIXTURE_CREATED " + json.dumps(report))
