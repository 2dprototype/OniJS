/*
 * oni_dom - native DOM plugin for OniJS.
 *
 * The node tree, HTML fragment parser, serializer and CSS selector engine live here in C.
 * The standards-shaped JS objects (Node, Element, Document, events, classList, style, ...) are an
 * embedded script (plugins/oni_dom.js) that is evaluated at load time on top of these natives.
 *
 *   import dom from './build/oni_dom.dll';
 *   dom.install();                 // optional: publish document, Node, Element, ... on globalThis
 *   const { document } = dom;
 */
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "oni_plugin.h"

extern const unsigned char oni_dom_js[];
extern const unsigned long oni_dom_js_len;

#define A const OniPluginAPI *api, void *ctx, OniArgs *args
#define FN(name) static OniVal name(A)

/* ------------------------------------------------------------------ */
/* utilities                                                           */
/* ------------------------------------------------------------------ */
typedef struct { char *p; size_t n, cap; } Buf;
static void b_grow(Buf *b, size_t extra) {
    if (b->n + extra + 1 > b->cap) {
        size_t c = b->cap ? b->cap * 2 : 64;
        while (c < b->n + extra + 1) c *= 2;
        b->p = (char *)realloc(b->p, c); b->cap = c;
    }
}
static void b_add(Buf *b, const char *s, size_t n) { b_grow(b, n); memcpy(b->p + b->n, s, n); b->n += n; b->p[b->n] = 0; }
static void b_str(Buf *b, const char *s) { b_add(b, s, strlen(s)); }
static void b_ch(Buf *b, char c) { b_add(b, &c, 1); }
static char *b_take(Buf *b) { if (!b->p) { b->p = (char *)calloc(1, 1); } char *r = b->p; b->p = NULL; b->n = b->cap = 0; return r; }
static char *sdup(const char *s) { size_t n = strlen(s); char *r = (char *)malloc(n + 1); memcpy(r, s, n + 1); return r; }
static char *sndup(const char *s, size_t n) { char *r = (char *)malloc(n + 1); memcpy(r, s, n); r[n] = 0; return r; }
static char *lower(char *s) { for (char *p = s; *p; p++) *p = (char)tolower((unsigned char)*p); return s; }
static int ieq(const char *a, const char *b) {
    for (; *a && *b; a++, b++) if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}
static void put_utf8(Buf *b, unsigned cp) {
    if (cp < 0x80) b_ch(b, (char)cp);
    else if (cp < 0x800) { b_ch(b, (char)(0xC0 | (cp >> 6))); b_ch(b, (char)(0x80 | (cp & 63))); }
    else if (cp < 0x10000) { b_ch(b, (char)(0xE0 | (cp >> 12))); b_ch(b, (char)(0x80 | ((cp >> 6) & 63))); b_ch(b, (char)(0x80 | (cp & 63))); }
    else { b_ch(b, (char)(0xF0 | (cp >> 18))); b_ch(b, (char)(0x80 | ((cp >> 12) & 63))); b_ch(b, (char)(0x80 | ((cp >> 6) & 63))); b_ch(b, (char)(0x80 | (cp & 63))); }
}

/* ------------------------------------------------------------------ */
/* node store                                                          */
/* ------------------------------------------------------------------ */
enum { T_ELEMENT = 1, T_TEXT = 3, T_CDATA = 4, T_PI = 7, T_COMMENT = 8, T_DOCUMENT = 9, T_DOCTYPE = 10, T_FRAGMENT = 11 };

typedef struct { char *name, *value; } Attr;
typedef struct Node {
    int type;
    char *name;   /* element: tag name (as created) / doctype name / PI target */
    char *data;   /* text/comment/PI data, doctype "public\0system" not stored (kept simple) */
    int parent, first, last, prev, next;
    Attr *attrs; int nattr, cattr;
    int used;
} Node;

static Node *g_nodes; static int g_count, g_cap;
static int *g_free; static int g_nfree, g_cfree;

#define NODE(id) (&g_nodes[id])
static int valid(int id) { return id > 0 && id < g_count && g_nodes[id].used; }

static int node_new(int type, const char *name, const char *data) {
    int id;
    if (g_nfree) id = g_free[--g_nfree];
    else {
        if (g_count == 0) g_count = 1;
        if (g_count >= g_cap) { g_cap = g_cap ? g_cap * 2 : 256; g_nodes = (Node *)realloc(g_nodes, sizeof(Node) * (size_t)g_cap); }
        id = g_count++;
    }
    Node *n = NODE(id); memset(n, 0, sizeof *n);
    n->type = type; n->used = 1;
    n->name = name ? sdup(name) : NULL; n->data = data ? sdup(data) : NULL;
    return id;
}
static void attr_free_all(Node *n) {
    for (int i = 0; i < n->nattr; i++) { free(n->attrs[i].name); free(n->attrs[i].value); }
    free(n->attrs); n->attrs = NULL; n->nattr = n->cattr = 0;
}
static void unlink_node(int id) {
    Node *n = NODE(id); if (!n->parent) return;
    Node *p = NODE(n->parent);
    if (n->prev) NODE(n->prev)->next = n->next; else p->first = n->next;
    if (n->next) NODE(n->next)->prev = n->prev; else p->last = n->prev;
    n->parent = n->prev = n->next = 0;
}
static void link_before(int parent, int child, int ref) {
    Node *p = NODE(parent), *c = NODE(child);
    c->parent = parent;
    if (!ref) { c->prev = p->last; c->next = 0; if (p->last) NODE(p->last)->next = child; else p->first = child; p->last = child; }
    else { Node *r = NODE(ref); c->next = ref; c->prev = r->prev; if (r->prev) NODE(r->prev)->next = child; else p->first = child; r->prev = child; }
}
static int is_ancestor(int a, int b) { for (int x = b; x; x = NODE(x)->parent) if (x == a) return 1; return 0; }

static const char *attr_get(Node *n, const char *name) {
    for (int i = 0; i < n->nattr; i++) if (!strcmp(n->attrs[i].name, name)) return n->attrs[i].value;
    return NULL;
}
static void attr_set(Node *n, const char *name, const char *value) {
    for (int i = 0; i < n->nattr; i++) if (!strcmp(n->attrs[i].name, name)) { free(n->attrs[i].value); n->attrs[i].value = sdup(value); return; }
    if (n->nattr >= n->cattr) { n->cattr = n->cattr ? n->cattr * 2 : 4; n->attrs = (Attr *)realloc(n->attrs, sizeof(Attr) * (size_t)n->cattr); }
    n->attrs[n->nattr].name = sdup(name); n->attrs[n->nattr].value = sdup(value); n->nattr++;
}
static int attr_del(Node *n, const char *name) {
    for (int i = 0; i < n->nattr; i++) if (!strcmp(n->attrs[i].name, name)) {
        free(n->attrs[i].name); free(n->attrs[i].value);
        memmove(&n->attrs[i], &n->attrs[i + 1], sizeof(Attr) * (size_t)(n->nattr - i - 1)); n->nattr--; return 1;
    }
    return 0;
}

