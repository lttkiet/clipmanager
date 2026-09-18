# ClipManager

A cross-platform (Windows / Linux) system-tray clipboard manager written in C++ with Qt 6.

## Features

- Captures **text**, **images**, and **file** copies automatically (watches `QClipboard::dataChanged`)
- SQLite-backed history with pinned favorites that survive eviction
- History cap (default 100 unpinned items, configurable in Settings)
- Searchable history popup (toggle with the global **Ctrl+Alt+V** by default)
- Auto format detection:
  - **JSON** — validates, pretty-prints, and shows a preview
  - **Colors** — `#hex`, `rgb()/rgba()`, `hsl()/hsla()`, named colors → swatch preview + normalized form
  - **Rich HTML** — extracts and stores the plain text alongside the original HTML
- Click an item to copy it back to the clipboard; Enter / double-click copies **and** pastes it via simulated **Ctrl+V**
- Pin (never evicted) and delete controls per row
- Single-instance guard, starts hidden in the tray

## Layout

```
src/
  main.cpp             app bootstrap, single-instance lock, wiring
  db/                  Item + SQLite layer (QUERY schema below)
  format/              format detection: JSON, colors, rich-HTML -> plain
  app/                 ClipboardMonitor, TrayController, HotkeyManager
  ui/                  HistoryWindow + delegate/model, SettingsDialog
  util/                AppPaths, KeySender + native key mapping
tests/                 headless unit tests (format, db, monitor pipeline)
resources/             tray icon
```

### SQLite schema (stored at the platform app-data dir)

```sql
items(id, created_at, updated_at, kind, format, text, html,
      image_path, thumbnail_path, content_hash UNIQUE, pinned)
item_files(item_id -> items.id CASCADE, idx, path)
settings(key, value)
```

Re-copying identical content bumps the item to the top instead of duplicating
(`content_hash`). Non-pinned items beyond the cap are evicted; PNGs/thumbnails
belonging to deleted rows are garbage-collected.

## Build

Requires **CMake ≥ 3.21**, **ninja** (optional) and **Qt 6** (`Core`, `Gui`,
`Widgets`, `Sql`, `Svg`).

### Linux

Set `CMAKE_PREFIX_PATH` to your Qt installation (this repo's dev preset points
at a conda Qt), then:

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/qt
cmake --build build
QT_QPA_PLATFORM=offscreen ./build/clipmanager_tests   # headless tests

./build/clipmanager                                   # tray app
```

Paste simulation (`Ctrl+V` injection) uses XTEST and is auto-detected; on
machines without XTEST headers/libs it degrades to copy-only.

### Windows (MSVC)

```sh
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:\Qt\6.x\msvc2022_64
cmake --build build --config Release
```

Deploy with the Qt tool:

```sh
windeployqt --release build\Release\clipmanager.exe
```

## Platform notes / limitations

- **Global hotkey**
  - Windows: `RegisterHotKey` (works everywhere).
  - Linux/X11: `XGrabKey` on the root window.
  - **Wayland: not supported** (the compositor owns global grabs). The tray
    menu and a `WA_` tray click fall back to toggling the window. A default
    `Ctrl+Alt+V` is registered only when X11 is available.
- **Paste simulation** (`Enter`) relies on XTEST on X11; on Wayland it degrades
  to copy-only.
- **Alt / Super modifier mapping** on X11 assumes the conventional `Mod1`/`Mod4`
  layout; unusual keymaps may need a different hotkey.
- System tray icons are optional on Linux desktops; if no tray exists ClipManager
  shows the history window on start instead.

## Configuration

Settings are stored in the SQLite `settings` table (via the `Settings` tray
dialog): `max_items`, `hotkey`, `paste_on_enter`, `start_hidden`.