CFLAGS = -O2 -march=native -mtune=native -pipe \
         -fno-plt -fomit-frame-pointer \
         -fstack-protector-strong -D_FORTIFY_SOURCE=2 \
         -ffunction-sections -fdata-sections -flto \
         -g0 -s

# Uncomment to build XWayland support
XWAYLAND = -DXWAYLAND

# Uncomment to enable fullscreen tearing support.  This creates the
# wp_tearing_control_manager_v1 protocol and allows tearing for fullscreen
# windows.  The ToggleTearing action can override it per window.
FULLSCREEN_TEARING = -DFULLSCREEN_TEARING

# Comment out to disable fractional scaling support
# (wp_fractional_scale_manager_v1)
FRACTIONAL_SCALE = -DFRACTIONAL_SCALE

# Comment out to disable color management support (wp_color_manager_v1).
# Only takes effect with the Vulkan renderer: GLES2 and pixman do not
# advertise input color transforms, so the manager is not created.
COLOR_MANAGEMENT = -DCOLOR_MANAGEMENT

# ---------------------------------------------------------------------------
# Wlroots feature toggles.  These control what goes INTO the amalgamated
# wlroots.c (which wlroots sources are pulled in and the matching WLR_HAS_*
# macros in the generated config.h).  Toggling one re-runs amalgamate.py on
# the next make because config.mk is a prerequisite of wlroots.c.
# ---------------------------------------------------------------------------

# Uncomment to build the X11 backend into wlroots
#X11_BACKEND = -DX11_BACKEND

# Uncomment to build the Vulkan renderer into wlroots
VULKAN = -DVULKAN

# Uncomment to enable external libinput plugin loading paths/API.
# (Internal libinput input processing is unaffected.)
#EXTERNAL_LIBINPUT_PLUGINS = -DLIBINPUT_ENABLE_EXTERNAL_PLUGINS

# Uncomment to enable libinput Lua plugin support.
#LIBINPUT_LUA_PLUGINS = -DLIBINPUT_ENABLE_LUA_PLUGINS

CC = cc
# Strict warnings applied to the compositor code (wlroots.c suppresses them)
STRICT ?= -Werror -Wshadow -Wconversion
STRIP ?= strip
PKG_CONFIG ?= pkg-config
# Allow callers/environment to supply pkg-config paths; add the common local
# prefix as a fallback without embedding machine-specific directories.
PKG_CONFIG_PATH := /usr/local/lib64/pkgconfig$(if $(PKG_CONFIG_PATH),:$(PKG_CONFIG_PATH))
export PKG_CONFIG_PATH
PREFIX ?= /usr/local
MANDIR ?= $(PREFIX)/share/man
DATADIR ?= $(PREFIX)/share
# Login managers scan /usr/share/wayland-sessions for available sessions,
# so the session entry goes there regardless of PREFIX/DATADIR.
SESSIONDIR ?= /usr/share/wayland-sessions
