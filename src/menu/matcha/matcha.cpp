#define IMGUI_DEFINE_MATH_OPERATORS
#include <menu/matcha/matcha.h>

#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

#include <settings.h>
#include <features/config/config.h>
#include <features/lighting/world/world.h>
#include <features/lua/editor/editor.h>
#include <menu/keybind/keybind.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <random>
#include <string>
#include <unordered_map>

namespace matcha {

namespace col {
    constexpr ImU32 WinBg       = IM_COL32( 12,  11,  16, 255);
    constexpr ImU32 TitleBg     = IM_COL32(  8,   7,  12, 255);
    constexpr ImU32 WinBorder   = IM_COL32( 26,  25,  31, 255);
    constexpr ImU32 CardBg      = IM_COL32( 16,  16,  20, 255);
    constexpr ImU32 CardBorder  = IM_COL32( 20,  19,  24, 255);
    constexpr ImU32 Sep         = IM_COL32( 21,  20,  25, 255);
    constexpr ImU32 Control     = IM_COL32( 22,  21,  26, 255);
    constexpr ImU32 ControlHov  = IM_COL32( 26,  25,  31, 255);
    constexpr ImU32 ControlLine = IM_COL32( 30,  29,  34, 255);
    constexpr ImU32 ControlLineH= IM_COL32( 46,  45,  52, 255);
    constexpr ImU32 Track       = IM_COL32( 23,  22,  27, 255);
    constexpr ImU32 TrackLine   = IM_COL32( 28,  27,  32, 255);
    constexpr ImU32 Knob        = IM_COL32(182, 181, 186, 255);
    constexpr ImU32 KnobHot     = IM_COL32(232, 231, 236, 255);
    constexpr ImU32 Bright      = IM_COL32(210, 209, 214, 255);
    constexpr ImU32 Text        = IM_COL32(136, 135, 141, 255);
    constexpr ImU32 TextHov     = IM_COL32(172, 171, 177, 255);
    constexpr ImU32 Value       = IM_COL32(118, 117, 122, 255);
    constexpr ImU32 Dim         = IM_COL32( 74,  76,  82, 255);
    constexpr ImU32 Help        = IM_COL32( 70,  70,  75, 255);
    constexpr ImU32 Arrow       = IM_COL32( 84,  84,  88, 255);
    constexpr ImU32 Footer      = IM_COL32( 78,  78,  83, 255);
    constexpr ImU32 TabPill     = IM_COL32( 20,  19,  24, 255);
    constexpr ImU32 TabPillLine = IM_COL32( 26,  24,  30, 255);
    constexpr ImU32 Accent      = IM_COL32(172,  68, 134, 255);
    constexpr ImU32 AccentHi    = IM_COL32(196,  92, 158, 255);
    constexpr ImU32 AccentDim   = IM_COL32(106,  48,  86, 255);
    constexpr ImU32 SubHl       = IM_COL32(236, 140, 202,  24);
    constexpr ImU32 SubHlLine   = IM_COL32(236, 140, 202,  44);
    constexpr ImU32 Green       = IM_COL32( 98, 206, 130, 255);
    constexpr ImU32 WmBg        = IM_COL32( 13,  12,  16, 255);
    constexpr ImU32 WmBorder    = IM_COL32( 30,  29,  35, 255);
    constexpr ImU32 WmDivider   = IM_COL32( 26,  25,  30, 255);
    constexpr ImU32 WmText      = IM_COL32( 80,  79,  84, 255);
    constexpr ImU32 WmUnit      = IM_COL32( 52,  51,  57, 255);
    constexpr ImU32 Popup       = IM_COL32( 18,  17,  22, 255);
    constexpr ImU32 PopupHov    = IM_COL32( 27,  26,  32, 255);
}

constexpr float kFs      = 10.5f;   // UI text
constexpr float kFsSmall = 10.5f;   // footer
constexpr float kFsTiny  = 7.5f;    // watermark pill
static const ImVec2 kMenuSize(528.0f, 841.0f);

static ImFont* g_reg = nullptr;
static ImFont* g_med = nullptr;

// ------------------------------------------------------------------ state --

using Config = settings::matcha::ui_config_t;
static Config& g_cfg = settings::matcha::ui;

}

namespace settings::matcha
{
	static ImGuiKey key_from_vk(int vk)
	{
		const ImGuiKey key = keybind::vk_to_imgui_key(vk);
		return key == ImGuiKey_None ? ImGuiKey_None : key;
	}

	static int vk_from_key(int key)
	{
		return keybind::imgui_key_to_vk(static_cast<ImGuiKey>(key));
	}

	static const char* config_name(int index)
	{
		static const char* names[] = { "default", "legit", "rage", "hvh" };
		if (index < 0 || index >= (int)(sizeof(names) / sizeof(names[0])))
			return names[0];
		return names[index];
	}

	static int aim_part_to_target(int source_index)
	{
		static const int table[] = { 1, 2, 2, 3, 4, 2 };
		return table[ImClamp(source_index, 0, 5)];
	}

	static int aim_part_from_target(int target_index)
	{
		switch (target_index)
		{
		case 1: return 0;
		case 2: return 1;
		case 3: return 3;
		case 4: return 4;
		default: return 1;
		}
	}

	static int silent_part_to_target(int source_index)
	{
		static const int table[] = { 2, 3, 3, 4, 5, 0 };
		return table[ImClamp(source_index, 0, 5)];
	}

	static int silent_part_from_target(int target_index)
	{
		switch (target_index)
		{
		case 0: return 5;
		case 1: return 5;
		case 2: return 0;
		case 3: return 1;
		case 4: return 3;
		case 5: return 4;
		default: return 5;
		}
	}

	void sync_from_target()
	{
		ui_config_t& u = ui;
		u.aimEnabled = settings::aimbot::enabled;
		u.aimKey = static_cast<int>(key_from_vk(settings::aimbot::keybind));
		u.aimTeam = settings::aimbot::teamcheck;
		u.aimHealth = settings::aimbot::health_check_enabled;
		u.aimSticky = settings::aimbot::sticky_aim;
		u.aimPart = aim_part_from_target(settings::aimbot::target_part);
		u.aimType = ImClamp(settings::aimbot::mode, 0, 1);
		u.predEnabled = settings::aimbot::enable_prediction;
		u.predX = settings::aimbot::prediction_x / 10.0f;
		u.predY = settings::aimbot::prediction_y / 10.0f;
		u.smoothEnabled = settings::aimbot::smoothing;
		u.smoothX = settings::aimbot::smoothingx;
		u.smoothY = settings::aimbot::smoothingy;
		u.smoothStyle = ImClamp(settings::aimbot::smoothing_style, 0, 3);
		u.fovShow = settings::aimbot::draw_fov;
		u.fovRadius = settings::aimbot::fov;

		u.silentEnabled = settings::silentaim::enabled;
		u.silentKey = static_cast<int>(key_from_vk(settings::silentaim::keybind));
		u.silentTeam = settings::silentaim::teamcheck;
		u.silentVisible = settings::silentaim::raycast_enabled;
		u.silentHealth = settings::silentaim::health_check_enabled;
		u.silentSticky = settings::silentaim::sticky_aim;
		u.silentPart = silent_part_from_target(settings::silentaim::target_part);
		u.silentPred = settings::silentaim::enable_prediction;
		u.silentPredX = settings::silentaim::prediction_x / 10.0f;
		u.silentPredY = settings::silentaim::prediction_y / 10.0f;
		u.silentFovShow = settings::silentaim::draw_fov;
		u.silentFov = settings::silentaim::fov;

		u.trigEnabled = settings::triggerbot::enabled;
		u.trigKey = static_cast<int>(key_from_vk(settings::triggerbot::keybind));
		u.trigTeam = settings::triggerbot::teamcheck;
		u.trigDelay = static_cast<float>(settings::triggerbot::min_delay_ms);
		u.trigRelease = static_cast<float>(settings::triggerbot::max_delay_ms);

		u.espEnabled = settings::visuals::enable_enemies;
		u.espTeam = settings::visuals::teamcheck;
		u.espBox = settings::visuals::box;
		u.espBoxType = ImClamp(settings::visuals::box_type, 0, 2);
		u.espName = settings::visuals::name;
		u.espHealth = settings::visuals::healthbar;
		u.espDist = settings::visuals::distance;
		u.espMaxDist = settings::visuals::max_distance;
		u.chams = settings::visuals::chams;
		u.chamsMat = ImClamp(settings::visuals::chams_type, 0, 2);
		u.chamsFill = settings::visuals::chams_fill_color[3];
		u.radar = settings::visuals::radar_enabled;
		u.radarRange = settings::visuals::radar_size;

		u.noFog = !settings::lighting::fog::enabled;
		u.noShadows = settings::lighting::shadows::disable;
		u.timeOfDay = settings::lighting::clocktime::clock_time;
		u.fullbright = settings::lighting::exposure::enabled;
		u.brightness = settings::lighting::exposure::exposure;

		u.wBrightness = settings::lighting::world::brightness_enabled;
		u.wBrightnessValue = settings::lighting::world::brightness_value;
		u.wAmbient = settings::lighting::world::ambient_enabled;
		u.wAmbientR = settings::lighting::world::ambient_r;
		u.wAmbientG = settings::lighting::world::ambient_g;
		u.wAmbientB = settings::lighting::world::ambient_b;
		u.wOutdoor = settings::lighting::world::outdoor_ambient_enabled;
		u.wOutdoorR = settings::lighting::world::outdoor_ambient_r;
		u.wOutdoorG = settings::lighting::world::outdoor_ambient_g;
		u.wOutdoorB = settings::lighting::world::outdoor_ambient_b;
		u.wColorTop = settings::lighting::world::colorshift_top_enabled;
		u.wColorTopR = settings::lighting::world::colorshift_top_r;
		u.wColorTopG = settings::lighting::world::colorshift_top_g;
		u.wColorTopB = settings::lighting::world::colorshift_top_b;
		u.wColorBottom = settings::lighting::world::colorshift_bottom_enabled;
		u.wColorBottomR = settings::lighting::world::colorshift_bottom_r;
		u.wColorBottomG = settings::lighting::world::colorshift_bottom_g;
		u.wColorBottomB = settings::lighting::world::colorshift_bottom_b;
		u.wSky = settings::lighting::world::sky_enabled;
		u.skybox = settings::lighting::world::skybox_preset;
		u.wStars = settings::lighting::world::stars_enabled;
		u.wStarCount = static_cast<float>(settings::lighting::world::star_count);
		u.wSun = settings::lighting::world::sun_texture_enabled;
		u.wMoon = settings::lighting::world::moon_texture_enabled;
		u.wReapply = settings::lighting::world::reapply_interval;

		u.armMod = settings::arm_modifier::enabled;
		u.hitLogs = settings::rage::hitlogs::enabled;
		u.armMaterial = settings::arm_modifier::material;
		u.armR = settings::arm_modifier::color[0];
		u.armG = settings::arm_modifier::color[1];
		u.armB = settings::arm_modifier::color[2];

		u.speed = settings::movement::speedhack::enabled;
		u.speedKey = static_cast<int>(key_from_vk(settings::movement::speedhack::keybind));
		u.walkSpeed = settings::movement::speedhack::speed;
		u.jumpPower = settings::movement::jumphack::value;
		u.fly = settings::movement::flyhack::enabled;
		u.flyKey = static_cast<int>(key_from_vk(settings::movement::flyhack::keybind));
		u.flySpeed = settings::movement::flyhack::speed;
		u.noclip = settings::rage::noclip;
		u.antiAfk = settings::exploits::antiafk::enabled;

		u.menuKey = static_cast<int>(key_from_vk(settings::menu::menu_keybind));
		u.watermark = settings::menu::watermark;
		u.streamproof = settings::menu::streamproof;
		u.vsync = settings::menu::vsync;
		u.npcAim = settings::silentaim::target_npcs;
		u.npcEsp = settings::visuals::npc_esp;
		u.npcDist = settings::visuals::npc_esp_max_distance;
		u.teamsUse = settings::rage::playerlist::enabled;
	}

