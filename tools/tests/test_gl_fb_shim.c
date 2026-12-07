#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FB_W 800
#define FB_H 480

#define GL_TEXTURE_2D        0x0de1u
#define GL_RGBA              0x1908u
#define GL_UNSIGNED_BYTE     0x1401u
#define GL_UNSIGNED_SHORT    0x1403u
#define GL_FLOAT             0x1406u
#define GL_TRIANGLES         4u
#define GL_TRIANGLE_STRIP    5u
#define GL_VERTEX_SHADER     0x8b31u
#define GL_FRAGMENT_SHADER   0x8b30u
#define GL_TEXTURE_WRAP_S    0x2802u
#define GL_TEXTURE_WRAP_T    0x2803u
#define GL_REPEAT            0x2901
#define GL_CLAMP_TO_EDGE     0x812F
#define GL_BLEND             0x0be2u
#define GL_COLOR_BUFFER_BIT  0x4000u
#define GL_FRAMEBUFFER       0x8d40u
#define GL_COLOR_ATTACHMENT0 0x8ce0u

void gl_fb_shim_test_reset(void);
const uint32_t *gl_fb_shim_test_backbuf(void);
const uint32_t *gl_fb_shim_test_tex_pixels(uint32_t tex_id, int *w, int *h);
void glViewport(int x, int y, int width, int height);
void glClearColor(float r, float g, float b, float a);
void glClear(uint32_t mask);
void glEnable(uint32_t cap);
void glDisable(uint32_t cap);
void glBlendFunc(uint32_t sfactor, uint32_t dfactor);
void glBlendFuncSeparate(uint32_t sr, uint32_t dr, uint32_t sa, uint32_t da);
void glGenFramebuffers(int n, uint32_t *fbos);
void glBindFramebuffer(uint32_t target, uint32_t fbo);
void glFramebufferTexture2D(uint32_t target, uint32_t att, uint32_t textarget,
                            uint32_t tex, int level);
uint32_t glCreateShader(uint32_t type);
void glShaderSource(uint32_t s, int count, const char **str, const int *len);
void glCompileShader(uint32_t s);
uint32_t glCreateProgram(void);
void glAttachShader(uint32_t p, uint32_t s);
void glLinkProgram(uint32_t p);
void glUseProgram(uint32_t p);
void glEnableVertexAttribArray(uint32_t idx);
void glDisableVertexAttribArray(uint32_t idx);
void glVertexAttribPointer(uint32_t idx, int size, uint32_t type,
                           uint8_t norm, int stride, const void *ptr);
int glGetUniformLocation(uint32_t p, const char *name);
void glUniform1f(int loc, float v0);
void glUniform2f(int loc, float v0, float v1);
void glUniform1i(int loc, int v0);
void glUniform4f(int loc, float x, float y, float z, float w);
void glUniformMatrix4fv(int loc, int count, uint8_t trans, const float *v);
void glGenTextures(int n, uint32_t *tex);
void glBindTexture(uint32_t target, uint32_t tex);
void glTexParameteri(uint32_t target, uint32_t pname, int param);
void glTexImage2D(uint32_t target, int level, int intfmt, int w, int h,
                  int border, uint32_t fmt, uint32_t type, const void *data);
void glDrawArrays(uint32_t mode, int first, int count);
void glDrawElements(uint32_t mode, int count, uint32_t type, const void *indices);

static uint32_t make_program(const char *fs_src) {
    uint32_t sh = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(sh, 1, &fs_src, NULL);
    glCompileShader(sh);
    uint32_t prog = glCreateProgram();
    glAttachShader(prog, sh);
    glLinkProgram(prog);
    glUseProgram(prog);
    glUniform1i(2, 0); /* s_texture = unit 0 */
    return prog;
}

static void draw_uv_quad(int x, int y, int w, int h,
                         float u0, float v0, float u1, float v1) {
    /* Top-down backbuffer rows [y, y+h): gl_y = 480 - (y+h) .. 480 - y */
    glViewport(x, 480 - (y + h), w, h);
    float pos[8] = {
        -1.0f,  1.0f, /* top-left */
         1.0f,  1.0f, /* top-right */
        -1.0f, -1.0f, /* bot-left */
         1.0f, -1.0f, /* bot-right */
    };
    float uv[8] = {
        u0, v0,
        u1, v0,
        u0, v1,
        u1, v1,
    };
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, 0, 0, uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static uint32_t upload_checker_2x2(void) {
    static const uint32_t checker[4] = {
        0xff0000ffu, 0xff00ff00u, /* row 0: RED, GREEN */
        0xffff0000u, 0xffffffffu, /* row 1: BLUE, WHITE */
    };
    uint32_t tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 2, 2, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, checker);
    return tex;
}

static void test_baseline_clear(void) {
    gl_fb_shim_test_reset();
    glViewport(0, 0, 800, 480);
    glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    const uint32_t *bb = gl_fb_shim_test_backbuf();
    assert(bb[0] == 0xff0000ffu); /* RGBA red */

    int tw = -1, th = -1;
    assert(gl_fb_shim_test_tex_pixels(0, &tw, &th) == NULL);
    assert(tw == 0 && th == 0);
}

