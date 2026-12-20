## ------------------------------------------------------------------------- ##
 # src/gui/CMakeLists.txt
 # This file is part of RetroShare-GUI.
 #
 # Copyright (C) 2018      RetroShare Team <retroshare.team@gmail.com>
 # Copyright (C) 2026      David Bears <dbear4q@gmail.com>
 #
 # SPDX-License-Identifier: AGPL-3.0-or-later
 #
 # This program is free software: you can redistribute it and/or modify
 # it under the terms of the GNU Affero General Public License as
 # published by the Free Software Foundation, either version 3 of the
 # License, or (at your option) any later version.
 #
 # This program is distributed in the hope that it will be useful,
 # but WITHOUT ANY WARRANTY; without even the implied warranty of
 # MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 # GNU Affero General Public License for more details.
 #
 # You should have received a copy of the GNU Affero General Public License
 # along with this program.  If not, see <https://www.gnu.org/licenses/>.
## ------------------------------------------------------------------------- ##

# 3.1 : target_sources()
# 3.7 : if(VERSION_GREATER_EQUAL)
# 3.13: CMP0076
cmake_minimum_required(VERSION 3.13...4.4)

if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.23)
	target_sources(${PROJECT_NAME}
		PUBLIC FILE_SET HEADERS
		BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}

		PRIVATE FILE_SET private_HEADERS TYPE HEADERS
		BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}
	)
	set(PUBLIC_FILESET_HEADERS_FILES PUBLIC FILE_SET HEADERS FILES)
	set(PRIVATE_FILESET_private_HEADERS_FILES
		PRIVATE FILE_SET private_HEADERS FILES
	)
else()
	set(PUBLIC_FILESET_HEADERS_FILES PRIVATE)
	set(PRIVATE_FILESET_private_HEADERS_FILES PRIVATE)
	target_include_directories(${PROJECT_NAME}
		PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
		$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
	)
endif()
if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.4")
	target_sources(${PROJECT_NAME}
		PRIVATE FILE_SET SOURCES
		PRIVATE FILE_SET ui TYPE SOURCES
		PRIVATE FILE_SET resources TYPE SOURCES
	)
	set("PRIVATE_FILESET_SOURCES_FILES" PRIVATE FILE_SET SOURCES FILES)
	set("PRIVATE_FILESET_UI_FILES" PRIVATE FILE_SET ui FILES)
	set("PRIVATE_FILESET_RESOURCES_FILES" PRIVATE FILE_SET resources FILES)
else()
	set("PRIVATE_FILESET_SOURCES_FILES" PRIVATE)
	set("PRIVATE_FILESET_UI_FILES" PRIVATE)
	set("PRIVATE_FILESET_RESOURCES_FILES" PRIVATE)
endif()

add_subdirectory(control)
add_subdirectory(gui)
if(RS_IDLE)
	add_subdirectory(idle)
endif()
add_subdirectory(lang)
add_subdirectory(retroshare-gui)
add_subdirectory(TorControl)
add_subdirectory(util)

target_sources(${PROJECT_NAME}
	${PUBLIC_FILESET_HEADERS_FILES}

	${PRIVATE_FILESET_private_HEADERS_FILES}
	rshare.h

	${PRIVATE_FILESET_SOURCES_FILES}
	rshare.cpp
	main.cpp

	${PRIVATE_FILESET_UI_FILES}

	${PRIVATE_FILESET_RESOURCES_FILES}
)


include(CDefine)
set(version_default DEFAULT "version not available")
string(REGEX REPLACE "^\\*" "" version_public ${PROJECT_VERSION})
set(version_numeric 0)
set(version_numeric2 0)
foreach(comp MAJOR MINOR PATCH TWEAK)
	math(EXPR version_numeric  "${version_numeric} * 100")
	math(EXPR version_numeric2 "${version_numeric2} << 8")
	if(PROJECT_VERSION_${comp})
		math(EXPR version_numeric
			"${version_numeric}  + ${PROJECT_VERSION_${comp}}"
		)
		math(EXPR version_numeric2
			"${version_numeric2} + ${PROJECT_VERSION_${comp}}"
		)
	endif()
endforeach()
cdefine(RSGUI_VERSION ${PROJECT_VERSION} STRING ${version_default})
cdefine(RSGUI_VERSION_FULL ${PROJECT_VERSION_FULL} STRING ${version_default})
cdefine(RSGUI_VERSION_PUBLIC ${version_public} STRING ${version_default})
cdefine(RSGUI_VERSION_MAJOR ${PROJECT_VERSION_MAJOR} VALID_0)
cdefine(RSGUI_VERSION_MINOR ${PROJECT_VERSION_MINOR} VALID_0)
cdefine(RSGUI_VERSION_PATCH ${PROJECT_VERSION_PATCH} VALID_0)
cdefine(RSGUI_VERSION_TWEAK ${PROJECT_VERSION_TWEAK} VALID_0)
cdefine(RSGUI_VERSION_NUMERIC ${version_numeric} VALID_0)
configure_file(rsguiversion.h.in rsguiversion.h)

target_sources(${PROJECT_NAME}
	${PUBLIC_FILESET_HEADERS_FILES}
	${CMAKE_CURRENT_BINARY_DIR}/rsguiversion.h
)


if(APPLE)
	target_sources(${PROJECT_NAME}
		${PRIVATE_FILESET_RESOURCES_FILES}
		rsMacIcon.icns
	)
	set_property(SOURCE rsMacIcon.icns
		TARGET_DIRECTORY ${PROJECT_NAME}
		PROPERTY
		MACOSX_PACKAGE_LOCATION "Resources"
	)
	set_target_properties(${PROJECT_NAME} PROPERTIES
		MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist"
	)
endif()
