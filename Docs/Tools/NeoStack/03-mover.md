# Mover, locomotion, input, kamera, chooser
4 domen NeoStack (live), 0 akcji UE (live, dozwolone).

MOVER: dedykowana domena Mover (mover_info/state/catalog/queue...), nie szukaj wyłącznie w Blueprint. MP zawsze w natywnym harnessie.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### Mover
Lua: mover_add_mode, mover_cancel_by_tag, mover_cancel_modifier, mover_catalog, mover_configure_mode, mover_create_test_actor, mover_destroy_test_actor, mover_find, mover_has_features_with_tag, mover_info, mover_queue_effect, mover_queue_mode, mover_queue_modifier, mover_queue_move, mover_register_move, mover_remove_mode, mover_sample, mover_set_starting_mode, mover_state, mover_support, mover_tags, mover_unregister_move.

### EnhancedInput
Lua: playtest_input_action, playtest_input_context, playtest_input_mapping.
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: add('mapping'), add('modifier'), add('profile_override'), add('trigger'), configure('mapping'), list('mapping_details'), list('mappings'), list('modifier_types'), list('modifiers'), list('profile_override'), list('profiles'), list('trigger_types'), list('triggers'), remove('all_for_action'), remove('all_mappings'), remove('mapping'), remove('modifier'), remove('profile_override'), remove('trigger').

### GameplayCameras
Lua: camera_activate, camera_active_rig, camera_actor_info, camera_configure_component, camera_create_asset, camera_node_types, camera_place_actor, camera_place_rig_actor, camera_support.
Metody obiektu/uchwytu: add, build, configure, connect, disconnect, info, list, remove.
Selektory: add('node'), add('transition'), add('variable'), configure('rig'), configure('shake'), list('nodes'), list('parameters'), list('properties'), list('rigs'), list('transitions'), list('tree'), list('variables').
Dodatkowe udokumentowane formy: open_asset(camera_path):add('transition', {direction=, blend=, properties=}) / remove(id) / build(); open_asset(camera_path):configure({director_class=, rig=, state_tree=, proxy_redirects={ {proxy=, rig=} }, run_in_editor=bool, <director property>=value}); open_asset(camera_path):info(); open_asset(camera_path):list('rigs'|'proxies'|'transitions'|'proxy_redirects'|'parameters'); open_asset(proxy_path):info(); open_asset(rig_path):add('node', {class=, parent=, property=, index=, insert=, x=, y=, properties={...}, graph='nodes'|'transitions'}); open_asset(rig_path):add('transition', {direction='enter'|'exit', blend='SmoothBlend', properties={...}, x=, y=}); open_asset(rig_path):build(); open_asset(rig_path):configure(node_id, {Prop=value | Prop={value=,variable=path}, enabled=bool, comment=, x=, y=}); open_asset(rig_path):connect(parent_id|'root', property, child_id, index?, {insert=bool, graph=}); open_asset(rig_path):disconnect(parent_id|'root', property, index?, {graph=}); open_asset(rig_path):info(); open_asset(rig_path):list(kind, opts?); open_asset(rig_path):remove(node_id, {graph=}).

### ChooserTable
Lua: chooser_evaluate, chooser_evaluate_multi, chooser_get_debug_row, chooser_make_context, chooser_reset_debug_target, chooser_set_debug_target, chooser_set_debug_testing, open_asset.
Metody obiektu/uchwytu: add_column, add_context, add_entry, add_inherited, add_object, add_rows, add_struct_output, bind_column_input, compile, configure, configure_column, count, delete_rows, evaluate, evaluate_multi, evaluate_with_struct, get_object, info, list, move_row, remove_column, remove_entry, remove_inherited, set_cell, set_entry, set_fallback_output, set_fallback_result, set_output_cell, set_row_disabled, set_row_result.
Selektory: list('columns'), list('context'), list('entries'), list('references'), list('rows').

Brak osobnego zestawu UE z tego obszaru w aktualnym registry; używaj Lua/asset API. Nie oznacza braku natywnej funkcji UE.
