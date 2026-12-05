/*
 * OniJS Networking subsystem (`__oniNet` native bridge -> fetch, http, https, ws, net, dgram, socket, dns).
 * Uses Mongoose + mbedTLS for event-driven HTTP/HTTPS/WS/TCP/UDP, and Winsock2/POSIX for raw sockets, DNS, and interfaces.
 */
#include "oni.h"
#include "mongoose.h"
#include <mbedtls/x509_crt.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <wincrypt.h>
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#endif

static struct mg_mgr g_oni_mgr;
static bool g_mgr_inited = false;
extern const unsigned char oni_cacert_pem[];
extern const unsigned long oni_cacert_pem_len;
static const char *g_ca_pem = NULL;
static size_t g_ca_len = 0;

static void load_system_cas(void) {
    if (g_ca_pem) return;
    g_ca_pem = (const char *)oni_cacert_pem;
    g_ca_len = (size_t)oni_cacert_pem_len;
}

static void ensure_mgr(void) {
    if (!g_mgr_inited) {
        mg_log_set(MG_LL_ERROR);
        mg_mgr_init(&g_oni_mgr);
        g_mgr_inited = true;
#ifdef _WIN32
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
        load_system_cas();
    }
}

/* ------------------------------------------------------------------ */
/* Connection / Request Registry                                        */
/* ------------------------------------------------------------------ */

enum {
    NK_HTTP_CLIENT = 1, NK_HTTP_SERVER, NK_HTTP_REQ,
    NK_WS_CLIENT, NK_WS_SERVER_CONN,
    NK_TCP_SERVER, NK_TCP_CONN,
    NK_UDP_SOCK
};

typedef struct NetObj {
    uint32_t id;
    int kind;
    struct mg_connection *c;
    JSContext *ctx;
    JSValue cb;
    char *url;
    char *method;
    char *headers;
    uint8_t *body;
    size_t body_len;
    bool tls;
    bool reject_unauth;
    bool done;
    int redirects;
    char *cert_pem;
    char *key_pem;
    struct NetObj *next;
} NetObj;

static NetObj *g_objs = NULL;
static uint32_t g_next_net_id = 1;

static NetObj *net_alloc(JSContext *ctx, int kind, JSValueConst cb) {
    NetObj *o = calloc(1, sizeof *o);
    o->id = g_next_net_id++;
    o->kind = kind;
    o->ctx = ctx;
    o->cb = JS_IsFunction(ctx, cb) ? JS_DupValue(ctx, cb) : JS_UNDEFINED;
    o->reject_unauth = true;
    o->next = g_objs;
    g_objs = o;
    return o;
}

static NetObj *net_find(uint32_t id) {
    for (NetObj *o = g_objs; o; o = o->next) if (o->id == id && !o->done) return o;
    return NULL;
}

static void net_free_obj(NetObj *o) {
    if (o->ctx && !JS_IsUndefined(o->cb)) JS_FreeValue(o->ctx, o->cb);
    free(o->url); free(o->method); free(o->headers); free(o->body);
    free(o->cert_pem); free(o->key_pem);
    free(o);
}

static void net_call(NetObj *o, int argc, JSValueConst *argv) {
    if (!o || !o->ctx || !JS_IsFunction(o->ctx, o->cb)) return;
    JSValue r = JS_Call(o->ctx, o->cb, JS_UNDEFINED, argc, argv);
    if (JS_IsException(r)) oni_report_exception(o->ctx);
    else JS_FreeValue(o->ctx, r);
}

static const uint8_t *get_bytes_arg(JSContext *ctx, JSValueConst v, size_t *len) {
    if (JS_IsNull(v) || JS_IsUndefined(v)) { *len = 0; return NULL; }
    size_t off = 0, blen = 0;
    JSValue ab = JS_GetTypedArrayBuffer(ctx, v, &off, &blen, NULL);
    if (!JS_IsException(ab)) {
        size_t full = 0;
        uint8_t *p = JS_GetArrayBuffer(ctx, &full, ab);
        JS_FreeValue(ctx, ab);
        if (p) { *len = blen; return p + off; }
    } else {
        JS_FreeValue(ctx, JS_GetException(ctx));
    }
    return JS_GetArrayBuffer(ctx, len, v);
}

static JSValue make_u8(JSContext *ctx, const void *data, size_t len) {
    JSValue ab = JS_NewArrayBufferCopy(ctx, (const uint8_t *)data, len);
    JSValue g = JS_GetGlobalObject(ctx);
    JSValue u8c = JS_GetPropertyStr(ctx, g, "Uint8Array");
    JSValue u8 = JS_CallConstructor(ctx, u8c, 1, &ab);
    JS_FreeValue(ctx, u8c); JS_FreeValue(ctx, g); JS_FreeValue(ctx, ab);
    return u8;
}

/* ------------------------------------------------------------------ */
/* HTTP / HTTPS Client                                                  */
/* ------------------------------------------------------------------ */

static void start_http_client(NetObj *o);

