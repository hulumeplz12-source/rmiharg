// imgui_integration.cpp — C-callable bridge between main.c and the ImGui subsystem.
// Implements imgui_integration.h so main.c (pure C) never sees any C++ directly.
// All public symbols are extern "C" — no name mangling, no C++ linkage visible outside.

#include "imgui_integration.h"
#include "imgui_ps4_backend.h"
#include "imgui/imgui.h"
#include <stdarg.h>
#include <stdio.h>

// ---- Globals visible to both main.c (via header) and this file ----
extern "C" void  *g_imgui_fb_ptr = nullptr;
extern "C" int    g_imgui_ready  = 0;

// ---- Internal state ----
static int   s_width    = 1920;
static int   s_height   = 1080;
static int   s_stride   = 1920;
static bool  s_menu_open = false;

// Forward declaration of the menu render function in imgui_menu.cpp
extern "C" void imgui_menu_render(float menu_anim);

// Menu animation (matches infinity.prx: 8.0f speed, 0.0–1.0 range)
static float s_menu_anim = 0.f;
static const float ANIM_SPEED = 8.0f;

// ---- Lifecycle ----

extern "C" void imgui_integration_init(void *fb_ptr, int width, int height, int stride)
{
    s_width  = width;
    s_height = height;
    s_stride = stride;

    if (fb_ptr) {
        g_imgui_fb_ptr = fb_ptr;
        ImGui_PS4_Init((uint32_t *)fb_ptr, width, height, stride);
        g_imgui_ready = 1;
    }
    // If fb_ptr == NULL (normal at plugin_load time), we defer init to the first frame
    // where g_imgui_fb_ptr has been set by the VideoOut hook.
}

extern "C" void imgui_integration_shutdown(void)
{
    if (g_imgui_ready) {
        ImGui_PS4_Shutdown();
        g_imgui_ready = 0;
    }
}

// ---- Per-frame ----

extern "C" void imgui_integration_frame(float dt)
{
    // Lazy init: if the VideoOut hook wrote a framebuffer pointer but we haven't inited yet
    if (!g_imgui_ready && g_imgui_fb_ptr) {
        ImGui_PS4_Init((uint32_t *)g_imgui_fb_ptr, s_width, s_height, s_stride);
        g_imgui_ready = 1;
    }

    if (!g_imgui_ready) return;

    // Step menu animation
    float target = s_menu_open ? 1.f : 0.f;
    float delta  = target - s_menu_anim;
    float step   = ANIM_SPEED * dt;
    if (delta > 0.f) {
        s_menu_anim += (step < delta ? step : delta);
    } else if (delta < 0.f) {
        delta = -delta;
        s_menu_anim -= (step < delta ? step : delta);
    }

    // Start a new ImGui frame
    ImGui_PS4_NewFrame();
    ImGui::NewFrame();

    // Render the animated menu
    imgui_menu_render(s_menu_anim);

    // Finalise and rasterise into the framebuffer
    ImGui::Render();
    ImGui_PS4_RenderDrawData(ImGui::GetDrawData());
}

// ---- Menu toggle ----

extern "C" void imgui_integration_toggle_menu(void)
{
    s_menu_open = !s_menu_open;
}

extern "C" int imgui_integration_menu_open(void)
{
    // Returns true while menu is open OR still animating (alpha > 0).
    // main.c's ui_wanted() calls this so draw_ui_on_canvas() runs whenever the ImGui overlay needs it.
    return s_menu_open || (s_menu_anim > 0.001f);
}

extern "C" int imgui_integration_animating(void)
{
    // Animating when anim value is between 0 and 1 (exclusive)
    return (s_menu_anim > 0.001f && s_menu_anim < 0.999f) ? 1 : 0;
}

// ---- Overlay wrappers ----
// These check g_imgui_ready so they're safe to call unconditionally from esp_draw().

extern "C" void overlay_text(float x, float y, unsigned int col, const char *fmt, ...)
{
    if (!g_imgui_ready) return;
    char buf[256];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    imgui_overlay_text(x, y, col, "%s", buf);
}

extern "C" void overlay_text_outline(float x, float y, unsigned int col, const char *fmt, ...)
{
    if (!g_imgui_ready) return;
    char buf[256];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    imgui_overlay_text_outline(x, y, col, "%s", buf);
}

extern "C" void overlay_esp_font(float x, float y, unsigned int col, const char *fmt, ...)
{
    if (!g_imgui_ready) return;
    char buf[256];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    imgui_overlay_esp_font(x, y, col, "%s", buf);
}

extern "C" void overlay_line(float x1, float y1, float x2, float y2, unsigned int col, float thickness)
{
    if (!g_imgui_ready) return;
    imgui_overlay_line(x1, y1, x2, y2, col, thickness);
}

extern "C" void overlay_glow_line(float x1, float y1, float x2, float y2, unsigned int col, float thickness)
{
    if (!g_imgui_ready) return;
    imgui_overlay_glow_line(x1, y1, x2, y2, col, thickness);
}

extern "C" void overlay_circle(float cx, float cy, float radius, unsigned int col, int segments)
{
    if (!g_imgui_ready) return;
    imgui_overlay_circle(cx, cy, radius, col, segments);
}

extern "C" void overlay_rect(float x, float y, float w, float h, unsigned int col, float rounding, float thickness)
{
    if (!g_imgui_ready) return;
    imgui_overlay_rect(x, y, w, h, col, rounding, thickness);
}

extern "C" void overlay_rect_filled(float x, float y, float w, float h, unsigned int col, float rounding)
{
    if (!g_imgui_ready) return;
    imgui_overlay_rect_filled(x, y, w, h, col, rounding);
}

// ---- infinity-parity overlay bridge wrappers ----

extern "C" void overlay_begin(void)
{
    if (!g_imgui_ready) return;
    imgui_overlay_begin();
}

extern "C" void overlay_flush(void)
{
    if (!g_imgui_ready) return;
    imgui_overlay_flush();
}

extern "C" int overlay_active(void)
{
    return imgui_overlay_active();
}

extern "C" void overlay_poly(const float *pts, int count, unsigned int col, float thickness)
{
    if (!g_imgui_ready) return;
    imgui_overlay_poly(pts, count, col, thickness);
}

extern "C" void overlay_crest_quad(float x0, float y0, float x1, float y1,
                                    float x2, float y2, float x3, float y3,
                                    unsigned int col)
{
    if (!g_imgui_ready) return;
    imgui_overlay_crest_quad(x0, y0, x1, y1, x2, y2, x3, y3, col);
}

extern "C" void overlay_hud_image(float x, float y, float w, float h,
                                   unsigned int col, float alpha)
{
    if (!g_imgui_ready) return;
    imgui_overlay_hud_image(x, y, w, h, col, alpha);
}

extern "C" void overlay_glyph(float x, float y, unsigned int col, char glyph, float size)
{
    if (!g_imgui_ready) return;
    imgui_overlay_glyph(x, y, col, glyph, size);
}

extern "C" void overlay_text_ex(float x, float y, unsigned int col, float font_size,
                                 const char *fmt, ...)
{
    if (!g_imgui_ready) return;
    char buf[512];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
    imgui_overlay_text_ex(x, y, col, font_size, "%s", buf);
}

extern "C" float overlay_text_width(const char *str)
{
    if (!g_imgui_ready || !str) return 0.f;
    return imgui_overlay_text_width(str);
}
