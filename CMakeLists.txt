
cmake_minimum_required(VERSION 3.20)
project(ToasterSandbox LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Build the vendored yyjson 0.12.0 implementation once per toolchain.
add_library(yyjson STATIC third_party/yyjson/yyjson.c)
target_include_directories(yyjson SYSTEM PUBLIC third_party/yyjson)

# main.cpp includes the header-only framework and application in one translation unit.
add_executable(sandbox main.cpp)
target_link_libraries(sandbox PRIVATE yyjson)

# Exercise the wrapper without starting SDL or changing normal editor startup.
add_executable(json-check EXCLUDE_FROM_ALL tests/Json.cpp)
target_link_libraries(json-check PRIVATE yyjson)
target_compile_options(json-check PRIVATE -Wall -Wextra)
# Use the actual sprite configuration without launching the editor.
add_executable(serialization-check EXCLUDE_FROM_ALL tests/Serialization.cpp)
target_link_libraries(serialization-check PRIVATE yyjson)
target_compile_options(serialization-check PRIVATE -Wall -Wextra)
add_executable(scene-check EXCLUDE_FROM_ALL tests/SceneSerialization.cpp)
target_link_libraries(scene-check PRIVATE yyjson)
target_compile_options(scene-check PRIVATE -Wall -Wextra)
add_executable(async-check EXCLUDE_FROM_ALL tests/Async.cpp)
target_compile_options(async-check PRIVATE -Wall -Wextra)
# Exercise reflected calls on real widgets with a surface text engine.
add_executable(action-check EXCLUDE_FROM_ALL tests/Actions.cpp)
target_compile_options(action-check PRIVATE -Wall -Wextra)
if(EMSCRIPTEN)
    target_compile_options(async-check PRIVATE -fwasm-exceptions)
    target_link_options(async-check PRIVATE -fwasm-exceptions -sEXIT_RUNTIME=1)
    target_compile_options(json-check PRIVATE -fwasm-exceptions)
    target_link_options(json-check PRIVATE -fwasm-exceptions -sEXIT_RUNTIME=1)
    foreach(check IN ITEMS serialization-check scene-check action-check)
        target_compile_options(${check} PRIVATE -fwasm-exceptions --use-port=sdl3 --use-port=sdl3_ttf)
        target_link_options(${check} PRIVATE -fwasm-exceptions --use-port=sdl3 --use-port=sdl3_ttf -sEXIT_RUNTIME=1)
    endforeach()
    set(action_font "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/Inter-Regular.ttf")
    target_link_options(action-check PRIVATE "SHELL:--embed-file '${action_font}@/assets/fonts/Inter-Regular.ttf'")
    set_property(TARGET action-check APPEND PROPERTY LINK_DEPENDS "${action_font}")
    set(spark "${CMAKE_CURRENT_SOURCE_DIR}/assets/particles/spark_2.png")
    target_link_options(scene-check PRIVATE "SHELL:--embed-file '${spark}@/assets/particles/spark_2.png'")
    set_property(TARGET scene-check APPEND PROPERTY LINK_DEPENDS "${spark}")
    set_target_properties(scene-check PROPERTIES SUFFIX ".html")
endif()

# Only the explicit docs target needs Doxygen on PATH.
add_custom_target(docs
    COMMAND doxygen Doxyfile
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Generating Docs/api/index.html"
    VERBATIM
)

target_compile_options(sandbox PRIVATE -Wall -Wextra)

# The same assets-relative IDs work in the native folder and the web filesystem.
file(GLOB_RECURSE app_assets CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
    "assets/*")

if(EMSCRIPTEN)
    # Native Wasm exceptions must be enabled for both compilation and final linking.
    target_compile_options(sandbox PRIVATE -fwasm-exceptions --use-port=sdl3 --use-port=sdl3_ttf)
    target_link_options(sandbox PRIVATE -fwasm-exceptions --use-port=sdl3 --use-port=sdl3_ttf)
    # Embed the directory once so the command line stays short as the library grows.
    target_link_options(sandbox PRIVATE "SHELL:--embed-file '${CMAKE_CURRENT_SOURCE_DIR}/assets@/assets'")
    # Removing a file must also trigger a relink.
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/embedded-assets.txt" CONTENT "${app_assets}")
    set_property(TARGET sandbox APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/embedded-assets.txt")
    foreach(asset IN LISTS app_assets)
        set_property(TARGET sandbox APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${asset}")
    endforeach()
	target_link_options(sandbox PRIVATE
		--shell-file "${CMAKE_CURRENT_SOURCE_DIR}/shell.html"
	)

	set_property(TARGET sandbox APPEND PROPERTY
		LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shell.html"
	)
    # Generate an HTML page alongside JavaScript and WebAssembly.
    set_target_properties(sandbox PROPERTIES SUFFIX ".html")
else()
    find_package(SDL3 3.4 REQUIRED)
    find_package(SDL3_ttf REQUIRED)
    target_link_libraries(sandbox PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)
    target_link_libraries(serialization-check PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)
    target_link_libraries(scene-check PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)
    target_link_libraries(action-check PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf)
    # Only prune files previously copied by this build. Leave unrelated output alone.
    set(asset_list "${CMAKE_CURRENT_BINARY_DIR}/packaged-assets.txt")
    if(EXISTS "${asset_list}")
        file(STRINGS "${asset_list}" previous_assets ENCODING UTF-8)
        foreach(asset IN LISTS previous_assets)
            if(NOT asset IN_LIST app_assets AND asset MATCHES "^assets/" AND
               NOT asset MATCHES "[.][.]" AND NOT asset MATCHES ":")
                file(REAL_PATH "${CMAKE_CURRENT_BINARY_DIR}/${asset}" previous_path)
                set(output_root "${CMAKE_CURRENT_BINARY_DIR}/assets")
                cmake_path(IS_PREFIX output_root "${previous_path}" NORMALIZE inside_assets)
                if(inside_assets AND NOT IS_DIRECTORY "${previous_path}")
                    file(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/${asset}")
                endif()
            endif()
        endforeach()
    endif()
    file(WRITE "${asset_list}" "")
    # Mirror the asset path under the native build directory for SDL_GetBasePath().
    foreach(asset IN LISTS app_assets)
        configure_file("${asset}" "${asset}" COPYONLY)
        file(APPEND "${asset_list}" "${asset}\n")
    endforeach()
endif()