static void http_client_ev(struct mg_connection *c, int ev, void *ev_data) {
    NetObj *o = (NetObj *)c->fn_data;
    if (!o || o->done) return;
    if (ev == MG_EV_CONNECT) {
        if (o->tls) {
            struct mg_str host = mg_url_host(o->url);
            struct mg_tls_opts opts; memset(&opts, 0, sizeof opts);
            opts.name = host;
            if (!o->reject_unauth) opts.skip_verification = true;
            else if (g_ca_pem && g_ca_len > 0) opts.ca = mg_str_n(g_ca_pem, g_ca_len);
            mg_tls_init(c, &opts);
        }
        struct mg_str host = mg_url_host(o->url);
        const char *uri = mg_url_uri(o->url);
        mg_printf(c, "%s %s HTTP/1.1\r\nHost: %.*s\r\n%sContent-Length: %lu\r\nConnection: close\r\n\r\n",
                  o->method ? o->method : "GET", uri, (int)host.len, host.buf,
                  o->headers ? o->headers : "", (unsigned long)o->body_len);
        if (o->body && o->body_len > 0) mg_send(c, o->body, o->body_len);
    } else if (ev == MG_EV_HTTP_MSG) {
        struct mg_http_message *hm = (struct mg_http_message *)ev_data;
        int status = mg_http_status(hm);
        if ((status == 301 || status == 302 || status == 303 || status == 307 || status == 308) && o->redirects < 8) {
            struct mg_str *loc = mg_http_get_header(hm, "Location");
            if (loc && loc->len > 0) {
                char *nurl = malloc(loc->len + 1);
                memcpy(nurl, loc->buf, loc->len); nurl[loc->len] = 0;
                free(o->url); o->url = nurl;
                o->redirects++;
                c->is_closing = 1;
                c->fn_data = NULL;
                start_http_client(o);
                return;
            }
        }
        JSContext *ctx = o->ctx;
        JSValue res = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, res, "status", JS_NewInt32(ctx, status));
        JS_SetPropertyStr(ctx, res, "url", JS_NewString(ctx, o->url));
        JSValue hdrs = JS_NewObject(ctx);
        for (size_t i = 0; i < sizeof(hm->headers) / sizeof(hm->headers[0]); i++) {
            if (hm->headers[i].name.len == 0) break;
            char *k = malloc(hm->headers[i].name.len + 1);
            memcpy(k, hm->headers[i].name.buf, hm->headers[i].name.len); k[hm->headers[i].name.len] = 0;
            JSValue v = JS_NewStringLen(ctx, hm->headers[i].value.buf, hm->headers[i].value.len);
            JS_SetPropertyStr(ctx, hdrs, k, v);
            free(k);
        }
        JS_SetPropertyStr(ctx, res, "headers", hdrs);
        JS_SetPropertyStr(ctx, res, "body", JS_NewArrayBufferCopy(ctx, (const uint8_t *)hm->body.buf, hm->body.len));
        o->done = true;
        c->is_draining = 1;
        c->fn_data = NULL;
        net_call(o, 1, &res);
        JS_FreeValue(ctx, res);
    } else if (ev == MG_EV_ERROR) {
        if (!o->done) {
            o->done = true;
            c->fn_data = NULL;
            JSValue err = JS_NewObject(o->ctx);
            JS_SetPropertyStr(o->ctx, err, "error", JS_NewString(o->ctx, (const char *)ev_data));
            net_call(o, 1, &err);
            JS_FreeValue(o->ctx, err);
        }
    } else if (ev == MG_EV_CLOSE) {
        if (!o->done) {
            o->done = true;
            c->fn_data = NULL;
            JSValue err = JS_NewObject(o->ctx);
            JS_SetPropertyStr(o->ctx, err, "error", JS_NewString(o->ctx, "connection closed"));
            net_call(o, 1, &err);
            JS_FreeValue(o->ctx, err);
        }
    }
}

static void start_http_client(NetObj *o) {
    o->tls = mg_url_is_ssl(o->url);
    o->c = mg_http_connect(&g_oni_mgr, o->url, http_client_ev, o);
    if (!o->c) {
        o->done = true;
        JSValue err = JS_NewObject(o->ctx);
        JS_SetPropertyStr(o->ctx, err, "error", JS_NewString(o->ctx, "failed to connect"));
        net_call(o, 1, &err);
        JS_FreeValue(o->ctx, err);
    }
}

static JSValue n_http_req(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_mgr();
    const char *url = JS_ToCString(ctx, argv[0]);
    const char *method = argc > 1 && JS_IsString(argv[1]) ? JS_ToCString(ctx, argv[1]) : "GET";
    const char *hdrs = argc > 2 && JS_IsString(argv[2]) ? JS_ToCString(ctx, argv[2]) : "";
    size_t blen = 0; const uint8_t *body = argc > 3 ? get_bytes_arg(ctx, argv[3], &blen) : NULL;
    bool reject = argc > 4 ? JS_ToBool(ctx, argv[4]) : true;
    NetObj *o = net_alloc(ctx, NK_HTTP_CLIENT, argv[5]);
    o->url = strdup(url ? url : "");
    o->method = strdup(method ? method : "GET");
    o->headers = strdup(hdrs ? hdrs : "");
    o->reject_unauth = reject;
    if (body && blen > 0) { o->body = malloc(blen); memcpy(o->body, body, blen); o->body_len = blen; }
    JS_FreeCString(ctx, url);
    if (argc > 1 && JS_IsString(argv[1])) JS_FreeCString(ctx, method);
    if (argc > 2 && JS_IsString(argv[2])) JS_FreeCString(ctx, hdrs);
    start_http_client(o);
    return JS_NewUint32(ctx, o->id);
}

/* ------------------------------------------------------------------ */
/* HTTP / HTTPS Server + WebSocket Server                               */
/* ------------------------------------------------------------------ */

