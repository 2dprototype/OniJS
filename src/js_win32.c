/*
 * Windows Native GUI library (`win32.*` global namespace).
 * Provides Win32 top-level windows, Common Controls v6, menus, system tray,
 * native dialogs, DWM dark mode/Mica, drag-and-drop, hotkeys, and embedded Canvas2D.
 */
#include "oni.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifdef _WIN32
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <mmsystem.h>
#include <richedit.h>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef MSFTEDIT_CLASS
#define MSFTEDIT_CLASS L"RICHEDIT50W"
#endif
#ifndef PBM_SETSTATE
#define PBM_SETSTATE (WM_USER + 16)
#endif
#ifndef PBM_SETMARQUEE
#define PBM_SETMARQUEE (WM_USER + 10)
#endif
#ifndef PBS_MARQUEE
#define PBS_MARQUEE 0x08
#endif
#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif

#define WM_ONI_TRAY (WM_APP + 1)

static JSClassID CLS_W32_NODE, CLS_W32_MENU, CLS_W32_TRAY;
static JSValue g_proto_node, g_proto_menu, g_proto_tray;

enum {
    W32_WINDOW = 1, W32_PANEL, W32_CANVAS,
    W32_BUTTON, W32_CHECKBOX, W32_RADIO, W32_GROUPBOX,
    W32_LABEL, W32_LINK, W32_EDIT, W32_COMBO, W32_LISTBOX,
    W32_LISTVIEW, W32_TREEVIEW, W32_TAB, W32_PROGRESS,
    W32_SLIDER, W32_UPDOWN, W32_DTP, W32_STATUS, W32_TOOLBAR,
    W32_RICHEDIT, W32_MONTHCAL, W32_SCROLLBAR, W32_SPLITTER,
    W32_PICTURE, W32_IPADDR, W32_HOTKEY, W32_REBAR, W32_HEADER
};

typedef struct Win32Ev {
    char name[24];
    JSValue fn;
    struct Win32Ev *next;
} Win32Ev;

typedef struct Win32Node {
    HWND hwnd;
    int kind;
    UINT id;
    JSContext *ctx;
    HFONT font;
    HBRUSH bg_brush;
    COLORREF bg_color;
    COLORREF fg_color;
    bool has_bg;
    bool has_fg;
    bool dark_mode;
    bool is_toplevel;
    bool destroyed;
    int min_w, min_h, max_w, max_h;
    bool fullscreen;
    WINDOWPLACEMENT fs_prev_place;
    DWORD fs_prev_style;
    DWORD fs_prev_ex;
    HCURSOR cursor;
    HICON icon_big, icon_small;
    HWND tooltip;
    HBITMAP bmp;
    bool split_horiz, split_dragging;
    JSValue canvas_obj;
    WNDPROC orig_proc;
    Win32Ev *events;
    struct Win32Node *next;
} Win32Node;

typedef struct Win32MenuItem {
    UINT id;
    JSValue fn;
    struct Win32MenuItem *next;
} Win32MenuItem;

typedef struct Win32Menu {
    HMENU hmenu;
    bool popup;
    bool owned;
    JSContext *ctx;
    Win32MenuItem *items;
    struct Win32Menu *next;
} Win32Menu;

typedef struct Win32Tray {
    NOTIFYICONDATAW nid;
    UINT uid;
    HWND hwnd;
    HMENU popup_menu;
    JSContext *ctx;
    JSValue on_click;
    JSValue on_rclick;
    bool active;
    struct Win32Tray *next;
} Win32Tray;

static bool g_inited = false;
static HFONT g_default_font = NULL;
static UINT g_next_id = 1000;
static UINT g_next_menu_id = 20000;
static UINT g_next_tray_id = 1;
static Win32Node *g_nodes = NULL;
static Win32Menu *g_menus = NULL;
static Win32Tray *g_trays = NULL;
static HANDLE g_actctx = INVALID_HANDLE_VALUE;

/* ------------------------------------------------------------------ */
/* UTF-8 <-> UTF-16 helpers                                             */
/* ------------------------------------------------------------------ */

