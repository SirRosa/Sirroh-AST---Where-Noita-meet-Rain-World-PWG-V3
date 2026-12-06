# Reflection, klasy/properties, Python, pliki, config, source control
6 domen NeoStack (live), 8 akcji UE (live, dozwolone).

Do C++/Git/build i plików poza przydziałem używaj tylko właściwej autoryzowanej ścieżki; nie zastępuj odmów inną metodą.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### Reflection
Lua: class_interfaces, class_methods, class_properties, invoke, invoke_runtime, list_subclasses, struct_properties, subsystem.

### ExecutePython
Lua: execute_python, is_python_available.

### ReadFile
Lua: copy_file, delete_file, file_info, move_file, read_file, write_file.

### FileSandbox
Lua: sandbox_changes, sandbox_delete, sandbox_discard, sandbox_enter, sandbox_leave, sandbox_list, sandbox_persist, sandbox_status.

### SourceControl
Lua: sc_add, sc_annotate, sc_capabilities, sc_changelist_files, sc_checkin, sc_checkout, sc_checkout_or_add, sc_copy, sc_current_revision, sc_delete, sc_delete_changelist, sc_delete_shelved, sc_edit_changelist, sc_find_revision, sc_get_files_in_depot, sc_get_history, sc_is_at_latest, sc_is_available, sc_is_enabled, sc_last_error, sc_list_changelists, sc_local_changes, sc_move_to_changelist, sc_new_changelist, sc_package_filename, sc_provider, sc_query_history, sc_query_state, sc_query_states, sc_resolve, sc_resolve_info, sc_revert, sc_revert_unchanged, sc_shelve, sc_shelved_files, sc_status, sc_sync, sc_sync_revision, sc_unshelve.

### Settings
Lua: exec_command, find_cvars, find_plugin_settings, get_cvar, get_plugin, get_setting, list_config_sections, list_plugins, list_settings, read_config, remove_config, search_settings, set_cvar, set_plugin_enabled, write_config.
Metody obiektu/uchwytu: export_settings, get, import_settings, list_properties, reset, save, set.

## UE ToolsetRegistry — dokładna lista
**editor_toolset.toolsets.object.ObjectTools** (6)
get_class, get_properties, list_properties, reset_properties, search_subclasses, set_properties.

**editor_toolset.toolsets.programmatic.ProgrammaticToolset** (2)
execute_tool_script, get_execution_environment.