static void http_server_ev(struct mg_connection *c, int ev, void *ev_data) {
    NetObj *srv = (NetObj *)c->fn_data;
    if (!srv || srv->done) return;
    if (ev == MG_EV_ACCEPT && srv->tls && srv->cert_pem && srv->key_pem) {
        struct mg_tls_opts opts; memset(&opts, 0, sizeof opts);
        opts.cert = mg_str(srv->cert_pem);
        opts.key = mg_str(srv->key_pem);
        mg_tls_init(c, &opts);
    } else if (ev == MG_EV_HTTP_MSG) {
        struct mg_http_message *hm = (struct mg_http_message *)ev_data;
        JSContext *ctx = srv->ctx;
        /* Check WebSocket upgrade */
        struct mg_str *upg = mg_http_get_header(hm, "Upgrade");
        if (upg && mg_strcasecmp(*upg, mg_str("websocket")) == 0) {
            NetObj *wsc = net_alloc(ctx, NK_WS_SERVER_CONN, srv->cb);
            wsc->c = c;
            c->fn_data = wsc;
            mg_ws_upgrade(c, hm, NULL);
            JSValue evObj = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "ws_open"));
            JS_SetPropertyStr(ctx, evObj, "id", JS_NewUint32(ctx, wsc->id));
            JS_SetPropertyStr(ctx, evObj, "url", JS_NewStringLen(ctx, hm->uri.buf, hm->uri.len));
            net_call(srv, 1, &evObj);
            JS_FreeValue(ctx, evObj);
            return;
        }
        NetObj *req = net_alloc(ctx, NK_HTTP_REQ, JS_UNDEFINED);
        req->c = c;
        JSValue r = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, r, "type", JS_NewString(ctx, "request"));
        JS_SetPropertyStr(ctx, r, "reqId", JS_NewUint32(ctx, req->id));
        JS_SetPropertyStr(ctx, r, "method", JS_NewStringLen(ctx, hm->method.buf, hm->method.len));
        JS_SetPropertyStr(ctx, r, "url", JS_NewStringLen(ctx, hm->uri.buf, hm->uri.len));
        if (hm->query.len > 0) JS_SetPropertyStr(ctx, r, "query", JS_NewStringLen(ctx, hm->query.buf, hm->query.len));
        JSValue hdrs = JS_NewObject(ctx);
        for (size_t i = 0; i < sizeof(hm->headers) / sizeof(hm->headers[0]); i++) {
            if (hm->headers[i].name.len == 0) break;
            char *k = malloc(hm->headers[i].name.len + 1);
            memcpy(k, hm->headers[i].name.buf, hm->headers[i].name.len); k[hm->headers[i].name.len] = 0;
            JS_SetPropertyStr(ctx, hdrs, k, JS_NewStringLen(ctx, hm->headers[i].value.buf, hm->headers[i].value.len));
            free(k);
        }
        JS_SetPropertyStr(ctx, r, "headers", hdrs);
        JS_SetPropertyStr(ctx, r, "body", make_u8(ctx, hm->body.buf, hm->body.len));
        net_call(srv, 1, &r);
        JS_FreeValue(ctx, r);
    } else if (ev == MG_EV_WS_MSG) {
        struct mg_ws_message *wm = (struct mg_ws_message *)ev_data;
        if (srv->kind == NK_WS_SERVER_CONN) {
            JSContext *ctx = srv->ctx;
            JSValue evObj = JS_NewObject(ctx);
            JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "ws_message"));
            JS_SetPropertyStr(ctx, evObj, "id", JS_NewUint32(ctx, srv->id));
            bool bin = (wm->flags & WEBSOCKET_OP_BINARY) != 0;
            JS_SetPropertyStr(ctx, evObj, "data", bin ? make_u8(ctx, wm->data.buf, wm->data.len) : JS_NewStringLen(ctx, wm->data.buf, wm->data.len));
            net_call(srv, 1, &evObj);
            JS_FreeValue(ctx, evObj);
        }
    } else if (ev == MG_EV_CLOSE && srv->kind == NK_WS_SERVER_CONN) {
        JSContext *ctx = srv->ctx;
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "ws_close"));
        JS_SetPropertyStr(ctx, evObj, "id", JS_NewUint32(ctx, srv->id));
        net_call(srv, 1, &evObj);
        JS_FreeValue(ctx, evObj);
        srv->done = true; c->fn_data = NULL;
    }
}

static JSValue n_http_listen(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_mgr();
    const char *url = JS_ToCString(ctx, argv[0]);
    NetObj *srv = net_alloc(ctx, NK_HTTP_SERVER, argv[3]);
    if (argc > 1 && JS_IsString(argv[1])) { const char *s = JS_ToCString(ctx, argv[1]); srv->cert_pem = strdup(s); JS_FreeCString(ctx, s); srv->tls = true; }
    if (argc > 2 && JS_IsString(argv[2])) { const char *s = JS_ToCString(ctx, argv[2]); srv->key_pem = strdup(s); JS_FreeCString(ctx, s); }
    srv->c = mg_http_listen(&g_oni_mgr, url, http_server_ev, srv);
    JS_FreeCString(ctx, url);
    if (!srv->c) { srv->done = true; return JS_NewUint32(ctx, 0); }
    return JS_NewUint32(ctx, srv->id);
}

static JSValue n_http_reply(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; int32_t status = 200;
    JS_ToUint32(ctx, &id, argv[0]); JS_ToInt32(ctx, &status, argv[1]);
    NetObj *req = net_find(id);
    if (!req || !req->c) return JS_FALSE;
    const char *hdrs = argc > 2 && JS_IsString(argv[2]) ? JS_ToCString(ctx, argv[2]) : "";
    size_t blen = 0; const uint8_t *body = NULL; const char *str_body = NULL;
    if (argc > 3 && JS_IsString(argv[3])) { str_body = JS_ToCStringLen(ctx, &blen, argv[3]); body = (const uint8_t *)str_body; }
    else if (argc > 3) body = get_bytes_arg(ctx, argv[3], &blen);
    mg_printf(req->c, "HTTP/1.1 %d OK\r\n%sContent-Length: %lu\r\n\r\n", status, hdrs ? hdrs : "", (unsigned long)blen);
    if (body && blen > 0) mg_send(req->c, body, blen);
    if (argc > 2 && JS_IsString(argv[2])) JS_FreeCString(ctx, hdrs);
    if (str_body) JS_FreeCString(ctx, str_body);
    req->done = true;
    return JS_TRUE;
}