static wchar_t *to_wide(const char *s) {
    if (!s) return wcsdup(L"");
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    if (n <= 0) return wcsdup(L"");
    wchar_t *w = malloc((size_t)n * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

static char *to_utf8(const wchar_t *w) {
    if (!w) return strdup("");
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 0) return strdup("");
    char *s = malloc((size_t)n);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    return s;
}

static JSValue new_js_wstr(JSContext *ctx, const wchar_t *w) {
    char *u = to_utf8(w);
    JSValue v = JS_NewString(ctx, u);
    free(u);
    return v;
}

static void get_opt_str(JSContext *ctx, JSValueConst o, const char *k, wchar_t **out, const wchar_t *def) {
    JSValue v = JS_GetPropertyStr(ctx, o, k);
    if (JS_IsString(v)) {
        const char *s = JS_ToCString(ctx, v);
        *out = to_wide(s);
        JS_FreeCString(ctx, s);
    } else {
        *out = def ? wcsdup(def) : NULL;
    }
    JS_FreeValue(ctx, v);
}

static int get_opt_int(JSContext *ctx, JSValueConst o, const char *k, int def) {
    JSValue v = JS_GetPropertyStr(ctx, o, k);
    int32_t r = def;
    if (!JS_IsUndefined(v) && !JS_IsNull(v)) JS_ToInt32(ctx, &r, v);
    JS_FreeValue(ctx, v);
    return r;
}

static bool get_opt_bool(JSContext *ctx, JSValueConst o, const char *k, bool def) {
    JSValue v = JS_GetPropertyStr(ctx, o, k);
    bool r = JS_IsUndefined(v) ? def : JS_ToBool(ctx, v);
    JS_FreeValue(ctx, v);
    return r;
}

/* ------------------------------------------------------------------ */
/* Event helpers                                                        */
/* ------------------------------------------------------------------ */

static void node_emit(Win32Node *n, const char *name, int argc, JSValueConst *argv) {
    if (!n || n->destroyed || !n->ctx) return;
    for (Win32Ev *e = n->events; e; e = e->next) {
        if (!strcmp(e->name, name) && JS_IsFunction(n->ctx, e->fn)) {
            JSValue r = JS_Call(n->ctx, e->fn, JS_UNDEFINED, argc, argv);
            if (JS_IsException(r)) oni_report_exception(n->ctx);
            else JS_FreeValue(n->ctx, r);
        }
    }
}

static void node_add_ev(Win32Node *n, const char *name, JSValueConst fn) {
    if (!n || !JS_IsFunction(n->ctx, fn)) return;
    Win32Ev *e = calloc(1, sizeof *e);
    snprintf(e->name, sizeof e->name, "%s", name);
    e->fn = JS_DupValue(n->ctx, fn);
    e->next = n->events;
    n->events = e;
}

static void node_clear_evs(Win32Node *n) {
    Win32Ev *e = n->events;
    while (e) {
        Win32Ev *nx = e->next;
        if (n->ctx) JS_FreeValue(n->ctx, e->fn);
        free(e);
        e = nx;
    }
    n->events = NULL;
}

static Win32Node *find_node_by_id(UINT id) {
    for (Win32Node *n = g_nodes; n; n = n->next) if (n->id == id && !n->destroyed) return n;
    return NULL;
}

static Win32Node *find_node_by_hwnd(HWND h) {
    for (Win32Node *n = g_nodes; n; n = n->next) if (n->hwnd == h && !n->destroyed) return n;
    return NULL;
}

static void invoke_menu_id(UINT id) {
    for (Win32Menu *m = g_menus; m; m = m->next) {
        for (Win32MenuItem *it = m->items; it; it = it->next) {
            if (it->id == id && JS_IsFunction(m->ctx, it->fn)) {
                JSValue r = JS_Call(m->ctx, it->fn, JS_UNDEFINED, 0, NULL);
                if (JS_IsException(r)) oni_report_exception(m->ctx);
                else JS_FreeValue(m->ctx, r);
                return;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Canvas2D <-> Win32 DIB blitting                                      */
/* ------------------------------------------------------------------ */

static void blit_canvas_to_hdc(HDC hdc, int dst_w, int dst_h, JSValueConst canvas_obj) {
    CanvasData *cd = js_canvas_data(canvas_obj);
    if (!cd || !cd->pm || !cd->pm->px) return;
    Pixmap *pm = cd->pm;
    int w = pm->w, h = pm->h;
    if (w <= 0 || h <= 0) return;

    /* Convert premultiplied RGBA (bytes R,G,B,A) -> BGRA for Win32 DIB */
    size_t n = (size_t)w * h;
    uint32_t *bgra = malloc(n * 4);
    if (!bgra) return;
    for (size_t i = 0; i < n; i++) {
        uint32_t p = pm->px[i];
        uint32_t r = p & 0xFFu;
        uint32_t g = (p >> 8) & 0xFFu;
        uint32_t b = (p >> 16) & 0xFFu;
        uint32_t a = (p >> 24) & 0xFFu;
        if (a < 255) {
            uint32_t inv = 255 - a;
            r += inv; g += inv; b += inv;
            if (r > 255) r = 255; if (g > 255) g = 255; if (b > 255) b = 255;
        }
        bgra[i] = b | (g << 8) | (r << 16) | 0xFF000000u;
    }

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof bmi);
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h; /* top-down */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    if (dst_w == w && dst_h == h) {
        SetDIBitsToDevice(hdc, 0, 0, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, bgra, &bmi, DIB_RGB_COLORS);
    } else {
        SetStretchBltMode(hdc, HALFTONE);
        StretchDIBits(hdc, 0, 0, dst_w, dst_h, 0, 0, w, h, bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
    }
    free(bgra);
}

/* ------------------------------------------------------------------ */
/* Window Procedure                                                   */
/* ------------------------------------------------------------------ */

static LRESULT CALLBACK win32_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Win32Node *n = (Win32Node *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!n) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
    case WM_SIZE: {
        JSValue ev = JS_NewObject(n->ctx);
        JS_SetPropertyStr(n->ctx, ev, "width", JS_NewInt32(n->ctx, LOWORD(lParam)));
        JS_SetPropertyStr(n->ctx, ev, "height", JS_NewInt32(n->ctx, HIWORD(lParam)));
        node_emit(n, "resize", 1, &ev);
        JS_FreeValue(n->ctx, ev);
        if (n->kind == W32_CANVAS) InvalidateRect(hwnd, NULL, FALSE);
        break;
    }
    case WM_MOVE: {
        JSValue ev = JS_NewObject(n->ctx);
        JS_SetPropertyStr(n->ctx, ev, "x", JS_NewInt32(n->ctx, (int)(short)LOWORD(lParam)));
        JS_SetPropertyStr(n->ctx, ev, "y", JS_NewInt32(n->ctx, (int)(short)HIWORD(lParam)));
        node_emit(n, "move", 1, &ev);
        JS_FreeValue(n->ctx, ev);
        break;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lParam;
        if (n->min_w > 0) mmi->ptMinTrackSize.x = n->min_w;
        if (n->min_h > 0) mmi->ptMinTrackSize.y = n->min_h;
        if (n->max_w > 0) mmi->ptMaxTrackSize.x = n->max_w;
        if (n->max_h > 0) mmi->ptMaxTrackSize.y = n->max_h;
        return 0;
    }
    case WM_SETCURSOR: {
        if (n->kind == W32_SPLITTER && LOWORD(lParam) == HTCLIENT) {
            SetCursor(LoadCursorW(NULL, n->split_horiz ? IDC_SIZENS : IDC_SIZEWE));
            return TRUE;
        }
        if (n->cursor && LOWORD(lParam) == HTCLIENT) {
            SetCursor(n->cursor);
            return TRUE;
        }
        break;
    }
    case WM_CLOSE: {
        JSValue ev = JS_NewObject(n->ctx);
        JS_SetPropertyStr(n->ctx, ev, "cancel", JS_FALSE);
        node_emit(n, "close", 1, &ev);
        bool cancel = JS_ToBool(n->ctx, JS_GetPropertyStr(n->ctx, ev, "cancel"));
        JS_FreeValue(n->ctx, ev);
        if (cancel) return 0;
        DestroyWindow(hwnd);
        return 0;
    }
    case WM_DESTROY: {
        node_emit(n, "destroy", 0, NULL);
        n->destroyed = true;
        n->hwnd = NULL;
        return 0;
    }
    case WM_PAINT: {
        if (n->kind == W32_CANVAS) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            node_emit(n, "paint", 0, NULL);
            if (!JS_IsUndefined(n->canvas_obj) && !JS_IsNull(n->canvas_obj)) {
                blit_canvas_to_hdc(hdc, rc.right - rc.left, rc.bottom - rc.top, n->canvas_obj);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        break;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HWND ch = (HWND)lParam;
        Win32Node *cn = find_node_by_hwnd(ch);
        if (cn && (cn->has_bg || cn->has_fg)) {
            HDC hdc = (HDC)wParam;
            if (cn->has_fg) SetTextColor(hdc, cn->fg_color);
            if (cn->has_bg) {
                SetBkColor(hdc, cn->bg_color);
                if (!cn->bg_brush) cn->bg_brush = CreateSolidBrush(cn->bg_color);
                return (LRESULT)cn->bg_brush;
            }
            SetBkMode(hdc, TRANSPARENT);
            return (LRESULT)GetStockObject(NULL_BRUSH);
        }
        if (n->dark_mode) {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, RGB(240, 240, 240));
            SetBkColor(hdc, RGB(32, 32, 32));
            if (!n->bg_brush) n->bg_brush = CreateSolidBrush(RGB(32, 32, 32));
            return (LRESULT)n->bg_brush;
        }
        break;
    }
    case WM_ERASEBKGND: {
        if (n->has_bg || n->dark_mode) {
            HDC hdc = (HDC)wParam;
            RECT rc; GetClientRect(hwnd, &rc);
            if (!n->bg_brush) n->bg_brush = CreateSolidBrush(n->has_bg ? n->bg_color : RGB(32, 32, 32));
            FillRect(hdc, &rc, n->bg_brush);
            return 1;
        }
        break;
    }
    case WM_COMMAND: {
        UINT id = LOWORD(wParam);
        UINT code = HIWORD(wParam);
        if (lParam == 0) {
            invoke_menu_id(id);
            return 0;
        }
        Win32Node *tb = find_node_by_hwnd((HWND)lParam);
        if (tb && tb->kind == W32_TOOLBAR) {
            JSValue v = JS_NewInt32(tb->ctx, (int)id);
            node_emit(tb, "click", 1, &v);
            JS_FreeValue(tb->ctx, v);
            invoke_menu_id(id);
            return 0;
        }
        Win32Node *cn = find_node_by_id(id);
        if (cn) {
            if (cn->kind == W32_BUTTON || cn->kind == W32_CHECKBOX || cn->kind == W32_RADIO || cn->kind == W32_LABEL || cn->kind == W32_TOOLBAR) {
                if (code == BN_CLICKED || code == STN_CLICKED) {
                    node_emit(cn, "click", 0, NULL);
                    if (cn->kind == W32_CHECKBOX || cn->kind == W32_RADIO) node_emit(cn, "change", 0, NULL);
                }
            } else if (cn->kind == W32_EDIT && code == EN_CHANGE) {
                node_emit(cn, "change", 0, NULL);
            } else if (cn->kind == W32_COMBO && code == CBN_SELCHANGE) {
                node_emit(cn, "change", 0, NULL);
            } else if (cn->kind == W32_LISTBOX) {
                if (code == LBN_SELCHANGE) node_emit(cn, "change", 0, NULL);
                else if (code == LBN_DBLCLK) node_emit(cn, "dblclick", 0, NULL);
            }
        }
        break;
    }
    case WM_HSCROLL:
    case WM_VSCROLL: {
        HWND ch = (HWND)lParam;
        Win32Node *cn = find_node_by_hwnd(ch);
        if (cn && cn->kind == W32_SLIDER) {
            int pos = (int)SendMessageW(ch, TBM_GETPOS, 0, 0);
            JSValue v = JS_NewInt32(cn->ctx, pos);
            node_emit(cn, "change", 1, &v);
            JS_FreeValue(cn->ctx, v);
        } else if (cn && cn->kind == W32_SCROLLBAR) {
            SCROLLINFO si; si.cbSize = sizeof si; si.fMask = SIF_ALL;
            GetScrollInfo(ch, SB_CTL, &si);
            int pos = si.nPos;
            switch (LOWORD(wParam)) {
            case SB_LINEUP: pos -= 1; break;
            case SB_LINEDOWN: pos += 1; break;
            case SB_PAGEUP: pos -= (int)(si.nPage > 0 ? si.nPage : 10); break;
            case SB_PAGEDOWN: pos += (int)(si.nPage > 0 ? si.nPage : 10); break;
            case SB_THUMBTRACK: case SB_THUMBPOSITION: pos = si.nTrackPos; break;
            }
            if (pos < si.nMin) pos = si.nMin;
            if (pos > si.nMax) pos = si.nMax;
            if (pos != si.nPos) {
                si.fMask = SIF_POS; si.nPos = pos;
                SetScrollInfo(ch, SB_CTL, &si, TRUE);
                JSValue v = JS_NewInt32(cn->ctx, pos);
                node_emit(cn, "change", 1, &v);
                JS_FreeValue(cn->ctx, v);
            }
        }
        break;
    }
    case WM_NOTIFY: {
        LPNMHDR nm = (LPNMHDR)lParam;
        Win32Node *cn = find_node_by_hwnd(nm->hwndFrom);
        if (cn) {
            if (cn->kind == W32_TAB && nm->code == TCN_SELCHANGE) {
                int idx = TabCtrl_GetCurSel(cn->hwnd);
                JSValue v = JS_NewInt32(cn->ctx, idx);
                node_emit(cn, "change", 1, &v);
                JS_FreeValue(cn->ctx, v);
            } else if (cn->kind == W32_LISTVIEW) {
                if (nm->code == LVN_ITEMCHANGED) {
                    LPNMLISTVIEW lv = (LPNMLISTVIEW)lParam;
                    if ((lv->uChanged & LVIF_STATE) && ((lv->uNewState ^ lv->uOldState) & LVIS_SELECTED)) {
                        JSValue v = JS_NewInt32(cn->ctx, lv->iItem);
                        node_emit(cn, "select", 1, &v);
                        JS_FreeValue(cn->ctx, v);
                    }
                } else if (nm->code == NM_DBLCLK) {
                    LPNMITEMACTIVATE ia = (LPNMITEMACTIVATE)lParam;
                    JSValue v = JS_NewInt32(cn->ctx, ia->iItem);
                    node_emit(cn, "dblclick", 1, &v);
                    JS_FreeValue(cn->ctx, v);
                } else if (nm->code == LVN_COLUMNCLICK) {
                    LPNMLISTVIEW lv = (LPNMLISTVIEW)lParam;
                    JSValue v = JS_NewInt32(cn->ctx, lv->iSubItem);
                    node_emit(cn, "columnclick", 1, &v);
                    JS_FreeValue(cn->ctx, v);
                }
            } else if (cn->kind == W32_TREEVIEW) {
                if (nm->code == TVN_SELCHANGEDW) node_emit(cn, "select", 0, NULL);
                else if (nm->code == NM_DBLCLK) node_emit(cn, "dblclick", 0, NULL);
            } else if (cn->kind == W32_LINK && (nm->code == NM_CLICK || nm->code == NM_RETURN)) {
                PNMLINK lnk = (PNMLINK)lParam;
                JSValue ev = new_js_wstr(cn->ctx, lnk->item.szUrl);
                node_emit(cn, "click", 1, &ev);
                JS_FreeValue(cn->ctx, ev);
            } else if (cn->kind == W32_DTP && nm->code == DTN_DATETIMECHANGE) {
                node_emit(cn, "change", 0, NULL);
            } else if (cn->kind == W32_UPDOWN && nm->code == UDN_DELTAPOS) {
                node_emit(cn, "change", 0, NULL);
            } else if (cn->kind == W32_MONTHCAL && nm->code == MCN_SELECT) {
                node_emit(cn, "select", 0, NULL);
            } else if (cn->kind == W32_HEADER && nm->code == HDN_ITEMCLICKW) {
                LPNMHEADERW hd = (LPNMHEADERW)lParam;
                JSValue v = JS_NewInt32(cn->ctx, hd->iItem);
                node_emit(cn, "itemclick", 1, &v);
                JS_FreeValue(cn->ctx, v);
            } else if (cn->kind == W32_RICHEDIT && nm->code == EN_LINK) {
                ENLINK *el = (ENLINK *)lParam;
                if (el->msg == WM_LBUTTONUP) node_emit(cn, "link", 0, NULL);
            }
        }
        break;
    }
    case WM_KEYDOWN: case WM_KEYUP: {
        JSValue ev = JS_NewObject(n->ctx);
        JS_SetPropertyStr(n->ctx, ev, "vk", JS_NewInt32(n->ctx, (int)wParam));
        JS_SetPropertyStr(n->ctx, ev, "repeat", JS_NewBool(n->ctx, (lParam & 0x40000000) != 0));
        node_emit(n, msg == WM_KEYDOWN ? "keydown" : "keyup", 1, &ev);
        JS_FreeValue(n->ctx, ev);
        break;
    }
    case WM_CHAR: {
        wchar_t wc[2] = { (wchar_t)wParam, 0 };
        JSValue s = new_js_wstr(n->ctx, wc);
        node_emit(n, "char", 1, &s);
        JS_FreeValue(n->ctx, s);
        break;
    }
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
    case WM_MOUSEMOVE: {
        if (n->kind == W32_SPLITTER) {
            if (msg == WM_LBUTTONDOWN) { n->split_dragging = true; SetCapture(hwnd); }
            else if (msg == WM_LBUTTONUP && n->split_dragging) { n->split_dragging = false; ReleaseCapture(); }
            else if (msg == WM_MOUSEMOVE && n->split_dragging) {
                POINT pt = { (short)LOWORD(lParam), (short)HIWORD(lParam) };
                ClientToScreen(hwnd, &pt);
                HWND par = GetParent(hwnd);
                if (par) ScreenToClient(par, &pt);
                JSValue v = JS_NewInt32(n->ctx, n->split_horiz ? pt.y : pt.x);
                node_emit(n, "drag", 1, &v);
                JS_FreeValue(n->ctx, v);
            }
        }
        const char *ename = msg == WM_MOUSEMOVE ? "mousemove" :
            (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN || msg == WM_MBUTTONDOWN) ? "mousedown" : "mouseup";
        int btn = (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP) ? 2 :
                  (msg == WM_MBUTTONDOWN || msg == WM_MBUTTONUP) ? 1 : 0;
        JSValue ev = JS_NewObject(n->ctx);
        JS_SetPropertyStr(n->ctx, ev, "x", JS_NewInt32(n->ctx, (int)(short)LOWORD(lParam)));
        JS_SetPropertyStr(n->ctx, ev, "y", JS_NewInt32(n->ctx, (int)(short)HIWORD(lParam)));
        JS_SetPropertyStr(n->ctx, ev, "button", JS_NewInt32(n->ctx, btn));
        node_emit(n, ename, 1, &ev);
        JS_FreeValue(n->ctx, ev);
        break;
    }
    case WM_MOUSEWHEEL: {
        JSValue ev = JS_NewObject(n->ctx);
        JS_SetPropertyStr(n->ctx, ev, "delta", JS_NewInt32(n->ctx, GET_WHEEL_DELTA_WPARAM(wParam)));
        node_emit(n, "wheel", 1, &ev);
        JS_FreeValue(n->ctx, ev);
        break;
    }
    case WM_SETFOCUS: node_emit(n, "focus", 0, NULL); break;
    case WM_KILLFOCUS: node_emit(n, "blur", 0, NULL); break;
    case WM_TIMER: {
        JSValue v = JS_NewInt32(n->ctx, (int)wParam);
        node_emit(n, "timer", 1, &v);
        JS_FreeValue(n->ctx, v);
        break;
    }
    case WM_HOTKEY: {
        JSValue v = JS_NewInt32(n->ctx, (int)wParam);
        node_emit(n, "hotkey", 1, &v);
        JS_FreeValue(n->ctx, v);
        break;
    }
    case WM_DROPFILES: {
        HDROP drop = (HDROP)wParam;
        UINT cnt = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
        JSValue arr = JS_NewArray(n->ctx);
        for (UINT i = 0; i < cnt; i++) {
            UINT len = DragQueryFileW(drop, i, NULL, 0);
            wchar_t *buf = malloc((size_t)(len + 1) * sizeof(wchar_t));
            DragQueryFileW(drop, i, buf, len + 1);
            JS_SetPropertyUint32(n->ctx, arr, i, new_js_wstr(n->ctx, buf));
            free(buf);
        }
        DragFinish(drop);
        node_emit(n, "dropfiles", 1, &arr);
        JS_FreeValue(n->ctx, arr);
        return 0;
    }
    case WM_ONI_TRAY: {
        UINT uid = (UINT)wParam;
        UINT evmsg = LOWORD(lParam);
        for (Win32Tray *tr = g_trays; tr; tr = tr->next) {
            if (tr->uid == uid && tr->active) {
                if (evmsg == WM_LBUTTONUP || evmsg == WM_LBUTTONDBLCLK) {
                    if (JS_IsFunction(tr->ctx, tr->on_click)) {
                        JSValue r = JS_Call(tr->ctx, tr->on_click, JS_UNDEFINED, 0, NULL);
                        if (JS_IsException(r)) oni_report_exception(tr->ctx); else JS_FreeValue(tr->ctx, r);
                    }
                } else if (evmsg == WM_RBUTTONUP || evmsg == WM_CONTEXTMENU) {
                    if (JS_IsFunction(tr->ctx, tr->on_rclick)) {
                        JSValue r = JS_Call(tr->ctx, tr->on_rclick, JS_UNDEFINED, 0, NULL);
                        if (JS_IsException(r)) oni_report_exception(tr->ctx); else JS_FreeValue(tr->ctx, r);
                    }
                    if (tr->popup_menu) {
                        POINT pt; GetCursorPos(&pt);
                        SetForegroundWindow(tr->hwnd);
                        TrackPopupMenu(tr->popup_menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, tr->hwnd, NULL);
                        PostMessageW(tr->hwnd, WM_NULL, 0, 0);
                    }
                }
                break;
            }
        }
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

/* ------------------------------------------------------------------ */
/* Initialization & Message Pump                                        */
/* ------------------------------------------------------------------ */

static void ensure_init(void) {
    if (g_inited) return;
    g_inited = true;

    /* Per-monitor v2 DPI awareness */
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        typedef BOOL(WINAPI * SetDpiCtxFn)(HANDLE);
        SetDpiCtxFn fn = (SetDpiCtxFn)(void *)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (fn) fn((HANDLE)(intptr_t)-4);
    }

    /* Enable ComCtl32 v6 via activation context manifest in %TEMP% */
    wchar_t tmpdir[MAX_PATH], mpath[MAX_PATH];
    if (GetTempPathW(MAX_PATH, tmpdir)) {
        swprintf(mpath, MAX_PATH, L"%sonijs_comctl6.manifest", tmpdir);
        FILE *f = _wfopen(mpath, L"wb");
        if (f) {
            const char *xml =
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\">\n"
                "<dependency><dependentAssembly>\n"
                "<assemblyIdentity type=\"win32\" name=\"Microsoft.Windows.Common-Controls\" "
                "version=\"6.0.0.0\" processorArchitecture=\"*\" publicKeyToken=\"6595b64144ccf1df\" language=\"*\"/>\n"
                "</dependentAssembly></dependency></assembly>\n";
            fwrite(xml, 1, strlen(xml), f);
            fclose(f);
            ACTCTXW act; memset(&act, 0, sizeof act);
            act.cbSize = sizeof act;
            act.lpSource = mpath;
            g_actctx = CreateActCtxW(&act);
            if (g_actctx != INVALID_HANDLE_VALUE) {
                ULONG_PTR cookie = 0;
                ActivateActCtx(g_actctx, &cookie);
            }
        }
    }

    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_LISTVIEW_CLASSES |
        ICC_TREEVIEW_CLASSES | ICC_TAB_CLASSES | ICC_PROGRESS_CLASS | ICC_DATE_CLASSES | ICC_LINK_CLASS | ICC_UPDOWN_CLASS };
    InitCommonControlsEx(&icc);
    OleInitialize(NULL);

    WNDCLASSEXW wc; memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = win32_wndproc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"OniJSWin32Window";
    RegisterClassExW(&wc);

    NONCLIENTMETRICSW ncm; memset(&ncm, 0, sizeof ncm);
    ncm.cbSize = sizeof ncm;
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0)) {
        g_default_font = CreateFontIndirectW(&ncm.lfMessageFont);
    } else {
        g_default_font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    }
}

bool js_win32_has_windows(void) {
    for (Win32Node *n = g_nodes; n; n = n->next) {
        if (n->is_toplevel && !n->destroyed && n->hwnd && IsWindowVisible(n->hwnd)) return true;
    }
    return false;
}

void js_win32_pump_messages(void) {
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            if (g_oni) { g_oni->quit = true; g_oni->exit_code = (int)msg.wParam; }
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

/* ------------------------------------------------------------------ */
/* Node lifecycle & creation                                            */
/* ------------------------------------------------------------------ */

static void fin_node(JSRuntime *rt, JSValue v) {
    (void)rt;
    Win32Node *n = JS_GetOpaque(v, CLS_W32_NODE);
    if (!n) return;
    /* Keep node alive in g_nodes until shutdown if hwnd is still active, or clear JS ctx refs on shutdown */
    (void)n;
}

static Win32Node *alloc_node(JSContext *ctx, HWND hwnd, int kind, UINT id, bool toplevel) {
    Win32Node *n = calloc(1, sizeof *n);
    n->hwnd = hwnd; n->kind = kind; n->id = id; n->ctx = ctx; n->is_toplevel = toplevel;
    n->canvas_obj = JS_UNDEFINED;
    n->next = g_nodes; g_nodes = n;
    if (toplevel) SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)n);
    if (g_default_font && !toplevel) SendMessageW(hwnd, WM_SETFONT, (WPARAM)g_default_font, TRUE);
    return n;
}

static JSValue wrap_node(JSContext *ctx, Win32Node *n) {
    if (!n) return JS_NULL;
    JSValue o = JS_NewObjectProtoClass(ctx, g_proto_node, CLS_W32_NODE);
    JS_SetOpaque(o, n);
    return o;
}

static Win32Node *get_node(JSValueConst v) {
    Win32Node *n = JS_GetOpaque(v, CLS_W32_NODE);
    return (n && !n->destroyed && n->hwnd) ? n : NULL;
}

static void apply_dwm_attrs(Win32Node *n, bool dark, int backdrop, int corner) {
    if (!n || !n->hwnd) return;
    BOOL d = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(n->hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &d, sizeof d);
    if (backdrop >= 0) DwmSetWindowAttribute(n->hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof backdrop);
    if (corner >= 0) DwmSetWindowAttribute(n->hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof corner);
    n->dark_mode = dark;
    InvalidateRect(n->hwnd, NULL, TRUE);
}

/* ------------------------------------------------------------------ */
/* System / App functions                                               */
/* ------------------------------------------------------------------ */

static JSValue w_init(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { ensure_init(); return JS_TRUE; }
static JSValue w_pump(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { js_win32_pump_messages(); return JS_UNDEFINED; }
static JSValue w_run(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (g_oni && g_oni->quit) break;
    }
    return JS_NewInt32(ctx, (int)msg.wParam);
}
static JSValue w_quit(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t c = 0; if (argc > 0) JS_ToInt32(ctx, &c, argv[0]);
    PostQuitMessage(c);
    if (g_oni) { g_oni->quit = true; g_oni->exit_code = c; }
    return JS_UNDEFINED;
}
static JSValue w_get_dpi(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    Win32Node *n = argc > 0 ? get_node(argv[0]) : NULL;
    if (n) {
        HMODULE u32 = GetModuleHandleW(L"user32.dll");
        if (u32) {
            typedef UINT(WINAPI * GetDpiWinFn)(HWND);
            GetDpiWinFn fn = (GetDpiWinFn)(void *)GetProcAddress(u32, "GetDpiForWindow");
            if (fn) return JS_NewInt32(ctx, (int)fn(n->hwnd));
        }
    }
    HDC hdc = GetDC(NULL);
    int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
    ReleaseDC(NULL, hdc);
    return JS_NewInt32(ctx, dpi);
}
static JSValue w_get_screen(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "width", JS_NewInt32(ctx, GetSystemMetrics(SM_CXSCREEN)));
    JS_SetPropertyStr(ctx, o, "height", JS_NewInt32(ctx, GetSystemMetrics(SM_CYSCREEN)));
    return o;
}
static JSValue w_get_work_area(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    RECT rc; SystemParametersInfoW(SPI_GETWORKAREA, 0, &rc, 0);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, rc.left));
    JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, rc.top));
    JS_SetPropertyStr(ctx, o, "width", JS_NewInt32(ctx, rc.right - rc.left));
    JS_SetPropertyStr(ctx, o, "height", JS_NewInt32(ctx, rc.bottom - rc.top));
    return o;
}
static JSValue w_is_dark(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    DWORD val = 1, sz = sizeof val;
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &val, &sz);
    return JS_NewBool(ctx, val == 0);
}
static JSValue w_shell_exec(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *op = JS_IsNull(argv[0]) || JS_IsUndefined(argv[0]) ? "open" : JS_ToCString(ctx, argv[0]);
    const char *file = JS_ToCString(ctx, argv[1]);
    const char *params = argc > 2 && JS_IsString(argv[2]) ? JS_ToCString(ctx, argv[2]) : NULL;
    const char *dir = argc > 3 && JS_IsString(argv[3]) ? JS_ToCString(ctx, argv[3]) : NULL;
    int32_t show = SW_SHOWNORMAL; if (argc > 4) JS_ToInt32(ctx, &show, argv[4]);
    wchar_t *wop = to_wide(op), *wfile = to_wide(file), *wpar = params ? to_wide(params) : NULL, *wdir = dir ? to_wide(dir) : NULL;
    INT_PTR r = (INT_PTR)ShellExecuteW(NULL, wop, wfile, wpar, wdir, show);
    free(wop); free(wfile); free(wpar); free(wdir);
    if (!JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) JS_FreeCString(ctx, op);
    JS_FreeCString(ctx, file);
    if (params) JS_FreeCString(ctx, params);
    if (dir) JS_FreeCString(ctx, dir);
    return JS_NewBool(ctx, r > 32);
}
static JSValue w_beep(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t tp = MB_OK; if (argc > 0) JS_ToUint32(ctx, &tp, argv[0]);
    return JS_NewBool(ctx, MessageBeep(tp));
}
static JSValue w_play_sound(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_IsString(argv[0]) ? JS_ToCString(ctx, argv[0]) : NULL;
    uint32_t fl = SND_ASYNC | SND_FILENAME; if (argc > 1) JS_ToUint32(ctx, &fl, argv[1]);
    wchar_t *ws = s ? to_wide(s) : NULL;
    BOOL ok = PlaySoundW(ws, NULL, fl);
    free(ws); if (s) JS_FreeCString(ctx, s);
    return JS_NewBool(ctx, ok);
}

/* ------------------------------------------------------------------ */
/* Window & Control Creation                                          */
/* ------------------------------------------------------------------ */

typedef struct { int target_idx; int cur_idx; RECT work; RECT mon; bool found; } MonFind;
static BOOL CALLBACK enum_mon_cb(HMONITOR hm, HDC hdc, LPRECT lprc, LPARAM data) {
    (void)hdc; (void)lprc;
    MonFind *mf = (MonFind *)data;
    if (mf->cur_idx == mf->target_idx) {
        MONITORINFO mi; mi.cbSize = sizeof mi;
        if (GetMonitorInfoW(hm, &mi)) { mf->work = mi.rcWork; mf->mon = mi.rcMonitor; mf->found = true; }
        return FALSE;
    }
    mf->cur_idx++;
    return TRUE;
}

