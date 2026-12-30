@echo off
rem Runs our program straight into the game for %1 seconds of game time (default 40),
rem log in host_run.log. Optional: %2 = speed (fast-forward, e.g. 4), %3 = game seconds
rem to screenshot at, comma-separated (snap.ps1 -Log takes them).
set SECS=%~1
if "%SECS%"=="" set SECS=40
set CONKER_NO_CONTROLLER=1
set CONKER_PROBE=1
if not exist C:\ConkerRecompWin\show_window.flag set CONKER_TEST_HIDDEN=1
if exist C:\ConkerRecompWin\log_window.txt set /p CONKER_LOG_WINDOW=<C:\ConkerRecompWin\log_window.txt
if exist C:\ConkerRecompWin\fblog.flag set CONKER_RT64_FBLOG=1
if exist C:\ConkerRecompWin\texdump.flag set RT64_DUMP_TEXTURES=C:\ConkerRecompWin\texdump
if exist C:\ConkerRecompWin\rdramdump.flag set CONKER_RDRAM_DUMP=1
if exist C:\ConkerRecompWin\test_crosshair.flag set CONKER_TEST_CROSSHAIR=1
if exist C:\ConkerRecompWin\cam_trace.flag set CONKER_CAM_TRACE=1
if exist C:\ConkerRecompWin\cam_nozoom.flag set CONKER_CAM_NOZOOM=1
if exist C:\ConkerRecompWin\grab_debug.flag set CONKER_GRAB_DEBUG=1
if exist C:\ConkerRecompWin\grab_jump.flag set CONKER_TEST_GRAB_JUMP=1
if exist C:\ConkerRecompWin\swim_debug.flag set CONKER_SWIM_DEBUG=1
if exist C:\ConkerRecompWin\prompt_debug.flag set CONKER_PROMPT_DEBUG=1
if exist C:\ConkerRecompWin\test_date.txt set /p CONKER_TEST_DATE=<C:\ConkerRecompWin\test_date.txt
if exist C:\ConkerRecompWin\track.flag set CONKER_TEST_TRACK=1
if exist C:\ConkerRecompWin\insist.flag set CONKER_TEST_INSIST=1
if exist C:\ConkerRecompWin\gpu_times.flag set CONKER_TEST_GPU_TIMES=1
if exist C:\ConkerRecompWin\gpu_times.flag set CONKER_FPS_LOG=1
if exist C:\ConkerRecompWin\parts.flag set CONKER_TEST_PARTS=1
if exist C:\ConkerRecompWin\skip1.flag set CONKER_TEST_SKIP=1
if exist C:\ConkerRecompWin\skip2.flag set CONKER_TEST_SKIP=2
if exist C:\ConkerRecompWin\skip4.flag set CONKER_TEST_SKIP=4
if exist C:\ConkerRecompWin\skip8.flag set CONKER_TEST_SKIP=8
if exist C:\ConkerRecompWin\still.flag set CONKER_TEST_STILL=1
if exist C:\ConkerRecompWin\test_change.flag set CONKER_TEST_CHANGE=1
if exist C:\ConkerRecompWin\trace.flag set CONKER_TEST_TRACE=1
if exist C:\ConkerRecompWin\small_heap.flag set CONKER_TEST_SMALL_HEAP=1
if exist C:\ConkerRecompWin\no_memory1.flag set CONKER_TEST_NO_MEMORY=1
if exist C:\ConkerRecompWin\no_memory2.flag set CONKER_TEST_NO_MEMORY=2
if exist C:\ConkerRecompWin\unsteady.flag set CONKER_TEST_UNSTEADY=1
if exist C:\ConkerRecompWin\track_fast.flag set CONKER_TEST_TRACK_FAST=1
if exist C:\ConkerRecompWin\test_zoom.txt set /p CONKER_TEST_ZOOM=<C:\ConkerRecompWin\test_zoom.txt
rem Tests compare pictures: the effects don't ease up to keep up, unless the test is about that (EASE=auto).
set CONKER_TEST_EASE=0
if exist C:\ConkerRecompWin\test_ease.txt set /p CONKER_TEST_EASE=<C:\ConkerRecompWin\test_ease.txt
if exist C:\ConkerRecompWin\test_load.txt set /p CONKER_TEST_LOAD=<C:\ConkerRecompWin\test_load.txt
if "%CONKER_TEST_EASE%"=="auto" set CONKER_TEST_EASE=
if exist C:\ConkerRecompWin\test_places.txt set CONKER_TEST_PLACES=C:\ConkerRecompWin\test_places.txt
if exist C:\ConkerRecompWin\test_slope.txt set /p CONKER_TEST_SLOPE=<C:\ConkerRecompWin\test_slope.txt
if exist C:\ConkerRecompWin\prompt_pictures.flag set CONKER_PROMPT_PICTURES=C:\ConkerRecompWin\snaps\prompt_pictures
if exist C:\ConkerRecompWin\test_warp.txt set /p CONKER_TEST_WARP=<C:\ConkerRecompWin\test_warp.txt
if exist C:\ConkerRecompWin\test_place.txt set /p CONKER_TEST_PLACE=<C:\ConkerRecompWin\test_place.txt
if exist C:\ConkerRecompWin\test_text.txt set /p CONKER_TEST_TEXT=<C:\ConkerRecompWin\test_text.txt
if exist C:\ConkerRecompWin\test_camera_flags.txt set /p CONKER_TEST_CAMERA_FLAGS=<C:\ConkerRecompWin\test_camera_flags.txt
if exist C:\ConkerRecompWin\test_state_save.txt set /p CONKER_TEST_STATE_SAVE=<C:\ConkerRecompWin\test_state_save.txt
if exist C:\ConkerRecompWin\test_state_load.txt set /p CONKER_TEST_STATE_LOAD=<C:\ConkerRecompWin\test_state_load.txt
if exist C:\ConkerRecompWin\test_sink.txt set /p CONKER_TEST_SINK=<C:\ConkerRecompWin\test_sink.txt
if exist C:\ConkerRecompWin\test_device.txt set /p CONKER_TEST_DEVICE=<C:\ConkerRecompWin\test_device.txt
if exist C:\ConkerRecompWin\test_poke.txt set /p CONKER_TEST_POKE=<C:\ConkerRecompWin\test_poke.txt
if exist C:\ConkerRecompWin\test_photo_view.txt set /p CONKER_TEST_PHOTO_VIEW=<C:\ConkerRecompWin\test_photo_view.txt
if exist C:\ConkerRecompWin\test_burst.txt set /p CONKER_TEST_BURST=<C:\ConkerRecompWin\test_burst.txt
if exist C:\ConkerRecompWin\test_sun.txt set /p CONKER_TEST_SUN=<C:\ConkerRecompWin\test_sun.txt
if exist C:\ConkerRecompWin\test_effects.txt set /p CONKER_TEST_EFFECTS=<C:\ConkerRecompWin\test_effects.txt
if exist C:\ConkerRecompWin\test_photo.txt set /p CONKER_TEST_PHOTO=<C:\ConkerRecompWin\test_photo.txt
if exist C:\ConkerRecompWin\trace_anim.flag set CONKER_TRACE_ANIM=1
if exist C:\ConkerRecompWin\test_attach.txt set /p CONKER_TEST_ATTACH=<C:\ConkerRecompWin\test_attach.txt
if exist C:\ConkerRecompWin\test_photo_wear.txt set /p CONKER_TEST_PHOTO_WEAR=<C:\ConkerRecompWin\test_photo_wear.txt
if exist C:\ConkerRecompWin\test_attach_sweep.txt set /p CONKER_TEST_ATTACH_SWEEP=<C:\ConkerRecompWin\test_attach_sweep.txt
if exist C:\ConkerRecompWin\test_photo_pose.txt set /p CONKER_TEST_PHOTO_POSE=<C:\ConkerRecompWin\test_photo_pose.txt
if exist C:\ConkerRecompWin\test_photo_shot.txt set /p CONKER_TEST_PHOTO_SHOT=<C:\ConkerRecompWin\test_photo_shot.txt
if exist C:\ConkerRecompWin\speed_until.txt set /p CONKER_SPEED_UNTIL=<C:\ConkerRecompWin\speed_until.txt
if exist C:\ConkerRecompWin\test_gun.txt set /p CONKER_TEST_GUN=<C:\ConkerRecompWin\test_gun.txt
if exist C:\ConkerRecompWin\test_f9.txt set /p CONKER_TEST_F9=<C:\ConkerRecompWin\test_f9.txt
if exist C:\ConkerRecompWin\vtxlight.flag set RT64_CBFD_VTXLIGHT_LOG=C:\ConkerRecompWin\snaps\vtxlight.txt
if exist C:\ConkerRecompWin\plants.flag set CONKER_TEST_PLANTS=1
if exist C:\ConkerRecompWin\cull43.flag set CONKER_TEST_43_CULLING=1
if exist C:\ConkerRecompWin\cullx.flag set CONKER_CULL_EXTRA=1.8
if exist C:\ConkerRecompWin\old_lightpos.flag set RT64_CBFD_OLD_LIGHTPOS=1
if exist C:\ConkerRecompWin\dist_scale.txt set /p RT64_CBFD_DIST_SCALE=<C:\ConkerRecompWin\dist_scale.txt
if exist C:\ConkerRecompWin\ucode_log.flag set RT64_UCODE_LOG=1
if exist C:\ConkerRecompWin\light_log.flag set RT64_CBFD_LIGHT_LOG=1
if exist C:\ConkerRecompWin\point_dir.flag set RT64_CBFD_POINT_DIR=1
if exist C:\ConkerRecompWin\basic_dir.flag set RT64_CBFD_BASIC_DIR=1
if exist C:\ConkerRecompWin\light_off.flag set RT64_CBFD_LIGHT_OFF=1
if exist C:\ConkerRecompWin\point_scale.txt set /p RT64_CBFD_POINT_SCALE=<C:\ConkerRecompWin\point_scale.txt
if exist C:\ConkerRecompWin\no_texgen.flag set RT64_CBFD_NO_TEXGEN=1
if exist C:\ConkerRecompWin\texgen_log.flag set RT64_CBFD_TEXGEN_LOG=1
if exist C:\ConkerRecompWin\snap_room.txt set /p CONKER_SNAP_ROOM=<C:\ConkerRecompWin\snap_room.txt
if exist C:\ConkerRecompWin\probe_voices.flag set CONKER_PROBE_VOICES=1
if exist C:\ConkerRecompWin\probe_pause.flag set CONKER_PROBE_PAUSE=1
if exist C:\ConkerRecompWin\present_log.flag set RT64_PRESENT_LOG=C:\ConkerRecompWin\snaps\presents.txt
if exist C:\ConkerRecompWin\record.flag set CONKER_RECORD_WAV=C:\ConkerRecompWin\snaps\sound.wav
if not "%~2"=="" set CONKER_SPEED=%~2
if not "%~3"=="" set CONKER_SNAP_AT=%~3
if exist C:\ConkerRecompWin\skip_intro.flag set CONKER_SKIP_INTRO=1
if exist C:\ConkerRecompWin\input_script.txt set /p CONKER_INPUT_SCRIPT=<C:\ConkerRecompWin\input_script.txt
"C:\ConkerRecompWin\host\build\ConkerBFDReloaded.exe" --seconds %SECS% > C:\ConkerRecompWin\host_run.log 2>&1
echo EXITCODE=%errorlevel%
