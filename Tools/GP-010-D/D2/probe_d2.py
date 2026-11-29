"""Synthetic real legacy save class probe; run only in fresh isolated commandlet."""
import unreal as u, os, json, pathlib as pl, hashlib, uuid, stat
actual=pl.Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())).absolute()
expected=pl.Path(os.environ["PWGV3_EXPECTED_SAVED"]).absolute()
assert str(actual).casefold()==str(expected).casefold()
assert expected.name=="Saved" and expected.parent.name.isdigit() and 1<=int(expected.parent.name)<=99
assert expected.parent.parent.name in ("standalone","host","client")
assert expected.parent.parent.parent.name=="roles" and expected.parent.parent.parent.parent.name=="GP-010-B"
assert expected.parent.parent.parent.parent.parent.name==os.environ["PWGV3_RUN"]
assert all(not (q.lstat().st_file_attributes & stat.FILE_ATTRIBUTE_REPARSE_POINT) for q in [actual,*actual.parents] if q.exists())
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world and world.get_path_name().startswith("/Temp/"),str(world)
assert "LudusAI" not in list(u.PluginBlueprintLibrary.get_enabled_plugin_names())
slot="GP010D2_Probe_"+uuid.uuid4().hex
target=actual/"SaveGames"/(slot+".sav")
assert not target.exists() and not list((actual/"SaveGames").glob("*.sav"))
gs=u.GameplayStatics
cls=u.load_class(None,"/Script/Sirroh_Reimagineg_v3.SirrohCharacterSaveGame")
assert cls
obj=gs.create_save_game_object(cls)
obj.set_editor_property("profile_version", 10010)
obj.set_editor_property("character_name", "GP010D2 synthetic probe")
assert not gs.does_save_game_exist(slot,0)
assert gs.save_game_to_slot(obj,slot,0)
assert target.is_file() and target.stat().st_size>0
result={"pid":os.getpid(),"root":str(actual),"world":world.get_path_name(),"physical_file":str(target),"size":target.stat().st_size,"sha256":hashlib.sha256(target.read_bytes()).hexdigest(),"cmdline":u.SystemLibrary.get_command_line()}
evidence=pl.Path(os.environ["PWGV3_EVIDENCE"])
(evidence/"probe-synthetic.sav").write_bytes(target.read_bytes())
loaded=gs.load_game_from_slot(slot,0)
assert loaded and loaded.get_editor_property("profile_version")==10010 and loaded.get_editor_property("character_name")=="GP010D2 synthetic probe"
assert gs.delete_game_in_slot(slot,0) and not target.exists() and not gs.does_save_game_exist(slot,0)
result.update(save=True,load=True,payload=True,delete=True)
(evidence/"probe-result-private.json").write_text(json.dumps(result,indent=2),encoding="utf-8")
u.log("PWGv3_PROBE_PASS")
