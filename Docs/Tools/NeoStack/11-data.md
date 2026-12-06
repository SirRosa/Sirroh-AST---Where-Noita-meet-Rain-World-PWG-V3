# DataTable, curve, struktury, enum, lokalizacja
4 domen NeoStack (live), 28 akcji UE (live, dozwolone).

DataRegistry patrz 10-gameplay. Dla assetów bazowych patrz 02-assets.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### Curve
Metody obiektu/uchwytu: add, bake, configure, configure_key, evaluate, export_json, import_csv, import_json, info, list, remove, reset_all, scale_keys, set_keys, shift_keys.
Selektory: add('key'), add('row'), configure('import_csv'), configure('import_json'), configure('mode'), configure('rename_row'), configure('row'), list('csv'), list('json'), list('keys'), list('rows'), remove('all_keys'), remove('all_rows'), remove('key'), remove('redundant_keys'), remove('row').

### CurveTable
Metody obiektu/uchwytu: add, configure, evaluate, info, list, remove.
Selektory: add('key'), add('row'), configure('import_csv'), configure('import_json'), configure('mode'), configure('rename_row'), configure('row'), list('csv'), list('json'), list('keys'), list('rows'), remove('all_rows'), remove('key'), remove('row').

### DataStructure
Metody obiektu/uchwytu: add, configure, export_json, import_json, info, list, remove.
Selektory: add('entry'), add('field'), add('row'), add('value'), configure('bitflags'), configure('entry'), configure('field'), configure('namespace'), configure('row'), configure('struct'), configure('value'), list('entries'), list('fields'), list('rows'), list('values'), remove('entry'), remove('field'), remove('row'), remove('value').

### Localization
Lua: loc_add_culture, loc_compile, loc_export_po, loc_gather, loc_get_culture, loc_get_file_paths, loc_get_target, loc_import_po, loc_list_cultures, loc_list_targets, loc_preview, loc_refresh, loc_remove_culture, loc_set_culture, loc_word_count, stringtable_clear, stringtable_create, stringtable_export_csv, stringtable_get, stringtable_get_metadata, stringtable_import_csv, stringtable_list, stringtable_remove_entry, stringtable_remove_metadata, stringtable_set_entry, stringtable_set_metadata, stringtable_set_namespace.

## UE ToolsetRegistry — dokładna lista
**editor_toolset.toolsets.curve_table.CurveTableTools** (9)
add_key, add_row, create, get_keys, import_file, list_rows, remove_row, rename_row, set_keys.

**editor_toolset.toolsets.data_asset.DataAssetTools** (1)
create.

**editor_toolset.toolsets.data_table.DataTableTools** (10)
add_rows, create, get_rows, get_schema, import_file, list_rows, remove_rows, rename_rows, search_row_structs, set_rows.

**editor_toolset.toolsets.string_table.StringTableTools** (8)
create, get_entry, get_namespace, get_table_id, import_file, list_keys, remove_entry, set_entry.