static bool get_monitor_rects(HWND hwnd, int mon_idx, RECT *work, RECT *mon) {
    if (mon_idx >= 0) {
        MonFind mf = { mon_idx, 0, {0}, {0}, false };
        EnumDisplayMonitors(NULL, NULL, enum_mon_cb, (LPARAM)&mf);
        if (mf.found) { *work = mf.work; *mon = mf.mon; return true; }
    }
    HMONITOR hm = hwnd ? MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST) : MonitorFromPoint((POINT){0,0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi; mi.cbSize = sizeof mi;
    if (GetMonitorInfoW(hm, &mi)) { *work = mi.rcWork; *mon = mi.rcMonitor; return true; }
    return false;
}

static void node_center(Win32Node *n, HWND parent_hwnd, int mon_idx) {
    if (!n || !n->hwnd) return;
    RECT wrc; GetWindowRect(n->hwnd, &wrc);
    int ww = wrc.right - wrc.left, wh = wrc.bottom - wrc.top;
    RECT area, mon;
    if (parent_hwnd && IsWindow(parent_hwnd)) GetWindowRect(parent_hwnd, &area);
    else if (!get_monitor_rects(n->hwnd, mon_idx, &area, &mon)) SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    int x = area.left + ((area.right - area.left) - ww) / 2;
    int y = area.top + ((area.bottom - area.top) - wh) / 2;
    SetWindowPos(n->hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void node_set_fullscreen(Win32Node *n, bool fs) {
    if (!n || !n->hwnd || n->fullscreen == fs) return;
    if (fs) {
        n->fs_prev_style = (DWORD)GetWindowLongW(n->hwnd, GWL_STYLE);
        n->fs_prev_ex = (DWORD)GetWindowLongW(n->hwnd, GWL_EXSTYLE);
        n->fs_prev_place.length = sizeof n->fs_prev_place;
        GetWindowPlacement(n->hwnd, &n->fs_prev_place);
        RECT work, mon;
        if (get_monitor_rects(n->hwnd, -1, &work, &mon)) {
            SetWindowLongW(n->hwnd, GWL_STYLE, (LONG)(n->fs_prev_style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
            SetWindowPos(n->hwnd, HWND_TOP, mon.left, mon.top, mon.right - mon.left, mon.bottom - mon.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
        n->fullscreen = true;
    } else {
        SetWindowLongW(n->hwnd, GWL_STYLE, (LONG)n->fs_prev_style);
        SetWindowLongW(n->hwnd, GWL_EXSTYLE, (LONG)n->fs_prev_ex);
        SetWindowPlacement(n->hwnd, &n->fs_prev_place);
        SetWindowPos(n->hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        n->fullscreen = false;
    }
}

static JSValue w_create_window(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    JSValueConst o = argc > 0 && JS_IsObject(argv[0]) ? argv[0] : JS_UNDEFINED;
    wchar_t *title = NULL; get_opt_str(ctx, o, "title", &title, L"OniJS Window");
    int w = get_opt_int(ctx, o, "width", 600);
    int h = get_opt_int(ctx, o, "height", 420);
    int x = get_opt_int(ctx, o, "x", CW_USEDEFAULT);
    int y = get_opt_int(ctx, o, "y", CW_USEDEFAULT);
    bool resizable = get_opt_bool(ctx, o, "resizable", true);
    bool borderless = get_opt_bool(ctx, o, "borderless", false);
    bool topmost = get_opt_bool(ctx, o, "topmost", false);
    bool tool = get_opt_bool(ctx, o, "toolWindow", false);
    bool dark = get_opt_bool(ctx, o, "darkMode", false);
    bool show = get_opt_bool(ctx, o, "show", true);
    bool maxd = get_opt_bool(ctx, o, "maximized", false);
    bool mind = get_opt_bool(ctx, o, "minimized", false);
    bool center = get_opt_bool(ctx, o, "center", false);
    bool fs = get_opt_bool(ctx, o, "fullscreen", false);

    DWORD style = borderless ? (WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU) : WS_OVERLAPPEDWINDOW;
    if (!resizable && !borderless) style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    if (maxd) style |= WS_MAXIMIZE;
    if (mind) style |= WS_MINIMIZE;
    DWORD ex = 0;
    if (topmost) ex |= WS_EX_TOPMOST;
    if (tool) ex |= WS_EX_TOOLWINDOW;

    RECT rc = { 0, 0, w, h };
    AdjustWindowRectEx(&rc, style, FALSE, ex);
    HWND hwnd = CreateWindowExW(ex, L"OniJSWin32Window", title, style, x, y,
                                rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, GetModuleHandleW(NULL), NULL);
    free(title);
    if (!hwnd) return JS_NULL;
    Win32Node *n = alloc_node(ctx, hwnd, W32_WINDOW, 0, true);
    n->min_w = get_opt_int(ctx, o, "minWidth", 0);
    n->min_h = get_opt_int(ctx, o, "minHeight", 0);
    n->max_w = get_opt_int(ctx, o, "maxWidth", 0);
    n->max_h = get_opt_int(ctx, o, "maxHeight", 0);
    if (dark) apply_dwm_attrs(n, true, -1, -1);

    JSValue bd = JS_GetPropertyStr(ctx, o, "backdrop");
    if (JS_IsString(bd)) {
        const char *s = JS_ToCString(ctx, bd);
        int b = !strcmp(s, "mica") ? 2 : !strcmp(s, "acrylic") ? 3 : !strcmp(s, "tabbed") ? 4 : 1;
        apply_dwm_attrs(n, dark, b, -1);
        JS_FreeCString(ctx, s);
    }
    JS_FreeValue(ctx, bd);

    if (center) node_center(n, NULL, -1);
    if (fs) node_set_fullscreen(n, true);
    if (show) { ShowWindow(hwnd, maxd ? SW_SHOWMAXIMIZED : mind ? SW_SHOWMINIMIZED : SW_SHOW); UpdateWindow(hwnd); }
    return wrap_node(ctx, n);
}

static HWND get_parent_hwnd(JSValueConst v) { Win32Node *n = get_node(v); return n ? n->hwnd : NULL; }

static JSValue create_ctrl_common(JSContext *ctx, HWND parent, const wchar_t *cls, const wchar_t *text,
                                  DWORD style, DWORD ex, int x, int y, int w, int h, int kind) {
    ensure_init();
    UINT id = g_next_id++;
    HWND hw = CreateWindowExW(ex, cls, text ? text : L"", style | WS_CHILD | WS_VISIBLE,
                              x, y, w, h, parent, (HMENU)(UINT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (!hw) return JS_NULL;
    return wrap_node(ctx, alloc_node(ctx, hw, kind, id, false));
}

static JSValue w_create_button(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"Button");
    DWORD st = WS_TABSTOP | (get_opt_bool(ctx, o, "default", false) ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
    JSValue r = create_ctrl_common(ctx, p, L"BUTTON", txt, st, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 100), get_opt_int(ctx, o, "height", 28), W32_BUTTON);
    free(txt); return r;
}

static JSValue w_create_checkbox(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"CheckBox");
    JSValue r = create_ctrl_common(ctx, p, L"BUTTON", txt, WS_TABSTOP | BS_AUTOCHECKBOX, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 120), get_opt_int(ctx, o, "height", 24), W32_CHECKBOX);
    free(txt);
    Win32Node *n = get_node(r);
    if (n && get_opt_bool(ctx, o, "checked", false)) SendMessageW(n->hwnd, BM_SETCHECK, BST_CHECKED, 0);
    return r;
}

static JSValue w_create_radio(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"Radio");
    DWORD st = WS_TABSTOP | BS_AUTORADIOBUTTON | (get_opt_bool(ctx, o, "group", false) ? WS_GROUP : 0);
    JSValue r = create_ctrl_common(ctx, p, L"BUTTON", txt, st, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 120), get_opt_int(ctx, o, "height", 24), W32_RADIO);
    free(txt);
    Win32Node *n = get_node(r);
    if (n && get_opt_bool(ctx, o, "checked", false)) SendMessageW(n->hwnd, BM_SETCHECK, BST_CHECKED, 0);
    return r;
}

static JSValue w_create_groupbox(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"");
    JSValue r = create_ctrl_common(ctx, p, L"BUTTON", txt, BS_GROUPBOX, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 200), get_opt_int(ctx, o, "height", 120), W32_GROUPBOX);
    free(txt); return r;
}

static JSValue w_create_label(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"Label");
    DWORD st = SS_NOTIFY;
    JSValue al = JS_GetPropertyStr(ctx, o, "align");
    if (JS_IsString(al)) {
        const char *s = JS_ToCString(ctx, al);
        if (!strcmp(s, "center")) st |= SS_CENTER;
        else if (!strcmp(s, "right")) st |= SS_RIGHT;
        JS_FreeCString(ctx, s);
    }
    JS_FreeValue(ctx, al);
    JSValue r = create_ctrl_common(ctx, p, L"STATIC", txt, st, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 120), get_opt_int(ctx, o, "height", 20), W32_LABEL);
    free(txt); return r;
}

static JSValue w_create_link(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"<a href=\"https://example.com\">Link</a>");
    JSValue r = create_ctrl_common(ctx, p, WC_LINK, txt, WS_TABSTOP, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 160), get_opt_int(ctx, o, "height", 22), W32_LINK);
    free(txt); return r;
}

static JSValue w_create_edit(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"");
    bool multi = get_opt_bool(ctx, o, "multiline", false);
    DWORD st = WS_TABSTOP | ES_AUTOHSCROLL | (multi ? (ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL) : 0) |
               (get_opt_bool(ctx, o, "password", false) ? ES_PASSWORD : 0) |
               (get_opt_bool(ctx, o, "readonly", false) ? ES_READONLY : 0) |
               (get_opt_bool(ctx, o, "number", false) ? ES_NUMBER : 0);
    JSValue r = create_ctrl_common(ctx, p, L"EDIT", txt, st, WS_EX_CLIENTEDGE,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 180), get_opt_int(ctx, o, "height", multi ? 90 : 24), W32_EDIT);
    free(txt);
    Win32Node *n = get_node(r);
    if (n) {
        wchar_t *ph = NULL; get_opt_str(ctx, o, "placeholder", &ph, NULL);
        if (ph) { SendMessageW(n->hwnd, EM_SETCUEBANNER, TRUE, (LPARAM)ph); free(ph); }
    }
    return r;
}

static JSValue w_create_combo(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    DWORD st = WS_TABSTOP | WS_VSCROLL | (get_opt_bool(ctx, o, "editable", false) ? CBS_DROPDOWN : CBS_DROPDOWNLIST);
    JSValue r = create_ctrl_common(ctx, p, L"COMBOBOX", L"", st, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 160), get_opt_int(ctx, o, "height", 200), W32_COMBO);
    Win32Node *n = get_node(r);
    if (n) {
        JSValue items = JS_GetPropertyStr(ctx, o, "items");
        if (JS_IsArray(items)) {
            JSValue jl = JS_GetPropertyStr(ctx, items, "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, jl); JS_FreeValue(ctx, jl);
            for (uint32_t i = 0; i < len; i++) {
                JSValue it = JS_GetPropertyUint32(ctx, items, i);
                const char *s = JS_ToCString(ctx, it);
                wchar_t *ws = to_wide(s);
                SendMessageW(n->hwnd, CB_ADDSTRING, 0, (LPARAM)ws);
                free(ws); JS_FreeCString(ctx, s); JS_FreeValue(ctx, it);
            }
        }
        JS_FreeValue(ctx, items);
        int sel = get_opt_int(ctx, o, "selectedIndex", 0);
        SendMessageW(n->hwnd, CB_SETCURSEL, (WPARAM)sel, 0);
    }
    return r;
}

static JSValue w_create_listbox(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    DWORD st = WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | (get_opt_bool(ctx, o, "multiSelect", false) ? LBS_MULTIPLESEL | LBS_EXTENDEDSEL : 0);
    JSValue r = create_ctrl_common(ctx, p, L"LISTBOX", L"", st, WS_EX_CLIENTEDGE,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 160), get_opt_int(ctx, o, "height", 120), W32_LISTBOX);
    Win32Node *n = get_node(r);
    if (n) {
        JSValue items = JS_GetPropertyStr(ctx, o, "items");
        if (JS_IsArray(items)) {
            JSValue jl = JS_GetPropertyStr(ctx, items, "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, jl); JS_FreeValue(ctx, jl);
            for (uint32_t i = 0; i < len; i++) {
                JSValue it = JS_GetPropertyUint32(ctx, items, i);
                const char *s = JS_ToCString(ctx, it);
                wchar_t *ws = to_wide(s);
                SendMessageW(n->hwnd, LB_ADDSTRING, 0, (LPARAM)ws);
                free(ws); JS_FreeCString(ctx, s); JS_FreeValue(ctx, it);
            }
        }
        JS_FreeValue(ctx, items);
    }
    return r;
}

static JSValue w_create_listview(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    DWORD st = WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | (get_opt_bool(ctx, o, "multiSelect", false) ? 0 : LVS_SINGLESEL);
    JSValue r = create_ctrl_common(ctx, p, WC_LISTVIEWW, L"", st, WS_EX_CLIENTEDGE,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 300), get_opt_int(ctx, o, "height", 180), W32_LISTVIEW);
    Win32Node *n = get_node(r);
    if (n) {
        DWORD ex = LVS_EX_DOUBLEBUFFER;
        if (get_opt_bool(ctx, o, "fullRowSelect", true)) ex |= LVS_EX_FULLROWSELECT;
        if (get_opt_bool(ctx, o, "gridLines", true)) ex |= LVS_EX_GRIDLINES;
        if (get_opt_bool(ctx, o, "checkboxes", false)) ex |= LVS_EX_CHECKBOXES;
        ListView_SetExtendedListViewStyle(n->hwnd, ex);
        SetWindowTheme(n->hwnd, L"Explorer", NULL);
        JSValue cols = JS_GetPropertyStr(ctx, o, "columns");
        if (JS_IsArray(cols)) {
            JSValue jl = JS_GetPropertyStr(ctx, cols, "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, jl); JS_FreeValue(ctx, jl);
            for (uint32_t i = 0; i < len; i++) {
                JSValue c = JS_GetPropertyUint32(ctx, cols, i);
                wchar_t *ct = NULL; int cw = 100;
                if (JS_IsString(c)) { const char *s = JS_ToCString(ctx, c); ct = to_wide(s); JS_FreeCString(ctx, s); }
                else if (JS_IsObject(c)) { get_opt_str(ctx, c, "text", &ct, L"Col"); cw = get_opt_int(ctx, c, "width", 100); }
                LVCOLUMNW lvc; memset(&lvc, 0, sizeof lvc);
                lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
                lvc.cx = cw; lvc.pszText = ct; lvc.iSubItem = (int)i;
                ListView_InsertColumn(n->hwnd, (int)i, &lvc);
                free(ct); JS_FreeValue(ctx, c);
            }
        }
        JS_FreeValue(ctx, cols);
    }
    return r;
}

static JSValue w_create_treeview(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    DWORD st = WS_TABSTOP | TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_SHOWSELALWAYS;
    JSValue r = create_ctrl_common(ctx, p, WC_TREEVIEWW, L"", st, WS_EX_CLIENTEDGE,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 200), get_opt_int(ctx, o, "height", 200), W32_TREEVIEW);
    Win32Node *n = get_node(r);
    if (n) SetWindowTheme(n->hwnd, L"Explorer", NULL);
    return r;
}

static JSValue w_create_tab(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    JSValue r = create_ctrl_common(ctx, p, WC_TABCONTROLW, L"", WS_TABSTOP | WS_CLIPSIBLINGS, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 300), get_opt_int(ctx, o, "height", 200), W32_TAB);
    Win32Node *n = get_node(r);
    if (n) {
        JSValue tabs = JS_GetPropertyStr(ctx, o, "tabs");
        if (JS_IsArray(tabs)) {
            JSValue jl = JS_GetPropertyStr(ctx, tabs, "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, jl); JS_FreeValue(ctx, jl);
            for (uint32_t i = 0; i < len; i++) {
                JSValue it = JS_GetPropertyUint32(ctx, tabs, i);
                const char *s = JS_ToCString(ctx, it); wchar_t *ws = to_wide(s);
                TCITEMW ti; memset(&ti, 0, sizeof ti); ti.mask = TCIF_TEXT; ti.pszText = ws;
                TabCtrl_InsertItem(n->hwnd, (int)i, &ti);
                free(ws); JS_FreeCString(ctx, s); JS_FreeValue(ctx, it);
            }
        }
        JS_FreeValue(ctx, tabs);
    }
    return r;
}

static JSValue w_create_progress(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    DWORD st = PBS_SMOOTH | (get_opt_bool(ctx, o, "marquee", false) ? PBS_MARQUEE : 0);
    JSValue r = create_ctrl_common(ctx, p, PROGRESS_CLASSW, L"", st, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 200), get_opt_int(ctx, o, "height", 20), W32_PROGRESS);
    Win32Node *n = get_node(r);
    if (n) {
        int mn = get_opt_int(ctx, o, "min", 0), mx = get_opt_int(ctx, o, "max", 100);
        SendMessageW(n->hwnd, PBM_SETRANGE32, mn, mx);
        SendMessageW(n->hwnd, PBM_SETPOS, get_opt_int(ctx, o, "value", 0), 0);
        if (st & PBS_MARQUEE) SendMessageW(n->hwnd, PBM_SETMARQUEE, TRUE, 30);
    }
    return r;
}

static JSValue w_create_slider(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    DWORD st = WS_TABSTOP | TBS_AUTOTICKS | (get_opt_bool(ctx, o, "vertical", false) ? TBS_VERT : TBS_HORZ);
    JSValue r = create_ctrl_common(ctx, p, TRACKBAR_CLASSW, L"", st, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 200), get_opt_int(ctx, o, "height", 32), W32_SLIDER);
    Win32Node *n = get_node(r);
    if (n) {
        int mn = get_opt_int(ctx, o, "min", 0), mx = get_opt_int(ctx, o, "max", 100);
        SendMessageW(n->hwnd, TBM_SETRANGEMIN, FALSE, mn);
        SendMessageW(n->hwnd, TBM_SETRANGEMAX, TRUE, mx);
        SendMessageW(n->hwnd, TBM_SETPOS, TRUE, get_opt_int(ctx, o, "value", 0));
    }
    return r;
}

static JSValue w_create_updown(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    DWORD st = UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_ALIGNRIGHT;
    JSValue r = create_ctrl_common(ctx, p, UPDOWN_CLASSW, L"", st, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 20), get_opt_int(ctx, o, "height", 24), W32_UPDOWN);
    Win32Node *n = get_node(r);
    if (n) {
        JSValue bud = JS_GetPropertyStr(ctx, o, "buddy");
        Win32Node *bn = get_node(bud);
        if (bn) SendMessageW(n->hwnd, UDM_SETBUDDY, (WPARAM)bn->hwnd, 0);
        JS_FreeValue(ctx, bud);
        SendMessageW(n->hwnd, UDM_SETRANGE32, get_opt_int(ctx, o, "min", 0), get_opt_int(ctx, o, "max", 100));
        SendMessageW(n->hwnd, UDM_SETPOS32, 0, get_opt_int(ctx, o, "value", 0));
    }
    return r;
}

static JSValue w_create_dtp(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    JSValue r = create_ctrl_common(ctx, p, DATETIMEPICK_CLASSW, L"", WS_TABSTOP, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 160), get_opt_int(ctx, o, "height", 24), W32_DTP);
    return r;
}

static JSValue w_create_status(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    JSValue r = create_ctrl_common(ctx, p, STATUSCLASSNAMEW, L"", SBARS_SIZEGRIP, 0, 0, 0, 0, 0, W32_STATUS);
    Win32Node *n = get_node(r);
    if (n) {
        wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"Ready");
        SendMessageW(n->hwnd, SB_SETTEXTW, 0, (LPARAM)txt);
        free(txt);
    }
    return r;
}