	void sync_to_target()
	{
		ui_config_t& u = ui;
		settings::aimbot::enabled = u.aimEnabled;
		settings::aimbot::keybind = vk_from_key(u.aimKey);
		settings::aimbot::teamcheck = u.aimTeam;
		settings::aimbot::health_check_enabled = u.aimHealth;
		settings::aimbot::sticky_aim = u.aimSticky;
		settings::aimbot::target_part = aim_part_to_target(u.aimPart);
		settings::aimbot::mode = u.aimType;
		settings::aimbot::enable_prediction = u.predEnabled;
		settings::aimbot::prediction_x = u.predX * 10.0f;
		settings::aimbot::prediction_y = u.predY * 10.0f;
		settings::aimbot::smoothing = u.smoothEnabled;
		settings::aimbot::smoothingx = u.smoothX;
		settings::aimbot::smoothingy = u.smoothY;
		settings::aimbot::smoothing_style = u.smoothStyle;
		settings::aimbot::draw_fov = u.fovShow;
		settings::aimbot::fov = u.fovRadius;

		settings::silentaim::enabled = u.silentEnabled;
		settings::silentaim::keybind = vk_from_key(u.silentKey);
		settings::silentaim::teamcheck = u.silentTeam;
		settings::silentaim::health_check_enabled = u.silentHealth;
		settings::silentaim::sticky_aim = u.silentSticky;
		settings::silentaim::target_part = silent_part_to_target(u.silentPart);
		settings::silentaim::raycast_enabled = u.silentVisible;
		settings::silentaim::enable_prediction = u.silentPred;
		settings::silentaim::prediction_x = u.silentPredX * 10.0f;
		settings::silentaim::prediction_y = u.silentPredY * 10.0f;
		settings::silentaim::draw_fov = u.silentFovShow;
		settings::silentaim::fov = u.silentFov;

		settings::triggerbot::enabled = u.trigEnabled;
		settings::triggerbot::keybind = vk_from_key(u.trigKey);
		settings::triggerbot::teamcheck = u.trigTeam;
		settings::triggerbot::min_delay_ms = static_cast<int>(u.trigDelay);
		settings::triggerbot::max_delay_ms = static_cast<int>(u.trigRelease);

		settings::visuals::enable_enemies = u.espEnabled;
		settings::visuals::teamcheck = u.espTeam;
		settings::visuals::box = u.espBox;
		settings::visuals::box_type = u.espBoxType;
		settings::visuals::name = u.espName;
		settings::visuals::healthbar = u.espHealth;
		settings::visuals::distance = u.espDist;
		settings::visuals::max_distance_enabled = u.espEnabled;
		settings::visuals::max_distance = u.espMaxDist;
		settings::visuals::chams = u.chams;
		settings::visuals::chams_type = u.chamsMat;
		settings::visuals::chams_fill_color[3] = u.chamsFill;
		settings::visuals::radar_enabled = u.radar;
		settings::visuals::radar_size = u.radarRange;

		settings::lighting::fog::enabled = !u.noFog;
		settings::lighting::shadows::disable = u.noShadows;
		settings::lighting::clocktime::enabled = std::fabs(u.timeOfDay - 12.0f) > 0.01f;
		settings::lighting::clocktime::clock_time = u.timeOfDay;
		settings::lighting::exposure::enabled = u.fullbright;
		settings::lighting::exposure::exposure = u.brightness;

		settings::lighting::world::brightness_enabled = u.wBrightness;
		settings::lighting::world::brightness_value = u.wBrightnessValue;
		settings::lighting::world::ambient_enabled = u.wAmbient;
		settings::lighting::world::ambient_r = u.wAmbientR;
		settings::lighting::world::ambient_g = u.wAmbientG;
		settings::lighting::world::ambient_b = u.wAmbientB;
		settings::lighting::world::outdoor_ambient_enabled = u.wOutdoor;
		settings::lighting::world::outdoor_ambient_r = u.wOutdoorR;
		settings::lighting::world::outdoor_ambient_g = u.wOutdoorG;
		settings::lighting::world::outdoor_ambient_b = u.wOutdoorB;
		settings::lighting::world::colorshift_top_enabled = u.wColorTop;
		settings::lighting::world::colorshift_top_r = u.wColorTopR;
		settings::lighting::world::colorshift_top_g = u.wColorTopG;
		settings::lighting::world::colorshift_top_b = u.wColorTopB;
		settings::lighting::world::colorshift_bottom_enabled = u.wColorBottom;
		settings::lighting::world::colorshift_bottom_r = u.wColorBottomR;
		settings::lighting::world::colorshift_bottom_g = u.wColorBottomG;
		settings::lighting::world::colorshift_bottom_b = u.wColorBottomB;
		settings::lighting::world::sky_enabled = u.wSky;
		settings::lighting::world::skybox_preset = u.skybox;
		settings::lighting::world::stars_enabled = u.wStars;
		settings::lighting::world::star_count = static_cast<int>(u.wStarCount);
		settings::lighting::world::sun_texture_enabled = u.wSun;
		settings::lighting::world::moon_texture_enabled = u.wMoon;
		settings::lighting::world::reapply_interval = u.wReapply;

		settings::arm_modifier::enabled = u.armMod;
		settings::rage::hitlogs::enabled = u.hitLogs;
		settings::arm_modifier::material = u.armMaterial;
		settings::arm_modifier::color[0] = u.armR;
		settings::arm_modifier::color[1] = u.armG;
		settings::arm_modifier::color[2] = u.armB;

		settings::movement::speedhack::enabled = u.speed;
		settings::movement::speedhack::keybind = vk_from_key(u.speedKey);
		settings::movement::speedhack::speed = u.walkSpeed;
		settings::movement::jumphack::enabled = u.infJump;
		settings::movement::jumphack::value = u.jumpPower;
		settings::movement::flyhack::enabled = u.fly;
		settings::movement::flyhack::keybind = vk_from_key(u.flyKey);
		settings::movement::flyhack::speed = u.flySpeed;
		settings::rage::noclip = u.noclip;
		settings::exploits::antiafk::enabled = u.antiAfk;

		settings::menu::menu_keybind = vk_from_key(u.menuKey);
		settings::menu::watermark = u.watermark;
		settings::menu::streamproof = u.streamproof;
		settings::menu::vsync = u.vsync;
		settings::silentaim::target_npcs = u.npcAim;
		settings::visuals::npc_esp = u.npcEsp;
		settings::visuals::npc_esp_max_distance = u.npcDist;
		settings::rage::playerlist::enabled = u.teamsUse;

		static std::string last_autoload;
		const std::string autoload = u.autoload ? config_name(u.config) : "";
		external_config::autoload_config = autoload;
		if (autoload != last_autoload)
		{
			last_autoload = autoload;
			external_config::save();
		}
	}
}

