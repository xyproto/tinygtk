cmake_minimum_required(VERSION 3.21)
project(tinygtk VERSION 0.0.2 LANGUAGES C
        DESCRIPTION "Small Wayland-only library with a subset of the GTK 4 interface")

include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET
                  pangocairo gio-unix-2.0 xkbcommon wayland-client libjpeg)
pkg_get_variable(PROTOCOLS wayland-protocols pkgdatadir)
pkg_get_variable(SCANNER wayland-scanner wayland_scanner)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(tinygtk SHARED custom.c dialog.c edit.c kinds.c list.c style.c wayland.c widget.c)

foreach(protocol stable/xdg-shell/xdg-shell stable/tablet/tablet-v2
                 staging/cursor-shape/cursor-shape-v1
                 unstable/xdg-decoration/xdg-decoration-unstable-v1)
  get_filename_component(name ${protocol} NAME)
  set(xml ${PROTOCOLS}/${protocol}.xml)
  add_custom_command(
    OUTPUT ${name}-protocol.h ${name}-protocol.c
    COMMAND ${SCANNER} client-header ${xml} ${name}-protocol.h
    COMMAND ${SCANNER} private-code ${xml} ${name}-protocol.c
    DEPENDS ${xml} VERBATIM)
  target_sources(tinygtk PRIVATE ${name}-protocol.h ${name}-protocol.c)
endforeach()

configure_file(gtk.h include/gtk/gtk.h COPYONLY)
target_include_directories(tinygtk
  PUBLIC $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>
         $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tinygtk>
  PRIVATE ${PROJECT_BINARY_DIR} ${PROJECT_BINARY_DIR}/include/gtk)
target_link_libraries(tinygtk PUBLIC PkgConfig::DEPS PRIVATE m)
target_link_options(tinygtk PRIVATE
  -Wl,--version-script=${PROJECT_SOURCE_DIR}/tinygtk.map -Wl,-z,defs)
set_target_properties(tinygtk PROPERTIES
  C_STANDARD 23 C_STANDARD_REQUIRED ON
  VERSION ${PROJECT_VERSION} SOVERSION 0
  LINK_DEPENDS ${PROJECT_SOURCE_DIR}/tinygtk.map)

file(CONFIGURE OUTPUT tinygtk.pc @ONLY CONTENT [[
Name: TinyGTK
Description: @PROJECT_DESCRIPTION@
Version: @PROJECT_VERSION@
Requires: pangocairo gio-2.0 gio-unix-2.0
Libs: -L@CMAKE_INSTALL_FULL_LIBDIR@ -ltinygtk
Cflags: -I@CMAKE_INSTALL_FULL_INCLUDEDIR@/tinygtk
]])

install(TARGETS tinygtk LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES gtk.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tinygtk/gtk)
install(FILES ${PROJECT_BINARY_DIR}/tinygtk.pc DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
install(DIRECTORY icons DESTINATION ${CMAKE_INSTALL_DATADIR}/tinygtk)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/tinygtk)
