# Blueprint, graf, węzły, piny, zmienne, RPC, komponenty BP
10 domen NeoStack (live), 53 akcji UE (live, dozwolone).

Najpierw read_graph/find_nodes; istniejące node GUID + raw pin name. Po zmianie compile/readback/save tylko przydzielony asset. AnimBP/RIG: dodatkowo 04/05.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### Blueprint
Metody obiektu/uchwytu: add_anim_layer, add_comment, add_component, add_custom_event, add_event_dispatcher, add_event_graph, add_exec_pin, add_function, add_interface, add_linked_anim_layer, add_macro, add_node, add_parent_call, add_state, add_state_machine, add_timeline, add_timeline_track, add_transition, add_variable, align_nodes, bind_event, break_connection, compile, connect, delete_node, disconnect, disconnect_from, duplicate_component, find_nodes, get, get_pin, help, info, list_events, list_function_name_array_outputs, list_properties, move_node, override_function, recombine_pin, refresh, remove, remove_custom_event, remove_event_dispatcher, remove_exec_pin, remove_interface, remove_variable, remove_widget, rename, rename_component, rename_variable, reparent, reparent_component, replace_widget, reset_pin, save, set, set_function_name_array_outputs, set_node_comment, set_pin, set_property, set_root_component, split_pin, unbind_event, wrap_widgets.
Metody grafu (np. connect) mogą należeć do uchwytu grafu; a:help() rozstrzyga odbiorcę.

### AddNode
Lua: add_node, auto_place_nodes.

### AddVariable
Lua: add_variable, change_variable_type, is_variable_used, move_variable, remove_local_variable, rename_local_variable.

### Connect
Lua: connect, disconnect, disconnect_all.

### DeleteNode
Lua: delete_node.

### FindNodes
Lua: find_nodes.

### GraphOps
Lua: add_exec_pin, add_reroute_node, clear_breakpoint, convert_pin_type, delete_nodes, disconnect_from, distribute_nodes, duplicate_nodes, layout_nodes, move_node, promote_pin_to_local_variable, promote_pin_to_variable, recombine_pin, remove_exec_pin, set_breakpoint, set_node_comment, set_node_enabled, split_pin, toggle_breakpoint.

### ReadGraph
Lua: read_graph.

### SetNodeProperty
Lua: get_node_property, list_node_properties, set_node_properties, set_node_property.

### SetPin
Lua: get_pin, reset_pin, set_pin.

## UE ToolsetRegistry — dokładna lista
**editor_toolset.toolsets.blueprint.BlueprintTools** (53)
add_component_bound_event, add_event, add_event_dispatcher, add_function_graph, add_function_param, add_node_pin, add_object_function_param, add_object_variable, add_struct_function_param, add_struct_variable, add_variable, arrange_nodes, break_pins, compile_blueprint, connect_pins, create, create_node, delete_node, find_node_categories, find_node_types, find_nodes, get_connected_subgraph, get_create_event_function, get_default_object, get_graph, get_graph_dsl_docs, get_node_infos, get_node_type_pins, get_parent, get_pin_value, get_variable_category, get_variable_replication, list_compatible_event_functions, list_component_events, list_event_dispatchers, list_events, list_functions, list_graphs, list_variables, read_graph_dsl, remove_function_graph, remove_function_param, remove_node_pin, remove_variable, retarget_node_class, set_create_event_function, set_node_position, set_parent, set_pin_value, set_variable_category, set_variable_instance_editable, set_variable_replication, write_graph_dsl.