namespace matcha
{
static const char* kTabs[] = { "Combat", "Visuals", "World", "Character", "Options", "Configs", "NPC", "Teams", "Scripts" };
static const char* kUser   = "dogback45";

static int    g_tab = 0;
static double g_tabTime = -10.0;
static bool   g_open = true;
static ImVec2 g_pos(-1, -1);
static ImGuiID g_listening = 0;
static int     g_listenFrame = 0;
static double  g_start = 0.0;

// UI scale. All layout is in menu units (the 528 x 841 reference); drawing
// multiplies by S so text is rasterised at the final size and stays sharp.
static const float kScales[] = { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
static float S = 1.5f;
static float Z(float v) { return v * S; }

static std::unordered_map<ImGuiID, float> g_anim;

// ---------------------------------------------------------------- helpers --

static ImU32 Fade(ImU32 c, float a)
{
    ImU32 alpha = (ImU32)(((c >> IM_COL32_A_SHIFT) & 0xFF) * ImSaturate(a));
    return (c & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
}

static ImU32 Mix(ImU32 a, ImU32 b, float t)
{
    ImVec4 x = ImGui::ColorConvertU32ToFloat4(a), y = ImGui::ColorConvertU32ToFloat4(b);
    return ImGui::ColorConvertFloat4ToU32(ImLerp(x, y, ImSaturate(t)));
}

static float EaseOut(float t) { t = ImSaturate(t); return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }

// Exponential approach toward `target`, stored per ID. First sight snaps to `init`.
static float Anim(ImGuiID id, float target, float speed = 16.0f, float init = -FLT_MAX)
{
    auto it = g_anim.find(id);
    if (it == g_anim.end())
        it = g_anim.emplace(id, init == -FLT_MAX ? target : init).first;
    float& v = it->second;
    const float k = 1.0f - expf(-speed * ImGui::GetIO().DeltaTime);
    v = ImLerp(v, target, k);
    if (fabsf(v - target) < 0.001f) v = target;
    return v;
}

static float& AnimRef(ImGuiID id, float init) { return g_anim.emplace(id, init).first->second; }

// Measured at the unscaled size, i.e. in menu units.
static ImVec2 TextSize(ImFont* f, float size, const char* t, const char* end = nullptr)
{
    return f->CalcTextSizeA(size, FLT_MAX, 0.0f, t, end);
}

// Inter's line box puts the visual centre of mixed-case text at ~0.61 em.
// The reference sets its UI text a shade heavier than Inter Medium, so every
// string gets a faint sub-pixel second pass.
static void TextAt(ImDrawList* dl, ImFont* f, float size, ImVec2 p, ImU32 c, const char* t, const char* end = nullptr)
{
    const float px = Z(size);
    const ImVec2 at(IM_ROUND(p.x), IM_ROUND(p.y - px * 0.53f));
    dl->AddText(f, px, at, c, t, end);
    dl->AddText(f, px, at + ImVec2(Z(0.3f), 0.0f), Fade(c, 0.55f), t, end);
}

// Inter ships Regular + Medium only; a small double strike reads as semibold.
static void TextBold(ImDrawList* dl, ImFont* f, float size, ImVec2 p, ImU32 c, const char* t)
{
    TextAt(dl, f, size, p, c, t);
    dl->AddText(f, Z(size), ImVec2(IM_ROUND(p.x) + Z(0.45f), IM_ROUND(p.y - Z(size) * 0.53f)), c, t);
}

static void TextRight(ImDrawList* dl, ImFont* f, float size, ImVec2 p, ImU32 c, const char* t)
{
    TextAt(dl, f, size, ImVec2(p.x - Z(TextSize(f, size, t).x), p.y), c, t);
}

static void FadeVerts(ImDrawList* dl, int from, float a)
{
    if (a >= 1.0f) return;
    for (int i = from; i < dl->VtxBuffer.Size; ++i)
        dl->VtxBuffer[i].col = Fade(dl->VtxBuffer[i].col, a);
}

static void ShiftVerts(ImDrawList* dl, int from, ImVec2 d)
{
    if (d.x == 0.0f && d.y == 0.0f) return;
    for (int i = from; i < dl->VtxBuffer.Size; ++i)
        dl->VtxBuffer[i].pos += d;
}

static void ScaleVerts(ImDrawList* dl, int from, ImVec2 c, float s)
{
    if (s == 1.0f) return;
    for (int i = from; i < dl->VtxBuffer.Size; ++i)
        dl->VtxBuffer[i].pos = c + (dl->VtxBuffer[i].pos - c) * s;
}

// 1px line that fades out toward both ends.
static void SoftLine(ImDrawList* dl, ImVec2 a, float w, float h, ImU32 c, float fade = 16.0f)
{
    const ImU32 z = Fade(c, 0.0f);
    dl->AddRectFilledMultiColor(a, a + ImVec2(fade, h), z, c, c, z);
    dl->AddRectFilled(a + ImVec2(fade, 0), a + ImVec2(w - fade, h), c);
    dl->AddRectFilledMultiColor(a + ImVec2(w - fade, 0), a + ImVec2(w, h), c, z, z, c);
}

static const char* KeyName(int k, char* buf, size_t n)
{
    switch (k) {
    case ImGuiKey_None:        return "none";
    case ImGuiKey_MouseLeft:   return "mouse1";
    case ImGuiKey_MouseRight:  return "mouse2";
    case ImGuiKey_MouseMiddle: return "mouse3";
    case ImGuiKey_MouseX1:     return "xbutton1";
    case ImGuiKey_MouseX2:     return "xbutton2";
    default: break;
    }
    snprintf(buf, n, "%s", ImGui::GetKeyName((ImGuiKey)k));
    for (char* p = buf; *p; ++p) *p = (char)tolower((unsigned char)*p);
    return buf;
}

// Small styled tooltip used by the (?) marks.
static void Tooltip(const char* text)
{
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Z(8), Z(6)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Z(4));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, col::Popup);
    ImGui::PushStyleColor(ImGuiCol_Border, col::ControlLine);
    ImGui::PushStyleColor(ImGuiCol_Text, col::Text);
    ImGui::BeginTooltip();
    ImGui::PushFont(g_med, Z(kFs));
    ImGui::PushTextWrapPos(Z(200.0f));
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::EndTooltip();
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(2);
}

// ---------------------------------------------------------------- layout --

// Current card being filled. Widgets stack downward from `y` (menu space).
struct Ctx {
    ImDrawList* dl = nullptr;
    ImVec2 O;          // screen position of menu-space origin (with tab slide)
    float  x = 0, w = 0, y = 0;
    float  top = 0;
    ImGuiID card = 0;
    int    contentVtx = 0;
    float  contentAlpha = 1.0f;
};
static Ctx C;

// Menu units -> screen, snapped to whole pixels.
static ImVec2 P(float x, float y) { return C.O + ImVec2(IM_ROUND(x * S), IM_ROUND(y * S)); }

static void BeginCard(const char* name, float x, float w, float top,
                      const char* title, const char* const* subs = nullptr, int nsubs = 0, int* sub = nullptr)
{
    ImGui::PushID(name);
    C.card = ImGui::GetID("##card");
    C.x = x; C.w = w; C.top = top;

    // Clip to last frame's animated height so growing / shrinking cards reveal smoothly.
    auto it = g_anim.find(C.card);
    const float shown = it != g_anim.end() ? it->second : 2000.0f;

    C.dl->ChannelsSplit(2);
    C.dl->ChannelsSetCurrent(1);
    ImGui::PushClipRect(P(x, top), P(x + w, top + shown), true);

    const float sepY = subs ? top + 32.0f : top + 25.5f;
    if (subs) {
        float xs[8], ws[8];
        bool hovs[8];
        float tx = x + 18.0f;
        for (int i = 0; i < nsubs && i < 8; ++i) {
            const float tw = TextSize(g_med, kFs, subs[i]).x;
            const ImRect bb(P(tx - 7, top + 9.5f), P(tx + tw + 7, top + 27.5f));
            const ImGuiID id = ImGui::GetID(subs[i]);
            ImGui::ItemAdd(bb, id);
            bool held;
            if (ImGui::ButtonBehavior(bb, id, &hovs[i], &held) && *sub != i) {
                *sub = i;
                AnimRef(C.card + 7, 1.0f) = 0.0f;   // restart the content fade
            }
            xs[i] = tx; ws[i] = tw;
            tx += tw + 17.5f;
        }

        // light pink pill that glides behind the active sub-tab
        const float hx = Anim(C.card + 20, xs[*sub] - 7.0f, 16.0f);
        const float hw = Anim(C.card + 21, ws[*sub] + 14.0f, 16.0f);
        const ImVec2 ha = P(hx, top + 9.5f), hb = P(hx + hw, top + 27.5f);
        C.dl->AddRectFilled(ha, hb, col::SubHl, (hb.y - ha.y) * 0.5f);
        C.dl->AddRect(ha, hb, col::SubHlLine, (hb.y - ha.y) * 0.5f);

        for (int i = 0; i < nsubs && i < 8; ++i) {
            const ImGuiID id = ImGui::GetID(subs[i]);
            const float a = Anim(id, *sub == i ? 1.0f : 0.0f, 14.0f);
            const float h = Anim(id + 1, hovs[i] ? 1.0f : 0.0f, 18.0f);
            TextAt(C.dl, g_med, kFs, P(xs[i], top + 18.5f), Mix(Mix(col::Dim, col::Text, h), col::AccentHi, a), subs[i]);
        }
    } else {
        TextAt(C.dl, g_med, kFs, P(x + 12.0f, top + 16.5f), col::Text, title);
    }
    SoftLine(C.dl, P(x + 1, sepY), Z(w - 2), Z(1.5f), col::Sep, Z(16.0f));

    C.y = subs ? top + 37.75f : top + 31.0f;
    C.contentVtx = C.dl->VtxBuffer.Size;
    C.contentAlpha = EaseOut(Anim(C.card + 7, 1.0f, 9.0f));
    ImGui::PushID(sub ? *sub : 0);
}

// Returns the top of the next card in the column.
static float EndCard()
{
    ImGui::PopID();
    FadeVerts(C.dl, C.contentVtx, C.contentAlpha);
    ShiftVerts(C.dl, C.contentVtx, ImVec2(0, IM_ROUND(Z((1.0f - C.contentAlpha) * 5.0f))));

    const float target = C.y + 10.0f - C.top;
    const float h = Anim(C.card, target, 14.0f);

    ImGui::PopClipRect();
    C.dl->ChannelsSetCurrent(0);
    const ImVec2 a = P(C.x, C.top), b = P(C.x + C.w, C.top + h);
    C.dl->AddRectFilled(a, b, col::CardBg, Z(4));
    C.dl->AddRect(a, b, col::CardBorder, Z(4));
    C.dl->ChannelsMerge();
    ImGui::PopID();
    return C.top + h + 8.0f;
}

// ---------------------------------------------------------------- widgets --

static void Keybind(ImGuiID id, int* key, float right, float cy)
{
    char buf[32];
    const bool listening = g_listening == id;
    const char* label = listening ? "..." : KeyName(*key, buf, sizeof(buf));
    const float tw = TextSize(g_med, kFs, label).x;
    const float w = Anim(id + 3, ImMax(35.0f, tw + 20.0f), 18.0f);

    const ImRect bb(P(right - w, cy - 9), P(right, cy + 9));
    ImGui::ItemAdd(bb, id);
    bool hov, held;
    if (ImGui::ButtonBehavior(bb, id, &hov, &held) && !listening) {
        g_listening = id;
        g_listenFrame = ImGui::GetFrameCount();
    }

    if (listening && ImGui::GetFrameCount() > g_listenFrame) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
            g_listening = 0;
        } else if (ImGui::IsKeyPressed(ImGuiKey_Backspace, false) || ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
            *key = ImGuiKey_None;
            g_listening = 0;
        } else {
            for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k) {
                if (k == ImGuiKey_MouseWheelX || k == ImGuiKey_MouseWheelY) continue;
                if (k >= ImGuiKey_ReservedForModCtrl && k <= ImGuiKey_ReservedForModSuper) continue;
                if (ImGui::IsKeyPressed((ImGuiKey)k, false)) {
                    *key = k;
                    g_listening = 0;
                    break;
                }
            }
        }
    }

    const float h = Anim(id + 1, hov ? 1.0f : 0.0f, 18.0f);
    const float l = Anim(id + 2, listening ? 1.0f : 0.0f, 14.0f);
    const float pulse = 0.55f + 0.45f * sinf((float)ImGui::GetTime() * 6.0f);
    C.dl->AddRectFilled(bb.Min, bb.Max, Mix(col::Control, col::ControlHov, h), Z(9));
    C.dl->AddRect(bb.Min, bb.Max, Mix(Mix(col::ControlLine, col::ControlLineH, h), col::Accent, l * pulse), Z(9));

    // Label fades through the width change.
    const float cx = (bb.Min.x + bb.Max.x) * 0.5f;
    const float sy = (bb.Min.y + bb.Max.y) * 0.5f;
    const ImU32 c = Mix(Mix(col::Text, col::TextHov, h), col::AccentHi, l);
    if (listening) {
        // three dots that bounce in sequence
        for (int i = 0; i < 3; ++i) {
            const float ph = (float)ImGui::GetTime() * 7.0f - i * 0.9f;
            const float dy = -fmaxf(0.0f, sinf(ph)) * 1.6f;
            C.dl->AddCircleFilled(ImVec2(cx + Z(-5.0f + i * 5.0f), sy + Z(0.5f + dy)), Z(1.2f), c, 8);
        }
    } else {
        TextAt(C.dl, g_med, kFs, ImVec2(cx - Z(tw * 0.5f), sy), c, label);
    }
}