static int clone_node(int id, int deep) {
    Node *o = NODE(id);
    int c = node_new(o->type, o->name, o->data);
    Node *n = NODE(c);
    for (int i = 0; i < o->nattr; i++) attr_set(n, o->attrs[i].name, o->attrs[i].value);
    if (deep) for (int k = NODE(id)->first; k; k = NODE(k)->next) { int kc = clone_node(k, 1); link_before(c, kc, 0); }
    return c;
}

/* recycle a detached subtree (called explicitly from JS via release) */
static void free_subtree(int id) {
    Node *n = NODE(id);
    for (int k = n->first; k;) { int nx = NODE(k)->next; NODE(k)->parent = 0; free_subtree(k); k = nx; }
    attr_free_all(n); free(n->name); free(n->data); n->used = 0;
    if (g_nfree >= g_cfree) { g_cfree = g_cfree ? g_cfree * 2 : 64; g_free = (int *)realloc(g_free, sizeof(int) * (size_t)g_cfree); }
    g_free[g_nfree++] = id;
}

/* ------------------------------------------------------------------ */
/* HTML helpers                                                        */
/* ------------------------------------------------------------------ */
static int in_list(const char *s, const char *const *l) { for (; *l; l++) if (!strcmp(s, *l)) return 1; return 0; }
static const char *const VOID_EL[] = { "area", "base", "br", "col", "embed", "hr", "img", "input", "link", "meta", "param", "source", "track", "wbr", "basefont", "bgsound", "frame", "keygen", NULL };
static const char *const RAW_EL[] = { "script", "style", "textarea", "title", "xmp", "iframe", "noembed", "noframes", NULL };
static const char *const P_CLOSERS[] = { "address", "article", "aside", "blockquote", "details", "div", "dl", "fieldset", "figcaption", "figure", "footer", "form", "h1", "h2", "h3", "h4", "h5", "h6", "header", "hgroup", "hr", "main", "menu", "nav", "ol", "p", "pre", "section", "table", "ul", NULL };

static struct { const char *n; unsigned cp; } ENT[] = {
    {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"nbsp", 0xA0}, {"copy", 0xA9}, {"reg", 0xAE}, {"trade", 0x2122},
    {"hellip", 0x2026}, {"mdash", 0x2014}, {"ndash", 0x2013}, {"lsquo", 0x2018}, {"rsquo", 0x2019}, {"ldquo", 0x201C}, {"rdquo", 0x201D},
    {"laquo", 0xAB}, {"raquo", 0xBB}, {"bull", 0x2022}, {"middot", 0xB7}, {"euro", 0x20AC}, {"pound", 0xA3}, {"yen", 0xA5}, {"cent", 0xA2},
    {"sect", 0xA7}, {"deg", 0xB0}, {"plusmn", 0xB1}, {"times", 0xD7}, {"divide", 0xF7}, {"larr", 0x2190}, {"rarr", 0x2192}, {"uarr", 0x2191},
    {"darr", 0x2193}, {"hearts", 0x2665}, {"infin", 0x221E}, {"ne", 0x2260}, {"le", 0x2264}, {"ge", 0x2265}, {"para", 0xB6}, {"iexcl", 0xA1},
    {"iquest", 0xBF}, {"shy", 0xAD}, {"ensp", 0x2002}, {"emsp", 0x2003}, {"thinsp", 0x2009}, {NULL, 0}
};
static char *decode_entities(const char *s, size_t n) {
    Buf b = {0};
    for (size_t i = 0; i < n; i++) {
        if (s[i] != '&') { b_ch(&b, s[i]); continue; }
        size_t j = i + 1; int ok = 0;
        if (j < n && s[j] == '#') {
            j++; unsigned cp = 0; int hex = 0;
            if (j < n && (s[j] == 'x' || s[j] == 'X')) { hex = 1; j++; }
            size_t st = j;
            while (j < n && (hex ? isxdigit((unsigned char)s[j]) : isdigit((unsigned char)s[j]))) { cp = cp * (hex ? 16 : 10) + (unsigned)(isdigit((unsigned char)s[j]) ? s[j] - '0' : (tolower((unsigned char)s[j]) - 'a' + 10)); j++; if (cp > 0x10FFFF) break; }
            if (j > st && cp <= 0x10FFFF) { if (j < n && s[j] == ';') j++; if (!cp) cp = 0xFFFD; put_utf8(&b, cp); i = j - 1; ok = 1; }
        } else {
            size_t st = j; while (j < n && isalnum((unsigned char)s[j]) && j - st < 10) j++;
            if (j < n && s[j] == ';' && j > st) {
                for (int k = 0; ENT[k].n; k++) if (strlen(ENT[k].n) == j - st && !strncmp(ENT[k].n, s + st, j - st)) { put_utf8(&b, ENT[k].cp); i = j; ok = 1; break; }
            }
        }
        if (!ok) b_ch(&b, '&');
    }
    return b_take(&b);
}

/* ---- parser ---- */
static int add_text(int parent, const char *s, size_t n, int decode) {
    if (!n) return 0;
    char *t = decode ? decode_entities(s, n) : sndup(s, n);
    Node *p = NODE(parent);
    if (p->last && NODE(p->last)->type == T_TEXT) {            /* merge adjacent text */
        Node *l = NODE(p->last); size_t a = strlen(l->data), b = strlen(t);
        l->data = (char *)realloc(l->data, a + b + 1); memcpy(l->data + a, t, b + 1); free(t); return p->last;
    }
    int id = node_new(T_TEXT, NULL, t); free(t); link_before(parent, id, 0); return id;
}

