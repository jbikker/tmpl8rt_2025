# CMake build for the ray tracing template (Windows and Linux/X11).
# Windows: open the folder in Visual Studio, or
#   cmake -B build && cmake --build build --config Release
# Linux: install glfw and zlib first, e.g. on Ubuntu/Debian:
#   sudo apt install build-essential cmake libglfw3-dev zlib1g-dev
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
# Executables are written to the project folder (e.g. "1. Basics"); run them
# from there, since assets are loaded from "../assets".

cmake_minimum_required( VERSION 3.16 )
project( tmpl_2026_rt C CXX )

set( CMAKE_CXX_STANDARD 17 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )
set( CMAKE_CXX_EXTENSIONS OFF )
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set( CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE )
endif()

set( LIBDIR ${CMAKE_CURRENT_SOURCE_DIR}/lib )
set( TMPLDIR ${CMAKE_CURRENT_SOURCE_DIR}/template )

# --- dependencies -------------------------------------------------------------

add_library( tmpl8_deps INTERFACE )
target_include_directories( tmpl8_deps INTERFACE
	${LIBDIR} ${LIBDIR}/imgui ${LIBDIR}/glad ${LIBDIR}/OpenCL/inc )

if (MSVC)
	# prebuilt libraries shipped with the template
	target_include_directories( tmpl8_deps INTERFACE ${LIBDIR}/GLFW/include ${LIBDIR}/zlib )
	target_link_libraries( tmpl8_deps INTERFACE
		${LIBDIR}/GLFW/lib-vc2022/glfw3.lib
		${LIBDIR}/zlib/libz-static.lib
		${LIBDIR}/OpenCL/lib/OpenCL.lib
		opengl32 winmm advapi32 user32 gdi32 shell32 )
	# the prebuilt libs use the release DLL runtime
	target_link_options( tmpl8_deps INTERFACE
		$<$<CONFIG:Debug>:/NODEFAULTLIB:msvcrt.lib>
		$<$<NOT:$<CONFIG:Debug>>:/NODEFAULTLIB:LIBCMT> )
else()
	find_package( glfw3 3.3 QUIET )
	if (TARGET glfw)
		target_link_libraries( tmpl8_deps INTERFACE glfw )
	else()
		find_package( PkgConfig QUIET )
		if (PkgConfig_FOUND)
			pkg_check_modules( GLFW3 IMPORTED_TARGET glfw3 )
		endif()
		if (NOT GLFW3_FOUND)
			message( FATAL_ERROR "GLFW 3.3+ not found. On Ubuntu/Debian: sudo apt install libglfw3-dev" )
		endif()
		target_link_libraries( tmpl8_deps INTERFACE PkgConfig::GLFW3 )
	endif()
	find_package( ZLIB REQUIRED )
	find_package( Threads REQUIRED )
	target_link_libraries( tmpl8_deps INTERFACE ZLIB::ZLIB Threads::Threads ${CMAKE_DL_LIBS} )
	# OpenCL is optional on Linux; the template itself does not call it
	find_package( OpenCL QUIET )
	if (OpenCL_FOUND)
		target_link_libraries( tmpl8_deps INTERFACE OpenCL::OpenCL )
	endif()
endif()

find_package( OpenMP )

# --- compiler settings (mirror the Visual Studio project) ---------------------

add_library( tmpl8_flags INTERFACE )
if (MSVC)
	target_compile_definitions( tmpl8_flags INTERFACE _CRT_SECURE_NO_DEPRECATE )
	target_compile_options( tmpl8_flags INTERFACE /MP /fp:fast
		$<$<NOT:$<CONFIG:Debug>>:/O2 /Ob2 /Oi /Ot /GS- /arch:AVX2> )
else()
	target_compile_options( tmpl8_flags INTERFACE -ffast-math -fno-finite-math-only -Wno-unknown-pragmas
		$<$<NOT:$<CONFIG:Debug>>:-O3 -mavx2 -mfma> )
endif()
# OpenMP in optimized builds only, like the Visual Studio project
if (OpenMP_CXX_FOUND)
	target_link_libraries( tmpl8_flags INTERFACE $<$<NOT:$<CONFIG:Debug>>:OpenMP::OpenMP_CXX> )
endif()

# --- template projects --------------------------------------------------------

# the template's copy of imgui includes precomp.h, so it is built per project
set( TMPL_SOURCES
	${LIBDIR}/imgui/imgui.cpp
	${LIBDIR}/imgui/imgui_draw.cpp
	${LIBDIR}/imgui/imgui_tables.cpp
	${LIBDIR}/imgui/imgui_widgets.cpp
	${LIBDIR}/imgui/imgui_impl_glfw.cpp
	${LIBDIR}/imgui/imgui_impl_opengl3.cpp
	${TMPLDIR}/template.cpp
	${TMPLDIR}/opengl.cpp
	${TMPLDIR}/surface.cpp
	${TMPLDIR}/tmpl8math.cpp )

# add_template_project( <target> <folder> ): every folder holds a renderer.h/.cpp
function( add_template_project NAME DIR )
	file( GLOB PROJ_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${DIR}/*.cpp" )
	add_executable( ${NAME} ${TMPL_SOURCES} ${PROJ_SOURCES} )
	target_include_directories( ${NAME} PRIVATE ${TMPLDIR} "${CMAKE_CURRENT_SOURCE_DIR}/${DIR}" )
	target_link_libraries( ${NAME} PRIVATE tmpl8_deps tmpl8_flags )
	target_precompile_headers( ${NAME} PRIVATE ${TMPLDIR}/precomp.h )
	set( OUTDIR "${CMAKE_CURRENT_SOURCE_DIR}/${DIR}" )
	set_target_properties( ${NAME} PROPERTIES
		DEBUG_POSTFIX _debug
		RUNTIME_OUTPUT_DIRECTORY "${OUTDIR}"
		RUNTIME_OUTPUT_DIRECTORY_DEBUG "${OUTDIR}"
		RUNTIME_OUTPUT_DIRECTORY_RELEASE "${OUTDIR}"
		RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${OUTDIR}"
		RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${OUTDIR}"
		VS_DEBUGGER_WORKING_DIRECTORY "${OUTDIR}" )
endfunction()

add_template_project( basics "1. Basics" )
set_property( DIRECTORY PROPERTY VS_STARTUP_PROJECT basics )
