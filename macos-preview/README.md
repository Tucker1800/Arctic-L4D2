# Arctic Internal macOS preview

The standalone Dear ImGui preview uses the shared Arctic charcoal and pink shell, Icarus canvas proportions and Ubuntu fonts, a left icon dock, two-column cards, and the CS2-style footer profile picker. Gameplay, Director / Spawns, and Visuals contain editable mock controls. Configurations supports in-memory profiles and clipboard transfer of preview settings. Reset settings restores the selected session default. Preview state resets when the window closes.

## Build and run

Install Apple Command Line Tools (`xcode-select --install` if needed), then run these commands from the Arctic-L4D root in Terminal.

```sh
brew install cmake
cmake -S macos-preview -B macos-preview/build -DCMAKE_BUILD_TYPE=Release
cmake --build macos-preview/build --parallel
open "macos-preview/build/Arctic Internal.app"
```

The native app uses Cocoa and MetalKit, like the other Arctic Mac previews. To open directly to Profile → Appearance or render the Config tab, use the executable inside the app bundle in a logged-in macOS desktop session.

```sh
"macos-preview/build/Arctic Internal.app/Contents/MacOS/Arctic Internal" --settings
"macos-preview/build/Arctic Internal.app/Contents/MacOS/Arctic Internal" --config --smoke-test
```


The preview copies the shared Arctic-Icarus control, theme, and metrics headers under `shared/`. Its compatible Dear ImGui and macOS backends are under `vendor/imgui/`.

Use **F1** or **Insert** to show or hide the menu. Drag the header to move the panel. The screen-space watermark stays visible while the menu is hidden if Show watermark is enabled. **Visuals → Enable ESP** enables the sample overlay inside the Visuals page and updates the footer status.

Profiles include appearance controls. Overwriting a profile keeps its prior save as a session backup.

Drag a group heading to move the group to the opposite column or stack it above or below the other group. Layouts are independent per page and last for the current session. Load saved profiles from Settings.

The header search finds controls across pages. Select a result to open its page.

**Select config** in the footer opens above the button, like the CS2 menu. Choose a profile to load it without leaving the current page, or use the popup to save or reset the current preview settings.

The avatar opens the Icarus-style profile popup. Choose Appearance or Config to open the hidden Profile page. The footer selector remains a separate quick-config popup.

Open **Feature Library** from the dock, or pass `--library` to open it directly. Its search and category list filter the read-only reference for the L4D2 mock controls.