static JSValue w_create_panel(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    ensure_init();
    UINT id = g_next_id++;
    HWND hw = CreateWindowExW(0, L"OniJSWin32Window", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
        get_opt_int(ctx, o, "x", 0), get_opt_int(ctx, o, "y", 0),
        get_opt_int(ctx, o, "width", 200), get_opt_int(ctx, o, "height", 200),
        p, (HMENU)(UINT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (!hw) return JS_NULL;
    Win32Node *n = alloc_node(ctx, hw, W32_PANEL, id, false);
    SetWindowLongPtrW(hw, GWLP_USERDATA, (LONG_PTR)n);
    return wrap_node(ctx, n);
}

static JSValue w_create_canvas(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    ensure_init();
    UINT id = g_next_id++;
    int w = get_opt_int(ctx, o, "width", 200), h = get_opt_int(ctx, o, "height", 150);
    HWND hw = CreateWindowExW(0, L"OniJSWin32Window", L"", WS_CHILD | WS_VISIBLE,
        get_opt_int(ctx, o, "x", 0), get_opt_int(ctx, o, "y", 0), w, h,
        p, (HMENU)(UINT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (!hw) return JS_NULL;
    Win32Node *n = alloc_node(ctx, hw, W32_CANVAS, id, false);
    SetWindowLongPtrW(hw, GWLP_USERDATA, (LONG_PTR)n);
    JSValue cv = JS_GetPropertyStr(ctx, o, "canvas");
    if (!JS_IsUndefined(cv) && !JS_IsNull(cv)) n->canvas_obj = JS_DupValue(ctx, cv);
    else n->canvas_obj = js_canvas_new(ctx, w, h, false);
    JS_FreeValue(ctx, cv);
    return wrap_node(ctx, n);
}

static JSValue w_create_toolbar(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    DWORD st = TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | CCS_TOP;
    JSValue r = create_ctrl_common(ctx, p, TOOLBARCLASSNAMEW, L"", st, 0, 0, 0, 0, 0, W32_TOOLBAR);
    Win32Node *n = get_node(r);
    if (n) {
        SendMessageW(n->hwnd, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
        JSValue btns = JS_GetPropertyStr(ctx, o, "buttons");
        if (JS_IsArray(btns)) {
            JSValue jl = JS_GetPropertyStr(ctx, btns, "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, jl); JS_FreeValue(ctx, jl);
            for (uint32_t i = 0; i < len; i++) {
                JSValue b = JS_GetPropertyUint32(ctx, btns, i);
                TBBUTTON tb; memset(&tb, 0, sizeof tb);
                if (get_opt_bool(ctx, b, "separator", false)) {
                    tb.fsStyle = BTNS_SEP;
                } else {
                    wchar_t *txt = NULL; get_opt_str(ctx, b, "text", &txt, L"Btn");
                    int id = get_opt_int(ctx, b, "id", (int)g_next_menu_id++);
                    tb.idCommand = id;
                    tb.fsState = TBSTATE_ENABLED;
                    tb.fsStyle = BTNS_BUTTON | BTNS_AUTOSIZE | (get_opt_bool(ctx, b, "check", false) ? BTNS_CHECK : 0);
                    tb.iBitmap = I_IMAGENONE;
                    tb.iString = (INT_PTR)txt;
                    SendMessageW(n->hwnd, TB_ADDBUTTONSW, 1, (LPARAM)&tb);
                    free(txt);
                    JS_FreeValue(ctx, b);
                    continue;
                }
                SendMessageW(n->hwnd, TB_ADDBUTTONSW, 1, (LPARAM)&tb);
                JS_FreeValue(ctx, b);
            }
        }
        JS_FreeValue(ctx, btns);
        SendMessageW(n->hwnd, TB_AUTOSIZE, 0, 0);
    }
    return r;
}

static JSValue w_create_richedit(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    static bool re_loaded = false;
    if (!re_loaded) { LoadLibraryW(L"msftedit.dll"); re_loaded = true; }
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"");
    DWORD st = WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN |
               (get_opt_bool(ctx, o, "readonly", false) ? ES_READONLY : 0);
    JSValue r = create_ctrl_common(ctx, p, MSFTEDIT_CLASS, txt, st, WS_EX_CLIENTEDGE,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 260), get_opt_int(ctx, o, "height", 140), W32_RICHEDIT);
    free(txt);
    Win32Node *n = get_node(r);
    if (n) {
        SendMessageW(n->hwnd, EM_AUTOURLDETECT, TRUE, 0);
        SendMessageW(n->hwnd, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_LINK);
    }
    return r;
}

static JSValue w_create_monthcal(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    JSValue r = create_ctrl_common(ctx, p, MONTHCAL_CLASSW, L"", WS_TABSTOP, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 230), get_opt_int(ctx, o, "height", 170), W32_MONTHCAL);
    return r;
}

static JSValue w_create_scrollbar(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    bool vert = get_opt_bool(ctx, o, "vertical", false);
    JSValue r = create_ctrl_common(ctx, p, L"SCROLLBAR", L"", vert ? SBS_VERT : SBS_HORZ, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", vert ? 18 : 200), get_opt_int(ctx, o, "height", vert ? 150 : 18), W32_SCROLLBAR);
    Win32Node *n = get_node(r);
    if (n) {
        SCROLLINFO si; si.cbSize = sizeof si; si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
        si.nMin = get_opt_int(ctx, o, "min", 0);
        si.nMax = get_opt_int(ctx, o, "max", 100);
        si.nPage = (UINT)get_opt_int(ctx, o, "pageSize", 10);
        si.nPos = get_opt_int(ctx, o, "value", 0);
        SetScrollInfo(n->hwnd, SB_CTL, &si, TRUE);
    }
    return r;
}

static JSValue w_create_splitter(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    ensure_init();
    UINT id = g_next_id++;
    bool horiz = get_opt_bool(ctx, o, "horizontal", false);
    HWND hw = CreateWindowExW(0, L"OniJSWin32Window", L"", WS_CHILD | WS_VISIBLE,
        get_opt_int(ctx, o, "x", 200), get_opt_int(ctx, o, "y", 0),
        get_opt_int(ctx, o, "width", horiz ? 200 : 6), get_opt_int(ctx, o, "height", horiz ? 6 : 200),
        p, (HMENU)(UINT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (!hw) return JS_NULL;
    Win32Node *n = alloc_node(ctx, hw, W32_SPLITTER, id, false);
    n->split_horiz = horiz;
    n->has_bg = true; n->bg_color = RGB(200, 200, 200); n->bg_brush = CreateSolidBrush(n->bg_color);
    SetWindowLongPtrW(hw, GWLP_USERDATA, (LONG_PTR)n);
    return wrap_node(ctx, n);
}

static JSValue w_create_picture(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    JSValue r = create_ctrl_common(ctx, p, L"STATIC", L"", SS_BITMAP | SS_CENTERIMAGE | SS_NOTIFY, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 128), get_opt_int(ctx, o, "height", 128), W32_PICTURE);
    Win32Node *n = get_node(r);
    if (n) {
        wchar_t *path = NULL; get_opt_str(ctx, o, "path", &path, NULL);
        if (path) {
            HBITMAP bmp = (HBITMAP)LoadImageW(NULL, path, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE);
            if (bmp) { n->bmp = bmp; SendMessageW(n->hwnd, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bmp); }
            free(path);
        }
    }
    return r;
}

static JSValue w_create_ipaddr(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    return create_ctrl_common(ctx, p, WC_IPADDRESSW, L"", WS_TABSTOP, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 150), get_opt_int(ctx, o, "height", 24), W32_IPADDR);
}

static JSValue w_create_hotkey(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    return create_ctrl_common(ctx, p, HOTKEY_CLASSW, L"", WS_TABSTOP, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 150), get_opt_int(ctx, o, "height", 24), W32_HOTKEY);
}

static JSValue w_create_rebar(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    return create_ctrl_common(ctx, p, REBARCLASSNAMEW, L"", RBS_VARHEIGHT | RBS_BANDBORDERS | CCS_TOP, 0,
        get_opt_int(ctx, o, "x", 0), get_opt_int(ctx, o, "y", 0),
        get_opt_int(ctx, o, "width", 400), get_opt_int(ctx, o, "height", 32), W32_REBAR);
}

static JSValue w_create_header(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HWND p = get_parent_hwnd(argv[0]); if (!p) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    JSValue r = create_ctrl_common(ctx, p, WC_HEADERW, L"", HDS_BUTTONS | HDS_HORZ, 0,
        get_opt_int(ctx, o, "x", 10), get_opt_int(ctx, o, "y", 10),
        get_opt_int(ctx, o, "width", 300), get_opt_int(ctx, o, "height", 24), W32_HEADER);
    Win32Node *n = get_node(r);
    if (n) {
        JSValue cols = JS_GetPropertyStr(ctx, o, "columns");
        if (JS_IsArray(cols)) {
            JSValue jl = JS_GetPropertyStr(ctx, cols, "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, jl); JS_FreeValue(ctx, jl);
            for (uint32_t i = 0; i < len; i++) {
                JSValue c = JS_GetPropertyUint32(ctx, cols, i);
                wchar_t *ct = NULL; int cw = 100;
                if (JS_IsString(c)) { const char *s = JS_ToCString(ctx, c); ct = to_wide(s); JS_FreeCString(ctx, s); }
                else if (JS_IsObject(c)) { get_opt_str(ctx, c, "text", &ct, L"Col"); cw = get_opt_int(ctx, c, "width", 100); }
                HDITEMW hi; memset(&hi, 0, sizeof hi);
                hi.mask = HDI_TEXT | HDI_WIDTH | HDI_FORMAT;
                hi.pszText = ct; hi.cxy = cw; hi.fmt = HDF_LEFT | HDF_STRING;
                Header_InsertItem(n->hwnd, (int)i, &hi);
                free(ct); JS_FreeValue(ctx, c);
            }
        }
        JS_FreeValue(ctx, cols);
    }
    return r;
}

/* ------------------------------------------------------------------ */
/* Node Methods                                                         */
/* ------------------------------------------------------------------ */

#define NTHIS Win32Node *n = get_node(t); if (!n) return JS_UNDEFINED
static JSValue nm_show(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t c = SW_SHOW; if (argc > 0) JS_ToInt32(ctx, &c, argv[0]);
    ShowWindow(n->hwnd, c); UpdateWindow(n->hwnd); return JS_DupValue(ctx, t);
}
static JSValue nm_hide(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; ShowWindow(n->hwnd, SW_HIDE); return JS_DupValue(ctx, t); }
static JSValue nm_close(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; PostMessageW(n->hwnd, WM_CLOSE, 0, 0); return JS_UNDEFINED; }
static JSValue nm_destroy(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; DestroyWindow(n->hwnd); return JS_UNDEFINED; }
static JSValue nm_focus(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; SetFocus(n->hwnd); return JS_DupValue(ctx, t); }
static JSValue nm_enable(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; EnableWindow(n->hwnd, argc == 0 || JS_ToBool(ctx, argv[0])); return JS_DupValue(ctx, t); }
static JSValue nm_set_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s);
    if (n->kind == W32_STATUS) SendMessageW(n->hwnd, SB_SETTEXTW, 0, (LPARAM)ws);
    else SetWindowTextW(n->hwnd, ws);
    free(ws); JS_FreeCString(ctx, s); return JS_DupValue(ctx, t);
}
static JSValue nm_get_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int len = GetWindowTextLengthW(n->hwnd);
    wchar_t *ws = malloc((size_t)(len + 1) * sizeof(wchar_t));
    GetWindowTextW(n->hwnd, ws, len + 1);
    JSValue v = new_js_wstr(ctx, ws); free(ws); return v;
}
static JSValue nm_set_bounds(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t x = 0, y = 0, w = 100, h = 100;
    JS_ToInt32(ctx, &x, argv[0]); JS_ToInt32(ctx, &y, argv[1]);
    JS_ToInt32(ctx, &w, argv[2]); JS_ToInt32(ctx, &h, argv[3]);
    MoveWindow(n->hwnd, x, y, w, h, TRUE); return JS_DupValue(ctx, t);
}
static JSValue nm_get_bounds(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; RECT rc; GetWindowRect(n->hwnd, &rc);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, rc.left));
    JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, rc.top));
    JS_SetPropertyStr(ctx, o, "width", JS_NewInt32(ctx, rc.right - rc.left));
    JS_SetPropertyStr(ctx, o, "height", JS_NewInt32(ctx, rc.bottom - rc.top));
    return o;
}
static JSValue nm_get_client(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; RECT rc; GetClientRect(n->hwnd, &rc);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "width", JS_NewInt32(ctx, rc.right - rc.left));
    JS_SetPropertyStr(ctx, o, "height", JS_NewInt32(ctx, rc.bottom - rc.top));
    return o;
}
static JSValue nm_invalidate(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; InvalidateRect(n->hwnd, NULL, argc > 0 ? JS_ToBool(ctx, argv[0]) : FALSE); return JS_DupValue(ctx, t);
}
static JSValue nm_set_font(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; JSValueConst o = argv[0];
    wchar_t *fam = NULL; get_opt_str(ctx, o, "family", &fam, L"Segoe UI");
    int sz = get_opt_int(ctx, o, "size", 14);
    int wt = get_opt_bool(ctx, o, "bold", false) ? FW_BOLD : FW_NORMAL;
    BOOL it = get_opt_bool(ctx, o, "italic", false);
    HFONT nf = CreateFontW(-sz, 0, 0, 0, wt, it, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, fam);
    free(fam);
    if (nf) {
        SendMessageW(n->hwnd, WM_SETFONT, (WPARAM)nf, TRUE);
        if (n->font) DeleteObject(n->font);
        n->font = nf;
    }
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_topmost(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; SetWindowPos(n->hwnd, JS_ToBool(ctx, argv[0]) ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_opacity(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; double op = 1.0; JS_ToFloat64(ctx, &op, argv[0]);
    LONG ex = GetWindowLongW(n->hwnd, GWL_EXSTYLE);
    SetWindowLongW(n->hwnd, GWL_EXSTYLE, ex | WS_EX_LAYERED);
    BYTE a = (BYTE)(op < 0 ? 0 : op > 1 ? 255 : op * 255.0);
    SetLayeredWindowAttributes(n->hwnd, 0, a, LWA_ALPHA);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_dark(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; apply_dwm_attrs(n, JS_ToBool(ctx, argv[0]), -1, -1); return JS_DupValue(ctx, t);
}
static JSValue nm_set_backdrop(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]);
    int b = !strcmp(s, "mica") ? 2 : !strcmp(s, "acrylic") ? 3 : !strcmp(s, "tabbed") ? 4 : 1;
    JS_FreeCString(ctx, s);
    apply_dwm_attrs(n, n->dark_mode, b, -1); return JS_DupValue(ctx, t);
}
static JSValue nm_flash(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t cnt = 3; if (argc > 0) JS_ToInt32(ctx, &cnt, argv[0]);
    FLASHWINFO fw = { sizeof fw, n->hwnd, FLASHW_ALL, (UINT)cnt, 0 }; FlashWindowEx(&fw); return JS_DupValue(ctx, t);
}
static JSValue nm_set_timer(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t id = 1, ms = 100; JS_ToInt32(ctx, &id, argv[0]); JS_ToInt32(ctx, &ms, argv[1]);
    SetTimer(n->hwnd, (UINT_PTR)id, (UINT)ms, NULL); return JS_DupValue(ctx, t);
}
static JSValue nm_kill_timer(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t id = 1; JS_ToInt32(ctx, &id, argv[0]); KillTimer(n->hwnd, (UINT_PTR)id); return JS_DupValue(ctx, t);
}
static JSValue nm_drop_files(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; DragAcceptFiles(n->hwnd, argc == 0 || JS_ToBool(ctx, argv[0])); return JS_DupValue(ctx, t);
}
static JSValue nm_reg_hotkey(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t id = 1, mods = 0, vk = 0;
    JS_ToInt32(ctx, &id, argv[0]); JS_ToInt32(ctx, &mods, argv[1]); JS_ToInt32(ctx, &vk, argv[2]);
    return JS_NewBool(ctx, RegisterHotKey(n->hwnd, id, (UINT)mods, (UINT)vk));
}
static JSValue nm_unreg_hotkey(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t id = 1; JS_ToInt32(ctx, &id, argv[0]);
    return JS_NewBool(ctx, UnregisterHotKey(n->hwnd, id));
}
static JSValue nm_on(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]);
    if (s) node_add_ev(n, s, argv[1]);
    JS_FreeCString(ctx, s); return JS_DupValue(ctx, t);
}
static JSValue nm_get_canvas(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; return JS_DupValue(ctx, n->canvas_obj);
}
static JSValue nm_set_checked(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; SendMessageW(n->hwnd, BM_SETCHECK, JS_ToBool(ctx, argv[0]) ? BST_CHECKED : BST_UNCHECKED, 0); return JS_DupValue(ctx, t);
}
static JSValue nm_get_checked(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; return JS_NewBool(ctx, SendMessageW(n->hwnd, BM_GETCHECK, 0, 0) == BST_CHECKED);
}
static JSValue nm_add_item(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s);
    UINT msg = n->kind == W32_COMBO ? CB_ADDSTRING : LB_ADDSTRING;
    int idx = (int)SendMessageW(n->hwnd, msg, 0, (LPARAM)ws);
    free(ws); JS_FreeCString(ctx, s); return JS_NewInt32(ctx, idx);
}
static JSValue nm_clear(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS;
    if (n->kind == W32_COMBO) SendMessageW(n->hwnd, CB_RESETCONTENT, 0, 0);
    else if (n->kind == W32_LISTBOX) SendMessageW(n->hwnd, LB_RESETCONTENT, 0, 0);
    else if (n->kind == W32_LISTVIEW) ListView_DeleteAllItems(n->hwnd);
    else if (n->kind == W32_TREEVIEW) TreeView_DeleteAllItems(n->hwnd);
    return JS_DupValue(ctx, t);
}
static JSValue nm_get_sel(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS;
    if (n->kind == W32_COMBO) return JS_NewInt32(ctx, (int)SendMessageW(n->hwnd, CB_GETCURSEL, 0, 0));
    if (n->kind == W32_LISTBOX) return JS_NewInt32(ctx, (int)SendMessageW(n->hwnd, LB_GETCURSEL, 0, 0));
    if (n->kind == W32_TAB) return JS_NewInt32(ctx, TabCtrl_GetCurSel(n->hwnd));
    if (n->kind == W32_LISTVIEW) return JS_NewInt32(ctx, ListView_GetNextItem(n->hwnd, -1, LVNI_SELECTED));
    return JS_NewInt32(ctx, -1);
}
static JSValue nm_set_sel(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t idx = 0; JS_ToInt32(ctx, &idx, argv[0]);
    if (n->kind == W32_COMBO) SendMessageW(n->hwnd, CB_SETCURSEL, idx, 0);
    else if (n->kind == W32_LISTBOX) SendMessageW(n->hwnd, LB_SETCURSEL, idx, 0);
    else if (n->kind == W32_TAB) TabCtrl_SetCurSel(n->hwnd, idx);
    else if (n->kind == W32_LISTVIEW) ListView_SetItemState(n->hwnd, idx, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    return JS_DupValue(ctx, t);
}
static JSValue nm_add_row(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; if (n->kind != W32_LISTVIEW || !JS_IsArray(argv[0])) return JS_NewInt32(ctx, -1);
    JSValue jl = JS_GetPropertyStr(ctx, argv[0], "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, jl); JS_FreeValue(ctx, jl);
    int row = ListView_GetItemCount(n->hwnd);
    for (uint32_t i = 0; i < len; i++) {
        JSValue c = JS_GetPropertyUint32(ctx, argv[0], i);
        const char *s = JS_ToCString(ctx, c); wchar_t *ws = to_wide(s);
        if (i == 0) {
            LVITEMW lvi; memset(&lvi, 0, sizeof lvi); lvi.mask = LVIF_TEXT; lvi.iItem = row; lvi.pszText = ws;
            row = ListView_InsertItem(n->hwnd, &lvi);
        } else {
            ListView_SetItemText(n->hwnd, row, (int)i, ws);
        }
        free(ws); JS_FreeCString(ctx, s); JS_FreeValue(ctx, c);
    }
    return JS_NewInt32(ctx, row);
}
static JSValue nm_add_node(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; if (n->kind != W32_TREEVIEW) return JS_NULL;
    double p = 0; HTREEITEM hpar = TVI_ROOT;
    if (argc > 0 && !JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) { JS_ToFloat64(ctx, &p, argv[0]); hpar = (HTREEITEM)(uintptr_t)p; }
    const char *s = JS_ToCString(ctx, argv[1]); wchar_t *ws = to_wide(s);
    TVINSERTSTRUCTW tvi; memset(&tvi, 0, sizeof tvi);
    tvi.hParent = hpar; tvi.hInsertAfter = TVI_LAST;
    tvi.item.mask = TVIF_TEXT; tvi.item.pszText = ws;
    HTREEITEM h = TreeView_InsertItem(n->hwnd, &tvi);
    free(ws); JS_FreeCString(ctx, s);
    return JS_NewFloat64(ctx, (double)(uintptr_t)h);
}
static JSValue nm_expand_node(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; double p = 0; JS_ToFloat64(ctx, &p, argv[0]);
    bool exp = argc < 2 || JS_ToBool(ctx, argv[1]);
    TreeView_Expand(n->hwnd, (HTREEITEM)(uintptr_t)p, exp ? TVE_EXPAND : TVE_COLLAPSE);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_value(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t v = 0; JS_ToInt32(ctx, &v, argv[0]);
    if (n->kind == W32_PROGRESS) SendMessageW(n->hwnd, PBM_SETPOS, v, 0);
    else if (n->kind == W32_SLIDER) SendMessageW(n->hwnd, TBM_SETPOS, TRUE, v);
    else if (n->kind == W32_UPDOWN) SendMessageW(n->hwnd, UDM_SETPOS32, 0, v);
    else if (n->kind == W32_SCROLLBAR) SetScrollPos(n->hwnd, SB_CTL, v, TRUE);
    return JS_DupValue(ctx, t);
}
static JSValue nm_get_value(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS;
    if (n->kind == W32_PROGRESS) return JS_NewInt32(ctx, (int)SendMessageW(n->hwnd, PBM_GETPOS, 0, 0));
    if (n->kind == W32_SLIDER) return JS_NewInt32(ctx, (int)SendMessageW(n->hwnd, TBM_GETPOS, 0, 0));
    if (n->kind == W32_UPDOWN) return JS_NewInt32(ctx, (int)SendMessageW(n->hwnd, UDM_GETPOS32, 0, 0));
    if (n->kind == W32_SCROLLBAR) return JS_NewInt32(ctx, GetScrollPos(n->hwnd, SB_CTL));
    return JS_NewInt32(ctx, 0);
}
static JSValue nm_set_parts(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; if (n->kind != W32_STATUS || !JS_IsArray(argv[0])) return JS_DupValue(ctx, t);
    JSValue jl = JS_GetPropertyStr(ctx, argv[0], "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, jl); JS_FreeValue(ctx, jl);
    if (len > 32) len = 32;
    int parts[32];
    for (uint32_t i = 0; i < len; i++) {
        JSValue it = JS_GetPropertyUint32(ctx, argv[0], i);
        int32_t v = -1; JS_ToInt32(ctx, &v, it); parts[i] = v;
        JS_FreeValue(ctx, it);
    }
    SendMessageW(n->hwnd, SB_SETPARTS, len, (LPARAM)parts);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_part_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t idx = 0; JS_ToInt32(ctx, &idx, argv[0]);
    const char *s = JS_ToCString(ctx, argv[1]); wchar_t *ws = to_wide(s);
    SendMessageW(n->hwnd, SB_SETTEXTW, idx, (LPARAM)ws);
    free(ws); JS_FreeCString(ctx, s); return JS_DupValue(ctx, t);
}
static JSValue nm_get_tab_rect(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; RECT rc; GetClientRect(n->hwnd, &rc);
    TabCtrl_AdjustRect(n->hwnd, FALSE, &rc);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, rc.left));
    JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, rc.top));
    JS_SetPropertyStr(ctx, o, "width", JS_NewInt32(ctx, rc.right - rc.left));
    JS_SetPropertyStr(ctx, o, "height", JS_NewInt32(ctx, rc.bottom - rc.top));
    return o;
}