static void test_tex_wrap_repeat(void) {
    gl_fb_shim_test_reset();
    make_program("uniform sampler2D s_texture;");
    upload_checker_2x2();
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    /* 4x4 quad with UVs [-1.0, 1.0] spans 2 full periods including negative UVs */
    draw_uv_quad(0, 0, 4, 4, -1.0f, -1.0f, 1.0f, 1.0f);
    const uint32_t *bb = gl_fb_shim_test_backbuf();

    const uint32_t RED   = 0xff0000ffu;
    const uint32_t GREEN = 0xff00ff00u;
    const uint32_t BLUE  = 0xffff0000u;
    const uint32_t WHITE = 0xffffffffu;

    assert(bb[0 * FB_W + 0] == RED);
    assert(bb[0 * FB_W + 2] == bb[0 * FB_W + 0]);
    assert(bb[2 * FB_W + 0] == bb[0 * FB_W + 0]);
    assert(bb[2 * FB_W + 2] == bb[0 * FB_W + 0]);

    assert(bb[0 * FB_W + 1] == GREEN);
    assert(bb[0 * FB_W + 3] == GREEN);
    assert(bb[2 * FB_W + 1] == GREEN);
    assert(bb[2 * FB_W + 3] == GREEN);

    assert(bb[1 * FB_W + 0] == BLUE);
    assert(bb[1 * FB_W + 2] == BLUE);
    assert(bb[3 * FB_W + 0] == BLUE);
    assert(bb[3 * FB_W + 2] == BLUE);

    assert(bb[1 * FB_W + 1] == WHITE);
    assert(bb[1 * FB_W + 3] == WHITE);
    assert(bb[3 * FB_W + 1] == WHITE);
    assert(bb[3 * FB_W + 3] == WHITE);

    /* Large UVs > 10.0: [0.0, 12.0] across 24x4 quad (12 full periods, 1 texel/px) */
    glClear(GL_COLOR_BUFFER_BIT);
    draw_uv_quad(0, 0, 24, 4, 0.0f, 0.0f, 12.0f, 2.0f);
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 24; x++) {
            uint32_t exp_c = ((y & 1) == 0) ? ((x & 1) == 0 ? RED : GREEN)
                                            : ((x & 1) == 0 ? BLUE : WHITE);
            assert(bb[y * FB_W + x] == exp_c);
        }
    }

    /* Extreme large UV on wide texture (20.0 * 2048 * 65536 > INT32_MAX) */
    uint32_t *wide = (uint32_t *)malloc(2048u * 2u * sizeof(uint32_t));
    assert(wide != NULL);
    for (int x = 0; x < 2048; x++) {
        wide[x]        = (x & 1) ? GREEN : RED;
        wide[2048 + x] = (x & 1) ? WHITE : BLUE;
    }
    uint32_t wide_tex = 0;
    glGenTextures(1, &wide_tex);
    glBindTexture(GL_TEXTURE_2D, wide_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 2048, 2, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, wide);
    free(wide);

    glClear(GL_COLOR_BUFFER_BIT);
    /* u in [20.0, 20.0 + 4/2048]: 1 texel/px starting at texel 20*2048 = 40960 -> 0 */
    draw_uv_quad(0, 0, 4, 4, 20.0f, 20.0f, 20.0f + 4.0f / 2048.0f, 22.0f);
    assert(bb[0 * FB_W + 0] == RED);
    assert(bb[0 * FB_W + 1] == GREEN);
    assert(bb[0 * FB_W + 2] == RED);
    assert(bb[0 * FB_W + 3] == GREEN);
    assert(bb[1 * FB_W + 0] == BLUE);
    assert(bb[1 * FB_W + 1] == WHITE);
}

static void test_tex_wrap_clamp_to_edge(void) {
    gl_fb_shim_test_reset();
    make_program("uniform sampler2D s_texture;");
    /* Omit glTexParameteri first to verify default is GL_CLAMP_TO_EDGE */
    upload_checker_2x2();

    const uint32_t RED   = 0xff0000ffu;
    const uint32_t GREEN = 0xff00ff00u;
    const uint32_t BLUE  = 0xffff0000u;
    const uint32_t WHITE = 0xffffffffu;
    const uint32_t *bb = gl_fb_shim_test_backbuf();

    /* UVs [0.0, 2.0] on 4x4 quad: right/bottom halves (> 1.0) clamp to edge texels */
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    draw_uv_quad(0, 0, 4, 4, 0.0f, 0.0f, 2.0f, 2.0f);
    assert(bb[0 * FB_W + 0] == RED);
    assert(bb[0 * FB_W + 1] == GREEN);
    assert(bb[0 * FB_W + 2] == GREEN);
    assert(bb[0 * FB_W + 3] == GREEN);
    assert(bb[1 * FB_W + 0] == BLUE);
    assert(bb[1 * FB_W + 1] == WHITE);
    assert(bb[2 * FB_W + 0] == BLUE);
    assert(bb[3 * FB_W + 3] == WHITE);

    /* Explicit GL_CLAMP_TO_EDGE with negative & >1 UVs [-1.0, 1.0] */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glClear(GL_COLOR_BUFFER_BIT);
    draw_uv_quad(0, 0, 4, 4, -1.0f, -1.0f, 1.0f, 1.0f);
    assert(bb[0 * FB_W + 0] == RED);
    assert(bb[0 * FB_W + 1] == RED);
    assert(bb[0 * FB_W + 2] == RED);
    assert(bb[0 * FB_W + 3] == GREEN);
    assert(bb[1 * FB_W + 0] == RED);
    assert(bb[2 * FB_W + 0] == RED);
    assert(bb[3 * FB_W + 0] == BLUE);
    assert(bb[3 * FB_W + 3] == WHITE);
}

