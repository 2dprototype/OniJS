#include "oni_canvas.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <strings.h>
#include <ctype.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

extern const unsigned char oni_font_regular[]; extern const unsigned long oni_font_regular_len;
extern const unsigned char oni_font_bold[];    extern const unsigned long oni_font_bold_len;

/* ================================================================== */

typedef struct GlyphEntry { int glyph; stbtt_vertex *v; int nv; int adv, x0, y0, x1, y1; } GlyphEntry;

struct FontFace {
    char family[96];       /* lowercase */
    int weight; bool italic;
    char *path; int index; /* lazy-loaded system fonts */
    uint8_t *data; bool owned; bool loaded, failed;
    stbtt_fontinfo info;
    float upem_scale_1;    /* scale for 1px em */
    int ascent, descent;   /* font units */
    GlyphEntry *cache; int ncache, cachecap;
    int *hash; /* open-addressing index into cache (index+1), size HASH_N */
};
#define HASH_N 16384

static FontFace **g_faces; static int g_nfaces, g_facecap;
static bool g_builtin, g_scanned;

static void lower_copy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; src[i] && i + 1 < n; i++) dst[i] = (char)tolower((unsigned char)src[i]);
    dst[i] = 0;
}

static FontFace *face_add(const char *family, int weight, bool italic) {
    FontFace *f = calloc(1, sizeof *f);
    lower_copy(f->family, family, sizeof f->family);
    f->weight = weight; f->italic = italic;
    if (g_nfaces >= g_facecap) { g_facecap = g_facecap ? g_facecap * 2 : 32; g_faces = realloc(g_faces, g_facecap * sizeof *g_faces); }
    g_faces[g_nfaces++] = f;
    return f;
}

static bool face_init(FontFace *f) {
    if (f->loaded) return true;
    if (f->failed) return false;
    if (!f->data && f->path) {
        FILE *fp = fopen(f->path, "rb");
        if (fp) {
            fseek(fp, 0, SEEK_END); long n = ftell(fp); fseek(fp, 0, SEEK_SET);
            if (n > 0 && n < (256L << 20)) {
                f->data = malloc((size_t)n);
                if (f->data && fread(f->data, 1, (size_t)n, fp) != (size_t)n) { free(f->data); f->data = NULL; }
                f->owned = true;
            }
            fclose(fp);
        }
    }
    if (!f->data) { f->failed = true; return false; }
    int off = stbtt_GetFontOffsetForIndex(f->data, f->index);
    if (off < 0 || !stbtt_InitFont(&f->info, f->data, off)) { f->failed = true; return false; }
    f->upem_scale_1 = stbtt_ScaleForMappingEmToPixels(&f->info, 1.0f);
    int lg; stbtt_GetFontVMetrics(&f->info, &f->ascent, &f->descent, &lg);
    f->loaded = true;
    return true;
}

FontFace *font_register(const char *family, int weight, bool italic, const uint8_t *data, size_t len, bool static_data) {
    FontFace *f = face_add(family, weight, italic);
    if (static_data) { f->data = (uint8_t *)data; f->owned = false; }
    else { f->data = malloc(len); memcpy(f->data, data, len); f->owned = true; }
    if (!face_init(f)) { g_nfaces--; free(f->data); free(f); return NULL; }
    return f;
}

FontFace *font_register_file(const char *family, int weight, bool italic, const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END); long n = ftell(fp); fseek(fp, 0, SEEK_SET);
    uint8_t *buf = n > 0 ? malloc((size_t)n) : NULL;
    if (!buf || fread(buf, 1, (size_t)n, fp) != (size_t)n) { free(buf); fclose(fp); return NULL; }
    fclose(fp);
    FontFace *f = font_register(family, weight, italic, buf, (size_t)n, false);
    free(buf);
    return f;
}

void font_install_builtin(void) {
    if (g_builtin) return;
    g_builtin = true;
    font_register("Liberation Sans", 400, false, oni_font_regular, oni_font_regular_len, true);
    font_register("Liberation Sans", 700, false, oni_font_bold, oni_font_bold_len, true);
}