/* ---- Window positioning, fullscreen, borderless, z-order, DWM, core ---- */
static JSValue nm_off(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *name = argc > 0 ? JS_ToCString(ctx, argv[0]) : NULL;
    Win32Ev **pp = &n->events;
    while (*pp) {
        Win32Ev *e = *pp;
        bool match = (!name || !strcmp(e->name, name)) && (argc < 2 || JS_IsUndefined(argv[1]) || JS_VALUE_GET_PTR(e->fn) == JS_VALUE_GET_PTR(argv[1]));
        if (match) { *pp = e->next; JS_FreeValue(ctx, e->fn); free(e); }
        else pp = &e->next;
    }
    if (name) JS_FreeCString(ctx, name);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_pos(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t x = 0, y = 0; JS_ToInt32(ctx, &x, argv[0]); JS_ToInt32(ctx, &y, argv[1]);
    SetWindowPos(n->hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    return JS_DupValue(ctx, t);
}
static JSValue nm_get_pos(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; RECT rc; GetWindowRect(n->hwnd, &rc);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, rc.left));
    JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, rc.top));
    return o;
}
static JSValue nm_set_size(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t w = 600, h = 420; JS_ToInt32(ctx, &w, argv[0]); JS_ToInt32(ctx, &h, argv[1]);
    if (n->is_toplevel) {
        RECT rc = { 0, 0, w, h };
        AdjustWindowRectEx(&rc, (DWORD)GetWindowLongW(n->hwnd, GWL_STYLE), GetMenu(n->hwnd) != NULL, (DWORD)GetWindowLongW(n->hwnd, GWL_EXSTYLE));
        w = rc.right - rc.left; h = rc.bottom - rc.top;
    }
    SetWindowPos(n->hwnd, NULL, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    return JS_DupValue(ctx, t);
}
static JSValue nm_get_size(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; RECT rc; GetWindowRect(n->hwnd, &rc);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "width", JS_NewInt32(ctx, rc.right - rc.left));
    JS_SetPropertyStr(ctx, o, "height", JS_NewInt32(ctx, rc.bottom - rc.top));
    return o;
}
static JSValue nm_center(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; HWND par = NULL; int mon = -1;
    if (argc > 0) {
        if (JS_IsNumber(argv[0])) JS_ToInt32(ctx, &mon, argv[0]);
        else { Win32Node *pn = get_node(argv[0]); if (pn) par = pn->hwnd; }
    }
    node_center(n, par, mon);
    return JS_DupValue(ctx, t);
}
static JSValue nm_snap_to(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *e = JS_ToCString(ctx, argv[0]); if (!e) return JS_DupValue(ctx, t);
    RECT wa, mon;
    if (get_monitor_rects(n->hwnd, -1, &wa, &mon)) {
        int ww = wa.right - wa.left, wh = wa.bottom - wa.top;
        int x = wa.left, y = wa.top, w = ww, h = wh;
        if (!strcmp(e, "left")) { w = ww / 2; }
        else if (!strcmp(e, "right")) { x = wa.left + ww / 2; w = ww / 2; }
        else if (!strcmp(e, "top")) { h = wh / 2; }
        else if (!strcmp(e, "bottom")) { y = wa.top + wh / 2; h = wh / 2; }
        else if (!strcmp(e, "top-left")) { w = ww / 2; h = wh / 2; }
        else if (!strcmp(e, "top-right")) { x = wa.left + ww / 2; w = ww / 2; h = wh / 2; }
        else if (!strcmp(e, "bottom-left")) { y = wa.top + wh / 2; w = ww / 2; h = wh / 2; }
        else if (!strcmp(e, "bottom-right")) { x = wa.left + ww / 2; y = wa.top + wh / 2; w = ww / 2; h = wh / 2; }
        else if (!strcmp(e, "center")) { node_center(n, NULL, -1); JS_FreeCString(ctx, e); return JS_DupValue(ctx, t); }
        SetWindowPos(n->hwnd, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    JS_FreeCString(ctx, e);
    return JS_DupValue(ctx, t);
}
static JSValue nm_move_to_mon(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t idx = 0; JS_ToInt32(ctx, &idx, argv[0]);
    node_center(n, NULL, idx);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_min_size(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; JS_ToInt32(ctx, &n->min_w, argv[0]); JS_ToInt32(ctx, &n->min_h, argv[1]); return JS_DupValue(ctx, t);
}
static JSValue nm_set_max_size(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; JS_ToInt32(ctx, &n->max_w, argv[0]); JS_ToInt32(ctx, &n->max_h, argv[1]); return JS_DupValue(ctx, t);
}
static JSValue nm_set_fs(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; node_set_fullscreen(n, JS_ToBool(ctx, argv[0])); return JS_DupValue(ctx, t);
}
static JSValue nm_is_fs(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; return JS_NewBool(ctx, n->fullscreen);
}
static JSValue nm_set_borderless(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; bool b = JS_ToBool(ctx, argv[0]);
    DWORD st = (DWORD)GetWindowLongW(n->hwnd, GWL_STYLE);
    if (b) st = (st & ~WS_OVERLAPPEDWINDOW) | WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU;
    else st = (st & ~WS_POPUP) | WS_OVERLAPPEDWINDOW;
    SetWindowLongW(n->hwnd, GWL_STYLE, (LONG)st);
    SetWindowPos(n->hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    return JS_DupValue(ctx, t);
}
static JSValue nm_is_borderless(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; return JS_NewBool(ctx, (GetWindowLongW(n->hwnd, GWL_STYLE) & WS_CAPTION) == 0);
}
static JSValue nm_set_resizable(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; bool r = JS_ToBool(ctx, argv[0]);
    DWORD st = (DWORD)GetWindowLongW(n->hwnd, GWL_STYLE);
    if (r) st |= (WS_THICKFRAME | WS_MAXIMIZEBOX); else st &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    SetWindowLongW(n->hwnd, GWL_STYLE, (LONG)st);
    SetWindowPos(n->hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    return JS_DupValue(ctx, t);
}
static JSValue nm_is_resizable(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; return JS_NewBool(ctx, (GetWindowLongW(n->hwnd, GWL_STYLE) & WS_THICKFRAME) != 0);
}
static JSValue nm_minimize(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; ShowWindow(n->hwnd, SW_MINIMIZE); return JS_DupValue(ctx, t); }
static JSValue nm_maximize(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; ShowWindow(n->hwnd, SW_MAXIMIZE); return JS_DupValue(ctx, t); }
static JSValue nm_restore(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; ShowWindow(n->hwnd, SW_RESTORE); return JS_DupValue(ctx, t); }
static JSValue nm_bring_front(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; SetWindowPos(n->hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); SetForegroundWindow(n->hwnd); return JS_DupValue(ctx, t);
}
static JSValue nm_send_back(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; SetWindowPos(n->hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); return JS_DupValue(ctx, t);
}
static JSValue nm_is_vis(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; return JS_NewBool(ctx, IsWindowVisible(n->hwnd)); }
static JSValue nm_is_enabled(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; return JS_NewBool(ctx, IsWindowEnabled(n->hwnd)); }
static JSValue nm_is_focused(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; return JS_NewBool(ctx, GetFocus() == n->hwnd || GetForegroundWindow() == n->hwnd); }
static JSValue nm_is_max(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; return JS_NewBool(ctx, IsZoomed(n->hwnd)); }
static JSValue nm_is_min(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; return JS_NewBool(ctx, IsIconic(n->hwnd)); }
static JSValue nm_get_handle(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { NTHIS; return JS_NewFloat64(ctx, (double)(uintptr_t)n->hwnd); }
static JSValue nm_get_place(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; WINDOWPLACEMENT wp; wp.length = sizeof wp; GetWindowPlacement(n->hwnd, &wp);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "showCmd", JS_NewInt32(ctx, (int)wp.showCmd));
    JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, wp.rcNormalPosition.left));
    JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, wp.rcNormalPosition.top));
    JS_SetPropertyStr(ctx, o, "width", JS_NewInt32(ctx, wp.rcNormalPosition.right - wp.rcNormalPosition.left));
    JS_SetPropertyStr(ctx, o, "height", JS_NewInt32(ctx, wp.rcNormalPosition.bottom - wp.rcNormalPosition.top));
    return o;
}
static JSValue nm_set_place(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; JSValueConst o = argv[0];
    WINDOWPLACEMENT wp; wp.length = sizeof wp; GetWindowPlacement(n->hwnd, &wp);
    wp.showCmd = (UINT)get_opt_int(ctx, o, "showCmd", SW_SHOWNORMAL);
    int x = get_opt_int(ctx, o, "x", wp.rcNormalPosition.left);
    int y = get_opt_int(ctx, o, "y", wp.rcNormalPosition.top);
    int w = get_opt_int(ctx, o, "width", wp.rcNormalPosition.right - wp.rcNormalPosition.left);
    int h = get_opt_int(ctx, o, "height", wp.rcNormalPosition.bottom - wp.rcNormalPosition.top);
    wp.rcNormalPosition = (RECT){ x, y, x + w, y + h };
    SetWindowPlacement(n->hwnd, &wp);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_corner(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]);
    int c = !strcmp(s, "none") ? 1 : !strcmp(s, "round") ? 2 : !strcmp(s, "roundSmall") ? 3 : 0;
    JS_FreeCString(ctx, s);
    apply_dwm_attrs(n, n->dark_mode, -1, c);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_caption_col(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t c = 0; JS_ToInt32(ctx, &c, argv[0]);
    DwmSetWindowAttribute(n->hwnd, DWMWA_CAPTION_COLOR, &c, sizeof c);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_border_col(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t c = 0; JS_ToInt32(ctx, &c, argv[0]);
    DwmSetWindowAttribute(n->hwnd, DWMWA_BORDER_COLOR, &c, sizeof c);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_colors(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS;
    if (!JS_IsNull(argv[0]) && !JS_IsUndefined(argv[0])) {
        int32_t fg = 0; JS_ToInt32(ctx, &fg, argv[0]); n->fg_color = (COLORREF)fg; n->has_fg = true;
    }
    if (argc > 1 && !JS_IsNull(argv[1]) && !JS_IsUndefined(argv[1])) {
        int32_t bg = 0; JS_ToInt32(ctx, &bg, argv[1]); n->bg_color = (COLORREF)bg; n->has_bg = true;
        if (n->bg_brush) DeleteObject(n->bg_brush);
        n->bg_brush = CreateSolidBrush(n->bg_color);
    }
    InvalidateRect(n->hwnd, NULL, TRUE);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_icon(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    HICON big = (HICON)LoadImageW(NULL, ws, IMAGE_ICON, 32, 32, LR_LOADFROMFILE);
    HICON sml = (HICON)LoadImageW(NULL, ws, IMAGE_ICON, 16, 16, LR_LOADFROMFILE);
    free(ws);
    if (big) { if (n->icon_big) DestroyIcon(n->icon_big); n->icon_big = big; SendMessageW(n->hwnd, WM_SETICON, ICON_BIG, (LPARAM)big); }
    if (sml) { if (n->icon_small) DestroyIcon(n->icon_small); n->icon_small = sml; SendMessageW(n->hwnd, WM_SETICON, ICON_SMALL, (LPARAM)sml); }
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_cursor(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]);
    LPCWSTR id = IDC_ARROW;
    if (!strcmp(s, "hand") || !strcmp(s, "pointer")) id = IDC_HAND;
    else if (!strcmp(s, "ibeam") || !strcmp(s, "text")) id = IDC_IBEAM;
    else if (!strcmp(s, "wait")) id = IDC_WAIT;
    else if (!strcmp(s, "cross")) id = IDC_CROSS;
    else if (!strcmp(s, "sizeall") || !strcmp(s, "move")) id = IDC_SIZEALL;
    else if (!strcmp(s, "no")) id = IDC_NO;
    JS_FreeCString(ctx, s);
    n->cursor = LoadCursorW(NULL, id);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_tooltip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    HWND par = GetParent(n->hwnd); if (!par) par = n->hwnd;
    if (!n->tooltip) {
        n->tooltip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP,
                                     CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, par, NULL, GetModuleHandleW(NULL), NULL);
    }
    if (n->tooltip) {
        TOOLINFOW ti; memset(&ti, 0, sizeof ti); ti.cbSize = sizeof ti;
        ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS; ti.hwnd = par; ti.uId = (UINT_PTR)n->hwnd; ti.lpszText = ws;
        SendMessageW(n->tooltip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
        SendMessageW(n->tooltip, TTM_UPDATETIPTEXTW, 0, (LPARAM)&ti);
    }
    free(ws);
    return JS_DupValue(ctx, t);
}
static JSValue nm_capture_mouse(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; if (argc == 0 || JS_ToBool(ctx, argv[0])) SetCapture(n->hwnd); else ReleaseCapture();
    return JS_DupValue(ctx, t);
}
static JSValue nm_s2c(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; POINT pt = {0,0}; JS_ToInt32(ctx, (int32_t *)&pt.x, argv[0]); JS_ToInt32(ctx, (int32_t *)&pt.y, argv[1]);
    ScreenToClient(n->hwnd, &pt);
    JSValue o = JS_NewObject(ctx); JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, pt.x)); JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, pt.y)); return o;
}
static JSValue nm_c2s(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; POINT pt = {0,0}; JS_ToInt32(ctx, (int32_t *)&pt.x, argv[0]); JS_ToInt32(ctx, (int32_t *)&pt.y, argv[1]);
    ClientToScreen(n->hwnd, &pt);
    JSValue o = JS_NewObject(ctx); JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, pt.x)); JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, pt.y)); return o;
}

