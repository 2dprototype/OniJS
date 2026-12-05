/*
 * Native filesystem (`__oniFs`) and OS (`__oniOs`) bindings for OniJS.
 */
#include "oni.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <io.h>
#include <shlobj.h>
#define stat_fn _wstat64
#define stat_st struct _stat64
#else
#include <unistd.h>
#include <dirent.h>
#include <sys/utsname.h>
#include <pwd.h>
#define stat_fn stat
#define stat_st struct stat
#endif

#ifdef _WIN32
static wchar_t *fs_to_wide(const char *s) {
    if (!s) return wcsdup(L"");
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = malloc((size_t)n * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}
static char *fs_to_utf8(const wchar_t *w) {
    if (!w) return strdup("");
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s = malloc((size_t)n);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    return s;
}
static JSValue fs_new_wstr(JSContext *ctx, const wchar_t *w) {
    char *u = fs_to_utf8(w); JSValue v = JS_NewString(ctx, u); free(u); return v;
}
#endif

static const uint8_t *fs_bytes(JSContext *ctx, JSValueConst v, size_t *len) {
    size_t off = 0, blen = 0;
    JSValue ab = JS_GetTypedArrayBuffer(ctx, v, &off, &blen, NULL);
    if (!JS_IsException(ab)) {
        size_t full = 0; uint8_t *p = JS_GetArrayBuffer(ctx, &full, ab);
        JS_FreeValue(ctx, ab);
        if (p) { *len = blen; return p + off; }
    } else {
        JS_FreeValue(ctx, JS_GetException(ctx));
    }
    return JS_GetArrayBuffer(ctx, len, v);
}

/* ------------------------------------------------------------------ */
/* Filesystem (__oniFs)                                                 */
/* ------------------------------------------------------------------ */

static JSValue f_read(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p); FILE *f = _wfopen(wp, L"rb"); free(wp);
#else
    FILE *f = fopen(p, "rb");
#endif
    if (!f) { JSValue e = JS_ThrowReferenceError(ctx, "ENOENT: no such file '%s'", p); JS_FreeCString(ctx, p); return e; }
    JS_FreeCString(ctx, p);
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz < 0) sz = 0;
    uint8_t *buf = malloc((size_t)sz + 1);
    size_t nr = sz > 0 ? fread(buf, 1, (size_t)sz, f) : 0;
    fclose(f);
    JSValue ab = JS_NewArrayBufferCopy(ctx, buf, nr);
    free(buf);
    return ab;
}

static JSValue f_write_mode(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv, bool append) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
    size_t len = 0; const uint8_t *b = NULL; const char *sb = NULL;
    if (JS_IsString(argv[1])) { sb = JS_ToCStringLen(ctx, &len, argv[1]); b = (const uint8_t *)sb; }
    else b = fs_bytes(ctx, argv[1], &len);
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p); FILE *f = _wfopen(wp, append ? L"ab" : L"wb"); free(wp);
#else
    FILE *f = fopen(p, append ? "ab" : "wb");
#endif
    if (!f) {
        if (sb) JS_FreeCString(ctx, sb);
        JSValue e = JS_ThrowReferenceError(ctx, "cannot open '%s' for writing", p);
        JS_FreeCString(ctx, p); return e;
    }
    if (b && len > 0) fwrite(b, 1, len, f);
    fclose(f);
    if (sb) JS_FreeCString(ctx, sb);
    JS_FreeCString(ctx, p);
    return JS_UNDEFINED;
}
static JSValue f_write(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return f_write_mode(ctx, t, argc, argv, false); }
static JSValue f_append(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) { return f_write_mode(ctx, t, argc, argv, true); }

static JSValue f_stat(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
    stat_st st; memset(&st, 0, sizeof st);
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p); int rc = _wstat64(wp, &st); free(wp);
#else
    int rc = stat(p, &st);