static void HelpMark(float cx, float cy, const char* help)
{
    const ImRect bb(P(cx - 6, cy - 7), P(cx + 6, cy + 7));
    const ImGuiID id = ImGui::GetID(help);
    ImGui::ItemAdd(bb, id);
    const bool hov = ImGui::IsItemHovered();
    const float h = Anim(id, hov ? 1.0f : 0.0f, 18.0f);
    const float tw = TextSize(g_med, kFs, "?").x;
    TextAt(C.dl, g_med, kFs, P(cx - tw * 0.5f, cy), Mix(col::Help, col::Text, h), "?");
    if (hov) Tooltip(help);
}

static bool Checkbox(const char* label, bool* v, int* key = nullptr, const char* help = nullptr)
{
    const float cy = C.y + 11.25f;
    C.y += 22.5f;

    const ImGuiID id = ImGui::GetID(label);
    const float lw = TextSize(g_med, kFs, label).x;
    const ImRect bb(P(C.x + 12, cy - 8), P(C.x + 34 + lw + 4, cy + 8));
    ImGui::ItemAdd(bb, id);
    bool hov, held;
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hov, &held);
    if (pressed) *v = !*v;

    const float t = Anim(id, *v ? 1.0f : 0.0f, 16.0f);
    const float h = Anim(id + 1, hov ? 1.0f : 0.0f, 18.0f);
    const float pr = Anim(id + 2, held ? 1.0f : 0.0f, 24.0f);

    // box shrinks a touch while pressed
    const ImVec2 c = P(C.x + 20, cy);
    const float r = Z(8.0f - pr * 1.0f);
    const ImVec2 a = c - ImVec2(r, r), b = c + ImVec2(r, r);
    C.dl->AddRectFilled(a, b, Mix(col::Control, col::ControlHov, h), Z(3));
    if (t > 0.001f) {
        // accent fill grows from the centre
        const float s = r * EaseOut(t);
        C.dl->AddRectFilled(c - ImVec2(s, s), c + ImVec2(s, s), Fade(col::Accent, ImSaturate(t * 1.4f)), Z(3));
    }
    C.dl->AddRect(a, b, Mix(Mix(col::ControlLine, col::ControlLineH, h), col::AccentHi, t), Z(3));

    TextAt(C.dl, g_med, kFs, P(C.x + 34, cy), Mix(Mix(col::Text, col::TextHov, h), col::Bright, t * 0.35f), label);

    if (key)  Keybind(id + 10, key, C.x + C.w - 9, cy);
    if (help) HelpMark(C.x + C.w - 15, cy, help);
    return pressed;
}

static void KeybindRow(const char* label, int* key)
{
    const float cy = C.y + 11.25f;
    C.y += 22.5f;
    TextAt(C.dl, g_med, kFs, P(C.x + 12, cy), col::Text, label);
    Keybind(ImGui::GetID(label), key, C.x + C.w - 9, cy);
}

static bool Slider(const char* label, float* v, float mn, float mx, const char* fmt)
{
    const float ly = C.y + 7.25f, ty = C.y + 21.75f;
    C.y += 33.5f;

    const ImGuiID id = ImGui::GetID(label);
    const float x0 = C.x + 12, x1 = C.x + C.w - 12;
    const float kr = 4.5f;
    const ImRect bb(P(x0 - 2, ty - 8), P(x1 + 2, ty + 8));
    ImGui::ItemAdd(bb, id);
    bool hov, held;
    ImGui::ButtonBehavior(bb, id, &hov, &held, ImGuiButtonFlags_PressedOnClick);

    bool changed = false;
    if (held) {
        const float t = ImSaturate((ImGui::GetIO().MousePos.x - P(x0 + kr, 0).x) / Z(x1 - x0 - kr * 2));
        float nv = mn + t * (mx - mn);
        if (strstr(fmt, ".0f") || !strchr(fmt, '.')) nv = roundf(nv);
        changed = nv != *v;
        *v = nv;
    }

    const float frac = ImSaturate((*v - mn) / (mx - mn));
    const float f = Anim(id, frac, 20.0f);
    const float h = Anim(id + 1, (hov || held) ? 1.0f : 0.0f, 18.0f);
    const float g = Anim(id + 2, held ? 1.0f : 0.0f, 18.0f);

    // label + value (value brightens while dragging)
    char val[32];
    snprintf(val, sizeof(val), fmt, *v);
    TextAt(C.dl, g_med, kFs, P(C.x + 12, ly), Mix(col::Text, col::TextHov, h), label);
    TextRight(C.dl, g_med, kFs, P(C.x + C.w - 13, ly), Mix(col::Value, col::Bright, g), val);

    const ImVec2 a = P(x0, ty - 2.5f), b = P(x1, ty + 2.5f);
    C.dl->AddRectFilled(a, b, col::Track, Z(2.5f));
    C.dl->AddRect(a, b, Mix(col::TrackLine, col::ControlLine, h), Z(2.5f));

    const float kx = a.x + Z(kr) + f * (b.x - a.x - Z(kr * 2));
    if (kx - a.x > Z(kr))
        C.dl->AddRectFilled(a, ImVec2(kx, b.y), Mix(col::AccentDim, col::Accent, 0.5f + 0.5f * h), Z(2.5f));

    const ImVec2 kc(kx, P(0, ty).y);
    if (g > 0.01f) C.dl->AddCircleFilled(kc, Z(kr + 4.0f * g), Fade(col::Accent, 0.22f * g), 24);
    C.dl->AddCircleFilled(kc, Z(kr + 0.8f * h), Mix(col::Knob, col::KnobHot, g), 20);
    return changed;
}

