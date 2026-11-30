// imgui_menu.cpp — Full animated ImGui menu for RMiHARG
// Visual identity: Bahnschrift font (infinity.prx), infinity dark purple palette.
// Tabs: ESP | Aimbot | Misc | Settings
// Slide-in/out animation matches infinity.prx menu behavior.
// Wired to all existing feature flags in main.c via extern "C" globals.
// Variable names match main.c exactly (confirmed line 1255-1280).

#include "imgui_ps4_backend.h"
#include "imgui/imgui.h"
#include "bahnschrift_font.h"   // embedded Bahnschrift TTF (362 KB, Microsoft/Aaron Bell)

// ---- Feature flag externs — names MUST match main.c declarations exactly ----
// ESP (line 1254-1256 of main.c)
extern "C" int g_esp;           // cannon ESP on/off
extern "C" int g_esp_plr;       // player ESP (name + bot flag)
extern "C" int g_esp_veh;       // vehicle ESP (box + tower)
extern "C" int g_esp_hp;        // health bars
extern "C" int g_esp_skel;      // skeleton
extern "C" int g_esp_chest;     // chest ESP
extern "C" int g_esp_snap;      // snaplines

// Aimbot (line 1279-1280 of main.c)
extern "C" int   g_aim;         // aimbot on/off
extern "C" int   g_aim_part;    // 0=head 1=chest 2=pelvis 3=nearest
extern "C" int   g_aim_fov;     // FOV (degrees, integer, default 12)
extern "C" int   g_aim_smooth;  // smoothing level (default 1)
extern "C" int   g_silent;      // silent aim (kept at 0 in v126+)

// Misc
extern "C" int   g_fov_chg;     // camera FOV override
extern "C" int   g_hold_on;     // hold aim rotation (rotation lock)

// ---- Internal state ----
static int      s_active_tab    = 0;   // 0=ESP 1=Aimbot 2=Misc 3=Settings
static bool     s_initialized   = false;
static ImFont  *s_font_bahn     = nullptr;  // Bahnschrift — menu text
static ImFont  *s_font_bahn_lg  = nullptr;  // Bahnschrift large — title / tabs
static ImFont  *s_font_esp      = nullptr;  // Bahnschrift small — ESP overlay

// Menu dimensions / position  (infinity-style layout)
static const float MENU_W   = 440.f;
static const float MENU_H   = 500.f;
static const float MENU_X   = 55.f;
static const float MENU_Y   = 55.f;

// ---- Font init (called once from imgui_menu_render after ImGui context ready) ----
// ImGui owns the font data copy via AddFontFromMemoryTTF (KeepOriginal = false default)
// We pass a static array so no allocation needed; set OwnedByAtlas = false.
static void init_fonts(void)
{
    ImGuiIO &io = ImGui::GetIO();
    io.Fonts->Clear();

    // Bahnschrift — normal weight, 16px for menu body text
    ImFontConfig cfg_body;
    cfg_body.FontDataOwnedByAtlas = false;  // data is static, don't free it
    s_font_bahn = io.Fonts->AddFontFromMemoryTTF(
        (void*)bahnschrift_ttf_data, (int)bahnschrift_ttf_size,
        16.f, &cfg_body, io.Fonts->GetGlyphRangesDefault());

    // Bahnschrift — 20px for tab labels and title bar
    ImFontConfig cfg_lg;
    cfg_lg.FontDataOwnedByAtlas = false;
    s_font_bahn_lg = io.Fonts->AddFontFromMemoryTTF(
        (void*)bahnschrift_ttf_data, (int)bahnschrift_ttf_size,
        20.f, &cfg_lg, io.Fonts->GetGlyphRangesDefault());

    // Bahnschrift — 13px for ESP overlay text (small, readable at distance)
    ImFontConfig cfg_esp;
    cfg_esp.FontDataOwnedByAtlas = false;
    s_font_esp = io.Fonts->AddFontFromMemoryTTF(
        (void*)bahnschrift_ttf_data, (int)bahnschrift_ttf_size,
        13.f, &cfg_esp, io.Fonts->GetGlyphRangesDefault());

    io.Fonts->Build();

    // Push the ESP font to the PS4 backend so imgui_overlay_esp_font uses it
    // (the backend stores it and uses it in esp-font overlay calls)
    ImGui_PS4_SetEspFont(s_font_esp);
}

