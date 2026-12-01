"""Read-only inherited component/BodySetup inspection inside isolated Unreal Python commandlet.
Never spawn actors, compile blueprints, save packages, modify components or install plugins.
"""
import unreal as u, os, json, pathlib as pl, stat
actual=pl.Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())).absolute()
assert str(actual).casefold()==str(pl.Path(os.environ["GP020_EXPECTED_SAVED"]).absolute()).casefold()
assert all(not (q.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT) for q in [actual,*actual.parents] if q.exists())
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world and world.get_path_name().startswith("/Temp/")
assert "LudusAI" not in list(u.PluginBlueprintLibrary.get_enabled_plugin_names())
out=pl.Path(os.environ["GP020_RESULT"])
def safe(fn):
    try:return fn()
    except Exception as e:return {"unavailable":str(e)}
def prop(o,k):
    return safe(lambda:encode(o.get_editor_property(k)))
def encode(v):
    if v is None or isinstance(v,(bool,int,float,str)):return v
    if isinstance(v,u.Object):return v.get_path_name()
    if isinstance(v,(u.Vector,u.Rotator)):
        return str(v)
    try:return [encode(x) for x in v]
    except Exception:return str(v)
def call(o,k,*a):
    return safe(lambda:encode(getattr(o,k)(*a)))
def props(o,keys):
    return {k:prop(o,k) for k in keys}
def geom(mesh):
    if not mesh:return None
    def inspect():
        b=mesh.get_editor_property("body_setup")
        if not b:return {"body_setup":None}
        g=b.get_editor_property("agg_geom")
        result={"body_setup":b.get_path_name(),"properties":props(b,["collision_trace_flag","phys_material","default_instance","build_scale3d"]),"geometry":{}}
        keys={"box_elems":["center","rotation","x","y","z"],"sphere_elems":["center","radius"],"sphyl_elems":["center","rotation","radius","length"],"convex_elems":["vertex_data","elem_box","transform"],"tapered_capsule_elems":["center","rotation","radius0","radius1","length"],"level_set_elems":[]}
        for k,fields in keys.items():
            result["geometry"][k]=safe(lambda k=k,fields=fields:[props(elem,fields) for elem in g.get_editor_property(k)])
        result["convex_export"]=safe(lambda:[elem.export_text() for elem in g.get_editor_property("convex_elems")])
        result["box_export"]=safe(lambda:[elem.export_text() for elem in g.get_editor_property("box_elems")])
        return result
    return safe(inspect)
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
lib=u.SubobjectDataBlueprintFunctionLibrary
assert sub
paths=["/AST_InteractionSystem/Actors/PullPushObject","/Game/POIKit/Underground/Actors/BP_Pushable_U_Crate","/Game/POIKit/Underground/Actors/BP_Pendulum"]
rows=[]
for path in paths:
    bp=u.load_asset(path)
    assert bp,path
    name=path.rsplit("/",1)[1]
    cl=u.load_class(None,path+"."+name+"_C");assert cl,path
    cdo=u.get_default_object(cl)
    row={"asset":path,"class":cl.get_path_name(),"cdo":props(cdo,["replicates","replicate_movement","net_update_frequency","payload_class","length","initial_speed","b_test_motor","test_motor"]),"components":[]}
    handles=sub.k2_gather_subobject_data_for_blueprint(bp)
    row["handle_count"]=len(handles)
    for h in handles:
        data=lib.get_data(h)
        if not lib.is_valid(data):continue
        obj=lib.get_object_for_blueprint(data,bp)
        if obj is None:obj=lib.get_associated_object(data)
        if not obj:continue
        if not isinstance(obj,u.ActorComponent):continue
        item={"object":obj.get_path_name(),"class":obj.get_class().get_path_name(),"variable":str(lib.get_variable_name(data)),"inherited":lib.is_inherited_component(data),"root":lib.is_root_component(data),"native":lib.is_native_component(data),"properties":props(obj,["relative_location","relative_rotation","relative_scale3d","replicates","component_tags"])}
        par=lib.get_parent_handle(data)
        if lib.is_handle_valid(par):
            parent=lib.get_data(par)
            item["parent_variable"]=str(lib.get_variable_name(parent))
        if isinstance(obj,u.PrimitiveComponent):
            item["collision"]={k:call(obj,k) for k in ["get_collision_profile_name","get_collision_enabled","is_simulating_physics","get_mass","get_center_of_mass","get_collision_object_type","is_gravity_enabled"]}
            item["body_instance"]=prop(obj,"body_instance")
            try:
                bi=obj.get_editor_property("body_instance")
                item["body_properties"]=props(bi,["mass_in_kg_override","override_mass","mass_scale","com_nudge","simulate_physics","enable_gravity","auto_weld","linear_damping","angular_damping","phys_material_override","collision_profile_name","collision_enabled"])
            except Exception as e:item["body_error"]=str(e)
        if isinstance(obj,u.ChildActorComponent):item["child_actor_class"]=prop(obj,"child_actor_class")
        if isinstance(obj,u.PrimitiveComponent):item["pawn_response"]=call(obj,"get_collision_response_to_channel",u.CollisionChannel.ECC_PAWN)
        if isinstance(obj,u.StaticMeshComponent):
            mesh=obj.get_editor_property("static_mesh")
            item["mesh"]=encode(mesh)
            item["mesh_bounds"]=call(mesh,"get_bounds") if mesh else None
            item["body_setup"]=geom(mesh)
        if isinstance(obj,u.BoxComponent):
            item["box_extent"]=call(obj,"get_unscaled_box_extent")
        row["components"].append(item)
    rows.append(row)
    u.log("GP020D4_SCS "+name+" handles="+str(row["handle_count"])+" components="+str(len(row["components"])))
out.joinpath("scs-descriptors.json").write_text(json.dumps(rows,indent=2),encoding="utf-8")
u.log("GP020D4_SCS_DONE")
