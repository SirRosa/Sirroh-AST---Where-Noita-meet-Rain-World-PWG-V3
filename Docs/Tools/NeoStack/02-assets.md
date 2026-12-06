# Asset Registry, wyszukiwanie, import, zależności, zapis assetów
5 domen NeoStack (live), 21 akcji UE (live, dozwolone).

Preferuj celowany find_assets i get_dependencies/get_referencers. Nie traktuj limitowanego wyniku jako kompletnego rejestru.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### Explore
Lua: asset_exists, delete_asset, duplicate_asset, find_assets, find_blueprints, get_dependencies, get_referencers, get_sub_paths, list_files, rename_asset.

### OpenAsset
Lua: open_asset, open_editor.
Metody obiektu/uchwytu: add_object, add_user_data, array_add, array_count, array_remove, clear_object, configure_at, get, get_object, get_user_data, help, info, list_object_classes, list_object_slots, list_properties, list_user_data, map_count, map_get, map_keys, map_remove, map_set, property_meta, remove_object, remove_user_data, save, set, set_add, set_count, set_object, set_remove, set_values.
Metody wspólne assetów: a=open_asset(path); a:help()/a:info().

### CreateAsset
Lua: create_asset, list_asset_types.

### AssetCollections
Lua: add_to_collection, collection_contains, collection_info, create_collection, create_unique_collection_name, delete_collection, empty_collection, get_assets_in_collection, get_child_collections, get_classes_in_collection, get_collections_containing, get_dynamic_query, get_parent_collection, get_root_collections, is_collection_read_only, is_valid_collection_name, is_valid_parent_collection, list_collections, remove_from_collection, rename_collection, reparent_collection, save_collection, set_collection_color, set_dynamic_query, update_collection.

### AssetImport
Lua: can_import, can_reimport, can_translate_with_payload_interface, export_asset, get_import_data, get_supported_asset_type_formats, get_supported_formats, get_supported_formats_for_object, import_asset, import_assets, import_audio, import_mesh, import_scene, import_skeletal_mesh, import_texture, import_with_options, interchange_plan_import, reimport_asset, reimport_assets, resolve_import_filename, sanitize_import_filename, update_reimport_path.

## UE ToolsetRegistry — dokładna lista
**editor_toolset.toolsets.asset.AssetTools** (21)
can_edit_asset, create_folder, delete, duplicate, exists, find_assets, get_asset_class, get_asset_tags, get_dependencies, get_metadata_tags, get_plugin_content_paths, get_referencers, is_checked_out, is_dirty, list_folders, load_asset, move, read_file, save_assets, update_metadata_tags, write_file.