/* ---- Control-specific methods ---- */
static JSValue nm_get_sel_range(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; DWORD a = 0, b = 0; SendMessageW(n->hwnd, EM_GETSEL, (WPARAM)&a, (LPARAM)&b);
    JSValue o = JS_NewObject(ctx); JS_SetPropertyStr(ctx, o, "start", JS_NewInt32(ctx, (int)a)); JS_SetPropertyStr(ctx, o, "end", JS_NewInt32(ctx, (int)b)); return o;
}
static JSValue nm_set_sel_range(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t a = 0, b = -1; JS_ToInt32(ctx, &a, argv[0]); if (argc > 1) JS_ToInt32(ctx, &b, argv[1]);
    SendMessageW(n->hwnd, EM_SETSEL, a, b); return JS_DupValue(ctx, t);
}
static JSValue nm_append_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    int len = GetWindowTextLengthW(n->hwnd);
    SendMessageW(n->hwnd, EM_SETSEL, len, len);
    SendMessageW(n->hwnd, EM_REPLACESEL, FALSE, (LPARAM)ws);
    free(ws); return JS_DupValue(ctx, t);
}
static JSValue nm_edit_cmd(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int msg) {
    NTHIS; SendMessageW(n->hwnd, (UINT)msg, 0, 0); return JS_DupValue(ctx, t);
}
static JSValue nm_undo(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nm_edit_cmd(ctx, t, argc, argv, EM_UNDO); }
static JSValue nm_cut(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nm_edit_cmd(ctx, t, argc, argv, WM_CUT); }
static JSValue nm_copy(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nm_edit_cmd(ctx, t, argc, argv, WM_COPY); }
static JSValue nm_paste(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return nm_edit_cmd(ctx, t, argc, argv, WM_PASTE); }
static JSValue nm_remove_item(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t idx = 0; JS_ToInt32(ctx, &idx, argv[0]);
    if (n->kind == W32_COMBO) SendMessageW(n->hwnd, CB_DELETESTRING, idx, 0);
    else if (n->kind == W32_LISTBOX) SendMessageW(n->hwnd, LB_DELETESTRING, idx, 0);
    else if (n->kind == W32_LISTVIEW) ListView_DeleteItem(n->hwnd, idx);
    else if (n->kind == W32_TAB) TabCtrl_DeleteItem(n->hwnd, idx);
    return JS_DupValue(ctx, t);
}
static JSValue nm_get_count(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS;
    if (n->kind == W32_COMBO) return JS_NewInt32(ctx, (int)SendMessageW(n->hwnd, CB_GETCOUNT, 0, 0));
    if (n->kind == W32_LISTBOX) return JS_NewInt32(ctx, (int)SendMessageW(n->hwnd, LB_GETCOUNT, 0, 0));
    if (n->kind == W32_LISTVIEW) return JS_NewInt32(ctx, ListView_GetItemCount(n->hwnd));
    if (n->kind == W32_TAB) return JS_NewInt32(ctx, TabCtrl_GetItemCount(n->hwnd));
    return JS_NewInt32(ctx, 0);
}
static JSValue nm_set_cell(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t r = 0, c = 0; JS_ToInt32(ctx, &r, argv[0]); JS_ToInt32(ctx, &c, argv[1]);
    const char *s = JS_ToCString(ctx, argv[2]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    ListView_SetItemText(n->hwnd, r, c, ws); free(ws); return JS_DupValue(ctx, t);
}
static JSValue nm_get_cell(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t r = 0, c = 0; JS_ToInt32(ctx, &r, argv[0]); JS_ToInt32(ctx, &c, argv[1]);
    wchar_t buf[512] = {0};
    ListView_GetItemText(n->hwnd, r, c, buf, 512);
    return new_js_wstr(ctx, buf);
}
static JSValue nm_set_lv_mode(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]);
    DWORD v = !strcmp(s, "icon") ? LV_VIEW_ICON : !strcmp(s, "smallicon") ? LV_VIEW_SMALLICON :
              !strcmp(s, "list") ? LV_VIEW_LIST : !strcmp(s, "tile") ? LV_VIEW_TILE : LV_VIEW_DETAILS;
    JS_FreeCString(ctx, s);
    SendMessageW(n->hwnd, LVM_SETVIEW, v, 0);
    return JS_DupValue(ctx, t);
}
static JSValue nm_remove_node(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; double p = 0; JS_ToFloat64(ctx, &p, argv[0]);
    TreeView_DeleteItem(n->hwnd, (HTREEITEM)(uintptr_t)p); return JS_DupValue(ctx, t);
}
static JSValue nm_get_sel_node(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; HTREEITEM h = TreeView_GetSelection(n->hwnd);
    return h ? JS_NewFloat64(ctx, (double)(uintptr_t)h) : JS_NULL;
}
static JSValue nm_add_tab(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    int idx = argc > 1 ? 0 : TabCtrl_GetItemCount(n->hwnd);
    if (argc > 1) JS_ToInt32(ctx, &idx, argv[1]);
    TCITEMW ti; memset(&ti, 0, sizeof ti); ti.mask = TCIF_TEXT; ti.pszText = ws;
    int r = TabCtrl_InsertItem(n->hwnd, idx, &ti); free(ws); return JS_NewInt32(ctx, r);
}
static JSValue nm_set_range(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; int32_t mn = 0, mx = 100; JS_ToInt32(ctx, &mn, argv[0]); JS_ToInt32(ctx, &mx, argv[1]);
    if (n->kind == W32_PROGRESS) SendMessageW(n->hwnd, PBM_SETRANGE32, mn, mx);
    else if (n->kind == W32_SLIDER) { SendMessageW(n->hwnd, TBM_SETRANGEMIN, FALSE, mn); SendMessageW(n->hwnd, TBM_SETRANGEMAX, TRUE, mx); }
    else if (n->kind == W32_UPDOWN) SendMessageW(n->hwnd, UDM_SETRANGE32, mn, mx);
    else if (n->kind == W32_SCROLLBAR) { SCROLLINFO si = { sizeof si, SIF_RANGE, mn, mx, 0, 0, 0 }; SetScrollInfo(n->hwnd, SB_CTL, &si, TRUE); }
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_marquee(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; bool on = argc == 0 || JS_ToBool(ctx, argv[0]); int32_t ms = 30; if (argc > 1) JS_ToInt32(ctx, &ms, argv[1]);
    LONG st = GetWindowLongW(n->hwnd, GWL_STYLE);
    SetWindowLongW(n->hwnd, GWL_STYLE, on ? (st | PBS_MARQUEE) : (st & ~PBS_MARQUEE));
    SendMessageW(n->hwnd, PBM_SETMARQUEE, on ? TRUE : FALSE, ms);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_pb_state(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]);
    int st = !strcmp(s, "error") ? 2 : !strcmp(s, "paused") ? 3 : 1;
    JS_FreeCString(ctx, s); SendMessageW(n->hwnd, PBM_SETSTATE, st, 0); return JS_DupValue(ctx, t);
}
static JSValue nm_get_date(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; SYSTEMTIME st; memset(&st, 0, sizeof st);
    if (n->kind == W32_DTP) SendMessageW(n->hwnd, DTM_GETSYSTEMTIME, 0, (LPARAM)&st);
    else if (n->kind == W32_MONTHCAL) SendMessageW(n->hwnd, MCM_GETCURSEL, 0, (LPARAM)&st);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "year", JS_NewInt32(ctx, st.wYear));
    JS_SetPropertyStr(ctx, o, "month", JS_NewInt32(ctx, st.wMonth));
    JS_SetPropertyStr(ctx, o, "day", JS_NewInt32(ctx, st.wDay));
    JS_SetPropertyStr(ctx, o, "hour", JS_NewInt32(ctx, st.wHour));
    JS_SetPropertyStr(ctx, o, "minute", JS_NewInt32(ctx, st.wMinute));
    JS_SetPropertyStr(ctx, o, "second", JS_NewInt32(ctx, st.wSecond));
    return o;
}
static JSValue nm_set_date(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; JSValueConst o = argv[0]; SYSTEMTIME st; GetLocalTime(&st);
    st.wYear = (WORD)get_opt_int(ctx, o, "year", st.wYear);
    st.wMonth = (WORD)get_opt_int(ctx, o, "month", st.wMonth);
    st.wDay = (WORD)get_opt_int(ctx, o, "day", st.wDay);
    st.wHour = (WORD)get_opt_int(ctx, o, "hour", st.wHour);
    st.wMinute = (WORD)get_opt_int(ctx, o, "minute", st.wMinute);
    st.wSecond = (WORD)get_opt_int(ctx, o, "second", st.wSecond);
    if (n->kind == W32_DTP) SendMessageW(n->hwnd, DTM_SETSYSTEMTIME, GDT_VALID, (LPARAM)&st);
    else if (n->kind == W32_MONTHCAL) SendMessageW(n->hwnd, MCM_SETCURSEL, 0, (LPARAM)&st);
    return JS_DupValue(ctx, t);
}
static JSValue nm_set_ip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; const char *s = JS_ToCString(ctx, argv[0]); int a = 0, b = 0, c = 0, d = 0;
    if (s) sscanf(s, "%d.%d.%d.%d", &a, &b, &c, &d);
    JS_FreeCString(ctx, s);
    SendMessageW(n->hwnd, IPM_SETADDRESS, 0, MAKEIPADDRESS(a, b, c, d));
    return JS_DupValue(ctx, t);
}
static JSValue nm_get_ip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; DWORD ip = 0; SendMessageW(n->hwnd, IPM_GETADDRESS, 0, (LPARAM)&ip);
    char buf[32]; snprintf(buf, sizeof buf, "%d.%d.%d.%d", (int)FIRST_IPADDRESS(ip), (int)SECOND_IPADDRESS(ip), (int)THIRD_IPADDRESS(ip), (int)FOURTH_IPADDRESS(ip));
    return JS_NewString(ctx, buf);
}
static JSValue nm_get_hotkey(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; LRESULT hk = SendMessageW(n->hwnd, HKM_GETHOTKEY, 0, 0);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "vk", JS_NewInt32(ctx, LOBYTE(LOWORD(hk))));
    JS_SetPropertyStr(ctx, o, "mods", JS_NewInt32(ctx, HIBYTE(LOWORD(hk))));
    return o;
}
static JSValue nm_set_canvas(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    NTHIS; if (!JS_IsUndefined(n->canvas_obj)) JS_FreeValue(ctx, n->canvas_obj);
    n->canvas_obj = JS_DupValue(ctx, argv[0]);
    InvalidateRect(n->hwnd, NULL, FALSE);
    return JS_DupValue(ctx, t);
}

static const JSCFunctionListEntry node_methods[] = {
    JS_CFUNC_DEF("show", 1, nm_show), JS_CFUNC_DEF("hide", 0, nm_hide),
    JS_CFUNC_DEF("close", 0, nm_close), JS_CFUNC_DEF("destroy", 0, nm_destroy),
    JS_CFUNC_DEF("focus", 0, nm_focus), JS_CFUNC_DEF("enable", 1, nm_enable),
    JS_CFUNC_DEF("setText", 1, nm_set_text), JS_CFUNC_DEF("getText", 0, nm_get_text),
    JS_CFUNC_DEF("setBounds", 4, nm_set_bounds), JS_CFUNC_DEF("getBounds", 0, nm_get_bounds),
    JS_CFUNC_DEF("getClientSize", 0, nm_get_client), JS_CFUNC_DEF("invalidate", 1, nm_invalidate),
    JS_CFUNC_DEF("setFont", 1, nm_set_font), JS_CFUNC_DEF("setTopmost", 1, nm_set_topmost),
    JS_CFUNC_DEF("setOpacity", 1, nm_set_opacity), JS_CFUNC_DEF("setDarkMode", 1, nm_set_dark),
    JS_CFUNC_DEF("setBackdrop", 1, nm_set_backdrop), JS_CFUNC_DEF("flash", 1, nm_flash),
    JS_CFUNC_DEF("setTimer", 2, nm_set_timer), JS_CFUNC_DEF("killTimer", 1, nm_kill_timer),
    JS_CFUNC_DEF("enableDropFiles", 1, nm_drop_files),
    JS_CFUNC_DEF("registerHotKey", 3, nm_reg_hotkey), JS_CFUNC_DEF("unregisterHotKey", 1, nm_unreg_hotkey),
    JS_CFUNC_DEF("on", 2, nm_on), JS_CFUNC_DEF("getCanvas", 0, nm_get_canvas),
    JS_CFUNC_DEF("setChecked", 1, nm_set_checked), JS_CFUNC_DEF("getChecked", 0, nm_get_checked),
    JS_CFUNC_DEF("addItem", 1, nm_add_item), JS_CFUNC_DEF("clear", 0, nm_clear),
    JS_CFUNC_DEF("getSelectedIndex", 0, nm_get_sel), JS_CFUNC_DEF("setSelectedIndex", 1, nm_set_sel),
    JS_CFUNC_DEF("addRow", 1, nm_add_row), JS_CFUNC_DEF("addNode", 2, nm_add_node),
    JS_CFUNC_DEF("expandNode", 2, nm_expand_node),
    JS_CFUNC_DEF("setValue", 1, nm_set_value), JS_CFUNC_DEF("getValue", 0, nm_get_value),
    JS_CFUNC_DEF("setParts", 1, nm_set_parts), JS_CFUNC_DEF("setPartText", 2, nm_set_part_text),
    JS_CFUNC_DEF("getDisplayRect", 0, nm_get_tab_rect),
    JS_CFUNC_DEF("off", 2, nm_off),
    JS_CFUNC_DEF("setPosition", 2, nm_set_pos), JS_CFUNC_DEF("getPosition", 0, nm_get_pos),
    JS_CFUNC_DEF("setSize", 2, nm_set_size), JS_CFUNC_DEF("getSize", 0, nm_get_size),
    JS_CFUNC_DEF("center", 1, nm_center), JS_CFUNC_DEF("snapTo", 1, nm_snap_to),
    JS_CFUNC_DEF("moveToMonitor", 1, nm_move_to_mon),
    JS_CFUNC_DEF("setMinSize", 2, nm_set_min_size), JS_CFUNC_DEF("setMaxSize", 2, nm_set_max_size),
    JS_CFUNC_DEF("setFullscreen", 1, nm_set_fs), JS_CFUNC_DEF("isFullscreen", 0, nm_is_fs),
    JS_CFUNC_DEF("setBorderless", 1, nm_set_borderless), JS_CFUNC_DEF("isBorderless", 0, nm_is_borderless),
    JS_CFUNC_DEF("setResizable", 1, nm_set_resizable), JS_CFUNC_DEF("isResizable", 0, nm_is_resizable),
    JS_CFUNC_DEF("minimize", 0, nm_minimize), JS_CFUNC_DEF("maximize", 0, nm_maximize),
    JS_CFUNC_DEF("restore", 0, nm_restore), JS_CFUNC_DEF("bringToFront", 0, nm_bring_front),
    JS_CFUNC_DEF("sendToBack", 0, nm_send_back),
    JS_CFUNC_DEF("isVisible", 0, nm_is_vis), JS_CFUNC_DEF("isEnabled", 0, nm_is_enabled),
    JS_CFUNC_DEF("isFocused", 0, nm_is_focused), JS_CFUNC_DEF("isMaximized", 0, nm_is_max),
    JS_CFUNC_DEF("isMinimized", 0, nm_is_min), JS_CFUNC_DEF("getHandle", 0, nm_get_handle),
    JS_CFUNC_DEF("getPlacement", 0, nm_get_place), JS_CFUNC_DEF("setPlacement", 1, nm_set_place),
    JS_CFUNC_DEF("setCornerPreference", 1, nm_set_corner),
    JS_CFUNC_DEF("setCaptionColor", 1, nm_set_caption_col), JS_CFUNC_DEF("setBorderColor", 1, nm_set_border_col),
    JS_CFUNC_DEF("setColors", 2, nm_set_colors), JS_CFUNC_DEF("setIcon", 1, nm_set_icon),
    JS_CFUNC_DEF("setCursor", 1, nm_set_cursor), JS_CFUNC_DEF("setTooltip", 1, nm_set_tooltip),
    JS_CFUNC_DEF("captureMouse", 1, nm_capture_mouse),
    JS_CFUNC_DEF("screenToClient", 2, nm_s2c), JS_CFUNC_DEF("clientToScreen", 2, nm_c2s),
    JS_CFUNC_DEF("getSelection", 0, nm_get_sel_range), JS_CFUNC_DEF("setSelection", 2, nm_set_sel_range),
    JS_CFUNC_DEF("appendText", 1, nm_append_text), JS_CFUNC_DEF("undo", 0, nm_undo),
    JS_CFUNC_DEF("cut", 0, nm_cut), JS_CFUNC_DEF("copy", 0, nm_copy), JS_CFUNC_DEF("paste", 0, nm_paste),
    JS_CFUNC_DEF("removeItem", 1, nm_remove_item), JS_CFUNC_DEF("getCount", 0, nm_get_count),
    JS_CFUNC_DEF("setCell", 3, nm_set_cell), JS_CFUNC_DEF("getCell", 2, nm_get_cell),
    JS_CFUNC_DEF("setViewMode", 1, nm_set_lv_mode),
    JS_CFUNC_DEF("removeNode", 1, nm_remove_node), JS_CFUNC_DEF("getSelectedNode", 0, nm_get_sel_node),
    JS_CFUNC_DEF("addTab", 2, nm_add_tab), JS_CFUNC_DEF("setRange", 2, nm_set_range),
    JS_CFUNC_DEF("setMarquee", 2, nm_set_marquee), JS_CFUNC_DEF("setState", 1, nm_set_pb_state),
    JS_CFUNC_DEF("getDate", 0, nm_get_date), JS_CFUNC_DEF("setDate", 1, nm_set_date),
    JS_CFUNC_DEF("setAddress", 1, nm_set_ip), JS_CFUNC_DEF("getAddress", 0, nm_get_ip),
    JS_CFUNC_DEF("getHotKey", 0, nm_get_hotkey), JS_CFUNC_DEF("setCanvas", 1, nm_set_canvas),
};

/* ------------------------------------------------------------------ */
/* Menus & System Tray                                                  */
/* ------------------------------------------------------------------ */

static void fin_menu(JSRuntime *rt, JSValue v) { (void)rt; (void)v; }
static void fin_tray(JSRuntime *rt, JSValue v) { (void)rt; (void)v; }