static void test_tex_wrap_mixed_and_font(void) {
    gl_fb_shim_test_reset();
    make_program("uniform sampler2D s_texture;");
    upload_checker_2x2();
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    const uint32_t RED   = 0xff0000ffu;
    const uint32_t GREEN = 0xff00ff00u;
    const uint32_t BLUE  = 0xffff0000u;
    const uint32_t WHITE = 0xffffffffu;
    const uint32_t *bb = gl_fb_shim_test_backbuf();

    /* S repeats, T clamps */
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    draw_uv_quad(0, 0, 4, 4, -1.0f, -1.0f, 1.0f, 1.0f);
    assert(bb[0 * FB_W + 0] == RED);
    assert(bb[0 * FB_W + 1] == GREEN);
    assert(bb[0 * FB_W + 2] == RED);
    assert(bb[0 * FB_W + 3] == GREEN);
    assert(bb[2 * FB_W + 0] == RED);
    assert(bb[2 * FB_W + 1] == GREEN);
    assert(bb[3 * FB_W + 0] == BLUE);
    assert(bb[3 * FB_W + 1] == WHITE);

    /* PROG_FONT honors GL_REPEAT */
    make_program("uniform vec4 fgColor;");
    glUniform4f(5, 1.0f, 1.0f, 1.0f, 1.0f);
    static const uint32_t font_alpha[4] = {
        0xff000000u, 0x00000000u,
        0x00000000u, 0xff000000u,
    };
    uint32_t ftex = 0;
    glGenTextures(1, &ftex);
    glBindTexture(GL_TEXTURE_2D, ftex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 2, 2, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, font_alpha);
    glClear(GL_COLOR_BUFFER_BIT);
    draw_uv_quad(0, 0, 4, 4, -1.0f, -1.0f, 1.0f, 1.0f);
    assert(bb[0 * FB_W + 0] == 0xffffffffu);
    assert(bb[0 * FB_W + 1] == 0x00ffffffu);
    assert(bb[0 * FB_W + 2] == 0xffffffffu);
    assert(bb[2 * FB_W + 2] == 0xffffffffu);
    assert(bb[3 * FB_W + 3] == 0xffffffffu);
}

