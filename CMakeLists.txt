cmake_minimum_required(VERSION 4.4)
project(rose LANGUAGES C)

# ===========================================================================
#   This file names no source files and no folders. Everything under the
#   root directory is discovered by file type:
#
#     *.c                      -> compiled and linked into the executable
#     folders containing *.h   -> include directories
#     shader sources           -> compiled to SPIR-V (<name>.spv)
#     runtime assets           -> copied next to the executable
#
#   Shaders and assets keep their path relative to the deepest folder that
#   contains every source and asset, e.g. <that folder>/shaders/x.vert ends
#   up as <exe dir>/shaders/x.vert.spv.
#
#   Hidden folders (.idea, .git, ...) and CMake build trees are skipped.
#   Adding, removing or moving a file re-runs the configure automatically.
# ===========================================================================

set(ROSE_SHADER_EXTENSIONS vert frag comp geom tesc tese)
set(ROSE_ASSET_EXTENSIONS  png jpg jpeg bmp tga gif ttf otf wav ogg mp3 flac)

# ---------------------------------------------------------------------------
#   Language standard: strict ISO C23 (-std=c23, not -std=gnu23)
# ---------------------------------------------------------------------------

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# ---------------------------------------------------------------------------
#   Vulkan SDK check (provides glslc and SDL3)
# ---------------------------------------------------------------------------

if(NOT DEFINED ENV{VULKAN_SDK} OR "$ENV{VULKAN_SDK}" STREQUAL "")
    message(FATAL_ERROR
        "The VULKAN_SDK environment variable is not set.\n"
        "Install the Vulkan SDK from https://vulkan.lunarg.com/ (include the SDL component), "
        "then restart your IDE/terminal so the variable is picked up.")
endif()

file(TO_CMAKE_PATH "$ENV{VULKAN_SDK}" VULKAN_SDK_DIR)

if(NOT IS_DIRECTORY "${VULKAN_SDK_DIR}")
    message(FATAL_ERROR "VULKAN_SDK points to '${VULKAN_SDK_DIR}', which is not a directory.")
endif()

message(STATUS "Vulkan SDK: ${VULKAN_SDK_DIR}")

# glslc (shader compiler) from the SDK
find_package(Vulkan COMPONENTS glslc)

if(NOT TARGET Vulkan::glslc)
    message(FATAL_ERROR
        "glslc was not found in the Vulkan SDK at '${VULKAN_SDK_DIR}'. "
        "Repair or reinstall the Vulkan SDK.")
endif()

message(STATUS "glslc: ${Vulkan_GLSLC_EXECUTABLE}")

# SDL3 from the SDK (3.2+ is required for the SDL_GPU API). Only the SDK's copy
# is searched, so a stray SDL3 elsewhere on the system can't be picked up.
find_package(SDL3 3.2 CONFIG
    COMPONENTS SDL3-shared
    PATHS "${VULKAN_SDK_DIR}/cmake" "${VULKAN_SDK_DIR}/lib/cmake/SDL3"
    NO_DEFAULT_PATH)

if(NOT SDL3_FOUND)
    message(FATAL_ERROR
        "SDL3 (>= 3.2) was not found in the Vulkan SDK at '${VULKAN_SDK_DIR}'.\n"
        "The SDL component of the Vulkan SDK is optional and is not installed. Add it with:\n"
        "  \"${VULKAN_SDK_DIR}/maintenancetool.exe\" install com.lunarg.vulkan.sdl2 "
        "--accept-licenses --default-answer --confirm-command\n"
        "(the package id says 'sdl2' but it ships both SDL2 and SDL3), or re-run the SDK "
        "installer and tick the 'SDL libraries and headers' component.")
endif()

if(NOT EXISTS "${VULKAN_SDK_DIR}/Include/SDL3/SDL_gpu.h" AND NOT EXISTS "${VULKAN_SDK_DIR}/include/SDL3/SDL_gpu.h")
    message(FATAL_ERROR "SDL3 was found but its headers (SDL3/SDL_gpu.h) are missing from the Vulkan SDK. Repair the SDK's SDL component.")
endif()

