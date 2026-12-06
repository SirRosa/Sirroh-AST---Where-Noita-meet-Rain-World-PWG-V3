# Testy UE, PIE, replay, wydajność, logi, screenshot
11 domen NeoStack (live), 25 akcji UE (live, dozwolone).

PIE i narzędzia UI nie są zamiennikiem niezależnych procesów SP/MP. Respektuj AGENTS, bez automatyzacji gameplay przez pulpit.

**LUA:** wyszukaj nazwę funkcji poniżej. Sygnaturę globalną sprawdź przez help('Domena'), metodę obiektu przez a:help() dla właściwego assetu/uchwytu. Lista nazw z bindingów to statyczny indeks, nie test każdej funkcji; ukryte/warunkowe metody nie muszą istnieć na każdym assetcie.
**UE:** pełna nazwa = prefiks.tool_name. Wszystkie wymienione dozwolone w PWG; schemat z ue_toolsets describe (toolset_name).
Instrukcja transportu: [START.md](START.md).

### AutomationTesting
Lua: test_clear_reports, test_exclude, test_export_report, test_find, test_get_enabled, test_get_report_path, test_get_results, test_get_settings, test_get_summary, test_is_excluded, test_is_running, test_list, test_list_excludes, test_run, test_set_dev_dir, test_set_flags, test_set_settings, test_stop, test_unexclude.

### Playtest
Lua: playtest_add_client, playtest_assert, playtest_assert_log_contains, playtest_assert_screenshot_changed, playtest_axis, playtest_click, playtest_console, playtest_key, playtest_log_contains, playtest_log_marker, playtest_observe, playtest_preflight, playtest_read_state, playtest_record_burst, playtest_record_forget, playtest_record_mark, playtest_record_review, playtest_record_start, playtest_record_status, playtest_record_stop, playtest_screenshot_marker, playtest_start, playtest_status, playtest_stop, playtest_survey, playtest_text, playtest_time, playtest_track_forget, playtest_track_join, playtest_track_start, playtest_track_status, playtest_track_stop, playtest_track_summary, playtest_ui, playtest_ui_snapshot, playtest_wait, playtest_wait_for_pie, playtest_wait_frames, playtest_wait_until, playtest_write_state.

### PlaytestRecording
Lua: playtest_record_burst, playtest_record_forget, playtest_record_mark, playtest_record_review, playtest_record_start, playtest_record_status, playtest_record_stop.

### PlaytestSurvey
Lua: playtest_survey.

### PlaytestTrack
Lua: playtest_track_forget, playtest_track_join, playtest_track_start, playtest_track_status, playtest_track_stop, playtest_track_summary.

### PlaytestUI
Lua: playtest_ui, playtest_ui_snapshot.

### Replay
Lua: replay_copy, replay_delete, replay_exists, replay_get_checkpoints, replay_get_default_path, replay_get_duration, replay_get_events, replay_get_extension, replay_get_size, replay_goto_time, replay_info, replay_keep, replay_list, replay_pause, replay_pause_recording, replay_play, replay_rename, replay_request_checkpoint, replay_resume, replay_resume_recording, replay_search, replay_set_friendly_name, replay_set_speed, replay_start_recording, replay_status, replay_stop, replay_stop_recording, replay_validate.

### ReplaySystem
Lua: replay_copy, replay_delete, replay_exists, replay_get_checkpoints, replay_get_default_path, replay_get_duration, replay_get_events, replay_get_extension, replay_get_size, replay_info, replay_keep, replay_list, replay_rename, replay_search, replay_set_friendly_name, replay_validate.

### Profile
Lua: profile.

### ReadLog
Lua: read_log.

### Screenshot
Lua: screenshot.

## UE ToolsetRegistry — dokładna lista
**EditorToolset.EditorAppToolset** (21)
CaptureAssetImage, CaptureEditorImage, CaptureViewport, FocusOnActors, GetCameraTransform, GetContentBrowserPath, GetOpenAssets, GetSelectedActors, GetSelectedAssets, GetVisibleActors, IsPIERunning, OpenEditorForAsset, ScreenCoordsToWorld, SearchCVars, SelectActors, SelectAssets, SetCameraTransform, SetContentBrowserPath, StartPIE, StopPIE, WorldPosToScreenCoords.

**EditorToolset.LogsToolset** (4)
GetLogCategories, GetLogEntries, GetVerbosity, SetVerbosity.
