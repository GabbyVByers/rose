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

set(PROJECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/project")

add_library(png STATIC "${PROJECT_DIR}/libraries/png/png.c")
target_include_directories(png PUBLIC "${PROJECT_DIR}/libraries/png")

add_library(font STATIC "${PROJECT_DIR}/libraries/font/font.c")
target_include_directories(font PUBLIC "${PROJECT_DIR}/libraries/font")

file(GLOB ROSE_SOURCES CONFIGURE_DEPENDS "${PROJECT_DIR}/rose/source/*.c")

add_library(rose_lib STATIC ${ROSE_SOURCES})
target_include_directories(rose_lib PUBLIC "${PROJECT_DIR}/rose")
target_link_libraries(rose_lib PUBLIC SDL3::SDL3 PRIVATE png font)
if(NOT WIN32)
	target_link_libraries(rose_lib PRIVATE m)
endif()

add_executable(${PROJECT_NAME}
	"${PROJECT_DIR}/main.c"
	"${PROJECT_DIR}/game/atlas.c"
	"${PROJECT_DIR}/game/editor.c"
	"${PROJECT_DIR}/game/map.c"
	"${PROJECT_DIR}/game/names.c"
	"${PROJECT_DIR}/game/scenario.c"
	"${PROJECT_DIR}/game/ui.c"
	"${PROJECT_DIR}/game/view.c"
	"${PROJECT_DIR}/game/world.c"
)
target_link_libraries(${PROJECT_NAME} PRIVATE rose_lib png font)
target_compile_definitions(${PROJECT_NAME} PRIVATE ROSE_PROJECT_DIR="${PROJECT_DIR}")

set_target_properties(${PROJECT_NAME} PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
	VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

file(GLOB SHADER_SOURCES CONFIGURE_DEPENDS
	"${PROJECT_DIR}/shaders/*.vert"
	"${PROJECT_DIR}/shaders/*.frag"
)

set(SHADER_OUTPUTS)
foreach(SHADER ${SHADER_SOURCES})
	get_filename_component(SHADER_NAME "${SHADER}" NAME)
	set(SHADER_OUTPUT "${CMAKE_BINARY_DIR}/shaders/${SHADER_NAME}.spv")
	add_custom_command(
		OUTPUT "${SHADER_OUTPUT}"
		COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/shaders"
		COMMAND ${GLSLC} "${SHADER}" -o "${SHADER_OUTPUT}"
		DEPENDS "${SHADER}"
		COMMENT "Compiling shader ${SHADER_NAME}"
		VERBATIM
	)
	list(APPEND SHADER_OUTPUTS "${SHADER_OUTPUT}")
endforeach()

add_custom_target(shaders DEPENDS ${SHADER_OUTPUTS})
add_dependencies(${PROJECT_NAME} shaders)

add_custom_target(assets
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
		"${PROJECT_DIR}/assets" "${CMAKE_BINARY_DIR}/assets"
	VERBATIM
)
add_dependencies(${PROJECT_NAME} assets)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"$<TARGET_FILE:SDL3::SDL3-shared>" "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
	VERBATIM
)