/* ------------------------------------------------------------------ */
/* WebSocket Client                                                     */
/* ------------------------------------------------------------------ */

static void ws_client_ev(struct mg_connection *c, int ev, void *ev_data) {
    NetObj *o = (NetObj *)c->fn_data;
    if (!o || o->done) return;
    JSContext *ctx = o->ctx;
    if (ev == MG_EV_CONNECT && o->tls) {
        struct mg_tls_opts opts; memset(&opts, 0, sizeof opts);
        opts.name = mg_url_host(o->url);
        if (!o->reject_unauth) opts.skip_verification = true;
        else if (g_ca_pem && g_ca_len > 0) opts.ca = mg_str_n(g_ca_pem, g_ca_len);
        mg_tls_init(c, &opts);
    } else if (ev == MG_EV_WS_OPEN) {
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "open"));
        net_call(o, 1, &evObj); JS_FreeValue(ctx, evObj);
    } else if (ev == MG_EV_WS_MSG) {
        struct mg_ws_message *wm = (struct mg_ws_message *)ev_data;
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "message"));
        bool bin = (wm->flags & WEBSOCKET_OP_BINARY) != 0;
        JS_SetPropertyStr(ctx, evObj, "data", bin ? make_u8(ctx, wm->data.buf, wm->data.len) : JS_NewStringLen(ctx, wm->data.buf, wm->data.len));
        net_call(o, 1, &evObj); JS_FreeValue(ctx, evObj);
    } else if (ev == MG_EV_ERROR) {
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "error"));
        JS_SetPropertyStr(ctx, evObj, "message", JS_NewString(ctx, (const char *)ev_data));
        net_call(o, 1, &evObj); JS_FreeValue(ctx, evObj);
    } else if (ev == MG_EV_CLOSE) {
        o->done = true; c->fn_data = NULL;
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "close"));
        net_call(o, 1, &evObj); JS_FreeValue(ctx, evObj);
    }
}

static JSValue n_ws_connect(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_mgr();
    const char *url = JS_ToCString(ctx, argv[0]);
    bool reject = argc > 1 ? JS_ToBool(ctx, argv[1]) : true;
    NetObj *o = net_alloc(ctx, NK_WS_CLIENT, argv[2]);
    o->url = strdup(url ? url : "");
    o->tls = mg_url_is_ssl(o->url);
    o->reject_unauth = reject;
    o->c = mg_ws_connect(&g_oni_mgr, o->url, ws_client_ev, o, NULL);
    JS_FreeCString(ctx, url);
    if (!o->c) { o->done = true; return JS_NewUint32(ctx, 0); }
    return JS_NewUint32(ctx, o->id);
}

static JSValue n_ws_send(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    NetObj *o = net_find(id);
    if (!o || !o->c) return JS_FALSE;
    if (JS_IsString(argv[1])) {
        size_t len = 0; const char *s = JS_ToCStringLen(ctx, &len, argv[1]);
        mg_ws_send(o->c, s, len, WEBSOCKET_OP_TEXT);
        JS_FreeCString(ctx, s);
    } else {
        size_t len = 0; const uint8_t *b = get_bytes_arg(ctx, argv[1], &len);
        if (b) mg_ws_send(o->c, b, len, WEBSOCKET_OP_BINARY);
    }
    return JS_TRUE;
}

/* ------------------------------------------------------------------ */
/* TCP (net) & UDP (dgram) via Mongoose                                 */
/* ------------------------------------------------------------------ */

static void tcp_ev(struct mg_connection *c, int ev, void *ev_data) {
    NetObj *o = (NetObj *)c->fn_data;
    if (!o || o->done) return;
    JSContext *ctx = o->ctx;
    if (ev == MG_EV_ACCEPT) {
        NetObj *cli = net_alloc(ctx, NK_TCP_CONN, o->cb);
        cli->c = c;
        c->fn_data = cli;
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "connection"));
        JS_SetPropertyStr(ctx, evObj, "id", JS_NewUint32(ctx, cli->id));
        char addr[64]; mg_snprintf(addr, sizeof addr, "%M", mg_print_ip, &c->rem);
        JS_SetPropertyStr(ctx, evObj, "remoteAddress", JS_NewString(ctx, addr));
        JS_SetPropertyStr(ctx, evObj, "remotePort", JS_NewInt32(ctx, mg_ntohs(c->rem.port)));
        net_call(o, 1, &evObj); JS_FreeValue(ctx, evObj);
    } else if (ev == MG_EV_CONNECT) {
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "connect"));
        JS_SetPropertyStr(ctx, evObj, "id", JS_NewUint32(ctx, o->id));
        net_call(o, 1, &evObj); JS_FreeValue(ctx, evObj);
    } else if (ev == MG_EV_READ) {
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "data"));
        JS_SetPropertyStr(ctx, evObj, "id", JS_NewUint32(ctx, o->id));
        JS_SetPropertyStr(ctx, evObj, "data", make_u8(ctx, c->recv.buf, c->recv.len));
        mg_iobuf_del(&c->recv, 0, c->recv.len);
        net_call(o, 1, &evObj); JS_FreeValue(ctx, evObj);
    } else if (ev == MG_EV_ERROR) {
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "error"));
        JS_SetPropertyStr(ctx, evObj, "id", JS_NewUint32(ctx, o->id));
        JS_SetPropertyStr(ctx, evObj, "message", JS_NewString(ctx, (const char *)ev_data));
        net_call(o, 1, &evObj); JS_FreeValue(ctx, evObj);
    } else if (ev == MG_EV_CLOSE) {
        o->done = true; c->fn_data = NULL;
        JSValue evObj = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, evObj, "type", JS_NewString(ctx, "close"));
        JS_SetPropertyStr(ctx, evObj, "id", JS_NewUint32(ctx, o->id));
        net_call(o, 1, &evObj); JS_FreeValue(ctx, evObj);
    }
}

