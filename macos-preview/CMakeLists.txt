cmake_minimum_required(VERSION 3.20)
if(NOT CMAKE_HOST_APPLE)
    message(FATAL_ERROR "This preview requires macOS.")
endif()
project(ArcticL4DPreview LANGUAGES CXX OBJCXX)

find_library(COCOA Cocoa REQUIRED)
find_library(METAL Metal REQUIRED)
find_library(QUARTZCORE QuartzCore REQUIRED)
find_library(METALKIT MetalKit REQUIRED)
find_library(GAMECONTROLLER GameController REQUIRED)

set(imgui "vendor/imgui")
set(preview_fonts
    assets/fonts/Ubuntu-Regular.ttf
    assets/fonts/Ubuntu-Bold.ttf
    assets/fonts/UFL.txt
)
set_source_files_properties(${preview_fonts} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/fonts")
add_executable(arctic-l4d-preview MACOSX_BUNDLE
    main.mm
    menu.cpp
    ${preview_fonts}
    ${imgui}/imgui.cpp
    ${imgui}/imgui_draw.cpp
    ${imgui}/imgui_tables.cpp
    ${imgui}/imgui_widgets.cpp
    ${imgui}/backends/imgui_impl_osx.mm
    ${imgui}/backends/imgui_impl_metal.mm
)
set_target_properties(arctic-l4d-preview PROPERTIES
    OUTPUT_NAME "Arctic Internal"
    MACOSX_BUNDLE_BUNDLE_NAME "Arctic Internal"
    MACOSX_BUNDLE_GUI_IDENTIFIER "local.arctic.l4d2.preview"
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES
    OBJCXX_STANDARD 17 OBJCXX_STANDARD_REQUIRED YES
)
target_include_directories(arctic-l4d-preview PRIVATE ${imgui} ${imgui}/backends)
target_compile_options(arctic-l4d-preview PRIVATE $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
target_link_libraries(arctic-l4d-preview PRIVATE ${COCOA} ${METAL} ${QUARTZCORE} ${METALKIT} ${GAMECONTROLLER})