static JSValue w_create_menu(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    Win32Menu *m = calloc(1, sizeof *m);
    m->hmenu = CreateMenu(); m->owned = true; m->ctx = ctx;
    m->next = g_menus; g_menus = m;
    JSValue o = JS_NewObjectProtoClass(ctx, g_proto_menu, CLS_W32_MENU);
    JS_SetOpaque(o, m); return o;
}
static JSValue w_create_popup_menu(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    Win32Menu *m = calloc(1, sizeof *m);
    m->hmenu = CreatePopupMenu(); m->popup = true; m->owned = true; m->ctx = ctx;
    m->next = g_menus; g_menus = m;
    JSValue o = JS_NewObjectProtoClass(ctx, g_proto_menu, CLS_W32_MENU);
    JS_SetOpaque(o, m); return o;
}
static JSValue mm_append(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Menu *m = JS_GetOpaque(t, CLS_W32_MENU); if (!m || !m->hmenu) return JS_UNDEFINED;
    JSValueConst o = argv[0];
    if (get_opt_bool(ctx, o, "separator", false)) {
        AppendMenuW(m->hmenu, MF_SEPARATOR, 0, NULL);
        return JS_NewInt32(ctx, 0);
    }
    wchar_t *txt = NULL; get_opt_str(ctx, o, "text", &txt, L"Item");
    UINT flags = MF_STRING;
    if (get_opt_bool(ctx, o, "checked", false)) flags |= MF_CHECKED;
    if (get_opt_bool(ctx, o, "disabled", false)) flags |= MF_GRAYED;
    JSValue sub = JS_GetPropertyStr(ctx, o, "submenu");
    Win32Menu *sm = JS_IsObject(sub) ? JS_GetOpaque(sub, CLS_W32_MENU) : NULL;
    UINT_PTR id = 0;
    if (sm && sm->hmenu) {
        flags |= MF_POPUP; id = (UINT_PTR)sm->hmenu; sm->owned = false;
    } else {
        UINT mid = (UINT)get_opt_int(ctx, o, "id", (int)g_next_menu_id++);
        id = mid;
        JSValue fn = JS_GetPropertyStr(ctx, o, "onClick");
        if (JS_IsFunction(ctx, fn)) {
            Win32MenuItem *it = calloc(1, sizeof *it);
            it->id = mid; it->fn = JS_DupValue(ctx, fn);
            it->next = m->items; m->items = it;
        }
        JS_FreeValue(ctx, fn);
    }
    JS_FreeValue(ctx, sub);
    AppendMenuW(m->hmenu, flags, id, txt);
    free(txt);
    return JS_NewInt32(ctx, (int)id);
}
static JSValue mm_set_menu(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Node *n = get_node(argv[0]); Win32Menu *m = JS_GetOpaque(argv[1], CLS_W32_MENU);
    if (n && m && m->hmenu) { SetMenu(n->hwnd, m->hmenu); m->owned = false; DrawMenuBar(n->hwnd); }
    return JS_UNDEFINED;
}
static JSValue mm_show_popup(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Menu *m = JS_GetOpaque(t, CLS_W32_MENU);
    Win32Node *n = argc > 0 ? get_node(argv[0]) : NULL;
    if (!m || !m->hmenu || !n) return JS_UNDEFINED;
    POINT pt; GetCursorPos(&pt);
    if (argc > 2) { JS_ToInt32(ctx, (int32_t *)&pt.x, argv[1]); JS_ToInt32(ctx, (int32_t *)&pt.y, argv[2]); }
    SetForegroundWindow(n->hwnd);
    TrackPopupMenu(m->hmenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, n->hwnd, NULL);
    PostMessageW(n->hwnd, WM_NULL, 0, 0);
    return JS_UNDEFINED;
}
static JSValue mm_set_checked(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Menu *m = JS_GetOpaque(t, CLS_W32_MENU); int32_t id = 0; JS_ToInt32(ctx, &id, argv[0]);
    if (m && m->hmenu) CheckMenuItem(m->hmenu, (UINT)id, MF_BYCOMMAND | (JS_ToBool(ctx, argv[1]) ? MF_CHECKED : MF_UNCHECKED));
    return JS_DupValue(ctx, t);
}
static JSValue mm_set_enabled(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Menu *m = JS_GetOpaque(t, CLS_W32_MENU); int32_t id = 0; JS_ToInt32(ctx, &id, argv[0]);
    if (m && m->hmenu) EnableMenuItem(m->hmenu, (UINT)id, MF_BYCOMMAND | (JS_ToBool(ctx, argv[1]) ? MF_ENABLED : MF_GRAYED));
    return JS_DupValue(ctx, t);
}
static JSValue mm_set_text(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Menu *m = JS_GetOpaque(t, CLS_W32_MENU); int32_t id = 0; JS_ToInt32(ctx, &id, argv[0]);
    const char *s = JS_ToCString(ctx, argv[1]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    if (m && m->hmenu) ModifyMenuW(m->hmenu, (UINT)id, MF_BYCOMMAND | MF_STRING, (UINT_PTR)id, ws);
    free(ws); return JS_DupValue(ctx, t);
}
static JSValue mm_remove(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Menu *m = JS_GetOpaque(t, CLS_W32_MENU); int32_t pos = 0; JS_ToInt32(ctx, &pos, argv[0]);
    if (m && m->hmenu) RemoveMenu(m->hmenu, (UINT)pos, MF_BYPOSITION);
    return JS_DupValue(ctx, t);
}
static JSValue mm_destroy(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Menu *m = JS_GetOpaque(t, CLS_W32_MENU);
    if (m && m->hmenu) { DestroyMenu(m->hmenu); m->hmenu = NULL; m->owned = false; }
    return JS_UNDEFINED;
}
static const JSCFunctionListEntry menu_methods[] = {
    JS_CFUNC_DEF("append", 1, mm_append),
    JS_CFUNC_DEF("showPopup", 3, mm_show_popup),
    JS_CFUNC_DEF("setItemChecked", 2, mm_set_checked),
    JS_CFUNC_DEF("setItemEnabled", 2, mm_set_enabled),
    JS_CFUNC_DEF("setItemText", 2, mm_set_text),
    JS_CFUNC_DEF("removeItem", 1, mm_remove),
    JS_CFUNC_DEF("destroy", 0, mm_destroy),
};

static JSValue w_create_tray(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Node *n = get_node(argv[0]); if (!n) return JS_NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    Win32Tray *tr = calloc(1, sizeof *tr);
    tr->ctx = ctx; tr->hwnd = n->hwnd; tr->uid = g_next_tray_id++;
    tr->on_click = JS_GetPropertyStr(ctx, o, "onClick");
    tr->on_rclick = JS_GetPropertyStr(ctx, o, "onRightClick");
    JSValue mv = JS_GetPropertyStr(ctx, o, "menu");
    Win32Menu *m = JS_IsObject(mv) ? JS_GetOpaque(mv, CLS_W32_MENU) : NULL;
    if (m) tr->popup_menu = m->hmenu;
    JS_FreeValue(ctx, mv);

    tr->nid.cbSize = sizeof tr->nid;
    tr->nid.hWnd = n->hwnd;
    tr->nid.uID = tr->uid;
    tr->nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    tr->nid.uCallbackMessage = WM_ONI_TRAY;
    tr->nid.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wchar_t *tip = NULL; get_opt_str(ctx, o, "tooltip", &tip, L"OniJS");
    wcsncpy(tr->nid.szTip, tip, 127); free(tip);
    Shell_NotifyIconW(NIM_ADD, &tr->nid);
    tr->active = true;
    tr->next = g_trays; g_trays = tr;
    JSValue obj = JS_NewObjectProtoClass(ctx, g_proto_tray, CLS_W32_TRAY);
    JS_SetOpaque(obj, tr); return obj;
}
static JSValue tm_balloon(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Tray *tr = JS_GetOpaque(t, CLS_W32_TRAY); if (!tr || !tr->active) return JS_UNDEFINED;
    const char *ti = JS_ToCString(ctx, argv[0]), *mg = JS_ToCString(ctx, argv[1]);
    int32_t fl = NIIF_INFO; if (argc > 2) JS_ToInt32(ctx, &fl, argv[2]);
    wchar_t *wti = to_wide(ti), *wmg = to_wide(mg);
    tr->nid.uFlags |= NIF_INFO;
    wcsncpy(tr->nid.szInfoTitle, wti, 63);
    wcsncpy(tr->nid.szInfo, wmg, 255);
    tr->nid.dwInfoFlags = (DWORD)fl;
    Shell_NotifyIconW(NIM_MODIFY, &tr->nid);
    free(wti); free(wmg); JS_FreeCString(ctx, ti); JS_FreeCString(ctx, mg);
    return JS_DupValue(ctx, t);
}
static JSValue tm_destroy(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Tray *tr = JS_GetOpaque(t, CLS_W32_TRAY);
    if (tr && tr->active) { Shell_NotifyIconW(NIM_DELETE, &tr->nid); tr->active = false; }
    return JS_UNDEFINED;
}
static JSValue tm_set_tip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Tray *tr = JS_GetOpaque(t, CLS_W32_TRAY); if (!tr || !tr->active) return JS_UNDEFINED;
    const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    tr->nid.uFlags = NIF_TIP; wcsncpy(tr->nid.szTip, ws, 127); free(ws);
    Shell_NotifyIconW(NIM_MODIFY, &tr->nid); return JS_DupValue(ctx, t);
}
static JSValue tm_set_icon(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Tray *tr = JS_GetOpaque(t, CLS_W32_TRAY); if (!tr || !tr->active) return JS_UNDEFINED;
    const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    HICON ic = (HICON)LoadImageW(NULL, ws, IMAGE_ICON, 16, 16, LR_LOADFROMFILE); free(ws);
    if (ic) { tr->nid.uFlags = NIF_ICON; tr->nid.hIcon = ic; Shell_NotifyIconW(NIM_MODIFY, &tr->nid); }
    return JS_DupValue(ctx, t);
}
static JSValue tm_set_menu(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Tray *tr = JS_GetOpaque(t, CLS_W32_TRAY);
    Win32Menu *m = JS_IsObject(argv[0]) ? JS_GetOpaque(argv[0], CLS_W32_MENU) : NULL;
    if (tr) tr->popup_menu = m ? m->hmenu : NULL;
    return JS_DupValue(ctx, t);
}
static const JSCFunctionListEntry tray_methods[] = {
    JS_CFUNC_DEF("showBalloon", 3, tm_balloon),
    JS_CFUNC_DEF("setTooltip", 1, tm_set_tip),
    JS_CFUNC_DEF("setIcon", 1, tm_set_icon),
    JS_CFUNC_DEF("setMenu", 1, tm_set_menu),
    JS_CFUNC_DEF("destroy", 0, tm_destroy),
};

/* ------------------------------------------------------------------ */
/* Native Dialogs & Clipboard                                           */
/* ------------------------------------------------------------------ */

static JSValue w_msgbox(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    Win32Node *n = get_node(argv[0]);
    const char *txt = JS_ToCString(ctx, argv[1]);
    const char *ttl = argc > 2 ? JS_ToCString(ctx, argv[2]) : "OniJS";
    uint32_t fl = MB_OK | MB_ICONINFORMATION; if (argc > 3) JS_ToUint32(ctx, &fl, argv[3]);
    wchar_t *wt = to_wide(txt), *wttl = to_wide(ttl);
    int r = MessageBoxW(n ? n->hwnd : NULL, wt, wttl, fl);
    free(wt); free(wttl); JS_FreeCString(ctx, txt); if (argc > 2) JS_FreeCString(ctx, ttl);
    return JS_NewInt32(ctx, r);
}

static wchar_t *build_filter_str(JSContext *ctx, JSValueConst o) {
    JSValue flt = JS_GetPropertyStr(ctx, o, "filter");
    if (!JS_IsArray(flt)) { JS_FreeValue(ctx, flt); return NULL; }
    JSValue jl = JS_GetPropertyStr(ctx, flt, "length"); uint32_t len = 0; JS_ToUint32(ctx, &len, jl); JS_FreeValue(ctx, jl);
    if (len == 0) { JS_FreeValue(ctx, flt); return NULL; }
    size_t cap = 512, pos = 0;
    wchar_t *res = malloc(cap * sizeof(wchar_t));
    for (uint32_t i = 0; i < len; i++) {
        JSValue it = JS_GetPropertyUint32(ctx, flt, i);
        wchar_t *nm = NULL, *pat = NULL;
        get_opt_str(ctx, it, "name", &nm, L"Files");
        get_opt_str(ctx, it, "pattern", &pat, L"*.*");
        size_t nl = wcslen(nm) + 1, pl = wcslen(pat) + 1;
        while (pos + nl + pl + 2 >= cap) { cap *= 2; res = realloc(res, cap * sizeof(wchar_t)); }
        memcpy(res + pos, nm, nl * sizeof(wchar_t)); pos += nl;
        memcpy(res + pos, pat, pl * sizeof(wchar_t)); pos += pl;
        free(nm); free(pat); JS_FreeValue(ctx, it);
    }
    res[pos] = 0;
    JS_FreeValue(ctx, flt);
    return res;
}

static JSValue w_file_dialog(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, int save) {
    ensure_init();
    Win32Node *n = argc > 0 ? get_node(argv[0]) : NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t buf[16384] = { 0 };
    wchar_t *title = NULL; get_opt_str(ctx, o, "title", &title, NULL);
    wchar_t *dir = NULL; get_opt_str(ctx, o, "initialDir", &dir, NULL);
    wchar_t *ext = NULL; get_opt_str(ctx, o, "defaultExt", &ext, NULL);
    wchar_t *flt = build_filter_str(ctx, o);
    bool multi = !save && get_opt_bool(ctx, o, "multiSelect", false);
    OPENFILENAMEW ofn; memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = n ? n->hwnd : NULL;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = sizeof buf / sizeof(wchar_t);
    ofn.lpstrFilter = flt ? flt : L"All Files\0*.*\0";
    ofn.lpstrTitle = title;
    ofn.lpstrInitialDir = dir;
    ofn.lpstrDefExt = ext;
    ofn.Flags = OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST) |
                (multi ? (OFN_ALLOWMULTISELECT | OFN_EXPLORER) : 0) | OFN_NOCHANGEDIR;
    BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    free(title); free(dir); free(ext); free(flt);
    if (!ok) return JS_NULL;
    if (!multi) return new_js_wstr(ctx, buf);
    wchar_t *p = buf;
    size_t dlen = wcslen(p);
    if (p[dlen + 1] == 0) {
        JSValue arr = JS_NewArray(ctx);
        JS_SetPropertyUint32(ctx, arr, 0, new_js_wstr(ctx, p));
        return arr;
    }
    JSValue arr = JS_NewArray(ctx); uint32_t idx = 0;
    wchar_t *f = p + dlen + 1;
    while (*f) {
        wchar_t full[MAX_PATH]; swprintf(full, MAX_PATH, L"%s\\%s", p, f);
        JS_SetPropertyUint32(ctx, arr, idx++, new_js_wstr(ctx, full));
        f += wcslen(f) + 1;
    }
    return arr;
}
static JSValue w_open_file(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return w_file_dialog(ctx, t, argc, argv, 0); }
static JSValue w_save_file(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return w_file_dialog(ctx, t, argc, argv, 1); }

static JSValue w_browse_folder(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    Win32Node *n = argc > 0 ? get_node(argv[0]) : NULL;
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *title = NULL; get_opt_str(ctx, o, "title", &title, L"Select Folder");
    BROWSEINFOW bi; memset(&bi, 0, sizeof bi);
    bi.hwndOwner = n ? n->hwnd : NULL;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    free(title);
    if (!pidl) return JS_NULL;
    wchar_t path[MAX_PATH];
    BOOL ok = SHGetPathFromIDListW(pidl, path);
    CoTaskMemFree(pidl);
    return ok ? new_js_wstr(ctx, path) : JS_NULL;
}

static JSValue w_choose_color(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    Win32Node *n = argc > 0 ? get_node(argv[0]) : NULL;
    static COLORREF cust[16];
    CHOOSECOLORW cc; memset(&cc, 0, sizeof cc);
    cc.lStructSize = sizeof cc;
    cc.hwndOwner = n ? n->hwnd : NULL;
    cc.lpCustColors = cust;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (argc > 1) { int32_t rgb = 0; JS_ToInt32(ctx, &rgb, argv[1]); cc.rgbResult = (COLORREF)rgb; }
    if (!ChooseColorW(&cc)) return JS_NULL;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "r", JS_NewInt32(ctx, GetRValue(cc.rgbResult)));
    JS_SetPropertyStr(ctx, o, "g", JS_NewInt32(ctx, GetGValue(cc.rgbResult)));
    JS_SetPropertyStr(ctx, o, "b", JS_NewInt32(ctx, GetBValue(cc.rgbResult)));
    JS_SetPropertyStr(ctx, o, "colorRef", JS_NewInt32(ctx, (int)cc.rgbResult));
    return o;
}

static JSValue w_choose_font(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    Win32Node *n = argc > 0 ? get_node(argv[0]) : NULL;
    LOGFONTW lf; memset(&lf, 0, sizeof lf);
    CHOOSEFONTW cf; memset(&cf, 0, sizeof cf);
    cf.lStructSize = sizeof cf;
    cf.hwndOwner = n ? n->hwnd : NULL;
    cf.lpLogFont = &lf;
    cf.Flags = CF_SCREENFONTS | CF_EFFECTS;
    if (!ChooseFontW(&cf)) return JS_NULL;
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "family", new_js_wstr(ctx, lf.lfFaceName));
    JS_SetPropertyStr(ctx, o, "size", JS_NewInt32(ctx, cf.iPointSize / 10));
    JS_SetPropertyStr(ctx, o, "bold", JS_NewBool(ctx, lf.lfWeight >= FW_BOLD));
    JS_SetPropertyStr(ctx, o, "italic", JS_NewBool(ctx, lf.lfItalic != 0));
    return o;
}

static JSValue w_get_clip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    if (!OpenClipboard(NULL)) return JS_NewString(ctx, "");
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    JSValue v = JS_NewString(ctx, "");
    if (h) {
        const wchar_t *ws = (const wchar_t *)GlobalLock(h);
        if (ws) { v = new_js_wstr(ctx, ws); GlobalUnlock(h); }
    }
    CloseClipboard();
    return v;
}
static JSValue w_set_clip(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]); if (!s) return JS_FALSE;
    wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    size_t sz = (wcslen(ws) + 1) * sizeof(wchar_t);
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, sz);
    if (!hg) { free(ws); return JS_FALSE; }
    memcpy(GlobalLock(hg), ws, sz); GlobalUnlock(hg); free(ws);
    if (!OpenClipboard(NULL)) { GlobalFree(hg); return JS_FALSE; }
    EmptyClipboard(); SetClipboardData(CF_UNICODETEXT, hg); CloseClipboard();
    return JS_TRUE;
}

/* ---- TaskDialog, Monitors, Input, Shell, Registry ---- */
static JSValue w_task_dialog(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    Win32Node *n = get_node(argv[0]);
    JSValueConst o = argc > 1 ? argv[1] : JS_UNDEFINED;
    wchar_t *title = NULL, *header = NULL, *content = NULL, *footer = NULL;
    get_opt_str(ctx, o, "title", &title, L"OniJS");
    get_opt_str(ctx, o, "header", &header, NULL);
    get_opt_str(ctx, o, "content", &content, L"");
    get_opt_str(ctx, o, "footer", &footer, NULL);
    int btns = get_opt_int(ctx, o, "buttons", TDCBF_OK_BUTTON);
    int icon = get_opt_int(ctx, o, "icon", 0);

    HMODULE cc = GetModuleHandleW(L"comctl32.dll");
    typedef HRESULT(WINAPI * TDIndirectFn)(const TASKDIALOGCONFIG *, int *, int *, BOOL *);
    TDIndirectFn fn = cc ? (TDIndirectFn)(void *)GetProcAddress(cc, "TaskDialogIndirect") : NULL;
    int btn_res = IDOK; BOOL ver = FALSE;
    if (fn) {
        TASKDIALOGCONFIG cfg; memset(&cfg, 0, sizeof cfg);
        cfg.cbSize = sizeof cfg;
        cfg.hwndParent = n ? n->hwnd : NULL;
        cfg.dwCommonButtons = (TASKDIALOG_COMMON_BUTTON_FLAGS)btns;
        cfg.pszWindowTitle = title;
        cfg.pszMainInstruction = header;
        cfg.pszContent = content;
        cfg.pszFooter = footer;
        cfg.pszMainIcon = MAKEINTRESOURCEW(icon);
        fn(&cfg, &btn_res, NULL, &ver);
    } else {
        btn_res = MessageBoxW(n ? n->hwnd : NULL, content, title, MB_OK);
    }
    free(title); free(header); free(content); free(footer);
    JSValue r = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, r, "button", JS_NewInt32(ctx, btn_res));
    JS_SetPropertyStr(ctx, r, "verified", JS_NewBool(ctx, ver));
    return r;
}

typedef struct { JSContext *ctx; JSValue arr; uint32_t idx; } MonEnumCtx;
static BOOL CALLBACK enum_all_mon(HMONITOR hm, HDC hdc, LPRECT lprc, LPARAM data) {
    (void)hdc; (void)lprc;
    MonEnumCtx *mc = (MonEnumCtx *)data;
    MONITORINFOEXW mi; memset(&mi, 0, sizeof mi); mi.cbSize = sizeof mi;
    if (GetMonitorInfoW(hm, (LPMONITORINFO)&mi)) {
        JSValue o = JS_NewObject(mc->ctx);
        JS_SetPropertyStr(mc->ctx, o, "index", JS_NewUint32(mc->ctx, mc->idx));
        JS_SetPropertyStr(mc->ctx, o, "primary", JS_NewBool(mc->ctx, (mi.dwFlags & MONITORINFOF_PRIMARY) != 0));
        JS_SetPropertyStr(mc->ctx, o, "name", new_js_wstr(mc->ctx, mi.szDevice));
        JS_SetPropertyStr(mc->ctx, o, "x", JS_NewInt32(mc->ctx, mi.rcMonitor.left));
        JS_SetPropertyStr(mc->ctx, o, "y", JS_NewInt32(mc->ctx, mi.rcMonitor.top));
        JS_SetPropertyStr(mc->ctx, o, "width", JS_NewInt32(mc->ctx, mi.rcMonitor.right - mi.rcMonitor.left));
        JS_SetPropertyStr(mc->ctx, o, "height", JS_NewInt32(mc->ctx, mi.rcMonitor.bottom - mi.rcMonitor.top));
        JS_SetPropertyStr(mc->ctx, o, "workX", JS_NewInt32(mc->ctx, mi.rcWork.left));
        JS_SetPropertyStr(mc->ctx, o, "workY", JS_NewInt32(mc->ctx, mi.rcWork.top));
        JS_SetPropertyStr(mc->ctx, o, "workWidth", JS_NewInt32(mc->ctx, mi.rcWork.right - mi.rcWork.left));
        JS_SetPropertyStr(mc->ctx, o, "workHeight", JS_NewInt32(mc->ctx, mi.rcWork.bottom - mi.rcWork.top));
        JS_SetPropertyUint32(mc->ctx, mc->arr, mc->idx++, o);
    }
    return TRUE;
}
static JSValue w_get_monitors(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_init();
    MonEnumCtx mc = { ctx, JS_NewArray(ctx), 0 };
    EnumDisplayMonitors(NULL, NULL, enum_all_mon, (LPARAM)&mc);
    return mc.arr;
}

