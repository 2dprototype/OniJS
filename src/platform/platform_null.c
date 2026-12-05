/* Headless backend: no window, no input. Used for servers, tests and CI. */
#include "platform.h"
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

#ifndef _WIN32
double plat_now_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6; }
void plat_sleep_ms(double ms) {
    if (ms <= 0) return;
    struct timespec ts = { (time_t)(ms / 1000), (long)((ms - (long)(ms / 1000) * 1000) * 1e6) };
    nanosleep(&ts, NULL);
}
#else
double plat_now_ms(void) { static LARGE_INTEGER f; LARGE_INTEGER c; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return c.QuadPart * 1000.0 / f.QuadPart; }
void plat_sleep_ms(double ms) { if (ms > 0) Sleep((DWORD)ms); }
#endif

#ifndef ONI_WITH_SDL
bool plat_init(bool headless) { (void)headless; return true; }
void plat_shutdown(void) {}
bool plat_create_window(const char *t, int w, int h, bool r) { (void)t; (void)w; (void)h; (void)r; return false; }
bool plat_has_window(void) { return false; }
void plat_set_title(const char *t) { (void)t; }
void plat_set_size(int w, int h) { (void)w; (void)h; }
void plat_get_size(int *w, int *h) { if (w) *w = 0; if (h) *h = 0; }
void plat_set_fullscreen(bool f) { (void)f; }
bool plat_is_fullscreen(void) { return false; }
void plat_set_bordered(bool b) { (void)b; }
void plat_set_resizable(bool r) { (void)r; }
void plat_set_always_on_top(bool o) { (void)o; }
void plat_set_position(int x, int y) { (void)x; (void)y; }
void plat_get_position(int *x, int *y) { if (x) *x = 0; if (y) *y = 0; }
void plat_set_min_size(int w, int h) { (void)w; (void)h; }
void plat_set_max_size(int w, int h) { (void)w; (void)h; }
void plat_set_opacity(float o) { (void)o; }
void plat_minimize(void) {}
void plat_maximize(void) {}
void plat_restore(void) {}
void plat_show(void) {}
void plat_hide(void) {}
void plat_raise(void) {}
void plat_set_vsync(int i) { (void)i; }
void plat_set_cursor_visible(bool v) { (void)v; }
void plat_set_cursor_type(const char *n) { (void)n; }
void plat_set_relative_mouse(bool e) { (void)e; }
char *plat_get_clipboard(void) { return NULL; }
void plat_set_clipboard(const char *t) { (void)t; }
float plat_get_display_scale(void) { return 1.0f; }
void *plat_get_sdl_window(void) { return NULL; }
void *plat_get_sdl_renderer(void) { return NULL; }
bool plat_poll_event(OniEvent *ev, int timeout_ms) { (void)ev; if (timeout_ms > 0) plat_sleep_ms(timeout_ms); return false; }
void plat_present(const uint32_t *p, int w, int h, int a, int b, int c, int d) { (void)p; (void)w; (void)h; (void)a; (void)b; (void)c; (void)d; }
const char *plat_name(void) { return "headless"; }
#endif
