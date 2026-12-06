# Materiały, tekstury, Niagara/VFX, RVT
7 domen NeoStack (live), 37 akcji UE (live, dozwolone).

Materiał bazowy ma też operacje grafowe (01-blueprint ReadGraph/GraphOps); lista UE MaterialTools ma dokładne akcje.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### MaterialFunction
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: add('input'), add('output'), list('categories'), list('dependencies'), list('expressions'), list('inputs'), list('outputs'), remove('expression'), remove('input'), remove('output').

### MaterialInstance
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: configure('base_property'), configure('copy_uniform_parameters'), configure('double_vector'), configure('font'), configure('layer_link'), configure('move_layer'), configure('nanite_override'), configure('parameter_collection'), configure('phys_material_map'), configure('runtime_virtual_texture'), configure('scalar'), configure('sparse_volume_texture'), configure('specular_profile'), configure('static_mask'), configure('static_switch'), configure('subsurface_profile'), configure('texture'), configure('texture_collection'), configure('user_scene_texture'), configure('vector'), list('children'), list('layers'), list('parameter_names'), list('parameter_source'), list('parameters'), list('parent_chain').

### MaterialParamCollection
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: add('scalar'), add('vector'), configure('scalar'), configure('vector'), list('all'), list('owned_scalars'), list('owned_vectors'), list('scalars'), list('vectors'), remove('scalar'), remove('vector').

### PhysicalMaterial
Metody obiektu/uchwytu: info.
Selektory: get('PropertyName'), set('PropertyName').

### RuntimeVirtualTexture
Metody obiektu/uchwytu: info.
Selektory: get('PropertyName'), set('PropertyName').

### Texture
Metody obiektu/uchwytu: info, list.
Selektory: list('adjustments'), list('advanced'), list('settings'), set('CompressionSettings'), set('SRGB').

### Niagara
Lua: niagara_dynamic_input_schema, niagara_module_schema.
Metody obiektu/uchwytu: add, add_baker_output, apply_stack_fix, compile, configure, configure_baker, configure_baker_output, configure_event_handler, configure_simulation_stage, create_scratch_pad_script, delete_scratch_pad_script, duplicate_emitter, enable_module, get, get_baker_settings, get_emitter_parent, get_stack_issues, info, is_emitter_synchronized_with_parent, list, list_baker_outputs, list_parameter_definitions, merge_emitter_parent_changes, move_module, remove, remove_baker_output, remove_emitter_parent, rename_emitter, rename_parameter, rename_scratch_pad_script, rename_user_parameter, reorder_emitter, reorder_renderers, reorder_simulation_stages, reparent_emitter, run_validation, runtime_instances, set_user_parameter, subscribe_parameter_definitions, synchronize_parameter_definitions, unsubscribe_parameter_definitions, validate, version.
Selektory: add('assignment_module'), add('parameter'), configure('definition'), configure('emitter'), configure('module'), configure('parameter'), configure('system'), get('emitter'), get('module'), get('renderer'), get('system'), get('user_parameter'), list('parameters'), list('renderer_types'), remove('parameter').

## UE ToolsetRegistry — dokładna lista
**editor_toolset.toolsets.material.MaterialTools** (22)
add_expression, connect_expressions, connect_to_output, create_function, create_material, create_parameter_collection, delete_expression, delete_parameter_group, delete_unused_expressions, disconnect_expressions, disconnect_from_output, get_expression_input_names, get_expression_inputs, get_expression_output_names, get_expressions, get_property_input, get_referencing_materials, layout_expressions, list_expression_classes, list_parameter_groups, recompile, rename_parameter_group.

**editor_toolset.toolsets.material_instance.MaterialInstanceTools** (13)
clear_parameters, create, get_scalar_parameter, get_static_switch_parameter, get_texture_parameter, get_vector_parameter, list_parameters, set_parameter_override, set_parent, set_scalar_parameter, set_static_switch_parameter, set_texture_parameter, set_vector_parameter.

**editor_toolset.toolsets.texture.TextureTools** (2)
get_size, import_file.
