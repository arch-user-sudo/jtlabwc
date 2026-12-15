.POSIX:
.SUFFIXES:

all: jtlabwc jtlabwcctl


include config.mk

PKGS = wayland-server wayland-client xkbcommon libinput pixman-1 libdrm egl gbm glesv2 \
       libudev libseat libdisplay-info libliftoff \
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

CFLAGS += $(XWAYLAND) $(FULLSCREEN_TEARING) $(FRACTIONAL_SCALE) $(COLOR_MANAGEMENT) $(X11_BACKEND) $(VULKAN) $(shell $(PKG_CONFIG) --cflags $(PKGS)) -I. -Ibuild/proto
# Paired with -ffunction-sections/-fdata-sections in config.mk: drop unreachable
# functions and data from the final link.
LDFLAGS += $(shell $(PKG_CONFIG) --libs $(PKGS)) -lm -Wl,--gc-sections

WAYLAND_SCANNER ?= wayland-scanner
PROTO_DIR = protocols
PROTO_GEN_DIR = build/proto

PROTO_XMLS = $(PROTO_DIR)/wlr-layer-shell-unstable-v1.xml $(PROTO_DIR)/wlr-output-power-management-unstable-v1.xml
PROTO_SRCS = $(PROTO_GEN_DIR)/wlr-layer-shell-unstable-v1-protocol.c $(PROTO_GEN_DIR)/wlr-output-power-management-unstable-v1-protocol.c
PROTO_HDRS = $(PROTO_GEN_DIR)/wlr-layer-shell-unstable-v1-protocol.h $(PROTO_GEN_DIR)/wlr-output-power-management-unstable-v1-protocol.h

# All jtlabwc code lives in the generated monolith jtlabwc.c.
LABWC_OBJS = build/jtlabwc.o

$(PROTO_GEN_DIR)/%-protocol.c: $(PROTO_DIR)/%.xml
	@mkdir -p $(PROTO_GEN_DIR)
	$(WAYLAND_SCANNER) private-code $< $@

$(PROTO_GEN_DIR)/%-protocol.h: $(PROTO_DIR)/%.xml
	@mkdir -p $(PROTO_GEN_DIR)
	$(WAYLAND_SCANNER) server-header $< $@

build/proto/%.o: $(PROTO_GEN_DIR)/%.c $(PROTO_GEN_DIR)/%.h
	@mkdir -p build/proto
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter -c -o $@ $<

build/jtlabwc.o: jtlabwc.c wlroots.c config.mk $(PROTO_HDRS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter $(STRICT) -c -o $@ $<

jtlabwc: wlroots.c $(PROTO_SRCS) $(PROTO_HDRS) jtlabwc.c $(LABWC_OBJS)
	$(CC) $(CFLAGS) -Wall -Wextra -Wno-unused-parameter -flto -o $@ $(LABWC_OBJS) $(LDFLAGS)
	$(STRIP) $@

jtlabwcctl: jtlabwcctl.c
	$(CC) $(CFLAGS) $(STRICT) -Wl,--gc-sections -o $@ $<

clean:
	rm -rf build jtlabwc jtlabwcctl

.PHONY: clean

all: jtlabwc jtlabwcctl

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