// Drop-down list body; shared by the live popup and the fade-out ghost.
static void ComboList(ImDrawList* dl, ImVec2 a, float w, const char* const* items, int n, int* idx,
                      float t, bool interactive, ImGuiID id)
{
    const float row = Z(22.0f), pad = Z(4.0f);
    const float fullH = n * row + pad * 2;
    const float h = fullH * EaseOut(t);
    const ImVec2 b = a + ImVec2(w, h);
    dl->PushClipRect(a - ImVec2(1, 1), b + ImVec2(1, 1), true);
    dl->AddRectFilled(a, a + ImVec2(w, fullH), Fade(col::Popup, ImSaturate(t * 2)), Z(4));
    dl->AddRect(a, a + ImVec2(w, fullH), Fade(col::ControlLine, ImSaturate(t * 2)), Z(4));
    for (int i = 0; i < n; ++i) {
        const ImVec2 ra = a + ImVec2(pad, pad + i * row), rb = ra + ImVec2(w - pad * 2, row);
        bool hov = false;
        if (interactive) {
            const ImGuiID rid = id + 100 + i;
            ImGui::ItemAdd(ImRect(ra, rb), rid);
            bool held;
            if (ImGui::ButtonBehavior(ImRect(ra, rb), rid, &hov, &held)) {
                *idx = i;
                ImGui::CloseCurrentPopup();
            }
        }
        const float hv = Anim(id + 100 + i, hov ? 1.0f : 0.0f, 20.0f);
        const float sel = Anim(id + 200 + i, *idx == i ? 1.0f : 0.0f, 16.0f);
        if (hv > 0.01f) dl->AddRectFilled(ra, rb, Fade(col::PopupHov, hv * t), Z(3));
        // items slide in one after another
        const float it = ImSaturate(t * 1.6f - i * 0.08f);
        const float cy = ra.y + row * 0.5f;
        const float sx = Z((1.0f - EaseOut(it)) * -6.0f);
        if (sel > 0.01f)
            dl->AddRectFilled(ImVec2(ra.x + Z(2), cy - Z(4)), ImVec2(ra.x + Z(4), cy + Z(4)), Fade(col::Accent, sel * it), Z(1));
        TextAt(dl, g_med, kFs, ImVec2(ra.x + Z(9 + sel * 3.0f) + sx, cy),
               Fade(Mix(Mix(col::Text, col::Bright, hv), col::Accent, sel), it), items[i]);
    }
    dl->PopClipRect();
}

static bool Combo(const char* label, int* idx, const char* const* items, int n)
{
    const float ly = C.y + 7.0f, top = C.y + 21.0f;
    C.y += 54.0f;

    const ImGuiID id = ImGui::GetID(label);
    char pid[32];
    snprintf(pid, sizeof(pid), "##combo%08X", id);

    const ImRect bb(P(C.x + 12, top), P(C.x + C.w - 12, top + 28));
    ImGui::ItemAdd(bb, id);
    bool hov, held;
    if (ImGui::ButtonBehavior(bb, id, &hov, &held))
        ImGui::OpenPopup(pid);

    const bool open = ImGui::IsPopupOpen(pid);
    const float h = Anim(id + 1, (hov || open) ? 1.0f : 0.0f, 18.0f);
    const float o = Anim(id + 2, open ? 1.0f : 0.0f, 16.0f);

    TextAt(C.dl, g_med, kFs, P(C.x + 12, ly), col::Text, label);
    C.dl->AddRectFilled(bb.Min, bb.Max, Mix(col::Control, col::ControlHov, h), Z(4));
    C.dl->AddRect(bb.Min, bb.Max, Mix(col::ControlLine, col::ControlLineH, h), Z(4));

    const float cy = (bb.Min.y + bb.Max.y) * 0.5f;
    TextBold(C.dl, g_med, kFs, ImVec2(bb.Min.x + Z(11), cy), col::Bright, items[*idx]);

    // chevron flips while open
    const ImVec2 ac(bb.Max.x - Z(18.0f), cy);
    const float s = 1.0f - 2.0f * EaseOut(o);   // 1 = down, -1 = up
    C.dl->AddTriangleFilled(ac + ImVec2(Z(-3.5f), Z(-1.5f * s)), ac + ImVec2(Z(3.5f), Z(-1.5f * s)), ac + ImVec2(0, Z(2.0f * s)),
                            Mix(col::Arrow, col::Text, h));

    const float w = bb.GetWidth();
    const ImVec2 pa(bb.Min.x, bb.Max.y + Z(4.0f));
    const float fullH = Z(n * 22.0f + 8.0f);
    ImGui::SetNextWindowPos(pa);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(0, 0, 0, 0));
    const bool shown = ImGui::BeginPopup(pid, ImGuiWindowFlags_NoMove);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
    if (shown) {
        ImGui::Dummy(ImVec2(w, fullH));
        ComboList(ImGui::GetWindowDrawList(), pa, w, items, n, idx, o, true, id);
        ImGui::EndPopup();
    } else if (o > 0.01f) {
        ComboList(ImGui::GetForegroundDrawList(), pa, w, items, n, idx, o, false, id);
    }
    return false;
}

static bool Button(const char* label)
{
    const float top = C.y + 3.0f;
    C.y += 32.0f;
    const ImGuiID id = ImGui::GetID(label);
    const ImRect bb(P(C.x + 12, top), P(C.x + C.w - 12, top + 25));
    ImGui::ItemAdd(bb, id);
    bool hov, held;
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hov, &held);
    if (pressed) AnimRef(id + 2, 0.0f) = 1.0f;

    const float h = Anim(id + 1, hov ? 1.0f : 0.0f, 18.0f);
    const float flash = Anim(id + 2, 0.0f, 5.0f, 0.0f);
    C.dl->AddRectFilled(bb.Min, bb.Max, Mix(Mix(col::Control, col::ControlHov, h), col::AccentDim, flash * 0.6f), Z(4));
    C.dl->AddRect(bb.Min, bb.Max, Mix(Mix(col::ControlLine, col::ControlLineH, h), col::Accent, flash), Z(4));
    const float tw = TextSize(g_med, kFs, label).x;
    TextAt(C.dl, g_med, kFs, ImVec2((bb.Min.x + bb.Max.x - Z(tw)) * 0.5f, (bb.Min.y + bb.Max.y) * 0.5f),
           Mix(Mix(col::Text, col::Bright, h), col::Bright, flash), label);
    return pressed;
}

// ------------------------------------------------------------------- tabs --

constexpr float kLX = 13.0f, kLW = 247.0f, kRX = 268.0f, kRW = 248.0f, kTop = 76.0f;

static const char* kParts[]    = { "Head", "Torso", "HumanoidRootPart", "Left Arm", "Right Arm", "Closest" };
static const char* kAimTypes[] = { "Mouse", "Camera" };
static const char* kRageTypes[]= { "Character Teleport", "Velocity", "Orbit" };
static const char* kMethods[]  = { "Legacy", "Namecall", "Raycast" };
static const char* kEasing[]   = { "Linear", "Sine", "Quad", "Exponential" };