/* ================================================================== */
/* System font discovery (reads only the sfnt name table)               */
/* ================================================================== */

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

static bool sfnt_names(FILE *fp, uint32_t base, char *fam, char *sub, size_t n, int *os2weight) {
    uint8_t hdr[12];
    if (fseek(fp, base, SEEK_SET) || fread(hdr, 1, 12, fp) != 12) return false;
    int nt = rd16(hdr + 4);
    if (nt <= 0 || nt > 64) return false;
    uint8_t dir[16 * 64];
    if (fread(dir, 16, nt, fp) != (size_t)nt) return false;
    uint32_t noff = 0, nlen = 0, o2 = 0;
    for (int i = 0; i < nt; i++) {
        if (!memcmp(dir + i * 16, "name", 4)) { noff = rd32(dir + i * 16 + 8); nlen = rd32(dir + i * 16 + 12); }
        if (!memcmp(dir + i * 16, "OS/2", 4)) o2 = rd32(dir + i * 16 + 8);
    }
    *os2weight = 0;
    if (o2) { uint8_t w[6]; if (!fseek(fp, o2, SEEK_SET) && fread(w, 1, 6, fp) == 6) *os2weight = rd16(w + 4); }
    if (!noff || nlen < 6 || nlen > (1 << 20)) return false;
    uint8_t *nt_buf = malloc(nlen);
    if (!nt_buf) return false;
    if (fseek(fp, noff, SEEK_SET) || fread(nt_buf, 1, nlen, fp) != nlen) { free(nt_buf); return false; }
    int count = rd16(nt_buf + 2), stro = rd16(nt_buf + 4);
    fam[0] = sub[0] = 0;
    int famprio = -1, subprio = -1;
    for (int i = 0; i < count && 6 + (i + 1) * 12 <= (int)nlen; i++) {
        const uint8_t *r = nt_buf + 6 + i * 12;
        int plat = rd16(r), enc = rd16(r + 2), nid = rd16(r + 6), len = rd16(r + 8), off = rd16(r + 10);
        if (nid != 1 && nid != 2 && nid != 16 && nid != 17) continue;
        if (stro + off + len > (int)nlen) continue;
        bool wide = (plat == 3 || plat == 0);
        if (!wide && plat != 1) continue;
        (void)enc;
        char tmp[96]; int k = 0;
        const uint8_t *s = nt_buf + stro + off;
        if (wide) { for (int j = 0; j + 1 < len && k < 95; j += 2) { uint16_t ch = rd16(s + j); tmp[k++] = ch < 128 ? (char)ch : '?'; } }
        else for (int j = 0; j < len && k < 95; j++) tmp[k++] = (char)s[j];
        tmp[k] = 0;
        int prio = nid >= 16 ? 2 : 1;
        if ((nid == 1 || nid == 16) && prio > famprio) { strncpy(fam, tmp, n - 1); fam[n - 1] = 0; famprio = prio; }
        if ((nid == 2 || nid == 17) && prio > subprio) { strncpy(sub, tmp, n - 1); sub[n - 1] = 0; subprio = prio; }
    }
    free(nt_buf);
    return fam[0] != 0;
}

