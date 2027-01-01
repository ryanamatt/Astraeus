# Getting Started

This guide sets up Astraeus on Hyprland using a Lua config. Build and install it first by
following the [README](../README.md#building).

The examples go in `~/.config/hypr/hyprland.lua`.

## Before you start

Astraeus is its own notification daemon. If you run dunst, mako or swaync, stop it and
remove it from your autostart. If you already run another bar or launcher, you may want
to remove those too.

## Start Astraeus with Hyprland

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd("astra")
end)
```

This runs once when Hyprland starts. To try it without logging out, run `astra` from a
terminal.

## Bind the app launcher

```lua
hl.bind("SUPER + SPACE", hl.dsp.exec_cmd("astra toggle appLauncher"))
```

Type to search, move with `Up` / `Down` or `Tab` / `Shift+Tab`, press `Enter` to launch
and `Escape` to close.

## Bind the popups

```lua
hl.bind("SUPER + SHIFT + A", hl.dsp.exec_cmd("astra toggle volume"))
hl.bind("SUPER + SHIFT + N", hl.dsp.exec_cmd("astra toggle notifications"))
hl.bind("SUPER + SHIFT + W", hl.dsp.exec_cmd("astra toggle network"))
hl.bind("SUPER + SHIFT + B", hl.dsp.exec_cmd("astra toggle battery"))
```

These keys are only suggestions. Check that they do not clash with your existing binds.

Popups opened this way take keyboard focus. `Escape` closes them.

| Target          | Keys while open                                                   |
| --------------- | ----------------------------------------------------------------- |
| `volume`        | Arrows or `hjkl`, digits, `m`, `q` to close                       |
| `notifications` | `d` Do Not Disturb, `c` clear all, `j` / `k` scroll, `q` to close |
| `network`       | `w` toggle Wi-Fi, `q` to close                                    |
| `battery`       | `q` to close                                                      |

## Command reference

```sh
astra open <target>
astra close <target>
astra toggle <target>
```

The popup opens on the focused monitor. Use `--monitor` to pick one:

```sh
astra toggle volume --monitor DP-1
```

If you give a target that does not exist, the error lists the available ones.

## Configure

```sh
astra config open       # opens the config file in $EDITOR
astra config validate   # checks it for errors
```

Changes apply while the shell is running.

## Troubleshooting

Stop the running shell, then start it from a terminal with debug logging:

```sh
ASTRA_LOG_LEVEL=debug astra
```

See [Logging](../README.md#logging) for where the log file is kept.