static void TabCombat()
{
    Config& c = g_cfg;
    static const char* aimSubs[] = { "Aimbot", "Prediction", "Smoothness", "FOV" };
    BeginCard("aimbot", kLX, kLW, kTop, nullptr, aimSubs, 4, &c.aimSub);
    switch (c.aimSub) {
    case 0:
        Checkbox("Enabled", &c.aimEnabled, &c.aimKey);
        Checkbox("Team Check", &c.aimTeam);
        Checkbox("Visible Check", &c.aimVisible);
        Checkbox("Health Check", &c.aimHealth);
        Checkbox("Sticky Aim", &c.aimSticky);
        Slider("Distance", &c.aimDistance, 1, 1000, "%.0f");
        Slider("Sensitivity", &c.aimSens, 0.10f, 1.0f, "%.2f");
        Combo("Hit Part", &c.aimPart, kParts, IM_ARRAYSIZE(kParts));
        Combo("Aim Type", &c.aimType, kAimTypes, IM_ARRAYSIZE(kAimTypes));
        Checkbox("Rage Method", &c.rage, nullptr, "Uses the selected type instead of moving the mouse.");
        Combo("Type", &c.rageType, kRageTypes, IM_ARRAYSIZE(kRageTypes));
        break;
    case 1:
        Checkbox("Enabled", &c.predEnabled);
        Checkbox("Auto Prediction", &c.predAuto);
        Slider("Prediction X", &c.predX, 0.0f, 1.0f, "%.2f");
        Slider("Prediction Y", &c.predY, 0.0f, 1.0f, "%.2f");
        break;
    case 2:
        Checkbox("Enabled", &c.smoothEnabled);
        Slider("Smoothness X", &c.smoothX, 1, 20, "%.1f");
        Slider("Smoothness Y", &c.smoothY, 1, 20, "%.1f");
        Combo("Easing Style", &c.smoothStyle, kEasing, IM_ARRAYSIZE(kEasing));
        break;
    case 3:
        Checkbox("Show FOV", &c.fovShow);
        Checkbox("Filled", &c.fovFilled);
        Checkbox("Dynamic", &c.fovDynamic);
        Slider("Radius", &c.fovRadius, 10, 800, "%.0f");
        Slider("Sides", &c.fovSides, 3, 64, "%.0f");
        break;
    }
    float y = EndCard();

    BeginCard("misc", kLX, kLW, y, "Misc");
    Checkbox("Resolver", &c.resolver);
    Checkbox("Hit Logs", &c.hitLogs);
    EndCard();

    static const char* silentSubs[] = { "Silent Aim", "Prediction", "FOV" };
    BeginCard("silent", kRX, kRW, kTop, nullptr, silentSubs, 3, &c.silentSub);
    switch (c.silentSub) {
    case 0:
        Checkbox("Enabled", &c.silentEnabled, &c.silentKey);
        Checkbox("Team Check", &c.silentTeam);
        Checkbox("Visible Check", &c.silentVisible);
        Checkbox("Health Check", &c.silentHealth);
        Checkbox("Sticky Aim", &c.silentSticky);
        Slider("Distance", &c.silentDistance, 1, 1000, "%.0f");
        Combo("Hit Part", &c.silentPart, kParts, IM_ARRAYSIZE(kParts));
        Combo("Method", &c.silentMethod, kMethods, IM_ARRAYSIZE(kMethods));
        break;
    case 1:
        Checkbox("Enabled", &c.silentPred);
        Slider("Prediction X", &c.silentPredX, 0.0f, 1.0f, "%.2f");
        Slider("Prediction Y", &c.silentPredY, 0.0f, 1.0f, "%.2f");
        break;
    case 2:
        Checkbox("Show FOV", &c.silentFovShow);
        Slider("Radius", &c.silentFov, 10, 800, "%.0f");
        break;
    }
    y = EndCard();

    BeginCard("trigger", kRX, kRW, y, "Trigger Bot");
    Checkbox("Enabled", &c.trigEnabled, &c.trigKey);
    Checkbox("Visible Check", &c.trigVisible);
    Checkbox("Team Check", &c.trigTeam);
    Slider("Hitbox Mul", &c.trigHitbox, 1.0f, 5.0f, "%.2f");
    Slider("Delay (ms)", &c.trigDelay, 1, 500, "%.0f");
    Slider("Release (ms)", &c.trigRelease, 10, 500, "%.0f");
    EndCard();
}

static void TabVisuals()
{
    Config& c = g_cfg;
    static const char* subs[] = { "ESP", "Chams" };
    static const char* boxTypes[] = { "2D", "Corner", "3D" };
    static const char* origins[]  = { "Bottom", "Center", "Mouse" };
    static const char* mats[]     = { "Flat", "Glow", "Wireframe" };
    BeginCard("esp", kLX, kLW, kTop, nullptr, subs, 2, &c.espSub);
    if (c.espSub == 0) {
        Checkbox("Enabled", &c.espEnabled, &c.espKey);
        Checkbox("Team Check", &c.espTeam);
        Checkbox("Box", &c.espBox);
        Checkbox("Name", &c.espName);
        Checkbox("Health Bar", &c.espHealth);
        Checkbox("Distance", &c.espDist);
        Checkbox("Tracers", &c.espTracers);
        Slider("Max Distance", &c.espMaxDist, 50, 5000, "%.0f");
        Combo("Box Type", &c.espBoxType, boxTypes, 3);
        Combo("Tracer Origin", &c.espTracerOrigin, origins, 3);
    } else {
        Checkbox("Enabled", &c.chams);
        Checkbox("Visible Only", &c.chamsVisible);
        Combo("Material", &c.chamsMat, mats, 3);
        Slider("Fill Transparency", &c.chamsFill, 0.0f, 1.0f, "%.2f");
    }
    EndCard();

    float y = kTop;
    BeginCard("crosshair", kRX, kRW, y, "Crosshair");
    Checkbox("Enabled", &c.xhair);
    Slider("Size", &c.xhairSize, 2, 30, "%.0f");
    Slider("Gap", &c.xhairGap, 0, 20, "%.0f");
    Slider("Thickness", &c.xhairThick, 1, 5, "%.0f");
    y = EndCard();
    BeginCard("radar", kRX, kRW, y, "Radar");
    Checkbox("Enabled", &c.radar);
    Slider("Range", &c.radarRange, 50, 1000, "%.0f");
    EndCard();
}

static void TabWorld()
{
    Config& c = g_cfg;
    const char* const* skies = lighting::world::skybox_preset_names();
    const int skyCount = lighting::world::skybox_preset_count();
    static const char* leftSubs[]  = { "Lighting", "Ambient" };
    static const char* rightSubs[] = { "Camera", "Sky" };

    BeginCard("lighting", kLX, kLW, kTop, nullptr, leftSubs, 2, &c.worldSub);
    if (c.worldSub == 0) {
        Checkbox("Fullbright", &c.fullbright);
        Checkbox("No Fog", &c.noFog);
        Checkbox("No Shadows", &c.noShadows);
        Slider("Time of Day", &c.timeOfDay, 0, 24, "%.1f");
        Slider("Exposure", &c.brightness, 0, 5, "%.2f");
        Checkbox("Brightness Override", &c.wBrightness);
        Slider("Brightness Value", &c.wBrightnessValue, 0, 10, "%.2f");
    } else {
        Checkbox("Ambient Color", &c.wAmbient);
        Slider("Ambient R", &c.wAmbientR, 0, 1, "%.2f");
        Slider("Ambient G", &c.wAmbientG, 0, 1, "%.2f");
        Slider("Ambient B", &c.wAmbientB, 0, 1, "%.2f");
        Checkbox("Outdoor Ambient", &c.wOutdoor);
        Slider("Outdoor R", &c.wOutdoorR, 0, 1, "%.2f");
        Slider("Outdoor G", &c.wOutdoorG, 0, 1, "%.2f");
        Slider("Outdoor B", &c.wOutdoorB, 0, 1, "%.2f");
        Checkbox("ColorShift Top", &c.wColorTop);
        Slider("Top R", &c.wColorTopR, 0, 1, "%.2f");
        Slider("Top G", &c.wColorTopG, 0, 1, "%.2f");
        Slider("Top B", &c.wColorTopB, 0, 1, "%.2f");
        Checkbox("ColorShift Bottom", &c.wColorBottom);
        Slider("Bottom R", &c.wColorBottomR, 0, 1, "%.2f");
        Slider("Bottom G", &c.wColorBottomG, 0, 1, "%.2f");
        Slider("Bottom B", &c.wColorBottomB, 0, 1, "%.2f");
    }
    EndCard();

    BeginCard("worldright", kRX, kRW, kTop, nullptr, rightSubs, 2, &c.worldRightSub);
    if (c.worldRightSub == 0) {
        Slider("Field of View", &c.camFov, 30, 120, "%.0f");
        Checkbox("Third Person", &c.thirdPerson, &c.thirdKey);
        Slider("Max Zoom", &c.zoom, 10, 1000, "%.0f");
    } else {
        Checkbox("Skybox Override", &c.wSky);
        if (skyCount > 0)
            Combo("Skybox Preset", &c.skybox, skies, skyCount);
        Checkbox("Stars", &c.wStars);
        Slider("Star Count", &c.wStarCount, 0, 20000, "%.0f");
        Checkbox("Sun Texture", &c.wSun);
        Checkbox("Moon Texture", &c.wMoon);
        Slider("Reapply (s)", &c.wReapply, 0.1f, 10.0f, "%.2f");
    }
    EndCard();
}

static void TabCharacter()
{
    Config& c = g_cfg;
    static const char* charSubs[] = { "Other", "Arms" };
    static const char* armMats[] = { "Default", "Plastic", "Smooth", "Neon", "Wood", "Metal", "Glass" };
    BeginCard("movement", kLX, kLW, kTop, "Movement");
    Checkbox("Speed", &c.speed, &c.speedKey);
    Slider("Walk Speed", &c.walkSpeed, 16, 200, "%.0f");
    Slider("Jump Power", &c.jumpPower, 50, 300, "%.0f");
    Checkbox("Fly", &c.fly, &c.flyKey);
    Slider("Fly Speed", &c.flySpeed, 10, 300, "%.0f");
    Checkbox("Noclip", &c.noclip, &c.noclipKey);
    EndCard();

    BeginCard("other", kRX, kRW, kTop, nullptr, charSubs, 2, &c.charSub);
    if (c.charSub == 0) {
        Checkbox("Infinite Jump", &c.infJump);
        Checkbox("Anti AFK", &c.antiAfk);
        Checkbox("Auto Respawn", &c.autoRespawn);
    } else {
        Checkbox("Arm Modifier", &c.armMod);
        Combo("Material", &c.armMaterial, armMats, 7);
        Slider("Color R", &c.armR, 0, 1, "%.2f");
        Slider("Color G", &c.armG, 0, 1, "%.2f");
        Slider("Color B", &c.armB, 0, 1, "%.2f");
    }
    EndCard();
}

static void TabOptions()
{
    Config& c = g_cfg;
    static const char* dpis[] = { "100%", "125%", "150%", "175%", "200%" };
    BeginCard("menu", kLX, kLW, kTop, "Menu");
    KeybindRow("Menu Key", &c.menuKey);
    Checkbox("Watermark", &c.watermark);
    Checkbox("Keybind List", &c.keybindList);
    Combo("DPI Scale", &c.dpi, dpis, IM_ARRAYSIZE(dpis));
    EndCard();

    BeginCard("perf", kRX, kRW, kTop, "Performance");
    Checkbox("Streamproof", &c.streamproof);
    Checkbox("VSync", &c.vsync);
    Slider("FPS Cap", &c.fpsCap, 30, 360, "%.0f");
    EndCard();
}