#endif
    if (rc != 0) { JSValue e = JS_ThrowReferenceError(ctx, "ENOENT: '%s'", p); JS_FreeCString(ctx, p); return e; }
    JS_FreeCString(ctx, p);
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyStr(ctx, o, "size", JS_NewFloat64(ctx, (double)st.st_size));
    JS_SetPropertyStr(ctx, o, "mode", JS_NewInt32(ctx, (int)st.st_mode));
    JS_SetPropertyStr(ctx, o, "mtimeMs", JS_NewFloat64(ctx, (double)st.st_mtime * 1000.0));
    JS_SetPropertyStr(ctx, o, "atimeMs", JS_NewFloat64(ctx, (double)st.st_atime * 1000.0));
    JS_SetPropertyStr(ctx, o, "ctimeMs", JS_NewFloat64(ctx, (double)st.st_ctime * 1000.0));
    JS_SetPropertyStr(ctx, o, "isFile", JS_NewBool(ctx, (st.st_mode & S_IFMT) == S_IFREG));
    JS_SetPropertyStr(ctx, o, "isDirectory", JS_NewBool(ctx, (st.st_mode & S_IFMT) == S_IFDIR));
    return o;
}

static JSValue f_exists(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_FALSE;
    stat_st st;
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p); int rc = _wstat64(wp, &st); free(wp);
#else
    int rc = stat(p, &st);
#endif
    JS_FreeCString(ctx, p);
    return JS_NewBool(ctx, rc == 0);
}

static JSValue f_readdir(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
    bool with_types = argc > 1 && JS_ToBool(ctx, argv[1]);
    JSValue arr = JS_NewArray(ctx); uint32_t idx = 0;
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p);
    size_t wl = wcslen(wp);
    wchar_t *pat = malloc((wl + 4) * sizeof(wchar_t));
    wcscpy(pat, wp); wcscat(pat, L"\\*");
    free(wp);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pat, &fd);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) { JS_FreeValue(ctx, arr); JSValue e = JS_ThrowReferenceError(ctx, "cannot readdir '%s'", p); JS_FreeCString(ctx, p); return e; }
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (with_types) {
            JSValue e = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, e, "name", fs_new_wstr(ctx, fd.cFileName));
            bool is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            JS_SetPropertyStr(ctx, e, "isDirectory", JS_NewBool(ctx, is_dir));
            JS_SetPropertyStr(ctx, e, "isFile", JS_NewBool(ctx, !is_dir));
            JS_SetPropertyUint32(ctx, arr, idx++, e);
        } else {
            JS_SetPropertyUint32(ctx, arr, idx++, fs_new_wstr(ctx, fd.cFileName));
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(p);
    if (!d) { JS_FreeValue(ctx, arr); JSValue e = JS_ThrowReferenceError(ctx, "cannot readdir '%s'", p); JS_FreeCString(ctx, p); return e; }
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        if (with_types) {
            JSValue e = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, e, "name", JS_NewString(ctx, de->d_name));
            JS_SetPropertyStr(ctx, e, "isDirectory", JS_NewBool(ctx, de->d_type == DT_DIR));
            JS_SetPropertyStr(ctx, e, "isFile", JS_NewBool(ctx, de->d_type == DT_REG));
            JS_SetPropertyUint32(ctx, arr, idx++, e);
        } else {
            JS_SetPropertyUint32(ctx, arr, idx++, JS_NewString(ctx, de->d_name));
        }
    }
    closedir(d);
#endif
    JS_FreeCString(ctx, p);
    return arr;
}

static bool mkdir_one(const char *p) {
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p); int rc = _wmkdir(wp); free(wp); return rc == 0 || errno == EEXIST;
#else
    return mkdir(p, 0755) == 0 || errno == EEXIST;
#endif
}

static JSValue f_mkdir(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
    bool rec = argc > 1 && JS_ToBool(ctx, argv[1]);
    if (!rec) {
        bool ok = mkdir_one(p);
        JS_FreeCString(ctx, p);
        return ok ? JS_UNDEFINED : JS_ThrowReferenceError(ctx, "mkdir failed");
    }
    char *buf = strdup(p);
    for (char *q = buf + 1; *q; q++) {
        if (*q == '/' || *q == '\\') {
            if (q > buf && q[-1] == ':') continue;
            char sv = *q; *q = 0; mkdir_one(buf); *q = sv;
        }
    }
    bool ok = mkdir_one(buf);
    free(buf); JS_FreeCString(ctx, p);
    return ok ? JS_UNDEFINED : JS_ThrowReferenceError(ctx, "mkdir failed");
}

static JSValue f_rmdir(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p); int rc = _wrmdir(wp); free(wp);
#else
    int rc = rmdir(p);