static void test_rotated_quad_and_degenerate(void) {
    const uint32_t BLACK = 0xff000000u;
    const uint32_t RED   = 0xff0000ffu;
    const uint32_t GREEN = 0xff00ff00u;
    const uint32_t BLUE  = 0xffff0000u;
    const uint32_t WHITE = 0xffffffffu;

    /* 1. 45-degree rotated 40x40 solid red quad centered at (400, 240). */
    gl_fb_shim_test_reset();
    make_program("uniform vec4 fillColor;");
    glUniform4f(6, 1.0f, 0.0f, 0.0f, 1.0f);
    glViewport(0, 0, FB_W, FB_H);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const float c45 = 0.70710678f;
    const float s45 = 0.70710678f;
    float mvp45[16] = {
         c45 * (2.0f / FB_W),  s45 * (2.0f / FB_H), 0.0f, 0.0f,
        -s45 * (2.0f / FB_W),  c45 * (2.0f / FB_H), 0.0f, 0.0f,
         0.0f,                 0.0f,                1.0f, 0.0f,
         0.0f,                 0.0f,                0.0f, 1.0f,
    };
    glUniformMatrix4fv(1, 1, 0, mvp45);

    float pos40[8] = {
        -20.0f,  20.0f,
         20.0f,  20.0f,
        -20.0f, -20.0f,
         20.0f, -20.0f,
    };
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos40);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    const uint32_t *bb = gl_fb_shim_test_backbuf();
    assert(bb[240 * FB_W + 400] == RED);
    assert(bb[220 * FB_W + 400] == RED);
    assert(bb[260 * FB_W + 400] == RED);
    assert(bb[240 * FB_W + 380] == RED);
    assert(bb[240 * FB_W + 420] == RED);
    /* AABB corners outside the 45-degree diamond must stay black */
    assert(bb[214 * FB_W + 374] == BLACK);
    assert(bb[214 * FB_W + 425] == BLACK);
    assert(bb[265 * FB_W + 374] == BLACK);
    assert(bb[265 * FB_W + 425] == BLACK);

    /* 2a. 90-degree rotated textured quad via GL_TRIANGLE_STRIP */
    gl_fb_shim_test_reset();
    make_program("uniform sampler2D s_texture;");
    upload_checker_2x2();
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    float mvp90[16] = {
         0.0f, 1.0f, 0.0f, 0.0f,
        -1.0f, 0.0f, 0.0f, 0.0f,
         0.0f, 0.0f, 1.0f, 0.0f,
         0.0f, 0.0f, 0.0f, 1.0f,
    };
    glUniformMatrix4fv(1, 1, 0, mvp90);
    draw_uv_quad(10, 10, 4, 4, 0.0f, 0.0f, 1.0f, 1.0f);
    /* CCW 90deg moves TR(GREEN)->TL, BR(WHITE)->TR, TL(RED)->BL, BL(BLUE)->BR */
    assert(bb[10 * FB_W + 10] == GREEN);
    assert(bb[10 * FB_W + 13] == WHITE);
    assert(bb[13 * FB_W + 10] == RED);
    assert(bb[13 * FB_W + 13] == BLUE);

    /* 2b. 90-degree rotated textured quad via GL_TRIANGLES glDrawElements (cyclic quad {0,1,2,0,2,3}) */
    glClear(GL_COLOR_BUFFER_BIT);
    float pos_cyclic[8] = {
        -1.0f,  1.0f, /* 0: TL */
         1.0f,  1.0f, /* 1: TR */
         1.0f, -1.0f, /* 2: BR */
        -1.0f, -1.0f, /* 3: BL */
    };
    float uv_cyclic[8] = {
        0.0f, 0.0f,
        1.0f, 0.0f,
        1.0f, 1.0f,
        0.0f, 1.0f,
    };
    uint16_t idx6[6] = { 0, 1, 2, 0, 2, 3 };
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos_cyclic);
    glVertexAttribPointer(1, 2, GL_FLOAT, 0, 0, uv_cyclic);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);
    assert(bb[10 * FB_W + 10] == GREEN);
    assert(bb[10 * FB_W + 13] == WHITE);
    assert(bb[13 * FB_W + 10] == RED);
    assert(bb[13 * FB_W + 13] == BLUE);

    /* 2c. 45-degree rotated quad via GL_TRIANGLES glDrawElements verifies exact {0,1,2}+{0,2,3} topology */
    make_program("uniform vec4 fillColor;");
    glUniform4f(6, 0.0f, 1.0f, 0.0f, 1.0f);
    glViewport(0, 0, FB_W, FB_H);
    glClear(GL_COLOR_BUFFER_BIT);
    glUniformMatrix4fv(1, 1, 0, mvp45);
    float pos40_cyclic[8] = {
        -20.0f,  20.0f, /* 0: top-left before rot -> left after 45 CCW */
         20.0f,  20.0f, /* 1: top-right before rot -> top after 45 CCW */
         20.0f, -20.0f, /* 2: bot-right before rot -> right after 45 CCW */
        -20.0f, -20.0f, /* 3: bot-left before rot -> bot after 45 CCW */
    };
    glDisableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos40_cyclic);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);
    assert(bb[240 * FB_W + 400] == GREEN);
    /* Point in triangle (0,2,3) far from (0,1,2) and far from strip's (1,3,2): near bottom-left side */
    assert(bb[252 * FB_W + 392] == GREEN);
    /* Point in triangle (0,1,2) far from (0,2,3): near top-right side */
    assert(bb[228 * FB_W + 408] == GREEN);
    assert(bb[214 * FB_W + 374] == BLACK);

    /* 3. Collinear / zero-area quad + out-of-bounds rotated quad modify 0 pixels without crash */
    gl_fb_shim_test_reset();
    make_program("uniform vec4 fillColor;");
    glUniform4f(6, 1.0f, 1.0f, 1.0f, 1.0f);
    glViewport(0, 0, FB_W, FB_H);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    float pos_collinear[8] = {
        -0.5f, -0.5f,
         0.0f,  0.0f,
         0.25f, 0.25f,
         0.5f,  0.5f,
    };
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos_collinear);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);

    /* Out-of-bounds rotated quad at (1200, 240) */
    float mvp_oob[16] = {
         c45 * (2.0f / FB_W),  s45 * (2.0f / FB_H), 0.0f, 0.0f,
        -s45 * (2.0f / FB_W),  c45 * (2.0f / FB_H), 0.0f, 0.0f,
         0.0f,                 0.0f,                1.0f, 0.0f,
         2.0f,                 0.0f,                0.0f, 1.0f,
    };
    glUniformMatrix4fv(1, 1, 0, mvp_oob);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos40);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    for (int i = 0; i < FB_W * FB_H; i++) {
        assert(bb[i] == BLACK);
    }

    /* 4. Translucent rotated quad: no double-blending and no crack along shared diagonal */
    gl_fb_shim_test_reset();
    make_program("uniform vec4 fillColor;");
    glUniform4f(6, 1.0f, 0.0f, 0.0f, 0.5f); /* r=255, a=128 */
    glEnable(GL_BLEND);
    glViewport(0, 0, FB_W, FB_H);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    /* Diamond with exact diagonal along py=240 (pixel centers at y=240.5) */
    float pos_seam[8] = {
        (400.5f / 400.0f) - 1.0f, 1.0f - (220.5f / 240.0f), /* 0: top    (400.5, 220.5) */
        (420.5f / 400.0f) - 1.0f, 1.0f - (240.5f / 240.0f), /* 1: right  (420.5, 240.5) */
        (380.5f / 400.0f) - 1.0f, 1.0f - (240.5f / 240.0f), /* 2: left   (380.5, 240.5) */
        (400.5f / 400.0f) - 1.0f, 1.0f - (260.5f / 240.0f), /* 3: bottom (400.5, 260.5) */
    };
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos_seam);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    const uint32_t BLEND_RED = 0xff000080u; /* div255(255 * 128) = 128 */
    /* Every pixel along the horizontal diagonal y=240 inside diamond must be single-blended */
    for (int px = 381; px <= 419; px++) {
        assert(bb[240 * FB_W + px] == BLEND_RED);
    }
    /* Every pixel in the entire framebuffer must be either BLACK or single-blended BLEND_RED */
    for (int i = 0; i < FB_W * FB_H; i++) {
        assert(bb[i] == BLACK || bb[i] == BLEND_RED);
    }

    /* Also test 30-deg rotated translucent quad for clean interior & zero double-blends */
    glClear(GL_COLOR_BUFFER_BIT);
    const float c30 = 0.86602540f;
    const float s30 = 0.5f;
    float mvp30[16] = {
         c30 * (2.0f / FB_W),  s30 * (2.0f / FB_H), 0.0f, 0.0f,
        -s30 * (2.0f / FB_W),  c30 * (2.0f / FB_H), 0.0f, 0.0f,
         0.0f,                 0.0f,                1.0f, 0.0f,
         0.0f,                 0.0f,                0.0f, 1.0f,
    };
    glUniformMatrix4fv(1, 1, 0, mvp30);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos40);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    assert(bb[240 * FB_W + 400] == BLEND_RED);
    for (int i = 0; i < FB_W * FB_H; i++) {
        assert(bb[i] == BLACK || bb[i] == BLEND_RED);
    }

    /* 5. Rotated PROG_FONT quad + rotated PROG_TEX_SKIN with GL_REPEAT + single 3-vtx triangle + partial OOB clip */
    gl_fb_shim_test_reset();
    make_program("uniform vec4 fgColor;");
    glUniform4f(5, 0.0f, 1.0f, 0.0f, 1.0f);
    static const uint32_t font_2x2[4] = {
        0xff000000u, 0x00000000u,
        0xff000000u, 0xff000000u,
    };
    uint32_t ftex = 0;
    glGenTextures(1, &ftex);
    glBindTexture(GL_TEXTURE_2D, ftex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 2, 2, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, font_2x2);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUniformMatrix4fv(1, 1, 0, mvp90);
    draw_uv_quad(20, 20, 4, 4, -1.0f, -1.0f, 1.0f, 1.0f);
    /* Top-right texel (1,0) had alpha=0 -> moved to TL (20,20) by 90 CCW */
    assert(bb[20 * FB_W + 20] == 0x0000ff00u);
    assert(bb[20 * FB_W + 23] == 0xff00ff00u);
    assert(bb[23 * FB_W + 20] == 0xff00ff00u);

    /* Single 3-vertex triangle (GL_TRIANGLES, count=3) & partially offscreen clip */
    make_program("uniform vec4 fillColor;");
    glUniform4f(6, 0.0f, 0.0f, 1.0f, 1.0f); /* BLUE */
    glViewport(0, 0, FB_W, FB_H);
    glClear(GL_COLOR_BUFFER_BIT);
    float tri3[6] = {
        -1.05f,  1.05f, /* offscreen top-left */
        -0.90f,  1.05f,
        -1.05f,  0.90f,
    };
    glDisableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, tri3);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    assert(bb[0 * FB_W + 0] == BLUE);
    assert(bb[40 * FB_W + 40] == BLACK);
}

