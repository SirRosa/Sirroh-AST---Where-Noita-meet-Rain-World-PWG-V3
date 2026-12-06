# Mapy, level, aktorzy, komponenty, streaming, HLOD, navmesh
6 domen NeoStack (live), 41 akcji UE (live, dozwolone).

Landscape/sculpt/paint, heightmap, weightmap, spline/volume oraz world partition są także w LevelDesign; dla geometrii/PCG patrz 07-terrain.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### ActorMerging
Lua: bake_materials, create_proxy_mesh, merge_actors, merge_to_instances.

### LevelDesign
Lua: add_actor_to_layer, add_component, add_streaming_level, build_lightmaps, configure_component, convert_actors, copy_actors_to_level, create_layer, create_level, create_streaming_level, delete_layer, deselect_all, duplicate_actor, duplicate_actors, get_actor_properties, get_actor_property, get_actors_in_layer, get_component_properties, get_selected_actors, group_actors, import_heightmap, import_weightmap, list_actor_components, list_layers, list_streaming_levels, load_level, move_actors_to_level, open_level, remove_actor_from_layer, remove_component, remove_streaming_level, save_all_levels, save_level_as, select_actor, select_actor_children, select_all_actors, set_actor_property, set_current_level, set_streaming_level, set_streaming_level_class, tick_component, ungroup_actors.
Metody obiektu/uchwytu: add, auto_paint, configure, create_landscape_layer, delete_landscape_layer, edit_layer, get_heightmap, get_weightmap, help, hlod, import_heightmap, import_weightmap, info, list, map_check, navigate, paint, partition, remove, save, scatter, sculpt, serialize.
Dodatkowe udokumentowane formy: level:add("spline", params); level:add("spline_meshes", params); level:add("volume", params); level:list("splines", filter?).
Operacje landscape są także tutaj; zobacz help('LevelDesign'), a nie tylko listę terrain.

### LevelInstance
Lua: li_break, li_can_commit, li_can_edit, li_commit, li_create, li_current_edit, li_discard, li_edit, li_get, li_has_dirty_children, li_has_parent_edit, li_is_dirty, li_is_editing, li_list, li_list_actors, li_list_children, li_load, li_move_actors, li_set_current, li_set_hidden, li_set_runtime_behavior, li_set_world_asset, li_unload, pla_create_blueprint, pla_pack.

### HLOD
Lua: hlod_build, hlod_check_hash, hlod_configure_layer, hlod_configure_runtime_partition, hlod_export, hlod_get_layers, hlod_get_runtime_partitions, hlod_get_source_actors, hlod_get_stats, hlod_legacy_build, hlod_legacy_build_lod_actor, hlod_legacy_build_meshes, hlod_legacy_clear, hlod_legacy_clear_preview, hlod_legacy_delete_empty_packages, hlod_legacy_needs_build, hlod_legacy_preview_build, hlod_legacy_save_meshes, hlod_list_actors, hlod_list_lod_actors, hlod_set_actor_field, hlod_write_stats.

### NavMesh
Lua: navmesh_build, navmesh_cancel_build, navmesh_find_path, navmesh_get_area_cost, navmesh_get_config, navmesh_get_path_cost, navmesh_info, navmesh_is_point_navigable, navmesh_list_areas, navmesh_list_bounds, navmesh_list_links, navmesh_list_modifiers, navmesh_project_point, navmesh_random_point, navmesh_raycast, navmesh_rebuild_all, navmesh_runtime_snapshot, navmesh_set_area_cost, navmesh_set_config, navmesh_test_path.

### PaperLevelActor
Lua: grouped_sprite_add, grouped_sprite_clear, grouped_sprite_count, grouped_sprite_info, grouped_sprite_remove, grouped_sprite_update, paper2d_actor_configure.

## UE ToolsetRegistry — dokładna lista
**editor_toolset.toolsets.actor.ActorTools** (17)
add_component, add_tag, get_actor_bounds, get_actor_transform, get_component_actor, get_components, get_label, get_parent_component, get_root_component, get_tags, has_tag, look_at, remove_component, remove_tag, set_actor_transform, set_label, set_parent_component.

**editor_toolset.toolsets.primitive.PrimitiveTools** (4)
add_cone, add_cube, add_cylinder, add_sphere.

**editor_toolset.toolsets.scene.SceneTools** (20)
add_to_scene_from_asset, add_to_scene_from_class, can_edit, commit_level_instance, create_level_instance, delete_folder, edit_level_instance, find_actors, get_actors_in_folder, get_collision_channels, get_current_level, get_folders, is_checked_out, load_level, merge_actors, remove_from_scene, rename_folder, save_actor, set_actor_folder, trace_world.
