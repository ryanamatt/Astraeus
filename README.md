# Astraeus

Astraeus is a desktop shell for Wayland, written in C++20 with Qt 6 and QML.

> **Status: very much a work in progress.** Expect missing features, rough edges and
> breaking changes (including to the config format) without notice. It is not ready
> to be your daily driver yet.

## Support

Astraeus currently targets **Arch Linux** running **Hyprland** only. Other
distributions and compositors may work in part, but they are not tested and not a goal
right now. The Hyprland integration (workspaces, active window) talks directly to
Hyprland's IPC sockets, and the bar uses the `wlr-layer-shell` protocol via
LayerShellQt.

## Requirements

- Arch Linux with Hyprland
- A C++20 compiler and CMake 3.23 or newer
- Qt 6.5 or newer (Core, Gui, Network, Qml, Quick)
- LayerShellQt
- Git (the version string is generated from the repository at build time)
- [toml++](https://github.com/marzer/tomlplusplus) 3.5.1 or newer (optional, see below)

On Arch:

```sh
sudo pacman -S --needed base-devel cmake git qt6-base qt6-declarative qt6-wayland layer-shell-qt
# optional, otherwise it is downloaded at configure time
sudo pacman -S --needed tomlplusplus
```

CMake uses a system install of toml++ if it finds one. If not, it fetches it
automatically at configure time, so there is nothing to vendor and the first configure
needs network access.

## Building

```sh
cmake -S . -B build
cmake --build build
```

The binary is `build/astra`. The build type defaults to `Release`.

## Running

Run it from inside a Hyprland session:

```sh
./build/astra
```
```

Astraeus sets `QT_QPA_PLATFORM=wayland` itself if you have not set it.

### Command line

```
astra [command]
```

| Command | Description                   |
| ------- | ----------------------------- |
| `run`   | Start the shell (the default) |

Use `--help` for usage and `--version` for the version.

## Configuration

Astraeus reads `$XDG_CONFIG_HOME/astraeus/config.toml`, which is usually
`~/.config/astraeus/config.toml`. A commented default file is created on first run.
Changes are applied while the shell is running. If the file has a syntax error, the
previous settings are kept and a warning is logged.

```toml
[bar]
# "top" or "bottom"
position = "top"
```

| Key            | Values                | Default | Description                      |
| -------------- | --------------------- | ------- | -------------------------------- |
| `bar.position` | `"top"`, `"bottom"`   | `"top"` | Which screen edge the bar uses   |

## Logging

Logs go to stderr and to `$XDG_STATE_HOME/astraeus/astraeus.log`, which is usually
`~/.local/state/astraeus/astraeus.log`. The file is rotated at 5 MiB and one previous
generation is kept as `astraeus.log.1`.

| Variable           | Description                                                  |
| ------------------ | ------------------------------------------------------------ |
| `ASTRA_LOG_LEVEL`  | `debug`, `info`, `warning` or `critical`. Defaults to `info` |
| `NO_COLOR`         | Disables colored output on the terminal                      |

If something is not working, run with `ASTRA_LOG_LEVEL=debug` first.
```

## Contributing

Issues and ideas are welcome, but since the project is changing quickly, please open an
issue to discuss larger changes before sending a pull request.

## License

Astraeus is under [MIT License](LICENSE).

