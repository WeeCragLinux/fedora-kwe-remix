cmake_minimum_required(VERSION 3.20)
project(weecrag-kwe-welcome VERSION 2.6.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)
include(CTest)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wall>
                      $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
                      $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>
                      $<$<COMPILE_LANGUAGE:CXX>:-Werror>)
endif()

option(WEECRAG_KWE_WELCOME_ENABLE_SANITIZERS
       "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(WEECRAG_KWE_WELCOME_ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-4.0>=4.20)
pkg_check_modules(ADWAITA REQUIRED IMPORTED_TARGET libadwaita-1>=1.6)
pkg_check_modules(GLIBMM REQUIRED IMPORTED_TARGET glibmm-2.68)
pkg_check_modules(GIOMM REQUIRED IMPORTED_TARGET giomm-2.68)
find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)

set(APP_SOURCE_ROOT ${CMAKE_SOURCE_DIR})
set(GTK_SOURCE_ROOT ${CMAKE_CURRENT_SOURCE_DIR})

set(RESOURCE_XML ${GTK_SOURCE_ROOT}/data/weecrag-kwe-welcome.gresource.xml)
set(RESOURCE_C ${CMAKE_CURRENT_BINARY_DIR}/weecrag-kwe-welcome-resources.c)
add_custom_command(
  OUTPUT ${RESOURCE_C}
  COMMAND ${GLIB_COMPILE_RESOURCES} --generate-source --target=${RESOURCE_C}
          --sourcedir=${GTK_SOURCE_ROOT}/data ${RESOURCE_XML}
  DEPENDS ${RESOURCE_XML}
          ${GTK_SOURCE_ROOT}/data/style.css
          ${GTK_SOURCE_ROOT}/data/icons/weecrag-kwe-welcome.png
          ${GTK_SOURCE_ROOT}/data/icons/lgl-system-loadout.png
          ${GTK_SOURCE_ROOT}/data/icons/weecrag-system-loadout.png
          ${APP_SOURCE_ROOT}/HELP.md
          ${GTK_SOURCE_ROOT}/data/icons/browsers/vivaldi.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/helium.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/chromium.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/edge.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/brave.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/chrome.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/firefox.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/librewolf.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/waterfox.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/zen.png
          ${GTK_SOURCE_ROOT}/data/icons/browsers/floorp.png
          ${GTK_SOURCE_ROOT}/data/icons/tiles/tweaks.png
          ${GTK_SOURCE_ROOT}/data/icons/tiles/update.png
          ${GTK_SOURCE_ROOT}/data/icons/tiles/guide.png
          ${GTK_SOURCE_ROOT}/data/icons/tiles/browser.png
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-back-symbolic.svg
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-browser-symbolic.svg
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-chevron-down-symbolic.svg
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-chevron-right-symbolic.svg
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-guide-symbolic.svg
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-lgl-symbolic.svg
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-repositories-symbolic.svg
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-tweaks-symbolic.svg
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-update-symbolic.svg
          ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/wc-wallpapers-symbolic.svg
  VERBATIM)
set_source_files_properties(${RESOURCE_C} PROPERTIES COMPILE_OPTIONS "-w")

add_library(weecrag_kwe_welcome_core STATIC
  src/core/browser_catalog.cpp
  src/core/dnf_config.cpp
  src/core/helper_args.cpp
  src/core/palette.cpp
  src/core/repo_catalog.cpp
  src/core/settings.cpp
  src/core/wallpaper_catalog.cpp
  src/core/theme.cpp
)
target_include_directories(weecrag_kwe_welcome_core PUBLIC ${GTK_SOURCE_ROOT}/src)
target_link_libraries(weecrag_kwe_welcome_core PUBLIC
  PkgConfig::GLIBMM PkgConfig::GIOMM)

add_library(weecrag_kwe_welcome_ui STATIC
  src/ui/help_window.cpp
  src/ui/snapshot.cpp
  src/ui/themewatcher.cpp
  src/ui/window.cpp
)
target_compile_definitions(weecrag_kwe_welcome_ui PRIVATE
  WEECRAG_KWE_WELCOME_VERSION="${PROJECT_VERSION}")
target_link_libraries(weecrag_kwe_welcome_ui PUBLIC
  weecrag_kwe_welcome_core PkgConfig::GTKMM PkgConfig::ADWAITA)

add_executable(weecrag-kwe-welcome
  ${RESOURCE_C}
  src/main.cpp
)
target_compile_definitions(weecrag-kwe-welcome PRIVATE
  WEECRAG_KWE_WELCOME_VERSION="${PROJECT_VERSION}")
target_link_libraries(weecrag-kwe-welcome PRIVATE weecrag_kwe_welcome_ui)

add_executable(weecrag-kwe-welcome-helper
  ${APP_SOURCE_ROOT}/helper/helper_main.cpp
)
target_link_libraries(weecrag-kwe-welcome-helper PRIVATE
  weecrag_kwe_welcome_core PkgConfig::GLIBMM PkgConfig::GIOMM)

install(TARGETS weecrag-kwe-welcome RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS weecrag-kwe-welcome-helper
  RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/weecrag-kwe-welcome)
install(FILES ${APP_SOURCE_ROOT}/packaging/com.weecrag.kwe-welcome.desktop
  DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${APP_SOURCE_ROOT}/packaging/com.weecrag.kwe-welcome.metainfo.xml
  DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES ${APP_SOURCE_ROOT}/packaging/autostart/com.weecrag.kwe-welcome.desktop
  DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/skel/.config/autostart)
foreach(icon IN ITEMS wc-back-symbolic wc-browser-symbolic wc-chevron-down-symbolic wc-chevron-right-symbolic wc-guide-symbolic wc-lgl-symbolic wc-repositories-symbolic wc-tweaks-symbolic wc-update-symbolic wc-wallpapers-symbolic)
  install(FILES ${GTK_SOURCE_ROOT}/data/icons/scalable/actions/${icon}.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/actions)
endforeach()
foreach(size IN ITEMS 48 64 128 256)
  install(FILES ${APP_SOURCE_ROOT}/packaging/icons/${size}x${size}/weecrag-kwe-welcome.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps)
endforeach()

if(BUILD_TESTING)
  foreach(module IN ITEMS settings theme dnf_config browser_catalog helper_args
                        wallpaper_catalog repo_catalog palette)
    add_executable(${module}_test tests/${module}_test.cpp)
    target_link_libraries(${module}_test PRIVATE weecrag_kwe_welcome_core)
    add_test(NAME ${module} COMMAND ${module}_test)
  endforeach()

  find_program(XVFB_RUN xvfb-run)
  if(XVFB_RUN)
    set(SNAPSHOT_DIR ${CMAKE_CURRENT_BINARY_DIR}/snapshot-test)
    add_test(NAME snapshot
      COMMAND ${CMAKE_COMMAND}
        -DAPP=$<TARGET_FILE:weecrag-kwe-welcome>
        -DXVFB_RUN=${XVFB_RUN}
        -DOUT=${SNAPSHOT_DIR}
        -P ${GTK_SOURCE_ROOT}/tests/run_snapshot.cmake)
  endif()
endif()