static void scan_font_file(const char *path) {
    size_t L = strlen(path);
    if (L < 5) return;
    const char *ext = path + L - 4;
    bool ttc = !strcasecmp(ext, ".ttc");
    if (strcasecmp(ext, ".ttf") && strcasecmp(ext, ".otf") && !ttc) return;
    FILE *fp = fopen(path, "rb");
    if (!fp) return;
    uint32_t offsets[32]; int no = 1; offsets[0] = 0;
    uint8_t h[12];
    if (fread(h, 1, 12, fp) == 12 && !memcmp(h, "ttcf", 4)) {
        no = (int)rd32(h + 8); if (no > 32) no = 32;
        uint8_t ob[4 * 32];
        if (fread(ob, 4, no, fp) != (size_t)no) { fclose(fp); return; }
        for (int i = 0; i < no; i++) offsets[i] = rd32(ob + i * 4);
    }
    for (int i = 0; i < no; i++) {
        char fam[96], sub[96]; int w2;
        if (!sfnt_names(fp, offsets[i], fam, sub, sizeof fam, &w2)) continue;
        char ls[96]; lower_copy(ls, sub, sizeof ls);
        int weight = w2 >= 100 && w2 <= 900 ? w2 : 400;
        if (strstr(ls, "bold")) weight = weight < 600 ? 700 : weight;
        else if (strstr(ls, "light")) weight = 300;
        else if (strstr(ls, "thin")) weight = 100;
        else if (strstr(ls, "medium")) weight = 500;
        else if (strstr(ls, "black") || strstr(ls, "heavy")) weight = 900;
        bool italic = strstr(ls, "italic") || strstr(ls, "oblique");
        FontFace *f = face_add(fam, weight, italic);
        f->path = strdup(path); f->index = i;
    }
    fclose(fp);
}

#ifdef _WIN32
static void scan_dir(const char *dir, int depth) {
    char pat[1024]; snprintf(pat, sizeof pat, "%s\\*", dir);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.') continue;
        char p[1024]; snprintf(p, sizeof p, "%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth < 4) scan_dir(p, depth + 1); }
        else scan_font_file(p);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
#else
static void scan_dir(const char *dir, int depth) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[1024]; snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st)) continue;
        if (S_ISDIR(st.st_mode)) { if (depth < 5) scan_dir(p, depth + 1); }
        else scan_font_file(p);
    }
    closedir(d);
}
#endif

static void scan_system_fonts(void) {
    if (g_scanned) return;
    g_scanned = true;
#ifdef _WIN32
    scan_dir("C:\\Windows\\Fonts", 0);
#elif defined(__APPLE__)
    scan_dir("/System/Library/Fonts", 0); scan_dir("/Library/Fonts", 0);
    const char *home = getenv("HOME");
    if (home) { char p[512]; snprintf(p, sizeof p, "%s/Library/Fonts", home); scan_dir(p, 0); }
#else
    scan_dir("/usr/share/fonts", 0); scan_dir("/usr/local/share/fonts", 0);
    const char *home = getenv("HOME");
    if (home) { char p[512]; snprintf(p, sizeof p, "%s/.fonts", home); scan_dir(p, 0); snprintf(p, sizeof p, "%s/.local/share/fonts", home); scan_dir(p, 0); }
#endif
}

static bool family_exists(const char *lname) {
    for (int i = 0; i < g_nfaces; i++) if (!strcmp(g_faces[i]->family, lname)) return true;
    return false;
}

bool font_try_system(const char *family) {
    char l[96]; lower_copy(l, family, sizeof l);
    if (family_exists(l)) return true;
    scan_system_fonts();
    return family_exists(l);
}

/* ================================================================== */
/* Matching                                                             */
/* ================================================================== */

static FontFace *best_in_family(const char *lname, int weight, bool italic) {
    FontFace *best = NULL; int bs = 1 << 30;
    for (int i = 0; i < g_nfaces; i++) {
        FontFace *f = g_faces[i];
        if (strcmp(f->family, lname) || f->failed) continue;
        int s = abs(f->weight - weight) + (f->italic != italic ? 1000 : 0);
        if (s < bs) { bs = s; best = f; }
    }
    return best;
}

static const char *const SANS_ALIASES[] = { "sans-serif", "system-ui", "ui-sans-serif", "-apple-system", "blinkmacsystemfont",
    "arial", "helvetica", "helvetica neue", "segoe ui", "roboto", "inter", "verdana", "tahoma", NULL };
static const char *const SERIF_ALIASES[] = { "serif", "ui-serif", "times", "times new roman", "georgia", "garamond", "palatino", NULL };
static const char *const MONO_ALIASES[] = { "monospace", "ui-monospace", "courier", "courier new", "consolas", "menlo", "monaco", "lucida console", NULL };