static void TabConfigs()
{
    Config& c = g_cfg;
    static const char* cfgs[] = { "default", "legit", "rage", "hvh" };
    BeginCard("configs", kLX, kLW, kTop, "Configs");
    Combo("Config", &c.config, cfgs, 4);
    if (Button("Load")) {
        if (config::load_config(cfgs[c.config])) {
            settings::matcha::sync_from_target();
            external_config::save();
        }
    }
    if (Button("Save")) {
        settings::matcha::sync_to_target();
        config::save_config(cfgs[c.config]);
    }
    if (Button("Delete")) {
        config::delete_config(cfgs[c.config]);
    }
    EndCard();

    BeginCard("cfgopts", kRX, kRW, kTop, "Settings");
    Checkbox("Autoload", &c.autoload);
    if (Button("Open Folder"))
        config::open_file_location();
    EndCard();
}

static void TabNpc()
{
    Config& c = g_cfg;
    BeginCard("npc", kLX, kLW, kTop, "NPC");
    Checkbox("Aim at NPCs", &c.npcAim);
    Checkbox("NPC ESP", &c.npcEsp);
    Checkbox("Health Bar", &c.npcHealth);
    Slider("Max Distance", &c.npcDist, 50, 2000, "%.0f");
    EndCard();
}

static void TabTeams()
{
    Config& c = g_cfg;
    static const char* modes[] = { "Whitelist", "Blacklist" };
    BeginCard("teams", kLX, kLW, kTop, "Teams");
    Checkbox("Use Team List", &c.teamsUse);
    Checkbox("Ignore Friends", &c.teamsFriends);
    Combo("Mode", &c.teamsMode, modes, 2);
    EndCard();
}

// -------------------------------------------------------------- watermark --

static void TabScripts()
{
    ImGui::SetCursorScreenPos(P(13.0f, 76.0f));
    lua_editor::render(ImVec2(Z(502.0f), Z(728.0f)));
}

static void Watermark()
{
    static float  fps = 0.0f, ping = 39.0f;
    static double nextFps = 0.0, nextPing = 0.0;
    static std::mt19937 rng(1234);
    const double now = ImGui::GetTime();
    if (now >= nextFps)  { fps = ImGui::GetIO().Framerate; nextFps = now + 0.5; }
    if (now >= nextPing) { ping = ImClamp(ping + (float)((int)(rng() % 5) - 2), 31.0f, 52.0f); nextPing = now + 2.0; }

    const float a = Anim(ImHashStr("wm"), g_cfg.watermark ? 1.0f : 0.0f, 12.0f);
    if (a < 0.005f) return;

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const int v0 = dl->VtxBuffer.Size;
    const ImVec2 o(IM_ROUND(Z(10.0f)), IM_ROUND(Z(10.0f + (1.0f - EaseOut(a)) * -8.0f)));
    auto L = [](float x, float y) { return ImVec2(IM_ROUND(x * S), IM_ROUND(y * S)); };

    char fpsBuf[16], timeBuf[16], pingBuf[16];
    snprintf(fpsBuf, sizeof(fpsBuf), "%d", (int)(fps + 0.5f));
    const int el = (int)(now - g_start);
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", el / 3600, (el / 60) % 60, el % 60);
    snprintf(pingBuf, sizeof(pingBuf), "%d", (int)ping);

    auto W = [](ImFont* f, float s, const char* t) { return TextSize(f, s, t).x; };
    auto Divider = [&](float x) {   // x in screen space
        dl->AddRectFilled(ImVec2(x - Z(0.5f), o.y + Z(8)), ImVec2(x + Z(1.0f), o.y + Z(25)), col::WmDivider, Z(1));
    };

    // measure first (menu units) so the box hugs its content
    float x = 13.0f;
    const float xMatcha = x;             x += W(g_med, kFs, "Matcha") + 3.0f;
    const float pillW = W(g_med, kFsTiny, "Standard") + 10.0f;
    const float xPill = x;               x += pillW + 7.5f;
    const float xDiv1 = x;               x += 10.5f;
    const float xUser = x;               x += W(g_med, kFs, kUser) + 12.0f;
    const float xDiv2 = x;               x += 11.5f;
    const float xFps = x;                x += W(g_med, kFs, fpsBuf) + 3.0f;
    const float xFpsU = x;               x += W(g_med, kFs, "FPS") + 11.5f;
    const float xDiv3 = x;               x += 10.0f;
    const float xTime = x;               x += W(g_med, kFs, timeBuf) + 15.0f;
    const float box1 = x;

    dl->AddRectFilled(o, o + L(box1, 34), col::WmBg, Z(5));
    dl->AddRect(o, o + L(box1, 34), col::WmBorder, Z(5));
    TextAt(dl, g_med, kFs, o + L(xMatcha, 17), col::Accent, "Matcha");
    dl->AddRectFilled(o + L(xPill, 10), o + L(xPill + pillW, 23), IM_COL32(24, 10, 20, 255), Z(6.5f));
    dl->AddRect(o + L(xPill, 10), o + L(xPill + pillW, 23), IM_COL32(92, 36, 72, 255), Z(6.5f));
    TextAt(dl, g_med, kFsTiny, o + L(xPill + 5, 16.8f), IM_COL32(168, 72, 136, 255), "Standard");
    Divider(o.x + Z(xDiv1));
    TextAt(dl, g_med, kFs, o + L(xUser, 17), col::Accent, kUser);
    Divider(o.x + Z(xDiv2));
    TextAt(dl, g_med, kFs, o + L(xFps, 17), col::Green, fpsBuf);
    TextAt(dl, g_med, kFs, o + L(xFpsU, 17), col::WmUnit, "FPS");
    Divider(o.x + Z(xDiv3));
    TextAt(dl, g_med, kFs, o + L(xTime, 17), col::WmText, timeBuf);

    // second box: ping + region
    const ImVec2 o2 = o + L(box1 + 10.0f, 0);
    float x2 = 15.5f;
    const float xDot = x2;               x2 += 6.5f;
    const float xPing = x2;              x2 += W(g_med, kFs, pingBuf) + 3.5f;
    const float xMs = x2;                x2 += W(g_med, kFs, "MS") + 11.5f;
    const float xDiv4 = x2;              x2 += 11.5f;
    const float xRegion = x2;            x2 += W(g_med, kFs, "\xE2\x80\xA2 Chicago - US") + 11.0f;
    const float box2 = x2;

    dl->AddRectFilled(o2, o2 + L(box2, 34), col::WmBg, Z(5));
    dl->AddRect(o2, o2 + L(box2, 34), col::WmBorder, Z(5));
    // live dot with a soft ping ring
    const float ph = fmodf((float)now, 1.6f) / 1.6f;
    dl->AddCircleFilled(o2 + L(xDot, 17), Z(3.5f + ph * 5.0f), Fade(col::Green, 0.35f * (1.0f - ph)), 20);
    dl->AddCircleFilled(o2 + L(xDot, 17), Z(3.5f), col::Green, 16);
    TextAt(dl, g_med, kFs, o2 + L(xPing, 17), col::Green, pingBuf);
    TextAt(dl, g_med, kFs, o2 + L(xMs, 17), col::WmUnit, "MS");
    Divider(o2.x + Z(xDiv4));
    TextAt(dl, g_med, kFs, o2 + L(xRegion, 17), IM_COL32(112, 50, 90, 255), "\xE2\x80\xA2 Chicago - US");

    FadeVerts(dl, v0, a);
}

// ------------------------------------------------------------------ frame --