static JSValue n_tcp_listen(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_mgr();
    const char *url = JS_ToCString(ctx, argv[0]);
    NetObj *o = net_alloc(ctx, NK_TCP_SERVER, argv[1]);
    o->c = mg_listen(&g_oni_mgr, url, tcp_ev, o);
    JS_FreeCString(ctx, url);
    if (!o->c) { o->done = true; return JS_NewUint32(ctx, 0); }
    return JS_NewUint32(ctx, o->id);
}
static JSValue n_tcp_connect(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_mgr();
    const char *url = JS_ToCString(ctx, argv[0]);
    NetObj *o = net_alloc(ctx, NK_TCP_CONN, argv[1]);
    o->c = mg_connect(&g_oni_mgr, url, tcp_ev, o);
    JS_FreeCString(ctx, url);
    if (!o->c) { o->done = true; return JS_NewUint32(ctx, 0); }
    return JS_NewUint32(ctx, o->id);
}
static JSValue n_net_send(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    NetObj *o = net_find(id);
    if (!o || !o->c) return JS_FALSE;
    if (JS_IsString(argv[1])) {
        size_t len = 0; const char *s = JS_ToCStringLen(ctx, &len, argv[1]);
        mg_send(o->c, s, len); JS_FreeCString(ctx, s);
    } else {
        size_t len = 0; const uint8_t *b = get_bytes_arg(ctx, argv[1], &len);
        if (b) mg_send(o->c, b, len);
    }
    return JS_TRUE;
}
static JSValue n_net_close(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    NetObj *o = net_find(id);
    if (!o) return JS_FALSE;
    o->done = true;
    if (o->c) { o->c->is_draining = 1; o->c->fn_data = NULL; o->c = NULL; }
    return JS_TRUE;
}
static JSValue n_net_port(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    NetObj *o = net_find(id);
    if (!o || !o->c) return JS_NewInt32(ctx, 0);
    return JS_NewInt32(ctx, mg_ntohs(o->c->loc.port));
}

/* UDP (dgram) via non-blocking OS sockets integrated with poll */
typedef struct UdpSock {
    uint32_t id;
    int fd;
    JSContext *ctx;
    JSValue cb;
    bool closed;
    struct UdpSock *next;
} UdpSock;

static UdpSock *g_udps = NULL;

static void set_nonblock(int fd) {
#ifdef _WIN32
    u_long nb = 1; ioctlsocket((SOCKET)fd, FIONBIO, &nb);
#else
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
#endif
}

static JSValue n_udp_bind(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_mgr();
    const char *host = JS_ToCString(ctx, argv[0]);
    int32_t port = 0; JS_ToInt32(ctx, &port, argv[1]);
    bool v6 = argc > 2 && JS_ToBool(ctx, argv[2]);
    int af = v6 ? AF_INET6 : AF_INET;
    int fd = (int)socket(af, SOCK_DGRAM, IPPROTO_UDP);
    JS_FreeCString(ctx, host);
    if (fd < 0) return JS_NewUint32(ctx, 0);
    int yes = 1; setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&yes, sizeof yes);
    set_nonblock(fd);
    struct sockaddr_storage ss; memset(&ss, 0, sizeof ss);
    socklen_t slen = 0;
    if (!v6) {
        struct sockaddr_in *s4 = (struct sockaddr_in *)&ss;
        s4->sin_family = AF_INET; s4->sin_port = htons((uint16_t)port);
        inet_pton(AF_INET, host && *host ? host : "0.0.0.0", &s4->sin_addr);
        slen = sizeof *s4;
    } else {
        struct sockaddr_in6 *s6 = (struct sockaddr_in6 *)&ss;
        s6->sin6_family = AF_INET6; s6->sin6_port = htons((uint16_t)port);
        inet_pton(AF_INET6, host && *host ? host : "::", &s6->sin6_addr);
        slen = sizeof *s6;
    }
    if (bind(fd, (struct sockaddr *)&ss, slen) != 0) {
#ifdef _WIN32
        closesocket((SOCKET)fd);
#else
        close(fd);
#endif
        return JS_NewUint32(ctx, 0);
    }
    UdpSock *u = calloc(1, sizeof *u);
    u->id = g_next_net_id++; u->fd = fd; u->ctx = ctx;
    u->cb = JS_DupValue(ctx, argv[3]);
    u->next = g_udps; g_udps = u;
    return JS_NewUint32(ctx, u->id);
}

static UdpSock *find_udp(uint32_t id) {
    for (UdpSock *u = g_udps; u; u = u->next) if (u->id == id && !u->closed) return u;
    return NULL;
}

