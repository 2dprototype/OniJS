#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <GL/gl.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "oni_plugin.h"

/* ---- WGL / OpenGL 1.2 - 3.3+ types & constants ---- */
#ifndef APIENTRY
#define APIENTRY WINAPI
#endif
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;
typedef char GLchar;

#define WGL_CONTEXT_MAJOR_VERSION_ARB    0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB    0x2092
#define WGL_CONTEXT_FLAGS_ARB            0x2094
#define WGL_CONTEXT_PROFILE_MASK_ARB     0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001

#define GL_FRAGMENT_SHADER               0x8B30
#define GL_VERTEX_SHADER                 0x8B31
#define GL_GEOMETRY_SHADER               0x8DD9
#define GL_COMPILE_STATUS                0x8B81
#define GL_LINK_STATUS                   0x8B82
#define GL_VALIDATE_STATUS               0x8B83
#define GL_INFO_LOG_LENGTH               0x8B84

#define GL_ARRAY_BUFFER                  0x8892
#define GL_ELEMENT_ARRAY_BUFFER          0x8893
#define GL_UNIFORM_BUFFER                0x8A11
#define GL_STREAM_DRAW                   0x88E0
#define GL_STATIC_DRAW                   0x88E4
#define GL_DYNAMIC_DRAW                  0x88E8

#define GL_TEXTURE0                      0x84C0
#define GL_CLAMP_TO_EDGE                 0x812F
#define GL_MIRRORED_REPEAT               0x8370
#define GL_RG                            0x8227
#define GL_R8                            0x8229
#define GL_RG8                           0x822B
#define GL_RGB8                          0x8051
#define GL_RGBA8                         0x8058
#define GL_RGBA16F                       0x881A
#define GL_RGBA32F                       0x8814
#define GL_DEPTH_COMPONENT24             0x81A6
#define GL_DEPTH24_STENCIL8              0x88F0
#define GL_DEPTH_STENCIL                 0x84F9
#define GL_UNSIGNED_INT_24_8             0x84FA
#define GL_TEXTURE_CUBE_MAP              0x8513
#define GL_TEXTURE_CUBE_MAP_POSITIVE_X   0x8515
#define GL_TEXTURE_MAX_ANISOTROPY_EXT    0x84FE

#define GL_FRAMEBUFFER                   0x8D40
#define GL_READ_FRAMEBUFFER              0x8CA8
#define GL_DRAW_FRAMEBUFFER              0x8CA9
#define GL_RENDERBUFFER                  0x8D41
#define GL_COLOR_ATTACHMENT0             0x8CE0
#define GL_COLOR_ATTACHMENT1             0x8CE1
#define GL_DEPTH_ATTACHMENT              0x8D00
#define GL_STENCIL_ATTACHMENT            0x8D20
#define GL_DEPTH_STENCIL_ATTACHMENT      0x821A
#define GL_FRAMEBUFFER_COMPLETE          0x8CD5

#define GL_FUNC_ADD                      0x8006
#define GL_FUNC_SUBTRACT                 0x800A
#define GL_FUNC_REVERSE_SUBTRACT         0x800B
#define GL_MIN                           0x8007
#define GL_MAX                           0x8008
#define GL_MULTISAMPLE                   0x809D
#define GL_PROGRAM_POINT_SIZE            0x8642
#define GL_TEXTURE_WRAP_R                0x8072
#define GL_SHADING_LANGUAGE_VERSION      0x8B8C

/* ---- GL & WGL Function Pointers ---- */
typedef HGLRC (WINAPI *PFNWGLCREATECONTEXTATTRIBSARBPROC)(HDC, HGLRC, const int *);
typedef BOOL  (WINAPI *PFNWGLSWAPINTERVALEXTPROC)(int);

typedef void   (APIENTRY *PFNGLACTIVETEXTUREPROC)(GLenum);
typedef GLuint (APIENTRY *PFNGLCREATESHADERPROC)(GLenum);
typedef void   (APIENTRY *PFNGLSHADERSOURCEPROC)(GLuint, GLsizei, const GLchar *const*, const GLint *);
typedef void   (APIENTRY *PFNGLCOMPILESHADERPROC)(GLuint);
typedef void   (APIENTRY *PFNGLGETSHADERIVPROC)(GLuint, GLenum, GLint *);
typedef void   (APIENTRY *PFNGLGETSHADERINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef void   (APIENTRY *PFNGLDELETESHADERPROC)(GLuint);
typedef GLuint (APIENTRY *PFNGLCREATEPROGRAMPROC)(void);
typedef void   (APIENTRY *PFNGLATTACHSHADERPROC)(GLuint, GLuint);
typedef void   (APIENTRY *PFNGLLINKPROGRAMPROC)(GLuint);
typedef void   (APIENTRY *PFNGLGETPROGRAMIVPROC)(GLuint, GLenum, GLint *);
typedef void   (APIENTRY *PFNGLGETPROGRAMINFOLOGPROC)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef void   (APIENTRY *PFNGLUSEPROGRAMPROC)(GLuint);
typedef void   (APIENTRY *PFNGLDELETEPROGRAMPROC)(GLuint);
typedef GLint  (APIENTRY *PFNGLGETUNIFORMLOCATIONPROC)(GLuint, const GLchar *);
typedef void   (APIENTRY *PFNGLUNIFORM1IPROC)(GLint, GLint);
typedef void   (APIENTRY *PFNGLUNIFORM1FPROC)(GLint, GLfloat);
typedef void   (APIENTRY *PFNGLUNIFORM2FPROC)(GLint, GLfloat, GLfloat);
typedef void   (APIENTRY *PFNGLUNIFORM3FPROC)(GLint, GLfloat, GLfloat, GLfloat);
typedef void   (APIENTRY *PFNGLUNIFORM4FPROC)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
typedef void   (APIENTRY *PFNGLUNIFORMMATRIX3FVPROC)(GLint, GLsizei, GLboolean, const GLfloat *);
typedef void   (APIENTRY *PFNGLUNIFORMMATRIX4FVPROC)(GLint, GLsizei, GLboolean, const GLfloat *);
typedef GLint  (APIENTRY *PFNGLGETATTRIBLOCATIONPROC)(GLuint, const GLchar *);
typedef void   (APIENTRY *PFNGLBINDATTRIBLOCATIONPROC)(GLuint, GLuint, const GLchar *);
typedef void   (APIENTRY *PFNGLGENVERTEXARRAYSPROC)(GLsizei, GLuint *);
typedef void   (APIENTRY *PFNGLBINDVERTEXARRAYPROC)(GLuint);
typedef void   (APIENTRY *PFNGLDELETEVERTEXARRAYSPROC)(GLsizei, const GLuint *);
typedef void   (APIENTRY *PFNGLGENBUFFERSPROC)(GLsizei, GLuint *);
typedef void   (APIENTRY *PFNGLBINDBUFFERPROC)(GLenum, GLuint);
typedef void   (APIENTRY *PFNGLBUFFERDATAPROC)(GLenum, GLsizeiptr, const void *, GLenum);
typedef void   (APIENTRY *PFNGLBUFFERSUBDATAPROC)(GLenum, GLintptr, GLsizeiptr, const void *);
typedef void   (APIENTRY *PFNGLDELETEBUFFERSPROC)(GLsizei, const GLuint *);
typedef void   (APIENTRY *PFNGLENABLEVERTEXATTRIBARRAYPROC)(GLuint);
typedef void   (APIENTRY *PFNGLDISABLEVERTEXATTRIBARRAYPROC)(GLuint);
typedef void   (APIENTRY *PFNGLVERTEXATTRIBPOINTERPROC)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *);
typedef void   (APIENTRY *PFNGLVERTEXATTRIBIPOINTERPROC)(GLuint, GLint, GLenum, GLsizei, const void *);
typedef void   (APIENTRY *PFNGLVERTEXATTRIBDIVISORPROC)(GLuint, GLuint);
typedef void   (APIENTRY *PFNGLDRAWARRAYSINSTANCEDPROC)(GLenum, GLint, GLsizei, GLsizei);
typedef void   (APIENTRY *PFNGLDRAWELEMENTSINSTANCEDPROC)(GLenum, GLsizei, GLenum, const void *, GLsizei);
typedef void   (APIENTRY *PFNGLGENERATEMIPMAPPROC)(GLenum);
typedef void   (APIENTRY *PFNGLGENFRAMEBUFFERSPROC)(GLsizei, GLuint *);
typedef void   (APIENTRY *PFNGLBINDFRAMEBUFFERPROC)(GLenum, GLuint);
typedef void   (APIENTRY *PFNGLFRAMEBUFFERTEXTURE2DPROC)(GLenum, GLenum, GLenum, GLuint, GLint);
typedef void   (APIENTRY *PFNGLFRAMEBUFFERRENDERBUFFERPROC)(GLenum, GLenum, GLenum, GLuint);
typedef GLenum (APIENTRY *PFNGLCHECKFRAMEBUFFERSTATUSPROC)(GLenum);
typedef void   (APIENTRY *PFNGLDELETEFRAMEBUFFERSPROC)(GLsizei, const GLuint *);
typedef void   (APIENTRY *PFNGLGENRENDERBUFFERSPROC)(GLsizei, GLuint *);
typedef void   (APIENTRY *PFNGLBINDRENDERBUFFERPROC)(GLenum, GLuint);
typedef void   (APIENTRY *PFNGLRENDERBUFFERSTORAGEPROC)(GLenum, GLenum, GLsizei, GLsizei);
typedef void   (APIENTRY *PFNGLDELETERENDERBUFFERSPROC)(GLsizei, const GLuint *);
typedef void   (APIENTRY *PFNGLBLENDFUNCSEPARATEPROC)(GLenum, GLenum, GLenum, GLenum);
typedef void   (APIENTRY *PFNGLBLENDEQUATIONPROC)(GLenum);
typedef void   (APIENTRY *PFNGLBLITFRAMEBUFFERPROC)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);