// Frame and tab bar draw through P() with C.O set to the window origin.
static void DrawFrame(ImDrawList* dl)
{
    const ImVec2 M = kMenuSize;
    const ImVec2 O = P(0, 0), E = P(M.x, M.y);
    dl->AddRectFilled(O, E, col::WinBg, Z(6));

    // title bar + soft edge into the body
    dl->AddRectFilled(O, P(M.x, 35), col::TitleBg, Z(6), ImDrawFlags_RoundCornersTop);
    dl->AddRectFilledMultiColor(P(1, 35), P(M.x - 1, 39), col::TitleBg, col::TitleBg, col::WinBg, col::WinBg);

    TextAt(dl, g_med, kFs, P(16, 18), col::Accent, "Matcha");
    TextAt(dl, g_med, kFs, P(58, 18), col::Text, "Interface");
    {
        const float pw = TextSize(g_med, kFs, "Standard").x + 14.0f;
        const ImVec2 a = P(104, 10), b = P(104 + pw, 27);
        dl->AddRectFilled(a, b, IM_COL32(16, 9, 16, 255), Z(4.5f));
        dl->AddRect(a, b, IM_COL32(24, 13, 22, 255), Z(4.5f));
        TextAt(dl, g_med, kFs, P(111, 18.5f), col::AccentDim, "Standard");
    }
    TextRight(dl, g_med, kFs, P(M.x - 16, 18), col::Text, kUser);

    // footer
    dl->AddRectFilled(P(0, 821), E, col::TitleBg, Z(6), ImDrawFlags_RoundCornersBottom);
    dl->AddLine(P(1, 820.5f), P(M.x - 1, 820.5f), IM_COL32(14, 13, 18, 255), Z(1));

    // online counter drifts and rolls toward its new value
    static float  target = 9713.0f;
    static double next = 0.0;
    static std::mt19937 rng(77);
    const double now = ImGui::GetTime();
    if (now >= next) { target = ImClamp(target + (float)((int)(rng() % 9) - 4), 9600.0f, 9800.0f); next = now + 3.0 + (rng() % 30) / 10.0; }
    const float online = Anim(ImHashStr("online"), target, 4.0f);

    const float ph = fmodf((float)now, 2.0f) / 2.0f;
    const ImVec2 dot = P(19, 831);
    dl->AddCircleFilled(dot, Z(2.5f + ph * 4.0f), Fade(col::Green, 0.35f * (1.0f - ph)), 16);
    dl->AddCircleFilled(dot, Z(2.5f), col::Green, 12);
    char buf[32];
    snprintf(buf, sizeof(buf), "%d online", (int)(online + 0.5f));
    TextAt(dl, g_reg, kFsSmall, P(26, 831), col::Footer, buf);

    const char* link = "matcha.pink/discord";
    const float lw = TextSize(g_reg, kFsSmall, link).x;
    const ImRect lb(P(M.x * 0.5f - lw * 0.5f, 824), P(M.x * 0.5f + lw * 0.5f, 838));
    const ImGuiID lid = ImGui::GetID("##link");
    ImGui::ItemAdd(lb, lid);
    bool hov, held;
    if (ImGui::ButtonBehavior(lb, lid, &hov, &held))
        ImGui::SetClipboardText(link);
    const float lh = Anim(lid, hov ? 1.0f : 0.0f, 16.0f);
    TextAt(dl, g_reg, kFsSmall, ImVec2(lb.Min.x, P(0, 831).y), Mix(col::Footer, col::Accent, lh), link);
    if (lh > 0.01f) {
        const float uy = P(0, 836.5f).y;
        dl->AddLine(ImVec2(lb.Min.x, uy), ImVec2(lb.Min.x + Z(lw) * EaseOut(lh), uy), Fade(col::Accent, lh * 0.6f), Z(1));
    }

    const char* date = "Jun 17 2026";
    const float dw = TextSize(g_reg, kFsSmall, date).x;
    TextAt(dl, g_reg, kFsSmall, P(M.x - 16 - dw, 831), col::AccentDim, date);
    TextRight(dl, g_reg, kFsSmall, P(M.x - 16 - dw - 3, 831), col::Footer, "Build:");

    dl->AddRect(O, E, col::WinBorder, Z(6));
}

static void DrawTabs(ImDrawList* dl)
{
    const float cy = 55.0f;
    float x = 26.0f;
    float pillX = 0, pillW = 0;
    int hovered = -1;
    for (int i = 0; i < IM_ARRAYSIZE(kTabs); ++i) {
        const float tw = TextSize(g_med, kFs, kTabs[i]).x;
        const ImRect bb(P(x - 8, 44), P(x + tw + 8, 66));
        const ImGuiID id = ImGui::GetID(kTabs[i]);
        ImGui::ItemAdd(bb, id);
        bool hov, held;
        if (ImGui::ButtonBehavior(bb, id, &hov, &held) && g_tab != i) {
            g_tab = i;
            g_tabTime = ImGui::GetTime();
        }
        if (hov) hovered = i;
        if (i == g_tab) { pillX = x - 9.0f; pillW = tw + 18.0f; }
        x += tw + 28.0f;
    }

    // capsule behind the active tab, slides + resizes between tabs
    const float px = Anim(ImHashStr("pillx"), pillX, 14.0f);
    const float pw = Anim(ImHashStr("pillw"), pillW, 14.0f);
    const ImVec2 a = P(px, 44), b = P(px + pw, 65);
    const float r = (b.y - a.y) * 0.5f;
    dl->AddRectFilled(a, b, col::TabPill, r);
    dl->AddRect(a, b, col::TabPillLine, r);

    x = 26.0f;
    for (int i = 0; i < IM_ARRAYSIZE(kTabs); ++i) {
        const float tw = TextSize(g_med, kFs, kTabs[i]).x;
        const ImGuiID id = ImGui::GetID(kTabs[i]);
        const float act = Anim(id + 1, g_tab == i ? 1.0f : 0.0f, 14.0f);
        const float h = Anim(id + 2, hovered == i ? 1.0f : 0.0f, 18.0f);
        TextAt(dl, g_med, kFs, P(x, cy), Mix(Mix(col::Text, col::TextHov, h), col::Bright, act), kTabs[i]);
        x += tw + 28.0f;
    }
}

// ----------------------------------------------------------------- render --

void Render()
{
    ImGuiIO& io = ImGui::GetIO();
    settings::matcha::sync_from_target();
    if (g_start == 0.0) g_start = ImGui::GetTime();
    S = kScales[ImClamp(g_cfg.dpi, 0, IM_ARRAYSIZE(kScales) - 1)];

    g_open = true;

    Watermark();

    const float open = Anim(ImHashStr("menu"), g_open ? 1.0f : 0.0f, 14.0f, 0.0f);
    if (open < 0.005f)
    {
        settings::matcha::sync_to_target();
        return;
    }

    const ImVec2 size(IM_ROUND(Z(kMenuSize.x)), IM_ROUND(Z(kMenuSize.y)));
    if (g_pos.x < 0)
        g_pos = ImVec2(IM_ROUND((io.DisplaySize.x - size.x) * 0.5f), IM_ROUND(ImMax(0.0f, (io.DisplaySize.y - size.y) * 0.5f)));
    g_pos.x = ImClamp(g_pos.x, 40.0f - size.x, io.DisplaySize.x - 40.0f);
    g_pos.y = ImClamp(g_pos.y, 0.0f, io.DisplaySize.y - 40.0f);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoFocusOnAppearing;
    if (!g_open) flags |= ImGuiWindowFlags_NoInputs;

    ImGui::SetNextWindowPos(g_pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::Begin("##matcha", nullptr, flags);
    ImGui::PopStyleVar(3);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const int v0 = dl->VtxBuffer.Size;
    const ImVec2 O = ImGui::GetWindowPos();
    C.dl = dl;
    C.O = O;

    // drag by the title bar
    {
        const ImRect bb(P(0, 0), P(kMenuSize.x, 35));
        const ImGuiID id = ImGui::GetID("##drag");
        ImGui::ItemAdd(bb, id);
        bool hov, held;
        ImGui::ButtonBehavior(bb, id, &hov, &held, ImGuiButtonFlags_PressedOnClick);
        if (held) g_pos += io.MouseDelta;
    }

    DrawFrame(dl);
    DrawTabs(dl);

    // page content slides up + fades in on tab switch
    const float tt = EaseOut((float)((ImGui::GetTime() - g_tabTime) / 0.28));
    ImGui::PushClipRect(P(1, 70), P(kMenuSize.x - 1, 819), true);
    C.O = O + ImVec2(0, IM_ROUND(Z((1.0f - tt) * 8.0f)));
    const int c0 = dl->VtxBuffer.Size;
    ImGui::PushID(g_tab);
    switch (g_tab) {
    case 0: TabCombat();    break;
    case 1: TabVisuals();   break;
    case 2: TabWorld();     break;
    case 3: TabCharacter(); break;
    case 4: TabOptions();   break;
    case 5: TabConfigs();   break;
    case 6: TabNpc();       break;
    case 7: TabTeams();     break;
    case 8: TabScripts();   break;
    }
    ImGui::PopID();
    FadeVerts(dl, c0, tt);
    ImGui::PopClipRect();
    C.O = O;

    // open / close: fade + slight zoom from the centre
    const float e = EaseOut(open);
    ScaleVerts(dl, v0, O + size * 0.5f, 0.965f + 0.035f * e);
    FadeVerts(dl, v0, open);

    ImGui::End();
    settings::matcha::sync_to_target();
}

void LoadFonts(const char* dir)
{
    ImGuiIO& io = ImGui::GetIO();
    char base[512] = { 0 };
    char path[512] = { 0 };

    if (dir && *dir)
    {
        snprintf(base, sizeof(base), "%s", dir);
    }
    else
    {
        GetModuleFileNameA(nullptr, base, sizeof(base));
        char* slash = strrchr(base, '\\');
        if (slash) *slash = '\0';
        strncat_s(base, sizeof(base), "\\assets\\fonts", _TRUNCATE);
    }

    ImFontConfig cfg;
    cfg.FontLoader = ImFontAtlasGetFontLoaderForStbTruetype();
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    cfg.RasterizerMultiply = 1.1f;
    static const ImWchar ranges[] = { 0x0020, 0x00FF, 0x2022, 0x2022, 0 };
    cfg.GlyphRanges = ranges;

    snprintf(path, sizeof(path), "%s\\Inter-Regular.ttf", base);
    g_reg = io.Fonts->AddFontFromFileTTF(path, 13.0f, &cfg);
    snprintf(path, sizeof(path), "%s\\Inter-Medium.ttf", base);
    g_med = io.Fonts->AddFontFromFileTTF(path, 13.0f, &cfg);

    if (!g_reg) g_reg = io.Fonts->AddFontDefault();
    if (!g_med) g_med = g_reg;
    io.FontDefault = g_med;

    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowBorderSize = 0.0f;
    s.PopupRounding = 4.0f;
}

void SetDebugState(int tab, int subtab)
{
    g_tab = ImClamp(tab, 0, IM_ARRAYSIZE(kTabs) - 1);
    g_cfg.aimSub = subtab;
}

} // namespace matcha