static void html_parse(int root, const char *s) {
    size_t n = strlen(s), i = 0;
    int stack[256]; int sp = 0; stack[sp++] = root;
#define CUR (stack[sp - 1])
    while (i < n) {
        if (s[i] != '<') {
            size_t j = i; while (j < n && s[j] != '<') j++;
            add_text(CUR, s + i, j - i, 1); i = j; continue;
        }
        if (!strncmp(s + i, "<!--", 4)) {
            const char *e = strstr(s + i + 4, "-->"); size_t end = e ? (size_t)(e - s) : n;
            char *d = sndup(s + i + 4, end - i - 4); int id = node_new(T_COMMENT, NULL, d); free(d); link_before(CUR, id, 0);
            i = e ? end + 3 : n; continue;
        }
        if (!strncmp(s + i, "<![CDATA[", 9)) {
            const char *e = strstr(s + i + 9, "]]>"); size_t end = e ? (size_t)(e - s) : n;
            add_text(CUR, s + i + 9, end - i - 9, 0); i = e ? end + 3 : n; continue;
        }
        if (s[i + 1] == '!' || s[i + 1] == '?') {
            size_t j = i + 2; while (j < n && s[j] != '>') j++;
            if (s[i + 1] == '!' && (j - i) >= 9 && (s[i + 2] == 'D' || s[i + 2] == 'd')) {
                size_t k = i + 9; while (k < j && isspace((unsigned char)s[k])) k++;
                size_t e2 = k; while (e2 < j && !isspace((unsigned char)s[e2])) e2++;
                char *nm = sndup(s + k, e2 - k); lower(nm); int id = node_new(T_DOCTYPE, nm, ""); free(nm); link_before(CUR, id, 0);
            } else if (s[i + 1] == '?') {
                char *d = sndup(s + i + 2, j - i - 2); int id = node_new(T_COMMENT, NULL, d); free(d); link_before(CUR, id, 0);
            }
            i = j < n ? j + 1 : n; continue;
        }
        if (s[i + 1] == '/') {
            size_t j = i + 2, st = j; while (j < n && !isspace((unsigned char)s[j]) && s[j] != '>' && s[j] != '/') j++;
            char *nm = sndup(s + st, j - st); lower(nm);
            while (j < n && s[j] != '>') j++;
            i = j < n ? j + 1 : n;
            for (int k = sp - 1; k >= 1; k--) if (ieq(NODE(stack[k])->name, nm)) { sp = k; break; }
            free(nm); continue;
        }
        if (!(isalpha((unsigned char)s[i + 1]))) { add_text(CUR, "<", 1, 0); i++; continue; }
        /* start tag */
        size_t j = i + 1, st = j;
        while (j < n && !isspace((unsigned char)s[j]) && s[j] != '>' && s[j] != '/') j++;
        char *nm = sndup(s + st, j - st); lower(nm);
        /* implied end tags */
        if (in_list(nm, P_CLOSERS)) { for (int k = sp - 1; k >= 1; k--) { const char *cn = NODE(stack[k])->name; if (!strcmp(cn, "p")) { sp = k; break; } if (!strcmp(cn, "button") || !strcmp(cn, "td") || !strcmp(cn, "th") || !strcmp(cn, "li") || !strcmp(cn, "div")) break; } }
        else if (!strcmp(nm, "li")) { for (int k = sp - 1; k >= 1; k--) { const char *cn = NODE(stack[k])->name; if (!strcmp(cn, "li")) { sp = k; break; } if (!strcmp(cn, "ul") || !strcmp(cn, "ol")) break; } }
        else if (!strcmp(nm, "dt") || !strcmp(nm, "dd")) { for (int k = sp - 1; k >= 1; k--) { const char *cn = NODE(stack[k])->name; if (!strcmp(cn, "dt") || !strcmp(cn, "dd")) { sp = k; break; } if (!strcmp(cn, "dl")) break; } }
        else if (!strcmp(nm, "body")) { for (int k = sp - 1; k >= 1; k--) if (!strcmp(NODE(stack[k])->name, "head")) { sp = k; break; } }
        else if (!strcmp(nm, "option")) { if (sp > 1 && !strcmp(NODE(CUR)->name, "option")) sp--; }
        else if (!strcmp(nm, "tr")) { for (int k = sp - 1; k >= 1; k--) { const char *cn = NODE(stack[k])->name; if (!strcmp(cn, "tr")) { sp = k; break; } if (!strcmp(cn, "table")) break; } }
        else if (!strcmp(nm, "td") || !strcmp(nm, "th")) { for (int k = sp - 1; k >= 1; k--) { const char *cn = NODE(stack[k])->name; if (!strcmp(cn, "td") || !strcmp(cn, "th")) { sp = k; break; } if (!strcmp(cn, "tr") || !strcmp(cn, "table")) break; } }
        int el = node_new(T_ELEMENT, nm, NULL); Node *en = NODE(el);
        int selfclose = 0;
        for (;;) {
            while (j < n && isspace((unsigned char)s[j])) j++;
            if (j >= n) break;
            if (s[j] == '>') { j++; break; }
            if (s[j] == '/') { selfclose = 1; j++; continue; }
            size_t as = j; while (j < n && !isspace((unsigned char)s[j]) && s[j] != '=' && s[j] != '>' && !(s[j] == '/' && j + 1 < n && s[j + 1] == '>')) j++;
            if (j == as) { j++; continue; }
            char *an = sndup(s + as, j - as); lower(an);
            while (j < n && isspace((unsigned char)s[j])) j++;
            char *av = NULL;
            if (j < n && s[j] == '=') {
                j++; while (j < n && isspace((unsigned char)s[j])) j++;
                if (j < n && (s[j] == '"' || s[j] == '\'')) { char q = s[j++]; size_t vs = j; while (j < n && s[j] != q) j++; av = decode_entities(s + vs, j - vs); if (j < n) j++; }
                else { size_t vs = j; while (j < n && !isspace((unsigned char)s[j]) && s[j] != '>') j++; av = decode_entities(s + vs, j - vs); }
            } else av = sdup("");
            if (!attr_get(en, an)) attr_set(en, an, av);
            free(an); free(av); selfclose = 0;
        }
        link_before(CUR, el, 0);
        i = j;
        if (in_list(nm, VOID_EL) || selfclose) { free(nm); continue; }
        if (in_list(nm, RAW_EL)) {
            size_t k = i; int found = 0;
            while (k < n) {
                if (s[k] == '<' && s[k + 1] == '/' && !strncmp(s + k + 2, nm, strlen(nm)) ) { char c = s[k + 2 + strlen(nm)]; if (c == '>' || isspace((unsigned char)c) || c == '/') { found = 1; break; } }
                k++;
            }
            if (k > i) add_text(el, s + i, k - i, !strcmp(nm, "textarea") || !strcmp(nm, "title"));
            if (found) { while (k < n && s[k] != '>') k++; i = k < n ? k + 1 : n; } else i = n;
            free(nm); continue;
        }
        if (sp < 255) stack[sp++] = el;
        free(nm);
    }
#undef CUR
}

