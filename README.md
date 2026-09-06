# i3-qol [Quality of Life]

a fast and lightweight improved user experience for i3 and sway.

feats:
- **autotiling** — dynamic window management with diff layouts
- **swap** — swap places within the nearest window

## Compile & Install

You need `gcc` or `clang` and `make`. Nothing else.

```sh
# compile
make

# install to /usr/bin/ (default)
make install

# install system-wide
sudo make install PREFIX=/usr

# only want specific features?
make FEATURE_SWAP=0           # autotiling only
make FEATURE_AUTOTILING=0     # swap only

# uninstall
make uninstall
```

Build output stays at `target/i3-qol`. Install copies it to `$(PREFIX)/bin/`.

## Usage

Copy these lines into your i3 or sway config (`~/.config/i3/config` or `~/.config/sway/config`):

``` 
# feat: autotiling
exec_always --no-startup-id /path/to/i3-qol autotiling

# feat: swap
bindsym $mod+Shift+Left   exec /path/to/i3-qol swap left
bindsym $mod+Shift+Right  exec /path/to/i3-qol swap right
bindsym $mod+Shift+Up     exec /path/to/i3-qol swap up
bindsym $mod+Shift+Down   exec /path/to/i3-qol swap down
```

reload wm apply: `Mod+Shift+r` (i3) or `Mod+Shift+c` (sway).

## Helpers

```sh
i3-qol autotiling -h    # print autotiling usage
i3-qol swap -h          # print swap usage
```

autotiling layout options <mode>:
```
fibonacci|bsp|master|columns
[default: fibonacci]
```
```sh
i3-qol autotiling -m <mode>  
i3-qol autotiling -w 1 2 3  # apply only to workspaces 1, 2, 3
```

## What's inside

```
main.c      picks which feature to run
i3-ipc.c      talks to i3/sway over its socket (no i3-msg needed)
i3-json.c     reads i3's JSON output
i3-tree.c     walks the window tree to find the focused window
autotiling.c  the auto-split logic
swap.c        the window swap logic
Makefile      build + feature flags
```

Adding a new feature: write a `run_yourfeature(int argc, char **argv)` function, add a `FEATURE_YOURFEATURE` guard in `i3eqol.c` and `Makefile`, wire up the shared IPC/JSON/tree helpers.
