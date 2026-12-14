# Arctic Internal macOS preview

The standalone Dear ImGui preview uses the Arctic-CS2 charcoal and pink theme, floating icon navigation, two-column cards, and footer profile picker. Gameplay, Director / Spawns, and Visuals contain editable mock controls. Configurations supports in-memory profiles and clipboard transfer of preview settings. Reset settings restores the selected session default. Preview state resets when the window closes.

## Build and run

Install Apple Command Line Tools (`xcode-select --install` if needed), then run these commands from the Arctic-L4D root in Terminal.

```sh
brew install cmake glfw
cmake -S macos-preview -B macos-preview/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix glfw)"
cmake --build macos-preview/build --parallel
./macos-preview/build/arctic-l4d-preview
```

The optional `--smoke-test` argument opens a window, renders one Metal frame, and exits. Run it from a logged-in macOS desktop session.


The preview copies the shared Arctic-Icarus control, theme, and metrics headers under `shared/`. Its compatible Dear ImGui and macOS backends are under `vendor/imgui/`.

Use **F1** to show or hide the menu. The screen-space watermark stays visible while the menu is hidden if Show watermark is enabled. **Visuals → Enable ESP** enables the sample overlay inside the Visuals page and updates the footer status.

Pass `--settings` to open directly to the Settings page. Profiles include appearance controls. Overwriting a profile keeps its prior save as a session backup.

Drag a group heading to move the group to the opposite column or stack it above or below the other group. Layouts are independent per page and last for the current session. Load saved profiles from Settings.

The header search finds controls across pages. Select a result to open its page.

**Select config** in the footer opens above the button, like the CS2 menu. Choose a profile to load it without leaving the current page, or use the popup to save or reset the current preview settings.
