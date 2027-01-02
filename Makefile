.POSIX:
.SUFFIXES:

all: jtlabwc jtlabwcctl

include config.mk

PKGS = wayland-server wayland-client xkbcommon pixman-1 libdrm egl gbm glesv2 \
       libudev libevdev libseat libdisplay-info libliftoff \
       cairo pangocairo pango harfbuzz glib-2.0

# XCB is only needed by the XWayland and X11 backend paths.
ifneq ($(XWAYLAND)$(X11_BACKEND),)
PKGS += xcb xcb-dri3 xcb-present xcb-render xcb-renderutil xcb-shm xcb-xfixes \
        xcb-xinput xcb-composite xcb-ewmh xcb-icccm xcb-res xcb-shape
endif

# Vulkan is only needed by the Vulkan renderer.
ifneq ($(VULKAN),)
PKGS += vulkan
endif

CFLAGS += $(XWAYLAND) $(FULLSCREEN_TEARING) $(FRACTIONAL_SCALE) $(COLOR_MANAGEMENT) $(X11_BACKEND) $(VULKAN) $(EXTERNAL_LIBINPUT_PLUGINS) $(LIBINPUT_LUA_PLUGINS) $(shell $(PKG_CONFIG) --cflags $(PKGS)) -I.
# Paired with -ffunction-sections/-fdata-sections in config.mk: drop unreachable
# functions and data from the final link.
LDFLAGS += $(shell $(PKG_CONFIG) --libs $(PKGS)) -lm -Wl,--gc-sections

# All jtlabwc code lives in the generated monolith jtlabwc.c.
LABWC_OBJS = build/jtlabwc.o

build/jtlabwc.o: jtlabwc.c wlroots.c libinput.c config.mk
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter $(STRICT) -c -o $@ $<

jtlabwc: $(LABWC_OBJS)
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter -flto -o $@ $(LABWC_OBJS) $(LDFLAGS)
	$(STRIP) $@

jtlabwcctl: jtlabwcctl.c
	$(CC) $(CFLAGS) $(STRICT) -Wl,--gc-sections -o $@ $<

clean:
	rm -rf build jtlabwc jtlabwcctl

.PHONY: all clean

install: jtlabwc jtlabwcctl
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	cp -f jtlabwc $(DESTDIR)$(PREFIX)/bin
	chmod 755 $(DESTDIR)$(PREFIX)/bin/jtlabwc
	cp -f jtlabwcctl $(DESTDIR)$(PREFIX)/bin
	chmod 755 $(DESTDIR)$(PREFIX)/bin/jtlabwcctl
	mkdir -p $(DESTDIR)$(SESSIONDIR)
	cp -f data/jtlabwc.desktop $(DESTDIR)$(SESSIONDIR)/jtlabwc.desktop
	mkdir -p $(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps
	cp -f data/jtlabwc.svg data/jtlabwc-symbolic.svg \
		$(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/jtlabwc
	rm -f $(DESTDIR)$(PREFIX)/bin/jtlabwcctl
	rm -f $(DESTDIR)$(SESSIONDIR)/jtlabwc.desktop
	rm -f $(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/jtlabwc.svg
	rm -f $(DESTDIR)$(DATADIR)/icons/hicolor/scalable/apps/jtlabwc-symbolic.svg

.PHONY: install uninstall
