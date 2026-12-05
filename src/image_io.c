#include "oni.h"
#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_FAILURE_USERMSG
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

/* Decode any stb-supported image (PNG/JPEG/GIF first frame/BMP/TGA/PSD/HDR/PIC/PNM) into a premultiplied pixmap. */
Pixmap *oni_decode_image(const uint8_t *data, size_t len, const char **err) {
    int w, h, n;
    uint8_t *px = stbi_load_from_memory(data, (int)len, &w, &h, &n, 4);
    if (!px) { if (err) *err = stbi_failure_reason(); return NULL; }
    Pixmap *pm = pixmap_from_rgba(w, h, px);
    stbi_image_free(px);
    return pm;
}

typedef struct { uint8_t *d; size_t n, cap; } Buf;
static void buf_write(void *ctx, void *data, int size) {
    Buf *b = ctx;
    if (b->n + size > b->cap) { b->cap = (b->n + size) * 2; b->d = realloc(b->d, b->cap); }
    memcpy(b->d + b->n, data, size); b->n += size;
}

/* format: "png" | "jpeg" | "bmp". Returns malloc'd buffer. */
uint8_t *oni_encode_image(const Pixmap *pm, const char *format, int quality, size_t *out_len) {
    size_t n = (size_t)pm->w * pm->h * 4;
    uint8_t *rgba = malloc(n ? n : 1);
    if (!rgba) return NULL;
    pixmap_read_straight(pm, 0, 0, pm->w, pm->h, rgba);
    Buf b = {0};
    int ok = 0;
    if (!strcmp(format, "jpeg")) {
        /* JPEG has no alpha: composite over black like browsers do */
        for (size_t i = 0; i < (size_t)pm->w * pm->h; i++) { uint32_t a = rgba[i*4+3]; for (int k = 0; k < 3; k++) rgba[i*4+k] = (uint8_t)(rgba[i*4+k] * a / 255); }
        ok = stbi_write_jpg_to_func(buf_write, &b, pm->w, pm->h, 4, rgba, quality);
    } else if (!strcmp(format, "bmp")) ok = stbi_write_bmp_to_func(buf_write, &b, pm->w, pm->h, 4, rgba);
    else ok = stbi_write_png_to_func(buf_write, &b, pm->w, pm->h, 4, rgba, pm->w * 4);
    free(rgba);
    if (!ok) { free(b.d); return NULL; }
    *out_len = b.n;
    return b.d;
}

bool oni_save_png(Pixmap *pm, const char *path) {
    size_t n; uint8_t *d = oni_encode_image(pm, "png", 90, &n);
    if (!d) return false;
    FILE *f = fopen(path, "wb");
    if (!f) { free(d); return false; }
    fwrite(d, 1, n, f); fclose(f); free(d);
    return true;
}

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
char *oni_base64_encode(const uint8_t *d, size_t n) {
    char *o = malloc((n + 2) / 3 * 4 + 1), *p = o;
    if (!o) return NULL;
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        *p++ = B64[v >> 18]; *p++ = B64[(v >> 12) & 63];
        *p++ = i + 1 < n ? B64[(v >> 6) & 63] : '='; *p++ = i + 2 < n ? B64[v & 63] : '=';
    }
    *p = 0;
    return o;
}
uint8_t *oni_base64_decode(const char *s, size_t len, size_t *out) {
    uint8_t *o = malloc(len / 4 * 3 + 3), *p = o;
    if (!o) return NULL;
    uint32_t acc = 0; int bits = 0;
    for (size_t i = 0; i < len; i++) {
        const char *q = strchr(B64, s[i]);
        if (s[i] == '=' || s[i] == 0) break;
        if (!q) continue; /* skip whitespace / invalid */
        acc = acc << 6 | (uint32_t)(q - B64); bits += 6;
        if (bits >= 8) { bits -= 8; *p++ = (uint8_t)(acc >> bits); }
    }
    *out = (size_t)(p - o);
    return o;
}
