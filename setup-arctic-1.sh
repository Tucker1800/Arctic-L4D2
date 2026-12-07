#!/usr/bin/env bash
# Arctic-L4D part 1: skeleton, vendors, CMake build system, loader, docs
set -euo pipefail

ROOT="$HOME/Documents/GitHub/Arctic-L4D"
echo "==> Creating $ROOT"
mkdir -p "$ROOT"/{src/ui,loader,third_party,cmake,bin,dist,docs}

# ---------- vendors ----------
if [[ ! -f "$ROOT/third_party/imgui/imgui.h" ]]; then
  echo "==> Vendoring Dear ImGui"
  git clone --depth 1 --branch v1.90.4 https://github.com/ocornut/imgui \
    "$ROOT/third_party/imgui"
fi
if [[ ! -f "$ROOT/third_party/minihook/include/MinHook.h" ]]; then
  echo "==> Vendoring MinHook"
  git clone --depth 1 https://github.com/TsudaKageyu/minhook \
    "$ROOT/third_party/minihook"
fi

w() { # w <relative-path>; reads stdin
  local p="$ROOT/$1"; mkdir -p "$(dirname "$p")"
  cat > "$p"; echo "    wrote $1"
}

# ---------- CMakeLists (works natively on mac; cross-targets Windows) ----------
w CMakeLists.txt <<'EOF'
cmake_minimum_required(VERSION 3.20)
project(ArcticL4D CXX C)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/third_party/imgui)
set(MH_DIR    ${CMAKE_SOURCE_DIR}/third_party/minihook)

set(TRAINER_SRC
    src/dllmain.cpp src/arctic_exports.cpp
    src/source_bridge.cpp src/game_adapter.cpp
    src/trainer_state.cpp src/arctic_dx9.cpp src/arctic_menu.cpp
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx9.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${MH_DIR}/src/buffer.c ${MH_DIR}/src/hook.c
    ${MH_DIR}/src/trampoline.c ${MH_DIR}/src/hde/hde64.c)

add_library(L4D2InGame SHARED ${TRAINER_SRC})
target_include_directories(L4D2InGame PRIVATE
    src third_party/imgui third_party/imgui/backends
    third_party/minihook/include third_party/minihook/src)
target_compile_definitions(L4D2InGame PRIVATE
    WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE ARCTIC_L4D2)
target_link_libraries(L4D2InGame PRIVATE d3d9 imm32 user32)
set_target_properties(L4D2InGame PROPERTIES PREFIX "")
set_source_files_properties(${MH_DIR}/src/hde/hde64.c PROPERTIES LANGUAGE C)

# x86 (Win32) flavour of MinHook's disassembler when cross-building 32-bit
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    target_sources(L4D2InGame PRIVATE ${MH_DIR}/src/hde/hde32.c)
endif()

add_executable(LoadArctic loader/loader_main.cpp)
target_compile_definitions(LoadArctic PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
EOF

w cmake/mingw-win32.toolchain.cmake <<'EOF'
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)
set(CMAKE_C_COMPILER   i686-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER i686-w64-mingw32-g++)
set(CMAKE_RC_COMPILER  i686-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH /usr/local /opt/homebrew)
EOF

w cmake/mingw-win64.toolchain.cmake <<'EOF'
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER   x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER  x86_64-w64-mingw32-windres)
set(CMAKE_FIND_ROOT_PATH /usr/local /opt/homebrew)
EOF

# ---------- build.sh ----------
w build.sh <<'EOF'
#!/usr/bin/env bash
# Cross-builds the Win32 trainer DLL (retail L4D2 is 32-bit) and the x64 loader.
set -euo pipefail
cd "$(dirname "$0")"
command -v i686-w64-mingw32-g++ >/dev/null || {
  echo "Missing mingw-w64. Install with: brew install mingw-w64"; exit 1; }

for combo in "win32 i686-w64-mingw32" "win64 x86_64-w64-mingw32"; do
  set -- $combo; tag=$1; cc=$2
  echo "==> Configuring $tag"
  cmake -S . -B "build-$tag" \
    -DCMAKE_TOOLCHAIN_FILE="cmake/mingw-${tag}.toolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build "build-$tag" -j "$(sysctl -n hw.ncpu)"
done
cp build-win32/L4D2InGame.dll  dist/"L4D2 InGame.dll"
cp build-win64/LoadArctic.exe  dist/LoadArctic.exe
echo "==> Done: dist/L4D2 InGame.dll + dist/LoadArctic.exe"
EOF
chmod +x "$ROOT/build.sh"