static void draw_ndc_full_quad(void) {
    static const float pos[8] = {
        -1.0f,  1.0f,
         1.0f,  1.0f,
        -1.0f, -1.0f,
         1.0f, -1.0f,
    };
    static const float uv[8] = {
        0.0f, 0.0f,
        1.0f, 0.0f,
        0.0f, 1.0f,
        1.0f, 1.0f,
    };
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, 0, 0, uv);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void test_blend_func_separate(void) {
    gl_fb_shim_test_reset();

    uint32_t fbo_tex = 0, fbo = 0;
    glGenTextures(1, &fbo_tex);
    glBindTexture(GL_TEXTURE_2D, fbo_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 8, 8, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, fbo_tex, 0);
    glViewport(0, 0, 8, 8);

    /* 1. IGDT FBO blend: SRC_ALPHA, ONE_MINUS_SRC_ALPHA, ONE, ONE */
    glClearColor(0.0f, 0.0f, 0.0f, 0.5f); /* ba = 128 */
    glClear(GL_COLOR_BUFFER_BIT);

    make_program("uniform vec4 fillColor;");
    glUniform4f(6, 1.0f, 0.0f, 0.0f, 0.5f); /* r=255, a=128 */
    glEnable(GL_BLEND);
    glBlendFuncSeparate(0x0302u, 0x0303u, 0x0001u, 0x0001u);
    draw_ndc_full_quad();

    int tw = 0, th = 0;
    const uint32_t *px = gl_fb_shim_test_tex_pixels(fbo_tex, &tw, &th);
    assert(px != NULL && tw == 8 && th == 8);
    for (int i = 0; i < tw * th; i++) {
        uint32_t r = px[i] & 0xffu;
        uint32_t g = (px[i] >> 8) & 0xffu;
        uint32_t b = (px[i] >> 16) & 0xffu;
        uint32_t oa = px[i] >> 24;
        assert(r == 128u && g == 0u && b == 0u);
        assert(oa == 255u); /* 128 + 128 clamped to 255, NOT 192 */
    }

    /* 2. Saturation at 255 without 8-bit wrap: a=200 over ba=200 */
    glClearColor(0.0f, 0.0f, 0.0f, 200.0f / 255.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUniform4f(6, 0.0f, 1.0f, 0.0f, 200.0f / 255.0f);
    draw_ndc_full_quad();
    for (int i = 0; i < tw * th; i++) {
        uint32_t g = (px[i] >> 8) & 0xffu;
        uint32_t oa = px[i] >> 24;
        assert(g == 200u);
        assert(oa == 255u);
    }

    /* 3. glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA) on alpha */
    glClearColor(0.0f, 0.0f, 0.0f, 0.5f); /* ba = 128 */
    glClear(GL_COLOR_BUFFER_BIT);
    glBlendFunc(0x0302u, 0x0303u);
    glUniform4f(6, 1.0f, 0.0f, 0.0f, 0.5f); /* a = 128 */
    draw_ndc_full_quad();
    for (int i = 0; i < tw * th; i++) {
        uint32_t r = px[i] & 0xffu;
        uint32_t oa = px[i] >> 24;
        assert(r == 128u);
        assert(oa == 128u); /* div255(128*128 + 128*127) */
    }

    /* 4. glBlendFuncSeparate(SRC_ALPHA, ONE_MINUS_SRC_ALPHA, ONE, ZERO) -> oa == a */
    glClearColor(0.0f, 0.0f, 0.0f, 0.5f); /* ba = 128 */
    glClear(GL_COLOR_BUFFER_BIT);
    glBlendFuncSeparate(0x0302u, 0x0303u, 0x0001u, 0x0000u);
    glUniform4f(6, 0.0f, 0.0f, 1.0f, 64.0f / 255.0f); /* a = 64 */
    draw_ndc_full_quad();
    assert((px[0] & 0xffu) == 0u && ((px[0] >> 16) & 0xffu) == 64u);
    assert((px[0] >> 24) == 64u);

    /* a == 0 under (SRC_ALPHA, ONE_MINUS_SRC_ALPHA, ONE, ZERO) must overwrite alpha to 0 */
    glClearColor(1.0f, 0.0f, 0.0f, 0.5f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUniform4f(6, 0.0f, 0.0f, 0.0f, 0.0f);
    draw_ndc_full_quad();
    assert(px[0] == 0x000000ffu); /* RGB preserved, alpha = 0 */

    /* 5. Textured quad (PROG_TEX_SKIN) & rotated quad (draw_triangle_affine) with ONE, ONE alpha */
    uint32_t src_tex = 0;
    const uint32_t tex_half[4] = {
        0x800000ffu, 0x8000ff00u,
        0x80ff0000u, 0x80ffffffu,
    };
    glGenTextures(1, &src_tex);
    glBindTexture(GL_TEXTURE_2D, src_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 2, 2, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, tex_half);
    make_program("uniform sampler2D s_texture;");
    glClearColor(0.0f, 0.0f, 0.0f, 0.5f);
    glClear(GL_COLOR_BUFFER_BIT);
    glBlendFuncSeparate(0x0302u, 0x0303u, 0x0001u, 0x0001u);
    draw_ndc_full_quad();
    for (int i = 0; i < tw * th; i++) {
        assert((px[i] >> 24) == 255u);
    }

    /* Rotated solid quad in FBO using ONE, ONE alpha */
    make_program("uniform vec4 fillColor;");
    glUniform4f(6, 1.0f, 0.0f, 0.0f, 0.5f);
    glClearColor(0.0f, 0.0f, 0.0f, 0.5f);
    glClear(GL_COLOR_BUFFER_BIT);
    const float c45 = 0.70710678f;
    float mvp45_fbo[16] = {
         c45,  c45, 0.0f, 0.0f,
        -c45,  c45, 0.0f, 0.0f,
         0.0f, 0.0f, 1.0f, 0.0f,
         0.0f, 0.0f, 0.0f, 1.0f,
    };
    glUniformMatrix4fv(1, 1, 0, mvp45_fbo);
    glDisableVertexAttribArray(1);
    draw_ndc_full_quad();
    /* Center pixel (4, 4) is inside the rotated quad */
    assert(px[4 * 8 + 4] == 0xff000080u);

    /* 6. Additive RGB + alpha: glBlendFunc(GL_ONE, GL_ONE) even with a = 255 */
    glClearColor(64.0f / 255.0f, 32.0f / 255.0f, 0.0f, 0.5f);
    glClear(GL_COLOR_BUFFER_BIT);
    glBlendFunc(0x0001u, 0x0001u);
    glUniform4f(6, 100.0f / 255.0f, 255.0f / 255.0f, 10.0f / 255.0f, 1.0f);
    static const float identity_mvp[16] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f,
    };
    glUniformMatrix4fv(1, 1, 0, identity_mvp);
    draw_ndc_full_quad();
    assert((px[0] & 0xffu) == 164u);
    assert(((px[0] >> 8) & 0xffu) == 255u);
    assert(((px[0] >> 16) & 0xffu) == 10u);
    assert((px[0] >> 24) == 255u);
}

static void test_prog_blur_glow(void) {
    gl_fb_shim_test_reset();

    /* 1. 16x16 source texture with a single opaque white pixel at (8, 8) */
    uint32_t src_px[16 * 16];
    memset(src_px, 0, sizeof(src_px));
    src_px[8 * 16 + 8] = 0xffffffffu;
    uint32_t src_tex = 0;
    glGenTextures(1, &src_tex);
    glBindTexture(GL_TEXTURE_2D, src_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 16, 16, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, src_px);

    /* Destination 16x16 FBO */
    uint32_t dst_tex = 0, fbo = 0;
    glGenTextures(1, &dst_tex);
    glBindTexture(GL_TEXTURE_2D, dst_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 16, 16, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, dst_tex, 0);

    uint32_t prog = make_program(
        "uniform sampler2D texture; uniform vec2 textureSize;"
        "uniform mat4 kernel_data[30]; uniform float kernel_radius;");
    int loc_tex = glGetUniformLocation(prog, "texture");
    int loc_ts = glGetUniformLocation(prog, "textureSize");
    int loc_kr = glGetUniformLocation(prog, "kernel_radius");
    int loc_kd = glGetUniformLocation(prog, "kernel_data");
    assert(loc_tex == 2);
    assert(loc_ts == 7);
    assert(loc_kr == 8);
    assert(loc_kd == 9);
    assert(glGetUniformLocation(prog, "kernel_data[0]") == 9);

    glBindTexture(GL_TEXTURE_2D, src_tex);
    glUniform1i(loc_tex, 0);
    glUniform2f(loc_ts, 16.0f, 16.0f);
    glUniform1f(loc_kr, 2.0f);

    float kdata[30 * 16];
    memset(kdata, 0, sizeof(kdata));
    kdata[0] = 0.0625f; /* corner: w(1, 1) */
    kdata[1] = 0.125f;  /* cardinal: w(1, 0) */
    kdata[2] = 0.25f;   /* center: w(0, 0) */
    glUniformMatrix4fv(loc_kd, 1, 0, kdata);

    /* Render full-screen NDC quad via glDrawElements matching stock 0x3278e0.c */
    static const float pos_quad[12] = {
        -1.0f,  1.0f, 0.0f,
         1.0f,  1.0f, 0.0f,
         1.0f, -1.0f, 0.0f,
        -1.0f, -1.0f, 0.0f,
    };
    static const float uv_quad[8] = {
        0.0f, 1.0f,
        1.0f, 1.0f,
        1.0f, 0.0f,
        0.0f, 0.0f,
    };
    static const uint16_t idx6[6] = { 0, 1, 2, 0, 2, 3 };
    glViewport(0, 0, 16, 16);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, 0, 0, pos_quad);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, 0, 0, uv_quad);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);

    int tw = 0, th = 0;
    const uint32_t *px = gl_fb_shim_test_tex_pixels(dst_tex, &tw, &th);
    assert(px != NULL && tw == 16 && th == 16);

    /* Center (8,8) saturates to 255; cardinal (7,8) = 54; diagonal (7,7) = 27; corner (0,0) = 0 */
    assert(px[8 * 16 + 8] == 0xffffffffu);
    assert(px[8 * 16 + 7] == 0x36363636u);
    assert(px[8 * 16 + 9] == 0x36363636u);
    assert(px[7 * 16 + 8] == 0x36363636u);
    assert(px[9 * 16 + 8] == 0x36363636u);
    assert(px[7 * 16 + 7] == 0x1b1b1b1bu);
    assert(px[7 * 16 + 9] == 0x1b1b1b1bu);
    assert(px[9 * 16 + 7] == 0x1b1b1b1bu);
    assert(px[9 * 16 + 9] == 0x1b1b1b1bu);
    assert(px[0 * 16 + 0] == 0x00000000u);
    assert(px[15 * 16 + 15] == 0x00000000u);

    /* 2. IGDT GL_BLEND + (SRC_ALPHA, ONE_MINUS_SRC_ALPHA, ONE, ONE) preserves glow alpha in FBO */
    glEnable(GL_BLEND);
    glBlendFuncSeparate(0x0302u, 0x0303u, 0x0001u, 0x0001u);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);
    assert((px[8 * 16 + 8] >> 24) == 255u);
    assert((px[8 * 16 + 7] >> 24) == 54u);
    assert((px[7 * 16 + 7] >> 24) == 27u);
    assert(px[0 * 16 + 0] == 0x00000000u);
    glDisable(GL_BLEND);

    /* 3. Padded outer-halo sampling: 4x4 source lit at (0, 0) into padded 6x6 FBO */
    uint32_t edge_px[4 * 4];
    memset(edge_px, 0, sizeof(edge_px));
    edge_px[0] = 0xffffffffu;
    uint32_t edge_tex = 0, halo_tex = 0, halo_fbo = 0;
    glGenTextures(1, &edge_tex);
    glBindTexture(GL_TEXTURE_2D, edge_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 4, 4, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, edge_px);
    glGenTextures(1, &halo_tex);
    glBindTexture(GL_TEXTURE_2D, halo_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, 6, 6, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &halo_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, halo_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, halo_tex, 0);

    glBindTexture(GL_TEXTURE_2D, edge_tex);
    glUniform2f(loc_ts, 4.0f, 4.0f);
    glUniform1f(loc_kr, 2.0f);
    static const float uv_padded[8] = {
        -0.25f,  1.25f,
         1.25f,  1.25f,
         1.25f, -0.25f,
        -0.25f, -0.25f,
    };
    glViewport(0, 0, 6, 6);
    glClear(GL_COLOR_BUFFER_BIT);
    glVertexAttribPointer(1, 2, GL_FLOAT, 0, 0, uv_padded);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);

    const uint32_t *hpx = gl_fb_shim_test_tex_pixels(halo_tex, &tw, &th);
    assert(hpx != NULL && tw == 6 && th == 6);
    assert(hpx[1 * 6 + 1] == 0xffffffffu); /* source (0,0) */
    assert(hpx[0 * 6 + 1] == 0x36363636u); /* outer halo bottom row (sy < 0) */
    assert(hpx[1 * 6 + 0] == 0x36363636u); /* outer halo left col (sx < 0) */
    assert(hpx[0 * 6 + 0] == 0x1b1b1b1bu); /* outer halo diagonal corner */
    assert(hpx[5 * 6 + 5] == 0x00000000u);

    /* 4. Out-of-range kernel_radius safety: 99.0f clamps to 30, 0.0f & -5.0f pass through */
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glBindTexture(GL_TEXTURE_2D, src_tex);
    glUniform2f(loc_ts, 16.0f, 16.0f);
    glViewport(0, 0, 16, 16);
    glVertexAttribPointer(1, 2, GL_FLOAT, 0, 0, uv_quad);

    for (int i = 0; i < 30 * 16; i++) kdata[i] = 0.01f;
    glUniformMatrix4fv(loc_kd, 30, 0, kdata);
    glUniform1f(loc_kr, 99.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);
    assert(px[8 * 16 + 8] == 0xffffffffu);
    assert(px[0 * 16 + 0] == 0x04040404u); /* rad clamped to 30 reaches (0,0) from (8,8) */

    glUniform1f(loc_kr, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);
    assert(px[8 * 16 + 8] == 0xffffffffu);
    assert(px[8 * 16 + 7] == 0x00000000u);
    assert(px[0 * 16 + 0] == 0x00000000u);

    glUniform1f(loc_kr, -5.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);
    assert(px[8 * 16 + 8] == 0xffffffffu);
    assert(px[8 * 16 + 7] == 0x00000000u);
    assert(px[0 * 16 + 0] == 0x00000000u);

    volatile float zero_f = 0.0f;
    glUniform1f(loc_kr, zero_f / zero_f); /* NaN -> safe pass-through */
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);
    assert(px[8 * 16 + 8] == 0xffffffffu);
    assert(px[8 * 16 + 7] == 0x00000000u);

    /* 5. Non-unit textureSize step (8,8 on 16x16 texture -> 2-texel kernel step) */
    memset(kdata, 0, sizeof(kdata));
    kdata[0] = 0.0625f;
    kdata[1] = 0.125f;
    kdata[2] = 0.25f;
    glUniformMatrix4fv(loc_kd, 1, 0, kdata);
    glUniform2f(loc_ts, 8.0f, 8.0f);
    glUniform1f(loc_kr, 2.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, idx6);
    assert(px[8 * 16 + 8] == 0xffffffffu);
    assert(px[8 * 16 + 6] == 0x36363636u);
    assert(px[8 * 16 + 7] == 0x00000000u);
    assert(px[6 * 16 + 6] == 0x1b1b1b1bu);

    /* 6. Affine triangle path with PROG_BLUR */
    static const float tri_pos[9] = {
        -1.0f,  1.0f, 0.0f,
         1.0f,  1.0f, 0.0f,
         0.0f, -1.0f, 0.0f,
    };
    static const float tri_uv[6] = {
        0.0f, 1.0f,
        1.0f, 1.0f,
        0.5f, 0.0f,
    };
    glUniform2f(loc_ts, 16.0f, 16.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glVertexAttribPointer(0, 3, GL_FLOAT, 0, 0, tri_pos);
    glVertexAttribPointer(1, 2, GL_FLOAT, 0, 0, tri_uv);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    assert(px[8 * 16 + 8] == 0xffffffffu);
    assert(px[8 * 16 + 7] == 0x36363636u);
    assert(px[7 * 16 + 7] == 0x1b1b1b1bu);
    assert(px[0 * 16 + 0] == 0x00000000u);
}

