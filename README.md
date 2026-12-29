# jtlabwc

`jtlabwc` is a wlroots-based Wayland compositor (monolithic `jtlabwc.c` on top of inlined `wlroots.c`).

## Gaming frame pacing toggle

Controlled by `~/.config/jt/gamemode.conf` (`gaming_frame_pacing=true|false`) and toggled live from JTLab’s notification panel (`gaming on|off` over the jtlabwc control socket).

- **OFF (default, smooth):** 3-frames-in-flight FIFO pacing (1 pending page-flip + 2 queued commits, no replacement) for smoother frame delivery without skipped UI frames. Uses the original d95566c-style frame handler.
- **ON (gaming/low latency):** 2-frames-in-flight latest-wins pacing (queued commit is replaced by the newest frame) plus one extra render while a page-flip is pending, for lower input latency. This can skip intermediate frames under load, so keep it off for normal desktop/browser use.

## Build

```sh
make
```

Binaries: `jtlabwc`, `jtlabwcctl`.