static JSValue w_get_cursor_pos(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    POINT pt = {0,0}; GetCursorPos(&pt);
    JSValue o = JS_NewObject(ctx); JS_SetPropertyStr(ctx, o, "x", JS_NewInt32(ctx, pt.x)); JS_SetPropertyStr(ctx, o, "y", JS_NewInt32(ctx, pt.y)); return o;
}
static JSValue w_set_cursor_pos(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t x = 0, y = 0; JS_ToInt32(ctx, &x, argv[0]); JS_ToInt32(ctx, &y, argv[1]);
    return JS_NewBool(ctx, SetCursorPos(x, y));
}
static JSValue w_is_key_down(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t vk = 0; JS_ToInt32(ctx, &vk, argv[0]); return JS_NewBool(ctx, (GetAsyncKeyState(vk) & 0x8000) != 0);
}
static JSValue w_get_key_state(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t vk = 0; JS_ToInt32(ctx, &vk, argv[0]); return JS_NewInt32(ctx, GetKeyState(vk));
}
static JSValue w_get_fg_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Node *n = find_node_by_hwnd(GetForegroundWindow());
    return n ? wrap_node(ctx, n) : JS_NULL;
}
static JSValue w_set_fg_win(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    Win32Node *n = get_node(argv[0]); return JS_NewBool(ctx, n ? SetForegroundWindow(n->hwnd) : false);
}
static JSValue w_open_url(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    INT_PTR r = (INT_PTR)ShellExecuteW(NULL, L"open", ws, NULL, NULL, SW_SHOWNORMAL); free(ws);
    return JS_NewBool(ctx, r > 32);
}
static JSValue w_show_in_explorer(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]); wchar_t *ws = to_wide(s); JS_FreeCString(ctx, s);
    wchar_t args[MAX_PATH + 32]; swprintf(args, MAX_PATH + 32, L"/select,\"%s\"", ws); free(ws);
    INT_PTR r = (INT_PTR)ShellExecuteW(NULL, L"open", L"explorer.exe", args, NULL, SW_SHOWNORMAL);
    return JS_NewBool(ctx, r > 32);
}
static JSValue w_get_known_folder(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *s = JS_ToCString(ctx, argv[0]);
    int csidl = CSIDL_PROFILE;
    if (!strcmp(s, "desktop")) csidl = CSIDL_DESKTOPDIRECTORY;
    else if (!strcmp(s, "documents")) csidl = CSIDL_PERSONAL;
    else if (!strcmp(s, "appdata")) csidl = CSIDL_APPDATA;
    else if (!strcmp(s, "localappdata")) csidl = CSIDL_LOCAL_APPDATA;
    else if (!strcmp(s, "downloads")) {
        JS_FreeCString(ctx, s);
        wchar_t prof[MAX_PATH];
        if (SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, 0, prof) == S_OK) {
            wcscat(prof, L"\\Downloads");
            return new_js_wstr(ctx, prof);
        }
        return JS_NULL;
    } else if (!strcmp(s, "temp")) {
        JS_FreeCString(ctx, s);
        wchar_t tmp[MAX_PATH];
        return GetTempPathW(MAX_PATH, tmp) ? new_js_wstr(ctx, tmp) : JS_NULL;
    }
    JS_FreeCString(ctx, s);
    wchar_t path[MAX_PATH];
    return SHGetFolderPathW(NULL, csidl, NULL, 0, path) == S_OK ? new_js_wstr(ctx, path) : JS_NULL;
}

static HKEY parse_hkey(JSContext *ctx, JSValueConst v) {
    if (JS_IsNumber(v)) { int64_t r = 0; JS_ToInt64(ctx, &r, v); return (HKEY)(uintptr_t)r; }
    const char *s = JS_ToCString(ctx, v);
    HKEY hk = HKEY_CURRENT_USER;
    if (s) {
        if (!strcmp(s, "HKLM") || !strcmp(s, "HKEY_LOCAL_MACHINE")) hk = HKEY_LOCAL_MACHINE;
        else if (!strcmp(s, "HKCR") || !strcmp(s, "HKEY_CLASSES_ROOT")) hk = HKEY_CLASSES_ROOT;
        else if (!strcmp(s, "HKU") || !strcmp(s, "HKEY_USERS")) hk = HKEY_USERS;
        JS_FreeCString(ctx, s);
    }
    return hk;
}
static JSValue w_reg_read(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HKEY root = parse_hkey(ctx, argv[0]);
    const char *sk = JS_ToCString(ctx, argv[1]), *nm = JS_ToCString(ctx, argv[2]);
    wchar_t *wsk = to_wide(sk), *wnm = to_wide(nm); JS_FreeCString(ctx, sk); JS_FreeCString(ctx, nm);
    DWORD type = 0, sz = 0;
    LSTATUS st = RegGetValueW(root, wsk, wnm, RRF_RT_ANY, &type, NULL, &sz);
    JSValue res = JS_NULL;
    if (st == ERROR_SUCCESS && sz > 0) {
        void *buf = malloc(sz + 4);
        if (RegGetValueW(root, wsk, wnm, RRF_RT_ANY, &type, buf, &sz) == ERROR_SUCCESS) {
            if (type == REG_DWORD) res = JS_NewUint32(ctx, *(DWORD *)buf);
            else if (type == REG_QWORD) res = JS_NewFloat64(ctx, (double)*(uint64_t *)buf);
            else if (type == REG_SZ || type == REG_EXPAND_SZ) res = new_js_wstr(ctx, (wchar_t *)buf);
        }
        free(buf);
    }
    free(wsk); free(wnm); return res;
}
static JSValue w_reg_write(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HKEY root = parse_hkey(ctx, argv[0]);
    const char *sk = JS_ToCString(ctx, argv[1]), *nm = JS_ToCString(ctx, argv[2]);
    wchar_t *wsk = to_wide(sk), *wnm = to_wide(nm); JS_FreeCString(ctx, sk); JS_FreeCString(ctx, nm);
    HKEY hk = NULL;
    LSTATUS st = RegCreateKeyExW(root, wsk, 0, NULL, 0, KEY_WRITE, NULL, &hk, NULL);
    bool ok = false;
    if (st == ERROR_SUCCESS) {
        if (JS_IsNumber(argv[3])) {
            uint32_t v = 0; JS_ToUint32(ctx, &v, argv[3]);
            ok = RegSetValueExW(hk, wnm, 0, REG_DWORD, (const BYTE *)&v, sizeof v) == ERROR_SUCCESS;
        } else {
            const char *sv = JS_ToCString(ctx, argv[3]); wchar_t *wsv = to_wide(sv); JS_FreeCString(ctx, sv);
            ok = RegSetValueExW(hk, wnm, 0, REG_SZ, (const BYTE *)wsv, (DWORD)((wcslen(wsv) + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
            free(wsv);
        }
        RegCloseKey(hk);
    }
    free(wsk); free(wnm); return JS_NewBool(ctx, ok);
}
static JSValue w_reg_delete(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    HKEY root = parse_hkey(ctx, argv[0]);
    const char *sk = JS_ToCString(ctx, argv[1]); wchar_t *wsk = to_wide(sk); JS_FreeCString(ctx, sk);
    bool ok = false;
    if (argc > 2 && JS_IsString(argv[2])) {
        const char *nm = JS_ToCString(ctx, argv[2]); wchar_t *wnm = to_wide(nm); JS_FreeCString(ctx, nm);
        HKEY hk = NULL;
        if (RegOpenKeyExW(root, wsk, 0, KEY_SET_VALUE, &hk) == ERROR_SUCCESS) {
            ok = RegDeleteValueW(hk, wnm) == ERROR_SUCCESS; RegCloseKey(hk);
        }
        free(wnm);
    } else {
        ok = RegDeleteKeyW(root, wsk) == ERROR_SUCCESS;
    }
    free(wsk); return JS_NewBool(ctx, ok);
}

static const JSCFunctionListEntry win32_funcs[] = {
    JS_CFUNC_DEF("init", 0, w_init),
    JS_CFUNC_DEF("pump", 0, w_pump),
    JS_CFUNC_DEF("run", 0, w_run),
    JS_CFUNC_DEF("quit", 1, w_quit),
    JS_CFUNC_DEF("getDpi", 1, w_get_dpi),
    JS_CFUNC_DEF("getScreenSize", 0, w_get_screen),
    JS_CFUNC_DEF("getWorkArea", 0, w_get_work_area),
    JS_CFUNC_DEF("isDarkTheme", 0, w_is_dark),
    JS_CFUNC_DEF("shellExecute", 5, w_shell_exec),
    JS_CFUNC_DEF("messageBeep", 1, w_beep),
    JS_CFUNC_DEF("playSound", 2, w_play_sound),
    JS_CFUNC_DEF("createWindow", 1, w_create_window),
    JS_CFUNC_DEF("createButton", 2, w_create_button),
    JS_CFUNC_DEF("createCheckBox", 2, w_create_checkbox),
    JS_CFUNC_DEF("createRadioButton", 2, w_create_radio),
    JS_CFUNC_DEF("createGroupBox", 2, w_create_groupbox),
    JS_CFUNC_DEF("createLabel", 2, w_create_label),
    JS_CFUNC_DEF("createLink", 2, w_create_link),
    JS_CFUNC_DEF("createEdit", 2, w_create_edit),
    JS_CFUNC_DEF("createComboBox", 2, w_create_combo),
    JS_CFUNC_DEF("createListBox", 2, w_create_listbox),
    JS_CFUNC_DEF("createListView", 2, w_create_listview),
    JS_CFUNC_DEF("createTreeView", 2, w_create_treeview),
    JS_CFUNC_DEF("createTabControl", 2, w_create_tab),
    JS_CFUNC_DEF("createProgressBar", 2, w_create_progress),
    JS_CFUNC_DEF("createSlider", 2, w_create_slider),
    JS_CFUNC_DEF("createUpDown", 2, w_create_updown),
    JS_CFUNC_DEF("createDateTimePicker", 2, w_create_dtp),
    JS_CFUNC_DEF("createStatusBar", 2, w_create_status),
    JS_CFUNC_DEF("createPanel", 2, w_create_panel),
    JS_CFUNC_DEF("createCanvas", 2, w_create_canvas),
    JS_CFUNC_DEF("createToolBar", 2, w_create_toolbar),
    JS_CFUNC_DEF("createRichEdit", 2, w_create_richedit),
    JS_CFUNC_DEF("createMonthCalendar", 2, w_create_monthcal),
    JS_CFUNC_DEF("createScrollBar", 2, w_create_scrollbar),
    JS_CFUNC_DEF("createSplitter", 2, w_create_splitter),
    JS_CFUNC_DEF("createPictureBox", 2, w_create_picture),
    JS_CFUNC_DEF("createIpAddress", 2, w_create_ipaddr),
    JS_CFUNC_DEF("createHotKey", 2, w_create_hotkey),
    JS_CFUNC_DEF("createRebar", 2, w_create_rebar),
    JS_CFUNC_DEF("createHeader", 2, w_create_header),
    JS_CFUNC_DEF("createMenu", 0, w_create_menu),
    JS_CFUNC_DEF("createPopupMenu", 0, w_create_popup_menu),
    JS_CFUNC_DEF("setMenu", 2, mm_set_menu),
    JS_CFUNC_DEF("createTrayIcon", 2, w_create_tray),
    JS_CFUNC_DEF("messageBox", 4, w_msgbox),
    JS_CFUNC_DEF("taskDialog", 2, w_task_dialog),
    JS_CFUNC_DEF("openFileDialog", 2, w_open_file),
    JS_CFUNC_DEF("saveFileDialog", 2, w_save_file),
    JS_CFUNC_DEF("browseFolderDialog", 2, w_browse_folder),
    JS_CFUNC_DEF("chooseColorDialog", 2, w_choose_color),
    JS_CFUNC_DEF("chooseFontDialog", 1, w_choose_font),
    JS_CFUNC_DEF("getClipboardText", 0, w_get_clip),
    JS_CFUNC_DEF("setClipboardText", 1, w_set_clip),
    JS_CFUNC_DEF("getMonitors", 0, w_get_monitors),
    JS_CFUNC_DEF("getCursorPos", 0, w_get_cursor_pos),
    JS_CFUNC_DEF("setCursorPos", 2, w_set_cursor_pos),
    JS_CFUNC_DEF("isKeyDown", 1, w_is_key_down),
    JS_CFUNC_DEF("getKeyState", 1, w_get_key_state),
    JS_CFUNC_DEF("getForegroundWindow", 0, w_get_fg_win),
    JS_CFUNC_DEF("setForegroundWindow", 1, w_set_fg_win),
    JS_CFUNC_DEF("openUrl", 1, w_open_url),
    JS_CFUNC_DEF("showInExplorer", 1, w_show_in_explorer),
    JS_CFUNC_DEF("getKnownFolder", 1, w_get_known_folder),
    JS_CFUNC_DEF("regRead", 3, w_reg_read),
    JS_CFUNC_DEF("regWrite", 4, w_reg_write),
    JS_CFUNC_DEF("regDelete", 3, w_reg_delete),
    /* Constants */
    JS_PROP_INT32_DEF("MB_OK", MB_OK, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MB_OKCANCEL", MB_OKCANCEL, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MB_YESNO", MB_YESNO, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MB_YESNOCANCEL", MB_YESNOCANCEL, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MB_ICONINFORMATION", MB_ICONINFORMATION, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MB_ICONWARNING", MB_ICONWARNING, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MB_ICONERROR", MB_ICONERROR, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MB_ICONQUESTION", MB_ICONQUESTION, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("IDOK", IDOK, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("IDCANCEL", IDCANCEL, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("IDYES", IDYES, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("IDNO", IDNO, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SW_HIDE", SW_HIDE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SW_SHOW", SW_SHOW, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SW_MINIMIZE", SW_MINIMIZE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SW_MAXIMIZE", SW_MAXIMIZE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SW_RESTORE", SW_RESTORE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MOD_ALT", MOD_ALT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MOD_CONTROL", MOD_CONTROL, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MOD_SHIFT", MOD_SHIFT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("MOD_WIN", MOD_WIN, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("NIIF_INFO", NIIF_INFO, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("NIIF_WARNING", NIIF_WARNING, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("NIIF_ERROR", NIIF_ERROR, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("TDCBF_OK_BUTTON", TDCBF_OK_BUTTON, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("TDCBF_YES_BUTTON", TDCBF_YES_BUTTON, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("TDCBF_NO_BUTTON", TDCBF_NO_BUTTON, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("TDCBF_CANCEL_BUTTON", TDCBF_CANCEL_BUTTON, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_ESCAPE", VK_ESCAPE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_RETURN", VK_RETURN, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_SPACE", VK_SPACE, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_TAB", VK_TAB, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_LEFT", VK_LEFT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_RIGHT", VK_RIGHT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_UP", VK_UP, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_DOWN", VK_DOWN, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_F1", VK_F1, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_F5", VK_F5, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_F11", VK_F11, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_SHIFT", VK_SHIFT, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_CONTROL", VK_CONTROL, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("VK_MENU", VK_MENU, JS_PROP_C_W_E),
};

static JSClassDef def_node = { "Win32Node", .finalizer = fin_node };
static JSClassDef def_menu = { "Win32Menu", .finalizer = fin_menu };
static JSClassDef def_tray = { "Win32Tray", .finalizer = fin_tray };

void js_win32_init(JSContext *ctx, JSValue global) {
    JSRuntime *rt = JS_GetRuntime(ctx);
    JS_NewClassID(rt, &CLS_W32_NODE); JS_NewClass(rt, CLS_W32_NODE, &def_node);
    JS_NewClassID(rt, &CLS_W32_MENU); JS_NewClass(rt, CLS_W32_MENU, &def_menu);
    JS_NewClassID(rt, &CLS_W32_TRAY); JS_NewClass(rt, CLS_W32_TRAY, &def_tray);

    g_proto_node = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, g_proto_node, node_methods, sizeof node_methods / sizeof node_methods[0]);
    JS_SetClassProto(ctx, CLS_W32_NODE, g_proto_node);

    g_proto_menu = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, g_proto_menu, menu_methods, sizeof menu_methods / sizeof menu_methods[0]);
    JS_SetClassProto(ctx, CLS_W32_MENU, g_proto_menu);

    g_proto_tray = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, g_proto_tray, tray_methods, sizeof tray_methods / sizeof tray_methods[0]);
    JS_SetClassProto(ctx, CLS_W32_TRAY, g_proto_tray);

    JSValue w = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, w, win32_funcs, sizeof win32_funcs / sizeof win32_funcs[0]);
    JS_SetPropertyStr(ctx, global, "win32", w);
}

void js_win32_shutdown(JSContext *ctx) {
    Win32Tray *tr = g_trays;
    while (tr) {
        Win32Tray *nx = tr->next;
        if (tr->active) Shell_NotifyIconW(NIM_DELETE, &tr->nid);
        JS_FreeValue(ctx, tr->on_click);
        JS_FreeValue(ctx, tr->on_rclick);
        free(tr); tr = nx;
    }
    g_trays = NULL;

    Win32Menu *m = g_menus;
    while (m) {
        Win32Menu *nx = m->next;
        Win32MenuItem *it = m->items;
        while (it) { Win32MenuItem *inx = it->next; JS_FreeValue(ctx, it->fn); free(it); it = inx; }
        if (m->owned && m->hmenu) DestroyMenu(m->hmenu);
        free(m); m = nx;
    }
    g_menus = NULL;

    Win32Node *n = g_nodes;
    while (n) {
        Win32Node *nx = n->next;
        node_clear_evs(n);
        if (!JS_IsUndefined(n->canvas_obj)) JS_FreeValue(ctx, n->canvas_obj);
        if (n->hwnd && !n->destroyed) DestroyWindow(n->hwnd);
        if (n->tooltip && IsWindow(n->tooltip)) DestroyWindow(n->tooltip);
        if (n->font) DeleteObject(n->font);
        if (n->bg_brush) DeleteObject(n->bg_brush);
        if (n->icon_big) DestroyIcon(n->icon_big);
        if (n->icon_small) DestroyIcon(n->icon_small);
        if (n->bmp) DeleteObject(n->bmp);
        free(n); n = nx;
    }
    g_nodes = NULL;
}

#else
void js_win32_init(JSContext *ctx, JSValue global) { JS_SetPropertyStr(ctx, global, "win32", JS_UNDEFINED); }
void js_win32_shutdown(JSContext *ctx) { (void)ctx; }
bool js_win32_has_windows(void) { return false; }
void js_win32_pump_messages(void) {}
#endif
