/* OniJS command line: oni [options] script.js [args...] */
#include "oni.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(void) {
    puts("OniJS " ONI_VERSION " - JavaScript runtime with a native Canvas 2D API\n\n"
         "usage: oni [options] <script.js|script.mjs> [args...]\n\n"
         "options:\n"
         "  --headless            render without a window (servers, tests, CI)\n"
         "  --size WxH            initial size of the global `canvas` (default 800x600)\n"
         "  --title TEXT          window title\n"
         "  --frames N            exit after N animation frames\n"
         "  --screenshot FILE     write the global `canvas` to a PNG when the program ends\n"
         "  --no-throttle         do not pace requestAnimationFrame to 60 Hz (benchmarks)\n"
         "  --fps N               target animation frame rate (default 60)\n"
         "  -v, --version         print version\n"
         "  -h, --help            show this help");
}

int main(int argc, char **argv) {
    bool headless = false, nothrottle = false;
    int max_frames = 0, w = 800, h = 600; double fps = 60;
    const char *shot = NULL, *title = "OniJS", *script = NULL;
    int i = 1;
    for (; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] != '-' || !strcmp(a, "-")) break;
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) { usage(); return 0; }
        else if (!strcmp(a, "-v") || !strcmp(a, "--version")) { puts("OniJS " ONI_VERSION); return 0; }
        else if (!strcmp(a, "--headless")) headless = true;
        else if (!strcmp(a, "--no-throttle")) nothrottle = true;
        else if (!strcmp(a, "--frames") && i + 1 < argc) max_frames = atoi(argv[++i]);
        else if (!strcmp(a, "--fps") && i + 1 < argc) fps = atof(argv[++i]);
        else if (!strcmp(a, "--screenshot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(a, "--title") && i + 1 < argc) title = argv[++i];
        else if (!strcmp(a, "--size") && i + 1 < argc) { if (sscanf(argv[++i], "%dx%d", &w, &h) != 2) { fprintf(stderr, "oni: bad --size\n"); return 2; } }
        else { fprintf(stderr, "oni: unknown option '%s' (try --help)\n", a); return 2; }
    }
    if (i >= argc) { usage(); return 2; }
    script = argv[i++];

    if (!plat_init(headless)) return 1;
    OniRuntime *o = oni_new();
    o->headless = headless; o->max_frames = max_frames; o->screenshot = shot; o->title = title;
    o->init_w = w; o->init_h = h;
    o->frame_ms = nothrottle ? 0 : (fps > 0 ? 1000.0 / fps : 1000.0 / 60);
    o->script_argc = argc - i; o->script_argv = argv + i;
    int rc = oni_run_file(o, script);
    fflush(stdout);
    oni_free(o);
    plat_shutdown();
    return rc;
}
