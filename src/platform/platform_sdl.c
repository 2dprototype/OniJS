/* SDL3 backend. Software canvas -> streaming texture -> SDL_Renderer (GPU if present, software otherwise). */
#ifdef ONI_WITH_SDL
#include "platform.h"
#include <SDL3/SDL.h>
#include <string.h>
#include <stdio.h>

static SDL_Window *g_win;
static SDL_Renderer *g_ren;
static SDL_Texture *g_tex;
static SDL_Cursor *g_cursor;
static int g_tw, g_th;
static bool g_headless;
static int g_buttons;

bool plat_init(bool headless) {
    g_headless = headless;
    if (headless) return true;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) { fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError()); return false; }
    return true;
}
void plat_shutdown(void) {
    if (g_cursor) SDL_DestroyCursor(g_cursor);
    if (g_tex) SDL_DestroyTexture(g_tex);
    if (g_ren) SDL_DestroyRenderer(g_ren);
    if (g_win) SDL_DestroyWindow(g_win);
    g_cursor = NULL; g_tex = NULL; g_ren = NULL; g_win = NULL;
    if (!g_headless) SDL_Quit();
}
bool plat_create_window(const char *title, int w, int h, bool resizable) {
    if (g_headless || g_win) return g_win != NULL;
    g_win = SDL_CreateWindow(title, w, h, resizable ? SDL_WINDOW_RESIZABLE : 0);
    if (!g_win) { fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError()); return false; }
    g_ren = SDL_CreateRenderer(g_win, NULL);
    if (!g_ren) { fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError()); return false; }
    SDL_StartTextInput(g_win);
    return true;
}
bool plat_has_window(void) { return g_win != NULL; }
void plat_set_title(const char *t) { if (g_win) SDL_SetWindowTitle(g_win, t); }
void plat_set_size(int w, int h) { if (g_win) SDL_SetWindowSize(g_win, w, h); }
void plat_get_size(int *w, int *h) { if (g_win) SDL_GetWindowSize(g_win, w, h); else { if (w) *w = 0; if (h) *h = 0; } }
void plat_set_fullscreen(bool fs) { if (g_win) SDL_SetWindowFullscreen(g_win, fs); }
bool plat_is_fullscreen(void) { return g_win ? (SDL_GetWindowFlags(g_win) & SDL_WINDOW_FULLSCREEN) != 0 : false; }
void plat_set_bordered(bool b) { if (g_win) SDL_SetWindowBordered(g_win, b); }
void plat_set_resizable(bool r) { if (g_win) SDL_SetWindowResizable(g_win, r); }
void plat_set_always_on_top(bool o) { if (g_win) SDL_SetWindowAlwaysOnTop(g_win, o); }
void plat_set_position(int x, int y) { if (g_win) SDL_SetWindowPosition(g_win, x, y); }
void plat_get_position(int *x, int *y) { if (g_win) SDL_GetWindowPosition(g_win, x, y); else { if (x) *x = 0; if (y) *y = 0; } }
void plat_set_min_size(int w, int h) { if (g_win) SDL_SetWindowMinimumSize(g_win, w, h); }
void plat_set_max_size(int w, int h) { if (g_win) SDL_SetWindowMaximumSize(g_win, w, h); }
void plat_set_opacity(float o) { if (g_win) SDL_SetWindowOpacity(g_win, o); }
void plat_minimize(void) { if (g_win) SDL_MinimizeWindow(g_win); }
void plat_maximize(void) { if (g_win) SDL_MaximizeWindow(g_win); }
void plat_restore(void) { if (g_win) SDL_RestoreWindow(g_win); }
void plat_show(void) { if (g_win) SDL_ShowWindow(g_win); }
void plat_hide(void) { if (g_win) SDL_HideWindow(g_win); }
void plat_raise(void) { if (g_win) SDL_RaiseWindow(g_win); }
void plat_set_vsync(int interval) { if (g_ren) SDL_SetRenderVSync(g_ren, interval); }
void plat_set_cursor_visible(bool visible) { if (visible) SDL_ShowCursor(); else SDL_HideCursor(); }
void plat_set_cursor_type(const char *name) {
    if (!name) return;
    if (!strcmp(name, "none")) { SDL_HideCursor(); return; }
    SDL_ShowCursor();
    SDL_SystemCursor id = SDL_SYSTEM_CURSOR_DEFAULT;
    if (!strcmp(name, "pointer")) id = SDL_SYSTEM_CURSOR_POINTER;
    else if (!strcmp(name, "text")) id = SDL_SYSTEM_CURSOR_TEXT;
    else if (!strcmp(name, "wait")) id = SDL_SYSTEM_CURSOR_WAIT;
    else if (!strcmp(name, "crosshair")) id = SDL_SYSTEM_CURSOR_CROSSHAIR;
    else if (!strcmp(name, "progress")) id = SDL_SYSTEM_CURSOR_PROGRESS;
    else if (!strcmp(name, "move") || !strcmp(name, "grab") || !strcmp(name, "grabbing")) id = SDL_SYSTEM_CURSOR_MOVE;
    else if (!strcmp(name, "not-allowed")) id = SDL_SYSTEM_CURSOR_NOT_ALLOWED;
    else if (!strcmp(name, "ew-resize") || !strcmp(name, "col-resize")) id = SDL_SYSTEM_CURSOR_EW_RESIZE;
    else if (!strcmp(name, "ns-resize") || !strcmp(name, "row-resize")) id = SDL_SYSTEM_CURSOR_NS_RESIZE;
    else if (!strcmp(name, "nwse-resize")) id = SDL_SYSTEM_CURSOR_NWSE_RESIZE;
    else if (!strcmp(name, "nesw-resize")) id = SDL_SYSTEM_CURSOR_NESW_RESIZE;
    SDL_Cursor *nc = SDL_CreateSystemCursor(id);
    if (nc) {
        SDL_SetCursor(nc);
        if (g_cursor) SDL_DestroyCursor(g_cursor);
        g_cursor = nc;
    }
}
void plat_set_relative_mouse(bool enabled) { if (g_win) SDL_SetWindowRelativeMouseMode(g_win, enabled); }
char *plat_get_clipboard(void) {
    char *s = SDL_GetClipboardText();
    if (!s) return NULL;
    char *copy = strdup(s);
    SDL_free(s);
    return copy;
}
void plat_set_clipboard(const char *text) { if (text) SDL_SetClipboardText(text); }
float plat_get_display_scale(void) { return g_win ? SDL_GetWindowDisplayScale(g_win) : 1.0f; }
void *plat_get_sdl_window(void) { return g_win; }
void *plat_get_sdl_renderer(void) { return g_ren; }