message(STATUS "SDL3: ${SDL3_VERSION} (${SDL3_DIR})")

# ---------------------------------------------------------------------------
#   File discovery
# ---------------------------------------------------------------------------

# Collects files with the given extensions anywhere under the root, skipping
# hidden folders and build trees. Top-level folders are filtered *before*
# recursing, so build directories inside the root are never scanned.
function(rose_collect out_var)
    set(patterns)
    foreach(extension IN LISTS ARGN)
        list(APPEND patterns "*.${extension}")
    endforeach()

    # Files sitting directly in the root
    set(root_patterns)
    foreach(pattern IN LISTS patterns)
        list(APPEND root_patterns "${CMAKE_SOURCE_DIR}/${pattern}")
    endforeach()
    file(GLOB found CONFIGURE_DEPENDS ${root_patterns})

    # Everything below each eligible top-level folder
    file(GLOB children LIST_DIRECTORIES true "${CMAKE_SOURCE_DIR}/*")

    foreach(child IN LISTS children)
        if(NOT IS_DIRECTORY "${child}")
            continue()
        endif()

        get_filename_component(child_name "${child}" NAME)
        cmake_path(IS_PREFIX child "${CMAKE_BINARY_DIR}" NORMALIZE contains_binary_dir)

        if(child_name MATCHES "^\\." OR contains_binary_dir OR EXISTS "${child}/CMakeCache.txt")
            continue()
        endif()

        set(child_patterns)
        foreach(pattern IN LISTS patterns)
            list(APPEND child_patterns "${child}/${pattern}")
        endforeach()

        file(GLOB_RECURSE child_found CONFIGURE_DEPENDS ${child_patterns})

        # Drop anything inside nested hidden folders or nested build trees
        foreach(file IN LISTS child_found)
            file(RELATIVE_PATH relative "${CMAKE_SOURCE_DIR}" "${file}")
            if(relative MATCHES "(^|/)\\.[^/]*/")
                continue()
            endif()

            set(in_build_tree FALSE)
            get_filename_component(directory "${file}" DIRECTORY)
            while(NOT directory STREQUAL CMAKE_SOURCE_DIR AND NOT directory STREQUAL "")
                if(EXISTS "${directory}/CMakeCache.txt")
                    set(in_build_tree TRUE)
                    break()
                endif()
                get_filename_component(directory "${directory}" DIRECTORY)
            endwhile()

            if(NOT in_build_tree)
                list(APPEND found "${file}")
            endif()
        endforeach()
    endforeach()

    list(SORT found)
    set(${out_var} "${found}" PARENT_SCOPE)
endfunction()

rose_collect(ROSE_SOURCES c)
rose_collect(ROSE_HEADERS h)
rose_collect(ROSE_SHADERS ${ROSE_SHADER_EXTENSIONS})
rose_collect(ROSE_ASSETS  ${ROSE_ASSET_EXTENSIONS})

if(NOT ROSE_SOURCES)
    message(FATAL_ERROR "No .c files were found under '${CMAKE_SOURCE_DIR}'.")
endif()

# Include directories: every folder that holds a header
set(ROSE_INCLUDE_DIRS)
foreach(header IN LISTS ROSE_HEADERS)
    get_filename_component(directory "${header}" DIRECTORY)
    list(APPEND ROSE_INCLUDE_DIRS "${directory}")
endforeach()
list(REMOVE_DUPLICATES ROSE_INCLUDE_DIRS)

# Content root: the deepest folder containing every source, header, shader and
# asset. Runtime files are laid out relative to it next to the executable.
set(ROSE_CONTENT_ROOT)
foreach(file IN LISTS ROSE_SOURCES ROSE_HEADERS ROSE_SHADERS ROSE_ASSETS)
    get_filename_component(directory "${file}" DIRECTORY)
    if(NOT ROSE_CONTENT_ROOT)
        set(ROSE_CONTENT_ROOT "${directory}")
    endif()
    cmake_path(IS_PREFIX ROSE_CONTENT_ROOT "${directory}" NORMALIZE is_inside)
    while(NOT is_inside)
        cmake_path(GET ROSE_CONTENT_ROOT PARENT_PATH ROSE_CONTENT_ROOT)
        cmake_path(IS_PREFIX ROSE_CONTENT_ROOT "${directory}" NORMALIZE is_inside)
    endwhile()
