cmake_minimum_required(VERSION 3.26)
project(rose LANGUAGES C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

if(DEFINED ENV{VULKAN_SDK})
	file(TO_CMAKE_PATH "$ENV{VULKAN_SDK}" VULKAN_SDK_DIR)
	list(APPEND CMAKE_PREFIX_PATH "${VULKAN_SDK_DIR}")
endif()

find_package(SDL3 CONFIG REQUIRED COMPONENTS SDL3-shared)

find_program(GLSLC glslc HINTS "${VULKAN_SDK_DIR}/Bin" "${VULKAN_SDK_DIR}/bin" REQUIRED)

add_library(font STATIC libraries/font/font.c)
target_include_directories(font PUBLIC libraries/font)

add_library(png STATIC libraries/png/png.c)
target_include_directories(png PUBLIC libraries/png)

add_executable(rose
	source/main.c
	source/atlas.c
	source/capitals.c
	source/editor.c
	source/gpu.c
	source/gui.c
	source/input.c
	source/json.c
	source/map.c
	source/maths.c
	source/memory.c
	source/names.c
	source/scenario.c
	source/settings.c
	source/view.c
	source/world.c
)
target_link_libraries(rose PRIVATE SDL3::SDL3 font png)
target_compile_definitions(rose PRIVATE GAME_FOLDER="${CMAKE_CURRENT_SOURCE_DIR}")

file(GLOB SHADERS CONFIGURE_DEPENDS shaders/*.vert shaders/*.frag)

foreach(SHADER ${SHADERS})
	get_filename_component(SHADER_NAME "${SHADER}" NAME)
	set(COMPILED_SHADER "${CMAKE_BINARY_DIR}/shaders/${SHADER_NAME}.spv")
	add_custom_command(
		OUTPUT "${COMPILED_SHADER}"
		COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/shaders"
		COMMAND ${GLSLC} "${SHADER}" -o "${COMPILED_SHADER}"
		DEPENDS "${SHADER}"
		COMMENT "Compiling shader ${SHADER_NAME}"
		VERBATIM
	)
	target_sources(rose PRIVATE "${COMPILED_SHADER}")
endforeach()

add_custom_command(TARGET rose POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:rose>"
	VERBATIM
)