static bool in_list(const char *const *l, const char *s) { for (; *l; l++) if (!strcmp(*l, s)) return true; return false; }

static FontFace *try_family(const char *l, int weight, bool italic) {
    FontFace *f = best_in_family(l, weight, italic);
    if (!f && !g_scanned) { scan_system_fonts(); f = best_in_family(l, weight, italic); }
    return f;
}

FontFace *font_match(const char *list, int weight, bool italic) {
    font_install_builtin();
    const char *p = list;
    FontFace *found = NULL;
    while (*p && !found) {
        while (*p == ' ' || *p == ',') p++;
        char name[96]; int n = 0;
        char q = (*p == '"' || *p == '\'') ? *p++ : 0;
        while (*p && n < 95 && (q ? *p != q : *p != ',')) name[n++] = *p++;
        if (q && *p == q) p++;
        while (n && name[n - 1] == ' ') n--;
        name[n] = 0;
        if (!n) continue;
        char l[96]; lower_copy(l, name, sizeof l);
        found = best_in_family(l, weight, italic);
        if (!found && in_list(SANS_ALIASES, l)) {
            if (!strcmp(l, "sans-serif") || !strcmp(l, "system-ui") || !strcmp(l, "ui-sans-serif")) { found = best_in_family("liberation sans", weight, italic); }
            else { found = try_family(l, weight, italic); if (!found) found = best_in_family("liberation sans", weight, italic); }
        } else if (!found && in_list(SERIF_ALIASES, l)) {
            static const char *cand[] = { "liberation serif", "dejavu serif", "noto serif", "times new roman", "georgia", NULL };
            for (int i = 0; cand[i] && !found; i++) found = try_family(cand[i], weight, italic);
            if (!found && strcmp(l, "serif")) found = try_family(l, weight, italic);
        } else if (!found && in_list(MONO_ALIASES, l)) {
            static const char *cand[] = { "liberation mono", "dejavu sans mono", "noto sans mono", "consolas", "menlo", "courier new", NULL };
            for (int i = 0; cand[i] && !found; i++) found = try_family(cand[i], weight, italic);
        } else if (!found) found = try_family(l, weight, italic);
    }
    if (!found) found = best_in_family("liberation sans", weight, italic);
    if (found && !face_init(found)) found = best_in_family("liberation sans", weight, italic);
    return found;
}

/* ================================================================== */
/* CSS font shorthand                                                   */
/* ================================================================== */

static bool parse_size(const char *t, double *out) {
    char *end; double v = strtod(t, &end);
    if (end != t) {
        if (!strcmp(end, "px") || !*end) { *out = v; return true; }
        if (!strcmp(end, "pt")) { *out = v * 96.0 / 72.0; return true; }
        if (!strcmp(end, "pc")) { *out = v * 16; return true; }
        if (!strcmp(end, "in")) { *out = v * 96; return true; }
        if (!strcmp(end, "cm")) { *out = v * 96 / 2.54; return true; }
        if (!strcmp(end, "mm")) { *out = v * 96 / 25.4; return true; }
        if (!strcmp(end, "em") || !strcmp(end, "rem")) { *out = v * 16; return true; }
        if (!strcmp(end, "%")) { *out = v * 0.16; return true; }
        return false;
    }
    static const struct { const char *k; double v; } kw[] = { {"xx-small", 9}, {"x-small", 10}, {"small", 13}, {"medium", 16}, {"large", 18}, {"x-large", 24}, {"xx-large", 32} };
    for (size_t i = 0; i < sizeof kw / sizeof kw[0]; i++) if (!strcmp(t, kw[i].k)) { *out = kw[i].v; return true; }
    return false;
}

