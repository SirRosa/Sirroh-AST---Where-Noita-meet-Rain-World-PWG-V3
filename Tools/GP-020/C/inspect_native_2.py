import unreal as u, os, json, pathlib as pl, stat
actual=pl.Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())).absolute()
assert str(actual).casefold()==str(pl.Path(os.environ["GP020_EXPECTED_SAVED"]).absolute()).casefold()
assert all(not (q.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT) for q in [actual,*actual.parents] if q.exists())
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world and world.get_path_name().startswith("/Temp/")
assert "LudusAI" not in list(u.PluginBlueprintLibrary.get_enabled_plugin_names())
out=pl.Path(os.environ["GP020_RESULT"])
assets=["/Game/SirrohIntegration/BP_SirrohCharacter","/AST_StateManager/Blueprints/ActorComponent/BPC_StateManager","/Game/Blueprints/SandboxCharacter_Mover_Ragdoll","/AST_StateManager/Blueprints/Pawn/SandboxCharacter_MoverPlayer_Ragdoll","/Game/POIKit/Underground/Actors/BP_Pushable_U_Crate"]
for path in assets:
    bp=u.load_asset(path)
    if not bp: 
        u.log_warning("GP020C_MISSING "+path)
        continue
    a=u.BlueprintAnalyzerLibrary.analyze_blueprint(bp)
    data=u.BlueprintAnalyzerLibrary.export_to_json(a)
    out.joinpath(path.split("/")[-1]+".json").write_text(data,encoding="utf-8")
    cl=u.load_class(None,path+"."+path.split("/")[-1]+"_C")
    if cl:
        cdo=u.get_default_object(cl)
        u.log("GP020C_CDO "+path+" "+str(cdo))
u.log("GP020C_GRAPH_INSPECTION_DONE")
