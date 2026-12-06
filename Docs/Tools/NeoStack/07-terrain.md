# Terrain, landscape, PCG, geometria, fracture, woda, foliage, Paper2D
10 domen NeoStack (live), 0 akcji UE (live, dozwolone).

Landscape sculpt/paint/heightmap: 06-world LevelDesign. Własne pole terenu i replikację PWG implementuj natywnie w C++; NeoStack służy assetom i inspekcji.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### GeometryScripting
Lua: convert_to_skeletal_mesh, geometry_boolean, geometry_create, geometry_materials, geometry_normals, geometry_plane_cut, geometry_query, geometry_remesh, geometry_repair, geometry_simplify, geometry_smooth, geometry_subdivide, geometry_transform, geometry_uvs.

### ChaosFracture
Lua: fracture_append_static_mesh, fracture_brick, fracture_cluster, fracture_color, fracture_delete, fracture_flatten, fracture_info, fracture_merge, fracture_plane, fracture_set_initial_state, fracture_slice, fracture_uniform, fracture_visibility, fracture_voronoi.

### Dataflow
Lua: dataflow_add_node, dataflow_can_connect, dataflow_connect, dataflow_disconnect, dataflow_evaluate_terminal, dataflow_get_graph, dataflow_get_node_info, dataflow_get_property, dataflow_list_node_types, dataflow_regenerate, dataflow_remove_node, dataflow_rename_node, dataflow_set_active, dataflow_set_frozen, dataflow_set_property.

### PCG
Lua: open_asset, pcg_generation_cancel, pcg_generation_jobs, pcg_generation_status, pcg_interops_support.
Metody obiektu/uchwytu: add, configure, generate, generate_report, generate_standalone, info, list, remove.

### PCGInterops
Lua: open_asset, pcg_interops_support.

### Water
Lua: water_add_exclusion_volume, water_add_pontoon, water_baked_sim_normal, water_baked_sim_query, water_body_add_island, water_body_list_islands, water_body_remove_island, water_configure_body, water_create_island, water_create_zone, water_find_spline_key, water_get_body, water_get_buoyancy, water_get_island, water_get_zone, water_info_sample, water_is_in_exclusion, water_island_configure, water_list_bodies, water_list_buoyancy, water_list_exclusion_volumes, water_list_islands, water_list_zones, water_ocean_fill_zone, water_ocean_get_height, water_ocean_get_total_height, water_ocean_set_flood, water_query_surface, water_remove_body, water_remove_exclusion_volume, water_remove_island, water_remove_pontoon, water_river_add_point, water_river_at_key, water_river_get_points, water_river_set_at_key, water_river_set_point, water_river_set_transition_material, water_set_brush_effects, water_set_buoyancy, water_set_landscape, water_set_landscape_painting, water_set_material, water_set_mesh_override, water_set_nav_area, water_set_underwater_post_process, water_set_waves, water_set_zone_override, water_spawn, water_subsystem_info, water_subsystem_set_wave_time, water_terrain_get_info, water_terrain_list, water_zone_configure, water_zone_rebuild, water_zone_set_extent, water_zone_set_far_mesh_material, water_zone_set_resolution.

### LandscapeGrassType
Metody obiektu/uchwytu: add, configure, info, list, remove.

### FoliageType
Metody obiektu/uchwytu: add, configure, info, list, remove.

### PaperSprite
Lua: auto_flipbooks, open_asset, slice_sprite_sheet.
Metody obiektu/uchwytu: add, build_geometry_from_contours, clear_geometry, condition_geometry, configure, contains_physics_tri_mesh_data, contains_sprite, convert_pivot_to_texture, convert_texture_to_pivot, convert_texture_to_world, convert_world_delta_to_texture, convert_world_to_texture, create_polygon_from_bounding_box, does_socket_exist, extract_region, find_contours, find_socket, find_texture_bounds, get_baked_additional_textures, get_baked_texture, get_material, get_physics_tri_mesh_data, get_pivot_to_world, get_raw_pivot_position, get_render_bounds, get_sprite_at_frame, get_sprite_at_time, info, initialize, invalidate_cached_data, list, need_rescale, query_sockets, rebuild, rebuild_collision, rebuild_render, remove, rescale, set_pivot_mode, set_rotated, set_trim, triangulate_geometry.
Selektory: add('collision_shape'), add('frame'), add('rule'), add('socket'), configure('frame'), configure('rule'), configure('socket'), get('PropertyName'), list('collision_shapes'), list('frames'), list('render_shapes'), list('rules'), list('slots'), list('sockets'), list('textures'), remove('collision_shape'), remove('frame'), remove('rule'), remove('socket'), set('AtlasDescription'), set('CollisionSource'), set('CollisionThickness'), set('CompressionSettings'), set('DefaultMaterial'), set('Filter'), set('FramesPerSecond'), set('InteriorFill'), set('MaxHeight'), set('MaxWidth'), set('MipCount'), set('Padding'), set('PaddingType'), set('PivotMode'), set('PixelsPerUnrealUnit'), set('PropertyName'), set('SourceDimension'), set('SourceTexture'), set('SourceUV'), set('SpriteCollisionDomain'), set('bRebuildAtlas').

### PaperTileMap
Metody obiektu/uchwytu: add, configure, fill_tiles, get_local_to_tile_parameters, get_render_bounds, get_tile, get_tile_center, get_tile_coordinates, get_tile_polygon, get_tile_position, get_tile_to_local_parameters, get_tile_uv, info, list, rebuild_collision, remove, reorder_layer, resize, set_tile, tile_uv_from_xy, tile_xy_from_uv, uses_tile_set.
Selektory: add('layer'), add('terrain'), add('tile_collision'), configure('layer'), configure('tile'), get('PropertyName'), list('layers'), list('terrains'), list('tile_collision'), list('tiles'), remove('layer'), remove('terrain'), remove('tile_collision'), set('BackgroundColor'), set('BorderMargin'), set('CollisionThickness'), set('DrawingOffset'), set('HexSideLength'), set('MapHeight'), set('MapWidth'), set('Material'), set('PerTileSpacing'), set('PixelsPerUnrealUnit'), set('ProjectionMode'), set('SeparationPerLayer'), set('SeparationPerTileX'), set('SeparationPerTileY'), set('SpriteCollisionDomain'), set('TileHeight'), set('TileSheet'), set('TileSize'), set('TileWidth').

Brak osobnego zestawu UE z tego obszaru w aktualnym registry; używaj Lua/asset API. Nie oznacza braku natywnej funkcji UE.
