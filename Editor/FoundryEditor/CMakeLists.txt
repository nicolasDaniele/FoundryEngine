cmake_minimum_required(VERSION 3.21)
project(FoundryEditor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The engine DLLs expose C++ interfaces (virtual classes), so the editor MUST be
# built with the same compiler ABI as the engine: MSVC. A MinGW kit can't use
# the .lib/.dll files produced by Visual Studio.
if(WIN32 AND NOT MSVC)
        message(FATAL_ERROR
                "Wrong Qt kit: the engine is built with MSVC, but this kit uses ${CMAKE_CXX_COMPILER_ID}. "
                "In Qt Creator pick the 'Desktop Qt 6.x MSVC2022 64bit' kit (install it with the Qt Maintenance Tool if missing).")
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets OpenGLWidgets)
qt_standard_project_setup() # AUTOMOC / AUTOUIC / AUTORCC on

# ---------------------------------------------------------------------------
# Engine layout. This file lives in EngineSolution/Editor/FoundryEditor, so the
# solution root is two folders up. Override with -DFOUNDRY_ROOT=... if you move it.
# ---------------------------------------------------------------------------
get_filename_component(_default_root "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(FOUNDRY_ROOT "${_default_root}" CACHE PATH "EngineSolution folder (contains modules/, app/, Assets/, build/)")

# Folders that must contain Core/, Debugger/, EngineInterfaces/ and GameplayObjects/
# as sub-folders, because the code does #include "Core/Vectors.h" and so on.
set(FOUNDRY_INCLUDE_DIRS
        "${FOUNDRY_ROOT}/modules/Core/include"
        "${FOUNDRY_ROOT}/modules/Debugger/include"
        "${FOUNDRY_ROOT}/modules/EngineInterfaces/include"
        "${FOUNDRY_ROOT}/modules/PhysicsEngine/include"   # -> "PhysicsEngine/Collisions3D.h" (used by GameplayObjects)
        "${FOUNDRY_ROOT}/app/FoundryEngine")   # -> "GameplayObjects/PlayerObject.h"

# Where the engine's own CMake build puts its artifacts. With a multi-config
# generator (Visual Studio) each module has its own folder per configuration:
#   <engine build>/modules/<Module>/<Debug|Release>/<Module>.lib
set(FOUNDRY_ENGINE_BUILD_DIR "${FOUNDRY_ROOT}/build" CACHE PATH
        "Folder where you ran 'cmake -B build' for the engine")
set(FOUNDRY_MODULES_BIN "${FOUNDRY_ENGINE_BUILD_DIR}/modules")

# Dynamic modules (import .lib + .dll). $<CONFIG> becomes Debug or Release to
# match the Qt build type: the engine must be built in the SAME configuration
# (mixing Debug and Release gives LNK2038 runtime-library mismatches).
set(FOUNDRY_LIBS "")
set(FOUNDRY_DLLS GraphicsEngine PhysicsEngine)
foreach(mod IN LISTS FOUNDRY_DLLS)
        list(APPEND FOUNDRY_LIBS "${FOUNDRY_MODULES_BIN}/${mod}/$<CONFIG>/${mod}.lib")
endforeach()

# Static modules: link their .lib if the engine build already produced it,
# otherwise compile their sources straight into the editor.
set(FOUNDRY_EXTRA_SOURCES "")
foreach(mod IN ITEMS Core Debugger)
        if(EXISTS "${FOUNDRY_MODULES_BIN}/${mod}/Debug/${mod}.lib" OR EXISTS "${FOUNDRY_MODULES_BIN}/${mod}/Release/${mod}.lib")
                list(APPEND FOUNDRY_LIBS "${FOUNDRY_MODULES_BIN}/${mod}/$<CONFIG>/${mod}.lib")
                message(STATUS "Foundry: linking ${mod}.lib")
        else()
                file(GLOB_RECURSE _mod_sources CONFIGURE_DEPENDS "${FOUNDRY_ROOT}/modules/${mod}/src/*.cpp")
                list(APPEND FOUNDRY_EXTRA_SOURCES ${_mod_sources})
                message(STATUS "Foundry: ${mod}.lib not found under ${FOUNDRY_MODULES_BIN}, compiling modules/${mod}/src instead")
        endif()
endforeach()

# Returns a generator expression with the path of <module>.dll for the current
# configuration (empty if the module is static). It looks next to the module's
# .lib first and then next to the engine executable.
function(foundry_dll_expr out module)
        set(expr "")
        foreach(cfg IN ITEMS Debug Release)
                set(found "")
                foreach(dir IN ITEMS
                        "${FOUNDRY_MODULES_BIN}/${module}/${cfg}"
                        "${FOUNDRY_ENGINE_BUILD_DIR}/app/FoundryEngine/${cfg}")
                        if("${found}" STREQUAL "" AND EXISTS "${dir}/${module}.dll")
                                set(found "${dir}/${module}.dll")
                        endif()
                endforeach()
                if(NOT "${found}" STREQUAL "")
                        string(APPEND expr "$<$<CONFIG:${cfg}>:${found}>")
                endif()
        endforeach()
        set(${out} "${expr}" PARENT_SCOPE)
endfunction()

# Gameplay objects live in the app project, not in a module: compile them here.
file(GLOB FOUNDRY_GAMEPLAY_SOURCES CONFIGURE_DEPENDS
        "${FOUNDRY_ROOT}/app/FoundryEngine/GameplayObjects/*.cpp")

# Diagnostics: what the engine build actually produced, and a warning if the
# configuration of this build (Qt Creator: Debug/Release) hasn't been built.
file(GLOB_RECURSE _found_libs "${FOUNDRY_MODULES_BIN}/*.lib")
message(STATUS "Foundry: engine libs found: ${_found_libs}")
if(CMAKE_BUILD_TYPE AND NOT EXISTS "${FOUNDRY_MODULES_BIN}/GraphicsEngine/${CMAKE_BUILD_TYPE}/GraphicsEngine.lib")
        message(WARNING "No ${CMAKE_BUILD_TYPE} build of the engine found. Build it first: "
                "cmake --build \"${FOUNDRY_ENGINE_BUILD_DIR}\" --config ${CMAKE_BUILD_TYPE}")
endif()

option(FOUNDRY_EDITOR_BUILD_APP   "Build the editor executable" ON)
option(FOUNDRY_EDITOR_BUILD_TESTS "Build the unit tests" ON)

# Copies the Qt DLLs/plugins next to a target (Windows).
find_program(FOUNDRY_WINDEPLOYQT windeployqt HINTS "${Qt6_DIR}/../../../bin")
function(foundry_deploy_qt target)
        if(WIN32 AND FOUNDRY_WINDEPLOYQT)
                add_custom_command(TARGET ${target} POST_BUILD
                        COMMAND "${FOUNDRY_WINDEPLOYQT}" --no-translations "$<TARGET_FILE:${target}>"
                        COMMENT "windeployqt ${target}")
        endif()
endfunction()

# Code with no engine/GL dependency: shared by the editor and the tests.
add_library(EditorCore STATIC src/InputState.cpp src/InputState.h src/QtInputMapping.h)
target_include_directories(EditorCore PUBLIC src)
target_link_libraries(EditorCore PUBLIC Qt6::Core)

# ------------------------------- Editor ------------------------------------
if(FOUNDRY_EDITOR_BUILD_APP)
        qt_add_executable(FoundryEditor
                src/main.cpp
                src/MainWindow.h        src/MainWindow.cpp
                src/ViewportWidget.h    src/ViewportWidget.cpp
                src/DemoScene.h         src/DemoScene.cpp
                ${FOUNDRY_GAMEPLAY_SOURCES}
                ${FOUNDRY_EXTRA_SOURCES})

        target_include_directories(FoundryEditor PRIVATE ${FOUNDRY_INCLUDE_DIRS})
        target_link_libraries(FoundryEditor PRIVATE
                EditorCore Qt6::Widgets Qt6::OpenGLWidgets ${FOUNDRY_LIBS})

        # The engine loads "Assets/..." relative to the working directory, and Qt
        # Creator runs the exe from its own folder: copy Assets there.
        add_custom_command(TARGET FoundryEditor POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                        "${FOUNDRY_ROOT}/Assets" "$<TARGET_FILE_DIR:FoundryEditor>/Assets")

        # Engine DLLs (any module that turns out to be dynamic gets copied).
        foreach(mod IN ITEMS GraphicsEngine PhysicsEngine Core Debugger)
                foundry_dll_expr(_dll_expr ${mod})
                if(NOT "${_dll_expr}" STREQUAL "")
                        add_custom_command(TARGET FoundryEditor POST_BUILD
                                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                                        "${_dll_expr}" "$<TARGET_FILE_DIR:FoundryEditor>")
                endif()
        endforeach()

        foundry_deploy_qt(FoundryEditor)
endif()

# -------------------------------- Tests -------------------------------------
if(FOUNDRY_EDITOR_BUILD_TESTS)
        find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
        enable_testing()

        qt_add_executable(InputStateTests tests/InputStateTests.cpp)
        target_link_libraries(InputStateTests PRIVATE EditorCore Qt6::Test)
        add_test(NAME InputStateTests COMMAND InputStateTests)
        foundry_deploy_qt(InputStateTests)
endif()