endforeach()

list(LENGTH ROSE_SOURCES source_count)
list(LENGTH ROSE_INCLUDE_DIRS include_count)
list(LENGTH ROSE_SHADERS shader_count)
list(LENGTH ROSE_ASSETS asset_count)
message(STATUS "Found ${source_count} sources, ${include_count} include dirs, "
               "${shader_count} shaders, ${asset_count} assets (content root: ${ROSE_CONTENT_ROOT})")

# ---------------------------------------------------------------------------
#   Executable
# ---------------------------------------------------------------------------

add_executable(${PROJECT_NAME} ${ROSE_SOURCES} ${ROSE_HEADERS})

target_include_directories(${PROJECT_NAME} PRIVATE ${ROSE_INCLUDE_DIRS})

target_compile_options(${PROJECT_NAME} PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>
    $<$<C_COMPILER_ID:MSVC>:/W4 /permissive->
)

target_link_libraries(${PROJECT_NAME} PRIVATE SDL3::SDL3)

if(NOT WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE m)
endif()

# The executable, shaders, assets and SDL3 DLL all live in one directory.
# ($<0:> stops multi-config generators from appending a per-config subfolder.)
set(ROSE_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}")
set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${ROSE_OUTPUT_DIR}$<0:>"
    VS_DEBUGGER_WORKING_DIRECTORY "${ROSE_OUTPUT_DIR}")

# ---------------------------------------------------------------------------
#   Shaders: GLSL -> SPIR-V, mirrored under the output directory
# ---------------------------------------------------------------------------

set(ROSE_SHADER_BINARIES)

foreach(shader IN LISTS ROSE_SHADERS)
    file(RELATIVE_PATH relative "${ROSE_CONTENT_ROOT}" "${shader}")
    set(binary "${ROSE_OUTPUT_DIR}/${relative}.spv")
    get_filename_component(binary_dir "${binary}" DIRECTORY)

    add_custom_command(
        OUTPUT  "${binary}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${binary_dir}"
        COMMAND Vulkan::glslc
                --target-env=vulkan1.0
                -Werror
                $<IF:$<CONFIG:Debug>,-g,-O>
                -o "${binary}"
                "${shader}"
        DEPENDS "${shader}"
        COMMENT "Compiling shader ${relative} -> ${relative}.spv"
        VERBATIM)

    list(APPEND ROSE_SHADER_BINARIES "${binary}")
endforeach()

add_custom_target(${PROJECT_NAME}_shaders
    DEPENDS ${ROSE_SHADER_BINARIES}
    SOURCES ${ROSE_SHADERS})

add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}_shaders)

# ---------------------------------------------------------------------------
#   Runtime assets, mirrored under the output directory
# ---------------------------------------------------------------------------

set(ROSE_ASSET_COPIES)

foreach(asset IN LISTS ROSE_ASSETS)
    file(RELATIVE_PATH relative "${ROSE_CONTENT_ROOT}" "${asset}")
    set(copy "${ROSE_OUTPUT_DIR}/${relative}")

    add_custom_command(
        OUTPUT  "${copy}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${asset}" "${copy}"
        DEPENDS "${asset}"
        COMMENT "Copying asset ${relative}"
        VERBATIM)

    list(APPEND ROSE_ASSET_COPIES "${copy}")
endforeach()

add_custom_target(${PROJECT_NAME}_assets DEPENDS ${ROSE_ASSET_COPIES})
add_dependencies(${PROJECT_NAME} ${PROJECT_NAME}_assets)

# ---------------------------------------------------------------------------
#   Copy the SDL3 runtime DLL next to the executable (Windows)
# ---------------------------------------------------------------------------

if(WIN32)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                $<TARGET_RUNTIME_DLLS:${PROJECT_NAME}> $<TARGET_FILE_DIR:${PROJECT_NAME}>
        COMMAND_EXPAND_LISTS
        VERBATIM)
endif()
