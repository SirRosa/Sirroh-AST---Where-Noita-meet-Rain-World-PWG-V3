# Dźwięk, MetaSound, SoundCue, WaveTable, dialog
11 domen NeoStack (live), 0 akcji UE (live, dozwolone).

WaveTableBank/MetaSound używają własnych metod uchwytu lub assetu; sprawdź help przed wywołaniem.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### AudioSynesthesia
Lua: audio_synesthesia_nrt.
Metody obiektu/uchwytu: analyze, info, sample.

### MetaSound
Lua: metasound_authoring.
Dodatkowe udokumentowane formy: metasound_authoring():build_layered_source(path, opts); metasound_authoring():build_patch(path, opts); metasound_authoring():build_preset(path, source_path, opts); metasound_authoring():build_source(path, opts); metasound_authoring():info(path); metasound_authoring():render_source(path, opts?); metasound_authoring():render_source_sweep(path, opts).

### WaveTableBank
Dodatkowe udokumentowane formy: WaveTableBank:add("entry", {curve, scalar, duration, custom_keys, ...}); WaveTableBank:configure("bank", {sample_mode, resolution, sample_rate, bipolar}); WaveTableBank:configure("entry", {index, curve, scalar, duration, custom_keys, ...}); WaveTableBank:info(); WaveTableBank:list("entries"); WaveTableBank:refresh(); WaveTableBank:remove("entry", index).

### DialogueVoice
Metody obiektu/uchwytu: info.
Selektory: get('PropertyName'), set('PropertyName').

### DialogueWave
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: add('context'), list('contexts'), remove('context').

### SoundAttenuation
Metody obiektu/uchwytu: info.

### SoundClass
Metody obiektu/uchwytu: add, info, list, remove.
Selektory: get('PropertyName'), set('PropertyName').

### SoundConcurrency
Metody obiektu/uchwytu: configure, info.
Selektory: configure('enable_platform_scaling'), configure('max_count'), configure('platform_max_count'), get('PropertyName'), set('PropertyName').

### SoundCue
Metody obiektu/uchwytu: info, list, runtime_instances.
Selektory: list('bus_sends'), list('concurrency'), list('nodes'), list('pre_effect_bus_sends'), list('submix_sends').

### SoundMix
Metody obiektu/uchwytu: add, configure, info, list, remove.
Selektory: add('effect'), configure('effect'), list('effect'), remove('effect'), set('PropName').

### SoundWave
Metody obiektu/uchwytu: add, info, list, remove.
Selektory: get('PropertyName'), set('PropertyName').

Brak osobnego zestawu UE z tego obszaru w aktualnym registry; używaj Lua/asset API. Nie oznacza braku natywnej funkcji UE.
