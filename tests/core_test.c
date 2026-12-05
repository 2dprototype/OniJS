#include "oni_canvas.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

static void save(Pixmap *pm, const char *path) {
    uint8_t *buf = malloc((size_t)pm->w * pm->h * 4);
    pixmap_read_straight(pm, 0, 0, pm->w, pm->h, buf);
    stbi_write_png(path, pm->w, pm->h, 4, buf, pm->w * 4);
    free(buf);
}
static ColorF col(const char *s) { ColorF c = {0,0,0,1}; css_parse_color(s, &c); return c; }

int main(void) {
    Pixmap *pm = pixmap_new(800, 600);
    Canvas2D c; c2d_init(&c, pm);
    DrawState *st = &c.st;
    style_set_color(&st->fill, col("#f4f1ea")); c2d_fill_rect(&c, 0, 0, 800, 600);

    /* 1. rects + alpha */
    style_set_color(&st->fill, col("#e63946")); c2d_fill_rect(&c, 30, 30, 120, 80);
    style_set_color(&st->fill, col("rgba(29,53,87,0.6)")); c2d_fill_rect(&c, 90, 60, 120, 80);

    /* 2. circle w/ radial gradient */
    { double v[6] = {300,100,5,300,100,60}; Gradient *g = gradient_new(GRAD_RADIAL, v);
      gradient_add_stop(g, 0, col("#ffd166")); gradient_add_stop(g, 1, col("#ef476f"));
      style_set_gradient(&st->fill, g); gradient_release(g);
      Path p; path_init(&p); path_arc(&p, 300, 100, 60, 0, 6.2831853, false); c2d_fill_path(&c, &p, FILL_NONZERO); path_free(&p); }

    /* 3. linear gradient rounded rect */
    { double v[4] = {400,40,560,160}; Gradient *g = gradient_new(GRAD_LINEAR, v);
      gradient_add_stop(g, 0, col("#06d6a0")); gradient_add_stop(g, 1, col("#118ab2"));
      style_set_gradient(&st->fill, g); gradient_release(g);
      Path p; path_init(&p); double r[8] = {20,20,20,20,20,20,20,20}; path_round_rect(&p, 400, 40, 160, 120, r);
      c2d_fill_path(&c, &p, FILL_NONZERO); path_free(&p); }

    /* 4. strokes: joins and caps */
    style_set_color(&st->stroke, col("#222"));
    st->ss.width = 14;
    int joins[3] = {JOIN_MITER, JOIN_ROUND, JOIN_BEVEL}; int caps[3] = {CAP_BUTT, CAP_ROUND, CAP_SQUARE};
    for (int i = 0; i < 3; i++) {
        st->ss.join = joins[i]; st->ss.cap = caps[i];
        Path p; path_init(&p); double x = 40 + i * 120;
        path_move_to(&p, x, 260); path_line_to(&p, x + 40, 190); path_line_to(&p, x + 80, 260);
        c2d_stroke_path(&c, &p); path_free(&p);
    }
    /* 5. dashed curve */
    st->ss.width = 4; st->ss.cap = CAP_ROUND; st->ss.join = JOIN_ROUND;
    { double d[2] = {1, 10}; c2d_set_line_dash(&c, d, 2); }
    style_set_color(&st->stroke, col("#e76f51"));
    { Path p; path_init(&p); path_move_to(&p, 420, 260); path_cubic_to(&p, 470, 150, 560, 340, 640, 200); c2d_stroke_path(&c, &p); path_free(&p); }
    { double d[2] = {18, 10}; c2d_set_line_dash(&c, d, 2); st->ss.cap = CAP_BUTT; st->ss.width = 6; style_set_color(&st->stroke, col("#264653")); }
    { Path p; path_init(&p); path_arc(&p, 700, 100, 50, 0, 6.2831853, false); c2d_stroke_path(&c, &p); path_free(&p); }
    c2d_set_line_dash(&c, NULL, 0);

    /* 6. clip with circle + text */
    c2d_save(&c);
    { Path p; path_init(&p); path_arc(&p, 150, 400, 90, 0, 6.2831853, false); c2d_clip_path(&c, &p, FILL_NONZERO); path_free(&p); }
    style_set_color(&st->fill, col("#8338ec")); c2d_fill_rect(&c, 50, 300, 200, 100);
    style_set_color(&st->fill, col("#ffbe0b")); c2d_fill_rect(&c, 50, 400, 200, 100);
    c2d_restore(&c);

    /* 7. text */
    c2d_set_font(&c, "bold 36px sans-serif"); style_set_color(&st->fill, col("#1b1b1b"));
    c2d_fill_text(&c, "OniJS canvas", 300, 330, 0, false);
    c2d_set_font(&c, "italic 20px Arial"); style_set_color(&st->fill, col("#555"));
    c2d_fill_text(&c, "Exact-area antialiasing, 100% software.", 300, 365, 0, false);
    c2d_save(&c); st->ctm = mat_mul(st->ctm, (Mat){ cos(0.3), sin(0.3), -sin(0.3), cos(0.3), 320, 440 });
    c2d_set_font(&c, "28px sans-serif"); style_set_color(&st->fill, col("#d00"));
    c2d_fill_text(&c, "rotated text", 0, 0, 0, false); c2d_restore(&c);

    /* 8. shadow */
    st->shadow_color = col("rgba(0,0,0,0.5)"); st->shadow_blur = 16; st->shadow_ox = 6; st->shadow_oy = 8;
    style_set_color(&st->fill, col("#3a86ff")); c2d_fill_rect(&c, 600, 330, 140, 100);
    st->shadow_color.a = 0; st->shadow_blur = 0; st->shadow_ox = st->shadow_oy = 0;

    /* 9. composite ops (multiply / xor) */
    style_set_color(&st->fill, col("#ff0")); c2d_fill_rect(&c, 480, 460, 100, 100);
    st->op = OP_MULTIPLY; style_set_color(&st->fill, col("#0ff")); c2d_fill_rect(&c, 520, 490, 100, 100);
    st->op = OP_XOR; style_set_color(&st->fill, col("#f0f")); c2d_fill_rect(&c, 660, 460, 100, 100);
    st->op = OP_SOURCE_OVER; 

    /* 10. thin AA lines */
    st->ss.width = 1; style_set_color(&st->stroke, col("#000"));
    for (int i = 0; i < 12; i++) { Path p; path_init(&p); path_move_to(&p, 260, 480 + i * 8); path_line_to(&p, 440, 480 + i * 8 + i * 2.5); c2d_stroke_path(&c, &p); path_free(&p); }

    save(pm, "/tmp/core_test.png");
    printf("ok\n");
    return 0;
}
