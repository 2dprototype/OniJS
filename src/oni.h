#ifndef ONI_H
#define ONI_H
#include "quickjs.h"
#include "canvas/oni_canvas.h"
#include "platform/platform.h"

#define ONI_VERSION "0.1.0"

typedef struct CanvasData {
    Pixmap *pm;
    Canvas2D *c2d;        /* created by getContext('2d') */
    JSValue ctx_obj;      /* JS context object (kept alive by the canvas) */
    bool screen;          /* the window-backed global `canvas` */
    bool opaque;
} CanvasData;

typedef struct Timer { int id; double due, interval; JSValue cb; JSValue *args; int nargs; struct Timer *next; } Timer;
typedef struct Raf { int id; JSValue cb; struct Raf *next; } Raf;

typedef struct OniRuntime {
    JSRuntime *rt; JSContext *ctx;
    Timer *timers; int next_timer_id;
    Raf *raf_head, *raf_tail; int next_raf_id;
    bool quit; int exit_code;
    bool headless; int max_frames; int frames_run; double frame_ms;
    const char *screenshot; int init_w, init_h; const char *title;
    JSValue screen_obj; CanvasData *screen;
    uint32_t *present_buf; size_t present_cap;
    double t0; double last_frame; bool window_open; bool evaluating_main;
    int argc; char **argv; int script_argc; char **script_argv;
} OniRuntime;

extern OniRuntime *g_oni;

/* runtime.c */
OniRuntime *oni_new(void);
void oni_free(OniRuntime *o);
int oni_run_file(OniRuntime *o, const char *path);
int oni_run_loop(OniRuntime *o);
void oni_report_exception(JSContext *ctx);
void oni_ensure_window(OniRuntime *o);
void oni_resize_window(OniRuntime *o, int w, int h);
bool oni_save_png(Pixmap *pm, const char *path);

/* image_io.c */
Pixmap *oni_decode_image(const uint8_t *data, size_t len, const char **err);
uint8_t *oni_encode_image(const Pixmap *pm, const char *format, int quality, size_t *out_len);
char *oni_base64_encode(const uint8_t *d, size_t n);
uint8_t *oni_base64_decode(const char *s, size_t len, size_t *out);

/* js_canvas.c */
void js_canvas_init(JSContext *ctx, JSValue global);
void js_canvas_shutdown(JSContext *ctx);
JSValue js_canvas_new(JSContext *ctx, int w, int h, bool screen);
CanvasData *js_canvas_data(JSValue v);

/* js_sdl.c */
void js_sdl_init(JSContext *ctx, JSValue global);
void js_sdl_shutdown(JSContext *ctx);

/* js_win32.c */
void js_win32_init(JSContext *ctx, JSValue global);
void js_win32_shutdown(JSContext *ctx);
bool js_win32_has_windows(void);
void js_win32_pump_messages(void);

/* js_net.c */
void js_net_init(JSContext *ctx, JSValue global);
void js_net_shutdown(JSContext *ctx);
bool js_net_has_active(void);
void js_net_poll(int timeout_ms);

/* js_fs_os.c */
void js_fs_os_init(JSContext *ctx, JSValue global);

/* js_ffi.c */
void js_ffi_init(JSContext *ctx, JSValue global);
JSValue js_ffi_load_plugin(JSContext *ctx, const char *path);

/* embedded bootstrap */
extern const unsigned char oni_bootstrap_js[]; extern const unsigned long oni_bootstrap_js_len;
#endif