// ---- Style (matches infinity.prx dark purple theme exactly) ----
static void apply_menu_style(void)
{
    ImGuiStyle &s = ImGui::GetStyle();

    // Geometry — matches infinity rounded window look
    s.WindowRounding    = 10.f;
    s.ChildRounding     = 6.f;
    s.FrameRounding     = 5.f;
    s.ScrollbarRounding = 5.f;
    s.GrabRounding      = 5.f;
    s.TabRounding       = 5.f;
    s.PopupRounding     = 5.f;
    s.WindowBorderSize  = 1.f;
    s.ChildBorderSize   = 1.f;
    s.FrameBorderSize   = 0.f;

    // Spacing — infinity uses generous padding
    s.WindowPadding      = ImVec2(14.f, 12.f);
    s.FramePadding       = ImVec2(8.f,  5.f);
    s.ItemSpacing        = ImVec2(8.f,  7.f);
    s.ItemInnerSpacing   = ImVec2(6.f,  4.f);
    s.ScrollbarSize      = 10.f;
    s.GrabMinSize        = 10.f;
    s.IndentSpacing      = 18.f;

    // Alpha for disabled items
    s.DisabledAlpha = 0.45f;

    ImVec4 *c = s.Colors;

    // ---- Infinity color palette (dark purple / violet / near-black) ----

    // Backgrounds
    c[ImGuiCol_WindowBg]            = ImVec4(0.07f, 0.05f, 0.11f, 0.95f);
    c[ImGuiCol_ChildBg]             = ImVec4(0.09f, 0.07f, 0.15f, 0.60f);
    c[ImGuiCol_PopupBg]             = ImVec4(0.08f, 0.06f, 0.13f, 0.95f);
    c[ImGuiCol_MenuBarBg]           = ImVec4(0.10f, 0.07f, 0.17f, 1.00f);

    // Borders
    c[ImGuiCol_Border]              = ImVec4(0.38f, 0.22f, 0.60f, 0.70f);
    c[ImGuiCol_BorderShadow]        = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

    // Title bar
    c[ImGuiCol_TitleBg]             = ImVec4(0.11f, 0.07f, 0.20f, 1.00f);
    c[ImGuiCol_TitleBgActive]       = ImVec4(0.18f, 0.09f, 0.33f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed]    = ImVec4(0.09f, 0.05f, 0.17f, 0.75f);

    // Tabs
    c[ImGuiCol_Tab]                 = ImVec4(0.14f, 0.09f, 0.26f, 1.00f);
    c[ImGuiCol_TabHovered]          = ImVec4(0.42f, 0.22f, 0.70f, 1.00f);
    c[ImGuiCol_TabActive]           = ImVec4(0.32f, 0.16f, 0.58f, 1.00f);
    c[ImGuiCol_TabUnfocused]        = ImVec4(0.09f, 0.06f, 0.17f, 1.00f);
    c[ImGuiCol_TabUnfocusedActive]  = ImVec4(0.22f, 0.12f, 0.40f, 1.00f);

    // Frame backgrounds (checkboxes, sliders, text input)
    c[ImGuiCol_FrameBg]             = ImVec4(0.16f, 0.10f, 0.26f, 0.70f);
    c[ImGuiCol_FrameBgHovered]      = ImVec4(0.28f, 0.16f, 0.46f, 0.85f);
    c[ImGuiCol_FrameBgActive]       = ImVec4(0.40f, 0.22f, 0.66f, 1.00f);

    // Buttons
    c[ImGuiCol_Button]              = ImVec4(0.24f, 0.13f, 0.42f, 1.00f);
    c[ImGuiCol_ButtonHovered]       = ImVec4(0.38f, 0.20f, 0.64f, 1.00f);
    c[ImGuiCol_ButtonActive]        = ImVec4(0.52f, 0.30f, 0.84f, 1.00f);

    // Sliders / grab
    c[ImGuiCol_SliderGrab]          = ImVec4(0.58f, 0.32f, 0.92f, 1.00f);
    c[ImGuiCol_SliderGrabActive]    = ImVec4(0.72f, 0.46f, 1.00f, 1.00f);
    // ImGuiCol_GrabRound / GrabRounded don't exist in ImGui 1.89.9 — SliderGrabActive covers it

    // Check marks
    c[ImGuiCol_CheckMark]           = ImVec4(0.72f, 0.46f, 1.00f, 1.00f);

    // Separators
    c[ImGuiCol_Separator]           = ImVec4(0.38f, 0.22f, 0.60f, 0.55f);
    c[ImGuiCol_SeparatorHovered]    = ImVec4(0.52f, 0.30f, 0.80f, 0.80f);
    c[ImGuiCol_SeparatorActive]     = ImVec4(0.68f, 0.40f, 1.00f, 1.00f);

    // Header (collapsible headers, selectables)
    c[ImGuiCol_Header]              = ImVec4(0.22f, 0.12f, 0.38f, 0.65f);
    c[ImGuiCol_HeaderHovered]       = ImVec4(0.36f, 0.20f, 0.60f, 0.85f);
    c[ImGuiCol_HeaderActive]        = ImVec4(0.48f, 0.28f, 0.76f, 1.00f);

    // Scrollbar
    c[ImGuiCol_ScrollbarBg]         = ImVec4(0.07f, 0.05f, 0.11f, 0.55f);
    c[ImGuiCol_ScrollbarGrab]       = ImVec4(0.36f, 0.20f, 0.58f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered]= ImVec4(0.50f, 0.28f, 0.78f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.64f, 0.38f, 0.96f, 1.00f);

    // Text
    c[ImGuiCol_Text]                = ImVec4(0.92f, 0.90f, 0.96f, 1.00f);
    c[ImGuiCol_TextDisabled]        = ImVec4(0.48f, 0.44f, 0.56f, 1.00f);
    c[ImGuiCol_TextSelectedBg]      = ImVec4(0.38f, 0.20f, 0.62f, 0.60f);

    // Tooltips
    c[ImGuiCol_PopupBg]             = ImVec4(0.09f, 0.07f, 0.15f, 0.95f);  // TooltipBg → PopupBg

    // Nav
    c[ImGuiCol_NavHighlight]        = ImVec4(0.58f, 0.32f, 0.92f, 1.00f);
    c[ImGuiCol_NavWindowingHighlight]= ImVec4(0.58f, 0.32f, 0.92f, 0.70f);
    c[ImGuiCol_NavWindowingDimBg]   = ImVec4(0.20f, 0.20f, 0.20f, 0.20f);
    c[ImGuiCol_ModalWindowDimBg]    = ImVec4(0.14f, 0.09f, 0.22f, 0.45f);

    // Plot
    c[ImGuiCol_PlotLines]           = ImVec4(0.58f, 0.32f, 0.92f, 1.00f);
    c[ImGuiCol_PlotLinesHovered]    = ImVec4(0.72f, 0.46f, 1.00f, 1.00f);
    c[ImGuiCol_PlotHistogram]       = ImVec4(0.48f, 0.26f, 0.78f, 1.00f);
    c[ImGuiCol_PlotHistogramHovered]= ImVec4(0.62f, 0.38f, 0.96f, 1.00f);

    // Tables
    c[ImGuiCol_TableHeaderBg]       = ImVec4(0.14f, 0.09f, 0.24f, 1.00f);
    c[ImGuiCol_TableBorderStrong]   = ImVec4(0.38f, 0.22f, 0.60f, 0.80f);
    c[ImGuiCol_TableBorderLight]    = ImVec4(0.24f, 0.14f, 0.40f, 0.60f);
    c[ImGuiCol_TableRowBg]          = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_TableRowBgAlt]       = ImVec4(1.00f, 1.00f, 1.00f, 0.04f);

    // Drag-drop
    c[ImGuiCol_DragDropTarget]      = ImVec4(0.72f, 0.46f, 1.00f, 0.90f);
}

