# Astraeus

Astraeus is a desktop shell for Wayland, written in C++20 with Qt 6 and QML.

> **Status: very much a work in progress.** Expect missing features, rough edges and
> breaking changes (including to the config format) without notice. It is not ready
> to be your daily driver yet.

## Screenshots

### Bar

![The Astraeus bar](docs/images/bar.png)

### App launcher

<p align="center">
  <img src="docs/images/launcher.png" alt="The Astraeus app launcher" width="520">
</p>

## Design Philosophy

Astraeus sits on top of your window manager; it does not replace it. Your compositor
keeps doing what it is good at (managing windows, workspaces and keybinds), and
Astraeus adds the desktop pieces around it: a bar, an app launcher and notifications.
 
- **Your keybinds stay in your compositor config.** Astraeus does not ask you to learn a
  second keybinding system. Popups and the launcher are controlled with plain commands
  such as `astra toggle appLauncher`, which you can bind to any key.
- **Mouse and keyboard both work.** Hover over a bar widget to open its popup, or open it
  from a keybind and drive it with the keyboard.
- **Compositor code is kept separate.** Only Hyprland is supported today, but everything
  specific to it lives in its own backend, leaving room for others.

See [Getting Started](docs/getting-started.md) to set up autostart and keybinds.

## Support

Astraeus currently targets **Arch Linux** running **Hyprland** only. Other
distributions and compositors may work in part, but they are not tested and not a goal
right now. The Hyprland integration (workspaces, active window) talks directly to
Hyprland's IPC sockets, and the bar uses the `wlr-layer-shell` protocol via
LayerShellQt.

## Requirements

- Arch Linux with Hyprland 0.57 or newer.

Build Dependencies:

- A C++20 compiler and CMake 3.23 or newer
- Qt 6.5 or newer (Core, DBus, Gui, Network, Qml, Quick)
- LayerShellQt
- NetworkManagerQt (KDE Frameworks 6)
- Git (the version string is generated from the repository at build time)
- [toml++](https://github.com/marzer/tomlplusplus) 3.5.1 or newer (optional, see below)

Runtime dependencies:

- WirePlumber (`wpctl`) and `libpulse` (`pactl`) for volume control.
- NetworkManager for network status
- Breeze Icons for the icon theme

On Arch:

```sh
# build
sudo pacman -S --needed base-devel cmake git qt6-base qt6-declarative layer-shell-qt 
# runtime
sudo pacman -S --needed qt6-wayland wireplumber libpulse networkmanager breeze-icons
# optional, otherwise it is downloaded at configure time
sudo pacman -S --needed tomlplusplus
```

CMake uses a system install of toml++ if it finds one. If not, it fetches it
automatically at configure time, so there is nothing to vendor and the first configure
needs network access.

Astraeus is its own notification daemon, so stop dunst, mako or swaync if you run one.

### Brightness permissions
 
Changing screen or keyboard brightness writes to sysfs, which needs write access. Without
it the change does not apply and a warning is logged. To grant access to the `video`
group, create `/etc/udev/rules.d/90-astraeus-backlight.rules`:
 
```
ACTION=="add", SUBSYSTEM=="backlight", RUN+="/usr/bin/chgrp video /sys/class/backlight/%k/brightness", RUN+="/usr/bin/chmod g+w /sys/class/backlight/%k/brightness"
ACTION=="add", SUBSYSTEM=="leds", KERNEL=="*kbd_backlight", RUN+="/usr/bin/chgrp video /sys/class/leds/%k/brightness", RUN+="/usr/bin/chmod g+w /sys/class/leds/%k/brightness"
```
 
Then add yourself to the group and reboot:
 
```sh
sudo usermod -aG video "$USER"
```

## Building

```sh
cmake -S . -B build
cmake --build build
```

The binary is `build/astra`. The build type defaults to `Release`.

## Installing 

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_BUILD_TYPE_PREFIX=/usr/local
cmake --build build
sudo cmake --install build
```

The installs `astra` to `/usr/local/bin` and the license to `/usr/local/share/licences/astraeus`. To uninstall:

```sh
sudo rm /usr/local/bin/astra
sudo rm -r /usr/local/share/licences/astraeus
```

## Running

Run it from inside a Hyprland session:

```sh
astra
```

If you have not installed it, run `./build/astra` instead. Astraeus sets `QT_QPA_PLATFORM=wayland` itself if you have not set it.

## Architecture

See [docs/architecture](docs/architecture.md) for information on how Astraeus is architected.

## Configuration

Astraeus reads `$XDG_CONFIG_HOME/astraeus/config.toml`, which is usually
`~/.config/astraeus/config.toml`. A commented default file is created on first run.
Changes are applied while the shell is running. If the file has a syntax error, the
previous settings are kept and a warning is logged.

## Logging

Logs go to stderr and to `$XDG_STATE_HOME/astraeus/astraeus.log`, which is usually
`~/.local/state/astraeus/astraeus.log`. The file is rotated at 5 MiB and one previous
generation is kept as `astraeus.log.1`.

| Variable           | Description                                                  |
| ------------------ | ------------------------------------------------------------ |
| `ASTRA_LOG_LEVEL`  | `debug`, `info`, `warning` or `critical`. Defaults to `info` |
| `NO_COLOR`         | Disables colored output on the terminal                      |

If something is not working, run with `ASTRA_LOG_LEVEL=debug` first.

## Contributing

Issues and ideas are welcome, but since the project is changing quickly, please open an
issue to discuss larger changes before sending a pull request.

## License

MIT