static PFNWGLCREATECONTEXTATTRIBSARBPROC p_wglCreateContextAttribsARB;
static PFNWGLSWAPINTERVALEXTPROC         p_wglSwapIntervalEXT;

static PFNGLACTIVETEXTUREPROC            p_glActiveTexture;
static PFNGLCREATESHADERPROC             p_glCreateShader;
static PFNGLSHADERSOURCEPROC             p_glShaderSource;
static PFNGLCOMPILESHADERPROC            p_glCompileShader;
static PFNGLGETSHADERIVPROC              p_glGetShaderiv;
static PFNGLGETSHADERINFOLOGPROC         p_glGetShaderInfoLog;
static PFNGLDELETESHADERPROC             p_glDeleteShader;
static PFNGLCREATEPROGRAMPROC            p_glCreateProgram;
static PFNGLATTACHSHADERPROC             p_glAttachShader;
static PFNGLLINKPROGRAMPROC              p_glLinkProgram;
static PFNGLGETPROGRAMIVPROC             p_glGetProgramiv;
static PFNGLGETPROGRAMINFOLOGPROC        p_glGetProgramInfoLog;
static PFNGLUSEPROGRAMPROC               p_glUseProgram;
static PFNGLDELETEPROGRAMPROC            p_glDeleteProgram;
static PFNGLGETUNIFORMLOCATIONPROC       p_glGetUniformLocation;
static PFNGLUNIFORM1IPROC                p_glUniform1i;
static PFNGLUNIFORM1FPROC                p_glUniform1f;
static PFNGLUNIFORM2FPROC                p_glUniform2f;
static PFNGLUNIFORM3FPROC                p_glUniform3f;
static PFNGLUNIFORM4FPROC                p_glUniform4f;
static PFNGLUNIFORMMATRIX3FVPROC         p_glUniformMatrix3fv;
static PFNGLUNIFORMMATRIX4FVPROC         p_glUniformMatrix4fv;
static PFNGLGETATTRIBLOCATIONPROC        p_glGetAttribLocation;
static PFNGLBINDATTRIBLOCATIONPROC       p_glBindAttribLocation;
static PFNGLGENVERTEXARRAYSPROC          p_glGenVertexArrays;
static PFNGLBINDVERTEXARRAYPROC          p_glBindVertexArray;
static PFNGLDELETEVERTEXARRAYSPROC       p_glDeleteVertexArrays;
static PFNGLGENBUFFERSPROC               p_glGenBuffers;
static PFNGLBINDBUFFERPROC               p_glBindBuffer;
static PFNGLBUFFERDATAPROC               p_glBufferData;
static PFNGLBUFFERSUBDATAPROC            p_glBufferSubData;
static PFNGLDELETEBUFFERSPROC            p_glDeleteBuffers;
static PFNGLENABLEVERTEXATTRIBARRAYPROC  p_glEnableVertexAttribArray;
static PFNGLDISABLEVERTEXATTRIBARRAYPROC p_glDisableVertexAttribArray;
static PFNGLVERTEXATTRIBPOINTERPROC      p_glVertexAttribPointer;
static PFNGLVERTEXATTRIBIPOINTERPROC     p_glVertexAttribIPointer;
static PFNGLVERTEXATTRIBDIVISORPROC      p_glVertexAttribDivisor;
static PFNGLDRAWARRAYSINSTANCEDPROC      p_glDrawArraysInstanced;
static PFNGLDRAWELEMENTSINSTANCEDPROC    p_glDrawElementsInstanced;
static PFNGLGENERATEMIPMAPPROC           p_glGenerateMipmap;
static PFNGLGENFRAMEBUFFERSPROC          p_glGenFramebuffers;
static PFNGLBINDFRAMEBUFFERPROC          p_glBindFramebuffer;
static PFNGLFRAMEBUFFERTEXTURE2DPROC     p_glFramebufferTexture2D;
static PFNGLFRAMEBUFFERRENDERBUFFERPROC  p_glFramebufferRenderbuffer;
static PFNGLCHECKFRAMEBUFFERSTATUSPROC   p_glCheckFramebufferStatus;
static PFNGLDELETEFRAMEBUFFERSPROC       p_glDeleteFramebuffers;
static PFNGLGENRENDERBUFFERSPROC         p_glGenRenderbuffers;
static PFNGLBINDRENDERBUFFERPROC         p_glBindRenderbuffer;
static PFNGLRENDERBUFFERSTORAGEPROC      p_glRenderbufferStorage;
static PFNGLDELETERENDERBUFFERSPROC      p_glDeleteRenderbuffers;
static PFNGLBLENDFUNCSEPARATEPROC        p_glBlendFuncSeparate;
static PFNGLBLENDEQUATIONPROC            p_glBlendEquation;
static PFNGLBLITFRAMEBUFFERPROC          p_glBlitFramebuffer;

static bool g_procs_loaded = false;
static bool g_class_registered = false;
static const OniPluginAPI *g_api = NULL;

static void *load_gl_proc(const char *name) {
    void *p = (void *)wglGetProcAddress(name);
    if (!p || p == (void *)0x1 || p == (void *)0x2 || p == (void *)0x3 || p == (void *)-1) {
        HMODULE mod = GetModuleHandleA("opengl32.dll");
        if (mod) p = (void *)GetProcAddress(mod, name);
    }
    return p;
}