bool css_parse_font(const char *s, CssFont *out) {
    CssFont f; memset(&f, 0, sizeof f);
    f.weight = 400; f.size = 0;
    const char *p = s;
    bool have_size = false;
    while (*p) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        char tok[128]; int n = 0;
        const char *start = p;
        while (*p && *p != ' ' && *p != '\t' && n < 127) tok[n++] = *p++;
        tok[n] = 0;
        char lt[128]; lower_copy(lt, tok, sizeof lt);
        if (!have_size) {
            if (!strcmp(lt, "normal")) continue;
            if (!strcmp(lt, "italic") || !strcmp(lt, "oblique")) { f.italic = true; continue; }
            if (!strcmp(lt, "small-caps")) { f.small_caps = true; continue; }
            if (!strcmp(lt, "bold")) { f.weight = 700; continue; }
            if (!strcmp(lt, "bolder")) { f.weight = 700; continue; }
            if (!strcmp(lt, "lighter")) { f.weight = 300; continue; }
            if (n == 3 && isdigit((unsigned char)lt[0]) && !strcmp(lt + 1, "00")) { f.weight = atoi(lt); continue; }
            /* size[/line-height] */
            char *sl = strchr(lt, '/'); if (sl) *sl = 0;
            double sz;
            if (!parse_size(lt, &sz) || sz < 0) return false;
            f.size = sz; have_size = true;
            continue;
        }
        /* rest of the string is the family list */
        p = start;
        while (*p == ' ') p++;
        strncpy(f.family, p, sizeof f.family - 1);
        size_t L = strlen(f.family);
        while (L && (f.family[L - 1] == ' ' || f.family[L - 1] == ';')) f.family[--L] = 0;
        break;
    }
    if (!have_size || !f.family[0]) return false;
    *out = f;
    return true;
}

/* ================================================================== */
/* Glyphs and text                                                      */
/* ================================================================== */

static int utf8_next(const char **ps) {
    const unsigned char *s = (const unsigned char *)*ps;
    int c = *s++;
    if (c < 0x80) { *ps = (const char *)s; return c; }
    int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    int cp = n == 3 ? c & 7 : n == 2 ? c & 15 : n == 1 ? c & 31 : 0xFFFD;
    for (int i = 0; i < n; i++) { if ((*s & 0xC0) != 0x80) { *ps = (const char *)s; return 0xFFFD; } cp = (cp << 6) | (*s++ & 63); }
    *ps = (const char *)s;
    return cp;
}

static GlyphEntry *glyph_get(FontFace *f, int g) {
    if (!f->hash) f->hash = calloc(HASH_N, sizeof(int));
    unsigned h = ((unsigned)g * 2654435761u) & (HASH_N - 1);
    while (f->hash[h]) {
        GlyphEntry *e = &f->cache[f->hash[h] - 1];
        if (e->glyph == g) return e;
        h = (h + 1) & (HASH_N - 1);
    }
    if (f->ncache >= HASH_N / 2) { /* simple eviction: drop everything */
        for (int i = 0; i < f->ncache; i++) stbtt_FreeShape(&f->info, f->cache[i].v);
        f->ncache = 0; memset(f->hash, 0, HASH_N * sizeof(int));
        h = ((unsigned)g * 2654435761u) & (HASH_N - 1);
    }
    if (f->ncache >= f->cachecap) { f->cachecap = f->cachecap ? f->cachecap * 2 : 128; f->cache = realloc(f->cache, f->cachecap * sizeof(GlyphEntry)); }
    GlyphEntry *e = &f->cache[f->ncache++];
    f->hash[h] = f->ncache;
    e->glyph = g;
    e->nv = stbtt_GetGlyphShape(&f->info, g, &e->v);
    int lsb; stbtt_GetGlyphHMetrics(&f->info, g, &e->adv, &lsb);
    if (!stbtt_GetGlyphBox(&f->info, g, &e->x0, &e->y0, &e->x1, &e->y1)) e->x0 = e->y0 = e->x1 = e->y1 = 0;
    return e;
}
static GlyphEntry *glyph_lookup(FontFace *f, int g) { return glyph_get(f, g); }