/* ---- serializer ---- */
static void esc_text(Buf *b, const char *s) {
    for (; *s; s++) {
        if (*s == '&') b_str(b, "&amp;"); else if (*s == '<') b_str(b, "&lt;"); else if (*s == '>') b_str(b, "&gt;");
        else if ((unsigned char)s[0] == 0xC2 && (unsigned char)s[1] == 0xA0) { b_str(b, "&nbsp;"); s++; }
        else b_ch(b, *s);
    }
}
static void esc_attr(Buf *b, const char *s) {
    for (; *s; s++) {
        if (*s == '&') b_str(b, "&amp;"); else if (*s == '"') b_str(b, "&quot;");
        else if ((unsigned char)s[0] == 0xC2 && (unsigned char)s[1] == 0xA0) { b_str(b, "&nbsp;"); s++; }
        else b_ch(b, *s);
    }
}
static void ser(Buf *b, int id, int outer) {
    Node *n = NODE(id);
    switch (n->type) {
    case T_TEXT: {
        Node *p = n->parent ? NODE(n->parent) : NULL;
        if (p && p->type == T_ELEMENT && p->name && (in_list(p->name, RAW_EL) && strcmp(p->name, "textarea") && strcmp(p->name, "title"))) b_str(b, n->data);
        else esc_text(b, n->data);
        return;
    }
    case T_COMMENT: b_str(b, "<!--"); b_str(b, n->data); b_str(b, "-->"); return;
    case T_DOCTYPE: b_str(b, "<!DOCTYPE "); b_str(b, n->name ? n->name : "html"); b_ch(b, '>'); return;
    case T_PI: b_str(b, "<?"); b_str(b, n->name ? n->name : ""); b_ch(b, ' '); b_str(b, n->data ? n->data : ""); b_str(b, "?>"); return;
    case T_ELEMENT: {
        int isvoid = in_list(n->name, VOID_EL);
        if (outer) {
            b_ch(b, '<'); b_str(b, n->name);
            for (int i = 0; i < n->nattr; i++) { b_ch(b, ' '); b_str(b, n->attrs[i].name); b_str(b, "=\""); esc_attr(b, n->attrs[i].value); b_ch(b, '"'); }
            b_ch(b, '>');
            if (isvoid) return;
        }
        for (int k = n->first; k; k = NODE(k)->next) ser(b, k, 1);
        if (outer) { b_str(b, "</"); b_str(b, n->name); b_ch(b, '>'); }
        return;
    }
    default: for (int k = n->first; k; k = NODE(k)->next) ser(b, k, 1);
    }
}

static void text_content(Buf *b, int id) {
    Node *n = NODE(id);
    if (n->type == T_TEXT || n->type == T_COMMENT || n->type == T_PI) { if (n->type == T_TEXT) b_str(b, n->data); return; }
    for (int k = n->first; k; k = NODE(k)->next) if (NODE(k)->type == T_TEXT || NODE(k)->type == T_ELEMENT) text_content(b, k);
}

/* ------------------------------------------------------------------ */
/* CSS selectors                                                       */
/* ------------------------------------------------------------------ */
enum { S_TAG, S_ID, S_CLASS, S_ATTR, S_FIRST, S_LAST, S_ONLY, S_NTH, S_NTHLAST, S_FIRSTT, S_LASTT, S_ONLYT, S_NTHT, S_NTHLASTT, S_NOT, S_IS, S_HAS, S_EMPTY, S_ROOT,
       S_CHECKED, S_DISABLED, S_ENABLED, S_ANY, S_NEVER, S_LINK, S_REQUIRED, S_OPTIONAL, S_READONLY };
enum { O_EXISTS, O_EQ, O_INC, O_DASH, O_PRE, O_SUF, O_SUB, O_NE };
typedef struct SelList SelList;
typedef struct { int kind, op, ci, a, b; char *name, *val; SelList *sub; } Simple;
typedef struct { Simple *s; int n; char comb; } Compound;
typedef struct { Compound *c; int n; } Complex;
struct SelList { Complex *x; int n; };

static void sel_free(SelList *l);
static void cmp_free(Compound *c) { for (int i = 0; i < c->n; i++) { free(c->s[i].name); free(c->s[i].val); if (c->s[i].sub) sel_free(c->s[i].sub); } free(c->s); }
static void sel_free(SelList *l) { if (!l) return; for (int i = 0; i < l->n; i++) { for (int j = 0; j < l->x[i].n; j++) cmp_free(&l->x[i].c[j]); free(l->x[i].c); } free(l->x); free(l); }

static int ieq_n(const char *a, const char *b, size_t n);
typedef struct { const char *s; size_t i; int err; } SP;
static void sp_ws(SP *p) { while (p->s[p->i] && isspace((unsigned char)p->s[p->i])) p->i++; }
static int ident_start(int c) { return isalpha(c) || c == '_' || c == '-' || c >= 0x80 || c == '\\'; }
static char *sp_ident(SP *p) {
    Buf b = {0};
    while (p->s[p->i]) {
        unsigned char c = (unsigned char)p->s[p->i];
        if (c == '\\' && p->s[p->i + 1]) {
            p->i++;
            if (isxdigit((unsigned char)p->s[p->i])) { unsigned cp = 0; int k = 0; while (isxdigit((unsigned char)p->s[p->i]) && k < 6) { char h = p->s[p->i++]; cp = cp * 16 + (unsigned)(isdigit((unsigned char)h) ? h - '0' : tolower((unsigned char)h) - 'a' + 10); k++; } if (isspace((unsigned char)p->s[p->i])) p->i++; put_utf8(&b, cp); }
            else b_ch(&b, p->s[p->i++]);
        } else if (isalnum(c) || c == '_' || c == '-' || c >= 0x80) { b_ch(&b, (char)c); p->i++; }
        else break;
    }
    if (!b.n) { free(b.p); return NULL; }
    return b_take(&b);
}
static SelList *sp_list(SP *p, int nested);

static void parse_nth(const char *t, int *a, int *b) {
    char buf[64]; size_t k = 0;
    for (; *t && k < 63; t++) if (!isspace((unsigned char)*t)) buf[k++] = (char)tolower((unsigned char)*t);
    buf[k] = 0;
    if (!strcmp(buf, "odd")) { *a = 2; *b = 1; return; }
    if (!strcmp(buf, "even")) { *a = 2; *b = 0; return; }
    char *np = strchr(buf, 'n');
    if (!np) { *a = 0; *b = atoi(buf); return; }
    if (np == buf) *a = 1; else if (np == buf + 1 && buf[0] == '-') *a = -1; else if (np == buf + 1 && buf[0] == '+') *a = 1; else *a = atoi(buf);
    *b = np[1] ? atoi(np + 1) : 0;
}