static void load_all_procs(void) {
    if (g_procs_loaded) return;
    p_wglCreateContextAttribsARB = (PFNWGLCREATECONTEXTATTRIBSARBPROC)load_gl_proc("wglCreateContextAttribsARB");
    p_wglSwapIntervalEXT         = (PFNWGLSWAPINTERVALEXTPROC)load_gl_proc("wglSwapIntervalEXT");

    p_glActiveTexture            = (PFNGLACTIVETEXTUREPROC)load_gl_proc("glActiveTexture");
    p_glCreateShader             = (PFNGLCREATESHADERPROC)load_gl_proc("glCreateShader");
    p_glShaderSource             = (PFNGLSHADERSOURCEPROC)load_gl_proc("glShaderSource");
    p_glCompileShader            = (PFNGLCOMPILESHADERPROC)load_gl_proc("glCompileShader");
    p_glGetShaderiv              = (PFNGLGETSHADERIVPROC)load_gl_proc("glGetShaderiv");
    p_glGetShaderInfoLog         = (PFNGLGETSHADERINFOLOGPROC)load_gl_proc("glGetShaderInfoLog");
    p_glDeleteShader             = (PFNGLDELETESHADERPROC)load_gl_proc("glDeleteShader");
    p_glCreateProgram            = (PFNGLCREATEPROGRAMPROC)load_gl_proc("glCreateProgram");
    p_glAttachShader             = (PFNGLATTACHSHADERPROC)load_gl_proc("glAttachShader");
    p_glLinkProgram              = (PFNGLLINKPROGRAMPROC)load_gl_proc("glLinkProgram");
    p_glGetProgramiv             = (PFNGLGETPROGRAMIVPROC)load_gl_proc("glGetProgramiv");
    p_glGetProgramInfoLog        = (PFNGLGETPROGRAMINFOLOGPROC)load_gl_proc("glGetProgramInfoLog");
    p_glUseProgram               = (PFNGLUSEPROGRAMPROC)load_gl_proc("glUseProgram");
    p_glDeleteProgram            = (PFNGLDELETEPROGRAMPROC)load_gl_proc("glDeleteProgram");
    p_glGetUniformLocation       = (PFNGLGETUNIFORMLOCATIONPROC)load_gl_proc("glGetUniformLocation");
    p_glUniform1i                = (PFNGLUNIFORM1IPROC)load_gl_proc("glUniform1i");
    p_glUniform1f                = (PFNGLUNIFORM1FPROC)load_gl_proc("glUniform1f");
    p_glUniform2f                = (PFNGLUNIFORM2FPROC)load_gl_proc("glUniform2f");
    p_glUniform3f                = (PFNGLUNIFORM3FPROC)load_gl_proc("glUniform3f");
    p_glUniform4f                = (PFNGLUNIFORM4FPROC)load_gl_proc("glUniform4f");
    p_glUniformMatrix3fv         = (PFNGLUNIFORMMATRIX3FVPROC)load_gl_proc("glUniformMatrix3fv");
    p_glUniformMatrix4fv         = (PFNGLUNIFORMMATRIX4FVPROC)load_gl_proc("glUniformMatrix4fv");
    p_glGetAttribLocation        = (PFNGLGETATTRIBLOCATIONPROC)load_gl_proc("glGetAttribLocation");
    p_glBindAttribLocation       = (PFNGLBINDATTRIBLOCATIONPROC)load_gl_proc("glBindAttribLocation");
    p_glGenVertexArrays          = (PFNGLGENVERTEXARRAYSPROC)load_gl_proc("glGenVertexArrays");
    p_glBindVertexArray          = (PFNGLBINDVERTEXARRAYPROC)load_gl_proc("glBindVertexArray");
    p_glDeleteVertexArrays       = (PFNGLDELETEVERTEXARRAYSPROC)load_gl_proc("glDeleteVertexArrays");
    p_glGenBuffers               = (PFNGLGENBUFFERSPROC)load_gl_proc("glGenBuffers");
    p_glBindBuffer               = (PFNGLBINDBUFFERPROC)load_gl_proc("glBindBuffer");
    p_glBufferData               = (PFNGLBUFFERDATAPROC)load_gl_proc("glBufferData");
    p_glBufferSubData            = (PFNGLBUFFERSUBDATAPROC)load_gl_proc("glBufferSubData");
    p_glDeleteBuffers            = (PFNGLDELETEBUFFERSPROC)load_gl_proc("glDeleteBuffers");
    p_glEnableVertexAttribArray  = (PFNGLENABLEVERTEXATTRIBARRAYPROC)load_gl_proc("glEnableVertexAttribArray");
    p_glDisableVertexAttribArray = (PFNGLDISABLEVERTEXATTRIBARRAYPROC)load_gl_proc("glDisableVertexAttribArray");
    p_glVertexAttribPointer      = (PFNGLVERTEXATTRIBPOINTERPROC)load_gl_proc("glVertexAttribPointer");
    p_glVertexAttribIPointer     = (PFNGLVERTEXATTRIBIPOINTERPROC)load_gl_proc("glVertexAttribIPointer");
    p_glVertexAttribDivisor      = (PFNGLVERTEXATTRIBDIVISORPROC)load_gl_proc("glVertexAttribDivisor");
    p_glDrawArraysInstanced      = (PFNGLDRAWARRAYSINSTANCEDPROC)load_gl_proc("glDrawArraysInstanced");
    p_glDrawElementsInstanced    = (PFNGLDRAWELEMENTSINSTANCEDPROC)load_gl_proc("glDrawElementsInstanced");
    p_glGenerateMipmap           = (PFNGLGENERATEMIPMAPPROC)load_gl_proc("glGenerateMipmap");
    p_glGenFramebuffers          = (PFNGLGENFRAMEBUFFERSPROC)load_gl_proc("glGenFramebuffers");
    p_glBindFramebuffer          = (PFNGLBINDFRAMEBUFFERPROC)load_gl_proc("glBindFramebuffer");
    p_glFramebufferTexture2D     = (PFNGLFRAMEBUFFERTEXTURE2DPROC)load_gl_proc("glFramebufferTexture2D");
    p_glFramebufferRenderbuffer  = (PFNGLFRAMEBUFFERRENDERBUFFERPROC)load_gl_proc("glFramebufferRenderbuffer");
    p_glCheckFramebufferStatus   = (PFNGLCHECKFRAMEBUFFERSTATUSPROC)load_gl_proc("glCheckFramebufferStatus");
    p_glDeleteFramebuffers       = (PFNGLDELETEFRAMEBUFFERSPROC)load_gl_proc("glDeleteFramebuffers");
    p_glGenRenderbuffers         = (PFNGLGENRENDERBUFFERSPROC)load_gl_proc("glGenRenderbuffers");
    p_glBindRenderbuffer         = (PFNGLBINDRENDERBUFFERPROC)load_gl_proc("glBindRenderbuffer");
    p_glRenderbufferStorage      = (PFNGLRENDERBUFFERSTORAGEPROC)load_gl_proc("glRenderbufferStorage");
    p_glDeleteRenderbuffers      = (PFNGLDELETERENDERBUFFERSPROC)load_gl_proc("glDeleteRenderbuffers");
    p_glBlendFuncSeparate        = (PFNGLBLENDFUNCSEPARATEPROC)load_gl_proc("glBlendFuncSeparate");
    p_glBlendEquation            = (PFNGLBLENDEQUATIONPROC)load_gl_proc("glBlendEquation");
    p_glBlitFramebuffer          = (PFNGLBLITFRAMEBUFFERPROC)load_gl_proc("glBlitFramebuffer");
    g_procs_loaded = true;
}

/* ---- Context Table ---- */
#define MAX_GL_CTX 64
typedef struct {
    bool active;
    bool owns_hwnd;
    bool has_fbo;
    HWND hwnd;
    HDC hdc;
    HGLRC hglrc;
    int width;
    int height;
    GLuint fbo;
    GLuint color_tex;
    GLuint depth_rbo;
    uint8_t *raw_buf;
    uint8_t *flip_buf;
    size_t buf_cap;
} OniGLContext;

static OniGLContext g_contexts[MAX_GL_CTX];

static void ensure_window_class(void) {
    if (g_class_registered) return;
    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "OniGLHiddenWindow";
    RegisterClassA(&wc);
    g_class_registered = true;
}

static bool setup_pixel_format(HDC hdc) {
    PIXELFORMATDESCRIPTOR pfd;
    memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    pfd.iLayerType = PFD_MAIN_PLANE;
    int pf = ChoosePixelFormat(hdc, &pfd);
    if (!pf) return false;
    return SetPixelFormat(hdc, pf, &pfd) != FALSE;
}

static HGLRC create_gl33_context(HDC hdc) {
    HGLRC dummy = wglCreateContext(hdc);
    if (!dummy) return NULL;
    wglMakeCurrent(hdc, dummy);
    load_all_procs();
    if (p_wglCreateContextAttribsARB) {
        const int attribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
            WGL_CONTEXT_MINOR_VERSION_ARB, 3,
            WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0
        };
        HGLRC core = p_wglCreateContextAttribsARB(hdc, 0, attribs);
        if (core) {
            wglMakeCurrent(NULL, NULL);
            wglDeleteContext(dummy);
            wglMakeCurrent(hdc, core);
            return core;
        }
    }
    return dummy;
}

static void setup_offscreen_fbo(OniGLContext *c, int w, int h) {
    if (!p_glGenFramebuffers || !p_glBindFramebuffer) return;
    if (!c->has_fbo) {
        p_glGenFramebuffers(1, &c->fbo);
        glGenTextures(1, &c->color_tex);
        p_glGenRenderbuffers(1, &c->depth_rbo);
        c->has_fbo = true;
    }
    p_glBindFramebuffer(GL_FRAMEBUFFER, c->fbo);
    glBindTexture(GL_TEXTURE_2D, c->color_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, c->color_tex, 0);

    p_glBindRenderbuffer(GL_RENDERBUFFER, c->depth_rbo);
    p_glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    p_glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, c->depth_rbo);
    glViewport(0, 0, w, h);
}

static int alloc_ctx_slot(void) {
    for (int i = 1; i < MAX_GL_CTX; i++) {
        if (!g_contexts[i].active) return i;
    }
    return 0;
}

static OniGLContext *get_ctx(int handle) {
    if (handle <= 0 || handle >= MAX_GL_CTX || !g_contexts[handle].active) return NULL;
    return &g_contexts[handle];
}

