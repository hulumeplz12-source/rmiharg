// imgui_integration.h — Wire ImGui menu + overlay into the existing draw pipeline.
// Include this file ONCE at the top of main.c (after all other includes).
// All hooks are C-compatible — no C++ in main.c needed.

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Called from plugin_load() after bootstrap_fs():
//   Maps the PS4 video surface and initialises the ImGui context.
//   fb_ptr   — virtual address of the ARGB8888 framebuffer (see note)
//   width    — framebuffer width  (1920 for Fortnite 1080p)
//   height   — framebuffer height (1080)
//   stride   — pitch in pixels (usually 1920, may be aligned to 2048)
//
// NOTE: on PS4 the framebuffer is accessible via sceKernelMapDirectMemory or
// through the already-mapped video memory. For a GoldHEN plugin the simplest
// approach is to get it from the SCE VideoOut descriptor that the game already
// opened: the game calls sceVideoOutSubmitFlip with a buffer descriptor whose
// address is the mapped surface. We hook that call (see imgui_fb_hook.h) to
// grab the pointer on the first flip and hand it here.
void imgui_integration_init(void *fb_ptr, int width, int height, int stride);

// Called from plugin_unload():
void imgui_integration_shutdown(void);

// Called EVERY FRAME from draw_ui_on_canvas() — before existing esp_draw().
// dt — frame delta time in seconds (use 1.0/60.0 if unknown).
// This runs ImGui_PS4_NewFrame, renders the menu, calls ImGui::Render(),
// then ImGui_PS4_RenderDrawData() to composite onto the framebuffer.
void imgui_integration_frame(float dt);

// Toggle the ImGui menu open/closed (call from the button handler in main.c).
void imgui_integration_toggle_menu(void);

// Returns 1 if the ImGui menu is currently open (or animating open), 0 otherwise.
// Called by ui_wanted() in main.c so the draw path runs while the menu is visible.
int imgui_integration_menu_open(void);

// Returns 1 while the menu is animating (slide in/out), 0 otherwise.
// Matches infinity's imgui_bridge_menu_animating() return value.
int imgui_integration_animating(void);

// Overlay drawing — call these from esp_draw() wherever text/lines/circles appear.
// They are thin wrappers around imgui_overlay_* that check g_imgui_ready first.
// If ImGui is not yet initialised they do nothing (safe to call unconditionally).
void overlay_text(float x, float y, unsigned int col, const char *fmt, ...);
void overlay_text_outline(float x, float y, unsigned int col, const char *fmt, ...);
void overlay_esp_font(float x, float y, unsigned int col, const char *fmt, ...);
void overlay_line(float x1, float y1, float x2, float y2, unsigned int col, float thickness);
void overlay_glow_line(float x1, float y1, float x2, float y2, unsigned int col, float thickness);
void overlay_circle(float cx, float cy, float radius, unsigned int col, int segments);
void overlay_rect(float x, float y, float w, float h, unsigned int col, float rounding, float thickness);
void overlay_rect_filled(float x, float y, float w, float h, unsigned int col, float rounding);

// ---- infinity-parity overlay bridge (identical signatures to infinity.prx exports) ----
// Overlay frame bracket — call before / after all overlay draw calls each frame.
void overlay_begin(void);
void overlay_flush(void);
int  overlay_active(void);   // returns 1 if overlay is live, 0 otherwise
// Extended overlay primitives
void overlay_poly(const float *pts, int count, unsigned int col, float thickness);
void overlay_crest_quad(float x0, float y0, float x1, float y1,
                        float x2, float y2, float x3, float y3, unsigned int col);
void overlay_hud_image(float x, float y, float w, float h, unsigned int col, float alpha);
void overlay_glyph(float x, float y, unsigned int col, char glyph, float size);
void overlay_text_ex(float x, float y, unsigned int col, float font_size, const char *fmt, ...);
float overlay_text_width(const char *str);

// Framebuffer pointer — set by the VideoOut hook (imgui_fb_hook.h).
// main.c can also set this directly if it already knows the surface address.
extern void *g_imgui_fb_ptr;
extern int   g_imgui_ready;   // 1 once ImGui is fully initialised

#ifdef __cplusplus
}
#endif
