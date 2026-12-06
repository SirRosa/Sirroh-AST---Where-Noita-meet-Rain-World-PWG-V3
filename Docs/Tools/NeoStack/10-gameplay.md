# GAS, efekty, AI, StateTree, Behavior Tree, EQS, SmartObjects
7 domen NeoStack (live), 0 akcji UE (live, dozwolone).

Dla replikacji/RPC patrz 01-blueprint; natywny C++/MP nie zastępuj edycją assetu.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### GameplayAbility
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: add('trigger'), configure('cooldown'), configure('cost'), configure('policy'), configure('tags'), list('tags'), list('triggers'), remove('trigger').
Dodatkowe udokumentowane formy: open_asset(path):add("trigger", {tag, type}); open_asset(path):configure("cost"|"cooldown", params); open_asset(path):configure("policy", params); open_asset(path):configure("tags", params); open_asset(path):info(); open_asset(path):list(type?); open_asset(path):remove("trigger", index).

### GameplayEffect
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: add('component'), add('cue'), add('execution'), add('modifier'), add('tag'), configure('component'), configure('cues'), configure('duration'), configure('modifier'), configure('stacking'), list('components'), list('cues'), list('executions'), list('modifiers'), remove('component'), remove('cue'), remove('execution'), remove('modifier'), remove('tag').

### StateTree
Lua: register_gameplay_tag.
Metody obiektu/uchwytu: add, compile, configure, info, list, move_state, register_gameplay_tag, remove, set_properties, set_schema.
Selektory: add('binding'), add('condition'), add('consideration'), add('evaluator'), add('global_task'), add('property_function'), add('state'), add('task'), add('transition'), add('transition_condition').
Dodatkowe udokumentowane formy: open_asset("/Game/.."):add(type, params); open_asset("/Game/.."):compile(); open_asset("/Game/.."):configure(type, params); open_asset("/Game/.."):info(); open_asset("/Game/.."):list(type, opts?); open_asset("/Game/.."):move_state({name=..,parent=..,index=..}); open_asset("/Game/.."):remove(type, id); open_asset("/Game/.."):set_properties({state=..,node_type=..,index=..,properties={..}}); open_asset("/Game/.."):set_schema(class_name).

### SmartObject
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: add('behavior_definition'), add('precondition'), add('slot'), add('tag_precondition'), configure('behavior_definition'), configure('definition'), configure('precondition'), configure('slot'), list('behavior_definitions'), list('precondition_types'), list('preconditions'), list('slots'), list('user_tag_filter'), remove('behavior_definition'), remove('precondition'), remove('slot').

### BehaviorTree
Metody obiektu/uchwytu: add, configure, info, list, remove, reorder_children.
Selektory: add('composite'), add('decorator'), add('key'), add('service'), add('task'), configure('blackboard'), configure('decorator'), configure('key'), configure('node'), list('composite_types'), list('decorator_types'), list('keys'), list('nodes'), list('service_types'), list('task_types'), remove('decorator'), remove('key'), remove('node'), remove('service').

### EQS
Metody obiektu/uchwytu: add, configure, duplicate, info, list, remove, reorder, run.
Selektory: add('option'), add('test'), configure('generator'), configure('option'), configure('test'), list('contexts'), list('generators'), list('options'), list('params'), list('test_types'), list('tests'), remove('option'), remove('test').

### DataRegistry
Metody obiektu/uchwytu: add, configure, get, info, list, register, remove, unregister.
Dodatkowe udokumentowane formy: DataRegistry:add("source", {type="DataTable"|"CurveTable", source_table="/Game/...", precache_table=true, cached_table_keep_seconds=-1}); DataRegistry:configure("registry", {...}); DataRegistry:get("item", "RowName"); DataRegistry:list("sources"|"items"); DataRegistry:register("asset", {asset="/Game/...", priority=10}); DataRegistry:unregister("asset", "/Game/...") / unregister("priority", 10).

Brak osobnego zestawu UE z tego obszaru w aktualnym registry; używaj Lua/asset API. Nie oznacza braku natywnej funkcji UE.
