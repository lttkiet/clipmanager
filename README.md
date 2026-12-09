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
- Click an item, press **Enter**, or double-click to paste it into the previously active app
- Navigate the popup with **Up**/**Down**; press **Escape** or click outside it to close it
- Pin (never evicted) and delete controls per row
- Single-instance guard, starts hidden in the tray

## Using clipboard history

- Search text, file paths, or formats such as `json`. Use **Pinned only** to narrow the list; **Reset filters** restores all items when a search has no matches.
- Pinned items appear in their own section above recent copies. Search and filter choices stay in place when you reopen the popup.
- Use **Up/Down** to select, **Enter** to paste, **Ctrl+C** to copy without pasting, **Ctrl+P** to pin or unpin, **Ctrl+F** to focus search, and **Escape** to close.
- Hover over or select a row to reveal its pin and delete controls. **Delete** removes a selected item when the list has keyboard focus, after confirmation.
- Open **Settings** from the tray menu to change history limits, the global shortcut, Enter behavior, and startup preferences. Turn off **Paste when I press Enter** for copy-only Enter behavior. Clicking an item still pastes it.
- Clearing unpinned history requires confirmation and keeps pinned items.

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

Install Qt 6 development packages, X11 headers, and (optionally) XTEST, then
configure and build:

```sh
sudo apt install cmake ninja-build pkg-config qt6-base-dev qt6-svg-dev libx11-dev libxtst-dev
cmake -S . -B build -G Ninja
cmake --build build

./build/clipmanager                                   # tray app
```

Paste simulation (`Ctrl+V` injection) uses XTEST and is auto-detected; on
machines without XTEST headers/libs it degrades to copy-only.

### Windows

Build with an MSVC-matched Qt installation:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.x\msvc2022_64
cmake --build build --parallel
```

Create a portable runtime directory with Qt and compiler DLLs:

```powershell
windeployqt --release --compiler-runtime --no-translations build\clipmanager.exe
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

Settings are stored in the SQLite `settings` table through the tray dialog.
