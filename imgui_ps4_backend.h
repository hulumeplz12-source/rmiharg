// imgui_ps4_backend.h — PS4 software-rasterizer backend for Dear ImGui
#include <stdint.h>   // uint32_t, uint8_t
// Renders ImGui draw commands into a pixel buffer; composited onto the screen
// via the PS4 direct-memory-access flip mechanism used by infinity.prx
//
// Keeps zero dependency on PS4 GPU API — works entirely in CPU-side memory.
// Compatible with retail Fortnite CUSA07022 / CUSA07669 firmware 14.02.

#pragma once
#include "imgui/imgui.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---- Framebuffer handle ----
typedef struct {
    uint32_t *pixels;   // ARGB8888, width*height words
    int       width;
    int       height;
    int       stride;   // words per row (may differ from width for alignment)
} PS4FrameBuffer;

// ---- Lifecycle ----
// Call once after the PS4 video surface is mapped.
//   fb       - pointer to the mapped video surface (ARGB8888)
//   w / h    - resolution (1920 × 1080 for Fortnite)
//   stride   - pitch in pixels (usually == w, but align to 64 for PS4 DMA)
void ImGui_PS4_Init(uint32_t *fb, int w, int h, int stride);

// Call once to free resources (plugin_stop).
void ImGui_PS4_Shutdown(void);

// Call at the top of each frame BEFORE ImGui::NewFrame().
// Feeds mouse / keyboard state from the PS4 controller.
void ImGui_PS4_NewFrame(void);

// Call after ImGui::Render().
// Rasterizes all ImDrawList commands into the framebuffer.
void ImGui_PS4_RenderDrawData(ImDrawData *draw_data);

// ---- Overlay drawing helpers (infinity-compatible API) ----
// All coordinate arguments are in screen pixels.
// All colour arguments are RGBA packed: (r<<24)|(g<<16)|(b<<8)|a
// (matches the ImVec4 / ImU32 convention after ImGui::ColorConvertFloat4ToU32).

void imgui_overlay_text(float x, float y, uint32_t col, const char *fmt, ...);
void imgui_overlay_text_outline(float x, float y, uint32_t col, const char *fmt, ...);
void imgui_overlay_esp_font(float x, float y, uint32_t col, const char *fmt, ...);
void imgui_overlay_line(float x1, float y1, float x2, float y2, uint32_t col, float thickness);
void imgui_overlay_glow_line(float x1, float y1, float x2, float y2, uint32_t col, float thickness);
void imgui_overlay_circle(float cx, float cy, float radius, uint32_t col, int segments);
void imgui_overlay_rect(float x, float y, float w, float h, uint32_t col, float rounding, float thickness);
void imgui_overlay_rect_filled(float x, float y, float w, float h, uint32_t col, float rounding);

// ---- infinity-parity overlay primitives ----
// Polygon (closed polyline): pts is array of [x0,y0, x1,y1, ... xN,yN], count=N+1 points
void imgui_overlay_poly(const float *pts, int count, uint32_t col, float thickness);
// Quad image (crest/logo): draws a textured quad — on PS4 software rasterizer draws a filled tinted rect
void imgui_overlay_crest_quad(float x0, float y0, float x1, float y1,
                               float x2, float y2, float x3, float y3,
                               uint32_t col);
// HUD image: draw a simple colored rect placeholder (no GPU texture on SW rasterizer)
void imgui_overlay_hud_image(float x, float y, float w, float h, uint32_t col, float alpha);
// Single glyph: render one character at position with given font size and color
void imgui_overlay_glyph(float x, float y, uint32_t col, char glyph, float size);

// ---- infinity overlay frame bridge ----
// imgui_overlay_begin() / imgui_overlay_flush() bracket all overlay draw calls each frame.
// imgui_overlay_active() returns 1 if overlay is live (init done and not suppressed).
void imgui_overlay_begin(void);
void imgui_overlay_flush(void);
int  imgui_overlay_active(void);

// ESP font setter: called from imgui_menu.cpp after font atlas is built.
void ImGui_PS4_SetEspFont(ImFont *font);

// text_ex: extended text with explicit font size (uses closest loaded font)
void imgui_overlay_text_ex(float x, float y, uint32_t col, float font_size, const char *fmt, ...);
// text_width: returns rendered width of string in pixels (using default font)
float imgui_overlay_text_width(const char *str);

// Menu animation state: 1 = menu animating open/closed, 0 = static.
int  imgui_bridge_menu_animating(void);

// ---- Internal: called from the backend, do not call directly ----
void _ps4_blit_alpha(uint32_t *dst, int dst_stride,
                     const uint32_t *src, int src_stride,
                     int x, int y, int w, int h);

#ifdef __cplusplus
}
#endif
