"""Read-only native reflection and authored bone-chain proof; no asset save."""
import unreal,json,traceback
from pathlib import Path
assert Path(unreal.Paths.project_dir()).resolve()==Path("D:/PWG").resolve()
out={}
def prop(obj,*names):
    for n in names:
        try:return obj.get_editor_property(n)
        except Exception:pass
    raise RuntimeError("Property unavailable "+str(names))
def assign(obj,value,*names):
    for n in names:
        try:obj.set_editor_property(n,value);return
        except Exception:pass
    raise RuntimeError("Cannot write transient property "+str(names))
def key(n):return unreal.RigElementKey(name=n,type=unreal.RigElementType.BONE)
try:
    asset=unreal.load_asset("/Game/Blueprints/SandboxCharacter_Mover_ABP")
    rig=unreal.load_asset("/Game/Blueprints/ControlRigs/CR_Biped_FootPlacement")
    assert asset and rig
    h=rig.get_hierarchy()
    out["anim_skeleton"]=prop(asset,"target_skeleton").get_path_name()
    bones={}
    for n in ("pelvis","spine_01","spine_02","spine_03","spine_04","spine_05","thigh_l","calf_l","foot_l","ball_l","thigh_r","calf_r","foot_r","ball_r","ik_foot_l","ik_foot_r"):
        if h.get_index(key(n))>=0:
            parent=h.get_first_parent(key(n))
            bones[n]={"parent":str(parent.name),"initial":str(h.get_global_transform(key(n),True))}
    out["rig_bones"]=bones
    for side in ("l","r"):
        for a,b in (("thigh","calf"),("calf","foot"),("foot","ball")):
            assert bones[b+"_"+side]["parent"]==a+"_"+side,(side,a,b)
    spine=["pelvis"]+[n for n in ("spine_01","spine_02","spine_03","spine_04","spine_05") if n in bones]
    assert len(spine)>=2
    for a,b in zip(spine,spine[1:]):assert bones[b]["parent"]==a,(a,b)
    # Construct and validate the actual reflected native property types.
    nodes={}
    for solver in ("Feet","Spine"):
        cls=unreal.load_class(None,"/Script/DragonIKPluginEditor.AnimGraphNode_Dragon"+solver+"SolverV2")
        assert cls,solver
        node=unreal.new_object(cls)
        cfg=prop(node,"ik_node")
        wiring=prop(cfg,"spine_input")
        assign(wiring,spine,"spine_structure")
        pair_type=getattr(unreal,"DragonData_FootPairDataV2")
        foot_type=getattr(unreal,"DragonData_FootDataV2")
        pair=pair_type()
        assign(pair,"pelvis","common_spine_bone")
        feet=[]
        for s in ("l","r"):
            f=foot_type()
            assign(f,["thigh_"+s,"calf_"+s,"foot_"+s],"chain_bone_names")
            feet.append(f)
        assign(pair,feet,"feet_pair_array")
        chest=pair_type()
        assign(chest,spine[-1],"common_spine_bone")
        assign(wiring,[pair,chest],"feet_related_data","feet_relateddata","FeetRelatedData")
        assign(cfg,wiring,"spine_input")
        assign(cfg,False,"is_in_air")
        assign(cfg,True,"trace_hit_complex_collisions")
        if solver=="Spine":assign(cfg,True,"only_solve_pelvis_anchor")
        assign(node,cfg,"ik_node")
        read=prop(node,"ik_node")
        wd=prop(read,"spine_input")
        pairs=prop(wd,"feet_related_data","feet_relateddata","FeetRelatedData")
        chains=[[str(k) for k in prop(f,"chain_bone_names")] for f in prop(pairs[0],"feet_pair_array")]
        assert chains==[["thigh_l","calf_l","foot_l"],["thigh_r","calf_r","foot_r"]]
        nodes[solver]={"class":cls.get_path_name(),"spine":[str(k) for k in prop(wd,"spine_structure")],"chains":chains,"air":bool(prop(read,"is_in_air")),"trace_channel":str(prop(read,"trace_channel")),"complex":bool(prop(read,"trace_hit_complex_collisions"))}
        if solver=="Spine":nodes[solver]["pelvis_only"]=bool(prop(read,"only_solve_pelvis_anchor"))
        else:nodes[solver]["pre_spine_pose_property"]=str(type(prop(read,"optional_ref_pose")))
    out["nodes"]=nodes
    out["status"]="REFLECTED_CONFIG_PASS_NOT_ANIM_EVALUATION"
except Exception:
    out["status"]="PROBE_FAILED"
    out["error"]=traceback.format_exc()
Path("D:/PWG/Docs/Backups/GP050-MAIN7-CP101/dragon-v2-probe.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
unreal.log("GP050_DRAGON_V2_PROBE "+out["status"])
if out["status"]=="PROBE_FAILED":raise RuntimeError(out["error"])