/* ---- Context Management JS Bindings ---- */
static OniVal js_create_context(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    int w = g_api->argc(args) >= 1 ? g_api->arg_i32(js, args, 0) : 640;
    int h = g_api->argc(args) >= 2 ? g_api->arg_i32(js, args, 1) : 480;
    if (w <= 0) w = 1;
    if (h <= 0) h = 1;
    int slot = alloc_ctx_slot();
    if (!slot) return g_api->throw_err(js, "Too many OpenGL contexts");

    ensure_window_class();
    HWND hwnd = CreateWindowExA(0, "OniGLHiddenWindow", "OniGL", WS_POPUP,
                                0, 0, 1, 1, NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (!hwnd) return g_api->throw_err(js, "CreateWindowExA failed for OpenGL context");
    HDC hdc = GetDC(hwnd);
    if (!setup_pixel_format(hdc)) {
        ReleaseDC(hwnd, hdc); DestroyWindow(hwnd);
        return g_api->throw_err(js, "SetPixelFormat failed");
    }
    HGLRC hglrc = create_gl33_context(hdc);
    if (!hglrc) {
        ReleaseDC(hwnd, hdc); DestroyWindow(hwnd);
        return g_api->throw_err(js, "wglCreateContext failed");
    }

    OniGLContext *c = &g_contexts[slot];
    memset(c, 0, sizeof(*c));
    c->active = true;
    c->owns_hwnd = true;
    c->hwnd = hwnd;
    c->hdc = hdc;
    c->hglrc = hglrc;
    c->width = w;
    c->height = h;
    setup_offscreen_fbo(c, w, h);
    return g_api->val_i32(js, slot);
}

static OniVal js_create_window_context(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    if (g_api->argc(args) < 1) return g_api->throw_err(js, "createWindowContext requires hwnd");
    HWND hwnd = (HWND)(intptr_t)g_api->arg_i64(js, args, 0);
    if (!hwnd || !IsWindow(hwnd)) return g_api->throw_err(js, "Invalid HWND");
    int slot = alloc_ctx_slot();
    if (!slot) return g_api->throw_err(js, "Too many OpenGL contexts");

    HDC hdc = GetDC(hwnd);
    if (!GetPixelFormat(hdc)) {
        if (!setup_pixel_format(hdc)) {
            ReleaseDC(hwnd, hdc);
            return g_api->throw_err(js, "SetPixelFormat failed for HWND");
        }
    }
    HGLRC hglrc = create_gl33_context(hdc);
    if (!hglrc) {
        ReleaseDC(hwnd, hdc);
        return g_api->throw_err(js, "wglCreateContext failed for HWND");
    }
    RECT rc;
    GetClientRect(hwnd, &rc);
    int w = rc.right - rc.left; if (w <= 0) w = 1;
    int h = rc.bottom - rc.top; if (h <= 0) h = 1;
    glViewport(0, 0, w, h);

    OniGLContext *c = &g_contexts[slot];
    memset(c, 0, sizeof(*c));
    c->active = true;
    c->owns_hwnd = false;
    c->hwnd = hwnd;
    c->hdc = hdc;
    c->hglrc = hglrc;
    c->width = w;
    c->height = h;
    return g_api->val_i32(js, slot);
}

static OniVal js_make_current(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    int h = g_api->arg_i32(js, args, 0);
    OniGLContext *c = get_ctx(h);
    if (!c) return g_api->val_bool(false);
    BOOL ok = wglMakeCurrent(c->hdc, c->hglrc);
    if (ok && c->has_fbo && p_glBindFramebuffer) {
        p_glBindFramebuffer(GL_FRAMEBUFFER, c->fbo);
    }
    return g_api->val_bool(ok != FALSE);
}

static OniVal js_resize_context(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    int h = g_api->arg_i32(js, args, 0);
    int w = g_api->arg_i32(js, args, 1);
    int ht = g_api->arg_i32(js, args, 2);
    OniGLContext *c = get_ctx(h);
    if (!c) return g_api->val_bool(false);
    if (w <= 0) w = 1;
    if (ht <= 0) ht = 1;
    wglMakeCurrent(c->hdc, c->hglrc);
    c->width = w;
    c->height = ht;
    if (c->has_fbo) setup_offscreen_fbo(c, w, ht);
    else glViewport(0, 0, w, ht);
    return g_api->val_bool(true);
}

static OniVal js_swap_buffers(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    int h = g_api->arg_i32(js, args, 0);
    OniGLContext *c = get_ctx(h);
    if (!c) return g_api->val_bool(false);
    return g_api->val_bool(SwapBuffers(c->hdc) != FALSE);
}

static OniVal js_swap_interval(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    int interval = g_api->arg_i32(js, args, 0);
    if (p_wglSwapIntervalEXT) return g_api->val_bool(p_wglSwapIntervalEXT(interval) != FALSE);
    return g_api->val_bool(false);
}

static OniVal js_read_pixels_rgba(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    int h = g_api->arg_i32(js, args, 0);
    OniGLContext *c = get_ctx(h);
    if (!c) return g_api->throw_err(js, "Invalid OpenGL context");
    int w = g_api->argc(args) >= 2 ? g_api->arg_i32(js, args, 1) : c->width;
    int ht = g_api->argc(args) >= 3 ? g_api->arg_i32(js, args, 2) : c->height;
    if (w <= 0 || ht <= 0) return g_api->throw_err(js, "Invalid readPixelsRGBA size");

    wglMakeCurrent(c->hdc, c->hglrc);
    if (c->has_fbo && p_glBindFramebuffer) {
        p_glBindFramebuffer(GL_FRAMEBUFFER, c->fbo);
    }

    size_t sz = (size_t)w * (size_t)ht * 4;
    if (sz > c->buf_cap) {
        free(c->raw_buf);
        free(c->flip_buf);
        c->raw_buf = (uint8_t *)malloc(sz);
        c->flip_buf = (uint8_t *)malloc(sz);
        c->buf_cap = sz;
    }
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, ht, GL_RGBA, GL_UNSIGNED_BYTE, c->raw_buf);

    size_t row = (size_t)w * 4;
    for (int y = 0; y < ht; y++) {
        memcpy(c->flip_buf + (size_t)y * row, c->raw_buf + (size_t)(ht - 1 - y) * row, row);
    }
    return g_api->val_bytes(js, c->flip_buf, sz);
}

static OniVal js_destroy_context(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    int h = g_api->arg_i32(js, args, 0);
    OniGLContext *c = get_ctx(h);
    if (!c) return g_api->val_undefined();
    wglMakeCurrent(c->hdc, c->hglrc);
    if (c->has_fbo) {
        if (p_glDeleteFramebuffers) p_glDeleteFramebuffers(1, &c->fbo);
        glDeleteTextures(1, &c->color_tex);
        if (p_glDeleteRenderbuffers) p_glDeleteRenderbuffers(1, &c->depth_rbo);
    }
    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(c->hglrc);
    ReleaseDC(c->hwnd, c->hdc);
    if (c->owns_hwnd) DestroyWindow(c->hwnd);
    free(c->raw_buf);
    free(c->flip_buf);
    memset(c, 0, sizeof(*c));
    return g_api->val_undefined();
}

/* ---- Shaders & Programs ---- */
static OniVal js_create_shader(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    return g_api->val_i32(js, (int32_t)p_glCreateShader((GLenum)g_api->arg_i32(js, args, 0)));
}
static OniVal js_shader_source(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint s = (GLuint)g_api->arg_i32(js, args, 0);
    char *src = g_api->arg_str(js, args, 1);
    const GLchar *p = src ? src : "";
    p_glShaderSource(s, 1, &p, NULL);
    g_api->free_str(js, src);
    return g_api->val_undefined();
}
static OniVal js_compile_shader(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glCompileShader((GLuint)g_api->arg_i32(js, args, 0));
    return g_api->val_undefined();
}
static OniVal js_get_shader_parameter(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLint v = 0;
    p_glGetShaderiv((GLuint)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1), &v);
    return g_api->val_i32(js, v);
}
static OniVal js_get_shader_info_log(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint s = (GLuint)g_api->arg_i32(js, args, 0);
    GLint len = 0;
    p_glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
    if (len <= 1) return g_api->val_str(js, "");
    char *buf = (char *)malloc((size_t)len + 1);
    GLsizei out = 0;
    p_glGetShaderInfoLog(s, len, &out, buf);
    buf[out] = 0;
    OniVal r = g_api->val_str(js, buf);
    free(buf);
    return r;
}
static OniVal js_delete_shader(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glDeleteShader((GLuint)g_api->arg_i32(js, args, 0));
    return g_api->val_undefined();
}

static OniVal js_create_program(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    (void)args;
    return g_api->val_i32(js, (int32_t)p_glCreateProgram());
}
static OniVal js_attach_shader(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glAttachShader((GLuint)g_api->arg_i32(js, args, 0), (GLuint)g_api->arg_i32(js, args, 1));
    return g_api->val_undefined();
}
static OniVal js_link_program(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glLinkProgram((GLuint)g_api->arg_i32(js, args, 0));
    return g_api->val_undefined();
}
static OniVal js_get_program_parameter(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLint v = 0;
    p_glGetProgramiv((GLuint)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1), &v);
    return g_api->val_i32(js, v);
}
static OniVal js_get_program_info_log(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint p = (GLuint)g_api->arg_i32(js, args, 0);
    GLint len = 0;
    p_glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
    if (len <= 1) return g_api->val_str(js, "");
    char *buf = (char *)malloc((size_t)len + 1);
    GLsizei out = 0;
    p_glGetProgramInfoLog(p, len, &out, buf);
    buf[out] = 0;
    OniVal r = g_api->val_str(js, buf);
    free(buf);
    return r;
}
static OniVal js_use_program(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glUseProgram((GLuint)g_api->arg_i32(js, args, 0));
    return g_api->val_undefined();
}
static OniVal js_delete_program(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glDeleteProgram((GLuint)g_api->arg_i32(js, args, 0));
    return g_api->val_undefined();
}

