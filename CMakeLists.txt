cmake_minimum_required(VERSION 3.20)
project(ArcticL4D CXX C)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)
set(MH_DIR    ${CMAKE_SOURCE_DIR}/third_party/minihook)

set(TRAINER_SRC
    src/dllmain.cpp src/arctic_exports.cpp
    src/source_bridge.cpp src/game_adapter.cpp
    src/trainer_state.cpp src/arctic_dx9.cpp src/arctic_menu.cpp
    src/game_mem.cpp src/internal_hooks.cpp
    src/features/bhop.cpp src/features/knifebot.cpp
    src/features/aimbot.cpp src/features/esp.cpp
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx9.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${MH_DIR}/src/buffer.c ${MH_DIR}/src/hook.c
    ${MH_DIR}/src/trampoline.c ${MH_DIR}/src/hde/hde64.c)

add_library(L4D2InGame SHARED ${TRAINER_SRC})
target_include_directories(L4D2InGame PRIVATE
    src src/ui third_party/imgui third_party/imgui/backends
    third_party/minihook/include third_party/minihook/src)
target_compile_definitions(L4D2InGame PRIVATE
    NOMINMAX UNICODE _UNICODE ARCTIC_L4D2)
target_link_libraries(L4D2InGame PRIVATE d3d9 imm32 user32 dwmapi)
set_target_properties(L4D2InGame PROPERTIES PREFIX "")
set_source_files_properties(${MH_DIR}/src/hde/hde64.c PROPERTIES LANGUAGE C)

if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    target_sources(L4D2InGame PRIVATE ${MH_DIR}/src/hde/hde32.c)
endif()

add_executable(LoadArctic loader/loader_main.cpp)
target_compile_definitions(LoadArctic PRIVATE NOMINMAX UNICODE _UNICODE)
target_link_options(LoadArctic PRIVATE -municode)