#endif
    JS_FreeCString(ctx, p);
    return rc == 0 ? JS_UNDEFINED : JS_ThrowReferenceError(ctx, "rmdir failed");
}

static JSValue f_unlink(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p); int rc = _wunlink(wp); free(wp);
#else
    int rc = unlink(p);
#endif
    JS_FreeCString(ctx, p);
    return rc == 0 ? JS_UNDEFINED : JS_ThrowReferenceError(ctx, "unlink failed");
}

static JSValue f_rename(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *a = JS_ToCString(ctx, argv[0]), *b = JS_ToCString(ctx, argv[1]);
#ifdef _WIN32
    wchar_t *wa = fs_to_wide(a), *wb = fs_to_wide(b);
    int rc = MoveFileExW(wa, wb, MOVEFILE_REPLACE_EXISTING) ? 0 : -1;
    free(wa); free(wb);
#else
    int rc = rename(a, b);
#endif
    JS_FreeCString(ctx, a); JS_FreeCString(ctx, b);
    return rc == 0 ? JS_UNDEFINED : JS_ThrowReferenceError(ctx, "rename failed");
}

static JSValue f_copy(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *a = JS_ToCString(ctx, argv[0]), *b = JS_ToCString(ctx, argv[1]);
#ifdef _WIN32
    wchar_t *wa = fs_to_wide(a), *wb = fs_to_wide(b);
    BOOL ok = CopyFileW(wa, wb, FALSE);
    free(wa); free(wb);
#else
    FILE *fa = fopen(a, "rb"), *fb = fa ? fopen(b, "wb") : NULL;
    BOOL ok = fa && fb;
    if (ok) { char buf[8192]; size_t n; while ((n = fread(buf, 1, sizeof buf, fa)) > 0) fwrite(buf, 1, n, fb); }
    if (fa) fclose(fa); if (fb) fclose(fb);
#endif
    JS_FreeCString(ctx, a); JS_FreeCString(ctx, b);
    return ok ? JS_UNDEFINED : JS_ThrowReferenceError(ctx, "copyFile failed");
}

static JSValue f_realpath(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); if (!p) return JS_EXCEPTION;
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p), full[MAX_PATH];
    DWORD r = GetFullPathNameW(wp, MAX_PATH, full, NULL);
    free(wp); JS_FreeCString(ctx, p);
    return r > 0 ? fs_new_wstr(ctx, full) : JS_ThrowReferenceError(ctx, "realpath failed");
#else
    char *rp = realpath(p, NULL); JS_FreeCString(ctx, p);
    if (!rp) return JS_ThrowReferenceError(ctx, "realpath failed");
    JSValue v = JS_NewString(ctx, rp); free(rp); return v;
#endif
}

static JSValue f_chmod(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]); int32_t m = 0644; JS_ToInt32(ctx, &m, argv[1]);
#ifdef _WIN32
    wchar_t *wp = fs_to_wide(p); int rc = _wchmod(wp, m); free(wp);
#else
    int rc = chmod(p, (mode_t)m);
#endif
    JS_FreeCString(ctx, p);
    return rc == 0 ? JS_UNDEFINED : JS_ThrowReferenceError(ctx, "chmod failed");
}

