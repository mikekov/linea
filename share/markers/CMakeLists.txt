# SPDX-License-Identifier: GPL-2.0-or-later
set(MARKER_FILES markers.svg caps.svg)

set(_headers)
foreach(_svg ${MARKER_FILES})
  add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${_svg}.h
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/i18n.py ${CMAKE_CURRENT_SOURCE_DIR}/${_svg} > ${CMAKE_CURRENT_BINARY_DIR}/${_svg}.h
    MAIN_DEPENDENCY ${CMAKE_CURRENT_SOURCE_DIR}/${_svg}
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/i18n.py
  )
  list(APPEND _headers ${CMAKE_CURRENT_BINARY_DIR}/${_svg}.h)
endforeach()

add_custom_target(markers_svg_h ALL DEPENDS ${_headers})

file(GLOB _FILES "*.svg")
install(FILES ${_FILES} DESTINATION ${INKSCAPE_SHARE_INSTALL}/markers)
