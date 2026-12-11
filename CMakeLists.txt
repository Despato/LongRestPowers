cmake_minimum_required(VERSION 3.21)

project(
	LongRestPowers
	VERSION 0.3.1
	LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# One DLL for Skyrim SE 1.5.97 and AE 1.6.x (both struct layouts). VR is out of scope.
set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "Disable CommonLib tests" FORCE)

add_subdirectory(lib/commonlibsse-ng CommonLibSSE EXCLUDE_FROM_ALL)
get_target_property(COMMONLIB_SRC_DIR CommonLibSSE SOURCE_DIR)
include(${COMMONLIB_SRC_DIR}/cmake/CommonLibSSE.cmake)

add_commonlibsse_plugin(${PROJECT_NAME}
	NAME "LongRestPowers"
	AUTHOR "Your Name"
	VERSION ${PROJECT_VERSION}
	USE_ADDRESS_LIBRARY
	SOURCES
		src/main.cpp
		src/Settings.cpp
		src/PowerState.cpp
		src/Events.cpp
		src/Hooks.cpp
		src/Serialization.cpp
		src/UI.cpp
)

target_precompile_headers(${PROJECT_NAME} PRIVATE include/PCH.h)
# extern/SKSEMenuFramework: SDK header for the optional in-game menu (runtime-bound, no .lib)
target_include_directories(${PROJECT_NAME} PRIVATE include src extern/SKSEMenuFramework)
target_compile_definitions(${PROJECT_NAME} PRIVATE
	WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE
	_SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING  # used by SKSEMenuFramework.h
)

if(MSVC)
	target_compile_options(${PROJECT_NAME} PRIVATE /permissive- /Zc:preprocessor /utf-8 /EHsc /MP)
endif()

# Optional: copy the DLL and INI straight into a mod folder after each build.
#   cmake --preset release -DDEPLOY_DIR="C:/MO2/mods/Long Rest Powers"
set(DEPLOY_DIR "" CACHE PATH "Mod folder to copy the build into (optional)")
if(DEPLOY_DIR)
	add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory "${DEPLOY_DIR}/SKSE/Plugins"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${PROJECT_NAME}>" "${DEPLOY_DIR}/SKSE/Plugins/"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_PDB_FILE:${PROJECT_NAME}>" "${DEPLOY_DIR}/SKSE/Plugins/"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/dist/SKSE/Plugins/LongRestPowers.ini" "${DEPLOY_DIR}/SKSE/Plugins/"
	)
endif()