static int mods_of(SDL_Keymod m) {
    return ((m & SDL_KMOD_SHIFT) ? MOD_SHIFT : 0) | ((m & SDL_KMOD_CTRL) ? MOD_CTRL : 0) |
           ((m & SDL_KMOD_ALT) ? MOD_ALT : 0) | ((m & SDL_KMOD_GUI) ? MOD_META : 0);
}
static int btn(int sdlb) { return sdlb == SDL_BUTTON_LEFT ? 0 : sdlb == SDL_BUTTON_MIDDLE ? 1 : sdlb == SDL_BUTTON_RIGHT ? 2 : sdlb == SDL_BUTTON_X1 ? 3 : 4; }
static int btnmask(int b) { return b == 0 ? 1 : b == 2 ? 2 : b == 1 ? 4 : 1 << b; }

static void key_names(SDL_Keycode kc, SDL_Scancode sc, char *key, char *code) {
    const char *k = NULL;
    switch (kc) {
    case SDLK_RETURN: k = "Enter"; break; case SDLK_ESCAPE: k = "Escape"; break; case SDLK_BACKSPACE: k = "Backspace"; break;
    case SDLK_TAB: k = "Tab"; break; case SDLK_SPACE: k = " "; break; case SDLK_DELETE: k = "Delete"; break;
    case SDLK_LEFT: k = "ArrowLeft"; break; case SDLK_RIGHT: k = "ArrowRight"; break; case SDLK_UP: k = "ArrowUp"; break; case SDLK_DOWN: k = "ArrowDown"; break;
    case SDLK_HOME: k = "Home"; break; case SDLK_END: k = "End"; break; case SDLK_PAGEUP: k = "PageUp"; break; case SDLK_PAGEDOWN: k = "PageDown"; break;
    case SDLK_INSERT: k = "Insert"; break;
    case SDLK_LSHIFT: case SDLK_RSHIFT: k = "Shift"; break; case SDLK_LCTRL: case SDLK_RCTRL: k = "Control"; break;
    case SDLK_LALT: case SDLK_RALT: k = "Alt"; break; case SDLK_LGUI: case SDLK_RGUI: k = "Meta"; break;
    case SDLK_CAPSLOCK: k = "CapsLock"; break;
    default: break;
    }
    if (!k && kc >= SDLK_F1 && kc <= SDLK_F12) { snprintf(key, 32, "F%d", (int)(kc - SDLK_F1) + 1); }
    else if (k) snprintf(key, 32, "%s", k);
    else if (kc >= 32 && kc < 127) snprintf(key, 32, "%c", (char)kc);
    else snprintf(key, 32, "Unidentified");
    const char *n = SDL_GetScancodeName(sc);
    /* "Left Shift" -> "ShiftLeft" style is not derivable cheaply; build common codes */
    if (kc >= 'a' && kc <= 'z') snprintf(code, 32, "Key%c", (char)(kc - 32));
    else if (kc >= '0' && kc <= '9') snprintf(code, 32, "Digit%c", (char)kc);
    else if (k && kc != SDLK_LSHIFT && kc != SDLK_RSHIFT && kc != SDLK_LCTRL && kc != SDLK_RCTRL && kc != SDLK_LALT && kc != SDLK_RALT && kc != SDLK_LGUI && kc != SDLK_RGUI)
        snprintf(code, 32, "%s", kc == SDLK_SPACE ? "Space" : k);
    else if (kc == SDLK_LSHIFT) snprintf(code, 32, "ShiftLeft"); else if (kc == SDLK_RSHIFT) snprintf(code, 32, "ShiftRight");
    else if (kc == SDLK_LCTRL) snprintf(code, 32, "ControlLeft"); else if (kc == SDLK_RCTRL) snprintf(code, 32, "ControlRight");
    else if (kc == SDLK_LALT) snprintf(code, 32, "AltLeft"); else if (kc == SDLK_RALT) snprintf(code, 32, "AltRight");
    else snprintf(code, 32, "%s", n && *n ? n : "Unidentified");
}

