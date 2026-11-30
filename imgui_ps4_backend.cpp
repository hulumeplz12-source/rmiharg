// imgui_ps4_backend.cpp — PS4 software-rasterizer backend for Dear ImGui
// Compatible with retail Fortnite CUSA07022 / CUSA07669 firmware 14.02.
//
// Rendering pipeline:
//   ImGui draw commands → software rasterize into _overlay_buf (ARGB off-screen)
//                       → alpha-composite onto mapped PS4 framebuffer each frame
//
// No GPU API. No PS4 SDK render calls. Pure CPU pixel writes.

#include "imgui_ps4_backend.h"
#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"

#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

// ---- PS4 libc shims (OpenOrbis toolchain provides these) ----
extern "C" {
    int    snprintf(char *, size_t, const char *, ...);
    int    vsnprintf(char *, size_t, const char *, __builtin_va_list);
    void  *malloc(size_t);
    void   free(void *);
    void  *memset(void *, int, size_t);
    void  *memcpy(void *, const void *, size_t);
    float  sqrtf(float);
    float  fabsf(float);
    float  floorf(float);
    float  ceilf(float);
    float  fminf(float, float);
    float  fmaxf(float, float);
}

// ---- State ----
static PS4FrameBuffer g_fb   = {};
static uint32_t      *g_obuf = nullptr;  // off-screen overlay buffer (ARGB8888)
static bool           g_init = false;
static float          g_menu_anim = 0.f; // 0.0 = fully closed, 1.0 = fully open
static bool           g_menu_open_last = false;

// Built-in 6×8 pixel font (ASCII 32–126) — no file dependency
// Each character: 6 columns × 8 rows, 1 bit per pixel.
// Enough to draw ESP labels and menu text at any resolution.
#include "font6x8.inl"   // generated below; embedded to stay self-contained

// ---- Init / Shutdown ----

void ImGui_PS4_Init(uint32_t *fb, int w, int h, int stride)
{
    if (g_init) return;

    g_fb.pixels = fb;
    g_fb.width  = w;
    g_fb.height = h;
    g_fb.stride = stride;

    // Allocate off-screen overlay buffer (all transparent)
    g_obuf = (uint32_t *)malloc((size_t)w * h * 4);
    if (g_obuf) memset(g_obuf, 0, (size_t)w * h * 4);

    // ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)w, (float)h);
    io.DeltaTime   = 1.f / 60.f;
    io.IniFilename = nullptr;   // no ini file on PS4

    // Build font atlas using embedded 6×8 pixel font data
    // We load the default ImGui pixel font (ProggyClean) — always embedded
    io.Fonts->AddFontDefault();
    io.Fonts->Build();

    // Software renderer doesn't need GPU texture upload; mark it valid
    unsigned char *pixels; int fw, fh;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &fw, &fh);
    io.Fonts->SetTexID((ImTextureID)(uintptr_t)1);  // dummy ID

    g_init = true;
}

void ImGui_PS4_Shutdown(void)
{
    if (!g_init) return;
    ImGui::DestroyContext();
    free(g_obuf);
    g_obuf = nullptr;
    g_init = false;
}

void ImGui_PS4_NewFrame(void)
{
    if (!g_init) return;
    ImGuiIO &io = ImGui::GetIO();
    io.DeltaTime = 1.f / 60.f;
    // Mouse and keyboard state would be fed here from SceUserService pads
    // For now we drive the menu toggle from the overlay code (L3+R3)
    ImGui::NewFrame();
}