// ---- Tab renderers ----
static void render_tab_esp(void)
{
    bool esp_en = (g_esp != 0 || g_esp_plr != 0);
    if (ImGui::Checkbox("Enable ESP", &esp_en)) {
        g_esp    = esp_en ? 1 : 0;
        g_esp_plr = esp_en ? 1 : 0;
    }

    ImGui::Separator();
    ImGui::BeginDisabled(!g_esp && !g_esp_plr);

    bool veh = (g_esp_veh != 0);
    if (ImGui::Checkbox("Vehicle ESP", &veh)) g_esp_veh = veh ? 1 : 0;

    bool snap = (g_esp_snap != 0);
    if (ImGui::Checkbox("Snaplines", &snap)) g_esp_snap = snap ? 1 : 0;

    bool hp = (g_esp_hp != 0);
    if (ImGui::Checkbox("Health Bars", &hp)) g_esp_hp = hp ? 1 : 0;

    bool skel = (g_esp_skel != 0);
    if (ImGui::Checkbox("Skeleton", &skel)) g_esp_skel = skel ? 1 : 0;

    bool chests = (g_esp_chest != 0);
    if (ImGui::Checkbox("Chest ESP", &chests)) g_esp_chest = chests ? 1 : 0;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Highlights loot containers through walls");

    ImGui::EndDisabled();
}

