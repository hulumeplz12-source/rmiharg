// imgui_menu.cpp — Full animated ImGui menu for RMiHARG
// Tabs: ESP | Aimbot | Misc | Settings
// Slide-in/out animation matches infinity.prx menu behavior.
// Wired to all existing feature flags in main.c via extern "C" globals.
// Variable names match main.c exactly (confirmed line 1255-1280).

#include "imgui_ps4_backend.h"
#include "imgui/imgui.h"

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

// Menu open/close is driven by imgui_integration.cpp's s_menu_open — no extern needed here

// ---- Internal state ----
static int  s_active_tab    = 0;   // 0=ESP 1=Aimbot 2=Misc 3=Settings
static bool s_initialized   = false;

// Menu dimensions / position
static const float MENU_W   = 420.f;
static const float MENU_H   = 480.f;
static const float MENU_X   = 60.f;
static const float MENU_Y   = 60.f;

// ---- Style (matches infinity dark purple theme) ----
static void apply_menu_style(void)
{
    ImGuiStyle &s = ImGui::GetStyle();
    s.WindowRounding    = 8.f;
    s.FrameRounding     = 4.f;
    s.ScrollbarRounding = 4.f;
    s.GrabRounding      = 4.f;
    s.WindowBorderSize  = 1.f;
    s.FrameBorderSize   = 0.f;
    s.WindowPadding     = ImVec2(12.f, 12.f);
    s.FramePadding      = ImVec2(8.f, 4.f);
    s.ItemSpacing       = ImVec2(8.f, 6.f);
    s.ScrollbarSize     = 12.f;
    s.GrabMinSize       = 8.f;

    ImVec4 *c = s.Colors;
    // Window background — near-black with slight purple tint
    c[ImGuiCol_WindowBg]            = ImVec4(0.09f, 0.07f, 0.13f, 0.93f);
    c[ImGuiCol_Border]              = ImVec4(0.35f, 0.25f, 0.55f, 0.80f);
    // Title bar
    c[ImGuiCol_TitleBg]             = ImVec4(0.13f, 0.08f, 0.22f, 1.00f);
    c[ImGuiCol_TitleBgActive]       = ImVec4(0.18f, 0.10f, 0.30f, 1.00f);
    // Tabs
    c[ImGuiCol_Tab]                 = ImVec4(0.14f, 0.09f, 0.24f, 1.00f);
    c[ImGuiCol_TabHovered]          = ImVec4(0.38f, 0.20f, 0.65f, 1.00f);
    c[ImGuiCol_TabActive]           = ImVec4(0.30f, 0.15f, 0.55f, 1.00f);
    c[ImGuiCol_TabUnfocused]        = ImVec4(0.10f, 0.07f, 0.18f, 1.00f);
    c[ImGuiCol_TabUnfocusedActive]  = ImVec4(0.22f, 0.12f, 0.38f, 1.00f);
    // Frames / buttons
    c[ImGuiCol_FrameBg]             = ImVec4(0.18f, 0.12f, 0.28f, 0.70f);
    c[ImGuiCol_FrameBgHovered]      = ImVec4(0.28f, 0.18f, 0.42f, 0.85f);
    c[ImGuiCol_FrameBgActive]       = ImVec4(0.38f, 0.22f, 0.60f, 1.00f);
    c[ImGuiCol_Button]              = ImVec4(0.25f, 0.14f, 0.42f, 1.00f);
    c[ImGuiCol_ButtonHovered]       = ImVec4(0.38f, 0.22f, 0.62f, 1.00f);
    c[ImGuiCol_ButtonActive]        = ImVec4(0.50f, 0.30f, 0.80f, 1.00f);
    // Sliders / grabs
    c[ImGuiCol_SliderGrab]          = ImVec4(0.55f, 0.30f, 0.90f, 1.00f);
    c[ImGuiCol_SliderGrabActive]    = ImVec4(0.70f, 0.45f, 1.00f, 1.00f);
    c[ImGuiCol_CheckMark]           = ImVec4(0.70f, 0.45f, 1.00f, 1.00f);
    // Header (collapsible sections, etc.)
    c[ImGuiCol_Header]              = ImVec4(0.22f, 0.13f, 0.38f, 0.70f);
    c[ImGuiCol_HeaderHovered]       = ImVec4(0.35f, 0.20f, 0.58f, 0.85f);
    c[ImGuiCol_HeaderActive]        = ImVec4(0.45f, 0.28f, 0.72f, 1.00f);
    // Scrollbar
    c[ImGuiCol_ScrollbarBg]         = ImVec4(0.09f, 0.07f, 0.13f, 0.60f);
    c[ImGuiCol_ScrollbarGrab]       = ImVec4(0.35f, 0.20f, 0.55f, 1.00f);
    // Text
    c[ImGuiCol_Text]                = ImVec4(0.90f, 0.88f, 0.95f, 1.00f);
    c[ImGuiCol_TextDisabled]        = ImVec4(0.50f, 0.46f, 0.56f, 1.00f);
    // Separator
    c[ImGuiCol_Separator]           = ImVec4(0.35f, 0.25f, 0.55f, 0.60f);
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
    ImGui::Text("Plugin: RMiHARG");
    ImGui::Spacing();

    ImGui::TextDisabled("Toggle: R1 + Square");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextDisabled("Retail Fortnite CUSA07022 / CUSA07669");
    ImGui::TextDisabled("GoldHEN Plugin — FW 14.02");
    ImGui::TextDisabled("SELF format: infinity-compatible");
}

// ---- Public entry point: call every frame from draw_ui_on_canvas() ----
// menu_anim: 0.0 = fully closed, 1.0 = fully open (set by imgui_bridge_tick())

extern "C" void imgui_menu_render(float menu_anim)
{
    if (!s_initialized) {
        apply_menu_style();
        s_initialized = true;
    }

    if (menu_anim <= 0.001f) return;  // fully closed, skip render

    // Animate window position: slide in from left
    // menu_anim=0 → x = MENU_X - MENU_W (off screen left)
    // menu_anim=1 → x = MENU_X (fully on screen)
    float slide_x = MENU_X - MENU_W * (1.f - menu_anim);
    float alpha   = menu_anim;

    ImGui::SetNextWindowPos(ImVec2(slide_x, MENU_Y), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(MENU_W, MENU_H), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.93f * alpha);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize
                           | ImGuiWindowFlags_NoMove
                           | ImGuiWindowFlags_NoScrollbar
                           | ImGuiWindowFlags_NoScrollWithMouse
                           | ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);

    if (ImGui::Begin("RMiHARG", nullptr, flags)) {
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
    }
    ImGui::End();
    ImGui::PopStyleVar();
}