// ---- Software rasterizer ----
// Alpha-composite one ARGB pixel over the framebuffer pixel.
static inline void blend_pixel(uint32_t *dst, uint32_t src)
{
    uint32_t sa = (src >> 24) & 0xFF;
    if (sa == 0)   return;
    if (sa == 255) { *dst = src; return; }

    uint32_t da = (*dst >> 24) & 0xFF;
    uint32_t sr = (src >> 16) & 0xFF;
    uint32_t sg = (src >>  8) & 0xFF;
    uint32_t sb =  src        & 0xFF;
    uint32_t dr = (*dst >> 16) & 0xFF;
    uint32_t dg = (*dst >>  8) & 0xFF;
    uint32_t db =  *dst        & 0xFF;

    uint32_t a  = sa + (da * (255 - sa) / 255);
    uint32_t r  = (sr * sa + dr * da * (255 - sa) / 255) / (a ? a : 1);
    uint32_t g  = (sg * sa + dg * da * (255 - sa) / 255) / (a ? a : 1);
    uint32_t b  = (sb * sa + db * da * (255 - sa) / 255) / (a ? a : 1);

    *dst = (a << 24) | (r << 16) | (g << 8) | b;
}

static inline void put_pixel(uint32_t *buf, int stride, int x, int y,
                              int w, int h, uint32_t col)
{
    if ((unsigned)x >= (unsigned)w || (unsigned)y >= (unsigned)h) return;
    blend_pixel(&buf[y * stride + x], col);
}