static JSValue f_open(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    const char *p = JS_ToCString(ctx, argv[0]);
    const char *fl = argc > 1 && JS_IsString(argv[1]) ? JS_ToCString(ctx, argv[1]) : "r";
    int flags = O_RDONLY;
    if (fl && !strcmp(fl, "w")) flags = O_WRONLY | O_CREAT | O_TRUNC;
    else if (fl && !strcmp(fl, "a")) flags = O_WRONLY | O_CREAT | O_APPEND;
    else if (fl && !strcmp(fl, "r+")) flags = O_RDWR;
    else if (fl && !strcmp(fl, "w+")) flags = O_RDWR | O_CREAT | O_TRUNC;
#ifdef _WIN32
    flags |= _O_BINARY;
    wchar_t *wp = fs_to_wide(p); int fd = _wopen(wp, flags, 0644); free(wp);
#else
    int fd = open(p, flags, 0644);
#endif
    JS_FreeCString(ctx, p);
    if (argc > 1 && JS_IsString(argv[1])) JS_FreeCString(ctx, fl);
    return fd >= 0 ? JS_NewInt32(ctx, fd) : JS_ThrowReferenceError(ctx, "open failed");
}
static JSValue f_read_fd(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t fd = -1, len = 0; JS_ToInt32(ctx, &fd, argv[0]); JS_ToInt32(ctx, &len, argv[1]);
    uint8_t *buf = malloc((size_t)len);
    int r = (int)read(fd, buf, (unsigned int)len);
    if (r < 0) { free(buf); return JS_ThrowReferenceError(ctx, "read failed"); }
    JSValue ab = JS_NewArrayBufferCopy(ctx, buf, (size_t)r); free(buf); return ab;
}
static JSValue f_write_fd(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t fd = -1; JS_ToInt32(ctx, &fd, argv[0]);
    size_t len = 0; const uint8_t *b = NULL; const char *sb = NULL;
    if (JS_IsString(argv[1])) { sb = JS_ToCStringLen(ctx, &len, argv[1]); b = (const uint8_t *)sb; }
    else b = fs_bytes(ctx, argv[1], &len);
    int w = (int)write(fd, b, (unsigned int)len);
    if (sb) JS_FreeCString(ctx, sb);
    return w >= 0 ? JS_NewInt32(ctx, w) : JS_ThrowReferenceError(ctx, "write failed");
}
static JSValue f_close_fd(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int32_t fd = -1; JS_ToInt32(ctx, &fd, argv[0]); close(fd); return JS_UNDEFINED;
}

/* ------------------------------------------------------------------ */
/* OS (__oniOs)                                                         */
/* ------------------------------------------------------------------ */

static JSValue o_hostname(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
#ifdef _WIN32
    wchar_t buf[256]; DWORD sz = 256;
    if (GetComputerNameW(buf, &sz)) return fs_new_wstr(ctx, buf);
    return JS_NewString(ctx, "localhost");
#else
    char buf[256]; if (gethostname(buf, sizeof buf) == 0) return JS_NewString(ctx, buf);
    return JS_NewString(ctx, "localhost");
#endif
}

static JSValue o_homedir(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    if (SHGetFolderPathW(NULL, CSIDL_PROFILE, NULL, 0, buf) == S_OK) return fs_new_wstr(ctx, buf);
    const char *p = getenv("USERPROFILE"); return JS_NewString(ctx, p ? p : "C:\\");
#else
    const char *p = getenv("HOME"); return JS_NewString(ctx, p ? p : "/");
#endif
}

static JSValue o_tmpdir(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, buf);
    if (n > 0) { if (n > 1 && buf[n - 1] == L'\\') buf[n - 1] = 0; return fs_new_wstr(ctx, buf); }
    return JS_NewString(ctx, "C:\\Temp");
#else
    const char *p = getenv("TMPDIR"); return JS_NewString(ctx, p ? p : "/tmp");
#endif
}

static JSValue o_mem(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    JSValue o = JS_NewObject(ctx);
#ifdef _WIN32
    MEMORYSTATUSEX ms; ms.dwLength = sizeof ms;
    GlobalMemoryStatusEx(&ms);
    JS_SetPropertyStr(ctx, o, "total", JS_NewFloat64(ctx, (double)ms.ullTotalPhys));
    JS_SetPropertyStr(ctx, o, "free", JS_NewFloat64(ctx, (double)ms.ullAvailPhys));
#else
    JS_SetPropertyStr(ctx, o, "total", JS_NewFloat64(ctx, 0));
    JS_SetPropertyStr(ctx, o, "free", JS_NewFloat64(ctx, 0));
#endif
    return o;
}

static JSValue o_uptime(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
#ifdef _WIN32
    return JS_NewFloat64(ctx, (double)GetTickCount64() / 1000.0);
#else
    return JS_NewFloat64(ctx, 0);
#endif
}

static JSValue o_cpus(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    JSValue arr = JS_NewArray(ctx);
    int n = 1;
    char model[128] = "CPU";
#ifdef _WIN32
    SYSTEM_INFO si; GetSystemInfo(&si);
    n = (int)si.dwNumberOfProcessors;
    DWORD sz = sizeof model;
    RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString", RRF_RT_REG_SZ, NULL, model, &sz);
#endif
    for (int i = 0; i < n; i++) {
        JSValue c = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, c, "model", JS_NewString(ctx, model));
        JS_SetPropertyStr(ctx, c, "speed", JS_NewInt32(ctx, 0));
        JS_SetPropertyUint32(ctx, arr, (uint32_t)i, c);
    }
    return arr;
}

