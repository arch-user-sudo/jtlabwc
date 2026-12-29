/* jtlabwcctl — change jtlabwc's SSD accent colors.
 *
 * Usage:
 *   jtlabwcctl close '#RRGGBB'    close button on the SSD
 *   jtlabwcctl snap '#RRGGBB'     window snapping overlay
 *   jtlabwcctl accent '#RRGGBB'   close button, snap overlay and active
 *                                 titlebar stripe
 *   jtlabwcctl '#RRGGBB'          shorthand for accent
 *   jtlabwcctl rainbow [on|off|toggle]
 *                                 cycle the accent through the hue wheel;
 *                                 with no argument, toggle it
 *   jtlabwcctl reload             re-read the ~/.config/jt/ conf files
 *                                 (appearance, input, keybinds, position,
 *                                 resolution, framerate, orientation,
 *                                 scaling, fstearing)
 *   jtlabwcctl fonts              re-read /etc/jt/fonts.conf
 *   jtlabwcctl reset              return to the theme colors
 *
 * An optional #RRGGBBAA value overrides the alpha channel.  Without it, the
 * existing theme alpha is kept (the snap overlay stays translucent, inactive
 * close buttons stay dimmed, and so on).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>

static void
ctl_path(char *buf, size_t n)
{
	const char *rt = getenv("XDG_RUNTIME_DIR");
	if (!rt || !rt[0]) rt = "/tmp";
	snprintf(buf, n, "%s/jtlabwc-ctl.sock", rt);
}

static int
hex_nibble(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

static int
parse_color(const char *s, unsigned *out, int *digits)
{
	if (!s)
		return 0;
	if (*s == '#')
		s++;
	else if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
		s += 2;

	size_t len = strlen(s);
	if (len != 6 && len != 8)
		return 0;

	unsigned value = 0;
	for (size_t i = 0; i < len; i++) {
		int nibble = hex_nibble(s[i]);
		if (nibble < 0)
			return 0;
		value = (value << 4U) | (unsigned)nibble;
	}
	*out = value;
	*digits = (int)len;
	return 1;
}

static void
usage(const char *prog)
{
	fprintf(stderr,
		"usage: %s close COLOR | snap COLOR | accent COLOR | "
		"rainbow [on|off|toggle] | reload | fonts | reset | "
		"raw COMMAND...\n"
		"       %s COLOR\n"
		"  close COLOR    change the SSD close-button color\n"
		"  snap COLOR     change the window snapping overlay color\n"
		"  accent COLOR   change both colors and the active titlebar stripe\n"
		"  COLOR          shorthand for accent\n"
		"  rainbow        toggle the cycling accent (on/off/toggle optional)\n"
		"  reload         re-read ~/.config/jt/*.conf (appearance, input,\n"
		"                 keybinds, position, resolution, framerate,\n"
		"                 orientation, scaling, fstearing)\n"
		"  fonts          re-read /etc/jt/fonts.conf\n"
		"  reset          return to the theme colors\n"
		"  raw COMMAND    send a raw control command, e.g.\n"
		"                 raw pointer move 10 0\n"
		"                 raw key tap Return\n"
		"                 raw text hello world\n"
		"COLOR is #RRGGBB, RRGGBB, or #RRGGBBAA\n",
		prog, prog);
}

int
main(int argc, char *argv[])
{
	if (argc < 2) {
		usage(argv[0]);
		return 1;
	}

	char msg[96];
	if (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help")) {
		usage(argv[0]);
		return 0;
	}

	if (!strcmp(argv[1], "reload")) {
		if (argc != 2) {
			usage(argv[0]);
			return 1;
		}
		snprintf(msg, sizeof(msg), "reload\n");
	} else if (!strcmp(argv[1], "raw")) {
		if (argc < 3) {
			usage(argv[0]);
			return 1;
		}
		size_t used = 0;
		for (int i = 2; i < argc && used < sizeof(msg) - 2; i++) {
			int n = snprintf(msg + used, sizeof(msg) - used, "%s%s",
				i > 2 ? " " : "", argv[i]);
			if (n < 0) {
				break;
			}
			if ((size_t)n >= sizeof(msg) - used) {
				/* Truncated: snprintf returns the length it
				 * would have written, so never advance past
				 * the buffer. */
				used = sizeof(msg) - 2;
				break;
			}
			used += (size_t)n;
		}
		if (used > sizeof(msg) - 2) {
			used = sizeof(msg) - 2;
		}
		msg[used] = '\n';
		msg[used + 1] = '\0';
	} else if (!strcmp(argv[1], "fonts")) {
		if (argc != 2) {
			usage(argv[0]);
			return 1;
		}
		snprintf(msg, sizeof(msg), "fonts\n");
	} else if (!strcmp(argv[1], "reset")) {
		if (argc != 2) {
			usage(argv[0]);
			return 1;
		}
		snprintf(msg, sizeof(msg), "reset\n");
	} else if (!strcmp(argv[1], "rainbow")) {
		const char *mode = argc == 3 ? argv[2] : NULL;
		if ((argc != 2 && argc != 3)
				|| (mode && strcmp(mode, "on") != 0
					&& strcmp(mode, "off") != 0
					&& strcmp(mode, "toggle") != 0)) {
			usage(argv[0]);
			return 1;
		}
		if (mode) {
			snprintf(msg, sizeof(msg), "rainbow %s\n", mode);
		} else {
			snprintf(msg, sizeof(msg), "rainbow\n");
		}
	} else {
		const char *command;
		const char *color_arg;
		if (!strcmp(argv[1], "close")
				|| !strcmp(argv[1], "snap")
				|| !strcmp(argv[1], "accent")) {
			if (argc != 3) {
				usage(argv[0]);
				return 1;
			}
			command = argv[1];
			color_arg = argv[2];
		} else if (argc == 2) {
			command = "accent";
			color_arg = argv[1];
		} else {
			usage(argv[0]);
			return 1;
		}

		unsigned value = 0;
		int digits = 0;
		if (!parse_color(color_arg, &value, &digits)) {
			fprintf(stderr, "%s: color must be #RRGGBB or #RRGGBBAA\n",
				argv[0]);
			return 2;
		}
		if (digits == 8) {
			snprintf(msg, sizeof(msg), "%s #%08X\n", command, value);
		} else {
			snprintf(msg, sizeof(msg), "%s #%06X\n", command, value);
		}
	}

	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0) {
		perror("jtlabwcctl: socket");
		return 1;
	}

	struct sockaddr_un addr = { .sun_family = AF_UNIX };
	ctl_path(addr.sun_path, sizeof(addr.sun_path));
	if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
		fprintf(stderr,
			"jtlabwcctl: cannot connect to %s (is jtlabwc running?)\n",
			addr.sun_path);
		close(fd);
		return 1;
	}

	size_t len = strlen(msg);
	ssize_t n = send(fd, msg, len, MSG_NOSIGNAL);
	close(fd);
	return (n >= 0 && (size_t)n == len) ? 0 : 1;
}