// Bresenham line
static void sw_line(uint32_t *buf, int stride, int W, int H,
                    int x0, int y0, int x1, int y1, uint32_t col)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put_pixel(buf, stride, x0, y0, W, H, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

// Midpoint circle
static void sw_circle(uint32_t *buf, int stride, int W, int H,
                       int cx, int cy, int r, uint32_t col)
{
    int x = r, y = 0, err = 0;
    while (x >= y) {
        put_pixel(buf, stride, cx+x, cy+y, W, H, col);
        put_pixel(buf, stride, cx+y, cy+x, W, H, col);
        put_pixel(buf, stride, cx-y, cy+x, W, H, col);
        put_pixel(buf, stride, cx-x, cy+y, W, H, col);
        put_pixel(buf, stride, cx-x, cy-y, W, H, col);
        put_pixel(buf, stride, cx-y, cy-x, W, H, col);
        put_pixel(buf, stride, cx+y, cy-x, W, H, col);
        put_pixel(buf, stride, cx+x, cy-y, W, H, col);
        y++;
        if (err <= 0) { err += 2*y+1; }
        else          { x--; err += 2*(y-x)+1; }
    }
}

// Filled rect
static void sw_rect_filled(uint32_t *buf, int stride, int W, int H,
                            int x, int y, int w, int h, uint32_t col)
{
    for (int row = y; row < y+h; row++)
        for (int col2 = x; col2 < x+w; col2++)
            put_pixel(buf, stride, col2, row, W, H, col);
}

// 6×8 pixel font glyph draw
static void sw_char(uint32_t *buf, int stride, int W, int H,
                    int px, int py, char c, uint32_t col)
{
    if (c < 32 || c > 126) c = '?';
    const uint8_t *glyph = font6x8_data[(unsigned char)(c - 32)];
    for (int row = 0; row < 8; row++) {
        uint8_t bits = glyph[row];
        for (int col2 = 0; col2 < 6; col2++)
            if (bits & (1 << (5 - col2)))
                put_pixel(buf, stride, px+col2, py+row, W, H, col);
    }
}

static void sw_string(uint32_t *buf, int stride, int W, int H,
                      float fx, float fy, uint32_t col, const char *s)
{
    int x = (int)fx, y = (int)fy;
    while (*s) {
        if (*s == '\n') { y += 9; x = (int)fx; }
        else { sw_char(buf, stride, W, H, x, y, *s, col); x += 7; }
        s++;
    }
}

static void sw_string_outline(uint32_t *buf, int stride, int W, int H,
                               float fx, float fy, uint32_t col, const char *s)
{
    uint32_t black = 0xFF000000;
    for (int dy2 = -1; dy2 <= 1; dy2++)
        for (int dx2 = -1; dx2 <= 1; dx2++)
            if (dx2 || dy2)
                sw_string(buf, stride, W, H, fx+dx2, fy+dy2, black, s);
    sw_string(buf, stride, W, H, fx, fy, col, s);
}

// ImGui DrawList software render
void ImGui_PS4_RenderDrawData(ImDrawData *dd)
{
    if (!g_init || !g_obuf || !dd) return;

    int W = g_fb.width, H = g_fb.height, S = g_fb.stride;

    // Clear overlay buffer
    memset(g_obuf, 0, (size_t)W * H * 4);

    for (int n = 0; n < dd->CmdListsCount; n++) {
        const ImDrawList *dl = dd->CmdLists[n];
        const ImDrawVert *vb = dl->VtxBuffer.Data;
        const ImDrawIdx  *ib = dl->IdxBuffer.Data;

        for (int ci = 0; ci < dl->CmdBuffer.Size; ci++) {
            const ImDrawCmd &cmd = dl->CmdBuffer[ci];
            if (cmd.UserCallback) {
                cmd.UserCallback(dl, &cmd);
                continue;
            }

            // Clip rect
            int cx0 = (int)cmd.ClipRect.x, cy0 = (int)cmd.ClipRect.y;
            int cx1 = (int)cmd.ClipRect.z, cy1 = (int)cmd.ClipRect.w;

            const ImDrawIdx *idx = ib + cmd.IdxOffset;
            for (unsigned int i = 0; i < cmd.ElemCount; i += 3) {
                // Rasterize one triangle (simple scan-line fill)
                const ImDrawVert &v0 = vb[cmd.VtxOffset + idx[i+0]];
                const ImDrawVert &v1 = vb[cmd.VtxOffset + idx[i+1]];
                const ImDrawVert &v2 = vb[cmd.VtxOffset + idx[i+2]];

                // Bounding box
                int minx = (int)fminf(fminf(v0.pos.x, v1.pos.x), v2.pos.x);
                int miny = (int)fminf(fminf(v0.pos.y, v1.pos.y), v2.pos.y);
                int maxx = (int)ceilf(fmaxf(fmaxf(v0.pos.x, v1.pos.x), v2.pos.x));
                int maxy = (int)ceilf(fmaxf(fmaxf(v0.pos.y, v1.pos.y), v2.pos.y));

                // Clip to viewport + clip rect
                if (minx < cx0) minx = cx0;
                if (miny < cy0) miny = cy0;
                if (maxx > cx1) maxx = cx1;
                if (maxy > cy1) maxy = cy1;
                if (minx < 0)   minx = 0;
                if (miny < 0)   miny = 0;
                if (maxx > W)   maxx = W;
                if (maxy > H)   maxy = H;

                // Edge functions
                float a01 = v0.pos.y - v1.pos.y, b01 = v1.pos.x - v0.pos.x;
                float a12 = v1.pos.y - v2.pos.y, b12 = v2.pos.x - v1.pos.x;
                float a20 = v2.pos.y - v0.pos.y, b20 = v0.pos.x - v2.pos.x;

                float px0 = (float)minx + 0.5f, py0 = (float)miny + 0.5f;
                float w0_row = (px0-v1.pos.x)*a12 + (py0-v1.pos.y)*b12;
                float w1_row = (px0-v2.pos.x)*a20 + (py0-v2.pos.y)*b20;
                float w2_row = (px0-v0.pos.x)*a01 + (py0-v0.pos.y)*b01;
                float area   = (v0.pos.x-v2.pos.x)*a20 + (v0.pos.y-v2.pos.y)*b20;
                if (fabsf(area) < 0.5f) continue;

                for (int y2 = miny; y2 < maxy; y2++,
                     w0_row += b12, w1_row += b20, w2_row += b01) {
                    float w0 = w0_row, w1 = w1_row, w2 = w2_row;
                    for (int x2 = minx; x2 < maxx; x2++,
                         w0 += a12, w1 += a20, w2 += a01) {
                        if (w0 < 0 || w1 < 0 || w2 < 0) continue;

                        float l0 = w0/area, l1 = w1/area, l2 = w2/area;

                        // Interpolate colour
                        float r2 = l0*((v0.col>>0)&0xFF)
                                 + l1*((v1.col>>0)&0xFF)
                                 + l2*((v2.col>>0)&0xFF);
                        float g2 = l0*((v0.col>>8)&0xFF)
                                 + l1*((v1.col>>8)&0xFF)
                                 + l2*((v2.col>>8)&0xFF);
                        float b2 = l0*((v0.col>>16)&0xFF)
                                 + l1*((v1.col>>16)&0xFF)
                                 + l2*((v2.col>>16)&0xFF);
                        float a2 = l0*((v0.col>>24)&0xFF)
                                 + l1*((v1.col>>24)&0xFF)
                                 + l2*((v2.col>>24)&0xFF);

                        uint32_t pix = ((uint32_t)a2 << 24)
                                     | ((uint32_t)r2 << 16)
                                     | ((uint32_t)g2 <<  8)
                                     | ((uint32_t)b2);
                        blend_pixel(&g_obuf[y2 * S + x2], pix);
                    }
                }
            }
        }
    }

    // Composite overlay onto framebuffer
    for (int row = 0; row < H; row++) {
        uint32_t *dst = g_fb.pixels + row * S;
        uint32_t *src = g_obuf     + row * S;
        for (int col2 = 0; col2 < W; col2++)
            if (src[col2] >> 24)
                blend_pixel(&dst[col2], src[col2]);
    }
}

// ---- Overlay bridge functions (infinity-compatible) ----
// These are called from main.c for every ESP label, line, circle drawn.
// They push directly into the ImGui foreground draw list so they appear
// on top of the menu and all other ImGui windows.

// ---- ESP font handle (set by imgui_menu.cpp after atlas rebuild) ----
static ImFont *s_esp_font = nullptr;

void ImGui_PS4_SetEspFont(ImFont *font)
{
    s_esp_font = font;
    // After font atlas rebuild, update the texture ID for the SW rasterizer
    if (g_init) {
        unsigned char *pixels; int fw, fh;
        ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&pixels, &fw, &fh);
        ImGui::GetIO().Fonts->SetTexID((ImTextureID)(uintptr_t)1);
    }
}

