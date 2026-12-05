/* Platform abstraction: window, input, timing. Backends: platform_sdl.c, platform_null.c */
#ifndef ONI_PLATFORM_H
#define ONI_PLATFORM_H
#include <stdint.h>
#include <stdbool.h>

typedef enum {
    EV_NONE = 0, EV_QUIT, EV_MOUSE_DOWN, EV_MOUSE_UP, EV_MOUSE_MOVE, EV_WHEEL,
    EV_KEY_DOWN, EV_KEY_UP, EV_TEXT, EV_RESIZE, EV_FOCUS, EV_BLUR,
    EV_TOUCH_START, EV_TOUCH_MOVE, EV_TOUCH_END,
    EV_MINIMIZE, EV_MAXIMIZE, EV_RESTORE, EV_MOVE,
    EV_MOUSE_ENTER, EV_MOUSE_LEAVE, EV_DROP_FILE, EV_DROP_TEXT
} OniEventType;

enum { MOD_SHIFT = 1, MOD_CTRL = 2, MOD_ALT = 4, MOD_META = 8 };

typedef struct OniEvent {
    OniEventType type;
    double x, y;          /* mouse/touch position, CSS px relative to window */
    double dx, dy;        /* wheel delta or relative motion */
    int button;           /* 0 left, 1 middle, 2 right */
    int buttons;          /* bitmask */
    int mods;
    bool repeat;
    char key[32];         /* KeyboardEvent.key */
    char code[32];        /* KeyboardEvent.code */
    char text[64];        /* text input */
    int w, h;             /* resize / move */
    int touch_id;
    char drop[512];       /* drop file path or text */
} OniEvent;

bool plat_init(bool headless);
void plat_shutdown(void);
bool plat_create_window(const char *title, int w, int h, bool resizable);
bool plat_has_window(void);
void plat_set_title(const char *title);
void plat_set_size(int w, int h);
void plat_get_size(int *w, int *h);
void plat_set_fullscreen(bool fullscreen);
bool plat_is_fullscreen(void);
void plat_set_bordered(bool bordered);
void plat_set_resizable(bool resizable);
void plat_set_always_on_top(bool on_top);
void plat_set_position(int x, int y);
void plat_get_position(int *x, int *y);
void plat_set_min_size(int w, int h);
void plat_set_max_size(int w, int h);
void plat_set_opacity(float opacity);
void plat_minimize(void);
void plat_maximize(void);
void plat_restore(void);
void plat_show(void);
void plat_hide(void);
void plat_raise(void);
void plat_set_vsync(int interval);
void plat_set_cursor_visible(bool visible);
void plat_set_cursor_type(const char *name);
void plat_set_relative_mouse(bool enabled);
char *plat_get_clipboard(void); /* caller frees */
void plat_set_clipboard(const char *text);
float plat_get_display_scale(void);
void *plat_get_sdl_window(void);
void *plat_get_sdl_renderer(void);
/* Wait up to timeout_ms (<0 = forever, 0 = poll). Returns true if an event was stored. */
bool plat_poll_event(OniEvent *ev, int timeout_ms);
/* Upload region of an opaque RGBA8 buffer (w*h, stride=w) to the window and show it. */
void plat_present(const uint32_t *rgba, int w, int h, int x0, int y0, int x1, int y1);
double plat_now_ms(void);
void plat_sleep_ms(double ms);
const char *plat_name(void);
#endif