/* ---- Uniforms ---- */
static OniVal js_get_uniform_location(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint p = (GLuint)g_api->arg_i32(js, args, 0);
    char *name = g_api->arg_str(js, args, 1);
    GLint loc = p_glGetUniformLocation(p, name ? name : "");
    g_api->free_str(js, name);
    return g_api->val_i32(js, loc);
}
static OniVal js_uniform1i(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glUniform1i(g_api->arg_i32(js, args, 0), g_api->arg_i32(js, args, 1));
    return g_api->val_undefined();
}
static OniVal js_uniform1f(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glUniform1f(g_api->arg_i32(js, args, 0), (GLfloat)g_api->arg_f64(js, args, 1));
    return g_api->val_undefined();
}
static OniVal js_uniform2f(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glUniform2f(g_api->arg_i32(js, args, 0), (GLfloat)g_api->arg_f64(js, args, 1), (GLfloat)g_api->arg_f64(js, args, 2));
    return g_api->val_undefined();
}
static OniVal js_uniform3f(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glUniform3f(g_api->arg_i32(js, args, 0), (GLfloat)g_api->arg_f64(js, args, 1), (GLfloat)g_api->arg_f64(js, args, 2), (GLfloat)g_api->arg_f64(js, args, 3));
    return g_api->val_undefined();
}
static OniVal js_uniform4f(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glUniform4f(g_api->arg_i32(js, args, 0), (GLfloat)g_api->arg_f64(js, args, 1), (GLfloat)g_api->arg_f64(js, args, 2), (GLfloat)g_api->arg_f64(js, args, 3), (GLfloat)g_api->arg_f64(js, args, 4));
    return g_api->val_undefined();
}
static OniVal js_uniform_matrix3fv(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLint loc = g_api->arg_i32(js, args, 0);
    GLboolean transpose = g_api->arg_bool(js, args, 1) ? GL_TRUE : GL_FALSE;
    size_t len = 0;
    const uint8_t *bytes = g_api->arg_bytes(js, args, 2, &len);
    if (!bytes || len < 9 * sizeof(float)) return g_api->throw_err(js, "uniformMatrix3fv requires Float32Array(9+)");
    p_glUniformMatrix3fv(loc, (GLsizei)(len / (9 * sizeof(float))), transpose, (const GLfloat *)bytes);
    return g_api->val_undefined();
}
static OniVal js_uniform_matrix4fv(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLint loc = g_api->arg_i32(js, args, 0);
    GLboolean transpose = g_api->arg_bool(js, args, 1) ? GL_TRUE : GL_FALSE;
    size_t len = 0;
    const uint8_t *bytes = g_api->arg_bytes(js, args, 2, &len);
    if (!bytes || len < 16 * sizeof(float)) return g_api->throw_err(js, "uniformMatrix4fv requires Float32Array(16+)");
    p_glUniformMatrix4fv(loc, (GLsizei)(len / (16 * sizeof(float))), transpose, (const GLfloat *)bytes);
    return g_api->val_undefined();
}

/* ---- VAO / VBO / Attributes ---- */
static OniVal js_get_attrib_location(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint p = (GLuint)g_api->arg_i32(js, args, 0);
    char *name = g_api->arg_str(js, args, 1);
    GLint loc = p_glGetAttribLocation(p, name ? name : "");
    g_api->free_str(js, name);
    return g_api->val_i32(js, loc);
}
static OniVal js_bind_attrib_location(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint p = (GLuint)g_api->arg_i32(js, args, 0);
    GLuint idx = (GLuint)g_api->arg_i32(js, args, 1);
    char *name = g_api->arg_str(js, args, 2);
    p_glBindAttribLocation(p, idx, name ? name : "");
    g_api->free_str(js, name);
    return g_api->val_undefined();
}
static OniVal js_create_vertex_array(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    (void)args; GLuint id = 0; p_glGenVertexArrays(1, &id); return g_api->val_i32(js, (int32_t)id);
}
static OniVal js_bind_vertex_array(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glBindVertexArray((GLuint)g_api->arg_i32(js, args, 0)); return g_api->val_undefined();
}
static OniVal js_delete_vertex_array(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint id = (GLuint)g_api->arg_i32(js, args, 0); p_glDeleteVertexArrays(1, &id); return g_api->val_undefined();
}
static OniVal js_create_buffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    (void)args; GLuint id = 0; p_glGenBuffers(1, &id); return g_api->val_i32(js, (int32_t)id);
}
static OniVal js_bind_buffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glBindBuffer((GLenum)g_api->arg_i32(js, args, 0), (GLuint)g_api->arg_i32(js, args, 1));
    return g_api->val_undefined();
}
static OniVal js_buffer_data(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLenum target = (GLenum)g_api->arg_i32(js, args, 0);
    GLenum usage = (GLenum)g_api->arg_i32(js, args, 2);
    size_t len = 0;
    const uint8_t *bytes = g_api->arg_bytes(js, args, 1, &len);
    if (bytes) {
        p_glBufferData(target, (GLsizeiptr)len, bytes, usage);
    } else {
        int64_t size = g_api->arg_i64(js, args, 1);
        p_glBufferData(target, (GLsizeiptr)size, NULL, usage);
    }
    return g_api->val_undefined();
}
static OniVal js_buffer_sub_data(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLenum target = (GLenum)g_api->arg_i32(js, args, 0);
    GLintptr offset = (GLintptr)g_api->arg_i64(js, args, 1);
    size_t len = 0;
    const uint8_t *bytes = g_api->arg_bytes(js, args, 2, &len);
    if (bytes && len > 0) p_glBufferSubData(target, offset, (GLsizeiptr)len, bytes);
    return g_api->val_undefined();
}
static OniVal js_delete_buffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint id = (GLuint)g_api->arg_i32(js, args, 0); p_glDeleteBuffers(1, &id); return g_api->val_undefined();
}
static OniVal js_enable_vertex_attrib_array(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glEnableVertexAttribArray((GLuint)g_api->arg_i32(js, args, 0)); return g_api->val_undefined();
}
static OniVal js_disable_vertex_attrib_array(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glDisableVertexAttribArray((GLuint)g_api->arg_i32(js, args, 0)); return g_api->val_undefined();
}
static OniVal js_vertex_attrib_pointer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint idx = (GLuint)g_api->arg_i32(js, args, 0);
    GLint size = g_api->arg_i32(js, args, 1);
    GLenum type = (GLenum)g_api->arg_i32(js, args, 2);
    GLboolean norm = g_api->arg_bool(js, args, 3) ? GL_TRUE : GL_FALSE;
    GLsizei stride = g_api->arg_i32(js, args, 4);
    uintptr_t offset = (uintptr_t)g_api->arg_i64(js, args, 5);
    p_glVertexAttribPointer(idx, size, type, norm, stride, (const void *)offset);
    return g_api->val_undefined();
}
static OniVal js_vertex_attrib_ipointer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint idx = (GLuint)g_api->arg_i32(js, args, 0);
    GLint size = g_api->arg_i32(js, args, 1);
    GLenum type = (GLenum)g_api->arg_i32(js, args, 2);
    GLsizei stride = g_api->arg_i32(js, args, 3);
    uintptr_t offset = (uintptr_t)g_api->arg_i64(js, args, 4);
    p_glVertexAttribIPointer(idx, size, type, stride, (const void *)offset);
    return g_api->val_undefined();
}
static OniVal js_vertex_attrib_divisor(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glVertexAttribDivisor((GLuint)g_api->arg_i32(js, args, 0), (GLuint)g_api->arg_i32(js, args, 1));
    return g_api->val_undefined();
}

/* ---- Drawing & Viewport ---- */
static OniVal js_clear_color(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glClearColor((GLfloat)g_api->arg_f64(js, args, 0), (GLfloat)g_api->arg_f64(js, args, 1),
                 (GLfloat)g_api->arg_f64(js, args, 2), (GLfloat)g_api->arg_f64(js, args, 3));
    return g_api->val_undefined();
}
static OniVal js_clear_depth(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glClearDepth(g_api->arg_f64(js, args, 0)); return g_api->val_undefined();
}
static OniVal js_clear(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glClear((GLbitfield)g_api->arg_i32(js, args, 0)); return g_api->val_undefined();
}
static OniVal js_viewport(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glViewport(g_api->arg_i32(js, args, 0), g_api->arg_i32(js, args, 1),
               g_api->arg_i32(js, args, 2), g_api->arg_i32(js, args, 3));
    return g_api->val_undefined();
}
static OniVal js_scissor(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glScissor(g_api->arg_i32(js, args, 0), g_api->arg_i32(js, args, 1),
              g_api->arg_i32(js, args, 2), g_api->arg_i32(js, args, 3));
    return g_api->val_undefined();
}
static OniVal js_draw_arrays(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glDrawArrays((GLenum)g_api->arg_i32(js, args, 0), g_api->arg_i32(js, args, 1), g_api->arg_i32(js, args, 2));
    return g_api->val_undefined();
}
static OniVal js_draw_elements(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glDrawElements((GLenum)g_api->arg_i32(js, args, 0), g_api->arg_i32(js, args, 1),
                   (GLenum)g_api->arg_i32(js, args, 2), (const void *)(uintptr_t)g_api->arg_i64(js, args, 3));
    return g_api->val_undefined();
}
static OniVal js_draw_arrays_instanced(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glDrawArraysInstanced((GLenum)g_api->arg_i32(js, args, 0), g_api->arg_i32(js, args, 1),
                            g_api->arg_i32(js, args, 2), g_api->arg_i32(js, args, 3));
    return g_api->val_undefined();
}
static OniVal js_draw_elements_instanced(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glDrawElementsInstanced((GLenum)g_api->arg_i32(js, args, 0), g_api->arg_i32(js, args, 1),
                              (GLenum)g_api->arg_i32(js, args, 2), (const void *)(uintptr_t)g_api->arg_i64(js, args, 3),
                              g_api->arg_i32(js, args, 4));
    return g_api->val_undefined();
}

