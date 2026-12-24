# Astraeus Architecture

This document explains how Astraeus is put together: what the pieces are, how they talk to each other, and where to make changes. For installation, usage and configuration, see the [README](README.md).

Astraeus is a Wayland desktop shell written in C++20 with Qt 6 and QML. It targets Arch Linux and currently ships a Hyprland backend. Compositor support sits behind a small base class, so other compositors can be added without touching the QML or the rest of the C++. A thin C++ backend talks to the system (the compositor, PipeWire, sysfs, systemd-style session tools) and exposes state to a QML frontend that draws everything.

## Contents

1. [Big picture](#big-picture)
2. [Repository layout](#repository-layout)
3. [Build system](#build-system)
4. [Process model and entry points](#process-model-and-entry-points)
5. [C++ to QML object model](#c-to-qml-object-model)
6. [Backend subsystems](#backend-subsystems)
7. [QML frontend](#qml-frontend)
8. [Popup lifecycle](#popup-lifecycle)
9. [Conventions](#conventions)
10. [Extending Astraeus](#extending-astraeus)
11. [Development workflow](#development-workflow)

## Big picture

The design rules that shape most of the code:

- **State lives in C++, presentation lives in QML.** QML never shells out or parses anything. It reads properties and calls `Q_INVOKABLE` methods.
- **The monitor name is the shared key.** The compositor reports names like `DP-1`, which equal `QScreen::name()` under Wayland. The same string identifies a monitor in the compositor state, the per-screen bar windows, the IPC protocol and `LayerShell`. Nothing is hardcoded to a particular monitor.
- **QML and shared C++ never name a specific compositor.** They talk to the abstract `Compositor` class. Everything that is specific to Hyprland (or any future compositor) lives in that compositor's own backend class.
- **Every backend emits change signals only when a value really changed.** QML bindings are never woken for no-op updates.
- **Bursts of events are coalesced.** Compositor events, `pactl` events and file watcher events all go through a zero or short interval single-shot timer before triggering a refresh.

## Repository layout

```
CMakeLists.txt            `astra_lib` (static, with the QML module) and `astra`
cmake/
  GenerateVersionHeader.cmake   writes Version.hpp from git
justfile                  developer task runner
tools/                    build, run, format and lint scripts
src/
  main.cpp                entry point, picks run / config / popup mode
  cli/                    argument parsing and the non-shell commands
  core/                   Config (TOML) and Log (message handler)
  compositor/             Compositor base class, factory, and one class per backend (Hyprland)
  ipc/                    shell-side socket server and the wire protocol
  shell/                  LayerShell helper (wlr-layer-shell via LayerShellQt)
  system/                 Audio, AppLibrary, Battery, Brightness, Network, Notifications, PowerActions
qml/
  Shell.qml               root: one Bar and one AppLauncher per screen
  Theme.qml               design tokens (singleton)
  Bar/                    the bar and one folder per widget
  Launcher/               the app launcher window
  Components/             BarWidget, BarPopup, HorizontalSlider
```

## Build system

`CMakeLists.txt` defines a static library, `astra_lib`, which holds everything except `main.cpp` (including the one QML module), and the executable `astra`, which links it. Tests in `tests/` link the same library.

- **Dependencies:** Qt 6.5+ (Core, Gui, Network, Qml, Quick), LayerShellQt, KF6 NetworkManagerQt, and toml++ 3.5.1. toml++ comes from the system if found, otherwise it is fetched with `FetchContent` at configure time.
- **QML module:** `qt_add_qml_module(astra_lib URI Astraeus ...)`. Both the C++ classes that carry `QML_ELEMENT` and every `.qml` file are listed explicitly in `SOURCES` and `QML_FILES`. Of the compositor files, only `Compositor.hpp/.cpp` belong here, because only the base class is exposed to QML. **A new QML file or a new QML-exposed C++ class must be added to this list**, or it will not be part of the module.
- **Plain sources:** `main.cpp`, `cli/*.cpp`, `core/Log.cpp`, `compositor/CompositorFactory.cpp` and each compositor backend (for example `compositor/Hyprland.cpp`) are compiled as ordinary sources and are not exposed to QML. AUTOMOC still processes their `Q_OBJECT` classes. 
- **Singletons in QML:** `Theme.qml` is marked with `QT_QML_SINGLETON_TYPE` so that `pragma Singleton` takes effect.
- **Version header:** `cmake/GenerateVersionHeader.cmake` writes `build/generated/Version.hpp` (defining `ASTRA_VERSION`) from git. It runs once at configure time, so IDEs and clangd find the header, and again as the `astra_version` target on every build. The script only rewrites the file when the content changes, which avoids needless rebuilds.
- **Defaults:** C++20 with extensions off, `compile_commands.json` exported, `Release` unless told otherwise (the `tools/build.sh` script defaults to `Debug` instead).

## Process model and entry points

`main()` handles three modes. Argument parsing happens first and needs no application object.

1. `QCoreApplication::setApplicationName` and version are set, then `cli::parseArgs` runs. `--help`, `--version` and usage errors come back as `Args::early_exit` and `main()` returns immediately.
2. `log::init()` installs the log handler.
3. The command is dispatched:

| Command | What runs | Application object |
| --- | --- | --- |
| `run` (default) | `runShell()`: the actual shell | `QGuiApplication` |
| `config open` / `config validate` | `cli::runConfigCommand` | none |
| `open` / `close` / `toggle <target>` | `cli::runPopupCommand`, a client of the running shell | `QCoreApplication` |

### CLI grammar

```
astra [options] [command]

run                      start the shell (default)
config open              open the config file in $EDITOR
config validate          check the config file for errors
open <target>            open a popup, e.g. volume
close <target>           close a popup
toggle <target>          open if closed, close if open

-m, --monitor <name>     monitor for open/close/toggle (default: focused)
-h, --help, -v, --version
```

`config validate` calls the static `Config::load()` and exits non-zero on a missing file, a parse error, or any warning. `config open` splits `$EDITOR` with `QProcess::splitCommand`, so values like `code --wait` work.

### Shell startup (`runShell`)

The order matters:

1. Default `QT_QPA_PLATFORM` to `wayland` if unset.
2. Create the `QGuiApplication` and set the icon theme (`breeze`).
3. Call `astra::createCompositor()` and keep the returned `std::unique_ptr<Compositor>` alive for the whole run. Then construct `astra::Ipc` as a stack object and call `ipc.listen()`.
4. Create the `QQmlApplicationEngine`, exit with code 1 if the root object fails to create, and load `Astraeus/Shell`.
5. Run the event loop.

The compositor and `Ipc` are built before the engine because they are *injected* into QML (see the next section) and because `Ipc` needs `Compositor::instance()` from C++. The compositor is declared before the engine so that it is destroyed after it.

## C++ to QML object model

Every backend class is a QML singleton, but there are two ownership styles.

| Class | Created by | How QML gets it |
| --- | --- | --- |
| `Compositor` (base type of the active backend) | `main()`, through `createCompositor()` | static `Compositor::create()` returns the existing instance and marks it `CppOwnership` |
| `Ipc` | `main()` | same pattern |
| `Config` | QML engine, on first use | default singleton construction |
| `Audio` | QML engine, on first use | default singleton construction |
| `AppLibrary` | QML engine, on first use | default singleton construction |
| `Brightness` | QML engine, on first use | default singleton construction |
| `Battery` | QML engine, on first use | default singleton construction |
| `Network` | QML engine, on first use | default singleton construction |
| `Notifications` | QML engine, on first use | default singleton construction |
| `LayerShell` | QML engine, on first use | default singleton construction (all methods are `static`) |
| `PowerActions` | QML engine, on first use | default singleton construction (all methods are `static`) |
| `Theme` | QML engine | `pragma Singleton` in `Theme.qml` |

Why the split: the compositor and `Ipc` must exist before QML loads and must be reachable from C++ (`Compositor::instance()`, `Ipc::s_instance`). The rest are only ever needed by QML, so letting the engine own them is simplest. Because engine-created singletons are lazy, a service such as `Audio` only starts its subprocesses once a QML file first references it.

`LayerShell` and `PowerActions` have no state. They are singletons only so QML can call `LayerShell.configureBar(...)` as a namespaced function.

## Backend subsystems

### Config (`src/core/Config.*`)

Reads `$XDG_CONFIG_HOME/astraeus/config.toml` (default `~/.config/astraeus/config.toml`) with toml++.

- A commented default file is written on first run, using `QSaveFile` so a crash cannot leave half a file.
- Current schema: `bar.position` (`"top"` or `"bottom"`) and `bar.timeFormat` (a Qt date/time format).
- **Live reload.** A `QFileSystemWatcher` watches both the file and its directory, feeding a 100 ms debounce timer. The directory is watched because editors often save by writing a temp file and renaming it, which drops the file watch. `watchPaths()` re-adds the watches after every reload.
- **Validation.** `Config::load(path)` is static, side-effect free and does not log. It returns a `LoadResult` with a status (`Ok`, `Missing`, `ParseError`), the parsed values, and a list of warnings for rejected values. The same function backs both live reload and `astra config validate`.
- **Failure behavior.** A syntax error keeps the previous values. A bad single value falls back to that field's default and adds a warning.
- **Applying.** `applyBar()` compares old and new and emits `barPositionChanged` / `barTimeFormatChanged` only for fields that changed. QML reads these as `Config.barPosition` and `Config.barTimeFormat`.

### Logging (`src/core/Log.*`)

`log::init()` installs a Qt message handler, so everything is captured: `qCDebug` and friends, Qt's own warnings, and QML `console.log`.

- **Categories:** `astra.app`, `astra.cli`, `astra.ipc`, `astra.config`, `astra.hyprland`, `astra.layershell`, `astra.launcher`, `astra.audio`, `astra.battery`, `astra.network`, `astra.notifications`. Use them as `qCWarning(log::lcHyprland) << ...`.
- **Sinks:** stderr (colored when it is a TTY and `NO_COLOR` is unset) and `$XDG_STATE_HOME/astraeus/astraeus.log`.
- **Rotation:** checked once at startup. A file over 5 MiB becomes `astraeus.log.1`, replacing any older backup.
- **Level:** `ASTRA_LOG_LEVEL` (`debug`, `info`, `warning`, `critical`), default `info`. `tools/run.sh` sets it to `debug`.
- **Threading:** a mutex guards the sink state. A fatal message aborts, as in Qt's default handler.

### IPC and the popup protocol (`src/ipc/`, `src/cli/PopupCommand.*`)

The CLI controls the running shell through a unix socket at `$XDG_RUNTIME_DIR/astraeus.sock` (falling back to the temp directory).

**Wire format** (defined in `Protocol.hpp`): one request per connection. The client sends one JSON line and the server answers with one JSON line and closes.

```
request: {"cmd":"popup","action":"open|close|toggle","target":"volume","monitor":"DP-1"}
reply:   {"ok":true}   or   {"ok":false,"error":"..."}
```

`monitor` is optional. `Protocol.hpp` is the single source of truth for the path and format, used by both sides.

**Server side (`Ipc`):**

- `listen()` first probes the socket for 100 ms. If something answers, another shell owns it. If not, a stale socket file is removed and the server starts with `UserAccessOption`.
- `handle()` validates the request in order: JSON shape, command, action, whether any target has registered yet (otherwise "the shell is still starting up"), whether the target is known (the error lists available targets), and whether the monitor exists.
- If no monitor was given, `defaultMonitor()` uses the focused monitor from `Compositor::instance()`, falling back to the primary screen.
- On success it emits `popupRequested(action, target, monitor)`. The monitor is always a real screen name by this point.
- **Target registry.** Widgets with a popup call `Ipc.registerTarget(name)` when they complete. This is what lets the CLI reject typos with a useful message. Anything that listens for `popupRequested` can register a target, not only bar widgets: the app launcher registers `appLauncher` this way, so `astra toggle appLauncher` needs no protocol or CLI changes.

**Client side (`PopupCommand`):** connects with a 1 s timeout, writes the request, waits up to 2 s for a reply line, prints the error to stderr and exits 1 on failure.

### Compositor abstraction (`src/compositor/`)

All compositor specific code is isolated here. The rest of Astraeus only knows the abstract `Compositor` class.

| File | Role |
| --- | --- |
| `Compositor.hpp/.cpp` | Abstract base class and QML singleton. Owns the state and the change signals |
| `CompositorFactory.hpp/.cpp` | `createCompositor()` picks a backend from the environment |
| `NullCompositor.hpp` | Fallback backend used when no supported compositor is detected |
| `Hyprland.hpp/.cpp` | The Hyprland backend |

**The contract.** `Compositor` exposes three read only properties, each with a change signal, plus one action:

| Member | Shape |
| --- | --- |
| `name` | Human readable backend name, such as `Hyprland`. `None` for the fallback. Constant |
| `workspaces` | `[{ id, name, monitor }, ...]`, sorted by id, containing only plain workspaces the user should see. Backends filter out special or hidden ones |
| `activeWorkspaces` | `{ "DP-1": 2, "HDMI-A-1": 5 }` monitor name to active workspace id |
| `focusedMonitor` | Name of the focused monitor, empty until known |
| `switchToWorkspace(id)` | Pure virtual, `Q_INVOKABLE`. Switches to a workspace id taken from `workspaces` |

A backend must implement `name()` and `switchToWorkspace()`, and must keep the three state properties current.

**State ownership.** The base class owns the state. Backends never assign members or emit signals themselves. They call the protected helpers `applyWorkspaces()`, `applyActiveWorkspaces()` and `applyFocusedMonitor()`. Each one compares the new value with the old, assigns and emits only on a real change, and returns `true` when something changed so the backend can log it. This is the same apply pattern used elsewhere (see [Conventions](#conventions)), enforced in one place.

**QML exposure.** `Compositor` is the QML singleton, registered with `QML_NAMED_ELEMENT(Compositor)` and `QML_SINGLETON`. Its static `create()` returns whichever backend `main()` built, so QML writes `Compositor.workspaces` and never learns which compositor is behind it. Concrete backends carry no QML macros.

**Backend selection.** `createCompositor()` checks the environment and returns a `std::unique_ptr<Compositor>`. It never returns null:

| Environment variable | Backend |
| --- | --- |
| `HYPRLAND_INSTANCE_SIGNATURE` | `Hyprland` |
| none matched | `NullCompositor` (logs a warning, the shell runs with no workspaces) |

A new backend adds one more check in this function.

**Instance access.** The base constructor records the instance and the destructor clears it, so `Compositor::instance()` is available to C++ callers such as `Ipc`. It is null before `createCompositor()` has run.

#### Hyprland backend (`Hyprland.*`)

`Hyprland` is a `final` subclass of `Compositor`. It talks to Hyprland through two sockets under `$XDG_RUNTIME_DIR/hypr/$HYPRLAND_INSTANCE_SIGNATURE/`:

- `.socket2.sock`: a long-lived event stream. Lines look like `EVENT>>data`. Only a fixed set of workspace and monitor events (`workspace`, `focusedmon`, `createworkspace`, `monitoradded`, and their `v2` variants and siblings) trigger work.
- `.socket.sock`: request and reply. Hyprland answers one request per connection, so each request opens a fresh `QLocalSocket`, collects the reply until the peer closes, and hands parsed JSON to a callback. Invalid JSON is dropped rather than passed on, so a bad reply cannot wipe the current state.

On a relevant event, `scheduleRefresh()` starts a zero-interval single-shot timer, so a burst collapses into one `refresh()`. A refresh sends `j/workspaces` and `j/monitors` and feeds the results to the base class helpers:

- `refreshWorkspaces()` keeps only plain numbered workspaces (named and `special:` workspaces have a name that differs from their id), sorts them by id and calls `applyWorkspaces()`. This filter is Hyprland specific, so it lives here and not in the base class.
- `refreshMonitors()` builds the active workspace map and the focused monitor name, then calls `applyActiveWorkspaces()` and `applyFocusedMonitor()`.

`switchToWorkspace(id)` sends a dispatch over `.socket.sock` using Hyprland's Lua dispatcher syntax, `hl.dsp.focus({ workspace = N })`. This is intentional: it requires a Hyprland version whose configuration and dispatch API is Lua-based. Hyprland then emits a `workspace` event, which drives the normal refresh, so the UI never updates itself optimistically here.

If `HYPRLAND_INSTANCE_SIGNATURE` is not set, the class logs a warning and stays empty. The shell still runs, with no workspaces.

### LayerShell (`src/shell/LayerShell.*`)

A QML-facing wrapper over `LayerShellQt::Window` that turns an ordinary QML `Window` into a `wlr-layer-shell` surface.

| Method | Purpose |
| --- | --- |
| `configureBar(window, screen, height, position)` | scope `astraeus-bar`, layer Top, anchored to the chosen edge plus left and right, exclusive zone equal to the bar height, no keyboard |
| `setBarPosition(window, position)` | re-anchor an existing bar, safe while visible |
| `configurePopup(window, screen)` | scope `astraeus-popup`, layer Overlay, exclusive zone `-1` so margins count from the screen edge |
| `placePopup(window, position, left, offset)` | anchor to the bar edge plus left, set margins (`left` from the screen edge, `offset` from the bar edge) |
| `configureToasts(window, screen)` | scope `astraeus-toast`, layer Overlay, exclusive zone `-1`, no keyboard |
| `placeToasts(window, position, offset, rightMargin)` | anchor to the bar edge plus the right screen edge, `offset` from the bar edge |
| `setKeyboardExclusive(window, bool)` | grab or release the keyboard |

The app launcher has no methods of its own. It reuses `configurePopup` and `placePopup(window, "top", 0, 0)` on a window that is as big as the screen, which gives a full-screen overlay surface with the keyboard grabbed through `setKeyboardExclusive`.

**Hard constraint:** the layer-shell role cannot change after a window has been shown. This is why both `Bar` and `BarPopup` start with `visible: false` and are configured before first show.

### Audio (`src/system/Audio.*`)

Controls the default sink by shelling out to PipeWire/WirePlumber tools.

- **Read:** `wpctl get-volume @DEFAULT_AUDIO_SINK@`, parsed with a regex (`Volume: 0.50 [MUTED]`). On failure `available` becomes false.
- **Notifications:** a long-running `pactl subscribe` process. Only `sink` and `server` events trigger a refresh (app stream events are ignored). If `pactl` exits it is restarted after 2 s.
- **Write:** `setVolume()` updates the property immediately (optimistic, so a slider follows the mouse), stores the value as pending, and `flushPending()` runs one `wpctl set-volume` at a time. While a set is in flight or pending, refreshes are skipped so a stale read cannot fight the user's drag. `setMuted()` runs a one-off `wpctl set-mute`.
- **Properties:** `volume` (0 to 1), `muted`, `available`.

### AppLibrary (`src/system/AppLibrary.*`)

Finds installed applications and launches them. It backs the app launcher window and has no subprocesses of its own besides the apps it starts.

- **Scanning:** `reload()` walks every directory from `QStandardPaths::ApplicationsLocation` (so `$XDG_DATA_HOME` and `$XDG_DATA_DIRS`), recursively, for `*.desktop` files. The desktop file id is the path relative to its root with `/` replaced by `-`. Roots are ordered by priority and the first file with a given id wins, so a file in `~/.local/share/applications` overrides the system one. A hidden entry still masks lower priority ones. The UI calls `reload()` on every open instead of watching the directories, which costs a few milliseconds for a few hundred files.
- **Parsing:** a small reader for the `[Desktop Entry]` group. `QSettings` is not used because it mangles `;` and `,`. String escapes (`\s`, `\n`, `\t`, `\r`, `\\`) are decoded, and `Name`, `GenericName`, `Comment`, `Keywords` and `Icon` use the localized key for the current locale when there is one.
- **Visibility:** an entry is listed when `Type=Application`, it has an `Exec` and a name, it is not `NoDisplay` or `Hidden`, its `TryExec` (if any) is found, and `OnlyShowIn` / `NotShowIn` agree with `$XDG_CURRENT_DESKTOP`.
- **Search:** `search(query)` returns `[{ id, name, description, icon }, ...]`. Each app gets a match score: name prefix (5), word prefix (4), generic name, keywords or comment contains the query (2), or the typed letters appear in order in the name (1, so `ffx` finds Firefox). A score of 0 is dropped. Results sort by score, then by frecency, then by name. An empty query matches everything with score 1, which leaves frecency and name to decide the order, so the most used apps come first.
- **Frecency:** use count times a weight for the age of the last launch (under a day 4, under a week 2, under a month 1, older 0.25).
- **Usage file:** counts and last launch times are stored as JSON in `$XDG_STATE_HOME/astraeus/launcher.json` (default `~/.local/state/astraeus/launcher.json`), loaded at construction and rewritten with `QSaveFile` after each launch.
- **Launching:** `launch(id)` splits the `Exec` line with the desktop entry quoting rules, expands the field codes and starts the program detached, with output sent to `/dev/null` and the working directory set to `Path` (or the home directory). Codes for files and URLs (`%f`, `%F`, `%u`, `%U`) are dropped because the launcher never passes any. `%i`, `%c`, `%k` and `%%` are expanded. `Terminal=true` entries are wrapped in `$TERMINAL`, `xdg-terminal-exec` or the first terminal found (kitty, alacritty, foot, ghostty, wezterm, konsole, xterm). The child's environment has `QT_WAYLAND_SHELL_INTEGRATION` removed, because inherited from the shell it would turn Qt apps into layer surfaces. A successful start records the use.

### Brightness (`src/system/Brightness.*`)

Backlight and keyboard backlight control, based on devices under `/sys/class/backlight` and `/sys/class/leds`. It exposes `hasBacklight`, `brightnessPercent`, `brightnessValue` (0 to 1) and the keyboard equivalents. A `QFileSystemWatcher` follows external changes to the backlight, and writes are debounced by timers so dragging a slider does not hammer sysfs. See the header for the full property list.

### Battery (`src/system/Battery.*`)

Read-only charge of the system battery, based on devices under `/sys/class/power_supply`.

- **Choosing the device:** `type` must be `Battery`, `scope` must not be `Device` (mice, headsets and other peripherals), `present` must not be `0`, and `capacity` must be readable. With several system batteries, only the first by name is shown (`BAT0` before `BAT1`).
- **Updates:** a 30 s timer calls `refresh()`. There is no file watcher, because sysfs does not reliably raise inotify events when `capacity` changes. While no battery is found, each poll searches again.
- **No battery:** `hasBattery` is false, the widget shows a missing battery icon without text, and the popup says that none was detected.
- **Properties:** `hasBattery`, `percent` (0 to 100).

### Network (`src/system/Network.*`)

Shows the primary Wi-Fi or Ethernet link, using NetworkManager over D-Bus through NetworkManagerQt (`KF6::NetworkManagerQt`). Unlike `Audio`, there are no subprocesses and no polling. NetworkManagerQt caches the daemon's state and emits signals, so a refresh only reads cached values.

- **Choosing the link:** `pickConnection()` prefers the primary connection if it is wired or wireless and activated, then any activated wired or wireless connection, then one that is still activating. VPNs and bridges are skipped because they have no signal strength to show.
- **Notifications:** the global `NetworkManager::notifier()` (status, connectivity, primary connection, active connections, wireless enabled, device added or removed, service appeared or gone) feeds `scheduleRefresh()`, a zero-interval single-shot timer, so a burst collapses into one `refresh()`.
- **Per-link signals:** `track()` holds shared pointers to the active connection, its device and (for Wi-Fi) the active access point, and connects their change signals (state, IP config, bit rate, active access point, signal strength). When the active link changes, it disconnects the old ones and rebinds. The pointers are kept as members on purpose, because NetworkManagerQt drops its cached object when the last pointer goes away.
- **Write:** `setWifiEnabled()` calls `NetworkManager::setWirelessEnabled()`. There is no optimistic update. NetworkManager answers with `wirelessEnabledChanged`, which drives the normal refresh. This goes through polkit.
- **Apply pattern:** a single `apply()` template compares, assigns and emits only on change, instead of one `apply*` function per property.
- **Properties:** `available` (false when the daemon is not running), `state` (`unavailable`, `disconnected`, `connecting`, `connected`), `type` (`wifi`, `ethernet`, `none`), `name`, `ssid`, `strength` (0 to 100), `frequency` (MHz), `linkSpeed` (Mbit/s), `interfaceName`, `ipAddress`, `gateway`, `connectivity` (`full`, `limited`, `portal`, `none`, `unknown`), `wifiEnabled`, `wifiSupported`. `connectivity` stays `unknown` unless connectivity checking is enabled in NetworkManager.

### Notifications (`src/system/Notifications.*`)

The shell is the notification daemon. It claims `org.freedesktop.Notifications` on the session bus and implements the Desktop Notifications spec (1.2), so `notify-send`, browsers and chat apps talk to it directly. If another daemon (dunst, mako, swaync) already owns the name, `available` is false, a warning is logged and the popup says so. Stop the other daemon first.

- **Wire side:** a private `NotificationsAdaptor` (a `QDBusAbstractAdaptor` in `Notifications.cpp`) exports `GetCapabilities`, `Notify`, `CloseNotification`, `GetServerInformation` and the `NotificationClosed` / `ActionInvoked` signals. It only forwards to `Notifications`, which holds all the logic and is the QML singleton.
- **State:** `notifications` is the list of uncleared notifications (newest first, capped at 100). `toasts` is the subset currently on screen (at most 4, older ones stay in the list). Both are `QVariantList`s of maps (see the header for the fields), rebuilt on change.
- **Toasts:** a toast ends after `expire_timeout` (5 s when the sender gives -1). Critical urgency and a timeout of 0 never expire by themselves. Expiry only hides the toast, the notification stays in the list until the user clears it, so no `NotificationClosed` is sent for it. `holdToast()` pauses the timer while the pointer is on a toast.
- **Do Not Disturb:** `doNotDisturb` stores new notifications without showing a toast, and clears the toasts on screen when it is switched on. It is not saved across restarts.
- **Replace and close:** `replaces_id` keeps the id and moves the notification to the top. `dismiss()` and `clearAll()` report reason 2 (dismissed), `CloseNotification` reason 3, and a transient notification that is removed after its toast reason 1. Invoking an action emits `ActionInvoked` and then closes the notification unless the sender set the `resident` hint.
- **Hints used:** `urgency`, `transient`, `resident`, `image-path`, `desktop-entry` (icon fallback). Other hints, including `image-data`, are ignored.
- **Markup:** bodies are reduced to `<b>`, `<i>`, `<u>` and line breaks before they reach QML, so a sender cannot make the shell load images or follow links.
- **Properties:** `notifications`, `toasts`, `count`, `doNotDisturb`, `available`.

### PowerActions (`src/system/PowerActions.*`)

Static `lock()`, `suspend()`, `logout()`, `reboot()` and `shutdown()`. Each one starts a **detached** process, so nothing blocks the shell and the child survives the shell exiting, which matters for logout.

## QML frontend

### Root and per-monitor bars

`Shell.qml` is a `QtObject` that holds two `Instantiator`s over `Application.screens`: one with `Bar` as the delegate and one with `AppLauncher`. Plugging or unplugging a monitor creates or destroys both automatically. Each delegate receives its `QScreen` as `modelData`. The launcher is declared here and not inside `Bar`, because it is its own window and not part of the bar.

### Bar (`qml/Bar/Bar.qml`)

A `Window` (not a layer-shell type by itself) that becomes a layer surface in `Component.onCompleted`:

```qml
LayerShell.configureBar(root, modelData.name, Theme.barHeight, Config.barPosition);
root.visible = true;
```

A `Connections` block on `Config` calls `LayerShell.setBarPosition` when `barPositionChanged` fires. Layout is a left `RowLayout` (title, `Workspaces`) plus anchored widgets: `Clock` centered, `PowerWidget` to its left, `Volume`, `BrightnessWidget`, `NetworkWidget` and `BatteryWidget` chained to its right, and `NotificationWidget` anchored to the far right. Each bar also declares a `NotificationToasts` window, see below. Every widget that needs a monitor gets `monitorName: root.modelData.name`.

### Components

**`BarWidget`** (a `Rectangle`) is the base type for all widgets.

- Children are placed in an internal `RowLayout` through `default property alias content`.
- Optional `icon` (themed icon name, tinted by `iconTint`), `spacing` and padding.
- `interactive: true` enables hover highlight and the `clicked(button)` and `scrolled(wheel)` signals.
- `popup: SomePopup {}` attaches a `BarPopup`. The widget then manages hover-to-open (with a 250 ms close grace period, `popupCloseDelay`), registers `popupName` with `Ipc`, and answers `Ipc.popupRequested` for its own `popupName` and `monitorName`. It also passes its `monitorName` down to the popup with a `Binding`.

**`BarPopup`** (a `Window`) is the base type for every popup. It is a layer-shell overlay window, fixed in size and flush with the bar, containing a card that *slides* in and out. See [Popup lifecycle](#popup-lifecycle).


**`Theme`** is a singleton of design tokens: bar and widget metrics, `fontSize`, and a nested `Colors` object (base palette, surfaces, text, accents, interaction states, borders, status colors). Components must use `Theme.colors.*` rather than literal colors.

### App launcher (`qml/Launcher/AppLauncher.qml`)

A `Window` per monitor that is a full-screen, transparent layer-shell overlay. It shows nothing but a centered card (search field plus a list of apps with icons), placed at 20% of the screen height. Nothing is dimmed. The area around the card is a `MouseArea` that closes the launcher when clicked, and the card has its own `MouseArea` so clicks on it do not reach the backdrop.

- **Opening:** it registers the target `appLauncher` with `Ipc` and answers `popupRequested` for that target. `astra toggle appLauncher` (or `open` / `close`) reaches the instance on the resolved monitor. Opening on one monitor dismisses the launchers on the others.
- **Window setup:** on first open it calls `LayerShell.configurePopup`, and on every open `placePopup(root, "top", 0, 0)`, then grabs the keyboard exclusively and shows the window. Closing releases the keyboard and hides the window, with no animation.
- **State on open:** `AppLibrary.reload()`, the search field is cleared and the list is refreshed, so the most used apps are on top.
- **Keys:** type to search, `Up` / `Down` or `Tab` / `Shift+Tab` move the selection, `Enter` launches, `Escape` closes. Hovering a row selects it and a click launches it. The launcher also closes when the window loses focus.
- **Icons:** `IconImage` with the icon theme name, or with a `file://` source when the `Icon` value is an absolute path. When no icon is found, the first letter of the app name is shown instead.
- **Launching:** `AppLibrary.launch(id)` is called after the window has been dismissed.

### Widgets

| Widget | Backend | Notes |
| --- | --- | --- |
| `Workspaces` | `Compositor` | Repeater over `Compositor.workspaces` filtered to this monitor, highlights `Compositor.activeWorkspaces[monitorName]`, click calls `Compositor.switchToWorkspace` |
| `Volume` + `VolumePopup` | `Audio` | Icon reflects level and mute state. Click toggles mute, scroll steps 5%, popup has a slider. Popup name is `volume` |
| `Clock` | `Config` | Uses `Config.barTimeFormat` |
| `PowerWidget` + `PowerPopup` | `PowerActions` | Session actions |
| `BrightnessWidget` + `BrightnessPopup` | `Brightness` | Backlight controls |
| `NotificationWidget` + `NotificationPopup` | `Notifications` | Bell icon with the number of uncleared notifications. Click toggles Do Not Disturb. The popup lists the notifications (`NotificationCard`) with a Do Not Disturb switch and a Clear all button. Popup name is `notifications`. Keys in the CLI mode: `d` Do Not Disturb, `c` clear all, `j`/`k` scroll, `q` close |
| `BatteryWidget` + `BatteryPopup` | `Battery` | Icon reflects the charge level, with the percentage as text beside it. Popup shows a read-only charge bar. Popup name is `battery`, `q` closes |
| `NetworkWidget` + `NetworkPopup` | `Network` | Icon shows Wi-Fi signal strength or a wired plug, plus connecting, disconnected and Wi-Fi off states. Tinted with the warning color on limited connectivity or a captive portal. Popup shows connection name, status, SSID, signal, band, speed, interface, IP and gateway, with a Wi-Fi switch. Popup name is `network` |

## Popup lifecycle

There are two ways to open a popup, and both end up in `BarPopup`'s functions.

**Hover (mouse):**

1. `BarWidget.popupWanted` becomes true when the widget or the popup itself is hovered (`pinned` also counts, e.g. while dragging a slider).
2. `popup.openFrom(widget)` runs. `prepare()` configures the layer surface on first use (lazy, because `monitorName` is only known after the `Binding` applies), then computes `left` so the popup is centered under the widget and calls `LayerShell.placePopup`.
3. `open = true` makes the window visible and animates `progress` from 0 to 1.
4. When `popupWanted` goes false, a 250 ms timer calls `dismiss()`. Re-hovering within that window cancels it.

**CLI (keyboard):**

```
astra toggle volume --monitor DP-1
  -> PopupCommand sends {"cmd":"popup","action":"toggle","target":"volume","monitor":"DP-1"}
  -> Ipc::handle validates, resolves the monitor, emits popupRequested
  -> every BarWidget receives it; only the one whose popupName and monitorName match acts
  -> openWithKeyboard(): same as hover, plus keyboardMode = true
  -> LayerShell.setKeyboardExclusive(popup, true)
```

While in keyboard mode, `BarPopup` handles Escape itself and emits `keyPressed(event)` for everything else, so each popup defines its own keys (the volume popup supports arrows, `hjkl`, digits, `m` and `q`, the network popup supports `w` to toggle Wi-Fi and `q`). If the popup loses focus, it dismisses itself.

**Animation and hiding:** the visible card is taller than the window by one corner radius, offset so the rounded corners on the bar side are clipped away and appear square. `progress` is animated with a `Behavior` (220 ms out, 160 ms back). The window is hidden only when `progress` reaches 0 and `open` is false, so the slide-back is never cut short.

**Coordinates:** the bar spans the full screen width, so the widget's position in bar window coordinates equals its position in screen coordinates, which is what `placePopup` needs for `left`. `prepare()` clamps `left` so a wide popup under a widget at the right edge stays on screen.

**Toasts** are not a `BarPopup`. `NotificationToasts` is its own layer-shell overlay window (declared once per bar), anchored under the bar's right end and exactly as tall as the stack of `NotificationCard`s, so it never covers clicks elsewhere. It is only visible while `Notifications.toasts` is not empty, and only on the focused monitor.

## Conventions

- **Namespaces:** `astra` for classes (including `Compositor` and its backends), `astra::cli`, `astra::log`, `astra::ipc` for the sub-areas.
- **File header:** each source file starts with a comment giving its repo-relative path.
- **QML exposure:** `QML_ELEMENT` plus `QML_SINGLETON` for services. `Q_PROPERTY` with a `NOTIFY` signal for state, `Q_INVOKABLE` for actions.
- **Apply pattern:** setters such as `applyVolume`, `applyMuted`, `applyBar` and the `Compositor::apply*` helpers compare before assigning and emit only on change.
- **No blocking calls in the GUI thread** except in the short-lived CLI commands. Backends use `QProcess`, `QLocalSocket` and file watchers asynchronously.
- **Logging:** one category per subsystem, `debug` for chatty traces, `warning` for degraded behavior. Missing tools and sockets degrade the feature instead of crashing the shell.
- **Formatting and linting:** `.clang-format`, `.clang-tidy`, `.qmlformat.ini`, `.qmllint.ini` and `.pre-commit-config.yaml` define the style. Use the `just` recipes below.

## Extending Astraeus

### Add a bar widget

1. Create `qml/Bar/<Name>/<Name>.qml` with a `BarWidget` root.
2. If it needs a popup, create `<Name>Popup.qml` based on `BarPopup`, set `width` and `height`, and put content in as children. Attach it with `popup: <Name>Popup {}` and give the widget a `popupName` so the CLI can address it.
3. Add the file(s) to `QML_FILES` in `CMakeLists.txt`.
4. Instantiate it in `Bar.qml`, passing `monitorName: root.modelData.name` if it has a popup or is per-monitor.

### Add a standalone window

For something that is its own window and not a bar popup (the app launcher is the example):

1. Create the QML file as a `Window` that starts with `visible: false`, and configure it with `LayerShell` (`configurePopup` and `placePopup`, or a new `configure*` method in `LayerShell` if the placement is different) before it is first shown.
2. Register a target with `Ipc.registerTarget(name)` and handle `Ipc.popupRequested` for that target and for its own `monitorName`. The CLI then works with no further changes.
3. Add the file to `QML_FILES` in `CMakeLists.txt`.
4. Instantiate it from `Shell.qml` with an `Instantiator` over `Application.screens`, not from `Bar.qml`.

### Add a backend service

1. Create `src/system/<Name>.hpp/.cpp` as a `QObject` with `QML_ELEMENT` and `QML_SINGLETON`.
2. Expose state with `Q_PROPERTY(... NOTIFY ...)` and actions with `Q_INVOKABLE`. Use an `apply*` helper to emit only on change.
3. Add a logging category in `Log.hpp` and `Log.cpp`.
4. List both files under `SOURCES` in `qt_add_qml_module`.
5. If it needs to exist before QML loads or be reachable from C++, follow the `Compositor` pattern: add a static `create()` and construct it in `runShell()` before the engine.

### Add a compositor backend

1. Create `src/compositor/<Name>.hpp/.cpp` with a class that inherits from `Compositor`. Mark it `final`, add `Q_OBJECT`, and give it **no** `QML_ELEMENT` or `QML_SINGLETON`. Only the base class is exposed to QML.
2. Override `name()` and `switchToWorkspace(int id)`.
3. Connect to the compositor's IPC (socket, protocol or command line tool), and translate what it reports into the shapes in the [contract](#compositor-abstraction-srccompositor). Monitor names must equal `QScreen::name()`. Hide special or hidden workspaces so that `workspaces` only holds ones the user should see.
4. Report state only through `applyWorkspaces()`, `applyActiveWorkspaces()` and `applyFocusedMonitor()`. Do not assign members or emit signals directly. Coalesce bursts of events with a short single-shot timer, as `Hyprland` does.
5. Add a logging category in `Log.hpp` and `Log.cpp`.
6. Add the `.cpp` file to `PROJECT_SOURCES` in `CMakeLists.txt`. It does not go in the QML module.
7. Add a detection check to `createCompositor()` keyed on the compositor's environment variable (for example `SWAYSOCK` or `NIRI_SOCKET`).
8. If the new compositor cannot honor part of the contract, for example because workspaces are positional per monitor, extend the base class rather than special casing the backend, and update this document.

### Add a config option

1. Add the field to `Config::BarConfig` (or a new struct), with its default.
2. Parse and validate it in `readBarConfigs()` (or a new `read*` function) using `readStr`, adding a warning on bad values.
3. Compare and emit in `applyBar()`, add the `Q_PROPERTY` and signal in `Config.hpp`.
4. Update `kDefaultConfig` so new users get it documented. `astra config validate` picks up the new warnings automatically.

### Add a CLI command

1. Extend `Command` and `Args` in `cli/Args.hpp` and parse it in `Args.cpp`, including the help text in `buildHelp`.
2. Implement it in `src/cli/` and add the file to `PROJECT_SOURCES` in `CMakeLists.txt`.
3. Dispatch it from the `switch` in `main()`.
4. If it talks to the shell, add a command to `Ipc::handle` and document it in `Protocol.hpp`.

## Development workflow

The `justfile` wraps the scripts in `tools/`:

| Command | Does |
| --- | --- |
| `just build` | configure and build (Debug by default) |
| `just release` | optimized build |
| `just rebuild` | wipe `build/` and rebuild |
| `just run [args]` | run `build/astra` with `ASTRA_LOG_LEVEL=debug` |
| `just dev [args]` | build, then run |
| `just format [--check]` | clang-format |
| `just lint` / `just lint-only` | clang-tidy (with or without building first) |
| `just test [ctest args]` | build, then run the tests |
| `just qml-format [--check]` | qmlformat |
| `just qml-lint` / `just qml-lint-only` | qmllint |
| `just lint-all` | clang-tidy and qmllint |