static JSValue o_userinfo(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    JSValue o = JS_NewObject(ctx);
#ifdef _WIN32
    wchar_t un[256]; DWORD sz = 256;
    if (GetUserNameW(un, &sz)) JS_SetPropertyStr(ctx, o, "username", fs_new_wstr(ctx, un));
    else JS_SetPropertyStr(ctx, o, "username", JS_NewString(ctx, "user"));
    JS_SetPropertyStr(ctx, o, "uid", JS_NewInt32(ctx, -1));
    JS_SetPropertyStr(ctx, o, "gid", JS_NewInt32(ctx, -1));
    JS_SetPropertyStr(ctx, o, "shell", JS_NULL);
#else
    const char *u = getenv("USER");
    JS_SetPropertyStr(ctx, o, "username", JS_NewString(ctx, u ? u : "user"));
    JS_SetPropertyStr(ctx, o, "uid", JS_NewInt32(ctx, (int)getuid()));
    JS_SetPropertyStr(ctx, o, "gid", JS_NewInt32(ctx, (int)getgid()));
    JS_SetPropertyStr(ctx, o, "shell", JS_NewString(ctx, getenv("SHELL") ? getenv("SHELL") : "/bin/sh"));
#endif
    JS_SetPropertyStr(ctx, o, "homedir", o_homedir(ctx, t, 0, NULL));
    return o;
}

static JSValue o_release(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
#ifdef _WIN32
    return JS_NewString(ctx, "10.0");
#else
    struct utsname u; if (uname(&u) == 0) return JS_NewString(ctx, u.release);
    return JS_NewString(ctx, "0.0");
#endif
}

static const JSCFunctionListEntry fs_funcs[] = {
    JS_CFUNC_DEF("readFile", 1, f_read),
    JS_CFUNC_DEF("writeFile", 2, f_write),
    JS_CFUNC_DEF("appendFile", 2, f_append),
    JS_CFUNC_DEF("stat", 1, f_stat),
    JS_CFUNC_DEF("exists", 1, f_exists),
    JS_CFUNC_DEF("readdir", 2, f_readdir),
    JS_CFUNC_DEF("mkdir", 2, f_mkdir),
    JS_CFUNC_DEF("rmdir", 1, f_rmdir),
    JS_CFUNC_DEF("unlink", 1, f_unlink),
    JS_CFUNC_DEF("rename", 2, f_rename),
    JS_CFUNC_DEF("copyFile", 2, f_copy),
    JS_CFUNC_DEF("realpath", 1, f_realpath),
    JS_CFUNC_DEF("chmod", 2, f_chmod),
    JS_CFUNC_DEF("open", 2, f_open),
    JS_CFUNC_DEF("read", 2, f_read_fd),
    JS_CFUNC_DEF("write", 2, f_write_fd),
    JS_CFUNC_DEF("close", 1, f_close_fd),
};

static const JSCFunctionListEntry os_funcs[] = {
    JS_CFUNC_DEF("hostname", 0, o_hostname),
    JS_CFUNC_DEF("homedir", 0, o_homedir),
    JS_CFUNC_DEF("tmpdir", 0, o_tmpdir),
    JS_CFUNC_DEF("mem", 0, o_mem),
    JS_CFUNC_DEF("uptime", 0, o_uptime),
    JS_CFUNC_DEF("cpus", 0, o_cpus),
    JS_CFUNC_DEF("userInfo", 0, o_userinfo),
    JS_CFUNC_DEF("release", 0, o_release),
};

void js_fs_os_init(JSContext *ctx, JSValue global) {
    JSValue fso = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, fso, fs_funcs, sizeof fs_funcs / sizeof fs_funcs[0]);
    JS_SetPropertyStr(ctx, global, "__oniFs", fso);

    JSValue oso = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, oso, os_funcs, sizeof os_funcs / sizeof os_funcs[0]);
    JS_SetPropertyStr(ctx, global, "__oniOs", oso);
}
