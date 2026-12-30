#ifndef WLR_USE_UNSTABLE
#define WLR_USE_UNSTABLE 1
#endif

#include "wlroots.c"
#include <stdbool.h>
#include <sys/types.h>
#include <wayland-util.h>
#include <limits.h>
#include <wayland-server-core.h>
#include <stdlib.h>
#include <xkbcommon/xkbcommon.h>
#include <stdint.h>
#include <cairo.h>
#include <pango/pango-font.h>
#include <wayland-server-protocol.h>
#include <wayland-server.h>
#include <assert.h>
#include <string.h>
#include <stddef.h>
#include <signal.h>
#include <strings.h>
#include <unistd.h>
#include <drm_fourcc.h>
#include <fcntl.h>
#include <glib.h>
#include <stdio.h>
#include <sys/wait.h>
#include <ctype.h>
#include <stdarg.h>
#include <sys/resource.h>
#include <locale.h>
#include <fnmatch.h>
#include <pango/pangocairo.h>
#include <pixman.h>
#include <time.h>
#include <getopt.h>
#include <float.h>
#include <math.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <poll.h>
#include <linux/input-event-codes.h>
#include <dirent.h>

static void jtlabwc_control_init(void);
static void jtlabwc_control_finish(void);

/* Focus-accent border animation (see ~/.config/jt/appearance.conf). */
struct ssd;
struct view;
struct menu;
struct jtlabwc_border_anim;
static bool jtlabwc_border_anim_enabled = true;
/* Color-only refreshes rebuild the SSD, which would otherwise re-arm the
 * border sweep on every rainbow tick. */
static bool jtlabwc_border_anim_quiet;
static struct wl_event_source *jtlabwc_border_anim_timer;
static struct wl_list jtlabwc_border_anim_running = {
	.prev = &jtlabwc_border_anim_running,
	.next = &jtlabwc_border_anim_running,
};
static void jtlabwc_appearance_config_load(void);
static void jtlabwc_border_anim_start(struct jtlabwc_border_anim *anim);
static void jtlabwc_border_anim_stop(struct jtlabwc_border_anim *anim);
static void jtlabwc_border_anim_finish(void);
static void jtlabwc_border_refresh(struct view *view);
static void jtlabwc_accent_line_color(float out[4]);

struct server;
struct cursor_context;
struct lab_data_buffer;

struct jtlabwc_border_anim {
	struct wl_list link;
	struct wlr_scene_tree *tree;
	struct wlr_scene_buffer *seg[2];
	struct view *view;
	struct wlr_scene_tree *frame_tree;
	bool running;
	bool was_live;
	bool was_active;
	int elapsed_ms;
};

/* One bright segment laps the rounded popup border when a menu opens. */
#define JTLABWC_MENU_LAP_MS 900
#define JTLABWC_MENU_LAP_TICK_MS 16
#define JTLABWC_MENU_LAP_THICKNESS 3
#define JTLABWC_MENU_INSET 5
struct jtlabwc_menu_border_anim {
	struct wl_list link;
	struct menu *menu;
	struct wlr_scene_tree *tree;
	struct wlr_scene_buffer *overlay;
	bool running;
	int elapsed_ms;
};
static struct wl_event_source *jtlabwc_menu_lap_timer;
static struct wl_list jtlabwc_menu_laps = {
	.prev = &jtlabwc_menu_laps,
	.next = &jtlabwc_menu_laps,
};
static void jtlabwc_menu_lap_start(struct menu *menu);
static void jtlabwc_menu_lap_stop(struct menu *menu);
static void jtlabwc_menu_lap_finish(void);
struct action {
	struct wl_list link;
	uint32_t type;
	struct wl_list args;
};
struct action *action_create(const char *action_name);
const char *action_get_str(struct action *action, const char *key,
	const char *default_value);
bool action_is_valid(struct action *action);
bool action_is_show_menu(struct action *action);
void action_arg_add_str(struct action *action, const char *key, const char *value);
void action_arg_from_xml_node(struct action *action, const char *nodename, const char *content);
void actions_run(struct view *activator, struct wl_list *actions, struct cursor_context *ctx);
void action_free(struct action *action);
void action_list_free(struct wl_list *action_list);
struct buf {
	char *data;
	int alloc;
	int len;
};
#define BUF_INIT ((struct buf){.data = ""})
void buf_expand_tilde(struct buf *s);

void buf_add_fmt(struct buf *s, const char *fmt, ...);
void buf_add(struct buf *s, const char *data);
void buf_add_char(struct buf *s, char ch);
void buf_clear(struct buf *s);
void buf_reset(struct buf *s);
void buf_move(struct buf *dst, struct buf *src);
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))
#define CONNECT_SIGNAL(src, dest, name) \
	(dest)->name.notify = handle_##name; \
	wl_signal_add(&(src)->events.name, &(dest)->name)
#ifndef MIN
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef MAX
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#endif
static inline void
wl_list_append(struct wl_list *list, struct wl_list *elm)
{
	wl_list_insert(list->prev, elm);
}
#define WL_LIST_INIT(head) {.prev = (head), .next = (head)}

void die_if_null(void *ptr);
void *xzalloc(size_t size);
#define znew(expr)       ((__typeof__(expr) *)xzalloc(sizeof(expr)))
#define znew_n(expr, n)  ((__typeof__(expr) *)xzalloc((size_t)(n) * sizeof(expr)))
void *xrealloc(void *ptr, size_t size);
#define xmalloc(size) xrealloc(NULL, (size_t)(size))
char *xstrdup(const char *str);
#define xstrdup_replace(ptr, str) do { \
	free(ptr); (ptr) = xstrdup(str); \
} while (0)
#define zfree(ptr) do { \
	free(ptr); (ptr) = NULL; \
} while (0)
enum lab_ssd_mode {
	LAB_SSD_MODE_NONE = 0,
	LAB_SSD_MODE_BORDER,
	LAB_SSD_MODE_FULL,
	LAB_SSD_MODE_INVALID,
};
enum lab_tristate {
	LAB_STATE_UNSPECIFIED = 0,
	LAB_STATE_ENABLED,
	LAB_STATE_DISABLED
};
enum lab_view_criteria {
	LAB_VIEW_CRITERIA_NONE = 0,
	LAB_VIEW_CRITERIA_CURRENT_WORKSPACE       = 1 << 0,
	LAB_VIEW_CRITERIA_FULLSCREEN              = 1 << 1,
	LAB_VIEW_CRITERIA_ALWAYS_ON_TOP           = 1 << 2,
	LAB_VIEW_CRITERIA_NO_DIALOG               = 1 << 5,
	LAB_VIEW_CRITERIA_NO_ALWAYS_ON_TOP        = 1 << 6,
	LAB_VIEW_CRITERIA_NO_SKIP_WINDOW_SWITCHER = 1 << 7,
	LAB_VIEW_CRITERIA_NO_OMNIPRESENT          = 1 << 8,
};

enum lab_tristate parse_tristate(const char *str);
int parse_bool(const char *str, int default_value);
pid_t spawn_primary_client(const char *command);
void spawn_async_no_shell(char const *command);
void spawn_sync_no_shell(char const *command);
static void jtlab_ctl_send(const char *cmd);

bool string_null_or_empty(const char *s);

void string_truncate_at_pattern(char *buf, const char *pattern);
char *strdup_printf(const char *fmt, ...);
char *str_join(const char *const parts[], const char *fmt, const char *sep);

bool str_equal(const char *a, const char *b);
struct border {
	int top;
	int right;
	int bottom;
	int left;
};

struct lab_data_buffer;
struct font {
	char *name;
	int size;
	PangoStyle slant;
	PangoWeight weight;
	bool absolute_size;
};
struct _PangoFontDescription *font_to_pango_desc(struct font *font);
int font_height(struct font *font);
int font_width(struct font *font, const char *string);



enum lab_edge {
	LAB_EDGE_NONE = 0,
	LAB_EDGE_TOP = (1 << 0),
	LAB_EDGE_BOTTOM = (1 << 1),
	LAB_EDGE_LEFT = (1 << 2),
	LAB_EDGE_RIGHT = (1 << 3),
	LAB_EDGE_CENTER = (1 << 4),
	LAB_EDGE_ANY = (1 << 5),
	LAB_EDGES_TOP_LEFT = (LAB_EDGE_TOP | LAB_EDGE_LEFT),
	LAB_EDGES_TOP_RIGHT = (LAB_EDGE_TOP | LAB_EDGE_RIGHT),
	LAB_EDGES_BOTTOM_LEFT = (LAB_EDGE_BOTTOM | LAB_EDGE_LEFT),
	LAB_EDGES_BOTTOM_RIGHT = (LAB_EDGE_BOTTOM | LAB_EDGE_RIGHT),
	LAB_EDGES_TOP_BOTTOM = (LAB_EDGE_TOP | LAB_EDGE_BOTTOM),
	LAB_EDGES_LEFT_RIGHT = (LAB_EDGE_LEFT | LAB_EDGE_RIGHT),
	LAB_EDGES_ALL = (LAB_EDGE_TOP | LAB_EDGE_BOTTOM |
			LAB_EDGE_LEFT | LAB_EDGE_RIGHT),
	LAB_EDGES_EXCEPT_TOP = (LAB_EDGES_ALL ^ LAB_EDGE_TOP),
	LAB_EDGES_EXCEPT_BOTTOM = (LAB_EDGES_ALL ^ LAB_EDGE_BOTTOM),
	LAB_EDGES_EXCEPT_LEFT = (LAB_EDGES_ALL ^ LAB_EDGE_LEFT),
	LAB_EDGES_EXCEPT_RIGHT = (LAB_EDGES_ALL ^ LAB_EDGE_RIGHT),
};
enum lab_edge lab_edge_parse(const char *direction, bool tiled, bool any);
bool lab_edge_is_cardinal(enum lab_edge edge);
enum lab_edge lab_edge_invert(enum lab_edge edge);
enum lab_node_type {
	LAB_NODE_NONE = 0,
	LAB_NODE_BUTTON_CLOSE = 1,
	LAB_NODE_BUTTON_MAXIMIZE,
	LAB_NODE_BUTTON_ICONIFY,
	LAB_NODE_BUTTON_FIRST = LAB_NODE_BUTTON_CLOSE,
	LAB_NODE_BUTTON_LAST = LAB_NODE_BUTTON_ICONIFY,
	LAB_NODE_BUTTON,
	LAB_NODE_TITLEBAR,
	LAB_NODE_CORNER_TOP_LEFT,
	LAB_NODE_CORNER_TOP_RIGHT,
	LAB_NODE_CORNER_BOTTOM_RIGHT,
	LAB_NODE_CORNER_BOTTOM_LEFT,
	LAB_NODE_BORDER_TOP,
	LAB_NODE_BORDER_RIGHT,
	LAB_NODE_BORDER_BOTTOM,
	LAB_NODE_BORDER_LEFT,
	LAB_NODE_BORDER,
	LAB_NODE_CLIENT,
	LAB_NODE_FRAME,
	LAB_NODE_ROOT,
	LAB_NODE_MENUITEM,
	LAB_NODE_LAYER_SURFACE,
	LAB_NODE_UNMANAGED,
	LAB_NODE_ALL,
	LAB_NODE_VIEW,
	LAB_NODE_XDG_POPUP,
	LAB_NODE_LAYER_POPUP,
	LAB_NODE_SESSION_LOCK_SURFACE,
	LAB_NODE_IME_POPUP,
	LAB_NODE_SSD_ROOT,
};
enum lab_node_type node_type_parse(const char *context);
bool node_type_contains(enum lab_node_type whole, enum lab_node_type part);
enum lab_edge node_type_to_edges(enum lab_node_type type);

#define TITLE_BUTTONS_MAX ((LAB_NODE_BUTTON_LAST + 1) - LAB_NODE_BUTTON_FIRST)
enum tearing_mode {
	LAB_TEARING_DISABLED = 0,
	LAB_TEARING_ENABLED,
	LAB_TEARING_FULLSCREEN,
	LAB_TEARING_FULLSCREEN_FORCED,
};
struct buf;
struct workspace_config {
	struct wl_list link;
	char *name;
};
struct rcxml {
	char *config_dir;
	bool xdg_shell_server_side_deco;
	enum tearing_mode allow_tearing;
	bool auto_enable_outputs;
	bool xwayland_persistence;
	bool primary_selection;
	enum lab_node_type title_buttons_right[TITLE_BUTTONS_MAX];
	int nr_title_buttons_right;
	bool ssd_keep_border;
	struct font font_activewindow;
	struct font font_inactivewindow;
	struct font font_menuheader;
	struct font font_menuitem;
	struct font font_osd;
	struct theme *theme;
	int repeat_rate;
	int repeat_delay;
	enum lab_tristate kb_numlock_enable;
	struct wl_list keybinds;
	long doubleclick_time;
	struct wl_list mousebinds;
	struct wl_list libinput_categories;
	int unsnap_threshold;
	int snap_edge_range_inner;
	int snap_edge_range_outer;
	int snap_edge_corner_range;
	bool snap_overlay_enabled;
	int snap_overlay_delay_inner;
	int snap_overlay_delay_outer;
	bool snap_top_maximize;
	bool resize_draw_contents;
	int resize_corner_range;
	int resize_minimum_area;
	struct {
		char *initial_workspace_name;
		struct wl_list workspaces;
	} workspace_config;
	unsigned int menu_ignore_button_release_period;
};
extern struct rcxml rc;
void rcxml_init(void);
struct input {
	struct wlr_input_device *wlr_input_device;
	struct seat *seat;
	double scroll_factor;
	struct wl_listener destroy;
	struct wl_list link;
};
void input_handlers_init(struct seat *seat);
void input_handlers_finish(struct seat *seat);

struct keyboard {
	struct input base;
	struct wlr_keyboard *wlr_keyboard;
	bool is_virtual;
	struct wl_listener modifiers;
	struct wl_listener key;
	uint32_t keybind_repeat_keycode;
	int32_t keybind_repeat_rate;
	struct wl_event_source *keybind_repeat;
};
void keyboard_reset_current_keybind(void);
void keyboard_configure(struct seat *seat, struct wlr_keyboard *kb,
	bool is_virtual);
void keyboard_group_init(struct seat *seat);
void keyboard_group_finish(struct seat *seat);
void keyboard_setup_handlers(struct keyboard *keyboard);
void keyboard_set_numlock(struct wlr_keyboard *keyboard);
void keyboard_cancel_keybind_repeat(struct keyboard *keyboard);
uint32_t keyboard_get_all_modifiers(struct seat *seat);

struct seat;
uint32_t *key_state_pressed_sent_keycodes(void);
int key_state_nr_pressed_sent_keycodes(void);
void key_state_set_pressed(uint32_t keycode, bool is_pressed);
void key_state_store_pressed_key_as_bound(uint32_t keycode);
bool key_state_corresponding_press_event_was_bound(uint32_t keycode);
void key_state_bound_key_remove(uint32_t keycode);
#define LABWC_VERSION "0.20.2"
#ifdef XWAYLAND
#define HAVE_XWAYLAND 1
#else
#define HAVE_XWAYLAND 0
#endif


#define LAB_SET_MAX_SIZE 16
struct lab_set {
	uint32_t values[LAB_SET_MAX_SIZE];
	size_t size;
};
bool lab_set_contains(struct lab_set *set, uint32_t value);
void lab_set_add(struct lab_set *set, uint32_t value);
void lab_set_remove(struct lab_set *set, uint32_t value);
struct view;
struct seat;
struct server;
enum lab_cursors {
	LAB_CURSOR_CLIENT = 0,
	LAB_CURSOR_DEFAULT,
	LAB_CURSOR_GRAB,
	LAB_CURSOR_RESIZE_NW,
	LAB_CURSOR_RESIZE_N,
	LAB_CURSOR_RESIZE_NE,
	LAB_CURSOR_RESIZE_E,
	LAB_CURSOR_RESIZE_SE,
	LAB_CURSOR_RESIZE_S,
	LAB_CURSOR_RESIZE_SW,
	LAB_CURSOR_RESIZE_W,
	LAB_CURSOR_COUNT
};
/* Built-in cursor shapes drawn in the cursor section below.  The first
 * entries mirror the LAB_CURSOR_* server states; the rest cover the
 * wp_cursor_shape_v1 shapes clients can request. */
enum jt_cursor_shape {
	JT_CURSOR_ARROW = 0,
	JT_CURSOR_GRAB,
	JT_CURSOR_GRABBING,
	JT_CURSOR_NW,
	JT_CURSOR_N,
	JT_CURSOR_NE,
	JT_CURSOR_E,
	JT_CURSOR_SE,
	JT_CURSOR_S,
	JT_CURSOR_SW,
	JT_CURSOR_W,
	JT_CURSOR_POINTER,
	JT_CURSOR_TEXT,
	JT_CURSOR_VERTICAL_TEXT,
	JT_CURSOR_CROSSHAIR,
	JT_CURSOR_CELL,
	JT_CURSOR_HELP,
	JT_CURSOR_CONTEXT_MENU,
	JT_CURSOR_PROGRESS,
	JT_CURSOR_WAIT,
	JT_CURSOR_ALL_SCROLL,
	JT_CURSOR_MOVE,
	JT_CURSOR_EW,
	JT_CURSOR_NS,
	JT_CURSOR_NESW,
	JT_CURSOR_NWSE,
	JT_CURSOR_ZOOM_IN,
	JT_CURSOR_ZOOM_OUT,
	JT_CURSOR_COPY,
	JT_CURSOR_ALIAS,
	JT_CURSOR_NO_DROP,
	JT_CURSOR_NOT_ALLOWED,
	JT_CURSOR_COUNT
};
struct cursor_context {
	struct view *view;
	struct wlr_scene_node *node;
	struct wlr_surface *surface;
	enum lab_node_type type;
	double sx, sy;
};
struct cursor_context_saved {
	struct cursor_context ctx;
	struct wl_listener view_destroy;
	struct wl_listener node_destroy;
	struct wl_listener surface_destroy;
};
struct cursor_context get_cursor_context(void);
void cursor_set(struct seat *seat, enum lab_cursors cursor);
void cursor_set_visible(struct seat *seat, bool visible);
void cursor_context_save(struct cursor_context_saved *saved_ctx,
	const struct cursor_context *ctx);
enum lab_edge cursor_get_resize_edges(struct wlr_cursor *cursor,
	const struct cursor_context *ctx);
enum lab_cursors cursor_get_from_edge(enum lab_edge resize_edges);
void cursor_update_focus(void);
void cursor_update_image(struct seat *seat);
bool cursor_process_motion(uint32_t time, double *sx, double *sy);
bool cursor_process_button_press(struct seat *seat, uint32_t button, uint32_t time_msec);
bool cursor_process_button_release(struct seat *seat, uint32_t button, uint32_t time_msec);
bool cursor_finish_button_release(struct seat *seat, uint32_t button);
void cursor_init(struct seat *seat);
void cursor_finish(struct seat *seat);
struct seat;
struct overlay {
	struct lab_scene_rect *rect;
	struct {
		enum lab_edge edge;
		struct output *output;
	} active;
	struct wl_event_source *timer;
};
void overlay_update(struct seat *seat);
void overlay_finish(struct seat *seat);
enum input_mode {
	LAB_INPUT_STATE_PASSTHROUGH = 0,
	LAB_INPUT_STATE_MOVE,
	LAB_INPUT_STATE_RESIZE,
	LAB_INPUT_STATE_MENU,
};
struct seat {
	struct wlr_seat *wlr_seat;
	struct wlr_keyboard_group *keyboard_group;
	enum lab_cursors server_cursor;
	enum jt_cursor_shape jt_cursor_shape;
	bool jt_client_cursor;
	bool cursor_visible;
	struct wlr_cursor *cursor;
	struct accumulated_scroll {
		double delta;
		double delta_discrete;
	} accumulated_scrolls[2];
	struct {
		struct wlr_surface *surface;
		struct wl_listener surface_destroy;
	} focus_override;
	struct wlr_pointer_constraint_v1 *current_constraint;
	struct wlr_layer_surface_v1 *focused_layer;
	struct input_method_relay *input_method_relay;
	struct cursor_context_saved pressed;
	struct lab_set bound_buttons;
	struct {
		bool active;
		struct {
			struct wl_listener request;
			struct wl_listener start;
			struct wl_listener destroy;
		} events;
		struct wlr_scene_tree *icons;
	} drag;
	struct overlay overlay;
	struct wl_list inputs;
	struct wl_listener new_input;
	struct wl_listener focus_change;
	struct {
		struct wl_listener motion;
		struct wl_listener motion_absolute;
		struct wl_listener button;
		struct wl_listener axis;
		struct wl_listener frame;
	} on_cursor;
	struct wlr_pointer_gestures_v1 *pointer_gestures;
	struct wl_listener pinch_begin;
	struct wl_listener pinch_update;
	struct wl_listener pinch_end;
	struct wl_listener swipe_begin;
	struct wl_listener swipe_update;
	struct wl_listener swipe_end;
	struct wl_listener hold_begin;
	struct wl_listener hold_end;
	struct wl_listener request_set_cursor;
	struct wl_listener request_set_shape;
	struct wl_listener request_set_selection;
	struct wl_listener request_set_primary_selection;
	struct wl_listener constraint_commit;
	struct wlr_virtual_pointer_manager_v1 *virtual_pointer;
	struct wl_listener new_virtual_pointer;
	struct wlr_virtual_keyboard_manager_v1 *virtual_keyboard;
	struct wl_listener new_virtual_keyboard;
};
struct server {
	struct wl_display *wl_display;
	struct wl_event_loop *wl_event_loop;
	struct wlr_renderer *renderer;
	struct wlr_allocator *allocator;
	struct wlr_backend *backend;
	struct headless {
		struct wlr_backend *backend;
	} headless;
	struct wlr_session *session;
	struct wlr_linux_dmabuf_v1 *linux_dmabuf;
	struct wlr_compositor *compositor;
	struct wl_event_source *sigint_source;
	struct wl_event_source *sigterm_source;
	struct wl_event_source *sigchld_source;
	struct wlr_xdg_shell *xdg_shell;
	struct wlr_layer_shell_v1 *layer_shell;
	struct wl_listener new_xdg_toplevel;
	struct wl_listener new_layer_surface;
	struct wl_listener kde_server_decoration;
	struct wl_listener xdg_toplevel_decoration;
#if HAVE_XWAYLAND
	struct wlr_xwayland *xwayland;
	struct wl_listener xwayland_xwm_ready;
	struct wl_listener xwayland_new_surface;
#endif
	struct wlr_xdg_activation_v1 *xdg_activation;
	struct wl_listener xdg_activation_request;
	struct wl_listener xdg_activation_new_token;
	struct {
		struct wlr_ext_foreign_toplevel_image_capture_source_manager_v1 *manager;
		struct {
			struct wl_listener new_request;
		} on;
	} toplevel_capture;
	struct wl_list views;
	uint64_t next_view_creation_id;
	struct wl_list unmanaged_surfaces;
	struct seat seat;
	struct wlr_scene *scene;
	struct wlr_scene_output_layout *scene_layout;
	bool direct_scanout_enabled;
	enum input_mode input_mode;
	struct view *grabbed_view;
	double grab_x, grab_y;
	struct wlr_box grab_box;
	enum lab_edge resize_edges;
	struct view *active_view;
	struct ssd_button *hovered_button;
	struct wlr_scene_tree *workspace_tree;
	struct wlr_scene_tree *xdg_popup_tree;
#if HAVE_XWAYLAND
	struct wlr_scene_tree *unmanaged_tree;
#endif
	struct wlr_scene_tree *menu_tree;
	struct {
		struct wl_list all;
		struct workspace *current;
		struct workspace *last;
		struct wlr_ext_workspace_manager_v1 *ext_manager;
		struct wlr_ext_workspace_group_handle_v1 *ext_group;
		struct {
			struct wl_listener commit;
		} on_ext_manager;
	} workspaces;
	struct wl_list outputs;
	struct wl_listener new_output;
	struct wlr_output_layout *output_layout;
	uint64_t next_output_id_bit;
	struct wl_listener output_layout_change;
	struct wlr_output_manager_v1 *output_manager;
	struct wl_listener output_manager_test;
	struct wl_listener output_manager_apply;
	int pending_output_layout_change;
	struct wl_listener renderer_lost;
	struct wlr_gamma_control_manager_v1 *gamma_control_manager_v1;
	struct session_lock_manager *session_lock_manager;
	struct wlr_foreign_toplevel_manager_v1 *foreign_toplevel_manager;
	struct wlr_ext_foreign_toplevel_list_v1 *foreign_toplevel_list;
	struct wlr_drm_lease_v1_manager *drm_lease_manager;
	struct wl_listener drm_lease_request;
	struct wlr_output_power_manager_v1 *output_power_manager_v1;
	struct wl_listener output_power_manager_set_mode;
	struct wlr_relative_pointer_manager_v1 *relative_pointer_manager;
	struct wlr_pointer_constraints_v1 *constraints;
	struct wl_listener new_constraint;
#ifdef FULLSCREEN_TEARING
	struct wlr_tearing_control_manager_v1 *tearing_control;
	struct wl_listener tearing_new_object;
#endif
	struct wlr_input_method_manager_v2 *input_method_manager;
	struct wlr_text_input_manager_v3 *text_input_manager;
	struct wlr_security_context_manager_v1 *security_context_manager_v1;
	struct menu *menu_current;
	struct wl_list menus;
	pid_t primary_client_pid;
	char *title_fmt;
};
extern struct server server;
void xdg_popup_create(struct view *view, struct wlr_xdg_popup *wlr_popup);
void xdg_shell_init(void);
void xdg_shell_finish(void);
void desktop_focus_view(struct view *view, bool raise);
void desktop_focus_view_or_surface(struct seat *seat, struct view *view,
	struct wlr_surface *surface, bool raise);
void desktop_arrange_all_views(void);
void desktop_update_top_layer_visibility(void);
void desktop_focus_topmost_view(void);
void seat_init(void);
void seat_finish(void);
void seat_force_focus_surface(struct seat *seat, struct wlr_surface *surface);
void seat_focus_surface(struct seat *seat, struct wlr_surface *surface);
void seat_focus_lock_surface(struct seat *seat, struct wlr_surface *surface);
void seat_set_focus_layer(struct seat *seat, struct wlr_layer_surface_v1 *layer);
void seat_output_layout_changed(struct seat *seat);
void seat_focus_override_begin(struct seat *seat, enum input_mode input_mode,
	enum lab_cursors cursor_shape);
void seat_focus_override_end(struct seat *seat, bool restore_focus);
void interactive_anchor_to_cursor(struct wlr_box *geo);
void interactive_set_grab_context(const struct cursor_context *ctx);
void interactive_begin(struct view *view, enum input_mode mode,
	enum lab_edge edges);
void interactive_finish(struct view *view);
void interactive_cancel(struct view *view);
bool edge_from_cursor(struct seat *seat, struct output **dest_output,
	enum lab_edge *edge1, enum lab_edge *edge2);
#ifdef FULLSCREEN_TEARING
void handle_tearing_new_object(struct wl_listener *listener, void *data);
#endif
void server_init(void);
void server_start(void);
void server_finish(void);
void create_constraint(struct wl_listener *listener, void *data);
void constrain_cursor(struct wlr_pointer_constraint_v1
	*constraint);
struct view;
struct server;
struct wl_list;
struct scaled_font_buffer;
enum menuitem_type {
	LAB_MENU_ITEM = 0,
	LAB_MENU_SEPARATOR_LINE,
	LAB_MENU_TITLE,
};
struct menuitem {
	struct wl_list actions;
	char *text;
	const char *arrow;
	uint32_t accelerator;
	struct menu *parent;
	struct menu *submenu;
	bool selectable;
	bool use_markup;
	enum menuitem_type type;
	int native_width;
	struct wlr_scene_tree *tree;
	struct wlr_scene_tree *normal_tree;
	struct wlr_scene_tree *selected_tree;
	struct view *client_list_view;
	struct wl_list link;
};
struct menu {
	char *id;
	char *label;
	struct menu *parent;
	struct {
		int width;
		int height;
	} size;
	struct wl_list menuitems;
	struct {
		struct menu *menu;
		struct menuitem *item;
	} selection;
	struct wlr_scene_tree *scene_tree;
	struct wlr_scene_buffer *display;
	struct jtlabwc_menu_border_anim border_anim;
	bool align_left;
	struct view *triggered_by_view;
	struct wl_list link;
};
void menu_item_select_next(void);
void menu_item_select_previous(void);
bool menu_item_select_by_accelerator(uint32_t accelerator);
void menu_submenu_open_selected(void);
void menu_submenu_enter(void);
void menu_submenu_leave(void);
bool menu_call_selected_actions(void);
void menu_init(void);
void menu_on_view_destroy(struct view *view);
struct menu *menu_get_by_id(const char *id);
void menu_open(struct menu *menu, int x, int y);
void menu_process_cursor_motion(struct wlr_scene_node *node);
void menu_close(void);
#define LAB_NR_LAYERS (4)
struct output {
	struct wl_list link;
	struct wlr_output *wlr_output;
	struct wlr_output_state pending;
	struct wlr_scene_output *scene_output;
	struct wlr_scene_tree *layer_tree[LAB_NR_LAYERS];
	struct wlr_scene_tree *layer_popup_tree;
	struct wlr_scene_tree *session_lock_tree;
	struct wlr_box usable_area;
	struct wl_listener destroy;
	struct wl_listener frame;
	struct wl_listener request_state;
	uint64_t id_bit;
};
#undef LAB_NR_LAYERS
void output_init(void);
void output_finish(void);
struct output *output_from_wlr_output(struct wlr_output *wlr_output);
struct output *output_from_name(const char *name);
struct output *output_nearest_to(int lx, int ly);
struct output *output_nearest_to_cursor(void);
struct output *output_get_adjacent(struct output *output,
	enum lab_edge edge, bool wrap);
bool output_is_usable(struct output *output);
void output_update_usable_area(struct output *output);
void output_update_all_usable_areas(bool layout_changed);
bool output_get_tearing_allowance(struct output *output);
/* Persisted scale for an output from ~/.config/jt/scaling.conf, or 0 when
 * the file has no entry for it.  Defined with the other jt config loaders. */
double jtlabwc_scaling_for_output(const char *name);


int jtlabwc_orientation_for_output(const char *name);
bool jtlabwc_position_for_output(const char *name, int *x, int *y);
struct wlr_output_mode *jtlabwc_persisted_mode(struct wlr_output *output);
struct wlr_box output_usable_area_in_layout_coords(struct output *output);
void handle_output_power_manager_set_mode(struct wl_listener *listener,
	void *data);
struct server;
struct seat;
struct view;
struct server;
struct output;
struct wl_list;
struct multi_rect;
void show_desktop_toggle(void);
void show_desktop_reset(void);
struct server;
struct ssd;
struct ssd_button;
struct view;
struct ssd *ssd_create(struct view *view, bool active);
struct border ssd_get_margin(const struct ssd *ssd);
void ssd_update_margin(struct ssd *ssd);
void ssd_set_active(struct ssd *ssd, bool active);
void ssd_update_geometry(struct ssd *ssd);
void ssd_destroy(struct ssd *ssd);
void ssd_set_titlebar(struct ssd *ssd, bool enabled);
void ssd_update_hovered_button(struct wlr_scene_node *node);
void ssd_button_free(struct ssd_button *button);
enum lab_node_type ssd_get_resizing_type(const struct ssd *ssd,
	struct wlr_cursor *cursor);
struct border ssd_thickness(struct view *view);
struct wlr_box ssd_max_extents(struct view *view);

struct lab_img;
enum lab_gradient {
	LAB_GRADIENT_NONE,
	LAB_GRADIENT_VERTICAL,
	LAB_GRADIENT_SPLITVERTICAL,
};
enum lab_justification {
	LAB_JUSTIFY_LEFT,
	LAB_JUSTIFY_CENTER,
	LAB_JUSTIFY_RIGHT,
};
struct theme_snapping_overlay {
	bool bg_enabled;
	bool border_enabled;
	float bg_color[4];
	int border_width;
	float border_color[3][4];
};
enum lab_button_state {
	LAB_BS_DEFAULT = 0,
	LAB_BS_HOVERED = 1 << 0,
	LAB_BS_TOGGLED = 1 << 1,
	LAB_BS_ALL = LAB_BS_HOVERED | LAB_BS_TOGGLED,
};
struct theme_background {
	enum lab_gradient gradient;
	float color[4];
	float color_split_to[4];
	float color_to[4];
	float color_to_split_to[4];
};
struct theme {
	int border_width;
	int window_titlebar_padding_width;
	int window_titlebar_padding_height;
	int titlebar_height;
	int window_button_width;
	int window_button_height;
	int window_button_spacing;
	float window_button_hover_bg_color[4];
	struct {
		struct theme_background title_bg;
		float button_colors[LAB_NODE_BUTTON_LAST + 1][4];
		float border_color[4];
		float label_text_color[4];
		struct lab_img *button_imgs
			[LAB_NODE_BUTTON_LAST + 1][LAB_BS_ALL + 1];
		cairo_pattern_t *titlebar_pattern;
		struct lab_data_buffer *titlebar_fill;
	} window;
	int menu_item_height;
	int menu_header_height;
	int menu_overlap_x;
	int menu_overlap_y;
	int menu_min_width;
	int menu_max_width;
	int menu_border_width;
	float menu_border_color[4];
	int menu_items_padding_x;
	int menu_items_padding_y;
	float menu_items_bg_color[4];
	float menu_items_text_color[4];
	float menu_items_active_bg_color[4];
	float menu_items_active_text_color[4];
	int menu_separator_line_thickness;
	int menu_separator_padding_width;
	int menu_separator_padding_height;
	float menu_separator_color[4];
	float menu_title_bg_color[4];
	enum lab_justification menu_title_text_justify;
	float menu_title_text_color[4];
	int osd_border_width;
	float osd_bg_color[4];
	float osd_border_color[4];
	float osd_label_text_color[4];
	struct theme_snapping_overlay snapping_overlay_edge;
};
void theme_init(struct theme *theme);
void theme_finish(struct theme *theme);
#define LAB_MIN_VIEW_WIDTH 100
#define LAB_MIN_VIEW_HEIGHT 60
#define VIEW_FALLBACK_X 100
#define VIEW_FALLBACK_Y 100
#define VIEW_FALLBACK_WIDTH  640
#define VIEW_FALLBACK_HEIGHT 480
enum view_type {
	LAB_XDG_SHELL_VIEW,
#if HAVE_XWAYLAND
	LAB_XWAYLAND_VIEW,
#endif
};
enum ssd_preference {
	LAB_SSD_PREF_UNSPEC = 0,
	LAB_SSD_PREF_CLIENT,
	LAB_SSD_PREF_SERVER,
};
enum view_wants_focus {
	VIEW_WANTS_FOCUS_NEVER = 0,
	VIEW_WANTS_FOCUS_ALWAYS,
	VIEW_WANTS_FOCUS_LIKELY,
	VIEW_WANTS_FOCUS_UNLIKELY,
};
enum view_layer {
	VIEW_LAYER_NORMAL = 0,
	VIEW_LAYER_ALWAYS_ON_TOP,
	VIEW_LAYER_ALWAYS_ON_BOTTOM,
};
struct view;
struct foreign_toplevel;
struct mappable {
	bool connected;
	struct wl_listener map;
	struct wl_listener unmap;
};
struct view_size_hints {
	int min_width;
	int min_height;
	int width_inc;
	int height_inc;
	int base_width;
	int base_height;
};
struct view_impl {
	void (*configure)(struct view *view, struct wlr_box geo);
	void (*close)(struct view *view);
	void (*set_activated)(struct view *view, bool activated);
	void (*set_fullscreen)(struct view *view, bool fullscreen);
	void (*notify_tiled)(struct view *view);
	void (*maximize)(struct view *view, bool maximized);
	void (*minimize)(struct view *view, bool minimize);
	struct view *(*get_parent)(struct view *self);
	struct view *(*get_root)(struct view *self);
	void (*append_children)(struct view *self, struct wl_array *children);
	bool (*is_modal_dialog)(struct view *self);
	struct view_size_hints (*get_size_hints)(struct view *self);
	enum view_wants_focus (*wants_focus)(struct view *self);
	void (*offer_focus)(struct view *self);
	bool (*has_strut_partial)(struct view *self);
	pid_t (*get_pid)(struct view *view);
};
struct view {
	enum view_type type;
	const struct view_impl *impl;
	struct wl_list link;
	struct wl_list cycle_link;
	struct output *output;
	uint64_t outputs;
	struct workspace *workspace;
	struct wlr_surface *surface;
	struct wlr_scene_tree *scene_tree;
	struct wlr_scene_tree *content_tree;
	struct wlr_scene_tree *capture_content_tree;
	char *title;
	char *app_id;
	struct {
		struct wlr_scene *scene;
		struct wlr_ext_image_capture_source_v1 *source;
		struct wl_listener on_capture_source_destroy;
	} capture;
	bool mapped;
	bool been_mapped;
	uint64_t creation_id;
	enum lab_ssd_mode ssd_mode;
	enum ssd_preference ssd_preference;
	bool minimized;
	bool was_minimized_by_show_desktop_action;
	bool maximized;
	bool fullscreen;
	bool tearing_hint;
	enum lab_tristate force_tearing;
	enum view_layer layer;
	bool visible_on_all_workspaces;
	enum lab_edge tiled;
	struct wlr_box current;
	struct wlr_box pending;
	struct wlr_box natural_geometry;
	struct {
		char *output_name;
		struct wlr_box relative_geo;
		struct wlr_box layout_geo;
	} last_placement;
	bool adjusting_for_layout_change;
	uint32_t pending_configure_serial;
	struct wl_event_source *pending_configure_timeout;
	struct ssd *ssd;
	struct jtlabwc_border_anim border_anim;
	struct resize_outlines {
		struct wlr_box view_geo;
		struct lab_scene_rect *rect;
	} resize_outlines;
	struct mappable mappable;
	struct wl_listener destroy;
	struct wl_listener commit;
	struct wl_listener request_move;
	struct wl_listener request_resize;
	struct wl_listener request_minimize;
	struct wl_listener request_maximize;
	struct wl_listener request_fullscreen;
	struct wl_listener set_title;
	struct foreign_toplevel *foreign_toplevel;
	struct {
		struct wl_signal new_app_id;
		struct wl_signal new_title;
		struct wl_signal new_outputs;
		struct wl_signal maximized;
		struct wl_signal minimized;
		struct wl_signal fullscreened;
		struct wl_signal activated;
		struct wl_signal always_on_top;
		struct wl_signal destroy;
	} events;
};
struct xdg_toplevel_view {
	struct view base;
	struct wlr_xdg_surface *xdg_surface;
	struct wlr_scene_rect *fullscreen_bg;
	struct wl_listener set_app_id;
	struct wl_listener request_show_window_menu;
	struct wl_listener set_parent;
	struct wl_listener new_popup;
};
struct view *view_from_wlr_surface(struct wlr_surface *surface);
#define for_each_view(view, head, criteria)           \
	for (view = view_next(head, NULL, criteria);  \
	     view;                                    \
	     view = view_next(head, view, criteria))
struct view *view_next(struct wl_list *head, struct view *view,
	enum lab_view_criteria criteria);

enum view_wants_focus view_wants_focus(struct view *view);
struct wlr_box view_get_edge_snap_box(struct view *view, struct output *output,
	enum lab_edge edge);
bool view_is_focusable(struct view *view);
void view_offer_focus(struct view *view);
struct wlr_box view_get_edge_snap_box(struct view *view, struct output *output,
	enum lab_edge edge);
void mappable_connect(struct mappable *mappable, struct wlr_surface *surface,
	wl_notify_func_t notify_map, wl_notify_func_t notify_unmap);
void mappable_disconnect(struct mappable *mappable);
void view_set_activated(struct view *view, bool activated);
void view_set_output(struct view *view, struct output *output);
void view_close(struct view *view);
void view_move_resize(struct view *view, struct wlr_box geo);
void view_move(struct view *view, int x, int y);
void view_moved(struct view *view);
void view_minimize(struct view *view, bool minimized);
bool view_compute_centered_position(struct view *view,
	const struct wlr_box *ref, int w, int h, int *x, int *y);
struct wlr_box view_get_fallback_natural_geometry(struct view *view);
void view_store_natural_geometry(struct view *view);
void view_apply_natural_geometry(struct view *view);
int view_effective_height(struct view *view, bool use_pending);
bool view_compute_cascaded_position(struct view *view, struct wlr_box *geom,
	const struct wlr_box *origin);
void view_place_cascaded(struct view *view);
void view_constrain_size_to_that_of_usable_area(struct view *view);
void view_set_maximized(struct view *view, bool maximized);
void view_set_untiled(struct view *view);
void view_maximize(struct view *view, bool maximized);
void view_set_fullscreen(struct view *view, bool fullscreen);
void view_toggle_maximize(struct view *view);
bool view_wants_decorations(struct view *view);
void view_toggle_decorations(struct view *view);
void view_set_layer(struct view *view, enum view_layer layer);
void view_toggle_always_on_top(struct view *view);
void view_toggle_visible_on_all_workspaces(struct view *view);
bool view_is_tiled(struct view *view);
bool view_is_floating(struct view *view);
void view_move_to_workspace(struct view *view, struct workspace *workspace);
bool view_titlebar_visible(struct view *view);
void view_set_ssd_mode(struct view *view, enum lab_ssd_mode mode);
void view_toggle_fullscreen(struct view *view);
void view_save_last_placement(struct view *view);
void view_adjust_for_layout_change(struct view *view);
void view_snap_to_edge(struct view *view, enum lab_edge direction,
	bool across_outputs, bool combine);
void view_move_to_front(struct view *view);

bool view_is_modal_dialog(struct view *view);
struct view *view_get_modal_dialog(struct view *view);
bool view_on_output(struct view *view, struct output *output);
bool view_has_strut_partial(struct view *view);
void view_set_title(struct view *view, const char *title);
void view_set_app_id(struct view *view, const char *app_id);
void view_reload_ssd(struct view *view);
struct view_size_hints view_get_size_hints(struct view *view);
void view_adjust_size(struct view *view, int *w, int *h);
void view_on_output_destroy(struct view *view);
void view_update_visibility(struct view *view);
void view_init(struct view *view);
void view_destroy(struct view *view);
struct wlr_xdg_surface *xdg_surface_from_view(struct view *view);
bool view_matches_criteria(struct view *view, enum lab_view_criteria criteria);
struct seat;
struct server;
struct workspace {
	struct wl_list link;
	char *name;
	struct wlr_scene_tree *tree;
	struct wlr_scene_tree *view_trees[3];
	struct wlr_ext_workspace_handle_v1 *ext_workspace;
};
void workspaces_init(void);
void workspaces_switch_to(struct workspace *target, bool update_focus);
void workspaces_destroy(void);
struct workspace *workspaces_find(struct workspace *anchor, const char *name,
	bool wrap);
struct lab_data_buffer {
	struct wlr_buffer base;
	bool surface_owns_data;
	cairo_surface_t *surface;
	void *data;
	uint32_t format;
	size_t stride;
	uint32_t logical_width;
	uint32_t logical_height;
};
struct lab_data_buffer *buffer_adopt_cairo_surface(cairo_surface_t *surface);
struct lab_data_buffer *buffer_create_cairo(uint32_t logical_width,
	uint32_t logical_height, float scale);
struct lab_data_buffer *buffer_create_from_data(void *pixel_data, uint32_t width,
	uint32_t height, uint32_t stride);
struct lab_data_buffer *buffer_resize(struct lab_data_buffer *src_buffer,
	int width, int height, double scale);
void box_center(int width, int height, const struct wlr_box *ref,
	const struct wlr_box *bound, int *x, int *y);
struct wlr_box box_fit_within(int width, int height, struct wlr_box *bound);
struct lab_img {
	struct wl_array modifiers;
	struct lab_img_data *data;
};
struct lab_img *lab_img_load_from_bitmap(const char *bitmap, float *rgba);
typedef void (*lab_img_modifier_func_t)(cairo_t *cairo, int w, int h);
struct lab_img *lab_img_copy(struct lab_img *img);
void lab_img_add_modifier(struct lab_img *img, lab_img_modifier_func_t modifier);
struct lab_data_buffer *lab_img_render(struct lab_img *img,
	int width, int height, double scale);
void lab_img_destroy(struct lab_img *img);
bool lab_img_equal(struct lab_img *img_a, struct lab_img *img_b);
void increase_nofile_limit(void);
void restore_nofile_limit(void);
struct path {
	char *string;
	struct wl_list link;
};


struct lab_scene_rect_options {
	float **border_colors;
	int nr_borders;
	int border_width;
	float *bg_color;
	int width;
	int height;
};
struct lab_scene_rect {
	struct wlr_scene_tree *tree;
	int border_width;
	int nr_borders;
	struct border_scene *borders;
	struct wlr_scene_rect *fill;
	struct wl_listener node_destroy;
};
struct lab_scene_rect *lab_scene_rect_create(struct wlr_scene_tree *parent,
	struct lab_scene_rect_options *opts);
void lab_scene_rect_set_size(struct lab_scene_rect *rect, int width, int height);
struct wlr_surface *lab_wlr_surface_from_node(struct wlr_scene_node *node);
struct wlr_scene_tree *lab_wlr_scene_tree_create(struct wlr_scene_tree *parent);
struct wlr_scene_rect *lab_wlr_scene_rect_create(struct wlr_scene_tree *parent,
	int width, int height, const float color[static 4]);
struct wlr_scene_buffer *lab_wlr_scene_buffer_create(
	struct wlr_scene_tree *parent, struct wlr_buffer *buffer);
bool lab_wlr_scene_output_commit(struct wlr_scene_output *scene_output,
	struct wlr_output_state *state);
struct node_descriptor {
	enum lab_node_type type;
	struct view *view;
	void *data;
	struct wl_listener destroy;
};
void node_descriptor_create(struct wlr_scene_node *scene_node,
	enum lab_node_type type, struct view *view, void *data);
struct view *node_view_from_node(struct wlr_scene_node *wlr_scene_node);
struct lab_layer_surface *node_layer_surface_from_node(
	struct wlr_scene_node *wlr_scene_node);
struct menuitem *node_menuitem_from_node(
	struct wlr_scene_node *wlr_scene_node);
struct ssd_button *node_try_ssd_button_from_node(
	struct wlr_scene_node *wlr_scene_node);
struct scaled_buffer;
struct scaled_font_buffer {
	struct wlr_scene_buffer *scene_buffer;
	int width;
	int height;
	char *text;
	bool use_markup;
	int max_width;
	float color[4];
	float bg_color[4];
	struct font font;
	struct scaled_buffer *scaled_buffer;
};



void set_cairo_color(cairo_t *cairo, const float *color);
cairo_pattern_t *color_to_pattern(const float *color);

#define zfree_pattern(ptr) do { \
	if (ptr) { \
		cairo_pattern_destroy(ptr); \
		(ptr) = NULL; \
	} \
} while (0)
#define LAB_SCALED_BUFFER_MAX_CACHE 2
struct lab_data_buffer;
struct scaled_buffer;
struct scaled_buffer_impl {
	struct lab_data_buffer *(*create_buffer)
		(struct scaled_buffer *scaled_buffer, double scale);
	void (*destroy)(struct scaled_buffer *scaled_buffer);
	bool (*equal)(struct scaled_buffer *scaled_buffer_a,
		struct scaled_buffer *scaled_buffer_b);
};
struct scaled_buffer {
	struct wlr_scene_buffer *scene_buffer;
	int width;
	int height;
	void *data;
	bool drop_buffer;
	double active_scale;
	struct wl_list cache;
	struct wl_listener destroy;
	struct wl_listener outputs_update;
	const struct scaled_buffer_impl *impl;
	struct wl_list link;
};
struct scaled_buffer *scaled_buffer_create(
	struct wlr_scene_tree *parent,
	const struct scaled_buffer_impl *implementation,
	bool drop_buffer);
void scaled_buffer_request_update(struct scaled_buffer *self,
	int width, int height);
void scaled_buffer_invalidate_sharing(void);
struct scaled_buffer_cache_entry {
	struct wl_list link;
	struct wlr_buffer *buffer;
	double scale;
};
struct lab_data_buffer;
struct lab_data_buffer *img_xbm_load_from_bitmap(const char *bitmap, float *rgba);
struct lab_img;
struct scaled_img_buffer {
	struct scaled_buffer *scaled_buffer;
	struct wlr_scene_buffer *scene_buffer;
	struct lab_img *img;
	int width;
	int height;
};
struct scaled_img_buffer *scaled_img_buffer_create(struct wlr_scene_tree *parent,
	struct lab_img *img, int width, int height);
struct seat;
void dnd_init(struct seat *seat);
void dnd_finish(struct seat *seat);
struct server;
struct output;
struct seat;
struct lab_layer_surface {
	struct wlr_layer_surface_v1 *layer_surface;
	struct wlr_scene_layer_surface_v1 *scene_layer_surface;
	bool mapped;
	bool being_unmapped;
	struct wl_listener map;
	struct wl_listener unmap;
	struct wl_listener surface_commit;
	struct wl_listener output_destroy;
	struct wl_listener node_destroy;
	struct wl_listener new_popup;
};
struct lab_layer_popup {
	struct wlr_xdg_popup *wlr_popup;
	struct wlr_scene_tree *scene_tree;
	bool parent_was_focused;
	struct wlr_box output_toplevel_sx_box;
	struct wl_listener commit;
	struct wl_listener destroy;
	struct wl_listener new_popup;
	struct wl_listener reposition;
};
void layers_init(void);
void layers_finish(void);
void layers_arrange(struct output *output);
void layer_try_set_focus(struct seat *seat,
	struct wlr_layer_surface_v1 *layer_surface);
struct border;
struct output;
struct server;
struct view;
struct wl_display;
enum mouse_event {
	MOUSE_ACTION_NONE = 0,
	MOUSE_ACTION_DOUBLECLICK,
	MOUSE_ACTION_CLICK,
	MOUSE_ACTION_PRESS,
	MOUSE_ACTION_RELEASE,
	MOUSE_ACTION_DRAG,
	MOUSE_ACTION_SCROLL,
};
enum direction {
	LAB_DIRECTION_INVALID = 0,
	LAB_DIRECTION_LEFT,
	LAB_DIRECTION_RIGHT,
	LAB_DIRECTION_UP,
	LAB_DIRECTION_DOWN,
};
struct mousebind {
	enum lab_node_type context;
	uint32_t button;
	enum direction direction;
	uint32_t modifiers;
	enum mouse_event mouse_event;
	struct wl_list actions;
	struct wl_list link;
	bool pressed_in_context;
};
enum mouse_event mousebind_event_from_str(const char *str);
uint32_t mousebind_button_from_str(const char *str, uint32_t *modifiers);
enum direction mousebind_direction_from_str(const char *str, uint32_t *modifiers);
struct mousebind *mousebind_create(const char *context);
struct seat;
void gestures_init(struct seat *seat);
void gestures_finish(struct seat *seat);
struct view;
bool resistance_unsnap_apply(struct view *view, int *x, int *y);
struct view;
void resize_outlines_update(struct view *view, struct wlr_box new_geo);
void resize_outlines_finish(struct view *view);
bool resize_outlines_enabled(struct view *view);
#if HAVE_XWAYLAND
struct xwayland_unmanaged {
	struct wlr_xwayland_surface *xwayland_surface;
	struct wlr_scene_node *node;
	struct wl_list link;
	struct mappable mappable;
	struct wl_listener associate;
	struct wl_listener dissociate;
	struct wl_listener grab_focus;
	struct wl_listener request_activate;
	struct wl_listener request_configure;
	struct wl_listener set_geometry;
	struct wl_listener destroy;
	struct wl_listener set_override_redirect;
	bool ever_grabbed_focus;
};
struct xwayland_view {
	struct view base;
	struct wlr_xwayland_surface *xwayland_surface;
	bool focused_before_map;
	bool initial_geometry_set;
	struct wl_listener associate;
	struct wl_listener dissociate;
	struct wl_listener request_above;
	struct wl_listener request_activate;
	struct wl_listener request_close;
	struct wl_listener request_configure;
	struct wl_listener set_class;
	struct wl_listener set_decorations;
	struct wl_listener set_override_redirect;
	struct wl_listener set_strut_partial;
	struct wl_listener focus_in;
	struct {
		struct wl_listener always_on_top;
	} on_view;
};
void xwayland_unmanaged_create(struct wlr_xwayland_surface *xsurface, bool mapped);
void xwayland_view_create(struct wlr_xwayland_surface *xsurface, bool mapped);
void xwayland_server_init(struct wlr_compositor *compositor);
void xwayland_server_finish(void);
void xwayland_adjust_usable_area(struct view *view,
	struct wlr_output_layout *layout, struct wlr_output *output,
	struct wlr_box *usable);
void xwayland_update_workarea(void);
void xwayland_flush(void);
#endif
struct keyboard;
struct input_method_relay {
	struct seat *seat;
	struct wl_list text_inputs;
	struct wlr_input_method_v2 *input_method;
	struct wlr_surface *focused_surface;
	struct text_input *active_text_input;
	struct wl_list popups;
	struct wlr_scene_tree *popup_tree;
	struct wl_listener new_text_input;
	struct wl_listener new_input_method;
	struct wl_listener input_method_commit;
	struct wl_listener input_method_grab_keyboard;
	struct wl_listener input_method_destroy;
	struct wl_listener input_method_new_popup_surface;
	struct wl_listener keyboard_grab_destroy;
	struct wl_listener focused_surface_destroy;
};
struct input_method_popup {
	struct wlr_input_popup_surface_v2 *popup_surface;
	struct wlr_scene_tree *tree;
	struct input_method_relay *relay;
	struct wl_list link;
	struct wl_listener destroy;
	struct wl_listener commit;
};
struct text_input {
	struct input_method_relay *relay;
	struct wlr_text_input_v3 *input;
	struct wl_list link;
	struct wl_listener enable;
	struct wl_listener commit;
	struct wl_listener disable;
	struct wl_listener destroy;
};
bool input_method_keyboard_grab_forward_key(struct keyboard *keyboard,
	struct wlr_keyboard_key_event *event);
bool input_method_keyboard_grab_forward_modifiers(struct keyboard *keyboard);
struct input_method_relay *input_method_relay_create(struct seat *seat);
void input_method_relay_finish(struct input_method_relay *relay);
void input_method_relay_set_focus(struct input_method_relay *relay,
	struct wlr_surface *surface);
#define MAX_KEYSYMS 32
#define MAX_KEYCODES 16
struct server;
struct keybind {
	uint32_t modifiers;
	xkb_keysym_t *keysyms;
	size_t keysyms_len;
	bool use_syms_only;
	xkb_keycode_t keycodes[MAX_KEYCODES];
	size_t keycodes_len;
	int keycodes_layout;
	bool allow_when_locked;
	struct wl_list actions;
	struct wl_list link;
	bool on_release;
};
struct keybind *keybind_create(const char *keybind);
void keybind_destroy(struct keybind *keybind);
uint32_t parse_modifier(const char *symname);
bool keybind_contains_keycode(struct keybind *keybind, xkb_keycode_t keycode);
bool keybind_contains_keysym(struct keybind *keybind, xkb_keysym_t keysym);
void keybind_update_keycodes(void);
struct output;
struct server;
struct session_lock_manager {
	struct wlr_session_lock_manager_v1 *wlr_manager;
	struct view *last_active_view;
	struct wlr_surface *focused;
	struct wlr_session_lock_v1 *lock;
	bool locked;
	struct wl_list lock_outputs;
	struct wl_listener new_lock;
	struct wl_listener destroy;
	struct wl_listener lock_new_surface;
	struct wl_listener lock_unlock;
	struct wl_listener lock_destroy;
};
void session_lock_init(void);
void session_lock_output_create(struct session_lock_manager *manager, struct output *output);
void session_lock_update_for_layout_change(void);
struct server;
void session_environment_init(void);
void session_autostart_init(void);
void session_shutdown(void);
struct output;
void output_state_init(struct output *output);
bool output_state_commit(struct output *output);
struct view;
struct server;
struct view;
struct view;
enum lab_libinput_device_type {
	LAB_LIBINPUT_DEVICE_NONE = 0,
	LAB_LIBINPUT_DEVICE_DEFAULT,
	LAB_LIBINPUT_DEVICE_TOUCHPAD,
	LAB_LIBINPUT_DEVICE_NON_TOUCH,
};
struct libinput_category {
	enum lab_libinput_device_type type;
	char *name;
	struct wl_list link;
	float pointer_speed;
	int natural_scroll;
	int left_handed;
	enum libinput_config_tap_state tap;
	enum libinput_config_tap_button_map tap_button_map;
	int tap_and_drag;
	int drag_lock;
	int three_finger_drag;
	int accel_profile;
	int middle_emu;
	int dwt;
	int click_method;
	int scroll_method;
	int scroll_button;
	int send_events_mode;
	bool have_calibration_matrix;
	double scroll_factor;
	float calibration_matrix[6];
};
struct libinput_category *libinput_category_create(void);
struct libinput_category *libinput_category_get_default(void);
struct server;
struct view;
void kde_server_decoration_init(void);
void xdg_server_decoration_init(void);
void kde_server_decoration_update_default(void);
void kde_server_decoration_set_view(struct view *view, struct wlr_surface *surface);
void kde_server_decoration_finish(void);
void xdg_server_decoration_finish(void);
#define wl_array_for_each_reverse(pos, array)                                          \
	for (pos = !(array)->data ? NULL                                               \
		: (void *)((const char *)(array)->data + (array)->size - sizeof(pos)); \
		pos && (const char *)pos >= (const char *)(array)->data;               \
		(pos)--)
#define array_add(_arr, _val) do {                           \
		__typeof__(_val) *_entry = wl_array_add(     \
			(_arr), sizeof(__typeof__(_val)));   \
		die_if_null(_entry);                         \
		*_entry = (_val);                            \
	} while (0)
struct view;
struct ssd {
	struct view *view;
	struct wlr_scene_tree *tree;
	struct {
		bool was_maximized;
		struct wlr_box geometry;
	} state;
	bool active;
	struct ssd_extents_scene {
		struct wlr_scene_tree *tree;
		struct wlr_scene_rect *top, *bottom, *left, *right;
	} extents;
	struct ssd_titlebar_scene {
		int height;
		struct wlr_scene_tree *tree;
		/* One titlebar for both focus states: active and inactive
		 * share the same background and buttons. */
		struct wlr_scene_buffer *bar;
		/* The accent stripe is shown only while the window is focused. */
		struct wlr_scene_rect *accent_line;
		struct wl_list buttons_right;
	} titlebar;
	struct ssd_border_scene {
		struct wlr_scene_tree *tree;
		struct wlr_scene_rect *top, *bottom, *left, *right;
	} border;
	struct border margin;
};
struct ssd_button {
	struct wlr_scene_node *node;
	enum lab_node_type type;
	uint8_t state_set;
	struct scaled_img_buffer *img_buffers[LAB_BS_ALL + 1];
	struct wl_list link;
};
struct ssd_button *attach_ssd_button(struct wl_list *button_parts,
	enum lab_node_type type, struct wlr_scene_tree *parent,
	struct lab_img *imgs[LAB_BS_ALL + 1], int x, int y,
	struct view *view);
void ssd_titlebar_create(struct ssd *ssd);
void ssd_titlebar_update(struct ssd *ssd);
void ssd_titlebar_destroy(struct ssd *ssd);
void ssd_border_create(struct ssd *ssd);
void ssd_border_update(struct ssd *ssd);
void ssd_border_destroy(struct ssd *ssd);
void ssd_extents_create(struct ssd *ssd);
void ssd_extents_update(struct ssd *ssd);
void ssd_extents_destroy(struct ssd *ssd);
struct view;
void view_impl_map(struct view *view);
void view_impl_unmap(struct view *view);
void view_impl_apply_geometry(struct view *view, int w, int h);
struct view;
struct foreign_toplevel;
struct foreign_toplevel *foreign_toplevel_create(struct view *view);
void foreign_toplevel_set_parent(struct foreign_toplevel *toplevel,
	struct foreign_toplevel *parent);
void foreign_toplevel_destroy(struct foreign_toplevel *toplevel);
struct wlr_foreign_toplevel {
	struct view *view;
	struct wlr_foreign_toplevel_handle_v1 *handle;
	struct {
		struct wl_listener request_maximize;
		struct wl_listener request_minimize;
		struct wl_listener request_fullscreen;
		struct wl_listener request_activate;
		struct wl_listener request_close;
		struct wl_listener handle_destroy;
	} on;
	struct {
		struct wl_listener new_app_id;
		struct wl_listener new_title;
		struct wl_listener new_outputs;
		struct wl_listener maximized;
		struct wl_listener minimized;
		struct wl_listener fullscreened;
		struct wl_listener activated;
	} on_view;
};
void wlr_foreign_toplevel_init(struct wlr_foreign_toplevel *wlr_toplevel,
	struct view *view);
void wlr_foreign_toplevel_set_parent(struct wlr_foreign_toplevel *wlr_toplevel,
	struct wlr_foreign_toplevel *parent);
void wlr_foreign_toplevel_finish(struct wlr_foreign_toplevel *wlr_toplevel);
struct ext_foreign_toplevel {
	struct view *view;
	struct wlr_ext_foreign_toplevel_handle_v1 *handle;
	struct {
		struct wl_listener handle_destroy;
	} on;
	struct {
		struct wl_listener new_app_id;
		struct wl_listener new_title;
	} on_view;
};
void ext_foreign_toplevel_init(struct ext_foreign_toplevel *ext_toplevel,
	struct view *view);
void ext_foreign_toplevel_finish(struct ext_foreign_toplevel *ext_toplevel);
static struct key_combos {
	const char *binding, *action;
	struct {
		const char *name, *value;
	} attributes[2];
} key_combos[] = { {
		.binding = "W-j",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "jtlabctl next",
		},
	}, {
		.binding = "W-k",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "jtlabctl previous",
		},
	}, {
		.binding = "W-Return",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "jterm",
		},
	}, {
		.binding = "W-S-q",
		.action = "Close",
	}, {
		.binding = "W-a",
		.action = "ToggleMaximize",
	}, {
		.binding = "W-m",
		.action = "Iconify",
	},{
		.binding = "W-d",
		.action = "ToggleShowDesktop",
	}, {
		.binding = "W-y",
		.action = "ToggleFullscreen",
	},
	{
		.binding = "W-1",
		.action = "GoToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "1",
		},
	}, {
		.binding = "W-2",
		.action = "GoToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "2",
		},
	}, {
		.binding = "W-3",
		.action = "GoToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "3",
		},
	}, {
		.binding = "W-4",
		.action = "GoToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "4",
		},
	}, {
		.binding = "W-5",
		.action = "GoToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "5",
		},
	}, {
		.binding = "W-6",
		.action = "GoToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "6",
		},
	}, {
		.binding = "W-7",
		.action = "GoToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "7",
		},
	}, {
		.binding = "W-8",
		.action = "GoToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "8",
		},
	}, {
		.binding = "W-9",
		.action = "GoToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "9",
		},
	}, {
		.binding = "W-S-1",
		.action = "SendToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "1",
		},
		.attributes[1] = {
			.name = "follow",
			.value = "yes",
		},
	}, {
		.binding = "W-S-2",
		.action = "SendToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "2",
		},
		.attributes[1] = {
			.name = "follow",
			.value = "yes",
		},
	}, {
		.binding = "W-S-3",
		.action = "SendToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "3",
		},
		.attributes[1] = {
			.name = "follow",
			.value = "yes",
		},
	}, {
		.binding = "W-S-4",
		.action = "SendToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "4",
		},
		.attributes[1] = {
			.name = "follow",
			.value = "no",
		},
	}, {
		.binding = "W-S-5",
		.action = "SendToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "5",
		},
		.attributes[1] = {
			.name = "follow",
			.value = "no",
		},
	}, {
		.binding = "W-S-6",
		.action = "SendToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "6",
		},
		.attributes[1] = {
			.name = "follow",
			.value = "no",
		},
	}, {
		.binding = "W-S-7",
		.action = "SendToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "7",
		},
		.attributes[1] = {
			.name = "follow",
			.value = "no",
		},
	}, {
		.binding = "W-S-8",
		.action = "SendToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "8",
		},
		.attributes[1] = {
			.name = "follow",
			.value = "no",
		},
	}, {
		.binding = "W-S-9",
		.action = "SendToDesktop",
		.attributes[0] = {
			.name = "to",
			.value = "9",
		},
		.attributes[1] = {
			.name = "follow",
			.value = "no",
		},
	},
	{
		.binding = "W-S-h",
		.action = "SnapToEdge",
		.attributes[0] = {
			.name = "direction",
			.value = "left",
		},
		.attributes[1] = {
			.name = "combine",
			.value = "yes",
		},
	}, {
		.binding = "W-S-l",
		.action = "SnapToEdge",
		.attributes[0] = {
			.name = "direction",
			.value = "right",
		},
		.attributes[1] = {
			.name = "combine",
			.value = "yes",
		},
	}, {
		.binding = "W-S-k",
		.action = "SnapToEdge",
		.attributes[0] = {
			.name = "direction",
			.value = "up",
		},
		.attributes[1] = {
			.name = "combine",
			.value = "yes",
		},
	}, {
		.binding = "W-S-j",
		.action = "SnapToEdge",
		.attributes[0] = {
			.name = "direction",
			.value = "down",
		},
		.attributes[1] = {
			.name = "combine",
			.value = "yes",
		},
	}, {
		.binding = "W-S-a",
		.action = "UnSnap",
	}, {
		.binding = "W-i",
		.action = "ShowMenu",
		.attributes[0] = {
			.name = "menu",
			.value = "client-menu"
		},
		.attributes[1] = {
			.name = "atCursor",
			.value = "no",
		},
	}, {
		.binding = "W-Space",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "jtlabctl menu",
		},
	},{
		.binding = "XF86AudioLowerVolume",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "pactl set-sink-volume @DEFAULT_SINK@ -5%",
		},
	}, {
		.binding = "XF86AudioRaiseVolume",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "pactl set-sink-volume @DEFAULT_SINK@ +5%",
		},
	}, {
		.binding = "XF86AudioMute",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "pactl set-sink-mute @DEFAULT_SINK@ toggle",
		},
	}, {
		.binding = "XF86MonBrightnessUp",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "brightnessctl set +10%",
		},
	}, {
		.binding = "XF86MonBrightnessDown",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "brightnessctl set 10%-",
		},
	}, {
		.binding = NULL,
	},
};
static struct mouse_combos {
	const char *context, *button, *event, *action;
	struct {
		const char *name, *value;
	} attributes[2];
} mouse_combos[] = { {
		.context = "All",
		.button = "W-Up",
		.event = "Scroll",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "jtlabctl previous",
		},
	}, {
		.context = "All",
		.button = "W-Down",
		.event = "Scroll",
		.action = "Execute",
		.attributes[0] = {
			.name = "command",
			.value = "jtlabctl next",
		},
	}, {
		.context = "Border",
		.button = "Left",
		.event = "Press",
		.action = "Focus",
	}, {
		.context = "Border",
		.button = "Left",
		.event = "Press",
		.action = "Raise",
	}, {
		.context = "Border",
		.button = "Left",
		.event = "Drag",
		.action = "Resize",
	}, {
		.context = "Frame",
		.button = "W-Left",
		.event = "Press",
		.action = "Focus",
	}, {
		.context = "Frame",
		.button = "W-Left",
		.event = "Press",
		.action = "Raise",
	}, {
		.context = "Frame",
		.button = "W-Left",
		.event = "Drag",
		.action = "Move",
	}, {
		.context = "Frame",
		.button = "W-Right",
		.event = "Press",
		.action = "Focus",
	}, {
		.context = "Frame",
		.button = "W-Right",
		.event = "Press",
		.action = "Raise",
	}, {
		.context = "Frame",
		.button = "W-Right",
		.event = "Drag",
		.action = "Resize",
	}, {
		.context = "Titlebar",
		.button = "Left",
		.event = "Press",
		.action = "Focus",
	}, {
		.context = "Titlebar",
		.button = "Left",
		.event = "Press",
		.action = "Raise",
	}, {
		.context = "Titlebar",
		.button = "Up",
		.event = "Scroll",
		.action = "Unfocus",
	}, {
		.context = "Titlebar",
		.button = "Down",
		.event = "Scroll",
		.action = "Focus",
	}, {
		.context = "Title",
		.button = "Left",
		.event = "Drag",
		.action = "Move",
	}, {
		.context = "Title",
		.button = "Left",
		.event = "DoubleClick",
		.action = "ToggleMaximize",
	}, {
		.context = "TitleBar",
		.button = "Right",
		.event = "Click",
		.action = "Focus",
	}, {
		.context = "TitleBar",
		.button = "Right",
		.event = "Click",
		.action = "Raise",
	}, {
		.context = "Title",
		.button = "Right",
		.event = "Click",
		.action = "ShowMenu",
		.attributes[0] = {
			.name = "menu",
			.value = "client-menu",
		},
		.attributes[1] = {
			.name = "atCursor",
			.value = "yes",
		},
	}, {
		.context = "Close",
		.button = "Left",
		.event = "Click",
		.action = "Close",
	}, {
		.context = "Iconify",
		.button = "Left",
		.event = "Click",
		.action = "Iconify",
	}, {
		.context = "Maximize",
		.button = "Left",
		.event = "Click",
		.action = "ToggleMaximize",
	}, {
		.context = "Client",
		.button = "Left",
		.event = "Press",
		.action = "Focus",
	}, {
		.context = "Client",
		.button = "Left",
		.event = "Press",
		.action = "Raise",
	}, {
		.context = "Client",
		.button = "Right",
		.event = "Press",
		.action = "Focus",
	}, {
		.context = "Client",
		.button = "Right",
		.event = "Press",
		.action = "Raise",
	}, {
		.context = "Client",
		.button = "Middle",
		.event = "Press",
		.action = "Focus",
	}, {
		.context = "Client",
		.button = "Middle",
		.event = "Press",
		.action = "Raise",
	}, {
		.context = NULL,
	},
};
enum LABWC_src_action_c_action_arg_type {
	LAB_ACTION_ARG_STR = 0,
	LAB_ACTION_ARG_BOOL,
	LAB_ACTION_ARG_INT,
};
struct action_arg {
	struct wl_list link;
	char *key;
	enum LABWC_src_action_c_action_arg_type type;
};
struct LABWC_src_action_c_action_arg_str {
	struct action_arg base;
	char *value;
};
struct LABWC_src_action_c_action_arg_bool {
	struct action_arg base;
	bool value;
};
struct LABWC_src_action_c_action_arg_int {
	struct action_arg base;
	int value;
};
#define ACTION_TYPE_LIST(X) \
	X(CLOSE, "Close") \
	X(EXECUTE, "Execute") \
	X(SNAP_TO_EDGE, "SnapToEdge") \
	X(SHOW_MENU, "ShowMenu") \
	X(TOGGLE_MAXIMIZE, "ToggleMaximize") \
	X(TOGGLE_FULLSCREEN, "ToggleFullscreen") \
	X(TOGGLE_DECORATIONS, "ToggleDecorations") \
	X(TOGGLE_ALWAYS_ON_TOP, "ToggleAlwaysOnTop") \
	X(TOGGLE_OMNIPRESENT, "ToggleOmnipresent") \
	X(FOCUS, "Focus") \
	X(UNFOCUS, "Unfocus") \
	X(ICONIFY, "Iconify") \
	X(RAISE, "Raise") \
	X(MOVE, "Move") \
	X(RESIZE, "Resize") \
	X(SEND_TO_DESKTOP, "SendToDesktop") \
	X(GO_TO_DESKTOP, "GoToDesktop") \
	X(UNSNAP, "UnSnap") \
	X(TOGGLE_SHOW_DESKTOP, "ToggleShowDesktop")
enum action_type {
	ACTION_TYPE_INVALID = 0,
#define X(name, str) ACTION_TYPE_##name,
	ACTION_TYPE_LIST(X)
#undef X
};
static const char *LABWC_src_action_c_action_names[] = {
	[ACTION_TYPE_INVALID] = "INVALID",
#undef X
#define X(name, str)[ACTION_TYPE_##name] = (str),
	ACTION_TYPE_LIST(X)
#undef X
	NULL
};
#undef ACTION_TYPE_LIST
void
action_arg_add_str(struct action *action, const char *key, const char *value)
{
	assert(action);
	assert(key);
	assert(value && "Tried to add NULL action string argument");
	struct LABWC_src_action_c_action_arg_str *arg = znew(*arg);
	arg->base.type = LAB_ACTION_ARG_STR;
	arg->base.key = xstrdup(key);
	arg->value = xstrdup(value);
	wl_list_append(&action->args, &arg->base.link);
}
static void
LABWC_src_action_c_action_arg_add_bool(struct action *action, const char *key, bool value)
{
	assert(action);
	assert(key);
	struct LABWC_src_action_c_action_arg_bool *arg = znew(*arg);
	arg->base.type = LAB_ACTION_ARG_BOOL;
	arg->base.key = xstrdup(key);
	arg->value = value;
	wl_list_append(&action->args, &arg->base.link);
}
static void
LABWC_src_action_c_action_arg_add_int(struct action *action, const char *key, int value)
{
	assert(action);
	assert(key);
	struct LABWC_src_action_c_action_arg_int *arg = znew(*arg);
	arg->base.type = LAB_ACTION_ARG_INT;
	arg->base.key = xstrdup(key);
	arg->value = value;
	wl_list_append(&action->args, &arg->base.link);
}
static void *
LABWC_src_action_c_action_get_arg(struct action *action, const char *key, enum LABWC_src_action_c_action_arg_type type)
{
	assert(action);
	assert(key);
	struct action_arg *arg;
	wl_list_for_each(arg, &action->args, link) {
		if (!strcasecmp(key, arg->key) && arg->type == type) {
			return arg;
		}
	}
	return NULL;
}
const char *
action_get_str(struct action *action, const char *key, const char *default_value)
{
	struct LABWC_src_action_c_action_arg_str *arg = LABWC_src_action_c_action_get_arg(action, key, LAB_ACTION_ARG_STR);
	return arg ? arg->value : default_value;
}
static bool
LABWC_src_action_c_action_get_bool(struct action *action, const char *key, bool default_value)
{
	struct LABWC_src_action_c_action_arg_bool *arg = LABWC_src_action_c_action_get_arg(action, key, LAB_ACTION_ARG_BOOL);
	return arg ? arg->value : default_value;
}
static int
LABWC_src_action_c_action_get_int(struct action *action, const char *key, int default_value)
{
	struct LABWC_src_action_c_action_arg_int *arg = LABWC_src_action_c_action_get_arg(action, key, LAB_ACTION_ARG_INT);
	return arg ? arg->value : default_value;
}
void
action_arg_from_xml_node(struct action *action, const char *nodename, const char *content)
{
	assert(action);
	char *argument = xstrdup(nodename);
	string_truncate_at_pattern(argument, ".action");
	switch (action->type) {
	case ACTION_TYPE_EXECUTE:
		if (!strcmp(argument, "command") || !strcmp(argument, "execute")) {
			action_arg_add_str(action, "command", content);
			goto cleanup;
		}
		break;
	case ACTION_TYPE_SNAP_TO_EDGE:
		if (!strcmp(argument, "direction")) {
			enum lab_edge edge = lab_edge_parse(content, true, false);
			if (edge == LAB_EDGE_NONE) {
			} else {
				LABWC_src_action_c_action_arg_add_int(action, argument, edge);
			}
			goto cleanup;
		}
		if (!strcasecmp(argument, "combine")) {
			LABWC_src_action_c_action_arg_add_bool(action, argument, parse_bool(content, false));
			goto cleanup;
		}
	break;
	case ACTION_TYPE_SHOW_MENU:
		if (!strcmp(argument, "menu")) {
			action_arg_add_str(action, argument, content);
			goto cleanup;
		}
		if (!strcasecmp(argument, "atCursor")) {
			LABWC_src_action_c_action_arg_add_bool(action, argument, parse_bool(content, true));
			goto cleanup;
		}
		if (!strcasecmp(argument, "x.position")) {
			action_arg_add_str(action, argument, content);
			goto cleanup;
		}
		if (!strcasecmp(argument, "y.position")) {
			action_arg_add_str(action, argument, content);
			goto cleanup;
		}
		break;
	case ACTION_TYPE_RESIZE:
		if (!strcmp(argument, "direction")) {
			enum lab_edge edge = lab_edge_parse(content,
				  true,   false);
			if (edge == LAB_EDGE_NONE || edge == LAB_EDGE_CENTER) {
			} else {
				LABWC_src_action_c_action_arg_add_int(action, argument, edge);
			}
			goto cleanup;
		}
		break;
	case ACTION_TYPE_SEND_TO_DESKTOP:
		if (!strcmp(argument, "follow")) {
			LABWC_src_action_c_action_arg_add_bool(action, argument, parse_bool(content, true));
			goto cleanup;
		}
		__attribute__((fallthrough));
	case ACTION_TYPE_GO_TO_DESKTOP:
		if (!strcmp(argument, "to")) {
			action_arg_add_str(action, argument, content);
			goto cleanup;
		}
		if (!strcmp(argument, "wrap")) {
			LABWC_src_action_c_action_arg_add_bool(action, argument, parse_bool(content, true));
			goto cleanup;
		}
		if (!strcmp(argument, "toggle")) {
			LABWC_src_action_c_action_arg_add_bool(
				action, argument, parse_bool(content, false));
			goto cleanup;
		}
		break;
	}
cleanup:
	free(argument);
}
static enum action_type
LABWC_src_action_c_action_type_from_str(const char *action_name)
{
	for (size_t i = 1; LABWC_src_action_c_action_names[i]; i++) {
		if (!strcasecmp(action_name, LABWC_src_action_c_action_names[i])) {
			return i;
		}
	}
	return ACTION_TYPE_INVALID;
}
struct action *
action_create(const char *action_name)
{
	if (!action_name) {
		return NULL;
	}
	enum action_type action_type = LABWC_src_action_c_action_type_from_str(action_name);
	if (action_type == ACTION_TYPE_INVALID) {
		return NULL;
	}
	struct action *action = znew(*action);
	action->type = action_type;
	wl_list_init(&action->args);
	return action;
}
bool
action_is_valid(struct action *action)
{
	const char *arg_name = NULL;
	enum LABWC_src_action_c_action_arg_type arg_type = LAB_ACTION_ARG_STR;
	switch (action->type) {
	case ACTION_TYPE_EXECUTE:
		arg_name = "command";
		break;
	case ACTION_TYPE_SNAP_TO_EDGE:
		arg_name = "direction";
		arg_type = LAB_ACTION_ARG_INT;
		break;
	case ACTION_TYPE_SHOW_MENU:
		arg_name = "menu";
		break;
	case ACTION_TYPE_GO_TO_DESKTOP:
	case ACTION_TYPE_SEND_TO_DESKTOP:
		arg_name = "to";
		break;
	default:
		return true;
	}
	if (LABWC_src_action_c_action_get_arg(action, arg_name, arg_type)) {
		return true;
	}
	return false;
}
bool
action_is_show_menu(struct action *action)
{
	return action->type == ACTION_TYPE_SHOW_MENU;
}
void
action_free(struct action *action)
{
	struct action_arg *arg, *arg_tmp;
	wl_list_for_each_safe(arg, arg_tmp, &action->args, link) {
		wl_list_remove(&arg->link);
		zfree(arg->key);
		if (arg->type == LAB_ACTION_ARG_STR) {
			struct LABWC_src_action_c_action_arg_str *str_arg = (struct LABWC_src_action_c_action_arg_str *)arg;
			zfree(str_arg->value);
		}
		zfree(arg);
	}
	zfree(action);
}
void
action_list_free(struct wl_list *action_list)
{
	struct action *action, *action_tmp;
	wl_list_for_each_safe(action, action_tmp, action_list, link) {
		wl_list_remove(&action->link);
		action_free(action);
	}
}
static void
LABWC_src_action_c_show_menu(struct view *view, struct cursor_context *ctx,
		const char *menu_name, bool at_cursor,
		const char *pos_x, const char *pos_y)
{
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH
			&& server.input_mode != LAB_INPUT_STATE_MENU) {
		return;
	}
	struct menu *menu = menu_get_by_id(menu_name);
	if (!menu) {
		return;
	}
	int x = (int)server.seat.cursor->x;
	int y = (int)server.seat.cursor->y;
	bool is_client_menu = !strcasecmp(menu_name, "client-menu");
	if (is_client_menu && !view) {
		return;
	}
	if (!at_cursor && view) {
		struct wlr_box extent = ssd_max_extents(view);
		x = extent.x;
		y = view->current.y;
		if (is_client_menu && node_type_contains(
				LAB_NODE_BUTTON, ctx->type)) {
			assert(ctx->node);
			int lx, ly;
			wlr_scene_node_coords(ctx->node, &lx, &ly);
			x = MAX(x, lx - rc.theme->menu_border_width);
		}
	}
	if (pos_x && pos_y) {
		struct output *output = output_nearest_to(
			(int)server.seat.cursor->x, (int)server.seat.cursor->y);
		struct wlr_box usable = output_usable_area_in_layout_coords(output);
		if (!strcasecmp(pos_x, "center")) {
			x = (usable.width - menu->size.width) / 2;
		} else if (strchr(pos_x, '%')) {
			x = (usable.width * (int)strtol(pos_x, NULL, 10)) / 100;
		} else {
			if (pos_x[0] == '-') {
				int neg_x = (int)strtol(pos_x, NULL, 10);
				x = usable.width + neg_x;
			} else {
				x = (int)strtol(pos_x, NULL, 10);
			}
		}
		if (!strcasecmp(pos_y, "center")) {
			y = (usable.height / 2) - (menu->size.height / 2);
		} else if (strchr(pos_y, '%')) {
			y = (usable.height * (int)strtol(pos_y, NULL, 10)) / 100;
		} else {
			if (pos_y[0] == '-') {
				int neg_y = (int)strtol(pos_y, NULL, 10);
				y = usable.height + neg_y;
			} else {
				y = (int)strtol(pos_y, NULL, 10);
			}
		}
		x = MAX(x, 0);
		x = MIN(x, usable.width - 1);
		y = MAX(y, 0);
		y = MIN(y, usable.height - 1);
		x += usable.x;
		y += usable.y;
	}
	menu->triggered_by_view = view;
	menu_open(menu, x, y);
}
static struct view *
LABWC_src_action_c_view_for_action(struct view *activator, struct action *action, struct cursor_context *ctx)
{
	if (activator) {
		return activator;
	}
	switch (action->type) {
	case ACTION_TYPE_FOCUS:
	case ACTION_TYPE_MOVE:
	case ACTION_TYPE_RESIZE: {
		*ctx = get_cursor_context();
		return ctx->view;
	}
	default:
		return server.active_view;
	}
}

static bool jtlab_preview_cycling;

static void
action_run_execute(struct action *action)
{
	struct buf cmd = BUF_INIT;
	buf_add(&cmd, action_get_str(action, "command", NULL));
	buf_expand_tilde(&cmd);
	if (cmd.data && strcmp(cmd.data, "jtlabctl next") == 0) {
		jtlab_preview_cycling = true;
		jtlab_ctl_send("next");
	} else if (cmd.data && strcmp(cmd.data, "jtlabctl previous") == 0) {
		jtlab_preview_cycling = true;
		jtlab_ctl_send("previous");
	} else if (cmd.data && strcmp(cmd.data, "jtlabctl focus") == 0) {
		jtlab_preview_cycling = false;
		jtlab_ctl_send("focus");
	} else {
		if (cmd.data && strstr(cmd.data, "jtlabctl next")) {
			jtlab_preview_cycling = true;
		} else if (cmd.data && strstr(cmd.data, "jtlabctl previous")) {
			jtlab_preview_cycling = true;
		} else if (cmd.data && strstr(cmd.data, "jtlabctl focus")) {
			jtlab_preview_cycling = false;
		}
		spawn_async_no_shell(cmd.data);
	}
	buf_reset(&cmd);
}

/* SendToDesktop falls through into GoToDesktop: move the view first, then
 * optionally follow it to the target workspace. */
static void
action_run_desktop(struct view *view, struct action *action)
{
	bool follow = true;
	bool wrap = LABWC_src_action_c_action_get_bool(action, "wrap", true);
	const char *to = action_get_str(action, "to", NULL);
	struct workspace *target_workspace =
		workspaces_find(server.workspaces.current, to, wrap);
	if (action->type == ACTION_TYPE_GO_TO_DESKTOP) {
		bool toggle = LABWC_src_action_c_action_get_bool(action, "toggle", false);
		if (target_workspace == server.workspaces.current && toggle) {
			target_workspace = server.workspaces.last;
		}
	}
	if (!target_workspace) {
		return;
	}
	if (action->type == ACTION_TYPE_SEND_TO_DESKTOP) {
		view_move_to_workspace(view, target_workspace);
		follow = LABWC_src_action_c_action_get_bool(action, "follow", true);
		if (!follow && server.active_view == view) {
			desktop_focus_topmost_view();
		}
	}
	if (follow) {
		workspaces_switch_to(target_workspace, true);
	}
}

static void
LABWC_src_action_c_run_action(struct view *view, struct action *action,
	struct cursor_context *ctx)
{
	switch (action->type) {
	case ACTION_TYPE_CLOSE:
		if (view) {
			view_close(view);
		}
		break;
	case ACTION_TYPE_EXECUTE:
		action_run_execute(action);
		break;
	case ACTION_TYPE_SNAP_TO_EDGE:
		if (view) {
			enum lab_edge edge = LABWC_src_action_c_action_get_int(action, "direction", 0);
			bool combine = LABWC_src_action_c_action_get_bool(action, "combine", false);
			view_snap_to_edge(view, edge,   true,
				combine);
		}
		break;
	case ACTION_TYPE_SHOW_MENU:
		LABWC_src_action_c_show_menu(view, ctx,
			action_get_str(action, "menu", NULL),
			LABWC_src_action_c_action_get_bool(action, "atCursor", true),
			action_get_str(action, "x.position", NULL),
			action_get_str(action, "y.position", NULL));
		break;
	case ACTION_TYPE_TOGGLE_MAXIMIZE:
		if (view) {
			view_toggle_maximize(view);
		}
		break;
	case ACTION_TYPE_TOGGLE_FULLSCREEN:
		if (view) {
			view_toggle_fullscreen(view);
		}
		break;
	case ACTION_TYPE_TOGGLE_DECORATIONS:
		if (view) {
			view_toggle_decorations(view);
		}
		break;
	case ACTION_TYPE_TOGGLE_ALWAYS_ON_TOP:
		if (view) {
			view_toggle_always_on_top(view);
		}
		break;
	case ACTION_TYPE_TOGGLE_OMNIPRESENT:
		if (view) {
			view_toggle_visible_on_all_workspaces(view);
		}
		break;
	case ACTION_TYPE_FOCUS:
		if (view) {
			desktop_focus_view(view,   false);
		}
		break;
	case ACTION_TYPE_UNFOCUS:
		seat_focus_surface(&server.seat, NULL);
		break;
	case ACTION_TYPE_ICONIFY:
		if (view) {
			view_minimize(view, true);
		}
		break;
	case ACTION_TYPE_RAISE:
		if (view) {
			view_move_to_front(view);
		}
		break;
	case ACTION_TYPE_MOVE:
		if (view) {
			if (view != server.seat.pressed.ctx.view) {
				interactive_set_grab_context(ctx);
			}
			interactive_begin(view, LAB_INPUT_STATE_MOVE,
				LAB_EDGE_NONE);
		}
		break;
	case ACTION_TYPE_RESIZE:
		if (view) {
			enum lab_edge resize_edges =
				LABWC_src_action_c_action_get_int(action, "direction", LAB_EDGE_NONE);
			if (view != server.seat.pressed.ctx.view) {
				interactive_set_grab_context(ctx);
			}
			interactive_begin(view, LAB_INPUT_STATE_RESIZE,
				resize_edges);
		}
		break;
	case ACTION_TYPE_SEND_TO_DESKTOP:
		if (!view) {
			break;
		}
		__attribute__((fallthrough));
	case ACTION_TYPE_GO_TO_DESKTOP:
		action_run_desktop(view, action);
		break;
	case ACTION_TYPE_UNSNAP:
		if (view && !view->fullscreen && !view_is_floating(view)) {
			view_maximize(view, false);
			view_set_untiled(view);
			view_apply_natural_geometry(view);
		}
		break;
	case ACTION_TYPE_TOGGLE_SHOW_DESKTOP:
		show_desktop_toggle();
		break;
	case ACTION_TYPE_INVALID:
		break;
	default:
	}
}
void
actions_run(struct view *activator, struct wl_list *actions, struct cursor_context *cursor_ctx)
{
	if (!actions) {
		return;
	}
	keyboard_reset_current_keybind();
	struct cursor_context ctx = {0};
	if (cursor_ctx) {
		ctx = *cursor_ctx;
	}
	struct action *action;
	wl_list_for_each(action, actions, link) {
		struct view *view = LABWC_src_action_c_view_for_action(activator, action, &ctx);
		LABWC_src_action_c_run_action(view, action, &ctx);
	}
}
#undef ACTION_TYPE_LIST
#undef X
static struct lab_data_buffer *LABWC_src_buffer_c_data_buffer_from_buffer(
	struct wlr_buffer *buffer);
static void
LABWC_src_buffer_c_data_buffer_destroy(struct wlr_buffer *wlr_buffer)
{
	struct lab_data_buffer *buffer = LABWC_src_buffer_c_data_buffer_from_buffer(wlr_buffer);
	cairo_surface_destroy(buffer->surface);
	if (!buffer->surface_owns_data) {
		free(buffer->data);
	}
	wlr_buffer_finish(wlr_buffer);
	free(buffer);
}
static bool
LABWC_src_buffer_c_data_buffer_begin_data_ptr_access(struct wlr_buffer *wlr_buffer, uint32_t flags,
		void **data, uint32_t *format, size_t *stride)
{
	struct lab_data_buffer *buffer =
		wl_container_of(wlr_buffer, buffer, base);
	assert(buffer->data);
	*data = (void *)buffer->data;
	*format = buffer->format;
	*stride = buffer->stride;
	return true;
}
static void
LABWC_src_buffer_c_data_buffer_end_data_ptr_access(struct wlr_buffer *wlr_buffer)
{
}
static const struct wlr_buffer_impl LABWC_src_buffer_c_data_buffer_impl = {
	.destroy = LABWC_src_buffer_c_data_buffer_destroy,
	.begin_data_ptr_access = LABWC_src_buffer_c_data_buffer_begin_data_ptr_access,
	.end_data_ptr_access = LABWC_src_buffer_c_data_buffer_end_data_ptr_access,
};
static struct lab_data_buffer *
LABWC_src_buffer_c_data_buffer_from_buffer(struct wlr_buffer *buffer)
{
	assert(buffer->impl == &LABWC_src_buffer_c_data_buffer_impl);
	return (struct lab_data_buffer *)buffer;
}
struct lab_data_buffer *
buffer_adopt_cairo_surface(cairo_surface_t *surface)
{
	assert(cairo_surface_get_type(surface) == CAIRO_SURFACE_TYPE_IMAGE);
	assert(cairo_image_surface_get_format(surface) == CAIRO_FORMAT_ARGB32);
	int width = cairo_image_surface_get_width(surface);
	int height = cairo_image_surface_get_height(surface);
	struct lab_data_buffer *buffer = znew(*buffer);
	wlr_buffer_init(&buffer->base, &LABWC_src_buffer_c_data_buffer_impl, width, height);
	buffer->surface = surface;
	buffer->data = cairo_image_surface_get_data(buffer->surface);
	assert(buffer->data);
	buffer->format = DRM_FORMAT_ARGB8888;
	buffer->stride = (size_t)cairo_image_surface_get_stride(buffer->surface);
	buffer->logical_width = (uint32_t)width;
	buffer->logical_height = (uint32_t)height;
	buffer->surface_owns_data = true;
	return buffer;
}
struct lab_data_buffer *
buffer_create_cairo(uint32_t logical_width, uint32_t logical_height, float scale)
{
	if (!logical_width || !logical_height) {
		return NULL;
	}
	cairo_surface_t *surface =
		cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
			(int)lroundf((float)logical_width * scale),
			(int)lroundf((float)logical_height * scale));
	cairo_surface_set_device_scale(surface, scale, scale);
	struct lab_data_buffer *buffer = buffer_adopt_cairo_surface(surface);
	buffer->logical_width = logical_width;
	buffer->logical_height = logical_height;
	return buffer;
}
struct lab_data_buffer *
buffer_create_from_data(void *pixel_data, uint32_t width, uint32_t height,
		uint32_t stride)
{
	struct lab_data_buffer *buffer = znew(*buffer);
	wlr_buffer_init(&buffer->base, &LABWC_src_buffer_c_data_buffer_impl,
		(int)width, (int)height);
	buffer->logical_width = width;
	buffer->logical_height = height;
	buffer->data = pixel_data;
	assert(buffer->data);
	buffer->format = DRM_FORMAT_ARGB8888;
	buffer->stride = stride;
	buffer->surface = cairo_image_surface_create_for_data(
		pixel_data, CAIRO_FORMAT_ARGB32, (int)width, (int)height,
		(int)stride);
	buffer->surface_owns_data = false;
	return buffer;
}
struct lab_data_buffer *
buffer_resize(struct lab_data_buffer *src_buffer, int width, int height,
		double scale)
{
	assert(src_buffer);
	cairo_surface_t *surface = src_buffer->surface;
	int src_w = cairo_image_surface_get_width(surface);
	int src_h = cairo_image_surface_get_height(surface);
	struct lab_data_buffer *buffer =
		buffer_create_cairo((uint32_t)width, (uint32_t)height, (float)scale);
	if (!buffer) {
		return NULL;
	}
	cairo_t *cairo = cairo_create(buffer->surface);
	struct wlr_box container = {
		.width = width,
		.height = height,
	};
	struct wlr_box dst_box = box_fit_within(src_w, src_h, &container);
	double scene_scale = (double)dst_box.width / (double)src_w;
	cairo_translate(cairo, dst_box.x, dst_box.y);
	cairo_scale(cairo, scene_scale, scene_scale);
	cairo_set_source_surface(cairo, surface, 0, 0);
	cairo_pattern_set_filter(cairo_get_source(cairo), CAIRO_FILTER_GOOD);
	cairo_set_operator(cairo, CAIRO_OPERATOR_SOURCE);
	cairo_paint(cairo);
	cairo_surface_flush(buffer->surface);
	cairo_destroy(cairo);
	return buffer;
}
static void
LABWC_src_common_spawn_c_reset_signals_and_limits(void)
{
	restore_nofile_limit();
	sigset_t set;
	sigemptyset(&set);
	sigprocmask(SIG_SETMASK, &set, NULL);
	signal(SIGPIPE, SIG_DFL);
}
static int
jtlabwc_unix_connect(const char *path)
{
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (fd < 0) {
		return -1;
	}
	struct sockaddr_un addr = { .sun_family = AF_UNIX };
	int n = snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);
	if (n < 0 || (size_t)n >= sizeof(addr.sun_path)) {
		close(fd);
		return -1;
	}
	if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
		if (errno != EINPROGRESS) {
			close(fd);
			return -1;
		}
		struct pollfd pfd = { .fd = fd, .events = POLLOUT };
		if (poll(&pfd, 1, 0) != 1) {
			close(fd);
			return -1;
		}
		int err = 0;
		socklen_t len = sizeof(err);
		if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) < 0 || err != 0) {
			close(fd);
			return -1;
		}
	}
	return fd;
}

static void
jtlab_ctl_send(const char *cmd)
{
	const char *rt = getenv("XDG_RUNTIME_DIR");
	if (!rt || !rt[0])
		rt = "/tmp";
	char path[sizeof(((struct sockaddr_un *)0)->sun_path)];
	int n = snprintf(path, sizeof(path), "%s/jtlab-ctl.sock", rt);
	if (n < 0 || (size_t)n >= sizeof(path))
		return;

	int fd = jtlabwc_unix_connect(path);
	if (fd < 0)
		return;

	char buf[64];
	n = snprintf(buf, sizeof(buf), "%s\n", cmd);
	if (n > 0) {
		size_t len = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf) - 1;
		ssize_t wr = send(fd, buf, len, MSG_NOSIGNAL | MSG_DONTWAIT);
		(void)wr;
	}
	close(fd);
}

void
spawn_async_no_shell(char const *command)
{
	GError *err = NULL;
	gchar **argv = NULL;
	assert(command);
	g_shell_parse_argv((gchar *)command, NULL, &argv, &err);
	if (err) {
		g_message("%s", err->message);
		g_error_free(err);
		return;
	}
	pid_t child = 0, grandchild = 0;
	child = fork();
	switch (child) {
	case -1:
		goto out;
	case 0:
		LABWC_src_common_spawn_c_reset_signals_and_limits();
		setsid();
		grandchild = fork();
		if (grandchild == 0) {
			execvp(argv[0], argv);
			_exit(0);
		} else if (grandchild < 0) {
		}
		_exit(0);
	default:
		break;
	}
	waitpid(child, NULL, 0);
out:
	g_strfreev(argv);
}
void
spawn_sync_no_shell(char const *command)
{
	GError *err = NULL;
	gchar **argv = NULL;
	assert(command);
	g_shell_parse_argv((gchar *)command, NULL, &argv, &err);
	if (err) {
		g_message("%s", err->message);
		g_error_free(err);
		return;
	}
	pid_t child = fork();
	switch (child) {
	case -1:
		break;
	case 0:
		LABWC_src_common_spawn_c_reset_signals_and_limits();
		execvp(argv[0], argv);
		_exit(1);
	default:
		waitpid(child, NULL, 0);
		break;
	}
	g_strfreev(argv);
}
pid_t
spawn_primary_client(const char *command)
{
	assert(command);
	GError *err = NULL;
	gchar **argv = NULL;
	g_shell_parse_argv((gchar *)command, NULL, &argv, &err);
	if (err) {
		g_message("%s", err->message);
		g_error_free(err);
		return -1;
	}
	pid_t child = fork();
	switch (child) {
	case -1:
		g_strfreev(argv);
		return -1;
	case 0:
		close(STDIN_FILENO);
		LABWC_src_common_spawn_c_reset_signals_and_limits();
		execvp(argv[0], argv);
		_exit(1);
	default:
		g_strfreev(argv);
		return child;
	}
}
struct LABWC_src_common_dir_c_dir {
	const char *prefix;
	const char *default_prefix;
	const char *path;
};

struct LABWC_src_common_dir_c_ctx {
	void (*build_path_fn)(struct LABWC_src_common_dir_c_ctx *ctx, char *prefix, const char *path);
	const char *filename;
	char *buf;
	size_t len;
	struct LABWC_src_common_dir_c_dir *dirs;
	struct wl_list *list;
};


enum {
	STR_FLAG_NONE = 0,
	STR_FLAG_IGNORE_CASE,
};
bool
string_null_or_empty(const char *s)
{
	return !s || !*s;
}


void
string_truncate_at_pattern(char *buf, const char *pattern)
{
	char *p = strstr(buf, pattern);
	if (!p) {
		return;
	}
	*p = '\0';
}
char *
strdup_printf(const char *fmt, ...)
{
	assert(fmt);
	size_t size = 0;
	char *p = NULL;
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(p, size, fmt, ap);
	va_end(ap);
	if (n < 0) {
		return NULL;
	}
	size = (size_t)n + 1;
	p = xzalloc(size);
	va_start(ap, fmt);
	n = vsnprintf(p, size, fmt, ap);
	va_end(ap);
	if (n < 0) {
		free(p);
		return NULL;
	}
	return p;
}
char *
str_join(const char * const parts[], const char *fmt, const char *sep)
{
	assert(parts);
	if (!fmt) {
		fmt = "%s";
	}
	if (!sep) {
		sep = " ";
	}
	size_t size = 0;
	size_t n_parts = 0;
	size_t sep_len = strlen(sep);
	for (const char * const *s = parts; *s; ++s) {
		int n = snprintf(NULL, 0, fmt, *s);
		if (n < 0) {
			return NULL;
		}
		size += (size_t)n;
		++n_parts;
	}
	if (n_parts < 1) {
		return NULL;
	}
	size += (n_parts - 1) * sep_len + 1;
	char *buf = xzalloc(size);
	char *p = buf;
	for (const char * const *s = parts; *s; ++s) {
		int n = 0;
		if (p != buf) {
			n = snprintf(p, size, "%s", sep);
			if (n < 0 || (size_t)n >= size) {
				p = NULL;
				break;
			}
			size -= (size_t)n;
			p += (size_t)n;
		}
		n = snprintf(p, size, fmt, *s);
		if (n < 0 || (size_t)n >= size) {
			p = NULL;
			break;
		}
		size -= (size_t)n;
		p += (size_t)n;
	}
	if (!p) {
		free(buf);
		return NULL;
	}
	return buf;
}


bool
str_equal(const char *a, const char *b)
{
	return a == b || (a && b && !strcmp(a, b));
}
void
buf_expand_tilde(struct buf *s)
{
	struct buf tmp = BUF_INIT;
	for (int i = 0; i < s->len; i++) {
		if (s->data[i] == '~') {
			buf_add(&tmp, getenv("HOME"));
		} else {
			buf_add_char(&tmp, s->data[i]);
		}
	}
	buf_move(s, &tmp);
}


static void
LABWC_src_common_buf_c_buf_expand(struct buf *s, int new_alloc)
{
	if (s->alloc && new_alloc <= s->alloc) {
		return;
	}
	new_alloc = MAX(new_alloc, 256);
	new_alloc = MAX(new_alloc, s->alloc * 3 / 2);
	if (s->alloc) {
		assert(s->data);
		s->data = xrealloc(s->data, (size_t)new_alloc);
	} else {
		assert(!s->len);
		s->data = xmalloc(new_alloc);
		s->data[0] = '\0';
	}
	s->alloc = new_alloc;
}
void
buf_add_fmt(struct buf *s, const char *fmt, ...)
{
	if (string_null_or_empty(fmt)) {
		return;
	}
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (n < 0) {
		return;
	}
	/* struct buf uses int lengths; reject output that would overflow it
	 * (vsnprintf can return INT_MAX for very large formats). */
	if (s->len >= INT_MAX || (size_t)n + 1 > (size_t)(INT_MAX - s->len)) {
		return;
	}
	size_t size = (size_t)n + 1;
	LABWC_src_common_buf_c_buf_expand(s, s->len + (int)size);
	va_start(ap, fmt);
	n = vsnprintf(s->data + s->len, size, fmt, ap);
	va_end(ap);
	if (n < 0) {
		return;
	}
	s->len += n;
	s->data[s->len] = 0;
}
void
buf_add(struct buf *s, const char *data)
{
	if (string_null_or_empty(data)) {
		return;
	}
	size_t len = strlen(data);
	/* Casting strlen() to int can wrap negative for huge strings, which
	 * would under-allocate in buf_expand() and then overflow in memcpy. */
	if (s->len >= INT_MAX || len > (size_t)(INT_MAX - s->len - 1)) {
		return;
	}
	LABWC_src_common_buf_c_buf_expand(s, s->len + (int)len + 1);
	memcpy(s->data + s->len, data, len);
	s->len += (int)len;
	s->data[s->len] = 0;
}
void
buf_add_char(struct buf *s, char ch)
{
	LABWC_src_common_buf_c_buf_expand(s, s->len + 2);
	s->data[s->len++] = ch;
	s->data[s->len] = '\0';
}
void
buf_clear(struct buf *s)
{
	if (s->alloc) {
		assert(s->data);
		s->len = 0;
		s->data[0] = '\0';
	} else {
		*s = BUF_INIT;
	}
}
void
buf_reset(struct buf *s)
{
	if (s->alloc) {
		free(s->data);
	}
	*s = BUF_INIT;
}
void
buf_move(struct buf *dst, struct buf *src)
{
	if (dst->alloc) {
		free(dst->data);
	}
	*dst = *src;
	*src = BUF_INIT;
}
enum lab_tristate
parse_tristate(const char *str)
{
	if (!str) {
		goto error_not_a_boolean;
	} else if (!strcasecmp(str, "yes")) {
		return LAB_STATE_ENABLED;
	} else if (!strcasecmp(str, "true")) {
		return LAB_STATE_ENABLED;
	} else if (!strcasecmp(str, "on")) {
		return LAB_STATE_ENABLED;
	} else if (!strcmp(str, "1")) {
		return LAB_STATE_ENABLED;
	} else if (!strcasecmp(str, "no")) {
		return LAB_STATE_DISABLED;
	} else if (!strcasecmp(str, "false")) {
		return LAB_STATE_DISABLED;
	} else if (!strcasecmp(str, "off")) {
		return LAB_STATE_DISABLED;
	} else if (!strcmp(str, "0")) {
		return LAB_STATE_DISABLED;
	}
error_not_a_boolean:
	return LAB_STATE_UNSPECIFIED;
}
int
parse_bool(const char *str, int default_value)
{
	enum lab_tristate val = parse_tristate(str);
	if (val == LAB_STATE_UNSPECIFIED) {
		return default_value;
	}
	return (val == LAB_STATE_ENABLED) ? 1 : 0;
}
static struct rlimit LABWC_src_common_fd_util_c_original_nofile_rlimit = {0};
void
increase_nofile_limit(void)
{
	if (getrlimit(RLIMIT_NOFILE, &LABWC_src_common_fd_util_c_original_nofile_rlimit) != 0) {
		return;
	}
	struct rlimit new_rlimit = LABWC_src_common_fd_util_c_original_nofile_rlimit;
	new_rlimit.rlim_cur = new_rlimit.rlim_max;
	if (setrlimit(RLIMIT_NOFILE, &new_rlimit) != 0) {
	}
}
void
restore_nofile_limit(void)
{
	if (LABWC_src_common_fd_util_c_original_nofile_rlimit.rlim_cur == 0) {
		return;
	}
	if (setrlimit(RLIMIT_NOFILE, &LABWC_src_common_fd_util_c_original_nofile_rlimit) != 0) {
	}
}
void
die_if_null(void *ptr)
{
	if (!ptr) {
		perror("Failed to allocate memory");
		exit(EXIT_FAILURE);
	}
}
void *
xzalloc(size_t size)
{
	if (!size) {
		return NULL;
	}
	void *ptr = calloc(1, size);
	die_if_null(ptr);
	return ptr;
}
void *
xrealloc(void *ptr, size_t size)
{
	if (!size) {
		free(ptr);
		return NULL;
	}
	void *new_ptr = realloc(ptr, size);
	die_if_null(new_ptr);
	return new_ptr;
}
char *
xstrdup(const char *str)
{
	assert(str);
	char *copy = strdup(str);
	die_if_null(copy);
	return copy;
}


static struct wl_list LABWC_src_scaled_buffer_scaled_buffer_c_all_scaled_buffers = WL_LIST_INIT(&LABWC_src_scaled_buffer_scaled_buffer_c_all_scaled_buffers);
static void
LABWC_src_scaled_buffer_scaled_buffer_c__cache_entry_destroy(struct scaled_buffer_cache_entry *cache_entry, bool drop_buffer)
{
	wl_list_remove(&cache_entry->link);
	if (cache_entry->buffer) {
		if (drop_buffer && !cache_entry->buffer->dropped) {
			wlr_buffer_drop(cache_entry->buffer);
		}
		wlr_buffer_unlock(cache_entry->buffer);
	}
	free(cache_entry);
}
static struct scaled_buffer_cache_entry *
LABWC_src_scaled_buffer_scaled_buffer_c_find_cache_for_scale(struct scaled_buffer *scene_buffer, double scale)
{
	struct scaled_buffer_cache_entry *cache_entry;
	wl_list_for_each(cache_entry, &scene_buffer->cache, link) {
		if (cache_entry->scale == scale) {
			return cache_entry;
		}
	}
	return NULL;
}
static void
LABWC_src_scaled_buffer_scaled_buffer_c__update_buffer(struct scaled_buffer *self, double scale)
{
	self->active_scale = scale;
	struct scaled_buffer_cache_entry *cache_entry =
		LABWC_src_scaled_buffer_scaled_buffer_c_find_cache_for_scale(self, scale);
	if (cache_entry) {
		wl_list_remove(&cache_entry->link);
		wl_list_insert(&self->cache, &cache_entry->link);
		wlr_scene_buffer_set_buffer(self->scene_buffer, cache_entry->buffer);
		return;
	}
	struct wlr_buffer *wlr_buffer = NULL;
	if (self->impl->equal) {
		struct scaled_buffer *scene_buffer;
		wl_list_for_each(scene_buffer, &LABWC_src_scaled_buffer_scaled_buffer_c_all_scaled_buffers, link) {
			if (scene_buffer == self) {
				continue;
			}
			if (self->impl != scene_buffer->impl) {
				continue;
			}
			if (!self->impl->equal(self, scene_buffer)) {
				continue;
			}
			cache_entry = LABWC_src_scaled_buffer_scaled_buffer_c_find_cache_for_scale(scene_buffer, scale);
			if (!cache_entry) {
				continue;
			}
			self->width = scene_buffer->width;
			self->height = scene_buffer->height;
			wlr_buffer = cache_entry->buffer;
			break;
		}
	}
	if (!wlr_buffer) {
		struct lab_data_buffer *buffer =
			self->impl->create_buffer(self, scale);
		if (buffer) {
			self->width = (int)buffer->logical_width;
			self->height = (int)buffer->logical_height;
			wlr_buffer = &buffer->base;
		} else {
			self->width = 0;
			self->height = 0;
		}
	}
	if (wlr_buffer) {
		wlr_buffer_lock(wlr_buffer);
	}
	if (wl_list_length(&self->cache) < LAB_SCALED_BUFFER_MAX_CACHE) {
		cache_entry = znew(*cache_entry);
	} else {
		cache_entry = wl_container_of(self->cache.prev, cache_entry, link);
		if (cache_entry->buffer) {
			if (self->drop_buffer && !cache_entry->buffer->dropped) {
				wlr_buffer_drop(cache_entry->buffer);
			}
			wlr_buffer_unlock(cache_entry->buffer);
		}
		wl_list_remove(&cache_entry->link);
	}
	cache_entry->scale = scale;
	cache_entry->buffer = wlr_buffer;
	wl_list_insert(&self->cache, &cache_entry->link);
	wlr_scene_buffer_set_buffer(self->scene_buffer, cache_entry->buffer);
	wlr_scene_buffer_set_dest_size(self->scene_buffer, self->width, self->height);
}
static void
LABWC_src_scaled_buffer_scaled_buffer_c__handle_node_destroy(struct wl_listener *listener, void *data)
{
	struct scaled_buffer_cache_entry *cache_entry, *cache_entry_tmp;
	struct scaled_buffer *self = wl_container_of(listener, self, destroy);
	wl_list_remove(&self->destroy.link);
	wl_list_remove(&self->outputs_update.link);
	wl_list_for_each_safe(cache_entry, cache_entry_tmp, &self->cache, link) {
		LABWC_src_scaled_buffer_scaled_buffer_c__cache_entry_destroy(cache_entry, self->drop_buffer);
	}
	assert(wl_list_empty(&self->cache));
	if (self->impl->destroy) {
		self->impl->destroy(self);
	}
	wl_list_remove(&self->link);
	free(self);
}
static void
LABWC_src_scaled_buffer_scaled_buffer_c__handle_outputs_update(struct wl_listener *listener, void *data)
{
	struct scaled_buffer *self =
		wl_container_of(listener, self, outputs_update);
	double max_scale = 0;
	struct wlr_scene_outputs_update_event *event = data;
	for (size_t i = 0; i < event->size; i++) {
		max_scale = MAX(max_scale, event->active[i]->output->scale);
	}
	if (max_scale && self->active_scale != max_scale) {
		LABWC_src_scaled_buffer_scaled_buffer_c__update_buffer(self, max_scale);
	}
}
struct scaled_buffer *
scaled_buffer_create(struct wlr_scene_tree *parent,
		const struct scaled_buffer_impl *impl,
		bool drop_buffer)
{
	assert(parent);
	assert(impl);
	assert(impl->create_buffer);
	struct scaled_buffer *self = znew(*self);
	self->scene_buffer = lab_wlr_scene_buffer_create(parent, NULL);
	self->impl = impl;
	self->active_scale = 0;
	self->drop_buffer = drop_buffer;
	wl_list_init(&self->cache);
	wl_list_insert(&LABWC_src_scaled_buffer_scaled_buffer_c_all_scaled_buffers, &self->link);
	self->outputs_update.notify = LABWC_src_scaled_buffer_scaled_buffer_c__handle_outputs_update;
	wl_signal_add(&self->scene_buffer->events.outputs_update, &self->outputs_update);
	self->destroy.notify = LABWC_src_scaled_buffer_scaled_buffer_c__handle_node_destroy;
	wl_signal_add(&self->scene_buffer->node.events.destroy, &self->destroy);
	return self;
}
void
scaled_buffer_request_update(struct scaled_buffer *self,
		int width, int height)
{
	assert(self);
	assert(width >= 0);
	assert(height >= 0);
	struct scaled_buffer_cache_entry *cache_entry, *cache_entry_tmp;
	wl_list_for_each_safe(cache_entry, cache_entry_tmp, &self->cache, link) {
		LABWC_src_scaled_buffer_scaled_buffer_c__cache_entry_destroy(cache_entry, self->drop_buffer);
	}
	assert(wl_list_empty(&self->cache));
	wlr_scene_buffer_set_dest_size(self->scene_buffer, width, height);
	self->width = width;
	self->height = height;
	if (self->active_scale > 0) {
		LABWC_src_scaled_buffer_scaled_buffer_c__update_buffer(self, self->active_scale);
	}
}
void
scaled_buffer_invalidate_sharing(void)
{
	struct scaled_buffer *scene_buffer, *tmp;
	wl_list_for_each_safe(scene_buffer, tmp, &LABWC_src_scaled_buffer_scaled_buffer_c_all_scaled_buffers, link) {
		wl_list_remove(&scene_buffer->link);
		wl_list_init(&scene_buffer->link);
	}
}
#define LABWC_BUILTIN_ICON_SIZE (6)
static uint32_t
LABWC_src_img_img_xbm_c_argb32(float *rgba)
{
	uint32_t r[4] = { 0 };
	for (int i = 0; i < 4; i++) {
		r[i] = (uint32_t)(rgba[i] * 255);
	}
	return ((r[3] & 0xff) << 24) | ((r[0] & 0xff) << 16) |
		((r[1] & 0xff) << 8) | (r[2] & 0xff);
}
struct lab_data_buffer *
img_xbm_load_from_bitmap(const char *bitmap, float *rgba)
{
	assert(bitmap);
	const int size = LABWC_BUILTIN_ICON_SIZE;
	uint32_t color = LABWC_src_img_img_xbm_c_argb32(rgba);
	uint32_t *data = znew_n(uint32_t, (size_t)(size * size));
	for (int row = 0; row < size; row++) {
		uint8_t bits = (uint8_t)bitmap[row];
		for (int col = 0; col < size; col++) {
			if (bits & (1u << col)) {
				data[row * size + col] = color;
			}
		}
	}
	return buffer_create_from_data(data, (uint32_t)size, (uint32_t)size,
		(uint32_t)(size * 4));
}
#undef LABWC_BUILTIN_ICON_SIZE
struct lab_img_data {
	int refcount;
	struct lab_data_buffer *buffer;
};
static struct lab_img *
LABWC_src_img_img_c_create_img(struct lab_img_data *img_data)
{
	struct lab_img *img = znew(*img);
	img->data = img_data;
	img_data->refcount++;
	wl_array_init(&img->modifiers);
	return img;
}
struct lab_img *
lab_img_load_from_bitmap(const char *bitmap, float *rgba)
{
	struct lab_data_buffer *buffer = img_xbm_load_from_bitmap(bitmap, rgba);
	if (!buffer) {
		return NULL;
	}
	struct lab_img_data *img_data = znew(*img_data);
	img_data->buffer = buffer;
	return LABWC_src_img_img_c_create_img(img_data);
}
struct lab_img *
lab_img_copy(struct lab_img *img)
{
	if (!img) {
		return NULL;
	}
	struct lab_img *new_img = LABWC_src_img_img_c_create_img(img->data);
	wl_array_copy(&new_img->modifiers, &img->modifiers);
	return new_img;
}
void
lab_img_add_modifier(struct lab_img *img, lab_img_modifier_func_t modifier)
{
	lab_img_modifier_func_t *mod = wl_array_add(&img->modifiers, sizeof(*mod));
	*mod = modifier;
}
struct lab_data_buffer *
lab_img_render(struct lab_img *img, int width, int height, double scale)
{
	struct lab_data_buffer *buffer =
		buffer_resize(img->data->buffer, width, height, scale);
	if (!buffer) {
		return NULL;
	}
	cairo_t *cairo = cairo_create(buffer->surface);
	lab_img_modifier_func_t *modifier;
	wl_array_for_each(modifier, &img->modifiers) {
		cairo_save(cairo);
		(*modifier)(cairo, width, height);
		cairo_restore(cairo);
	}
	cairo_surface_flush(buffer->surface);
	cairo_destroy(cairo);
	return buffer;
}
void
lab_img_destroy(struct lab_img *img)
{
	if (!img) {
		return;
	}
	img->data->refcount--;
	if (img->data->refcount == 0) {
		if (img->data->buffer) {
			wlr_buffer_drop(&img->data->buffer->base);
		}
		free(img->data);
	}
	wl_array_release(&img->modifiers);
	free(img);
}
bool
lab_img_equal(struct lab_img *img_a, struct lab_img *img_b)
{
	if (img_a == img_b) {
		return true;
	}
	if (!img_a || !img_b || img_a->data != img_b->data
			|| img_a->modifiers.size != img_b->modifiers.size) {
		return false;
	}
	return img_a->modifiers.size == 0
		|| !memcmp(img_a->modifiers.data, img_b->modifiers.data,
			img_a->modifiers.size);
}
static struct lab_data_buffer *
LABWC_src_scaled_buffer_scaled_img_buffer_c__create_buffer(struct scaled_buffer *scaled_buffer, double scale)
{
	struct scaled_img_buffer *self = scaled_buffer->data;
	struct lab_data_buffer *buffer = lab_img_render(self->img,
		self->width, self->height, scale);
	return buffer;
}
static void
LABWC_src_scaled_buffer_scaled_img_buffer_c__destroy(struct scaled_buffer *scaled_buffer)
{
	struct scaled_img_buffer *self = scaled_buffer->data;
	lab_img_destroy(self->img);
	free(self);
}
static bool
LABWC_src_scaled_buffer_scaled_img_buffer_c__equal(struct scaled_buffer *scaled_buffer_a,
	struct scaled_buffer *scaled_buffer_b)
{
	struct scaled_img_buffer *a = scaled_buffer_a->data;
	struct scaled_img_buffer *b = scaled_buffer_b->data;
	return lab_img_equal(a->img, b->img)
		&& a->width == b->width
		&& a->height == b->height;
}
static struct scaled_buffer_impl LABWC_src_scaled_buffer_scaled_img_buffer_c_impl = {
	.create_buffer = LABWC_src_scaled_buffer_scaled_img_buffer_c__create_buffer,
	.destroy = LABWC_src_scaled_buffer_scaled_img_buffer_c__destroy,
	.equal = LABWC_src_scaled_buffer_scaled_img_buffer_c__equal,
};
struct scaled_img_buffer *
scaled_img_buffer_create(struct wlr_scene_tree *parent, struct lab_img *img,
	int width, int height)
{
	assert(parent);
	assert(img);
	assert(width >= 0 && height >= 0);
	struct scaled_buffer *scaled_buffer = scaled_buffer_create(
		parent, &LABWC_src_scaled_buffer_scaled_img_buffer_c_impl,   true);
	struct scaled_img_buffer *self = znew(*self);
	self->scaled_buffer = scaled_buffer;
	self->scene_buffer = scaled_buffer->scene_buffer;
	self->img = lab_img_copy(img);
	self->width = width;
	self->height = height;
	scaled_buffer->data = self;
	scaled_buffer_request_update(scaled_buffer, width, height);
	return self;
}
enum lab_node_type
node_type_parse(const char *context)
{
	static const struct {
		const char *name;
		enum lab_node_type type;
	} names[] = {
		{ "Close", LAB_NODE_BUTTON_CLOSE },
		{ "Maximize", LAB_NODE_BUTTON_MAXIMIZE },
		{ "Iconify", LAB_NODE_BUTTON_ICONIFY },
		{ "Titlebar", LAB_NODE_TITLEBAR },
		{ "Title", LAB_NODE_TITLEBAR },
		{ "TLCorner", LAB_NODE_CORNER_TOP_LEFT },
		{ "TRCorner", LAB_NODE_CORNER_TOP_RIGHT },
		{ "BRCorner", LAB_NODE_CORNER_BOTTOM_RIGHT },
		{ "BLCorner", LAB_NODE_CORNER_BOTTOM_LEFT },
		{ "Border", LAB_NODE_BORDER },
		{ "Top", LAB_NODE_BORDER_TOP },
		{ "Right", LAB_NODE_BORDER_RIGHT },
		{ "Bottom", LAB_NODE_BORDER_BOTTOM },
		{ "Left", LAB_NODE_BORDER_LEFT },
		{ "Frame", LAB_NODE_FRAME },
		{ "Client", LAB_NODE_CLIENT },
		{ "Desktop", LAB_NODE_ROOT },
		{ "Root", LAB_NODE_ROOT },
		{ "All", LAB_NODE_ALL },
	};
	if (!context) {
		return LAB_NODE_NONE;
	}
	for (size_t i = 0; i < ARRAY_SIZE(names); i++) {
		if (!strcasecmp(context, names[i].name)) {
			return names[i].type;
		}
	}
	return LAB_NODE_NONE;
}
bool
node_type_contains(enum lab_node_type whole, enum lab_node_type part)
{
	if (whole == part || whole == LAB_NODE_ALL) {
		return true;
	}
	if (whole == LAB_NODE_BUTTON) {
		return part >= LAB_NODE_BUTTON_FIRST
			&& part <= LAB_NODE_BUTTON_LAST;
	}
	if (whole == LAB_NODE_FRAME) {
		return part >= LAB_NODE_BUTTON_FIRST
			&& part <= LAB_NODE_CLIENT;
	}
	if (whole == LAB_NODE_BORDER) {
		return part >= LAB_NODE_CORNER_TOP_LEFT
			&& part <= LAB_NODE_BORDER_LEFT;
	}
	if (whole == LAB_NODE_BORDER_TOP) {
		return part == LAB_NODE_CORNER_TOP_LEFT
			|| part == LAB_NODE_CORNER_TOP_RIGHT;
	}
	if (whole == LAB_NODE_BORDER_RIGHT) {
		return part == LAB_NODE_CORNER_TOP_RIGHT
			|| part == LAB_NODE_CORNER_BOTTOM_RIGHT;
	}
	if (whole == LAB_NODE_BORDER_BOTTOM) {
		return part == LAB_NODE_CORNER_BOTTOM_RIGHT
			|| part == LAB_NODE_CORNER_BOTTOM_LEFT;
	}
	if (whole == LAB_NODE_BORDER_LEFT) {
		return part == LAB_NODE_CORNER_TOP_LEFT
			|| part == LAB_NODE_CORNER_BOTTOM_LEFT;
	}
	return false;
}
enum lab_edge
node_type_to_edges(enum lab_node_type type)
{
	switch (type) {
	case LAB_NODE_BORDER_TOP:
		return LAB_EDGE_TOP;
	case LAB_NODE_BORDER_RIGHT:
		return LAB_EDGE_RIGHT;
	case LAB_NODE_BORDER_BOTTOM:
		return LAB_EDGE_BOTTOM;
	case LAB_NODE_BORDER_LEFT:
		return LAB_EDGE_LEFT;
	case LAB_NODE_CORNER_TOP_LEFT:
		return LAB_EDGES_TOP_LEFT;
	case LAB_NODE_CORNER_TOP_RIGHT:
		return LAB_EDGES_TOP_RIGHT;
	case LAB_NODE_CORNER_BOTTOM_RIGHT:
		return LAB_EDGES_BOTTOM_RIGHT;
	case LAB_NODE_CORNER_BOTTOM_LEFT:
		return LAB_EDGES_BOTTOM_LEFT;
	default:
		return LAB_EDGE_NONE;
	}
}
static_assert((int)LAB_EDGE_TOP == (int)WLR_EDGE_TOP
		&& (int)LAB_EDGE_BOTTOM == (int)WLR_EDGE_BOTTOM
		&& (int)LAB_EDGE_LEFT == (int)WLR_EDGE_LEFT
		&& (int)LAB_EDGE_RIGHT == (int)WLR_EDGE_RIGHT,
	"enum lab_edge does not match enum wlr_edges");
static_assert((int)LAB_EDGE_TOP == (int)WLR_DIRECTION_UP
		&& (int)LAB_EDGE_BOTTOM == (int)WLR_DIRECTION_DOWN
		&& (int)LAB_EDGE_LEFT == (int)WLR_DIRECTION_LEFT
		&& (int)LAB_EDGE_RIGHT == (int)WLR_DIRECTION_RIGHT,
	"enum lab_edge does not match enum wlr_direction");
enum lab_edge
lab_edge_parse(const char *direction, bool tiled, bool any)
{
	if (!direction) {
		return LAB_EDGE_NONE;
	}
	if (!strcasecmp(direction, "left")) {
		return LAB_EDGE_LEFT;
	} else if (!strcasecmp(direction, "up")) {
		return LAB_EDGE_TOP;
	} else if (!strcasecmp(direction, "right")) {
		return LAB_EDGE_RIGHT;
	} else if (!strcasecmp(direction, "down")) {
		return LAB_EDGE_BOTTOM;
	}
	if (any) {
		if (!strcasecmp(direction, "any")) {
			return LAB_EDGE_ANY;
		}
	}
	if (tiled) {
		if (!strcasecmp(direction, "center")) {
			return LAB_EDGE_CENTER;
		} else if (!strcasecmp(direction, "up-left")) {
			return LAB_EDGES_TOP_LEFT;
		} else if (!strcasecmp(direction, "up-right")) {
			return LAB_EDGES_TOP_RIGHT;
		} else if (!strcasecmp(direction, "down-left")) {
			return LAB_EDGES_BOTTOM_LEFT;
		} else if (!strcasecmp(direction, "down-right")) {
			return LAB_EDGES_BOTTOM_RIGHT;
		}
	}
	return LAB_EDGE_NONE;
}
bool
lab_edge_is_cardinal(enum lab_edge edge)
{
	switch (edge) {
	case LAB_EDGE_TOP:
	case LAB_EDGE_BOTTOM:
	case LAB_EDGE_LEFT:
	case LAB_EDGE_RIGHT:
		return true;
	default:
		return false;
	}
}
enum lab_edge
lab_edge_invert(enum lab_edge edge)
{
	switch (edge) {
	case LAB_EDGE_LEFT:
		return LAB_EDGE_RIGHT;
	case LAB_EDGE_RIGHT:
		return LAB_EDGE_LEFT;
	case LAB_EDGE_TOP:
		return LAB_EDGE_BOTTOM;
	case LAB_EDGE_BOTTOM:
		return LAB_EDGE_TOP;
	default:
		return LAB_EDGE_NONE;
	}
}
struct border_scene {
	struct wlr_scene_tree *tree;
	struct wlr_scene_rect *top, *bottom, *left, *right;
};
static void
LABWC_src_common_lab_scene_rect_c_handle_node_destroy(struct wl_listener *listener, void *data)
{
	struct lab_scene_rect *rect = wl_container_of(listener, rect, node_destroy);
	wl_list_remove(&rect->node_destroy.link);
	free(rect->borders);
	free(rect);
}
struct lab_scene_rect *
lab_scene_rect_create(struct wlr_scene_tree *parent,
		struct lab_scene_rect_options *opts)
{
	struct lab_scene_rect *rect = znew(*rect);
	rect->border_width = opts->border_width;
	rect->nr_borders = opts->nr_borders;
	rect->borders = znew_n(rect->borders[0], opts->nr_borders);
	rect->tree = lab_wlr_scene_tree_create(parent);
	if (opts->bg_color) {
		rect->fill = lab_wlr_scene_rect_create(rect->tree, 0, 0, opts->bg_color);
	}
	for (int i = 0; i < rect->nr_borders; i++) {
		struct border_scene *border = &rect->borders[i];
		float *color = opts->border_colors[i];
		border->tree = lab_wlr_scene_tree_create(rect->tree);
		border->top = lab_wlr_scene_rect_create(border->tree, 0, 0, color);
		border->right = lab_wlr_scene_rect_create(border->tree, 0, 0, color);
		border->bottom = lab_wlr_scene_rect_create(border->tree, 0, 0, color);
		border->left = lab_wlr_scene_rect_create(border->tree, 0, 0, color);
	}
	rect->node_destroy.notify = LABWC_src_common_lab_scene_rect_c_handle_node_destroy;
	wl_signal_add(&rect->tree->node.events.destroy, &rect->node_destroy);
	lab_scene_rect_set_size(rect, opts->width, opts->height);
	return rect;
}
static void
LABWC_src_common_lab_scene_rect_c_resize_border(struct border_scene *border, int border_width, int width, int height)
{
	if ((width < border_width * 2) || (height < border_width * 2)) {
		wlr_scene_node_set_enabled(&border->tree->node, false);
		return;
	}
	wlr_scene_node_set_enabled(&border->tree->node, true);
	wlr_scene_node_set_position(&border->top->node, 0, 0);
	wlr_scene_node_set_position(&border->bottom->node, 0, height - border_width);
	wlr_scene_node_set_position(&border->left->node, 0, border_width);
	wlr_scene_node_set_position(&border->right->node, width - border_width, border_width);
	wlr_scene_rect_set_size(border->top, width, border_width);
	wlr_scene_rect_set_size(border->bottom, width, border_width);
	wlr_scene_rect_set_size(border->left, border_width, height - border_width * 2);
	wlr_scene_rect_set_size(border->right, border_width, height - border_width * 2);
}
void
lab_scene_rect_set_size(struct lab_scene_rect *rect, int width, int height)
{
	assert(rect);
	int border_width = rect->border_width;
	for (int i = 0; i < rect->nr_borders; i++) {
		struct border_scene *border = &rect->borders[i];
		LABWC_src_common_lab_scene_rect_c_resize_border(border, border_width,
			width - 2 * border_width * i,
			height - 2 * border_width * i);
		wlr_scene_node_set_position(&border->tree->node,
			i * border_width, i * border_width);
	}
	if (rect->fill) {
		wlr_scene_rect_set_size(rect->fill, width, height);
	}
}
struct wlr_surface *
lab_wlr_surface_from_node(struct wlr_scene_node *node)
{
	struct wlr_scene_buffer *buffer;
	struct wlr_scene_surface *scene_surface;
	if (node && node->type == WLR_SCENE_NODE_BUFFER) {
		buffer = wlr_scene_buffer_from_node(node);
		scene_surface = wlr_scene_surface_try_from_buffer(buffer);
		if (scene_surface) {
			return scene_surface->surface;
		}
	}
	return NULL;
}
/* Decoration buffers are transparent in places, but the scene hit-test only
 * sees their bounding box.  Without this they swallow all pointer input. */
static bool
jtlabwc_decoration_no_input(struct wlr_scene_buffer *buffer, double *sx, double *sy)
{
	return false;
}
static void
jtlabwc_buffer_set_no_input(struct wlr_scene_buffer *buffer)
{
	if (buffer) {
		buffer->point_accepts_input = jtlabwc_decoration_no_input;
	}
}
/* Tiny reusable solid-colour buffer.  Scene buffers can be stretched with
 * wlr_scene_buffer_set_dest_size(), so four edges only need one 1x1 pixel. */
static struct lab_data_buffer *
jtlabwc_solid_color_buffer(const float color[4])
{
	struct lab_data_buffer *buffer = buffer_create_cairo(1, 1, 1);
	if (!buffer) {
		return NULL;
	}
	cairo_t *cairo = cairo_create(buffer->surface);
	set_cairo_color(cairo, color);
	cairo_paint(cairo);
	cairo_surface_flush(buffer->surface);
	cairo_destroy(cairo);
	return buffer;
}
struct wlr_scene_tree *
lab_wlr_scene_tree_create(struct wlr_scene_tree *parent)
{
	struct wlr_scene_tree *tree = wlr_scene_tree_create(parent);
	die_if_null(tree);
	return tree;
}
struct wlr_scene_rect *
lab_wlr_scene_rect_create(struct wlr_scene_tree *parent,
		int width, int height, const float color[static 4])
{
	struct wlr_scene_rect *rect =
		wlr_scene_rect_create(parent, width, height, color);
	die_if_null(rect);
	return rect;
}
struct wlr_scene_buffer *
lab_wlr_scene_buffer_create(struct wlr_scene_tree *parent,
		struct wlr_buffer *buffer)
{
	struct wlr_scene_buffer *scene_buffer =
		wlr_scene_buffer_create(parent, buffer);
	die_if_null(scene_buffer);
	return scene_buffer;
}
bool
lab_wlr_scene_output_commit(struct wlr_scene_output *scene_output,
		struct wlr_output_state *state)
{
	assert(scene_output);
	assert(state);
	struct wlr_output *wlr_output = scene_output->output;
	struct output *output = wlr_output->data;
	if (!wlr_scene_output_needs_frame(scene_output)) {
		return true;
	}
	if (!wlr_scene_output_build_state(scene_output, state, NULL)) {
		return false;
	}
	if (state->tearing_page_flip) {
		if (!wlr_output_test_state(wlr_output, state)) {
			state->tearing_page_flip = false;
		}
	}
	bool committed = wlr_output_commit_state(wlr_output, state);
	if (!committed && state->tearing_page_flip) {
		state->tearing_page_flip = false;
		committed = wlr_output_commit_state(wlr_output, state);
	}
	if (committed) {
		if (state == &output->pending) {
			wlr_output_state_finish(&output->pending);
			wlr_output_state_init(&output->pending);
		}
	} else {
		return false;
	}
	return true;
}
void
set_cairo_color(cairo_t *cairo, const float *color)
{
	float alpha = color[3];
	if (alpha == 0.0f) {
		cairo_set_source_rgba(cairo, 0, 0, 0, 0);
		return;
	}
	cairo_set_source_rgba(cairo, color[0] / alpha, color[1] / alpha,
		color[2] / alpha, alpha);
}
cairo_pattern_t *
color_to_pattern(const float *color)
{
	float alpha = color[3];
	if (alpha == 0.0f) {
		return cairo_pattern_create_rgba(0, 0, 0, 0);
	}
	return cairo_pattern_create_rgba(color[0] / alpha, color[1] / alpha,
		color[2] / alpha, alpha);
}

/* Explicit Pango font options override anything derived from the target
 * surface, so every glyph renders without antialiasing. */
static void
font_no_antialias(PangoContext *ctx)
{
	cairo_font_options_t *opts = cairo_font_options_create();
	cairo_font_options_set_antialias(opts, CAIRO_ANTIALIAS_NONE);
	pango_cairo_context_set_font_options(ctx, opts);
	cairo_font_options_destroy(opts);
}

PangoFontDescription *
font_to_pango_desc(struct font *font)
{
	PangoFontDescription *desc = pango_font_description_new();
	pango_font_description_set_family(desc, font->name);
	if (font->absolute_size) {
		pango_font_description_set_absolute_size(desc,
			font->size * PANGO_SCALE);
	} else {
		pango_font_description_set_size(desc, font->size * PANGO_SCALE);
	}
	pango_font_description_set_style(desc, font->slant);
	pango_font_description_set_weight(desc, font->weight);
	return desc;
}
static PangoRectangle
LABWC_src_common_font_c_font_extents(struct font *font, const char *string)
{
	PangoRectangle rect = { 0 };
	if (string_null_or_empty(string)) {
		return rect;
	}
	cairo_surface_t *surface;
	cairo_t *c;
	PangoLayout *layout;
	surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
	c = cairo_create(surface);
	layout = pango_cairo_create_layout(c);
	pango_context_set_round_glyph_positions(pango_layout_get_context(layout), false);
	font_no_antialias(pango_layout_get_context(layout));
	PangoFontDescription *desc = font_to_pango_desc(font);
	pango_layout_set_font_description(layout, desc);
	pango_layout_set_text(layout, string, -1);
	pango_layout_set_single_paragraph_mode(layout, TRUE);
	pango_layout_set_width(layout, -1);
	pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_MIDDLE);
	pango_layout_get_extents(layout, NULL, &rect);
	pango_extents_to_pixels(&rect, NULL);
	cairo_destroy(c);
	cairo_surface_destroy(surface);
	pango_font_description_free(desc);
	g_object_unref(layout);
	return rect;
}
int
font_height(struct font *font)
{
	PangoRectangle rectangle = LABWC_src_common_font_c_font_extents(font, "abcdefg");
	return rectangle.height;
}
int
font_width(struct font *font, const char *string)
{
	PangoRectangle rectangle = LABWC_src_common_font_c_font_extents(font, string);
	return rectangle.width;
}


bool
lab_set_contains(struct lab_set *set, uint32_t value)
{
	for (size_t i = 0; i < set->size; ++i) {
		if (set->values[i] == value) {
			return true;
		}
	}
	return false;
}
void
lab_set_add(struct lab_set *set, uint32_t value)
{
	set_add(set->values, &set->size, (size_t)LAB_SET_MAX_SIZE, value);
}
void
lab_set_remove(struct lab_set *set, uint32_t value)
{
	set_remove(set->values, &set->size, (size_t)LAB_SET_MAX_SIZE, value);
}
#if HAVE_XWAYLAND
#endif
void
desktop_arrange_all_views(void)
{
	struct view *view;
	wl_list_for_each(view, &server.views, link) {
		if (!wlr_box_empty(&view->pending)) {
			view_adjust_for_layout_change(view);
		}
	}
}
static void
LABWC_src_desktop_c_set_or_offer_focus(struct view *view)
{
	struct seat *seat = &server.seat;
	switch (view_wants_focus(view)) {
	case VIEW_WANTS_FOCUS_ALWAYS:
		if (view->surface != seat->wlr_seat->keyboard_state.focused_surface) {
			seat_focus_surface(seat, view->surface);
		}
		break;
	case VIEW_WANTS_FOCUS_LIKELY:
	case VIEW_WANTS_FOCUS_UNLIKELY:
		if (view->surface != seat->wlr_seat->keyboard_state.focused_surface) {
			view_offer_focus(view);
		}
		break;
	case VIEW_WANTS_FOCUS_NEVER:
		break;
	}
}
static void
LABWC_src_desktop_c_desktop_focus_view_internal(struct view *view, bool raise)
{
	assert(view);
	if (!view->surface) {
		return;
	}
	if (view->minimized) {
		view_minimize(view, false);
		return;
	}
	if (!view->mapped) {
		return;
	}
	if (!view->visible_on_all_workspaces) {
		workspaces_switch_to(view->workspace,   false);
	}
	if (raise) {
		view_move_to_front(view);
	}
	struct view *dialog = view_get_modal_dialog(view);
	LABWC_src_desktop_c_set_or_offer_focus(dialog ? dialog : view);
	show_desktop_reset();
}
void
desktop_focus_view(struct view *view, bool raise)
{
	LABWC_src_desktop_c_desktop_focus_view_internal(view, raise);
}
void
desktop_focus_view_or_surface(struct seat *seat, struct view *view,
		struct wlr_surface *surface, bool raise)
{
	assert(view || surface);
	if (view) {
		LABWC_src_desktop_c_desktop_focus_view_internal(view, raise);
#if HAVE_XWAYLAND
	} else {
		struct wlr_xwayland_surface *xsurface =
			wlr_xwayland_surface_try_from_wlr_surface(surface);
		if (xsurface && wlr_xwayland_surface_override_redirect_wants_focus(xsurface)) {
			seat_focus_surface(seat, surface);
		}
#endif
	}
}
static struct view *
LABWC_src_desktop_c_desktop_topmost_focusable_view(void)
{
	struct view *view;
	for_each_view(view, &server.views,
			LAB_VIEW_CRITERIA_CURRENT_WORKSPACE) {
		if (!view->minimized) {
			return view;
		}
	}
	return NULL;
}
void
desktop_focus_topmost_view(void)
{
	struct view *view = LABWC_src_desktop_c_desktop_topmost_focusable_view();
	if (view) {
		desktop_focus_view(view,   true);
	} else {
		seat_focus_surface(&server.seat, NULL);
	}
}
/* Panels reserve space with an exclusive zone; plain TOP surfaces (the
 * jthub hub) must stay visible over a fullscreen window. */
static bool
top_layer_surface_is_panel(struct wlr_scene_node *node)
{
	struct node_descriptor *desc = node->data;
	struct lab_layer_surface *surface;

	if (!desc || desc->type != LAB_NODE_LAYER_SURFACE || !desc->data) {
		return false;
	}
	surface = desc->data;
	return surface->layer_surface->current.exclusive_zone > 0;
}

static void
top_layer_set_panels_visible(struct output *output, bool visible)
{
	struct wlr_scene_tree *tree =
		output->layer_tree[ZWLR_LAYER_SHELL_V1_LAYER_TOP];
	struct wlr_scene_node *node;

	wl_list_for_each(node, &tree->children, link) {
		if (top_layer_surface_is_panel(node)) {
			wlr_scene_node_set_enabled(node, visible);
		}
	}
}

void
desktop_update_top_layer_visibility(void)
{
	struct view *view;
	struct output *output;
	uint32_t top = ZWLR_LAYER_SHELL_V1_LAYER_TOP;
	wl_list_for_each(output, &server.outputs, link) {
		if (!output_is_usable(output)) {
			continue;
		}
		wlr_scene_node_set_enabled(&output->layer_tree[top]->node, true);
		top_layer_set_panels_visible(output, true);
	}
	uint64_t outputs_covered = 0;
	for_each_view(view, &server.views, LAB_VIEW_CRITERIA_CURRENT_WORKSPACE) {
		if (view->minimized) {
			continue;
		}
		if (!output_is_usable(view->output)) {
			continue;
		}
		if (view->fullscreen && !(view->outputs & outputs_covered)) {
			top_layer_set_panels_visible(view->output, false);
		}
		outputs_covered |= view->outputs;
	}
}
static void
LABWC_src_desktop_c_avoid_edge_rounding_issues(struct cursor_context *ctx)
{
	if (!ctx->surface) {
		return;
	}
	int w = ctx->surface->current.width;
	int h = ctx->surface->current.height;
	if (ctx->sx > w - 1 && ctx->sx < w) {
		ctx->sx = w - 1;
	}
	if (ctx->sy > h - 1 && ctx->sy < h) {
		ctx->sy = h - 1;
	}
}
struct cursor_context
get_cursor_context(void)
{
	struct cursor_context ret = {.type = LAB_NODE_NONE};
	struct wlr_cursor *cursor = server.seat.cursor;
	if (server.seat.drag.active) {
		wlr_scene_node_set_enabled(&server.seat.drag.icons->node, false);
	}
	struct wlr_scene_node *node =
		wlr_scene_node_at(&server.scene->tree.node,
			cursor->x, cursor->y, &ret.sx, &ret.sy);
	if (server.seat.drag.active) {
		wlr_scene_node_set_enabled(&server.seat.drag.icons->node, true);
	}
	if (!node) {
		ret.type = LAB_NODE_ROOT;
		return ret;
	}
	ret.node = node;
	ret.surface = lab_wlr_surface_from_node(node);
	LABWC_src_desktop_c_avoid_edge_rounding_issues(&ret);
#if HAVE_XWAYLAND
	if (node->type == WLR_SCENE_NODE_BUFFER) {
		if (node->parent == server.unmanaged_tree) {
			ret.type = LAB_NODE_UNMANAGED;
			return ret;
		}
	}
#endif
	while (node) {
		struct node_descriptor *desc = node->data;
		if (desc) {
			switch (desc->type) {
			case LAB_NODE_VIEW:
			case LAB_NODE_XDG_POPUP:
				ret.view = desc->view;
				if (ret.surface) {
					ret.type = LAB_NODE_CLIENT;
				} else {
					ret.type = LAB_NODE_NONE;
				}
				return ret;
			case LAB_NODE_LAYER_SURFACE:
				ret.type = LAB_NODE_LAYER_SURFACE;
				return ret;
			case LAB_NODE_LAYER_POPUP:
			case LAB_NODE_SESSION_LOCK_SURFACE:
			case LAB_NODE_IME_POPUP:
				ret.type = LAB_NODE_CLIENT;
				return ret;
			case LAB_NODE_MENUITEM:
				ret.node = node;
				ret.type = LAB_NODE_MENUITEM;
				return ret;
			case LAB_NODE_BUTTON_FIRST...LAB_NODE_BUTTON_LAST:
			case LAB_NODE_SSD_ROOT:
			case LAB_NODE_TITLEBAR:
				ret.node = node;
				ret.view = desc->view;
				assert(ret.view);
				ret.type = ssd_get_resizing_type(ret.view->ssd, cursor);
				if (ret.type == LAB_NODE_NONE) {
					ret.type = desc->type;
				}
				return ret;
			default:
				break;
			}
		}
		node = node->parent ? &node->parent->node : NULL;
	}
	return ret;
}
static void
LABWC_src_dnd_c_handle_drag_request(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, drag.events.request);
	struct wlr_seat_request_start_drag_event *event = data;
	if (wlr_seat_validate_pointer_grab_serial(
			seat->wlr_seat, event->origin, event->serial)) {
		wlr_seat_start_pointer_drag(seat->wlr_seat, event->drag,
			event->serial);
	} else {
		wlr_data_source_destroy(event->drag->source);
	}
}
static void
LABWC_src_dnd_c_handle_drag_start(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, drag.events.start);
	assert(!seat->drag.active);
	struct wlr_drag *drag = data;
	seat->drag.active = true;
	cursor_context_save(&seat->pressed, NULL);
	if (drag->icon) {
		/* The tree keeps its last position after a drag ends.  Reset it
		 * before showing the new icon, otherwise the first frame of this
		 * drag can be drawn at the previous drag's location (or 0,0)
		 * until the first motion event moves it. */
		wlr_scene_node_raise_to_top(&seat->drag.icons->node);
		wlr_scene_node_set_position(&seat->drag.icons->node,
			(int)seat->cursor->x, (int)seat->cursor->y);
		wlr_scene_drag_icon_create(seat->drag.icons, drag->icon);
		wlr_scene_node_raise_to_top(&seat->drag.icons->node);
		wlr_scene_node_set_enabled(&seat->drag.icons->node, true);
	}
	wl_signal_add(&drag->events.destroy, &seat->drag.events.destroy);
}
static void
LABWC_src_dnd_c_handle_drag_destroy(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, drag.events.destroy);
	assert(seat->drag.active);
	seat->drag.active = false;
	wl_list_remove(&seat->drag.events.destroy.link);
	wlr_scene_node_set_enabled(&seat->drag.icons->node, false);
}
void
dnd_init(struct seat *seat)
{
	seat->drag.icons = lab_wlr_scene_tree_create(&server.scene->tree);
	wlr_scene_node_set_enabled(&seat->drag.icons->node, false);
	seat->drag.events.request.notify = LABWC_src_dnd_c_handle_drag_request;
	seat->drag.events.start.notify = LABWC_src_dnd_c_handle_drag_start;
	seat->drag.events.destroy.notify = LABWC_src_dnd_c_handle_drag_destroy;
	wl_signal_add(&seat->wlr_seat->events.request_start_drag,
		&seat->drag.events.request);
	wl_signal_add(&seat->wlr_seat->events.start_drag, &seat->drag.events.start);
}
void dnd_finish(struct seat *seat)
{
	wlr_scene_node_destroy(&seat->drag.icons->node);
	wl_list_remove(&seat->drag.events.request.link);
	wl_list_remove(&seat->drag.events.start.link);
}
#define handle_axis LABWC_src_input_cursor_c_handle_axis
#define handle_button LABWC_src_input_cursor_c_handle_button
#define handle_frame LABWC_src_input_cursor_c_handle_frame
#define handle_motion LABWC_src_input_cursor_c_handle_motion
#define handle_motion_absolute LABWC_src_input_cursor_c_handle_motion_absolute
#define handle_request_set_cursor LABWC_src_input_cursor_c_handle_request_set_cursor
#define handle_request_set_primary_selection LABWC_src_input_cursor_c_handle_request_set_primary_selection
#define handle_request_set_selection LABWC_src_input_cursor_c_handle_request_set_selection
#define handle_request_set_shape LABWC_src_input_cursor_c_handle_request_set_shape
#if WLR_HAS_LIBINPUT_BACKEND
#endif
#define LAB_CURSOR_SHAPE_V1_VERSION 1
struct LABWC_src_input_cursor_c_constraint {
	struct seat *seat;
	struct wlr_pointer_constraint_v1 *constraint;
	struct wl_listener destroy;
};

/* Built-in 24x24 cursors drawn with Cairo (Pango for the "?" badge).
 * No XCursor theme is ever loaded: every shape the compositor or a
 * wp_cursor_shape_v1 client can ask for is rendered here into a packed
 * DRM_FORMAT_ARGB8888 readonly buffer and handed to wlr_cursor (Wayland
 * outputs) and to XWayland (X11 clients). */
#define JT_CURSOR_SIZE 24
struct jt_cursor_image {
	struct wlr_readonly_data_buffer *buffer;
	uint8_t *data;
	int32_t hotspot_x;
	int32_t hotspot_y;
};
static struct jt_cursor_image jt_cursors[JT_CURSOR_COUNT];
static bool jt_cursors_built = false;

static void
jt_cursor_fill_stroke(cairo_t *cr)
{
	cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
	cairo_fill_preserve(cr);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_set_line_width(cr, 1.0);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	cairo_stroke(cr);
}
/* Rounded-rectangle path shared by the cursor art and the menu drawing.
 * The radius is clamped so it never exceeds half of either side. */
static void
jt_round_rect(cairo_t *cr, double x, double y, double w, double h, double r)
{
	if (w < 2.0 * r) {
		r = w / 2.0;
	}
	if (h < 2.0 * r) {
		r = h / 2.0;
	}
	if (r < 0.0) {
		r = 0.0;
	}
	cairo_new_path(cr);
	cairo_move_to(cr, x + r, y);
	cairo_arc(cr, x + w - r, y + r, r, -1.5707963267948966, 0.0);
	cairo_arc(cr, x + w - r, y + h - r, r, 0.0, 1.5707963267948966);
	cairo_arc(cr, x + r, y + h - r, r, 1.5707963267948966,
		3.141592653589793);
	cairo_arc(cr, x + r, y + r, r, 3.141592653589793,
		4.71238898038469);
	cairo_close_path(cr);
}
/* Aero-style glossy fill used by the default arrow and the pointing
 * hand: near-white at the top shading to light grey at the bottom,
 * with the usual black outline. */
static void
jt_cursor_aero_fill_stroke(cairo_t *cr, double width,
	cairo_line_join_t join)
{
	cairo_pattern_t *grad = cairo_pattern_create_linear(0.0, 0.0, 0.0, 24.0);
	cairo_pattern_add_color_stop_rgba(grad, 0.0, 1.0, 1.0, 1.0, 1.0);
	cairo_pattern_add_color_stop_rgba(grad, 0.55, 0.97, 0.98, 0.99, 1.0);
	cairo_pattern_add_color_stop_rgba(grad, 1.0, 0.80, 0.83, 0.87, 1.0);
	cairo_set_source(cr, grad);
	cairo_fill_preserve(cr);
	cairo_pattern_destroy(grad);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_set_line_width(cr, width);
	cairo_set_line_join(cr, join);
	cairo_stroke(cr);
}
static void
jt_cursor_arrow(cairo_t *cr, double dx, double dy, double scale)
{
	cairo_save(cr);
	cairo_translate(cr, dx, dy);
	cairo_scale(cr, scale, scale);
	/* Windows 8 Aero arrow, built symmetric about the tip-to-tail
	 * axis: paired points sit at equal perpendicular distances
	 * from that axis, so the tail tip lies exactly on the centre
	 * line of the head triangle.  Points are (distance along the
	 * axis from the tip, offset perpendicular to it); mirroring
	 * is just negating the offset. */
	{
		double tip_x = 1.5;
		double tip_y = 2.0;
		double axis_len = sqrt(9.0 * 9.0 + 18.5 * 18.5);
		double ux = 9.0 / axis_len;
		double uy = 18.5 / axis_len;
		double px = uy;
		double py = -ux;
		double csw_x = tip_x + 12.0 * ux - 6.2 * px;
		double csw_y = tip_y + 12.0 * uy - 6.2 * py;
		double nsw_x = tip_x + 13.5 * ux - 1.7 * px;
		double nsw_y = tip_y + 13.5 * uy - 1.7 * py;
		double tail_x = tip_x + 21.0 * ux;
		double tail_y = tip_y + 21.0 * uy;
		double ine_x = tip_x + 13.5 * ux + 1.7 * px;
		double ine_y = tip_y + 13.5 * uy + 1.7 * py;
		double cne_x = tip_x + 12.0 * ux + 6.2 * px;
		double cne_y = tip_y + 12.0 * uy + 6.2 * py;
		cairo_move_to(cr, tip_x, tip_y);
		cairo_line_to(cr, csw_x, csw_y);
		cairo_line_to(cr, nsw_x, nsw_y);
		cairo_line_to(cr, tail_x, tail_y);
		cairo_line_to(cr, ine_x, ine_y);
		cairo_line_to(cr, cne_x, cne_y);
		cairo_close_path(cr);
		jt_cursor_aero_fill_stroke(cr, 1.1 / scale,
			CAIRO_LINE_JOIN_ROUND);
	}
	cairo_restore(cr);
}
static void
jt_cursor_double_arrow(cairo_t *cr, double ux, double uy)
{
	double px = -uy;
	double py = ux;
	double tip_fx = 12.0 + ux * 9.8;
	double tip_fy = 12.0 + uy * 9.8;
	double base_fx = 12.0 + ux * 6.0;
	double base_fy = 12.0 + uy * 6.0;
	double shaft_fx = 12.0 + ux * 6.0;
	double shaft_fy = 12.0 + uy * 6.0;
	double tip_bx = 12.0 - ux * 9.8;
	double tip_by = 12.0 - uy * 9.8;
	double base_bx = 12.0 - ux * 6.0;
	double base_by = 12.0 - uy * 6.0;
	double shaft_bx = 12.0 - ux * 6.0;
	double shaft_by = 12.0 - uy * 6.0;
	double hw = 4.6;
	double sw = 1.5;
	cairo_move_to(cr, tip_fx, tip_fy);
	cairo_line_to(cr, base_fx + px * hw, base_fy + py * hw);
	cairo_line_to(cr, shaft_fx + px * sw, shaft_fy + py * sw);
	cairo_line_to(cr, shaft_bx + px * sw, shaft_by + py * sw);
	cairo_line_to(cr, base_bx + px * hw, base_by + py * hw);
	cairo_line_to(cr, tip_bx, tip_by);
	cairo_line_to(cr, base_bx - px * hw, base_by - py * hw);
	cairo_line_to(cr, shaft_bx - px * sw, shaft_by - py * sw);
	cairo_line_to(cr, shaft_fx - px * sw, shaft_fy - py * sw);
	cairo_line_to(cr, base_fx - px * hw, base_fy - py * hw);
	cairo_close_path(cr);
	jt_cursor_fill_stroke(cr);
}
static void
jt_cursor_hand(cairo_t *cr, int mode)
{
	/* mode 0 = pointing hand, 1 = open hand (grab), 2 = closed (grabbing) */
	if (mode == 1) {
		jt_round_rect(cr, 6.9, 3.4, 2.7, 8.6, 1.3);
		jt_cursor_fill_stroke(cr);
		jt_round_rect(cr, 9.9, 2.2, 2.7, 10.0, 1.3);
		jt_cursor_fill_stroke(cr);
		jt_round_rect(cr, 12.9, 2.8, 2.7, 9.4, 1.3);
		jt_cursor_fill_stroke(cr);
		jt_round_rect(cr, 15.9, 4.2, 2.6, 7.8, 1.3);
		jt_cursor_fill_stroke(cr);
		jt_round_rect(cr, 6.4, 10.5, 12.4, 10.8, 3.0);
		jt_cursor_fill_stroke(cr);
		jt_round_rect(cr, 3.9, 13.5, 4.8, 3.0, 1.5);
		jt_cursor_fill_stroke(cr);
	} else if (mode == 2) {
		jt_round_rect(cr, 7.0, 4.8, 2.7, 4.0, 1.3);
		jt_cursor_fill_stroke(cr);
		jt_round_rect(cr, 10.1, 4.1, 2.7, 4.6, 1.3);
		jt_cursor_fill_stroke(cr);
		jt_round_rect(cr, 13.2, 4.5, 2.7, 4.2, 1.3);
		jt_cursor_fill_stroke(cr);
		jt_round_rect(cr, 6.0, 7.5, 12.2, 12.5, 3.0);
		jt_cursor_fill_stroke(cr);
		/* thumb curve across the fist */
		cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
		cairo_set_line_width(cr, 0.9);
		cairo_move_to(cr, 7.0, 12.5);
		cairo_curve_to(cr, 9.5, 14.5, 10.5, 16.0, 11.5, 18.5);
		cairo_stroke(cr);
	} else {
		/* Windows 8 Aero pointer hand as one silhouette, upright:
		 * index finger fairly vertical with its tip at the top
		 * edge (hotspot (5,1)), a deep notch before the middle
		 * knuckle, thumb protruding on the left.  Drawn at 0.85x
		 * around the fingertip so the whole hand is a little
		 * smaller while the tip stays on the top edge. */
		cairo_save(cr);
		cairo_translate(cr, 5.0, 1.0);
		cairo_scale(cr, 0.85, 0.85);
		cairo_translate(cr, -5.0, -1.0);
		cairo_move_to(cr, 3.4, 2.4);
		cairo_curve_to(cr, 3.6, 1.1, 5.4, 0.8, 6.8, 1.2);
		cairo_curve_to(cr, 8.4, 4.6, 10.0, 8.2, 11.2, 11.0);
		cairo_curve_to(cr, 12.2, 9.2, 13.6, 8.9, 14.8, 9.9);
		cairo_curve_to(cr, 15.4, 10.5, 15.8, 11.0, 16.1, 11.4);
		cairo_curve_to(cr, 16.9, 10.2, 18.3, 10.5, 19.2, 11.9);
		cairo_curve_to(cr, 20.6, 14.2, 20.9, 17.2, 19.9, 20.0);
		cairo_curve_to(cr, 18.9, 21.9, 16.4, 22.6, 13.6, 22.4);
		cairo_line_to(cr, 11.2, 22.0);
		cairo_curve_to(cr, 9.8, 21.8, 8.9, 20.9, 8.7, 19.7);
		cairo_curve_to(cr, 6.7, 19.3, 5.0, 18.9, 4.0, 18.1);
		cairo_curve_to(cr, 3.1, 17.3, 3.4, 15.9, 4.5, 15.3);
		cairo_curve_to(cr, 6.1, 14.7, 7.6, 14.8, 8.7, 15.1);
		cairo_curve_to(cr, 7.9, 13.9, 7.2, 13.0, 6.9, 12.2);
		cairo_curve_to(cr, 5.5, 8.0, 4.1, 4.7, 3.4, 2.4);
		cairo_close_path(cr);
		jt_cursor_aero_fill_stroke(cr, 1.2, CAIRO_LINE_JOIN_ROUND);
		/* curled-finger separations */
		cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
		cairo_set_line_width(cr, 0.8);
		cairo_move_to(cr, 12.3, 11.8);
		cairo_curve_to(cr, 12.5, 13.4, 12.7, 14.6, 12.8, 15.8);
		cairo_stroke(cr);
		cairo_move_to(cr, 16.2, 12.4);
		cairo_curve_to(cr, 16.4, 14.0, 16.6, 15.2, 16.7, 16.4);
		cairo_stroke(cr);
		cairo_restore(cr);
	}
}
static void
jt_cursor_allscroll(cairo_t *cr)
{
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_set_line_width(cr, 3.6);
	cairo_move_to(cr, 12.0, 4.8);
	cairo_line_to(cr, 12.0, 19.2);
	cairo_move_to(cr, 4.8, 12.0);
	cairo_line_to(cr, 19.2, 12.0);
	cairo_stroke(cr);
	cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
	cairo_set_line_width(cr, 2.0);
	cairo_move_to(cr, 12.0, 4.8);
	cairo_line_to(cr, 12.0, 19.2);
	cairo_move_to(cr, 4.8, 12.0);
	cairo_line_to(cr, 19.2, 12.0);
	cairo_stroke(cr);
	cairo_move_to(cr, 12.0, 2.2);
	cairo_line_to(cr, 9.3, 6.2);
	cairo_line_to(cr, 14.7, 6.2);
	cairo_close_path(cr);
	jt_cursor_fill_stroke(cr);
	cairo_move_to(cr, 12.0, 21.8);
	cairo_line_to(cr, 9.3, 17.8);
	cairo_line_to(cr, 14.7, 17.8);
	cairo_close_path(cr);
	jt_cursor_fill_stroke(cr);
	cairo_move_to(cr, 2.2, 12.0);
	cairo_line_to(cr, 6.2, 9.3);
	cairo_line_to(cr, 6.2, 14.7);
	cairo_close_path(cr);
	jt_cursor_fill_stroke(cr);
	cairo_move_to(cr, 21.8, 12.0);
	cairo_line_to(cr, 17.8, 9.3);
	cairo_line_to(cr, 17.8, 14.7);
	cairo_close_path(cr);
	jt_cursor_fill_stroke(cr);
	cairo_new_path(cr);
	cairo_arc(cr, 12.0, 12.0, 1.6, 0.0, 6.283185307179586);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_fill(cr);
}
static void
jt_cursor_text(cairo_t *cr, const char *text, double cx, double cy,
	const char *font_name, double r, double g, double b)
{
	PangoLayout *layout = pango_cairo_create_layout(cr);
	PangoFontDescription *desc =
		pango_font_description_from_string(font_name);
	int width = 0;
	int height = 0;
	pango_layout_set_font_description(layout, desc);
	pango_layout_set_text(layout, text, -1);
	pango_layout_get_pixel_size(layout, &width, &height);
	cairo_save(cr);
	cairo_set_source_rgb(cr, r, g, b);
	cairo_move_to(cr, cx - (double)width / 2.0,
		cy - (double)height / 2.0);
	pango_cairo_show_layout(cr, layout);
	cairo_restore(cr);
	g_object_unref(layout);
	pango_font_description_free(desc);
}
static void
jt_cursor_badge(cairo_t *cr, double cx, double cy, double r)
{
	cairo_new_path(cr);
	cairo_arc(cr, cx, cy, r, 0.0, 6.283185307179586);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_fill_preserve(cr);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_set_line_width(cr, 1.0);
	cairo_stroke(cr);
}
static void
jt_cursor_ibeam(cairo_t *cr, bool vertical_text)
{
	if (!vertical_text) {
		cairo_rectangle(cr, 11.0, 3.0, 2.0, 18.0);
		jt_cursor_fill_stroke(cr);
		cairo_rectangle(cr, 7.5, 2.5, 9.0, 2.0);
		jt_cursor_fill_stroke(cr);
		cairo_rectangle(cr, 7.5, 19.5, 9.0, 2.0);
		jt_cursor_fill_stroke(cr);
	} else {
		cairo_rectangle(cr, 3.0, 11.0, 18.0, 2.0);
		jt_cursor_fill_stroke(cr);
		cairo_rectangle(cr, 2.5, 7.5, 2.0, 9.0);
		jt_cursor_fill_stroke(cr);
		cairo_rectangle(cr, 19.5, 7.5, 2.0, 9.0);
		jt_cursor_fill_stroke(cr);
	}
}
static void
jt_cursor_crosshair(cairo_t *cr)
{
	cairo_new_path(cr);
	cairo_arc(cr, 12.0, 12.0, 5.0, 0.0, 6.283185307179586);
	jt_cursor_fill_stroke(cr);
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_set_line_width(cr, 2.4);
	cairo_move_to(cr, 12.0, 1.0);
	cairo_line_to(cr, 12.0, 6.0);
	cairo_stroke(cr);
	cairo_move_to(cr, 12.0, 18.0);
	cairo_line_to(cr, 12.0, 23.0);
	cairo_stroke(cr);
	cairo_move_to(cr, 1.0, 12.0);
	cairo_line_to(cr, 6.0, 12.0);
	cairo_stroke(cr);
	cairo_move_to(cr, 18.0, 12.0);
	cairo_line_to(cr, 23.0, 12.0);
	cairo_stroke(cr);
}
static void
jt_cursor_hourglass(cairo_t *cr)
{
	cairo_move_to(cr, 5.0, 3.0);
	cairo_line_to(cr, 19.0, 3.0);
	cairo_line_to(cr, 12.0, 11.0);
	cairo_line_to(cr, 19.0, 21.0);
	cairo_line_to(cr, 5.0, 21.0);
	cairo_line_to(cr, 12.0, 13.0);
	cairo_close_path(cr);
	jt_cursor_fill_stroke(cr);
	cairo_rectangle(cr, 9.5, 11.0, 5.0, 2.0);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_fill(cr);
}
static void
jt_cursor_cell(cairo_t *cr)
{
	jt_round_rect(cr, 4.0, 4.0, 16.0, 16.0, 2.0);
	jt_cursor_fill_stroke(cr);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_set_line_width(cr, 2.0);
	cairo_move_to(cr, 12.0, 7.0);
	cairo_line_to(cr, 12.0, 17.0);
	cairo_stroke(cr);
	cairo_move_to(cr, 7.0, 12.0);
	cairo_line_to(cr, 17.0, 12.0);
	cairo_stroke(cr);
}
static void
jt_cursor_magnifier(cairo_t *cr, bool zoom_in)
{
	cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_set_line_width(cr, 2.8);
	cairo_move_to(cr, 14.5, 14.5);
	cairo_line_to(cr, 20.5, 20.5);
	cairo_stroke(cr);
	cairo_new_path(cr);
	cairo_arc(cr, 10.0, 10.0, 6.5, 0.0, 6.283185307179586);
	cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
	cairo_fill_preserve(cr);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_set_line_width(cr, 1.4);
	cairo_stroke(cr);
	cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
	cairo_set_line_width(cr, 1.8);
	cairo_move_to(cr, 7.8, 10.0);
	cairo_line_to(cr, 12.2, 10.0);
	cairo_stroke(cr);
	if (zoom_in) {
		cairo_move_to(cr, 10.0, 7.8);
		cairo_line_to(cr, 10.0, 12.2);
		cairo_stroke(cr);
	}
}
static void
jt_cursor_hotspot(enum jt_cursor_shape shape, int32_t *hx, int32_t *hy)
{
	switch (shape) {
	case JT_CURSOR_POINTER:
		*hx = 5;
		*hy = 1;
		break;
	case JT_CURSOR_GRAB:
		*hx = 12;
		*hy = 4;
		break;
	case JT_CURSOR_GRABBING:
		*hx = 12;
		*hy = 5;
		break;
	case JT_CURSOR_ARROW:
		*hx = 1;
		*hy = 2;
		break;
	case JT_CURSOR_HELP:
	case JT_CURSOR_PROGRESS:
	case JT_CURSOR_CONTEXT_MENU:
	case JT_CURSOR_COPY:
	case JT_CURSOR_ALIAS:
		*hx = 1;
		*hy = 1;
		break;
	default:
		*hx = 12;
		*hy = 12;
		break;
	}
}
static void
jt_cursor_draw(cairo_t *cr, enum jt_cursor_shape shape)
{
	switch (shape) {
	case JT_CURSOR_ARROW:
		jt_cursor_arrow(cr, 0.0, 0.0, 1.0);
		break;
	case JT_CURSOR_HELP:
		jt_cursor_arrow(cr, 0.0, 0.0, 0.8);
		jt_cursor_badge(cr, 17.0, 17.0, 5.2);
		jt_cursor_text(cr, "?", 17.0, 17.4, "Sans Bold 8",
			1.0, 1.0, 1.0);
		break;
	case JT_CURSOR_PROGRESS:
		jt_cursor_arrow(cr, 0.0, 0.0, 0.78);
		cairo_new_path(cr);
		cairo_arc(cr, 17.5, 17.5, 5.0, 0.0, 6.283185307179586);
		jt_cursor_fill_stroke(cr);
		cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
		cairo_set_line_width(cr, 1.4);
		cairo_move_to(cr, 17.5, 17.5);
		cairo_line_to(cr, 17.5, 13.8);
		cairo_stroke(cr);
		cairo_move_to(cr, 17.5, 17.5);
		cairo_line_to(cr, 19.9, 18.8);
		cairo_stroke(cr);
		break;
	case JT_CURSOR_CONTEXT_MENU:
		jt_cursor_arrow(cr, 0.0, 0.0, 0.75);
		jt_round_rect(cr, 12.5, 12.0, 9.5, 8.0, 1.0);
		jt_cursor_fill_stroke(cr);
		cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
		cairo_set_line_width(cr, 1.2);
		cairo_move_to(cr, 14.5, 15.0);
		cairo_line_to(cr, 20.0, 15.0);
		cairo_stroke(cr);
		cairo_move_to(cr, 14.5, 17.5);
		cairo_line_to(cr, 19.0, 17.5);
		cairo_stroke(cr);
		break;
	case JT_CURSOR_COPY:
		jt_cursor_arrow(cr, 0.0, 0.0, 0.8);
		jt_cursor_badge(cr, 17.0, 17.0, 5.0);
		cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
		cairo_set_line_width(cr, 1.8);
		cairo_move_to(cr, 14.8, 17.0);
		cairo_line_to(cr, 19.2, 17.0);
		cairo_stroke(cr);
		cairo_move_to(cr, 17.0, 14.8);
		cairo_line_to(cr, 17.0, 19.2);
		cairo_stroke(cr);
		break;
	case JT_CURSOR_ALIAS:
		jt_cursor_arrow(cr, 0.0, 0.0, 0.8);
		cairo_new_path(cr);
		cairo_arc(cr, 17.0, 17.0, 5.0, 0.0, 6.283185307179586);
		jt_cursor_fill_stroke(cr);
		cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
		cairo_set_line_width(cr, 1.6);
		cairo_arc(cr, 17.0, 17.0, 3.2, -0.8, 3.4);
		cairo_stroke(cr);
		break;
	case JT_CURSOR_NO_DROP:
	case JT_CURSOR_NOT_ALLOWED:
		/* Without the accent the two are the standard prohibitory
		 * sign: white disc, black outline and black slash. */
		cairo_new_path(cr);
		cairo_arc(cr, 12.0, 12.0, 8.5, 0.0, 6.283185307179586);
		jt_cursor_fill_stroke(cr);
		cairo_new_path(cr);
		cairo_arc(cr, 12.0, 12.0, 8.5, 0.0, 6.283185307179586);
		cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
		cairo_set_line_width(cr, 1.2);
		cairo_stroke(cr);
		cairo_set_line_width(cr, 2.4);
		cairo_move_to(cr, 6.2, 17.8);
		cairo_line_to(cr, 17.8, 6.2);
		cairo_stroke(cr);
		break;
	case JT_CURSOR_POINTER:
		jt_cursor_hand(cr, 0);
		break;
	case JT_CURSOR_GRAB:
		jt_cursor_hand(cr, 1);
		break;
	case JT_CURSOR_GRABBING:
		jt_cursor_hand(cr, 2);
		break;
	case JT_CURSOR_TEXT:
		jt_cursor_ibeam(cr, false);
		break;
	case JT_CURSOR_VERTICAL_TEXT:
		jt_cursor_ibeam(cr, true);
		break;
	case JT_CURSOR_CROSSHAIR:
		jt_cursor_crosshair(cr);
		break;
	case JT_CURSOR_CELL:
		jt_cursor_cell(cr);
		break;
	case JT_CURSOR_WAIT:
		jt_cursor_hourglass(cr);
		break;
	case JT_CURSOR_NW:
		jt_cursor_double_arrow(cr, -0.7071, -0.7071);
		break;
	case JT_CURSOR_N:
		jt_cursor_double_arrow(cr, 0.0, -1.0);
		break;
	case JT_CURSOR_NE:
		jt_cursor_double_arrow(cr, 0.7071, -0.7071);
		break;
	case JT_CURSOR_E:
		jt_cursor_double_arrow(cr, 1.0, 0.0);
		break;
	case JT_CURSOR_SE:
		jt_cursor_double_arrow(cr, 0.7071, 0.7071);
		break;
	case JT_CURSOR_S:
		jt_cursor_double_arrow(cr, 0.0, 1.0);
		break;
	case JT_CURSOR_SW:
		jt_cursor_double_arrow(cr, -0.7071, 0.7071);
		break;
	case JT_CURSOR_W:
		jt_cursor_double_arrow(cr, -1.0, 0.0);
		break;
	case JT_CURSOR_EW:
		jt_cursor_double_arrow(cr, 1.0, 0.0);
		break;
	case JT_CURSOR_NS:
		jt_cursor_double_arrow(cr, 0.0, 1.0);
		break;
	case JT_CURSOR_NESW:
		jt_cursor_double_arrow(cr, 0.7071, -0.7071);
		break;
	case JT_CURSOR_NWSE:
		jt_cursor_double_arrow(cr, 0.7071, 0.7071);
		break;
	case JT_CURSOR_ALL_SCROLL:
	case JT_CURSOR_MOVE:
		jt_cursor_allscroll(cr);
		break;
	case JT_CURSOR_ZOOM_IN:
		jt_cursor_magnifier(cr, true);
		break;
	case JT_CURSOR_ZOOM_OUT:
		jt_cursor_magnifier(cr, false);
		break;
	case JT_CURSOR_COUNT:
		break;
	}
}
static void
jt_cursor_drop_shape(enum jt_cursor_shape shape)
{
	if (jt_cursors[shape].buffer) {
		readonly_data_buffer_drop(jt_cursors[shape].buffer);
		jt_cursors[shape].buffer = NULL;
	}
	free(jt_cursors[shape].data);
	jt_cursors[shape].data = NULL;
}
static void
jt_cursor_drop_all(void)
{
	for (int i = 0; i < (int)JT_CURSOR_COUNT; i++) {
		jt_cursor_drop_shape((enum jt_cursor_shape)i);
	}
	jt_cursors_built = false;
}
static void
jt_cursor_build_shape(enum jt_cursor_shape shape)
{
	/* Draw at 4x and box-downsample: at native 24px Cairo's
	 * 1px strokes land on half pixels and turn to mush. */
	const int ss = 4;
	const int big = JT_CURSOR_SIZE * ss;
	cairo_surface_t *surface = cairo_image_surface_create(
		CAIRO_FORMAT_ARGB32, big, big);
	if (!surface ||
			cairo_surface_status(surface) !=
				CAIRO_STATUS_SUCCESS) {
		if (surface) {
			cairo_surface_destroy(surface);
		}
		return;
	}
	cairo_t *cr = cairo_create(surface);
	cairo_scale(cr, (double)ss, (double)ss);
	cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
	jt_cursor_draw(cr, shape);
	cairo_surface_flush(surface);
	int src_stride = cairo_image_surface_get_stride(surface);
	unsigned char *src = cairo_image_surface_get_data(surface);
	size_t stride = (size_t)JT_CURSOR_SIZE * 4u;
	uint8_t *data = calloc(1, stride * (size_t)JT_CURSOR_SIZE);
	if (data && src && src_stride >= big * 4) {
		for (int y = 0; y < JT_CURSOR_SIZE; y++) {
			for (int x = 0; x < JT_CURSOR_SIZE; x++) {
				uint32_t sum[4] = { 0 };
				for (int sy = 0; sy < ss; sy++) {
					const unsigned char *row = src +
						(size_t)(y * ss + sy) *
							(size_t)src_stride +
						(size_t)(x * ss) * 4u;
					for (int sx = 0; sx < ss; sx++) {
						const unsigned char *px =
							row + (size_t)sx * 4u;
						for (int c = 0; c < 4; c++) {
							sum[c] += px[c];
						}
					}
				}
				uint8_t *dst = data +
					(size_t)y * stride +
					(size_t)x * 4u;
				for (int c = 0; c < 4; c++) {
					dst[c] = (uint8_t)((sum[c] + 8u) / 16u);
				}
			}
		}
	}
	cairo_destroy(cr);
	cairo_surface_destroy(surface);
	if (!data) {
		return;
	}
	struct wlr_readonly_data_buffer *buffer =
		readonly_data_buffer_create(DRM_FORMAT_ARGB8888,
			stride, JT_CURSOR_SIZE, JT_CURSOR_SIZE, data);
	if (!buffer) {
		free(data);
		return;
	}
	jt_cursors[shape].buffer = buffer;
	jt_cursors[shape].data = data;
	jt_cursor_hotspot(shape, &jt_cursors[shape].hotspot_x,
		&jt_cursors[shape].hotspot_y);
}
static void
jt_cursor_build_all(void)
{
	jt_cursor_drop_all();
	for (int i = 0; i < (int)JT_CURSOR_COUNT; i++) {
		jt_cursor_build_shape((enum jt_cursor_shape)i);
	}
	jt_cursors_built = jt_cursors[JT_CURSOR_ARROW].buffer != NULL;
}
/* Return true if the shape has an image.  The art is static, so a shape is
 * drawn once and then reused for the life of the compositor. */
static bool
jt_cursor_ensure(enum jt_cursor_shape shape)
{
	if (shape < 0 || shape >= JT_CURSOR_COUNT) {
		return false;
	}
	if (!jt_cursors[shape].buffer) {
		jt_cursor_build_shape(shape);
	}
	return jt_cursors[shape].buffer != NULL;
}
static void
jt_cursor_apply(struct seat *seat)
{
	if (!seat || !seat->cursor || !jt_cursors_built) {
		return;
	}
	int shape = (int)seat->jt_cursor_shape;
	if (shape < 0 || shape >= (int)JT_CURSOR_COUNT
			|| !jt_cursor_ensure((enum jt_cursor_shape)shape)) {
		shape = (int)JT_CURSOR_ARROW;
		if (!jt_cursor_ensure((enum jt_cursor_shape)shape)) {
			return;
		}
	}
	wlr_cursor_set_buffer(seat->cursor,
		&jt_cursors[shape].buffer->base,
		jt_cursors[shape].hotspot_x, jt_cursors[shape].hotspot_y, 1.0f);
}
static void
jt_cursor_xwayland_apply(void)
{
#if HAVE_XWAYLAND
	if (!server.xwayland || !jt_cursors_built ||
			!jt_cursor_ensure(JT_CURSOR_ARROW)) {
		return;
	}
	wlr_xwayland_set_cursor(server.xwayland,
		&jt_cursors[JT_CURSOR_ARROW].buffer->base,
		jt_cursors[JT_CURSOR_ARROW].hotspot_x,
		jt_cursors[JT_CURSOR_ARROW].hotspot_y);
#endif
}
static void
jtlabwc_cursor_refresh(void)
{
	if (!jt_cursors_built) {
		return;
	}
	/* The cursor art does not follow the accent, so the cached images
	 * stay valid; just make sure the seat and XWayland show them. */
	if (server.seat.cursor && server.seat.cursor_visible &&
			!server.seat.jt_client_cursor) {
		jt_cursor_apply(&server.seat);
	}
	jt_cursor_xwayland_apply();
}
static enum jt_cursor_shape
jt_cursor_from_lab(enum lab_cursors cursor)
{
	/* Indexed by lab_cursors; anything without a resize meaning (client,
	 * default, unknown values) falls back to the arrow. */
	static const enum jt_cursor_shape shapes[LAB_CURSOR_COUNT] = {
		[LAB_CURSOR_GRAB] = JT_CURSOR_GRABBING,
		[LAB_CURSOR_RESIZE_NW] = JT_CURSOR_NW,
		[LAB_CURSOR_RESIZE_N] = JT_CURSOR_N,
		[LAB_CURSOR_RESIZE_NE] = JT_CURSOR_NE,
		[LAB_CURSOR_RESIZE_E] = JT_CURSOR_E,
		[LAB_CURSOR_RESIZE_SE] = JT_CURSOR_SE,
		[LAB_CURSOR_RESIZE_S] = JT_CURSOR_S,
		[LAB_CURSOR_RESIZE_SW] = JT_CURSOR_SW,
		[LAB_CURSOR_RESIZE_W] = JT_CURSOR_W,
	};
	if ((unsigned)cursor >= LAB_CURSOR_COUNT) {
		return JT_CURSOR_ARROW;
	}
	return shapes[cursor];
}
static enum jt_cursor_shape
jt_cursor_from_wp_shape(enum wp_cursor_shape_device_v1_shape shape)
{
	/* Indexed by wp_cursor_shape_device_v1_shape; unlisted shapes fall
	 * back to the arrow.  Values are part of the protocol, so they are
	 * stable. */
	static const enum jt_cursor_shape shapes[] = {
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_CONTEXT_MENU] =
			JT_CURSOR_CONTEXT_MENU,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_HELP] = JT_CURSOR_HELP,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_POINTER] = JT_CURSOR_POINTER,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_PROGRESS] = JT_CURSOR_PROGRESS,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_WAIT] = JT_CURSOR_WAIT,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_CELL] = JT_CURSOR_CELL,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_CROSSHAIR] =
			JT_CURSOR_CROSSHAIR,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_TEXT] = JT_CURSOR_TEXT,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_VERTICAL_TEXT] =
			JT_CURSOR_VERTICAL_TEXT,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ALIAS] = JT_CURSOR_ALIAS,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_COPY] = JT_CURSOR_COPY,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_MOVE] = JT_CURSOR_MOVE,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NO_DROP] = JT_CURSOR_NO_DROP,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NOT_ALLOWED] =
			JT_CURSOR_NOT_ALLOWED,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_GRAB] = JT_CURSOR_GRAB,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_GRABBING] = JT_CURSOR_GRABBING,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_E_RESIZE] = JT_CURSOR_E,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_N_RESIZE] = JT_CURSOR_N,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NE_RESIZE] = JT_CURSOR_NE,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NW_RESIZE] = JT_CURSOR_NW,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_S_RESIZE] = JT_CURSOR_S,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_SE_RESIZE] = JT_CURSOR_SE,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_SW_RESIZE] = JT_CURSOR_SW,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_W_RESIZE] = JT_CURSOR_W,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_EW_RESIZE] = JT_CURSOR_EW,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_COL_RESIZE] = JT_CURSOR_EW,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NS_RESIZE] = JT_CURSOR_NS,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ROW_RESIZE] = JT_CURSOR_NS,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NESW_RESIZE] = JT_CURSOR_NESW,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NWSE_RESIZE] = JT_CURSOR_NWSE,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ALL_SCROLL] =
			JT_CURSOR_ALL_SCROLL,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ALL_RESIZE] =
			JT_CURSOR_ALL_SCROLL,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ZOOM_IN] = JT_CURSOR_ZOOM_IN,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ZOOM_OUT] = JT_CURSOR_ZOOM_OUT,
		[WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DND_ASK] = JT_CURSOR_HELP,
	};
	if ((unsigned)shape >= ARRAY_SIZE(shapes)) {
		return JT_CURSOR_ARROW;
	}
	return shapes[shape];
}
enum lab_cursors
cursor_get_from_edge(enum lab_edge resize_edges)
{
	switch (resize_edges) {
	case LAB_EDGES_TOP_LEFT:
		return LAB_CURSOR_RESIZE_NW;
	case LAB_EDGE_TOP:
		return LAB_CURSOR_RESIZE_N;
	case LAB_EDGES_TOP_RIGHT:
		return LAB_CURSOR_RESIZE_NE;
	case LAB_EDGE_RIGHT:
		return LAB_CURSOR_RESIZE_E;
	case LAB_EDGES_BOTTOM_RIGHT:
		return LAB_CURSOR_RESIZE_SE;
	case LAB_EDGE_BOTTOM:
		return LAB_CURSOR_RESIZE_S;
	case LAB_EDGES_BOTTOM_LEFT:
		return LAB_CURSOR_RESIZE_SW;
	case LAB_EDGE_LEFT:
		return LAB_CURSOR_RESIZE_W;
	default:
		return LAB_CURSOR_DEFAULT;
	}
}
static enum lab_cursors
LABWC_src_input_cursor_c_cursor_get_from_ssd(enum lab_node_type view_area)
{
	enum lab_edge resize_edges = node_type_to_edges(view_area);
	return cursor_get_from_edge(resize_edges);
}
static struct wlr_surface *
LABWC_src_input_cursor_c_get_toplevel(struct wlr_surface *surface)
{
	while (surface) {
		struct wlr_xdg_surface *xdg_surface =
			wlr_xdg_surface_try_from_wlr_surface(surface);
		if (!xdg_surface) {
			break;
		}
		switch (xdg_surface->role) {
		case WLR_XDG_SURFACE_ROLE_NONE:
			return NULL;
		case WLR_XDG_SURFACE_ROLE_TOPLEVEL:
			return surface;
		case WLR_XDG_SURFACE_ROLE_POPUP:
			surface = xdg_surface->popup->parent;
			continue;
		}
	}
	if (surface && wlr_layer_surface_v1_try_from_wlr_surface(surface)) {
		return surface;
	}
	return NULL;
}
static void
LABWC_src_input_cursor_c_handle_request_set_cursor(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, request_set_cursor);
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH) {
		return;
	}
	if (!seat->cursor_visible) {
		return;
	}
	struct wlr_seat_pointer_request_set_cursor_event *event = data;
	struct wlr_seat_client *focused_client =
		seat->wlr_seat->pointer_state.focused_client;
	if (focused_client == event->seat_client) {
		/* Apps may send their own cursor again (a wl_pointer
		 * surface, or the matching built-in shape for
		 * wp_cursor_shape_v1 clients).  jt_client_cursor stops
		 * accent rebuilds from stomping on it. */
		seat->jt_client_cursor = true;
		wlr_cursor_set_surface(seat->cursor, event->surface,
			event->hotspot_x, event->hotspot_y);
	}
}
static void
LABWC_src_input_cursor_c_handle_request_set_shape(struct wl_listener *listener, void *data)
{
	struct wlr_cursor_shape_manager_v1_request_set_shape_event *event = data;
	struct seat *seat = wl_container_of(listener, seat, request_set_shape);
	struct wlr_seat_client *focused_client = seat->wlr_seat->pointer_state.focused_client;
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH) {
		return;
	}
	if (!seat->cursor_visible) {
		return;
	}
	if (event->seat_client != focused_client) {
		return;
	}
	seat->jt_client_cursor = false;
	seat->jt_cursor_shape = jt_cursor_from_wp_shape(event->shape);
	jt_cursor_apply(seat);
}
static void
LABWC_src_input_cursor_c_handle_request_set_selection(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(
		listener, seat, request_set_selection);
	struct wlr_seat_request_set_selection_event *event = data;
	wlr_seat_set_selection(seat->wlr_seat, event->source,
		event->serial);
}
static void
LABWC_src_input_cursor_c_handle_request_set_primary_selection(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(
		listener, seat, request_set_primary_selection);
	struct wlr_seat_request_set_primary_selection_event *event = data;
	wlr_seat_set_primary_selection(seat->wlr_seat, event->source,
		event->serial);
}
static void
LABWC_src_input_cursor_c_process_cursor_move(uint32_t time)
{
	struct view *view = server.grabbed_view;
	int x = (int)(server.grab_box.x
		+ (server.seat.cursor->x - server.grab_x));
	int y = (int)(server.grab_box.y
		+ (server.seat.cursor->y - server.grab_y));
	bool needs_untile = resistance_unsnap_apply(view, &x, &y);
	if (needs_untile) {
		struct wlr_box new_geo = {
			.width = view->natural_geometry.width,
			.height = view->natural_geometry.height,
		};
		interactive_anchor_to_cursor(&new_geo);
		view_set_maximized(view, false);
		view_set_untiled(view);
		view_move_resize(view, new_geo);
		x = new_geo.x;
		y = new_geo.y;
	}
	view_move(view, x, y);
	overlay_update(&server.seat);
}
static void
LABWC_src_input_cursor_c_process_cursor_resize(uint32_t time)
{
	static uint32_t last_resize_time = 0;
	static struct view *last_resize_view = NULL;
	assert(server.grabbed_view);
	if (server.grabbed_view == last_resize_view) {
		int32_t refresh = 0;
		if (output_is_usable(last_resize_view->output)) {
			refresh = last_resize_view->output->wlr_output->refresh;
		}
		if (refresh <= 0) {
			refresh = 250000;
		}
		if (time - last_resize_time < 1000000 / (uint32_t)refresh) {
			return;
		}
	}
	last_resize_time = time;
	last_resize_view = server.grabbed_view;
	double dx = server.seat.cursor->x - server.grab_x;
	double dy = server.seat.cursor->y - server.grab_y;
	struct view *view = server.grabbed_view;
	struct wlr_box new_view_geo = server.grab_box;
	if (server.resize_edges & LAB_EDGE_TOP) {
		new_view_geo.y = (int)(server.grab_box.y + dy);
		new_view_geo.height = (int)(server.grab_box.height - dy);
	} else if (server.resize_edges & LAB_EDGE_BOTTOM) {
		new_view_geo.height = (int)(server.grab_box.height + dy);
	}
	if (server.resize_edges & LAB_EDGE_LEFT) {
		new_view_geo.x = (int)(server.grab_box.x + dx);
		new_view_geo.width = (int)(server.grab_box.width - dx);
	} else if (server.resize_edges & LAB_EDGE_RIGHT) {
		new_view_geo.width = (int)(server.grab_box.width + dx);
	}
	view_adjust_size(view, &new_view_geo.width, &new_view_geo.height);
	if (server.resize_edges & LAB_EDGE_TOP) {
		new_view_geo.y = server.grab_box.y +
			server.grab_box.height - new_view_geo.height;
	}
	if (server.resize_edges & LAB_EDGE_LEFT) {
		new_view_geo.x = server.grab_box.x +
			server.grab_box.width - new_view_geo.width;
	}
	if (rc.resize_draw_contents) {
		view_move_resize(view, new_view_geo);
	} else {
		resize_outlines_update(view, new_view_geo);
	}
}
void
cursor_set(struct seat *seat, enum lab_cursors cursor)
{
	assert(cursor > LAB_CURSOR_CLIENT && cursor < LAB_CURSOR_COUNT);
	if (seat->server_cursor == cursor && !seat->jt_client_cursor) {
		return;
	}
	seat->server_cursor = cursor;
	seat->jt_client_cursor = false;
	seat->jt_cursor_shape = jt_cursor_from_lab(cursor);
	if (seat->cursor_visible) {
		jt_cursor_apply(seat);
	}
}
void
cursor_set_visible(struct seat *seat, bool visible)
{
	if (seat->cursor_visible == visible) {
		return;
	}
	seat->cursor_visible = visible;
	cursor_update_image(seat);
}
void
cursor_update_image(struct seat *seat)
{
	if (!seat->cursor_visible) {
		wlr_cursor_unset_image(seat->cursor);
		return;
	}
	if (seat->jt_client_cursor) {
		/* The client surface was cleared by hiding the cursor;
		 * fall back to our arrow and let the client re-request
		 * its cursor by re-entering. */
		seat->jt_client_cursor = false;
		seat->server_cursor = LAB_CURSOR_DEFAULT;
		seat->jt_cursor_shape = JT_CURSOR_ARROW;
		jt_cursor_apply(seat);
		wlr_seat_pointer_clear_focus(seat->wlr_seat);
		cursor_update_focus();
		return;
	}
	jt_cursor_apply(seat);
}
static void
LABWC_src_input_cursor_c_clear_cursor_context(struct cursor_context_saved *saved_ctx)
{
	if (saved_ctx->node_destroy.notify) {
		wl_list_remove(&saved_ctx->node_destroy.link);
	}
	if (saved_ctx->surface_destroy.notify) {
		wl_list_remove(&saved_ctx->surface_destroy.link);
	}
	if (saved_ctx->view_destroy.notify) {
		wl_list_remove(&saved_ctx->view_destroy.link);
	}
	*saved_ctx = (struct cursor_context_saved) {0};
}
static void
LABWC_src_input_cursor_c_handle_ctx_node_destroy(struct wl_listener *listener, void *data)
{
	struct cursor_context_saved *saved_ctx =
		wl_container_of(listener, saved_ctx, node_destroy);
	LABWC_src_input_cursor_c_clear_cursor_context(saved_ctx);
}
static void
LABWC_src_input_cursor_c_handle_ctx_surface_destroy(struct wl_listener *listener, void *data)
{
	struct cursor_context_saved *saved_ctx =
		wl_container_of(listener, saved_ctx, surface_destroy);
	LABWC_src_input_cursor_c_clear_cursor_context(saved_ctx);
}
static void
LABWC_src_input_cursor_c_handle_ctx_view_destroy(struct wl_listener *listener, void *data)
{
	struct cursor_context_saved *saved_ctx =
		wl_container_of(listener, saved_ctx, view_destroy);
	LABWC_src_input_cursor_c_clear_cursor_context(saved_ctx);
}
void
cursor_context_save(struct cursor_context_saved *saved_ctx,
		const struct cursor_context *ctx)
{
	assert(saved_ctx);
	LABWC_src_input_cursor_c_clear_cursor_context(saved_ctx);
	if (!ctx) {
		return;
	}
	saved_ctx->ctx = *ctx;
	if (ctx->node) {
		saved_ctx->node_destroy.notify = LABWC_src_input_cursor_c_handle_ctx_node_destroy;
		wl_signal_add(&ctx->node->events.destroy, &saved_ctx->node_destroy);
	}
	if (ctx->surface) {
		saved_ctx->surface_destroy.notify = LABWC_src_input_cursor_c_handle_ctx_surface_destroy;
		wl_signal_add(&ctx->surface->events.destroy, &saved_ctx->surface_destroy);
	}
	if (ctx->view) {
		saved_ctx->view_destroy.notify = LABWC_src_input_cursor_c_handle_ctx_view_destroy;
		wl_signal_add(&ctx->view->events.destroy, &saved_ctx->view_destroy);
	}
}
static bool
LABWC_src_input_cursor_c_update_pressed_surface(struct seat *seat, const struct cursor_context *ctx)
{
	if (!wlr_seat_pointer_has_grab(seat->wlr_seat)) {
		return false;
	}
	if (seat->pressed.ctx.surface && ctx->surface != seat->pressed.ctx.surface) {
		struct wlr_surface *toplevel = LABWC_src_input_cursor_c_get_toplevel(ctx->surface);
		if (toplevel && toplevel == LABWC_src_input_cursor_c_get_toplevel(seat->pressed.ctx.surface)) {
			cursor_context_save(&seat->pressed, ctx);
			return true;
		}
	}
	return false;
}
static void
LABWC_src_input_cursor_c_cursor_update_common(const struct cursor_context *ctx,
		struct cursor_context *notified_ctx)
{
	struct seat *seat = &server.seat;
	struct wlr_seat *wlr_seat = seat->wlr_seat;
	ssd_update_hovered_button(ctx->node);
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH) {
		return;
	}
	if (seat->pressed.ctx.surface && ctx->surface != seat->pressed.ctx.surface
			&& !LABWC_src_input_cursor_c_update_pressed_surface(seat, ctx)
			&& !seat->drag.active) {
		if (notified_ctx) {
			int lx, ly;
			wlr_scene_node_coords(seat->pressed.ctx.node, &lx, &ly);
			*notified_ctx = seat->pressed.ctx;
			notified_ctx->sx = server.seat.cursor->x - lx;
			notified_ctx->sy = server.seat.cursor->y - ly;
		}
		return;
	}
	if (notified_ctx) {
		*notified_ctx = *ctx;
	}
	if (ctx->surface) {
		if (wlr_seat->pointer_state.focused_surface != ctx->surface) {
			/* New surface: forget the previous surface's
			 * requested shape and show our arrow.  Clients
			 * that send their own cursor re-request it
			 * (by surface or by shape) right after entering
			 * and override this; clients that send none
			 * (e.g. JTLab) keep our arrow instead of the
			 * previous client's cursor. */
			seat->jt_client_cursor = false;
			seat->jt_cursor_shape = JT_CURSOR_ARROW;
			if (seat->cursor_visible) {
				jt_cursor_apply(seat);
			}
		}
		wlr_seat_pointer_notify_enter(wlr_seat, ctx->surface,
			ctx->sx, ctx->sy);
		seat->server_cursor = LAB_CURSOR_CLIENT;
	} else {
		wlr_seat_pointer_notify_clear_focus(wlr_seat);
		if (!seat->drag.active) {
			enum lab_cursors cursor = LABWC_src_input_cursor_c_cursor_get_from_ssd(ctx->type);
			cursor_set(seat, cursor);
		}
	}
}
enum lab_edge
cursor_get_resize_edges(struct wlr_cursor *cursor, const struct cursor_context *ctx)
{
	enum lab_edge resize_edges = node_type_to_edges(ctx->type);
	if (ctx->view && !resize_edges) {
		struct wlr_box box = ctx->view->current;
		resize_edges |=
			(int)cursor->x < box.x + box.width / 2 ?
				LAB_EDGE_LEFT : LAB_EDGE_RIGHT;
		resize_edges |=
			(int)cursor->y < box.y + box.height / 2 ?
				LAB_EDGE_TOP : LAB_EDGE_BOTTOM;
	}
	return resize_edges;
}
bool
cursor_process_motion(uint32_t time, double *sx, double *sy)
{
	if (server.input_mode == LAB_INPUT_STATE_MOVE) {
		LABWC_src_input_cursor_c_process_cursor_move(time);
		return false;
	} else if (server.input_mode == LAB_INPUT_STATE_RESIZE) {
		LABWC_src_input_cursor_c_process_cursor_resize(time);
		return false;
	}
	struct cursor_context ctx = get_cursor_context();
	struct seat *seat = &server.seat;
	if (ctx.type == LAB_NODE_MENUITEM) {
		menu_process_cursor_motion(ctx.node);
		cursor_set(&server.seat, LAB_CURSOR_DEFAULT);
		return false;
	}
	if (seat->drag.active) {
		wlr_scene_node_raise_to_top(&seat->drag.icons->node);
		wlr_scene_node_set_position(&seat->drag.icons->node,
			(int)seat->cursor->x, (int)seat->cursor->y);
	}
	struct mousebind *mousebind;
	wl_list_for_each(mousebind, &rc.mousebinds, link) {
		if (mousebind->mouse_event == MOUSE_ACTION_DRAG
				&& mousebind->pressed_in_context) {
			mousebind->pressed_in_context = false;
			actions_run(seat->pressed.ctx.view,
				&mousebind->actions, &seat->pressed.ctx);
		}
	}
	struct cursor_context notified_ctx = {0};
	LABWC_src_input_cursor_c_cursor_update_common(&ctx, &notified_ctx);
	*sx = notified_ctx.sx;
	*sy = notified_ctx.sy;
	return notified_ctx.surface;
}
static void
LABWC_src_input_cursor_c__cursor_update_focus(void)
{
	struct cursor_context ctx = get_cursor_context();
	LABWC_src_input_cursor_c_cursor_update_common(&ctx, NULL);
}
void
cursor_update_focus(void)
{
	static bool updating_focus = false;
	if (!updating_focus) {
		updating_focus = true;
		LABWC_src_input_cursor_c__cursor_update_focus();
		updating_focus = false;
	}
}

static void
LABWC_src_input_cursor_c_handle_constraint_commit(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, constraint_commit);
	struct wlr_pointer_constraint_v1 *constraint = seat->current_constraint;
	(void)constraint;
	assert(constraint);
}
static void
LABWC_src_input_cursor_c_handle_constraint_destroy(struct wl_listener *listener, void *data)
{
	struct LABWC_src_input_cursor_c_constraint *constraint = wl_container_of(listener, constraint,
		destroy);
	struct wlr_pointer_constraint_v1 *wlr_constraint = constraint->constraint;
	struct seat *seat = constraint->seat;
	wl_list_remove(&constraint->destroy.link);
	if (seat->current_constraint == wlr_constraint) {
		if (seat->constraint_commit.link.next) {
			wl_list_remove(&seat->constraint_commit.link);
		}
		wl_list_init(&seat->constraint_commit.link);
		seat->current_constraint = NULL;
	}
	free(constraint);
}
void
create_constraint(struct wl_listener *listener, void *data)
{
	struct wlr_pointer_constraint_v1 *wlr_constraint = data;
	struct LABWC_src_input_cursor_c_constraint *constraint = znew(*constraint);
	constraint->constraint = wlr_constraint;
	constraint->seat = &server.seat;
	constraint->destroy.notify = LABWC_src_input_cursor_c_handle_constraint_destroy;
	wl_signal_add(&wlr_constraint->events.destroy, &constraint->destroy);
	struct view *view = server.active_view;
	if (view && view->surface == wlr_constraint->surface) {
		constrain_cursor(wlr_constraint);
	}
}
void
constrain_cursor(struct wlr_pointer_constraint_v1
		*constraint)
{
	struct seat *seat = &server.seat;
	if (seat->current_constraint == constraint) {
		return;
	}
	wl_list_remove(&seat->constraint_commit.link);
	if (seat->current_constraint) {
		wlr_pointer_constraint_v1_send_deactivated(seat->current_constraint);
	}
	seat->current_constraint = constraint;
	if (!constraint) {
		wl_list_init(&seat->constraint_commit.link);
		return;
	}
	wlr_pointer_constraint_v1_send_activated(constraint);
	seat->constraint_commit.notify = LABWC_src_input_cursor_c_handle_constraint_commit;
	wl_signal_add(&constraint->surface->events.commit,
		&seat->constraint_commit);
}
static void
LABWC_src_input_cursor_c_apply_constraint(struct seat *seat, struct wlr_pointer *pointer, double *x, double *y)
{
	if (!server.active_view) {
		return;
	}
	if (!seat->current_constraint
			|| pointer->base.type != WLR_INPUT_DEVICE_POINTER
			|| seat->current_constraint->type
				!= WLR_POINTER_CONSTRAINT_V1_CONFINED) {
		return;
	}
	double sx = seat->cursor->x;
	double sy = seat->cursor->y;
	sx -= server.active_view->current.x;
	sy -= server.active_view->current.y;
	double sx_confined, sy_confined;
	if (!wlr_region_confine(&seat->current_constraint->region, sx, sy,
			sx + *x, sy + *y, &sx_confined, &sy_confined)) {
		return;
	}
	*x = sx_confined - sx;
	*y = sy_confined - sy;
}
static bool
LABWC_src_input_cursor_c_cursor_locked(struct seat *seat, struct wlr_pointer *pointer)
{
	return seat->current_constraint
		&& pointer->base.type == WLR_INPUT_DEVICE_POINTER
		&& seat->current_constraint->type == WLR_POINTER_CONSTRAINT_V1_LOCKED
		&& seat->current_constraint->surface
			== seat->wlr_seat->pointer_state.focused_surface;
}
static void
LABWC_src_input_cursor_c_preprocess_cursor_motion(struct seat *seat, struct wlr_pointer *pointer,
		uint32_t time_msec, double dx, double dy)
{
	if (LABWC_src_input_cursor_c_cursor_locked(seat, pointer)) {
		return;
	}
	LABWC_src_input_cursor_c_apply_constraint(seat, pointer, &dx, &dy);
	wlr_cursor_move(seat->cursor, &pointer->base, dx, dy);
	double sx, sy;
	bool notify = cursor_process_motion(time_msec, &sx, &sy);
	if (notify) {
		wlr_seat_pointer_notify_motion(seat->wlr_seat, time_msec, sx, sy);
	}
}
static void
LABWC_src_input_cursor_c_handle_motion(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, on_cursor.motion);
	struct wlr_pointer_motion_event *event = data;
	cursor_set_visible(seat,   true);
	wlr_relative_pointer_manager_v1_send_relative_motion(
		server.relative_pointer_manager,
		seat->wlr_seat, (uint64_t)event->time_msec * 1000,
		event->delta_x, event->delta_y, event->unaccel_dx,
		event->unaccel_dy);
	LABWC_src_input_cursor_c_preprocess_cursor_motion(seat, event->pointer,
		event->time_msec, event->delta_x, event->delta_y);
}
static void
LABWC_src_input_cursor_c_handle_motion_absolute(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, on_cursor.motion_absolute);
	struct wlr_pointer_motion_absolute_event *event = data;
	cursor_set_visible(seat,   true);
	double lx, ly;
	wlr_cursor_absolute_to_layout_coords(seat->cursor,
		&event->pointer->base, event->x, event->y, &lx, &ly);
	double dx = lx - seat->cursor->x;
	double dy = ly - seat->cursor->y;
	LABWC_src_input_cursor_c_preprocess_cursor_motion(seat, event->pointer,
		event->time_msec, dx, dy);
}
static void
LABWC_src_input_cursor_c_process_release_mousebinding(struct cursor_context *ctx, uint32_t button)
{
	struct mousebind *mousebind;
	uint32_t modifiers = keyboard_get_all_modifiers(&server.seat);
	wl_list_for_each(mousebind, &rc.mousebinds, link) {
		if (node_type_contains(mousebind->context, ctx->type)
				&& mousebind->button == button
				&& modifiers == mousebind->modifiers) {
			switch (mousebind->mouse_event) {
			case MOUSE_ACTION_RELEASE:
				break;
			case MOUSE_ACTION_CLICK:
				if (mousebind->pressed_in_context) {
					break;
				}
				continue;
			default:
				continue;
			}
			actions_run(ctx->view, &mousebind->actions, ctx);
		}
	}
}
static bool
LABWC_src_input_cursor_c_is_double_click(long double_click_speed, uint32_t button,
		struct cursor_context *ctx)
{
	static enum lab_node_type last_type;
	static uint32_t last_button;
	static struct view *last_view;
	static struct timespec last_click;
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	long ms = (long)(((now.tv_sec - last_click.tv_sec) * 1000000000LL
		+ (now.tv_nsec - last_click.tv_nsec)) / 1000000);
	last_click = now;
	if (last_button != button || last_view != ctx->view
			|| last_type != ctx->type) {
		last_button = button;
		last_view = ctx->view;
		last_type = ctx->type;
		return false;
	}
	if (ms < double_click_speed && ms >= 0) {
		last_button = 0;
		last_view = NULL;
		last_type = LAB_NODE_NONE;
		return true;
	}
	return false;
}
static bool
LABWC_src_input_cursor_c_process_press_mousebinding(struct cursor_context *ctx,
		uint32_t button)
{
	struct mousebind *mousebind;
	bool double_click = LABWC_src_input_cursor_c_is_double_click(rc.doubleclick_time, button, ctx);
	bool consumed_by_frame_context = false;
	uint32_t modifiers = keyboard_get_all_modifiers(&server.seat);
	wl_list_for_each(mousebind, &rc.mousebinds, link) {
		if (node_type_contains(mousebind->context, ctx->type)
				&& mousebind->button == button
				&& modifiers == mousebind->modifiers) {
			switch (mousebind->mouse_event) {
			case MOUSE_ACTION_DRAG:
			case MOUSE_ACTION_CLICK:
				if (!double_click) {
					consumed_by_frame_context |=
						mousebind->context == LAB_NODE_FRAME;
					consumed_by_frame_context |=
						mousebind->context == LAB_NODE_ALL;
					mousebind->pressed_in_context = true;
				}
				continue;
			case MOUSE_ACTION_DOUBLECLICK:
				if (!double_click) {
					continue;
				}
				break;
			case MOUSE_ACTION_PRESS:
				break;
			default:
				continue;
			}
			consumed_by_frame_context |= mousebind->context == LAB_NODE_FRAME;
			consumed_by_frame_context |= mousebind->context == LAB_NODE_ALL;
			actions_run(ctx->view, &mousebind->actions, ctx);
		}
	}
	return consumed_by_frame_context;
}
static struct wlr_layer_surface_v1 *
LABWC_src_input_cursor_c_get_root_layer(struct wlr_surface *wlr_surface)
{
	assert(wlr_surface);
	struct wlr_subsurface *subsurface =
		wlr_subsurface_try_from_wlr_surface(wlr_surface);
	if (subsurface) {
		if (subsurface->parent) {
			return LABWC_src_input_cursor_c_get_root_layer(subsurface->parent);
		} else {
			return NULL;
		}
	} else {
		return wlr_layer_surface_v1_try_from_wlr_surface(wlr_surface);
	}
}
static uint32_t LABWC_src_input_cursor_c_press_msec;
bool
cursor_process_button_press(struct seat *seat, uint32_t button, uint32_t time_msec)
{
	struct cursor_context ctx = get_cursor_context();
	LABWC_src_input_cursor_c_press_msec = time_msec;
	if (ctx.view || ctx.surface) {
		cursor_context_save(&seat->pressed, &ctx);
		interactive_set_grab_context(&ctx);
	}
	if (server.input_mode == LAB_INPUT_STATE_MENU) {
		LABWC_src_input_cursor_c_press_msec = 0;
		lab_set_add(&seat->bound_buttons, button);
		return false;
	}
	if (ctx.type == LAB_NODE_LAYER_SURFACE) {
		struct wlr_layer_surface_v1 *layer = LABWC_src_input_cursor_c_get_root_layer(ctx.surface);
		if (layer && layer->current.keyboard_interactive) {
			layer_try_set_focus(seat, layer);
		}
#if HAVE_XWAYLAND
	} else if (ctx.type == LAB_NODE_UNMANAGED) {
		desktop_focus_view_or_surface(seat, NULL, ctx.surface,
			  false);
#endif
	}
	if (ctx.type != LAB_NODE_CLIENT && ctx.type != LAB_NODE_LAYER_SURFACE
			&& wlr_seat_pointer_has_grab(seat->wlr_seat)) {
		wlr_seat_pointer_end_grab(seat->wlr_seat);
		lab_set_add(&seat->bound_buttons, button);
		return false;
	}
	bool consumed_by_frame_context =
		LABWC_src_input_cursor_c_process_press_mousebinding(&ctx, button);
	if (ctx.surface && !consumed_by_frame_context) {
		return true;
	}
	lab_set_add(&seat->bound_buttons, button);
	return false;
}
bool
cursor_process_button_release(struct seat *seat, uint32_t button,
		uint32_t time_msec)
{
	struct cursor_context ctx = get_cursor_context();
	struct wlr_surface *pressed_surface = seat->pressed.ctx.surface;
	const bool notify = !lab_set_contains(&seat->bound_buttons, button);
	cursor_context_save(&seat->pressed, NULL);
	if (server.input_mode == LAB_INPUT_STATE_MENU) {
		/* Only left click drives menus.  Right/middle buttons inside a
		 * popup are inert: no activation, no submenu change, no close. */
		if (button != BTN_LEFT) {
			return notify;
		}
		if (time_msec - LABWC_src_input_cursor_c_press_msec > rc.menu_ignore_button_release_period) {
			if (ctx.type == LAB_NODE_MENUITEM) {
				if (!menu_call_selected_actions()) {
					menu_submenu_open_selected();
				}
			} else {
				menu_close();
				cursor_update_focus();
			}
		}
		return notify;
	}
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH) {
		return notify;
	}
	if (pressed_surface && ctx.surface != pressed_surface) {
		return notify;
	}
	LABWC_src_input_cursor_c_process_release_mousebinding(&ctx, button);
	return notify;
}
bool
cursor_finish_button_release(struct seat *seat, uint32_t button)
{
	struct mousebind *mousebind;
	wl_list_for_each(mousebind, &rc.mousebinds, link) {
		if (mousebind->button == button) {
			mousebind->pressed_in_context = false;
		}
	}
	lab_set_remove(&seat->bound_buttons, button);
	if (server.input_mode == LAB_INPUT_STATE_MOVE
			|| server.input_mode == LAB_INPUT_STATE_RESIZE) {
		if (resize_outlines_enabled(server.grabbed_view)) {
			resize_outlines_finish(server.grabbed_view);
		}
		interactive_finish(server.grabbed_view);
		return true;
	} else if (server.grabbed_view) {
		interactive_cancel(server.grabbed_view);
	}
	return false;
}
static void
LABWC_src_input_cursor_c_handle_button(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, on_cursor.button);
	struct wlr_pointer_button_event *event = data;
	cursor_set_visible(seat,   true);
	bool notify;
	switch (event->state) {
	case WL_POINTER_BUTTON_STATE_PRESSED:
		notify = cursor_process_button_press(seat, event->button,
			event->time_msec);
		if (notify) {
			wlr_seat_pointer_notify_button(seat->wlr_seat, event->time_msec,
				event->button, event->state);
		}
		break;
	case WL_POINTER_BUTTON_STATE_RELEASED:
		notify = cursor_process_button_release(seat, event->button,
			event->time_msec);
		if (notify) {
			wlr_seat_pointer_notify_button(seat->wlr_seat, event->time_msec,
				event->button, event->state);
		}
		cursor_finish_button_release(seat, event->button);
		break;
	}
}
struct LABWC_src_input_cursor_c_scroll_info {
	int direction;
	bool run_action;
};
static struct LABWC_src_input_cursor_c_scroll_info
LABWC_src_input_cursor_c_compare_delta(double delta, double delta_discrete, struct accumulated_scroll *accum)
{
	struct LABWC_src_input_cursor_c_scroll_info info = {0};
	if (delta_discrete) {
		info.direction = delta_discrete > 0 ? 1 : -1;
		accum->delta_discrete += delta_discrete;
		if (fabs(accum->delta_discrete) >= 120.0) {
			accum->delta_discrete = fmod(accum->delta_discrete, 120.0);
			info.run_action = true;
		}
	} else {
		if (delta == 0) {
			accum->delta = 0;
			return info;
		}
		info.direction = delta > 0 ? 1 : -1;
		accum->delta += delta;
		if (fabs(accum->delta) >= 10.0) {
			accum->delta = fmod(accum->delta, 10.0);
			info.run_action = true;
		}
	}
	return info;
}
static bool
LABWC_src_input_cursor_c_process_cursor_axis(enum wl_pointer_axis orientation,
		double delta, double delta_discrete)
{
	struct cursor_context ctx = get_cursor_context();
	enum direction direction = LAB_DIRECTION_INVALID;
	struct LABWC_src_input_cursor_c_scroll_info info = LABWC_src_input_cursor_c_compare_delta(delta, delta_discrete,
		&server.seat.accumulated_scrolls[orientation]);
	if (orientation == WL_POINTER_AXIS_HORIZONTAL_SCROLL) {
		if (info.direction < 0) {
			direction = LAB_DIRECTION_LEFT;
		} else if (info.direction > 0) {
			direction = LAB_DIRECTION_RIGHT;
		}
	} else if (orientation == WL_POINTER_AXIS_VERTICAL_SCROLL) {
		if (info.direction < 0) {
			direction = LAB_DIRECTION_UP;
		} else if (info.direction > 0) {
			direction = LAB_DIRECTION_DOWN;
		}
	} else {
	}
	bool consumed = false;
	if (direction != LAB_DIRECTION_INVALID) {
		/* Only a scroll that crossed a step threshold can match a
		 * mousebind; partial touchpad deltas should not walk the
		 * input devices just to read modifiers. */
		uint32_t modifiers = keyboard_get_all_modifiers(&server.seat);
		struct mousebind *mousebind;
		wl_list_for_each(mousebind, &rc.mousebinds, link) {
			if (node_type_contains(mousebind->context, ctx.type)
					&& mousebind->direction == direction
					&& modifiers == mousebind->modifiers
					&& mousebind->mouse_event == MOUSE_ACTION_SCROLL) {
				consumed |= mousebind->context == LAB_NODE_FRAME;
				consumed |= mousebind->context == LAB_NODE_ALL;
				if (info.run_action)
					actions_run(ctx.view, &mousebind->actions, &ctx);
			}
		}
	}
	if (ctx.surface && !consumed) {
		LABWC_src_input_cursor_c_cursor_update_common(&ctx, NULL);
		return true;
	}
	return false;
}
static void
LABWC_src_input_cursor_c_handle_axis(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, on_cursor.axis);
	struct wlr_pointer_axis_event *event = data;
	cursor_set_visible(seat,   true);
	assert(event->pointer->base.type == WLR_INPUT_DEVICE_POINTER);
	struct input *input = event->pointer->base.data;
	double scroll_factor = input->scroll_factor;
	bool notify = LABWC_src_input_cursor_c_process_cursor_axis(event->orientation,
		event->delta, event->delta_discrete);
	if (notify) {
		wlr_seat_pointer_notify_axis(seat->wlr_seat, event->time_msec,
			event->orientation, scroll_factor * event->delta,
			(int32_t)round(scroll_factor * event->delta_discrete),
			event->source, event->relative_direction);
	}
}
static void
LABWC_src_input_cursor_c_handle_frame(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, on_cursor.frame);
	wlr_seat_pointer_notify_frame(seat->wlr_seat);
}
void
cursor_init(struct seat *seat)
{
	jt_cursor_build_all();
	seat->jt_cursor_shape = JT_CURSOR_ARROW;
	seat->jt_client_cursor = false;
	cursor_set(seat, LAB_CURSOR_DEFAULT);
	dnd_init(seat);
	CONNECT_SIGNAL(seat->cursor, &seat->on_cursor, motion);
	CONNECT_SIGNAL(seat->cursor, &seat->on_cursor, motion_absolute);
	CONNECT_SIGNAL(seat->cursor, &seat->on_cursor, button);
	CONNECT_SIGNAL(seat->cursor, &seat->on_cursor, axis);
	CONNECT_SIGNAL(seat->cursor, &seat->on_cursor, frame);
	gestures_init(seat);
	CONNECT_SIGNAL(seat->wlr_seat, seat, request_set_cursor);
	struct wlr_cursor_shape_manager_v1 *cursor_shape_manager =
		wlr_cursor_shape_manager_v1_create(server.wl_display,
			LAB_CURSOR_SHAPE_V1_VERSION);
	if (!cursor_shape_manager) {
		exit(EXIT_FAILURE);
	}
	CONNECT_SIGNAL(cursor_shape_manager, seat, request_set_shape);
	CONNECT_SIGNAL(seat->wlr_seat, seat, request_set_selection);
	CONNECT_SIGNAL(seat->wlr_seat, seat, request_set_primary_selection);
}
void cursor_finish(struct seat *seat)
{
	wl_list_remove(&seat->on_cursor.motion.link);
	wl_list_remove(&seat->on_cursor.motion_absolute.link);
	wl_list_remove(&seat->on_cursor.button.link);
	wl_list_remove(&seat->on_cursor.axis.link);
	wl_list_remove(&seat->on_cursor.frame.link);
	gestures_finish(seat);
	wl_list_remove(&seat->request_set_cursor.link);
	wl_list_remove(&seat->request_set_shape.link);
	wl_list_remove(&seat->request_set_selection.link);
	wl_list_remove(&seat->request_set_primary_selection.link);
	jt_cursor_drop_all();
	wlr_cursor_destroy(seat->cursor);
	dnd_finish(seat);
}
#undef handle_axis
#undef handle_button
#undef handle_frame
#undef handle_motion
#undef handle_motion_absolute
#undef handle_request_set_cursor
#undef handle_request_set_primary_selection
#undef handle_request_set_selection
#undef handle_request_set_shape
#undef LAB_CURSOR_SHAPE_V1_VERSION
#define handle_hold_begin LABWC_src_input_gestures_c_handle_hold_begin
#define handle_hold_end LABWC_src_input_gestures_c_handle_hold_end
#define handle_pinch_begin LABWC_src_input_gestures_c_handle_pinch_begin
#define handle_pinch_end LABWC_src_input_gestures_c_handle_pinch_end
#define handle_pinch_update LABWC_src_input_gestures_c_handle_pinch_update
#define handle_swipe_begin LABWC_src_input_gestures_c_handle_swipe_begin
#define handle_swipe_end LABWC_src_input_gestures_c_handle_swipe_end
#define handle_swipe_update LABWC_src_input_gestures_c_handle_swipe_update
static void
LABWC_src_input_gestures_c_handle_pinch_begin(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, pinch_begin);
	struct wlr_pointer_pinch_begin_event *event = data;
	cursor_set_visible(seat,   true);
	wlr_pointer_gestures_v1_send_pinch_begin(seat->pointer_gestures,
		seat->wlr_seat, event->time_msec, event->fingers);
}
static void
LABWC_src_input_gestures_c_handle_pinch_update(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, pinch_update);
	struct wlr_pointer_pinch_update_event *event = data;
	cursor_set_visible(seat,   true);
	wlr_pointer_gestures_v1_send_pinch_update(seat->pointer_gestures,
		seat->wlr_seat, event->time_msec, event->dx, event->dy,
		event->scale, event->rotation);
}
static void
LABWC_src_input_gestures_c_handle_pinch_end(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, pinch_end);
	struct wlr_pointer_pinch_end_event *event = data;
	cursor_set_visible(seat,   true);
	wlr_pointer_gestures_v1_send_pinch_end(seat->pointer_gestures,
		seat->wlr_seat, event->time_msec, event->cancelled);
}
static void
LABWC_src_input_gestures_c_handle_swipe_begin(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, swipe_begin);
	struct wlr_pointer_swipe_begin_event *event = data;
	cursor_set_visible(seat,   true);
	wlr_pointer_gestures_v1_send_swipe_begin(seat->pointer_gestures,
		seat->wlr_seat, event->time_msec, event->fingers);
}
static void
LABWC_src_input_gestures_c_handle_swipe_update(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, swipe_update);
	struct wlr_pointer_swipe_update_event *event = data;
	cursor_set_visible(seat,   true);
	wlr_pointer_gestures_v1_send_swipe_update(seat->pointer_gestures,
		seat->wlr_seat, event->time_msec, event->dx, event->dy);
}
static void
LABWC_src_input_gestures_c_handle_swipe_end(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, swipe_end);
	struct wlr_pointer_swipe_end_event *event = data;
	cursor_set_visible(seat,   true);
	wlr_pointer_gestures_v1_send_swipe_end(seat->pointer_gestures,
		seat->wlr_seat, event->time_msec, event->cancelled);
}
static void
LABWC_src_input_gestures_c_handle_hold_begin(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, hold_begin);
	struct wlr_pointer_hold_begin_event *event = data;
	cursor_set_visible(seat,   true);
	wlr_pointer_gestures_v1_send_hold_begin(seat->pointer_gestures,
		seat->wlr_seat, event->time_msec, event->fingers);
}
static void
LABWC_src_input_gestures_c_handle_hold_end(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, hold_end);
	struct wlr_pointer_hold_end_event *event = data;
	cursor_set_visible(seat,   true);
	wlr_pointer_gestures_v1_send_hold_end(seat->pointer_gestures,
		seat->wlr_seat, event->time_msec, event->cancelled);
}
void
gestures_init(struct seat *seat)
{
	seat->pointer_gestures = wlr_pointer_gestures_v1_create(server.wl_display);
	CONNECT_SIGNAL(seat->cursor, seat, pinch_begin);
	CONNECT_SIGNAL(seat->cursor, seat, pinch_update);
	CONNECT_SIGNAL(seat->cursor, seat, pinch_end);
	CONNECT_SIGNAL(seat->cursor, seat, swipe_begin);
	CONNECT_SIGNAL(seat->cursor, seat, swipe_update);
	CONNECT_SIGNAL(seat->cursor, seat, swipe_end);
	CONNECT_SIGNAL(seat->cursor, seat, hold_begin);
	CONNECT_SIGNAL(seat->cursor, seat, hold_end);
}
void
gestures_finish(struct seat *seat)
{
	wl_list_remove(&seat->pinch_begin.link);
	wl_list_remove(&seat->pinch_update.link);
	wl_list_remove(&seat->pinch_end.link);
	wl_list_remove(&seat->swipe_begin.link);
	wl_list_remove(&seat->swipe_update.link);
	wl_list_remove(&seat->swipe_end.link);
	wl_list_remove(&seat->hold_begin.link);
	wl_list_remove(&seat->hold_end.link);
}
#undef handle_hold_begin
#undef handle_hold_end
#undef handle_pinch_begin
#undef handle_pinch_end
#undef handle_pinch_update
#undef handle_swipe_begin
#undef handle_swipe_end
#undef handle_swipe_update
#define SAME_CLIENT(wlr_obj1, wlr_obj2) \
	(wl_resource_get_client((wlr_obj1)->resource) \
	== wl_resource_get_client((wlr_obj2)->resource))
static bool
LABWC_src_input_ime_c_is_keyboard_emulated_by_input_method(struct wlr_keyboard *keyboard,
		struct wlr_input_method_v2 *input_method)
{
	if (!keyboard || !input_method) {
		return false;
	}
	struct wlr_virtual_keyboard_v1 *virtual_keyboard =
		wlr_input_device_get_virtual_keyboard(&keyboard->base);
	return virtual_keyboard && SAME_CLIENT(virtual_keyboard, input_method);
}
static struct wlr_input_method_keyboard_grab_v2 *
LABWC_src_input_ime_c_get_keyboard_grab(struct keyboard *keyboard)
{
	struct wlr_input_method_v2 *input_method =
		keyboard->base.seat->input_method_relay->input_method;
	if (!input_method || !input_method->keyboard_grab) {
		return NULL;
	}
	if (LABWC_src_input_ime_c_is_keyboard_emulated_by_input_method(
			keyboard->wlr_keyboard, input_method)) {
		return NULL;
	}
	return input_method->keyboard_grab;
}
bool
input_method_keyboard_grab_forward_modifiers(struct keyboard *keyboard)
{
	struct wlr_input_method_keyboard_grab_v2 *keyboard_grab =
		LABWC_src_input_ime_c_get_keyboard_grab(keyboard);
	if (keyboard_grab) {
		wlr_input_method_keyboard_grab_v2_set_keyboard(keyboard_grab,
			keyboard->wlr_keyboard);
		wlr_input_method_keyboard_grab_v2_send_modifiers(keyboard_grab,
			&keyboard->wlr_keyboard->modifiers);
		return true;
	} else {
		return false;
	}
}
bool
input_method_keyboard_grab_forward_key(struct keyboard *keyboard,
		struct wlr_keyboard_key_event *event)
{
	struct wlr_input_method_keyboard_grab_v2 *keyboard_grab =
		LABWC_src_input_ime_c_get_keyboard_grab(keyboard);
	if (keyboard_grab) {
		wlr_input_method_keyboard_grab_v2_set_keyboard(keyboard_grab,
			keyboard->wlr_keyboard);
		wlr_input_method_keyboard_grab_v2_send_key(keyboard_grab,
			event->time_msec, event->keycode, event->state);
		return true;
	} else {
		return false;
	}
}
static struct text_input *
LABWC_src_input_ime_c_get_active_text_input(struct input_method_relay *relay)
{
	if (!relay->input_method) {
		return NULL;
	}
	struct text_input *text_input;
	wl_list_for_each(text_input, &relay->text_inputs, link) {
		if (text_input->input->focused_surface
				&& text_input->input->current_enabled) {
			return text_input;
		}
	}
	return NULL;
}
static void
LABWC_src_input_ime_c_update_active_text_input(struct input_method_relay *relay)
{
	struct text_input *active_text_input = LABWC_src_input_ime_c_get_active_text_input(relay);
	if (relay->input_method && relay->active_text_input
			!= active_text_input) {
		if (active_text_input) {
			wlr_input_method_v2_send_activate(relay->input_method);
		} else {
			wlr_input_method_v2_send_deactivate(relay->input_method);
		}
		wlr_input_method_v2_send_done(relay->input_method);
	}
	relay->active_text_input = active_text_input;
}
static void
LABWC_src_input_ime_c_update_text_inputs_focused_surface(struct input_method_relay *relay)
{
	struct text_input *text_input;
	wl_list_for_each(text_input, &relay->text_inputs, link) {
		struct wlr_text_input_v3 *input = text_input->input;
		struct wlr_surface *new_focused_surface;
		if (relay->input_method && relay->focused_surface
				&& SAME_CLIENT(input, relay->focused_surface)) {
			new_focused_surface = relay->focused_surface;
		} else {
			new_focused_surface = NULL;
		}
		if (input->focused_surface == new_focused_surface) {
			continue;
		}
		if (input->focused_surface) {
			wlr_text_input_v3_send_leave(input);
		}
		if (new_focused_surface) {
			wlr_text_input_v3_send_enter(input, new_focused_surface);
		}
	}
}
static void
LABWC_src_input_ime_c_update_popup_position(struct input_method_popup *popup)
{
	struct input_method_relay *relay = popup->relay;
	struct text_input *text_input = relay->active_text_input;
	if (!text_input || !relay->focused_surface
			|| !popup->popup_surface->surface->mapped) {
		return;
	}
	struct wlr_box cursor_rect;
	struct wlr_xdg_surface *xdg_surface =
		wlr_xdg_surface_try_from_wlr_surface(relay->focused_surface);
	struct wlr_layer_surface_v1 *layer_surface =
		wlr_layer_surface_v1_try_from_wlr_surface(relay->focused_surface);
	if ((text_input->input->current.features
			& WLR_TEXT_INPUT_V3_FEATURE_CURSOR_RECTANGLE)
			&& (xdg_surface || layer_surface)) {
		cursor_rect = text_input->input->current.cursor_rectangle;
		struct wlr_scene_tree *tree = relay->focused_surface->data;
		int lx, ly;
		wlr_scene_node_coords(&tree->node, &lx, &ly);
		cursor_rect.x += lx;
		cursor_rect.y += ly;
		if (xdg_surface) {
			cursor_rect.x -= xdg_surface->geometry.x;
			cursor_rect.y -= xdg_surface->geometry.y;
		}
	} else {
		cursor_rect = (struct wlr_box){0};
	}
	struct output *output =
		output_nearest_to(cursor_rect.x, cursor_rect.y);
	if (!output_is_usable(output)) {
		return;
	}
	struct wlr_box output_box;
	wlr_output_layout_get_box(
		server.output_layout, output->wlr_output, &output_box);
	struct wlr_xdg_positioner_rules rules = {
		.anchor_rect = cursor_rect,
		.anchor = XDG_POSITIONER_ANCHOR_BOTTOM_LEFT,
		.gravity = XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT,
		.constraint_adjustment =
			XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_Y
			| XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_X,
		.size = {
			.width = popup->popup_surface->surface->current.width,
			.height = popup->popup_surface->surface->current.height,
		},
	};
	struct wlr_box popup_box;
	wlr_xdg_positioner_rules_get_geometry(&rules, &popup_box);
	wlr_xdg_positioner_rules_unconstrain_box(&rules, &output_box, &popup_box);
	wlr_scene_node_set_position(
		&popup->tree->node, popup_box.x, popup_box.y);
	wlr_scene_node_raise_to_top(&relay->popup_tree->node);
	wlr_input_popup_surface_v2_send_text_input_rectangle(
		popup->popup_surface, &(struct wlr_box){
			.x = cursor_rect.x - popup_box.x,
			.y = cursor_rect.y - popup_box.y,
			.width = cursor_rect.width,
			.height = cursor_rect.height,
		});
}
static void
LABWC_src_input_ime_c_update_popups_position(struct input_method_relay *relay)
{
	struct input_method_popup *popup;
	wl_list_for_each(popup, &relay->popups, link) {
		LABWC_src_input_ime_c_update_popup_position(popup);
	}
}
static void
LABWC_src_input_ime_c_handle_input_method_commit(struct wl_listener *listener, void *data)
{
	struct input_method_relay *relay =
		wl_container_of(listener, relay, input_method_commit);
	struct wlr_input_method_v2 *input_method = relay->input_method;
	struct text_input *text_input = relay->active_text_input;
	if (!text_input) {
		return;
	}
	if (input_method->current.preedit.text) {
		wlr_text_input_v3_send_preedit_string(
			text_input->input,
			input_method->current.preedit.text,
			input_method->current.preedit.cursor_begin,
			input_method->current.preedit.cursor_end);
	}
	if (input_method->current.commit_text) {
		wlr_text_input_v3_send_commit_string(
			text_input->input,
			input_method->current.commit_text);
	}
	if (input_method->current.delete.before_length
			|| input_method->current.delete.after_length) {
		wlr_text_input_v3_send_delete_surrounding_text(
			text_input->input,
			input_method->current.delete.before_length,
			input_method->current.delete.after_length);
	}
	wlr_text_input_v3_send_done(text_input->input);
}
static void
LABWC_src_input_ime_c_handle_keyboard_grab_destroy(struct wl_listener *listener, void *data)
{
	struct input_method_relay *relay =
		wl_container_of(listener, relay, keyboard_grab_destroy);
	struct wlr_input_method_keyboard_grab_v2 *keyboard_grab =
		relay->input_method->keyboard_grab;
	assert(keyboard_grab);
	wl_list_remove(&relay->keyboard_grab_destroy.link);
	if (keyboard_grab->keyboard) {
		wlr_seat_keyboard_notify_modifiers(
			keyboard_grab->input_method->seat,
			&keyboard_grab->keyboard->modifiers);
	}
}
static void
LABWC_src_input_ime_c_handle_input_method_grab_keyboard(struct wl_listener *listener, void *data)
{
	struct input_method_relay *relay = wl_container_of(listener, relay,
		input_method_grab_keyboard);
	struct wlr_input_method_keyboard_grab_v2 *keyboard_grab = data;
	struct wlr_keyboard *active_keyboard =
		wlr_seat_get_keyboard(relay->seat->wlr_seat);
	if (!LABWC_src_input_ime_c_is_keyboard_emulated_by_input_method(
			active_keyboard, relay->input_method)) {
		wlr_input_method_keyboard_grab_v2_set_keyboard(
			keyboard_grab, active_keyboard);
	}
	relay->keyboard_grab_destroy.notify = LABWC_src_input_ime_c_handle_keyboard_grab_destroy;
	wl_signal_add(&keyboard_grab->events.destroy,
		&relay->keyboard_grab_destroy);
}
static void
LABWC_src_input_ime_c_handle_input_method_destroy(struct wl_listener *listener, void *data)
{
	struct input_method_relay *relay =
		wl_container_of(listener, relay, input_method_destroy);
	wl_list_remove(&relay->input_method_commit.link);
	wl_list_remove(&relay->input_method_grab_keyboard.link);
	wl_list_remove(&relay->input_method_new_popup_surface.link);
	wl_list_remove(&relay->input_method_destroy.link);
	relay->input_method = NULL;
	LABWC_src_input_ime_c_update_text_inputs_focused_surface(relay);
	LABWC_src_input_ime_c_update_active_text_input(relay);
}
static void
LABWC_src_input_ime_c_handle_popup_surface_destroy(struct wl_listener *listener, void *data)
{
	struct input_method_popup *popup =
		wl_container_of(listener, popup, destroy);
	wlr_scene_node_destroy(&popup->tree->node);
	wl_list_remove(&popup->destroy.link);
	wl_list_remove(&popup->commit.link);
	wl_list_remove(&popup->link);
	free(popup);
}
static void
LABWC_src_input_ime_c_handle_popup_surface_commit(struct wl_listener *listener, void *data)
{
	struct input_method_popup *popup =
		wl_container_of(listener, popup, commit);
	LABWC_src_input_ime_c_update_popup_position(popup);
}
static void
LABWC_src_input_ime_c_handle_input_method_new_popup_surface(struct wl_listener *listener, void *data)
{
	struct input_method_relay *relay = wl_container_of(listener, relay,
		input_method_new_popup_surface);
	struct input_method_popup *popup = znew(*popup);
	popup->popup_surface = data;
	popup->relay = relay;
	popup->destroy.notify = LABWC_src_input_ime_c_handle_popup_surface_destroy;
	wl_signal_add(&popup->popup_surface->events.destroy, &popup->destroy);
	popup->commit.notify = LABWC_src_input_ime_c_handle_popup_surface_commit;
	wl_signal_add(&popup->popup_surface->surface->events.commit,
		&popup->commit);
	popup->tree = wlr_scene_subsurface_tree_create(
		relay->popup_tree, popup->popup_surface->surface);
	die_if_null(popup->tree);
	node_descriptor_create(&popup->tree->node, LAB_NODE_IME_POPUP,
		  NULL,   NULL);
	wl_list_insert(&relay->popups, &popup->link);
	LABWC_src_input_ime_c_update_popup_position(popup);
}
static void
LABWC_src_input_ime_c_handle_new_input_method(struct wl_listener *listener, void *data)
{
	struct input_method_relay *relay =
		wl_container_of(listener, relay, new_input_method);
	struct wlr_input_method_v2 *input_method = data;
	if (relay->seat->wlr_seat != input_method->seat) {
		return;
	}
	if (relay->input_method) {
		wlr_input_method_v2_send_unavailable(input_method);
		return;
	}
	relay->input_method = input_method;
	relay->input_method_commit.notify = LABWC_src_input_ime_c_handle_input_method_commit;
	wl_signal_add(&relay->input_method->events.commit,
		&relay->input_method_commit);
	relay->input_method_grab_keyboard.notify =
		LABWC_src_input_ime_c_handle_input_method_grab_keyboard;
	wl_signal_add(&relay->input_method->events.grab_keyboard,
		&relay->input_method_grab_keyboard);
	relay->input_method_destroy.notify = LABWC_src_input_ime_c_handle_input_method_destroy;
	wl_signal_add(&relay->input_method->events.destroy,
		&relay->input_method_destroy);
	relay->input_method_new_popup_surface.notify =
		LABWC_src_input_ime_c_handle_input_method_new_popup_surface;
	wl_signal_add(&relay->input_method->events.new_popup_surface,
		&relay->input_method_new_popup_surface);
	LABWC_src_input_ime_c_update_text_inputs_focused_surface(relay);
	LABWC_src_input_ime_c_update_active_text_input(relay);
}
static void
LABWC_src_input_ime_c_send_state_to_input_method(struct input_method_relay *relay)
{
	assert(relay->active_text_input && relay->input_method);
	struct wlr_input_method_v2 *input_method = relay->input_method;
	struct wlr_text_input_v3 *input = relay->active_text_input->input;
	if (input->active_features
			& WLR_TEXT_INPUT_V3_FEATURE_SURROUNDING_TEXT) {
		wlr_input_method_v2_send_surrounding_text(input_method,
			input->current.surrounding.text,
			input->current.surrounding.cursor,
			input->current.surrounding.anchor);
	}
	wlr_input_method_v2_send_text_change_cause(input_method,
		input->current.text_change_cause);
	if (input->active_features & WLR_TEXT_INPUT_V3_FEATURE_CONTENT_TYPE) {
		wlr_input_method_v2_send_content_type(input_method,
			input->current.content_type.hint,
			input->current.content_type.purpose);
	}
	wlr_input_method_v2_send_done(input_method);
}
static void
LABWC_src_input_ime_c_handle_text_input_enable(struct wl_listener *listener, void *data)
{
	struct text_input *text_input =
		wl_container_of(listener, text_input, enable);
	struct input_method_relay *relay = text_input->relay;
	LABWC_src_input_ime_c_update_active_text_input(relay);
	if (relay->active_text_input == text_input) {
		LABWC_src_input_ime_c_update_popups_position(relay);
		LABWC_src_input_ime_c_send_state_to_input_method(relay);
	}
}
static void
LABWC_src_input_ime_c_handle_text_input_disable(struct wl_listener *listener, void *data)
{
	struct text_input *text_input =
		wl_container_of(listener, text_input, disable);
	LABWC_src_input_ime_c_update_active_text_input(text_input->relay);
}
static void
LABWC_src_input_ime_c_handle_text_input_commit(struct wl_listener *listener, void *data)
{
	struct text_input *text_input =
		wl_container_of(listener, text_input, commit);
	struct input_method_relay *relay = text_input->relay;
	if (relay->active_text_input == text_input) {
		LABWC_src_input_ime_c_update_popups_position(relay);
		LABWC_src_input_ime_c_send_state_to_input_method(relay);
	}
}
static void
LABWC_src_input_ime_c_handle_text_input_destroy(struct wl_listener *listener, void *data)
{
	struct text_input *text_input =
		wl_container_of(listener, text_input, destroy);
	wl_list_remove(&text_input->enable.link);
	wl_list_remove(&text_input->disable.link);
	wl_list_remove(&text_input->commit.link);
	wl_list_remove(&text_input->destroy.link);
	wl_list_remove(&text_input->link);
	LABWC_src_input_ime_c_update_active_text_input(text_input->relay);
	free(text_input);
}
static void
LABWC_src_input_ime_c_handle_new_text_input(struct wl_listener *listener, void *data)
{
	struct input_method_relay *relay =
		wl_container_of(listener, relay, new_text_input);
	struct wlr_text_input_v3 *wlr_text_input = data;
	if (relay->seat->wlr_seat != wlr_text_input->seat) {
		return;
	}
	struct text_input *text_input = znew(*text_input);
	text_input->input = wlr_text_input;
	text_input->relay = relay;
	wl_list_insert(&relay->text_inputs, &text_input->link);
	text_input->enable.notify = LABWC_src_input_ime_c_handle_text_input_enable;
	wl_signal_add(&text_input->input->events.enable, &text_input->enable);
	text_input->disable.notify = LABWC_src_input_ime_c_handle_text_input_disable;
	wl_signal_add(&text_input->input->events.disable, &text_input->disable);
	text_input->commit.notify = LABWC_src_input_ime_c_handle_text_input_commit;
	wl_signal_add(&text_input->input->events.commit, &text_input->commit);
	text_input->destroy.notify = LABWC_src_input_ime_c_handle_text_input_destroy;
	wl_signal_add(&text_input->input->events.destroy, &text_input->destroy);
	LABWC_src_input_ime_c_update_text_inputs_focused_surface(relay);
}
static void
LABWC_src_input_ime_c_handle_focused_surface_destroy(struct wl_listener *listener, void *data)
{
	struct input_method_relay *relay =
		wl_container_of(listener, relay, focused_surface_destroy);
	assert(!data || relay->focused_surface == data);
	input_method_relay_set_focus(relay, NULL);
}
struct input_method_relay *
input_method_relay_create(struct seat *seat)
{
	struct input_method_relay *relay = znew(*relay);
	relay->seat = seat;
	wl_list_init(&relay->text_inputs);
	wl_list_init(&relay->popups);
	relay->popup_tree = lab_wlr_scene_tree_create(&server.scene->tree);
	relay->new_text_input.notify = LABWC_src_input_ime_c_handle_new_text_input;
	wl_signal_add(&server.text_input_manager->events.new_text_input,
		&relay->new_text_input);
	relay->new_input_method.notify = LABWC_src_input_ime_c_handle_new_input_method;
	wl_signal_add(&server.input_method_manager->events.new_input_method,
		&relay->new_input_method);
	relay->focused_surface_destroy.notify = LABWC_src_input_ime_c_handle_focused_surface_destroy;
	return relay;
}
void
input_method_relay_finish(struct input_method_relay *relay)
{
	wl_list_remove(&relay->new_text_input.link);
	wl_list_remove(&relay->new_input_method.link);
	free(relay);
}
void
input_method_relay_set_focus(struct input_method_relay *relay,
		struct wlr_surface *surface)
{
	if (relay->focused_surface == surface) {
		return;
	}
	if (relay->focused_surface) {
		wl_list_remove(&relay->focused_surface_destroy.link);
	}
	relay->focused_surface = surface;
	if (surface) {
		wl_signal_add(&surface->events.destroy,
			&relay->focused_surface_destroy);
	}
	LABWC_src_input_ime_c_update_text_inputs_focused_surface(relay);
	LABWC_src_input_ime_c_update_active_text_input(relay);
}
#undef SAME_CLIENT
void
input_handlers_init(struct seat *seat)
{
	cursor_init(seat);
	keyboard_group_init(seat);
}
void
input_handlers_finish(struct seat *seat)
{
	cursor_finish(seat);
	keyboard_group_finish(seat);
}
static struct lab_set LABWC_src_input_key_state_c_pressed, LABWC_src_input_key_state_c_bound, LABWC_src_input_key_state_c_pressed_sent;
uint32_t *
key_state_pressed_sent_keycodes(void)
{
	LABWC_src_input_key_state_c_pressed_sent = LABWC_src_input_key_state_c_pressed;
	for (size_t i = 0; i < LABWC_src_input_key_state_c_bound.size; ++i) {
		lab_set_remove(&LABWC_src_input_key_state_c_pressed_sent, LABWC_src_input_key_state_c_bound.values[i]);
	}
	return LABWC_src_input_key_state_c_pressed_sent.values;
}
int
key_state_nr_pressed_sent_keycodes(void)
{
	return (int)LABWC_src_input_key_state_c_pressed_sent.size;
}
void
key_state_set_pressed(uint32_t keycode, bool is_pressed)
{
	if (is_pressed) {
		lab_set_add(&LABWC_src_input_key_state_c_pressed, keycode);
	} else {
		lab_set_remove(&LABWC_src_input_key_state_c_pressed, keycode);
	}
}
void
key_state_store_pressed_key_as_bound(uint32_t keycode)
{
	lab_set_add(&LABWC_src_input_key_state_c_bound, keycode);
}
bool
key_state_corresponding_press_event_was_bound(uint32_t keycode)
{
	return lab_set_contains(&LABWC_src_input_key_state_c_bound, keycode);
}
void
key_state_bound_key_remove(uint32_t keycode)
{
	lab_set_remove(&LABWC_src_input_key_state_c_bound, keycode);
}
#define handle_key LABWC_src_input_keyboard_c_handle_key
#define handle_modifiers LABWC_src_input_keyboard_c_handle_modifiers
#if WLR_HAS_SESSION
#endif
enum LABWC_src_input_keyboard_c_lab_key_handled {
	LAB_KEY_HANDLED_FALSE = 0,
	LAB_KEY_HANDLED_TRUE = 1,
	LAB_KEY_HANDLED_TRUE_AND_VT_CHANGED,
};
struct LABWC_src_input_keyboard_c_keysyms {
	const xkb_keysym_t *syms;
	int nr_syms;
};
struct LABWC_src_input_keyboard_c_keyinfo {
	xkb_keycode_t xkb_keycode;
	struct LABWC_src_input_keyboard_c_keysyms translated;
	struct LABWC_src_input_keyboard_c_keysyms raw;
	uint32_t modifiers;
	bool is_modifier;
};
static bool LABWC_src_input_keyboard_c_should_cancel_cycling_on_next_key_release;
static struct keybind *LABWC_src_input_keyboard_c_cur_keybind;
void
keyboard_reset_current_keybind(void)
{
	LABWC_src_input_keyboard_c_cur_keybind = NULL;
}
static void
LABWC_src_input_keyboard_c_change_vt(unsigned int vt)
{
#if WLR_HAS_SESSION
	wlr_session_change_vt(server.session, vt);
#endif
}
uint32_t
keyboard_get_all_modifiers(struct seat *seat)
{
	struct input *input;
	uint32_t modifiers = wlr_keyboard_get_modifiers(&seat->keyboard_group->keyboard);
	wl_list_for_each(input, &seat->inputs, link) {
		if (input->wlr_input_device->type != WLR_INPUT_DEVICE_KEYBOARD) {
			continue;
		}
		struct keyboard *kb = wl_container_of(input, kb, base);
		if (kb->is_virtual) {
			modifiers |= wlr_keyboard_get_modifiers(kb->wlr_keyboard);
		}
	}
	return modifiers;
}
static struct wlr_seat_client *
LABWC_src_input_keyboard_c_seat_client_from_keyboard_resource(struct wl_resource *resource)
{
	return wl_resource_get_user_data(resource);
}
static void
LABWC_src_input_keyboard_c_broadcast_modifiers_to_unfocused_clients(struct wlr_seat *wlr_seat,
		const struct keyboard *keyboard,
		const struct wlr_keyboard_modifiers *modifiers)
{
	if (keyboard->is_virtual) {
		return;
	}
	struct wlr_seat_client *client;
	wl_list_for_each(client, &wlr_seat->clients, link) {
		if (client == wlr_seat->keyboard_state.focused_client) {
			continue;
		}
		uint32_t serial = wlr_seat_client_next_serial(client);
		struct wl_resource *resource;
		wl_resource_for_each(resource, &client->keyboards) {
			if (!LABWC_src_input_keyboard_c_seat_client_from_keyboard_resource(resource)) {
				continue;
			}
			if (!modifiers) {
				wl_keyboard_send_modifiers(resource, serial, 0,
					0, 0, 0);
			} else {
				wl_keyboard_send_modifiers(resource, serial,
					modifiers->depressed, modifiers->latched,
					modifiers->locked, modifiers->group);
			}
		}
	}
}
static void
LABWC_src_input_keyboard_c_handle_modifiers(struct wl_listener *listener, void *data)
{
	struct keyboard *keyboard = wl_container_of(listener, keyboard, modifiers);
	struct seat *seat = keyboard->base.seat;
	struct wlr_keyboard *wlr_keyboard = keyboard->wlr_keyboard;
	if (server.input_mode == LAB_INPUT_STATE_MOVE) {
		overlay_update(seat);
	}
	if (!input_method_keyboard_grab_forward_modifiers(keyboard)) {
		wlr_seat_keyboard_notify_modifiers(seat->wlr_seat,
			&wlr_keyboard->modifiers);
		LABWC_src_input_keyboard_c_broadcast_modifiers_to_unfocused_clients(seat->wlr_seat,
			keyboard, &wlr_keyboard->modifiers);
	}
}
static struct keybind *
LABWC_src_input_keyboard_c_match_keybinding_for_sym(uint32_t modifiers,
		xkb_keysym_t sym, xkb_keycode_t xkb_keycode)
{
	struct keybind *keybind;
	if (sym != XKB_KEY_NoSymbol) {
		/* Keybind keysyms are stored lowercased; convert once instead of
		 * once per keybind. */
		sym = xkb_keysym_to_lower(sym);
	}
	wl_list_for_each(keybind, &rc.keybinds, link) {
		if (modifiers ^ keybind->modifiers) {
			continue;
		}
		if (sym == XKB_KEY_NoSymbol) {
			if (keybind_contains_keycode(keybind, xkb_keycode)) {
				return keybind;
			}
		} else {
			if (keybind_contains_keysym(keybind, sym)) {
				return keybind;
			}
		}
	}
	return NULL;
}
static struct keybind *
LABWC_src_input_keyboard_c_match_keybinding(struct LABWC_src_input_keyboard_c_keyinfo *keyinfo,
		bool is_virtual)
{
	if (!is_virtual) {
		struct keybind *keybind = LABWC_src_input_keyboard_c_match_keybinding_for_sym(
			keyinfo->modifiers, XKB_KEY_NoSymbol, keyinfo->xkb_keycode);
		if (keybind) {
			return keybind;
		}
	}
	for (int i = 0; i < keyinfo->translated.nr_syms; i++) {
		struct keybind *keybind =
			LABWC_src_input_keyboard_c_match_keybinding_for_sym(keyinfo->modifiers,
				keyinfo->translated.syms[i], keyinfo->xkb_keycode);
		if (keybind) {
			return keybind;
		}
	}
	for (int i = 0; i < keyinfo->raw.nr_syms; i++) {
		xkb_keysym_t sym = keyinfo->raw.syms[i];
		/* Translated and raw syms are usually identical; skip the
		 * duplicate scan, the match result cannot differ. */
		bool already_tried = false;
		for (int j = 0; j < keyinfo->translated.nr_syms; j++) {
			if (sym == keyinfo->translated.syms[j]) {
				already_tried = true;
				break;
			}
		}
		if (already_tried) {
			continue;
		}
		struct keybind *keybind =
			LABWC_src_input_keyboard_c_match_keybinding_for_sym(keyinfo->modifiers,
				sym, keyinfo->xkb_keycode);
		if (keybind) {
			return keybind;
		}
	}
	return NULL;
}
static bool
LABWC_src_input_keyboard_c_is_modifier_key(xkb_keysym_t sym)
{
	switch (sym) {
	case XKB_KEY_Shift_L:   case XKB_KEY_Shift_R:
	case XKB_KEY_Alt_L:     case XKB_KEY_Alt_R:
	case XKB_KEY_Control_L: case XKB_KEY_Control_R:
	case XKB_KEY_Super_L:   case XKB_KEY_Super_R:
	case XKB_KEY_Hyper_L:   case XKB_KEY_Hyper_R:
	case XKB_KEY_Meta_L:    case XKB_KEY_Meta_R:
	case XKB_KEY_Mode_switch:
	case XKB_KEY_ISO_Level3_Shift:
	case XKB_KEY_ISO_Level5_Shift:
		return true;
	default:
		return false;
	}
}
static bool
LABWC_src_input_keyboard_c_is_modifier(struct wlr_keyboard *wlr_keyboard, uint32_t evdev_keycode)
{
	const xkb_keysym_t *syms = NULL;
	int nr_syms = xkb_state_key_get_syms(wlr_keyboard->xkb_state,
		evdev_keycode + 8, &syms);
	for (int i = 0; i < nr_syms; i++) {
		if (LABWC_src_input_keyboard_c_is_modifier_key(syms[i])) {
			return true;
		}
	}
	return false;
}
static struct LABWC_src_input_keyboard_c_keyinfo
LABWC_src_input_keyboard_c_get_keyinfo(struct wlr_keyboard *wlr_keyboard, uint32_t evdev_keycode)
{
	struct LABWC_src_input_keyboard_c_keyinfo keyinfo = {0};
	keyinfo.xkb_keycode = evdev_keycode + 8;
	keyinfo.translated.nr_syms = xkb_state_key_get_syms(
		wlr_keyboard->xkb_state, keyinfo.xkb_keycode,
		&keyinfo.translated.syms);
	xkb_layout_index_t layout_index = xkb_state_key_get_layout(
		wlr_keyboard->xkb_state, keyinfo.xkb_keycode);
	keyinfo.raw.nr_syms = xkb_keymap_key_get_syms_by_level(
		wlr_keyboard->keymap, keyinfo.xkb_keycode, layout_index, 0,
		&keyinfo.raw.syms);
	keyinfo.modifiers = wlr_keyboard_get_modifiers(wlr_keyboard);
	keyinfo.is_modifier = false;
	for (int i = 0; i < keyinfo.translated.nr_syms; i++) {
		keyinfo.is_modifier |=
			LABWC_src_input_keyboard_c_is_modifier_key(keyinfo.translated.syms[i]);
	}
	return keyinfo;
}
static enum LABWC_src_input_keyboard_c_lab_key_handled
LABWC_src_input_keyboard_c_handle_key_release(uint32_t evdev_keycode)
{
	if (!key_state_corresponding_press_event_was_bound(evdev_keycode)) {
		return LAB_KEY_HANDLED_FALSE;
	}
	if (LABWC_src_input_keyboard_c_should_cancel_cycling_on_next_key_release) {
		LABWC_src_input_keyboard_c_should_cancel_cycling_on_next_key_release = false;
		if (server.active_view && server.active_view->link.next != &server.views) {
			struct wl_list *next = server.active_view->link.next;
			struct view *v = wl_container_of(next, v, link);
			desktop_focus_view(v, true);
		} else if (!wl_list_empty(&server.views)) {
			struct view *v = wl_container_of(server.views.next, v, link);
			desktop_focus_view(v, true);
		}
	}
	key_state_bound_key_remove(evdev_keycode);
	return LAB_KEY_HANDLED_TRUE;
}
static bool
LABWC_src_input_keyboard_c_handle_change_vt_key(struct keyboard *keyboard,
		struct LABWC_src_input_keyboard_c_keysyms *translated)
{
	for (int i = 0; i < translated->nr_syms; i++) {
		unsigned int vt =
			translated->syms[i] - XKB_KEY_XF86Switch_VT_1 + 1;
		if (vt >= 1 && vt <= 12) {
			keyboard_cancel_keybind_repeat(keyboard);
			LABWC_src_input_keyboard_c_change_vt(vt);
			return true;
		}
	}
	return false;
}
static void
LABWC_src_input_keyboard_c_handle_menu_keys(struct LABWC_src_input_keyboard_c_keysyms *syms)
{
	assert(server.input_mode == LAB_INPUT_STATE_MENU);
	for (int i = 0; i < syms->nr_syms; i++) {
		switch (syms->syms[i]) {
		case XKB_KEY_Down:
			menu_item_select_next();
			break;
		case XKB_KEY_Up:
			menu_item_select_previous();
			break;
		case XKB_KEY_Right:
			menu_submenu_enter();
			break;
		case XKB_KEY_Left:
			menu_submenu_leave();
			break;
		case XKB_KEY_Return:
		case XKB_KEY_KP_Enter:
			if (!menu_call_selected_actions()) {
				menu_submenu_enter();
			};
			break;
		case XKB_KEY_Escape:
			menu_close();
			cursor_update_focus();
			break;
		default: {
			uint32_t accelerator = xkb_keysym_to_utf32(syms->syms[i]);
			if (accelerator == 0) {
				continue;
			}
			if (menu_item_select_by_accelerator(accelerator)) {
				menu_call_selected_actions();
			}
			break;
		}}
		break;
	}
}
static enum LABWC_src_input_keyboard_c_lab_key_handled
LABWC_src_input_keyboard_c_handle_compositor_keybindings(struct keyboard *keyboard,
		struct wlr_keyboard_key_event *event)
{
	struct wlr_keyboard *wlr_keyboard = keyboard->wlr_keyboard;
	struct LABWC_src_input_keyboard_c_keyinfo keyinfo = LABWC_src_input_keyboard_c_get_keyinfo(wlr_keyboard, event->keycode);
	bool locked = server.session_lock_manager->locked;
	key_state_set_pressed(event->keycode,
		event->state == WL_KEYBOARD_KEY_STATE_PRESSED);
	if (event->state == WL_KEYBOARD_KEY_STATE_RELEASED) {
		for (int i = 0; i < keyinfo.translated.nr_syms; i++) {
			if (keyinfo.translated.syms[i] == XKB_KEY_Super_L ||
			    keyinfo.translated.syms[i] == XKB_KEY_Super_R) {
				if (jtlab_preview_cycling) {
					jtlab_preview_cycling = false;
					jtlab_ctl_send("focus");
				}
				break;
			}
		}
		if (LABWC_src_input_keyboard_c_cur_keybind && LABWC_src_input_keyboard_c_cur_keybind->on_release) {
			key_state_bound_key_remove(event->keycode);
			if (locked && !LABWC_src_input_keyboard_c_cur_keybind->allow_when_locked) {
				LABWC_src_input_keyboard_c_cur_keybind = NULL;
				return LAB_KEY_HANDLED_TRUE;
			}
			actions_run(NULL, &LABWC_src_input_keyboard_c_cur_keybind->actions, NULL);
			return LAB_KEY_HANDLED_TRUE;
		} else {
			return LABWC_src_input_keyboard_c_handle_key_release(event->keycode);
		}
	}
	if (LABWC_src_input_keyboard_c_handle_change_vt_key(keyboard, &keyinfo.translated)) {
		key_state_store_pressed_key_as_bound(event->keycode);
		return LAB_KEY_HANDLED_TRUE_AND_VT_CHANGED;
	}
	if (!locked && server.input_mode == LAB_INPUT_STATE_MENU) {
		key_state_store_pressed_key_as_bound(event->keycode);
		LABWC_src_input_keyboard_c_handle_menu_keys(&keyinfo.translated);
		return LAB_KEY_HANDLED_TRUE;
	}
	LABWC_src_input_keyboard_c_cur_keybind = LABWC_src_input_keyboard_c_match_keybinding(&keyinfo, keyboard->is_virtual);
	if (LABWC_src_input_keyboard_c_cur_keybind && (!locked || LABWC_src_input_keyboard_c_cur_keybind->allow_when_locked)) {
		key_state_store_pressed_key_as_bound(event->keycode);
		if (!LABWC_src_input_keyboard_c_cur_keybind->on_release) {
			actions_run(NULL, &LABWC_src_input_keyboard_c_cur_keybind->actions, NULL);
		}
		return LAB_KEY_HANDLED_TRUE;
	}
	return LAB_KEY_HANDLED_FALSE;
}
static int
LABWC_src_input_keyboard_c_handle_keybind_repeat(void *data)
{
	struct keyboard *keyboard = data;
	assert(keyboard->keybind_repeat);
	assert(keyboard->keybind_repeat_rate > 0);
	struct wlr_keyboard_key_event event = {
		.keycode = keyboard->keybind_repeat_keycode,
		.state = WL_KEYBOARD_KEY_STATE_PRESSED
	};
	LABWC_src_input_keyboard_c_handle_compositor_keybindings(keyboard, &event);
	int next_repeat_ms = 1000 / keyboard->keybind_repeat_rate;
	wl_event_source_timer_update(keyboard->keybind_repeat,
		next_repeat_ms);
	return 0;
}
static void
LABWC_src_input_keyboard_c_start_keybind_repeat(struct keyboard *keyboard,
		struct wlr_keyboard_key_event *event)
{
	struct wlr_keyboard *wlr_keyboard = keyboard->wlr_keyboard;
	assert(!keyboard->keybind_repeat);
	if (wlr_keyboard->repeat_info.rate > 0
			&& wlr_keyboard->repeat_info.delay > 0) {
		keyboard->keybind_repeat_keycode = event->keycode;
		keyboard->keybind_repeat_rate = wlr_keyboard->repeat_info.rate;
		keyboard->keybind_repeat = wl_event_loop_add_timer(
			server.wl_event_loop, LABWC_src_input_keyboard_c_handle_keybind_repeat, keyboard);
		wl_event_source_timer_update(keyboard->keybind_repeat,
			wlr_keyboard->repeat_info.delay);
	}
}
void
keyboard_cancel_keybind_repeat(struct keyboard *keyboard)
{
	if (keyboard->keybind_repeat) {
		wl_event_source_remove(keyboard->keybind_repeat);
		keyboard->keybind_repeat = NULL;
	}
}
static void
LABWC_src_input_keyboard_c_handle_key(struct wl_listener *listener, void *data)
{
	struct keyboard *keyboard = wl_container_of(listener, keyboard, key);
	struct seat *seat = keyboard->base.seat;
	struct wlr_keyboard_key_event *event = data;
	struct wlr_seat *wlr_seat = seat->wlr_seat;
	keyboard_cancel_keybind_repeat(keyboard);
	enum LABWC_src_input_keyboard_c_lab_key_handled handled =
		LABWC_src_input_keyboard_c_handle_compositor_keybindings(keyboard, event);
	if (handled == LAB_KEY_HANDLED_TRUE_AND_VT_CHANGED) {
		return;
	}
	if (handled) {
		if (!LABWC_src_input_keyboard_c_is_modifier(keyboard->wlr_keyboard, event->keycode)
				&& event->state == WL_KEYBOARD_KEY_STATE_PRESSED) {
			LABWC_src_input_keyboard_c_start_keybind_repeat(keyboard, event);
		}
	} else if (!input_method_keyboard_grab_forward_key(keyboard, event)) {
		wlr_seat_set_keyboard(wlr_seat, keyboard->wlr_keyboard);
		wlr_seat_keyboard_notify_key(wlr_seat, event->time_msec,
			event->keycode, event->state);
	}
}
void
keyboard_set_numlock(struct wlr_keyboard *keyboard)
{
	if (rc.kb_numlock_enable == LAB_STATE_UNSPECIFIED) {
		return;
	}
	xkb_mod_index_t num_idx =
		xkb_map_mod_get_index(keyboard->keymap, XKB_MOD_NAME_NUM);
	if (num_idx == XKB_MOD_INVALID) {
		return;
	}
	xkb_mod_mask_t locked = keyboard->modifiers.locked;
	if (rc.kb_numlock_enable == LAB_STATE_ENABLED) {
		locked |= (xkb_mod_mask_t)1 << num_idx;
	} else if (rc.kb_numlock_enable == LAB_STATE_DISABLED) {
		locked &= ~((xkb_mod_mask_t)1 << num_idx);
	}
	wlr_keyboard_notify_modifiers(keyboard, keyboard->modifiers.depressed,
		keyboard->modifiers.latched, locked, keyboard->modifiers.group);
}
static void
LABWC_src_input_keyboard_c_set_layout(struct wlr_keyboard *kb)
{
	static bool fallback_mode;
	struct xkb_rule_names rules = { 0 };
	enum xkb_context_flags ctx_flags = XKB_CONTEXT_NO_FLAGS;
#ifdef __ANDROID__
	ctx_flags |= XKB_CONTEXT_NO_SECURE_GETENV;
#endif
	struct xkb_context *context = xkb_context_new(ctx_flags);
	struct xkb_keymap *keymap = xkb_map_new_from_names(context, &rules,
		XKB_KEYMAP_COMPILE_NO_FLAGS);
	const char *layout = getenv("XKB_DEFAULT_LAYOUT");
	bool layout_empty = layout && !*layout;
	if (keymap && !layout_empty) {
		if (!wlr_keyboard_keymaps_match(kb->keymap, keymap)) {
			wlr_keyboard_set_keymap(kb, keymap);
		}
		xkb_keymap_unref(keymap);
	} else {
		if (!fallback_mode) {
			fallback_mode = true;
			setenv("XKB_DEFAULT_LAYOUT", "us", 1);
			LABWC_src_input_keyboard_c_set_layout(kb);
		}
	}
	xkb_context_unref(context);
}
void
keyboard_configure(struct seat *seat, struct wlr_keyboard *kb, bool is_virtual)
{
	if (!is_virtual) {
		LABWC_src_input_keyboard_c_set_layout(kb);
	}
	wlr_keyboard_set_repeat_info(kb, rc.repeat_rate, rc.repeat_delay);
	keybind_update_keycodes();
}
void
keyboard_group_init(struct seat *seat)
{
	if (seat->keyboard_group) {
		return;
	}
	seat->keyboard_group = wlr_keyboard_group_create();
	if (!seat->keyboard_group) {
		exit(EXIT_FAILURE);
	}
	keyboard_configure(seat, &seat->keyboard_group->keyboard,
		  false);
}
void
keyboard_setup_handlers(struct keyboard *keyboard)
{
	CONNECT_SIGNAL(keyboard->wlr_keyboard, keyboard, key);
	CONNECT_SIGNAL(keyboard->wlr_keyboard, keyboard, modifiers);
}
void
keyboard_group_finish(struct seat *seat)
{
	if (seat->keyboard_group) {
		wlr_keyboard_group_destroy(seat->keyboard_group);
		seat->keyboard_group = NULL;
	}
}
#undef handle_key
#undef handle_modifiers
#define LAB_LAYERSHELL_VERSION 4
static void
LABWC_src_layers_c_arrange_one_layer(const struct wlr_box *full_area, struct wlr_box *usable_area,
		struct wlr_scene_tree *tree, bool exclusive)
{
	struct wlr_scene_node *node;
	wl_list_for_each(node, &tree->children, link) {
		struct lab_layer_surface *surface = node_layer_surface_from_node(node);
		struct wlr_scene_layer_surface_v1 *scene = surface->scene_layer_surface;
		if (!scene->layer_surface->initialized) {
			continue;
		}
		if (surface->being_unmapped) {
			continue;
		}
		if (!!scene->layer_surface->current.exclusive_zone != exclusive) {
			continue;
		}
		wlr_scene_layer_surface_v1_configure(scene, full_area, usable_area);
	}
}
void
layers_arrange(struct output *output)
{
	assert(output);
	struct wlr_box full_area = { 0 };
	wlr_output_effective_resolution(output->wlr_output,
		&full_area.width, &full_area.height);
	struct wlr_box usable_area = full_area;
	struct wlr_scene_output *scene_output =
		wlr_scene_get_scene_output(server.scene, output->wlr_output);
	if (!scene_output) {
		return;
	}
	for (int i = ARRAY_SIZE(output->layer_tree) - 1; i >= 0; i--) {
		struct wlr_scene_tree *layer = output->layer_tree[i];
		LABWC_src_layers_c_arrange_one_layer(&full_area, &usable_area, layer,   true);
	}
	for (size_t i = 0; i < ARRAY_SIZE(output->layer_tree); i++) {
		struct wlr_scene_tree *layer = output->layer_tree[i];
		LABWC_src_layers_c_arrange_one_layer(&full_area, &usable_area, layer,   false);
		wlr_scene_node_set_position(&layer->node, scene_output->x,
			scene_output->y);
	}
	output->usable_area = usable_area;
}
static void
LABWC_src_layers_c_handle_output_destroy(struct wl_listener *listener, void *data)
{
	struct lab_layer_surface *layer =
		wl_container_of(listener, layer, output_destroy);
	layer->scene_layer_surface->layer_surface->output = NULL;
	wlr_layer_surface_v1_destroy(layer->scene_layer_surface->layer_surface);
}
static inline bool
LABWC_src_layers_c_has_exclusive_interactivity(struct wlr_scene_layer_surface_v1 *scene)
{
	return scene->layer_surface->current.keyboard_interactive
		== ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE;
}
static void
LABWC_src_layers_c_try_to_focus_next_layer_or_toplevel(void)
{
	struct seat *seat = &server.seat;
	struct output *output = output_nearest_to_cursor();
	if (!output_is_usable(output)) {
		goto no_output;
	}
	enum zwlr_layer_shell_v1_layer overlay = ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY;
	enum zwlr_layer_shell_v1_layer top = ZWLR_LAYER_SHELL_V1_LAYER_TOP;
	for (size_t i = overlay; i >= top; i--) {
		struct wlr_scene_tree *tree = output->layer_tree[i];
		struct wlr_scene_node *node;
		wl_list_for_each_reverse(node, &tree->children, link) {
			struct lab_layer_surface *layer = node_layer_surface_from_node(node);
			struct wlr_scene_layer_surface_v1 *scene = layer->scene_layer_surface;
			struct wlr_layer_surface_v1 *layer_surface = scene->layer_surface;
			if (!layer_surface->surface->mapped) {
				continue;
			}
			if (LABWC_src_layers_c_has_exclusive_interactivity(scene)) {
				seat_set_focus_layer(seat, layer_surface);
				return;
			}
		}
	}
no_output:
	if (seat->focused_layer) {
		seat_set_focus_layer(seat, NULL);
	}
}
static bool
LABWC_src_layers_c_focused_layer_has_exclusive_interactivity(struct seat *seat)
{
	if (!seat->focused_layer) {
		return false;
	}
	return seat->focused_layer->current.keyboard_interactive ==
		ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE;
}
static bool
LABWC_src_layers_c_has_precedence(struct seat *seat, enum zwlr_layer_shell_v1_layer layer)
{
	if (!seat->focused_layer) {
		return true;
	}
	if (!LABWC_src_layers_c_focused_layer_has_exclusive_interactivity(seat)) {
		return true;
	}
	if (layer >= seat->focused_layer->current.layer) {
		return true;
	}
	return false;
}
void
layer_try_set_focus(struct seat *seat, struct wlr_layer_surface_v1 *layer_surface)
{
	switch (layer_surface->current.keyboard_interactive) {
	case ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE:
		if (LABWC_src_layers_c_has_precedence(seat, layer_surface->current.layer)) {
			seat_set_focus_layer(seat, layer_surface);
		}
		break;
	case ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND:
		if (!LABWC_src_layers_c_focused_layer_has_exclusive_interactivity(seat)) {
			seat_set_focus_layer(seat, layer_surface);
		}
		break;
	case ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE:
		if (seat->focused_layer == layer_surface) {
			LABWC_src_layers_c_try_to_focus_next_layer_or_toplevel();
		}
		break;
	}
}
static bool
LABWC_src_layers_c_is_on_demand(struct wlr_layer_surface_v1 *layer_surface)
{
	return layer_surface->current.keyboard_interactive ==
		ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND;
}
static void
LABWC_src_layers_c_handle_surface_commit(struct wl_listener *listener, void *data)
{
	struct lab_layer_surface *layer =
		wl_container_of(listener, layer, surface_commit);
	struct wlr_layer_surface_v1 *layer_surface =
		layer->scene_layer_surface->layer_surface;
	struct wlr_output *wlr_output =
		layer->scene_layer_surface->layer_surface->output;
	if (!wlr_output) {
		return;
	}
	uint32_t committed = layer_surface->current.committed;
	struct output *output = (struct output *)wlr_output->data;
	if (committed & WLR_LAYER_SURFACE_V1_STATE_LAYER) {
		struct wlr_scene_node *node =
			&layer->scene_layer_surface->tree->node;

		wlr_scene_node_reparent(node,
			output->layer_tree[layer_surface->current.layer]);
		/* A layer change is a fresh start: a panel hidden for a
		 * fullscreen view must come back when it is promoted for the
		 * fullscreen reveal, and the new layer's visibility policy
		 * decides everything else. */
		wlr_scene_node_set_enabled(node, true);
		desktop_update_top_layer_visibility();
	}
	if (committed & WLR_LAYER_SURFACE_V1_STATE_KEYBOARD_INTERACTIVITY) {
		if (LABWC_src_layers_c_is_on_demand(layer_surface)) {
			struct seat *seat = &server.seat;
			if (seat->focused_layer == layer_surface) {
				LABWC_src_layers_c_try_to_focus_next_layer_or_toplevel();
			}
			goto out;
		}
		struct seat *seat = &server.seat;
		layer_try_set_focus(seat, layer_surface);
	}
out:
	if (committed || layer->mapped != layer_surface->surface->mapped) {
		layer->mapped = layer_surface->surface->mapped;
		output_update_usable_area(output);
		cursor_update_focus();
	}
}
static void
LABWC_src_layers_c_handle_node_destroy(struct wl_listener *listener, void *data)
{
	struct lab_layer_surface *layer =
		wl_container_of(listener, layer, node_destroy);
	struct seat *seat = &server.seat;
	if (layer->layer_surface == seat->focused_layer) {
		seat_set_focus_layer(seat, NULL);
	}
	layer->scene_layer_surface = NULL;
	struct wlr_xdg_popup *popup, *tmp;
	wl_list_for_each_safe(popup, tmp, &layer->layer_surface->popups, link) {
		wlr_xdg_popup_destroy(popup);
	}
	wl_list_remove(&layer->map.link);
	wl_list_remove(&layer->unmap.link);
	wl_list_remove(&layer->surface_commit.link);
	wl_list_remove(&layer->new_popup.link);
	wl_list_remove(&layer->output_destroy.link);
	wl_list_remove(&layer->node_destroy.link);
	free(layer);
}
static void
LABWC_src_layers_c_handle_unmap(struct wl_listener *listener, void *data)
{
	struct lab_layer_surface *layer = wl_container_of(listener, layer, unmap);
	struct wlr_layer_surface_v1 *layer_surface =
		layer->scene_layer_surface->layer_surface;
	layer->being_unmapped = true;
	if (layer_surface->output) {
		output_update_usable_area(layer_surface->output->data);
	}
	struct seat *seat = &server.seat;
	if (seat->focused_layer == layer_surface) {
		LABWC_src_layers_c_try_to_focus_next_layer_or_toplevel();
	}
	cursor_update_focus();
	layer->being_unmapped = false;
}
static bool
LABWC_src_layers_c_is_above_toplevels(struct wlr_layer_surface_v1 *layer_surface)
{
	return layer_surface->current.layer >= ZWLR_LAYER_SHELL_V1_LAYER_TOP;
}
static void
LABWC_src_layers_c_handle_map(struct wl_listener *listener, void *data)
{
	struct lab_layer_surface *layer = wl_container_of(listener, layer, map);
	struct wlr_layer_surface_v1 *layer_surface =
		layer->scene_layer_surface->layer_surface;
	struct wlr_output *wlr_output = layer_surface->output;
	if (wlr_output) {
		output_update_usable_area(wlr_output->data);
	}
	if (!LABWC_src_layers_c_is_above_toplevels(layer_surface) && LABWC_src_layers_c_is_on_demand(layer_surface)) {
		return;
	}
	struct seat *seat = &server.seat;
	layer_try_set_focus(seat, layer->scene_layer_surface->layer_surface);
}
static bool
LABWC_src_layers_c_surface_is_focused(struct seat *seat, struct wlr_surface *surface)
{
	return seat->wlr_seat->keyboard_state.focused_surface == surface;
}
static void
LABWC_src_layers_c_handle_popup_destroy(struct wl_listener *listener, void *data)
{
	struct lab_layer_popup *popup =
		wl_container_of(listener, popup, destroy);
	struct seat *seat = &server.seat;
	struct wlr_xdg_popup *_popup, *tmp;
	wl_list_for_each_safe(_popup, tmp, &popup->wlr_popup->base->popups, link) {
		wlr_xdg_popup_destroy(_popup);
	}
	wl_list_remove(&popup->destroy.link);
	wl_list_remove(&popup->new_popup.link);
	wl_list_remove(&popup->reposition.link);
	if (popup->commit.notify) {
		wl_list_remove(&popup->commit.link);
	}
	if (LABWC_src_layers_c_surface_is_focused(seat, popup->wlr_popup->base->surface)) {
		if (popup->parent_was_focused && popup->wlr_popup->parent) {
			seat_force_focus_surface(seat, popup->wlr_popup->parent);
		} else {
			desktop_focus_topmost_view();
		}
	}
	cursor_update_focus();
	free(popup);
}
static void
LABWC_src_layers_c_handle_popup_commit(struct wl_listener *listener, void *data)
{
	struct lab_layer_popup *popup =
		wl_container_of(listener, popup, commit);
	if (popup->wlr_popup->base->initial_commit) {
		wlr_xdg_popup_unconstrain_from_box(popup->wlr_popup,
			&popup->output_toplevel_sx_box);
		wl_list_remove(&popup->commit.link);
		popup->commit.notify = NULL;
		struct seat *seat = &server.seat;
		bool requesting_grab = !!popup->wlr_popup->seat;
		if (requesting_grab) {
			if (LABWC_src_layers_c_surface_is_focused(seat, popup->wlr_popup->parent)) {
				popup->parent_was_focused = true;
			}
			seat_force_focus_surface(seat, popup->wlr_popup->base->surface);
		}
	}
}
static void
LABWC_src_layers_c_handle_popup_reposition(struct wl_listener *listener, void *data)
{
	struct lab_layer_popup *popup =
		wl_container_of(listener, popup, reposition);
	wlr_xdg_popup_unconstrain_from_box(popup->wlr_popup,
		&popup->output_toplevel_sx_box);
}
static void LABWC_src_layers_c_handle_popup_new_popup(struct wl_listener *listener, void *data);
static struct lab_layer_popup *
LABWC_src_layers_c_create_popup(struct wlr_xdg_popup *wlr_popup,
		struct wlr_scene_tree *parent)
{
	struct lab_layer_popup *popup = znew(*popup);
	popup->wlr_popup = wlr_popup;
	popup->scene_tree =
		wlr_scene_xdg_surface_create(parent, wlr_popup->base);
	die_if_null(popup->scene_tree);
	wlr_popup->base->surface->data = popup->scene_tree;
	node_descriptor_create(&popup->scene_tree->node,
		LAB_NODE_LAYER_POPUP,   NULL, popup);
	popup->destroy.notify = LABWC_src_layers_c_handle_popup_destroy;
	wl_signal_add(&wlr_popup->events.destroy, &popup->destroy);
	popup->new_popup.notify = LABWC_src_layers_c_handle_popup_new_popup;
	wl_signal_add(&wlr_popup->base->events.new_popup, &popup->new_popup);
	popup->commit.notify = LABWC_src_layers_c_handle_popup_commit;
	wl_signal_add(&wlr_popup->base->surface->events.commit, &popup->commit);
	popup->reposition.notify = LABWC_src_layers_c_handle_popup_reposition;
	wl_signal_add(&wlr_popup->events.reposition, &popup->reposition);
	return popup;
}
static void
LABWC_src_layers_c_handle_popup_new_popup(struct wl_listener *listener, void *data)
{
	struct lab_layer_popup *lab_layer_popup =
		wl_container_of(listener, lab_layer_popup, new_popup);
	struct wlr_xdg_popup *wlr_popup = data;
	struct lab_layer_popup *new_popup = LABWC_src_layers_c_create_popup(wlr_popup,
		lab_layer_popup->scene_tree);
	new_popup->output_toplevel_sx_box =
		lab_layer_popup->output_toplevel_sx_box;
}
static void
LABWC_src_layers_c_move_popup_to_top_layer(struct lab_layer_surface *toplevel,
		struct lab_layer_popup *popup)
{
	struct wlr_output *wlr_output =
		toplevel->scene_layer_surface->layer_surface->output;
	struct output *output = (struct output *)wlr_output->data;
	struct wlr_box box = { 0 };
	wlr_output_layout_get_box(server.output_layout, wlr_output, &box);
	int lx = toplevel->scene_layer_surface->tree->node.x + box.x;
	int ly = toplevel->scene_layer_surface->tree->node.y + box.y;
	struct wlr_scene_node *node = &popup->scene_tree->node;
	wlr_scene_node_reparent(node, output->layer_popup_tree);
	wlr_scene_node_set_position(&output->layer_popup_tree->node, lx, ly);
}
static void
LABWC_src_layers_c_handle_new_popup(struct wl_listener *listener, void *data)
{
	struct lab_layer_surface *toplevel =
		wl_container_of(listener, toplevel, new_popup);
	struct wlr_xdg_popup *wlr_popup = data;
	struct wlr_scene_layer_surface_v1 *surface = toplevel->scene_layer_surface;
	struct output *output = surface->layer_surface->output->data;
	int lx, ly;
	wlr_scene_node_coords(&surface->tree->node, &lx, &ly);
	struct wlr_box output_box = { 0 };
	wlr_output_layout_get_box(server.output_layout,
		output->wlr_output, &output_box);
	struct wlr_box output_toplevel_sx_box = {
		.x = output_box.x - lx,
		.y = output_box.y - ly,
		.width = output_box.width,
		.height = output_box.height,
	};
	struct lab_layer_popup *popup =
		LABWC_src_layers_c_create_popup(wlr_popup, surface->tree);
	popup->output_toplevel_sx_box = output_toplevel_sx_box;
	/* Every layer popup lives in the popup tree above all four layer
	 * trees, so a bar menu opened over an overlay HUD (the jthub hub) is
	 * not hidden behind it.  A seat only ever has one popup grab, so the
	 * shared tree's origin cannot be clobbered by a second popup in
	 * practice. */
	LABWC_src_layers_c_move_popup_to_top_layer(toplevel, popup);
}
static void
LABWC_src_layers_c_handle_new_layer_surface(struct wl_listener *listener, void *data)
{
	struct wlr_layer_surface_v1 *layer_surface = data;
	if (!layer_surface->output) {
		struct output *output = output_nearest_to_cursor();
		if (!output || !output->scene_output) {
			wlr_layer_surface_v1_destroy(layer_surface);
			return;
		}
		layer_surface->output = output->wlr_output;
	}
	struct lab_layer_surface *surface = znew(*surface);
	surface->layer_surface = layer_surface;
	struct output *output = layer_surface->output->data;
	struct wlr_scene_tree *selected_layer =
		output->layer_tree[layer_surface->current.layer];
	surface->scene_layer_surface = wlr_scene_layer_surface_v1_create(
		selected_layer, layer_surface);
	die_if_null(surface->scene_layer_surface);
	layer_surface->surface->data = surface->scene_layer_surface->tree;
	node_descriptor_create(&surface->scene_layer_surface->tree->node,
		LAB_NODE_LAYER_SURFACE,   NULL, surface);
	surface->scene_layer_surface->layer_surface = layer_surface;
	surface->surface_commit.notify = LABWC_src_layers_c_handle_surface_commit;
	wl_signal_add(&layer_surface->surface->events.commit,
		&surface->surface_commit);
	surface->map.notify = LABWC_src_layers_c_handle_map;
	wl_signal_add(&layer_surface->surface->events.map, &surface->map);
	surface->unmap.notify = LABWC_src_layers_c_handle_unmap;
	wl_signal_add(&layer_surface->surface->events.unmap, &surface->unmap);
	surface->new_popup.notify = LABWC_src_layers_c_handle_new_popup;
	wl_signal_add(&layer_surface->events.new_popup, &surface->new_popup);
	surface->output_destroy.notify = LABWC_src_layers_c_handle_output_destroy;
	wl_signal_add(&layer_surface->output->events.destroy,
		&surface->output_destroy);
	surface->node_destroy.notify = LABWC_src_layers_c_handle_node_destroy;
	wl_signal_add(&surface->scene_layer_surface->tree->node.events.destroy,
		&surface->node_destroy);
}
void
layers_init(void)
{
	server.layer_shell = wlr_layer_shell_v1_create(server.wl_display,
		LAB_LAYERSHELL_VERSION);
	server.new_layer_surface.notify = LABWC_src_layers_c_handle_new_layer_surface;
	wl_signal_add(&server.layer_shell->events.new_surface,
		&server.new_layer_surface);
}
void
layers_finish(void)
{
	wl_list_remove(&server.new_layer_surface.link);
}
#undef LAB_LAYERSHELL_VERSION
struct rcxml rc = { 0 };
struct server server = { 0 };
static const struct option LABWC_src_main_c_long_options[] = {
	{"config-dir", required_argument, NULL, 'C'},
	{"exit", no_argument, NULL, 'e'},
	{"help", no_argument, NULL, 'h'},
	{"startup", required_argument, NULL, 's'},
	{"session", required_argument, NULL, 'S'},
	{"title", required_argument, NULL, 't'},
	{"version", no_argument, NULL, 'v'},
	{0, 0, 0, 0}
};
static const char LABWC_src_main_c_labwc_usage[] =
"Usage: jtlabwc [options...]\n"
"  -C, --config-dir <dir>   Specify config directory\n"
"  -e, --exit               Exit the compositor\n"
"  -h, --help               Show help message and quit\n"
"  -s, --startup <command>  Run command on startup\n"
"  -S, --session <command>  Run command on startup and terminate on exit\n"
"  -t, --title <fmtstr>     Specify title to use when running in a window\n"
"  -v, --version            Show version number and quit\n"
"  rainbow, --rainbow       Cycle the accent through the hue wheel\n";
/* Accept both spellings as positional launch arguments and remove them before
 * getopt_long(), which would otherwise reject them. */
static bool
jtlabwc_strip_rainbow_arg(int *argc, char **argv)
{
	bool rainbow = false;
	int out = 1;
	for (int in = 1; in < *argc; in++) {
		if (!strcmp(argv[in], "rainbow")
				|| !strcmp(argv[in], "--rainbow")) {
			rainbow = true;
			continue;
		}
		argv[out++] = argv[in];
	}
	argv[out] = NULL;
	*argc = out;
	return rainbow;
}
static void
LABWC_src_main_c_usage(void)
{
	printf("%s", LABWC_src_main_c_labwc_usage);
	exit(0);
}
static void
LABWC_src_main_c_print_version(void)
{
	#define FEATURE_ENABLED(feature) (HAVE_##feature ? "+" : "-")
	printf("jtlabwc %s (%sxwayland) wlroots-%d.%d.%d\n",
		LABWC_VERSION,
		FEATURE_ENABLED(XWAYLAND),
		wlr_version_get_major(),
		wlr_version_get_minor(),
		wlr_version_get_micro()
	);
	#undef FEATURE_ENABLED
}
static void
LABWC_src_main_c_die_on_detecting_suid(void)
{
	if (geteuid() != 0 && getegid() != 0) {
		return;
	}
	if (getuid() == geteuid() && getgid() == getegid()) {
		return;
	}
	exit(EXIT_FAILURE);
}
static void
LABWC_src_main_c_die_on_no_fonts(void)
{
	PangoContext *context = pango_font_map_create_context(
		pango_cairo_font_map_get_default());
	font_no_antialias(context);
	PangoLayout *layout = pango_layout_new(context);
	pango_layout_set_text(layout, "abcdefg", -1);
	int nr_unknown_glyphs = pango_layout_get_unknown_glyphs_count(layout);
	g_object_unref(layout);
	g_object_unref(context);
	if (nr_unknown_glyphs > 0) {
		exit(EXIT_FAILURE);
	}
	pango_cairo_font_map_set_default(NULL);
}
static void
LABWC_src_main_c_send_signal_to_labwc_pid(int signal)
{
	char *labwc_pid = getenv("LABWC_PID");
	if (!labwc_pid) {
		exit(EXIT_FAILURE);
	}
	int pid = (int)strtol(labwc_pid, NULL, 10);
	/* A negative pid would signal a whole process group (kill(-1, ...)
	 * signals every process we are allowed to signal). */
	if (pid <= 0) {
		exit(EXIT_FAILURE);
	}
	kill(pid, signal);
}
struct LABWC_src_main_c_idle_ctx {
	const char *primary_client;
	const char *startup_cmd;
};
static void
LABWC_src_main_c_idle_callback(void *data)
{
	struct LABWC_src_main_c_idle_ctx *ctx = data;
	if (ctx->primary_client) {
		server.primary_client_pid = spawn_primary_client(ctx->primary_client);
		if (server.primary_client_pid < 0) {
			wl_display_terminate(server.wl_display);
			return;
		}
	}
	session_autostart_init();
	if (ctx->startup_cmd) {
		spawn_async_no_shell(ctx->startup_cmd);
	}
}
#undef FEATURE_ENABLED
static void
LABWC_src_node_c_handle_node_destroy(struct wl_listener *listener, void *data)
{
	struct node_descriptor *node_descriptor =
		wl_container_of(listener, node_descriptor, destroy);
	if (node_type_contains(LAB_NODE_BUTTON, node_descriptor->type)) {
		ssd_button_free(node_descriptor->data);
	}
	wl_list_remove(&node_descriptor->destroy.link);
	free(node_descriptor);
}
void
node_descriptor_create(struct wlr_scene_node *scene_node,
		enum lab_node_type type, struct view *view, void *data)
{
	struct node_descriptor *node_descriptor = znew(*node_descriptor);
	node_descriptor->type = type;
	node_descriptor->view = view;
	node_descriptor->data = data;
	node_descriptor->destroy.notify = LABWC_src_node_c_handle_node_destroy;
	wl_signal_add(&scene_node->events.destroy, &node_descriptor->destroy);
	scene_node->data = node_descriptor;
}
struct view *
node_view_from_node(struct wlr_scene_node *wlr_scene_node)
{
	assert(wlr_scene_node->data);
	struct node_descriptor *node_descriptor = wlr_scene_node->data;
	return node_descriptor->view;
}
struct lab_layer_surface *
node_layer_surface_from_node(struct wlr_scene_node *wlr_scene_node)
{
	assert(wlr_scene_node->data);
	struct node_descriptor *node_descriptor = wlr_scene_node->data;
	assert(node_descriptor->type == LAB_NODE_LAYER_SURFACE);
	return (struct lab_layer_surface *)node_descriptor->data;
}
struct menuitem *
node_menuitem_from_node(struct wlr_scene_node *wlr_scene_node)
{
	assert(wlr_scene_node->data);
	struct node_descriptor *node_descriptor = wlr_scene_node->data;
	assert(node_descriptor->type == LAB_NODE_MENUITEM);
	return (struct menuitem *)node_descriptor->data;
}
struct ssd_button *
node_try_ssd_button_from_node(struct wlr_scene_node *wlr_scene_node)
{
	assert(wlr_scene_node->data);
	struct node_descriptor *node_descriptor = wlr_scene_node->data;
	if (node_type_contains(LAB_NODE_BUTTON, node_descriptor->type)) {
		return (struct ssd_button *)node_descriptor->data;
	}
	return NULL;
}
void
output_state_init(struct output *output)
{
	wlr_output_state_init(&output->pending);
	struct wlr_output_configuration_v1 *backup_config =
		wlr_output_configuration_v1_create();
	if (!backup_config) {
		return;
	}
	struct wlr_output_configuration_head_v1 *backup_head =
		wlr_output_configuration_head_v1_create(
			backup_config, output->wlr_output);
	if (backup_head) {
		wlr_output_head_v1_state_apply(&backup_head->state, &output->pending);
	}
	wlr_output_configuration_v1_destroy(backup_config);
}
bool
output_state_commit(struct output *output)
{
	bool committed =
		wlr_output_commit_state(output->wlr_output, &output->pending);
	if (committed) {
		wlr_output_state_finish(&output->pending);
		wlr_output_state_init(&output->pending);
	}
	return committed;
}
#if !WLR_HAS_DRM_BACKEND
	#define wlr_output_is_drm(output) (false)
#endif
bool
output_get_tearing_allowance(struct output *output)
{
#ifdef FULLSCREEN_TEARING
	if (!rc.allow_tearing) {
		return false;
	}
	struct view *view = server.active_view;
	if (!view || view->output != output) {
		return false;
	}
	if (rc.allow_tearing == LAB_TEARING_ENABLED) {
		if (view->force_tearing == LAB_STATE_UNSPECIFIED) {
			return view->tearing_hint;
		} else {
			return view->force_tearing == LAB_STATE_ENABLED;
		}
	}
	if (!view->fullscreen) {
		return false;
	}
	if (view->force_tearing == LAB_STATE_UNSPECIFIED) {
		return view->tearing_hint ||
			rc.allow_tearing == LAB_TEARING_FULLSCREEN_FORCED;
	}
	return view->force_tearing == LAB_STATE_ENABLED;
#else
	(void)output;
	return false;
#endif
}
static void
LABWC_src_output_c_handle_output_frame(struct wl_listener *listener, void *data)
{
	struct output *output = wl_container_of(listener, output, frame);
	if (!output_is_usable(output)) {
		return;
	}
#if WLR_HAS_SESSION
	if (server.session && !server.session->active) {
		return;
	}
#endif
	struct wlr_scene_output *scene_output = output->scene_output;
	struct wlr_output_state *pending = &output->pending;
	if (!wlr_scene_output_needs_frame(scene_output)) {
		return;
	}
	pending->tearing_page_flip = output_get_tearing_allowance(output);
	if (!lab_wlr_scene_output_commit(scene_output, pending)) {
		/*
		 * Commit failed (for example a page-flip is already pending).
		 * Request another frame so we retry; the DRM backend will also
		 * send a frame event on page-flip completion.
		 */
		wlr_output_schedule_frame(output->wlr_output);
		return;
	}
	struct timespec now = { 0 };
	clock_gettime(CLOCK_MONOTONIC, &now);
	wlr_scene_output_send_frame_done(scene_output, &now);
}
static void
LABWC_src_output_c_handle_output_destroy(struct wl_listener *listener, void *data)
{
	struct output *output = wl_container_of(listener, output, destroy);
	struct seat *seat = &server.seat;
	if (seat->overlay.active.output == output) {
		overlay_finish(seat);
	}
	if (output->scene_output) {
		wlr_scene_output_destroy(output->scene_output);
		output->scene_output = NULL;
	}
	wl_list_remove(&output->link);
	wl_list_remove(&output->frame.link);
	wl_list_remove(&output->destroy.link);
	wl_list_remove(&output->request_state.link);
	seat_output_layout_changed(seat);
	for (size_t i = 0; i < ARRAY_SIZE(output->layer_tree); i++) {
		wlr_scene_node_destroy(&output->layer_tree[i]->node);
	}
	wlr_scene_node_destroy(&output->layer_popup_tree->node);
	wlr_scene_node_destroy(&output->session_lock_tree->node);
	struct view *view;
	wl_list_for_each(view, &server.views, link) {
		if (view->output == output) {
			view_on_output_destroy(view);
		}
	}
	wlr_output_state_finish(&output->pending);
	output->wlr_output->data = NULL;
	if (wl_list_empty(&server.outputs) && wlr_output_is_wl(output->wlr_output)) {
		wl_display_terminate(server.wl_display);
	}
	free(output);
}
static void
LABWC_src_output_c_handle_output_request_state(struct wl_listener *listener, void *data)
{
	struct output *output = wl_container_of(listener, output, request_state);
	const struct wlr_output_event_request_state *event = data;
	if (event->state->committed == WLR_OUTPUT_STATE_MODE) {
		switch (event->state->mode_type) {
		case WLR_OUTPUT_STATE_MODE_FIXED:
			wlr_output_state_set_mode(&output->pending,
				event->state->mode);
			break;
		case WLR_OUTPUT_STATE_MODE_CUSTOM:
			wlr_output_state_set_custom_mode(&output->pending,
				event->state->custom_mode.width,
				event->state->custom_mode.height,
				event->state->custom_mode.refresh);
			break;
		}
		wlr_output_schedule_frame(output->wlr_output);
		return;
	}
	if (!wlr_output_commit_state(output->wlr_output, event->state)) {
	}
}
static void LABWC_src_output_c_do_output_layout_change(void);
static void
LABWC_src_output_c_add_output_to_layout(struct output *output)
{
	struct wlr_output *wlr_output = output->wlr_output;
	/* A persisted position (position.conf) wins over auto placement. */
	int persisted_x = 0, persisted_y = 0;
	struct wlr_output_layout_output *layout_output;
	if (jtlabwc_position_for_output(wlr_output->name,
			&persisted_x, &persisted_y)) {
		layout_output = wlr_output_layout_add(server.output_layout,
			wlr_output, persisted_x, persisted_y);
	} else {
		layout_output =
			wlr_output_layout_add_auto(server.output_layout, wlr_output);
	}
	if (!layout_output) {
		return;
	}
	if (!output->scene_output) {
		output->scene_output =
			wlr_scene_output_create(server.scene, wlr_output);
		if (!output->scene_output) {
			return;
		}
		wlr_scene_output_layout_add_output(server.scene_layout,
			layout_output, output->scene_output);
	}
	wlr_ext_workspace_group_handle_v1_output_enter(
		server.workspaces.ext_group, output->wlr_output);
	if (server.session_lock_manager->locked) {
		session_lock_output_create(server.session_lock_manager, output);
	}
}
static bool
LABWC_src_output_c_output_test_auto(struct wlr_output *wlr_output, struct wlr_output_state *state,
		bool is_client_request)
{
	if (is_client_request && (state->mode
			|| state->custom_mode.width
			|| state->custom_mode.height
			|| state->custom_mode.refresh)) {
		return wlr_output_test_state(wlr_output, state);
	}
	struct wlr_output_mode *preferred_mode =
		wlr_output_preferred_mode(wlr_output);
	if (preferred_mode) {
		wlr_output_state_set_mode(state, preferred_mode);
		if (wlr_output_test_state(wlr_output, state)) {
			return true;
		}
	}
	struct wlr_output_mode *mode;
	wl_list_for_each(mode, &wlr_output->modes, link) {
		if (mode == preferred_mode) {
			continue;
		}
		wlr_output_state_set_mode(state, mode);
		if (wlr_output_test_state(wlr_output, state)) {
			return true;
		}
	}
	state->committed &= ~(uint32_t)WLR_OUTPUT_STATE_MODE;
	return wlr_output_test_state(wlr_output, state);
}
static void
LABWC_src_output_c_configure_new_output(struct output *output)
{
	struct wlr_output *wlr_output = output->wlr_output;
	wlr_output_state_set_enabled(&output->pending, true);
	/* Prefer the persisted resolution/frame rate (resolution.conf and
	 * framerate.conf) when the output offers a matching mode; fall back
	 * to the usual preferred-mode selection when it does not test ok. */
	bool mode_configured = false;
	struct wlr_output_mode *persisted_mode =
		jtlabwc_persisted_mode(wlr_output);
	if (persisted_mode) {
		wlr_output_state_set_mode(&output->pending, persisted_mode);
		mode_configured =
			wlr_output_test_state(wlr_output, &output->pending);
	}
	if (!mode_configured &&
			!LABWC_src_output_c_output_test_auto(wlr_output,
				&output->pending, false)) {
		wlr_output_state_set_enabled(&output->pending, false);
		return;
	}
	/* Persisted orientation (orientation.conf) and scale (scaling.conf)
	 * are applied before the first commit; outputs added later, e.g. on
	 * hotplug, pick them up the same way. */
	int persisted_transform =
		jtlabwc_orientation_for_output(wlr_output->name);
	if (persisted_transform >= 0) {
		wlr_output_state_set_transform(&output->pending,
			(enum wl_output_transform)persisted_transform);
	}
	double persisted_scale = jtlabwc_scaling_for_output(wlr_output->name);
	if (persisted_scale > 0.0) {
		wlr_output_state_set_scale(&output->pending,
			(float)persisted_scale);
	}
	server.pending_output_layout_change++;
	LABWC_src_output_c_add_output_to_layout(output);
	server.pending_output_layout_change--;
	wlr_output_schedule_frame(wlr_output);
	lab_wlr_scene_output_commit(output->scene_output, &output->pending);
	wlr_output_effective_resolution(wlr_output,
		&output->usable_area.width, &output->usable_area.height);
}
static uint64_t
LABWC_src_output_c_get_unused_output_id_bit(void)
{
	uint64_t used_id_bits = 0;
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		used_id_bits |= output->id_bit;
	}
	if (used_id_bits == UINT64_MAX) {
		return 0;
	}
	uint64_t id_bit = server.next_output_id_bit;
	assert(__builtin_popcountll(id_bit) == 1);
	while ((id_bit & used_id_bits) != 0) {
		id_bit = (id_bit << 1) | (id_bit >> 63);
	}
	server.next_output_id_bit = (id_bit << 1) | (id_bit >> 63);
	return id_bit;
}
static void
LABWC_src_output_c_handle_new_output(struct wl_listener *listener, void *data)
{
	struct wlr_output *wlr_output = data;
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		if (output->wlr_output == wlr_output) {
			return;
		}
	}
	uint64_t id_bit = LABWC_src_output_c_get_unused_output_id_bit();
	if (!id_bit) {
		return;
	}
	if (wlr_output_is_wl(wlr_output)) {
		GString *title = g_string_new(server.title_fmt);
		g_string_replace(title, "%o", wlr_output->name, 0);
		wlr_wl_output_set_title(wlr_output, title->str);
		g_string_free(title, TRUE);
		wlr_wl_output_set_app_id(wlr_output, "jtlabwc");
	}
#if WLR_HAS_DRM_BACKEND
	if (server.drm_lease_manager && wlr_output_is_drm(wlr_output)) {
		wlr_drm_lease_v1_manager_offer_output(
			server.drm_lease_manager, wlr_output);
	}
#endif
	if (wlr_output->non_desktop) {
		return;
	}
	if (!wlr_output_init_render(wlr_output, server.allocator,
			server.renderer)) {
		return;
	}
	output = znew(*output);
	output->wlr_output = wlr_output;
	wlr_output->data = output;
	output->id_bit = id_bit;
	output_state_init(output);
	wl_list_insert(&server.outputs, &output->link);
	output->destroy.notify = LABWC_src_output_c_handle_output_destroy;
	wl_signal_add(&wlr_output->events.destroy, &output->destroy);
	output->frame.notify = LABWC_src_output_c_handle_output_frame;
	wl_signal_add(&wlr_output->events.frame, &output->frame);
	output->request_state.notify = LABWC_src_output_c_handle_output_request_state;
	wl_signal_add(&wlr_output->events.request_state, &output->request_state);
	for (size_t i = 0; i < ARRAY_SIZE(output->layer_tree); i++) {
		output->layer_tree[i] =
			lab_wlr_scene_tree_create(&server.scene->tree);
	}
	output->layer_popup_tree = lab_wlr_scene_tree_create(&server.scene->tree);
	output->session_lock_tree = lab_wlr_scene_tree_create(&server.scene->tree);
	wlr_scene_node_lower_to_bottom(&output->layer_tree[1]->node);
	wlr_scene_node_lower_to_bottom(&output->layer_tree[0]->node);
	struct wlr_scene_node *menu_node = &server.menu_tree->node;
	wlr_scene_node_place_below(&output->layer_tree[2]->node, menu_node);
	wlr_scene_node_place_below(&output->layer_tree[3]->node, menu_node);
	wlr_scene_node_place_below(&output->layer_popup_tree->node, menu_node);
	wlr_scene_node_raise_to_top(&output->session_lock_tree->node);
	if (rc.auto_enable_outputs || !wlr_output_is_drm(wlr_output)) {
		LABWC_src_output_c_configure_new_output(output);
	}
	LABWC_src_output_c_do_output_layout_change();
}
static void LABWC_src_output_c_output_manager_init(void);
void
output_init(void)
{
	server.gamma_control_manager_v1 =
		wlr_gamma_control_manager_v1_create(server.wl_display);
	wlr_scene_set_gamma_control_manager_v1(server.scene,
		server.gamma_control_manager_v1);
	server.new_output.notify = LABWC_src_output_c_handle_new_output;
	wl_signal_add(&server.backend->events.new_output, &server.new_output);
	server.output_layout = wlr_output_layout_create(server.wl_display);
	if (!server.output_layout) {
		exit(EXIT_FAILURE);
	}
	server.scene_layout = wlr_scene_attach_output_layout(server.scene,
		server.output_layout);
	if (!server.scene_layout) {
		exit(EXIT_FAILURE);
	}
	wlr_xdg_output_manager_v1_create(server.wl_display,
		server.output_layout);
	wl_list_init(&server.outputs);
	server.next_output_id_bit = (1 << 0);
	LABWC_src_output_c_output_manager_init();
}
static void LABWC_src_output_c_output_manager_finish(void);
void
output_finish(void)
{
	wl_list_remove(&server.new_output.link);
	LABWC_src_output_c_output_manager_finish();
}
static void
LABWC_src_output_c_output_update_for_layout_change(void)
{
	output_update_all_usable_areas(  true);
	session_lock_update_for_layout_change();
	wlr_cursor_move(server.seat.cursor, NULL, 0, 0);
	cursor_update_image(&server.seat);
}
static bool
LABWC_src_output_c_output_config_apply(struct wlr_output_configuration_v1 *config)
{
	bool success = true;
	server.pending_output_layout_change++;
	struct wlr_output_configuration_head_v1 *head;
	wl_list_for_each(head, &config->heads, link) {
		struct wlr_output *o = head->state.output;
		struct output *output = output_from_wlr_output(o);
		struct wlr_output_state *os = &output->pending;
		bool output_enabled = head->state.enabled;
		wlr_output_state_set_enabled(os, output_enabled);
		if (output_enabled) {
			if (head->state.mode) {
				wlr_output_state_set_mode(os, head->state.mode);
			} else {
				wlr_output_state_set_custom_mode(os,
					head->state.custom_mode.width,
					head->state.custom_mode.height,
					head->state.custom_mode.refresh);
			}
			(void)LABWC_src_output_c_output_test_auto(o, os,
				  true);
			wlr_output_state_set_scale(os, head->state.scale);
			wlr_output_state_set_transform(os, head->state.transform);
		}
		if (!output_state_commit(output)) {
			success = false;
			break;
		}
		bool was_in_layout =
			!!wlr_output_layout_get(server.output_layout, o);
		if (output_enabled) {
			if (!was_in_layout) {
				LABWC_src_output_c_add_output_to_layout(output);
			}
			struct wlr_box pos = {0};
			wlr_output_layout_get_box(server.output_layout, o, &pos);
			if (pos.x != head->state.x || pos.y != head->state.y) {
				wlr_output_layout_add(server.output_layout, o,
					head->state.x, head->state.y);
			}
		} else if (was_in_layout) {
			wlr_ext_workspace_group_handle_v1_output_leave(
				server.workspaces.ext_group, output->wlr_output);
			wlr_scene_output_destroy(output->scene_output);
			wlr_output_layout_remove(server.output_layout, o);
			output->scene_output = NULL;
		}
	}
	server.pending_output_layout_change--;
	LABWC_src_output_c_do_output_layout_change();
	return success;
}
static bool
LABWC_src_output_c_verify_output_config_v1(const struct wlr_output_configuration_v1 *config)
{
	const char *err_msg = NULL;
	struct wlr_output_configuration_head_v1 *head;
	wl_list_for_each(head, &config->heads, link) {
		if (!head->state.enabled) {
			continue;
		}
		if (!head->state.mode) {
			int32_t refresh = head->state.custom_mode.refresh;
			if (wlr_output_is_wl(head->state.output) && refresh != 0) {
				err_msg = "Wayland backend refresh rates unsupported";
				goto custom_mode_failed;
			}
		}
		struct wlr_output_state output_state;
		wlr_output_state_init(&output_state);
		wlr_output_head_v1_state_apply(&head->state, &output_state);
		if (!LABWC_src_output_c_output_test_auto(head->state.output, &output_state,
				  true)) {
			wlr_output_state_finish(&output_state);
			return false;
		}
		wlr_output_state_finish(&output_state);
	}
	return true;
custom_mode_failed:
	assert(err_msg);
	return false;
}
static void
LABWC_src_output_c_handle_output_manager_test(struct wl_listener *listener, void *data)
{
	struct wlr_output_configuration_v1 *config = data;
	if (LABWC_src_output_c_verify_output_config_v1(config)) {
		wlr_output_configuration_v1_send_succeeded(config);
	} else {
		wlr_output_configuration_v1_send_failed(config);
	}
	wlr_output_configuration_v1_destroy(config);
}
static void
LABWC_src_output_c_handle_output_manager_apply(struct wl_listener *listener, void *data)
{
	struct wlr_output_configuration_v1 *config = data;
	bool config_is_good = LABWC_src_output_c_verify_output_config_v1(config);
	if (config_is_good && LABWC_src_output_c_output_config_apply(config)) {
		wlr_output_configuration_v1_send_succeeded(config);
	} else {
		wlr_output_configuration_v1_send_failed(config);
	}
	wlr_output_configuration_v1_destroy(config);
	cursor_update_focus();
	cursor_update_image(&server.seat);
}
static struct
wlr_output_configuration_v1 *LABWC_src_output_c_create_output_config(void)
{
	struct wlr_output_configuration_v1 *config =
		wlr_output_configuration_v1_create();
	if (!config) {
		return NULL;
	}
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		struct wlr_output_configuration_head_v1 *head =
			wlr_output_configuration_head_v1_create(config,
				output->wlr_output);
		if (!head) {
			wlr_output_configuration_v1_destroy(config);
			return NULL;
		}
		if (output_is_usable(output)) {
			head->state.x = output->scene_output->x;
			head->state.y = output->scene_output->y;
		}
	}
	return config;
}
static void
LABWC_src_output_c_normalize_output_layout(void)
{
	struct output *output;
	int min_x = INT_MAX;
	int min_y = INT_MAX;
	int count = 0;

	wl_list_for_each(output, &server.outputs, link) {
		struct wlr_box box = {0};
		if (!output->wlr_output->enabled) {
			continue;
		}
		if (!wlr_output_layout_get(server.output_layout, output->wlr_output)) {
			continue;
		}
		wlr_output_layout_get_box(server.output_layout, output->wlr_output, &box);
		if (count == 0 || box.x < min_x) {
			min_x = box.x;
		}
		if (count == 0 || box.y < min_y) {
			min_y = box.y;
		}
		count++;
	}

	if (count == 0) {
		return;
	}

	/* Single monitor: snap to origin so the layout fits the screen exactly.
	 * Multiple monitors: shift to origin to remove wasted space while
	 * preserving their relative arrangement. */
	if (count == 1) {
		min_x = 0;
		min_y = 0;
	}
	if (min_x == 0 && min_y == 0 && count != 1) {
		return;
	}

	wl_list_for_each(output, &server.outputs, link) {
		struct wlr_box box = {0};
		int nx;
		int ny;
		if (!output->wlr_output->enabled) {
			continue;
		}
		if (!wlr_output_layout_get(server.output_layout, output->wlr_output)) {
			continue;
		}
		wlr_output_layout_get_box(server.output_layout, output->wlr_output, &box);
		nx = (count == 1) ? 0 : box.x - min_x;
		ny = (count == 1) ? 0 : box.y - min_y;
		if (box.x != nx || box.y != ny) {
			wlr_output_layout_add(server.output_layout, output->wlr_output, nx, ny);
		}
	}
}

static void
LABWC_src_output_c_do_output_layout_change(void)
{
	if (!server.pending_output_layout_change) {
		server.pending_output_layout_change++;
		LABWC_src_output_c_normalize_output_layout();
		server.pending_output_layout_change--;

		struct wlr_output_configuration_v1 *config =
			LABWC_src_output_c_create_output_config();
		if (config) {
			wlr_output_manager_v1_set_configuration(
				server.output_manager, config);
		} else {
		}
		LABWC_src_output_c_output_update_for_layout_change();
		seat_output_layout_changed(&server.seat);
	}
}
static void
LABWC_src_output_c_handle_output_layout_change(struct wl_listener *listener, void *data)
{
	LABWC_src_output_c_do_output_layout_change();
}
static void
LABWC_src_output_c_output_manager_init(void)
{
	server.output_manager = wlr_output_manager_v1_create(server.wl_display);
	server.output_layout_change.notify = LABWC_src_output_c_handle_output_layout_change;
	wl_signal_add(&server.output_layout->events.change,
		&server.output_layout_change);
	server.output_manager_apply.notify = LABWC_src_output_c_handle_output_manager_apply;
	wl_signal_add(&server.output_manager->events.apply,
		&server.output_manager_apply);
	server.output_manager_test.notify = LABWC_src_output_c_handle_output_manager_test;
	wl_signal_add(&server.output_manager->events.test,
		&server.output_manager_test);
}
static void
LABWC_src_output_c_output_manager_finish(void)
{
	wl_list_remove(&server.output_layout_change.link);
	wl_list_remove(&server.output_manager_apply.link);
	wl_list_remove(&server.output_manager_test.link);
}
struct output *
output_from_wlr_output(struct wlr_output *wlr_output)
{
	/* Every output created here stores itself in wlr_output->data and
	 * clears it on destroy, so the list scan is not needed. */
	return wlr_output ? wlr_output->data : NULL;
}
struct output *
output_from_name(const char *name)
{
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		if (!output_is_usable(output) || !output->wlr_output->name) {
			continue;
		}
		if (!strcasecmp(name, output->wlr_output->name)) {
			return output;
		}
	}
	return NULL;
}
struct output *
output_nearest_to(int lx, int ly)
{
	double closest_x, closest_y;
	wlr_output_layout_closest_point(server.output_layout, NULL, lx, ly,
		&closest_x, &closest_y);
	return output_from_wlr_output(wlr_output_layout_output_at(server.output_layout,
			closest_x, closest_y));
}
struct output *
output_nearest_to_cursor(void)
{
	return output_nearest_to((int)server.seat.cursor->x,
		(int)server.seat.cursor->y);
}
struct output *
output_get_adjacent(struct output *output, enum lab_edge edge, bool wrap)
{
	if (!output_is_usable(output)) {
		return NULL;
	}
	if (!lab_edge_is_cardinal(edge)) {
		return NULL;
	}
	struct wlr_box box = output_usable_area_in_layout_coords(output);
	int lx = box.x + box.width / 2;
	int ly = box.y + box.height / 2;
	struct wlr_output *new_output = NULL;
	struct wlr_output *current_output = output->wlr_output;
	struct wlr_output_layout *layout = server.output_layout;
	new_output = wlr_output_layout_adjacent_output(layout,
		(enum wlr_direction)edge, current_output, lx, ly);
	if (wrap && !new_output) {
		enum lab_edge opposite = lab_edge_invert(edge);
		new_output = wlr_output_layout_farthest_output(layout,
			(enum wlr_direction)opposite, current_output, lx, ly);
	}
	if (!new_output || new_output == current_output) {
		return NULL;
	}
	output = output_from_wlr_output(new_output);
	if (!output_is_usable(output)) {
		return NULL;
	}
	return output;
}
bool
output_is_usable(struct output *output)
{
	return output && output->wlr_output->enabled && output->scene_output;
}
static bool
LABWC_src_output_c_update_usable_area(struct output *output)
{
	struct wlr_box old = output->usable_area;
	layers_arrange(output);
#if HAVE_XWAYLAND
	struct view *view;
	wl_list_for_each(view, &server.views, link) {
		if (view->mapped && view->type == LAB_XWAYLAND_VIEW) {
			xwayland_adjust_usable_area(view,
				server.output_layout,
				output->wlr_output, &output->usable_area);
		}
	}
#endif
	return !wlr_box_equal(&old, &output->usable_area);
}
void
output_update_usable_area(struct output *output)
{
	if (LABWC_src_output_c_update_usable_area(output)) {
#if HAVE_XWAYLAND
		xwayland_update_workarea();
#endif
		desktop_arrange_all_views();
	}
}
void
output_update_all_usable_areas(bool layout_changed)
{
	bool usable_area_changed = false;
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		if (LABWC_src_output_c_update_usable_area(output)) {
			usable_area_changed = true;
		}
	}
	if (usable_area_changed || layout_changed) {
#if HAVE_XWAYLAND
		xwayland_update_workarea();
#endif
		desktop_arrange_all_views();
	}
}
struct wlr_box
output_usable_area_in_layout_coords(struct output *output)
{
	if (!output_is_usable(output)) {
		return (struct wlr_box){0};
	}
	struct wlr_box box = output->usable_area;
	box.x -= output->scene_output->x;
	box.y -= output->scene_output->y;
	return box;
}
void
handle_output_power_manager_set_mode(struct wl_listener *listener, void *data)
{
	struct wlr_output_power_v1_set_mode_event *event = data;
	struct output *output = event->output->data;
	assert(output);
	switch (event->mode) {
	case ZWLR_OUTPUT_POWER_V1_MODE_OFF:
		if (!event->output->enabled) {
			return;
		}
		wlr_output_state_set_enabled(&output->pending, false);
		output_state_commit(output);
		break;
	case ZWLR_OUTPUT_POWER_V1_MODE_ON:
		if (event->output->enabled) {
			return;
		}
		wlr_output_state_set_enabled(&output->pending, true);
		output_state_commit(output);
		cursor_update_image(&server.seat);
		break;
	}
}
#undef wlr_output_is_drm
static void
LABWC_src_overlay_c_show_overlay(struct seat *seat, struct theme_snapping_overlay *overlay_theme,
		struct wlr_box *box)
{
	struct view *view = server.grabbed_view;
	assert(view);
	assert(!seat->overlay.rect);
	struct lab_scene_rect_options opts = {
		.width = box->width,
		.height = box->height,
	};
	if (overlay_theme->bg_enabled) {
		opts.bg_color = overlay_theme->bg_color;
	}
	float *border_colors[3] = {
		overlay_theme->border_color[0],
		overlay_theme->border_color[1],
		overlay_theme->border_color[2],
	};
	if (overlay_theme->border_enabled) {
		opts.border_colors = border_colors;
		opts.nr_borders = 3;
		opts.border_width = overlay_theme->border_width;
	}
	seat->overlay.rect =
		lab_scene_rect_create(server.workspace_tree, &opts);
	struct wlr_scene_node *node = &seat->overlay.rect->tree->node;
	wlr_scene_node_raise_to_top(node);
	wlr_scene_node_set_position(node, box->x, box->y);
}
static struct wlr_box
LABWC_src_overlay_c_get_edge_snap_box(enum lab_edge edge, struct output *output)
{
	if (edge == LAB_EDGE_TOP && rc.snap_top_maximize) {
		return output_usable_area_in_layout_coords(output);
	}
	return view_get_edge_snap_box(NULL, output, edge);
}
static int
LABWC_src_overlay_c_handle_edge_overlay_timeout(void *data)
{
	struct seat *seat = data;
	assert(seat->overlay.active.edge != LAB_EDGE_NONE
		&& seat->overlay.active.output);
	struct wlr_box box = LABWC_src_overlay_c_get_edge_snap_box(seat->overlay.active.edge,
		seat->overlay.active.output);
	LABWC_src_overlay_c_show_overlay(seat, &rc.theme->snapping_overlay_edge, &box);
	return 0;
}
static bool
LABWC_src_overlay_c_edge_has_adjacent_output_from_cursor(struct seat *seat, struct output *output,
		enum lab_edge edge)
{
	if (!lab_edge_is_cardinal(edge)) {
		return false;
	}
	return wlr_output_layout_adjacent_output(
		server.output_layout, (enum wlr_direction)edge,
		output->wlr_output, seat->cursor->x, seat->cursor->y);
}
static void
LABWC_src_overlay_c_show_edge_overlay(struct seat *seat, enum lab_edge edge1, enum lab_edge edge2,
		struct output *output)
{
	if (!rc.snap_overlay_enabled) {
		return;
	}
	enum lab_edge edge = edge1 | edge2;
	if (seat->overlay.active.edge == edge
			&& seat->overlay.active.output == output) {
		return;
	}
	overlay_finish(seat);
	seat->overlay.active.edge = edge;
	seat->overlay.active.output = output;
	int delay;
	if (LABWC_src_overlay_c_edge_has_adjacent_output_from_cursor(seat, output, edge1)) {
		delay = rc.snap_overlay_delay_inner;
	} else {
		delay = rc.snap_overlay_delay_outer;
	}
	if (delay > 0) {
		if (!seat->overlay.timer) {
			seat->overlay.timer = wl_event_loop_add_timer(
				server.wl_event_loop,
				LABWC_src_overlay_c_handle_edge_overlay_timeout, seat);
		}
		wl_event_source_timer_update(seat->overlay.timer, delay);
	} else {
		LABWC_src_overlay_c_handle_edge_overlay_timeout(seat);
	}
}
void
overlay_update(struct seat *seat)
{
	struct output *output;
	enum lab_edge edge1, edge2;
	if (edge_from_cursor(seat, &output, &edge1, &edge2)) {
		LABWC_src_overlay_c_show_edge_overlay(seat, edge1, edge2, output);
		return;
	}
	overlay_finish(seat);
}
void
overlay_finish(struct seat *seat)
{
	if (seat->overlay.rect) {
		wlr_scene_node_destroy(&seat->overlay.rect->tree->node);
	}
	if (seat->overlay.timer) {
		wl_event_source_remove(seat->overlay.timer);
	}
	seat->overlay = (struct overlay){0};
}
#undef overlap_bitmap_index
bool
resize_outlines_enabled(struct view *view)
{
	return view->resize_outlines.rect
		&& view->resize_outlines.rect->tree->node.enabled;
}
void
resize_outlines_update(struct view *view, struct wlr_box new_geo)
{
	struct resize_outlines *outlines = &view->resize_outlines;
	if (!outlines->rect) {
		struct lab_scene_rect_options opts = {
			.border_colors = (float *[3]) {
				rc.theme->osd_bg_color,
				rc.theme->osd_label_text_color,
				rc.theme->osd_bg_color,
			},
			.nr_borders = 3,
			.border_width = 1,
		};
		outlines->rect = lab_scene_rect_create(view->scene_tree, &opts);
	}
	struct border margin = ssd_get_margin(view->ssd);
	struct wlr_box box = {
		.x = new_geo.x - margin.left,
		.y = new_geo.y - margin.top,
		.width = new_geo.width + margin.left + margin.right,
		.height = new_geo.height + margin.top + margin.bottom,
	};
	lab_scene_rect_set_size(outlines->rect, box.width, box.height);
	wlr_scene_node_set_position(&outlines->rect->tree->node,
		box.x - view->current.x, box.y - view->current.y);
	wlr_scene_node_set_enabled(
		&view->resize_outlines.rect->tree->node, true);
	outlines->view_geo = new_geo;
}
void
resize_outlines_finish(struct view *view)
{
	view_move_resize(view, view->resize_outlines.view_geo);
	wlr_scene_node_set_enabled(
		&view->resize_outlines.rect->tree->node, false);
}
bool
resistance_unsnap_apply(struct view *view, int *x, int *y)
{
	if (view_is_floating(view)) {
		return false;
	}
	int dx = *x - view->current.x;
	int dy = *y - view->current.y;
	if (dx * dx + dy * dy < rc.unsnap_threshold * rc.unsnap_threshold) {
		*x = view->current.x;
		*y = view->current.y;
		return false;
	}
	return true;
}
#define handle_focus_change LABWC_src_seat_c_handle_focus_change
#define handle_new_input LABWC_src_seat_c_handle_new_input
#define handle_new_virtual_keyboard LABWC_src_seat_c_handle_new_virtual_keyboard
#define handle_new_virtual_pointer LABWC_src_seat_c_handle_new_virtual_pointer
#if !WLR_HAS_LIBINPUT_BACKEND
	#define wlr_input_device_is_libinput(device) (false)
#endif
static void
LABWC_src_seat_c_input_device_destroy(struct wl_listener *listener, void *data)
{
	struct input *input = wl_container_of(listener, input, destroy);
	wl_list_remove(&input->link);
	wl_list_remove(&input->destroy.link);
	if (input->wlr_input_device->type == WLR_INPUT_DEVICE_KEYBOARD) {
		struct keyboard *keyboard = (struct keyboard *)input;
		wl_list_remove(&keyboard->key.link);
		wl_list_remove(&keyboard->modifiers.link);
		keyboard_cancel_keybind_repeat(keyboard);
	}
	free(input);
}
#if WLR_HAS_LIBINPUT_BACKEND
static enum lab_libinput_device_type
LABWC_src_seat_c_device_type_from_wlr_device(struct wlr_input_device *wlr_input_device)
{
	if (wlr_input_device->type == WLR_INPUT_DEVICE_POINTER &&
			wlr_input_device_is_libinput(wlr_input_device)) {
		struct libinput_device *libinput_device =
			wlr_libinput_get_device_handle(wlr_input_device);
		if (libinput_device_config_tap_get_finger_count(libinput_device) > 0) {
			return LAB_LIBINPUT_DEVICE_TOUCHPAD;
		}
	}
	return LAB_LIBINPUT_DEVICE_NON_TOUCH;
}
static struct libinput_category *
LABWC_src_seat_c_get_category(struct wlr_input_device *device)
{
	struct libinput_category *category;
	wl_list_for_each_reverse(category, &rc.libinput_categories, link) {
		if (category->name) {
			if (!strcasecmp(device->name, category->name)) {
				return category;
			}
		}
	}
	enum lab_libinput_device_type type = LABWC_src_seat_c_device_type_from_wlr_device(device);
	wl_list_for_each_reverse(category, &rc.libinput_categories, link) {
		if (category->type == type) {
			return category;
		}
	}
	return libinput_category_get_default();
}
#endif
static void
LABWC_src_seat_c_configure_libinput(struct wlr_input_device *wlr_input_device)
{
	if (!wlr_input_device) {
		return;
	}
	struct input *input = wlr_input_device->data;
	assert(input);
	if (!wlr_input_device_is_libinput(wlr_input_device)) {
		input->scroll_factor = 1.0;
		return;
	}
#if WLR_HAS_LIBINPUT_BACKEND
	struct libinput_device *libinput_dev =
		wlr_libinput_get_device_handle(wlr_input_device);
	if (!libinput_dev) {
		return;
	}
	struct libinput_category *dc = LABWC_src_seat_c_get_category(wlr_input_device);
	assert(dc);
	libinput_device_config_tap_set_enabled(libinput_dev,
		libinput_device_config_tap_get_default_enabled(libinput_dev));
	libinput_device_config_tap_set_button_map(libinput_dev,
		libinput_device_config_tap_get_default_button_map(libinput_dev));
	if (libinput_device_config_tap_get_finger_count(libinput_dev) <= 0) {
	} else {
		libinput_device_config_tap_set_enabled(libinput_dev, dc->tap);
		libinput_device_config_tap_set_button_map(libinput_dev,
			dc->tap_button_map);
	}
	libinput_device_config_tap_set_drag_enabled(libinput_dev,
		libinput_device_config_tap_get_default_drag_enabled(libinput_dev));
	if (libinput_device_config_tap_get_finger_count(libinput_dev) <= 0
			|| dc->tap_and_drag < 0) {
	} else {
		libinput_device_config_tap_set_drag_enabled(
			libinput_dev, dc->tap_and_drag);
	}
	libinput_device_config_tap_set_drag_lock_enabled(libinput_dev,
		libinput_device_config_tap_get_default_drag_lock_enabled(libinput_dev));
	if (libinput_device_config_tap_get_finger_count(libinput_dev) <= 0
			|| dc->drag_lock < 0) {
	} else {
		libinput_device_config_tap_set_drag_lock_enabled(
			libinput_dev, dc->drag_lock);
	}
#if HAVE_LIBINPUT_CONFIG_3FG_DRAG_ENABLED_3FG
	libinput_device_config_3fg_drag_set_enabled(libinput_dev,
		libinput_device_config_3fg_drag_get_default_enabled(libinput_dev));
	if (libinput_device_config_tap_get_finger_count(libinput_dev) <= 0
			|| dc->three_finger_drag < 0) {
	} else {
		libinput_device_config_3fg_drag_set_enabled(
			libinput_dev, dc->three_finger_drag);
	}
#endif
	libinput_device_config_scroll_set_natural_scroll_enabled(libinput_dev,
		libinput_device_config_scroll_get_default_natural_scroll_enabled(libinput_dev));
	if (libinput_device_config_scroll_has_natural_scroll(libinput_dev) <= 0
			|| dc->natural_scroll < 0) {
	} else {
		libinput_device_config_scroll_set_natural_scroll_enabled(
			libinput_dev, dc->natural_scroll);
	}
	libinput_device_config_left_handed_set(libinput_dev,
		libinput_device_config_left_handed_get_default(libinput_dev));
	if (libinput_device_config_left_handed_is_available(libinput_dev) <= 0
			|| dc->left_handed < 0) {
	} else {
		libinput_device_config_left_handed_set(libinput_dev,
			dc->left_handed);
	}
	libinput_device_config_accel_set_speed(libinput_dev,
		libinput_device_config_accel_get_default_speed(libinput_dev));
	libinput_device_config_accel_set_profile(libinput_dev,
		libinput_device_config_accel_get_default_profile(libinput_dev));
	if (libinput_device_config_accel_is_available(libinput_dev) == 0) {
	} else {
		if (dc->pointer_speed >= -1) {
			libinput_device_config_accel_set_speed(libinput_dev,
				dc->pointer_speed);
		} else {
		}
		if (dc->accel_profile > 0) {
			libinput_device_config_accel_set_profile(libinput_dev,
				dc->accel_profile);
		} else {
		}
	}
	libinput_device_config_middle_emulation_set_enabled(libinput_dev,
		libinput_device_config_middle_emulation_get_default_enabled(libinput_dev));
	if (libinput_device_config_middle_emulation_is_available(libinput_dev)
			== 0 || dc->middle_emu < 0)  {
	} else {
		libinput_device_config_middle_emulation_set_enabled(
			libinput_dev, dc->middle_emu);
	}
	libinput_device_config_dwt_set_enabled(libinput_dev,
		libinput_device_config_dwt_get_default_enabled(libinput_dev));
	if (libinput_device_config_dwt_is_available(libinput_dev) == 0
			|| dc->dwt < 0) {
	} else {
		libinput_device_config_dwt_set_enabled(libinput_dev, dc->dwt);
	}
	libinput_device_config_click_set_method(libinput_dev,
		libinput_device_config_click_get_default_method(libinput_dev));
	if ((dc->click_method != LIBINPUT_CONFIG_CLICK_METHOD_NONE
			&& (libinput_device_config_click_get_methods(libinput_dev)
				& (uint32_t)dc->click_method) == 0)
			|| dc->click_method < 0) {
	} else {
		libinput_device_config_click_set_method(libinput_dev, dc->click_method);
	}
	libinput_device_config_scroll_set_method(libinput_dev,
		libinput_device_config_scroll_get_default_method(libinput_dev));
	if (dc->scroll_method < 0) {
	} else if (dc->scroll_method != LIBINPUT_CONFIG_SCROLL_NO_SCROLL
			&& (libinput_device_config_scroll_get_methods(libinput_dev)
				& (uint32_t)dc->scroll_method) == 0) {
	} else {
		libinput_device_config_scroll_set_method(libinput_dev, dc->scroll_method);
	}
	libinput_device_config_scroll_set_button(libinput_dev,
		libinput_device_config_scroll_get_default_button(libinput_dev));
	if (dc->scroll_button < 0) {
	} else {
		libinput_device_config_scroll_set_button(libinput_dev,
			(uint32_t)dc->scroll_button);
	}
	libinput_device_config_send_events_set_mode(libinput_dev,
		libinput_device_config_send_events_get_default_mode(libinput_dev));
	if ((dc->send_events_mode != LIBINPUT_CONFIG_SEND_EVENTS_ENABLED
			&& (libinput_device_config_send_events_get_modes(libinput_dev)
				& (uint32_t)dc->send_events_mode) == 0)
			|| dc->send_events_mode < 0) {
	} else {
		libinput_device_config_send_events_set_mode(libinput_dev,
			(uint32_t)dc->send_events_mode);
	}
	float default_matrix[6];
	libinput_device_config_calibration_get_default_matrix(libinput_dev, default_matrix);
	libinput_device_config_calibration_set_matrix(libinput_dev, default_matrix);
	if (libinput_device_config_calibration_has_matrix(libinput_dev) == 0
			|| !dc->have_calibration_matrix) {
	} else {
		libinput_device_config_calibration_set_matrix(libinput_dev, dc->calibration_matrix);
	}
	input->scroll_factor = dc->scroll_factor;
#endif
}
static struct wlr_output *
LABWC_src_seat_c_output_by_name(const char *name)
{
	assert(name);
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		if (!strcasecmp(output->wlr_output->name, name)) {
			return output->wlr_output;
		}
	}
	return NULL;
}
static void
LABWC_src_seat_c_map_input_to_output(struct seat *seat, struct wlr_input_device *dev, char *output_name)
{
	struct wlr_output *output = NULL;
	if (output_name) {
		output = LABWC_src_seat_c_output_by_name(output_name);
	}
	wlr_cursor_map_input_to_output(seat->cursor, dev, output);
	wlr_cursor_map_input_to_region(seat->cursor, dev, NULL);
}
static void
LABWC_src_seat_c_map_pointer_to_output(struct seat *seat, struct wlr_input_device *dev)
{
	struct wlr_pointer *pointer = wlr_pointer_from_input_device(dev);
	LABWC_src_seat_c_map_input_to_output(seat, dev, pointer->output_name);
}
static struct input *
LABWC_src_seat_c_new_pointer(struct seat *seat, struct wlr_input_device *dev)
{
	struct input *input = znew(*input);
	input->wlr_input_device = dev;
	dev->data = input;
	LABWC_src_seat_c_configure_libinput(dev);
	wlr_cursor_attach_input_device(seat->cursor, dev);
	if (dev->type == WLR_INPUT_DEVICE_POINTER) {
		LABWC_src_seat_c_map_pointer_to_output(seat, dev);
	}
	return input;
}
static struct input *
LABWC_src_seat_c_new_keyboard(struct seat *seat, struct wlr_input_device *device, bool is_virtual)
{
	struct wlr_keyboard *kb = wlr_keyboard_from_input_device(device);
	struct keyboard *keyboard = znew(*keyboard);
	keyboard->base.wlr_input_device = device;
	keyboard->wlr_keyboard = kb;
	keyboard->is_virtual = is_virtual;
	device->data = keyboard;
	LABWC_src_seat_c_configure_libinput(device);
	if (!seat->keyboard_group->keyboard.keymap) {
		exit(EXIT_FAILURE);
	}
	wlr_keyboard_set_keymap(kb, seat->keyboard_group->keyboard.keymap);
	keyboard_set_numlock(kb);
	if (is_virtual) {
		wlr_keyboard_set_repeat_info(kb, rc.repeat_rate, rc.repeat_delay);
	} else {
		wlr_keyboard_group_add_keyboard(seat->keyboard_group, kb);
	}
	keyboard_setup_handlers(keyboard);
	wlr_seat_set_keyboard(seat->wlr_seat, kb);
	return (struct input *)keyboard;
}
static void
LABWC_src_seat_c_seat_update_capabilities(struct seat *seat)
{
	struct input *input = NULL;
	uint32_t caps = 0;
	wl_list_for_each(input, &seat->inputs, link) {
		switch (input->wlr_input_device->type) {
		case WLR_INPUT_DEVICE_KEYBOARD:
			caps |= WL_SEAT_CAPABILITY_KEYBOARD;
			break;
		case WLR_INPUT_DEVICE_POINTER:
			caps |= WL_SEAT_CAPABILITY_POINTER;
			break;
		default:
			break;
		}
	}
	wlr_seat_set_capabilities(seat->wlr_seat, caps);
}
static void
LABWC_src_seat_c_seat_add_device(struct seat *seat, struct input *input)
{
	input->seat = seat;
	input->destroy.notify = LABWC_src_seat_c_input_device_destroy;
	wl_signal_add(&input->wlr_input_device->events.destroy, &input->destroy);
	wl_list_insert(&seat->inputs, &input->link);
	LABWC_src_seat_c_seat_update_capabilities(seat);
}
static void
LABWC_src_seat_c_handle_new_input(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, new_input);
	struct wlr_input_device *device = data;
	struct input *input = NULL;
	switch (device->type) {
	case WLR_INPUT_DEVICE_KEYBOARD:
		input = LABWC_src_seat_c_new_keyboard(seat, device, false);
		break;
	case WLR_INPUT_DEVICE_POINTER:
		input = LABWC_src_seat_c_new_pointer(seat, device);
		break;
	default:
		return;
	}
	LABWC_src_seat_c_seat_add_device(seat, input);
}
static void
LABWC_src_seat_c_handle_new_virtual_pointer(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, new_virtual_pointer);
	struct wlr_virtual_pointer_v1_new_pointer_event *event = data;
	struct wlr_virtual_pointer_v1 *pointer = event->new_pointer;
	struct wlr_input_device *device = &pointer->pointer.base;
	struct input *input = LABWC_src_seat_c_new_pointer(seat, device);
	device->data = input;
	LABWC_src_seat_c_seat_add_device(seat, input);
	if (event->suggested_output) {
		wlr_cursor_map_input_to_output(seat->cursor, device,
			event->suggested_output);
	}
}
static void
LABWC_src_seat_c_handle_new_virtual_keyboard(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat, new_virtual_keyboard);
	struct wlr_virtual_keyboard_v1 *virtual_keyboard = data;
	struct wlr_input_device *device = &virtual_keyboard->keyboard.base;
	struct input *input = LABWC_src_seat_c_new_keyboard(seat, device, true);
	device->data = input;
	LABWC_src_seat_c_seat_add_device(seat, input);
}
static void
LABWC_src_seat_c_handle_focus_change(struct wl_listener *listener, void *data)
{
	struct wlr_seat_keyboard_focus_change_event *event = data;
	struct wlr_surface *surface = event->new_surface;
	struct view *view = surface ? view_from_wlr_surface(surface) : NULL;
	if (surface && !view) {
		return;
	}
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH) {
		return;
	}
	if (view != server.active_view) {
		if (server.active_view) {
			view_set_activated(server.active_view, false);
		}
		if (view) {
			view_set_activated(view, true);
		}
		server.active_view = view;
	}
}
void
seat_init(void)
{
	struct seat *seat = &server.seat;
	seat->wlr_seat = wlr_seat_create(server.wl_display, "seat0");
	if (!seat->wlr_seat) {
		exit(EXIT_FAILURE);
	}
	wl_list_init(&seat->constraint_commit.link);
	wl_list_init(&seat->inputs);
	CONNECT_SIGNAL(server.backend, seat, new_input);
	CONNECT_SIGNAL(&seat->wlr_seat->keyboard_state, seat, focus_change);
	seat->virtual_pointer = wlr_virtual_pointer_manager_v1_create(
		server.wl_display);
	if (!seat->virtual_pointer) {
		exit(EXIT_FAILURE);
	}
	CONNECT_SIGNAL(seat->virtual_pointer, seat, new_virtual_pointer);
	seat->virtual_keyboard = wlr_virtual_keyboard_manager_v1_create(
		server.wl_display);
	if (!seat->virtual_keyboard) {
		exit(EXIT_FAILURE);
	}
	CONNECT_SIGNAL(seat->virtual_keyboard, seat, new_virtual_keyboard);
	seat->input_method_relay = input_method_relay_create(seat);
	seat->cursor_visible = true;
	seat->cursor = wlr_cursor_create();
	if (!seat->cursor) {
		exit(EXIT_FAILURE);
	}
	wlr_cursor_attach_output_layout(seat->cursor, server.output_layout);
	input_handlers_init(seat);
}
void
seat_finish(void)
{
	struct seat *seat = &server.seat;
	wl_list_remove(&seat->new_input.link);
	wl_list_remove(&seat->focus_change.link);
	wl_list_remove(&seat->new_virtual_pointer.link);
	wl_list_remove(&seat->new_virtual_keyboard.link);
	struct input *input, *next;
	wl_list_for_each_safe(input, next, &seat->inputs, link) {
		LABWC_src_seat_c_input_device_destroy(&input->destroy, NULL);
	}
	overlay_finish(seat);
	input_handlers_finish(seat);
	input_method_relay_finish(seat->input_method_relay);
}
void
seat_force_focus_surface(struct seat *seat, struct wlr_surface *surface)
{
	if (server.session_lock_manager->locked) {
		return;
	}
	uint32_t *pressed_sent_keycodes = key_state_pressed_sent_keycodes();
	int nr_pressed_sent_keycodes = key_state_nr_pressed_sent_keycodes();
	struct wlr_keyboard *kb = &seat->keyboard_group->keyboard;
	wlr_seat_keyboard_enter(seat->wlr_seat, surface,
		pressed_sent_keycodes, (size_t)nr_pressed_sent_keycodes,
		&kb->modifiers);
}
static void
LABWC_src_seat_c_seat_focus(struct seat *seat, struct wlr_surface *surface,
		bool replace_exclusive_layer, bool is_lock_surface)
{
	if (seat->focused_layer && seat->focused_layer->current.keyboard_interactive
			== ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE
				&& !replace_exclusive_layer) {
		return;
	}
	if (server.session_lock_manager->locked && !is_lock_surface) {
		return;
	}
	if (!surface) {
		wlr_seat_keyboard_notify_clear_focus(seat->wlr_seat);
		input_method_relay_set_focus(seat->input_method_relay, NULL);
		return;
	}
	if (!wlr_seat_get_keyboard(seat->wlr_seat)) {
		wlr_seat_set_keyboard(seat->wlr_seat, &seat->keyboard_group->keyboard);
	}
	uint32_t *pressed_sent_keycodes = key_state_pressed_sent_keycodes();
	int nr_pressed_sent_keycodes = key_state_nr_pressed_sent_keycodes();
	struct wlr_keyboard *kb = &seat->keyboard_group->keyboard;
	wlr_seat_keyboard_notify_enter(seat->wlr_seat, surface,
		pressed_sent_keycodes, (size_t)nr_pressed_sent_keycodes,
		&kb->modifiers);
	input_method_relay_set_focus(seat->input_method_relay, surface);
	struct wlr_pointer_constraint_v1 *constraint =
		wlr_pointer_constraints_v1_constraint_for_surface(server.constraints,
			surface, seat->wlr_seat);
	constrain_cursor(constraint);
}
void
seat_focus_surface(struct seat *seat, struct wlr_surface *surface)
{
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH) {
		return;
	}
	LABWC_src_seat_c_seat_focus(seat, surface,   false,
		  false);
}
void
seat_focus_lock_surface(struct seat *seat, struct wlr_surface *surface)
{
	LABWC_src_seat_c_seat_focus(seat, surface,   true,
		  true);
}
void
seat_set_focus_layer(struct seat *seat, struct wlr_layer_surface_v1 *layer)
{
	if (!layer) {
		seat->focused_layer = NULL;
		desktop_focus_topmost_view();
		return;
	}
	LABWC_src_seat_c_seat_focus(seat, layer->surface,   true,
		  false);
	seat->focused_layer = layer;
}
void
seat_output_layout_changed(struct seat *seat)
{
	struct input *input = NULL;
	wl_list_for_each(input, &seat->inputs, link) {
		switch (input->wlr_input_device->type) {
		case WLR_INPUT_DEVICE_POINTER:
			LABWC_src_seat_c_map_pointer_to_output(seat, input->wlr_input_device);
			break;
		default:
			break;
		}
	}
}
static void
LABWC_src_seat_c_handle_focus_override_surface_destroy(struct wl_listener *listener, void *data)
{
	struct seat *seat = wl_container_of(listener, seat,
		focus_override.surface_destroy);
	wl_list_remove(&seat->focus_override.surface_destroy.link);
	seat->focus_override.surface = NULL;
}
void
seat_focus_override_begin(struct seat *seat, enum input_mode input_mode,
	enum lab_cursors cursor_shape)
{
	assert(!seat->focus_override.surface);
	assert(server.input_mode == LAB_INPUT_STATE_PASSTHROUGH);
	server.input_mode = input_mode;
	seat->focus_override.surface = seat->wlr_seat->keyboard_state.focused_surface;
	if (seat->focus_override.surface) {
		seat->focus_override.surface_destroy.notify =
			LABWC_src_seat_c_handle_focus_override_surface_destroy;
		wl_signal_add(&seat->focus_override.surface->events.destroy,
			&seat->focus_override.surface_destroy);
	}
	LABWC_src_seat_c_seat_focus(seat, NULL,   false,
		  false);
	wlr_seat_pointer_clear_focus(seat->wlr_seat);
	cursor_set(seat, cursor_shape);
}
void
seat_focus_override_end(struct seat *seat, bool restore_focus)
{
	server.input_mode = LAB_INPUT_STATE_PASSTHROUGH;
	if (seat->focus_override.surface) {
		if (restore_focus) {
			LABWC_src_seat_c_seat_focus(seat, seat->focus_override.surface,
				  false,
				  false);
		}
		wl_list_remove(&seat->focus_override.surface_destroy.link);
		seat->focus_override.surface = NULL;
	}
	if (restore_focus) {
		cursor_update_focus();
	}
}
#undef handle_focus_change
#undef handle_new_input
#undef handle_new_virtual_keyboard
#undef handle_new_virtual_pointer
#undef wlr_input_device_is_libinput
#if HAVE_XWAYLAND
#endif
#if WLR_HAS_DRM_BACKEND
#endif
#define LAB_EXT_DATA_CONTROL_VERSION 1
#define LAB_EXT_FOREIGN_TOPLEVEL_LIST_VERSION 1
#define LAB_WLR_COMPOSITOR_VERSION 6
#define LAB_WLR_LINUX_DMABUF_VERSION 4
#define LAB_WLR_PRESENTATION_TIME_VERSION 2
static int
LABWC_src_server_c_handle_sigterm(int signal, void *data)
{
	struct wl_display *display = data;
	wl_display_terminate(display);
	return 0;
}
static int
LABWC_src_server_c_handle_sigchld(int signal, void *data)
{
	siginfo_t info;
	info.si_pid = 0;
	while (waitid(P_ALL,   0, &info, WEXITED | WNOHANG | WNOWAIT) != -1) {
		if (info.si_pid == 0) {
			return 0;
		}
	#if HAVE_XWAYLAND
		if (server.xwayland && server.xwayland->server
				&& info.si_pid == server.xwayland->server->pid) {
			return 0;
		}
	#endif
		int ret = waitid(P_PID, (id_t)info.si_pid, &info, WEXITED);
		if (ret == -1) {
			goto check_next;
		}
		if (info.si_pid == server.primary_client_pid) {
			wl_display_terminate(server.wl_display);
		}
check_next:
		info.si_pid = 0;
	}
	return 0;
}
#if WLR_HAS_DRM_BACKEND
static void
LABWC_src_server_c_handle_drm_lease_request(struct wl_listener *listener, void *data)
{
	struct wlr_drm_lease_request_v1 *req = data;
	struct wlr_drm_lease_v1 *lease = wlr_drm_lease_request_v1_grant(req);
	if (!lease) {
		wlr_drm_lease_request_v1_reject(req);
		return;
	}
}
#endif
static bool
LABWC_src_server_c_allow_for_sandbox(const struct wlr_security_context_v1_state *security_state,
		const struct wl_interface *iface)
{
	if (!strcmp(iface->name, "security_context_manager_v1")) {
		return false;
	}
	static const char * const allowed_protocols[] = {
		"wl_shm",
		"wl_compositor",
		"wl_subcompositor",
		"wl_data_device_manager",
		"wl_seat",
		"xdg_wm_base",
		"wl_fixes",
		"wl_output",
		"wl_drm",
		"zwp_linux_dmabuf_v1",
		"zwp_primary_selection_device_manager_v1",
		"zwp_text_input_manager_v3",
		"zwp_pointer_gestures_v1",
		"wp_cursor_shape_manager_v1",
		"zwp_relative_pointer_manager_v1",
		"xdg_activation_v1",
		"org_kde_kwin_server_decoration_manager",
		"zxdg_decoration_manager_v1",
		"wp_presentation",
		"wp_viewporter",
		"wp_single_pixel_buffer_manager_v1",
#ifdef FRACTIONAL_SCALE
		"wp_fractional_scale_manager_v1",
#endif
#ifdef FULLSCREEN_TEARING
		"wp_tearing_control_manager_v1",
#endif
		"zxdg_importer_v1",
		"zxdg_importer_v2",
		"xdg_wm_dialog_v1",
		"wp_alpha_modifier_v1",
#ifdef COLOR_MANAGEMENT
		"wp_color_manager_v1",
#endif
		"wp_color_representation_manager_v1",
		"wp_linux_drm_syncobj_manager_v1",
		"zxdg_exporter_v1",
		"zxdg_exporter_v2",
		"zwp_pointer_constraints_v1",
		"zxdg_output_manager_v1",
	};
	for (size_t i = 0; i < ARRAY_SIZE(allowed_protocols); i++) {
		if (!strcmp(iface->name, allowed_protocols[i])) {
			return true;
		}
	}
	return false;
}
static bool
LABWC_src_server_c_server_global_filter(const struct wl_client *client, const struct wl_global *global, void *data)
{
	const struct wl_interface *iface = wl_global_get_interface(global);
	(void)iface;
#if HAVE_XWAYLAND
	struct wl_client *xwayland_client = (server.xwayland && server.xwayland->server)
		? server.xwayland->server->client
		: NULL;
	if (client != xwayland_client && !strcmp(iface->name, "xwayland_shell_v1")) {
		return false;
	}
#endif
	const struct wlr_security_context_v1_state *security_context =
		wlr_security_context_manager_v1_lookup_client(
			server.security_context_manager_v1, (struct wl_client *)client);
	if (security_context && global == server.security_context_manager_v1->global) {
		return false;
	} else if (security_context) {
		bool allow = LABWC_src_server_c_allow_for_sandbox(security_context, iface);
		return allow;
	}
	return true;
}
static void
LABWC_src_server_c_get_headless_backend(struct wlr_backend *backend, void *data)
{
	if (wlr_backend_is_headless(backend)) {
		struct wlr_backend **headless = data;
		*headless = backend;
	}
}
static void
LABWC_src_server_c_handle_renderer_lost(struct wl_listener *listener, void *data)
{
	struct wlr_renderer *renderer = wlr_renderer_autocreate(server.backend);
	if (!renderer) {
		return;
	}
	struct wlr_allocator *allocator =
		wlr_allocator_autocreate(server.backend, renderer);
	if (!allocator) {
		wlr_renderer_destroy(renderer);
		return;
	}
	struct wlr_renderer *old_renderer = server.renderer;
	struct wlr_allocator *old_allocator = server.allocator;
	server.renderer = renderer;
	server.allocator = allocator;
	wl_list_remove(&server.renderer_lost.link);
	wl_signal_add(&server.renderer->events.lost, &server.renderer_lost);
	wlr_compositor_set_renderer(server.compositor, renderer);
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		wlr_output_init_render(output->wlr_output,
			server.allocator, server.renderer);
	}
	scaled_buffer_invalidate_sharing();
	struct view *view;
	wl_list_for_each(view, &server.views, link) {
		view_reload_ssd(view);
	}
	wlr_allocator_destroy(old_allocator);
	wlr_renderer_destroy(old_renderer);
}
static void
LABWC_src_server_c_handle_toplevel_capture_source_destroy(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, capture.on_capture_source_destroy);
	assert(view->capture.source);
	view->capture.source = NULL;
	wl_list_remove(&listener->link);
	wl_list_init(&listener->link);
}
static void
LABWC_src_server_c_handle_toplevel_capture_request(struct wl_listener *listener, void *data)
{
	struct wlr_ext_foreign_toplevel_image_capture_source_manager_v1_request_event *request = data;
	struct view *view = request->toplevel_handle->data;
	assert(view);
	if (!view->capture.source) {
		view->capture.source = wlr_ext_image_capture_source_v1_create_with_scene_node(
			&view->capture.scene->tree.node, server.wl_event_loop,
			server.allocator, server.renderer);
		assert(view->capture.source);
		view->capture.on_capture_source_destroy.notify =
			LABWC_src_server_c_handle_toplevel_capture_source_destroy;
		wl_signal_add(&view->capture.source->events.destroy,
			&view->capture.on_capture_source_destroy);
	}
	wlr_ext_foreign_toplevel_image_capture_source_manager_v1_request_accept(
		request, view->capture.source);
}
void
server_init(void)
{
	server.primary_client_pid = -1;
	server.wl_display = wl_display_create();
	if (!server.wl_display) {
		exit(EXIT_FAILURE);
	}
	wl_display_set_default_max_buffer_size(server.wl_display, 1024 * 1024);
	wl_display_set_global_filter(server.wl_display, LABWC_src_server_c_server_global_filter, NULL);
	server.wl_event_loop = wl_display_get_event_loop(server.wl_display);
	wlr_fixes_create(server.wl_display, 1);
	signal(SIGHUP, SIG_IGN);
	server.sigint_source = wl_event_loop_add_signal(
		server.wl_event_loop, SIGINT, LABWC_src_server_c_handle_sigterm, server.wl_display);
	server.sigterm_source = wl_event_loop_add_signal(
		server.wl_event_loop, SIGTERM, LABWC_src_server_c_handle_sigterm, server.wl_display);
	server.sigchld_source = wl_event_loop_add_signal(
		server.wl_event_loop, SIGCHLD, LABWC_src_server_c_handle_sigchld, NULL);
	signal(SIGPIPE, SIG_IGN);
	server.backend = wlr_backend_autocreate(
		server.wl_event_loop, &server.session);
	if (!server.backend) {
		exit(EXIT_FAILURE);
	}
	wlr_multi_for_each_backend(server.backend,
		LABWC_src_server_c_get_headless_backend, &server.headless.backend);
	if (!server.headless.backend) {
		server.headless.backend = wlr_headless_backend_create(
			server.wl_event_loop);
	} else {
	}
	if (!server.headless.backend) {
		exit(EXIT_FAILURE);
	}
	wlr_multi_backend_add(server.backend, server.headless.backend);
	wlr_output_destroy(wlr_headless_add_output(server.headless.backend, 0, 0));
	server.renderer = wlr_renderer_autocreate(server.backend);
	if (!server.renderer) {
		exit(EXIT_FAILURE);
	}
	server.renderer_lost.notify = LABWC_src_server_c_handle_renderer_lost;
	wl_signal_add(&server.renderer->events.lost, &server.renderer_lost);
	if (!wlr_renderer_init_wl_shm(server.renderer, server.wl_display)) {
		exit(EXIT_FAILURE);
	}
	if (wlr_renderer_get_texture_formats(
			server.renderer, WLR_BUFFER_CAP_DMABUF)) {
		if (wlr_renderer_get_drm_fd(server.renderer) >= 0) {
			wlr_drm_create(server.wl_display, server.renderer);
		}
		server.linux_dmabuf = wlr_linux_dmabuf_v1_create_with_renderer(
			server.wl_display,
			LAB_WLR_LINUX_DMABUF_VERSION,
			server.renderer);
	} else {
	}
	if (wlr_renderer_get_drm_fd(server.renderer) >= 0 &&
			server.renderer->features.timeline &&
			server.backend->features.timeline) {
		wlr_linux_drm_syncobj_manager_v1_create(server.wl_display, 1,
			wlr_renderer_get_drm_fd(server.renderer));
	}
	server.allocator = wlr_allocator_autocreate(
		server.backend, server.renderer);
	if (!server.allocator) {
		exit(EXIT_FAILURE);
	}
	wl_list_init(&server.views);
	wl_list_init(&server.unmanaged_surfaces);
	server.scene = wlr_scene_create();
	die_if_null(server.scene);
	server.direct_scanout_enabled = server.scene->direct_scanout;
#ifdef COLOR_MANAGEMENT
	if (server.renderer->features.input_color_transform) {
		const enum wp_color_manager_v1_render_intent render_intents[] = {
			WP_COLOR_MANAGER_V1_RENDER_INTENT_PERCEPTUAL,
		};
		size_t transfer_functions_len = 0;
		enum wp_color_manager_v1_transfer_function *transfer_functions =
			wlr_color_manager_v1_transfer_function_list_from_renderer(
				server.renderer, &transfer_functions_len);

		size_t primaries_len = 0;
		enum wp_color_manager_v1_primaries *primaries =
			wlr_color_manager_v1_primaries_list_from_renderer(
				server.renderer, &primaries_len);

		struct wlr_color_manager_v1 *cm = wlr_color_manager_v1_create(
			server.wl_display, 2, &(struct wlr_color_manager_v1_options){
				.features = {
					.parametric = true,
					.set_mastering_display_primaries = true,
				},
				.render_intents = render_intents,
				.render_intents_len = ARRAY_SIZE(render_intents),
				.transfer_functions = transfer_functions,
				.transfer_functions_len = transfer_functions_len,
				.primaries = primaries,
				.primaries_len = primaries_len,
			});

		free(transfer_functions);
		free(primaries);

		if (cm) {
			wlr_scene_set_color_manager_v1(server.scene, cm);
		}
	}
#endif
	wlr_color_representation_manager_v1_create_with_renderer(
		server.wl_display, 1, server.renderer);
	server.workspace_tree = lab_wlr_scene_tree_create(&server.scene->tree);
	server.xdg_popup_tree = lab_wlr_scene_tree_create(&server.scene->tree);
#if HAVE_XWAYLAND
	server.unmanaged_tree = lab_wlr_scene_tree_create(&server.scene->tree);
#endif
	server.menu_tree = lab_wlr_scene_tree_create(&server.scene->tree);
	workspaces_init();
	output_init();
	server.compositor = wlr_compositor_create(server.wl_display,
		LAB_WLR_COMPOSITOR_VERSION, server.renderer);
	if (!server.compositor) {
		exit(EXIT_FAILURE);
	}
	wlr_subcompositor_create(server.wl_display);
	struct wlr_data_device_manager *device_manager = NULL;
	device_manager = wlr_data_device_manager_create(server.wl_display);
	if (!device_manager) {
		exit(EXIT_FAILURE);
	}
	if (rc.primary_selection) {
		wlr_primary_selection_v1_device_manager_create(server.wl_display);
	}
	server.input_method_manager = wlr_input_method_manager_v2_create(
		server.wl_display);
	server.text_input_manager = wlr_text_input_manager_v3_create(
		server.wl_display);
	seat_init();
	xdg_shell_init();
	kde_server_decoration_init();
	xdg_server_decoration_init();
	struct wlr_presentation *presentation = wlr_presentation_create(
		server.wl_display, server.backend,
		LAB_WLR_PRESENTATION_TIME_VERSION);
	if (!presentation) {
		exit(EXIT_FAILURE);
	}
	if (server.linux_dmabuf) {
		wlr_scene_set_linux_dmabuf_v1(server.scene, server.linux_dmabuf);
	}
	wlr_export_dmabuf_manager_v1_create(server.wl_display);
	wlr_screencopy_manager_v1_create(server.wl_display);
	wlr_ext_image_copy_capture_manager_v1_create(server.wl_display, 1);
	wlr_ext_output_image_capture_source_manager_v1_create(server.wl_display, 1);
	server.toplevel_capture.manager =
		wlr_ext_foreign_toplevel_image_capture_source_manager_v1_create(
			server.wl_display, 1);
	if (server.toplevel_capture.manager) {
		server.toplevel_capture.on.new_request.notify = LABWC_src_server_c_handle_toplevel_capture_request;
		wl_signal_add(&server.toplevel_capture.manager->events.capture_request,
			&server.toplevel_capture.on.new_request);
	} else {
		wl_list_init(&server.toplevel_capture.on.new_request.link);
	}
	wlr_data_control_manager_v1_create(server.wl_display);
	wlr_ext_data_control_manager_v1_create(server.wl_display,
		LAB_EXT_DATA_CONTROL_VERSION);
	server.security_context_manager_v1 =
		wlr_security_context_manager_v1_create(server.wl_display);
	wlr_viewporter_create(server.wl_display);
	wlr_single_pixel_buffer_manager_v1_create(server.wl_display);
#ifdef FRACTIONAL_SCALE
	wlr_fractional_scale_manager_v1_create(server.wl_display, 1);
#endif
		server.relative_pointer_manager = wlr_relative_pointer_manager_v1_create(
		server.wl_display);
	server.constraints = wlr_pointer_constraints_v1_create(
		server.wl_display);
	server.new_constraint.notify = create_constraint;
	wl_signal_add(&server.constraints->events.new_constraint,
		&server.new_constraint);
	server.foreign_toplevel_manager =
		wlr_foreign_toplevel_manager_v1_create(server.wl_display);
	server.foreign_toplevel_list =
		wlr_ext_foreign_toplevel_list_v1_create(
			server.wl_display, LAB_EXT_FOREIGN_TOPLEVEL_LIST_VERSION);
	wlr_alpha_modifier_v1_create(server.wl_display);
	session_lock_init();
#if WLR_HAS_DRM_BACKEND
	server.drm_lease_manager = wlr_drm_lease_v1_manager_create(
		server.wl_display, server.backend);
	if (server.drm_lease_manager) {
		server.drm_lease_request.notify = LABWC_src_server_c_handle_drm_lease_request;
		wl_signal_add(&server.drm_lease_manager->events.request,
				&server.drm_lease_request);
	} else {
	}
#endif
	server.output_power_manager_v1 =
		wlr_output_power_manager_v1_create(server.wl_display);
	server.output_power_manager_set_mode.notify =
		handle_output_power_manager_set_mode;
	wl_signal_add(&server.output_power_manager_v1->events.set_mode,
		&server.output_power_manager_set_mode);
#ifdef FULLSCREEN_TEARING
	server.tearing_control = wlr_tearing_control_manager_v1_create(server.wl_display, 1);
	server.tearing_new_object.notify = handle_tearing_new_object;
	wl_signal_add(&server.tearing_control->events.new_object, &server.tearing_new_object);
#endif
	layers_init();
	struct wlr_xdg_foreign_registry *registry =
		wlr_xdg_foreign_registry_create(server.wl_display);
	wlr_xdg_foreign_v1_create(server.wl_display, registry);
	wlr_xdg_foreign_v2_create(server.wl_display, registry);
#if HAVE_XWAYLAND
	xwayland_server_init(server.compositor);
#endif
}
void
server_start(void)
{
	const char *socket = wl_display_add_socket_auto(server.wl_display);
	if (!socket) {
		exit(EXIT_FAILURE);
	}
	if (!wlr_backend_start(server.backend)) {
		exit(EXIT_FAILURE);
	}
	if (setenv("WAYLAND_DISPLAY", socket, true) < 0) {
	} else {
	}
}
void
server_finish(void)
{
	jtlabwc_border_anim_finish();
#if HAVE_XWAYLAND
	xwayland_server_finish();
#endif
	wl_event_source_remove(server.sigint_source);
	wl_event_source_remove(server.sigterm_source);
	wl_event_source_remove(server.sigchld_source);
	wl_display_destroy_clients(server.wl_display);
	seat_finish();
	output_finish();
	xdg_shell_finish();
	layers_finish();
	kde_server_decoration_finish();
	xdg_server_decoration_finish();
	wl_list_remove(&server.new_constraint.link);
	wl_list_remove(&server.output_power_manager_set_mode.link);
#ifdef FULLSCREEN_TEARING
	wl_list_remove(&server.tearing_new_object.link);
#endif
	if (server.drm_lease_request.notify) {
		wl_list_remove(&server.drm_lease_request.link);
		server.drm_lease_request.notify = NULL;
	}
	wl_list_remove(&server.toplevel_capture.on.new_request.link);
	wlr_backend_destroy(server.backend);
	wlr_allocator_destroy(server.allocator);
	wl_list_remove(&server.renderer_lost.link);
	wlr_renderer_destroy(server.renderer);
	workspaces_destroy();
	wlr_scene_node_destroy(&server.scene->tree.node);
	wl_display_destroy(server.wl_display);
}
#undef LAB_EXT_DATA_CONTROL_VERSION
#undef LAB_EXT_FOREIGN_TOPLEVEL_LIST_VERSION
#undef LAB_WLR_COMPOSITOR_VERSION
#undef LAB_WLR_LINUX_DMABUF_VERSION
#undef LAB_WLR_PRESENTATION_TIME_VERSION
struct LABWC_src_session_lock_c_session_lock_output {
	struct wlr_scene_tree *tree;
	struct wlr_scene_rect *background;
	struct session_lock_manager *manager;
	struct output *output;
	struct wlr_session_lock_surface_v1 *surface;
	struct wl_event_source *blank_timer;
	struct wl_event_source *focus_idle;
	struct wl_list link;
	struct wl_listener destroy;
	struct wl_listener commit;
	struct wl_listener surface_destroy;
	struct wl_listener surface_map;
};
static void
LABWC_src_session_lock_c_focus_surface(struct session_lock_manager *manager, struct wlr_surface *focused)
{
	manager->focused = focused;
	seat_focus_lock_surface(&server.seat, focused);
}
static void
LABWC_src_session_lock_c_refocus_output(struct LABWC_src_session_lock_c_session_lock_output *output)
{
	if (output->manager->focused != output->surface->surface) {
		return;
	}
	struct LABWC_src_session_lock_c_session_lock_output *iter;
	wl_list_for_each(iter, &output->manager->lock_outputs, link) {
		if (iter == output || !iter->surface || !iter->surface->surface) {
			continue;
		}
		if (iter->surface->surface->mapped) {
			LABWC_src_session_lock_c_focus_surface(output->manager, iter->surface->surface);
			return;
		}
	}
	LABWC_src_session_lock_c_focus_surface(output->manager, NULL);
}
static void
LABWC_src_session_lock_c_update_focus(void *data)
{
	struct LABWC_src_session_lock_c_session_lock_output *output = data;
	/* Idle sources are one-shot: libwayland frees them right after this
	 * callback. Forget ours so the destroy paths don't remove it twice. */
	output->focus_idle = NULL;
	/* The surface or the whole lock output can go away between queueing
	 * this callback and it running; both are cancelled on those paths,
	 * but stay defensive. */
	if (!output->surface) {
		return;
	}
	cursor_update_focus();
	if (!output->manager->focused) {
		LABWC_src_session_lock_c_focus_surface(output->manager, output->surface->surface);
	}
}
static void
LABWC_src_session_lock_c_handle_surface_map(struct wl_listener *listener, void *data)
{
	struct LABWC_src_session_lock_c_session_lock_output *output =
		wl_container_of(listener, output, surface_map);
	if (output->focus_idle) {
		wl_event_source_remove(output->focus_idle);
	}
	output->focus_idle = wl_event_loop_add_idle(
		server.wl_event_loop, LABWC_src_session_lock_c_update_focus, output);
}
static void
LABWC_src_session_lock_c_handle_surface_destroy(struct wl_listener *listener, void *data)
{
	struct LABWC_src_session_lock_c_session_lock_output *output =
		wl_container_of(listener, output, surface_destroy);
	if (output->focus_idle) {
		wl_event_source_remove(output->focus_idle);
		output->focus_idle = NULL;
	}
	LABWC_src_session_lock_c_refocus_output(output);
	assert(output->surface);
	output->surface = NULL;
	wl_list_remove(&output->surface_destroy.link);
	wl_list_remove(&output->surface_map.link);
}
static void
LABWC_src_session_lock_c_lock_output_reconfigure(struct LABWC_src_session_lock_c_session_lock_output *output)
{
	struct wlr_box box;
	wlr_output_layout_get_box(server.output_layout,
		output->output->wlr_output, &box);
	wlr_scene_rect_set_size(output->background, box.width, box.height);
	if (output->surface) {
		wlr_session_lock_surface_v1_configure(
			output->surface, (uint32_t)box.width, (uint32_t)box.height);
	}
}
static struct LABWC_src_session_lock_c_session_lock_output *
LABWC_src_session_lock_c_lock_output_for_output(struct session_lock_manager *manager,
		struct output *output)
{
	struct LABWC_src_session_lock_c_session_lock_output *lock_output;
	wl_list_for_each(lock_output, &manager->lock_outputs, link) {
		if (lock_output->output == output) {
			return lock_output;
		}
	}
	return NULL;
}
static void
LABWC_src_session_lock_c_handle_new_surface(struct wl_listener *listener, void *data)
{
	struct session_lock_manager *manager =
		wl_container_of(listener, manager, lock_new_surface);
	struct wlr_session_lock_surface_v1 *lock_surface = data;
	struct output *output = lock_surface->output->data;
	struct LABWC_src_session_lock_c_session_lock_output *lock_output =
		LABWC_src_session_lock_c_lock_output_for_output(manager, output);
	if (!lock_output) {
		return;
	}
	lock_output->surface = lock_surface;
	struct wlr_scene_tree *surface_tree =
		wlr_scene_subsurface_tree_create(lock_output->tree, lock_surface->surface);
	die_if_null(surface_tree);
	node_descriptor_create(&surface_tree->node,
		LAB_NODE_SESSION_LOCK_SURFACE,   NULL,   NULL);
	lock_output->surface_destroy.notify = LABWC_src_session_lock_c_handle_surface_destroy;
	wl_signal_add(&lock_surface->events.destroy, &lock_output->surface_destroy);
	lock_output->surface_map.notify = LABWC_src_session_lock_c_handle_surface_map;
	wl_signal_add(&lock_surface->surface->events.map, &lock_output->surface_map);
	LABWC_src_session_lock_c_lock_output_reconfigure(lock_output);
}
static void
LABWC_src_session_lock_c_session_lock_output_destroy(struct LABWC_src_session_lock_c_session_lock_output *output)
{
	if (output->surface) {
		LABWC_src_session_lock_c_refocus_output(output);
		wl_list_remove(&output->surface_destroy.link);
		wl_list_remove(&output->surface_map.link);
	}
	wl_list_remove(&output->commit.link);
	wl_list_remove(&output->destroy.link);
	wl_list_remove(&output->link);
	if (output->focus_idle) {
		wl_event_source_remove(output->focus_idle);
		output->focus_idle = NULL;
	}
	wl_event_source_remove(output->blank_timer);
	free(output);
}
static void
LABWC_src_session_lock_c_handle_output_destroy(struct wl_listener *listener, void *data)
{
	struct LABWC_src_session_lock_c_session_lock_output *output = wl_container_of(listener, output, destroy);
	LABWC_src_session_lock_c_session_lock_output_destroy(output);
}
static void
LABWC_src_session_lock_c_handle_output_commit(struct wl_listener *listener, void *data)
{
	struct wlr_output_event_commit *event = data;
	struct LABWC_src_session_lock_c_session_lock_output *output = wl_container_of(listener, output, commit);
	uint32_t require_reconfigure = WLR_OUTPUT_STATE_MODE
		| WLR_OUTPUT_STATE_SCALE | WLR_OUTPUT_STATE_TRANSFORM;
	if (event->state->committed & require_reconfigure) {
		LABWC_src_session_lock_c_lock_output_reconfigure(output);
	}
}
static void
LABWC_src_session_lock_c_align_session_lock_tree(struct output *output)
{
	struct wlr_box box;
	wlr_output_layout_get_box(server.output_layout,
		output->wlr_output, &box);
	wlr_scene_node_set_position(&output->session_lock_tree->node, box.x, box.y);
}
static int
LABWC_src_session_lock_c_handle_output_blank_timeout(void *data)
{
	struct LABWC_src_session_lock_c_session_lock_output *lock_output = data;
	wlr_scene_node_set_enabled(&lock_output->background->node, true);
	return 0;
}
void
session_lock_output_create(struct session_lock_manager *manager, struct output *output)
{
	if (LABWC_src_session_lock_c_lock_output_for_output(manager, output)) {
		return;
	}
	struct LABWC_src_session_lock_c_session_lock_output *lock_output = znew(*lock_output);
	struct wlr_scene_tree *tree = lab_wlr_scene_tree_create(output->session_lock_tree);
	/* Transparent so the lock client can control background opacity. */
	float black[4] = { 0.f, 0.f, 0.f, 0.f };
	struct wlr_scene_rect *background = lab_wlr_scene_rect_create(tree, 0, 0, black);
	lock_output->blank_timer =
		wl_event_loop_add_timer(server.wl_event_loop,
			LABWC_src_session_lock_c_handle_output_blank_timeout, lock_output);
	if (!manager->locked) {
		wlr_scene_node_set_enabled(&background->node, false);
		wl_event_source_timer_update(lock_output->blank_timer, 100);
	}
	LABWC_src_session_lock_c_align_session_lock_tree(output);
	lock_output->output = output;
	lock_output->tree = tree;
	lock_output->background = background;
	lock_output->manager = manager;
	lock_output->destroy.notify = LABWC_src_session_lock_c_handle_output_destroy;
	wl_signal_add(&tree->node.events.destroy, &lock_output->destroy);
	lock_output->commit.notify = LABWC_src_session_lock_c_handle_output_commit;
	wl_signal_add(&output->wlr_output->events.commit, &lock_output->commit);
	LABWC_src_session_lock_c_lock_output_reconfigure(lock_output);
	wl_list_insert(&manager->lock_outputs, &lock_output->link);
}
static void
LABWC_src_session_lock_c_session_lock_destroy(struct session_lock_manager *manager)
{
	struct LABWC_src_session_lock_c_session_lock_output *lock_output, *next;
	wl_list_for_each_safe(lock_output, next, &manager->lock_outputs, link) {
		wlr_scene_node_destroy(&lock_output->tree->node);
	}
	if (manager->lock) {
		wl_list_remove(&manager->lock_destroy.link);
		wl_list_remove(&manager->lock_unlock.link);
		wl_list_remove(&manager->lock_new_surface.link);
	}
	manager->lock = NULL;
}
static void
LABWC_src_session_lock_c_handle_lock_unlock(struct wl_listener *listener, void *data)
{
	struct session_lock_manager *manager =
		wl_container_of(listener, manager, lock_unlock);
	LABWC_src_session_lock_c_session_lock_destroy(manager);
	manager->locked = false;
	if (manager->last_active_view) {
		desktop_focus_view(manager->last_active_view,   false);
	} else {
		desktop_focus_topmost_view();
	}
	manager->last_active_view = NULL;
	cursor_update_focus();
}
static void
LABWC_src_session_lock_c_handle_lock_destroy(struct wl_listener *listener, void *data)
{
	struct session_lock_manager *manager =
		wl_container_of(listener, manager, lock_destroy);
	wl_list_remove(&manager->lock_destroy.link);
	wl_list_remove(&manager->lock_unlock.link);
	wl_list_remove(&manager->lock_new_surface.link);
	manager->lock = NULL;
}
static void
LABWC_src_session_lock_c_handle_new_session_lock(struct wl_listener *listener, void *data)
{
	struct session_lock_manager *manager =
		wl_container_of(listener, manager, new_lock);
	struct wlr_session_lock_v1 *lock = data;
	if (manager->lock) {
		wlr_session_lock_v1_destroy(lock);
		return;
	}
	if (manager->locked) {
		LABWC_src_session_lock_c_session_lock_destroy(manager);
	}
	assert(wl_list_empty(&manager->lock_outputs));
	manager->last_active_view = server.active_view;
	seat_focus_surface(&server.seat, NULL);
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		session_lock_output_create(manager, output);
	}
	manager->lock_new_surface.notify = LABWC_src_session_lock_c_handle_new_surface;
	wl_signal_add(&lock->events.new_surface, &manager->lock_new_surface);
	manager->lock_unlock.notify = LABWC_src_session_lock_c_handle_lock_unlock;
	wl_signal_add(&lock->events.unlock, &manager->lock_unlock);
	manager->lock_destroy.notify = LABWC_src_session_lock_c_handle_lock_destroy;
	wl_signal_add(&lock->events.destroy, &manager->lock_destroy);
	manager->locked = true;
	manager->lock = lock;
	wlr_session_lock_v1_send_locked(lock);
}
static void
LABWC_src_session_lock_c_handle_manager_destroy(struct wl_listener *listener, void *data)
{
	struct session_lock_manager *manager =
		wl_container_of(listener, manager, destroy);
	LABWC_src_session_lock_c_session_lock_destroy(manager);
	wl_list_remove(&manager->new_lock.link);
	wl_list_remove(&manager->destroy.link);
	server.session_lock_manager = NULL;
	free(manager);
}
void
session_lock_init(void)
{
	struct session_lock_manager *manager = znew(*manager);
	server.session_lock_manager = manager;
	manager->wlr_manager = wlr_session_lock_manager_v1_create(server.wl_display);
	wl_list_init(&manager->lock_outputs);
	manager->new_lock.notify = LABWC_src_session_lock_c_handle_new_session_lock;
	wl_signal_add(&manager->wlr_manager->events.new_lock, &manager->new_lock);
	manager->destroy.notify = LABWC_src_session_lock_c_handle_manager_destroy;
	wl_signal_add(&manager->wlr_manager->events.destroy, &manager->destroy);
}
void
session_lock_update_for_layout_change(void)
{
	if (!server.session_lock_manager->locked) {
		return;
	}
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		LABWC_src_session_lock_c_align_session_lock_tree(output);
	}
	struct session_lock_manager *manager = server.session_lock_manager;
	struct LABWC_src_session_lock_c_session_lock_output *lock_output;
	wl_list_for_each(lock_output, &manager->lock_outputs, link) {
		LABWC_src_session_lock_c_lock_output_reconfigure(lock_output);
	}
}
static bool LABWC_src_show_desktop_c_is_showing_desktop;
static void
LABWC_src_show_desktop_c_minimize_views(struct wl_array *views, bool minimize)
{
	struct view **view;
	wl_array_for_each_reverse(view, views) {
		view_minimize(*view, minimize);
	}
}
static void
LABWC_src_show_desktop_c_show(void)
{
	static struct wl_array views;
	wl_array_init(&views);
	struct view *view;
	for_each_view(view, &server.views, LAB_VIEW_CRITERIA_CURRENT_WORKSPACE) {
		if (view->minimized) {
			continue;
		}
		view->was_minimized_by_show_desktop_action = true;
		array_add(&views, view);
	}
	LABWC_src_show_desktop_c_minimize_views(&views, true);
	LABWC_src_show_desktop_c_is_showing_desktop = true;
	wl_array_release(&views);
}
static void
LABWC_src_show_desktop_c_restore(void)
{
	static struct wl_array views;
	wl_array_init(&views);
	struct view *view;
	for_each_view(view, &server.views, LAB_VIEW_CRITERIA_CURRENT_WORKSPACE) {
		if (view->was_minimized_by_show_desktop_action) {
			array_add(&views, view);
		}
	}
	LABWC_src_show_desktop_c_minimize_views(&views, false);
	show_desktop_reset();
	wl_array_release(&views);
}
void
show_desktop_toggle(void)
{
	if (LABWC_src_show_desktop_c_is_showing_desktop) {
		LABWC_src_show_desktop_c_restore();
	} else {
		LABWC_src_show_desktop_c_show();
	}
}
void
show_desktop_reset(void)
{
	LABWC_src_show_desktop_c_is_showing_desktop = false;
	struct view *view;
	for_each_view(view, &server.views, LAB_VIEW_CRITERIA_NONE) {
		view->was_minimized_by_show_desktop_action = false;
	}
}
void
ssd_border_create(struct ssd *ssd)
{
	assert(ssd);
	assert(!ssd->border.tree);
	struct view *view = ssd->view;
	struct theme *theme = rc.theme;
	int width = view->current.width;
	int height = view_effective_height(view,   false);
	int full_width = width + 2 * theme->border_width;
	ssd->border.tree = lab_wlr_scene_tree_create(ssd->tree);
	wlr_scene_node_set_position(&ssd->border.tree->node, -theme->border_width, 0);
	struct wlr_scene_tree *parent = ssd->border.tree;
	float *color = theme->window.border_color;
	ssd->border.left = lab_wlr_scene_rect_create(parent,
		theme->border_width, height, color);
	wlr_scene_node_set_position(&ssd->border.left->node, 0, 0);
	ssd->border.right = lab_wlr_scene_rect_create(parent,
		theme->border_width, height, color);
	wlr_scene_node_set_position(&ssd->border.right->node,
		theme->border_width + width, 0);
	ssd->border.bottom = lab_wlr_scene_rect_create(parent,
		full_width, theme->border_width, color);
	wlr_scene_node_set_position(&ssd->border.bottom->node, 0, height);
	ssd->border.top = lab_wlr_scene_rect_create(parent,
		full_width, theme->border_width, color);
	wlr_scene_node_set_position(&ssd->border.top->node, 0,
		-(ssd->titlebar.height + theme->border_width));
	if (view->maximized) {
		wlr_scene_node_set_enabled(&ssd->border.tree->node, false);
	}
	if (view->current.width > 0 && view->current.height > 0) {
		ssd_border_update(ssd);
	}
}
void
ssd_border_update(struct ssd *ssd)
{
	assert(ssd);
	assert(ssd->border.tree);
	struct view *view = ssd->view;
	if (view->maximized
			&& ssd->border.tree->node.enabled) {
		wlr_scene_node_set_enabled(&ssd->border.tree->node, false);
		ssd->margin = ssd_thickness(ssd->view);
	}
	if (view->maximized) {
		return;
	} else if (!ssd->border.tree->node.enabled) {
		wlr_scene_node_set_enabled(&ssd->border.tree->node, true);
		ssd->margin = ssd_thickness(ssd->view);
	}
	struct theme *theme = rc.theme;
	int width = view->current.width;
	int height = view_effective_height(view,   false);
	int full_width = width + 2 * theme->border_width;
	int side_height = height + ssd->titlebar.height;
	int side_y = -ssd->titlebar.height;
	wlr_scene_rect_set_size(ssd->border.left,
		theme->border_width, side_height);
	wlr_scene_node_set_position(&ssd->border.left->node,
		0, side_y);
	wlr_scene_rect_set_size(ssd->border.right,
		theme->border_width, side_height);
	wlr_scene_node_set_position(&ssd->border.right->node,
		theme->border_width + width, side_y);
	wlr_scene_rect_set_size(ssd->border.bottom,
		full_width, theme->border_width);
	wlr_scene_node_set_position(&ssd->border.bottom->node, 0, height);
	wlr_scene_rect_set_size(ssd->border.top,
		full_width, theme->border_width);
	wlr_scene_node_set_position(&ssd->border.top->node, 0,
		-(ssd->titlebar.height + theme->border_width));
}
void
ssd_border_destroy(struct ssd *ssd)
{
	assert(ssd);
	assert(ssd->border.tree);
	wlr_scene_node_destroy(&ssd->border.tree->node);
	ssd->border = (struct ssd_border_scene){0};
}
struct ssd_button *
attach_ssd_button(struct wl_list *button_parts, enum lab_node_type type,
		struct wlr_scene_tree *parent,
		struct lab_img *imgs[LAB_BS_ALL + 1],
		int x, int y, struct view *view)
{
	struct wlr_scene_tree *root = lab_wlr_scene_tree_create(parent);
	wlr_scene_node_set_position(&root->node, x, y);
	assert(node_type_contains(LAB_NODE_BUTTON, type));
	struct ssd_button *button = znew(*button);
	button->node = &root->node;
	button->type = type;
	node_descriptor_create(&root->node, type, view, button);
	wl_list_append(button_parts, &button->link);
	float invisible[4] = { 0, 0, 0, 0 };
	lab_wlr_scene_rect_create(root, rc.theme->window_button_width,
		rc.theme->window_button_height, invisible);
	for (uint8_t state_set = LAB_BS_DEFAULT;
			state_set <= LAB_BS_ALL; state_set++) {
		if (!imgs[state_set]) {
			continue;
		}
		struct scaled_img_buffer *img_buffer = scaled_img_buffer_create(
			root, imgs[state_set], rc.theme->window_button_width,
			rc.theme->window_button_height);
		assert(img_buffer);
		struct wlr_scene_node *icon_node = &img_buffer->scene_buffer->node;
		wlr_scene_node_set_enabled(icon_node, false);
		button->img_buffers[state_set] = img_buffer;
	}
	wlr_scene_node_set_enabled(
		&button->img_buffers[LAB_BS_DEFAULT]->scene_buffer->node, true);
	return button;
}
void ssd_button_free(struct ssd_button *button)
{
	wl_list_remove(&button->link);
	free(button);
}
void
ssd_extents_create(struct ssd *ssd)
{
	struct view *view = ssd->view;
	struct theme *theme = rc.theme;
	int border_width = MAX(0, MAX(rc.resize_minimum_area, theme->border_width));
	ssd->extents.tree = lab_wlr_scene_tree_create(ssd->tree);
	struct wlr_scene_tree *parent = ssd->extents.tree;
	if (view->fullscreen || view->maximized) {
		wlr_scene_node_set_enabled(&parent->node, false);
	}
	wlr_scene_node_set_position(&parent->node,
		-border_width, -(ssd->titlebar.height + border_width));
	float invisible[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	ssd->extents.top = lab_wlr_scene_rect_create(parent, 0, 0, invisible);
	ssd->extents.left = lab_wlr_scene_rect_create(parent, 0, 0, invisible);
	ssd->extents.right = lab_wlr_scene_rect_create(parent, 0, 0, invisible);
	ssd->extents.bottom = lab_wlr_scene_rect_create(parent, 0, 0, invisible);
	ssd_extents_update(ssd);
}
static void
LABWC_src_ssd_ssd_extents_c_resize_extent_within_usable(struct wlr_scene_rect *rect,
		pixman_region32_t *usable, int x, int y, int w, int h)
{
	pixman_region32_t intersection;
	pixman_region32_init(&intersection);
	pixman_region32_intersect_rect(&intersection, usable, x, y,
		(unsigned int)w, (unsigned int)h);
	int nrects;
	const pixman_box32_t *inter_rects =
		pixman_region32_rectangles(&intersection, &nrects);
	if (nrects == 0) {
		wlr_scene_node_set_enabled(&rect->node, false);
		goto out;
	}
	struct wlr_box result_box = (struct wlr_box) {
		.x = inter_rects[0].x1,
		.y = inter_rects[0].y1,
		.width = inter_rects[0].x2 - inter_rects[0].x1,
		.height = inter_rects[0].y2 - inter_rects[0].y1
	};
	wlr_scene_node_set_enabled(&rect->node, true);
	wlr_scene_node_set_position(&rect->node, result_box.x, result_box.y);
	wlr_scene_rect_set_size(rect, result_box.width, result_box.height);
out:
	pixman_region32_fini(&intersection);
}
void
ssd_extents_update(struct ssd *ssd)
{
	struct view *view = ssd->view;
	if (view->fullscreen || view->maximized) {
		wlr_scene_node_set_enabled(&ssd->extents.tree->node, false);
		return;
	}
	if (!ssd->extents.tree->node.enabled) {
		wlr_scene_node_set_enabled(&ssd->extents.tree->node, true);
	}
	if (!output_is_usable(view->output)) {
		return;
	}
	struct theme *theme = rc.theme;
	int width = view->current.width;
	int height = view_effective_height(view,   false);
	int full_height = height + theme->border_width * 2 + ssd->titlebar.height;
	int full_width = width + 2 * theme->border_width;
	int border_width = MAX(rc.resize_minimum_area, theme->border_width);
	int extended_area = MAX(0, rc.resize_minimum_area - theme->border_width);
	wlr_scene_node_set_position(&ssd->extents.tree->node,
		-border_width, -(ssd->titlebar.height + border_width));
	pixman_region32_t usable;
	pixman_region32_init(&usable);
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		if (!view_on_output(view, output)) {
			continue;
		}
		struct wlr_box usable_area =
			output_usable_area_in_layout_coords(output);
		pixman_region32_union_rect(&usable, &usable, usable_area.x,
			usable_area.y, (unsigned int)usable_area.width,
			(unsigned int)usable_area.height);
	}
	int base_x, base_y;
	wlr_scene_node_coords(&ssd->extents.tree->node, &base_x, &base_y);
	pixman_region32_translate(&usable, -base_x, -base_y);
	LABWC_src_ssd_ssd_extents_c_resize_extent_within_usable(ssd->extents.top, &usable,
		0, 0,
		full_width + extended_area * 2, extended_area);
	LABWC_src_ssd_ssd_extents_c_resize_extent_within_usable(ssd->extents.left, &usable,
		0, extended_area,
		extended_area, full_height);
	LABWC_src_ssd_ssd_extents_c_resize_extent_within_usable(ssd->extents.right, &usable,
		extended_area + full_width, extended_area,
		extended_area, full_height);
	LABWC_src_ssd_ssd_extents_c_resize_extent_within_usable(ssd->extents.bottom, &usable,
		0, extended_area + full_height,
		full_width + extended_area * 2, extended_area);
	pixman_region32_fini(&usable);
}
void
ssd_extents_destroy(struct ssd *ssd)
{
	if (!ssd->extents.tree) {
		return;
	}
	wlr_scene_node_destroy(&ssd->extents.tree->node);
	ssd->extents = (struct ssd_extents_scene){0};
}
static void LABWC_src_ssd_ssd_titlebar_c_set_alt_button_icon(struct ssd *ssd, enum lab_node_type type, bool enable);
static void LABWC_src_ssd_ssd_titlebar_c_update_visible_buttons(struct ssd *ssd);
static void jtlabwc_accent_line_color(float out[4]);
static int
ssd_titlebar_accent_line_x(void)
{
	struct theme *theme = rc.theme;
	int x = MAX(1, theme->titlebar_height / 16);
	return x;
}
static int
ssd_titlebar_accent_line_height(void)
{
	return MAX(2, rc.theme->titlebar_height / 2);
}
static int
ssd_titlebar_accent_line_y(void)
{
	return (rc.theme->titlebar_height
		- ssd_titlebar_accent_line_height()) / 2 + 1;
}
static void
ssd_titlebar_accent_line_update(struct ssd *ssd)
{
	struct wlr_scene_rect *accent_line = ssd->titlebar.accent_line;
	if (!accent_line) {
		return;
	}
	wlr_scene_node_set_position(&accent_line->node,
		ssd_titlebar_accent_line_x(),
		ssd_titlebar_accent_line_y());
}
void
ssd_titlebar_create(struct ssd *ssd)
{
	struct view *view = ssd->view;
	struct theme *theme = rc.theme;
	int width = view->current.width;
	ssd->titlebar.tree = lab_wlr_scene_tree_create(ssd->tree);
	node_descriptor_create(&ssd->titlebar.tree->node,
		LAB_NODE_TITLEBAR, view,   NULL);
	wlr_scene_node_set_position(&ssd->titlebar.tree->node,
		0, -theme->titlebar_height);
	float accent_line_color[4];
	jtlabwc_accent_line_color(accent_line_color);
	int accent_line_height = ssd_titlebar_accent_line_height();
	int accent_line_width = MAX(2, theme->titlebar_height / 8);
	ssd->titlebar.bar = lab_wlr_scene_buffer_create(ssd->titlebar.tree,
		&theme->window.titlebar_fill->base);
	if (wlr_renderer_is_pixman(server.renderer)) {
		wlr_scene_buffer_set_filter_mode(
			ssd->titlebar.bar, WLR_SCALE_FILTER_NEAREST);
	}
	wlr_scene_node_set_position(&ssd->titlebar.bar->node, 0, 0);
	wlr_scene_buffer_set_dest_size(ssd->titlebar.bar,
		MAX(width, 0), theme->titlebar_height);
	ssd->titlebar.accent_line = lab_wlr_scene_rect_create(
		ssd->titlebar.tree, accent_line_width, accent_line_height,
		accent_line_color);
	ssd_titlebar_accent_line_update(ssd);
	int y = (theme->titlebar_height - theme->window_button_height) / 2;
	wl_list_init(&ssd->titlebar.buttons_right);
	int x = width - theme->window_titlebar_padding_width + theme->window_button_spacing;
	for (int b = rc.nr_title_buttons_right - 1; b >= 0; b--) {
		x -= theme->window_button_width + theme->window_button_spacing;
		enum lab_node_type type = rc.title_buttons_right[b];
		struct lab_img **imgs =
			theme->window.button_imgs[type];
		attach_ssd_button(&ssd->titlebar.buttons_right, type,
			ssd->titlebar.tree, imgs, x, y, view);
	}
	LABWC_src_ssd_ssd_titlebar_c_update_visible_buttons(ssd);
	if (view->maximized) {
		LABWC_src_ssd_ssd_titlebar_c_set_alt_button_icon(ssd, LAB_NODE_BUTTON_MAXIMIZE, true);
		ssd->state.was_maximized = true;
	}
}
static void
LABWC_src_ssd_ssd_titlebar_c_update_button_state(struct ssd_button *button, enum lab_button_state state,
		bool enable)
{
	if (enable) {
		button->state_set |= (uint8_t)state;
	} else {
		button->state_set &= (uint8_t)~state;
	}
	for (uint8_t state_set = LAB_BS_DEFAULT;
			state_set <= LAB_BS_ALL; state_set++) {
		struct scaled_img_buffer *buffer = button->img_buffers[state_set];
		if (!buffer) {
			continue;
		}
		wlr_scene_node_set_enabled(&buffer->scene_buffer->node,
			state_set == button->state_set);
	}
}
static void
LABWC_src_ssd_ssd_titlebar_c_set_alt_button_icon(struct ssd *ssd, enum lab_node_type type, bool enable)
{
	struct ssd_button *button;
	wl_list_for_each(button, &ssd->titlebar.buttons_right, link) {
		if (button->type == type) {
			LABWC_src_ssd_ssd_titlebar_c_update_button_state(button,
				LAB_BS_TOGGLED, enable);
		}
	}
}
static void
LABWC_src_ssd_ssd_titlebar_c_update_visible_buttons(struct ssd *ssd)
{
	struct view *view = ssd->view;
	struct theme *theme = rc.theme;
	int width = MAX(view->current.width - 2 * theme->window_titlebar_padding_width, 0);
	int button_width = theme->window_button_width;
	int button_spacing = theme->window_button_spacing;
	int button_count_right = rc.nr_title_buttons_right;
	assert(button_width > 0);
	while (width < ((button_width + button_spacing) * button_count_right)) {
		button_count_right--;
	}
	int button_count = 0;
	struct ssd_button *button;
	wl_list_for_each(button, &ssd->titlebar.buttons_right, link) {
		wlr_scene_node_set_enabled(button->node,
			button_count < button_count_right);
		button_count++;
	}
}
void
ssd_titlebar_update(struct ssd *ssd)
{
	struct view *view = ssd->view;
	int width = view->current.width;
	struct theme *theme = rc.theme;
	bool maximized = view->maximized;
	if (ssd->state.was_maximized != maximized) {
		LABWC_src_ssd_ssd_titlebar_c_set_alt_button_icon(ssd,
			LAB_NODE_BUTTON_MAXIMIZE, maximized);
		ssd->state.was_maximized = maximized;
	}
	if (width == ssd->state.geometry.width) {
		return;
	}
	LABWC_src_ssd_ssd_titlebar_c_update_visible_buttons(ssd);
	int y = (theme->titlebar_height - theme->window_button_height) / 2;
	int x;
	wlr_scene_buffer_set_dest_size(ssd->titlebar.bar,
		MAX(width, 0), theme->titlebar_height);
	struct ssd_button *button;
	x = width - theme->window_titlebar_padding_width + theme->window_button_spacing;
	wl_list_for_each(button, &ssd->titlebar.buttons_right, link) {
		x -= theme->window_button_width + theme->window_button_spacing;
		wlr_scene_node_set_position(button->node, x, y);
	}
}
void
ssd_titlebar_destroy(struct ssd *ssd)
{
	if (!ssd->titlebar.tree) {
		return;
	}
	wlr_scene_node_destroy(&ssd->titlebar.tree->node);
	ssd->titlebar = (struct ssd_titlebar_scene){0};
}
void
ssd_update_hovered_button(struct wlr_scene_node *node)
{
	struct ssd_button *button = NULL;
	if (node && node->data) {
		button = node_try_ssd_button_from_node(node);
		if (button == server.hovered_button) {
			return;
		}
	}
	if (server.hovered_button) {
		LABWC_src_ssd_ssd_titlebar_c_update_button_state(server.hovered_button, LAB_BS_HOVERED, false);
	}
	server.hovered_button = button;
	if (button) {
		LABWC_src_ssd_ssd_titlebar_c_update_button_state(button, LAB_BS_HOVERED, true);
	}
}
struct border
ssd_thickness(struct view *view)
{
	assert(view);
	if (!view->ssd_mode || view->fullscreen) {
		return (struct border){ 0 };
	}
	struct theme *theme = rc.theme;
	if (view->maximized) {
		struct border thickness = { 0 };
		if (view_titlebar_visible(view)) {
			thickness.top += theme->titlebar_height;
		}
		return thickness;
	}
	struct border thickness = {
		.top = theme->titlebar_height + theme->border_width,
		.right = theme->border_width,
		.bottom = theme->border_width,
		.left = theme->border_width,
	};
	if (!view_titlebar_visible(view)) {
		thickness.top -= theme->titlebar_height;
	}
	return thickness;
}
struct wlr_box
ssd_max_extents(struct view *view)
{
	assert(view);
	struct border border = ssd_thickness(view);
	int eff_width = view->current.width;
	int eff_height = view_effective_height(view,   false);
	return (struct wlr_box){
		.x = view->current.x - border.left,
		.y = view->current.y - border.top,
		.width = eff_width + border.left + border.right,
		.height = eff_height + border.top + border.bottom,
	};
}
enum lab_node_type
ssd_get_resizing_type(const struct ssd *ssd, struct wlr_cursor *cursor)
{
	struct view *view = ssd ? ssd->view : NULL;
	if (!view || !cursor || !view->ssd_mode || view->fullscreen) {
		return LAB_NODE_NONE;
	}
	struct wlr_box view_box = view->current;
	view_box.height = view_effective_height(view,   false);
	if (view_titlebar_visible(view)) {
		int titlebar_height = rc.theme->titlebar_height;
		view_box.y -= titlebar_height;
		view_box.height += titlebar_height;
	}
	if (wlr_box_contains_point(&view_box, cursor->x, cursor->y)) {
		return LAB_NODE_NONE;
	}
	int corner_height = MAX(0, MIN(rc.resize_corner_range, view_box.height / 2));
	int corner_width = MAX(0, MIN(rc.resize_corner_range, view_box.width / 2));
	bool left = cursor->x < view_box.x + corner_width;
	bool right = cursor->x > view_box.x + view_box.width - corner_width;
	bool top = cursor->y < view_box.y + corner_height;
	bool bottom = cursor->y > view_box.y + view_box.height - corner_height;
	if (top && left) {
		return LAB_NODE_CORNER_TOP_LEFT;
	} else if (top && right) {
		return LAB_NODE_CORNER_TOP_RIGHT;
	} else if (bottom && left) {
		return LAB_NODE_CORNER_BOTTOM_LEFT;
	} else if (bottom && right) {
		return LAB_NODE_CORNER_BOTTOM_RIGHT;
	} else if (top) {
		return LAB_NODE_BORDER_TOP;
	} else if (bottom) {
		return LAB_NODE_BORDER_BOTTOM;
	} else if (left) {
		return LAB_NODE_BORDER_LEFT;
	} else if (right) {
		return LAB_NODE_BORDER_RIGHT;
	}
	return LAB_NODE_NONE;
}
struct ssd *
ssd_create(struct view *view, bool active)
{
	assert(view);
	struct ssd *ssd = znew(*ssd);
	ssd->view = view;
	ssd->tree = lab_wlr_scene_tree_create(view->scene_tree);
	node_descriptor_create(&ssd->tree->node,
		LAB_NODE_SSD_ROOT, view,   NULL);
	wlr_scene_node_lower_to_bottom(&ssd->tree->node);
	ssd->titlebar.height = rc.theme->titlebar_height;
	ssd_extents_create(ssd);
	ssd_titlebar_create(ssd);
	ssd_border_create(ssd);
	if (!view_titlebar_visible(view)) {
		ssd_set_titlebar(ssd, false);
	}
	ssd->margin = ssd_thickness(view);
	ssd_set_active(ssd, active);
	ssd->state.geometry = view->current;
	return ssd;
}
struct border
ssd_get_margin(const struct ssd *ssd)
{
	return ssd ? ssd->margin : (struct border){ 0 };
}
void
ssd_update_margin(struct ssd *ssd)
{
	if (!ssd) {
		return;
	}
	ssd->margin = ssd_thickness(ssd->view);
}
void
ssd_update_geometry(struct ssd *ssd)
{
	if (!ssd) {
		return;
	}
	struct view *view = ssd->view;
	assert(view);
	struct wlr_box cached = ssd->state.geometry;
	struct wlr_box current = view->current;
	int eff_width = current.width;
	int eff_height = view_effective_height(view,   false);
	bool update_area = eff_width != cached.width || eff_height != cached.height;
	bool update_extents = update_area
		|| current.x != cached.x || current.y != cached.y;
	bool maximized = view->maximized;
	bool state_changed = ssd->state.was_maximized != maximized;
	ssd_set_titlebar(ssd, view_titlebar_visible(view));
	if (update_extents) {
		ssd_extents_update(ssd);
	}
	if (update_area || state_changed) {
		ssd_titlebar_update(ssd);
		ssd_border_update(ssd);
	}
	if (update_extents) {
		ssd->state.geometry = current;
	}
}
void
ssd_set_titlebar(struct ssd *ssd, bool enabled)
{
	if (!ssd || ssd->titlebar.tree->node.enabled == enabled) {
		return;
	}
	wlr_scene_node_set_enabled(&ssd->titlebar.tree->node, enabled);
	ssd->titlebar.height = enabled ? rc.theme->titlebar_height : 0;
	ssd_border_update(ssd);
	ssd_extents_update(ssd);
	ssd->margin = ssd_thickness(ssd->view);
}
void
ssd_destroy(struct ssd *ssd)
{
	if (!ssd) {
		return;
	}
	struct view *view = ssd->view;
	if (server.hovered_button && node_view_from_node(
			server.hovered_button->node) == view) {
		server.hovered_button = NULL;
	}
	jtlabwc_border_anim_stop(&view->border_anim);
	ssd_titlebar_destroy(ssd);
	ssd_border_destroy(ssd);
	ssd_extents_destroy(ssd);
	wlr_scene_node_destroy(&ssd->tree->node);
	free(ssd);
}
static void
ssd_update_top_border_color(struct ssd *ssd)
{
	if (!ssd->border.top) {
		return;
	}
	float *color = rc.theme->window.border_color;
	wlr_scene_rect_set_color(ssd->border.top, color);
}
void
ssd_set_active(struct ssd *ssd, bool active)
{
	if (!ssd) {
		return;
	}
	ssd->active = active;
	if (ssd->titlebar.accent_line) {
		wlr_scene_node_set_enabled(
			&ssd->titlebar.accent_line->node, active);
	}
	ssd_update_top_border_color(ssd);
	jtlabwc_border_refresh(ssd->view);
}
#ifdef FULLSCREEN_TEARING
struct LABWC_src_tearing_c_tearing_controller {
	struct wlr_tearing_control_v1 *tearing_control;
	struct wl_listener set_hint;
	struct wl_listener destroy;
};
static void
LABWC_src_tearing_c_handle_controller_set_hint(struct wl_listener *listener, void *data)
{
	struct LABWC_src_tearing_c_tearing_controller *controller = wl_container_of(listener, controller, set_hint);
	struct view *view = view_from_wlr_surface(controller->tearing_control->surface);
	if (view) {
		view->tearing_hint = controller->tearing_control->current;
	}
}
static void
LABWC_src_tearing_c_handle_controller_destroy(struct wl_listener *listener, void *data)
{
	struct LABWC_src_tearing_c_tearing_controller *controller = wl_container_of(listener, controller, destroy);
	wl_list_remove(&controller->set_hint.link);
	wl_list_remove(&controller->destroy.link);
	free(controller);
}
void
handle_tearing_new_object(struct wl_listener *listener, void *data)
{
	struct wlr_tearing_control_v1 *tearing_control = data;
	struct LABWC_src_tearing_c_tearing_controller *controller = znew(*controller);
	controller->tearing_control = tearing_control;
	controller->set_hint.notify = LABWC_src_tearing_c_handle_controller_set_hint;
	wl_signal_add(&tearing_control->events.set_hint, &controller->set_hint);
	controller->destroy.notify = LABWC_src_tearing_c_handle_controller_destroy;
	wl_signal_add(&tearing_control->events.destroy, &controller->destroy);
}
#endif
struct LABWC_src_theme_c_button {
	const char *name;
	const char *alt_name;
	const char *fallback_button;
	enum lab_node_type type;
	uint8_t state_set;
};
#define zero_array(arr) memset(arr, 0, sizeof(arr))
static void
LABWC_src_theme_c_zdrop(struct lab_data_buffer **buffer)
{
	if (*buffer) {
		wlr_buffer_drop(&(*buffer)->base);
		*buffer = NULL;
	}
}
static void
LABWC_src_theme_c_whiten_button(cairo_t *cairo, int w, int h)
{
	cairo_set_operator(cairo, CAIRO_OPERATOR_IN);
	cairo_set_source_rgba(cairo, 1.0, 1.0, 1.0, 1.0);
	cairo_rectangle(cairo, 0, 0, w, h);
	cairo_fill(cairo);
	cairo_set_operator(cairo, CAIRO_OPERATOR_OVER);
}
static void
LABWC_src_theme_c_draw_hover_overlay_on_button(cairo_t *cairo, int w, int h)
{
	set_cairo_color(cairo, rc.theme->window_button_hover_bg_color);
	cairo_rectangle(cairo, 0, 0, w, h);
	cairo_fill(cairo);
}
static void
LABWC_src_theme_c_load_button(struct theme *theme, struct LABWC_src_theme_c_button *b)
{
	struct lab_img *(*button_imgs)[LAB_BS_ALL + 1] =
		theme->window.button_imgs;
	struct lab_img **img = &button_imgs[b->type][b->state_set];
	float *rgba = theme->window.button_colors[b->type];
	assert(!*img);
	if (!*img && b->fallback_button) {
		*img = lab_img_load_from_bitmap(b->fallback_button, rgba);
	}
	if (!*img && (b->state_set & LAB_BS_HOVERED)) {
		struct lab_img *non_hover_img =
			button_imgs[b->type][b->state_set & ~LAB_BS_HOVERED];
		*img = lab_img_copy(non_hover_img);
		if (*img) {
			lab_img_add_modifier(*img, LABWC_src_theme_c_whiten_button);
			lab_img_add_modifier(*img,
				LABWC_src_theme_c_draw_hover_overlay_on_button);
		}
	}
}
static void
LABWC_src_theme_c_load_buttons(struct theme *theme)
{
	struct LABWC_src_theme_c_button buttons[] = { {
		.name = "iconify",
		.fallback_button = (const char[]){ 0x00, 0x00, 0x00, 0x00, 0x3f, 0x3f },
		.type = LAB_NODE_BUTTON_ICONIFY,
		.state_set = 0,
	}, {
		.name = "max",
		.fallback_button = (const char[]){ 0x3f, 0x3f, 0x21, 0x21, 0x21, 0x3f },
		.type = LAB_NODE_BUTTON_MAXIMIZE,
		.state_set = 0,
	}, {
		.name = "max_toggled",
		.fallback_button = (const char[]){ 0x3e, 0x22, 0x2f, 0x29, 0x39, 0x0f },
		.type = LAB_NODE_BUTTON_MAXIMIZE,
		.state_set = LAB_BS_TOGGLED,
	}, {
		.name = "close",
		.fallback_button = (const char[]){ 0x33, 0x3f, 0x1e, 0x1e, 0x3f, 0x33 },
		.type = LAB_NODE_BUTTON_CLOSE,
		.state_set = 0,
	}, {
		.name = "iconify_hover",
		.type = LAB_NODE_BUTTON_ICONIFY,
		.state_set = LAB_BS_HOVERED,
	}, {
		.name = "max_hover",
		.type = LAB_NODE_BUTTON_MAXIMIZE,
		.state_set = LAB_BS_HOVERED,
	}, {
		.name = "max_toggled_hover",
		.alt_name = "max_hover_toggled",
		.type = LAB_NODE_BUTTON_MAXIMIZE,
		.state_set = LAB_BS_TOGGLED | LAB_BS_HOVERED,
	}, {
		.name = "close_hover",
		.type = LAB_NODE_BUTTON_CLOSE,
		.state_set = LAB_BS_HOVERED,
	}, };
	for (size_t i = 0; i < ARRAY_SIZE(buttons); ++i) {
		struct LABWC_src_theme_c_button *b = &buttons[i];
		LABWC_src_theme_c_load_button(theme, b);
	}
}
static int
LABWC_src_theme_c_hex_to_dec(char c)
{
	if (c >= '0' && c <= '9') {
		return c - '0';
	}
	if (c >= 'a' && c <= 'f') {
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F') {
		return c - 'A' + 10;
	}
	return 0;
}
static void
LABWC_src_theme_c_parse_hexstr(const char *hex, float *rgba)
{
	if (hex[0] != '#') {
		return;
	}
	size_t len = strlen(hex);
	if (len == 4) {
		rgba[0] = (float)((LABWC_src_theme_c_hex_to_dec(hex[1]) * 16) / 255.0);
		rgba[1] = (float)((LABWC_src_theme_c_hex_to_dec(hex[2]) * 16) / 255.0);
		rgba[2] = (float)((LABWC_src_theme_c_hex_to_dec(hex[3]) * 16) / 255.0);
	} else if (len >= 7) {
		rgba[0] = (float)((LABWC_src_theme_c_hex_to_dec(hex[1]) * 16
			+ LABWC_src_theme_c_hex_to_dec(hex[2])) / 255.0);
		rgba[1] = (float)((LABWC_src_theme_c_hex_to_dec(hex[3]) * 16
			+ LABWC_src_theme_c_hex_to_dec(hex[4])) / 255.0);
		rgba[2] = (float)((LABWC_src_theme_c_hex_to_dec(hex[5]) * 16
			+ LABWC_src_theme_c_hex_to_dec(hex[6])) / 255.0);
	} else {
		return;
	}
	rgba[3] = 1.0;
	if (len >= 9 && hex[7] == ' ') {
		rgba[3] = (float)(atoi(hex + 8) / 100.0);
	} else if (len == 9) {
		rgba[3] = (float)((LABWC_src_theme_c_hex_to_dec(hex[7]) * 16
			+ LABWC_src_theme_c_hex_to_dec(hex[8])) / 255.0);
	} else if (len > 7) {
	}
	rgba[0] *= rgba[3];
	rgba[1] *= rgba[3];
	rgba[2] *= rgba[3];
}
static enum lab_justification
LABWC_src_theme_c_parse_justification(const char *str)
{
	if (!strcasecmp(str, "Center")) {
		return LAB_JUSTIFY_CENTER;
	} else if (!strcasecmp(str, "Right")) {
		return LAB_JUSTIFY_RIGHT;
	} else {
		return LAB_JUSTIFY_LEFT;
	}
}
static void
LABWC_src_theme_c_theme_builtin(struct theme *theme)
{
	theme->border_width = 1;
	theme->window_titlebar_padding_height = 0;
	theme->window_titlebar_padding_width = 0;
	LABWC_src_theme_c_parse_hexstr("#404040", theme->window.border_color);
	theme->window.title_bg.gradient = LAB_GRADIENT_NONE;
	LABWC_src_theme_c_parse_hexstr("#030303f5", theme->window.title_bg.color);
	theme->window.title_bg.color_split_to[0] = FLT_MIN;
	theme->window.title_bg.color_to[0] = FLT_MIN;
	theme->window.title_bg.color_to_split_to[0] = FLT_MIN;
	LABWC_src_theme_c_parse_hexstr("#ffffff", theme->window.label_text_color);
	theme->window_button_width = 26;
	theme->window_button_height = 26;
	theme->window_button_spacing = 0;
	LABWC_src_theme_c_parse_hexstr("#9999991a", theme->window_button_hover_bg_color);
	for (enum lab_node_type type = LAB_NODE_BUTTON_FIRST;
			type <= LAB_NODE_BUTTON_LAST; type++) {
		LABWC_src_theme_c_parse_hexstr("#ffffff",
			theme->window.button_colors[type]);
	}
	theme->menu_overlap_x = 0;
	theme->menu_overlap_y = JTLABWC_MENU_INSET;
	theme->menu_min_width = 164;
	theme->menu_max_width = 640;
	theme->menu_border_width = 1;
	theme->menu_border_color[0] = FLT_MIN;
	theme->menu_items_padding_x = 13;
	theme->menu_items_padding_y = 5;
	LABWC_src_theme_c_parse_hexstr("#00000000", theme->menu_items_bg_color);
	LABWC_src_theme_c_parse_hexstr("#e8e8e8", theme->menu_items_text_color);
	LABWC_src_theme_c_parse_hexstr("#00000000", theme->menu_items_active_bg_color);
	LABWC_src_theme_c_parse_hexstr("#ffffff", theme->menu_items_active_text_color);
	theme->menu_separator_line_thickness = 1;
	theme->menu_separator_padding_width = 8;
	theme->menu_separator_padding_height = 4;
	LABWC_src_theme_c_parse_hexstr("#ffffff17", theme->menu_separator_color);
	LABWC_src_theme_c_parse_hexstr("#00000000", theme->menu_title_bg_color);
	theme->menu_title_text_justify = LABWC_src_theme_c_parse_justification("Center");
	LABWC_src_theme_c_parse_hexstr("#ffffff", theme->menu_title_text_color);
	LABWC_src_theme_c_parse_hexstr("#030303", theme->osd_bg_color);
	theme->osd_border_width = INT_MIN;
	LABWC_src_theme_c_parse_hexstr("#404040", theme->osd_border_color);
	LABWC_src_theme_c_parse_hexstr("#ffffff", theme->osd_label_text_color);
	if (wlr_renderer_is_pixman(server.renderer)) {
		theme->snapping_overlay_edge.bg_enabled = false;
		theme->snapping_overlay_edge.border_enabled = true;
	} else {
		theme->snapping_overlay_edge.bg_enabled = true;
		theme->snapping_overlay_edge.border_enabled = false;
	}
	LABWC_src_theme_c_parse_hexstr("#8080b340", theme->snapping_overlay_edge.bg_color);
	theme->snapping_overlay_edge.border_width = INT_MIN;
	zero_array(theme->snapping_overlay_edge.border_color);
	theme->snapping_overlay_edge.border_color[0][0] = FLT_MIN;
}
static void
LABWC_src_theme_c_add_color_stop_rgba_premult(cairo_pattern_t *pattern, float offset,
		const float c[4])
{
	float alpha = c[3];
	if (alpha == 0.0f) {
		cairo_pattern_add_color_stop_rgba(pattern, offset, 0, 0, 0, 0);
	} else {
		cairo_pattern_add_color_stop_rgba(pattern, offset,
			c[0] / alpha, c[1] / alpha, c[2] / alpha, alpha);
	}
}
static cairo_pattern_t *
LABWC_src_theme_c_create_titlebar_pattern(const struct theme_background *bg, int height)
{
	cairo_pattern_t *pattern;
	switch (bg->gradient) {
	case LAB_GRADIENT_VERTICAL:
		pattern = cairo_pattern_create_linear(0, 0, 0, height);
		LABWC_src_theme_c_add_color_stop_rgba_premult(pattern, 0, bg->color);
		LABWC_src_theme_c_add_color_stop_rgba_premult(pattern, 1, bg->color_to);
		break;
	case LAB_GRADIENT_SPLITVERTICAL:
		pattern = cairo_pattern_create_linear(0, 0, 0, height);
		LABWC_src_theme_c_add_color_stop_rgba_premult(pattern, 0, bg->color_split_to);
		LABWC_src_theme_c_add_color_stop_rgba_premult(pattern, 0.5, bg->color);
		LABWC_src_theme_c_add_color_stop_rgba_premult(pattern, 0.5, bg->color_to);
		LABWC_src_theme_c_add_color_stop_rgba_premult(pattern, 1, bg->color_to_split_to);
		break;
	case LAB_GRADIENT_NONE:
	default:
		pattern = color_to_pattern(bg->color);
		break;
	}
	return pattern;
}
static struct lab_data_buffer *
LABWC_src_theme_c_create_titlebar_fill(cairo_pattern_t *pattern, int height)
{
	struct lab_data_buffer *fill = buffer_create_cairo(1,
		(uint32_t)height, 1);
	cairo_t *cairo = cairo_create(fill->surface);
	cairo_set_source(cairo, pattern);
	cairo_paint(cairo);
	cairo_surface_flush(fill->surface);
	cairo_destroy(cairo);
	return fill;
}
static void
LABWC_src_theme_c_create_backgrounds(struct theme *theme)
{
	/* Active and inactive windows share one titlebar background. */
	theme->window.titlebar_pattern =
		LABWC_src_theme_c_create_titlebar_pattern(
			&theme->window.title_bg,
			theme->titlebar_height);
	theme->window.titlebar_fill =
		LABWC_src_theme_c_create_titlebar_fill(
			theme->window.titlebar_pattern,
			theme->titlebar_height);
}
static void
LABWC_src_theme_c_copy_color_scaled(float dest[4], const float src[4], float scale)
{
	dest[0] = fminf(src[0] * scale, src[3]);
	dest[1] = fminf(src[1] * scale, src[3]);
	dest[2] = fminf(src[2] * scale, src[3]);
	dest[3] = src[3];
}
static void
LABWC_src_theme_c_fill_background_colors(struct theme_background *bg)
{
	if (bg->color_split_to[0] == FLT_MIN) {
		LABWC_src_theme_c_copy_color_scaled(bg->color_split_to, bg->color, 1.25f);
	}
	if (bg->color_to[0] == FLT_MIN) {
		memcpy(bg->color_to, bg->color, sizeof(bg->color_to));
	}
	if (bg->color_to_split_to[0] == FLT_MIN) {
		LABWC_src_theme_c_copy_color_scaled(bg->color_to_split_to, bg->color_to, 1.0625f);
	}
}
static int
LABWC_src_theme_c_get_titlebar_height(struct theme *theme)
{
	int h = MAX(font_height(&rc.font_activewindow),
		font_height(&rc.font_inactivewindow));
	if (h < theme->window_button_height) {
		h = theme->window_button_height;
	}
	h += 2 * theme->window_titlebar_padding_height;
	return h;
}
static void
LABWC_src_theme_c_post_processing(struct theme *theme)
{
	theme->titlebar_height = LABWC_src_theme_c_get_titlebar_height(theme);
	LABWC_src_theme_c_fill_background_colors(&theme->window.title_bg);
	theme->menu_item_height = 26;
	theme->menu_header_height = 26;
	if (rc.resize_corner_range < 0) {
		rc.resize_corner_range = theme->titlebar_height / 2;
	}
	if (theme->menu_max_width < theme->menu_min_width) {
		theme->menu_max_width = theme->menu_min_width;
	}
	if (theme->menu_border_width == INT_MIN) {
		theme->menu_border_width = theme->border_width;
	}
	if (theme->menu_border_color[0] == FLT_MIN) {
		memcpy(theme->menu_border_color,
			theme->window.border_color,
			sizeof(theme->menu_border_color));
	}
	if (theme->osd_bg_color[0] == FLT_MIN) {
		memcpy(theme->osd_bg_color,
			theme->window.title_bg.color,
			sizeof(theme->osd_bg_color));
	}
	if (theme->osd_border_width == INT_MIN) {
		theme->osd_border_width = theme->border_width;
	}
	if (theme->osd_label_text_color[0] == FLT_MIN) {
		memcpy(theme->osd_label_text_color,
			theme->window.label_text_color,
			sizeof(theme->osd_label_text_color));
	}
	if (theme->osd_border_color[0] == FLT_MIN) {
		memcpy(theme->osd_border_color, theme->osd_label_text_color,
			sizeof(theme->osd_border_color));
	}
	(void)theme;
	if (theme->snapping_overlay_edge.border_width == INT_MIN) {
		theme->snapping_overlay_edge.border_width =
			theme->osd_border_width;
	}
	if (theme->snapping_overlay_edge.border_color[0][0] == FLT_MIN) {
		for (int i = 0; i < 3; i++) {
			memcpy(theme->snapping_overlay_edge.border_color[i],
				theme->osd_border_color,
				sizeof(theme->snapping_overlay_edge.border_color[i]));
		}
	}
}
static void jtlabwc_control_apply_theme_overrides(struct theme *theme);
void
theme_init(struct theme *theme)
{
	LABWC_src_theme_c_theme_builtin(theme);
	LABWC_src_theme_c_post_processing(theme);
	jtlabwc_control_apply_theme_overrides(theme);
	LABWC_src_theme_c_create_backgrounds(theme);
	LABWC_src_theme_c_load_buttons(theme);
}
static void LABWC_src_theme_c_destroy_img(struct lab_img **img)
{
	lab_img_destroy(*img);
	*img = NULL;
}
void
theme_finish(struct theme *theme)
{
	for (enum lab_node_type type = LAB_NODE_BUTTON_FIRST;
			type <= LAB_NODE_BUTTON_LAST; type++) {
		for (uint8_t state_set = LAB_BS_DEFAULT;
				state_set <= LAB_BS_ALL; state_set++) {
			LABWC_src_theme_c_destroy_img(&theme->window
				.button_imgs[type][state_set]);
		}
	}
	zfree_pattern(theme->window.titlebar_pattern);
	LABWC_src_theme_c_zdrop(&theme->window.titlebar_fill);
}
#undef zero_array

#define JTLABWC_CONTROL_SOCKET "jtlabwc-ctl.sock"
#define JTLABWC_CONTROL_BACKLOG 8
#define JTLABWC_CONTROL_LINE_MAX 512
#define JTLABWC_CONTROL_MAX_CLIENTS 3

struct jtlabwc_control_color {
	bool set;
	bool has_alpha;
	float r, g, b, a;
};
struct jtlabwc_control_client {
	struct wl_list link;
	int fd;
	struct wl_event_source *source;
	size_t len;
	bool discard_line;
	char buf[JTLABWC_CONTROL_LINE_MAX];
};
static struct jtlabwc_control_color jtlabwc_close_color;
static struct jtlabwc_control_color jtlabwc_snap_color;
static struct jtlabwc_control_color jtlabwc_accent_color;
static struct jtlabwc_control_color jtlabwc_accent_base;
static struct jtlabwc_control_color jtlabwc_close_before_rainbow;
static struct jtlabwc_control_color jtlabwc_snap_before_rainbow;
static bool jtlabwc_rainbow_colors_saved;
static bool jtlabwc_rainbow_enabled;
static double jtlabwc_rainbow_start;
static struct wl_event_source *jtlabwc_rainbow_timer;
#define JTLABWC_RAINBOW_PERIOD 8.0
#define JTLABWC_RAINBOW_TICK_MS 100
static int jtlabwc_control_fd = -1;
static struct wl_event_source *jtlabwc_control_source;
static char jtlabwc_control_path[sizeof(((struct sockaddr_un *)0)->sun_path)];
static struct wl_list jtlabwc_control_clients;
static bool
jtlabwc_control_parse_color(const char *text, struct jtlabwc_control_color *color)
{
	if (!text) {
		return false;
	}
	if (*text == '#') {
		text++;
	} else if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
		text += 2;
	}
	size_t len = strlen(text);
	if (len != 6 && len != 8) {
		return false;
	}
	unsigned value = 0;
	for (size_t i = 0; i < len; i++) {
		if (!isxdigit((unsigned char)text[i])) {
			return false;
		}
		value = (value << 4)
			| (unsigned)LABWC_src_theme_c_hex_to_dec(text[i]);
	}
	color->set = true;
	if (len == 6) {
		color->r = (float)((value >> 16) & 0xffu) / 255.0f;
		color->g = (float)((value >> 8) & 0xffu) / 255.0f;
		color->b = (float)(value & 0xffu) / 255.0f;
		color->a = 1.0f;
		color->has_alpha = false;
	} else {
		color->r = (float)((value >> 24) & 0xffu) / 255.0f;
		color->g = (float)((value >> 16) & 0xffu) / 255.0f;
		color->b = (float)((value >> 8) & 0xffu) / 255.0f;
		color->a = (float)(value & 0xffu) / 255.0f;
		color->has_alpha = true;
	}
	return true;
}
static void
jtlabwc_control_apply_color(float out[4], const struct jtlabwc_control_color *color)
{
	if (!color->set) {
		return;
	}
	float alpha = color->has_alpha ? color->a : out[3];
	out[0] = color->r * alpha;
	out[1] = color->g * alpha;
	out[2] = color->b * alpha;
	out[3] = alpha;
}
/* Colour of the vertical stripe on the active SSD titlebar.  It follows the
 * accent sent by jtlabwcctl/JTLab and falls back to the theme's close-button
 * colour so the stripe is still visible before an accent arrives. */
static void
jtlabwc_accent_line_color(float out[4])
{
	if (rc.theme) {
		const float *fallback = rc.theme->window
			.button_colors[LAB_NODE_BUTTON_CLOSE];
		memcpy(out, fallback, sizeof(float) * 4);
	} else {
		out[0] = out[1] = out[2] = out[3] = 1.0f;
	}
	jtlabwc_control_apply_color(out, &jtlabwc_accent_color);
}



/* The whole popup is one Cairo buffer, drawn the same way as jtfiles.  The
 * per-item scene trees below it are only hitboxes.  The layout and font
 * description are owned by the caller and reused for every item: a hover
 * redraw walks the whole menu and would otherwise allocate both per item. */
static void
jtlabwc_menu_text(cairo_t *cr, PangoLayout *layout, const char *text,
	double x, double y, uint32_t rgb, double alpha)
{
	if (!text || !*text) {
		return;
	}
	cairo_set_source_rgba(cr,
		((rgb >> 16) & 0xffu) / 255.0,
		((rgb >> 8) & 0xffu) / 255.0,
		(rgb & 0xffu) / 255.0, alpha);
	cairo_move_to(cr, x, y);
	pango_layout_set_text(layout, text, -1);
	pango_cairo_update_layout(cr, layout);
	pango_cairo_show_layout(cr, layout);
}

static struct lab_data_buffer *
jtlabwc_menu_draw_buffer(struct menu *menu)
{
	int width = menu->size.width;
	int height = menu->size.height;
	if (width <= 0 || height <= 0) {
		return NULL;
	}
	struct lab_data_buffer *buffer =
		buffer_create_cairo((uint32_t)width, (uint32_t)height, 1.0f);
	if (!buffer) {
		return NULL;
	}
	cairo_t *cr = cairo_create(buffer->surface);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

	/* Frame: same shadow, gradient and border as the jtfiles popup.  Clip
	 * the offset shadow to the panel path so it cannot leak into the
	 * transparent area outside the bottom rounded corners. */
	cairo_save(cr);
	jt_round_rect(cr, 0.0, 0.0,
		(double)width, (double)height, 8.0);
	cairo_clip(cr);
	cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.45);
	jt_round_rect(cr, 2.0, 4.0,
		(double)width, (double)height, 8.0);
	cairo_fill(cr);
	cairo_restore(cr);

	cairo_pattern_t *grad = cairo_pattern_create_linear(
		0.0, 0.0, 0.0, (double)height);
	cairo_pattern_add_color_stop_rgba(grad, 0.0,
		0x1A / 255.0, 0x1B / 255.0, 0x1D / 255.0, 0.98);
	cairo_pattern_add_color_stop_rgba(grad, 1.0,
		0x11 / 255.0, 0x11 / 255.0, 0x13 / 255.0, 0.98);
	cairo_set_source(cr, grad);
	jt_round_rect(cr, 0.0, 0.0,
		(double)width, (double)height, 8.0);
	cairo_fill(cr);
	cairo_pattern_destroy(grad);

	cairo_set_source_rgba(cr, 0x40 / 255.0, 0x40 / 255.0,
		0x40 / 255.0, 0.85);
	cairo_set_line_width(cr, 1.0);
	jt_round_rect(cr, 0.5, 0.5,
		(double)width - 1.0, (double)height - 1.0, 7.5);
	cairo_stroke(cr);

	struct menuitem *item;
	PangoLayout *layout = pango_cairo_create_layout(cr);
	PangoFontDescription *font_desc =
		font_to_pango_desc(&rc.font_menuitem);
	pango_layout_set_font_description(layout, font_desc);
	int cy = JTLABWC_MENU_INSET;
	wl_list_for_each(item, &menu->menuitems, link) {
		if (item->type == LAB_MENU_SEPARATOR_LINE) {
			cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.09);
			cairo_set_line_width(cr, 1.0);
			cairo_move_to(cr, 8.0, cy + 4.0);
			cairo_line_to(cr, (double)width - 8.0, cy + 4.0);
			cairo_stroke(cr);
			cy += rc.theme->menu_separator_line_thickness
				+ 2 * rc.theme->menu_separator_padding_height;
			continue;
		}
		bool hot = item->selectable && menu->selection.item == item;
		if (hot) {
			float accent[4];
			jtlabwc_accent_line_color(accent);
			float fill[4] = {
				accent[0] * 0.28f,
				accent[1] * 0.28f,
				accent[2] * 0.28f,
				accent[3] * 0.28f,
			};
			set_cairo_color(cr, fill);
			jt_round_rect(cr, 5.0, (double)cy,
				(double)width - 10.0, 26.0, 4.0);
			cairo_fill(cr);
		}
		uint32_t col = item->selectable
			? (hot ? 0xffffffu : 0xe8e8e8u) : 0x5c5c5cu;
		jtlabwc_menu_text(cr, layout, item->text, 14.0, cy + 5.0,
			col, 0.97);
		if (item->arrow) {
			cairo_set_source_rgba(cr,
				((col >> 16) & 0xffu) / 255.0,
				((col >> 8) & 0xffu) / 255.0,
				(col & 0xffu) / 255.0, 0.9);
			cairo_move_to(cr, (double)width - 15.0, cy + 9.0);
			cairo_line_to(cr, (double)width - 10.0, cy + 13.0);
			cairo_line_to(cr, (double)width - 15.0, cy + 17.0);
			cairo_close_path(cr);
			cairo_fill(cr);
		}
		cy += 26;
	}
	g_object_unref(layout);
	pango_font_description_free(font_desc);

	cairo_surface_flush(buffer->surface);
	cairo_destroy(cr);
	return buffer;
}

static void
jtlabwc_menu_redraw(struct menu *menu)
{
	if (!menu || !menu->display) {
		return;
	}
	struct lab_data_buffer *buffer = jtlabwc_menu_draw_buffer(menu);
	if (!buffer) {
		return;
	}
	wlr_scene_buffer_set_buffer(menu->display, &buffer->base);
	wlr_buffer_drop(&buffer->base);
}

/* Dash a single accent segment around the same rounded path jtfiles uses. */
static struct lab_data_buffer *
jtlabwc_menu_lap_buffer(int width, int height, float progress)
{
	if (width <= 0 || height <= 0) {
		return NULL;
	}
	struct lab_data_buffer *buffer =
		buffer_create_cairo((uint32_t)width, (uint32_t)height, 1.0f);
	if (!buffer) {
		return NULL;
	}
	cairo_t *cr = cairo_create(buffer->surface);
	cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cr);
	cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

	const double pi = 3.141592653589793;
	double x = 2.5, y = 2.5;
	double w = (double)width - 5.0, h = (double)height - 5.0;
	double r = 6.0;
	if (w < 2.0 * r) {
		r = w / 2.0;
	}
	if (h < 2.0 * r) {
		r = h / 2.0;
	}
	if (r > 0.0 && w > 0.0 && h > 0.0) {
		double top = w - 2.0 * r;
		double side = h - 2.0 * r;
		double perimeter = 2.0 * (top + side) + 2.0 * pi * r;
		if (perimeter > 2.0) {
			double start = 1.5 * top + side + pi * r;
			double seg = fmin(48.0, fmax(14.0, perimeter / 10.0));
			seg = fmin(seg, perimeter / 2.0);
			double alpha = 1.0;
			if ((double)progress < 0.08) {
				alpha = (double)progress / 0.08;
			} else if ((double)progress > 0.92) {
				alpha = (1.0 - (double)progress) / 0.08;
			}
			if (alpha > 0.0) {
				float accent[4];
				jtlabwc_accent_line_color(accent);
				float halo[4] = {
					accent[0] * (float)alpha * 0.18f,
					accent[1] * (float)alpha * 0.18f,
					accent[2] * (float)alpha * 0.18f,
					accent[3] * (float)alpha * 0.18f,
				};
				float core[4] = {
					accent[0] * (float)alpha,
					accent[1] * (float)alpha,
					accent[2] * (float)alpha,
					accent[3] * (float)alpha,
				};
				double dash[2] = {seg, perimeter - seg};
				cairo_set_dash(cr, dash, 2,
					-fmod(start + (double)progress * perimeter,
						perimeter));
				cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

				set_cairo_color(cr, halo);
				cairo_set_line_width(cr,
					(double)JTLABWC_MENU_LAP_THICKNESS + 5.0);
				jt_round_rect(cr, x, y, w, h, r);
				cairo_stroke_preserve(cr);

				/* The path is kept for the core stroke. */
				set_cairo_color(cr, core);
				cairo_set_line_width(cr,
					(double)JTLABWC_MENU_LAP_THICKNESS);
				cairo_stroke(cr);
			}
		}
	}
	cairo_surface_flush(buffer->surface);
	cairo_destroy(cr);
	return buffer;
}

/* One-shot accent border animation.  Two halves start together at the bottom
 * centre, follow the SSD frame in opposite directions, meet at the top
 * centre, then compress away. */
#define JTLABWC_APPEARANCE_CONFIG "appearance.conf"
#define JTLABWC_BORDER_ANIM_TICK_MS 16
#define JTLABWC_BORDER_ANIM_DURATION_MS 900
#define JTLABWC_BORDER_ANIM_FADE 0.08f
#define JTLABWC_BORDER_ANIM_TRAVEL 0.80f
#define JTLABWC_BORDER_ANIM_IMPACT_HOLD 0.25f
/* Two crisp 4px segments, not a full-size Cairo stroke. */
#define JTLABWC_BORDER_ANIM_THICKNESS 4

static bool
jtlabwc_config_bool(const char *value, bool fallback)
{
	if (!strcasecmp(value, "true")) {
		return true;
	}
	if (!strcasecmp(value, "false")) {
		return false;
	}
	return fallback;
}

static void
jtlabwc_border_anim_stop(struct jtlabwc_border_anim *anim)
{
	if (!anim) {
		return;
	}
	/* An SSD rebuild destroys the frame an active sweep is following. Keep
	 * the sweep alive here; jtlabwc_border_refresh() re-points it at the new
	 * frame once the rebuild is done. */
	if (jtlabwc_border_anim_quiet && anim->running) {
		return;
	}
	if (anim->running) {
		wl_list_remove(&anim->link);
		anim->running = false;
	}
	anim->elapsed_ms = 0;
	anim->frame_tree = NULL;
	if (anim->tree) {
		wlr_scene_node_destroy(&anim->tree->node);
		anim->tree = NULL;
		anim->seg[0] = NULL;
		anim->seg[1] = NULL;
	}
}

static bool
jtlabwc_border_anim_step(struct jtlabwc_border_anim *anim)
{
	if (!anim || !anim->running || !anim->tree || !rc.theme
			|| !anim->view || !anim->view->scene_tree) {
		return false;
	}
	if (anim->view->fullscreen || anim->view->maximized
			|| !anim->frame_tree || !anim->frame_tree->node.enabled) {
		jtlabwc_border_anim_stop(anim);
		return false;
	}
	struct wlr_scene_tree *parent = anim->view->scene_tree;
	if (parent && anim->tree->node.parent != parent) {
		wlr_scene_node_reparent(&anim->tree->node, parent);
	}
	/* The tree is raised once at the end; every early exit below stops
	 * the animation and destroys it anyway. */

	anim->elapsed_ms += JTLABWC_BORDER_ANIM_TICK_MS;
	float progress = (float)anim->elapsed_ms
		/ (float)JTLABWC_BORDER_ANIM_DURATION_MS;
	if (progress >= 1.0f) {
		jtlabwc_border_anim_stop(anim);
		return false;
	}

	int border = MAX(1, rc.theme->border_width);
	int thickness = JTLABWC_BORDER_ANIM_THICKNESS;
	/* Centre the 4px stroke inside the border instead of pinning it to the
	 * outer edge when the theme border is thicker. */
	int inset = MAX(0, (border - thickness) / 2);
	int top_offset = anim->view->ssd
		? anim->view->ssd->titlebar.height : 0;
	int content_height = view_effective_height(anim->view, false);
	int left = -border;
	int right = anim->view->current.width + border;
	int top = -(top_offset + border);
	int bottom = content_height + border;
	int frame_width = right - left;
	int frame_height = bottom - top;
	int max_seg = MIN(frame_width - 2 * thickness,
		frame_height - 2 * thickness);
	if (max_seg < 2) {
		jtlabwc_border_anim_stop(anim);
		return false;
	}

	int perimeter = 2 * (frame_width + frame_height);
	int seg = MAX(2, MIN(64, MAX(12, perimeter / 12)));
	seg = MIN(seg, max_seg);
	int bottom_half = (frame_width - seg) / 2;
	int side_length = frame_height - seg;
	int travel_total = 2 * bottom_half + side_length;
	if (bottom_half < 1 || side_length < 1 || travel_total < 1) {
		jtlabwc_border_anim_stop(anim);
		return false;
	}

	int centre_x = (left + right) / 2;
	int left_edge = left + inset;
	int right_edge = right - border + inset;
	int top_edge = top + inset;
	int bottom_edge = bottom - border + inset;
	int x[2] = { centre_x - seg / 2, centre_x - seg / 2 };
	int y[2] = { bottom_edge, bottom_edge };
	int w[2] = { seg, seg };
	int h[2] = { thickness, thickness };

	float travel_progress = progress / JTLABWC_BORDER_ANIM_TRAVEL;
	if (travel_progress > 1.0f) {
		travel_progress = 1.0f;
	}
	float travelled = travel_progress * (float)travel_total;
	if (travelled < (float)bottom_half) {
		/* Both halves leave the bottom centre in opposite directions. */
		int offset = (int)travelled;
		x[0] = centre_x - seg / 2 - offset;
		x[1] = centre_x - seg / 2 + offset;
	} else if (travelled < (float)(bottom_half + side_length)) {
		/* Up the left and right edges. */
		int offset = (int)(travelled - (float)bottom_half);
		x[0] = left_edge;
		x[1] = right_edge;
		y[0] = y[1] = bottom_edge - seg - offset;
		w[0] = w[1] = thickness;
		h[0] = h[1] = seg;
	} else {
		/* In along the top edge towards the centre. */
		int offset = (int)(travelled - (float)(bottom_half + side_length));
		x[0] = left + offset;
		x[1] = right - seg - offset;
		y[0] = y[1] = top_edge;
	}

	float collapse = 0.0f;
	if (progress >= JTLABWC_BORDER_ANIM_TRAVEL) {
		float impact = (progress - JTLABWC_BORDER_ANIM_TRAVEL)
			/ (1.0f - JTLABWC_BORDER_ANIM_TRAVEL);
		collapse = (impact - JTLABWC_BORDER_ANIM_IMPACT_HOLD)
			/ (1.0f - JTLABWC_BORDER_ANIM_IMPACT_HOLD);
		if (collapse < 0.0f) {
			collapse = 0.0f;
		} else if (collapse > 1.0f) {
			collapse = 1.0f;
		}
		int hit_width = MAX(1, (int)((float)seg * (1.0f - collapse)));
		x[0] = x[1] = centre_x - hit_width / 2;
		y[0] = y[1] = top_edge;
		w[0] = w[1] = hit_width;
		h[0] = h[1] = thickness;
	}

	float alpha = 1.0f;
	if (progress < JTLABWC_BORDER_ANIM_FADE) {
		alpha = progress / JTLABWC_BORDER_ANIM_FADE;
	}
	alpha *= 1.0f - collapse;
	float color[4];
	jtlabwc_accent_line_color(color);
	for (int i = 0; i < 4; i++) {
		color[i] *= alpha;
	}

	/* A new 1x1 buffer each tick gives the renderer a fresh texture; the old
	 * two scene locks are released as soon as both segments are replaced. */
	struct lab_data_buffer *buffer = jtlabwc_solid_color_buffer(color);
	if (!buffer) {
		jtlabwc_border_anim_stop(anim);
		return false;
	}
	for (int i = 0; i < 2; i++) {
		if (!anim->seg[i]) {
			anim->seg[i] = lab_wlr_scene_buffer_create(
				anim->tree, &buffer->base);
			jtlabwc_buffer_set_no_input(anim->seg[i]);
		} else {
			wlr_scene_buffer_set_buffer(anim->seg[i], &buffer->base);
		}
		wlr_scene_buffer_set_dest_size(anim->seg[i], w[i], h[i]);
		wlr_scene_node_set_position(&anim->seg[i]->node, x[i], y[i]);
	}
	wlr_buffer_drop(&buffer->base);
	wlr_scene_node_raise_to_top(&anim->tree->node);
	return true;
}

static int
jtlabwc_border_anim_tick(void *data)
{
	(void)data;
	struct jtlabwc_border_anim *anim, *tmp;
	/* step() removes finished animations from the list. */
	wl_list_for_each_safe(anim, tmp, &jtlabwc_border_anim_running, link) {
		jtlabwc_border_anim_step(anim);
	}
	if (wl_list_empty(&jtlabwc_border_anim_running)) {
		if (jtlabwc_border_anim_timer) {
			wl_event_source_timer_update(jtlabwc_border_anim_timer, 0);
		}
		return 0;
	}
	/* Timer sources are not re-armed by the callback return value. */
	if (jtlabwc_border_anim_timer) {
		wl_event_source_timer_update(jtlabwc_border_anim_timer,
			JTLABWC_BORDER_ANIM_TICK_MS);
	}
	return 0;
}

static void
jtlabwc_border_anim_start(struct jtlabwc_border_anim *anim)
{
	if (!jtlabwc_border_anim_enabled || !anim || anim->running
			|| !anim->frame_tree
			|| !anim->view || !anim->view->scene_tree || !rc.theme
			|| anim->view->fullscreen
			|| anim->view->maximized
			|| !anim->frame_tree->node.enabled) {
		return;
	}
	struct wlr_scene_tree *parent = anim->view->scene_tree;
	if (!anim->tree) {
		anim->tree = lab_wlr_scene_tree_create(parent);
	} else if (anim->tree->node.parent != parent) {
		wlr_scene_node_reparent(&anim->tree->node, parent);
	}
	wlr_scene_node_raise_to_top(&anim->tree->node);
	wl_list_insert(&jtlabwc_border_anim_running, &anim->link);
	anim->running = true;
	anim->elapsed_ms = 0;
	jtlabwc_border_anim_step(anim);
	if (!anim->running) {
		return;
	}
	if (!jtlabwc_border_anim_timer && server.wl_event_loop) {
		jtlabwc_border_anim_timer = wl_event_loop_add_timer(
			server.wl_event_loop, jtlabwc_border_anim_tick, NULL);
	}
	if (jtlabwc_border_anim_timer) {
		wl_event_source_timer_update(jtlabwc_border_anim_timer,
			JTLABWC_BORDER_ANIM_TICK_MS);
	}
}

static struct wlr_scene_tree *
jtlabwc_border_anim_frame(struct view *view)
{
	if (!view || !view->ssd) {
		return NULL;
	}
	return view->ssd->border.tree;
}

/* One place decides when the sweep should run.  A frame becoming live covers
 * newly mapped clients, unminimize and decoration changes; an active edge
 * covers focus changes. */
static void
jtlabwc_border_refresh(struct view *view)
{
	if (!view || view->type != LAB_XDG_SHELL_VIEW) {
		return;
	}
	struct jtlabwc_border_anim *anim = &view->border_anim;
	struct wlr_scene_tree *frame = jtlabwc_border_anim_frame(view);
	if (jtlabwc_border_anim_quiet) {
		/* Re-point an active sweep at the freshly rebuilt frame, but do
		 * not start, restart or cancel anything. */
		if (anim->running && frame && frame->node.enabled) {
			anim->view = view;
			anim->frame_tree = frame;
		}
		return;
	}
	bool active = view->ssd ? view->ssd->active : false;
	bool live = jtlabwc_border_anim_enabled
		&& frame && frame->node.enabled
		&& view->scene_tree && view->scene_tree->node.enabled
		&& view->mapped && !view->minimized && !view->fullscreen
		&& !view->maximized
		&& view->current.width > 0
		&& view_effective_height(view, false) > 0;

	anim->view = view;
	if (!live) {
		jtlabwc_border_anim_stop(anim);
		anim->was_live = false;
		anim->was_active = active;
		return;
	}
	anim->frame_tree = frame;
	if (!anim->was_live || (!anim->was_active && active)) {
		jtlabwc_border_anim_start(anim);
	} else if (anim->was_active && !active) {
		jtlabwc_border_anim_stop(anim);
	}
	anim->was_live = true;
	anim->was_active = active;
}

/* Force one sweep on every eligible view. Used when rainbow mode first turns
 * on; ordinary focus/lifecycle refresh still goes through the normal path. */
static void
jtlabwc_border_refresh_all(bool force)
{
	struct view *view;
	wl_list_for_each(view, &server.views, link) {
		if (force) {
			view->border_anim.was_live = false;
		}
		jtlabwc_border_refresh(view);
	}
}

static void
jtlabwc_border_anim_finish(void)
{
	struct view *view;
	jtlabwc_menu_lap_finish();
	wl_list_for_each(view, &server.views, link) {
		jtlabwc_border_anim_stop(&view->border_anim);
	}
	if (jtlabwc_border_anim_timer) {
		wl_event_source_remove(jtlabwc_border_anim_timer);
		jtlabwc_border_anim_timer = NULL;
	}
}

static FILE *
jtlabwc_open_jt_config(const char *filename)
{
	const char *home = getenv("HOME");
	if (!home || !*home) {
		return NULL;
	}
	char path[512];
	snprintf(path, sizeof(path), "%s/.config/jt/%s", home, filename);
	return fopen(path, "r");
}
static char *
jtlabwc_config_line(char *line)
{
	char *p = line;
	while (*p == ' ' || *p == '\t') {
		p++;
	}
	char *end = p + strlen(p);
	while (end > p && (end[-1] == '\n' || end[-1] == '\r'
			|| end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return p;
}

/* Trim a config line in place and split its optional key=value pair.
 * Returns false for blank/comment lines and for empty values.  key is ""
 * when the line is a bare value. */
static bool
jtlabwc_config_next(char *line, char **key, char **value)
{
	char *text = jtlabwc_config_line(line);
	if (!*text || *text == '#') {
		return false;
	}
	*key = "";
	*value = text;
	char *equals = strchr(text, '=');
	if (equals) {
		*equals = '\0';
		*key = text;
		*value = equals + 1;
		char *key_end = *key + strlen(*key);
		while (key_end > *key && (key_end[-1] == ' '
				|| key_end[-1] == '\t')) {
			*--key_end = '\0';
		}
		while (**value == ' ' || **value == '\t') {
			(*value)++;
		}
	}
	return **value;
}

static void
jtlabwc_appearance_config_load(void)
{
	jtlabwc_border_anim_enabled = true;
	FILE *file = jtlabwc_open_jt_config(JTLABWC_APPEARANCE_CONFIG);
	if (!file) {
		return;
	}
	char line[256];
	while (fgets(line, sizeof(line), file)) {
		char *key, *value;
		if (!jtlabwc_config_next(line, &key, &value)) {
			continue;
		}
		if (!*key || !strcmp(key, "accent_border_animation")
				|| !strcmp(key, "jtlabwc_border_anim_enabled")) {
			jtlabwc_border_anim_enabled =
				jtlabwc_config_bool(value, true);
		}
	}
	fclose(file);
	if (!jtlabwc_border_anim_enabled) {
		struct view *view;
		wl_list_for_each(view, &server.views, link) {
			jtlabwc_border_anim_stop(&view->border_anim);
		}
	}
}

/* Remember the built-in colors before any control override is applied so an
 * unset accent can be restored without tearing down the whole theme. */
static struct {
	float close[LAB_NODE_BUTTON_LAST + 1][4];
	struct theme_snapping_overlay edge;
} jtlabwc_theme_defaults;
static bool jtlabwc_theme_defaults_saved;

static void
jtlabwc_control_save_theme_defaults(struct theme *theme)
{
	if (jtlabwc_theme_defaults_saved) {
		return;
	}
	memcpy(jtlabwc_theme_defaults.close, theme->window.button_colors,
		sizeof(jtlabwc_theme_defaults.close));
	jtlabwc_theme_defaults.edge = theme->snapping_overlay_edge;
	jtlabwc_theme_defaults_saved = true;
}

static void
jtlabwc_control_apply_theme_overrides(struct theme *theme)
{
	jtlabwc_control_save_theme_defaults(theme);
	if (jtlabwc_close_color.set) {
		jtlabwc_control_apply_color(
			theme->window.button_colors[LAB_NODE_BUTTON_CLOSE],
			&jtlabwc_close_color);
	} else {
		memcpy(theme->window.button_colors[LAB_NODE_BUTTON_CLOSE],
			jtlabwc_theme_defaults.close[LAB_NODE_BUTTON_CLOSE],
			sizeof(theme->window.button_colors[LAB_NODE_BUTTON_CLOSE]));
	}
	if (jtlabwc_snap_color.set) {
		jtlabwc_control_apply_color(
			theme->snapping_overlay_edge.bg_color, &jtlabwc_snap_color);
		for (int i = 0; i < 3; i++) {
			jtlabwc_control_apply_color(
				theme->snapping_overlay_edge.border_color[i],
				&jtlabwc_snap_color);
		}
	} else {
		theme->snapping_overlay_edge = jtlabwc_theme_defaults.edge;
	}
}
static void
jtlabwc_control_refresh(void)
{
	if (!rc.theme) {
		return;
	}
	scaled_buffer_invalidate_sharing();
	theme_finish(rc.theme);
	theme_init(rc.theme);
	struct view *view;
	wl_list_for_each(view, &server.views, link) {
		view_reload_ssd(view);
	}
	if (server.seat.overlay.rect || server.seat.overlay.timer) {
		overlay_finish(&server.seat);
		overlay_update(&server.seat);
	}
}

static void
jtlabwc_scaled_img_buffer_set(struct scaled_img_buffer *buffer,
	struct lab_img *img)
{
	struct lab_img *copy;
	if (!buffer || !img || !(copy = lab_img_copy(img))) {
		return;
	}
	lab_img_destroy(buffer->img);
	buffer->img = copy;
	scaled_buffer_request_update(buffer->scaled_buffer,
		buffer->width, buffer->height);
}

/* Rebuild only the close-button images whose colour follows the accent. */
static void
jtlabwc_control_refresh_close_images(void)
{
	if (!rc.theme) {
		return;
	}
	struct theme close_theme = {0};
	memcpy(close_theme.window.button_colors[LAB_NODE_BUTTON_CLOSE],
		rc.theme->window.button_colors[LAB_NODE_BUTTON_CLOSE],
		sizeof(rc.theme->window.button_colors[LAB_NODE_BUTTON_CLOSE]));
	struct LABWC_src_theme_c_button close_buttons[] = { {
		.name = "close",
		.fallback_button = (const char[]){ 0x33, 0x3f, 0x1e, 0x1e, 0x3f, 0x33 },
		.type = LAB_NODE_BUTTON_CLOSE,
		.state_set = 0,
	}, {
		.name = "close_hover",
		.type = LAB_NODE_BUTTON_CLOSE,
		.state_set = LAB_BS_HOVERED,
	}, };
	for (size_t i = 0; i < ARRAY_SIZE(close_buttons); i++) {
		LABWC_src_theme_c_load_button(&close_theme, &close_buttons[i]);
	}
	for (uint8_t state = LAB_BS_DEFAULT; state <= LAB_BS_ALL; state++) {
		struct lab_img *img = close_theme.window
			.button_imgs[LAB_NODE_BUTTON_CLOSE][state];
		if (!img) {
			continue;
		}
		lab_img_destroy(rc.theme->window
			.button_imgs[LAB_NODE_BUTTON_CLOSE][state]);
		rc.theme->window.button_imgs[LAB_NODE_BUTTON_CLOSE][state] = img;
		close_theme.window.button_imgs[LAB_NODE_BUTTON_CLOSE][state] = NULL;
	}
	struct view *view;
	wl_list_for_each(view, &server.views, link) {
		if (!view->ssd) {
			continue;
		}
		struct ssd_button *button;
		wl_list_for_each(button, &view->ssd->titlebar.buttons_right, link) {
			if (button->type != LAB_NODE_BUTTON_CLOSE) {
				continue;
			}
			for (uint8_t state = LAB_BS_DEFAULT;
					state <= LAB_BS_ALL; state++) {
				jtlabwc_scaled_img_buffer_set(button->img_buffers[state],
					rc.theme->window
						.button_imgs[LAB_NODE_BUTTON_CLOSE][state]);
			}
		}
	}
	for (uint8_t state = LAB_BS_DEFAULT; state <= LAB_BS_ALL; state++) {
		lab_img_destroy(close_theme.window
			.button_imgs[LAB_NODE_BUTTON_CLOSE][state]);
	}
}

/* Recolor an already-visible snap overlay without destroying it. Rebuilding
 * the overlay here would re-arm its delayed edge-snap timer every color tick. */
static void
jtlabwc_control_refresh_overlay_colors(void)
{
	struct overlay *overlay = &server.seat.overlay;
	if (!rc.theme || !overlay->rect) {
		return;
	}
	struct theme_snapping_overlay *theme = &rc.theme->snapping_overlay_edge;
	if (overlay->rect->fill) {
		wlr_scene_rect_set_color(overlay->rect->fill, theme->bg_color);
	}
	for (int i = 0;
			i < overlay->rect->nr_borders && i < 3; i++) {
		float *color = theme->border_color[i];
		struct border_scene *border = &overlay->rect->borders[i];
		wlr_scene_rect_set_color(border->top, color);
		wlr_scene_rect_set_color(border->right, color);
		wlr_scene_rect_set_color(border->bottom, color);
		wlr_scene_rect_set_color(border->left, color);
	}
}

/* Rainbow ticks only change colors. Update the accent-colored scene nodes in
 * place instead of tearing down the whole theme and reloading every view's
 * decorations sixteen times a second. */
static void
jtlabwc_control_refresh_colors(void)
{
	if (!rc.theme) {
		return;
	}
	jtlabwc_control_apply_theme_overrides(rc.theme);
	float accent_line_color[4];
	jtlabwc_accent_line_color(accent_line_color);
	struct view *view;
	wl_list_for_each(view, &server.views, link) {
		if (!view->ssd) {
			continue;
		}
		if (view->ssd->titlebar.accent_line) {
			wlr_scene_rect_set_color(view->ssd->titlebar.accent_line,
				accent_line_color);
		}
	}
	jtlabwc_control_refresh_close_images();
	jtlabwc_control_refresh_overlay_colors();
}

/* A color refresh must not look like a new window or a focus change to the
 * border animator. */
static void
jtlabwc_control_refresh_quiet(void)
{
	jtlabwc_border_anim_quiet = true;
	jtlabwc_control_refresh_colors();
	jtlabwc_border_anim_quiet = false;
}
static double
jtlabwc_monotonic_seconds(void)
{
	struct timespec now = {0};
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (double)now.tv_sec + (double)now.tv_nsec / 1000000000.0;
}
static void
jtlabwc_rainbow_color(double t, struct jtlabwc_control_color *color)
{
	double phase = fmod(t, JTLABWC_RAINBOW_PERIOD);
	if (phase < 0.0) {
		phase += JTLABWC_RAINBOW_PERIOD;
	}
	double h = phase * (6.0 / JTLABWC_RAINBOW_PERIOD);
	int i = (int)h;
	double f = h - (double)i;
	double q = 1.0 - f;
	double r, g, b;
	switch (i) {
	case 0:
		r = 1.0; g = f;    b = 0.0;
		break;
	case 1:
		r = q;    g = 1.0; b = 0.0;
		break;
	case 2:
		r = 0.0;  g = 1.0; b = f;
		break;
	case 3:
		r = 0.0;  g = q;   b = 1.0;
		break;
	case 4:
		r = f;    g = 0.0; b = 1.0;
		break;
	default:
		r = 1.0;  g = 0.0; b = q;
		break;
	}
	*color = jtlabwc_accent_base;
	color->set = true;
	color->r = (float)lround(r * 255.0) / 255.0f;
	color->g = (float)lround(g * 255.0) / 255.0f;
	color->b = (float)lround(b * 255.0) / 255.0f;
}
static void
jtlabwc_rainbow_stop(void)
{
	jtlabwc_rainbow_enabled = false;
	if (jtlabwc_rainbow_timer) {
		wl_event_source_timer_update(jtlabwc_rainbow_timer, 0);
	}
}
static void
jtlabwc_accent_apply(const struct jtlabwc_control_color *color)
{
	/* The same RGB drives the close button, snap overlay and the active
	 * titlebar stripe; unset colors fall back to the current theme. */
	jtlabwc_close_color = *color;
	jtlabwc_snap_color = *color;
	jtlabwc_accent_color = *color;
}
static bool
jtlabwc_color_equal(const struct jtlabwc_control_color *a,
	const struct jtlabwc_control_color *b)
{
	return a->set == b->set && a->has_alpha == b->has_alpha &&
		a->r == b->r && a->g == b->g && a->b == b->b && a->a == b->a;
}

static bool
jtlabwc_accent_tick(double now)
{
	struct jtlabwc_control_color color;
	if (!jtlabwc_rainbow_enabled) {
		return false;
	}
	jtlabwc_rainbow_color(now - jtlabwc_rainbow_start, &color);
	if (jtlabwc_color_equal(&jtlabwc_accent_color, &color)) {
		return false;
	}
	jtlabwc_accent_apply(&color);
	jtlabwc_control_refresh_quiet();
	return true;
}
static int
jtlabwc_rainbow_tick(void *data)
{
	(void)data;
	if (!jtlabwc_rainbow_enabled) {
		return 0;
	}
	jtlabwc_accent_tick(jtlabwc_monotonic_seconds());
	/* Timer sources are not re-armed by the callback return value. */
	if (jtlabwc_rainbow_timer) {
		wl_event_source_timer_update(jtlabwc_rainbow_timer,
			JTLABWC_RAINBOW_TICK_MS);
	}
	return 0;
}
static void
jtlabwc_rainbow_set(bool on, double now)
{
	bool was_on = jtlabwc_rainbow_enabled;
	if (!on) {
		if (!was_on) {
			return;
		}
		jtlabwc_rainbow_stop();
		if (jtlabwc_rainbow_colors_saved) {
			jtlabwc_close_color = jtlabwc_close_before_rainbow;
			jtlabwc_snap_color = jtlabwc_snap_before_rainbow;
		} else {
			jtlabwc_close_color = jtlabwc_accent_base;
			jtlabwc_snap_color = jtlabwc_accent_base;
		}
		jtlabwc_accent_color = jtlabwc_accent_base;
		jtlabwc_rainbow_colors_saved = false;
		jtlabwc_control_refresh_quiet();
		return;
	}
	if (!was_on) {
		jtlabwc_close_before_rainbow = jtlabwc_close_color;
		jtlabwc_snap_before_rainbow = jtlabwc_snap_color;
		jtlabwc_rainbow_colors_saved = true;
		jtlabwc_rainbow_start = now;
		jtlabwc_rainbow_enabled = true;
		struct jtlabwc_control_color color;
		jtlabwc_rainbow_color(0.0, &color);
		jtlabwc_accent_apply(&color);
		jtlabwc_control_refresh_quiet();
	}
	if (!jtlabwc_rainbow_timer && server.wl_event_loop) {
		jtlabwc_rainbow_timer = wl_event_loop_add_timer(
			server.wl_event_loop, jtlabwc_rainbow_tick, NULL);
	}
	if (jtlabwc_rainbow_timer) {
		wl_event_source_timer_update(jtlabwc_rainbow_timer,
			JTLABWC_RAINBOW_TICK_MS);
	}
	/* Rainbow owns the border colour now. Give it one entrance sweep, then
	 * leave the animator alone while the colour keeps cycling. */
	if (!was_on) {
		jtlabwc_border_refresh_all(true);
	}
}
static void
jtlabwc_accent_set(const struct jtlabwc_control_color *color)
{
	bool was_rainbow = jtlabwc_rainbow_enabled;
	jtlabwc_rainbow_stop();
	jtlabwc_rainbow_colors_saved = false;
	jtlabwc_accent_base = *color;
	jtlabwc_accent_apply(&jtlabwc_accent_base);
	/* An explicit colour still takes over from rainbow, but the takeover is a
	 * colour change, not a new window or focus event. Outside rainbow mode,
	 * keep the old accent-change behaviour. */
	if (was_rainbow) {
		jtlabwc_control_refresh_quiet();
	} else {
		jtlabwc_control_refresh();
	}
}
static void
jtlabwc_rainbow_init(void)
{
	if (!jtlabwc_rainbow_timer && server.wl_event_loop) {
		jtlabwc_rainbow_timer = wl_event_loop_add_timer(
			server.wl_event_loop, jtlabwc_rainbow_tick, NULL);
	}
}
static void
jtlabwc_rainbow_finish(void)
{
	jtlabwc_rainbow_stop();
	if (jtlabwc_rainbow_timer) {
		wl_event_source_remove(jtlabwc_rainbow_timer);
		jtlabwc_rainbow_timer = NULL;
	}
}
#define JTLABWC_KEYBINDS_CONFIG "keybinds.conf"
#define JTLABWC_TERMINAL_DEFAULT "jterm"
#define JTLABWC_TERMINAL_MAX 256

static char jtlabwc_terminal[JTLABWC_TERMINAL_MAX] = JTLABWC_TERMINAL_DEFAULT;

/* Read ~/.config/jt/keybinds.conf.  Only the default terminal command is
 * configurable for now; every other binding stays compiled in.  This must run
 * before rcxml_init() so the default keybind table picks up the command. */
static void
jtlabwc_keybinds_config_load(void)
{
	snprintf(jtlabwc_terminal, sizeof(jtlabwc_terminal), "%s",
		JTLABWC_TERMINAL_DEFAULT);

	FILE *file = jtlabwc_open_jt_config(JTLABWC_KEYBINDS_CONFIG);
	if (!file) {
		return;
	}

	char line[256];
	while (fgets(line, sizeof(line), file)) {
		char *key, *value;
		if (!jtlabwc_config_next(line, &key, &value) || !*key) {
			continue;
		}

		if (!strcmp(key, "terminal")) {
			snprintf(jtlabwc_terminal, sizeof(jtlabwc_terminal),
				"%s", value);
		}
	}
	fclose(file);

	/* Point the compiled-in default binding at the configured command. */
	for (size_t i = 0; key_combos[i].binding; i++) {
		if (!strcmp(key_combos[i].binding, "W-Return") &&
				!strcmp(key_combos[i].action, "Execute")) {
			key_combos[i].attributes[0].value = jtlabwc_terminal;
			break;
		}
	}
}

/* Update the live W-Return binding after a reload.  rcxml_init() has already
 * copied the command into an action argument, so change that copy in place. */
static void
jtlabwc_keybinds_config_apply(void)
{
	struct keybind *keybind;
	wl_list_for_each(keybind, &rc.keybinds, link) {
		if (keybind->modifiers != WLR_MODIFIER_LOGO ||
				keybind->keysyms_len != 1 ||
				keybind->keysyms[0] != XKB_KEY_Return) {
			continue;
		}
		struct action *action;
		wl_list_for_each(action, &keybind->actions, link) {
			if (action->type != ACTION_TYPE_EXECUTE) {
				continue;
			}
			struct action_arg *arg;
			wl_list_for_each(arg, &action->args, link) {
				if (arg->type != LAB_ACTION_ARG_STR ||
						strcasecmp(arg->key, "command")) {
					continue;
				}
				struct LABWC_src_action_c_action_arg_str *str =
					(struct LABWC_src_action_c_action_arg_str *)arg;
				free(str->value);
				str->value = xstrdup(jtlabwc_terminal);
				return;
			}
		}
	}
}

#define JTLABWC_INPUT_CONFIG "input.conf"

static bool
jtlabwc_input_enabled(const char *value)
{
	return !strcmp(value, "1") || !strcmp(value, "on") ||
		!strcmp(value, "true") || !strcmp(value, "yes");
}

/* Read ~/.config/jt/input.conf into the default libinput category and the
 * keyboard repeat settings.  The file is written by jtsettings.  Unknown keys
 * are ignored so the format can grow without breaking an older compositor. */
static void
jtlabwc_input_config_load(void)
{
	struct libinput_category *category = libinput_category_get_default();
	if (!category) {
		return;
	}
	FILE *file = jtlabwc_open_jt_config(JTLABWC_INPUT_CONFIG);
	if (!file) {
		return;
	}

	char line[256];
	while (fgets(line, sizeof(line), file)) {
		char *key, *value;
		if (!jtlabwc_config_next(line, &key, &value) || !*key) {
			continue;
		}

		if (!strcmp(key, "pointer_speed")) {
			double speed = strtod(value, NULL);
			if (speed < -1.0) {
				speed = -1.0;
			} else if (speed > 1.0) {
				speed = 1.0;
			}
			category->pointer_speed = (float)speed;
		} else if (!strcmp(key, "natural_scroll")) {
			category->natural_scroll = jtlabwc_input_enabled(value);
		} else if (!strcmp(key, "tap")) {
			category->tap = jtlabwc_input_enabled(value)
				? LIBINPUT_CONFIG_TAP_ENABLED
				: LIBINPUT_CONFIG_TAP_DISABLED;
		} else if (!strcmp(key, "tap_and_drag")) {
			category->tap_and_drag = jtlabwc_input_enabled(value);
		} else if (!strcmp(key, "disable_while_typing")) {
			category->dwt = jtlabwc_input_enabled(value);
		} else if (!strcmp(key, "left_handed")) {
			category->left_handed = jtlabwc_input_enabled(value);
		} else if (!strcmp(key, "middle_emulation")) {
			category->middle_emu = jtlabwc_input_enabled(value);
		} else if (!strcmp(key, "scroll_method")) {
			if (!strcmp(value, "two_finger")) {
				category->scroll_method =
					LIBINPUT_CONFIG_SCROLL_2FG;
			} else if (!strcmp(value, "edge")) {
				category->scroll_method =
					LIBINPUT_CONFIG_SCROLL_EDGE;
			} else if (!strcmp(value, "button")) {
				category->scroll_method =
					LIBINPUT_CONFIG_SCROLL_ON_BUTTON_DOWN;
			}
		} else if (!strcmp(key, "accel_profile")) {
			if (!strcmp(value, "flat")) {
				category->accel_profile =
					LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT;
			} else if (!strcmp(value, "adaptive")) {
				category->accel_profile =
					LIBINPUT_CONFIG_ACCEL_PROFILE_ADAPTIVE;
			}
		} else if (!strcmp(key, "repeat_rate")) {
			int rate = (int)strtol(value, NULL, 10);
			if (rate < 0) {
				rate = 0;
			} else if (rate > 200) {
				rate = 200;
			}
			rc.repeat_rate = rate;
		} else if (!strcmp(key, "repeat_delay")) {
			int delay = (int)strtol(value, NULL, 10);
			if (delay < 0) {
				delay = 0;
			} else if (delay > 2000) {
				delay = 2000;
			}
			rc.repeat_delay = delay;
		}
	}
	fclose(file);
}

/* Re-apply the default category to every input device already connected. */
static void
jtlabwc_input_config_apply(void)
{
	struct input *input;
	wl_list_for_each(input, &server.seat.inputs, link) {
		LABWC_src_seat_c_configure_libinput(input->wlr_input_device);
	}
}

/* Push the repeat settings to the seat keyboard and any standalone (virtual)
 * keyboards already connected. */
static void
jtlabwc_keyboard_config_apply(void)
{
	if (server.seat.keyboard_group) {
		wlr_keyboard_set_repeat_info(&server.seat.keyboard_group->keyboard,
			rc.repeat_rate, rc.repeat_delay);
	}
	struct input *input;
	wl_list_for_each(input, &server.seat.inputs, link) {
		if (input->wlr_input_device->type != WLR_INPUT_DEVICE_KEYBOARD) {
			continue;
		}
		struct wlr_keyboard *kb =
			wlr_keyboard_from_input_device(input->wlr_input_device);
		if (kb) {
			wlr_keyboard_set_repeat_info(kb, rc.repeat_rate,
				rc.repeat_delay);
		}
	}
}

/* Per-output resolution, frame rate, orientation and position persisted by
 * jtsettings, one file per setting in ~/.config/jt/:
 *   resolution.conf    output=NAME,width=1920,height=1080
 *   framerate.conf     output=NAME,refresh=144
 *   orientation.conf   output=NAME,orientation=portrait,transform=1
 *   position.conf      output=NAME,x=0,y=0
 * "NAME=value" lines are accepted as aliases for the output= form, and
 * resolution also accepts mode=WxH.  The files are parsed into one small
 * cache at startup (before any output exists, so new and hotplugged outputs
 * are configured from it; see configure_new_output and add_output_to_layout)
 * and again on reload, when the values are applied to the outputs that are
 * already connected.  Positions used to live in displays.conf in the same
 * format; it is still read when position.conf has no entries.
 *
 * Refresh rates are stored in Hz (decimals allowed); a value over 1000 is
 * taken to already be in millihertz and matched approximately.  Orientation
 * is stored as a wl_output_transform value; the words landscape/portrait
 * (and normal, 90, 180, 270) are accepted too, with transform= winning when
 * both are present. */
#define JTLABWC_POSITION_CONFIG "position.conf"
#define JTLABWC_DISPLAYS_CONFIG "displays.conf"
#define JTLABWC_RESOLUTION_CONFIG "resolution.conf"
#define JTLABWC_FRAMERATE_CONFIG "framerate.conf"
#define JTLABWC_ORIENTATION_CONFIG "orientation.conf"
#define JTLABWC_OUTPUT_CONFIG_MAX 16
struct jtlabwc_output_entry {
	char name[64];
	int width, height; /* resolution.conf; 0 = unset */
	int refresh_mhz; /* framerate.conf; 0 = unset */
	int transform; /* orientation.conf */
	bool have_transform;
	int x, y; /* position.conf */
	bool have_x, have_y;
};
static struct jtlabwc_output_entry
	jtlabwc_output_entries[JTLABWC_OUTPUT_CONFIG_MAX];
static int jtlabwc_output_entry_count;

static struct jtlabwc_output_entry *
jtlabwc_output_entry_for(const char *name, bool create)
{
	if (!name || !*name) {
		return NULL;
	}
	for (int i = 0; i < jtlabwc_output_entry_count; i++) {
		if (!strcasecmp(name, jtlabwc_output_entries[i].name)) {
			return &jtlabwc_output_entries[i];
		}
	}
	if (!create || jtlabwc_output_entry_count >= JTLABWC_OUTPUT_CONFIG_MAX) {
		return NULL;
	}
	struct jtlabwc_output_entry *entry =
		&jtlabwc_output_entries[jtlabwc_output_entry_count++];
	memset(entry, 0, sizeof(*entry));
	snprintf(entry->name, sizeof(entry->name), "%s", name);
	return entry;
}


int
jtlabwc_orientation_for_output(const char *name)
{
	struct jtlabwc_output_entry *entry =
		jtlabwc_output_entry_for(name, false);
	if (!entry || !entry->have_transform) {
		return -1;
	}
	return entry->transform;
}

bool
jtlabwc_position_for_output(const char *name, int *x, int *y)
{
	struct jtlabwc_output_entry *entry =
		jtlabwc_output_entry_for(name, false);
	if (!entry || !entry->have_x || !entry->have_y) {
		return false;
	}
	*x = entry->x;
	*y = entry->y;
	return true;
}



/* Split one config line into output name and the rest.  Handles both
 * "output=NAME,rest" and the alias form "NAME=value" (rest = value, with
 * *output_form false).  Returns false for lines that are neither. */
static bool
jtlabwc_parse_output_line(char *p, char *name, size_t name_size,
		char **rest, bool *output_form)
{
	*output_form = false;
	*rest = NULL;
	if (!strncmp(p, "output=", 7)) {
		char *comma = strchr(p + 7, ',');
		if (!comma) {
			return false;
		}
		*comma = '\0';
		char *name_end = p + 7 + strlen(p + 7);
		while (name_end > p + 7 && (name_end[-1] == ' '
				|| name_end[-1] == '\t')) {
			*--name_end = '\0';
		}
		if (!p[7]) {
			return false;
		}
		snprintf(name, name_size, "%s", p + 7);
		*rest = comma + 1;
		*output_form = true;
		return true;
	}
	char *equals = strchr(p, '=');
	if (!equals) {
		return false;
	}
	*equals = '\0';
	char *name_end = p + strlen(p);
	while (name_end > p && (name_end[-1] == ' ' || name_end[-1] == '\t')) {
		*--name_end = '\0';
	}
	if (!*p) {
		return false;
	}
	snprintf(name, name_size, "%s", p);
	*rest = equals + 1;
	while (**rest == ' ' || **rest == '\t') {
		(*rest)++;
	}
	return true;
}

/* Value of key= in a comma-separated rest string, or NULL.  Only segment
 * starts are matched, so "x=" does not match inside another key. */
static const char *
jtlabwc_kv(const char *rest, const char *key)
{
	size_t klen = strlen(key);
	const char *p = rest;
	while (p && *p) {
		if (!strncmp(p, key, klen) && p[klen] == '=') {
			return p + klen + 1;
		}
		p = strchr(p, ',');
		if (p) {
			p++;
			while (*p == ' ' || *p == '\t') {
				p++;
			}
		}
	}
	return NULL;
}

static bool
jtlabwc_parse_int(const char *value, int *out)
{
	if (!value || !*value) {
		return false;
	}
	char *end = NULL;
	long parsed = strtol(value, &end, 10);
	if (end == value || parsed < INT_MIN || parsed > INT_MAX) {
		return false;
	}
	*out = (int)parsed;
	return true;
}

static bool
jtlabwc_parse_double(const char *value, double *out)
{
	if (!value || !*value) {
		return false;
	}
	char *end = NULL;
	double parsed = strtod(value, &end);
	if (end == value || !isfinite(parsed)) {
		return false;
	}
	*out = parsed;
	return true;
}

static bool
jtlabwc_parse_wxh(const char *value, int *width, int *height)
{
	int w = 0, h = 0;
	if (!jtlabwc_parse_int(value, &w)) {
		return false;
	}
	const char *x = strchr(value, 'x');
	if (!x) {
		x = strchr(value, 'X');
	}
	if (!x || !jtlabwc_parse_int(x + 1, &h) || w <= 0 || h <= 0) {
		return false;
	}
	*width = w;
	*height = h;
	return true;
}

/* Orientation word or number to a wl_output_transform value, or -1. */
static int
jtlabwc_orientation_value(const char *value)
{
	int degrees = 0;
	if (jtlabwc_parse_int(value, &degrees)) {
		switch (degrees) {
		case 0 ... 7:
			/* Already a wl_output_transform value. */
			return degrees;
		case 90:
			return 1;
		case 180:
			return 2;
		case 270:
			return 3;
		default:
			break;
		}
	}
	if (!strncasecmp(value, "portrait", 8)) {
		return 1;
	}
	if (!strncasecmp(value, "landscape", 9)
			|| !strncasecmp(value, "normal", 6)) {
		return 0;
	}
	return -1;
}

static int
jtlabwc_refresh_mhz_value(const char *value)
{
	double hz = 0;
	if (!jtlabwc_parse_double(value, &hz) || hz <= 0) {
		return 0;
	}
	long mhz = hz > 1000.0 ? lround(hz) : lround(hz * 1000.0);
	if (mhz <= 0 || mhz > 10000000L) {
		return 0;
	}
	return (int)mhz;
}

static void
jtlabwc_resolution_config_load(void)
{
	for (int i = 0; i < jtlabwc_output_entry_count; i++) {
		jtlabwc_output_entries[i].width = 0;
		jtlabwc_output_entries[i].height = 0;
	}
	FILE *file = jtlabwc_open_jt_config(JTLABWC_RESOLUTION_CONFIG);
	if (!file) {
		return;
	}
	char line[256];
	char name[64];
	while (fgets(line, sizeof(line), file)) {
		char *p = jtlabwc_config_line(line);
		if (!*p || *p == '#') {
			continue;
		}
		char *rest = NULL;
		bool output_form = false;
		if (!jtlabwc_parse_output_line(p, name, sizeof(name), &rest,
				&output_form)) {
			continue;
		}
		int width = 0, height = 0;
		if (output_form) {
			const char *value;
			if ((value = jtlabwc_kv(rest, "width")) != NULL) {
				jtlabwc_parse_int(value, &width);
			}
			if ((value = jtlabwc_kv(rest, "height")) != NULL) {
				jtlabwc_parse_int(value, &height);
			}
			if (width <= 0 || height <= 0) {
				const char *mode = jtlabwc_kv(rest, "mode");
				if (!mode) {
					mode = jtlabwc_kv(rest, "resolution");
				}
				if (mode) {
					jtlabwc_parse_wxh(mode, &width, &height);
				}
			}
		} else {
			jtlabwc_parse_wxh(rest, &width, &height);
		}
		if (width <= 0 || height <= 0) {
			continue;
		}
		struct jtlabwc_output_entry *entry =
			jtlabwc_output_entry_for(name, true);
		if (entry) {
			entry->width = width;
			entry->height = height;
		}
	}
	fclose(file);
}

static void
jtlabwc_framerate_config_load(void)
{
	for (int i = 0; i < jtlabwc_output_entry_count; i++) {
		jtlabwc_output_entries[i].refresh_mhz = 0;
	}
	FILE *file = jtlabwc_open_jt_config(JTLABWC_FRAMERATE_CONFIG);
	if (!file) {
		return;
	}
	static const char *const refresh_keys[] = {
		"refresh", "framerate", "frame_rate", "rate", "hz",
	};
	char line[256];
	char name[64];
	while (fgets(line, sizeof(line), file)) {
		char *p = jtlabwc_config_line(line);
		if (!*p || *p == '#') {
			continue;
		}
		char *rest = NULL;
		bool output_form = false;
		if (!jtlabwc_parse_output_line(p, name, sizeof(name), &rest,
				&output_form)) {
			continue;
		}
		int refresh_mhz = 0;
		if (output_form) {
			for (size_t i = 0; i < ARRAY_SIZE(refresh_keys); i++) {
				const char *value =
					jtlabwc_kv(rest, refresh_keys[i]);
				if (value) {
					refresh_mhz =
						jtlabwc_refresh_mhz_value(value);
					break;
				}
			}
		} else {
			refresh_mhz = jtlabwc_refresh_mhz_value(rest);
		}
		if (refresh_mhz <= 0) {
			continue;
		}
		struct jtlabwc_output_entry *entry =
			jtlabwc_output_entry_for(name, true);
		if (entry) {
			entry->refresh_mhz = refresh_mhz;
		}
	}
	fclose(file);
}

static void
jtlabwc_orientation_config_load(void)
{
	for (int i = 0; i < jtlabwc_output_entry_count; i++) {
		jtlabwc_output_entries[i].have_transform = false;
		jtlabwc_output_entries[i].transform = 0;
	}
	FILE *file = jtlabwc_open_jt_config(JTLABWC_ORIENTATION_CONFIG);
	if (!file) {
		return;
	}
	char line[256];
	char name[64];
	while (fgets(line, sizeof(line), file)) {
		char *p = jtlabwc_config_line(line);
		if (!*p || *p == '#') {
			continue;
		}
		char *rest = NULL;
		bool output_form = false;
		if (!jtlabwc_parse_output_line(p, name, sizeof(name), &rest,
				&output_form)) {
			continue;
		}
		int transform = -1;
		if (output_form) {
			const char *value;
			if ((value = jtlabwc_kv(rest, "orientation")) != NULL) {
				transform = jtlabwc_orientation_value(value);
			}
			if ((value = jtlabwc_kv(rest, "transform")) != NULL) {
				int parsed = 0;
				if (jtlabwc_parse_int(value, &parsed)
						&& parsed >= 0 && parsed <= 7) {
					transform = parsed;
				}
			}
		} else {
			transform = jtlabwc_orientation_value(rest);
		}
		if (transform < 0) {
			continue;
		}
		struct jtlabwc_output_entry *entry =
			jtlabwc_output_entry_for(name, true);
		if (entry) {
			entry->transform = transform;
			entry->have_transform = true;
		}
	}
	fclose(file);
}

/* Parse one position file into the cache; returns how many complete
 * positions it produced. */
static int
jtlabwc_position_config_parse(const char *filename)
{
	FILE *file = jtlabwc_open_jt_config(filename);
	if (!file) {
		return 0;
	}
	int found = 0;
	char line[256];
	char name[64];
	while (fgets(line, sizeof(line), file)) {
		char *p = jtlabwc_config_line(line);
		if (!*p || *p == '#') {
			continue;
		}
		char *rest = NULL;
		bool output_form = false;
		if (!jtlabwc_parse_output_line(p, name, sizeof(name), &rest,
				&output_form)) {
			continue;
		}
		int x = 0, y = 0;
		bool have_x = false, have_y = false;
		if (output_form) {
			const char *value;
			if ((value = jtlabwc_kv(rest, "x")) != NULL) {
				have_x = jtlabwc_parse_int(value, &x);
			}
			if ((value = jtlabwc_kv(rest, "y")) != NULL) {
				have_y = jtlabwc_parse_int(value, &y);
			}
		} else {
			char *comma = strchr(rest, ',');
			if (comma) {
				have_x = jtlabwc_parse_int(rest, &x);
				have_y = jtlabwc_parse_int(comma + 1, &y);
			}
		}
		if (!have_x || !have_y) {
			continue;
		}
		struct jtlabwc_output_entry *entry =
			jtlabwc_output_entry_for(name, true);
		if (entry) {
			entry->x = x;
			entry->y = y;
			entry->have_x = true;
			entry->have_y = true;
			found++;
		}
	}
	fclose(file);
	return found;
}

static void
jtlabwc_position_config_load(void)
{
	for (int i = 0; i < jtlabwc_output_entry_count; i++) {
		jtlabwc_output_entries[i].have_x = false;
		jtlabwc_output_entries[i].have_y = false;
	}
	if (jtlabwc_position_config_parse(JTLABWC_POSITION_CONFIG) == 0) {
		jtlabwc_position_config_parse(JTLABWC_DISPLAYS_CONFIG);
	}
}

/* The mode an output should use from the persisted resolution and frame
 * rate, or NULL when neither file has an entry for it.  With a persisted
 * resolution only modes of that size are considered; the frame rate then
 * picks the closest refresh, and the preferred mode breaks ties. */
struct wlr_output_mode *
jtlabwc_persisted_mode(struct wlr_output *output)
{
	if (!output || !output->name) {
		return NULL;
	}
	struct jtlabwc_output_entry *entry =
		jtlabwc_output_entry_for(output->name, false);
	if (!entry) {
		return NULL;
	}
	bool have_resolution = entry->width > 0 && entry->height > 0;
	int rate = entry->refresh_mhz;
	if (!have_resolution && rate <= 0) {
		return NULL;
	}
	struct wlr_output_mode *preferred = wlr_output_preferred_mode(output);
	struct wlr_output_mode *best = NULL;
	long best_diff = LONG_MAX;
	bool best_is_preferred = false;
	struct wlr_output_mode *mode;
	wl_list_for_each(mode, &output->modes, link) {
		if (have_resolution && (mode->width != entry->width
				|| mode->height != entry->height)) {
			continue;
		}
		if (rate > 0) {
			long diff = labs((long)mode->refresh - (long)rate);
			bool is_preferred = mode == preferred;
			if (!best || diff < best_diff
					|| (diff == best_diff && is_preferred
						&& !best_is_preferred)) {
				best = mode;
				best_diff = diff;
				best_is_preferred = is_preferred;
			}
		} else {
			if (mode == preferred) {
				return mode;
			}
			if (!best) {
				best = mode;
			}
		}
	}
	return best;
}

/* Push the cached mode and orientation to outputs that are already
 * connected.  Outputs already in the persisted state are left alone, so a
 * reload after jtsettings applied a configuration through
 * wlr-output-management is a no-op. */
static void
jtlabwc_output_mode_config_apply(void)
{
	bool changed = false;
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		if (!output_is_usable(output) || !output->wlr_output) {
			continue;
		}
		struct wlr_output *wlr_output = output->wlr_output;
		struct wlr_output_mode *mode = jtlabwc_persisted_mode(wlr_output);
		int transform = jtlabwc_orientation_for_output(wlr_output->name);
		bool want_mode = mode && mode != wlr_output->current_mode;
		bool want_transform = transform >= 0
			&& transform != (int)wlr_output->transform;
		if (!want_mode && !want_transform) {
			continue;
		}
		struct wlr_output_state test_state;
		wlr_output_state_init(&test_state);
		if (want_mode) {
			wlr_output_state_set_mode(&test_state, mode);
		}
		if (want_transform) {
			wlr_output_state_set_transform(&test_state,
				(enum wl_output_transform)transform);
		}
		bool tested_ok = wlr_output_test_state(wlr_output, &test_state);
		wlr_output_state_finish(&test_state);
		if (!tested_ok) {
			continue;
		}
		if (want_mode) {
			wlr_output_state_set_mode(&output->pending, mode);
		}
		if (want_transform) {
			wlr_output_state_set_transform(&output->pending,
				(enum wl_output_transform)transform);
		}
		if (output_state_commit(output)) {
			changed = true;
			wlr_output_schedule_frame(wlr_output);
		}
	}
	if (changed) {
		LABWC_src_output_c_do_output_layout_change();
	}
}

/* Re-read the position cache and place the outputs that have a persisted
 * position. */
static void
jtlabwc_displays_config_load(void)
{
	jtlabwc_position_config_load();
	bool moved = false;
	for (int i = 0; i < jtlabwc_output_entry_count; i++) {
		struct jtlabwc_output_entry *entry =
			&jtlabwc_output_entries[i];
		if (!entry->have_x || !entry->have_y) {
			continue;
		}
		struct output *out = output_from_name(entry->name);
		if (out && out->wlr_output && server.output_layout) {
			wlr_output_layout_add(server.output_layout,
				out->wlr_output, entry->x, entry->y);
			moved = true;
		}
	}
	if (moved) {
		LABWC_src_output_c_do_output_layout_change();
	}
}
/* Per-output scaling persisted by jtsettings in ~/.config/jt/scaling.conf:
 *   output=HDMI-A-1,scale=1.25
 * A bare "scale=1.25" line applies to outputs with no entry of their own,
 * and "NAME=1.25" is accepted as an alias for the output= form.  The file is
 * parsed into a small cache at startup (before any output exists) and on
 * reload; new outputs pick their scale up from the cache in
 * LABWC_src_output_c_configure_new_output(), and reload applies it to the
 * outputs that are already connected. */
#define JTLABWC_SCALING_CONFIG "scaling.conf"
#define JTLABWC_SCALING_MAX 16
#define JTLABWC_SCALING_MIN 0.5
#define JTLABWC_SCALING_LIMIT 4.0
static struct {
	char name[64];
	double scale;
} jtlabwc_scaling_entries[JTLABWC_SCALING_MAX];
static int jtlabwc_scaling_count;
static double jtlabwc_scaling_global; /* 0 = no global scale= line */

double
jtlabwc_scaling_for_output(const char *name)
{
	if (name && *name) {
		for (int i = 0; i < jtlabwc_scaling_count; i++) {
			if (!strcasecmp(name, jtlabwc_scaling_entries[i].name)) {
				return jtlabwc_scaling_entries[i].scale;
			}
		}
	}
	return jtlabwc_scaling_global;
}

static double
jtlabwc_scaling_value(const char *value)
{
	char *end = NULL;
	double scale = strtod(value, &end);
	if (end == value || !isfinite(scale)) {
		return 0;
	}
	if (scale < JTLABWC_SCALING_MIN) {
		scale = JTLABWC_SCALING_MIN;
	} else if (scale > JTLABWC_SCALING_LIMIT) {
		scale = JTLABWC_SCALING_LIMIT;
	}
	return scale;
}

static void
jtlabwc_scaling_store(const char *name, double scale)
{
	int slot = jtlabwc_scaling_count;
	for (int i = 0; i < jtlabwc_scaling_count; i++) {
		if (!strcasecmp(name, jtlabwc_scaling_entries[i].name)) {
			slot = i;
			break;
		}
	}
	if (slot == jtlabwc_scaling_count) {
		if (jtlabwc_scaling_count >= JTLABWC_SCALING_MAX) {
			return;
		}
		jtlabwc_scaling_count++;
	}
	snprintf(jtlabwc_scaling_entries[slot].name,
		sizeof(jtlabwc_scaling_entries[slot].name), "%s", name);
	jtlabwc_scaling_entries[slot].scale = scale;
}

static void
jtlabwc_scaling_config_load(void)
{
	jtlabwc_scaling_count = 0;
	jtlabwc_scaling_global = 0;
	FILE *file = jtlabwc_open_jt_config(JTLABWC_SCALING_CONFIG);
	if (!file) {
		return;
	}
	char line[256];
	while (fgets(line, sizeof(line), file)) {
		char *p = jtlabwc_config_line(line);
		if (!*p || *p == '#') {
			continue;
		}
		if (!strncmp(p, "output=", 7)) {
			char *rest = p + 7;
			char *comma = strchr(rest, ',');
			if (!comma) {
				continue;
			}
			*comma = '\0';
			char *name_end = rest + strlen(rest);
			while (name_end > rest && (name_end[-1] == ' '
					|| name_end[-1] == '\t')) {
				*--name_end = '\0';
			}
			char *scale_key = strstr(comma + 1, "scale=");
			if (!scale_key || !*rest) {
				continue;
			}
			double scale = jtlabwc_scaling_value(scale_key + 6);
			if (scale > 0.0) {
				jtlabwc_scaling_store(rest, scale);
			}
		} else if (!strncmp(p, "scale=", 6)) {
			double scale = jtlabwc_scaling_value(p + 6);
			if (scale > 0.0) {
				jtlabwc_scaling_global = scale;
			}
		} else {
			char *equals = strchr(p, '=');
			if (!equals) {
				continue;
			}
			*equals = '\0';
			double scale = jtlabwc_scaling_value(equals + 1);
			if (scale > 0.0 && *p) {
				jtlabwc_scaling_store(p, scale);
			}
		}
	}
	fclose(file);
}

/* Push the cached scales to outputs that are already connected.  Outputs
 * whose scale already matches are left alone, so a reload after jtsettings
 * applied a configuration through wlr-output-management is a no-op. */
static void
jtlabwc_scaling_config_apply(void)
{
	bool changed = false;
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		if (!output_is_usable(output) || !output->wlr_output) {
			continue;
		}
		double scale = jtlabwc_scaling_for_output(
			output->wlr_output->name);
		if (scale <= 0.0) {
			continue;
		}
		if (fabs((double)output->wlr_output->scale - scale) < 0.001) {
			continue;
		}
		wlr_output_state_set_scale(&output->pending, (float)scale);
		if (output_state_commit(output)) {
			changed = true;
			wlr_output_schedule_frame(output->wlr_output);
		}
	}
	if (changed) {
		LABWC_src_output_c_do_output_layout_change();
	}
}

/* Fullscreen tearing persisted by jtsettings in ~/.config/jt/fstearing.conf
 * (the filename is spelled "fstearing" on purpose).  The file holds a single
 * boolean, written as "fullscreen_tearing=true|false"; "fstearing=",
 * "tearing=" and "allow_tearing=" are accepted as aliases, as is a bare
 * true/false.  On means tearing is allowed for every fullscreen window, off
 * disables it entirely.  Reloading flips rc.allow_tearing, which the frame
 * handler reads for every frame, so the change applies on the fly.  Tearing
 * is off by default: with no file (or no recognised key) it stays disabled,
 * and only an explicit true turns it on. */
#define JTLABWC_TEARING_CONFIG "fstearing.conf"
static void
jtlabwc_tearing_config_load(void)
{
	rc.allow_tearing = LAB_TEARING_DISABLED;
	FILE *file = jtlabwc_open_jt_config(JTLABWC_TEARING_CONFIG);
	if (!file) {
		return;
	}
	char line[256];
	while (fgets(line, sizeof(line), file)) {
		char *key, *value;
		if (!jtlabwc_config_next(line, &key, &value)) {
			continue;
		}
		if (*key && strcasecmp(key, "fullscreen_tearing")
				&& strcasecmp(key, "fstearing")
				&& strcasecmp(key, "tearing")
				&& strcasecmp(key, "allow_tearing")) {
			continue;
		}
		int on = parse_bool(value, -1);
		if (on < 0) {
			continue;
		}
		rc.allow_tearing = on ? LAB_TEARING_FULLSCREEN_FORCED
				      : LAB_TEARING_DISABLED;
	}
	fclose(file);
}

static void
jtlabwc_config_reload(void)
{
	jtlabwc_appearance_config_load();
	jtlabwc_input_config_load();
	jtlabwc_input_config_apply();
	jtlabwc_keyboard_config_apply();
	jtlabwc_keybinds_config_load();
	jtlabwc_keybinds_config_apply();
	jtlabwc_tearing_config_load();
	jtlabwc_scaling_config_load();
	jtlabwc_scaling_config_apply();
	jtlabwc_resolution_config_load();
	jtlabwc_framerate_config_load();
	jtlabwc_orientation_config_load();
	jtlabwc_output_mode_config_apply();
	jtlabwc_displays_config_load();
}

/* Shared interface font, written by jtsettings to /etc/jt/fonts.conf.  It
 * applies to window titlebars, menus and the OSD so the whole session follows
 * one choice.  With no file the built-in defaults set by rcxml_init() stay in
 * place.  Accepts "font=", "font_family=" or a bare family name. */
#define JTLABWC_FONTS_CONF "/etc/jt/fonts.conf"

static int
jtlabwc_fonts_config_load(void)
{
	FILE *file = fopen(JTLABWC_FONTS_CONF, "r");
	if (!file) {
		return 0;
	}
	char line[256];
	char family[128] = "";
	while (fgets(line, sizeof(line), file)) {
		char *key, *value;
		if (!jtlabwc_config_next(line, &key, &value)) {
			continue;
		}
		if (!*key || !strcasecmp(key, "font")
				|| !strcasecmp(key, "font_family")) {
			snprintf(family, sizeof(family), "%s", value);
			break;
		}
	}
	fclose(file);
	if (!family[0]) {
		return 0;
	}
	xstrdup_replace(rc.font_activewindow.name, family);
	xstrdup_replace(rc.font_inactivewindow.name, family);
	xstrdup_replace(rc.font_menuheader.name, family);
	xstrdup_replace(rc.font_menuitem.name, family);
	xstrdup_replace(rc.font_osd.name, family);
	return 1;
}

/* Menus cache text widths and scene buffers when their items are created.
 * Destroy each scene so the next open rebuilds it with the new font, and
 * refresh the cached widths in place. */
static void
jtlabwc_menus_font_reload(void)
{
	if (server.input_mode == LAB_INPUT_STATE_MENU && server.menu_current) {
		menu_close();
	}
	struct menu *menu;
	wl_list_for_each(menu, &server.menus, link) {
		struct menuitem *item;
		wl_list_for_each(item, &menu->menuitems, link) {
			if (item->type == LAB_MENU_ITEM && item->text) {
				item->native_width = font_width(
					&rc.font_menuitem, item->text);
				if (item->arrow) {
					item->native_width += 22;
				}
			} else if (item->type == LAB_MENU_TITLE && item->text) {
				item->native_width = font_width(
					&rc.font_menuheader, item->text);
			}
		}
		if (menu->scene_tree) {
			wlr_scene_node_destroy(&menu->scene_tree->node);
			menu->scene_tree = NULL;
			menu->display = NULL;
		}
		menu->selection.menu = NULL;
		menu->selection.item = NULL;
		wl_list_for_each(item, &menu->menuitems, link) {
			item->tree = NULL;
			item->normal_tree = NULL;
			item->selected_tree = NULL;
		}
	}
}

static void
jtlabwc_fonts_reload(void)
{
	if (!jtlabwc_fonts_config_load()) {
		return;
	}
	jtlabwc_control_refresh();
	jtlabwc_menus_font_reload();
}

/*
 * Synthetic input for the control socket.
 *
 * jtcontrold(1) forwards pointer and keyboard events from a remote client
 * over the same socket that carries the theme commands.  The events go
 * through the regular cursor and seat paths, so focus, grabs, window
 * move/resize and keymap state behave exactly as with a physical device:
 *
 *   pointer move DX DY             relative motion in layout coordinates
 *   pointer abs X Y                warp to layout coordinates
 *   pointer button BTN down|up|click
 *                                  BTN is left, right, middle, back,
 *                                  forward or a numeric evdev code
 *   pointer scroll DX DY [wheel|finger]
 *                                  wheel axis, positive = down/right
 *   key NAME down|up|tap           NAME is an xkb keysym name
 *   text STRING                    type UTF-8 text
 *   hub                            open the jthub overview
 */

struct jtlabwc_control_keysym {
	xkb_keysym_t keysym;
	xkb_keycode_t keycode;
	xkb_level_index_t level;
};

/* Keysym lookups walk the whole keymap and typing text does one per char,
 * so keysym -> (keycode, level) is built once per keymap.  The keymap ref
 * is held so its address cannot be reused while the cache is stale. */
static struct {
	struct xkb_keymap *keymap;
	GHashTable *map;
} jtlabwc_control_keysym_cache;

static void
jtlabwc_control_keysym_collect(struct xkb_keymap *keymap, xkb_keycode_t key,
		void *data)
{
	GHashTable *map = data;
	xkb_layout_index_t layouts = xkb_keymap_num_layouts_for_key(keymap, key);
	for (xkb_layout_index_t layout = 0; layout < layouts; layout++) {
		xkb_level_index_t levels =
			xkb_keymap_num_levels_for_key(keymap, key, layout);
		for (xkb_level_index_t level = 0; level < levels; level++) {
			const xkb_keysym_t *syms = NULL;
			int nr = xkb_keymap_key_get_syms_by_level(keymap, key,
				layout, level, &syms);
			for (int i = 0; i < nr; i++) {
				/* First match wins, like the linear scan. */
				if (g_hash_table_contains(map,
						GUINT_TO_POINTER(syms[i]))) {
					continue;
				}
				/* Keycodes stay below 2^24 and levels below
				 * 256 on every real keymap. */
				g_hash_table_insert(map,
					GUINT_TO_POINTER(syms[i]),
					GUINT_TO_POINTER((key << 8) | level));
			}
		}
	}
}

static struct jtlabwc_control_keysym
jtlabwc_control_keysym_find(xkb_keysym_t keysym)
{
	struct jtlabwc_control_keysym lookup = { .keysym = keysym };
	struct xkb_keymap *keymap = server.seat.keyboard_group
		? server.seat.keyboard_group->keyboard.keymap : NULL;
	if (!keymap) {
		return lookup;
	}
	if (keymap != jtlabwc_control_keysym_cache.keymap) {
		if (jtlabwc_control_keysym_cache.keymap) {
			xkb_keymap_unref(jtlabwc_control_keysym_cache.keymap);
		}
		if (jtlabwc_control_keysym_cache.map) {
			g_hash_table_destroy(jtlabwc_control_keysym_cache.map);
		}
		jtlabwc_control_keysym_cache.keymap = xkb_keymap_ref(keymap);
		jtlabwc_control_keysym_cache.map =
			g_hash_table_new(g_direct_hash, g_direct_equal);
		xkb_keymap_key_for_each(keymap,
			jtlabwc_control_keysym_collect,
			jtlabwc_control_keysym_cache.map);
	}
	gpointer packed = g_hash_table_lookup(
		jtlabwc_control_keysym_cache.map, GUINT_TO_POINTER(keysym));
	if (packed) {
		uint32_t value = GPOINTER_TO_UINT(packed);
		lookup.keycode = (xkb_keycode_t)(value >> 8);
		lookup.level = (xkb_level_index_t)(value & 0xff);
	}
	return lookup;
}

static uint32_t
jtlabwc_control_time_msec(void)
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint32_t)(now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

static void
jtlabwc_control_send_key(uint32_t keycode, bool pressed)
{
	struct seat *seat = &server.seat;
	if (!seat->keyboard_group || !seat->wlr_seat) {
		return;
	}
	struct wlr_keyboard *keyboard = &seat->keyboard_group->keyboard;
	struct wlr_keyboard_key_event event = {
		.time_msec = jtlabwc_control_time_msec(),
		.keycode = keycode,
		.update_state = true,
		.state = pressed ? WL_KEYBOARD_KEY_STATE_PRESSED
			: WL_KEYBOARD_KEY_STATE_RELEASED,
	};
	wlr_keyboard_notify_key(keyboard, &event);
	wlr_seat_set_keyboard(seat->wlr_seat, keyboard);
	wlr_seat_keyboard_notify_modifiers(seat->wlr_seat,
		&keyboard->modifiers);
	wlr_seat_keyboard_notify_key(seat->wlr_seat, event.time_msec,
		event.keycode, event.state);
}

static void
jtlabwc_control_key_tap(uint32_t keycode, bool shift)
{
	uint32_t shift_keycode = 0;
	if (shift) {
		struct jtlabwc_control_keysym lookup =
			jtlabwc_control_keysym_find(XKB_KEY_Shift_L);
		if (lookup.keycode) {
			shift_keycode = lookup.keycode - 8;
			jtlabwc_control_send_key(shift_keycode, true);
		}
	}
	jtlabwc_control_send_key(keycode, true);
	jtlabwc_control_send_key(keycode, false);
	if (shift_keycode) {
		jtlabwc_control_send_key(shift_keycode, false);
	}
}

/* Run a compositor keybind for this keysym, exactly like a physical key
 * press, so e.g. XF86AudioRaiseVolume reaches the pactl bind. Returns true
 * when a bind consumed the key. */
static bool
jtlabwc_control_keybind_run(xkb_keysym_t keysym, xkb_keycode_t keycode)
{
	struct keybind *keybind =
		LABWC_src_input_keyboard_c_match_keybinding_for_sym(
			keyboard_get_all_modifiers(&server.seat),
			keysym, keycode);
	if (!keybind) {
		return false;
	}
	actions_run(server.active_view, &keybind->actions, NULL);
	return true;
}

static void
jtlabwc_control_key_named(const char *name, bool pressed)
{
	xkb_keysym_t keysym =
		xkb_keysym_from_name(name, XKB_KEYSYM_CASE_INSENSITIVE);
	if (keysym == XKB_KEY_NoSymbol) {
		return;
	}
	struct jtlabwc_control_keysym lookup =
		jtlabwc_control_keysym_find(keysym);
	if (lookup.keycode) {
		jtlabwc_control_send_key(lookup.keycode - 8, pressed);
	}
}

static void
jtlabwc_control_key_tap_named(const char *name)
{
	xkb_keysym_t keysym =
		xkb_keysym_from_name(name, XKB_KEYSYM_CASE_INSENSITIVE);
	if (keysym == XKB_KEY_NoSymbol) {
		return;
	}
	struct jtlabwc_control_keysym lookup =
		jtlabwc_control_keysym_find(keysym);
	if (!lookup.keycode) {
		return;
	}
	if (jtlabwc_control_keybind_run(keysym, lookup.keycode)) {
		return;
	}
	jtlabwc_control_key_tap(lookup.keycode - 8, lookup.level == 1);
}

static void
jtlabwc_control_text(const char *text)
{
	const char *p = text;
	while (*p) {
		gunichar cp;
		if ((unsigned char)*p < 0x80) {
			/* ASCII fast path: always a valid one-byte char. */
			cp = (unsigned char)*p;
			p++;
		} else {
			cp = g_utf8_get_char_validated(p, -1);
			if (cp == (gunichar)-1 || cp == (gunichar)-2) {
				break;
			}
			p = g_utf8_next_char(p);
		}
		if (cp == '\n' || cp == '\r') {
			jtlabwc_control_key_tap_named("Return");
			continue;
		}
		if (cp == '\t') {
			jtlabwc_control_key_tap_named("Tab");
			continue;
		}
		xkb_keysym_t keysym = xkb_utf32_to_keysym(cp);
		if (keysym == XKB_KEY_NoSymbol) {
			continue;
		}
		struct jtlabwc_control_keysym lookup =
			jtlabwc_control_keysym_find(keysym);
		if (lookup.keycode) {
			jtlabwc_control_key_tap(lookup.keycode - 8,
				lookup.level == 1);
		}
	}
}

static void
jtlabwc_control_pointer_motion_notify(uint32_t time_msec)
{
	double sx = 0, sy = 0;
	if (cursor_process_motion(time_msec, &sx, &sy)) {
		wlr_seat_pointer_notify_motion(server.seat.wlr_seat, time_msec,
			sx, sy);
	}
}

static void
jtlabwc_control_pointer_move(double dx, double dy)
{
	struct seat *seat = &server.seat;
	if (!seat->cursor || !seat->wlr_seat || !isfinite(dx) || !isfinite(dy)) {
		return;
	}
	uint32_t time_msec = jtlabwc_control_time_msec();
	wlr_cursor_move(seat->cursor, NULL, dx, dy);
	jtlabwc_control_pointer_motion_notify(time_msec);
	wlr_seat_pointer_notify_frame(seat->wlr_seat);
}

static void
jtlabwc_control_pointer_warp(double x, double y)
{
	struct seat *seat = &server.seat;
	if (!seat->cursor || !seat->wlr_seat || !isfinite(x) || !isfinite(y)) {
		return;
	}
	uint32_t time_msec = jtlabwc_control_time_msec();
	wlr_cursor_warp_closest(seat->cursor, NULL, x, y);
	jtlabwc_control_pointer_motion_notify(time_msec);
	wlr_seat_pointer_notify_frame(seat->wlr_seat);
}

static uint32_t
jtlabwc_control_button_from_name(const char *name)
{
	if (!name) {
		return 0;
	}
	if (!strcasecmp(name, "left")) {
		return BTN_LEFT;
	}
	if (!strcasecmp(name, "right")) {
		return BTN_RIGHT;
	}
	if (!strcasecmp(name, "middle")) {
		return BTN_MIDDLE;
	}
	if (!strcasecmp(name, "back") || !strcasecmp(name, "side")) {
		return BTN_SIDE;
	}
	if (!strcasecmp(name, "forward") || !strcasecmp(name, "extra")) {
		return BTN_EXTRA;
	}
	if (name[0] >= '0' && name[0] <= '9') {
		return (uint32_t)strtoul(name, NULL, 10);
	}
	return 0;
}

static void
jtlabwc_control_pointer_button(uint32_t button, bool pressed)
{
	struct seat *seat = &server.seat;
	if (!seat->wlr_seat || button == 0) {
		return;
	}
	uint32_t time_msec = jtlabwc_control_time_msec();
	if (pressed) {
		if (cursor_process_button_press(seat, button, time_msec)) {
			wlr_seat_pointer_notify_button(seat->wlr_seat, time_msec,
				button, WL_POINTER_BUTTON_STATE_PRESSED);
		}
	} else {
		if (cursor_process_button_release(seat, button, time_msec)) {
			wlr_seat_pointer_notify_button(seat->wlr_seat, time_msec,
				button, WL_POINTER_BUTTON_STATE_RELEASED);
		}
		cursor_finish_button_release(seat, button);
	}
	wlr_seat_pointer_notify_frame(seat->wlr_seat);
}

static void
jtlabwc_control_pointer_scroll(double dx, double dy,
		enum wl_pointer_axis_source source)
{
	struct seat *seat = &server.seat;
	if (!seat->wlr_seat || !isfinite(dx) || !isfinite(dy)) {
		return;
	}
	uint32_t time_msec = jtlabwc_control_time_msec();
	if (dx == 0.0 && dy == 0.0) {
		/* A zero delta ends the axis sequence: wlroots turns each of
		 * these into wl_pointer.axis_stop. Finger-scrolling clients
		 * (browsers in particular) need the stop to finish the
		 * gesture instead of treating every later scroll as a
		 * continuation of it. */
		wlr_seat_pointer_notify_axis(seat->wlr_seat, time_msec,
			WL_POINTER_AXIS_VERTICAL_SCROLL, 0, 0, source,
			WL_POINTER_AXIS_RELATIVE_DIRECTION_IDENTICAL);
		wlr_seat_pointer_notify_axis(seat->wlr_seat, time_msec,
			WL_POINTER_AXIS_HORIZONTAL_SCROLL, 0, 0, source,
			WL_POINTER_AXIS_RELATIVE_DIRECTION_IDENTICAL);
		wlr_seat_pointer_notify_frame(seat->wlr_seat);
		return;
	}
	/* One wheel notch is 15 continuous units; the discrete value is
	 * expressed in notches like a real wheel event. Finger scrolling is
	 * continuous, so it carries no discrete steps. */
	const double wheel_step = 15.0;
	bool finger = source == WL_POINTER_AXIS_SOURCE_FINGER;
	if (dy != 0.0) {
		int32_t discrete = finger ? 0 : (int32_t)llround(dy / wheel_step);
		if (LABWC_src_input_cursor_c_process_cursor_axis(
				WL_POINTER_AXIS_VERTICAL_SCROLL, dy,
				(double)discrete)) {
			wlr_seat_pointer_notify_axis(seat->wlr_seat, time_msec,
				WL_POINTER_AXIS_VERTICAL_SCROLL, dy, discrete,
				source,
				WL_POINTER_AXIS_RELATIVE_DIRECTION_IDENTICAL);
		}
	}
	if (dx != 0.0) {
		int32_t discrete = finger ? 0 : (int32_t)llround(dx / wheel_step);
		if (LABWC_src_input_cursor_c_process_cursor_axis(
				WL_POINTER_AXIS_HORIZONTAL_SCROLL, dx,
				(double)discrete)) {
			wlr_seat_pointer_notify_axis(seat->wlr_seat, time_msec,
				WL_POINTER_AXIS_HORIZONTAL_SCROLL, dx, discrete,
				source,
				WL_POINTER_AXIS_RELATIVE_DIRECTION_IDENTICAL);
		}
	}
	wlr_seat_pointer_notify_frame(seat->wlr_seat);
}

/* C-locale isspace() without the locale table lookup; the compositor never
 * calls setlocale(), so this is exactly what isspace() returns. */
static inline bool
jtlabwc_control_isspace(char c)
{
	return c == ' ' || (c >= '\t' && c <= '\r');
}

/* One word, like sscanf("%<size-1>s"): stops at whitespace or after
 * size-1 chars.  Returns false when no word is left. */
static bool
jtlabwc_control_next_word(char **text, char *out, size_t size)
{
	char *p = *text;
	while (jtlabwc_control_isspace(*p)) {
		p++;
	}
	if (!*p) {
		*text = p;
		return false;
	}
	size_t used = 0;
	while (*p && !jtlabwc_control_isspace(*p) && used + 1 < size) {
		out[used++] = *p++;
	}
	out[used] = '\0';
	while (*p && !jtlabwc_control_isspace(*p)) {
		p++;
	}
	*text = p;
	return true;
}

/* strtod() fast path for plain decimals ("12.5", "-0.25"), the shape of
 * every pointer delta.  Anything else (exponents, hex floats, inf/nan,
 * huge or very precise numbers) falls back to strtod() so the accepted
 * grammar does not change. */
static double
jtlabwc_control_strtod(const char *text, char **end)
{
	const char *p = text;
	while (jtlabwc_control_isspace(*p)) {
		p++;
	}
	bool neg = false;
	if (*p == '+' || *p == '-') {
		neg = *p == '-';
		p++;
	}
	uint64_t mantissa = 0;
	int digits = 0;
	int fraction = 0;
	while (*p >= '0' && *p <= '9') {
		if (mantissa > (UINT64_MAX - 9) / 10) {
			return strtod(text, end);
		}
		mantissa = mantissa * 10 + (uint64_t)(*p - '0');
		digits++;
		p++;
	}
	if (*p == '.') {
		p++;
		while (*p >= '0' && *p <= '9') {
			if (mantissa > (UINT64_MAX - 9) / 10) {
				return strtod(text, end);
			}
			mantissa = mantissa * 10 + (uint64_t)(*p - '0');
			digits++;
			fraction++;
			p++;
		}
	}
	if (digits == 0 || *p == 'e' || *p == 'E' || *p == 'x' || *p == 'X'
			|| mantissa > (1ULL << 53) || fraction > 22) {
		return strtod(text, end);
	}
	static const double pow10[] = {
		1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
		1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21,
		1e22,
	};
	double value = (double)mantissa;
	if (fraction) {
		value /= pow10[fraction];
	}
	if (end) {
		*end = (char *)p;
	}
	return neg ? -value : value;
}

static void
jtlabwc_control_pointer_command(char *args)
{
	char sub[32] = {0};
	char a[64] = {0};
	char b[64] = {0};
	if (!jtlabwc_control_next_word(&args, sub, sizeof(sub))) {
		return;
	}
	/* Only the words a subcommand actually reads are parsed; a missing word
	 * stays an empty string, as before. */
	if (!strcmp(sub, "move") || !strcmp(sub, "abs")) {
		jtlabwc_control_next_word(&args, a, sizeof(a));
		jtlabwc_control_next_word(&args, b, sizeof(b));
		if (!strcmp(sub, "move")) {
			jtlabwc_control_pointer_move(
				jtlabwc_control_strtod(a, NULL),
				jtlabwc_control_strtod(b, NULL));
		} else {
			jtlabwc_control_pointer_warp(
				jtlabwc_control_strtod(a, NULL),
				jtlabwc_control_strtod(b, NULL));
		}
	} else if (!strcmp(sub, "button") || !strcmp(sub, "click")) {
		jtlabwc_control_next_word(&args, a, sizeof(a));
		jtlabwc_control_next_word(&args, b, sizeof(b));
		const char *name = a;
		const char *action = b;
		if (!strcmp(sub, "click")) {
			/* "pointer click left": a is the button name. */
			action = "click";
		}
		uint32_t button = jtlabwc_control_button_from_name(name);
		if (!button) {
			return;
		}
		if (!strcmp(action, "down") || !strcmp(action, "press")) {
			jtlabwc_control_pointer_button(button, true);
		} else if (!strcmp(action, "up")
				|| !strcmp(action, "release")) {
			jtlabwc_control_pointer_button(button, false);
		} else {
			jtlabwc_control_pointer_button(button, true);
			jtlabwc_control_pointer_button(button, false);
		}
	} else if (!strcmp(sub, "scroll")) {
		char c[64] = {0};
		jtlabwc_control_next_word(&args, a, sizeof(a));
		jtlabwc_control_next_word(&args, b, sizeof(b));
		jtlabwc_control_next_word(&args, c, sizeof(c));
		enum wl_pointer_axis_source source =
			!strcmp(c, "finger") ? WL_POINTER_AXIS_SOURCE_FINGER
			: WL_POINTER_AXIS_SOURCE_WHEEL;
		if (!strcmp(a, "stop")) {
			/* "pointer scroll stop": end of a finger scroll. */
			jtlabwc_control_pointer_scroll(0, 0,
				WL_POINTER_AXIS_SOURCE_FINGER);
			return;
		}
		jtlabwc_control_pointer_scroll(
			jtlabwc_control_strtod(a, NULL),
			jtlabwc_control_strtod(b, NULL), source);
	}
}

static bool
jtlabwc_control_is_key_action(const char *word)
{
	return word && (!strcmp(word, "tap") || !strcmp(word, "click")
		|| !strcmp(word, "down") || !strcmp(word, "up")
		|| !strcmp(word, "press") || !strcmp(word, "release"));
}

static void
jtlabwc_control_key_command(char *args)
{
	char name[64];
	char action[64];
	if (!jtlabwc_control_next_word(&args, name, sizeof(name))) {
		return;
	}
	if (!jtlabwc_control_next_word(&args, action, sizeof(action))) {
		action[0] = '\0';
	}
	/* Both "key <name> tap" and "key tap <name>" are accepted. */
	const char *key_name = name;
	const char *key_action = action;
	if (jtlabwc_control_is_key_action(name)
			&& !jtlabwc_control_is_key_action(action)) {
		key_name = action;
		key_action = name;
	}
	if (!key_action[0] || !strcmp(key_action, "tap")
			|| !strcmp(key_action, "click")) {
		jtlabwc_control_key_tap_named(key_name);
	} else if (!strcmp(key_action, "down") || !strcmp(key_action, "press")) {
		jtlabwc_control_key_named(key_name, true);
	} else if (!strcmp(key_action, "up") || !strcmp(key_action, "release")) {
		jtlabwc_control_key_named(key_name, false);
	}
}

/* The hub overlay's control socket doubles as its liveness probe: a
 * successful connect means it is running. */
static bool
jtlabwc_hub_ctl(const char *cmd)
{
	const char *runtime = getenv("XDG_RUNTIME_DIR");
	if (!runtime || !*runtime) {
		runtime = "/tmp";
	}
	char path[sizeof(((struct sockaddr_un *)0)->sun_path)];
	int n = snprintf(path, sizeof(path), "%s/jthub-ctl.sock", runtime);
	if (n < 0 || (size_t)n >= sizeof(path))
		return false;

	int fd = jtlabwc_unix_connect(path);
	if (fd < 0)
		return false;
	if (cmd) {
		char buf[64];
		n = snprintf(buf, sizeof(buf), "%s\n", cmd);
		if (n > 0) {
			size_t len = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf) - 1;
			ssize_t wr = send(fd, buf, len, MSG_NOSIGNAL | MSG_DONTWAIT);
			(void)wr;
		}
	}
	close(fd);
	return true;
}

static void
jtlabwc_control_process_line(char *line)
{
	while (*line == ' ' || *line == '\t' || *line == '\r') {
		line++;
	}
	size_t len = strlen(line);
	while (len > 0) {
		char c = line[len - 1];
		if (c != ' ' && c != '\t' && c != '\r') {
			break;
		}
		line[--len] = '\0';
	}
	if (!*line) {
		return;
	}
	if (!strncmp(line, "pointer ", 8)) {
		jtlabwc_control_pointer_command(line + 8);
		return;
	}
	if (!strncmp(line, "key ", 4)) {
		jtlabwc_control_key_command(line + 4);
		return;
	}
	if (!strncmp(line, "text ", 5)) {
		jtlabwc_control_text(line + 5);
		return;
	}
	char *saveptr = NULL;
	char *command = strtok_r(line, " \t\r", &saveptr);
	if (!command) {
		return;
	}
	char *argument = strtok_r(NULL, " \t\r", &saveptr);
	bool set_close = false;
	bool set_snap = false;
	bool set_accent = false;
	if (!strcmp(command, "accent")) {
		set_close = true;
		set_snap = true;
		set_accent = true;
	} else if (!strcmp(command, "close")) {
		set_close = true;
	} else if (!strcmp(command, "snap")) {
		set_snap = true;
	} else if (!strcmp(command, "fonts")) {
		jtlabwc_fonts_reload();
		return;
	} else if (!strcmp(command, "reload")) {
		jtlabwc_config_reload();
		return;
	} else if (!strcmp(command, "hub")) {
		/* Toggle like JTLab's hub item: close it when it is open,
		 * otherwise open it at twice the size for the phone.  The
		 * command is fixed, never client-controlled: the remote
		 * socket can open the hub but not run arbitrary programs. */
		if (!jtlabwc_hub_ctl("quit")) {
			spawn_async_no_shell("jthub --scale 2");
		}
		return;
	} else if (!strcmp(command, "rainbow")) {
		if (!argument || !strcmp(argument, "toggle")) {
			jtlabwc_rainbow_set(!jtlabwc_rainbow_enabled,
				jtlabwc_monotonic_seconds());
		} else if (!strcmp(argument, "on")) {
			jtlabwc_rainbow_set(true, jtlabwc_monotonic_seconds());
		} else if (!strcmp(argument, "off")) {
			jtlabwc_rainbow_set(false, jtlabwc_monotonic_seconds());
		}
		return;
	} else if (!strcmp(command, "reset")) {
		jtlabwc_rainbow_stop();
		jtlabwc_rainbow_colors_saved = false;
		jtlabwc_accent_base = (struct jtlabwc_control_color){0};
		jtlabwc_close_color = (struct jtlabwc_control_color){0};
		jtlabwc_snap_color = (struct jtlabwc_control_color){0};
		jtlabwc_accent_color = (struct jtlabwc_control_color){0};
		jtlabwc_control_refresh();
		return;
	} else if (!strcmp(command, "show-desktop") || !strcmp(command, "showdesktop")) {
		show_desktop_toggle();
		return;
	} else {
		argument = command;
		set_close = true;
		set_snap = true;
		set_accent = true;
	}
	if (!argument) {
		return;
	}
	struct jtlabwc_control_color color = {0};
	if (!jtlabwc_control_parse_color(argument, &color)) {
		return;
	}
	if (set_accent) {
		jtlabwc_accent_set(&color);
	} else {
		if (set_close) {
			jtlabwc_close_color = color;
		}
		if (set_snap) {
			jtlabwc_snap_color = color;
		}
		jtlabwc_control_refresh();
	}
}
static void
jtlabwc_control_process_buffer(struct jtlabwc_control_client *client)
{
	size_t start = 0;
	if (client->discard_line) {
		/* An overlong line overflowed the buffer earlier. Skip bytes
		 * until its terminating newline so the tail is never mistaken
		 * for a complete command. */
		char *newline = memchr(client->buf, '\n', client->len);
		if (!newline) {
			client->len = 0;
			client->buf[0] = '\0';
			return;
		}
		start = (size_t)(newline - client->buf) + 1;
		client->discard_line = false;
	}
	while (start < client->len) {
		char *newline = memchr(client->buf + start, '\n',
			client->len - start);
		if (!newline) {
			break;
		}
		*newline = '\0';
		jtlabwc_control_process_line(&client->buf[start]);
		start = (size_t)(newline - client->buf) + 1;
	}
	if (start > 0) {
		client->len -= start;
		memmove(client->buf, client->buf + start, client->len);
		client->buf[client->len] = '\0';
	}
}
static void
jtlabwc_control_client_destroy(struct jtlabwc_control_client *client)
{
	wl_list_remove(&client->link);
	if (client->source) {
		wl_event_source_remove(client->source);
		client->source = NULL;
	}
	if (client->fd >= 0) {
		close(client->fd);
		client->fd = -1;
	}
	free(client);
}
static int
jtlabwc_control_handle_client(int fd, uint32_t mask, void *data)
{
	struct jtlabwc_control_client *client = data;
	if (mask & WL_EVENT_READABLE) {
		while (true) {
			if (client->len >= sizeof(client->buf) - 1) {
				/* The line no longer fits; discard it and everything
				 * up to its newline instead of executing a truncated
				 * tail as a command. */
				client->len = 0;
				client->buf[0] = '\0';
				client->discard_line = true;
			}
			ssize_t n = read(fd, client->buf + client->len,
				sizeof(client->buf) - client->len - 1);
			if (n < 0) {
				if (errno == EINTR) {
					continue;
				}
				if (errno == EAGAIN || errno == EWOULDBLOCK) {
					break;
				}
				jtlabwc_control_client_destroy(client);
				return 0;
			}
			if (n == 0) {
				jtlabwc_control_client_destroy(client);
				return 0;
			}
			client->len += (size_t)n;
			client->buf[client->len] = '\0';
			jtlabwc_control_process_buffer(client);
		}
	}
	if (mask & (WL_EVENT_HANGUP | WL_EVENT_ERROR)) {
		jtlabwc_control_client_destroy(client);
	}
	return 0;
}

static int
jtlabwc_control_handle_accept(int fd, uint32_t mask, void *data)
{
	(void)data;
	if (!(mask & WL_EVENT_READABLE)) {
		return 0;
	}
	while (true) {
		int client_fd = accept4(fd, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK);
		if (client_fd < 0) {
			if (errno == EINTR) {
				continue;
			}
			break;
		}

		/* --- control client limit: begin --- */
		/* Keep at most JTLABWC_CONTROL_MAX_CLIENTS connections.
		 * If full, close the oldest client (list tail) to make room. */
		size_t client_count = 0;
		struct jtlabwc_control_client *c;
		wl_list_for_each(c, &jtlabwc_control_clients, link) {
			client_count++;
		}
		while (client_count >= JTLABWC_CONTROL_MAX_CLIENTS &&
				!wl_list_empty(&jtlabwc_control_clients)) {
			/* Oldest connection = tail of the client list. */
			struct jtlabwc_control_client *oldest =
				wl_container_of(jtlabwc_control_clients.prev,
					oldest, link);
			jtlabwc_control_client_destroy(oldest);
			client_count--;
		}
		/* --- control client limit: end --- */


		struct jtlabwc_control_client *client = znew(*client);
		client->fd = client_fd;
		client->source = wl_event_loop_add_fd(server.wl_event_loop,
			client_fd, WL_EVENT_READABLE,
			jtlabwc_control_handle_client, client);
		if (!client->source) {
			close(client_fd);
			free(client);
			continue;
		}
		wl_list_insert(&jtlabwc_control_clients, &client->link);
	}
	return 0;
}

static bool
jtlabwc_control_open_socket(void)
{
	const char *runtime = getenv("XDG_RUNTIME_DIR");
	if (!runtime || !*runtime) {
		return false;
	}
	int n = snprintf(jtlabwc_control_path, sizeof(jtlabwc_control_path),
		"%s/%s", runtime, JTLABWC_CONTROL_SOCKET);
	if (n < 0 || (size_t)n >= sizeof(jtlabwc_control_path)) {
		jtlabwc_control_path[0] = '\0';
		return false;
	}
	int fd = socket(AF_UNIX,
		SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (fd < 0) {
		jtlabwc_control_path[0] = '\0';
		return false;
	}
	unlink(jtlabwc_control_path);
	struct sockaddr_un addr = {0};
	addr.sun_family = AF_UNIX;
	memcpy(addr.sun_path, jtlabwc_control_path, (size_t)n + 1);
	if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
		close(fd);
		jtlabwc_control_path[0] = '\0';
		return false;
	}
	chmod(jtlabwc_control_path, S_IRUSR | S_IWUSR);
	if (listen(fd, JTLABWC_CONTROL_BACKLOG) < 0) {
		close(fd);
		unlink(jtlabwc_control_path);
		jtlabwc_control_path[0] = '\0';
		return false;
	}
	jtlabwc_control_fd = fd;
	return true;
}
static void
jtlabwc_control_init(void)
{
	wl_list_init(&jtlabwc_control_clients);
	jtlabwc_rainbow_init();
	if (!jtlabwc_control_open_socket()) {
		return;
	}
	jtlabwc_control_source = wl_event_loop_add_fd(server.wl_event_loop,
		jtlabwc_control_fd, WL_EVENT_READABLE,
		jtlabwc_control_handle_accept, NULL);
	if (!jtlabwc_control_source) {
		close(jtlabwc_control_fd);
		jtlabwc_control_fd = -1;
		unlink(jtlabwc_control_path);
		jtlabwc_control_path[0] = '\0';
	}
}
static void
jtlabwc_control_finish(void)
{
	struct jtlabwc_control_client *client, *tmp;
	wl_list_for_each_safe(client, tmp, &jtlabwc_control_clients, link) {
		jtlabwc_control_client_destroy(client);
	}
	if (jtlabwc_control_source) {
		wl_event_source_remove(jtlabwc_control_source);
		jtlabwc_control_source = NULL;
	}
	if (jtlabwc_control_fd >= 0) {
		close(jtlabwc_control_fd);
		jtlabwc_control_fd = -1;
	}
	if (jtlabwc_control_path[0]) {
		unlink(jtlabwc_control_path);
		jtlabwc_control_path[0] = '\0';
	}
	jtlabwc_rainbow_finish();
}
void
view_impl_map(struct view *view)
{
	view_update_visibility(view);
	/* view_update_visibility() bails out when the scene node was already
	 * enabled, so a newly mapped view needs its own refresh to sweep the
	 * freshly created SSD frame. */
	jtlabwc_border_refresh(view);
	if (!view->minimized) {
		desktop_focus_view(view,   true);
	}
	if (!view->been_mapped) {
		if (view->app_id && !strcasecmp(view->app_id, "Waydroid")) {
			view_set_fullscreen(view, true);
		}
	}
	if (!view->foreign_toplevel && view_is_focusable(view)) {
		view->foreign_toplevel = foreign_toplevel_create(view);
		struct view *parent = view->impl->get_parent(view);
		if (parent && parent->foreign_toplevel) {
			foreign_toplevel_set_parent(view->foreign_toplevel,
				parent->foreign_toplevel);
		}
	}
}
void
view_impl_unmap(struct view *view)
{
	view_update_visibility(view);
	if (view == server.active_view || !server.active_view) {
		desktop_focus_topmost_view();
	}
	if (view->foreign_toplevel) {
		foreign_toplevel_destroy(view->foreign_toplevel);
		view->foreign_toplevel = NULL;
	}
}
static bool
LABWC_src_view_impl_common_c_resizing_edge(struct view *view, enum lab_edge edge)
{
	return server.input_mode == LAB_INPUT_STATE_RESIZE
		&& server.grabbed_view == view
		&& (server.resize_edges & edge);
}
void
view_impl_apply_geometry(struct view *view, int w, int h)
{
	struct wlr_box *current = &view->current;
	struct wlr_box *pending = &view->pending;
	bool resizing_left_edge = LABWC_src_view_impl_common_c_resizing_edge(view, LAB_EDGE_LEFT);
	if (resizing_left_edge || (current->x != pending->x
			&& current->x + current->width ==
			pending->x + pending->width)) {
		current->x = pending->x + pending->width - w;
	} else {
		current->x = pending->x;
	}
	bool resizing_top_edge = LABWC_src_view_impl_common_c_resizing_edge(view, LAB_EDGE_TOP);
	if (resizing_top_edge || (current->y != pending->y
			&& current->y + current->height ==
			pending->y + pending->height)) {
		current->y = pending->y + pending->height - h;
	} else {
		current->y = pending->y;
	}
	current->width = w;
	current->height = h;
}
#if HAVE_XWAYLAND
#endif
struct view *
view_from_wlr_surface(struct wlr_surface *surface)
{
	assert(surface);
	struct wlr_xdg_surface *xdg_surface =
		wlr_xdg_surface_try_from_wlr_surface(surface);
	if (xdg_surface) {
		return xdg_surface->data;
	}
#if HAVE_XWAYLAND
	struct wlr_xwayland_surface *xsurface =
		wlr_xwayland_surface_try_from_wlr_surface(surface);
	if (xsurface) {
		return xsurface->data;
	}
#endif
	return NULL;
}
static struct view *
LABWC_src_view_c_view_get_root(struct view *view)
{
	assert(view);
	if (view->impl->get_root) {
		return view->impl->get_root(view);
	}
	return view;
}
bool
view_matches_criteria(struct view *view, enum lab_view_criteria criteria)
{
	if (!view_is_focusable(view)) {
		return false;
	}
	if (criteria & LAB_VIEW_CRITERIA_CURRENT_WORKSPACE) {
		if (view->workspace != server.workspaces.current) {
			return false;
		}
	}
	if (criteria & LAB_VIEW_CRITERIA_FULLSCREEN) {
		if (!view->fullscreen) {
			return false;
		}
	}
	if (criteria & LAB_VIEW_CRITERIA_ALWAYS_ON_TOP) {
		if (view->layer != VIEW_LAYER_ALWAYS_ON_TOP) {
			return false;
		}
	}
	if (criteria & LAB_VIEW_CRITERIA_NO_DIALOG) {
		if (view_is_modal_dialog(view)) {
			return false;
		}
	}
	if (criteria & LAB_VIEW_CRITERIA_NO_ALWAYS_ON_TOP) {
		if (view->layer == VIEW_LAYER_ALWAYS_ON_TOP) {
			return false;
		}
	}
	if (criteria & LAB_VIEW_CRITERIA_NO_OMNIPRESENT) {
		if (view->visible_on_all_workspaces) {
			return false;
		}
	}
	return true;
}
struct view *
view_next(struct wl_list *head, struct view *view, enum lab_view_criteria criteria)
{
	assert(head);
	struct wl_list *elm = view ? &view->link : head;
	for (elm = elm->next; elm != head; elm = elm->next) {
		view = wl_container_of(elm, view, link);
		if (view_matches_criteria(view, criteria)) {
			return view;
		}
	}
	return NULL;
}

enum view_wants_focus
view_wants_focus(struct view *view)
{
	assert(view);
	if (view->impl->wants_focus) {
		return view->impl->wants_focus(view);
	}
	return VIEW_WANTS_FOCUS_ALWAYS;
}
bool
view_is_focusable(struct view *view)
{
	assert(view);
	if (!view->surface) {
		return false;
	}
	switch (view_wants_focus(view)) {
	case VIEW_WANTS_FOCUS_ALWAYS:
	case VIEW_WANTS_FOCUS_LIKELY:
		return view->mapped;
	default:
		return false;
	}
}
void
view_offer_focus(struct view *view)
{
	assert(view);
	if (view->impl->offer_focus) {
		view->impl->offer_focus(view);
	}
}
struct wlr_box
view_get_edge_snap_box(struct view *view, struct output *output,
		enum lab_edge edge)
{
	struct wlr_box usable = output_usable_area_in_layout_coords(output);
	int x1 = 0;
	int y1 = 0;
	int x2 = usable.width;
	int y2 = usable.height;
	if (edge & LAB_EDGE_RIGHT) {
		x1 = usable.width / 2;
	}
	if (edge & LAB_EDGE_LEFT) {
		x2 = usable.width / 2;
	}
	if (edge & LAB_EDGE_BOTTOM) {
		y1 = usable.height / 2;
	}
	if (edge & LAB_EDGE_TOP) {
		y2 = usable.height / 2;
	}
	struct wlr_box dst = {
		.x = x1 + usable.x,
		.y = y1 + usable.y,
		.width = x2 - x1,
		.height = y2 - y1,
	};
	if (view) {
		struct border margin = ssd_get_margin(view->ssd);
		dst.x += margin.left;
		dst.y += margin.top;
		dst.width -= margin.left + margin.right;
		dst.height -= margin.top + margin.bottom;
	}
	return dst;
}
static bool
LABWC_src_view_c_view_discover_output(struct view *view, struct wlr_box *geometry)
{
	assert(view);
	if (!geometry) {
		geometry = &view->current;
	}
	struct output *output =
		output_nearest_to(geometry->x + geometry->width / 2,
			geometry->y + geometry->height / 2);
	if (output && output != view->output) {
		view->output = output;
		return true;
	}
	return false;
}
void
view_set_activated(struct view *view, bool activated)
{
	assert(view);
	ssd_set_active(view->ssd, activated);
	if (view->impl->set_activated) {
		view->impl->set_activated(view, activated);
	}
	wl_signal_emit_mutable(&view->events.activated, &activated);
}
void
view_set_output(struct view *view, struct output *output)
{
	assert(view);
	if (!output_is_usable(output)) {
		return;
	}
	view->output = output;
	if (view->fullscreen) {
		desktop_update_top_layer_visibility();
	}
}
void
view_close(struct view *view)
{
	assert(view);
	if (view->impl->close) {
		view->impl->close(view);
	}
}
static void
LABWC_src_view_c_view_update_outputs(struct view *view)
{
	struct output *output;
	struct wlr_output_layout *layout = server.output_layout;
	uint64_t new_outputs = 0;
	wl_list_for_each(output, &server.outputs, link) {
		if (output_is_usable(output) && wlr_output_layout_intersects(
				layout, output->wlr_output, &view->current)) {
			new_outputs |= output->id_bit;
		}
	}
	if (new_outputs != view->outputs) {
		view->outputs = new_outputs;
		wl_signal_emit_mutable(&view->events.new_outputs, NULL);
		desktop_update_top_layer_visibility();
	}
}
bool
view_on_output(struct view *view, struct output *output)
{
	assert(view);
	assert(output);
	return (view->outputs & output->id_bit) != 0;
}
void
view_move(struct view *view, int x, int y)
{
	assert(view);
	view_move_resize(view, (struct wlr_box){
		.x = x, .y = y,
		.width = view->pending.width,
		.height = view->pending.height
	});
}
static void
jtlabwc_client_pos_dir(char *buf, size_t len)
{
	const char *cache = getenv("XDG_CACHE_HOME");
	if (cache && *cache) {
		snprintf(buf, len, "%s/jt/jtlabwc/Client", cache);
	} else {
		const char *home = getenv("HOME");
		snprintf(buf, len, "%s/.cache/jt/jtlabwc/Client", home ? home : "");
	}
}

static void
jtlabwc_client_pos_path(const char *app_id, char *buf, size_t len)
{
	char dir[4096], safe[256];
	size_t j = 0;
	jtlabwc_client_pos_dir(dir, sizeof(dir));
	for (size_t i = 0; app_id[i] && j < sizeof(safe) - 1; i++) {
		unsigned char c = (unsigned char)app_id[i];
		safe[j++] = (g_ascii_isalnum(c) || c == '.' || c == '_' || c == '-') ? (char)c : '_';
	}
	safe[j] = '\0';
	if (!safe[0]) {
		snprintf(safe, sizeof(safe), "unknown");
	}
	snprintf(buf, len, "%s/%s.pos", dir, safe);
}

static bool
jtlabwc_client_pos_load(const char *app_id, int *x, int *y)
{
	char path[4096], line[128];
	FILE *f;
	if (!app_id || !*app_id) {
		return false;
	}
	jtlabwc_client_pos_path(app_id, path, sizeof(path));
	f = fopen(path, "r");
	if (!f) {
		return false;
	}
	*x = 0; *y = 0;
	bool gotx = false, goty = false;
	while (fgets(line, sizeof(line), f)) {
		if (strncmp(line, "x=", 2) == 0) {
			char *end = NULL;
			long v = strtol(line + 2, &end, 10);
			if (end != line + 2) {
				*x = (int)v;
				gotx = true;
			}
		} else if (strncmp(line, "y=", 2) == 0) {
			char *end = NULL;
			long v = strtol(line + 2, &end, 10);
			if (end != line + 2) {
				*y = (int)v;
				goty = true;
			}
		}
	}
	fclose(f);
	return gotx && goty;
}

static void
jtlabwc_client_pos_save(struct view *view)
{
	char dir[4096], path[4096];
	FILE *f;
	if (!view || !view->app_id || !*view->app_id || !view->mapped) {
		return;
	}
	if (view->fullscreen || view->maximized || view_is_tiled(view)) {
		return;
	}
	if (view->current.width <= 0 || view->current.height <= 0) {
		return;
	}
	/* A live grab owns the geometry; the settled drop is saved afterwards. */
	if (server.grabbed_view == view) {
		return;
	}
	static struct view *saved_view;
	static int saved_x, saved_y;
	if (view == saved_view && view->current.x == saved_x
			&& view->current.y == saved_y) {
		return;
	}
	saved_view = view;
	saved_x = view->current.x;
	saved_y = view->current.y;
	jtlabwc_client_pos_dir(dir, sizeof(dir));
	g_mkdir_with_parents(dir, 0755);
	jtlabwc_client_pos_path(view->app_id, path, sizeof(path));
	f = fopen(path, "w");
	if (!f) {
		return;
	}
	fprintf(f, "x=%d\ny=%d\n", view->current.x, view->current.y);
	fclose(f);
}

void
view_moved(struct view *view)
{
	assert(view);
	wlr_scene_node_set_position(&view->scene_tree->node,
		view->current.x, view->current.y);
	if (view_is_floating(view)) {
		LABWC_src_view_c_view_discover_output(view, NULL);
	}
	LABWC_src_view_c_view_update_outputs(view);
	ssd_update_geometry(view->ssd);
	if (server.input_mode == LAB_INPUT_STATE_PASSTHROUGH) {
		cursor_update_focus();
	}
	jtlabwc_client_pos_save(view);
}
void
view_move_resize(struct view *view, struct wlr_box geo)
{
	assert(view);
	if (view->impl->configure) {
		view->impl->configure(view, geo);
	}
	if (!view->adjusting_for_layout_change) {
		view_save_last_placement(view);
	}
}
struct view_size_hints
view_get_size_hints(struct view *view)
{
	assert(view);
	if (view->impl->get_size_hints) {
		return view->impl->get_size_hints(view);
	}
	return (struct view_size_hints){0};
}
static void
LABWC_src_view_c_substitute_nonzero(int *a, int *b)
{
	if (!(*a)) {
		*a = *b;
	} else if (!(*b)) {
		*b = *a;
	}
}
static int
LABWC_src_view_c_round_to_increment(int val, int base, int inc)
{
	if (base < 0 || inc <= 0) {
		return val;
	}
	return base + (val - base + inc / 2) / inc * inc;
}
void
view_adjust_size(struct view *view, int *w, int *h)
{
	assert(view);
	struct view_size_hints hints = view_get_size_hints(view);
	LABWC_src_view_c_substitute_nonzero(&hints.min_width, &hints.base_width);
	LABWC_src_view_c_substitute_nonzero(&hints.min_height, &hints.base_height);
	*w = LABWC_src_view_c_round_to_increment(*w, hints.base_width, hints.width_inc);
	*h = LABWC_src_view_c_round_to_increment(*h, hints.base_height, hints.height_inc);
	if (hints.min_width < 1) {
		hints.min_width = LAB_MIN_VIEW_WIDTH;
	}
	if (hints.min_height < 1) {
		hints.min_height = LAB_MIN_VIEW_HEIGHT;
	}
	*w = MAX(*w, hints.min_width);
	*h = MAX(*h, hints.min_height);
}
static void
LABWC_src_view_c__minimize(struct view *view, bool minimized, bool *need_refocus)
{
	assert(view);
	if (view->minimized == minimized) {
		return;
	}
	if (view->impl->minimize) {
		view->impl->minimize(view, minimized);
	}
	view->minimized = minimized;
	wl_signal_emit_mutable(&view->events.minimized, NULL);
	view_update_visibility(view);
	*need_refocus |= (minimized ?
		(view == server.active_view) : view->mapped);
}
static void
LABWC_src_view_c_view_append_children(struct view *view, struct wl_array *children)
{
	assert(view);
	if (view->impl->append_children) {
		view->impl->append_children(view, children);
	}
}
static void
LABWC_src_view_c_minimize_sub_views(struct view *view, bool minimized, bool *need_refocus)
{
	struct view **child;
	struct wl_array children;
	wl_array_init(&children);
	LABWC_src_view_c_view_append_children(view, &children);
	wl_array_for_each(child, &children) {
		LABWC_src_view_c__minimize(*child, minimized, need_refocus);
		LABWC_src_view_c_minimize_sub_views(*child, minimized, need_refocus);
	}
	wl_array_release(&children);
}
void
view_minimize(struct view *view, bool minimized)
{
	assert(view);
	bool need_refocus = false;
	struct view *root = LABWC_src_view_c_view_get_root(view);
	LABWC_src_view_c__minimize(root, minimized, &need_refocus);
	LABWC_src_view_c_minimize_sub_views(root, minimized, &need_refocus);
	if (need_refocus) {
		if (minimized) {
			desktop_focus_topmost_view();
		} else {
			desktop_focus_view(view,   true);
		}
	}
}
bool
view_compute_centered_position(struct view *view, const struct wlr_box *ref,
		int w, int h, int *x, int *y)
{
	assert(view);
	if (w <= 0 || h <= 0) {
		return false;
	}
	if (!output_is_usable(view->output)) {
		return false;
	}
	struct border margin = ssd_get_margin(view->ssd);
	struct wlr_box usable = output_usable_area_in_layout_coords(view->output);
	int width = w + margin.left + margin.right;
	int height = h + margin.top + margin.bottom;
	box_center(width, height, ref ? ref : &usable, &usable, x, y);
	*x += margin.left;
	*y += margin.top;
	return true;
}
static bool
LABWC_src_view_c_adjust_floating_geometry(struct view *view, struct wlr_box *geometry,
		bool midpoint_visibility)
{
	assert(view);
	if (!output_is_usable(view->output)) {
		return false;
	}
	if (view_has_strut_partial(view)) {
		return false;
	}
	bool adjusted = false;
	bool onscreen = false;
	if (wlr_output_layout_intersects(server.output_layout,
			view->output->wlr_output, geometry)) {
		struct border margin = ssd_get_margin(view->ssd);
		struct wlr_box usable =
			output_usable_area_in_layout_coords(view->output);
		if (geometry->x < usable.x + margin.left) {
			geometry->x = usable.x + margin.left;
			adjusted = true;
		}
		if (geometry->y < usable.y + margin.top) {
			geometry->y = usable.y + margin.top;
			adjusted = true;
		}
		if (!midpoint_visibility) {
			onscreen = true;
		} else {
			int mx = geometry->x + geometry->width / 2;
			int my = geometry->y + geometry->height / 2;
			onscreen = mx <= usable.x + usable.width &&
				my <= usable.y + usable.height;
		}
	}
	if (onscreen) {
		return adjusted;
	}
	return view_compute_cascaded_position(view, geometry, NULL);
}
struct wlr_box
view_get_fallback_natural_geometry(struct view *view)
{
	struct wlr_box box = {
		.width = VIEW_FALLBACK_WIDTH,
		.height = VIEW_FALLBACK_HEIGHT,
	};
	view_compute_cascaded_position(view, &box, NULL);
	return box;
}
void
view_store_natural_geometry(struct view *view)
{
	assert(view);
	if (view->fullscreen || view->maximized || view_is_tiled(view)) {
		return;
	}
	view->natural_geometry.x = view->pending.x;
	view->natural_geometry.y = view->pending.y;
	view->natural_geometry.width = view->pending.width;
	view->natural_geometry.height = view->pending.height;
}
int
view_effective_height(struct view *view, bool use_pending)
{
	assert(view);
	return use_pending ? view->pending.height : view->current.height;
}
bool
view_compute_cascaded_position(struct view *view, struct wlr_box *geom,
		const struct wlr_box *origin)
{
	struct wlr_box center = *geom;
	if (origin) {
		center.x = origin->x;
		center.y = origin->y;
	} else if (!view_compute_centered_position(view, NULL, center.width,
			center.height, &center.x, &center.y)) {
		return false;
	}
	struct border margin = ssd_get_margin(view->ssd);
	center.x -= margin.left;
	center.y -= margin.top;
	center.width += margin.left + margin.right;
	center.height += margin.top + margin.bottom;
	struct wlr_box candidate = center;
	struct wlr_box usable = output_usable_area_in_layout_coords(view->output);
	int offset_x = rc.theme->titlebar_height + rc.theme->border_width + 5;
	int offset_y = offset_x;
	bool candidate_updated = true;
	while (candidate_updated) {
		candidate_updated = false;
		struct wlr_box covered = {0};
		struct view *other_view;
		for_each_view(other_view, &server.views,
				LAB_VIEW_CRITERIA_CURRENT_WORKSPACE) {
			/* Cheap skips first: neither a view nor a minimized one
			 * can cover the candidate, so their extents are moot. */
			if (other_view == view || other_view->minimized) {
				continue;
			}
			struct wlr_box other = ssd_max_extents(other_view);
			if (!wlr_box_intersects(&candidate, &other)) {
				continue;
			}
			if (wlr_box_contains_box(&candidate, &other)
					&& !wlr_box_contains_point(
						&covered, other.x, other.y)) {
				candidate.x = other.x + offset_x;
				candidate.y = other.y + offset_y;
				if (!wlr_box_contains_box(&usable, &candidate)) {
					candidate = center;
					break;
				} else {
					candidate_updated = true;
					break;
				}
			}
			wlr_box_bounds(&covered, &covered, &other);
		}
	}
	geom->x = candidate.x + margin.left;
	geom->y = candidate.y + margin.top;
	return true;
}
void
view_place_cascaded(struct view *view)
{
	view_set_fullscreen(view, false);
	view_maximize(view, false);
	if (view_is_tiled(view)) {
		view_set_untiled(view);
		view_move_resize(view, view->natural_geometry);
	}
	struct wlr_box geom = view->pending;
	if (view_compute_cascaded_position(view, &geom, NULL)) {
		view_move(view, geom.x, geom.y);
	}
}
void
view_constrain_size_to_that_of_usable_area(struct view *view)
{
	if (!view || !output_is_usable(view->output) || view->fullscreen) {
		return;
	}
	struct wlr_box usable_area =
			output_usable_area_in_layout_coords(view->output);
	struct border margin = ssd_get_margin(view->ssd);
	int available_width = usable_area.width - margin.left - margin.right;
	int available_height = usable_area.height - margin.top - margin.bottom;
	if (available_width <= 0 || available_height <= 0) {
		return;
	}
	if (available_height >= view->pending.height &&
			available_width >= view->pending.width) {
		return;
	}
	int width = MIN(view->pending.width, available_width);
	int height = MIN(view->pending.height, available_height);
	int right_edge = usable_area.x + usable_area.width;
	int bottom_edge = usable_area.y + usable_area.height;
	int x =
		MAX(usable_area.x + margin.left,
			MIN(view->pending.x, right_edge - width - margin.right));
	int y =
		MAX(usable_area.y + margin.top,
			MIN(view->pending.y, bottom_edge - height - margin.bottom));
	struct wlr_box box = {
		.x = x,
		.y = y,
		.width = width,
		.height = height,
	};
	view_move_resize(view, box);
}
void
view_apply_natural_geometry(struct view *view)
{
	assert(view);
	assert(view_is_floating(view));
	struct wlr_box geometry = view->natural_geometry;
	if (!wlr_box_empty(&geometry)) {
		LABWC_src_view_c_adjust_floating_geometry(view, &geometry,
			  false);
	}
	view_move_resize(view, geometry);
}
static void
LABWC_src_view_c_view_apply_tiled_geometry(struct view *view)
{
	assert(view);
	assert(view->tiled);
	assert(output_is_usable(view->output));
	view_move_resize(view, view_get_edge_snap_box(view,
		view->output, view->tiled));
}
static void
LABWC_src_view_c_view_apply_fullscreen_geometry(struct view *view)
{
	assert(view);
	assert(view->fullscreen);
	assert(output_is_usable(view->output));
	struct wlr_box box = { 0 };
	wlr_output_layout_get_box(server.output_layout,
		view->output->wlr_output, &box);
	view_move_resize(view, box);
}
static void
LABWC_src_view_c_view_apply_maximized_geometry(struct view *view)
{
	assert(view);
	assert(view->maximized);
	struct output *output = view->output;
	assert(output_is_usable(output));
	struct wlr_box box = output_usable_area_in_layout_coords(output);
	if (view->ssd_mode) {
		struct border border = ssd_thickness(view);
		box.x += border.left;
		box.y += border.top;
		box.width -= border.right + border.left;
		box.height -= border.top + border.bottom;
	}
	view_move_resize(view, box);
}
static void
LABWC_src_view_c_view_apply_special_geometry(struct view *view)
{
	assert(view);
	assert(!view_is_floating(view));
	if (!output_is_usable(view->output)) {
		return;
	}
	if (view->fullscreen) {
		LABWC_src_view_c_view_apply_fullscreen_geometry(view);
	} else if (view->maximized) {
		LABWC_src_view_c_view_apply_maximized_geometry(view);
	} else if (view->tiled) {
		LABWC_src_view_c_view_apply_tiled_geometry(view);
	} else {
		assert(false);
	}
}
void
view_set_maximized(struct view *view, bool maximized)
{
	assert(view);
	if (view->maximized == maximized) {
		return;
	}
	if (view->impl->maximize) {
		view->impl->maximize(view, maximized);
	}
	view->maximized = maximized;
	wl_signal_emit_mutable(&view->events.maximized, NULL);
	ssd_update_margin(view->ssd);
	jtlabwc_border_refresh(view);
}
bool
view_is_tiled(struct view *view)
{
	assert(view);
	return view->tiled != LAB_EDGE_NONE;
}
bool
view_is_floating(struct view *view)
{
	assert(view);
	return !(view->fullscreen || (view->maximized)
		|| view_is_tiled(view));
}
static void
LABWC_src_view_c_view_notify_tiled(struct view *view)
{
	assert(view);
	if (view->impl->notify_tiled) {
		view->impl->notify_tiled(view);
	}
}
void
view_set_untiled(struct view *view)
{
	assert(view);
	view->tiled = LAB_EDGE_NONE;
	LABWC_src_view_c_view_notify_tiled(view);
}
static bool
LABWC_src_view_c_in_interactive_move(struct view *view)
{
	return (server.input_mode == LAB_INPUT_STATE_MOVE
		&& server.grabbed_view == view);
}
void
view_maximize(struct view *view, bool maximized)
{
	assert(view);
	if (view->maximized == maximized || view->fullscreen) {
		return;
	}
	bool store_natural_geometry = !LABWC_src_view_c_in_interactive_move(view);
	interactive_cancel(view);
	if (store_natural_geometry) {
		view_store_natural_geometry(view);
	}
	view_set_maximized(view, maximized);
	if (view_is_floating(view)) {
		view_apply_natural_geometry(view);
	} else {
		LABWC_src_view_c_view_apply_special_geometry(view);
	}
}
void
view_toggle_maximize(struct view *view)
{
	assert(view);
	view_maximize(view, !view->maximized);
}
bool
view_wants_decorations(struct view *view)
{
	switch (view->ssd_preference) {
	case LAB_SSD_PREF_SERVER:
		return true;
	case LAB_SSD_PREF_CLIENT:
		return false;
	default:
		return rc.xdg_shell_server_side_deco;
	}
}
void
view_toggle_decorations(struct view *view)
{
	assert(view);
	if (rc.ssd_keep_border && view->ssd_mode == LAB_SSD_MODE_FULL) {
		view_set_ssd_mode(view, LAB_SSD_MODE_BORDER);
	} else if (view->ssd_mode != LAB_SSD_MODE_NONE) {
		view_set_ssd_mode(view, LAB_SSD_MODE_NONE);
	} else {
		view_set_ssd_mode(view, LAB_SSD_MODE_FULL);
	}
}
void
view_set_layer(struct view *view, enum view_layer layer)
{
	assert(view);
	if (view->layer == layer) {
		return;
	}
	view->layer = layer;
	wlr_scene_node_reparent(&view->scene_tree->node,
		view->workspace->view_trees[layer]);
	wl_signal_emit_mutable(&view->events.always_on_top, NULL);
}
void
view_toggle_always_on_top(struct view *view)
{
	assert(view);
	if (view->layer == VIEW_LAYER_ALWAYS_ON_TOP) {
		view_set_layer(view, VIEW_LAYER_NORMAL);
	} else {
		view_set_layer(view, VIEW_LAYER_ALWAYS_ON_TOP);
	}
}
void
view_toggle_visible_on_all_workspaces(struct view *view)
{
	assert(view);
	view->visible_on_all_workspaces = !view->visible_on_all_workspaces;
	ssd_update_geometry(view->ssd);
}
void
view_move_to_workspace(struct view *view, struct workspace *workspace)
{
	assert(view);
	assert(workspace);
	if (view->workspace != workspace) {
		view->workspace = workspace;
		wlr_scene_node_reparent(&view->scene_tree->node,
			workspace->view_trees[view->layer]);
	}
}
static void
LABWC_src_view_c_decorate(struct view *view)
{
	if (!view->ssd) {
		view->ssd = ssd_create(view,
			view == server.active_view);
	}
}
static void
LABWC_src_view_c_undecorate(struct view *view)
{
	ssd_destroy(view->ssd);
	view->ssd = NULL;
}
bool
view_titlebar_visible(struct view *view)
{
	return view->ssd_mode == LAB_SSD_MODE_FULL;
}
void
view_set_ssd_mode(struct view *view, enum lab_ssd_mode mode)
{
	assert(view);
	if (view->fullscreen
			|| mode == view->ssd_mode) {
		return;
	}
	view->ssd_mode = mode;
	if (mode) {
		LABWC_src_view_c_decorate(view);
		ssd_set_titlebar(view->ssd, view_titlebar_visible(view));
	} else {
		LABWC_src_view_c_undecorate(view);
	}
	if (!view_is_floating(view)) {
		LABWC_src_view_c_view_apply_special_geometry(view);
	}
	jtlabwc_border_refresh(view);
}
void
view_toggle_fullscreen(struct view *view)
{
	assert(view);
	view_set_fullscreen(view, !view->fullscreen);
}
static void
LABWC_src_view_c_set_fullscreen(struct view *view, bool fullscreen)
{
	if (fullscreen && view->ssd_mode) {
		LABWC_src_view_c_undecorate(view);
	}
	if (view->impl->set_fullscreen) {
		view->impl->set_fullscreen(view, fullscreen);
	}
	view->fullscreen = fullscreen;
	wl_signal_emit_mutable(&view->events.fullscreened, NULL);
	if (!fullscreen && view->ssd_mode) {
		LABWC_src_view_c_decorate(view);
	}
	if (view->output) {
		desktop_update_top_layer_visibility();
	}
}
void
view_set_fullscreen(struct view *view, bool fullscreen)
{
	assert(view);
	if (fullscreen == view->fullscreen) {
		return;
	}
	if (fullscreen) {
		if (!output_is_usable(view->output)) {
			return;
		}
		interactive_cancel(view);
		view_store_natural_geometry(view);
	}
	LABWC_src_view_c_set_fullscreen(view, fullscreen);
	jtlabwc_border_refresh(view);
	if (view_is_floating(view)) {
		view_apply_natural_geometry(view);
	} else {
		LABWC_src_view_c_view_apply_special_geometry(view);
	}
	cursor_update_focus();
}
void
view_save_last_placement(struct view *view)
{
	assert(view);
	struct output *output = view->output;
	if (!output_is_usable(output)) {
		return;
	}
	if (!str_equal(view->last_placement.output_name, output->wlr_output->name)) {
		xstrdup_replace(view->last_placement.output_name,
			output->wlr_output->name);
	}
	view->last_placement.layout_geo = view->pending;
	view->last_placement.relative_geo = view->pending;
	view->last_placement.relative_geo.x -= output->scene_output->x;
	view->last_placement.relative_geo.y -= output->scene_output->y;
}
static void
LABWC_src_view_c_clear_last_placement(struct view *view)
{
	assert(view);
	zfree(view->last_placement.output_name);
	view->last_placement.relative_geo = (struct wlr_box){0};
	view->last_placement.layout_geo = (struct wlr_box){0};
}
void
view_adjust_for_layout_change(struct view *view)
{
	assert(view);
	if (wlr_box_empty(&view->last_placement.layout_geo)) {
		return;
	}
	view->adjusting_for_layout_change = true;
	struct wlr_box new_geo;
	struct output *output = output_from_name(view->last_placement.output_name);
	if (output_is_usable(output)) {
		new_geo = view->last_placement.relative_geo;
		new_geo.x += output->scene_output->x;
		new_geo.y += output->scene_output->y;
		view->output = output;
	} else {
		LABWC_src_view_c_view_discover_output(view, &view->last_placement.layout_geo);
		new_geo = view->last_placement.layout_geo;
	}
	if (!view_is_floating(view)) {
		LABWC_src_view_c_view_apply_special_geometry(view);
	} else {
		LABWC_src_view_c_adjust_floating_geometry(view, &new_geo,
			  true);
		view_move_resize(view, new_geo);
	}
	LABWC_src_view_c_view_update_outputs(view);
	view->adjusting_for_layout_change = false;
}
void
view_on_output_destroy(struct view *view)
{
	assert(view);
	view->output = NULL;
}

void
view_snap_to_edge(struct view *view, enum lab_edge edge,
		bool across_outputs, bool combine)
{
	assert(view);
	if (view->fullscreen) {
		return;
	}
	struct output *output = view->output;
	if (!output_is_usable(output)) {
		return;
	}
	bool store_natural_geometry = !LABWC_src_view_c_in_interactive_move(view);
	if (lab_edge_is_cardinal(edge) && !view->maximized
			&& view->tiled != LAB_EDGE_CENTER) {
		enum lab_edge invert_edge = lab_edge_invert(edge);
		enum lab_edge parallel_mask = edge | invert_edge;
		enum lab_edge parallel_tiled = view->tiled & parallel_mask;
		enum lab_edge orthogonal_tiled = view->tiled & ~parallel_mask;
		if (across_outputs && view->tiled == edge) {
			output = output_get_adjacent(view->output, edge,
				  false);
			if (!output_is_usable(output)) {
				return;
			}
			edge = invert_edge;
		} else if (combine && parallel_tiled == invert_edge
				&& orthogonal_tiled != LAB_EDGE_NONE) {
			edge = view->tiled & ~parallel_mask;
		} else if (combine && parallel_tiled == LAB_EDGE_NONE) {
			edge = view->tiled | edge;
		}
	}
	if (view->maximized) {
		view_maximize(view, false);
	} else if (store_natural_geometry) {
		view_store_natural_geometry(view);
	}
	view_set_untiled(view);
	view_set_output(view, output);
	view->tiled = edge;
	LABWC_src_view_c_view_notify_tiled(view);
	LABWC_src_view_c_view_apply_tiled_geometry(view);
}
static void
LABWC_src_view_c_for_each_subview(struct view *view, void (*action)(struct view *))
{
	struct wl_array subviews;
	struct view **subview;
	wl_array_init(&subviews);
	LABWC_src_view_c_view_append_children(view, &subviews);
	wl_array_for_each(subview, &subviews) {
		action(*subview);
	}
	wl_array_release(&subviews);
}
static void
LABWC_src_view_c_move_to_front(struct view *view)
{
	wl_list_remove(&view->link);
	wl_list_insert(&server.views, &view->link);
	wlr_scene_node_raise_to_top(&view->scene_tree->node);
}

void
view_move_to_front(struct view *view)
{
	assert(view);
	assert(!wl_list_empty(&server.views));
	struct view *front = wl_container_of(server.views.next, front, link);
	if (view == front || view == LABWC_src_view_c_view_get_root(front)) {
		return;
	}
	struct view *root = LABWC_src_view_c_view_get_root(view);
	assert(root);
	LABWC_src_view_c_move_to_front(root);
	LABWC_src_view_c_for_each_subview(root, LABWC_src_view_c_move_to_front);
	if (view != root) {
		LABWC_src_view_c_move_to_front(view);
	}
#if HAVE_XWAYLAND
	if (view->type == LAB_XWAYLAND_VIEW) {
		xwayland_flush();
	}
#endif
	cursor_update_focus();
	desktop_update_top_layer_visibility();
}

bool
view_is_modal_dialog(struct view *view)
{
	assert(view);
	assert(view->impl->is_modal_dialog);
	return view->impl->is_modal_dialog(view);
}
struct view *
view_get_modal_dialog(struct view *view)
{
	assert(view);
	if (view_is_modal_dialog(view)) {
		return view;
	}
	struct view *dialog = NULL;
	struct view *root = LABWC_src_view_c_view_get_root(view);
	struct wl_array children;
	struct view **child;
	wl_array_init(&children);
	LABWC_src_view_c_view_append_children(root, &children);
	wl_array_for_each(child, &children) {
		if (view_is_modal_dialog(*child)) {
			dialog = *child;
			break;
		}
	}
	wl_array_release(&children);
	return dialog;
}
bool
view_has_strut_partial(struct view *view)
{
	assert(view);
	return view->impl->has_strut_partial &&
		view->impl->has_strut_partial(view);
}
void
view_set_title(struct view *view, const char *title)
{
	assert(view);
	if (!title) {
		title = "";
	}
	if (!strcmp(view->title, title)) {
		return;
	}
	xstrdup_replace(view->title, title);
	wl_signal_emit_mutable(&view->events.new_title, NULL);
}
void
view_set_app_id(struct view *view, const char *app_id)
{
	assert(view);
	if (!app_id) {
		app_id = "";
	}
	if (!strcmp(view->app_id, app_id)) {
		return;
	}
	xstrdup_replace(view->app_id, app_id);
	wl_signal_emit_mutable(&view->events.new_app_id, NULL);
}
void
view_reload_ssd(struct view *view)
{
	assert(view);
	if (view->ssd_mode && !view->fullscreen) {
		/* Rebuilding the SSD is not a new window.  Keep the live/active
		 * edge state so a theme refresh does not replay the sweep. */
		bool was_live = view->border_anim.was_live;
		bool was_active = view->border_anim.was_active;
		LABWC_src_view_c_undecorate(view);
		view->border_anim.was_live = was_live;
		view->border_anim.was_active = was_active;
		LABWC_src_view_c_decorate(view);
	}
	jtlabwc_border_refresh(view);
}
void
mappable_connect(struct mappable *mappable, struct wlr_surface *surface,
		wl_notify_func_t notify_map, wl_notify_func_t notify_unmap)
{
	assert(mappable);
	assert(!mappable->connected);
	mappable->map.notify = notify_map;
	wl_signal_add(&surface->events.map, &mappable->map);
	mappable->unmap.notify = notify_unmap;
	wl_signal_add(&surface->events.unmap, &mappable->unmap);
	mappable->connected = true;
}
void
mappable_disconnect(struct mappable *mappable)
{
	assert(mappable);
	assert(mappable->connected);
	wl_list_remove(&mappable->map.link);
	wl_list_remove(&mappable->unmap.link);
	mappable->connected = false;
}
void
view_update_visibility(struct view *view)
{
	bool visible = view->mapped && !view->minimized;
	if (visible == view->scene_tree->node.enabled) {
		return;
	}
	wlr_scene_node_set_enabled(&view->scene_tree->node, visible);
	jtlabwc_border_refresh(view);
	desktop_update_top_layer_visibility();
	if (view_has_strut_partial(view)) {
		output_update_all_usable_areas(false);
	}
	if (!visible) {
		interactive_cancel(view);
	}
}
void
view_init(struct view *view)
{
	assert(view);
	wl_signal_init(&view->events.new_app_id);
	wl_signal_init(&view->events.new_title);
	wl_signal_init(&view->events.new_outputs);
	wl_signal_init(&view->events.maximized);
	wl_signal_init(&view->events.minimized);
	wl_signal_init(&view->events.fullscreened);
	wl_signal_init(&view->events.activated);
	wl_signal_init(&view->events.always_on_top);
	wl_signal_init(&view->events.destroy);
	view->title = xstrdup("");
	view->app_id = xstrdup("");
	view->capture.scene = wlr_scene_create();
	view->capture.scene->restack_xwayland_surfaces = false;
	wl_list_init(&view->capture.on_capture_source_destroy.link);
	view->border_anim.view = view;
}
void
view_destroy(struct view *view)
{
	assert(view);
	wl_signal_emit_mutable(&view->events.destroy, NULL);
	if (view->mappable.connected) {
		mappable_disconnect(&view->mappable);
	}
	wl_list_remove(&view->request_move.link);
	wl_list_remove(&view->request_resize.link);
	wl_list_remove(&view->request_minimize.link);
	wl_list_remove(&view->request_maximize.link);
	wl_list_remove(&view->request_fullscreen.link);
	wl_list_remove(&view->set_title.link);
	wl_list_remove(&view->destroy.link);
	wl_list_remove(&view->capture.on_capture_source_destroy.link);
	wlr_scene_node_destroy(&view->capture.scene->tree.node);
	/* wlr_scene_create() puts the tree first, so destroying the node frees
	 * the whole scene.  Later teardown calls must not see a stale pointer. */
	view->capture.scene = NULL;
	if (view->foreign_toplevel) {
		foreign_toplevel_destroy(view->foreign_toplevel);
		view->foreign_toplevel = NULL;
	}
	if (server.grabbed_view == view) {
		interactive_cancel(view);
	}
	if (server.active_view == view) {
		server.active_view = NULL;
	}
	if (server.session_lock_manager->last_active_view == view) {
		server.session_lock_manager->last_active_view = NULL;
	}
	LABWC_src_view_c_undecorate(view);
	LABWC_src_view_c_clear_last_placement(view);
	menu_on_view_destroy(view);
	if (view->scene_tree) {
		wlr_scene_node_destroy(&view->scene_tree->node);
		view->scene_tree = NULL;
	}
	assert(wl_list_empty(&view->events.new_app_id.listener_list));
	assert(wl_list_empty(&view->events.new_title.listener_list));
	assert(wl_list_empty(&view->events.new_outputs.listener_list));
	assert(wl_list_empty(&view->events.maximized.listener_list));
	assert(wl_list_empty(&view->events.minimized.listener_list));
	assert(wl_list_empty(&view->events.fullscreened.listener_list));
	assert(wl_list_empty(&view->events.activated.listener_list));
	assert(wl_list_empty(&view->events.always_on_top.listener_list));
	assert(wl_list_empty(&view->events.destroy.listener_list));
	zfree(view->title);
	zfree(view->app_id);
	wl_list_remove(&view->link);
	free(view);
	cursor_update_focus();
}
#define EXT_WORKSPACES_VERSION 1
static size_t
LABWC_src_workspaces_c_parse_workspace_index(const char *name)
{
	long index;
	char *endptr;
	errno = 0;
	index = strtol(name, &endptr, 10);
	if (errno || *endptr != '\0' || index < 0) {
		return 0;
	}
	return (size_t)index;
}
static struct workspace *
LABWC_src_workspaces_c_workspace_find_by_name(const char *name)
{
	struct workspace *workspace;
	size_t parsed_index = LABWC_src_workspaces_c_parse_workspace_index(name);
	if (parsed_index) {
		size_t index = 0;
		wl_list_for_each(workspace, &server.workspaces.all, link) {
			if (parsed_index == ++index) {
				return workspace;
			}
		}
	}
	wl_list_for_each(workspace, &server.workspaces.all, link) {
		if (!strcmp(workspace->name, name)) {
			return workspace;
		}
	}
	return NULL;
}
static void
LABWC_src_workspaces_c_handle_ext_workspace_commit(struct wl_listener *listener, void *data)
{
	struct wlr_ext_workspace_v1_commit_event *event = data;
	struct wlr_ext_workspace_v1_request *req;
	wl_list_for_each(req, event->requests, link) {
		if (req->type == WLR_EXT_WORKSPACE_V1_REQUEST_ACTIVATE) {
			struct workspace *workspace = req->activate.workspace->data;
			workspaces_switch_to(workspace,   true);
		}
	}
}
static void
LABWC_src_workspaces_c_add_workspace(const char *name)
{
	struct workspace *workspace = znew(*workspace);
	workspace->name = xstrdup(name);
	workspace->tree = lab_wlr_scene_tree_create(server.workspace_tree);
	workspace->view_trees[VIEW_LAYER_ALWAYS_ON_BOTTOM] =
		lab_wlr_scene_tree_create(workspace->tree);
	workspace->view_trees[VIEW_LAYER_NORMAL] =
		lab_wlr_scene_tree_create(workspace->tree);
	workspace->view_trees[VIEW_LAYER_ALWAYS_ON_TOP] =
		lab_wlr_scene_tree_create(workspace->tree);
	wl_list_append(&server.workspaces.all, &workspace->link);
	wlr_scene_node_set_enabled(&workspace->tree->node, false);
	workspace->ext_workspace = wlr_ext_workspace_handle_v1_create(
		server.workspaces.ext_manager,   NULL,
		EXT_WORKSPACE_HANDLE_V1_WORKSPACE_CAPABILITIES_ACTIVATE);
	workspace->ext_workspace->data = workspace;
	wlr_ext_workspace_handle_v1_set_group(
		workspace->ext_workspace, server.workspaces.ext_group);
	wlr_ext_workspace_handle_v1_set_name(workspace->ext_workspace, name);
}
static struct workspace *
LABWC_src_workspaces_c_get_prev(struct workspace *current, struct wl_list *workspaces, bool wrap)
{
	struct wl_list *target_link = current->link.prev;
	if (target_link == workspaces) {
		if (!wrap) {
			return NULL;
		}
		target_link = target_link->prev;
	}
	return wl_container_of(target_link, current, link);
}
static struct workspace *
LABWC_src_workspaces_c_get_next(struct workspace *current, struct wl_list *workspaces, bool wrap)
{
	struct wl_list *target_link = current->link.next;
	if (target_link == workspaces) {
		if (!wrap) {
			return NULL;
		}
		target_link = target_link->next;
	}
	return wl_container_of(target_link, current, link);
}
static bool
LABWC_src_workspaces_c_workspace_has_views(struct workspace *workspace)
{
	struct view *view;
	for_each_view(view, &server.views, LAB_VIEW_CRITERIA_NO_OMNIPRESENT) {
		if (view->workspace == workspace) {
			return true;
		}
	}
	return false;
}
static struct workspace *
LABWC_src_workspaces_c_get_adjacent_occupied(struct workspace *current, struct wl_list *workspaces,
		bool wrap, bool reverse)
{
	struct wl_list *start = &current->link;
	struct wl_list *link = reverse ? start->prev : start->next;
	bool has_wrapped = false;
	while (true) {
		if (link == workspaces) {
			if (!wrap) {
				break;
			}
			if (has_wrapped) {
				break;
			}
			link = reverse ? workspaces->prev : workspaces->next;
			has_wrapped = true;
			continue;
		}
		struct workspace *target = wl_container_of(link, target, link);
		if (link == start) {
			break;
		}
		if (target != current && LABWC_src_workspaces_c_workspace_has_views(target)) {
			return target;
		}
		link = reverse ? link->prev : link->next;
	}
	return NULL;
}
static struct workspace *
LABWC_src_workspaces_c_get_prev_occupied(struct workspace *current, struct wl_list *workspaces, bool wrap)
{
	return LABWC_src_workspaces_c_get_adjacent_occupied(current, workspaces, wrap, true);
}
static struct workspace *
LABWC_src_workspaces_c_get_next_occupied(struct workspace *current, struct wl_list *workspaces, bool wrap)
{
	return LABWC_src_workspaces_c_get_adjacent_occupied(current, workspaces, wrap, false);
}
void
workspaces_init(void)
{
	server.workspaces.ext_manager = wlr_ext_workspace_manager_v1_create(
		server.wl_display, EXT_WORKSPACES_VERSION);
	server.workspaces.ext_group = wlr_ext_workspace_group_handle_v1_create(
		server.workspaces.ext_manager,   0);
	server.workspaces.on_ext_manager.commit.notify = LABWC_src_workspaces_c_handle_ext_workspace_commit;
	wl_signal_add(&server.workspaces.ext_manager->events.commit,
		&server.workspaces.on_ext_manager.commit);
	wl_list_init(&server.workspaces.all);
	struct workspace_config *conf;
	wl_list_for_each(conf, &rc.workspace_config.workspaces, link) {
		LABWC_src_workspaces_c_add_workspace(conf->name);
	}
	char *initial_name = rc.workspace_config.initial_workspace_name;
	struct workspace *initial = NULL;
	struct workspace *first = wl_container_of(
		server.workspaces.all.next, first, link);
	if (initial_name) {
		initial = LABWC_src_workspaces_c_workspace_find_by_name(initial_name);
	}
	if (!initial) {
		initial = first;
	}
	server.workspaces.current = initial;
	wlr_scene_node_set_enabled(&initial->tree->node, true);
	wlr_ext_workspace_handle_v1_set_active(initial->ext_workspace, true);
}
void
workspaces_switch_to(struct workspace *target, bool update_focus)
{
	assert(target);
	if (target == server.workspaces.current) {
		return;
	}
	wlr_scene_node_set_enabled(
		&server.workspaces.current->tree->node, false);
	wlr_ext_workspace_handle_v1_set_active(
		server.workspaces.current->ext_workspace, false);
	struct view *view;
	wl_list_for_each_reverse(view, &server.views, link) {
		if (view->visible_on_all_workspaces) {
			view_move_to_workspace(view, target);
		}
	}
	wlr_scene_node_set_enabled(&target->tree->node, true);
	server.workspaces.last = server.workspaces.current;
	server.workspaces.current = target;
	struct view *grabbed_view = server.grabbed_view;
	if (grabbed_view) {
		view_move_to_workspace(grabbed_view, target);
	}
	if (update_focus) {
		struct view *active_view = server.active_view;
		if (!(active_view && active_view->visible_on_all_workspaces)) {
			desktop_focus_topmost_view();
		}
	}
	cursor_update_focus();
	desktop_update_top_layer_visibility();
	wlr_ext_workspace_handle_v1_set_active(target->ext_workspace, true);
	show_desktop_reset();
}
struct workspace *
workspaces_find(struct workspace *anchor, const char *name, bool wrap)
{
	assert(anchor);
	if (!name) {
		return NULL;
	}
	struct wl_list *workspaces = &server.workspaces.all;
	if (!strcasecmp(name, "current")) {
		return anchor;
	} else if (!strcasecmp(name, "last")) {
		return server.workspaces.last;
	} else if (!strcasecmp(name, "left")) {
		return LABWC_src_workspaces_c_get_prev(anchor, workspaces, wrap);
	} else if (!strcasecmp(name, "right")) {
		return LABWC_src_workspaces_c_get_next(anchor, workspaces, wrap);
	} else if (!strcasecmp(name, "left-occupied")) {
		return LABWC_src_workspaces_c_get_prev_occupied(anchor, workspaces, wrap);
	} else if (!strcasecmp(name, "right-occupied")) {
		return LABWC_src_workspaces_c_get_next_occupied(anchor, workspaces, wrap);
	}
	return LABWC_src_workspaces_c_workspace_find_by_name(name);
}
static void
LABWC_src_workspaces_c_destroy_workspace(struct workspace *workspace)
{
	wlr_scene_node_destroy(&workspace->tree->node);
	zfree(workspace->name);
	wl_list_remove(&workspace->link);
	wlr_ext_workspace_handle_v1_destroy(workspace->ext_workspace);
	free(workspace);
}
void
workspaces_destroy(void)
{
	struct workspace *workspace, *tmp;
	wl_list_for_each_safe(workspace, tmp, &server.workspaces.all, link) {
		LABWC_src_workspaces_c_destroy_workspace(workspace);
	}
	assert(wl_list_empty(&server.workspaces.all));
	wl_list_remove(&server.workspaces.on_ext_manager.commit.link);
}
#undef EXT_WORKSPACES_VERSION
#if HAVE_XWAYLAND
#define handle_associate LABWC_src_xwayland_unmanaged_c_handle_associate
#define handle_destroy LABWC_src_xwayland_unmanaged_c_handle_destroy
#define handle_dissociate LABWC_src_xwayland_unmanaged_c_handle_dissociate
#define handle_grab_focus LABWC_src_xwayland_unmanaged_c_handle_grab_focus
#define handle_request_activate LABWC_src_xwayland_unmanaged_c_handle_request_activate
#define handle_request_configure LABWC_src_xwayland_unmanaged_c_handle_request_configure
#define handle_set_geometry LABWC_src_xwayland_unmanaged_c_handle_set_geometry
#define handle_set_override_redirect LABWC_src_xwayland_unmanaged_c_handle_set_override_redirect
static void
LABWC_src_xwayland_unmanaged_c_handle_grab_focus(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, grab_focus);
	unmanaged->ever_grabbed_focus = true;
	if (unmanaged->node) {
		assert(unmanaged->xwayland_surface->surface);
		seat_focus_surface(&server.seat,
			unmanaged->xwayland_surface->surface);
	}
}
static void
LABWC_src_xwayland_unmanaged_c_handle_request_configure(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, request_configure);
	struct wlr_xwayland_surface *xsurface = unmanaged->xwayland_surface;
	struct wlr_xwayland_surface_configure_event *ev = data;
	wlr_xwayland_surface_configure(xsurface, ev->x, ev->y, ev->width, ev->height);
	if (unmanaged->node) {
		wlr_scene_node_set_position(unmanaged->node, ev->x, ev->y);
		cursor_update_focus();
	}
}
static void
LABWC_src_xwayland_unmanaged_c_handle_set_geometry(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, set_geometry);
	struct wlr_xwayland_surface *xsurface = unmanaged->xwayland_surface;
	if (unmanaged->node) {
		wlr_scene_node_set_position(unmanaged->node, xsurface->x, xsurface->y);
		cursor_update_focus();
	}
}
static void
LABWC_src_xwayland_unmanaged_c_handle_map(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, mappable.map);
	struct wlr_xwayland_surface *xsurface = unmanaged->xwayland_surface;
	assert(!unmanaged->node);
	wl_list_append(&server.unmanaged_surfaces, &unmanaged->link);
	CONNECT_SIGNAL(xsurface, unmanaged, set_geometry);
	if (wlr_xwayland_surface_override_redirect_wants_focus(xsurface)
			|| unmanaged->ever_grabbed_focus) {
		seat_focus_surface(&server.seat, xsurface->surface);
	}
	struct wlr_scene_surface *scene_surface = wlr_scene_surface_create(
		server.unmanaged_tree, xsurface->surface);
	die_if_null(scene_surface);
	unmanaged->node = &scene_surface->buffer->node;
	wlr_scene_node_set_position(unmanaged->node, xsurface->x, xsurface->y);
	cursor_update_focus();
}
static void
LABWC_src_xwayland_unmanaged_c_focus_next_surface(struct wlr_xwayland_surface *xsurface)
{
	struct xwayland_unmanaged *u;
	struct wl_list *list = &server.unmanaged_surfaces;
	wl_list_for_each_reverse(u, list, link) {
		struct wlr_xwayland_surface *prev = u->xwayland_surface;
		if (wlr_xwayland_surface_override_redirect_wants_focus(prev)
				|| u->ever_grabbed_focus) {
			seat_focus_surface(&server.seat, prev->surface);
			return;
		}
	}
	if (server.active_view) {
		seat_focus_surface(&server.seat, server.active_view->surface);
	}
}
static void
LABWC_src_xwayland_unmanaged_c_handle_unmap(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, mappable.unmap);
	struct wlr_xwayland_surface *xsurface = unmanaged->xwayland_surface;
	struct seat *seat = &server.seat;
	assert(unmanaged->node);
	wl_list_remove(&unmanaged->link);
	wl_list_remove(&unmanaged->set_geometry.link);
	wlr_scene_node_destroy(unmanaged->node);
	unmanaged->node = NULL;
	cursor_update_focus();
	if (seat->wlr_seat->keyboard_state.focused_surface == xsurface->surface) {
		LABWC_src_xwayland_unmanaged_c_focus_next_surface(xsurface);
	}
}
static void
LABWC_src_xwayland_unmanaged_c_handle_associate(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, associate);
	assert(unmanaged->xwayland_surface &&
		unmanaged->xwayland_surface->surface);
	mappable_connect(&unmanaged->mappable,
		unmanaged->xwayland_surface->surface,
		LABWC_src_xwayland_unmanaged_c_handle_map, LABWC_src_xwayland_unmanaged_c_handle_unmap);
}
static void
LABWC_src_xwayland_unmanaged_c_handle_dissociate(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, dissociate);
	mappable_disconnect(&unmanaged->mappable);
}
static void
LABWC_src_xwayland_unmanaged_c_handle_destroy(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, destroy);
	if (unmanaged->mappable.connected) {
		mappable_disconnect(&unmanaged->mappable);
	}
	wl_list_remove(&unmanaged->associate.link);
	wl_list_remove(&unmanaged->dissociate.link);
	wl_list_remove(&unmanaged->grab_focus.link);
	wl_list_remove(&unmanaged->request_activate.link);
	wl_list_remove(&unmanaged->request_configure.link);
	wl_list_remove(&unmanaged->set_override_redirect.link);
	wl_list_remove(&unmanaged->destroy.link);
	free(unmanaged);
}
static void
LABWC_src_xwayland_unmanaged_c_handle_set_override_redirect(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, set_override_redirect);
	struct wlr_xwayland_surface *xsurface = unmanaged->xwayland_surface;
	bool mapped = xsurface->surface && xsurface->surface->mapped;
	if (mapped) {
		LABWC_src_xwayland_unmanaged_c_handle_unmap(&unmanaged->mappable.unmap, NULL);
	}
	LABWC_src_xwayland_unmanaged_c_handle_destroy(&unmanaged->destroy, NULL);
	xwayland_view_create(xsurface, mapped);
}
static void
LABWC_src_xwayland_unmanaged_c_handle_request_activate(struct wl_listener *listener, void *data)
{
	struct xwayland_unmanaged *unmanaged =
		wl_container_of(listener, unmanaged, request_activate);
	struct wlr_xwayland_surface *xsurface = unmanaged->xwayland_surface;
	if (!xsurface->surface || !xsurface->surface->mapped) {
		return;
	}
	struct seat *seat = &server.seat;
	struct view *view = server.active_view;
	if (view && view->type == LAB_XWAYLAND_VIEW) {
		struct wlr_xwayland_surface *surf =
			wlr_xwayland_surface_try_from_wlr_surface(view->surface);
		if (surf && surf->pid != xsurface->pid) {
			return;
		}
	}
	seat_focus_surface(seat, xsurface->surface);
}
void
xwayland_unmanaged_create(struct wlr_xwayland_surface *xsurface, bool mapped)
{
	struct xwayland_unmanaged *unmanaged = znew(*unmanaged);
	unmanaged->xwayland_surface = xsurface;
	assert(!xsurface->data);
	CONNECT_SIGNAL(xsurface, unmanaged, associate);
	CONNECT_SIGNAL(xsurface, unmanaged, dissociate);
	CONNECT_SIGNAL(xsurface, unmanaged, destroy);
	CONNECT_SIGNAL(xsurface, unmanaged, grab_focus);
	CONNECT_SIGNAL(xsurface, unmanaged, request_activate);
	CONNECT_SIGNAL(xsurface, unmanaged, request_configure);
	CONNECT_SIGNAL(xsurface, unmanaged, set_override_redirect);
	if (xsurface->surface) {
		LABWC_src_xwayland_unmanaged_c_handle_associate(&unmanaged->associate, NULL);
	}
	if (mapped) {
		LABWC_src_xwayland_unmanaged_c_handle_map(&unmanaged->mappable.map, NULL);
	}
}
#undef handle_associate
#undef handle_destroy
#undef handle_dissociate
#undef handle_grab_focus
#undef handle_request_activate
#undef handle_request_configure
#undef handle_set_geometry
#undef handle_set_override_redirect
#define handle_always_on_top LABWC_src_xwayland_c_handle_always_on_top
#define handle_associate LABWC_src_xwayland_c_handle_associate
#define handle_commit LABWC_src_xwayland_c_handle_commit
#define handle_destroy LABWC_src_xwayland_c_handle_destroy
#define handle_dissociate LABWC_src_xwayland_c_handle_dissociate
#define handle_focus_in LABWC_src_xwayland_c_handle_focus_in
#define handle_request_above LABWC_src_xwayland_c_handle_request_above
#define handle_request_activate LABWC_src_xwayland_c_handle_request_activate
#define handle_request_close LABWC_src_xwayland_c_handle_request_close
#define handle_request_configure LABWC_src_xwayland_c_handle_request_configure
#define handle_request_fullscreen LABWC_src_xwayland_c_handle_request_fullscreen
#define handle_request_maximize LABWC_src_xwayland_c_handle_request_maximize
#define handle_request_minimize LABWC_src_xwayland_c_handle_request_minimize
#define handle_request_move LABWC_src_xwayland_c_handle_request_move
#define handle_request_resize LABWC_src_xwayland_c_handle_request_resize
#define handle_set_class LABWC_src_xwayland_c_handle_set_class
#define handle_set_decorations LABWC_src_xwayland_c_handle_set_decorations
#define handle_set_override_redirect LABWC_src_xwayland_c_handle_set_override_redirect
#define handle_set_strut_partial LABWC_src_xwayland_c_handle_set_strut_partial
#define handle_set_title LABWC_src_xwayland_c_handle_set_title
static void LABWC_src_xwayland_c_set_surface(struct view *view, struct wlr_surface *surface);
static void LABWC_src_xwayland_c_handle_map(struct wl_listener *listener, void *data);
static void LABWC_src_xwayland_c_handle_unmap(struct wl_listener *listener, void *data);
static struct xwayland_view *
LABWC_src_xwayland_c_xwayland_view_from_view(struct view *view)
{
	assert(view->type == LAB_XWAYLAND_VIEW);
	return (struct xwayland_view *)view;
}
static struct wlr_xwayland_surface *
LABWC_src_xwayland_c_xwayland_surface_from_view(struct view *view)
{
	struct xwayland_view *xwayland_view = LABWC_src_xwayland_c_xwayland_view_from_view(view);
	assert(xwayland_view->xwayland_surface);
	return xwayland_view->xwayland_surface;
}
static struct view_size_hints
LABWC_src_xwayland_c_xwayland_view_get_size_hints(struct view *view)
{
	xcb_size_hints_t *hints = LABWC_src_xwayland_c_xwayland_surface_from_view(view)->size_hints;
	if (!hints) {
		return (struct view_size_hints){0};
	}
	return (struct view_size_hints){
		.min_width = hints->min_width,
		.min_height = hints->min_height,
		.width_inc = hints->width_inc,
		.height_inc = hints->height_inc,
		.base_width = hints->base_width,
		.base_height = hints->base_height,
	};
}
static enum view_wants_focus
LABWC_src_xwayland_c_xwayland_view_wants_focus(struct view *view)
{
	struct wlr_xwayland_surface *xsurface =
		LABWC_src_xwayland_c_xwayland_surface_from_view(view);
	switch (wlr_xwayland_surface_icccm_input_model(xsurface)) {
	case WLR_ICCCM_INPUT_MODEL_PASSIVE:
	case WLR_ICCCM_INPUT_MODEL_LOCAL:
		return VIEW_WANTS_FOCUS_ALWAYS;
	case WLR_ICCCM_INPUT_MODEL_GLOBAL:
		return (wlr_xwayland_surface_has_window_type(xsurface,
				WLR_XWAYLAND_NET_WM_WINDOW_TYPE_NORMAL)
			|| wlr_xwayland_surface_has_window_type(xsurface,
				WLR_XWAYLAND_NET_WM_WINDOW_TYPE_DIALOG)) ?
			VIEW_WANTS_FOCUS_LIKELY : VIEW_WANTS_FOCUS_UNLIKELY;
	case WLR_ICCCM_INPUT_MODEL_NONE:
		break;
	}
	return VIEW_WANTS_FOCUS_NEVER;
}
static bool
LABWC_src_xwayland_c_xwayland_view_has_strut_partial(struct view *view)
{
	struct wlr_xwayland_surface *xsurface =
		LABWC_src_xwayland_c_xwayland_surface_from_view(view);
	return (bool)xsurface->strut_partial;
}
static void
LABWC_src_xwayland_c_xwayland_view_offer_focus(struct view *view)
{
	wlr_xwayland_surface_offer_focus(LABWC_src_xwayland_c_xwayland_surface_from_view(view));
}
static struct view *
LABWC_src_xwayland_c_xwayland_view_get_parent(struct view *view)
{
	struct wlr_xwayland_surface *xsurface = LABWC_src_xwayland_c_xwayland_surface_from_view(view);
	return xsurface->parent ? (struct view *)xsurface->parent->data : NULL;
}
static struct wlr_xwayland_surface *
LABWC_src_xwayland_c_top_parent_of(struct view *view)
{
	struct wlr_xwayland_surface *s = LABWC_src_xwayland_c_xwayland_surface_from_view(view);
	while (s->parent) {
		s = s->parent;
	}
	return s;
}
static bool
LABWC_src_xwayland_c_want_deco(struct wlr_xwayland_surface *xwayland_surface)
{
	return xwayland_surface->decorations ==
		WLR_XWAYLAND_SURFACE_DECORATIONS_ALL;
}
static void
LABWC_src_xwayland_c_set_output_from_pending_geometry(struct view *view)
{
	view_set_output(view, output_nearest_to(
		view->pending.x + view->pending.width / 2,
		view->pending.y + view->pending.height / 2));
}
static void
LABWC_src_xwayland_c_ensure_initial_geometry_and_output(struct view *view)
{
	struct xwayland_view *xwayland_view = LABWC_src_xwayland_c_xwayland_view_from_view(view);
	if (xwayland_view->initial_geometry_set) {
		if (!output_is_usable(view->output)) {
			LABWC_src_xwayland_c_set_output_from_pending_geometry(view);
		}
		return;
	}
	xwayland_view->initial_geometry_set = true;
	struct wlr_xwayland_surface *xsurface = LABWC_src_xwayland_c_xwayland_surface_from_view(view);
	if (wlr_box_empty(&view->pending)) {
		view->pending.x = xsurface->x;
		view->pending.y = xsurface->y;
		view->pending.width = xsurface->width;
		view->pending.height = xsurface->height;
	}
	bool has_position = xsurface->size_hints && (xsurface->size_hints->flags
		& (XCB_ICCCM_SIZE_HINT_US_POSITION | XCB_ICCCM_SIZE_HINT_P_POSITION));
	if (has_position) {
		LABWC_src_xwayland_c_set_output_from_pending_geometry(view);
	} else {
		view_set_output(view, output_nearest_to_cursor());
	}
	if (LABWC_src_xwayland_c_want_deco(xsurface)) {
		view_set_ssd_mode(view, LAB_SSD_MODE_FULL);
	} else {
		view_set_ssd_mode(view, LAB_SSD_MODE_NONE);
	}
	view_constrain_size_to_that_of_usable_area(view);
	if (!has_position) {
		view_place_cascaded(view);
	}
}
static void
LABWC_src_xwayland_c_handle_commit(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, commit);
	assert(!data || data == view->surface);
	assert(view->surface);
	struct wlr_surface_state *state = &view->surface->current;
	struct wlr_box *current = &view->current;
	if (current->width != state->width || current->height != state->height) {
		view_impl_apply_geometry(view, state->width, state->height);
		view_moved(view);
	}
}
static void
LABWC_src_xwayland_c_handle_request_move(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, request_move);
	interactive_begin(view, LAB_INPUT_STATE_MOVE, LAB_EDGE_NONE);
}
static void
LABWC_src_xwayland_c_handle_request_resize(struct wl_listener *listener, void *data)
{
	struct wlr_xwayland_resize_event *event = data;
	struct view *view = wl_container_of(listener, view, request_resize);
	interactive_begin(view, LAB_INPUT_STATE_RESIZE, event->edges);
}
static void
LABWC_src_xwayland_c_handle_associate(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, associate);
	struct view *view = &xwayland_view->base;
	struct wlr_xwayland_surface *xsurface = xwayland_view->xwayland_surface;
	assert(xsurface && xsurface->surface);
	LABWC_src_xwayland_c_set_surface(view, xsurface->surface);
	LABWC_src_xwayland_c_ensure_initial_geometry_and_output(view);
	view_set_fullscreen(view, xsurface->fullscreen);
	if (!view->been_mapped) {
		if (LABWC_src_xwayland_c_want_deco(xsurface)) {
			view_set_ssd_mode(view, LAB_SSD_MODE_FULL);
		} else {
			view_set_ssd_mode(view, LAB_SSD_MODE_NONE);
		}
	}
	bool maximized = xsurface->maximized_horz || xsurface->maximized_vert;
	view_maximize(view, maximized);
}
static void
LABWC_src_xwayland_c_handle_dissociate(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, dissociate);
	LABWC_src_xwayland_c_set_surface(&xwayland_view->base, NULL);
}
static void
LABWC_src_xwayland_c_handle_destroy(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, destroy);
	struct xwayland_view *xwayland_view = LABWC_src_xwayland_c_xwayland_view_from_view(view);
	assert(xwayland_view->xwayland_surface->data == view);
	LABWC_src_xwayland_c_set_surface(view, NULL);
	xwayland_view->xwayland_surface->data = NULL;
	xwayland_view->xwayland_surface = NULL;
	wl_list_remove(&xwayland_view->associate.link);
	wl_list_remove(&xwayland_view->dissociate.link);
	wl_list_remove(&xwayland_view->request_above.link);
	wl_list_remove(&xwayland_view->request_activate.link);
	wl_list_remove(&xwayland_view->request_close.link);
	wl_list_remove(&xwayland_view->request_configure.link);
	wl_list_remove(&xwayland_view->set_class.link);
	wl_list_remove(&xwayland_view->set_decorations.link);
	wl_list_remove(&xwayland_view->set_override_redirect.link);
	wl_list_remove(&xwayland_view->set_strut_partial.link);
	wl_list_remove(&xwayland_view->focus_in.link);
	wl_list_remove(&xwayland_view->on_view.always_on_top.link);
	view_destroy(view);
}
static void
LABWC_src_xwayland_c_xwayland_view_configure(struct view *view, struct wlr_box geo)
{
	view->pending = geo;
	wlr_xwayland_surface_configure(LABWC_src_xwayland_c_xwayland_surface_from_view(view),
		(int16_t)geo.x, (int16_t)geo.y,
		(uint16_t)geo.width, (uint16_t)geo.height);
	bool is_offscreen = !wlr_box_empty(&view->current) &&
		!wlr_output_layout_intersects(server.output_layout, NULL,
			&view->current);
	if (is_offscreen || (view->current.width == geo.width
			&& view->current.height == geo.height)) {
		view->current.x = geo.x;
		view->current.y = geo.y;
		view_moved(view);
	}
}
static void
LABWC_src_xwayland_c_handle_request_configure(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, request_configure);
	struct view *view = &xwayland_view->base;
	struct wlr_xwayland_surface_configure_event *event = data;
	if (view_is_floating(view)) {
		struct wlr_box box = {.x = event->x, .y = event->y,
			.width = event->width, .height = event->height};
		view_adjust_size(view, &box.width, &box.height);
		LABWC_src_xwayland_c_xwayland_view_configure(view, box);
	} else {
		LABWC_src_xwayland_c_xwayland_view_configure(view, view->pending);
	}
}
static void
LABWC_src_xwayland_c_handle_request_above(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, request_above);
	struct view *view = &xwayland_view->base;
	(void)xwayland_view;
	(void)view;
}
static void
LABWC_src_xwayland_c_handle_request_activate(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, request_activate);
	struct view *view = &xwayland_view->base;
	desktop_focus_view(view,   true);
}
static void
LABWC_src_xwayland_c_handle_request_close(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, request_close);
	view_close(&xwayland_view->base);
}
static void
LABWC_src_xwayland_c_handle_request_minimize(struct wl_listener *listener, void *data)
{
	struct wlr_xwayland_minimize_event *event = data;
	struct view *view = wl_container_of(listener, view, request_minimize);
	view_minimize(view, event->minimize);
}
static void
LABWC_src_xwayland_c_handle_request_maximize(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, request_maximize);
	struct wlr_xwayland_surface *surf = LABWC_src_xwayland_c_xwayland_surface_from_view(view);
	if (!view->mapped) {
		LABWC_src_xwayland_c_ensure_initial_geometry_and_output(view);
	}
	bool maximized = surf->maximized_vert || surf->maximized_horz;
	view_maximize(view, maximized);
}
static void
LABWC_src_xwayland_c_handle_request_fullscreen(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, request_fullscreen);
	bool fullscreen = LABWC_src_xwayland_c_xwayland_surface_from_view(view)->fullscreen;
	if (!view->mapped) {
		LABWC_src_xwayland_c_ensure_initial_geometry_and_output(view);
	}
	view_set_fullscreen(view, fullscreen);
}
static void
LABWC_src_xwayland_c_handle_set_title(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, set_title);
	struct xwayland_view *xwayland_view = LABWC_src_xwayland_c_xwayland_view_from_view(view);
	view_set_title(view, xwayland_view->xwayland_surface->title);
}
static void
LABWC_src_xwayland_c_handle_set_class(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, set_class);
	struct view *view = &xwayland_view->base;
	view_set_app_id(view, xwayland_view->xwayland_surface->class);
}
static void
LABWC_src_xwayland_c_xwayland_view_close(struct view *view)
{
	wlr_xwayland_surface_close(LABWC_src_xwayland_c_xwayland_surface_from_view(view));
}
static void
LABWC_src_xwayland_c_handle_set_decorations(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, set_decorations);
	struct view *view = &xwayland_view->base;
	if (LABWC_src_xwayland_c_want_deco(xwayland_view->xwayland_surface)) {
		view_set_ssd_mode(view, LAB_SSD_MODE_FULL);
	} else {
		view_set_ssd_mode(view, LAB_SSD_MODE_NONE);
	}
}
static void
LABWC_src_xwayland_c_handle_set_override_redirect(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, set_override_redirect);
	struct view *view = &xwayland_view->base;
	struct wlr_xwayland_surface *xsurface = xwayland_view->xwayland_surface;
	bool mapped = xsurface->surface && xsurface->surface->mapped;
	if (mapped) {
		LABWC_src_xwayland_c_handle_unmap(&view->mappable.unmap, NULL);
	}
	LABWC_src_xwayland_c_handle_destroy(&view->destroy, xsurface);
	xwayland_unmanaged_create(xsurface, mapped);
}
static void
LABWC_src_xwayland_c_handle_set_strut_partial(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, set_strut_partial);
	struct view *view = &xwayland_view->base;
	if (view->mapped) {
		output_update_all_usable_areas(false);
	}
}
static void
LABWC_src_xwayland_c_handle_focus_in(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, focus_in);
	struct view *view = &xwayland_view->base;
	struct seat *seat = &server.seat;
	if (!view->surface) {
		xwayland_view->focused_before_map = true;
		return;
	}
	if (view->surface != seat->wlr_seat->keyboard_state.focused_surface) {
		seat_focus_surface(seat, view->surface);
	}
}
static void
LABWC_src_xwayland_c_check_natural_geometry(struct view *view)
{
	if (!view_is_floating(view)
			&& (view->natural_geometry.width < LAB_MIN_VIEW_WIDTH
			|| view->natural_geometry.height < LAB_MIN_VIEW_HEIGHT)) {
		view->natural_geometry = view_get_fallback_natural_geometry(view);
	}
}
static void
LABWC_src_xwayland_c_set_surface(struct view *view, struct wlr_surface *surface)
{
	if (view->surface) {
		mappable_disconnect(&view->mappable);
		wl_list_remove(&view->commit.link);
	}
	view->surface = surface;
	if (surface) {
		mappable_connect(&view->mappable, surface,
			LABWC_src_xwayland_c_handle_map, LABWC_src_xwayland_c_handle_unmap);
		CONNECT_SIGNAL(surface, view, commit);
	}
}
static void
LABWC_src_xwayland_c_handle_map(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, mappable.map);
	struct xwayland_view *xwayland_view = LABWC_src_xwayland_c_xwayland_view_from_view(view);
	assert(view->surface);
	if (view->mapped) {
		return;
	}
	view->mapped = true;
	if (!view->content_tree) {
		view->content_tree = wlr_scene_subsurface_tree_create(
			view->scene_tree, view->surface);
		die_if_null(view->content_tree);
		view->capture_content_tree = wlr_scene_subsurface_tree_create(
			&view->capture.scene->tree, view->surface);
		die_if_null(view->capture_content_tree);
	}
	if (!view->been_mapped) {
		LABWC_src_xwayland_c_check_natural_geometry(view);
		view_save_last_placement(view);
		view_adjust_for_layout_change(view);
		view->current = view->pending;
		view_moved(view);
	}
	if (xwayland_view->focused_before_map) {
		xwayland_view->focused_before_map = false;
		seat_focus_surface(&server.seat, view->surface);
	}
	view_impl_map(view);
	view->been_mapped = true;
}
static void
LABWC_src_xwayland_c_handle_unmap(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, mappable.unmap);
	if (!view->mapped) {
		return;
	}
	view->mapped = false;
	view_impl_unmap(view);
	if (view->content_tree) {
		wlr_scene_node_destroy(&view->content_tree->node);
		view->content_tree = NULL;
	}
	if (view->capture_content_tree) {
		wlr_scene_node_destroy(&view->capture_content_tree->node);
		view->capture_content_tree = NULL;
	}
}
static void
LABWC_src_xwayland_c_xwayland_view_maximize(struct view *view, bool maximized)
{
	wlr_xwayland_surface_set_maximized(LABWC_src_xwayland_c_xwayland_surface_from_view(view),
		maximized, maximized);
}
static void
LABWC_src_xwayland_c_xwayland_view_minimize(struct view *view, bool minimized)
{
	wlr_xwayland_surface_set_minimized(LABWC_src_xwayland_c_xwayland_surface_from_view(view),
		minimized);
}
static struct view *
LABWC_src_xwayland_c_xwayland_view_get_root(struct view *view)
{
	struct wlr_xwayland_surface *root = LABWC_src_xwayland_c_top_parent_of(view);
	return (root && root->data) ? (struct view *)root->data : view;
}
static void
LABWC_src_xwayland_c_xwayland_view_append_children(struct view *self, struct wl_array *children)
{
	struct wlr_xwayland_surface *surface = LABWC_src_xwayland_c_xwayland_surface_from_view(self);
	struct view *view;
	wl_list_for_each_reverse(view, &server.views, link) {
		if (view == self) {
			continue;
		}
		if (view->type != LAB_XWAYLAND_VIEW) {
			continue;
		}
		if (!view->surface) {
			continue;
		}
		if (!view->mapped) {
			continue;
		}
		if (LABWC_src_xwayland_c_top_parent_of(view) != surface) {
			continue;
		}
		struct view **child = wl_array_add(children, sizeof(*child));
		*child = view;
	}
}
static bool
LABWC_src_xwayland_c_xwayland_view_is_modal_dialog(struct view *self)
{
	return LABWC_src_xwayland_c_xwayland_surface_from_view(self)->modal;
}
static void
LABWC_src_xwayland_c_xwayland_view_set_activated(struct view *view, bool activated)
{
	struct wlr_xwayland_surface *xwayland_surface =
		LABWC_src_xwayland_c_xwayland_surface_from_view(view);
	if (activated && xwayland_surface->minimized) {
		wlr_xwayland_surface_set_minimized(xwayland_surface, false);
	}
	wlr_xwayland_surface_activate(xwayland_surface, activated);
	xwayland_flush();
}
static void
LABWC_src_xwayland_c_xwayland_view_set_fullscreen(struct view *view, bool fullscreen)
{
	wlr_xwayland_surface_set_fullscreen(LABWC_src_xwayland_c_xwayland_surface_from_view(view),
		fullscreen);
}
static pid_t
LABWC_src_xwayland_c_xwayland_view_get_pid(struct view *view)
{
	assert(view);
	struct wlr_xwayland_surface *xwayland_surface =
		LABWC_src_xwayland_c_xwayland_surface_from_view(view);
	if (!xwayland_surface) {
		return -1;
	}
	return xwayland_surface->pid;
}
static const struct view_impl LABWC_src_xwayland_c_xwayland_view_impl = {
	.configure = LABWC_src_xwayland_c_xwayland_view_configure,
	.close = LABWC_src_xwayland_c_xwayland_view_close,
	.set_activated = LABWC_src_xwayland_c_xwayland_view_set_activated,
	.set_fullscreen = LABWC_src_xwayland_c_xwayland_view_set_fullscreen,
	.maximize = LABWC_src_xwayland_c_xwayland_view_maximize,
	.minimize = LABWC_src_xwayland_c_xwayland_view_minimize,
	.get_parent = LABWC_src_xwayland_c_xwayland_view_get_parent,
	.get_root = LABWC_src_xwayland_c_xwayland_view_get_root,
	.append_children = LABWC_src_xwayland_c_xwayland_view_append_children,
	.is_modal_dialog = LABWC_src_xwayland_c_xwayland_view_is_modal_dialog,
	.get_size_hints = LABWC_src_xwayland_c_xwayland_view_get_size_hints,
	.wants_focus = LABWC_src_xwayland_c_xwayland_view_wants_focus,
	.offer_focus = LABWC_src_xwayland_c_xwayland_view_offer_focus,
	.has_strut_partial = LABWC_src_xwayland_c_xwayland_view_has_strut_partial,
	.get_pid = LABWC_src_xwayland_c_xwayland_view_get_pid,
};
static void
LABWC_src_xwayland_c_handle_always_on_top(struct wl_listener *listener, void *data)
{
	struct xwayland_view *xwayland_view =
		wl_container_of(listener, xwayland_view, on_view.always_on_top);
	wlr_xwayland_surface_set_above(xwayland_view->xwayland_surface,
		xwayland_view->base.layer == VIEW_LAYER_ALWAYS_ON_TOP);
}
void
xwayland_view_create(struct wlr_xwayland_surface *xsurface, bool mapped)
{
	struct xwayland_view *xwayland_view = znew(*xwayland_view);
	struct view *view = &xwayland_view->base;
	view->type = LAB_XWAYLAND_VIEW;
	view->impl = &LABWC_src_xwayland_c_xwayland_view_impl;
	view_init(view);
	xwayland_view->xwayland_surface = xsurface;
	xsurface->data = view;
	view->workspace = server.workspaces.current;
	view->scene_tree = lab_wlr_scene_tree_create(
		view->workspace->view_trees[VIEW_LAYER_NORMAL]);
	wlr_scene_node_set_enabled(&view->scene_tree->node, false);
	node_descriptor_create(&view->scene_tree->node,
		LAB_NODE_VIEW, view,   NULL);
	CONNECT_SIGNAL(xsurface, view, destroy);
	CONNECT_SIGNAL(xsurface, view, request_minimize);
	CONNECT_SIGNAL(xsurface, view, request_maximize);
	CONNECT_SIGNAL(xsurface, view, request_fullscreen);
	CONNECT_SIGNAL(xsurface, view, request_move);
	CONNECT_SIGNAL(xsurface, view, request_resize);
	CONNECT_SIGNAL(xsurface, view, set_title);
	CONNECT_SIGNAL(xsurface, xwayland_view, associate);
	CONNECT_SIGNAL(xsurface, xwayland_view, dissociate);
	CONNECT_SIGNAL(xsurface, xwayland_view, request_above);
	CONNECT_SIGNAL(xsurface, xwayland_view, request_activate);
	CONNECT_SIGNAL(xsurface, xwayland_view, request_close);
	CONNECT_SIGNAL(xsurface, xwayland_view, request_configure);
	CONNECT_SIGNAL(xsurface, xwayland_view, set_class);
	CONNECT_SIGNAL(xsurface, xwayland_view, set_decorations);
	CONNECT_SIGNAL(xsurface, xwayland_view, set_override_redirect);
	CONNECT_SIGNAL(xsurface, xwayland_view, set_strut_partial);
	CONNECT_SIGNAL(xsurface, xwayland_view, focus_in);
	CONNECT_SIGNAL(view, &xwayland_view->on_view, always_on_top);
	wl_list_insert(&server.views, &view->link);
	view->creation_id = server.next_view_creation_id++;
	if (xsurface->surface) {
		LABWC_src_xwayland_c_handle_associate(&xwayland_view->associate, NULL);
		LABWC_src_xwayland_c_handle_set_title(&view->set_title, NULL);
		LABWC_src_xwayland_c_handle_set_class(&xwayland_view->set_class, NULL);
	}
	if (mapped) {
		LABWC_src_xwayland_c_handle_map(&xwayland_view->base.mappable.map, NULL);
	}
}
static void
LABWC_src_xwayland_c_handle_new_surface(struct wl_listener *listener, void *data)
{
	struct wlr_xwayland_surface *xsurface = data;
	if (xsurface->override_redirect) {
		xwayland_unmanaged_create(xsurface,   false);
	} else {
		xwayland_view_create(xsurface,   false);
	}
}
static void
LABWC_src_xwayland_c_handle_xwm_ready(struct wl_listener *listener, void *data)
{
	wlr_xwayland_set_seat(server.xwayland, server.seat.wlr_seat);
	xwayland_update_workarea();
}
void
xwayland_server_init(struct wlr_compositor *compositor)
{
	server.xwayland =
		wlr_xwayland_create(server.wl_display,
			compositor,   !rc.xwayland_persistence);
	if (!server.xwayland) {
		unsetenv("DISPLAY");
		return;
	}
	server.xwayland_new_surface.notify = LABWC_src_xwayland_c_handle_new_surface;
	wl_signal_add(&server.xwayland->events.new_surface,
		&server.xwayland_new_surface);
	server.xwayland_xwm_ready.notify = LABWC_src_xwayland_c_handle_xwm_ready;
	wl_signal_add(&server.xwayland->events.ready,
		&server.xwayland_xwm_ready);
	if (setenv("DISPLAY", server.xwayland->display_name, true) < 0) {
	} else {
	}
	jt_cursor_xwayland_apply();
}

void
xwayland_server_finish(void)
{
	struct wlr_xwayland *xwayland = server.xwayland;
	if (!xwayland) {
		return;
	}
	wl_list_remove(&server.xwayland_new_surface.link);
	wl_list_remove(&server.xwayland_xwm_ready.link);
	server.xwayland = NULL;
	wlr_xwayland_destroy(xwayland);
}
static bool
LABWC_src_xwayland_c_intervals_overlap(int start_a, int end_a, int start_b, int end_b)
{
	if (end_a <= start_a || end_b <= start_b) {
		return false;
	}
	return start_a < start_b ?
		start_b < end_a :
		start_a < end_b;
}
void
xwayland_adjust_usable_area(struct view *view, struct wlr_output_layout *layout,
		struct wlr_output *output, struct wlr_box *usable)
{
	assert(view);
	assert(layout);
	assert(output);
	assert(usable);
	if (view->type != LAB_XWAYLAND_VIEW) {
		return;
	}
	xcb_ewmh_wm_strut_partial_t *strut =
		LABWC_src_xwayland_c_xwayland_surface_from_view(view)->strut_partial;
	if (!strut) {
		return;
	}
	struct wlr_box lb = { 0 };
	wlr_output_layout_get_box(layout, NULL, &lb);
	struct wlr_box ob = { 0 };
	wlr_output_layout_get_box(layout, output, &ob);
	double strut_left = strut->left;
	double strut_right = (uint32_t)(lb.x + lb.width) - strut->right;
	double strut_top = strut->top;
	double strut_bottom = (uint32_t)(lb.y + lb.height) - strut->bottom;
	wlr_output_layout_output_coords(layout, output,
		&strut_left, &strut_top);
	wlr_output_layout_output_coords(layout, output,
		&strut_right, &strut_bottom);
	int usable_right = usable->x + usable->width;
	int usable_bottom = usable->y + usable->height;
	if (strut_left > usable->x && strut_left < usable_right
			&& LABWC_src_xwayland_c_intervals_overlap(ob.y, ob.y + ob.height,
			(int)strut->left_start_y, (int)(strut->left_end_y + 1))) {
		usable->x = (int)strut_left;
	}
	if (strut_right > usable->x && strut_right < usable_right
			&& LABWC_src_xwayland_c_intervals_overlap(ob.y, ob.y + ob.height,
			(int)strut->right_start_y, (int)(strut->right_end_y + 1))) {
		usable_right = (int)strut_right;
	}
	if (strut_top > usable->y && strut_top < usable_bottom
			&& LABWC_src_xwayland_c_intervals_overlap(ob.x, ob.x + ob.width,
			(int)strut->top_start_x, (int)(strut->top_end_x + 1))) {
		usable->y = (int)strut_top;
	}
	if (strut_bottom > usable->y && strut_bottom < usable_bottom
			&& LABWC_src_xwayland_c_intervals_overlap(ob.x, ob.x + ob.width,
			(int)strut->bottom_start_x, (int)(strut->bottom_end_x + 1))) {
		usable_bottom = (int)strut_bottom;
	}
	usable->width = usable_right - usable->x;
	usable->height = usable_bottom - usable->y;
}
void
xwayland_update_workarea(void)
{
	if (!server.xwayland || !server.xwayland->xwm) {
		return;
	}
	struct wlr_box lb;
	wlr_output_layout_get_box(server.output_layout, NULL, &lb);
	int layout_left = MAX(0, lb.x);
	int layout_right = MAX(0, lb.x + lb.width);
	int layout_top = MAX(0, lb.y);
	int layout_bottom = MAX(0, lb.y + lb.height);
	int workarea_left = layout_left;
	int workarea_right = layout_right;
	int workarea_top = layout_top;
	int workarea_bottom = layout_bottom;
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		if (!output_is_usable(output)) {
			continue;
		}
		struct wlr_box ob;
		wlr_output_layout_get_box(server.output_layout,
			output->wlr_output, &ob);
		int output_left = ob.x;
		int output_right = ob.x + ob.width;
		int output_top = ob.y;
		int output_bottom = ob.y + ob.height;
		int usable_left = output_left + output->usable_area.x;
		int usable_right = usable_left + output->usable_area.width;
		int usable_top = output_top + output->usable_area.y;
		int usable_bottom = usable_top + output->usable_area.height;
		if (output_left == layout_left) {
			workarea_left = MAX(workarea_left, usable_left);
		}
		if (output_right == layout_right) {
			workarea_right = MIN(workarea_right, usable_right);
		}
		if (output_top == layout_top) {
			workarea_top = MAX(workarea_top, usable_top);
		}
		if (output_bottom == layout_bottom) {
			workarea_bottom = MIN(workarea_bottom, usable_bottom);
		}
	}
	struct wlr_box workarea = {
		.x = workarea_left,
		.y = workarea_top,
		.width = workarea_right - workarea_left,
		.height = workarea_bottom - workarea_top,
	};
	wlr_xwayland_set_workareas(server.xwayland, &workarea, 1);
}
void
xwayland_flush(void)
{
	if (!server.xwayland || !server.xwayland->xwm) {
		return;
	}
	xcb_flush(wlr_xwayland_get_xwm_connection(server.xwayland));
}
#undef handle_always_on_top
#undef handle_associate
#undef handle_commit
#undef handle_destroy
#undef handle_dissociate
#undef handle_focus_in
#undef handle_request_above
#undef handle_request_activate
#undef handle_request_close
#undef handle_request_configure
#undef handle_request_fullscreen
#undef handle_request_maximize
#undef handle_request_minimize
#undef handle_request_move
#undef handle_request_resize
#undef handle_set_class
#undef handle_set_decorations
#undef handle_set_override_redirect
#undef handle_set_strut_partial
#undef handle_set_title
#endif


#define handle_commit LABWC_src_xdg_popup_c_handle_commit
#define handle_destroy LABWC_src_xdg_popup_c_handle_destroy
#define handle_new_popup LABWC_src_xdg_popup_c_handle_new_popup
#define handle_reposition LABWC_src_xdg_popup_c_handle_reposition
struct LABWC_src_xdg_popup_c_xdg_popup {
	struct view *parent_view;
	struct wlr_xdg_popup *wlr_popup;
	struct wl_listener commit;
	struct wl_listener destroy;
	struct wl_listener new_popup;
	struct wl_listener reposition;
};
static void
LABWC_src_xdg_popup_c_popup_unconstrain(struct LABWC_src_xdg_popup_c_xdg_popup *popup)
{
	struct view *view = popup->parent_view;
	int parent_lx, parent_ly;
	struct wlr_scene_tree *parent_tree = popup->wlr_popup->parent->data;
	wlr_scene_node_coords(&parent_tree->node, &parent_lx, &parent_ly);
	struct wlr_box *popup_box = &popup->wlr_popup->scheduled.geometry;
	struct output *output = output_nearest_to(parent_lx + MAX(popup_box->x - 1, 0),
		parent_ly + MAX(popup_box->y - 1, 0));
	struct wlr_box usable = output_usable_area_in_layout_coords(output);
	int toplevel_dx = 0;
	int toplevel_dy = 0;
	struct wlr_xdg_surface *toplevel_surface = xdg_surface_from_view(view);
	if (toplevel_surface) {
		toplevel_dx = toplevel_surface->current.geometry.x;
		toplevel_dy = toplevel_surface->current.geometry.y;
	} else {
	}
	struct wlr_box output_toplevel_box = {
		.x = usable.x - (view->current.x - toplevel_dx),
		.y = usable.y - (view->current.y - toplevel_dy),
		.width = usable.width,
		.height = usable.height,
	};
	wlr_xdg_popup_unconstrain_from_box(popup->wlr_popup, &output_toplevel_box);
}
static void
LABWC_src_xdg_popup_c_handle_destroy(struct wl_listener *listener, void *data)
{
	struct LABWC_src_xdg_popup_c_xdg_popup *popup = wl_container_of(listener, popup, destroy);
	struct wlr_xdg_popup *_popup, *tmp;
	wl_list_for_each_safe(_popup, tmp, &popup->wlr_popup->base->popups, link) {
		wlr_xdg_popup_destroy(_popup);
	}
	wl_list_remove(&popup->destroy.link);
	wl_list_remove(&popup->new_popup.link);
	wl_list_remove(&popup->reposition.link);
	if (popup->commit.notify) {
		wl_list_remove(&popup->commit.link);
	}
	cursor_update_focus();
	free(popup);
}
static void
LABWC_src_xdg_popup_c_handle_commit(struct wl_listener *listener, void *data)
{
	struct LABWC_src_xdg_popup_c_xdg_popup *popup = wl_container_of(listener, popup, commit);
	if (popup->wlr_popup->base->initial_commit) {
		LABWC_src_xdg_popup_c_popup_unconstrain(popup);
		wl_list_remove(&popup->commit.link);
		popup->commit.notify = NULL;
	}
}
static void
LABWC_src_xdg_popup_c_handle_reposition(struct wl_listener *listener, void *data)
{
	struct LABWC_src_xdg_popup_c_xdg_popup *popup = wl_container_of(listener, popup, reposition);
	LABWC_src_xdg_popup_c_popup_unconstrain(popup);
}
static void
LABWC_src_xdg_popup_c_handle_new_popup(struct wl_listener *listener, void *data)
{
	struct LABWC_src_xdg_popup_c_xdg_popup *popup = wl_container_of(listener, popup, new_popup);
	struct wlr_xdg_popup *wlr_popup = data;
	xdg_popup_create(popup->parent_view, wlr_popup);
}
void
xdg_popup_create(struct view *view, struct wlr_xdg_popup *wlr_popup)
{
	struct wlr_xdg_surface *parent =
		wlr_xdg_surface_try_from_wlr_surface(wlr_popup->parent);
	if (!parent) {
		return;
	}
	struct LABWC_src_xdg_popup_c_xdg_popup *popup = znew(*popup);
	popup->parent_view = view;
	popup->wlr_popup = wlr_popup;
	CONNECT_SIGNAL(wlr_popup, popup, destroy);
	CONNECT_SIGNAL(wlr_popup->base, popup, new_popup);
	CONNECT_SIGNAL(wlr_popup->base->surface, popup, commit);
	CONNECT_SIGNAL(wlr_popup, popup, reposition);
	struct wlr_scene_tree *parent_tree = NULL;
	if (parent->role == WLR_XDG_SURFACE_ROLE_POPUP) {
		parent_tree = parent->surface->data;
	} else {
		parent_tree = server.xdg_popup_tree;
		wlr_scene_node_set_position(&server.xdg_popup_tree->node,
			view->current.x, view->current.y);
	}
	wlr_popup->base->surface->data =
		wlr_scene_xdg_surface_create(parent_tree, wlr_popup->base);
	die_if_null(wlr_popup->base->surface->data);
	node_descriptor_create(wlr_popup->base->surface->data,
		LAB_NODE_XDG_POPUP, view,   NULL);
	wlr_scene_xdg_surface_create(&view->capture.scene->tree, wlr_popup->base);
}
#undef handle_commit
#undef handle_destroy
#undef handle_new_popup
#undef handle_reposition
#define handle_commit LABWC_src_xdg_c_handle_commit
#define handle_destroy LABWC_src_xdg_c_handle_destroy
#define handle_new_popup LABWC_src_xdg_c_handle_new_popup
#define handle_request_fullscreen LABWC_src_xdg_c_handle_request_fullscreen
#define handle_request_maximize LABWC_src_xdg_c_handle_request_maximize
#define handle_request_minimize LABWC_src_xdg_c_handle_request_minimize
#define handle_request_move LABWC_src_xdg_c_handle_request_move
#define handle_request_resize LABWC_src_xdg_c_handle_request_resize
#define handle_request_show_window_menu LABWC_src_xdg_c_handle_request_show_window_menu
#define handle_set_app_id LABWC_src_xdg_c_handle_set_app_id
#define handle_set_parent LABWC_src_xdg_c_handle_set_parent
#define handle_set_title LABWC_src_xdg_c_handle_set_title
#define LAB_XDG_SHELL_VERSION 6
#define CONFIGURE_TIMEOUT_MS 100
static struct view *LABWC_src_xdg_c_xdg_toplevel_view_get_root(struct view *view);
static struct xdg_toplevel_view *
LABWC_src_xdg_c_xdg_toplevel_view_from_view(struct view *view)
{
	assert(view->type == LAB_XDG_SHELL_VIEW);
	return (struct xdg_toplevel_view *)view;
}
struct wlr_xdg_surface *
xdg_surface_from_view(struct view *view)
{
	assert(view->type == LAB_XDG_SHELL_VIEW);
	struct xdg_toplevel_view *xdg_toplevel_view =
		(struct xdg_toplevel_view *)view;
	assert(xdg_toplevel_view->xdg_surface);
	return xdg_toplevel_view->xdg_surface;
}
static struct wlr_xdg_toplevel *
LABWC_src_xdg_c_xdg_toplevel_from_view(struct view *view)
{
	struct wlr_xdg_surface *xdg_surface = xdg_surface_from_view(view);
	assert(xdg_surface->role == WLR_XDG_SURFACE_ROLE_TOPLEVEL);
	assert(xdg_surface->toplevel);
	return xdg_surface->toplevel;
}
static struct view *
LABWC_src_xdg_c_xdg_toplevel_view_get_parent(struct view *view)
{
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	return toplevel->parent ? toplevel->parent->base->data : NULL;
}
static struct view_size_hints
LABWC_src_xdg_c_xdg_toplevel_view_get_size_hints(struct view *view)
{
	assert(view);
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	struct wlr_xdg_toplevel_state *state = &toplevel->current;
	return (struct view_size_hints){
		.min_width = state->min_width,
		.min_height = state->min_height,
	};
}
static void
LABWC_src_xdg_c_handle_new_popup(struct wl_listener *listener, void *data)
{
	struct xdg_toplevel_view *xdg_toplevel_view =
		wl_container_of(listener, xdg_toplevel_view, new_popup);
	struct view *view = &xdg_toplevel_view->base;
	struct wlr_xdg_popup *wlr_popup = data;
	xdg_popup_create(view, wlr_popup);
}
static void
LABWC_src_xdg_c_set_fullscreen_from_request(struct view *view,
		struct wlr_xdg_toplevel_requested *requested)
{
	if (!view->fullscreen && requested->fullscreen
			&& requested->fullscreen_output) {
		view_set_output(view, output_from_wlr_output(requested->fullscreen_output));
	}
	view_set_fullscreen(view, requested->fullscreen);
}
static void
LABWC_src_xdg_c_set_initial_position(struct view *view)
{
	if (!view_is_floating(view)) {
		return;
	}
	view_constrain_size_to_that_of_usable_area(view);
	if (server.input_mode == LAB_INPUT_STATE_MOVE
			&& view == server.grabbed_view) {
		interactive_anchor_to_cursor(&view->pending);
	} else {
		struct view *parent = LABWC_src_xdg_c_xdg_toplevel_view_get_parent(view);
		if (parent) {
			view_compute_centered_position(view, &parent->pending,
				view->pending.width, view->pending.height,
				&view->pending.x, &view->pending.y);
		} else {
			int cx, cy;
			struct wlr_box origin = view->pending;
			struct wlr_box *cached = NULL;
			if (view->app_id && jtlabwc_client_pos_load(view->app_id, &cx, &cy)) {
				origin.x = cx;
				origin.y = cy;
				cached = &origin;
			}
			view_compute_cascaded_position(view, &view->pending, cached);
		}
	}
	view_save_last_placement(view);
}
static void
LABWC_src_xdg_c_disable_fullscreen_bg(struct view *view)
{
	struct xdg_toplevel_view *xdg_view = LABWC_src_xdg_c_xdg_toplevel_view_from_view(view);
	if (xdg_view->fullscreen_bg) {
		wlr_scene_node_set_enabled(&xdg_view->fullscreen_bg->node, false);
	}
}
static void
LABWC_src_xdg_c_center_fullscreen_if_needed(struct view *view)
{
	if (!view->fullscreen || !output_is_usable(view->output)) {
		LABWC_src_xdg_c_disable_fullscreen_bg(view);
		return;
	}
	struct wlr_box output_box = {0};
	wlr_output_layout_get_box(server.output_layout,
		view->output->wlr_output, &output_box);
	box_center(view->current.width, view->current.height, &output_box,
		&output_box, &view->current.x, &view->current.y);
	view->pending.x = view->current.x;
	view->pending.y = view->current.y;
	if (view->current.width >= output_box.width
			&& view->current.width >= output_box.height) {
		LABWC_src_xdg_c_disable_fullscreen_bg(view);
		return;
	}
	struct xdg_toplevel_view *xdg_view = LABWC_src_xdg_c_xdg_toplevel_view_from_view(view);
	if (!xdg_view->fullscreen_bg) {
		const float black[4] = {0, 0, 0, 1};
		xdg_view->fullscreen_bg =
			lab_wlr_scene_rect_create(view->scene_tree, 0, 0, black);
		wlr_scene_node_lower_to_bottom(&xdg_view->fullscreen_bg->node);
	}
	wlr_scene_node_set_position(&xdg_view->fullscreen_bg->node,
		output_box.x - view->current.x, output_box.y - view->current.y);
	wlr_scene_rect_set_size(xdg_view->fullscreen_bg,
		output_box.width, output_box.height);
	wlr_scene_node_set_enabled(&xdg_view->fullscreen_bg->node, true);
}
static void LABWC_src_xdg_c_set_pending_configure_serial(struct view *view, uint32_t serial);
static void
LABWC_src_xdg_c_handle_commit(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, commit);
	struct wlr_xdg_surface *xdg_surface = xdg_surface_from_view(view);
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	assert(view->surface);
	if (xdg_surface->initial_commit) {
		uint32_t serial =
			wlr_xdg_surface_schedule_configure(xdg_surface);
		if (serial > 0) {
			LABWC_src_xdg_c_set_pending_configure_serial(view, serial);
		}
		uint32_t wm_caps = WLR_XDG_TOPLEVEL_WM_CAPABILITIES_WINDOW_MENU
			| WLR_XDG_TOPLEVEL_WM_CAPABILITIES_MAXIMIZE
			| WLR_XDG_TOPLEVEL_WM_CAPABILITIES_FULLSCREEN
			| WLR_XDG_TOPLEVEL_WM_CAPABILITIES_MINIMIZE;
		wlr_xdg_toplevel_set_wm_capabilities(toplevel, wm_caps);
		struct view *parent = LABWC_src_xdg_c_xdg_toplevel_view_get_parent(view);
		if (parent && output_is_usable(parent->output)) {
			view_set_output(view, parent->output);
		} else {
			view_set_output(view, output_nearest_to_cursor());
		}
		if (output_is_usable(view->output)) {
			wlr_xdg_toplevel_set_bounds(toplevel,
				view->output->usable_area.width,
				view->output->usable_area.height);
		}
		if (toplevel->requested.fullscreen) {
			LABWC_src_xdg_c_set_fullscreen_from_request(view, &toplevel->requested);
		}
		if (toplevel->requested.maximized) {
			view_maximize(view, true);
		}
		return;
	}
	struct wlr_box size = xdg_surface->geometry;
	bool update_required = false;
	if (wlr_box_empty(&view->pending) && !wlr_box_empty(&size)) {
		view->pending.width = size.width;
		view->pending.height = size.height;
		LABWC_src_xdg_c_set_initial_position(view);
		update_required = true;
	}
	if (size.width != view->pending.width
			|| size.height != view->pending.height) {
		struct wlr_box extent = {
			.width = view->surface->current.width,
			.height = view->surface->current.height,
		};
		if (extent.width == view->pending.width
				&& extent.height == view->pending.height) {
			size = extent;
		}
	}
	struct wlr_box *current = &view->current;
	if (current->width != size.width || current->height != size.height) {
		update_required = true;
	}
	uint32_t serial = view->pending_configure_serial;
	if (serial > 0 && serial == xdg_surface->current.configure_serial) {
		assert(view->pending_configure_timeout);
		wl_event_source_timer_update(view->pending_configure_timeout, 0);
		view->pending_configure_serial = 0;
		update_required = true;
	}
	if (update_required) {
		view_impl_apply_geometry(view, size.width, size.height);
		LABWC_src_xdg_c_center_fullscreen_if_needed(view);
		view_moved(view);
		if (!view->pending_configure_serial) {
			view->pending = view->current;
			toplevel->scheduled.width = view->current.width;
			toplevel->scheduled.height = view->current.height;
		}
	}
}
static int
LABWC_src_xdg_c_handle_configure_timeout(void *data)
{
	struct view *view = data;
	assert(view->pending_configure_serial > 0);
	assert(view->pending_configure_timeout);
	wl_event_source_remove(view->pending_configure_timeout);
	view->pending_configure_serial = 0;
	view->pending_configure_timeout = NULL;
	if (!view->mapped) {
		return 0;
	}
	bool empty_pending = wlr_box_empty(&view->pending);
	if (empty_pending || view->pending.x != view->current.x
			|| view->pending.y != view->current.y) {
		if (empty_pending) {
			view->pending.x = VIEW_FALLBACK_X;
			view->pending.y = VIEW_FALLBACK_Y;
			if (output_is_usable(view->output)) {
				struct wlr_box box =
					output_usable_area_in_layout_coords(view->output);
				view->pending.x += box.x;
				view->pending.y += box.y;
			}
		}
		view->current.x = view->pending.x;
		view->current.y = view->pending.y;
	}
	LABWC_src_xdg_c_center_fullscreen_if_needed(view);
	view_moved(view);
	view->pending = view->current;
	return 0;
}
static void
LABWC_src_xdg_c_set_pending_configure_serial(struct view *view, uint32_t serial)
{
	view->pending_configure_serial = serial;
	if (!view->pending_configure_timeout) {
		view->pending_configure_timeout =
			wl_event_loop_add_timer(server.wl_event_loop,
				LABWC_src_xdg_c_handle_configure_timeout, view);
	}
	wl_event_source_timer_update(view->pending_configure_timeout,
		CONFIGURE_TIMEOUT_MS);
}
static void
LABWC_src_xdg_c_handle_destroy(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, destroy);
	assert(view->type == LAB_XDG_SHELL_VIEW);
	struct xdg_toplevel_view *xdg_toplevel_view =
		LABWC_src_xdg_c_xdg_toplevel_view_from_view(view);
	struct wlr_xdg_popup *popup, *tmp;
	wl_list_for_each_safe(popup, tmp, &xdg_toplevel_view->xdg_surface->popups, link) {
		wlr_xdg_popup_destroy(popup);
	}
	xdg_toplevel_view->xdg_surface->data = NULL;
	xdg_toplevel_view->xdg_surface = NULL;
	wl_list_remove(&xdg_toplevel_view->set_app_id.link);
	wl_list_remove(&xdg_toplevel_view->request_show_window_menu.link);
	wl_list_remove(&xdg_toplevel_view->set_parent.link);
	wl_list_remove(&xdg_toplevel_view->new_popup.link);
	wl_list_remove(&view->commit.link);
	if (view->pending_configure_timeout) {
		wl_event_source_remove(view->pending_configure_timeout);
		view->pending_configure_timeout = NULL;
	}
	view_destroy(view);
}
static void
LABWC_src_xdg_c_handle_request_move(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, request_move);
	interactive_begin(view, LAB_INPUT_STATE_MOVE, LAB_EDGE_NONE);
}
static void
LABWC_src_xdg_c_handle_request_resize(struct wl_listener *listener, void *data)
{
	struct wlr_xdg_toplevel_resize_event *event = data;
	struct view *view = wl_container_of(listener, view, request_resize);
	interactive_begin(view, LAB_INPUT_STATE_RESIZE, event->edges);
}
static void
LABWC_src_xdg_c_handle_request_minimize(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, request_minimize);
	view_minimize(view, LABWC_src_xdg_c_xdg_toplevel_from_view(view)->requested.minimized);
}
static void
LABWC_src_xdg_c_handle_request_maximize(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, request_maximize);
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	if (!toplevel->base->initialized) {
		return;
	}
	view_maximize(view, toplevel->requested.maximized);
}
static void
LABWC_src_xdg_c_handle_request_fullscreen(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, request_fullscreen);
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	if (!toplevel->base->initialized) {
		return;
	}
	LABWC_src_xdg_c_set_fullscreen_from_request(view,
		&LABWC_src_xdg_c_xdg_toplevel_from_view(view)->requested);
}
static void
LABWC_src_xdg_c_handle_request_show_window_menu(struct wl_listener *listener, void *data)
{
	struct xdg_toplevel_view *xdg_toplevel_view = wl_container_of(
		listener, xdg_toplevel_view, request_show_window_menu);
	struct menu *menu = menu_get_by_id("client-menu");
	assert(menu);
	menu->triggered_by_view = &xdg_toplevel_view->base;
	struct wlr_cursor *cursor = server.seat.cursor;
	menu_open(menu, (int)cursor->x, (int)cursor->y);
}
static void
LABWC_src_xdg_c_handle_set_parent(struct wl_listener *listener, void *data)
{
	struct xdg_toplevel_view *xdg_toplevel_view = wl_container_of(
		listener, xdg_toplevel_view, set_parent);
	struct view *view = &xdg_toplevel_view->base;
	struct view *view_root = LABWC_src_xdg_c_xdg_toplevel_view_get_root(view);
	if (view_root == view) {
		return;
	}
	struct wlr_scene_node *node, *tmp;
	wl_list_for_each_safe(node, tmp, &view->capture.scene->tree.children, link) {
		wlr_scene_node_reparent(node, &view_root->capture.scene->tree);
	}
}
static void
LABWC_src_xdg_c_handle_set_title(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, set_title);
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	view_set_title(view, toplevel->title);
}
static void
LABWC_src_xdg_c_handle_set_app_id(struct wl_listener *listener, void *data)
{
	struct xdg_toplevel_view *xdg_toplevel_view =
		wl_container_of(listener, xdg_toplevel_view, set_app_id);
	struct view *view = &xdg_toplevel_view->base;
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	view_set_app_id(view, toplevel->app_id);
}
static void
LABWC_src_xdg_c_xdg_toplevel_view_configure(struct view *view, struct wlr_box geo)
{
	uint32_t serial = 0;
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	if (geo.width != view->pending.width
			|| geo.height != view->pending.height) {
		if (toplevel->base->initialized) {
			if (geo.width >= 0 && geo.height >= 0) {
				serial = wlr_xdg_toplevel_set_size(toplevel,
						geo.width, geo.height);
			} else {
			}
		} else {
		}
	}
	view->pending = geo;
	if (serial > 0) {
		LABWC_src_xdg_c_set_pending_configure_serial(view, serial);
	} else if (view->pending_configure_serial == 0) {
		view->current.x = geo.x;
		view->current.y = geo.y;
		LABWC_src_xdg_c_center_fullscreen_if_needed(view);
		view_moved(view);
	}
}
static void
LABWC_src_xdg_c_xdg_toplevel_view_close(struct view *view)
{
	wlr_xdg_toplevel_send_close(LABWC_src_xdg_c_xdg_toplevel_from_view(view));
}
static void
LABWC_src_xdg_c_xdg_toplevel_view_maximize(struct view *view, bool maximized)
{
	if (!LABWC_src_xdg_c_xdg_toplevel_from_view(view)->base->initialized) {
		return;
	}
	uint32_t serial = wlr_xdg_toplevel_set_maximized(
		LABWC_src_xdg_c_xdg_toplevel_from_view(view), maximized);
	if (serial > 0) {
		LABWC_src_xdg_c_set_pending_configure_serial(view, serial);
	}
}
static void
LABWC_src_xdg_c_xdg_toplevel_view_minimize(struct view *view, bool minimized)
{
}
static struct wlr_xdg_toplevel *
LABWC_src_xdg_c_top_parent_of(struct view *view)
{
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	while (toplevel->parent) {
		toplevel = toplevel->parent;
	}
	return toplevel;
}
static struct view *
LABWC_src_xdg_c_xdg_toplevel_view_get_root(struct view *view)
{
	struct wlr_xdg_toplevel *root = LABWC_src_xdg_c_top_parent_of(view);
	return (struct view *)root->base->data;
}
static void
LABWC_src_xdg_c_xdg_toplevel_view_append_children(struct view *self, struct wl_array *children)
{
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(self);
	struct view *view;
	wl_list_for_each_reverse(view, &server.views, link) {
		if (view == self) {
			continue;
		}
		if (view->type != LAB_XDG_SHELL_VIEW) {
			continue;
		}
		if (!view->mapped) {
			continue;
		}
		if (LABWC_src_xdg_c_top_parent_of(view) != toplevel) {
			continue;
		}
		struct view **child = wl_array_add(children, sizeof(*child));
		*child = view;
	}
}
static bool
LABWC_src_xdg_c_xdg_toplevel_view_is_modal_dialog(struct view *view)
{
	struct wlr_xdg_toplevel *toplevel = LABWC_src_xdg_c_xdg_toplevel_from_view(view);
	struct wlr_xdg_dialog_v1 *dialog =
		wlr_xdg_dialog_v1_try_from_wlr_xdg_toplevel(toplevel);
	if (!dialog) {
		return false;
	}
	return dialog->modal;
}
static void
LABWC_src_xdg_c_xdg_toplevel_view_set_activated(struct view *view, bool activated)
{
	if (!LABWC_src_xdg_c_xdg_toplevel_from_view(view)->base->initialized) {
		return;
	}
	uint32_t serial = wlr_xdg_toplevel_set_activated(
		LABWC_src_xdg_c_xdg_toplevel_from_view(view), activated);
	if (serial > 0) {
		LABWC_src_xdg_c_set_pending_configure_serial(view, serial);
	}
}
static void
LABWC_src_xdg_c_xdg_toplevel_view_set_fullscreen(struct view *view, bool fullscreen)
{
	if (!LABWC_src_xdg_c_xdg_toplevel_from_view(view)->base->initialized) {
		return;
	}
	uint32_t serial = wlr_xdg_toplevel_set_fullscreen(
		LABWC_src_xdg_c_xdg_toplevel_from_view(view), fullscreen);
	if (serial > 0) {
		LABWC_src_xdg_c_set_pending_configure_serial(view, serial);
	}
	if (!fullscreen) {
		LABWC_src_xdg_c_disable_fullscreen_bg(view);
	}
}
static void
LABWC_src_xdg_c_xdg_toplevel_view_notify_tiled(struct view *view)
{
	if (!LABWC_src_xdg_c_xdg_toplevel_from_view(view)->base->initialized) {
		return;
	}
	enum lab_edge edge = LAB_EDGE_NONE;
	switch (view->tiled) {
	case LAB_EDGE_LEFT:
		edge = LAB_EDGES_EXCEPT_RIGHT;
		break;
	case LAB_EDGE_RIGHT:
		edge = LAB_EDGES_EXCEPT_LEFT;
		break;
	case LAB_EDGE_TOP:
		edge = LAB_EDGES_EXCEPT_BOTTOM;
		break;
	case LAB_EDGE_BOTTOM:
		edge = LAB_EDGES_EXCEPT_TOP;
		break;
	case LAB_EDGES_TOP_LEFT:
	case LAB_EDGES_TOP_RIGHT:
	case LAB_EDGES_BOTTOM_LEFT:
	case LAB_EDGES_BOTTOM_RIGHT:
		edge = view->tiled;
		break;
	default:
		edge = LAB_EDGE_NONE;
	}
	uint32_t serial =
		wlr_xdg_toplevel_set_tiled(LABWC_src_xdg_c_xdg_toplevel_from_view(view), edge);
	if (serial > 0) {
		LABWC_src_xdg_c_set_pending_configure_serial(view, serial);
	}
}
static void
LABWC_src_xdg_c_handle_map(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, mappable.map);
	if (view->mapped) {
		return;
	}
	view->mapped = true;
	if (!view->been_mapped) {
		if (view_wants_decorations(view)) {
			view_set_ssd_mode(view, LAB_SSD_MODE_FULL);
		} else {
			view_set_ssd_mode(view, LAB_SSD_MODE_NONE);
		}
		if (wlr_box_empty(&view->pending)) {
			struct wlr_xdg_surface *xdg_surface =
				xdg_surface_from_view(view);
			view->pending.width = xdg_surface->geometry.width;
			view->pending.height = xdg_surface->geometry.height;
			LABWC_src_xdg_c_set_initial_position(view);
		}
		view->current.x = view->pending.x;
		view->current.y = view->pending.y;
		view_moved(view);
	}
	view_impl_map(view);
	view->been_mapped = true;
}
static void
LABWC_src_xdg_c_handle_unmap(struct wl_listener *listener, void *data)
{
	struct view *view = wl_container_of(listener, view, mappable.unmap);
	if (view->mapped) {
		view->mapped = false;
		view_impl_unmap(view);
	}
}
static pid_t
LABWC_src_xdg_c_xdg_view_get_pid(struct view *view)
{
	assert(view);
	pid_t pid = -1;
	if (view->surface && view->surface->resource
			&& view->surface->resource->client) {
		struct wl_client *client = view->surface->resource->client;
		wl_client_get_credentials(client, &pid, NULL, NULL);
	}
	return pid;
}
static const struct view_impl LABWC_src_xdg_c_xdg_toplevel_view_impl = {
	.configure = LABWC_src_xdg_c_xdg_toplevel_view_configure,
	.close = LABWC_src_xdg_c_xdg_toplevel_view_close,
	.set_activated = LABWC_src_xdg_c_xdg_toplevel_view_set_activated,
	.set_fullscreen = LABWC_src_xdg_c_xdg_toplevel_view_set_fullscreen,
	.notify_tiled = LABWC_src_xdg_c_xdg_toplevel_view_notify_tiled,
	.maximize = LABWC_src_xdg_c_xdg_toplevel_view_maximize,
	.minimize = LABWC_src_xdg_c_xdg_toplevel_view_minimize,
	.get_parent = LABWC_src_xdg_c_xdg_toplevel_view_get_parent,
	.get_root = LABWC_src_xdg_c_xdg_toplevel_view_get_root,
	.append_children = LABWC_src_xdg_c_xdg_toplevel_view_append_children,
	.is_modal_dialog = LABWC_src_xdg_c_xdg_toplevel_view_is_modal_dialog,
	.get_size_hints = LABWC_src_xdg_c_xdg_toplevel_view_get_size_hints,
	.get_pid = LABWC_src_xdg_c_xdg_view_get_pid,
};
struct LABWC_src_xdg_c_token_data {
	bool had_valid_surface;
	bool had_valid_seat;
	struct wl_listener destroy;
};
static void
LABWC_src_xdg_c_handle_xdg_activation_token_destroy(struct wl_listener *listener, void *data)
{
	struct LABWC_src_xdg_c_token_data *token_data = wl_container_of(listener, token_data, destroy);
	wl_list_remove(&token_data->destroy.link);
	free(token_data);
}
static void
LABWC_src_xdg_c_handle_xdg_activation_new_token(struct wl_listener *listener, void *data)
{
	struct wlr_xdg_activation_token_v1 *token = data;
	struct LABWC_src_xdg_c_token_data *token_data = znew(*token_data);
	token_data->had_valid_surface = !!token->surface;
	token_data->had_valid_seat = !!token->seat;
	token->data = token_data;
	token_data->destroy.notify = LABWC_src_xdg_c_handle_xdg_activation_token_destroy;
	wl_signal_add(&token->events.destroy, &token_data->destroy);
}
static void
LABWC_src_xdg_c_handle_xdg_activation_request(struct wl_listener *listener, void *data)
{
	const struct wlr_xdg_activation_v1_request_activate_event *event = data;
	struct LABWC_src_xdg_c_token_data *token_data = event->token->data;
	assert(token_data);
	struct wlr_xdg_surface *xdg_surface =
		wlr_xdg_surface_try_from_wlr_surface(event->surface);
	if (!xdg_surface) {
		return;
	}
	struct view *view = xdg_surface->data;
	if (!view) {
		return;
	}
	if (!token_data->had_valid_seat) {
		return;
	}
	desktop_focus_view(view,   true);
}
static void
LABWC_src_xdg_c_handle_new_xdg_toplevel(struct wl_listener *listener, void *data)
{
	struct wlr_xdg_toplevel *xdg_toplevel = data;
	struct wlr_xdg_surface *xdg_surface = xdg_toplevel->base;
	assert(xdg_surface->role == WLR_XDG_SURFACE_ROLE_TOPLEVEL);
	struct xdg_toplevel_view *xdg_toplevel_view = znew(*xdg_toplevel_view);
	struct view *view = &xdg_toplevel_view->base;
	view->type = LAB_XDG_SHELL_VIEW;
	view->impl = &LABWC_src_xdg_c_xdg_toplevel_view_impl;
	view_init(view);
	xdg_toplevel_view->xdg_surface = xdg_surface;
	view_set_output(view, output_nearest_to_cursor());
	view->workspace = server.workspaces.current;
	view->scene_tree = lab_wlr_scene_tree_create(
		view->workspace->view_trees[VIEW_LAYER_NORMAL]);
	wlr_scene_node_set_enabled(&view->scene_tree->node, false);
	struct wlr_scene_tree *tree = wlr_scene_xdg_surface_create(
		view->scene_tree, xdg_surface);
	die_if_null(tree);
	view->content_tree = tree;
	node_descriptor_create(&view->scene_tree->node,
		LAB_NODE_VIEW, view,   NULL);
	view->ssd_preference = LAB_SSD_PREF_CLIENT;
	xdg_surface->data = view;
	kde_server_decoration_set_view(view, xdg_surface->surface);
	view->surface = xdg_surface->surface;
	view->surface->data = tree;
	mappable_connect(&view->mappable, xdg_surface->surface,
		LABWC_src_xdg_c_handle_map, LABWC_src_xdg_c_handle_unmap);
	struct view *root_view = LABWC_src_xdg_c_xdg_toplevel_view_get_root(view);
	wlr_scene_xdg_surface_create(&root_view->capture.scene->tree, xdg_surface);
	struct wlr_xdg_toplevel *toplevel = xdg_surface->toplevel;
	CONNECT_SIGNAL(toplevel, view, destroy);
	CONNECT_SIGNAL(toplevel, view, request_move);
	CONNECT_SIGNAL(toplevel, view, request_resize);
	CONNECT_SIGNAL(toplevel, view, request_minimize);
	CONNECT_SIGNAL(toplevel, view, request_maximize);
	CONNECT_SIGNAL(toplevel, view, request_fullscreen);
	CONNECT_SIGNAL(toplevel, view, set_title);
	CONNECT_SIGNAL(view->surface, view, commit);
	CONNECT_SIGNAL(toplevel, xdg_toplevel_view, set_app_id);
	CONNECT_SIGNAL(toplevel, xdg_toplevel_view, request_show_window_menu);
	CONNECT_SIGNAL(toplevel, xdg_toplevel_view, set_parent);
	CONNECT_SIGNAL(xdg_surface, xdg_toplevel_view, new_popup);
	wl_list_insert(&server.views, &view->link);
	view->creation_id = server.next_view_creation_id++;
}
void
xdg_shell_init(void)
{
	server.xdg_shell = wlr_xdg_shell_create(server.wl_display,
		LAB_XDG_SHELL_VERSION);
	if (!server.xdg_shell) {
		exit(EXIT_FAILURE);
	}
	server.new_xdg_toplevel.notify = LABWC_src_xdg_c_handle_new_xdg_toplevel;
	wl_signal_add(&server.xdg_shell->events.new_toplevel, &server.new_xdg_toplevel);
	server.xdg_activation = wlr_xdg_activation_v1_create(server.wl_display);
	if (!server.xdg_activation) {
		exit(EXIT_FAILURE);
	}
	server.xdg_activation_request.notify = LABWC_src_xdg_c_handle_xdg_activation_request;
	wl_signal_add(&server.xdg_activation->events.request_activate,
		&server.xdg_activation_request);
	server.xdg_activation_new_token.notify = LABWC_src_xdg_c_handle_xdg_activation_new_token;
	wl_signal_add(&server.xdg_activation->events.new_token,
		&server.xdg_activation_new_token);
	wlr_xdg_wm_dialog_v1_create(server.wl_display, 1);
}
void
xdg_shell_finish(void)
{
	wl_list_remove(&server.new_xdg_toplevel.link);
	wl_list_remove(&server.xdg_activation_request.link);
	wl_list_remove(&server.xdg_activation_new_token.link);
}
#undef handle_commit
#undef handle_destroy
#undef handle_new_popup
#undef handle_request_fullscreen
#undef handle_request_maximize
#undef handle_request_minimize
#undef handle_request_move
#undef handle_request_resize
#undef handle_request_show_window_menu
#undef handle_set_app_id
#undef handle_set_parent
#undef handle_set_title
#undef CONFIGURE_TIMEOUT_MS
#undef LAB_XDG_SHELL_VERSION
#define handle_activated LABWC_src_foreign_toplevel_wlr_foreign_c_handle_activated
#define handle_fullscreened LABWC_src_foreign_toplevel_wlr_foreign_c_handle_fullscreened
#define handle_maximized LABWC_src_foreign_toplevel_wlr_foreign_c_handle_maximized
#define handle_minimized LABWC_src_foreign_toplevel_wlr_foreign_c_handle_minimized
#define handle_new_app_id LABWC_src_foreign_toplevel_wlr_foreign_c_handle_new_app_id
#define handle_new_outputs LABWC_src_foreign_toplevel_wlr_foreign_c_handle_new_outputs
#define handle_new_title LABWC_src_foreign_toplevel_wlr_foreign_c_handle_new_title
#define handle_request_activate LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_activate
#define handle_request_close LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_close
#define handle_request_fullscreen LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_fullscreen
#define handle_request_maximize LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_maximize
#define handle_request_minimize LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_minimize
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_minimize(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on.request_minimize);
	struct wlr_foreign_toplevel_handle_v1_minimized_event *event = data;
	view_minimize(wlr_toplevel->view, event->minimized);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_maximize(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on.request_maximize);
	struct wlr_foreign_toplevel_handle_v1_maximized_event *event = data;
	view_maximize(wlr_toplevel->view, event->maximized);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_fullscreen(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on.request_fullscreen);
	struct wlr_foreign_toplevel_handle_v1_fullscreen_event *event = data;
	view_set_fullscreen(wlr_toplevel->view, event->fullscreen);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_activate(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on.request_activate);
	desktop_focus_view(wlr_toplevel->view,   true);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_request_close(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on.request_close);
	view_close(wlr_toplevel->view);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_handle_destroy(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on.handle_destroy);
	wl_list_remove(&wlr_toplevel->on.request_maximize.link);
	wl_list_remove(&wlr_toplevel->on.request_minimize.link);
	wl_list_remove(&wlr_toplevel->on.request_fullscreen.link);
	wl_list_remove(&wlr_toplevel->on.request_activate.link);
	wl_list_remove(&wlr_toplevel->on.request_close.link);
	wl_list_remove(&wlr_toplevel->on.handle_destroy.link);
	wl_list_remove(&wlr_toplevel->on_view.new_app_id.link);
	wl_list_remove(&wlr_toplevel->on_view.new_title.link);
	wl_list_remove(&wlr_toplevel->on_view.new_outputs.link);
	wl_list_remove(&wlr_toplevel->on_view.maximized.link);
	wl_list_remove(&wlr_toplevel->on_view.minimized.link);
	wl_list_remove(&wlr_toplevel->on_view.fullscreened.link);
	wl_list_remove(&wlr_toplevel->on_view.activated.link);
	wlr_toplevel->handle = NULL;
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_new_app_id(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on_view.new_app_id);
	assert(wlr_toplevel->handle);
	wlr_foreign_toplevel_handle_v1_set_app_id(wlr_toplevel->handle,
		wlr_toplevel->view->app_id);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_new_title(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on_view.new_title);
	assert(wlr_toplevel->handle);
	wlr_foreign_toplevel_handle_v1_set_title(wlr_toplevel->handle,
		wlr_toplevel->view->title);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_new_outputs(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on_view.new_outputs);
	assert(wlr_toplevel->handle);
	struct output *output;
	wl_list_for_each(output, &server.outputs, link) {
		if (view_on_output(wlr_toplevel->view, output)) {
			wlr_foreign_toplevel_handle_v1_output_enter(
				wlr_toplevel->handle, output->wlr_output);
		} else {
			wlr_foreign_toplevel_handle_v1_output_leave(
				wlr_toplevel->handle, output->wlr_output);
		}
	}
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_maximized(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on_view.maximized);
	assert(wlr_toplevel->handle);
	wlr_foreign_toplevel_handle_v1_set_maximized(wlr_toplevel->handle,
		wlr_toplevel->view->maximized);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_minimized(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on_view.minimized);
	assert(wlr_toplevel->handle);
	wlr_foreign_toplevel_handle_v1_set_minimized(wlr_toplevel->handle,
		wlr_toplevel->view->minimized);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_fullscreened(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on_view.fullscreened);
	assert(wlr_toplevel->handle);
	wlr_foreign_toplevel_handle_v1_set_fullscreen(wlr_toplevel->handle,
		wlr_toplevel->view->fullscreen);
}
static void
LABWC_src_foreign_toplevel_wlr_foreign_c_handle_activated(struct wl_listener *listener, void *data)
{
	struct wlr_foreign_toplevel *wlr_toplevel =
		wl_container_of(listener, wlr_toplevel, on_view.activated);
	assert(wlr_toplevel->handle);
	bool *activated = data;
	wlr_foreign_toplevel_handle_v1_set_activated(wlr_toplevel->handle,
		*activated);
}
void
wlr_foreign_toplevel_init(struct wlr_foreign_toplevel *wlr_toplevel,
		struct view *view)
{
	assert(server.foreign_toplevel_manager);
	wlr_toplevel->view = view;
	wlr_toplevel->handle = wlr_foreign_toplevel_handle_v1_create(
		server.foreign_toplevel_manager);
	if (!wlr_toplevel->handle) {
		return;
	}
	wlr_foreign_toplevel_handle_v1_set_pid(wlr_toplevel->handle,
		view->impl->get_pid ? (int32_t)view->impl->get_pid(view) : -1);
	LABWC_src_foreign_toplevel_wlr_foreign_c_handle_new_app_id(&wlr_toplevel->on_view.new_app_id, NULL);
	LABWC_src_foreign_toplevel_wlr_foreign_c_handle_new_title(&wlr_toplevel->on_view.new_title, NULL);
	LABWC_src_foreign_toplevel_wlr_foreign_c_handle_new_outputs(&wlr_toplevel->on_view.new_outputs, NULL);
	LABWC_src_foreign_toplevel_wlr_foreign_c_handle_maximized(&wlr_toplevel->on_view.maximized, NULL);
	LABWC_src_foreign_toplevel_wlr_foreign_c_handle_minimized(&wlr_toplevel->on_view.minimized, NULL);
	LABWC_src_foreign_toplevel_wlr_foreign_c_handle_fullscreened(&wlr_toplevel->on_view.fullscreened, NULL);
	LABWC_src_foreign_toplevel_wlr_foreign_c_handle_activated(&wlr_toplevel->on_view.activated,
		&(bool){view == server.active_view});
	CONNECT_SIGNAL(wlr_toplevel->handle, &wlr_toplevel->on, request_maximize);
	CONNECT_SIGNAL(wlr_toplevel->handle, &wlr_toplevel->on, request_minimize);
	CONNECT_SIGNAL(wlr_toplevel->handle, &wlr_toplevel->on, request_fullscreen);
	CONNECT_SIGNAL(wlr_toplevel->handle, &wlr_toplevel->on, request_activate);
	CONNECT_SIGNAL(wlr_toplevel->handle, &wlr_toplevel->on, request_close);
	wlr_toplevel->on.handle_destroy.notify = LABWC_src_foreign_toplevel_wlr_foreign_c_handle_handle_destroy;
	wl_signal_add(&wlr_toplevel->handle->events.destroy, &wlr_toplevel->on.handle_destroy);
	CONNECT_SIGNAL(view, &wlr_toplevel->on_view, new_app_id);
	CONNECT_SIGNAL(view, &wlr_toplevel->on_view, new_title);
	CONNECT_SIGNAL(view, &wlr_toplevel->on_view, new_outputs);
	CONNECT_SIGNAL(view, &wlr_toplevel->on_view, maximized);
	CONNECT_SIGNAL(view, &wlr_toplevel->on_view, minimized);
	CONNECT_SIGNAL(view, &wlr_toplevel->on_view, fullscreened);
	CONNECT_SIGNAL(view, &wlr_toplevel->on_view, activated);
}
void
wlr_foreign_toplevel_set_parent(struct wlr_foreign_toplevel *wlr_toplevel,
		struct wlr_foreign_toplevel *parent)
{
	if (!wlr_toplevel->handle) {
		return;
	}
	wlr_foreign_toplevel_handle_v1_set_parent(wlr_toplevel->handle,
		parent ? parent->handle : NULL);
}
void
wlr_foreign_toplevel_finish(struct wlr_foreign_toplevel *wlr_toplevel)
{
	if (!wlr_toplevel->handle) {
		return;
	}
	wlr_foreign_toplevel_handle_v1_destroy(wlr_toplevel->handle);
	assert(!wlr_toplevel->handle);
}
#undef handle_activated
#undef handle_fullscreened
#undef handle_maximized
#undef handle_minimized
#undef handle_new_app_id
#undef handle_new_outputs
#undef handle_new_title
#undef handle_request_activate
#undef handle_request_close
#undef handle_request_fullscreen
#undef handle_request_maximize
#undef handle_request_minimize
struct foreign_toplevel {
	struct wlr_foreign_toplevel wlr_toplevel;
	struct ext_foreign_toplevel ext_toplevel;
};
struct foreign_toplevel *
foreign_toplevel_create(struct view *view)
{
	assert(view);
	struct foreign_toplevel *toplevel = znew(*toplevel);
	wlr_foreign_toplevel_init(&toplevel->wlr_toplevel, view);
	ext_foreign_toplevel_init(&toplevel->ext_toplevel, view);
	/* Share the ext handle's unique per-window identifier with the
	 * foreign-toplevel handle: pid and title cannot tell apart several
	 * windows of one process (e.g. foot terminals). */
	if (toplevel->wlr_toplevel.handle && toplevel->ext_toplevel.handle) {
		wlr_foreign_toplevel_handle_v1_set_identifier(
			toplevel->wlr_toplevel.handle,
			toplevel->ext_toplevel.handle->identifier);
	}
	return toplevel;
}
void
foreign_toplevel_set_parent(struct foreign_toplevel *toplevel, struct foreign_toplevel *parent)
{
	assert(toplevel);
	wlr_foreign_toplevel_set_parent(&toplevel->wlr_toplevel,
		parent ? &parent->wlr_toplevel : NULL);
}
void
foreign_toplevel_destroy(struct foreign_toplevel *toplevel)
{
	assert(toplevel);
	wlr_foreign_toplevel_finish(&toplevel->wlr_toplevel);
	ext_foreign_toplevel_finish(&toplevel->ext_toplevel);
	free(toplevel);
}
#define handle_new_app_id LABWC_src_foreign_toplevel_ext_foreign_c_handle_new_app_id
#define handle_new_title LABWC_src_foreign_toplevel_ext_foreign_c_handle_new_title
static void
LABWC_src_foreign_toplevel_ext_foreign_c_handle_handle_destroy(struct wl_listener *listener, void *data)
{
	struct ext_foreign_toplevel *ext_toplevel =
		wl_container_of(listener, ext_toplevel, on.handle_destroy);
	wl_list_remove(&ext_toplevel->on.handle_destroy.link);
	wl_list_remove(&ext_toplevel->on_view.new_app_id.link);
	wl_list_remove(&ext_toplevel->on_view.new_title.link);
	ext_toplevel->handle = NULL;
}
static void
ext_foreign_toplevel_update_state(struct ext_foreign_toplevel *ext_toplevel)
{
	assert(ext_toplevel->handle);
	struct wlr_ext_foreign_toplevel_handle_v1_state state = {
		.title = ext_toplevel->view->title,
		.app_id = ext_toplevel->view->app_id,
		.pid = ext_toplevel->view->impl->get_pid
			? (int32_t)ext_toplevel->view->impl->get_pid(ext_toplevel->view) : -1,
	};
	wlr_ext_foreign_toplevel_handle_v1_update_state(ext_toplevel->handle,
		&state);
}
static void
LABWC_src_foreign_toplevel_ext_foreign_c_handle_new_app_id(struct wl_listener *listener, void *data)
{
	struct ext_foreign_toplevel *ext_toplevel =
		wl_container_of(listener, ext_toplevel, on_view.new_app_id);
	ext_foreign_toplevel_update_state(ext_toplevel);
}
static void
LABWC_src_foreign_toplevel_ext_foreign_c_handle_new_title(struct wl_listener *listener, void *data)
{
	struct ext_foreign_toplevel *ext_toplevel =
		wl_container_of(listener, ext_toplevel, on_view.new_title);
	ext_foreign_toplevel_update_state(ext_toplevel);
}
void
ext_foreign_toplevel_init(struct ext_foreign_toplevel *ext_toplevel,
		struct view *view)
{
	assert(server.foreign_toplevel_list);
	ext_toplevel->view = view;
	struct wlr_ext_foreign_toplevel_handle_v1_state state = {
		.title = view->title,
		.app_id = view->app_id,
		.pid = view->impl->get_pid ? (int32_t)view->impl->get_pid(view) : -1,
	};
	ext_toplevel->handle = wlr_ext_foreign_toplevel_handle_v1_create(
		server.foreign_toplevel_list, &state);
	if (!ext_toplevel->handle) {
		return;
	}
	ext_toplevel->handle->data = view;
	ext_toplevel->on.handle_destroy.notify = LABWC_src_foreign_toplevel_ext_foreign_c_handle_handle_destroy;
	wl_signal_add(&ext_toplevel->handle->events.destroy, &ext_toplevel->on.handle_destroy);
	CONNECT_SIGNAL(view, &ext_toplevel->on_view, new_app_id);
	CONNECT_SIGNAL(view, &ext_toplevel->on_view, new_title);
}
void
ext_foreign_toplevel_finish(struct ext_foreign_toplevel *ext_toplevel)
{
	if (!ext_toplevel->handle) {
		return;
	}
	wlr_ext_foreign_toplevel_handle_v1_destroy(ext_toplevel->handle);
	assert(!ext_toplevel->handle);
}
#undef handle_new_app_id
#undef handle_new_title
void
box_center(int width, int height, const struct wlr_box *ref,
		const struct wlr_box *bound, int *x, int *y)
{
	*x = ref->x + (ref->width - width) / 2;
	*y = ref->y + (ref->height - height) / 2;
	if (*x < bound->x) {
		*x = bound->x;
	} else if (*x + width > bound->x + bound->width) {
		*x = bound->x + bound->width - width;
	}
	if (*y < bound->y) {
		*y = bound->y;
	} else if (*y + height > bound->y + bound->height) {
		*y = bound->y + bound->height - height;
	}
}
struct wlr_box
box_fit_within(int width, int height, struct wlr_box *bound)
{
	struct wlr_box box;
	if (width <= bound->width && height <= bound->height) {
		box.width = width;
		box.height = height;
	} else if (width * bound->height > height * bound->width) {
		box.width = bound->width;
		box.height = (height * bound->width + (width / 2)) / width;
	} else {
		box.width = (width * bound->height + (height / 2)) / height;
		box.height = bound->height;
	}
	box.x = bound->x + (bound->width - box.width) / 2;
	box.y = bound->y + (bound->height - box.height) / 2;
	return box;
}
static struct menuitem *LABWC_src_menu_menu_c_selected_item;
static bool
LABWC_src_menu_menu_c_is_unique_id(const char *id)
{
	struct menu *menu;
	wl_list_for_each(menu, &server.menus, link) {
		if (!strcmp(menu->id, id)) {
			return false;
		}
	}
	return true;
}
static struct menu *
LABWC_src_menu_menu_c_menu_create(struct menu *parent, const char *id,
		const char *label)
{
	if (!LABWC_src_menu_menu_c_is_unique_id(id)) {
	}
	struct menu *menu = znew(*menu);
	wl_list_append(&server.menus, &menu->link);
	wl_list_init(&menu->menuitems);
	menu->id = xstrdup(id);
	menu->label = xstrdup(label ? label : id);
	menu->parent = parent;
	return menu;
}
struct menu *
menu_get_by_id(const char *id)
{
	if (!id) {
		return NULL;
	}
	struct menu *menu;
	wl_list_for_each(menu, &server.menus, link) {
		if (!strcmp(menu->id, id)) {
			return menu;
		}
	}
	return NULL;
}
static void
LABWC_src_menu_menu_c_validate_menu(struct menu *menu)
{
	struct menuitem *item;
	struct action *action, *action_tmp;
	wl_list_for_each(item, &menu->menuitems, link) {
		wl_list_for_each_safe(action, action_tmp, &item->actions, link) {
			bool is_show_menu = action_is_show_menu(action);
			if (!action_is_valid(action) || is_show_menu) {
				if (is_show_menu) {
				}
				wl_list_remove(&action->link);
				action_free(action);
			}
		}
	}
}
static void
LABWC_src_menu_menu_c_validate(void)
{
	struct menu *menu;
	wl_list_for_each(menu, &server.menus, link) {
		LABWC_src_menu_menu_c_validate_menu(menu);
	}
}
static uint32_t
LABWC_src_menu_menu_c_read_unicode_char_lowercase(const char *first_byte, size_t *bytes_read)
{
	assert(bytes_read);
	if (string_null_or_empty(first_byte)) {
		*bytes_read = 0;
		return 0;
	}
	gunichar codepoint = g_utf8_get_char_validated(first_byte, -1);
	bool partial_read = (codepoint == (gunichar)-2);
	bool failed_read = (codepoint == (gunichar)-1);
	if (partial_read || failed_read) {
		*bytes_read = 1;
		return (uint32_t)(unsigned char)first_byte[0];
	}
	*bytes_read = (size_t)(g_utf8_next_char(first_byte) - first_byte);
	return (uint32_t)g_unichar_tolower(codepoint);
}
static void
LABWC_src_menu_menu_c_item_parse_accelerator(struct menuitem *item, const char *text)
{
	const char *accel_ptr = NULL;
	const char *underscore = strchr(text, '_');
	while (underscore) {
		if (underscore[1] == '_') {
			underscore = strchr(underscore + 2, '_');
		} else if (underscore[1] != '\0') {
			accel_ptr = underscore + 1;
			break;
		} else {
			break;
		}
	}
	size_t bytes_read = 0;
	if (!accel_ptr) {
		item->text = xstrdup(text);
		item->accelerator = LABWC_src_menu_menu_c_read_unicode_char_lowercase(text, &bytes_read);
	} else {
		item->use_markup = true;
		item->accelerator = LABWC_src_menu_menu_c_read_unicode_char_lowercase(accel_ptr, &bytes_read);
		item->text = strdup_printf("%.*s<u>%.*s</u>%s",
			(int)(accel_ptr - 1 - text), text,
			(int)bytes_read, accel_ptr,
			accel_ptr + bytes_read);
	}
}
static void
LABWC_src_menu_menu_c_unescape_underscores(char *text)
{
	if (!text) {
		return;
	}
	char *src = text;
	char *dst = text;
	while (*src) {
		if (*src == '_' && *(src + 1) == '_') {
			*dst++ = '_';
			src += 2;
		} else {
			*dst++ = *src++;
		}
	}
	*dst = '\0';
}
static struct menuitem *
LABWC_src_menu_menu_c_item_create(struct menu *menu, const char *text, bool show_arrow)
{
	assert(menu);
	assert(text);
	struct menuitem *menuitem = znew(*menuitem);
	menuitem->parent = menu;
	menuitem->selectable = true;
	menuitem->type = LAB_MENU_ITEM;
	menuitem->arrow = show_arrow ? "›" : NULL;
	LABWC_src_menu_menu_c_item_parse_accelerator(menuitem, text);
	LABWC_src_menu_menu_c_unescape_underscores(menuitem->text);
	menuitem->native_width = font_width(&rc.font_menuitem, text);
	if (menuitem->arrow) {
		menuitem->native_width += 22;
	}
	wl_list_append(&menu->menuitems, &menuitem->link);
	wl_list_init(&menuitem->actions);
	return menuitem;
}
static struct wlr_scene_tree *
LABWC_src_menu_menu_c_item_create_scene_for_state(struct menuitem *item)
{
	struct menu *menu = item->parent;
	struct theme *theme = rc.theme;
	struct wlr_scene_tree *tree = lab_wlr_scene_tree_create(item->tree);
	int bg_width = menu->size.width - 2 * JTLABWC_MENU_INSET;
	float transparent[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	if (bg_width > 0) {
		lab_wlr_scene_rect_create(tree, bg_width,
			theme->menu_item_height, transparent);
	}
	return tree;
}
static void
LABWC_src_menu_menu_c_item_create_scene(struct menuitem *menuitem, int *item_y)
{
	assert(menuitem);
	assert(menuitem->type == LAB_MENU_ITEM);
	struct menu *menu = menuitem->parent;
	struct theme *theme = rc.theme;
	menuitem->tree = lab_wlr_scene_tree_create(menu->scene_tree);
	node_descriptor_create(&menuitem->tree->node, LAB_NODE_MENUITEM,
		  NULL, menuitem);
	menuitem->normal_tree =
		LABWC_src_menu_menu_c_item_create_scene_for_state(menuitem);
	menuitem->selected_tree =
		LABWC_src_menu_menu_c_item_create_scene_for_state(menuitem);
	wlr_scene_node_set_enabled(&menuitem->selected_tree->node, false);
	wlr_scene_node_set_position(&menuitem->tree->node,
		JTLABWC_MENU_INSET, *item_y);
	*item_y += theme->menu_item_height;
}
static struct menuitem *
LABWC_src_menu_menu_c_separator_create(struct menu *menu, const char *label)
{
	assert(menu);
	struct menuitem *menuitem = znew(*menuitem);
	menuitem->parent = menu;
	menuitem->selectable = false;
	menuitem->type = string_null_or_empty(label) ? LAB_MENU_SEPARATOR_LINE
		: LAB_MENU_TITLE;
	if (menuitem->type == LAB_MENU_TITLE) {
		menuitem->text = xstrdup(label);
		menuitem->native_width = font_width(&rc.font_menuheader, label);
	}
	wl_list_append(&menu->menuitems, &menuitem->link);
	wl_list_init(&menuitem->actions);
	return menuitem;
}
/* Scene scaffold shared by non-interactive items (separators, titles). */
static void
LABWC_src_menu_menu_c_create_item_scene(struct menuitem *menuitem, int *item_y,
		int bg_height)
{
	struct menu *menu = menuitem->parent;
	menuitem->tree = lab_wlr_scene_tree_create(menu->scene_tree);
	node_descriptor_create(&menuitem->tree->node, LAB_NODE_MENUITEM,
		  NULL, menuitem);
	menuitem->normal_tree = lab_wlr_scene_tree_create(menuitem->tree);
	int bg_width = menu->size.width - 2 * JTLABWC_MENU_INSET;
	float transparent[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	if (bg_width > 0) {
		lab_wlr_scene_rect_create(menuitem->normal_tree, bg_width,
			bg_height, transparent);
	}
	wlr_scene_node_set_position(&menuitem->tree->node,
		JTLABWC_MENU_INSET, *item_y);
	*item_y += bg_height;
}
static void
LABWC_src_menu_menu_c_separator_create_scene(struct menuitem *menuitem, int *item_y)
{
	assert(menuitem);
	assert(menuitem->type == LAB_MENU_SEPARATOR_LINE);
	struct theme *theme = rc.theme;
	LABWC_src_menu_menu_c_create_item_scene(menuitem, item_y,
		theme->menu_separator_line_thickness
			+ 2 * theme->menu_separator_padding_height);
}
static void
LABWC_src_menu_menu_c_title_create_scene(struct menuitem *menuitem, int *item_y)
{
	assert(menuitem);
	assert(menuitem->type == LAB_MENU_TITLE);
	LABWC_src_menu_menu_c_create_item_scene(menuitem, item_y,
		rc.theme->menu_header_height);
}
static void
jtlabwc_menu_lap_stop(struct menu *menu)
{
	if (!menu) {
		return;
	}
	struct jtlabwc_menu_border_anim *anim = &menu->border_anim;
	if (anim->running) {
		wl_list_remove(&anim->link);
		anim->running = false;
	}
	anim->elapsed_ms = 0;
	if (anim->tree) {
		wlr_scene_node_destroy(&anim->tree->node);
		anim->tree = NULL;
		anim->overlay = NULL;
	}
}

static bool
jtlabwc_menu_lap_step(struct jtlabwc_menu_border_anim *anim)
{
	if (!anim || !anim->running || !anim->tree || !anim->menu
			|| !anim->menu->scene_tree || !rc.theme) {
		return false;
	}
	anim->elapsed_ms += JTLABWC_MENU_LAP_TICK_MS;
	float progress = (float)anim->elapsed_ms / (float)JTLABWC_MENU_LAP_MS;
	if (progress >= 1.0f) {
		jtlabwc_menu_lap_stop(anim->menu);
		return false;
	}

	struct lab_data_buffer *lap = jtlabwc_menu_lap_buffer(
		anim->menu->size.width, anim->menu->size.height, progress);
	if (!lap) {
		jtlabwc_menu_lap_stop(anim->menu);
		return false;
	}
	if (!anim->overlay) {
		anim->overlay = lab_wlr_scene_buffer_create(anim->tree,
			&lap->base);
		jtlabwc_buffer_set_no_input(anim->overlay);
	} else {
		wlr_scene_buffer_set_buffer(anim->overlay, &lap->base);
	}
	wlr_buffer_drop(&lap->base);
	wlr_scene_node_raise_to_top(&anim->tree->node);
	return true;
}

static int
jtlabwc_menu_lap_tick(void *data)
{
	(void)data;
	struct jtlabwc_menu_border_anim *anim, *tmp;
	wl_list_for_each_safe(anim, tmp, &jtlabwc_menu_laps, link) {
		jtlabwc_menu_lap_step(anim);
	}
	if (wl_list_empty(&jtlabwc_menu_laps)) {
		if (jtlabwc_menu_lap_timer) {
			wl_event_source_remove(jtlabwc_menu_lap_timer);
			jtlabwc_menu_lap_timer = NULL;
		}
		return 0;
	}
	if (jtlabwc_menu_lap_timer) {
		wl_event_source_timer_update(jtlabwc_menu_lap_timer,
			JTLABWC_MENU_LAP_TICK_MS);
	}
	return 0;
}

static void
jtlabwc_menu_lap_start(struct menu *menu)
{
	if (!jtlabwc_border_anim_enabled || !menu || !menu->scene_tree
			|| !rc.theme) {
		return;
	}
	struct jtlabwc_menu_border_anim *anim = &menu->border_anim;
	jtlabwc_menu_lap_stop(menu);
	anim->menu = menu;
	anim->tree = lab_wlr_scene_tree_create(menu->scene_tree);
	wlr_scene_node_raise_to_top(&anim->tree->node);
	wl_list_insert(&jtlabwc_menu_laps, &anim->link);
	anim->running = true;
	anim->elapsed_ms = 0;
	if (!jtlabwc_menu_lap_step(anim)) {
		return;
	}
	if (!jtlabwc_menu_lap_timer && server.wl_event_loop) {
		jtlabwc_menu_lap_timer = wl_event_loop_add_timer(
			server.wl_event_loop, jtlabwc_menu_lap_tick, NULL);
	}
	if (jtlabwc_menu_lap_timer) {
		wl_event_source_timer_update(jtlabwc_menu_lap_timer,
			JTLABWC_MENU_LAP_TICK_MS);
	}
}

static void
jtlabwc_menu_lap_finish(void)
{
	struct jtlabwc_menu_border_anim *anim, *tmp;
	wl_list_for_each_safe(anim, tmp, &jtlabwc_menu_laps, link) {
		wl_list_remove(&anim->link);
		anim->running = false;
		anim->menu = NULL;
		anim->elapsed_ms = 0;
		if (anim->tree) {
			wlr_scene_node_destroy(&anim->tree->node);
			anim->tree = NULL;
		}
		anim->overlay = NULL;
	}
	if (jtlabwc_menu_lap_timer) {
		wl_event_source_remove(jtlabwc_menu_lap_timer);
		jtlabwc_menu_lap_timer = NULL;
	}
}

static void LABWC_src_menu_menu_c_item_destroy(struct menuitem *item);
static void
LABWC_src_menu_menu_c_reset_menu(struct menu *menu)
{
	struct menuitem *item, *next;
	jtlabwc_menu_lap_stop(menu);
	wl_list_for_each_safe(item, next, &menu->menuitems, link) {
		LABWC_src_menu_menu_c_item_destroy(item);
	}
	if (menu->scene_tree) {
		wlr_scene_node_destroy(&menu->scene_tree->node);
		menu->scene_tree = NULL;
		menu->display = NULL;
	}
}
static void
LABWC_src_menu_menu_c_menu_create_scene(struct menu *menu)
{
	struct menuitem *item;
	struct theme *theme = rc.theme;
	assert(!menu->scene_tree);
	menu->scene_tree = lab_wlr_scene_tree_create(server.menu_tree);
	wlr_scene_node_set_enabled(&menu->scene_tree->node, false);
	menu->size.width = 0;
	wl_list_for_each(item, &menu->menuitems, link) {
		int width = item->native_width
			+ 2 * theme->menu_items_padding_x
			+ 2 * theme->menu_border_width;
		menu->size.width = MAX(menu->size.width, width);
	}
	menu->size.width = MAX(menu->size.width, theme->menu_min_width);
	menu->size.width = MIN(menu->size.width, theme->menu_max_width);
	int item_y = JTLABWC_MENU_INSET;
	wl_list_for_each(item, &menu->menuitems, link) {
		assert(!item->tree);
		switch (item->type) {
		case LAB_MENU_ITEM:
			LABWC_src_menu_menu_c_item_create_scene(item, &item_y);
			break;
		case LAB_MENU_SEPARATOR_LINE:
			LABWC_src_menu_menu_c_separator_create_scene(item, &item_y);
			break;
		case LAB_MENU_TITLE:
			LABWC_src_menu_menu_c_title_create_scene(item, &item_y);
			break;
		}
	}
	menu->size.height = item_y + JTLABWC_MENU_INSET;
	struct lab_data_buffer *background = jtlabwc_menu_draw_buffer(menu);
	if (background) {
		menu->display = lab_wlr_scene_buffer_create(menu->scene_tree,
			&background->base);
		jtlabwc_buffer_set_no_input(menu->display);
		wlr_scene_node_lower_to_bottom(&menu->display->node);
		wlr_buffer_drop(&background->base);
	}
}
static void
LABWC_src_menu_menu_c_item_destroy(struct menuitem *item)
{
	wl_list_remove(&item->link);
	action_list_free(&item->actions);
	if (item->tree) {
		wlr_scene_node_destroy(&item->tree->node);
	}
	free(item->text);
	free(item);
}
static struct wlr_box
LABWC_src_menu_menu_c_get_item_anchor_rect(struct theme *theme, struct menuitem *item)
{
	struct menu *menu = item->parent;
	int menu_x = menu->scene_tree->node.x;
	int menu_y = menu->scene_tree->node.y;
	int overlap_x = theme->menu_overlap_x + JTLABWC_MENU_INSET;
	int overlap_y = theme->menu_overlap_y - JTLABWC_MENU_INSET;
	return (struct wlr_box) {
		.x = menu_x + overlap_x,
		.y = menu_y + item->tree->node.y + overlap_y,
		.width = menu->size.width - 2 * overlap_x,
		.height = theme->menu_item_height - 2 * overlap_y,
	};
}
static void
LABWC_src_menu_menu_c_menu_reposition(struct menu *menu, struct wlr_box anchor_rect)
{
	struct output *output = output_nearest_to(anchor_rect.x, anchor_rect.y);
	if (!output_is_usable(output)) {
		return;
	}
	struct wlr_box usable = output_usable_area_in_layout_coords(output);
	struct wlr_xdg_positioner_rules rules = {0};
	rules.size.width = menu->size.width;
	rules.size.height = menu->size.height;
	rules.anchor_rect = anchor_rect;
	if (menu->parent && menu->parent->align_left) {
		rules.anchor = XDG_POSITIONER_ANCHOR_TOP_LEFT;
		rules.gravity = XDG_POSITIONER_GRAVITY_BOTTOM_LEFT;
	} else {
		rules.anchor = XDG_POSITIONER_ANCHOR_TOP_RIGHT;
		rules.gravity = XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT;
	}
	rules.constraint_adjustment =
		XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_X
		| XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_X
		| XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_Y;
	if (!menu->parent) {
		rules.constraint_adjustment |=
			XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_Y;
	}
	struct wlr_box box;
	wlr_xdg_positioner_rules_get_geometry(&rules, &box);
	wlr_xdg_positioner_rules_unconstrain_box(&rules, &usable, &box);
	wlr_scene_node_set_position(&menu->scene_tree->node, box.x, box.y);
	menu->align_left = (box.x < anchor_rect.x);
}
static void
LABWC_src_menu_menu_c_menu_hide_submenu(const char *id)
{
	struct menu *menu, *hide_menu;
	hide_menu = menu_get_by_id(id);
	if (!hide_menu) {
		return;
	}
	wl_list_for_each(menu, &server.menus, link) {
		struct menuitem *item, *next;
		wl_list_for_each_safe(item, next, &menu->menuitems, link) {
			if (item->submenu == hide_menu) {
				LABWC_src_menu_menu_c_item_destroy(item);
			}
		}
	}
}
static struct action *
LABWC_src_menu_menu_c_item_add_action(struct menuitem *item, const char *action_name)
{
	struct action *action = action_create(action_name);
	wl_list_append(&item->actions, &action->link);
	return action;
}
static void
LABWC_src_menu_menu_c_update_client_send_to_menu(void)
{
	struct menu *menu = menu_get_by_id("client-send-to-menu");
	assert(menu);
	LABWC_src_menu_menu_c_reset_menu(menu);
	struct workspace *workspace;
	struct buf buf = BUF_INIT;
	wl_list_for_each(workspace, &server.workspaces.all, link) {
		if (workspace == server.workspaces.current) {
			buf_add_fmt(&buf, ">%s<", workspace->name);
		} else {
			buf_add(&buf, workspace->name);
		}
		struct menuitem *item = LABWC_src_menu_menu_c_item_create(menu, buf.data,   false);
		struct action *action = LABWC_src_menu_menu_c_item_add_action(item, "SendToDesktop");
		action_arg_add_str(action, "to", workspace->name);
		buf_clear(&buf);
	}
	buf_reset(&buf);
	LABWC_src_menu_menu_c_separator_create(menu, "");
	struct menuitem *item = LABWC_src_menu_menu_c_item_create(menu,
		"Always on Visible Workspace", false);
	LABWC_src_menu_menu_c_item_add_action(item, "ToggleOmnipresent");
	LABWC_src_menu_menu_c_menu_create_scene(menu);
}
static void
LABWC_src_menu_menu_c_update_client_list_combined_menu(void)
{
	struct menu *menu = menu_get_by_id("client-list-combined-menu");
	assert(menu);
	LABWC_src_menu_menu_c_reset_menu(menu);
	struct menuitem *item;
	struct workspace *workspace;
	struct view *view;
	struct buf buffer = BUF_INIT;
	wl_list_for_each(workspace, &server.workspaces.all, link) {
		buf_add_fmt(&buffer, workspace == server.workspaces.current ? ">%s<" : "%s",
				workspace->name);
		LABWC_src_menu_menu_c_separator_create(menu, buffer.data);
		buf_clear(&buffer);
		wl_list_for_each(view, &server.views, link) {
			if (view->workspace == workspace) {
				if (!view->foreign_toplevel
						|| string_null_or_empty(view->title)) {
					continue;
				}
				if (view == server.active_view) {
					buf_add(&buffer, "*");
				}
				if (view->minimized) {
					buf_add_fmt(&buffer, "(%s)", view->title);
				} else {
					buf_add(&buffer, view->title);
				}
				item = LABWC_src_menu_menu_c_item_create(menu, buffer.data,
					  false);
				item->client_list_view = view;
				LABWC_src_menu_menu_c_item_add_action(item, "Focus");
				LABWC_src_menu_menu_c_item_add_action(item, "Raise");
				buf_clear(&buffer);
			}
		}
		item = LABWC_src_menu_menu_c_item_create(menu, "Go there...",
			  false);
		struct action *action = LABWC_src_menu_menu_c_item_add_action(item, "GoToDesktop");
		action_arg_add_str(action, "to", workspace->name);
	}
	buf_reset(&buffer);
	LABWC_src_menu_menu_c_menu_create_scene(menu);
}
static void
LABWC_src_menu_menu_c_init_windowmenu(void)
{
	struct menu *menu = LABWC_src_menu_menu_c_menu_create(NULL, "client-menu", "");
	struct menuitem *item;
	item = LABWC_src_menu_menu_c_item_create(menu, "Minimize", false);
	LABWC_src_menu_menu_c_item_add_action(item, "Iconify");
	item = LABWC_src_menu_menu_c_item_create(menu, "Maximize", false);
	LABWC_src_menu_menu_c_item_add_action(item, "ToggleMaximize");
	item = LABWC_src_menu_menu_c_item_create(menu, "Fullscreen", false);
	LABWC_src_menu_menu_c_item_add_action(item, "ToggleFullscreen");
	LABWC_src_menu_menu_c_separator_create(menu, NULL);
	item = LABWC_src_menu_menu_c_item_create(menu, "Decorations", false);
	LABWC_src_menu_menu_c_item_add_action(item, "ToggleDecorations");
	item = LABWC_src_menu_menu_c_item_create(menu, "Always on Top", false);
	LABWC_src_menu_menu_c_item_add_action(item, "ToggleAlwaysOnTop");
	LABWC_src_menu_menu_c_separator_create(menu, NULL);
	item = LABWC_src_menu_menu_c_item_create(menu, "Workspace", true);
	item->submenu = menu_get_by_id("client-send-to-menu");
	LABWC_src_menu_menu_c_separator_create(menu, NULL);
	item = LABWC_src_menu_menu_c_item_create(menu, "Close", false);
	LABWC_src_menu_menu_c_item_add_action(item, "Close");
	if (wl_list_length(&rc.workspace_config.workspaces) == 1) {
		LABWC_src_menu_menu_c_menu_hide_submenu("workspaces");
	}
}
void
menu_init(void)
{
	wl_list_init(&server.menus);
	LABWC_src_menu_menu_c_menu_create(NULL, "client-list-combined-menu", "Windows");
	LABWC_src_menu_menu_c_menu_create(NULL, "client-send-to-menu", "Workspace");
	LABWC_src_menu_menu_c_init_windowmenu();
	LABWC_src_menu_menu_c_validate();
}
void
menu_on_view_destroy(struct view *view)
{
	/* If the view that opened the current menu is going away, close the
	 * menu. Otherwise a later item activation would run actions against
	 * the freed view via menu->triggered_by_view. */
	if (server.menu_current
			&& server.menu_current->triggered_by_view == view) {
		menu_close();
	}
	struct menu *menu = menu_get_by_id("client-list-combined-menu");
	if (menu) {
		struct menuitem *item;
		wl_list_for_each(item, &menu->menuitems, link) {
			if (item->client_list_view == view) {
				item->client_list_view = NULL;
				action_list_free(&item->actions);
			}
		}
	}
}
static void
LABWC_src_menu_menu_c_menu_set_selection(struct menu *menu, struct menuitem *item)
{
	if (menu->selection.item) {
		wlr_scene_node_set_enabled(
			&menu->selection.item->normal_tree->node, true);
		wlr_scene_node_set_enabled(
			&menu->selection.item->selected_tree->node, false);
	}
	if (item) {
		wlr_scene_node_set_enabled(&item->normal_tree->node, false);
		wlr_scene_node_set_enabled(&item->selected_tree->node, true);
	}
	menu->selection.item = item;
	jtlabwc_menu_redraw(menu);
}
static void
LABWC_src_menu_menu_c__close(struct menu *menu)
{
	jtlabwc_menu_lap_stop(menu);
	if (menu->scene_tree) {
		wlr_scene_node_set_enabled(&menu->scene_tree->node, false);
	}
	LABWC_src_menu_menu_c_menu_set_selection(menu, NULL);
	if (menu->selection.menu) {
		LABWC_src_menu_menu_c__close(menu->selection.menu);
		menu->selection.menu = NULL;
	}
}
static void
LABWC_src_menu_menu_c_menu_close(struct menu *menu)
{
	if (!menu) {
		return;
	}
	LABWC_src_menu_menu_c__close(menu);
}
static void
LABWC_src_menu_menu_c_open_menu(struct menu *menu, struct wlr_box anchor_rect)
{
	if (!strcmp(menu->id, "client-list-combined-menu")) {
		LABWC_src_menu_menu_c_update_client_list_combined_menu();
	} else if (!strcmp(menu->id, "client-send-to-menu")) {
		LABWC_src_menu_menu_c_update_client_send_to_menu();
	}
	if (!menu->scene_tree) {
		LABWC_src_menu_menu_c_menu_create_scene(menu);
		assert(menu->scene_tree);
	}
	LABWC_src_menu_menu_c_menu_reposition(menu, anchor_rect);
	wlr_scene_node_set_enabled(&menu->scene_tree->node, true);
	jtlabwc_menu_lap_start(menu);
}
void
menu_open(struct menu *menu, int x, int y)
{
	assert(menu);
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH) {
		return;
	}
	assert(!server.menu_current);
	struct wlr_box anchor_rect = {.x = x, .y = y};
	LABWC_src_menu_menu_c_open_menu(menu, anchor_rect);
	server.menu_current = menu;
	LABWC_src_menu_menu_c_selected_item = NULL;
	seat_focus_override_begin(&server.seat,
		LAB_INPUT_STATE_MENU, LAB_CURSOR_DEFAULT);
}
static void
LABWC_src_menu_menu_c_menu_process_item_selection(struct menuitem *item)
{
	assert(item);
	if (item == LABWC_src_menu_menu_c_selected_item) {
		return;
	}
	LABWC_src_menu_menu_c_selected_item = item;
	if (!item->selectable) {
		return;
	}
	LABWC_src_menu_menu_c_menu_set_selection(item->parent, item);
	/* Hover only changes the highlighted row.  Submenus are opened by
	 * click/Enter; moving to another row closes the current one. */
	if (item->parent->selection.menu) {
		LABWC_src_menu_menu_c_menu_close(item->parent->selection.menu);
		item->parent->selection.menu = NULL;
	}
}
static struct menu *
LABWC_src_menu_menu_c_get_selection_leaf(void)
{
	struct menu *menu = server.menu_current;
	if (!menu) {
		return NULL;
	}
	while (menu->selection.menu) {
		if (!menu->selection.menu->selection.item) {
			return menu;
		}
		menu = menu->selection.menu;
	}
	return menu;
}
void
menu_submenu_open_selected(void)
{
	struct menu *menu = LABWC_src_menu_menu_c_get_selection_leaf();
	if (!menu || !menu->selection.item || !menu->selection.item->submenu) {
		return;
	}
	struct menuitem *item = menu->selection.item;
	if (menu->selection.menu == item->submenu) {
		return;
	}
	if (menu->selection.menu) {
		LABWC_src_menu_menu_c_menu_close(menu->selection.menu);
		menu->selection.menu = NULL;
	}
	item->submenu->triggered_by_view = item->parent->triggered_by_view;
	item->submenu->parent = item->parent;
	struct wlr_box anchor_rect =
		LABWC_src_menu_menu_c_get_item_anchor_rect(rc.theme, item);
	LABWC_src_menu_menu_c_open_menu(item->submenu, anchor_rect);
	menu->selection.menu = item->submenu;
}
static void
LABWC_src_menu_menu_c_menu_item_select(bool forward)
{
	struct menu *menu = LABWC_src_menu_menu_c_get_selection_leaf();
	if (!menu) {
		return;
	}
	struct menuitem *item = NULL;
	struct menuitem *selection = menu->selection.item;
	struct wl_list *start = selection ? &selection->link : &menu->menuitems;
	struct wl_list *current = start;
	while (!item || !item->selectable) {
		current = forward ? current->next : current->prev;
		if (current == start) {
			return;
		}
		if (current == &menu->menuitems) {
			item = NULL;
			continue;
		}
		item = wl_container_of(current, item, link);
	}
	LABWC_src_menu_menu_c_menu_process_item_selection(item);
}
static bool
LABWC_src_menu_menu_c_menu_execute_item(struct menuitem *item)
{
	assert(item);
	if (item->submenu || !item->selectable) {
		return false;
	}
	LABWC_src_menu_menu_c_menu_close(server.menu_current);
	server.menu_current = NULL;
	seat_focus_override_end(&server.seat,   true);
	if (!strcmp(item->parent->id, "client-list-combined-menu")
			&& item->client_list_view) {
		actions_run(item->client_list_view, &item->actions, NULL);
	} else {
		actions_run(item->parent->triggered_by_view, &item->actions, NULL);
	}
	return true;
}
void
menu_item_select_next(void)
{
	LABWC_src_menu_menu_c_menu_item_select(  true);
}
void
menu_item_select_previous(void)
{
	LABWC_src_menu_menu_c_menu_item_select(  false);
}
bool
menu_item_select_by_accelerator(uint32_t accelerator)
{
	struct menu *menu = LABWC_src_menu_menu_c_get_selection_leaf();
	if (!menu || wl_list_empty(&menu->menuitems)) {
		return false;
	}
	bool needs_exec = false;
	bool matched = false;
	struct menuitem *selection = menu->selection.item;
	struct wl_list *start = selection ? &selection->link : &menu->menuitems;
	struct wl_list *current = start;
	struct menuitem *item = NULL;
	struct menuitem *next_selection = NULL;
	do {
		current = current->next;
		if (current == &menu->menuitems) {
			continue;
		}
		item = wl_container_of(current, item, link);
		if (item->accelerator == accelerator) {
			if (!matched) {
				next_selection = item;
				needs_exec = true;
				matched = true;
			} else {
				needs_exec = false;
				break;
			}
		}
	} while (current != start);
	if (!next_selection) {
		return false;
	}
	LABWC_src_menu_menu_c_menu_process_item_selection(next_selection);
	if (needs_exec && next_selection->submenu) {
		needs_exec = false;
		menu_submenu_enter();
	}
	return needs_exec;
}
bool
menu_call_selected_actions(void)
{
	struct menu *menu = LABWC_src_menu_menu_c_get_selection_leaf();
	if (!menu || !menu->selection.item) {
		return false;
	}
	return LABWC_src_menu_menu_c_menu_execute_item(menu->selection.item);
}
void
menu_submenu_enter(void)
{
	struct menu *menu = LABWC_src_menu_menu_c_get_selection_leaf();
	if (!menu || !menu->selection.item || !menu->selection.item->submenu) {
		return;
	}
	/* Right/Enter open the submenu first, then move focus to its first row. */
	menu_submenu_open_selected();
	if (!menu->selection.menu) {
		return;
	}
	struct wl_list *start = &menu->selection.menu->menuitems;
	struct wl_list *current = start;
	struct menuitem *item = NULL;
	while (!item || !item->selectable) {
		current = current->next;
		if (current == start) {
			return;
		}
		item = wl_container_of(current, item, link);
	}
	LABWC_src_menu_menu_c_menu_process_item_selection(item);
}
void
menu_submenu_leave(void)
{
	struct menu *menu = LABWC_src_menu_menu_c_get_selection_leaf();
	if (!menu || !menu->parent || !menu->parent->selection.item) {
		return;
	}
	LABWC_src_menu_menu_c_menu_process_item_selection(menu->parent->selection.item);
}
void
menu_process_cursor_motion(struct wlr_scene_node *node)
{
	assert(node && node->data);
	struct menuitem *item = node_menuitem_from_node(node);
	LABWC_src_menu_menu_c_menu_process_item_selection(item);
}
void
menu_close(void)
{
	assert(server.input_mode == LAB_INPUT_STATE_MENU);
	assert(server.menu_current);
	LABWC_src_menu_menu_c_menu_close(server.menu_current);
	server.menu_current = NULL;
	seat_focus_override_end(&server.seat,   true);
}
static int
LABWC_src_interactive_c_max_move_scale(double pos_cursor, double pos_old, double size_old,
		double size_new)
{
	double anchor_frac = (pos_cursor - pos_old) / size_old;
	int pos_new = (int)(pos_cursor - (size_new * anchor_frac));
	if (pos_new < pos_old) {
		pos_new = (int)pos_old;
	}
	return pos_new;
}
void
interactive_anchor_to_cursor(struct wlr_box *geo)
{
	assert(server.input_mode == LAB_INPUT_STATE_MOVE);
	if (wlr_box_empty(geo)) {
		return;
	}
	server.grab_box.x = LABWC_src_interactive_c_max_move_scale(server.grab_x, server.grab_box.x,
		server.grab_box.width, geo->width);
	server.grab_box.y = LABWC_src_interactive_c_max_move_scale(server.grab_y, server.grab_box.y,
		server.grab_box.height, geo->height);
	server.grab_box.width = geo->width;
	server.grab_box.height = geo->height;
	geo->x = (int)(server.grab_box.x
		+ (server.seat.cursor->x - server.grab_x));
	geo->y = (int)(server.grab_box.y
		+ (server.seat.cursor->y - server.grab_y));
}
void
interactive_set_grab_context(const struct cursor_context *ctx)
{
	if (!ctx->view) {
		return;
	}
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH) {
		return;
	}
	server.grabbed_view = ctx->view;
	server.grab_x = server.seat.cursor->x;
	server.grab_y = server.seat.cursor->y;
	server.grab_box = ctx->view->current;
	server.resize_edges =
		cursor_get_resize_edges(server.seat.cursor, ctx);
}
void
interactive_begin(struct view *view, enum input_mode mode, enum lab_edge edges)
{
	assert(view);
	struct seat *seat = &server.seat;
	if (server.input_mode != LAB_INPUT_STATE_PASSTHROUGH
			|| view != server.grabbed_view) {
		return;
	}
	if (view_has_strut_partial(view)) {
		return;
	}
	enum lab_cursors cursor_shape = LAB_CURSOR_DEFAULT;
	switch (mode) {
	case LAB_INPUT_STATE_MOVE:
		if (view->fullscreen) {
			return;
		}
		view_store_natural_geometry(view);
		cursor_shape = LAB_CURSOR_GRAB;
		break;
	case LAB_INPUT_STATE_RESIZE: {
		if (view->fullscreen) {
			return;
		}
		if (edges != LAB_EDGE_NONE) {
			server.resize_edges = edges;
		}
		view_set_maximized(view, false);
		view_set_untiled(view);
		cursor_shape = cursor_get_from_edge(server.resize_edges);
		break;
	}
	default:
		return;
	}
	seat_focus_override_begin(seat, mode, cursor_shape);
	if (mode == LAB_INPUT_STATE_MOVE && !view_is_floating(view)
			&& rc.unsnap_threshold <= 0) {
		struct wlr_box natural_geo = view->natural_geometry;
		interactive_anchor_to_cursor(&natural_geo);
		view_set_maximized(view, false);
		view_set_untiled(view);
		view_move_resize(view, natural_geo);
	}
}
bool
edge_from_cursor(struct seat *seat, struct output **dest_output,
		enum lab_edge *edge1, enum lab_edge *edge2)
{
	*dest_output = NULL;
	*edge1 = LAB_EDGE_NONE;
	*edge2 = LAB_EDGE_NONE;
	if (!view_is_floating(server.grabbed_view)) {
		return false;
	}
	if (rc.snap_edge_range_inner == 0 && rc.snap_edge_range_outer == 0) {
		return false;
	}
	struct output *output = output_nearest_to_cursor();
	if (!output_is_usable(output)) {
		return false;
	}
	*dest_output = output;
	double cursor_x = seat->cursor->x;
	double cursor_y = seat->cursor->y;
	int top_range = rc.snap_edge_range_outer;
	int bottom_range = rc.snap_edge_range_outer;
	int left_range = rc.snap_edge_range_outer;
	int right_range = rc.snap_edge_range_outer;
	if (wlr_output_layout_adjacent_output(server.output_layout, WLR_DIRECTION_UP,
			output->wlr_output, cursor_x, cursor_y)) {
		top_range = rc.snap_edge_range_inner;
	}
	if (wlr_output_layout_adjacent_output(server.output_layout, WLR_DIRECTION_DOWN,
			output->wlr_output, cursor_x, cursor_y)) {
		bottom_range = rc.snap_edge_range_inner;
	}
	if (wlr_output_layout_adjacent_output(server.output_layout, WLR_DIRECTION_LEFT,
			output->wlr_output, cursor_x, cursor_y)) {
		left_range = rc.snap_edge_range_inner;
	}
	if (wlr_output_layout_adjacent_output(server.output_layout, WLR_DIRECTION_RIGHT,
			output->wlr_output, cursor_x, cursor_y)) {
		right_range = rc.snap_edge_range_inner;
	}
	wlr_output_layout_output_coords(server.output_layout,
		output->wlr_output, &cursor_x, &cursor_y);
	struct wlr_box *area = &output->usable_area;
	int top = (int)(cursor_y - area->y);
	int bottom = (int)(area->y + area->height - cursor_y);
	int left = (int)(cursor_x - area->x);
	int right = (int)(area->x + area->width - cursor_x);
	if (top < top_range) {
		*edge1 = LAB_EDGE_TOP;
	} else if (bottom < bottom_range) {
		*edge1 = LAB_EDGE_BOTTOM;
	} else if (left < left_range) {
		*edge1 = LAB_EDGE_LEFT;
	} else if (right < right_range) {
		*edge1 = LAB_EDGE_RIGHT;
	} else {
		return false;
	}
	if (*edge1 == LAB_EDGE_TOP || *edge1 == LAB_EDGE_BOTTOM) {
		if (left < rc.snap_edge_corner_range) {
			*edge2 = LAB_EDGE_LEFT;
		} else if (right < rc.snap_edge_corner_range) {
			*edge2 = LAB_EDGE_RIGHT;
		}
	} else if (*edge1 == LAB_EDGE_LEFT || *edge1 == LAB_EDGE_RIGHT) {
		if (top < rc.snap_edge_corner_range) {
			*edge2 = LAB_EDGE_TOP;
		} else if (bottom < rc.snap_edge_corner_range) {
			*edge2 = LAB_EDGE_BOTTOM;
		}
	}
	return true;
}
static bool
LABWC_src_interactive_c_snap_to_edge(struct view *view)
{
	struct output *output;
	enum lab_edge edge1, edge2;
	if (!edge_from_cursor(&server.seat, &output, &edge1, &edge2)) {
		return false;
	}
	enum lab_edge edge = edge1 | edge2;
	view_set_output(view, output);
	if (edge == LAB_EDGE_TOP && rc.snap_top_maximize) {
		view_maximize(view, true);
	} else {
		view_snap_to_edge(view, edge,   false,
			  false);
	}
	return true;
}
void
interactive_finish(struct view *view)
{
	assert(view);
	if (server.grabbed_view != view) {
		return;
	}
	if (server.input_mode == LAB_INPUT_STATE_MOVE) {
		LABWC_src_interactive_c_snap_to_edge(view);
	}
	interactive_cancel(view);
	jtlabwc_client_pos_save(view);
}
void
interactive_cancel(struct view *view)
{
	assert(view);
	if (server.grabbed_view != view) {
		return;
	}
	server.grabbed_view = NULL;
	if (server.input_mode != LAB_INPUT_STATE_MOVE
			&& server.input_mode != LAB_INPUT_STATE_RESIZE) {
		return;
	}
	overlay_finish(&server.seat);
	seat_focus_override_end(&server.seat,   true);
}
uint32_t
parse_modifier(const char *symname)
{
	if (!strcmp(symname, "S")) {
		return WLR_MODIFIER_SHIFT;
	} else if (!strcmp(symname, "C")) {
		return WLR_MODIFIER_CTRL;
	} else if (!strcmp(symname, "A") || !strcmp(symname, "Mod1")) {
		return WLR_MODIFIER_ALT;
	} else if (!strcmp(symname, "W") || !strcmp(symname, "Mod4")) {
		return WLR_MODIFIER_LOGO;
	} else if (!strcmp(symname, "M") || !strcmp(symname, "Mod5")) {
		return WLR_MODIFIER_MOD5;
	} else if (!strcmp(symname, "H") || !strcmp(symname, "Mod3")) {
		return WLR_MODIFIER_MOD3;
	} else {
		return 0;
	}
}
bool
keybind_contains_keycode(struct keybind *keybind, xkb_keycode_t keycode)
{
	assert(keybind);
	for (size_t i = 0; i < keybind->keycodes_len; i++) {
		if (keybind->keycodes[i] == keycode) {
			return true;
		}
	}
	return false;
}
bool
keybind_contains_keysym(struct keybind *keybind, xkb_keysym_t keysym)
{
	assert(keybind);
	for (size_t i = 0; i < keybind->keysyms_len; i++) {
		if (keybind->keysyms[i] == keysym) {
			return true;
		}
	}
	return false;
}
static bool
LABWC_src_config_keybind_c_keybind_contains_any_keysym(struct keybind *keybind,
		const xkb_keysym_t *syms, int nr_syms)
{
	for (int i = 0; i < nr_syms; i++) {
		if (keybind_contains_keysym(keybind, syms[i])) {
			return true;
		}
	}
	return false;
}
static void
LABWC_src_config_keybind_c_update_keycodes_iter(struct xkb_keymap *keymap, xkb_keycode_t key, void *data)
{
	struct keybind *keybind;
	const xkb_keysym_t *syms;
	xkb_layout_index_t layout = *(xkb_layout_index_t *)data;
	int nr_syms = xkb_keymap_key_get_syms_by_level(keymap, key, layout, 0, &syms);
	if (!nr_syms) {
		return;
	}
	wl_list_for_each(keybind, &rc.keybinds, link) {
		if (keybind->keycodes_layout >= 0
				&& (xkb_layout_index_t)keybind->keycodes_layout != layout) {
			continue;
		}
		if (keybind->use_syms_only) {
			continue;
		}
		if (LABWC_src_config_keybind_c_keybind_contains_any_keysym(keybind, syms, nr_syms)) {
			if (keybind_contains_keycode(keybind, key)) {
				continue;
			}
			if (keybind->keycodes_len == MAX_KEYCODES) {
				continue;
			}
			keybind->keycodes[keybind->keycodes_len++] = key;
			keybind->keycodes_layout = (int)layout;
		}
	}
}
void
keybind_update_keycodes(void)
{
	struct xkb_state *state = server.seat.keyboard_group->keyboard.xkb_state;
	struct xkb_keymap *keymap = xkb_state_get_keymap(state);
	struct keybind *keybind;
	wl_list_for_each(keybind, &rc.keybinds, link) {
		keybind->keycodes_len = 0;
		keybind->keycodes_layout = -1;
	}
	xkb_layout_index_t layouts = xkb_keymap_num_layouts(keymap);
	for (xkb_layout_index_t i = 0; i < layouts; i++) {
		xkb_keymap_key_for_each(keymap, LABWC_src_config_keybind_c_update_keycodes_iter, &i);
	}
}
struct keybind *
keybind_create(const char *keybind)
{
	xkb_keysym_t sym;
	struct keybind *k = znew(*k);
	xkb_keysym_t keysyms[MAX_KEYSYMS];
	gchar **symnames = g_strsplit(keybind, "-", -1);
	for (size_t i = 0; symnames[i]; i++) {
		const char *symname = symnames[i];
		if (!symname[0]) {
			if (symnames[i + 1] && !symnames[i + 1][0]) {
				continue;
			}
			symname = "-";
		}
		uint32_t modifier = parse_modifier(symname);
		if (modifier != 0) {
			k->modifiers |= modifier;
		} else {
			sym = xkb_keysym_from_name(symname, XKB_KEYSYM_CASE_INSENSITIVE);
			if (sym == XKB_KEY_NoSymbol && g_utf8_strlen(symname, -1) == 1) {
				gunichar codepoint = g_utf8_get_char_validated(symname, -1);
				if (codepoint != (gunichar)-1) {
					sym = xkb_utf32_to_keysym(codepoint);
				}
			}
			sym = xkb_keysym_to_lower(sym);
			if (sym == XKB_KEY_NoSymbol) {
				free(k);
				k = NULL;
				break;
			}
			keysyms[k->keysyms_len] = sym;
			k->keysyms_len++;
			if (k->keysyms_len == MAX_KEYSYMS) {
				break;
			}
		}
	}
	g_strfreev(symnames);
	if (!k) {
		return NULL;
	}
	wl_list_append(&rc.keybinds, &k->link);
	k->keysyms = xmalloc(k->keysyms_len * sizeof(xkb_keysym_t));
	if (k->keysyms_len) {
		memcpy(k->keysyms, keysyms, k->keysyms_len * sizeof(xkb_keysym_t));
	}
	wl_list_init(&k->actions);
	return k;
}
void
keybind_destroy(struct keybind *keybind)
{
	assert(wl_list_empty(&keybind->actions));
	/* keybind_create() links every keybind into rc.keybinds. Unlink before
	 * freeing so error paths don't leave a dangling list entry behind. */
	wl_list_remove(&keybind->link);
	zfree(keybind->keysyms);
	zfree(keybind);
}
static void
LABWC_src_config_libinput_c_libinput_category_init(struct libinput_category *l)
{
	l->type = LAB_LIBINPUT_DEVICE_DEFAULT;
	l->name = NULL;
	l->pointer_speed = 0;
	l->natural_scroll = -1;
	l->left_handed = -1;
	l->tap = LIBINPUT_CONFIG_TAP_ENABLED;
	l->tap_button_map = LIBINPUT_CONFIG_TAP_MAP_LRM;
	l->tap_and_drag = -1;
	l->drag_lock = -1;
	l->three_finger_drag = -1;
	l->accel_profile = LIBINPUT_CONFIG_ACCEL_PROFILE_FLAT;
	l->middle_emu = -1;
	l->dwt = -1;
	l->click_method = -1;
	l->scroll_method = -1;
	l->scroll_button = -1;
	l->send_events_mode = -1;
	l->have_calibration_matrix = false;
	l->scroll_factor = 1.0;
}
struct libinput_category *
libinput_category_create(void)
{
	struct libinput_category *l = znew(*l);
	LABWC_src_config_libinput_c_libinput_category_init(l);
	wl_list_append(&rc.libinput_categories, &l->link);
	return l;
}
struct libinput_category *
libinput_category_get_default(void)
{
	struct libinput_category *l;
	wl_list_for_each_reverse(l, &rc.libinput_categories, link) {
		if (l->type == LAB_LIBINPUT_DEVICE_DEFAULT) {
			return l;
		}
	}
	return NULL;
}
uint32_t
mousebind_button_from_str(const char *str, uint32_t *modifiers)
{
	assert(str);
	if (modifiers) {
		*modifiers = 0;
		while (str[0] && str[1] == '-') {
			char modname[2] = {str[0], 0};
			uint32_t parsed_modifier = parse_modifier(modname);
			if (!parsed_modifier) {
				goto invalid;
			}
			*modifiers |= parsed_modifier;
			str += 2;
		}
	}
	if (!strcasecmp(str, "Left")) {
		return BTN_LEFT;
	} else if (!strcasecmp(str, "Right")) {
		return BTN_RIGHT;
	} else if (!strcasecmp(str, "Middle")) {
		return BTN_MIDDLE;
	} else if (!strcasecmp(str, "Side")) {
		return BTN_SIDE;
	} else if (!strcasecmp(str, "Extra")) {
		return BTN_EXTRA;
	} else if (!strcasecmp(str, "Forward")) {
		return BTN_FORWARD;
	} else if (!strcasecmp(str, "Back")) {
		return BTN_BACK;
	} else if (!strcasecmp(str, "Task")) {
		return BTN_TASK;
	}
invalid:
	return UINT32_MAX;
}
enum direction
mousebind_direction_from_str(const char *str, uint32_t *modifiers)
{
	assert(str);
	if (modifiers) {
		*modifiers = 0;
		while (str[0] && str[1] == '-') {
			char modname[2] = {str[0], 0};
			uint32_t parsed_modifier = parse_modifier(modname);
			if (!parsed_modifier) {
				goto invalid;
			}
			*modifiers |= parsed_modifier;
			str += 2;
		}
	}
	if (!strcasecmp(str, "Left")) {
		return LAB_DIRECTION_LEFT;
	} else if (!strcasecmp(str, "Right")) {
		return LAB_DIRECTION_RIGHT;
	} else if (!strcasecmp(str, "Up")) {
		return LAB_DIRECTION_UP;
	} else if (!strcasecmp(str, "Down")) {
		return LAB_DIRECTION_DOWN;
	}
invalid:
	return LAB_DIRECTION_INVALID;
}
enum mouse_event
mousebind_event_from_str(const char *str)
{
	assert(str);
	if (!strcasecmp(str, "doubleclick")) {
		return MOUSE_ACTION_DOUBLECLICK;
	} else if (!strcasecmp(str, "click")) {
		return MOUSE_ACTION_CLICK;
	} else if (!strcasecmp(str, "press")) {
		return MOUSE_ACTION_PRESS;
	} else if (!strcasecmp(str, "release")) {
		return MOUSE_ACTION_RELEASE;
	} else if (!strcasecmp(str, "drag")) {
		return MOUSE_ACTION_DRAG;
	} else if (!strcasecmp(str, "scroll")) {
		return MOUSE_ACTION_SCROLL;
	}
	return MOUSE_ACTION_NONE;
}
struct mousebind *
mousebind_create(const char *context)
{
	if (!context) {
		return NULL;
	}
	struct mousebind *m = znew(*m);
	m->context = node_type_parse(context);
	wl_list_append(&rc.mousebinds, &m->link);
	wl_list_init(&m->actions);
	return m;
}
static void
LABWC_src_config_rcxml_c_init_font_defaults(struct font *font)
{
	font->size = 10;
	font->slant = PANGO_STYLE_NORMAL;
	font->weight = PANGO_WEIGHT_NORMAL;
}
static void
LABWC_src_config_rcxml_c_fill_default_title_layout(void)
{
	rc.nr_title_buttons_right = 0;
	rc.title_buttons_right[rc.nr_title_buttons_right++] =
		LAB_NODE_BUTTON_ICONIFY;
	rc.title_buttons_right[rc.nr_title_buttons_right++] =
		LAB_NODE_BUTTON_MAXIMIZE;
	rc.title_buttons_right[rc.nr_title_buttons_right++] =
		LAB_NODE_BUTTON_CLOSE;
}
static void
LABWC_src_config_rcxml_c_init_defaults(void)
{
	wl_list_init(&rc.keybinds);
	wl_list_init(&rc.mousebinds);
	wl_list_init(&rc.libinput_categories);
	wl_list_init(&rc.workspace_config.workspaces);
	rc.xdg_shell_server_side_deco = true;
	rc.ssd_keep_border = true;
	/* Fullscreen tearing is off by default, even when compiled in: users
	 * opt in through ~/.config/jt/fstearing.conf (see
	 * jtlabwc_tearing_config_load()). */
	rc.allow_tearing = LAB_TEARING_DISABLED;
	rc.auto_enable_outputs = true;
	rc.primary_selection = true;
	LABWC_src_config_rcxml_c_init_font_defaults(&rc.font_activewindow);
	LABWC_src_config_rcxml_c_init_font_defaults(&rc.font_inactivewindow);
	LABWC_src_config_rcxml_c_init_font_defaults(&rc.font_menuheader);
	LABWC_src_config_rcxml_c_init_font_defaults(&rc.font_menuitem);
	rc.font_menuitem.size = 13;
	rc.font_menuheader.size = 13;
	rc.font_menuitem.absolute_size = true;
	rc.font_menuheader.absolute_size = true;
	LABWC_src_config_rcxml_c_init_font_defaults(&rc.font_osd);
	rc.doubleclick_time = 200;
	rc.repeat_rate = 45;
	rc.repeat_delay = 250;
	rc.unsnap_threshold = 20;
	rc.snap_edge_range_inner = 10;
	rc.snap_edge_range_outer = 10;
	rc.snap_edge_corner_range = 50;
	rc.snap_overlay_enabled = true;
	rc.snap_overlay_delay_inner = 500;
	rc.snap_overlay_delay_outer = 500;
	rc.snap_top_maximize = true;
	rc.resize_draw_contents = true;
	rc.resize_corner_range = -1;
	rc.resize_minimum_area = 8;
	rc.menu_ignore_button_release_period = 250;
	LABWC_src_config_rcxml_c_fill_default_title_layout();
}
static void
LABWC_src_config_rcxml_c_load_default_key_bindings(void)
{
	struct keybind *k;
	struct action *action;
	for (int i = 0; key_combos[i].binding; i++) {
		struct key_combos *current = &key_combos[i];
		k = keybind_create(current->binding);
		if (!k) {
			continue;
		}
		action = action_create(current->action);
		if (!action) {
			keybind_destroy(k);
			continue;
		}
		wl_list_append(&k->actions, &action->link);
		for (size_t j = 0; j < ARRAY_SIZE(current->attributes); j++) {
			if (!current->attributes[j].name
					|| !current->attributes[j].value) {
				break;
			}
			action_arg_from_xml_node(action,
				current->attributes[j].name,
				current->attributes[j].value);
		}
	}
}
static void
LABWC_src_config_rcxml_c_load_default_mouse_bindings(void)
{
	struct mousebind *m;
	struct action *action;
	for (int i = 0; mouse_combos[i].context; i++) {
		struct mouse_combos *current = &mouse_combos[i];
		if (i == 0
				|| strcmp(current->context, mouse_combos[i - 1].context)
				|| strcmp(current->button, mouse_combos[i - 1].button)
				|| strcmp(current->event, mouse_combos[i - 1].event)) {
			m = mousebind_create(current->context);
			m->mouse_event = mousebind_event_from_str(current->event);
			if (m->mouse_event == MOUSE_ACTION_SCROLL) {
				m->direction = mousebind_direction_from_str(current->button,
					&m->modifiers);
			} else {
				m->button = mousebind_button_from_str(current->button,
					&m->modifiers);
			}
		}
		action = action_create(current->action);
		if (action) {
			wl_list_append(&m->actions, &action->link);
			for (size_t j = 0; j < ARRAY_SIZE(current->attributes); j++) {
				if (!current->attributes[j].name
						|| !current->attributes[j].value) {
					break;
				}
				action_arg_from_xml_node(action,
					current->attributes[j].name,
					current->attributes[j].value);
			}
		}
	}
}
static void
LABWC_src_config_rcxml_c_post_processing(void)
{
	LABWC_src_config_rcxml_c_load_default_key_bindings();
	LABWC_src_config_rcxml_c_load_default_mouse_bindings();
	rc.font_menuheader.name = xstrdup("Monospace");
	rc.font_menuitem.name = xstrdup("Monospace");
	struct libinput_category *l = libinput_category_create();
	(void)l;
	assert(l && libinput_category_get_default() == l);
	for (int i = 1; i <= 9; i++) {
		struct workspace_config *conf = znew(*conf);
		conf->name = strdup_printf("%d", i);
		wl_list_append(&rc.workspace_config.workspaces, &conf->link);
	}
}
void
rcxml_init(void)
{
	LABWC_src_config_rcxml_c_init_defaults();
	LABWC_src_config_rcxml_c_post_processing();
}
#if !WLR_HAS_DRM_BACKEND
	#define wlr_backend_is_drm(backend) (false)
#endif
static const char * const LABWC_src_config_session_c_env_vars[] = {
	"WAYLAND_DISPLAY",
	"XDG_CURRENT_DESKTOP",
	"XDG_SESSION_TYPE",
	"LABWC_PID",
	"LABWC_VER",
	NULL
};
static void
LABWC_src_config_session_c_backend_check_drm(struct wlr_backend *backend, void *is_drm)
{
	if (wlr_backend_is_drm(backend)) {
		*(bool *)is_drm = true;
	}
}
static bool
LABWC_src_config_session_c_should_update_activation(void)
{
	static const char *act_env = "LABWC_UPDATE_ACTIVATION_ENV";
	char *env = getenv(act_env);
	if (env) {
		int enabled = parse_bool(env, -1);
		if (enabled == -1) {
		} else {
			return enabled;
		}
	}
	bool have_drm = false;
	wlr_multi_for_each_backend(server.backend, LABWC_src_config_session_c_backend_check_drm, &have_drm);
	return have_drm;
}
static void
LABWC_src_config_session_c_execute_update(const char *env_keys, const char *env_unset_keys, bool initialize)
{
	char *cmd =
		strdup_printf("dbus-update-activation-environment %s",
			initialize ? env_keys : env_unset_keys);
	spawn_sync_no_shell(cmd);
	free(cmd);
	cmd = strdup_printf("systemctl --user %s %s",
		initialize ? "import-environment" : "unset-environment", env_keys);
	spawn_sync_no_shell(cmd);
	free(cmd);
}
static void
LABWC_src_config_session_c_update_activation_env(bool initialize)
{
	if (!LABWC_src_config_session_c_should_update_activation()) {
		return;
	}
	if (!getenv("DBUS_SESSION_BUS_ADDRESS")) {
		return;
	}
	char *env_keys = str_join(LABWC_src_config_session_c_env_vars, "%s", " ");
	char *env_unset_keys = initialize ? NULL : str_join(LABWC_src_config_session_c_env_vars, "%s=", " ");
	LABWC_src_config_session_c_execute_update(env_keys, env_unset_keys, initialize);
	free(env_keys);
	free(env_unset_keys);
#if HAVE_XWAYLAND
	if (server.xwayland) {
		LABWC_src_config_session_c_execute_update("DISPLAY", "DISPLAY=", initialize);
	}
#endif
}
void
session_environment_init(void)
{
	/*
	 * Do not load environment variables from config files.
	 * Session-critical variables are provided by the runtime/login
	 * environment or set explicitly by the compositor (e.g. WAYLAND_DISPLAY,
	 * DISPLAY for XWayland) and propagated to activation services below.
	 */
	setenv("XDG_CURRENT_DESKTOP", "jtlabwc:wlroots", 0);
	setenv("XDG_SESSION_TYPE", "wayland", 0);
	setenv("_JAVA_AWT_WM_NONREPARENTING", "1", 0);
}
static const char * const LABWC_src_config_session_c_autostart_commands[] = {
	"jtlab",
	"jtstartup",
	"jtwpi",
	"jtpolkit",
	"jterm --server",
	NULL,
};
static const char * const LABWC_src_config_session_c_shutdown_commands[] = {
	NULL,
};
static void
LABWC_src_config_session_c_run_commands(const char * const *commands)
{
	for (size_t i = 0; commands[i]; i++) {
		char *cmd = strdup_printf("sh -c '%s >/dev/null 2>&1'", commands[i]);
		spawn_async_no_shell(cmd);
		free(cmd);
	}
}
void
session_autostart_init(void)
{
	LABWC_src_config_session_c_update_activation_env(  true);
	LABWC_src_config_session_c_run_commands(LABWC_src_config_session_c_autostart_commands);
}
void
session_shutdown(void)
{
	LABWC_src_config_session_c_run_commands(LABWC_src_config_session_c_shutdown_commands);
	LABWC_src_config_session_c_update_activation_env(  false);
}

#undef LAB_ENV_VAR_MAX_SIZE
#undef wlr_backend_is_drm
static struct wl_list LABWC_src_decorations_kde_deco_c_decorations;
static struct wlr_server_decoration_manager *LABWC_src_decorations_kde_deco_c_kde_deco_mgr;
struct LABWC_src_decorations_kde_deco_c_kde_deco {
	struct wl_list link;
	struct wlr_server_decoration *wlr_kde_decoration;
	struct view *view;
	struct wl_listener mode;
	struct wl_listener destroy;
};
static void
LABWC_src_decorations_kde_deco_c_handle_destroy(struct wl_listener *listener, void *data)
{
	struct LABWC_src_decorations_kde_deco_c_kde_deco *kde_deco = wl_container_of(listener, kde_deco, destroy);
	wl_list_remove(&kde_deco->destroy.link);
	wl_list_remove(&kde_deco->mode.link);
	wl_list_remove(&kde_deco->link);
	free(kde_deco);
}
static void
LABWC_src_decorations_kde_deco_c_handle_mode(struct wl_listener *listener, void *data)
{
	struct LABWC_src_decorations_kde_deco_c_kde_deco *kde_deco = wl_container_of(listener, kde_deco, mode);
	if (!kde_deco->view) {
		return;
	}
	enum wlr_server_decoration_manager_mode client_mode =
		kde_deco->wlr_kde_decoration->mode;
	switch (client_mode) {
	case WLR_SERVER_DECORATION_MANAGER_MODE_SERVER:
		kde_deco->view->ssd_preference = LAB_SSD_PREF_SERVER;
		break;
	case WLR_SERVER_DECORATION_MANAGER_MODE_NONE:
	case WLR_SERVER_DECORATION_MANAGER_MODE_CLIENT:
		kde_deco->view->ssd_preference = LAB_SSD_PREF_CLIENT;
		break;
	default:
	}
	if (kde_deco->view->ssd_preference == LAB_SSD_PREF_SERVER) {
		view_set_ssd_mode(kde_deco->view, LAB_SSD_MODE_FULL);
	} else {
		view_set_ssd_mode(kde_deco->view, LAB_SSD_MODE_NONE);
	}
}
static void
LABWC_src_decorations_kde_deco_c_handle_new_server_decoration(struct wl_listener *listener, void *data)
{
	struct wlr_server_decoration *wlr_deco = data;
	struct LABWC_src_decorations_kde_deco_c_kde_deco *kde_deco = znew(*kde_deco);
	kde_deco->wlr_kde_decoration = wlr_deco;
	if (wlr_deco->surface) {
		struct wlr_xdg_surface *xdg_surface =
			wlr_xdg_surface_try_from_wlr_surface(wlr_deco->surface);
		if (xdg_surface && xdg_surface->data) {
			kde_deco->view = (struct view *)xdg_surface->data;
			LABWC_src_decorations_kde_deco_c_handle_mode(&kde_deco->mode, wlr_deco);
		}
	}
	wl_signal_add(&wlr_deco->events.destroy, &kde_deco->destroy);
	kde_deco->destroy.notify = LABWC_src_decorations_kde_deco_c_handle_destroy;
	wl_signal_add(&wlr_deco->events.mode, &kde_deco->mode);
	kde_deco->mode.notify = LABWC_src_decorations_kde_deco_c_handle_mode;
	wl_list_append(&LABWC_src_decorations_kde_deco_c_decorations, &kde_deco->link);
}
void
kde_server_decoration_set_view(struct view *view, struct wlr_surface *surface)
{
	struct LABWC_src_decorations_kde_deco_c_kde_deco *kde_deco;
	wl_list_for_each(kde_deco, &LABWC_src_decorations_kde_deco_c_decorations, link) {
		if (kde_deco->wlr_kde_decoration->surface == surface) {
			if (!kde_deco->view) {
				kde_deco->view = view;
				LABWC_src_decorations_kde_deco_c_handle_mode(&kde_deco->mode, kde_deco->wlr_kde_decoration);
			}
			return;
		}
	}
}
void
kde_server_decoration_update_default(void)
{
	assert(LABWC_src_decorations_kde_deco_c_kde_deco_mgr);
	wlr_server_decoration_manager_set_default_mode(LABWC_src_decorations_kde_deco_c_kde_deco_mgr,
		rc.xdg_shell_server_side_deco
		? WLR_SERVER_DECORATION_MANAGER_MODE_SERVER
		: WLR_SERVER_DECORATION_MANAGER_MODE_CLIENT);
}
void
kde_server_decoration_init(void)
{
	assert(!LABWC_src_decorations_kde_deco_c_kde_deco_mgr);
	LABWC_src_decorations_kde_deco_c_kde_deco_mgr = wlr_server_decoration_manager_create(server.wl_display);
	if (!LABWC_src_decorations_kde_deco_c_kde_deco_mgr) {
		exit(EXIT_FAILURE);
	}
	wl_list_init(&LABWC_src_decorations_kde_deco_c_decorations);
	kde_server_decoration_update_default();
	wl_signal_add(&LABWC_src_decorations_kde_deco_c_kde_deco_mgr->events.new_decoration, &server.kde_server_decoration);
	server.kde_server_decoration.notify = LABWC_src_decorations_kde_deco_c_handle_new_server_decoration;
}
void
kde_server_decoration_finish(void)
{
	wl_list_remove(&server.kde_server_decoration.link);
}
struct LABWC_src_decorations_xdg_deco_c_xdg_deco {
	struct wlr_xdg_toplevel_decoration_v1 *wlr_xdg_decoration;
	enum wlr_xdg_toplevel_decoration_v1_mode client_mode;
	struct view *view;
	struct wl_listener destroy;
	struct wl_listener request_mode;
	struct wl_listener surface_commit;
};
static void
LABWC_src_decorations_xdg_deco_c_xdg_deco_destroy(struct wl_listener *listener, void *data)
{
	struct LABWC_src_decorations_xdg_deco_c_xdg_deco *xdg_deco = wl_container_of(listener, xdg_deco, destroy);
	wl_list_remove(&xdg_deco->destroy.link);
	wl_list_remove(&xdg_deco->request_mode.link);
	if (xdg_deco->surface_commit.notify) {
		wl_list_remove(&xdg_deco->surface_commit.link);
		xdg_deco->surface_commit.notify = NULL;
	}
	free(xdg_deco);
}
static void
LABWC_src_decorations_xdg_deco_c_handle_surface_commit(struct wl_listener *listener, void *data)
{
	struct LABWC_src_decorations_xdg_deco_c_xdg_deco *xdg_deco = wl_container_of(listener, xdg_deco, surface_commit);
	struct wlr_xdg_toplevel_decoration_v1 *deco = xdg_deco->wlr_xdg_decoration;
	if (deco->toplevel->base->initial_commit) {
		wlr_xdg_toplevel_decoration_v1_set_mode(deco, xdg_deco->client_mode);
		wl_list_remove(&xdg_deco->surface_commit.link);
		xdg_deco->surface_commit.notify = NULL;
	}
}
static void
LABWC_src_decorations_xdg_deco_c_xdg_deco_request_mode(struct wl_listener *listener, void *data)
{
	struct LABWC_src_decorations_xdg_deco_c_xdg_deco *xdg_deco = wl_container_of(listener, xdg_deco, request_mode);
	enum wlr_xdg_toplevel_decoration_v1_mode client_mode =
		xdg_deco->wlr_xdg_decoration->requested_mode;
	switch (client_mode) {
	case WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE:
		xdg_deco->view->ssd_preference = LAB_SSD_PREF_SERVER;
		break;
	case WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE:
		xdg_deco->view->ssd_preference = LAB_SSD_PREF_CLIENT;
		break;
	case WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_NONE:
		xdg_deco->view->ssd_preference = LAB_SSD_PREF_UNSPEC;
		client_mode = rc.xdg_shell_server_side_deco
			? WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE
			: WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE;
		break;
	default:
	}
	xdg_deco->client_mode = client_mode;
	if (xdg_deco->wlr_xdg_decoration->toplevel->base->initialized) {
		wlr_xdg_toplevel_decoration_v1_set_mode(xdg_deco->wlr_xdg_decoration,
			client_mode);
	} else if (!xdg_deco->surface_commit.notify) {
		xdg_deco->surface_commit.notify = LABWC_src_decorations_xdg_deco_c_handle_surface_commit;
		wl_signal_add(
			&xdg_deco->wlr_xdg_decoration->toplevel->base->surface->events.commit,
			&xdg_deco->surface_commit);
	}
	if (client_mode == WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE) {
		view_set_ssd_mode(xdg_deco->view, LAB_SSD_MODE_FULL);
	} else {
		view_set_ssd_mode(xdg_deco->view, LAB_SSD_MODE_NONE);
	}
}
static void
LABWC_src_decorations_xdg_deco_c_xdg_toplevel_decoration(struct wl_listener *listener, void *data)
{
	struct wlr_xdg_toplevel_decoration_v1 *wlr_xdg_decoration = data;
	struct wlr_xdg_surface *xdg_surface = wlr_xdg_decoration->toplevel->base;
	if (!xdg_surface || !xdg_surface->data) {
		return;
	}
	struct LABWC_src_decorations_xdg_deco_c_xdg_deco *xdg_deco = znew(*xdg_deco);
	xdg_deco->wlr_xdg_decoration = wlr_xdg_decoration;
	xdg_deco->view = (struct view *)xdg_surface->data;
	wl_signal_add(&wlr_xdg_decoration->events.destroy, &xdg_deco->destroy);
	xdg_deco->destroy.notify = LABWC_src_decorations_xdg_deco_c_xdg_deco_destroy;
	wl_signal_add(&wlr_xdg_decoration->events.request_mode,
		&xdg_deco->request_mode);
	xdg_deco->request_mode.notify = LABWC_src_decorations_xdg_deco_c_xdg_deco_request_mode;
	LABWC_src_decorations_xdg_deco_c_xdg_deco_request_mode(&xdg_deco->request_mode, wlr_xdg_decoration);
}
void
xdg_server_decoration_init(void)
{
	struct wlr_xdg_decoration_manager_v1 *xdg_deco_mgr = NULL;
	xdg_deco_mgr = wlr_xdg_decoration_manager_v1_create(server.wl_display, 1);
	if (!xdg_deco_mgr) {
		exit(EXIT_FAILURE);
	}
	wl_signal_add(&xdg_deco_mgr->events.new_toplevel_decoration,
		&server.xdg_toplevel_decoration);
	server.xdg_toplevel_decoration.notify = LABWC_src_decorations_xdg_deco_c_xdg_toplevel_decoration;
}
void
xdg_server_decoration_finish(void)
{
	wl_list_remove(&server.xdg_toplevel_decoration.link);
}
int
main(int argc, char *argv[])
{
	char *startup_cmd = NULL;
	char *primary_client = NULL;
	bool rainbow_arg = jtlabwc_strip_rainbow_arg(&argc, argv);
	int c;
	while (1) {
		int index = 0;
		c = getopt_long(argc, argv, "C:ehs:S:t:v", LABWC_src_main_c_long_options, &index);
		if (c == -1) {
			break;
		}
		switch (c) {
		case 'C':
			rc.config_dir = optarg;
			break;
		case 'e':
			LABWC_src_main_c_send_signal_to_labwc_pid(SIGTERM);
			exit(0);
		case 's':
			startup_cmd = optarg;
			break;
		case 'S':
			primary_client = optarg;
			break;
		case 't':
			server.title_fmt = optarg;
			break;
		case 'v':
			LABWC_src_main_c_print_version();
			exit(0);
		case 'h':
		default:
			LABWC_src_main_c_usage();
		}
	}
	if (optind < argc) {
		LABWC_src_main_c_usage();
	}
	wlr_log_init(WLR_SILENT, NULL);
	LABWC_src_main_c_die_on_detecting_suid();
	LABWC_src_main_c_die_on_no_fonts();
	session_environment_init();
	jtlabwc_keybinds_config_load();
	rcxml_init();
	(void)jtlabwc_fonts_config_load();
	jtlabwc_input_config_load();
	/* Persisted tearing allowance, per-output scales, resolutions, frame
	 * rates, orientations and positions.  These must be read before the
	 * backend starts so the first outputs are configured with them; the
	 * values are cached for outputs that appear later. */
	jtlabwc_tearing_config_load();
	jtlabwc_scaling_config_load();
	jtlabwc_resolution_config_load();
	jtlabwc_framerate_config_load();
	jtlabwc_orientation_config_load();
	jtlabwc_position_config_load();
	char pid[32];
	snprintf(pid, sizeof(pid), "%d", getpid());
	if (setenv("LABWC_PID", pid, true) < 0) {
	} else {
	}
	if (setenv("LABWC_VER", LABWC_VERSION, true) < 0) {
	} else {
	}
	if (!getenv("XDG_RUNTIME_DIR")) {
		exit(EXIT_FAILURE);
	}
	increase_nofile_limit();
	if (string_null_or_empty(server.title_fmt)) {
		server.title_fmt = "jtlabwc - %o";
	}
	server_init();
	jtlabwc_appearance_config_load();
	server_start();
	struct theme theme = { 0 };
	theme_init(&theme);
	rc.theme = &theme;
	/* Cursors were built in seat_init; apply them once the seat exists. */
	jtlabwc_cursor_refresh();
	jtlabwc_control_init();
	if (rainbow_arg) {
		jtlabwc_rainbow_set(true, jtlabwc_monotonic_seconds());
	}
	menu_init();
	struct LABWC_src_main_c_idle_ctx idle_ctx = {
		.primary_client = primary_client,
		.startup_cmd = startup_cmd
	};
	wl_event_loop_add_idle(server.wl_event_loop, LABWC_src_main_c_idle_callback, &idle_ctx);
	wl_display_run(server.wl_display);
	session_shutdown();
	jtlabwc_control_finish();
	server_finish();
	return 0;
}