static int sp_compound(SP *p, Compound *c) {
    c->s = NULL; c->n = 0; int cap = 0;
#define PUSH(S) do { if (c->n >= cap) { cap = cap ? cap * 2 : 4; c->s = (Simple *)realloc(c->s, sizeof(Simple) * (size_t)cap); } c->s[c->n++] = (S); } while (0)
    int any = 0;
    for (;;) {
        char ch = p->s[p->i]; Simple sm; memset(&sm, 0, sizeof sm);
        if (ch == '*') { p->i++; sm.kind = S_ANY; PUSH(sm); any = 1; }
        else if (ident_start((unsigned char)ch) && !any) { sm.kind = S_TAG; sm.name = sp_ident(p); if (!sm.name) { p->err = 1; return 0; } PUSH(sm); any = 1; }
        else if (ch == '#') { p->i++; sm.kind = S_ID; sm.name = sp_ident(p); if (!sm.name) { p->err = 1; return 0; } PUSH(sm); any = 1; }
        else if (ch == '.') { p->i++; sm.kind = S_CLASS; sm.name = sp_ident(p); if (!sm.name) { p->err = 1; return 0; } PUSH(sm); any = 1; }
        else if (ch == '[') {
            p->i++; sp_ws(p); sm.kind = S_ATTR; sm.name = sp_ident(p); if (!sm.name) { p->err = 1; return 0; } lower(sm.name); sp_ws(p);
            if (p->s[p->i] == ']') { sm.op = O_EXISTS; p->i++; }
            else {
                char o = p->s[p->i];
                if (o == '=') { sm.op = O_EQ; p->i++; }
                else if (p->s[p->i + 1] == '=') { sm.op = o == '~' ? O_INC : o == '|' ? O_DASH : o == '^' ? O_PRE : o == '$' ? O_SUF : o == '*' ? O_SUB : o == '!' ? O_NE : -1; p->i += 2; }
                else sm.op = -1;
                if (sm.op < 0) { p->err = 1; return 0; }
                sp_ws(p);
                if (p->s[p->i] == '"' || p->s[p->i] == '\'') { char q = p->s[p->i++]; Buf b = {0}; while (p->s[p->i] && p->s[p->i] != q) { if (p->s[p->i] == '\\' && p->s[p->i + 1]) p->i++; b_ch(&b, p->s[p->i++]); } if (p->s[p->i] != q) { p->err = 1; free(b.p); return 0; } p->i++; sm.val = b_take(&b); }
                else { sm.val = sp_ident(p); if (!sm.val) { p->err = 1; return 0; } }
                sp_ws(p);
                if ((p->s[p->i] == 'i' || p->s[p->i] == 'I')) { sm.ci = 1; p->i++; sp_ws(p); } else if (p->s[p->i] == 's' || p->s[p->i] == 'S') { p->i++; sp_ws(p); }
                if (p->s[p->i] != ']') { p->err = 1; return 0; }
                p->i++;
            }
            PUSH(sm); any = 1;
        }
        else if (ch == ':') {
            p->i++; if (p->s[p->i] == ':') { p->err = 1; return 0; }
            char *nm = sp_ident(p); if (!nm) { p->err = 1; return 0; } lower(nm);
            if (p->s[p->i] == '(') {
                p->i++;
                if (!strcmp(nm, "not") || !strcmp(nm, "is") || !strcmp(nm, "where") || !strcmp(nm, "matches") || !strcmp(nm, "-webkit-any") || !strcmp(nm, "has")) {
                    sm.kind = !strcmp(nm, "not") ? S_NOT : !strcmp(nm, "has") ? S_HAS : S_IS;
                    sm.sub = sp_list(p, 1); if (!sm.sub || p->err) { free(nm); p->err = 1; return 0; }
                } else if (!strncmp(nm, "nth-", 4)) {
                    size_t st = p->i; int depth = 1; while (p->s[p->i] && depth) { if (p->s[p->i] == '(') depth++; else if (p->s[p->i] == ')') depth--; if (depth) p->i++; }
                    char *arg = sndup(p->s + st, p->i - st);
                    char *of = strstr(arg, " of "); if (of) *of = 0;
                    parse_nth(arg, &sm.a, &sm.b); free(arg);
                    sm.kind = !strcmp(nm, "nth-child") ? S_NTH : !strcmp(nm, "nth-last-child") ? S_NTHLAST : !strcmp(nm, "nth-of-type") ? S_NTHT : !strcmp(nm, "nth-last-of-type") ? S_NTHLASTT : -1;
                    if (sm.kind < 0) { free(nm); p->err = 1; return 0; }
                    if (p->s[p->i] == ')') p->i++;
                } else { /* unsupported functional pseudo (:lang, :dir ...) never matches */
                    int depth = 1; while (p->s[p->i] && depth) { if (p->s[p->i] == '(') depth++; else if (p->s[p->i] == ')') depth--; p->i++; }
                    sm.kind = S_NEVER;
                }
            } else {
                if (!strcmp(nm, "first-child")) sm.kind = S_FIRST; else if (!strcmp(nm, "last-child")) sm.kind = S_LAST; else if (!strcmp(nm, "only-child")) sm.kind = S_ONLY;
                else if (!strcmp(nm, "first-of-type")) sm.kind = S_FIRSTT; else if (!strcmp(nm, "last-of-type")) sm.kind = S_LASTT; else if (!strcmp(nm, "only-of-type")) sm.kind = S_ONLYT;
                else if (!strcmp(nm, "empty")) sm.kind = S_EMPTY; else if (!strcmp(nm, "root")) sm.kind = S_ROOT; else if (!strcmp(nm, "checked")) sm.kind = S_CHECKED;
                else if (!strcmp(nm, "disabled")) sm.kind = S_DISABLED; else if (!strcmp(nm, "enabled")) sm.kind = S_ENABLED;
                else if (!strcmp(nm, "link") || !strcmp(nm, "any-link")) sm.kind = S_LINK; else if (!strcmp(nm, "required")) sm.kind = S_REQUIRED; else if (!strcmp(nm, "optional")) sm.kind = S_OPTIONAL;
                else if (!strcmp(nm, "read-only")) sm.kind = S_READONLY; else if (!strcmp(nm, "scope")) sm.kind = S_ROOT;
                else if (!strcmp(nm, "hover") || !strcmp(nm, "active") || !strcmp(nm, "focus") || !strcmp(nm, "focus-within") || !strcmp(nm, "focus-visible") || !strcmp(nm, "visited") || !strcmp(nm, "target")) sm.kind = S_NEVER;
                else { free(nm); p->err = 1; return 0; }
            }
            free(nm); PUSH(sm); any = 1;
        }
        else break;
    }
#undef PUSH
    if (!any) { p->err = 1; return 0; }
    return 1;
}