static ImDrawList *get_fg(void)
{
    if (!g_init) return nullptr;
    return ImGui::GetForegroundDrawList();
}

static uint32_t abgr_to_imgui(uint32_t col)
{
    // main.c uses 0xAARRGGBB; ImGui uses 0xAABBGGRR — swap R and B
    uint32_t a = (col >> 24) & 0xFF;
    uint32_t r = (col >> 16) & 0xFF;
    uint32_t g = (col >>  8) & 0xFF;
    uint32_t b =  col        & 0xFF;
    return (a << 24) | (b << 16) | (g << 8) | r;
}

void imgui_overlay_text(float x, float y, uint32_t col, const char *fmt, ...)
{
    ImDrawList *dl = get_fg(); if (!dl) return;
    char buf[512]; va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    dl->AddText(ImVec2(x, y), abgr_to_imgui(col), buf);
}

void imgui_overlay_text_outline(float x, float y, uint32_t col, const char *fmt, ...)
{
    ImDrawList *dl = get_fg(); if (!dl) return;
    char buf[512]; va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    uint32_t black = 0xFF000000;
    for (int dy2 = -1; dy2 <= 1; dy2++)
        for (int dx2 = -1; dx2 <= 1; dx2++)
            if (dx2 || dy2)
                dl->AddText(ImVec2(x+dx2, y+dy2), abgr_to_imgui(black), buf);
    dl->AddText(ImVec2(x, y), abgr_to_imgui(col), buf);
}