// AIM_PART_NAME order from main.c line 1278: HEAD, CHEST, PELVIS, NEAREST
static const char *s_bone_names[] = { "Head", "Chest", "Pelvis", "Nearest" };

static void render_tab_aimbot(void)
{
    bool aim_en = (g_aim != 0);
    if (ImGui::Checkbox("Enable Aimbot", &aim_en)) g_aim = aim_en ? 1 : 0;

    ImGui::Separator();
    ImGui::BeginDisabled(!g_aim);

    bool silent = (g_silent != 0);
    if (ImGui::Checkbox("Silent Aim", &silent)) g_silent = silent ? 1 : 0;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Note: disabled in v126+ builds");

    // g_aim_fov is integer degrees (default 12)
    ImGui::SliderInt("FOV", &g_aim_fov, 1, 180);

    // g_aim_smooth is integer level (default 1)
    ImGui::SliderInt("Smoothing", &g_aim_smooth, 1, 10);

    ImGui::Spacing();
    ImGui::Text("Target Bone");
    ImGui::Combo("##bone", &g_aim_part, s_bone_names, 4);

    ImGui::EndDisabled();
}

static void render_tab_misc(void)
{
    bool fov = (g_fov_chg != 0);
    if (ImGui::Checkbox("FOV Override", &fov)) g_fov_chg = fov ? 1 : 0;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Forces camera FOV to match Fortnite setting");

    bool hold = (g_hold_on != 0);
    if (ImGui::Checkbox("Rotation Hold", &hold)) g_hold_on = hold ? 1 : 0;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Locks aim rotation to current angle");

    ImGui::Separator();
    ImGui::TextDisabled("Rapid Fire and No Recoil");
    ImGui::TextDisabled("toggle via config file / network");
}

static void render_tab_settings(void)
{
    ImGui::PushFont(s_font_bahn_lg);
    ImGui::Text("RMiHARG");
    ImGui::PopFont();

    ImGui::Spacing();
    ImGui::TextDisabled("Toggle: R1 + Square");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextDisabled("Retail Fortnite CUSA07022 / CUSA07669");
    ImGui::TextDisabled("GoldHEN Plugin  |  FW 14.02");
    ImGui::TextDisabled("Font: Bahnschrift  v2.06  (infinity theme)");
    ImGui::Spacing();

    ImGui::Separator();
    ImGui::Spacing();
    ImGui::TextDisabled("Overlay bridge: begin / flush / active");
    ImGui::TextDisabled("Primitives: text, line, circle, rect,");
    ImGui::TextDisabled("           poly, crest_quad, hud_image, glyph");
}

// ---- Public entry point: call every frame from draw_ui_on_canvas() ----
// menu_anim: 0.0 = fully closed, 1.0 = fully open (set by imgui_bridge_tick())

extern "C" void imgui_menu_render(float menu_anim)
{
    if (!s_initialized) {
        init_fonts();
        apply_menu_style();
        s_initialized = true;
    }

    if (menu_anim <= 0.001f) return;  // fully closed, skip render

    // Push Bahnschrift as default font for entire menu
    if (s_font_bahn) ImGui::PushFont(s_font_bahn);

    // Animate window position: slide in from left
    // menu_anim=0 → x = MENU_X - MENU_W (off screen left)
    // menu_anim=1 → x = MENU_X (fully on screen)
    float slide_x = MENU_X - MENU_W * (1.f - menu_anim);
    float alpha   = menu_anim;

    ImGui::SetNextWindowPos(ImVec2(slide_x, MENU_Y), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(MENU_W, MENU_H), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.95f * alpha);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize
                           | ImGuiWindowFlags_NoMove
                           | ImGuiWindowFlags_NoScrollbar
                           | ImGuiWindowFlags_NoScrollWithMouse
                           | ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);

    // Title bar text in Bahnschrift large
    ImGui::PushFont(s_font_bahn_lg);
    if (ImGui::Begin("RMiHARG", nullptr, flags)) {
        ImGui::PopFont();  // pop large font for tab bar + contents

        if (ImGui::BeginTabBar("##tabs")) {
            if (ImGui::BeginTabItem("ESP")) {
                s_active_tab = 0;
                render_tab_esp();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Aimbot")) {
                s_active_tab = 1;
                render_tab_aimbot();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Misc")) {
                s_active_tab = 2;
                render_tab_misc();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Settings")) {
                s_active_tab = 3;
                render_tab_settings();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    } else {
        ImGui::PopFont();
    }
    ImGui::End();
    ImGui::PopStyleVar();

    if (s_font_bahn) ImGui::PopFont();
}
