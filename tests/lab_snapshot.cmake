# A slow startup must not move Orbit between launch and the first snapshot.
# Drive the packaged entry point and a separate replay with the same software path.
set(ENV{SDL_VIDEO_DRIVER} "dummy")
set(ENV{SDL_RENDER_DRIVER} "software")
set(frame "${CMAKE_CURRENT_BINARY_DIR}/lab-start.png")
set(replay "${CMAKE_CURRENT_BINARY_DIR}/lab-replay.png")
file(REMOVE "${frame}" "${replay}")
execute_process(COMMAND "${GAME}" --snapshot "${frame}" TIMEOUT 15 COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${PROBE}" --size 1280x720 --capture "${replay}"
                OUTPUT_QUIET TIMEOUT 15 COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${frame}" "${replay}"
                COMMAND_ERROR_IS_FATAL ANY)