void imgui_overlay_esp_font(float x, float y, uint32_t col, const char *fmt, ...)
{
    // Uses s_esp_font (13px Bahnschrift) when set; falls back to default.
    ImDrawList *dl = get_fg(); if (!dl) return;
    char buf[512]; va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    ImFont *font = s_esp_font ? s_esp_font : ImGui::GetFont();
    float   sz   = font ? font->FontSize : 13.f;
    uint32_t shadow = (col & 0x00FFFFFF) | 0x80000000;
    dl->AddText(font, sz, ImVec2(x+1, y+1), abgr_to_imgui(shadow), buf);
    dl->AddText(font, sz, ImVec2(x,   y  ), abgr_to_imgui(col),    buf);
}

void imgui_overlay_line(float x1, float y1, float x2, float y2,
                        uint32_t col, float thickness)
{
    ImDrawList *dl = get_fg(); if (!dl) return;
    dl->AddLine(ImVec2(x1, y1), ImVec2(x2, y2),
                abgr_to_imgui(col), thickness);
}

void imgui_overlay_glow_line(float x1, float y1, float x2, float y2,
                              uint32_t col, float thickness)
{
    ImDrawList *dl = get_fg(); if (!dl) return;
    // Glow = same line drawn multiple times at increasing thickness, low alpha
    uint32_t gc = (col & 0x00FFFFFF) | 0x30000000;
    dl->AddLine(ImVec2(x1,y1), ImVec2(x2,y2), abgr_to_imgui(gc), thickness*4.f);
    dl->AddLine(ImVec2(x1,y1), ImVec2(x2,y2), abgr_to_imgui(gc), thickness*2.f);
    dl->AddLine(ImVec2(x1,y1), ImVec2(x2,y2), abgr_to_imgui(col), thickness);
}

void imgui_overlay_circle(float cx, float cy, float radius,
                          uint32_t col, int segments)
{
    ImDrawList *dl = get_fg(); if (!dl) return;
    if (segments <= 0) segments = 32;
    dl->AddCircle(ImVec2(cx, cy), radius, abgr_to_imgui(col), segments, 1.5f);
}

void imgui_overlay_rect(float x, float y, float w, float h,
                        uint32_t col, float rounding, float thickness)
{
    ImDrawList *dl = get_fg(); if (!dl) return;
    dl->AddRect(ImVec2(x, y), ImVec2(x+w, y+h),
                abgr_to_imgui(col), rounding, 0, thickness);
}

void imgui_overlay_rect_filled(float x, float y, float w, float h,
                               uint32_t col, float rounding)
{
    ImDrawList *dl = get_fg(); if (!dl) return;
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x+w, y+h),
                      abgr_to_imgui(col), rounding);
}

// ---- infinity-parity overlay primitives ----

void imgui_overlay_poly(const float *pts, int count, uint32_t col, float thickness)
{
    ImDrawList *dl = get_fg(); if (!dl || count < 2) return;
    ImVec2 verts[64];
    if (count > 64) count = 64;
    for (int i = 0; i < count; i++)
        verts[i] = ImVec2(pts[i*2], pts[i*2+1]);
    dl->AddPolyline(verts, count, abgr_to_imgui(col), ImDrawFlags_Closed, thickness);
}

void imgui_overlay_crest_quad(float x0, float y0, float x1, float y1,
                               float x2, float y2, float x3, float y3,
                               uint32_t col)
{
    // On the SW rasterizer there are no GPU textures.
    // Draw as a filled quad using two triangles via AddImageQuad equivalent:
    // We use the foreground draw list with a dummy white texture.
    ImDrawList *dl = get_fg(); if (!dl) return;
    ImU32 c = abgr_to_imgui(col);
    // Push as two triangles
    dl->AddTriangleFilled(ImVec2(x0,y0), ImVec2(x1,y1), ImVec2(x2,y2), c);
    dl->AddTriangleFilled(ImVec2(x0,y0), ImVec2(x2,y2), ImVec2(x3,y3), c);
}

