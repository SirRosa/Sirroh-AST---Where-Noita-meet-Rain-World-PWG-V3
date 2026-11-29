import unreal as u
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
expected="/AST_PWGv3/Maps/L_PWGv3_Sandbox"
if not world or not world.get_path_name().startswith(expected):
    raise RuntimeError("Editor did not open fixture: "+str(world))
u.log("PWGv3_EDITOR_MAP_OPEN "+world.get_path_name())
settings=u.get_default_object(u.LevelEditorPlaySettings)
settings.set_editor_property("play_number_of_clients",1)
settings.set_editor_property("run_under_one_process",True)
settings.set_editor_property("play_net_mode",u.PlayNetMode.PIE_STANDALONE)
u.get_editor_subsystem(u.LevelEditorSubsystem).editor_request_begin_play()
u.log("PWGv3_EDITOR_PLAY_REQUESTED")