static bool convert(const SDL_Event *e, OniEvent *o) {
    memset(o, 0, sizeof *o);
    switch (e->type) {
    case SDL_EVENT_QUIT: case SDL_EVENT_WINDOW_CLOSE_REQUESTED: o->type = EV_QUIT; return true;
    case SDL_EVENT_MOUSE_MOTION: o->type = EV_MOUSE_MOVE; o->x = e->motion.x; o->y = e->motion.y; o->dx = e->motion.xrel; o->dy = e->motion.yrel; o->buttons = g_buttons; o->mods = mods_of(SDL_GetModState()); return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        bool down = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        o->type = down ? EV_MOUSE_DOWN : EV_MOUSE_UP; o->x = e->button.x; o->y = e->button.y; o->button = btn(e->button.button);
        if (down) g_buttons |= btnmask(o->button); else g_buttons &= ~btnmask(o->button);
        o->buttons = g_buttons; o->mods = mods_of(SDL_GetModState()); return true; }
    case SDL_EVENT_MOUSE_WHEEL: o->type = EV_WHEEL; o->x = e->wheel.mouse_x; o->y = e->wheel.mouse_y; o->dx = -e->wheel.x * 100; o->dy = -e->wheel.y * 100; o->mods = mods_of(SDL_GetModState()); return true;
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
        o->type = e->type == SDL_EVENT_KEY_DOWN ? EV_KEY_DOWN : EV_KEY_UP; o->repeat = e->key.repeat;
        o->mods = mods_of(e->key.mod); key_names(e->key.key, e->key.scancode, o->key, o->code); return true;
    case SDL_EVENT_TEXT_INPUT: o->type = EV_TEXT; snprintf(o->text, sizeof o->text, "%s", e->text.text); return true;
    case SDL_EVENT_WINDOW_RESIZED: o->type = EV_RESIZE; o->w = e->window.data1; o->h = e->window.data2; return true;
    case SDL_EVENT_WINDOW_MOVED: o->type = EV_MOVE; o->w = e->window.data1; o->h = e->window.data2; return true;
    case SDL_EVENT_WINDOW_MINIMIZED: o->type = EV_MINIMIZE; return true;
    case SDL_EVENT_WINDOW_MAXIMIZED: o->type = EV_MAXIMIZE; return true;
    case SDL_EVENT_WINDOW_RESTORED: o->type = EV_RESTORE; return true;
    case SDL_EVENT_WINDOW_MOUSE_ENTER: o->type = EV_MOUSE_ENTER; return true;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: o->type = EV_MOUSE_LEAVE; return true;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: o->type = EV_FOCUS; return true;
    case SDL_EVENT_WINDOW_FOCUS_LOST: o->type = EV_BLUR; return true;
    case SDL_EVENT_DROP_FILE: o->type = EV_DROP_FILE; o->x = e->drop.x; o->y = e->drop.y; if (e->drop.data) snprintf(o->drop, sizeof o->drop, "%s", e->drop.data); return true;
    case SDL_EVENT_DROP_TEXT: o->type = EV_DROP_TEXT; o->x = e->drop.x; o->y = e->drop.y; if (e->drop.data) snprintf(o->drop, sizeof o->drop, "%s", e->drop.data); return true;
    case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_MOTION: case SDL_EVENT_FINGER_UP: {
        int w = 1, h = 1; if (g_win) SDL_GetWindowSize(g_win, &w, &h);
        o->type = e->type == SDL_EVENT_FINGER_DOWN ? EV_TOUCH_START : e->type == SDL_EVENT_FINGER_UP ? EV_TOUCH_END : EV_TOUCH_MOVE;
        o->x = e->tfinger.x * w; o->y = e->tfinger.y * h; o->touch_id = (int)e->tfinger.fingerID; return true; }
    default: return false;
    }
}