static JSValue n_udp_send(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    UdpSock *u = find_udp(id); if (!u) return JS_NewInt32(ctx, -1);
    size_t len = 0; const uint8_t *b = NULL; const char *sb = NULL;
    if (JS_IsString(argv[1])) { sb = JS_ToCStringLen(ctx, &len, argv[1]); b = (const uint8_t *)sb; }
    else b = get_bytes_arg(ctx, argv[1], &len);
    int32_t port = 0; JS_ToInt32(ctx, &port, argv[2]);
    const char *host = JS_ToCString(ctx, argv[3]);
    struct sockaddr_in s4; memset(&s4, 0, sizeof s4);
    s4.sin_family = AF_INET; s4.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, host ? host : "127.0.0.1", &s4.sin_addr);
    int sent = (int)sendto((SOCKET)u->fd, (const char *)b, (int)len, 0, (struct sockaddr *)&s4, sizeof s4);
    JS_FreeCString(ctx, host); if (sb) JS_FreeCString(ctx, sb);
    return JS_NewInt32(ctx, sent);
}

static JSValue n_udp_port(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    UdpSock *u = find_udp(id); if (!u) return JS_NewInt32(ctx, 0);
    struct sockaddr_in s4; socklen_t sl = sizeof s4;
    if (getsockname((SOCKET)u->fd, (struct sockaddr *)&s4, &sl) == 0) return JS_NewInt32(ctx, ntohs(s4.sin_port));
    return JS_NewInt32(ctx, 0);
}

static JSValue n_udp_bcast(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    UdpSock *u = find_udp(id); if (!u) return JS_FALSE;
    int yes = JS_ToBool(ctx, argv[1]) ? 1 : 0;
    return JS_NewBool(ctx, setsockopt((SOCKET)u->fd, SOL_SOCKET, SO_BROADCAST, (const char *)&yes, sizeof yes) == 0);
}

static JSValue n_udp_close(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    uint32_t id = 0; JS_ToUint32(ctx, &id, argv[0]);
    UdpSock *u = find_udp(id); if (!u) return JS_FALSE;
    u->closed = true;
#ifdef _WIN32
    closesocket((SOCKET)u->fd);
#else
    close(u->fd);
#endif
    return JS_TRUE;
}

/* ------------------------------------------------------------------ */
/* DNS & Network Interfaces & Raw Sockets                               */
/* ------------------------------------------------------------------ */

static JSValue n_dns_lookup(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_mgr();
    const char *host = JS_ToCString(ctx, argv[0]);
    int32_t fam = 0; if (argc > 1) JS_ToInt32(ctx, &fam, argv[1]);
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = fam == 4 ? AF_INET : fam == 6 ? AF_INET6 : AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    int rc = getaddrinfo(host, NULL, &hints, &res);
    JS_FreeCString(ctx, host);
    if (rc != 0 || !res) return JS_NULL;
    JSValue arr = JS_NewArray(ctx); uint32_t idx = 0;
    for (struct addrinfo *p = res; p; p = p->ai_next) {
        char buf[INET6_ADDRSTRLEN] = {0};
        int f = p->ai_family == AF_INET6 ? 6 : 4;
        if (p->ai_family == AF_INET) inet_ntop(AF_INET, &((struct sockaddr_in *)p->ai_addr)->sin_addr, buf, sizeof buf);
        else if (p->ai_family == AF_INET6) inet_ntop(AF_INET6, &((struct sockaddr_in6 *)p->ai_addr)->sin6_addr, buf, sizeof buf);
        else continue;
        JSValue o = JS_NewObject(ctx);
        JS_SetPropertyStr(ctx, o, "address", JS_NewString(ctx, buf));
        JS_SetPropertyStr(ctx, o, "family", JS_NewInt32(ctx, f));
        JS_SetPropertyUint32(ctx, arr, idx++, o);
    }
    freeaddrinfo(res);
    return arr;
}

static JSValue n_get_interfaces(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_mgr();
    JSValue out = JS_NewObject(ctx);
#ifdef _WIN32
    ULONG sz = 16384;
    IP_ADAPTER_ADDRESSES *addrs = malloc(sz);
    if (GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, NULL, addrs, &sz) == ERROR_BUFFER_OVERFLOW) {
        addrs = realloc(addrs, sz);
    }
    if (GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_INCLUDE_PREFIX, NULL, addrs, &sz) == NO_ERROR) {
        for (IP_ADAPTER_ADDRESSES *a = addrs; a; a = a->Next) {
            char name[256] = {0};
            WideCharToMultiByte(CP_UTF8, 0, a->FriendlyName, -1, name, sizeof name, NULL, NULL);
            char mac[32] = "00:00:00:00:00:00";
            if (a->PhysicalAddressLength == 6) {
                snprintf(mac, sizeof mac, "%02x:%02x:%02x:%02x:%02x:%02x",
                         a->PhysicalAddress[0], a->PhysicalAddress[1], a->PhysicalAddress[2],
                         a->PhysicalAddress[3], a->PhysicalAddress[4], a->PhysicalAddress[5]);
            }
            JSValue arr = JS_NewArray(ctx); uint32_t idx = 0;
            for (IP_ADAPTER_UNICAST_ADDRESS *u = a->FirstUnicastAddress; u; u = u->Next) {
                char ip[INET6_ADDRSTRLEN] = {0};
                int fam = u->Address.lpSockaddr->sa_family;
                if (fam == AF_INET) inet_ntop(AF_INET, &((struct sockaddr_in *)u->Address.lpSockaddr)->sin_addr, ip, sizeof ip);
                else if (fam == AF_INET6) inet_ntop(AF_INET6, &((struct sockaddr_in6 *)u->Address.lpSockaddr)->sin6_addr, ip, sizeof ip);
                else continue;
                JSValue e = JS_NewObject(ctx);
                JS_SetPropertyStr(ctx, e, "address", JS_NewString(ctx, ip));
                JS_SetPropertyStr(ctx, e, "family", JS_NewString(ctx, fam == AF_INET6 ? "IPv6" : "IPv4"));
                JS_SetPropertyStr(ctx, e, "mac", JS_NewString(ctx, mac));
                JS_SetPropertyStr(ctx, e, "internal", JS_NewBool(ctx, a->IfType == IF_TYPE_SOFTWARE_LOOPBACK));
                JS_SetPropertyUint32(ctx, arr, idx++, e);
            }
            JS_SetPropertyStr(ctx, out, name, arr);
        }
    }
    free(addrs);
