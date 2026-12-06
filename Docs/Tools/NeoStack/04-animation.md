# AnimBP, animacje, montage, blend, PoseSearch, Sequencer
7 domen NeoStack (live), 0 akcji UE (live, dozwolone).

AnimBP: również 01-blueprint. PoseSearch i Sequencer: typy assetów / uchwyty mogą się różnić.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### AnimComposite
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: add('segment'), list('referenced_assets'), list('segments').

### AnimMontage
Metody obiektu/uchwytu: add, configure, info, link_sections, list, remove.
Selektory: add('notify'), add('section'), add('segment'), add('slot'), configure('montage'), configure('notify'), configure('section'), configure('segment'), list('notifies'), list('sections'), list('segments'), list('slots'), remove('notify'), remove('section'), remove('segment'), remove('slot').

### AnimSequence
Metody obiektu/uchwytu: add, cleanup_bone_tracks, configure, duplicate_curve, info, list, remove, rename_curve, resize, scale_curve, set_bone_keys, set_curve_color, set_curve_keys, set_frame_rate, set_num_frames, set_transform_curve_keys, update_bone_keys.
Selektory: add('attribute'), add('bone_track'), add('curve'), add('curve_key'), add('notify'), add('sync_marker'), configure('curve'), configure('notify'), configure('sync_marker'), list('attributes'), list('bone_tracks'), list('curves'), list('notifies'), list('sync_markers'), remove('all_attributes'), remove('attribute'), remove('bone_attributes'), remove('bone_track'), remove('curve'), remove('curve_key'), remove('notify'), remove('sync_marker'), set('PropertyName').

### BlendSpace
Metody obiektu/uchwytu: add, configure, duplicate_sample, evaluate, info, list, remove.
Selektory: add('per_bone_override'), add('sample'), configure('axis'), configure('axis_scale'), configure('blend_profile'), configure('interpolation'), configure('notify_mode'), configure('per_bone_mode'), configure('per_bone_override'), configure('sample'), configure('settings'), configure('weight_speed'), list('axes'), list('grid'), list('per_bone_overrides'), list('samples'), list('settings'), list('triangulation'), remove('per_bone_override'), remove('sample').

### PoseAsset
Metody obiektu/uchwytu: add, configure, evaluate_curve_only, info, list, remove.
Selektory: add('pose'), configure('additive'), configure('base_pose'), configure('pose'), configure('retarget_source'), configure('retarget_source_asset'), configure('source_animation'), list('curves'), list('poses'), list('tracks'), list('transforms'), remove('curve'), remove('pose').

### PoseSearch
Lua: pose_search_column_bind_output, pose_search_column_info, pose_search_column_set_database, pose_search_column_supported.
Metody obiektu/uchwytu: add, configure, info, list, rebuild_index, remove.
Selektory: add('animation'), add('channel'), add('database'), add('default_channels'), add('skeleton'), add('tag'), configure('animation'), configure('channel'), list('animations'), list('channels'), list('databases'), list('skeletons'), list('tags'), remove('animation'), remove('channel'), remove('database'), remove('skeleton'), remove('tag').

### Sequencer
Metody obiektu/uchwytu: add, add_subsequence, analyze_camera_cuts, configure, configure_section, execute_shot_plan, find_marked_frame, find_next_marked_frame, get_director_blueprint, info, list, metadata, remove, set_director_blueprint, set_playback_range, set_transforms.
Selektory: add('binding'), add('binding_tag'), add('folder'), add('keyframe'), add('marked_frame'), add('node_group'), add('section'), add('section_group'), add('track'), configure('binding'), configure('folder'), configure('marked_frame'), configure('marked_frames'), configure('node_group'), configure('sequence'), configure('track'), list('binding_tags'), list('bindings'), list('channels'), list('folders'), list('keyframes'), list('marked_frames'), list('node_groups'), list('properties'), list('section_groups'), list('track_types'), remove('binding'), remove('binding_tag'), remove('folder'), remove('keyframe'), remove('marked_frame'), remove('marked_frames'), remove('node_group'), remove('section'), remove('section_group'), remove('track').
Dodatkowe udokumentowane formy: open_asset(path):add(type, params); open_asset(path):add_subsequence(params); open_asset(path):analyze_camera_cuts(); open_asset(path):configure(type, id_or_params, params?); open_asset(path):configure_section(params); open_asset(path):execute_shot_plan(params); open_asset(path):find_marked_frame(params); open_asset(path):find_next_marked_frame(params); open_asset(path):get_director_blueprint(); open_asset(path):info(); open_asset(path):list(type, params?); open_asset(path):metadata(verb, params?); open_asset(path):remove(type, id); open_asset(path):set_director_blueprint(); open_asset(path):set_playback_range(start, end); open_asset(path):set_transforms(params).

Brak osobnego zestawu UE z tego obszaru w aktualnym registry; używaj Lua/asset API. Nie oznacza braku natywnej funkcji UE.