bool plat_poll_event(OniEvent *out, int timeout_ms) {
    if (g_headless || !g_win) { if (timeout_ms > 0) plat_sleep_ms(timeout_ms); return false; }
    SDL_Event e;
    for (;;) {
        bool got = timeout_ms == 0 ? SDL_PollEvent(&e) : (timeout_ms < 0 ? SDL_WaitEvent(&e) : SDL_WaitEventTimeout(&e, timeout_ms));
        if (!got) return false;
        if (convert(&e, out)) return true;
        timeout_ms = 0; /* ignored event: keep draining without waiting again */
    }
}

void plat_present(const uint32_t *rgba, int w, int h, int x0, int y0, int x1, int y1) {
    if (!g_ren || w <= 0 || h <= 0) return;
    if (!g_tex || g_tw != w || g_th != h) {
        if (g_tex) SDL_DestroyTexture(g_tex);
        g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, w, h); /* bytes R,G,B,A in memory on LE */
        g_tw = w; g_th = h; x0 = 0; y0 = 0; x1 = w; y1 = h;
        if (!g_tex) return;
    }
    SDL_Rect r = { x0, y0, x1 - x0, y1 - y0 };
    if (r.w > 0 && r.h > 0) SDL_UpdateTexture(g_tex, &r, rgba + (size_t)y0 * w + x0, w * 4);
    SDL_RenderClear(g_ren);
    SDL_RenderTexture(g_ren, g_tex, NULL, NULL);
    SDL_RenderPresent(g_ren);
}
const char *plat_name(void) { return "sdl3"; }
#endif
