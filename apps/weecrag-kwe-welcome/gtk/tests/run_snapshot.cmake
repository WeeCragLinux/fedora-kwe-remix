if(NOT APP OR NOT OUT OR NOT XVFB_RUN)
  message(FATAL_ERROR "APP, OUT and XVFB_RUN are required")
endif()

file(REMOVE_RECURSE "${OUT}" "${OUT}-config")
execute_process(
  COMMAND "${XVFB_RUN}" -a -s "-screen 0 1600x1200x24" "${CMAKE_COMMAND}" -E env
    "GDK_BACKEND=x11"
    "XDG_CONFIG_HOME=${OUT}-config"
    "WEECRAG_KWE_WELCOME_GTK_SNAPSHOT=${OUT}"
    "GSK_RENDERER=cairo"
    "GTK_A11Y=none"
    "NO_AT_BRIDGE=1"
    "${APP}"
  RESULT_VARIABLE result
  OUTPUT_VARIABLE stdout
  ERROR_VARIABLE stderr
  TIMEOUT 60)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "snapshot app exited with ${result}\nstdout:\n${stdout}\nstderr:\n${stderr}")
endif()
file(GLOB snapshots "${OUT}/*.png")
list(LENGTH snapshots count)
if(count LESS 1)
  message(FATAL_ERROR "no snapshot PNGs were written to ${OUT}\nstdout:\n${stdout}\nstderr:\n${stderr}")
endif()
message(STATUS "snapshots: ${snapshots}")