/* ---- Textures ---- */
static OniVal js_create_texture(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    (void)args; GLuint id = 0; glGenTextures(1, &id); return g_api->val_i32(js, (int32_t)id);
}
static OniVal js_bind_texture(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glBindTexture((GLenum)g_api->arg_i32(js, args, 0), (GLuint)g_api->arg_i32(js, args, 1));
    return g_api->val_undefined();
}
static OniVal js_active_texture(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glActiveTexture((GLenum)g_api->arg_i32(js, args, 0)); return g_api->val_undefined();
}
static OniVal js_tex_image_2d(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLenum target = (GLenum)g_api->arg_i32(js, args, 0);
    GLint level = g_api->arg_i32(js, args, 1);
    GLint internalFormat = g_api->arg_i32(js, args, 2);
    GLsizei width = g_api->arg_i32(js, args, 3);
    GLsizei height = g_api->arg_i32(js, args, 4);
    GLint border = g_api->arg_i32(js, args, 5);
    GLenum format = (GLenum)g_api->arg_i32(js, args, 6);
    GLenum type = (GLenum)g_api->arg_i32(js, args, 7);
    size_t len = 0;
    const uint8_t *pixels = g_api->argc(args) >= 9 ? g_api->arg_bytes(js, args, 8, &len) : NULL;
    glTexImage2D(target, level, internalFormat, width, height, border, format, type, pixels);
    return g_api->val_undefined();
}
static OniVal js_tex_sub_image_2d(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLenum target = (GLenum)g_api->arg_i32(js, args, 0);
    GLint level = g_api->arg_i32(js, args, 1);
    GLint xoff = g_api->arg_i32(js, args, 2);
    GLint yoff = g_api->arg_i32(js, args, 3);
    GLsizei width = g_api->arg_i32(js, args, 4);
    GLsizei height = g_api->arg_i32(js, args, 5);
    GLenum format = (GLenum)g_api->arg_i32(js, args, 6);
    GLenum type = (GLenum)g_api->arg_i32(js, args, 7);
    size_t len = 0;
    const uint8_t *pixels = g_api->arg_bytes(js, args, 8, &len);
    if (pixels) glTexSubImage2D(target, level, xoff, yoff, width, height, format, type, pixels);
    return g_api->val_undefined();
}
static OniVal js_tex_parameteri(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glTexParameteri((GLenum)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1), g_api->arg_i32(js, args, 2));
    return g_api->val_undefined();
}
static OniVal js_tex_parameterf(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    glTexParameterf((GLenum)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1), (GLfloat)g_api->arg_f64(js, args, 2));
    return g_api->val_undefined();
}
static OniVal js_generate_mipmap(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glGenerateMipmap((GLenum)g_api->arg_i32(js, args, 0)); return g_api->val_undefined();
}
static OniVal js_delete_texture(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint id = (GLuint)g_api->arg_i32(js, args, 0); glDeleteTextures(1, &id); return g_api->val_undefined();
}

/* ---- Framebuffers & Renderbuffers ---- */
static OniVal js_create_framebuffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    (void)args; GLuint id = 0; p_glGenFramebuffers(1, &id); return g_api->val_i32(js, (int32_t)id);
}
static OniVal js_bind_framebuffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glBindFramebuffer((GLenum)g_api->arg_i32(js, args, 0), (GLuint)g_api->arg_i32(js, args, 1));
    return g_api->val_undefined();
}
static OniVal js_framebuffer_texture2d(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glFramebufferTexture2D((GLenum)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1),
                             (GLenum)g_api->arg_i32(js, args, 2), (GLuint)g_api->arg_i32(js, args, 3),
                             g_api->arg_i32(js, args, 4));
    return g_api->val_undefined();
}
static OniVal js_framebuffer_renderbuffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glFramebufferRenderbuffer((GLenum)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1),
                                (GLenum)g_api->arg_i32(js, args, 2), (GLuint)g_api->arg_i32(js, args, 3));
    return g_api->val_undefined();
}
static OniVal js_check_framebuffer_status(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    return g_api->val_i32(js, (int32_t)p_glCheckFramebufferStatus((GLenum)g_api->arg_i32(js, args, 0)));
}
static OniVal js_delete_framebuffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint id = (GLuint)g_api->arg_i32(js, args, 0); p_glDeleteFramebuffers(1, &id); return g_api->val_undefined();
}
static OniVal js_create_renderbuffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    (void)args; GLuint id = 0; p_glGenRenderbuffers(1, &id); return g_api->val_i32(js, (int32_t)id);
}
static OniVal js_bind_renderbuffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glBindRenderbuffer((GLenum)g_api->arg_i32(js, args, 0), (GLuint)g_api->arg_i32(js, args, 1));
    return g_api->val_undefined();
}
static OniVal js_renderbuffer_storage(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glRenderbufferStorage((GLenum)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1),
                            g_api->arg_i32(js, args, 2), g_api->arg_i32(js, args, 3));
    return g_api->val_undefined();
}
static OniVal js_delete_renderbuffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLuint id = (GLuint)g_api->arg_i32(js, args, 0); p_glDeleteRenderbuffers(1, &id); return g_api->val_undefined();
}
static OniVal js_blit_framebuffer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glBlitFramebuffer(g_api->arg_i32(js, args, 0), g_api->arg_i32(js, args, 1),
                        g_api->arg_i32(js, args, 2), g_api->arg_i32(js, args, 3),
                        g_api->arg_i32(js, args, 4), g_api->arg_i32(js, args, 5),
                        g_api->arg_i32(js, args, 6), g_api->arg_i32(js, args, 7),
                        (GLbitfield)g_api->arg_i32(js, args, 8), (GLenum)g_api->arg_i32(js, args, 9));
    return g_api->val_undefined();
}

/* ---- State & Queries ---- */
static OniVal js_enable(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glEnable((GLenum)g_api->arg_i32(js, args, 0)); return g_api->val_undefined(); }
static OniVal js_disable(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glDisable((GLenum)g_api->arg_i32(js, args, 0)); return g_api->val_undefined(); }
static OniVal js_depth_func(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glDepthFunc((GLenum)g_api->arg_i32(js, args, 0)); return g_api->val_undefined(); }
static OniVal js_depth_mask(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glDepthMask(g_api->arg_bool(js, args, 0) ? GL_TRUE : GL_FALSE); return g_api->val_undefined(); }
static OniVal js_blend_func(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glBlendFunc((GLenum)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1)); return g_api->val_undefined(); }
static OniVal js_blend_func_separate(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    p_glBlendFuncSeparate((GLenum)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1),
                          (GLenum)g_api->arg_i32(js, args, 2), (GLenum)g_api->arg_i32(js, args, 3));
    return g_api->val_undefined();
}
static OniVal js_blend_equation(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; p_glBlendEquation((GLenum)g_api->arg_i32(js, args, 0)); return g_api->val_undefined(); }
static OniVal js_cull_face(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glCullFace((GLenum)g_api->arg_i32(js, args, 0)); return g_api->val_undefined(); }
static OniVal js_front_face(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glFrontFace((GLenum)g_api->arg_i32(js, args, 0)); return g_api->val_undefined(); }
static OniVal js_polygon_mode(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glPolygonMode((GLenum)g_api->arg_i32(js, args, 0), (GLenum)g_api->arg_i32(js, args, 1)); return g_api->val_undefined(); }
static OniVal js_line_width(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glLineWidth((GLfloat)g_api->arg_f64(js, args, 0)); return g_api->val_undefined(); }
static OniVal js_pixel_storei(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; glPixelStorei((GLenum)g_api->arg_i32(js, args, 0), g_api->arg_i32(js, args, 1)); return g_api->val_undefined(); }
static OniVal js_finish(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; (void)args; glFinish(); return g_api->val_undefined(); }
static OniVal js_flush(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; (void)args; glFlush(); return g_api->val_undefined(); }
static OniVal js_get_error(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api; (void)args; return g_api->val_i32(js, (int32_t)glGetError()); }
static OniVal js_get_string(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    const GLubyte *s = glGetString((GLenum)g_api->arg_i32(js, args, 0));
    return g_api->val_str(js, s ? (const char *)s : "");
}
static OniVal js_get_integer(const OniPluginAPI *api, void *js, OniArgs *args) { (void)api;
    GLint v = 0; glGetIntegerv((GLenum)g_api->arg_i32(js, args, 0), &v); return g_api->val_i32(js, v);
}

