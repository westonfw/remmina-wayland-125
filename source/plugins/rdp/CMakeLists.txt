# remmina-plugin-rdp - The GTK+ Remote Desktop Client
#
# Copyright (C) 2011 Marc-Andre Moreau
# Copyright (C) 2014-2015 Antenore Gatta, Fabio Castelli, Giovanni Panozzo
# Copyright (C) 2016-2023 Antenore Gatta, Giovanni Panozzo
#
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; if not, write to the Free Software
# Foundation, Inc., 51 Franklin Street, Fifth Floor,
# Boston, MA  02110-1301, USA.
#
# In addition, as a special exception, the copyright holders give
# permission to link the code of portions of this program with the
# OpenSSL library under certain conditions as described in each
# individual source file, and distribute linked combinations
# including the two.
# You must obey the GNU General Public License in all respects
# for all of the code used other than OpenSSL. If you modify
# file(s) with this exception, you may extend this exception to your
# version of the file(s), but you are not obligated to do so. If you
# do not wish to do so, delete this exception statement from your
# version. If you delete this exception statement from all source
# files in the program, then also delete it here.


set(CMAKE_THREAD_PREFER_PTHREAD TRUE)
find_package(Threads REQUIRED)

find_suggested_package(Cups)

set(REMMINA_PLUGIN_RDP_SRCS
    rdp_plugin.c
    rdp_plugin.h
    rdp_event.c
    rdp_event.h
    rdp_file.c
    rdp_file.h
    rdp_settings.c
    rdp_settings.h
    rdp_graphics.c
    rdp_graphics.h
    rdp_cliprdr.c
    rdp_cliprdr.h
    rdp_monitor.c
    rdp_monitor.h
    rdp_channels.c
    rdp_channels.h
    )

add_definitions(-DFREERDP_REQUIRED_MAJOR=${FREERDP_REQUIRED_MAJOR})
add_definitions(-DFREERDP_REQUIRED_MINOR=${FREERDP_REQUIRED_MINOR})
add_definitions(-DFREERDP_REQUIRED_REVISION=${FREERDP_REQUIRED_REVISION})

add_library(remmina-plugin-rdp MODULE ${REMMINA_PLUGIN_RDP_SRCS})
option(WITH_RDP_WAYLAND_PANEL "Present single-monitor RDP at a fractional Wayland output scale" OFF)
if(WITH_RDP_WAYLAND_PANEL)
    find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
    pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
    pkg_get_variable(PROTOCOLS wayland-protocols pkgdatadir)
    foreach(protocol stable/viewporter/viewporter staging/fractional-scale/fractional-scale-v1)
        get_filename_component(stem ${protocol} NAME)
        string(REPLACE "-v1" "" name ${stem})
        set(xml "${PROTOCOLS}/${protocol}.xml")
        set(header "${CMAKE_CURRENT_BINARY_DIR}/${name}-client.h")
        set(code "${CMAKE_CURRENT_BINARY_DIR}/${name}-protocol.c")
        add_custom_command(OUTPUT "${header}" "${code}"
            COMMAND ${WAYLAND_SCANNER} client-header "${xml}" "${header}"
            COMMAND ${WAYLAND_SCANNER} private-code "${xml}" "${code}"
            DEPENDS "${xml}" VERBATIM)
        target_sources(remmina-plugin-rdp PRIVATE "${header}" "${code}")
    endforeach()
    target_include_directories(remmina-plugin-rdp PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_sources(remmina-plugin-rdp PRIVATE rdp_panel.c)
    target_compile_definitions(remmina-plugin-rdp PRIVATE WITH_RDP_WAYLAND_PANEL)
    target_link_libraries(remmina-plugin-rdp PkgConfig::WAYLAND_CLIENT)
endif()
set_target_properties(remmina-plugin-rdp PROPERTIES PREFIX "")
set_target_properties(remmina-plugin-rdp PROPERTIES NO_SONAME 1)

include_directories(${REMMINA_COMMON_INCLUDE_DIRS} ${FreeRDP-Client_INCLUDE_DIR} ${FreeRDP_INCLUDE_DIR} ${WinPR_INCLUDE_DIR})
target_link_libraries(remmina-plugin-rdp
    ${REMMINA_COMMON_LIBRARIES} freerdp-client)

if(CUPS_FOUND)
    add_definitions(-DHAVE_CUPS)
    include_directories(${CUPS_INCLUDE_DIR})
    target_link_libraries(remmina-plugin-rdp
        ${REMMINA_COMMON_LIBRARIES} freerdp-client ${CUPS_LIBRARIES})
endif()

install(TARGETS remmina-plugin-rdp DESTINATION ${REMMINA_PLUGINDIR})

install(FILES
    scalable/emblems/org.remmina.Remmina-rdp-ssh-symbolic.svg
    scalable/emblems/org.remmina.Remmina-rdp-symbolic.svg
    DESTINATION ${APPICONSCALE_EMBLEMS_DIR})

if(WITH_ICON_CACHE)
    gtk_update_icon_cache("${REMMINA_DATADIR}/icons/hicolor")
endif()
