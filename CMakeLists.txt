
cmake_minimum_required(VERSION 3.20)
project(ToasterSandbox LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# main.cpp includes the header-only framework and application in one translation unit.
add_executable(sandbox main.cpp)

# Only the explicit docs target needs Doxygen on PATH.
add_custom_target(docs
    COMMAND doxygen Doxyfile
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Generating Docs/api/index.html"
    VERBATIM
)

target_compile_options(sandbox PRIVATE -Wall -Wextra)

set(app_assets
    assets/fonts/IBMPlexMono-Regular.ttf
    assets/fonts/OFL.txt
    assets/fonts/Inter-Regular.ttf
    assets/fonts/Inter-SemiBold.ttf
    assets/fonts/Inter-LICENSE.txt
    assets/particles/spark_2.png
)

if(EMSCRIPTEN)
    # Native Wasm exceptions must be enabled for both compilation and final linking.
    target_compile_options(sandbox PRIVATE -fwasm-exceptions --use-port=sdl3 --use-port=sdl3_ttf)
    target_link_options(sandbox PRIVATE -fwasm-exceptions --use-port=sdl3 --use-port=sdl3_ttf)
    foreach(asset IN LISTS app_assets)
        # Keep each flag paired with its path when CMake de-duplicates options.
        target_link_options(sandbox PRIVATE "SHELL:--embed-file '${CMAKE_CURRENT_SOURCE_DIR}/${asset}@/${asset}'")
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
    # Mirror the asset path under the native build directory for SDL_GetBasePath().
    foreach(asset IN LISTS app_assets)
        configure_file("${asset}" "${asset}" COPYONLY)
    endforeach()
endif()