static SelList *sp_list(SP *p, int nested) {
    SelList *l = (SelList *)calloc(1, sizeof *l); int cap = 0;
    for (;;) {
        sp_ws(p);
        if (nested && (p->s[p->i] == '>' || p->s[p->i] == '+' || p->s[p->i] == '~')) { p->i++; sp_ws(p); }
        Complex cx; cx.c = NULL; cx.n = 0; int ccap = 0; char comb = 0;
        for (;;) {
            Compound c; if (!sp_compound(p, &c)) { free(cx.c); sel_free(l); p->err = 1; return NULL; }
            c.comb = comb;
            if (cx.n >= ccap) { ccap = ccap ? ccap * 2 : 4; cx.c = (Compound *)realloc(cx.c, sizeof(Compound) * (size_t)ccap); }
            cx.c[cx.n++] = c;
            size_t save = p->i; sp_ws(p); char ch = p->s[p->i];
            if (ch == '>' || ch == '+' || ch == '~') { comb = ch; p->i++; sp_ws(p); }
            else if (ch == ',' || ch == 0 || ch == ')') { break; }
            else if (p->i > save) comb = ' ';
            else { p->err = 1; break; }
            if (p->err) break;
        }
        if (p->err) { for (int j = 0; j < cx.n; j++) cmp_free(&cx.c[j]); free(cx.c); sel_free(l); return NULL; }
        if (l->n >= cap) { cap = cap ? cap * 2 : 2; l->x = (Complex *)realloc(l->x, sizeof(Complex) * (size_t)cap); }
        l->x[l->n++] = cx;
        if (p->s[p->i] == ',') { p->i++; continue; }
        if (p->s[p->i] == ')') { if (!nested) { p->err = 1; sel_free(l); return NULL; } p->i++; break; }
        if (p->s[p->i] == 0) { if (nested) { p->err = 1; sel_free(l); return NULL; } break; }
    }
    return l;
}
static SelList *sel_parse(const char *s) {
    SP p = { s, 0, 0 }; sp_ws(&p);
    if (!s[p.i]) return NULL;
    SelList *l = sp_list(&p, 0);
    return (p.err) ? NULL : l;
}

static int elem(int id) { return id && NODE(id)->type == T_ELEMENT; }
static int prev_el(int id) { for (int k = NODE(id)->prev; k; k = NODE(k)->prev) if (elem(k)) return k; return 0; }
static int next_el(int id) { for (int k = NODE(id)->next; k; k = NODE(k)->next) if (elem(k)) return k; return 0; }
static int first_el(int p) { for (int k = NODE(p)->first; k; k = NODE(k)->next) if (elem(k)) return k; return 0; }

static int match_complex(int id, Complex *cx, int idx, int scope);
static int match_list(int id, SelList *l, int scope) { for (int i = 0; i < l->n; i++) if (match_complex(id, &l->x[i], l->x[i].n - 1, scope)) return 1; return 0; }

static int nth_ok(int a, int b, int pos) { if (a == 0) return pos == b; int d = pos - b; return d % a == 0 && d / a >= 0; }
static int has_match(int id, SelList *l, int scope) { /* :has() - descendant or relative match using descendants */
    for (int k = NODE(id)->first; k; k = NODE(k)->next) {
        if (elem(k)) {
            for (int i = 0; i < l->n; i++) {
                Complex *cx = &l->x[i];
                /* match last compound on k, leftmost compound is anchored to `id` via descendant relationship */
                if (match_complex(k, cx, cx->n - 1, id)) return 1;
            }
            if (has_match(k, l, scope)) return 1;
        }
    }
    return 0;
}