#define EXPORT_FN(name, fn, n) api->export_fn(ctx, exports, name, fn, n)
#define EXPORT_CONST(name)     api->export_val(ctx, exports, #name, api->val_i32(ctx, (int32_t)(name)))
#define EXPORT_GL(name, val)   api->export_val(ctx, exports, name, api->val_i32(ctx, (int32_t)(val)))

ONI_PLUGIN_INIT(api, ctx, exports) {
    g_api = api;
    if (!getenv("GALLIUM_DRIVER")) _putenv("GALLIUM_DRIVER=llvmpipe");

    /* Context & Canvas bridge */
    EXPORT_FN("createContext",       js_create_context, 2);
    EXPORT_FN("createWindowContext", js_create_window_context, 1);
    EXPORT_FN("makeCurrent",         js_make_current, 1);
    EXPORT_FN("resizeContext",       js_resize_context, 3);
    EXPORT_FN("swapBuffers",         js_swap_buffers, 1);
    EXPORT_FN("swapInterval",        js_swap_interval, 1);
    EXPORT_FN("readPixelsRGBA",      js_read_pixels_rgba, 3);
    EXPORT_FN("destroyContext",      js_destroy_context, 1);

    /* Shaders & Programs */
    EXPORT_FN("createShader",        js_create_shader, 1);
    EXPORT_FN("shaderSource",        js_shader_source, 2);
    EXPORT_FN("compileShader",       js_compile_shader, 1);
    EXPORT_FN("getShaderParameter",  js_get_shader_parameter, 2);
    EXPORT_FN("getShaderInfoLog",    js_get_shader_info_log, 1);
    EXPORT_FN("deleteShader",        js_delete_shader, 1);
    EXPORT_FN("createProgram",       js_create_program, 0);
    EXPORT_FN("attachShader",        js_attach_shader, 2);
    EXPORT_FN("linkProgram",         js_link_program, 1);
    EXPORT_FN("getProgramParameter", js_get_program_parameter, 2);
    EXPORT_FN("getProgramInfoLog",   js_get_program_info_log, 1);
    EXPORT_FN("useProgram",          js_use_program, 1);
    EXPORT_FN("deleteProgram",       js_delete_program, 1);

    /* Uniforms */
    EXPORT_FN("getUniformLocation",  js_get_uniform_location, 2);
    EXPORT_FN("uniform1i",           js_uniform1i, 2);
    EXPORT_FN("uniform1f",           js_uniform1f, 2);
    EXPORT_FN("uniform2f",           js_uniform2f, 3);
    EXPORT_FN("uniform3f",           js_uniform3f, 4);
    EXPORT_FN("uniform4f",           js_uniform4f, 5);
    EXPORT_FN("uniformMatrix3fv",    js_uniform_matrix3fv, 3);
    EXPORT_FN("uniformMatrix4fv",    js_uniform_matrix4fv, 3);

    /* VAO / VBO / Attributes */
    EXPORT_FN("getAttribLocation",        js_get_attrib_location, 2);
    EXPORT_FN("bindAttribLocation",       js_bind_attrib_location, 3);
    EXPORT_FN("createVertexArray",        js_create_vertex_array, 0);
    EXPORT_FN("bindVertexArray",          js_bind_vertex_array, 1);
    EXPORT_FN("deleteVertexArray",        js_delete_vertex_array, 1);
    EXPORT_FN("createBuffer",             js_create_buffer, 0);
    EXPORT_FN("bindBuffer",               js_bind_buffer, 2);
    EXPORT_FN("bufferData",               js_buffer_data, 3);
    EXPORT_FN("bufferSubData",            js_buffer_sub_data, 3);
    EXPORT_FN("deleteBuffer",             js_delete_buffer, 1);
    EXPORT_FN("enableVertexAttribArray",  js_enable_vertex_attrib_array, 1);
    EXPORT_FN("disableVertexAttribArray", js_disable_vertex_attrib_array, 1);
    EXPORT_FN("vertexAttribPointer",      js_vertex_attrib_pointer, 6);
    EXPORT_FN("vertexAttribIPointer",     js_vertex_attrib_ipointer, 5);
    EXPORT_FN("vertexAttribDivisor",      js_vertex_attrib_divisor, 2);

    /* Drawing & Viewport */
    EXPORT_FN("clearColor",          js_clear_color, 4);
    EXPORT_FN("clearDepth",          js_clear_depth, 1);
    EXPORT_FN("clear",               js_clear, 1);
    EXPORT_FN("viewport",            js_viewport, 4);
    EXPORT_FN("scissor",             js_scissor, 4);
    EXPORT_FN("drawArrays",          js_draw_arrays, 3);
    EXPORT_FN("drawElements",        js_draw_elements, 4);
    EXPORT_FN("drawArraysInstanced", js_draw_arrays_instanced, 4);
    EXPORT_FN("drawElementsInstanced", js_draw_elements_instanced, 5);

    /* Textures */
    EXPORT_FN("createTexture",       js_create_texture, 0);
    EXPORT_FN("bindTexture",         js_bind_texture, 2);
    EXPORT_FN("activeTexture",       js_active_texture, 1);
    EXPORT_FN("texImage2D",          js_tex_image_2d, 9);
    EXPORT_FN("texSubImage2D",       js_tex_sub_image_2d, 9);
    EXPORT_FN("texParameteri",       js_tex_parameteri, 3);
    EXPORT_FN("texParameterf",       js_tex_parameterf, 3);
    EXPORT_FN("generateMipmap",      js_generate_mipmap, 1);
    EXPORT_FN("deleteTexture",       js_delete_texture, 1);

    /* Framebuffers & Renderbuffers */
    EXPORT_FN("createFramebuffer",        js_create_framebuffer, 0);
    EXPORT_FN("bindFramebuffer",          js_bind_framebuffer, 2);
    EXPORT_FN("framebufferTexture2D",     js_framebuffer_texture2d, 5);
    EXPORT_FN("framebufferRenderbuffer",  js_framebuffer_renderbuffer, 4);
    EXPORT_FN("checkFramebufferStatus",   js_check_framebuffer_status, 1);
    EXPORT_FN("deleteFramebuffer",        js_delete_framebuffer, 1);
    EXPORT_FN("createRenderbuffer",       js_create_renderbuffer, 0);
    EXPORT_FN("bindRenderbuffer",         js_bind_renderbuffer, 2);
    EXPORT_FN("renderbufferStorage",      js_renderbuffer_storage, 4);
    EXPORT_FN("deleteRenderbuffer",       js_delete_renderbuffer, 1);
    EXPORT_FN("blitFramebuffer",          js_blit_framebuffer, 10);

    /* State & Queries */
    EXPORT_FN("enable",              js_enable, 1);
    EXPORT_FN("disable",             js_disable, 1);
    EXPORT_FN("depthFunc",           js_depth_func, 1);
    EXPORT_FN("depthMask",           js_depth_mask, 1);
    EXPORT_FN("blendFunc",           js_blend_func, 2);
    EXPORT_FN("blendFuncSeparate",   js_blend_func_separate, 4);
    EXPORT_FN("blendEquation",       js_blend_equation, 1);
    EXPORT_FN("cullFace",            js_cull_face, 1);
    EXPORT_FN("frontFace",           js_front_face, 1);
    EXPORT_FN("polygonMode",         js_polygon_mode, 2);
    EXPORT_FN("lineWidth",           js_line_width, 1);
    EXPORT_FN("pixelStorei",         js_pixel_storei, 2);
    EXPORT_FN("finish",              js_finish, 0);
    EXPORT_FN("flush",               js_flush, 0);
    EXPORT_FN("getError",            js_get_error, 0);
    EXPORT_FN("getString",           js_get_string, 1);
    EXPORT_FN("getInteger",          js_get_integer, 1);

    /* OpenGL Constants (WebGL / GL3.3 style, without GL_ prefix) */
    EXPORT_GL("FALSE", GL_FALSE);
    EXPORT_GL("TRUE", GL_TRUE);
    EXPORT_GL("NO_ERROR", GL_NO_ERROR);
    EXPORT_GL("COLOR_BUFFER_BIT", GL_COLOR_BUFFER_BIT);
    EXPORT_GL("DEPTH_BUFFER_BIT", GL_DEPTH_BUFFER_BIT);
    EXPORT_GL("STENCIL_BUFFER_BIT", GL_STENCIL_BUFFER_BIT);

    EXPORT_GL("POINTS", GL_POINTS);
    EXPORT_GL("LINES", GL_LINES);
    EXPORT_GL("LINE_LOOP", GL_LINE_LOOP);
    EXPORT_GL("LINE_STRIP", GL_LINE_STRIP);
    EXPORT_GL("TRIANGLES", GL_TRIANGLES);
    EXPORT_GL("TRIANGLE_STRIP", GL_TRIANGLE_STRIP);
    EXPORT_GL("TRIANGLE_FAN", GL_TRIANGLE_FAN);

    EXPORT_GL("BYTE", GL_BYTE);
    EXPORT_GL("UNSIGNED_BYTE", GL_UNSIGNED_BYTE);
    EXPORT_GL("SHORT", GL_SHORT);
    EXPORT_GL("UNSIGNED_SHORT", GL_UNSIGNED_SHORT);
    EXPORT_GL("INT", GL_INT);
    EXPORT_GL("UNSIGNED_INT", GL_UNSIGNED_INT);
    EXPORT_GL("FLOAT", GL_FLOAT);
    EXPORT_GL("UNSIGNED_INT_24_8", GL_UNSIGNED_INT_24_8);

    EXPORT_GL("VERTEX_SHADER", GL_VERTEX_SHADER);
    EXPORT_GL("FRAGMENT_SHADER", GL_FRAGMENT_SHADER);
    EXPORT_GL("GEOMETRY_SHADER", GL_GEOMETRY_SHADER);
    EXPORT_GL("COMPILE_STATUS", GL_COMPILE_STATUS);
    EXPORT_GL("LINK_STATUS", GL_LINK_STATUS);
    EXPORT_GL("VALIDATE_STATUS", GL_VALIDATE_STATUS);

    EXPORT_GL("ARRAY_BUFFER", GL_ARRAY_BUFFER);
    EXPORT_GL("ELEMENT_ARRAY_BUFFER", GL_ELEMENT_ARRAY_BUFFER);
    EXPORT_GL("UNIFORM_BUFFER", GL_UNIFORM_BUFFER);
    EXPORT_GL("STREAM_DRAW", GL_STREAM_DRAW);
    EXPORT_GL("STATIC_DRAW", GL_STATIC_DRAW);
    EXPORT_GL("DYNAMIC_DRAW", GL_DYNAMIC_DRAW);

    EXPORT_GL("DEPTH_TEST", GL_DEPTH_TEST);
    EXPORT_GL("STENCIL_TEST", GL_STENCIL_TEST);
    EXPORT_GL("BLEND", GL_BLEND);
    EXPORT_GL("CULL_FACE", GL_CULL_FACE);
    EXPORT_GL("SCISSOR_TEST", GL_SCISSOR_TEST);
    EXPORT_GL("MULTISAMPLE", GL_MULTISAMPLE);
    EXPORT_GL("PROGRAM_POINT_SIZE", GL_PROGRAM_POINT_SIZE);

    EXPORT_GL("ZERO", GL_ZERO);
    EXPORT_GL("ONE", GL_ONE);
    EXPORT_GL("SRC_COLOR", GL_SRC_COLOR);
    EXPORT_GL("ONE_MINUS_SRC_COLOR", GL_ONE_MINUS_SRC_COLOR);
    EXPORT_GL("SRC_ALPHA", GL_SRC_ALPHA);
    EXPORT_GL("ONE_MINUS_SRC_ALPHA", GL_ONE_MINUS_SRC_ALPHA);
    EXPORT_GL("DST_ALPHA", GL_DST_ALPHA);
    EXPORT_GL("ONE_MINUS_DST_ALPHA", GL_ONE_MINUS_DST_ALPHA);
    EXPORT_GL("FUNC_ADD", GL_FUNC_ADD);
    EXPORT_GL("FUNC_SUBTRACT", GL_FUNC_SUBTRACT);
    EXPORT_GL("FUNC_REVERSE_SUBTRACT", GL_FUNC_REVERSE_SUBTRACT);
    EXPORT_GL("MIN", GL_MIN);
    EXPORT_GL("MAX", GL_MAX);

    EXPORT_GL("NEVER", GL_NEVER);
    EXPORT_GL("LESS", GL_LESS);
    EXPORT_GL("EQUAL", GL_EQUAL);
    EXPORT_GL("LEQUAL", GL_LEQUAL);
    EXPORT_GL("GREATER", GL_GREATER);
    EXPORT_GL("NOTEQUAL", GL_NOTEQUAL);
    EXPORT_GL("GEQUAL", GL_GEQUAL);
    EXPORT_GL("ALWAYS", GL_ALWAYS);

    EXPORT_GL("FRONT", GL_FRONT);
    EXPORT_GL("BACK", GL_BACK);
    EXPORT_GL("FRONT_AND_BACK", GL_FRONT_AND_BACK);
    EXPORT_GL("CW", GL_CW);
    EXPORT_GL("CCW", GL_CCW);
    EXPORT_GL("POINT", GL_POINT);
    EXPORT_GL("LINE", GL_LINE);
    EXPORT_GL("FILL", GL_FILL);

    EXPORT_GL("TEXTURE_2D", GL_TEXTURE_2D);
    EXPORT_GL("TEXTURE_CUBE_MAP", GL_TEXTURE_CUBE_MAP);
    EXPORT_GL("TEXTURE_CUBE_MAP_POSITIVE_X", GL_TEXTURE_CUBE_MAP_POSITIVE_X);
    for (int i = 0; i < 16; i++) {
        char buf[16];
        snprintf(buf, sizeof(buf), "TEXTURE%d", i);
        EXPORT_GL(buf, GL_TEXTURE0 + i);
    }
    EXPORT_GL("TEXTURE_MIN_FILTER", GL_TEXTURE_MIN_FILTER);
    EXPORT_GL("TEXTURE_MAG_FILTER", GL_TEXTURE_MAG_FILTER);
    EXPORT_GL("TEXTURE_WRAP_S", GL_TEXTURE_WRAP_S);
    EXPORT_GL("TEXTURE_WRAP_T", GL_TEXTURE_WRAP_T);
    EXPORT_GL("TEXTURE_WRAP_R", GL_TEXTURE_WRAP_R);
    EXPORT_GL("TEXTURE_MAX_ANISOTROPY_EXT", GL_TEXTURE_MAX_ANISOTROPY_EXT);
    EXPORT_GL("NEAREST", GL_NEAREST);
    EXPORT_GL("LINEAR", GL_LINEAR);
    EXPORT_GL("NEAREST_MIPMAP_NEAREST", GL_NEAREST_MIPMAP_NEAREST);
    EXPORT_GL("LINEAR_MIPMAP_NEAREST", GL_LINEAR_MIPMAP_NEAREST);
    EXPORT_GL("NEAREST_MIPMAP_LINEAR", GL_NEAREST_MIPMAP_LINEAR);
    EXPORT_GL("LINEAR_MIPMAP_LINEAR", GL_LINEAR_MIPMAP_LINEAR);
    EXPORT_GL("REPEAT", GL_REPEAT);
    EXPORT_GL("CLAMP_TO_EDGE", GL_CLAMP_TO_EDGE);
    EXPORT_GL("MIRRORED_REPEAT", GL_MIRRORED_REPEAT);

    EXPORT_GL("RED", GL_RED);
    EXPORT_GL("RG", GL_RG);
    EXPORT_GL("RGB", GL_RGB);
    EXPORT_GL("RGBA", GL_RGBA);
    EXPORT_GL("R8", GL_R8);
    EXPORT_GL("RG8", GL_RG8);
    EXPORT_GL("RGB8", GL_RGB8);
    EXPORT_GL("RGBA8", GL_RGBA8);
    EXPORT_GL("RGBA16F", GL_RGBA16F);
    EXPORT_GL("RGBA32F", GL_RGBA32F);
    EXPORT_GL("DEPTH_COMPONENT", GL_DEPTH_COMPONENT);
    EXPORT_GL("DEPTH_COMPONENT24", GL_DEPTH_COMPONENT24);
    EXPORT_GL("DEPTH_STENCIL", GL_DEPTH_STENCIL);
    EXPORT_GL("DEPTH24_STENCIL8", GL_DEPTH24_STENCIL8);

    EXPORT_GL("FRAMEBUFFER", GL_FRAMEBUFFER);
    EXPORT_GL("READ_FRAMEBUFFER", GL_READ_FRAMEBUFFER);
    EXPORT_GL("DRAW_FRAMEBUFFER", GL_DRAW_FRAMEBUFFER);
    EXPORT_GL("RENDERBUFFER", GL_RENDERBUFFER);
    EXPORT_GL("COLOR_ATTACHMENT0", GL_COLOR_ATTACHMENT0);
    EXPORT_GL("COLOR_ATTACHMENT1", GL_COLOR_ATTACHMENT1);
    EXPORT_GL("DEPTH_ATTACHMENT", GL_DEPTH_ATTACHMENT);
    EXPORT_GL("STENCIL_ATTACHMENT", GL_STENCIL_ATTACHMENT);
    EXPORT_GL("DEPTH_STENCIL_ATTACHMENT", GL_DEPTH_STENCIL_ATTACHMENT);
    EXPORT_GL("FRAMEBUFFER_COMPLETE", GL_FRAMEBUFFER_COMPLETE);

    EXPORT_GL("UNPACK_ALIGNMENT", GL_UNPACK_ALIGNMENT);
    EXPORT_GL("PACK_ALIGNMENT", GL_PACK_ALIGNMENT);
    EXPORT_GL("VENDOR", GL_VENDOR);
    EXPORT_GL("RENDERER", GL_RENDERER);
    EXPORT_GL("VERSION", GL_VERSION);
    EXPORT_GL("SHADING_LANGUAGE_VERSION", GL_SHADING_LANGUAGE_VERSION);
    return 0;
}