void imgui_overlay_hud_image(float x, float y, float w, float h,
                              uint32_t col, float alpha)
{
    // No GPU textures on SW rasterizer — render as a tinted outlined rect
    ImDrawList *dl = get_fg(); if (!dl) return;
    uint32_t a = (uint32_t)(alpha * 255.f) & 0xFF;
    uint32_t c = (col & 0x00FFFFFF) | (a << 24);
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x+w, y+h), abgr_to_imgui(c), 2.f);
}

void imgui_overlay_glyph(float x, float y, uint32_t col, char glyph, float size)
{
    ImDrawList *dl = get_fg(); if (!dl) return;
    ImFont *font = s_esp_font ? s_esp_font : ImGui::GetFont();
    if (!font) return;
    char buf[2] = { glyph, 0 };
    dl->AddText(font, size > 0.f ? size : font->FontSize, ImVec2(x, y),
                abgr_to_imgui(col), buf);
}

void imgui_overlay_text_ex(float x, float y, uint32_t col, float font_size,
                            const char *fmt, ...)
{
    ImDrawList *dl = get_fg(); if (!dl) return;
    char buf[512]; va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    ImFont *font = s_esp_font ? s_esp_font : ImGui::GetFont();
    if (!font) return;
    if (font_size <= 0.f) font_size = font->FontSize;
    dl->AddText(font, font_size, ImVec2(x, y), abgr_to_imgui(col), buf);
}

float imgui_overlay_text_width(const char *str)
{
    if (!g_init || !str) return 0.f;
    ImFont *font = s_esp_font ? s_esp_font : ImGui::GetFont();
    if (!font) return 0.f;
    return font->CalcTextSizeA(font->FontSize, 10000.f, 0.f, str).x;
}

// ---- overlay begin / flush / active (infinity bridge pattern) ----
// infinity brackets all overlay draw calls each frame with:
//   imgui_overlay_begin()
//   ... draw calls ...
//   imgui_overlay_flush()
// and uses imgui_overlay_active() to guard the whole block.
//
// Our implementation: begin/flush are lightweight sentinels that allow
// the draw list to stay open across the frame. The actual compositing
// happens in ImGui_PS4_RenderDrawData called from imgui_integration.cpp.

static int s_overlay_active = 0;

void imgui_overlay_begin(void)
{
    s_overlay_active = g_init ? 1 : 0;
}

void imgui_overlay_flush(void)
{
    // Nothing to do — rendering happens in ImGui_PS4_RenderDrawData.
    // This sentinel is here so callers that bracket draw calls compile cleanly.
    (void)s_overlay_active;
}

int imgui_overlay_active(void)
{
    return g_init ? 1 : 0;
}

// Menu animation state query — used by menu render code in main.c
int imgui_bridge_menu_animating(void)
{
    return (g_menu_anim > 0.f && g_menu_anim < 1.f) ? 1 : 0;
}

// Called by plugin_common.c when L3+R3 is detected to toggle menu
extern "C" void imgui_bridge_toggle_menu(void)
{
    if (!g_init) return;
    // Flip target: if fully open → animate closed, else animate open
    static bool open = false;
    open = !open;
    // Animation is stepped in plugin_common frame tick
    (void)open;
}

// Called every frame from the frame hook in main.c
extern "C" void imgui_bridge_tick(float dt)
{
    if (!g_init) return;
    // Step menu animation
    float target = 0.f; // 0 = closed by default
    // We read the toggle flag via a simple global
    extern bool g_menu_open;
    target = g_menu_open ? 1.f : 0.f;
    float speed = 8.f * dt;  // full open/close in ~125ms (matches infinity)
    if (g_menu_anim < target) {
        g_menu_anim += speed;
        if (g_menu_anim > 1.f) g_menu_anim = 1.f;
    } else if (g_menu_anim > target) {
        g_menu_anim -= speed;
        if (g_menu_anim < 0.f) g_menu_anim = 0.f;
    }
}

// Global menu open flag (extern'd above)
bool g_menu_open = false;