#endif
    return out;
}

/* Raw POSIX/Winsock2 socket functions */
static JSValue n_sock_create(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    ensure_mgr();
    int32_t af = AF_INET, tp = SOCK_STREAM, pr = 0;
    if (argc > 0) JS_ToInt32(ctx, &af, argv[0]);
    if (argc > 1) JS_ToInt32(ctx, &tp, argv[1]);
    if (argc > 2) JS_ToInt32(ctx, &pr, argv[2]);
    return JS_NewInt64(ctx, (int64_t)socket(af, tp, pr));
}
static JSValue n_sock_bind(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; int32_t port = 0; JS_ToInt64(ctx, &fd, argv[0]); JS_ToInt32(ctx, &port, argv[2]);
    const char *host = JS_ToCString(ctx, argv[1]);
    struct sockaddr_in s4; memset(&s4, 0, sizeof s4);
    s4.sin_family = AF_INET; s4.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, host && *host ? host : "0.0.0.0", &s4.sin_addr);
    JS_FreeCString(ctx, host);
    return JS_NewInt32(ctx, bind((SOCKET)fd, (struct sockaddr *)&s4, sizeof s4));
}
static JSValue n_sock_listen(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; int32_t bl = 16; JS_ToInt64(ctx, &fd, argv[0]); if (argc > 1) JS_ToInt32(ctx, &bl, argv[1]);
    return JS_NewInt32(ctx, listen((SOCKET)fd, bl));
}
static JSValue n_sock_accept(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; JS_ToInt64(ctx, &fd, argv[0]);
    struct sockaddr_in s4; socklen_t sl = sizeof s4;
    SOCKET c = accept((SOCKET)fd, (struct sockaddr *)&s4, &sl);
    if (c == INVALID_SOCKET) return JS_NewInt64(ctx, -1);
    return JS_NewInt64(ctx, (int64_t)c);
}
static JSValue n_sock_connect(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; int32_t port = 0; JS_ToInt64(ctx, &fd, argv[0]); JS_ToInt32(ctx, &port, argv[2]);
    const char *host = JS_ToCString(ctx, argv[1]);
    struct sockaddr_in s4; memset(&s4, 0, sizeof s4);
    s4.sin_family = AF_INET; s4.sin_port = htons((uint16_t)port);
    inet_pton(AF_INET, host ? host : "127.0.0.1", &s4.sin_addr);
    JS_FreeCString(ctx, host);
    return JS_NewInt32(ctx, connect((SOCKET)fd, (struct sockaddr *)&s4, sizeof s4));
}
static JSValue n_sock_send(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; JS_ToInt64(ctx, &fd, argv[0]);
    size_t len = 0; const uint8_t *b = NULL; const char *sb = NULL;
    if (JS_IsString(argv[1])) { sb = JS_ToCStringLen(ctx, &len, argv[1]); b = (const uint8_t *)sb; }
    else b = get_bytes_arg(ctx, argv[1], &len);
    int r = (int)send((SOCKET)fd, (const char *)b, (int)len, 0);
    if (sb) JS_FreeCString(ctx, sb);
    return JS_NewInt32(ctx, r);
}
static JSValue n_sock_recv(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; int32_t max = 4096; JS_ToInt64(ctx, &fd, argv[0]); if (argc > 1) JS_ToInt32(ctx, &max, argv[1]);
    uint8_t *buf = malloc((size_t)max);
    int r = (int)recv((SOCKET)fd, (char *)buf, max, 0);
    if (r <= 0) { free(buf); return r == 0 ? make_u8(ctx, "", 0) : JS_NULL; }
    JSValue v = make_u8(ctx, buf, (size_t)r); free(buf); return v;
}
static JSValue n_sock_close(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; JS_ToInt64(ctx, &fd, argv[0]);
#ifdef _WIN32
    return JS_NewInt32(ctx, closesocket((SOCKET)fd));
#else
    return JS_NewInt32(ctx, close((int)fd));
#endif
}
static JSValue n_sock_reuse(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; JS_ToInt64(ctx, &fd, argv[0]);
    int yes = argc < 2 || JS_ToBool(ctx, argv[1]) ? 1 : 0;
    return JS_NewInt32(ctx, setsockopt((SOCKET)fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&yes, sizeof yes));
}
static JSValue n_sock_nb(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; JS_ToInt64(ctx, &fd, argv[0]); set_nonblock((int)fd); return JS_TRUE;
}
static JSValue n_sock_port(JSContext *ctx, JSValueConst t, int argc, JSValueConst *argv) {
    int64_t fd = -1; JS_ToInt64(ctx, &fd, argv[0]);
    struct sockaddr_in s4; socklen_t sl = sizeof s4;
    if (getsockname((SOCKET)fd, (struct sockaddr *)&s4, &sl) == 0) return JS_NewInt32(ctx, ntohs(s4.sin_port));
    return JS_NewInt32(ctx, 0);
}

