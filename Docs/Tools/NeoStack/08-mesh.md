# Mesh, kolizje, LOD, Nanite, physics asset, ubrania
6 domen NeoStack (live), 38 akcji UE (live, dozwolone).

Kości i sockety również 05-rig (Skeleton). Kolizje i geometria mesh nie zastępują MP fizyki.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### SkeletalMesh
Metody obiektu/uchwytu: add, build, clear_mesh_description, commit_mesh_description, configure, create_physics_asset, get, get_clothing_asset, has_mesh_description, import_lod, info, list, list_properties, modify_mesh_description, regenerate_lods, reimport_all_custom_lods, release_skin_weight_profile_resources, remove, remove_legacy_clothing_sections, rename_morph_target, rename_socket, set, set_num_source_models, strip_lod_geometry.
Selektory: add('clothing_asset'), add('lod'), add('skin_weight_profile'), add('socket'), list('bones'), list('clothing'), list('generated_morph_targets'), list('lods'), list('materials'), list('morph_targets'), list('sections'), list('sockets'), list('vertex_colors'), remove('lod'), remove('socket').
Dodatkowe udokumentowane formy: open_asset(path):add(type, params); open_asset(path):build(opts?); open_asset(path):clear_mesh_description(lod?); open_asset(path):commit_mesh_description(lod, opts?); open_asset(path):configure(type, id, params); open_asset(path):create_physics_asset(params?); open_asset(path):get_clothing_asset(index_or_name); open_asset(path):has_mesh_description(lod); open_asset(path):import_lod(lod_index, source_filename); open_asset(path):info(); open_asset(path):list(type, opts?); open_asset(path):modify_mesh_description(lod, always_dirty?=true); open_asset(path):regenerate_lods(params?); open_asset(path):reimport_all_custom_lods(); open_asset(path):release_skin_weight_profile_resources(opts?); open_asset(path):remove(type, id); open_asset(path):remove_legacy_clothing_sections(); open_asset(path):rename_morph_target(old_name, new_name); open_asset(path):rename_socket(old_name, new_name); open_asset(path):set_num_source_models(count); open_asset(path):strip_lod_geometry(lod_index, texture_mask_path, threshold).

### StaticMesh
Metody obiektu/uchwytu: add, build, configure, info, list, nanite_runtime, remove.
Selektory: add('collision'), add('lod'), add('socket'), configure('collision'), configure('lightmap'), configure('lod'), configure('lod_group'), configure('material'), configure('min_lod'), configure('nanite'), configure('physics'), configure('socket'), list('collision'), list('lods'), list('materials'), list('nanite'), list('sockets'), remove('collision'), remove('lod'), remove('material'), remove('socket').

### PhysicsAsset
Metody obiektu/uchwytu: add, configure, disable_collision, enable_collision, find_constraints, generate, get_bodies_below, info, is_collision_enabled, list, remove, set_physics_type, weld.
Selektory: add('body'), add('constraint'), add('shape'), configure('body'), configure('constraint'), configure('constraint_profile'), configure('shape'), list('bodies'), list('body_profiles'), list('constraint_profiles'), list('constraints'), list('shapes'), remove('body'), remove('constraint'), remove('shape').

### ClothingFitting
Lua: body_get_measurements, body_set_measurements, clothing_bind, clothing_configure, clothing_create, clothing_get_sim_mesh_info, clothing_get_vertices, clothing_get_weight_map, clothing_invalidate_cache, clothing_list_assets, clothing_list_bindings, clothing_rebuild_lod_transition, clothing_refresh_bones, clothing_remove, clothing_set_physics_asset, clothing_set_weight_map, clothing_unbind, outfit_find_closest_size, outfit_get_measurements, outfit_get_pieces, outfit_list_body_sizes, outfit_list_guids.

### Mutable
Lua: mutable_compile, mutable_instance, mutable_job_cancel, mutable_job_status, mutable_jobs, mutable_new, mutable_release, mutable_support.
Metody obiektu/uchwytu: bake, clone, compile, configure, create_instance, get_parameter, help, info, is_compiled, list, randomize, release, reset_defaults, save_as, set_parameter, set_parameters, set_state, skeletal_mesh, update.
Selektory: configure('settings'), list('parameters').
Dodatkowe udokumentowane formy: co:configure('settings', {key=value, ...}); inst:list('parameters', opts?).

### CustomizableObjectInstance
Metody obiektu/uchwytu: bake, clone, get_parameter, help, info, list, randomize, release, reset_defaults, save_as, set_parameter, set_parameters, set_state, skeletal_mesh, update.

## UE ToolsetRegistry — dokładna lista
**editor_toolset.toolsets.skeletal_mesh.SkeletalMeshTools** (22)
add_socket, assign_physics_asset, get_bone_children, get_bone_names, get_bone_parent, get_bounds, get_lod_count, get_material, get_material_slots, get_morph_target_names, get_physics_asset, get_section_count, get_skeleton, get_socket_bone, get_socket_names, get_socket_transform, get_vertex_count, import_file, remove_socket, rename_socket, set_material, set_socket_transform.

**editor_toolset.toolsets.static_mesh.StaticMeshTools** (16)
generate_convex_collisions, generate_lods, get_bounds, get_lod_count, get_lod_thresholds, get_material, get_material_slots, get_triangle_count, get_vertex_count, import_file, is_nanite_enabled, remove_collisions, remove_lods, set_lod_thresholds, set_material, set_nanite_enabled.