bool font_face_italic(const FontFace *f) { return f && f->italic; }
int font_face_weight(const FontFace *f) { return f ? f->weight : 400; }

double text_to_path(FontFace *f, double size, const char *utf8, double ox, double oy, double letter_spacing, double word_spacing, bool kerning, bool small_caps, Path *out) {
    if (!f || !face_init(f)) return 0;
    double base_sc = f->upem_scale_1 * size;
    double x = ox;
    int prev = 0;
    const char *p = utf8;
    while (*p) {
        int cp = utf8_next(&p);
        if (cp == '\n' || cp == '\r' || cp == '\t') cp = ' ';
        double sc = base_sc;
        if (small_caps && cp >= 'a' && cp <= 'z') { cp -= 32; sc *= 0.75; }
        int g = stbtt_FindGlyphIndex(&f->info, cp);
        if (kerning && prev && g) x += stbtt_GetGlyphKernAdvance(&f->info, prev, g) * sc;
        GlyphEntry *e = glyph_lookup(f, g);
        if (e->nv > 0) {
            for (int i = 0; i < e->nv; i++) {
                const stbtt_vertex *v = &e->v[i];
                double vx = x + v->x * sc, vy = oy - v->y * sc;
                switch (v->type) {
                case STBTT_vmove: path_close(out); path_move_to(out, vx, vy); break;
                case STBTT_vline: path_line_to(out, vx, vy); break;
                case STBTT_vcurve: path_quad_to(out, x + v->cx * sc, oy - v->cy * sc, vx, vy); break;
                case STBTT_vcubic: path_cubic_to(out, x + v->cx * sc, oy - v->cy * sc, x + v->cx1 * sc, oy - v->cy1 * sc, vx, vy); break;
                }
            }
            path_close(out);
        }
        x += e->adv * sc + letter_spacing + (cp == ' ' ? word_spacing : 0);
        prev = g;
    }
    return x - ox;
}

void text_measure(FontFace *f, double size, const char *utf8, double letter_spacing, double word_spacing, bool kerning, bool small_caps, TextMetrics *m) {
    memset(m, 0, sizeof *m);
    if (!f || !face_init(f)) return;
    double base_sc = f->upem_scale_1 * size;
    double x = 0, minx = 1e30, maxx = -1e30, maxa = -1e30, maxd = -1e30;
    int prev = 0; bool any = false;
    const char *p = utf8;
    while (*p) {
        int cp = utf8_next(&p);
        if (cp == '\n' || cp == '\r' || cp == '\t') cp = ' ';
        double sc = base_sc;
        if (small_caps && cp >= 'a' && cp <= 'z') { cp -= 32; sc *= 0.75; }
        int g = stbtt_FindGlyphIndex(&f->info, cp);
        if (kerning && prev && g) x += stbtt_GetGlyphKernAdvance(&f->info, prev, g) * sc;
        GlyphEntry *e = glyph_lookup(f, g);
        if (e->x1 > e->x0 || e->y1 > e->y0) {
            any = true;
            double gx0 = x + e->x0 * sc, gx1 = x + e->x1 * sc;
            if (gx0 < minx) minx = gx0;
            if (gx1 > maxx) maxx = gx1;
            if (e->y1 * sc > maxa) maxa = e->y1 * sc;
            if (-e->y0 * sc > maxd) maxd = -e->y0 * sc;
        }
        x += e->adv * sc + letter_spacing + (cp == ' ' ? word_spacing : 0);
        prev = g;
    }
    m->width = x;
    m->font_ascent = m->em_ascent = f->ascent * base_sc;
    m->font_descent = m->em_descent = -f->descent * base_sc;
    m->hanging = m->em_ascent * 0.8;
    m->alphabetic = 0; m->ideographic = -m->em_descent;
    if (any) { m->left = -minx; m->right = maxx; m->ascent = maxa; m->descent = maxd; }
    else { m->left = 0; m->right = 0; }
}