static int match_simple(int id, Simple *s, int scope) {
    Node *n = NODE(id);
    switch (s->kind) {
    case S_ANY: return 1;
    case S_TAG: return ieq(n->name, s->name);
    case S_ID: { const char *v = attr_get(n, "id"); return v && !strcmp(v, s->name); }
    case S_CLASS: {
        const char *v = attr_get(n, "class"); if (!v) return 0; size_t l = strlen(s->name);
        for (const char *p = v; *p;) { while (*p && isspace((unsigned char)*p)) p++; const char *st = p; while (*p && !isspace((unsigned char)*p)) p++; if ((size_t)(p - st) == l && !strncmp(st, s->name, l)) return 1; }
        return 0;
    }
    case S_ATTR: {
        const char *v = attr_get(n, s->name);
        if (s->op == O_NE) { if (!v) return 1; }
        if (!v) return 0;
        if (s->op == O_EXISTS) return 1;
        const char *w = s->val; size_t vl = strlen(v), wl = strlen(w);
        int (*cmpf)(const char *, const char *, size_t) = NULL; (void)cmpf;
#define EQN(a, b, k) (s->ci ? ieq_n(a, b, k) : !strncmp(a, b, k))
        switch (s->op) {
        case O_EQ: return s->ci ? ieq(v, w) : !strcmp(v, w);
        case O_NE: return !(s->ci ? ieq(v, w) : !strcmp(v, w));
        case O_PRE: return wl && vl >= wl && EQN(v, w, wl);
        case O_SUF: return wl && vl >= wl && EQN(v + vl - wl, w, wl);
        case O_SUB: if (!wl) return 0; for (size_t i = 0; i + wl <= vl; i++) if (EQN(v + i, w, wl)) return 1; return 0;
        case O_DASH: return (s->ci ? ieq(v, w) : !strcmp(v, w)) || (vl > wl && EQN(v, w, wl) && v[wl] == '-');
        case O_INC: if (!wl || strpbrk(w, " \t\n\r\f")) return 0;
            for (const char *p = v; *p;) { while (*p && isspace((unsigned char)*p)) p++; const char *st = p; while (*p && !isspace((unsigned char)*p)) p++; if ((size_t)(p - st) == wl && EQN(st, w, wl)) return 1; }
            return 0;
        }
        return 0;
    }
    case S_FIRST: return !prev_el(id);
    case S_LAST: return !next_el(id);
    case S_ONLY: return !prev_el(id) && !next_el(id);
    case S_NTH: case S_NTHLAST: case S_NTHT: case S_NTHLASTT: {
        int typed = (s->kind == S_NTHT || s->kind == S_NTHLASTT), rev = (s->kind == S_NTHLAST || s->kind == S_NTHLASTT), pos = 1;
        for (int k = rev ? next_el(id) : prev_el(id); k; k = rev ? next_el(k) : prev_el(k)) if (!typed || ieq(NODE(k)->name, n->name)) pos++;
        return nth_ok(s->a, s->b, pos);
    }
    case S_FIRSTT: for (int k = prev_el(id); k; k = prev_el(k)) if (ieq(NODE(k)->name, n->name)) return 0; return 1;
    case S_LASTT: for (int k = next_el(id); k; k = next_el(k)) if (ieq(NODE(k)->name, n->name)) return 0; return 1;
    case S_ONLYT: for (int k = prev_el(id); k; k = prev_el(k)) if (ieq(NODE(k)->name, n->name)) return 0; for (int k = next_el(id); k; k = next_el(k)) if (ieq(NODE(k)->name, n->name)) return 0; return 1;
    case S_NOT: return !match_list(id, s->sub, scope);
    case S_IS: return match_list(id, s->sub, scope);
    case S_HAS: return has_match(id, s->sub, scope);
    case S_EMPTY: for (int k = n->first; k; k = NODE(k)->next) { int t = NODE(k)->type; if (t == T_ELEMENT || (t == T_TEXT && NODE(k)->data[0])) return 0; } return 1;
    case S_ROOT: return n->parent && NODE(n->parent)->type == T_DOCUMENT;
    case S_CHECKED: return (attr_get(n, "checked") && (ieq(n->name, "input"))) || (ieq(n->name, "option") && attr_get(n, "selected"));
    case S_DISABLED: return attr_get(n, "disabled") != NULL && (ieq(n->name, "input") || ieq(n->name, "button") || ieq(n->name, "select") || ieq(n->name, "textarea") || ieq(n->name, "fieldset") || ieq(n->name, "option"));
    case S_ENABLED: return (ieq(n->name, "input") || ieq(n->name, "button") || ieq(n->name, "select") || ieq(n->name, "textarea")) && !attr_get(n, "disabled");
    case S_LINK: return (ieq(n->name, "a") || ieq(n->name, "area")) && attr_get(n, "href");
    case S_REQUIRED: return attr_get(n, "required") != NULL;
    case S_OPTIONAL: return (ieq(n->name, "input") || ieq(n->name, "select") || ieq(n->name, "textarea")) && !attr_get(n, "required");
    case S_READONLY: return !(attr_get(n, "contenteditable") || ((ieq(n->name, "input") || ieq(n->name, "textarea")) && !attr_get(n, "readonly") && !attr_get(n, "disabled")));
    }
    return 0;
}
static int ieq_n(const char *a, const char *b, size_t n) { for (size_t i = 0; i < n; i++) if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return 0; return 1; }

static int match_compound(int id, Compound *c, int scope) { for (int i = 0; i < c->n; i++) if (!match_simple(id, &c->s[i], scope)) return 0; return 1; }

static int match_complex(int id, Complex *cx, int idx, int scope) {
    if (!match_compound(id, &cx->c[idx], scope)) return 0;
    if (idx == 0) return scope ? 1 : 1;
    char comb = cx->c[idx].comb;
    if (comb == '>') { int p = NODE(id)->parent; return elem(p) && match_complex(p, cx, idx - 1, scope); }
    if (comb == ' ') { for (int p = NODE(id)->parent; elem(p); p = NODE(p)->parent) { if (scope && p == scope && idx - 1 >= 0) { /* anchored */ } if (match_complex(p, cx, idx - 1, scope)) return 1; } return 0; }
    if (comb == '+') { int p = prev_el(id); return p && match_complex(p, cx, idx - 1, scope); }
    if (comb == '~') { for (int p = prev_el(id); p; p = prev_el(p)) if (match_complex(p, cx, idx - 1, scope)) return 1; return 0; }
    return 0;
}

static void collect(int root, SelList *l, int first, int *out_n, int **out, int *cap) {
    for (int k = NODE(root)->first; k; k = NODE(k)->next) {
        if (!elem(k)) { if (NODE(k)->first) collect(k, l, first, out_n, out, cap); continue; }
        if (match_list(k, l, 0)) {
            if (*out_n >= *cap) { *cap = *cap ? *cap * 2 : 16; *out = (int *)realloc(*out, sizeof(int) * (size_t)*cap); }
            (*out)[(*out_n)++] = k; if (first) return;
        }
        collect(k, l, first, out_n, out, cap);
        if (first && *out_n) return;
    }
}

/* ------------------------------------------------------------------ */
/* JS bindings                                                         */
/* ------------------------------------------------------------------ */
static int ARGI(const OniPluginAPI *api, void *ctx, OniArgs *a, int i) { return api->arg_i32(ctx, a, i); }
#define ID(i) int id##i = ARGI(api, ctx, args, i)
#define RID(v) api->val_i32(ctx, (v))
#define RSTR(s) api->val_str(ctx, (s))

FN(n_create) { int t = api->arg_i32(ctx, args, 0); char *nm = api->arg_str(ctx, args, 1), *d = api->arg_str(ctx, args, 2);
    int id = node_new(t, nm && api->argc(args) > 1 && nm[0] ? nm : NULL, d && api->argc(args) > 2 ? d : NULL);
    api->free_str(ctx, nm); api->free_str(ctx, d); return RID(id); }
FN(n_type) { int a = ARGI(api, ctx, args, 0); return RID(valid(a) ? NODE(a)->type : 0); }
FN(n_name) { int a = ARGI(api, ctx, args, 0); if (!valid(a) || !NODE(a)->name) return api->val_null(); return RSTR(NODE(a)->name); }
FN(n_parent) { int a = ARGI(api, ctx, args, 0); return RID(valid(a) ? NODE(a)->parent : 0); }
FN(n_first) { int a = ARGI(api, ctx, args, 0); return RID(valid(a) ? NODE(a)->first : 0); }
FN(n_last) { int a = ARGI(api, ctx, args, 0); return RID(valid(a) ? NODE(a)->last : 0); }
FN(n_prev) { int a = ARGI(api, ctx, args, 0); return RID(valid(a) ? NODE(a)->prev : 0); }
FN(n_next) { int a = ARGI(api, ctx, args, 0); return RID(valid(a) ? NODE(a)->next : 0); }
FN(n_children) { int a = ARGI(api, ctx, args, 0); int elonly = api->arg_i32(ctx, args, 1); OniVal arr = api->val_arr(ctx);
    if (valid(a)) for (int k = NODE(a)->first; k; k = NODE(k)->next) if (!elonly || NODE(k)->type == T_ELEMENT) api->arr_push(ctx, arr, RID(k));
    return arr; }