/* ------------------------------------------------------------------ */
/* Event Loop Integration                                               */
/* ------------------------------------------------------------------ */

bool js_net_has_active(void) {
    for (NetObj *o = g_objs; o; o = o->next) if (!o->done) return true;
    for (UdpSock *u = g_udps; u; u = u->next) if (!u->closed) return true;
    return false;
}

void js_net_poll(int timeout_ms) {
    if (g_mgr_inited) mg_mgr_poll(&g_oni_mgr, timeout_ms);
    for (UdpSock *u = g_udps; u; u = u->next) {
        if (u->closed) continue;
        char buf[65536];
        struct sockaddr_in src; socklen_t sl = sizeof src;
        int n = (int)recvfrom((SOCKET)u->fd, buf, sizeof buf, 0, (struct sockaddr *)&src, &sl);
        if (n > 0) {
            char ip[INET_ADDRSTRLEN] = {0};
            inet_ntop(AF_INET, &src.sin_addr, ip, sizeof ip);
            JSValue args[3] = {
                make_u8(u->ctx, buf, (size_t)n),
                JS_NewString(u->ctx, ip),
                JS_NewInt32(u->ctx, ntohs(src.sin_port))
            };
            JSValue r = JS_Call(u->ctx, u->cb, JS_UNDEFINED, 3, args);
            if (JS_IsException(r)) oni_report_exception(u->ctx); else JS_FreeValue(u->ctx, r);
            JS_FreeValue(u->ctx, args[0]); JS_FreeValue(u->ctx, args[1]); JS_FreeValue(u->ctx, args[2]);
        }
    }
    /* Reap finished NetObj nodes */
    NetObj **pp = &g_objs;
    while (*pp) {
        NetObj *o = *pp;
        if (o->done && (!o->c || o->c->fn_data == NULL)) {
            *pp = o->next;
            net_free_obj(o);
        } else {
            pp = &o->next;
        }
    }
}

static const JSCFunctionListEntry net_funcs[] = {
    JS_CFUNC_DEF("httpRequest", 6, n_http_req),
    JS_CFUNC_DEF("httpListen", 4, n_http_listen),
    JS_CFUNC_DEF("httpReply", 4, n_http_reply),
    JS_CFUNC_DEF("wsConnect", 3, n_ws_connect),
    JS_CFUNC_DEF("wsSend", 2, n_ws_send),
    JS_CFUNC_DEF("tcpListen", 2, n_tcp_listen),
    JS_CFUNC_DEF("tcpConnect", 2, n_tcp_connect),
    JS_CFUNC_DEF("netSend", 2, n_net_send),
    JS_CFUNC_DEF("netClose", 1, n_net_close),
    JS_CFUNC_DEF("netPort", 1, n_net_port),
    JS_CFUNC_DEF("udpBind", 4, n_udp_bind),
    JS_CFUNC_DEF("udpSend", 4, n_udp_send),
    JS_CFUNC_DEF("udpPort", 1, n_udp_port),
    JS_CFUNC_DEF("udpSetBroadcast", 2, n_udp_bcast),
    JS_CFUNC_DEF("udpClose", 1, n_udp_close),
    JS_CFUNC_DEF("dnsLookup", 2, n_dns_lookup),
    JS_CFUNC_DEF("getInterfaces", 0, n_get_interfaces),
    JS_CFUNC_DEF("sockCreate", 3, n_sock_create),
    JS_CFUNC_DEF("sockBind", 3, n_sock_bind),
    JS_CFUNC_DEF("sockListen", 2, n_sock_listen),
    JS_CFUNC_DEF("sockAccept", 1, n_sock_accept),
    JS_CFUNC_DEF("sockConnect", 3, n_sock_connect),
    JS_CFUNC_DEF("sockSend", 2, n_sock_send),
    JS_CFUNC_DEF("sockRecv", 2, n_sock_recv),
    JS_CFUNC_DEF("sockClose", 1, n_sock_close),
    JS_CFUNC_DEF("sockSetReuseAddr", 2, n_sock_reuse),
    JS_CFUNC_DEF("sockSetNonBlocking", 1, n_sock_nb),
    JS_CFUNC_DEF("sockPort", 1, n_sock_port),
    JS_PROP_INT32_DEF("AF_INET", AF_INET, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("AF_INET6", AF_INET6, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SOCK_STREAM", SOCK_STREAM, JS_PROP_C_W_E),
    JS_PROP_INT32_DEF("SOCK_DGRAM", SOCK_DGRAM, JS_PROP_C_W_E),
};

void js_net_init(JSContext *ctx, JSValue global) {
    JSValue o = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(ctx, o, net_funcs, sizeof net_funcs / sizeof net_funcs[0]);
    JS_SetPropertyStr(ctx, global, "__oniNet", o);
}

void js_net_shutdown(JSContext *ctx) {
    (void)ctx;
    if (g_mgr_inited) { mg_mgr_free(&g_oni_mgr); g_mgr_inited = false; }
    NetObj *o = g_objs;
    while (o) { NetObj *nx = o->next; net_free_obj(o); o = nx; }
    g_objs = NULL;
    UdpSock *u = g_udps;
    while (u) {
        UdpSock *nx = u->next;
        if (!u->closed) {
#ifdef _WIN32
            closesocket((SOCKET)u->fd);
#else
            close(u->fd);
#endif
        }
        JS_FreeValue(u->ctx, u->cb);
        free(u); u = nx;
    }
    g_udps = NULL;
    g_ca_pem = NULL; g_ca_len = 0;
}