static void test_aabb_subpixel_rounding(void) {
    /* Regression: IGDT's ortho MVP (2/800, -2/480) lands integer screen edges
     * 1 ULP below an integer (e.g. x=473.99997, FBO y=142.99998 for y=334 h=3).
     * draw_aabb_quad must apply pixel-center coverage (min <= p + 0.5 < max)
     * symmetrically to both start and end bounds so it does not overdraw a
     * duplicated column/row at x0-1 or y0-1. */
    gl_fb_shim_test_reset();
    uint32_t prog = make_program("uniform vec4 fillColor;");
    int loc_mvp  = glGetUniformLocation(prog, "MVPMatrix");
    int loc_fill = glGetUniformLocation(prog, "fillColor");
    glUniform4f(loc_fill, 1.0f, 0.0f, 0.0f, 1.0f); /* solid RED */

    /* Full 800x480 FBO, matching IGDT's offscreen layer render target. */
    uint32_t fbo_tex = 0, fbo = 0;
    glGenTextures(1, &fbo_tex);
    glBindTexture(GL_TEXTURE_2D, fbo_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, (int)GL_RGBA, FB_W, FB_H, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, fbo_tex, 0);

    glViewport(0, 0, FB_W, FB_H);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    /* Exact IGDT base ortho matrix: x' = x*(2/800) - 1, y' = 1 - y*(2/480),
     * translated by (474, 334) with a 10x3 quad (screen x=[474..484), y=[334..337)
     * => bottom-up FBO y=[143..146)). */
    float mvp[16];
    memset(mvp, 0, sizeof(mvp));
    float sx = 2.0f / (float)FB_W;
    float sy = -(2.0f / (float)FB_H);
    mvp[0]  = sx;
    mvp[5]  = sy;
    mvp[10] = 1.0f;
    mvp[12] = 474.0f * sx - 1.0f;
    mvp[13] = 334.0f * sy + 1.0f;
    mvp[15] = 1.0f;
    glUniformMatrix4fv(loc_mvp, 1, 0, mvp);

    static const float pos[8] = {
         0.0f, 0.0f,
        10.0f, 0.0f,
         0.0f, 3.0f,
        10.0f, 3.0f,
    };
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, pos);
    glDisableVertexAttribArray(1);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    int tw = 0, th = 0;
    const uint32_t *px = gl_fb_shim_test_tex_pixels(fbo_tex, &tw, &th);
    assert(px != NULL && tw == FB_W && th == FB_H);

    const uint32_t BLACK = 0xff000000u;
    const uint32_t RED   = 0xff0000ffu;
    for (int y = 141; y <= 147; y++) {
        for (int x = 472; x <= 485; x++) {
            uint32_t exp = (x >= 474 && x < 484 && y >= 143 && y < 146) ? RED : BLACK;
            assert(px[y * FB_W + x] == exp);
        }
    }
}

int main(void) {
    test_baseline_clear();
    test_tex_wrap_repeat();
    test_tex_wrap_clamp_to_edge();
    test_tex_wrap_mixed_and_font();
    test_rotated_quad_and_degenerate();
    test_blend_func_separate();
    test_prog_blur_glow();
    test_aabb_subpixel_rounding();
    puts("test_gl_fb_shim: all tests OK");
    return 0;
}