FN(n_getData) { int a = ARGI(api, ctx, args, 0); if (!valid(a) || !NODE(a)->data) return api->val_null(); return RSTR(NODE(a)->data); }
FN(n_setData) { int a = ARGI(api, ctx, args, 0); char *s = api->arg_str(ctx, args, 1);
    if (valid(a)) { free(NODE(a)->data); NODE(a)->data = sdup(s ? s : ""); } api->free_str(ctx, s); return api->val_undefined(); }
FN(n_append) { /* (parent, child, ref|0) -> 1 ok, 0 hierarchy error */
    int p = ARGI(api, ctx, args, 0), c = ARGI(api, ctx, args, 1), r = ARGI(api, ctx, args, 2);
    if (!valid(p) || !valid(c) || is_ancestor(c, p)) return RID(0);
    if (r && (!valid(r) || NODE(r)->parent != p)) return RID(-1);
    if (c == r) return RID(1);
    unlink_node(c); link_before(p, c, r); return RID(1); }
FN(n_remove) { int c = ARGI(api, ctx, args, 0); if (valid(c)) unlink_node(c); return api->val_undefined(); }
FN(n_release) { int c = ARGI(api, ctx, args, 0); if (valid(c) && !NODE(c)->parent) free_subtree(c); return api->val_undefined(); }
FN(n_clone) { int a = ARGI(api, ctx, args, 0); if (!valid(a)) return RID(0); return RID(clone_node(a, api->arg_bool(ctx, args, 1))); }
FN(n_getAttr) { int a = ARGI(api, ctx, args, 0); char *k = api->arg_str(ctx, args, 1); OniVal r = api->val_null();
    if (valid(a) && k) { const char *v = attr_get(NODE(a), k); if (v) r = RSTR(v); } api->free_str(ctx, k); return r; }
FN(n_setAttr) { int a = ARGI(api, ctx, args, 0); char *k = api->arg_str(ctx, args, 1), *v = api->arg_str(ctx, args, 2);
    if (valid(a) && k) attr_set(NODE(a), k, v ? v : ""); api->free_str(ctx, k); api->free_str(ctx, v); return api->val_undefined(); }
FN(n_delAttr) { int a = ARGI(api, ctx, args, 0); char *k = api->arg_str(ctx, args, 1); int r = 0; if (valid(a) && k) r = attr_del(NODE(a), k); api->free_str(ctx, k); return api->val_bool(r != 0); }
FN(n_attrs) { int a = ARGI(api, ctx, args, 0); OniVal arr = api->val_arr(ctx);
    if (valid(a)) for (int i = 0; i < NODE(a)->nattr; i++) { api->arr_push(ctx, arr, RSTR(NODE(a)->attrs[i].name)); api->arr_push(ctx, arr, RSTR(NODE(a)->attrs[i].value)); }
    return arr; }
FN(n_parse) { int p = ARGI(api, ctx, args, 0); char *s = api->arg_str(ctx, args, 1); if (valid(p) && s) html_parse(p, s); api->free_str(ctx, s); return api->val_undefined(); }
FN(n_ser) { int a = ARGI(api, ctx, args, 0); int outer = api->arg_i32(ctx, args, 1); if (!valid(a)) return RSTR("");
    Buf b = {0}; ser(&b, a, outer); char *s = b_take(&b); OniVal r = RSTR(s); free(s); return r; }
FN(n_text) { int a = ARGI(api, ctx, args, 0); if (!valid(a)) return RSTR(""); Buf b = {0}; text_content(&b, a); char *s = b_take(&b); OniVal r = RSTR(s); free(s); return r; }
FN(n_qsa) { /* (root, selector, first) -> ids | null on syntax error */
    int root = ARGI(api, ctx, args, 0); char *s = api->arg_str(ctx, args, 1); int first = api->arg_i32(ctx, args, 2);
    SelList *l = s ? sel_parse(s) : NULL; api->free_str(ctx, s);
    if (!l) return api->val_null();
    int *out = NULL, cnt = 0, cap = 0; if (valid(root)) collect(root, l, first, &cnt, &out, &cap);
    sel_free(l);
    OniVal arr = api->val_arr(ctx); for (int i = 0; i < cnt; i++) api->arr_push(ctx, arr, RID(out[i])); free(out); return arr; }
FN(n_matches) { int a = ARGI(api, ctx, args, 0); char *s = api->arg_str(ctx, args, 1); SelList *l = s ? sel_parse(s) : NULL; api->free_str(ctx, s);
    if (!l) return api->val_null(); int r = valid(a) && NODE(a)->type == T_ELEMENT && match_list(a, l, 0); sel_free(l); return api->val_bool(r != 0); }
FN(n_byId) { int root = ARGI(api, ctx, args, 0); char *s = api->arg_str(ctx, args, 1); int found = 0;
    if (valid(root) && s) { int stack[1024]; int sp = 0; for (int k = NODE(root)->last; k; k = NODE(k)->prev) if (sp < 1024) stack[sp++] = k;
        while (sp) { int k = stack[--sp]; if (elem(k)) { const char *v = attr_get(NODE(k), "id"); if (v && !strcmp(v, s)) { found = k; break; } }
            for (int c = NODE(k)->last; c; c = NODE(c)->prev) if (sp < 1024) stack[sp++] = c; } }
    api->free_str(ctx, s); return RID(found); }

ONI_PLUGIN_INIT(api, ctx, exports) {
    if (api->abi_version < 2) return 1;
    OniVal n = api->val_obj(ctx);
#define X(name, argc) api->export_fn(ctx, n, #name + 2, name, argc)
    X(n_create, 3); X(n_type, 1); X(n_name, 1); X(n_parent, 1); X(n_first, 1); X(n_last, 1); X(n_prev, 1); X(n_next, 1); X(n_children, 2);
    X(n_getData, 1); X(n_setData, 2); X(n_append, 3); X(n_remove, 1); X(n_release, 1); X(n_clone, 2);
    X(n_getAttr, 2); X(n_setAttr, 3); X(n_delAttr, 2); X(n_attrs, 1); X(n_parse, 2); X(n_ser, 2); X(n_text, 1);
    X(n_qsa, 3); X(n_matches, 2); X(n_byId, 2);
#undef X
    api->obj_set(ctx, exports, "__n", n);
    OniVal r = api->eval_fn(ctx, (const char *)oni_dom_js, (size_t)oni_dom_js_len, "oni_dom.js", exports);
    (void)r; /* a thrown exception here is surfaced by the loader as an uncaught error */
    return 0;
}