# ---------- loader (Win PE exe, so built with mingw above) ----------
w loader/loader_main.cpp <<'EOF'
// Arctic loader - classic LoadLibraryW remote-thread injection, ported from
// the Arctic-Icarus loader contract. Detects target bitness, picks DLL.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#include <cstdio>

static DWORD FindPid(const wchar_t* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do { if (_wcsicmp(pe.szExeFile, exe) == 0) { pid = pe.th32ProcessID; break; } }
        while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

int wmain(int argc, wchar_t** argv) {
    const wchar_t* exe = argc > 1 ? argv[1] : L"left4dead2.exe";
    DWORD pid = FindPid(exe);
    if (!pid) { fwprintf(stderr, L"[arctic] %s not running - launch the game first.\n", exe); return 1; }

    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION |
                           PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
                           PROCESS_VM_WRITE | PROCESS_VM_READ, FALSE, pid);
    if (!h) { fwprintf(stderr, L"[arctic] OpenProcess failed - run as admin?\n"); return 2; }

    BOOL wow = FALSE; IsWow64Process(h, &wow);
    const wchar_t* arch = wow ? L"win32" : L"win64";

    wchar_t self[MAX_PATH]; GetModuleFileNameW(nullptr, self, MAX_PATH);
    wchar_t dir[MAX_PATH]; wcscpy_s(dir, self);
    wchar_t* s = dir + wcslen(dir);
    while (s > dir && *s != L'\\') --s; *s = 0;         // ...\dist
    wchar_t dll[MAX_PATH];
    swprintf(dll, MAX_PATH, L"%s\\%s L4D2InGame.dll", dir, arch);
    if (GetFileAttributesW(dll) == INVALID_FILE_ATTRIBUTES) {
        fwprintf(stderr, L"[arctic] missing %s\n", dll); CloseHandle(h); return 3;
    }
    fwprintf(stdout, L"[arctic] pid=%lu -> %s\n", pid, dll);

    SIZE_T bytes = (wcslen(dll) + 1) * sizeof(wchar_t);
    void* mem = VirtualAllocEx(h, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!mem || !WriteProcessMemory(h, mem, dll, bytes, nullptr)) {
        fwprintf(stderr, L"[arctic] write failed\n"); CloseHandle(h); return 4;
    }
    auto pLoad = (LPTHREAD_START_ROUTINE)GetProcAddress(
        GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HANDLE th = CreateRemoteThread(h, nullptr, 0, pLoad, mem, 0, nullptr);
    if (!th) { fwprintf(stderr, L"[arctic] remote thread failed\n"); CloseHandle(h); return 5; }
    WaitForSingleObject(th, 8000);
    DWORD base = 0; GetExitCodeThread(th, &base);
    CloseHandle(th); VirtualFreeEx(h, mem, 0, MEM_RELEASE); CloseHandle(h);
    if (!base) { fwprintf(stderr, L"[arctic] LoadLibrary returned 0 (crashed? check sidebar)\n"); return 6; }
    fwprintf(stdout, L"[arctic] injected @ 0x%p  |  INSERT = menu, END = unload\n", (void*)(uintptr_t)base);
    return 0;
}
#else
#endif
EOF
# (loader wmain guard shim removed: native entry for mingw console apps)
sed -i '' '/^#else$/,/^#endif$/d; /^#else$/d' "$ROOT/loader/loader_main.cpp" 2>/dev/null || true

# ---------- docs ----------
w docs/BUILD-OFFSETS.md <<'EOF'
# Arctic-L4D build offsets

Mirror of the Arctic-Icarus offset-audit workflow. Most features need NO
offsets: they ride `IVEngineClient::ClientCmd_Unrestricted` (official path,
update-proof). Single tuning point is `src/engine_abi.hpp`:

- `IDX_CLIENTCMD_UNRESTRICTED` - community-reported vtable slot for
  `VEngineClient013` is 105. Re-verify after engine updates by dumping the
  interface vtable and counting to `ClientCmd_Unrestricted`.
- `IDX_IS_CONNECTED` - guarded with SEH; a bad value only silences the trainer.

Netvar-backed memory features are intentionally absent until audited - add
them behind `state::flags.memFeatures` (currently reserved=false).
EOF

cat <<DONE

============================================================
Part 1 complete. Run:  ./setup-arctic-2.sh   (sources), then:  ./build.sh
============================================================
DONE