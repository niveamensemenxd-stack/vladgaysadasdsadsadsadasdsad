#include "titan_ui.h"
#include "titan_colors.hpp"
#include "titan_fonts.h"
#include "titan_logo.h"

#include <imgui/imgui.h>

#include <settings.h>
#include <menu/keybind/keybind.h>
#include <features/config/config.h>
#include <cache/custom_entities/custom_entities.h>
#include <features/lighting/world/world.h>
#include <features/lua/editor/editor.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <cfloat>
#include <algorithm>

namespace titan_ui
{
namespace
{
	constexpr float kMinWidth     = 420.f;
	constexpr float kMinHeight    = 500.f;
	constexpr float kWindowWidth  = 570.f;
	constexpr float kWindowHeight = kMinHeight;
	constexpr float kHeaderHeight = 30.f;
	constexpr float kRailHeight   = 28.f;
	constexpr float kOuterPad     = 6.f;
	constexpr float kHeaderGap    = 8.f;
	constexpr float kBand         = 1.f;
	constexpr float kAccentThick  = 1.f;
	constexpr float kOuterAccent  = 1.f;
	constexpr float kResizeGrip   = 5.f;
	constexpr float kCardPad      = 6.f;
	constexpr float kCardGap      = 8.f;
	constexpr float kCardTitlePadX = 9.f;
	constexpr float kCardTitlePadY = 7.f;
	constexpr float kCardBottomPad = 10.f;
	constexpr float kCheckGap = 7.f;
	constexpr float kCheckAfterTitle = 8.f;
	constexpr float kCheckRowGap = 7.f;
	constexpr float kRowPadY = 3.f;
	constexpr float kSliderH = 10.f;
	constexpr float kSliderLabelGap = 4.f;
	constexpr float kSliderRowGap = 9.f;
	constexpr float kDropdownH = 19.f;
	constexpr float kDropdownItemH = 18.f;
	constexpr float kDropdownPadX = 7.f;
	constexpr float kDropdownSlide = 4.f;
	constexpr float kDropdownListGap = 3.f;
	constexpr float kColorSwatchW = 24.f;
	constexpr float kColorSwatchH = 13.f;

	constexpr const char* kTabs[] = { "Combat", "Visuals", "Miscellaneous", "Experimental", "Settings" };
	constexpr int kTabCount = 5;
	constexpr int kMaxSubTab = 4;
	constexpr int kSubTabCount[kTabCount] = { 4, 3, 4, 2, 3 };
	constexpr const char* kSubTabs[kTabCount][kMaxSubTab] = {
		{ "Aimbot", "Silent", "Triggerbot", "Rage" },
		{ "Players", "Client", "World", "" },
		{ "Movement", "Teleport", "Exploits", "Scripts" },
		{ "Chams", "Render", "", "" },
		{ "Menu", "Configs", "Animations", "" },
	};
	int g_tab = 0;
	float g_tab_anim[kTabCount] = { 1.f, 0.f, 0.f, 0.f, 0.f };
	int g_subtab[kTabCount] = { 0, 0, 0, 0, 0 };
	float g_subtab_anim[kTabCount][kMaxSubTab] = {
		{ 1.f, 0.f, 0.f, 0.f }, { 1.f, 0.f, 0.f, 0.f },
		{ 1.f, 0.f, 0.f, 0.f }, { 1.f, 0.f, 0.f, 0.f },
		{ 1.f, 0.f, 0.f, 0.f },
	};
	int g_content_tab = 0;
	int g_content_subtab = 0;
	float g_content_alpha = 1.f;
	constexpr const char* kQualityItems[] = { "Low", "Medium", "High", "Ultra" };
	constexpr int kQualityCount = 4;
	ImGuiID g_dropdown_open_id = 0;
	int g_dropdown_ignore_close = 0;
	ImVec2 g_menu_clip_min{};
	ImVec2 g_menu_clip_max{};
	ImGuiID g_keybind_wait_id = 0;
	int g_keybind_wait_ignore = 0;
	ImGuiID g_keybind_menu_id = 0;
	bool& g_show_logo = settings::menu::titan_show_logo;
	bool& g_glow = settings::menu::titan_glow;
	ImVec4 g_glow_color = colors::rgba(255, 255, 255);
	float& g_glow_speed = settings::menu::titan_glow_speed;
	float& g_glow_strength = settings::menu::titan_glow_strength;
	float& g_glow_width = settings::menu::titan_glow_width;
	float& g_glow_size = settings::menu::titan_glow_size;
	float& g_glow_amount = settings::menu::titan_glow_amount;
	bool& g_anim_title = settings::menu::titan_anim_title;
	float& g_anim_intensity = settings::menu::titan_anim_intensity;
	float& g_anim_tempo = settings::menu::titan_anim_tempo;
	float& g_anim_spacing = settings::menu::titan_anim_spacing;
	float g_anim_letter_y[12] = {};
	bool g_menu_open = true;
	float g_menu_alpha = 1.f;

	bool g_want_pos = false;
	bool g_want_size = false;
	bool g_drag_held = false;
	ImVec2 g_drag_grab{};
	ImVec2 g_next_pos{};
	ImVec2 g_next_size{};

	float lerpf(float a, float b, float t)
	{
		return a + (b - a) * t;
	}

	ImVec4 lerp_col(const ImVec4& a, const ImVec4& b, float t)
	{
		return ImVec4(
			lerpf(a.x, b.x, t),
			lerpf(a.y, b.y, t),
			lerpf(a.z, b.z, t),
			lerpf(a.w, b.w, t));
	}

	float approach(float current, float target, float speed, float dt)
	{
		const float t = 1.f - std::exp(-speed * dt);
		return lerpf(current, target, t);
	}

	float clampf(float v, float lo, float hi)
	{
		if (v < lo) return lo;
		if (v > hi) return hi;
		return v;
	}

	ImU32 u32(const ImVec4& v)
	{
		return ImGui::GetColorU32(v);
	}

	ImU32 col_rgb(int r, int g, int b, int a = 255)
	{
		const float sa = ImGui::GetStyle().Alpha;
		int aa = (int)(a * sa + 0.5f);
		if (aa < 0) aa = 0;
		if (aa > 255) aa = 255;
		return IM_COL32(r, g, b, aa);
	}

	void close_popups()
	{
		g_dropdown_open_id = 0;
		g_dropdown_ignore_close = 0;
		g_keybind_wait_id = 0;
		g_keybind_wait_ignore = 0;
		g_keybind_menu_id = 0;
	}

	void handle_drag(const ImVec2& origin, const ImVec2& size)
	{
		ImGui::SetCursorScreenPos(origin);
		ImGui::InvisibleButton("##drag", size);

		const ImGuiIO& io = ImGui::GetIO();
		if (ImGui::IsItemActivated())
		{
			const ImVec2 win = ImGui::GetWindowPos();
			g_drag_grab = ImVec2(io.MousePos.x - win.x, io.MousePos.y - win.y);
			g_drag_held = true;
		}

		if (!ImGui::IsItemActive() || !io.MouseDown[ImGuiMouseButton_Left])
		{
			g_drag_held = false;
			return;
		}

		if (!g_drag_held)
			return;

		ImVec2 pos(io.MousePos.x - g_drag_grab.x, io.MousePos.y - g_drag_grab.y);
		const ImVec2 display = io.DisplaySize;
		const ImVec2 win_size = g_want_size ? g_next_size : ImGui::GetWindowSize();
		const float edge = 32.f;

		pos.x = clampf(pos.x, -win_size.x + edge, display.x - edge);
		pos.y = clampf(pos.y, 0.f, display.y - edge);

		g_next_pos = pos;
		g_want_pos = true;
	}

	void resize_zone(const char* id, const ImVec2& origin, const ImVec2& size, ImGuiMouseCursor cursor, int edges, float dpi)
	{
		ImGui::SetCursorScreenPos(origin);
		ImGui::InvisibleButton(id, size);

		if (ImGui::IsItemHovered() || ImGui::IsItemActive())
			ImGui::SetMouseCursor(cursor);

		if (!ImGui::IsItemActive() || !ImGui::IsMouseDragging(ImGuiMouseButton_Left))
			return;

		const ImVec2 delta = ImGui::GetIO().MouseDelta;
		ImVec2 pos = g_want_pos ? g_next_pos : ImGui::GetWindowPos();
		ImVec2 win = g_want_size ? g_next_size : ImGui::GetWindowSize();
		const float min_w = kMinWidth * dpi;
		const float min_h = kMinHeight * dpi;

		if (edges & 1)
		{
			const float next = win.x - delta.x;
			if (next >= min_w) { pos.x += delta.x; win.x = next; }
		}
		if (edges & 2)
		{
			const float next = win.x + delta.x;
			if (next >= min_w) win.x = next;
		}
		if (edges & 4)
		{
			const float next = win.y - delta.y;
			if (next >= min_h) { pos.y += delta.y; win.y = next; }
		}
		if (edges & 8)
		{
			const float next = win.y + delta.y;
			if (next >= min_h) win.y = next;
		}

		g_next_pos = pos;
		g_next_size = win;
		g_want_pos = true;
		g_want_size = true;
	}

	void handle_resize(float dpi)
	{
		const ImVec2 p = ImGui::GetWindowPos();
		const ImVec2 s = ImGui::GetWindowSize();
		const float g = kResizeGrip * dpi;

		resize_zone("##rz_tl", ImVec2(p.x, p.y), ImVec2(g, g), ImGuiMouseCursor_ResizeNWSE, 1 | 4, dpi);
		resize_zone("##rz_tr", ImVec2(p.x + s.x - g, p.y), ImVec2(g, g), ImGuiMouseCursor_ResizeNESW, 2 | 4, dpi);
		resize_zone("##rz_bl", ImVec2(p.x, p.y + s.y - g), ImVec2(g, g), ImGuiMouseCursor_ResizeNESW, 1 | 8, dpi);
		resize_zone("##rz_br", ImVec2(p.x + s.x - g, p.y + s.y - g), ImVec2(g, g), ImGuiMouseCursor_ResizeNWSE, 2 | 8, dpi);
		resize_zone("##rz_l", ImVec2(p.x, p.y + g), ImVec2(g, s.y - g * 2.f), ImGuiMouseCursor_ResizeEW, 1, dpi);
		resize_zone("##rz_r", ImVec2(p.x + s.x - g, p.y + g), ImVec2(g, s.y - g * 2.f), ImGuiMouseCursor_ResizeEW, 2, dpi);
		resize_zone("##rz_t", ImVec2(p.x + g, p.y), ImVec2(s.x - g * 2.f, g), ImGuiMouseCursor_ResizeNS, 4, dpi);
		resize_zone("##rz_b", ImVec2(p.x + g, p.y + s.y - g), ImVec2(s.x - g * 2.f, g), ImGuiMouseCursor_ResizeNS, 8, dpi);
	}

	void draw_crisp_rect(ImDrawList* draw, const ImVec2& a, const ImVec2& b, ImU32 col)
	{
		const ImDrawListFlags flags = draw->Flags;
		draw->Flags &= ~ImDrawListFlags_AntiAliasedLines;
		draw->AddRect(a, b, col, 0.f, 0, 1.f);
		draw->Flags = flags;
	}

	void draw_accent_shine(ImDrawList* draw, float x0, float accent_y, float x1, float accent_h, float dpi)
	{
		if (!g_glow || g_menu_alpha < 0.02f)
			return;

		x0 = std::floor(x0) + 1.f;
		x1 = std::floor(x1) - 1.f;
		const float span = x1 - x0;
		if (span < 6.f || accent_h < 1.f)
			return;

		const float time = static_cast<float>(ImGui::GetTime());
		const float speed = 0.28f + (g_glow_speed / 100.f) * 1.9f;
		const float half = (0.05f + (g_glow_width / 100.f) * 0.32f) * span;
		const float cycle = span + half * 2.f;
		float pos = std::fmod(time * speed * cycle * 0.35f, cycle);
		if (pos < 0.f)
			pos += cycle;

		const float cx = (x0 - half) + pos;
		const float left = cx - half;
		const float right = cx + half;
		const float mid_l = cx - half * 0.45f;
		const float mid_r = cx + half * 0.45f;
		const float mid_y = accent_y + accent_h * 0.5f;
		const float shine_str = clampf(g_glow_strength / 100.f, 0.f, 1.f);
		const float glow_amt = clampf(g_glow_amount / 100.f, 0.f, 1.f);
		const float glow_rad = (1.5f + g_glow_size * 0.42f) * dpi;
		const float menu_a = g_menu_alpha;

		ImVec4 clear = g_glow_color;
		clear.w = 0.f;

		ImVec4 bloom_soft = g_glow_color;
		bloom_soft.w *= glow_amt * 0.14f * menu_a;
		ImVec4 bloom_peak = g_glow_color;
		bloom_peak.w *= glow_amt * 0.32f * menu_a;

		const float lift = 1.f + 0.45f * shine_str;
		ImVec4 core_soft = g_glow_color;
		core_soft.x = clampf(core_soft.x * (1.f + 0.15f * shine_str), 0.f, 1.f);
		core_soft.y = clampf(core_soft.y * (1.f + 0.15f * shine_str), 0.f, 1.f);
		core_soft.z = clampf(core_soft.z * (1.f + 0.15f * shine_str), 0.f, 1.f);
		core_soft.w = shine_str * 0.4f * g_glow_color.w * menu_a;

		ImVec4 core_peak = g_glow_color;
		core_peak.x = clampf(core_peak.x * lift, 0.f, 1.f);
		core_peak.y = clampf(core_peak.y * lift, 0.f, 1.f);
		core_peak.z = clampf(core_peak.z * lift, 0.f, 1.f);
		core_peak.w = shine_str * g_glow_color.w * menu_a;

		const ImU32 z = u32(clear);
		const ImU32 bs = u32(bloom_soft);
		const ImU32 bp = u32(bloom_peak);
		const ImU32 cs = u32(core_soft);
		const ImU32 cp = u32(core_peak);

		const float by0 = mid_y - glow_rad;
		const float by1 = mid_y + glow_rad;

		draw->PushClipRect(ImVec2(x0, by0), ImVec2(x1, by1), true);

		auto bloom_band = [&](float x_a, float x_b, ImU32 left_c, ImU32 right_c)
		{
			if (x_b <= x_a)
				return;
			draw->AddRectFilledMultiColor(
				ImVec2(x_a, by0), ImVec2(x_b, mid_y),
				z, z, right_c, left_c);
			draw->AddRectFilledMultiColor(
				ImVec2(x_a, mid_y), ImVec2(x_b, by1),
				left_c, right_c, z, z);
		};

		bloom_band(left, mid_l, z, bs);
		bloom_band(mid_l, cx, bs, bp);
		bloom_band(cx, mid_r, bp, bs);
		bloom_band(mid_r, right, bs, z);

		draw->PopClipRect();

		draw->PushClipRect(ImVec2(x0, accent_y), ImVec2(x1, accent_y + accent_h), true);

		auto core_band = [&](float x_a, float x_b, ImU32 left_c, ImU32 right_c)
		{
			if (x_b <= x_a)
				return;
			draw->AddRectFilledMultiColor(
				ImVec2(x_a, accent_y), ImVec2(x_b, accent_y + accent_h),
				left_c, right_c, right_c, left_c);
		};

		core_band(left, mid_l, z, cs);
		core_band(mid_l, cx, cs, cp);
		core_band(cx, mid_r, cp, cs);
		core_band(mid_r, right, cs, z);

		draw->PopClipRect();
	}

	void draw_accent_bar(ImDrawList* draw, float x0, float y, float x1, float thickness, float dpi, bool shine = true)
	{
		x0 = std::floor(x0);
		y = std::floor(y);
		x1 = std::floor(x1);
		thickness = std::floor(thickness + 0.5f);
		if (thickness < 1.f)
			thickness = 1.f;

		const ImU32 black = u32(colors::card_border);
		const ImU32 accent = u32(colors::accent);
		const float y1 = y + 1.f;
		const float y2 = y1 + thickness;
		const float y3 = y2 + 1.f;

		draw->AddRectFilled(ImVec2(x0, y1), ImVec2(x1, y2), accent);
		draw->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y1), black);
		draw->AddRectFilled(ImVec2(x0, y2), ImVec2(x1, y3), black);
		draw->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + 1.f, y3), black);
		draw->AddRectFilled(ImVec2(x1 - 1.f, y), ImVec2(x1, y3), black);
		if (shine)
			draw_accent_shine(draw, x0, y1, x1, thickness, dpi);
	}

	void draw_tab_accent(ImDrawList* draw, float x0, float y, float x1, float thickness, float dpi, bool shine = true)
	{
		const ImU32 black = u32(colors::card_border);
		const ImU32 accent = u32(colors::accent);
		const float y1 = y + thickness;
		const float y2 = y1 + 1.f;

		draw->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y1), accent);
		draw->AddRectFilled(ImVec2(x0, y1), ImVec2(x1, y2), black);
		if (shine)
			draw_accent_shine(draw, x0, y, x1, thickness, dpi);
	}

	void draw_accent_frame(ImDrawList* draw, const ImVec2& a, const ImVec2& b, float thick)
	{
		(void)thick;
		draw->AddRectFilled(a, b, u32(colors::bg_deep));
		draw_crisp_rect(draw, a, b, u32(colors::accent));
	}

	void draw_tab_sep(ImDrawList* draw, float x, float y0, float y1)
	{
		draw->AddRectFilled(ImVec2(x, y0), ImVec2(x + 1.f, y1), u32(colors::card_border));
	}

	void draw_band_highlight(ImDrawList* draw, const ImVec2& a, const ImVec2& b);

	void draw_pinstripe_frame(ImDrawList* draw, const ImVec2& a, const ImVec2& b, float band)
	{
		(void)band;
		draw->AddRectFilled(a, b, u32(colors::bg));
		draw_crisp_rect(draw, a, b, u32(colors::card_border));
	}

	void draw_shell(const ImVec2& pos, const ImVec2& size, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		const ImVec2 shell_max(pos.x + size.x, pos.y + size.y);
		draw_accent_frame(draw, pos, shell_max, kOuterAccent * dpi);
		draw_accent_bar(draw, pos.x, pos.y, shell_max.x, std::floor(kAccentThick * dpi + 0.5f), dpi);
	}

	float title_bounce_y(float& state, int idx, float dpi)
	{
		if (!g_anim_title)
		{
			state = 0.f;
			return 0.f;
		}

		const float dt = ImGui::GetIO().DeltaTime;
		const float time = static_cast<float>(ImGui::GetTime());
		const float intens = g_anim_intensity * dpi;
		const float period = 2.8f / (0.65f + g_anim_tempo * 0.22f);
		const float step = 0.045f + g_anim_spacing * 0.028f;

		float local = time / period - static_cast<float>(idx) * step;
		local = local - std::floor(local);

		float target = 0.f;
		if (local < 0.18f)
		{
			float u = local / 0.18f;
			u = 1.f - (1.f - u) * (1.f - u) * (1.f - u);
			target = -u * intens;
		}
		else if (local < 0.32f)
		{
			target = -intens;
		}
		else if (local < 0.62f)
		{
			float u = (local - 0.32f) / 0.3f;
			u = u * u * (3.f - 2.f * u);
			target = -intens * (1.f - u);
		}

		state = approach(state, target, 16.f, dt);
		return state;
	}

	void draw_header_title(ImDrawList* draw, float x, float y, float dpi)
	{
		const char* brand = "vladgay";
		const char* tld = ".cc";
		constexpr int kMaxLetters = 12;

		if (!g_anim_title)
		{
			for (int i = 0; i < kMaxLetters; ++i)
				g_anim_letter_y[i] = 0.f;
			draw->AddText(ImVec2(x, y), u32(colors::accent), brand);
			draw->AddText(ImVec2(x + ImGui::CalcTextSize(brand).x, y), u32(colors::text), tld);
			return;
		}

		float cursor = x;
		int idx = 0;

		auto draw_part = [&](const char* text, const ImVec4& col)
		{
			for (const char* p = text; *p; ++p, ++idx)
			{
				char buf[2] = { *p, '\0' };
				if (idx >= kMaxLetters)
					break;

				const float dy = title_bounce_y(g_anim_letter_y[idx], idx, dpi);
				draw->AddText(
					ImVec2(std::floor(cursor), std::floor(y + dy)),
					u32(col),
					buf);
				cursor += ImGui::CalcTextSize(buf).x;
			}
		};

		draw_part(brand, colors::accent);
		draw_part(tld, colors::text);
	}

	void draw_header(const ImVec2& size, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const float header_h = kHeaderHeight * dpi;
		const ImVec2 end(origin.x + size.x, origin.y + header_h);
		const ImU32 line = u32(colors::card_border);

		draw->AddRectFilled(origin, end, u32(colors::bg_header));
		draw->AddRectFilled(ImVec2(origin.x, end.y - 1.f), ImVec2(end.x, end.y), line);

		ImGui::PushFont(titan_fonts::title);
		const float font_size = ImGui::GetFontSize();
		const ImVec2 memory_size = ImGui::CalcTextSize("vladgay");
		const ImVec2 win_size = ImGui::CalcTextSize(".cc");
		const float text_w = memory_size.x + win_size.x;
		const float text_x = std::floor(origin.x + (size.x - text_w) * 0.5f);
		const float text_y = std::floor(origin.y + (header_h - font_size) * 0.5f);
		void* logo_srv = titan_logo::srv();
		const bool draw_logo = g_show_logo && logo_srv && titan_logo::width() > 0 && titan_logo::height() > 0;

		float left_cursor = std::floor(origin.x + 9.f * dpi);
		if (draw_logo)
		{
			float logo_h = std::floor(14.f * dpi + 0.5f);
			const float max_h = std::floor(header_h - 8.f * dpi);
			if (logo_h > max_h)
				logo_h = max_h;
			if (logo_h < 10.f * dpi)
				logo_h = std::floor(10.f * dpi + 0.5f);

			const float aspect = static_cast<float>(titan_logo::width()) / static_cast<float>(titan_logo::height());
			const float logo_w = std::floor(logo_h * aspect + 0.5f);
			const float logo_y = std::floor(origin.y + (header_h - logo_h) * 0.5f);
			const ImU32 tint = ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 1.f));
			draw->AddImage(
				ImTextureRef(logo_srv),
				ImVec2(left_cursor, logo_y),
				ImVec2(left_cursor + logo_w, logo_y + logo_h),
				ImVec2(0.f, 0.f),
				ImVec2(1.f, 1.f),
				tint);
			left_cursor += logo_w + 6.f * dpi;
		}

		draw_header_title(draw, text_x, text_y, dpi);
		ImGui::PopFont();

		ImGui::PushFont(titan_fonts::body);
		const float body_h = ImGui::GetFontSize();
		const float body_y = std::floor(origin.y + (header_h - body_h) * 0.5f);

		draw->AddText(ImVec2(left_cursor, body_y), u32(colors::accent), ">_<");
		ImGui::PopFont();

		handle_drag(origin, ImVec2(size.x, header_h));
	}

	void fill_tab_rail_bg(ImDrawList* draw, const ImVec2& origin, const ImVec2& end, float dpi)
	{
		(void)dpi;
		const float x0 = std::floor(origin.x);
		const float y0 = std::floor(origin.y);
		const float x1 = std::floor(end.x);
		const float y1 = std::floor(end.y);

		draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), u32(colors::bg_header));
		draw->AddRectFilled(ImVec2(x0, y1 - 1.f), ImVec2(x1, y1), u32(colors::card_border));
	}

	void draw_tab_marker(ImDrawList* draw, const ImVec2& origin, float tab_w, int index, float alpha)
	{
		if (alpha <= 0.003f)
			return;

		const float mw = std::floor(tab_w * 0.52f);
		const float mx = std::floor(origin.x + tab_w * (float)index + (tab_w - mw) * 0.5f);
		const float y = std::floor(origin.y) + 1.f;

		ImVec4 c = colors::accent;
		c.w *= alpha;
		draw->AddRectFilled(ImVec2(mx, y), ImVec2(mx + mw, y + 1.f), u32(c));
	}

	void draw_rail(const ImVec2& size, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const float h = std::floor(size.y > 1.f ? size.y : kRailHeight * dpi);
		const ImVec2 end(origin.x + size.x, origin.y + h);
		const float dt = ImGui::GetIO().DeltaTime;
		const float tab_w = size.x / static_cast<float>(kTabCount);

		fill_tab_rail_bg(draw, origin, end, dpi);

		ImGui::PushFont(titan_fonts::body);
		for (int i = 0; i < kTabCount; ++i)
		{
			const ImVec2 a(origin.x + tab_w * i, origin.y);

			ImGui::SetCursorScreenPos(a);
			ImGui::PushID(i);
			if (ImGui::InvisibleButton("##tab", ImVec2(tab_w, h)))
				g_tab = i;
			ImGui::PopID();

			const bool active = (g_tab == i);
			const bool hovered = ImGui::IsItemHovered();
			const float target = active ? 1.f : (hovered ? 0.35f : 0.f);
			g_tab_anim[i] = approach(g_tab_anim[i], target, 9.f, dt);

			draw_tab_marker(draw, origin, tab_w, i, active ? 1.f : g_tab_anim[i] * 0.5f);

			const ImVec4 col = lerp_col(colors::text_muted, colors::accent, g_tab_anim[i]);
			const ImVec2 text_size = ImGui::CalcTextSize(kTabs[i]);
			draw->AddText(
				ImVec2(a.x + (tab_w - text_size.x) * 0.5f, a.y + (h - text_size.y) * 0.5f),
				u32(col),
				kTabs[i]);
		}
		ImGui::PopFont();

		for (int i = 1; i < kTabCount; ++i)
		{
			const float x = origin.x + tab_w * static_cast<float>(i);
			draw_tab_sep(draw, x, origin.y + 5.f, end.y - 6.f);
		}

		ImGui::SetCursorScreenPos(origin);
		ImGui::Dummy(ImVec2(size.x, h));
	}

	void draw_subrail(const ImVec2& size, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const float h = std::floor(size.y > 1.f ? size.y : kRailHeight * dpi);
		const ImVec2 end(origin.x + size.x, origin.y + h);
		const float dt = ImGui::GetIO().DeltaTime;
		const int tab = g_tab;
		const int count = kSubTabCount[tab];
		const float tab_w = size.x / static_cast<float>(count);
		int& sub = g_subtab[tab];
		if (sub < 0) sub = 0;
		if (sub >= count) sub = count - 1;

		fill_tab_rail_bg(draw, origin, end, dpi);

		ImGui::PushFont(titan_fonts::body);
		for (int i = 0; i < count; ++i)
		{
			const ImVec2 a(origin.x + tab_w * (float)i, origin.y);

			ImGui::SetCursorScreenPos(a);
			ImGui::PushID(100 + tab * kMaxSubTab + i);
			if (ImGui::InvisibleButton("##sub", ImVec2(tab_w, h)))
				sub = i;
			ImGui::PopID();

			const bool active = (sub == i);
			const bool hovered = ImGui::IsItemHovered();
			const float target = active ? 1.f : (hovered ? 0.35f : 0.f);
			g_subtab_anim[tab][i] = approach(g_subtab_anim[tab][i], target, 9.f, dt);

			draw_tab_marker(draw, origin, tab_w, i, active ? 1.f : g_subtab_anim[tab][i] * 0.5f);

			const ImVec4 col = lerp_col(colors::text_muted, colors::accent, g_subtab_anim[tab][i]);
			const ImVec2 text_size = ImGui::CalcTextSize(kSubTabs[tab][i]);
			draw->AddText(
				ImVec2(a.x + (tab_w - text_size.x) * 0.5f, a.y + (h - text_size.y) * 0.5f),
				u32(col),
				kSubTabs[tab][i]);
		}
		ImGui::PopFont();

		for (int i = 1; i < count; ++i)
		{
			const float x = origin.x + tab_w * static_cast<float>(i);
			draw_tab_sep(draw, x, origin.y + 5.f, end.y - 6.f);
		}

		ImGui::SetCursorScreenPos(origin);
		ImGui::Dummy(ImVec2(size.x, h));
	}

	float card_header_h(float dpi)
	{
		ImGui::PushFont(titan_fonts::body);
		const float title_h = ImGui::GetFontSize();
		ImGui::PopFont();
		return 1.f + kCardTitlePadY * dpi + title_h + kCardTitlePadY * dpi + 1.f + kCheckAfterTitle * dpi;
	}

	float checkbox_h(float dpi)
	{
		ImGui::PushFont(titan_fonts::body);
		const float label_h = ImGui::GetFontSize();
		float glyph_h = label_h;
		if (ImFontBaked* baked = ImGui::GetFontBaked())
		{
			if (const ImFontGlyph* g = baked->FindGlyph((ImWchar)'S'))
				glyph_h = g->Y1 - g->Y0;
		}
		ImGui::PopFont();

		float box = std::floor(glyph_h + 2.f);
		if (box < 12.f) box = 12.f;
		if (box > 14.f) box = 14.f;
		box = std::floor(box * dpi + 0.5f);
		const float base = label_h > box ? label_h : box;
		return base + std::floor(kRowPadY * dpi + 0.5f) * 2.f;
	}

	float slider_h(float dpi)
	{
		ImGui::PushFont(titan_fonts::body);
		const float font_h = ImGui::GetFontSize();
		ImGui::PopFont();
		const float bar_h = std::floor(kSliderH * dpi + 0.5f);
		const float label_gap = std::floor(kSliderLabelGap * dpi + 0.5f);
		return font_h + label_gap + bar_h;
	}

	float dropdown_h(float dpi)
	{
		ImGui::PushFont(titan_fonts::body);
		const float font_h = ImGui::GetFontSize();
		ImGui::PopFont();
		const float box_h = std::floor(kDropdownH * dpi + 0.5f);
		const float label_gap = std::floor(kSliderLabelGap * dpi + 0.5f);
		return font_h + label_gap + box_h;
	}

	void draw_dropdown_frame(ImDrawList* draw, const ImVec2& a, const ImVec2& b, bool gloss)
	{
		const float x0 = a.x;
		const float y0 = a.y;
		const float x1 = b.x;
		const float y1 = b.y;

		if (gloss)
		{
			const ImU32 top = col_rgb(27, 27, 27);
			const ImU32 bot = col_rgb(17, 17, 17);
			draw->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y1), top, top, bot, bot);
			draw->AddRectFilled(
				ImVec2(x0 + 1.f, y0 + 1.f),
				ImVec2(x1 - 1.f, y0 + 2.f),
				col_rgb(48, 48, 48, 70));
		}
		else
		{
			const ImU32 top = col_rgb(28, 28, 28);
			const ImU32 bot = col_rgb(20, 20, 20);
			draw->AddRectFilledMultiColor(ImVec2(x0, y0), ImVec2(x1, y1), top, top, bot, bot);
			draw->AddRectFilled(
				ImVec2(x0 + 1.f, y0 + 1.f),
				ImVec2(x1 - 1.f, y0 + 2.f),
				col_rgb(42, 42, 42, 40));
		}

		const ImU32 border = u32(colors::card_border);
		draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + 1.f), border);
		draw->AddRectFilled(ImVec2(x0, y1 - 1.f), ImVec2(x1, y1), border);
		draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + 1.f, y1), border);
		draw->AddRectFilled(ImVec2(x1 - 1.f, y0), ImVec2(x1, y1), border);
	}

	void draw_dropdown_glyph(
		ImDrawList* draw,
		float box_x,
		float box_y,
		float box_w,
		float box_h,
		float pad_x,
		float dpi,
		bool open,
		ImU32 col)
	{

		const int arm_raw = (int)std::floor(2.5f * dpi + 0.5f);
		const int arm = arm_raw < 2 ? 2 : arm_raw;
		const int span = arm * 2 + 1;

		const int inner_r = (int)std::floor(box_x + box_w) - 1;
		const int inner_l = (int)std::floor(box_x) + 1;
		const int pad = (int)std::floor(pad_x + 0.5f);

		int gx = inner_r - pad - span + 1;
		if (gx < inner_l)
			gx = inner_l;
		const int cx = gx + arm;

		const int gy = (int)std::floor(box_y + (box_h - (float)span) * 0.5f);
		const int cy = gy + arm;

		const float x0 = (float)gx;
		const float x1 = (float)(gx + span);
		const float y0 = (float)gy;
		const float y1 = (float)(gy + span);
		const float mx0 = (float)cx;
		const float mx1 = (float)(cx + 1);
		const float my0 = (float)cy;
		const float my1 = (float)(cy + 1);

		draw->AddRectFilled(ImVec2(x0, my0), ImVec2(x1, my1), col);
		if (!open)
			draw->AddRectFilled(ImVec2(mx0, y0), ImVec2(mx1, y1), col);
	}

	float draw_dropdown(
		const char* id,
		const char* label,
		int* value,
		const char* const* items,
		int count,
		const ImVec2& pos,
		float width,
		float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::PushFont(titan_fonts::body);

		const float font_h = ImGui::GetFontSize();
		const float label_gap = std::floor(kSliderLabelGap * dpi + 0.5f);
		const float box_h = std::floor(kDropdownH * dpi + 0.5f);
		const float item_h = std::floor(kDropdownItemH * dpi + 0.5f);
		const float pad_x = std::floor(kDropdownPadX * dpi + 0.5f);
		const float slide_max = kDropdownSlide * dpi;
		const float x = std::floor(pos.x);
		const float y = std::floor(pos.y);
		const float w = std::floor(width);
		const float box_y = y + font_h + label_gap;
		const ImVec2 box_a(x, box_y);
		const ImVec2 box_b(x + w, box_y + box_h);

		if (*value < 0) *value = 0;
		if (*value >= count) *value = count - 1;
		const char* selected = (count > 0) ? items[*value] : "";

		draw->AddText(ImVec2(x + 1.f, y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), label);
		draw->AddText(ImVec2(x, y), u32(colors::text), label);

		ImGui::SetCursorScreenPos(box_a);
		ImGui::PushID(id);
		const ImGuiID self_id = ImGui::GetID("##dd");
		ImGuiStorage* storage = ImGui::GetStateStorage();

		const bool open = (g_dropdown_open_id == self_id);

		ImGui::InvisibleButton("##hdr", ImVec2(w, box_h));
		const bool header_hovered = ImGui::IsItemHovered();
		if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
		{
			if (open)
			{
				g_dropdown_open_id = 0;
			}
			else
			{
				g_dropdown_open_id = self_id;
				g_dropdown_ignore_close = 2;
			}
		}

		const bool is_open = (g_dropdown_open_id == self_id);
		draw_dropdown_frame(draw, box_a, box_b, true);

		const float text_y = std::floor(box_y + (box_h - font_h) * 0.5f);
		draw->AddText(ImVec2(x + pad_x + 1.f, text_y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), selected);
		draw->AddText(ImVec2(x + pad_x, text_y), u32(colors::text), selected);

		draw_dropdown_glyph(draw, x, box_y, w, box_h, pad_x, dpi, is_open, u32(colors::text));

		if (is_open)
		{
			const float list_h = item_h * static_cast<float>(count) + 2.f;
			const float list_gap = std::floor(kDropdownListGap * dpi + 0.5f);
			float list_y = box_y + box_h + list_gap;
			if (list_y + list_h > g_menu_clip_max.y - 1.f)
			{
				const float above = box_y - list_gap - list_h;
				if (above >= g_menu_clip_min.y + 1.f)
					list_y = above;
			}
			const ImVec2 list_a(x, list_y);
			const ImVec2 list_b(x + w, list_a.y + list_h);
			const ImVec2 mouse = ImGui::GetIO().MousePos;
			const bool list_hovered =
				mouse.x >= list_a.x && mouse.x < list_b.x &&
				mouse.y >= list_a.y && mouse.y < list_b.y;

			ImDrawList* fg = ImGui::GetForegroundDrawList();
			fg->PushClipRect(g_menu_clip_min, g_menu_clip_max, true);
			draw_dropdown_frame(fg, list_a, list_b, false);

			const float dt = ImGui::GetIO().DeltaTime;
			const float inner_x0 = list_a.x + 1.f;
			const float inner_x1 = list_b.x - 1.f;
			const float sa = ImGui::GetStyle().Alpha;

			for (int i = 0; i < count; ++i)
			{
				const float iy0 = list_a.y + 1.f + item_h * static_cast<float>(i);
				const float iy1 = iy0 + item_h;
				const bool hovered =
					mouse.x >= inner_x0 && mouse.x < inner_x1 &&
					mouse.y >= iy0 && mouse.y < iy1;
				const bool selected_item = (*value == i);

				ImGui::PushID(i);
				const ImGuiID slide_id = ImGui::GetID("##slide");
				float slide = storage->GetFloat(slide_id, 0.f);
				const float slide_target = hovered ? 1.f : 0.f;
				const float slide_step = dt / 0.11f;
				if (slide < slide_target)
					slide = clampf(slide + slide_step, 0.f, slide_target);
				else if (slide > slide_target)
					slide = clampf(slide - slide_step, slide_target, 1.f);
				storage->SetFloat(slide_id, slide);
				ImGui::PopID();

				if (hovered)
				{
					const ImVec4& ac = colors::accent;
					const float bgc = 22.f / 255.f;
					auto mix = [&](float t) -> ImU32
					{
						const float r = clampf(ac.x * t + bgc * (1.f - t), 0.f, 1.f);
						const float g = clampf(ac.y * t + bgc * (1.f - t), 0.f, 1.f);
						const float b = clampf(ac.z * t + bgc * (1.f - t), 0.f, 1.f);
						return IM_COL32(
							(int)(r * 255.f + 0.5f),
							(int)(g * 255.f + 0.5f),
							(int)(b * 255.f + 0.5f),
							(int)(255.f * sa + 0.5f));
					};
					const ImU32 top = mix(0.55f);
					const ImU32 bot = mix(0.46f);
					fg->AddRectFilledMultiColor(ImVec2(inner_x0, iy0), ImVec2(inner_x1, iy1), top, top, bot, bot);
					ImVec4 lip = ac;
					lip.w = 0.20f;
					fg->AddRectFilled(ImVec2(inner_x0, iy0), ImVec2(inner_x1, iy0 + 1.f), u32(lip));
				}

				const float tx = std::floor(inner_x0 + pad_x + slide * slide_max + 0.5f);
				const float ty = std::floor(iy0 + (item_h - font_h) * 0.5f);
				const ImVec4 col = (hovered || selected_item) ? colors::text : colors::text_muted;
				fg->AddText(ImVec2(tx + 1.f, ty + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), items[i]);
				fg->AddText(ImVec2(tx, ty), u32(col), items[i]);

				if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && g_dropdown_ignore_close <= 0)
				{
					*value = i;
					g_dropdown_open_id = 0;
				}
			}

			if (g_dropdown_ignore_close > 0)
				--g_dropdown_ignore_close;
			else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !header_hovered && !list_hovered)
				g_dropdown_open_id = 0;

			if (ImGui::IsKeyPressed(ImGuiKey_Escape))
				g_dropdown_open_id = 0;

			fg->PopClipRect();
		}

		ImGui::PopID();
		ImGui::PopFont();
		return font_h + label_gap + box_h;
	}

	float draw_card(const ImVec2& a, const ImVec2& b, const char* title, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		const float x0 = std::floor(a.x);
		const float y0 = std::floor(a.y);
		const float x1 = std::floor(b.x);
		const float y1 = std::floor(b.y);
		const float title_pad_x = kCardTitlePadX * dpi;
		const float title_pad_y = kCardTitlePadY * dpi;

		draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), u32(colors::bg_card));
		draw_crisp_rect(draw, ImVec2(x0, y0), ImVec2(x1, y1), u32(colors::card_border));

		ImGui::PushFont(titan_fonts::body);
		const float title_h = ImGui::GetFontSize();
		const float title_y = y0 + 1.f + title_pad_y;
		draw->AddText(ImVec2(x0 + title_pad_x, std::floor(title_y)), u32(colors::text), title);
		ImGui::PopFont();

		const float sep_y = std::floor(title_y + title_h + title_pad_y);
		draw->AddRectFilled(ImVec2(x0 + 1.f, sep_y), ImVec2(x1 - 1.f, sep_y + 1.f), u32(colors::card_border));

		return sep_y + 1.f + kCheckAfterTitle * dpi;
	}

	void draw_check_square(ImDrawList* draw, const ImVec2& a, float size, float t)
	{
		const ImVec2 b(a.x + size, a.y + size);
		const ImU32 border = u32(colors::card_border);
		const ImU32 top = u32(colors::check_off_top);
		const ImU32 bot = u32(colors::check_off_bot);

		draw->AddRectFilledMultiColor(a, b, top, top, bot, bot);

		if (t > 0.001f)
		{
			ImVec4 fill = colors::accent;
			fill.w *= t;
			draw->AddRectFilled(a, b, u32(fill));
		}

		draw->AddRectFilled(ImVec2(a.x, a.y), ImVec2(b.x, a.y + 1.f), border);
		draw->AddRectFilled(ImVec2(a.x, b.y - 1.f), ImVec2(b.x, b.y), border);
		draw->AddRectFilled(ImVec2(a.x, a.y), ImVec2(a.x + 1.f, b.y), border);
		draw->AddRectFilled(ImVec2(b.x - 1.f, a.y), ImVec2(b.x, b.y), border);
	}

	float draw_checkbox(const char* id, const char* label, bool* value, const ImVec2& pos, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::PushFont(titan_fonts::body);

		const float gap = std::floor(kCheckGap * dpi + 0.5f);
		const ImVec2 label_size = ImGui::CalcTextSize(label);

		float glyph_top = 0.f;
		float glyph_bot = label_size.y;
		if (ImFontBaked* baked = ImGui::GetFontBaked())
		{
			if (const ImFontGlyph* g = baked->FindGlyph((ImWchar)'S'))
			{
				glyph_top = g->Y0;
				glyph_bot = g->Y1;
			}
		}
		const float glyph_h = glyph_bot - glyph_top;
		float box = std::floor(glyph_h + 2.f);
		if (box < 12.f) box = 12.f;
		if (box > 14.f) box = 14.f;
		box = std::floor(box * dpi + 0.5f);
		const float row_h = checkbox_h(dpi);

		ImGui::SetCursorScreenPos(pos);
		ImGui::PushID(id);
		const ImGuiID anim_id = ImGui::GetID("##anim");
		float anim = ImGui::GetStateStorage()->GetFloat(anim_id, *value ? 1.f : 0.f);

		ImGui::InvisibleButton("##chk", ImVec2(box + gap + label_size.x, row_h));
		if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
			*value = !*value;

		const float dt = ImGui::GetIO().DeltaTime;
		anim = approach(anim, *value ? 1.f : 0.f, 14.f, dt);
		ImGui::GetStateStorage()->SetFloat(anim_id, anim);
		ImGui::PopID();

		const float t = anim * anim * (3.f - 2.f * anim);
		const float x = std::floor(pos.x);
		const float text_y = std::floor(pos.y + (row_h - label_size.y) * 0.5f);
		const float box_y = std::floor(pos.y + (row_h - box) * 0.5f);
		draw_check_square(draw, ImVec2(x, box_y), box, t);

		const ImVec2 text_pos(x + box + gap, text_y);
		const ImVec4 label_col = lerp_col(colors::text_off, colors::text, t);
		draw->AddText(ImVec2(text_pos.x + 1.f, text_pos.y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), label);
		draw->AddText(text_pos, u32(label_col), label);

		ImGui::PopFont();
		return row_h;
	}

	const char* keybind_name(ImGuiKey key, char* buf, int buf_n)
	{
		if (key == ImGuiKey_None)
		{
			std::snprintf(buf, buf_n, "-");
			return buf;
		}
		if (key == ImGuiKey_MouseLeft) { std::snprintf(buf, buf_n, "M1"); return buf; }
		if (key == ImGuiKey_MouseRight) { std::snprintf(buf, buf_n, "M2"); return buf; }
		if (key == ImGuiKey_MouseMiddle) { std::snprintf(buf, buf_n, "M3"); return buf; }
		if (key == ImGuiKey_MouseX1) { std::snprintf(buf, buf_n, "M4"); return buf; }
		if (key == ImGuiKey_MouseX2) { std::snprintf(buf, buf_n, "M5"); return buf; }

		const char* name = ImGui::GetKeyName(key);
		if (!name || !name[0] || std::strcmp(name, "Unknown") == 0)
		{
			std::snprintf(buf, buf_n, "-");
			return buf;
		}
		std::snprintf(buf, buf_n, "%s", name);
		return buf;
	}

	bool keybind_try_capture(ImGuiKey* key)
	{
		if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			return true;

		for (int k = (int)ImGuiKey_NamedKey_BEGIN; k < (int)ImGuiKey_NamedKey_END; ++k)
		{
			const ImGuiKey ik = (ImGuiKey)k;
			if (ik == ImGuiKey_Escape) continue;
			if (ik == ImGuiKey_Insert) continue;
			if (ik >= ImGuiKey_MouseLeft && ik <= ImGuiKey_MouseWheelY) continue;
			if (ImGui::IsKeyPressed(ik, false))
			{
				*key = ik;
				return true;
			}
		}

		static const ImGuiKey kMouse[] = {
			ImGuiKey_MouseLeft, ImGuiKey_MouseRight, ImGuiKey_MouseMiddle,
			ImGuiKey_MouseX1, ImGuiKey_MouseX2
		};
		for (ImGuiKey mk : kMouse)
		{
			if (ImGui::IsKeyPressed(mk, false))
			{
				*key = mk;
				return true;
			}
		}
		return false;
	}

	float draw_keybind(
		const char* id,
		ImGuiKey* key,
		int* mode,
		const ImVec2& row_pos,
		float row_w,
		float row_h,
		float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::PushFont(titan_fonts::body);
		ImGui::PushID(id);
		const ImGuiID self_id = ImGui::GetID("##kb");
		const bool waiting = (g_keybind_wait_id == self_id);
		const bool menu_open = (g_keybind_menu_id == self_id);

		char label[32];
		if (waiting)
			std::snprintf(label, sizeof(label), "");
		else
			keybind_name(*key, label, (int)sizeof(label));

		ImFont* kb_font = ImGui::GetFont();
		float kb_font_size = ImGui::GetFontSize() - std::floor(0.5f * dpi + 0.5f);
		const float kb_min_size = ImGui::GetFontSize() * 0.88f;
		if (kb_font_size < kb_min_size)
			kb_font_size = kb_min_size;
		kb_font_size = std::floor(kb_font_size + 0.5f);
		const ImVec2 text_sz = waiting ? ImVec2(0.f, kb_font_size) : kb_font->CalcTextSizeA(kb_font_size, FLT_MAX, 0.f, label);

		float glyph_top = 0.f;
		float glyph_bot = text_sz.y;
		if (ImFontBaked* baked = ImGui::GetFontBaked())
		{
			if (const ImFontGlyph* g = baked->FindGlyph((ImWchar)'S'))
			{
				glyph_top = g->Y0;
				glyph_bot = g->Y1;
			}
		}
		const float glyph_h = glyph_bot - glyph_top;
		float box = std::floor(glyph_h + 2.f);
		if (box < 12.f) box = 12.f;
		if (box > 14.f) box = 14.f;
		box = std::floor(box * dpi + 0.5f);

		const float pad_x = std::floor(6.f * dpi + 0.5f);
		const float min_text_w = kb_font->CalcTextSizeA(kb_font_size, FLT_MAX, 0.f, "M5").x;
		const float key_w = text_sz.x > min_text_w ? text_sz.x : min_text_w;
		float box_w = std::floor(key_w + pad_x * 2.f + 0.5f);
		const float min_w = std::floor(box + 10.f * dpi + 0.5f);
		if (box_w < min_w)
			box_w = min_w;
		const float box_h = box + std::floor(1.f * dpi + 0.5f);

		const float x1 = std::floor(row_pos.x + row_w);
		const float x0 = x1 - box_w;

		const float y0 = std::floor(row_pos.y + (row_h - box_h) * 0.5f);
		const float y1 = y0 + box_h;
		const ImVec2 box_a(x0, y0);
		const ImVec2 box_b(x1, y1);

		ImGui::SetCursorScreenPos(box_a);
		ImGui::InvisibleButton("##kb", ImVec2(box_w, box_h));
		const bool hovered = ImGui::IsItemHovered();

		if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
		{
			g_keybind_menu_id = 0;
			if (g_keybind_wait_id == self_id)
			{
				g_keybind_wait_id = 0;
				g_keybind_wait_ignore = 0;
			}
			else
			{
				g_keybind_wait_id = self_id;
				g_keybind_wait_ignore = 1;
			}
		}
		if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
		{
			g_keybind_wait_id = 0;
			g_keybind_wait_ignore = 0;
			g_keybind_menu_id = menu_open ? 0 : self_id;
		}

		if (g_keybind_wait_id == self_id)
		{
			if (g_keybind_wait_ignore > 0)
				--g_keybind_wait_ignore;
			else if (keybind_try_capture(key))
			{
				g_keybind_wait_id = 0;
				g_keybind_wait_ignore = 0;
			}
		}

		const ImU32 top = u32(colors::check_off_top);
		const ImU32 bot = u32(colors::check_off_bot);
		draw->AddRectFilledMultiColor(box_a, box_b, top, top, bot, bot);
		const ImU32 border = u32(colors::card_border);
		draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y0 + 1.f), border);
		draw->AddRectFilled(ImVec2(x0, y1 - 1.f), ImVec2(x1, y1), border);
		draw->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + 1.f, y1), border);
		draw->AddRectFilled(ImVec2(x1 - 1.f, y0), ImVec2(x1, y1), border);

		const float inner_x0 = x0 + 1.f;
		const float inner_x1 = x1 - 1.f;
		const float inner_y0 = y0 + 1.f;
		const float inner_y1 = y1 - 1.f;
		const float tx = std::floor(inner_x0 + (inner_x1 - inner_x0 - text_sz.x) * 0.5f);
		const float ty = std::floor(y0 + (box_h - text_sz.y) * 0.5f);
		const ImVec4 col = (waiting || hovered || menu_open) ? colors::text : colors::text_muted;
		const bool empty_dash = (!waiting && *key == ImGuiKey_None);

		draw->PushClipRect(ImVec2(inner_x0, inner_y0), ImVec2(inner_x1, inner_y1), true);
		if (empty_dash)
		{

			int dash_w = (int)std::floor(5.f * dpi + 0.5f);
			if (dash_w < 3) dash_w = 3;
			if ((dash_w & 1) == 0) dash_w += 1;

			const int ix0 = (int)std::floor(inner_x0);
			const int ix1 = (int)std::floor(inner_x1) - 1;
			const int iy0 = (int)std::floor(inner_y0);
			const int iy1 = (int)std::floor(inner_y1) - 1;
			const int cx = ix0 + (ix1 - ix0) / 2;
			const int cy = iy0 + (iy1 - iy0) / 2;
			const int hx = dash_w / 2;

			ImVec4 dash_col = lerp_col(colors::text_muted, colors::text, 0.16f);
			if (hovered || menu_open)
				dash_col = lerp_col(colors::text_muted, colors::text, 0.40f);
			draw->AddRectFilled(
				ImVec2((float)(cx - hx), (float)cy),
				ImVec2((float)(cx + hx + 1), (float)(cy + 1)),
				u32(dash_col));
		}
		else if (waiting)
		{
			const int ix0 = (int)std::floor(inner_x0);
			const int ix1 = (int)std::floor(inner_x1) - 1;
			const int iy0 = (int)std::floor(inner_y0);
			const int iy1 = (int)std::floor(inner_y1) - 1;
			const int cx = ix0 + (ix1 - ix0) / 2;
			const int cy = iy0 + (iy1 - iy0) / 2;
			const int dot = dpi >= 1.5f ? 2 : 1;
			const int spacing = (int)std::floor(4.f * dpi + 0.5f);
			const int half = dot / 2;
			ImVec4 dot_col = colors::text;
			dot_col.w = 0.92f;
			const ImU32 dcol = u32(dot_col);

			const float t = (float)ImGui::GetTime();
			const int phase = ((int)std::floor(t * 3.0f) % 3) + 1;
			if (phase >= 1)
			{
				draw->AddRectFilled(
					ImVec2((float)(cx - spacing - half), (float)(cy - half)),
					ImVec2((float)(cx - spacing - half + dot), (float)(cy - half + dot)),
					dcol);
			}
			if (phase >= 2)
			{
				draw->AddRectFilled(
					ImVec2((float)(cx - half), (float)(cy - half)),
					ImVec2((float)(cx - half + dot), (float)(cy - half + dot)),
					dcol);
			}
			if (phase >= 3)
			{
				draw->AddRectFilled(
					ImVec2((float)(cx + spacing - half), (float)(cy - half)),
					ImVec2((float)(cx + spacing - half + dot), (float)(cy - half + dot)),
					dcol);
			}
		}
		else
		{
			draw->AddText(kb_font, kb_font_size, ImVec2(std::floor(tx), std::floor(ty)), u32(col), label);
		}
		draw->PopClipRect();

		if (g_keybind_menu_id == self_id)
		{
			static const char* kModes[] = { "Toggle", "Hold" };
			constexpr int kModeCount = 2;
			const float item_h = std::floor(16.f * dpi + 0.5f);
			const float menu_pad = std::floor(4.f * dpi + 0.5f);
			const float slide_max = kDropdownSlide * dpi;
			float menu_w = box_w;
			for (int i = 0; i < kModeCount; ++i)
			{
				const float tw = ImGui::CalcTextSize(kModes[i]).x + menu_pad * 2.f + slide_max;
				if (tw > menu_w) menu_w = tw;
			}
			menu_w = std::floor(menu_w + 0.5f);
			const float menu_h = item_h * (float)kModeCount + 2.f;
			const float gap = std::floor(2.f * dpi + 0.5f);
			float list_y = y1 + gap;
			if (list_y + menu_h > g_menu_clip_max.y - 1.f)
			{
				const float above = y0 - gap - menu_h;
				if (above >= g_menu_clip_min.y + 1.f)
					list_y = above;
			}
			const ImVec2 list_a(x1 - menu_w, list_y);
			const ImVec2 list_b(list_a.x + menu_w, list_a.y + menu_h);

			ImDrawList* fg = ImGui::GetForegroundDrawList();
			fg->PushClipRect(g_menu_clip_min, g_menu_clip_max, true);
			draw_dropdown_frame(fg, list_a, list_b, false);

			const ImVec2 mouse = ImGui::GetIO().MousePos;
			const bool list_hov =
				mouse.x >= list_a.x && mouse.x < list_b.x &&
				mouse.y >= list_a.y && mouse.y < list_b.y;

			const float dt = ImGui::GetIO().DeltaTime;
			ImGuiStorage* storage = ImGui::GetStateStorage();
			const float list_inner_x0 = list_a.x + 1.f;
			const float list_inner_x1 = list_b.x - 1.f;
			const float sa = ImGui::GetStyle().Alpha;

			for (int i = 0; i < kModeCount; ++i)
			{
				const float iy0 = list_a.y + 1.f + item_h * (float)i;
				const float iy1 = iy0 + item_h;
				const bool ihov =
					mouse.x >= list_inner_x0 && mouse.x < list_inner_x1 &&
					mouse.y >= iy0 && mouse.y < iy1;
				const bool selected = (*mode == i);

				ImGui::PushID(i);
				const ImGuiID slide_id = ImGui::GetID("##kbslide");
				float slide = storage->GetFloat(slide_id, 0.f);
				const float slide_target = ihov ? 1.f : 0.f;
				const float slide_step = dt / 0.11f;
				if (slide < slide_target)
					slide = clampf(slide + slide_step, 0.f, slide_target);
				else if (slide > slide_target)
					slide = clampf(slide - slide_step, slide_target, 1.f);
				storage->SetFloat(slide_id, slide);
				ImGui::PopID();

				if (ihov)
				{
					const ImVec4& ac = colors::accent;
					const float bg = 22.f / 255.f;
					auto mix = [&](float t) -> ImU32
					{
						const float r = clampf(ac.x * t + bg * (1.f - t), 0.f, 1.f);
						const float g = clampf(ac.y * t + bg * (1.f - t), 0.f, 1.f);
						const float b = clampf(ac.z * t + bg * (1.f - t), 0.f, 1.f);
						return IM_COL32(
							(int)(r * 255.f + 0.5f),
							(int)(g * 255.f + 0.5f),
							(int)(b * 255.f + 0.5f),
							(int)(255.f * sa + 0.5f));
					};
					const ImU32 ht = mix(0.55f);
					const ImU32 hb = mix(0.46f);
					fg->AddRectFilledMultiColor(
						ImVec2(list_inner_x0, iy0), ImVec2(list_inner_x1, iy1),
						ht, ht, hb, hb);
					ImVec4 lip = ac;
					lip.w = 0.20f;
					fg->AddRectFilled(ImVec2(list_inner_x0, iy0), ImVec2(list_inner_x1, iy0 + 1.f), u32(lip));
				}

				const ImVec4 tc = (ihov || selected) ? colors::text : colors::text_muted;
				const ImVec2 ts = ImGui::CalcTextSize(kModes[i]);
				const float ix = std::floor(list_a.x + menu_pad + slide * slide_max + 0.5f);
				const float iy = std::floor(iy0 + (item_h - ts.y) * 0.5f);
				fg->AddText(ImVec2(ix + 1.f, iy + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), kModes[i]);
				fg->AddText(ImVec2(ix, iy), u32(tc), kModes[i]);

				if (ihov && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
				{
					*mode = i;
					g_keybind_menu_id = 0;
				}
			}

			if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !hovered && !list_hov)
				g_keybind_menu_id = 0;
			if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && !hovered)
				g_keybind_menu_id = 0;
			if (ImGui::IsKeyPressed(ImGuiKey_Escape))
				g_keybind_menu_id = 0;

			fg->PopClipRect();
		}

		ImGui::PopID();
		ImGui::PopFont();
		return box_w;
	}

	float draw_slider(const char* id, const char* label, float* value, float vmin, float vmax, const ImVec2& pos, float width, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::PushFont(titan_fonts::body);

		const float bar_h = std::floor(kSliderH * dpi + 0.5f);
		const float label_gap = std::floor(kSliderLabelGap * dpi + 0.5f);
		const float font_h = ImGui::GetFontSize();
		const float x = std::floor(pos.x);
		const float y = std::floor(pos.y);
		const float w = std::floor(width);
		const float bar_y = y + font_h + label_gap;
		const ImVec2 bar_a(x, bar_y);
		const ImVec2 bar_b(x + w, bar_y + bar_h);

		ImGui::SetCursorScreenPos(bar_a);
		ImGui::PushID(id);
		const ImGuiID vis_id = ImGui::GetID("##vis");
		float vis = ImGui::GetStateStorage()->GetFloat(vis_id, *value);

		ImGui::InvisibleButton("##sl", ImVec2(w, bar_h));
		if (ImGui::IsItemActive())
		{
			const float mx = ImGui::GetIO().MousePos.x;
			float t = (w > 2.f) ? (mx - (x + 1.f)) / (w - 2.f) : 0.f;
			t = clampf(t, 0.f, 1.f);
			*value = vmin + t * (vmax - vmin);
		}
		*value = clampf(*value, vmin, vmax);

		const float dt = ImGui::GetIO().DeltaTime;
		vis = approach(vis, *value, 22.f, dt);
		if (std::fabs(vis - *value) < 0.0005f * (vmax - vmin + 1.f))
			vis = *value;
		ImGui::GetStateStorage()->SetFloat(vis_id, vis);
		ImGui::PopID();

		char value_buf[32];
		const bool whole = (std::fabs(vmax - vmin) >= 10.f);
		if (whole)
			std::snprintf(value_buf, sizeof(value_buf), "%.0f", *value);
		else
			std::snprintf(value_buf, sizeof(value_buf), "%.1f", *value);

		const ImVec2 value_size = ImGui::CalcTextSize(value_buf);
		draw->AddText(ImVec2(x + 1.f, y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), label);
		draw->AddText(ImVec2(x, y), u32(colors::text), label);
		draw->AddText(ImVec2(x + w - value_size.x + 1.f, y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), value_buf);
		draw->AddText(ImVec2(x + w - value_size.x, y), u32(colors::text), value_buf);

		const float t = (vmax > vmin) ? ((vis - vmin) / (vmax - vmin)) : 0.f;
		const float fill_w = std::floor((w - 2.f) * clampf(t, 0.f, 1.f) + 0.5f);

		const ImU32 track_top = u32(colors::slider_track_top);
		const ImU32 track_bot = u32(colors::slider_track_bot);
		draw->AddRectFilledMultiColor(bar_a, bar_b, track_top, track_top, track_bot, track_bot);
		if (fill_w > 0.f)
			draw->AddRectFilled(ImVec2(x + 1.f, bar_y + 1.f), ImVec2(x + 1.f + fill_w, bar_y + bar_h - 1.f), u32(colors::accent));

		const ImU32 border = u32(colors::card_border);
		draw->AddRectFilled(ImVec2(x, bar_y), ImVec2(x + w, bar_y + 1.f), border);
		draw->AddRectFilled(ImVec2(x, bar_y + bar_h - 1.f), ImVec2(x + w, bar_y + bar_h), border);
		draw->AddRectFilled(ImVec2(x, bar_y), ImVec2(x + 1.f, bar_y + bar_h), border);
		draw->AddRectFilled(ImVec2(x + w - 1.f, bar_y), ImVec2(x + w, bar_y + bar_h), border);

		ImGui::PopFont();
		return font_h + label_gap + bar_h;
	}

	void sync_accent_variants()
	{
		const ImVec4& a = colors::accent;
		colors::accent_glow = ImVec4(a.x, a.y, a.z, 80.f / 255.f);
	}

	void draw_swatch(ImDrawList* draw, const ImVec2& a, const ImVec2& b, const ImVec4& col)
	{
		draw->AddRectFilled(a, b, u32(col));
		const ImU32 border = u32(colors::card_border);
		draw->AddRectFilled(ImVec2(a.x, a.y), ImVec2(b.x, a.y + 1.f), border);
		draw->AddRectFilled(ImVec2(a.x, b.y - 1.f), ImVec2(b.x, b.y), border);
		draw->AddRectFilled(ImVec2(a.x, a.y), ImVec2(a.x + 1.f, b.y), border);
		draw->AddRectFilled(ImVec2(b.x - 1.f, a.y), ImVec2(b.x, b.y), border);
	}

	float draw_theme_presets(const char* id, const ImVec2& pos, float width, float dpi)
	{
		static const ImVec4 kPresets[] = {
			colors::rgba(186, 145, 253),
			colors::rgba(96, 176, 255),
			colors::rgba(102, 232, 176),
			colors::rgba(255, 104, 128),
			colors::rgba(255, 172, 84),
			colors::rgba(255, 232, 132),
			colors::rgba(112, 246, 240),
			colors::rgba(238, 238, 244),
		};
		constexpr int kCount = 8;

		ImDrawList* draw = ImGui::GetWindowDrawList();
		const float sw = std::floor(16.f * dpi + 0.5f);
		const float gap = std::floor(4.f * dpi + 0.5f);
		const int per_row = 8;
		const int rows = (kCount + per_row - 1) / per_row;
		const float x = std::floor(pos.x);
		const float y = std::floor(pos.y);

		for (int i = 0; i < kCount; ++i)
		{
			const int row = i / per_row;
			const int col = i % per_row;
			const ImVec2 a(
				x + (float)col * (sw + gap),
				y + (float)row * (sw + gap));
			const ImVec2 b(a.x + sw, a.y + sw);

			ImGui::PushID(id);
			ImGui::PushID(i);
			ImGui::SetCursorScreenPos(a);
			ImGui::InvisibleButton("##preset", ImVec2(sw, sw));
			const bool hovered = ImGui::IsItemHovered();
			if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
			{
				settings::menu::titan_accent[0] = kPresets[i].x;
				settings::menu::titan_accent[1] = kPresets[i].y;
				settings::menu::titan_accent[2] = kPresets[i].z;
				settings::menu::titan_accent[3] = kPresets[i].w;
			}
			ImGui::PopID();
			ImGui::PopID();

			draw_swatch(draw, a, b, kPresets[i]);
			if (hovered)
				draw_crisp_rect(draw, ImVec2(a.x - 1.f, a.y - 1.f), ImVec2(b.x + 1.f, b.y + 1.f), u32(colors::text));
		}

		return (float)rows * sw + (float)(rows - 1) * gap;
	}

	void draw_color_picker_popup(const char* popup_id, ImVec4* color, float dpi, bool sync_accent)
	{
		ImGui::PushFont(titan_fonts::body);
		const float font_h = ImGui::GetFontSize();
		ImGui::PopFont();

		const float band = std::floor(kBand * dpi + 0.5f);
		const float frame = 1.f + band + 1.f;
		const float accent_h = std::floor(kAccentThick * dpi + 0.5f);
		const float accent_total = accent_h + 1.f;
		const float pad = std::floor(5.f * dpi + 0.5f);
		const float gap = std::floor(3.f * dpi + 0.5f);
		const float frame_pad_y = 2.f * dpi;
		const float frame_pad_x = 4.f * dpi;
		const float frame_h = std::floor(font_h + frame_pad_y * 2.f + 0.5f);
		float bar_w = std::floor(frame_h * 0.65f);
		if (bar_w < 9.f)
			bar_w = 9.f;
		const float sv = std::floor(118.f * dpi + 0.5f);
		const float picker_w = sv + gap + bar_w;
		const float content_h = sv + gap + frame_h;
		const float win_w = std::floor(frame * 2.f + pad * 2.f + picker_w + 0.5f);
		const float win_h = std::floor(frame * 2.f + accent_total + pad * 2.f + content_h + 0.5f);
		const ImU32 border = u32(colors::card_border);

		ImGui::SetNextWindowSize(ImVec2(win_w, win_h));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
		ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.f, 0.f));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(gap, 0.f));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(frame_pad_x, frame_pad_y));
		ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
		ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.f, 0.f, 0.f, 0.f));
		ImGui::PushStyleColor(ImGuiCol_Border, colors::card_border);
		ImGui::PushStyleColor(ImGuiCol_FrameBg, colors::bg_band);
		ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, colors::bg_hover);
		ImGui::PushStyleColor(ImGuiCol_FrameBgActive, colors::bg_active);
		ImGui::PushStyleColor(ImGuiCol_Text, colors::text);
		ImGui::PushStyleColor(ImGuiCol_BorderShadow, ImVec4(0.f, 0.f, 0.f, 0.f));

		if (ImGui::BeginPopup(
			popup_id,
			ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoScrollWithMouse |
			ImGuiWindowFlags_NoMove))
		{
			const float x0 = std::floor(ImGui::GetWindowPos().x);
			const float y0 = std::floor(ImGui::GetWindowPos().y);
			const ImVec2 wa(x0, y0);
			const ImVec2 wb(x0 + win_w, y0 + win_h);
			ImDrawList* pdl = ImGui::GetWindowDrawList();

			draw_pinstripe_frame(pdl, wa, wb, band);

			const ImVec2 inner_a(x0 + frame, y0 + frame);
			const ImVec2 inner_b(wb.x - frame, wb.y - frame);
			draw_tab_accent(pdl, inner_a.x, inner_a.y, inner_b.x, accent_h, dpi);

			const float cx = inner_a.x + pad;
			const float cy = inner_a.y + accent_total + pad;
			const float row_y = cy + sv + gap;

			ImGui::PushClipRect(inner_a, inner_b, true);

			float col[4] = { color->x, color->y, color->z, color->w };

			ImGui::SetCursorScreenPos(ImVec2(cx, cy));
			ImGui::SetNextItemWidth(picker_w);
			bool changed = ImGui::ColorPicker4(
				"##picker", col,
				ImGuiColorEditFlags_NoSidePreview |
				ImGuiColorEditFlags_NoLabel |
				ImGuiColorEditFlags_NoTooltip |
				ImGuiColorEditFlags_NoInputs |
				ImGuiColorEditFlags_NoOptions |
				ImGuiColorEditFlags_NoAlpha |
				ImGuiColorEditFlags_PickerHueBar);

			ImGui::SetCursorScreenPos(ImVec2(cx, row_y));
			ImGui::SetNextItemWidth(picker_w);
			changed |= ImGui::ColorEdit4(
				"##hex", col,
				ImGuiColorEditFlags_DisplayHex |
				ImGuiColorEditFlags_NoPicker |
				ImGuiColorEditFlags_NoLabel |
				ImGuiColorEditFlags_NoOptions |
				ImGuiColorEditFlags_NoTooltip |
				ImGuiColorEditFlags_NoSmallPreview |
				ImGuiColorEditFlags_NoAlpha);

			{
				const ImVec2 hmin = ImGui::GetItemRectMin();
				const ImVec2 hmax = ImGui::GetItemRectMax();
				pdl->AddRectFilled(ImVec2(hmin.x, hmin.y), ImVec2(hmax.x, hmin.y + 1.f), border);
				pdl->AddRectFilled(ImVec2(hmin.x, hmax.y - 1.f), ImVec2(hmax.x, hmax.y), border);
				pdl->AddRectFilled(ImVec2(hmin.x, hmin.y), ImVec2(hmin.x + 1.f, hmax.y), border);
				pdl->AddRectFilled(ImVec2(hmax.x - 1.f, hmin.y), ImVec2(hmax.x, hmax.y), border);
			}

			if (changed)
			{
				*color = ImVec4(col[0], col[1], col[2], 1.f);
				if (sync_accent)
					sync_accent_variants();
			}

			ImGui::PopClipRect();
			ImGui::EndPopup();
		}

		ImGui::PopStyleColor(7);
		ImGui::PopStyleVar(6);
	}

	float draw_accent_row(const char* id, const ImVec2& pos, float width, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::PushFont(titan_fonts::body);

		const float sw_w = std::floor(kColorSwatchW * dpi + 0.5f);
		const float sw_h = std::floor(kColorSwatchH * dpi + 0.5f);
		const float font_h = ImGui::GetFontSize();
		const float row_h = font_h > sw_h ? font_h : sw_h;
		const float x = std::floor(pos.x);
		const float y = std::floor(pos.y);
		const float w = std::floor(width);

		const float sw_x = x + w - sw_w;
		const float sw_y = std::floor(y + (row_h - sw_h) * 0.5f);
		const ImVec2 sw_a(sw_x, sw_y);
		const ImVec2 sw_b(sw_x + sw_w, sw_y + sw_h);

		draw->AddText(ImVec2(x + 1.f, y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), "Accent");
		draw->AddText(ImVec2(x, y), u32(colors::text), "Accent");

		ImGui::SetCursorScreenPos(sw_a);
		ImGui::PushID(id);
		if (ImGui::InvisibleButton("##sw", ImVec2(sw_w, sw_h)))
			ImGui::OpenPopup("##picker");
		draw_swatch(draw, sw_a, sw_b, colors::accent);
		draw_color_picker_popup("##picker", &colors::accent, dpi, true);
		ImGui::PopID();

		ImGui::PopFont();
		return row_h;
	}

	float draw_glow_row(const char* id, const ImVec2& pos, float width, float dpi)
	{
		const float sw_w = std::floor(kColorSwatchW * dpi + 0.5f);
		const float sw_h = std::floor(kColorSwatchH * dpi + 0.5f);
		ImGui::PushFont(titan_fonts::body);
		const float font_h = ImGui::GetFontSize();
		ImGui::PopFont();
		const float row_h = font_h > sw_h ? font_h : sw_h;
		const float chk_h = draw_checkbox(id, "Glow", &g_glow, pos, dpi);

		const float sw_x = std::floor(pos.x + width - sw_w);
		const float sw_y = std::floor(pos.y + (row_h - sw_h) * 0.5f);
		const ImVec2 sw_a(sw_x, sw_y);
		const ImVec2 sw_b(sw_x + sw_w, sw_y + sw_h);

		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::SetCursorScreenPos(sw_a);
		ImGui::PushID(id);
		ImGui::PushID("glow_sw");
		if (ImGui::InvisibleButton("##sw", ImVec2(sw_w, sw_h)))
			ImGui::OpenPopup("##picker");
		draw_swatch(draw, sw_a, sw_b, g_glow_color);
		draw_color_picker_popup("##picker", &g_glow_color, dpi, false);
		ImGui::PopID();
		ImGui::PopID();

		return chk_h > row_h ? chk_h : row_h;
	}

	enum row_kind_t
	{
		row_check,
		row_key,
		row_slider,
		row_slider_int,
		row_combo,
		row_color,
		row_button,
		row_input,
		row_label,
	};

	struct row_t
	{
		row_kind_t kind = row_check;
		const char* id = "";
		const char* label = "";
		void* p = nullptr;
		void* p2 = nullptr;
		void* p3 = nullptr;
		char* text = nullptr;
		int text_n = 0;
		float vmin = 0.f;
		float vmax = 1.f;
		const char* const* items = nullptr;
		int count = 0;
		float h = 0.f;
		float gap = 0.f;
	};

	float button_h(float dpi)
	{
		return std::floor(20.f * dpi + 0.5f);
	}

	void draw_row_text(const char* text, const ImVec2& pos, float dpi, const ImVec4& col)
	{
		(void)dpi;
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::PushFont(titan_fonts::body);
		draw->AddText(ImVec2(std::floor(pos.x) + 1.f, std::floor(pos.y) + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), text);
		draw->AddText(ImVec2(std::floor(pos.x), std::floor(pos.y)), u32(col), text);
		ImGui::PopFont();
	}

	bool draw_button(const char* id, const char* label, const ImVec2& pos, const ImVec2& size, float dpi)
	{
		(void)dpi;
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::PushFont(titan_fonts::body);
		const ImVec2 a(std::floor(pos.x), std::floor(pos.y));
		const ImVec2 b(a.x + std::floor(size.x), a.y + std::floor(size.y));

		ImGui::SetCursorScreenPos(a);
		ImGui::PushID(id);
		ImGui::InvisibleButton("##btn", ImVec2(b.x - a.x, b.y - a.y));
		const bool hovered = ImGui::IsItemHovered();
		const bool held = ImGui::IsItemActive();
		const bool pressed = ImGui::IsItemClicked(ImGuiMouseButton_Left);
		ImGui::PopID();

		draw_dropdown_frame(draw, a, b, true);
		if (hovered || held)
		{
			ImVec4 lip = colors::accent;
			lip.w = held ? 0.30f : 0.16f;
			draw->AddRectFilled(a, b, u32(lip));
		}

		const float font_h = ImGui::GetFontSize();
		const ImVec2 ts = ImGui::CalcTextSize(label);
		const ImVec2 tp(std::floor(a.x + ((b.x - a.x) - ts.x) * 0.5f), std::floor(a.y + ((b.y - a.y) - font_h) * 0.5f));
		draw->AddText(ImVec2(tp.x + 1.f, tp.y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), label);
		draw->AddText(tp, u32(hovered ? colors::text : colors::text_muted), label);

		ImGui::PopFont();
		return pressed;
	}

	float draw_slider_int(const char* id, const char* label, int* value, int vmin, int vmax, const ImVec2& pos, float width, float dpi)
	{
		float tmp = static_cast<float>(*value);
		const float h = draw_slider(id, label, &tmp, static_cast<float>(vmin), static_cast<float>(vmax), pos, width, dpi);
		int next = static_cast<int>(std::lround(tmp));
		if (next < vmin) next = vmin;
		if (next > vmax) next = vmax;
		if (next != *value)
			*value = next;
		return h;
	}

	float draw_color_row(const char* id, const char* label, float* col, const ImVec2& pos, float width, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::PushFont(titan_fonts::body);

		const float sw_w = std::floor(kColorSwatchW * dpi + 0.5f);
		const float sw_h = std::floor(kColorSwatchH * dpi + 0.5f);
		const float font_h = ImGui::GetFontSize();
		const float row_h = font_h > sw_h ? font_h : sw_h;
		const float x = std::floor(pos.x);
		const float y = std::floor(pos.y);
		const float w = std::floor(width);

		const float sw_x = x + w - sw_w;
		const float sw_y = std::floor(y + (row_h - sw_h) * 0.5f);
		const ImVec2 sw_a(sw_x, sw_y);
		const ImVec2 sw_b(sw_x + sw_w, sw_y + sw_h);

		draw->AddText(ImVec2(x + 1.f, y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), label);
		draw->AddText(ImVec2(x, y), u32(colors::text), label);

		ImGui::SetCursorScreenPos(sw_a);
		ImGui::PushID(id);
		if (ImGui::InvisibleButton("##sw", ImVec2(sw_w, sw_h)))
			ImGui::OpenPopup("##picker");
		draw_swatch(draw, sw_a, sw_b, ImVec4(col[0], col[1], col[2], col[3]));

		ImVec4 tmp(col[0], col[1], col[2], col[3]);
		draw_color_picker_popup("##picker", &tmp, dpi, false);
		if (tmp.x != col[0] || tmp.y != col[1] || tmp.z != col[2])
		{
			col[0] = tmp.x;
			col[1] = tmp.y;
			col[2] = tmp.z;
		}
		ImGui::PopID();

		ImGui::PopFont();
		return row_h;
	}

	float draw_input_row(const char* id, const char* label, char* buf, int buf_n, const ImVec2& pos, float width, float dpi)
	{
		ImDrawList* draw = ImGui::GetWindowDrawList();
		ImGui::PushFont(titan_fonts::body);

		const float font_h = ImGui::GetFontSize();
		const float label_gap = std::floor(kSliderLabelGap * dpi + 0.5f);
		const float box_h = std::floor(20.f * dpi + 0.5f);
		const float x = std::floor(pos.x);
		const float y = std::floor(pos.y);
		const float w = std::floor(width);
		const ImVec2 a(x, y + font_h + label_gap);
		const ImVec2 b(x + w, a.y + box_h);

		draw->AddText(ImVec2(x + 1.f, y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), label);
		draw->AddText(ImVec2(x, y), u32(colors::text), label);
		draw_dropdown_frame(draw, a, b, true);

		ImGui::SetCursorScreenPos(ImVec2(a.x + std::floor(4.f * dpi + 0.5f), a.y + std::floor(2.f * dpi + 0.5f)));
		ImGui::PushID(id);
		ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.f, 0.f, 0.f, 0.f));
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.f, 0.f, 0.f, 0.f));
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.f, 0.f));
		ImGui::SetNextItemWidth(w - std::floor(8.f * dpi + 0.5f));
		ImGui::InputText("##in", buf, buf_n);
		ImGui::PopStyleVar();
		ImGui::PopStyleColor(2);
		ImGui::PopID();

		ImGui::PopFont();
		return font_h + label_gap + box_h;
	}

	float row_height(const row_t& r, float dpi)
	{
		switch (r.kind)
		{
		case row_check:
		case row_key:
			return checkbox_h(dpi);
		case row_slider:
		case row_slider_int:
			return slider_h(dpi);
		case row_combo:
			return dropdown_h(dpi);
		case row_color:
		{
			ImGui::PushFont(titan_fonts::body);
			const float f = ImGui::GetFontSize();
			ImGui::PopFont();
			const float sw = std::floor(kColorSwatchH * dpi + 0.5f);
			return f > sw ? f : sw;
		}
		case row_button:
			return button_h(dpi);
		case row_input:
		{
			ImGui::PushFont(titan_fonts::body);
			const float f = ImGui::GetFontSize();
			ImGui::PopFont();
			return f + std::floor(kSliderLabelGap * dpi + 0.5f) + std::floor(20.f * dpi + 0.5f);
		}
		case row_label:
		{
			ImGui::PushFont(titan_fonts::body);
			const float f = ImGui::GetFontSize();
			ImGui::PopFont();
			return f;
		}
		}
		return 0.f;
	}

	struct card_t
	{
		const char* title = "";
		float dpi = 1.f;
		float rows_h = 0.f;
		float gaps_h = 0.f;
		std::vector<row_t> rows;

		card_t(const char* t, float d) : title(t), dpi(d) {}

		void push(row_t r)
		{
			r.h = row_height(r, dpi);
			rows_h += r.h;
			gaps_h += r.gap;
			rows.push_back(r);
		}

		float height() const
		{
			return card_header_h(dpi) + rows_h + gaps_h + kCardBottomPad * dpi;
		}

		void check(const char* id, const char* label, bool* v, float gap)
		{
			row_t r;
			r.kind = row_check;
			r.id = id;
			r.label = label;
			r.p = v;
			r.gap = gap;
			push(r);
		}

		void key(const char* id, const char* label, bool* en, int* vk, int* mode, float gap)
		{
			row_t r;
			r.kind = row_key;
			r.id = id;
			r.label = label;
			r.p = en;
			r.p2 = vk;
			r.p3 = mode;
			r.gap = gap;
			push(r);
		}

		void slider(const char* id, const char* label, float* v, float mn, float mx, float gap)
		{
			row_t r;
			r.kind = row_slider;
			r.id = id;
			r.label = label;
			r.p = v;
			r.vmin = mn;
			r.vmax = mx;
			r.gap = gap;
			push(r);
		}

		void slider_int(const char* id, const char* label, int* v, int mn, int mx, float gap)
		{
			row_t r;
			r.kind = row_slider_int;
			r.id = id;
			r.label = label;
			r.p = v;
			r.vmin = static_cast<float>(mn);
			r.vmax = static_cast<float>(mx);
			r.gap = gap;
			push(r);
		}

		void combo(const char* id, const char* label, int* v, const char* const* items, int count, float gap)
		{
			row_t r;
			r.kind = row_combo;
			r.id = id;
			r.label = label;
			r.p = v;
			r.items = items;
			r.count = count;
			r.gap = gap;
			push(r);
		}

		void color(const char* id, const char* label, float* col, float gap)
		{
			row_t r;
			r.kind = row_color;
			r.id = id;
			r.label = label;
			r.p = col;
			r.gap = gap;
			push(r);
		}

		void button(const char* id, const char* label, bool* pressed, float gap)
		{
			row_t r;
			r.kind = row_button;
			r.id = id;
			r.label = label;
			r.p = pressed;
			r.gap = gap;
			push(r);
		}

		void input(const char* id, const char* label, char* buf, int buf_n, float gap)
		{
			row_t r;
			r.kind = row_input;
			r.id = id;
			r.label = label;
			r.text = buf;
			r.text_n = buf_n;
			r.gap = gap;
			push(r);
		}

		void label_row(const char* label, float gap)
		{
			row_t r;
			r.kind = row_label;
			r.label = label;
			r.gap = gap;
			push(r);
		}
	};

	void draw_row(const row_t& r, const ImVec2& pos, float w, float dpi)
	{
		switch (r.kind)
		{
		case row_check:
			draw_checkbox(r.id, r.label, static_cast<bool*>(r.p), pos, dpi);
			break;
		case row_key:
		{
			if (r.p)
				draw_checkbox(r.id, r.label, static_cast<bool*>(r.p), pos, dpi);
			else
				draw_row_text(r.label, pos, dpi, colors::text);

			int* vk = static_cast<int*>(r.p2);
			int* mode = static_cast<int*>(r.p3);
			ImGuiKey key = keybind::vk_to_imgui_key(*vk);
			const ImGuiKey key_view = key;
			int mode_view = mode ? *mode : 0;
			int mode_val = mode_view;
			int mode_dummy = 0;
			int* mode_ptr = mode ? &mode_val : &mode_dummy;

			draw_keybind(r.id, &key, mode_ptr, pos, w, checkbox_h(dpi), dpi);

			if (key != key_view)
				*vk = keybind::imgui_key_to_vk(key);
			if (mode && *mode_ptr != mode_view)
				*mode = *mode_ptr;
			break;
		}
		case row_slider:
			draw_slider(r.id, r.label, static_cast<float*>(r.p), r.vmin, r.vmax, pos, w, dpi);
			break;
		case row_slider_int:
			draw_slider_int(r.id, r.label, static_cast<int*>(r.p), static_cast<int>(r.vmin), static_cast<int>(r.vmax), pos, w, dpi);
			break;
		case row_combo:
			draw_dropdown(r.id, r.label, static_cast<int*>(r.p), r.items, r.count, pos, w, dpi);
			break;
		case row_color:
			draw_color_row(r.id, r.label, static_cast<float*>(r.p), pos, w, dpi);
			break;
		case row_button:
			if (draw_button(r.id, r.label, pos, ImVec2(w, button_h(dpi)), dpi) && r.p)
				*static_cast<bool*>(r.p) = true;
			break;
		case row_input:
			draw_input_row(r.id, r.label, r.text, r.text_n, pos, w, dpi);
			break;
		case row_label:
			draw_row_text(r.label, pos, dpi, colors::text_muted);
			break;
		}
	}

	float draw_card_auto(card_t& c, float x, float y, float w, float dpi)
	{
		const float h = c.height();
		const ImVec2 a(std::floor(x), std::floor(y));
		const ImVec2 b(a.x + std::floor(w), a.y + h);
		float cy = draw_card(a, b, c.title, dpi);
		const float cx = a.x + kCardTitlePadX * dpi;
		const float cw = std::floor(w) - kCardTitlePadX * dpi * 2.f;
		ImDrawList* draw = ImGui::GetWindowDrawList();
		const ImU32 row_line = u32(colors::card_border);
		const float sepH = std::floor(kCheckRowGap * dpi * 0.5f);

		const int count = (int)c.rows.size();
		for (int i = 0; i < count; ++i)
		{
			const row_t& r = c.rows[i];
			draw_row(r, ImVec2(cx, cy), cw, dpi);
			cy += r.h + r.gap;
			if (i + 1 < count)
			{
				const float ly = std::floor(cy - r.gap * 0.5f);
				draw->AddRectFilled(ImVec2(cx, ly), ImVec2(cx + cw, ly + sepH), row_line);
			}
		}
		return a.y + h;
	}

	static const char* kModeItems[] = { "Mouse", "Camera" };
	static const char* kAimPartItems[] = { "Any", "Head", "Torso", "Left Arm", "Right Arm", "Left Leg", "Right Leg" };
	static const char* kSilentPartItems[] = { "Surface", "Nearest", "Head", "Root", "Left Arm", "Right Arm", "Left Leg", "Right Leg" };
	static const char* kSmoothItems[] = {
		"None", "Linear", "In Quad", "Out Quad", "In/Out Quad",
		"In Cubic", "Out Cubic", "In/Out Cubic",
		"In Sine", "Out Sine", "In/Out Sine"
	};
	static const char* kHitsoundItems[] = {
		"Among Us", "Skeet", "Beep", "Bonk", "Bubble",
		"COD", "CSGO", "Fairy", "Fatality", "Osu", "Neverlose"
	};
	static const char* kDetectItems[] = { "Health", "Click", "Ammo" };
	static const char* kBoxItems[] = { "2D", "Corner" };
	static const char* kChamsItems[] = { "Highlight", "Cube", "Mesh", "Native" };
	static const char* kNativeModeItems[] = {
		"Flat", "Lit", "Clay", "Glass", "Crystal", "Ice", "Prism", "Heat", "Core"
	};
	static const char* kNameItems[] = { "Display", "Username" };
	static const char* kDistItems[] = { "Studs", "Meters" };
	static const char* kEspFontItems[] = { "Tahoma", "SP7", "Arial" };
	static const char* kTpItems[] = { "Instant", "Smooth", "Launch" };
	static const char* kRecoilItems[] = { "Camera", "Mouse", "Both" };
	static const char* kBallItems[] = { "Reactive", "Predictive", "Hybrid" };
	static const char* kOrbitItems[] = { "Self", "Target" };
	static const char* kMoveItems[] = { "Velocity", "WalkSpeed" };
	static const char* kFlyItems[] = { "CFrame", "Velocity" };
	static const char* kArmMaterialItems[] = { "Default", "Plastic", "Smooth", "Neon", "Wood", "Metal", "Glass" };
	static const char* kSepItems[] = { "None", "Dot", "Bar", "Dash" };

	float draw_panel_aimbot(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("Core", dpi);
			c.key("ab_key", "Enabled", &settings::aimbot::enabled, &settings::aimbot::keybind, &settings::aimbot::activation_mode, rg);
			c.combo("ab_mode", "Mode", &settings::aimbot::mode, kModeItems, 2, sg);
			c.combo("ab_part", "Target part", &settings::aimbot::target_part, kAimPartItems, 7, sg);
			c.check("ab_air", "Air part", &settings::aimbot::air_part_enabled, rg);
			c.combo("ab_airpart", "Air target", &settings::aimbot::air_part, kAimPartItems, 7, sg);
			c.check("ab_sticky", "Sticky aim", &settings::aimbot::sticky_aim, rg);
			c.check("ab_team", "Team check", &settings::aimbot::teamcheck, rg);
			c.check("ab_knock", "Knock check", &settings::aimbot::knock_check, rg);
			c.check("ab_hp", "Health check", &settings::aimbot::health_check_enabled, rg);
			c.slider("ab_minhp", "Min health", &settings::aimbot::min_health, 0.f, 100.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Field of view", dpi);
			c.check("ab_usefov", "Use FOV", &settings::aimbot::use_fov, rg);
			c.check("ab_drawfov", "Draw FOV", &settings::aimbot::draw_fov, rg);
			c.color("ab_fovcol", "Circle colour", settings::aimbot::fov_circle_colour, rg);
			c.color("ab_fovout", "Outline colour", settings::aimbot::fov_outline_colour, rg);
			c.slider("ab_fov", "FOV", &settings::aimbot::fov, 0.f, 1000.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Smoothing", dpi);
			c.check("ab_smooth", "Smoothing", &settings::aimbot::smoothing, rg);
			c.slider("ab_smx", "Smoothing X", &settings::aimbot::smoothingx, 1.f, 10.f, sg);
			c.slider("ab_smy", "Smoothing Y", &settings::aimbot::smoothingy, 1.f, 10.f, sg);
			c.combo("ab_style", "Style", &settings::aimbot::smoothing_style, kSmoothItems, 11, sg);
			c.check("ab_off", "Offset", &settings::aimbot::offset_enabled, rg);
			c.slider("ab_offx", "Offset X", &settings::aimbot::offset_x, -100.f, 100.f, sg);
			c.slider("ab_offy", "Offset Y", &settings::aimbot::offset_y, -100.f, 100.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Prediction", dpi);
			c.check("ab_pred", "Prediction", &settings::aimbot::enable_prediction, rg);
			c.slider("ab_predx", "Prediction X", &settings::aimbot::prediction_x, 0.f, 100.f, sg);
			c.slider("ab_predy", "Prediction Y", &settings::aimbot::prediction_y, 0.f, 100.f, sg);
			c.check("ab_airpred", "Air prediction", &settings::aimbot::air_prediction_enabled, rg);
			c.slider("ab_airpx", "Air prediction X", &settings::aimbot::air_prediction_x, 0.f, 100.f, sg);
			c.slider("ab_airpy", "Air prediction Y", &settings::aimbot::air_prediction_y, 0.f, 100.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_silent(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		bool ignore_friendly = (settings::silentaim::priorities & 1) != 0;
		bool prioritize_hostile = (settings::silentaim::priorities & 2) != 0;

		{
			card_t c("Core", dpi);
			c.key("sa_key", "Enabled", &settings::silentaim::enabled, &settings::silentaim::keybind, &settings::silentaim::activation_mode, rg);
			c.combo("sa_part", "Target part", &settings::silentaim::target_part, kSilentPartItems, 8, sg);
			c.slider("sa_head", "Head offset", &settings::silentaim::head_offset, -50.f, 50.f, sg);
			c.check("sa_sticky", "Sticky aim", &settings::silentaim::sticky_aim, rg);
			c.check("sa_useab", "Use aimbot target", &settings::silentaim::use_aimbot_target, rg);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Field of view", dpi);
			c.check("sa_usefov", "Use FOV", &settings::silentaim::use_fov, rg);
			c.check("sa_drawfov", "Draw FOV", &settings::silentaim::draw_fov, rg);
			c.check("sa_attach", "Attach to target", &settings::silentaim::attach_fov_to_target, rg);
			c.color("sa_fovcol", "Circle colour", settings::silentaim::fov_circle_colour, rg);
			c.color("sa_fovout", "Outline colour", settings::silentaim::fov_outline_colour, rg);
			c.slider("sa_fov", "FOV", &settings::silentaim::fov, 0.f, 1000.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Target visuals", dpi);
			c.check("sa_dot", "Target dot", &settings::silentaim::draw_target_dot, rg);
			c.color("sa_dotcol", "Dot colour", settings::silentaim::target_dot_color, rg);
			c.slider("sa_dotsz", "Dot size", &settings::silentaim::target_dot_size, 1.f, 10.f, sg);
			c.check("sa_line", "Snap line", &settings::silentaim::draw_snap_line, rg);
			c.color("sa_linecol", "Line colour", settings::silentaim::snap_line_color, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Filters", dpi);
			c.check("sa_team", "Team check", &settings::silentaim::teamcheck, rg);
			c.check("sa_gun", "Gun check", &settings::silentaim::guncheck, rg);
			c.check("sa_knock", "Knock check", &settings::silentaim::knock_check, rg);
			c.check("sa_npc", "Target NPCs", &settings::silentaim::target_npcs, rg);
			c.check("sa_npcteam", "Ignore team on NPCs", &settings::silentaim::ignore_team_on_npcs, rg);
			c.check("sa_hp", "Health check", &settings::silentaim::health_check_enabled, rg);
			c.slider("sa_minhp", "Min health", &settings::silentaim::min_health, 0.f, 100.f, sg);
			c.check("sa_ignfr", "Ignore friendly", &ignore_friendly, rg);
			c.check("sa_prio", "Prioritise hostile", &prioritize_hostile, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Raycast", dpi);
			c.check("sa_ray", "Raycast silent", &settings::silentaim::raycast_enabled, rg);
			c.check("sa_wall", "Wallbang", &settings::silentaim::raycast_wallbang, rg);
			c.slider("sa_wallstr", "Wallbang strength", &settings::silentaim::raycast_wallbang_strength, 1.f, 10.f, sg);
			c.slider_int("sa_hitchance", "Hit chance", &settings::silentaim::raycast_hitchance, 0, 100, sg);
			c.slider_int("sa_hold", "Target hold (ms)", &settings::silentaim::raycast_target_hold_ms, 0, 2000, sg);
			c.check("sa_spread", "No spread", &settings::silentaim::raycast_no_spread, rg);
			c.check("sa_center", "Force center", &settings::silentaim::raycast_force_center, rg);
			c.check("sa_status", "Show status", &settings::silentaim::raycast_show_status, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Prediction", dpi);
			c.check("sa_pred", "Prediction", &settings::silentaim::enable_prediction, rg);
			c.slider("sa_predx", "Prediction X", &settings::silentaim::prediction_x, 0.f, 100.f, sg);
			c.slider("sa_predy", "Prediction Y", &settings::silentaim::prediction_y, 0.f, 100.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const int priorities = (ignore_friendly ? 1 : 0) | (prioritize_hostile ? 2 : 0);
		if (priorities != settings::silentaim::priorities)
			settings::silentaim::priorities = priorities;

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_triggerbot(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("Trigger", dpi);
			c.key("tb_key", "Enabled", &settings::triggerbot::enabled, &settings::triggerbot::keybind, &settings::triggerbot::activation_mode, rg);
			c.check("tb_silent", "Silent", &settings::triggerbot::silent, rg);
			c.check("tb_abonly", "Aimbot target only", &settings::triggerbot::aimbot_target_only, rg);
			c.check("tb_usefov", "Use FOV", &settings::triggerbot::use_fov, rg);
			c.slider("tb_fov", "FOV", &settings::triggerbot::fov, 0.f, 1000.f, sg);
			c.slider_int("tb_mind", "Min delay (ms)", &settings::triggerbot::min_delay_ms, 0, 500, sg);
			c.slider_int("tb_maxd", "Max delay (ms)", &settings::triggerbot::max_delay_ms, 0, 500, sg);
			c.check("tb_team", "Team check", &settings::triggerbot::teamcheck, rg);
			c.check("tb_knock", "Knock check", &settings::triggerbot::knock_check, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Humanization", dpi);
			c.check("tb_human", "Enabled", &settings::humanization::enabled, rg);
			c.slider_int("tb_jitter", "Jitter %", &settings::humanization::jitter_percent, 0, 50, sg);
			c.check("tb_cadence", "Randomize cadence", &settings::humanization::randomize_cadence, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Recoil", dpi);
			c.check("tb_norecoil", "No recoil", &settings::norecoil::enabled, rg);
			c.slider("tb_strength", "Strength", &settings::norecoil::strength, 0.f, 100.f, sg);
			c.combo("tb_rmode", "Mode", &settings::norecoil::mode, kRecoilItems, 3, sg);
			c.check("tb_firing", "Only while firing", &settings::norecoil::only_while_firing, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_rage(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("Effects", dpi);
			c.check("rg_hitsound", "Hitsounds", &settings::rage::hitsounds, rg);
			c.combo("rg_stype", "Sound", &settings::rage::hitsound_type, kHitsoundItems, 11, sg);
			c.combo("rg_method", "Detection", &settings::rage::hitsound_method, kDetectItems, 3, sg);
			c.check("rg_rapid", "Rapid fire", &settings::rage::rapidfire, rg);
			c.check("rg_noclip", "Noclip", &settings::rage::noclip, rg);
			c.check("rg_hitlogs", "Hit logs", &settings::rage::hitlogs::enabled, rg);
			c.color("rg_hitlogscol", "Log colour", settings::rage::hitlogs::color, rg);
			c.check("rg_plist", "Player list", &settings::rage::playerlist::enabled, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Hitbox", dpi);
			c.check("rg_hip", "Hip height", &settings::rage::hipheight::enabled, rg);
			c.slider("rg_hiph", "Height", &settings::rage::hipheight::height, 1.f, 10.f, sg);
			c.check("rg_exp", "Hitbox expander", &settings::rage::hitbox_expander::enabled, rg);
			c.slider("rg_expx", "Size X", &settings::rage::hitbox_expander::size_x, 1.f, 10.f, sg);
			c.slider("rg_expy", "Size Y", &settings::rage::hitbox_expander::size_y, 1.f, 10.f, sg);
			c.slider("rg_expz", "Size Z", &settings::rage::hitbox_expander::size_z, 1.f, 10.f, sg);
			c.check("rg_expknock", "Expander knock check", &settings::rage::hitbox_expander::knock_check, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Tracers", dpi);
			c.check("rg_tracers", "Hit tracers", &settings::rage::hit_tracers, rg);
			c.color("rg_tracercol", "Colour", settings::rage::hit_tracers_color, rg);
			c.slider("rg_tracerdur", "Duration", &settings::rage::hit_tracers_duration, 0.1f, 5.f, sg);
			c.combo("rg_tracermode", "Detection", &settings::visuals::hit_tracers_method, kDetectItems, 3, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Spin", dpi);
			c.key("rg_spin", "Spin 360", &settings::rage::spin360::enabled, &settings::rage::spin360::keybind, &settings::rage::spin360::activation_mode, rg);
			c.slider("rg_spinspeed", "Speed", &settings::rage::spin360::speed, 0.f, 100.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_players(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("Players", dpi);
			c.check("vp_en", "Enemies", &settings::visuals::enable_enemies, rg);
			c.check("vp_team", "Team check", &settings::visuals::teamcheck, rg);
			c.check("vp_knock", "Knock check", &settings::visuals::knock_check, rg);
			c.check("vp_ignorewl", "Ignore whitelisted", &settings::visuals::ignore_whitelisted, rg);
			c.check("vp_maxdist", "Max distance", &settings::visuals::max_distance_enabled, rg);
			c.slider("vp_maxdistv", "Distance limit", &settings::visuals::max_distance, 0.f, 2000.f, sg);
			c.combo("vp_font", "Font", &settings::visuals::esp_font, kEspFontItems, 3, sg);
			c.slider("vp_fadein", "Fade in", &settings::visuals::fade_in_speed, 0.f, 20.f, sg);
			c.slider("vp_fadeout", "Fade out", &settings::visuals::fade_out_speed, 0.f, 20.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Box", dpi);
			c.check("vp_box", "Box", &settings::visuals::box, rg);
			c.combo("vp_boxtype", "Type", &settings::visuals::box_type, kBoxItems, 2, sg);
			c.color("vp_boxcol", "Colour", settings::visuals::box_color, rg);
			c.check("vp_boxfill", "Fill", &settings::visuals::box_fill, rg);
			c.color("vp_boxfillcol", "Fill colour", settings::visuals::box_fill_color, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Name", dpi);
			c.check("vp_name", "Name", &settings::visuals::name, rg);
			c.combo("vp_nametype", "Display", &settings::visuals::name_display_type, kNameItems, 2, sg);
			c.color("vp_namecol", "Colour", settings::visuals::name_color, rg);
			c.check("vp_blend", "Blend", &settings::visuals::blend, rg);
			c.color("vp_blend0", "Blend start", settings::visuals::name_color_blend_start, rg);
			c.color("vp_blend1", "Blend end", settings::visuals::name_color_blend_end, rg);
			c.check("vp_avatar", "Avatar", &settings::visuals::avatar, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Bars", dpi);
			c.check("vp_hp", "Health bar", &settings::visuals::healthbar, rg);
			c.color("vp_hpcol", "Health colour", settings::visuals::healthbar_color, rg);
			c.check("vp_hpbased", "Health based", &settings::visuals::health_based_healthbar, rg);
			c.check("vp_hppct", "Health percent", &settings::visuals::health_percent, rg);
			c.color("vp_hppctcol", "Percent colour", settings::visuals::health_percent_color, rg);
			c.check("vp_armor", "Armor bar", &settings::visuals::armorbar, rg);
			c.color("vp_armorcol", "Armor colour", settings::visuals::armorbar_color, rg);
			c.check("vp_dist", "Distance", &settings::visuals::distance, rg);
			c.combo("vp_disttype", "Units", &settings::visuals::distance_measurement, kDistItems, 2, sg);
			c.color("vp_distcol", "Distance colour", settings::visuals::distance_color, rg);
			c.check("vp_tool", "Tool", &settings::visuals::tool, rg);
			c.color("vp_toolcol", "Tool colour", settings::visuals::tool_color, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Chams", dpi);
			c.check("vp_chams", "Chams", &settings::visuals::chams, rg);
			c.combo("vp_chamstype", "Type", &settings::visuals::chams_type, kChamsItems, 4, sg);
			c.check("vp_chamsfill", "Fill", &settings::visuals::chams_fill_enabled, rg);
			c.color("vp_chamsfillcol", "Fill colour", settings::visuals::chams_fill_color, rg);
			c.check("vp_chamsout", "Outline", &settings::visuals::chams_outline_enabled, rg);
			c.color("vp_chamsoutcol", "Outline colour", settings::visuals::chams_outline_color, 0.f);
			if (settings::visuals::chams_type == 3)
			{
				c.combo("vp_natmode", "Shader", &settings::visuals::native_mode, kNativeModeItems, 9, sg);
				c.check("vp_natglow", "Glow", &settings::visuals::native_glow, rg);
				c.color("vp_natglowcol", "Glow colour", settings::visuals::native_glow_color, rg);
				c.slider("vp_natglowstr", "Glow power", &settings::visuals::native_glow_strength, 0.f, 3.f, sg);
				c.slider("vp_natalpha", "Opacity", &settings::visuals::native_alpha, 0.1f, 1.f, sg);
				c.check("vp_natxray", "Through walls", &settings::visuals::native_xray, rg);
				c.check("vp_natnpc", "Include NPCs", &settings::visuals::native_npcs, 0.f);
			}
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Extras", dpi);
			c.check("vp_skeleton", "Skeleton", &settings::visuals::skeleton, rg);
			c.color("vp_skelcol", "Skeleton colour", settings::visuals::skeleton_color, rg);
			c.check("vp_hitbox", "View hitbox", &settings::visuals::view_hitbox, rg);
			c.color("vp_hitboxcol", "Hitbox colour", settings::visuals::view_hitbox_color, rg);
			c.check("vp_flags", "Flags", &settings::visuals::flags, rg);
			c.color("vp_flagscol", "Flags colour", settings::visuals::flags_state_colour, rg);
			c.check("vp_warn", "Target warning", &settings::visuals::target_warning_icon, rg);
			c.check("vp_wallcheck", "Debug wallcheck", &settings::visuals::debug_wallcheck, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_client(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("Client", dpi);
			c.check("cl_en", "Local player", &settings::visuals::enable_client, rg);
			c.check("cl_box", "Box", &settings::visuals::client_box, rg);
			c.color("cl_boxcol", "Box colour", settings::visuals::client_box_color, rg);
			c.check("cl_boxfill", "Box fill", &settings::visuals::client_box_fill, rg);
			c.color("cl_boxfillcol", "Fill colour", settings::visuals::client_box_fill_color, rg);
			c.check("cl_name", "Name", &settings::visuals::client_name, rg);
			c.color("cl_namecol", "Name colour", settings::visuals::client_name_color, rg);
			c.check("cl_avatar", "Avatar", &settings::visuals::client_avatar, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Client bars", dpi);
			c.check("cl_hp", "Health bar", &settings::visuals::client_healthbar, rg);
			c.color("cl_hpcol", "Health colour", settings::visuals::client_healthbar_color, rg);
			c.check("cl_hppct", "Health percent", &settings::visuals::client_health_percent, rg);
			c.color("cl_hppctcol", "Percent colour", settings::visuals::client_health_percent_color, rg);
			c.check("cl_armor", "Armor bar", &settings::visuals::client_armorbar, rg);
			c.color("cl_armorcol", "Armor colour", settings::visuals::client_armorbar_color, rg);
			c.check("cl_dist", "Distance", &settings::visuals::client_distance, rg);
			c.color("cl_distcol", "Distance colour", settings::visuals::client_distance_color, rg);
			c.check("cl_tool", "Tool", &settings::visuals::client_tool, rg);
			c.color("cl_toolcol", "Tool colour", settings::visuals::client_tool_color, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Client extras", dpi);
			c.check("cl_chams", "Chams", &settings::visuals::client_chams, rg);
			c.color("cl_chamsfill", "Chams fill", settings::visuals::client_chams_fill_color, rg);
			c.color("cl_chamsout", "Chams outline", settings::visuals::client_chams_outline_color, rg);
			c.check("cl_flags", "Flags", &settings::visuals::client_flags, rg);
			c.color("cl_flagscol", "Flags colour", settings::visuals::client_flags_state_colour, rg);
			c.check("cl_headless", "Headless", &settings::visuals::client_headless, rg);
			c.check("cl_korblox", "Korblox", &settings::visuals::client_korblox, rg);
			c.check("cl_rotate", "Preview auto rotate", &settings::visuals::esp_preview_auto_rotate, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_world(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("World ESP", dpi);
			c.check("vw_item", "Items", &settings::visuals::item_esp, rg);
			c.color("vw_itemcol", "Item colour", settings::visuals::item_esp_color, rg);
			c.slider("vw_itemdist", "Item distance", &settings::visuals::item_esp_max_distance, 0.f, 2000.f, sg);
			c.check("vw_npc", "NPCs", &settings::visuals::npc_esp, rg);
			c.color("vw_npccol", "NPC colour", settings::visuals::npc_esp_color, rg);
			c.slider("vw_npcdist", "NPC distance", &settings::visuals::npc_esp_max_distance, 0.f, 2000.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Offscreen", dpi);
			c.check("vw_arrows", "Arrows", &settings::visuals::offscreen_arrows, rg);
			c.color("vw_arrowscol", "Colour", settings::visuals::offscreen_arrows_color, rg);
			c.slider("vw_arrowsdist", "Distance", &settings::visuals::offscreen_arrows_distance, 0.f, 500.f, sg);
			c.slider("vw_arrowssize", "Size", &settings::visuals::offscreen_arrows_size, 5.f, 60.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		static char s_container_path[128] = "";
		static bool s_container_path_init = false;
		if (!s_container_path_init)
		{
			std::snprintf(s_container_path, sizeof(s_container_path), "%s", settings::custom_entities::current_input.c_str());
			s_container_path_init = true;
		}
		int refresh_ms = static_cast<int>(std::lround(settings::custom_entities::refresh_rate * 1000.f));
		if (refresh_ms < 1) refresh_ms = 1;
		if (refresh_ms > 50) refresh_ms = 50;
		bool ce_add = false;
		bool ce_remove = false;
		bool ce_refresh = false;
		{
			card_t c("Custom entities", dpi);
			c.check("vw_ce_show", "Show", &settings::custom_entities::show_custom_entities, rg);
			c.check("vw_ce_auto", "Auto refresh", &settings::custom_entities::auto_refresh, rg);
			c.slider_int("vw_ce_rate", "Refresh (ms)", &refresh_ms, 1, 50, sg);
			c.input("vw_ce_path", "Container path", s_container_path, (int)sizeof(s_container_path), sg);
			c.button("vw_ce_add", "Add container", &ce_add, rg);
			c.button("vw_ce_remove", "Remove container", &ce_remove, rg);
			c.button("vw_ce_refresh", "Refresh all", &ce_refresh, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}
		settings::custom_entities::refresh_rate = static_cast<float>(refresh_ms) / 1000.f;
		settings::custom_entities::current_input = s_container_path;
		if (ce_add && s_container_path[0] != '\0')
			custom_entities::add_container(s_container_path);
		if (ce_remove && s_container_path[0] != '\0')
			custom_entities::remove_container(s_container_path);
		if (ce_refresh)
			custom_entities::refresh_all_containers();

		{
			card_t c("Radar", dpi);
			c.check("vw_radar", "Radar", &settings::visuals::radar_enabled, rg);
			c.slider("vw_radarsize", "Size", &settings::visuals::radar_size, 0.f, 600.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Lighting", dpi);
			c.check("vw_fog", "Fog", &settings::lighting::fog::enabled, rg);
			c.slider("vw_fogstart", "Fog start", &settings::lighting::fog::fog_start, 0.f, 1000.f, sg);
			c.slider("vw_fogend", "Fog end", &settings::lighting::fog::fog_end, 0.f, 2000.f, sg);
			c.slider("vw_fogr", "Fog red", &settings::lighting::fog::fog_r, 0.f, 1.f, sg);
			c.slider("vw_fogg", "Fog green", &settings::lighting::fog::fog_g, 0.f, 1.f, sg);
			c.slider("vw_fogb", "Fog blue", &settings::lighting::fog::fog_b, 0.f, 1.f, sg);
			c.check("vw_shadows", "Disable shadows", &settings::lighting::shadows::disable, rg);
			c.check("vw_clock", "Clock time", &settings::lighting::clocktime::enabled, rg);
			c.slider("vw_clockv", "Hour", &settings::lighting::clocktime::clock_time, 0.f, 24.f, sg);
			c.check("vw_exposure", "Exposure", &settings::lighting::exposure::enabled, rg);
			c.slider("vw_exposurev", "Exposure value", &settings::lighting::exposure::exposure, -4.f, 4.f, sg);
			c.check("vw_wbright", "Brightness", &settings::lighting::world::brightness_enabled, rg);
			c.slider("vw_wbrightv", "Brightness value", &settings::lighting::world::brightness_value, 0.f, 10.f, sg);
			c.check("vw_wamb", "Ambient colour", &settings::lighting::world::ambient_enabled, rg);
			c.slider("vw_wambr", "Ambient red", &settings::lighting::world::ambient_r, 0.f, 1.f, sg);
			c.slider("vw_wambg", "Ambient green", &settings::lighting::world::ambient_g, 0.f, 1.f, sg);
			c.slider("vw_wambb", "Ambient blue", &settings::lighting::world::ambient_b, 0.f, 1.f, sg);
			c.check("vw_wout", "Outdoor ambient", &settings::lighting::world::outdoor_ambient_enabled, rg);
			c.slider("vw_woutr", "Outdoor red", &settings::lighting::world::outdoor_ambient_r, 0.f, 1.f, sg);
			c.slider("vw_woutg", "Outdoor green", &settings::lighting::world::outdoor_ambient_g, 0.f, 1.f, sg);
			c.slider("vw_woutb", "Outdoor blue", &settings::lighting::world::outdoor_ambient_b, 0.f, 1.f, sg);
			c.check("vw_wctop", "Color shift top", &settings::lighting::world::colorshift_top_enabled, rg);
			c.slider("vw_wctopr", "Top red", &settings::lighting::world::colorshift_top_r, 0.f, 1.f, sg);
			c.slider("vw_wctopg", "Top green", &settings::lighting::world::colorshift_top_g, 0.f, 1.f, sg);
			c.slider("vw_wctopb", "Top blue", &settings::lighting::world::colorshift_top_b, 0.f, 1.f, sg);
			c.check("vw_wcbot", "Color shift bottom", &settings::lighting::world::colorshift_bottom_enabled, rg);
			c.slider("vw_wcbotr", "Bottom red", &settings::lighting::world::colorshift_bottom_r, 0.f, 1.f, sg);
			c.slider("vw_wcbotg", "Bottom green", &settings::lighting::world::colorshift_bottom_g, 0.f, 1.f, sg);
			c.slider("vw_wcbotb", "Bottom blue", &settings::lighting::world::colorshift_bottom_b, 0.f, 1.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Sky", dpi);
			c.check("vw_wsky", "Skybox", &settings::lighting::world::sky_enabled, rg);
			const char* const* skies = lighting::world::skybox_preset_names();
			const int sky_count = lighting::world::skybox_preset_count();
			if (sky_count > 0)
				c.combo("vw_wskypreset", "Preset", &settings::lighting::world::skybox_preset, skies, sky_count, sg);
			c.check("vw_wstars", "Stars", &settings::lighting::world::stars_enabled, rg);
			c.slider_int("vw_wstarcount", "Star count", &settings::lighting::world::star_count, 0, 20000, sg);
			c.check("vw_wsun", "Sun texture", &settings::lighting::world::sun_texture_enabled, rg);
			c.check("vw_wmoon", "Moon texture", &settings::lighting::world::moon_texture_enabled, rg);
			c.slider("vw_wreapply", "Reapply (s)", &settings::lighting::world::reapply_interval, 0.1f, 10.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_movement(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("Speed", dpi);
			c.key("mv_sh", "Speed hack", &settings::movement::speedhack::enabled, &settings::movement::speedhack::keybind, &settings::movement::speedhack::activation_mode, rg);
			c.combo("mv_shmode", "Mode", &settings::movement::speedhack::mode, kMoveItems, 2, sg);
			c.slider("mv_shspeed", "Speed", &settings::movement::speedhack::speed, 0.f, 100.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Jump", dpi);
			c.key("mv_jump", "Jump hack", &settings::movement::jumphack::enabled, &settings::movement::jumphack::keybind, &settings::movement::jumphack::activation_mode, rg);
			c.slider("mv_jumpv", "Power", &settings::movement::jumphack::value, 0.f, 100.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Fly", dpi);
			c.key("mv_fly", "Fly hack", &settings::movement::flyhack::enabled, &settings::movement::flyhack::keybind, &settings::movement::flyhack::activation_mode, rg);
			c.combo("mv_flymode", "Mode", &settings::movement::flyhack::mode, kFlyItems, 2, sg);
			c.slider("mv_flyspeed", "Speed", &settings::movement::flyhack::speed, 0.f, 100.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("World", dpi);
			c.check("mv_tick", "Tick rate", &settings::movement::tickrate::enabled, rg);
			c.slider("mv_tickv", "Tick value", &settings::movement::tickrate::value, 30.f, 1000.f, sg);
			c.check("mv_grav", "Gravity", &settings::movement::gravity::enabled, rg);
			c.slider("mv_gravv", "Gravity value", &settings::movement::gravity::value, 0.f, 500.f, sg);
			c.check("mv_anti", "Anti fling", &settings::antifling::enabled, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Freecam", dpi);
			c.key("mv_free", "Freecam", &settings::movement::freecam::enabled, &settings::movement::freecam::keybind, &settings::movement::freecam::activation_mode, rg);
			c.slider("mv_freespd", "Speed", &settings::movement::freecam::speed, 0.f, 200.f, sg);
			c.slider("mv_freesprint", "Sprint speed", &settings::movement::freecam::sprint_speed, 0.f, 400.f, sg);
			c.check("mv_freerev", "Revert on disable", &settings::movement::freecam::revert_on_disable, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Orbit", dpi);
			c.check("mv_orbit", "Orbit", &settings::movement::orbit::enabled, rg);
			c.combo("mv_orbittype", "Around", &settings::movement::orbit::orbit_type, kOrbitItems, 2, sg);
			c.slider("mv_orbitspeed", "Speed", &settings::movement::orbit::speed, 0.f, 180.f, sg);
			c.slider("mv_orbitradius", "Radius", &settings::movement::orbit::radius, 0.f, 50.f, sg);
			c.slider("mv_orbitheight", "Height", &settings::movement::orbit::height_offset, 0.f, 50.f, sg);
			c.check("mv_orbitspectate", "Spectate target", &settings::movement::orbit::spectate_target, rg);
			c.check("mv_orbitrand", "Randomize", &settings::movement::orbit::randomize, rg);
			c.slider("mv_orbitrx", "Random X", &settings::movement::orbit::randomize_x, 0.f, 50.f, sg);
			c.slider("mv_orbitry", "Random Y", &settings::movement::orbit::randomize_y, 0.f, 50.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Character", dpi);
			c.check("mv_arm", "Arm modifier", &settings::arm_modifier::enabled, rg);
			c.combo("mv_armmat", "Material", &settings::arm_modifier::material, kArmMaterialItems, 7, sg);
			c.slider("mv_armr", "Red", &settings::arm_modifier::color[0], 0.f, 1.f, sg);
			c.slider("mv_armg", "Green", &settings::arm_modifier::color[1], 0.f, 1.f, sg);
			c.slider("mv_armb", "Blue", &settings::arm_modifier::color[2], 0.f, 1.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_teleport(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("Teleport", dpi);
			c.combo("tp_mode", "Mode", &settings::teleport::mode, kTpItems, 3, sg);
			c.slider("tp_speed", "Speed", &settings::teleport::speed, 0.f, 500.f, sg);
			c.check("tp_anti", "Anti fling", &settings::teleport::anti_fling, rg);
			c.check("tp_verify", "Verify position", &settings::teleport::verify_position, rg);
			c.slider("tp_threshold", "Verify threshold", &settings::teleport::verify_threshold, 0.f, 50.f, sg);
			c.check("tp_smooth", "Smooth player list", &settings::teleport::smooth_playerlist_tp, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Click teleport", dpi);
			c.key("tp_click", "Click to teleport", &settings::teleport::click_teleport, &settings::teleport::click_teleport_keybind, &settings::teleport::click_teleport_activation_mode, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_exploits(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;
		static int s_ability_mode = 1;

		{
			card_t c("Client", dpi);
			c.check("ex_afk", "Anti AFK", &settings::exploits::antiafk::enabled, rg);
			c.check("ex_fps", "Display FPS", &settings::exploits::displayfps::enabled, rg);
			c.key("ex_freeze", "Freeze player", &settings::exploits::freezeplayer::enabled, &settings::exploits::freezeplayer::keybind, &settings::exploits::freezeplayer::activation_mode, rg);
			c.check("ex_fpscap", "FPS cap", &settings::client::fpscaps::enabled, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Blade Ball", dpi);
			c.check("bb_parry", "Auto parry", &settings::bladeball::autoparry, rg);
			c.combo("bb_mode", "Parry mode", &settings::bladeball::parry_mode, kBallItems, 3, sg);
			c.slider("bb_lead", "Lead (ms)", &settings::bladeball::parry_lead_ms, 0.f, 200.f, sg);
			c.slider("bb_dist", "Parry distance", &settings::bladeball::parry_distance, 0.f, 100.f, sg);
			c.slider("bb_panic", "Panic distance", &settings::bladeball::panic_distance, 0.f, 100.f, sg);
			c.check("bb_predict", "Predictive parry", &settings::bladeball::predictive_parry, rg);
			c.check("bb_curve", "Anti curve", &settings::bladeball::anti_curve, rg);
			c.slider("bb_curvedeg", "Curve limit (deg)", &settings::bladeball::anti_curve_deg, 0.f, 90.f, sg);
			c.check("bb_clash", "Clash mode", &settings::bladeball::clash_mode, rg);
			c.check("bb_test", "Test mode", &settings::bladeball::test_mode, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Blade Ball extras", dpi);
			c.check("bb_telemetry", "Ball telemetry", &settings::bladeball::ball_telemetry, rg);
			c.color("bb_telemetrycol", "Telemetry colour", settings::bladeball::ball_telemetry_color, rg);
			c.check("bb_evade", "Emergency evade", &settings::bladeball::emergency_evade, rg);
			c.slider("bb_evadedist", "Evade distance", &settings::bladeball::emergency_evade_distance, 0.f, 100.f, sg);
			c.check("bb_ability", "Auto ability", &settings::bladeball::auto_ability, rg);
			c.key("bb_abilitykey", "Ability key", nullptr, &settings::bladeball::auto_ability_key, &s_ability_mode, rg);
			c.check("bb_ping", "Ping compensation", &settings::bladeball::ping_compensation, rg);
			c.slider("bb_pingest", "Ping estimate (ms)", &settings::bladeball::ping_estimate, 0.f, 400.f, sg);
			c.check("bb_lines", "ESP lines", &settings::bladeball::esp_lines, rg);
			c.color("bb_linescol", "Line colour", settings::bladeball::esp_lines_color, rg);
			c.check("bb_drawdist", "Draw parry distance", &settings::bladeball::draw_parry_dist, rg);
			c.color("bb_drawdistcol", "Distance colour", settings::bladeball::parry_dist_color, rg);
			c.check("bb_debug", "Debug output", &settings::bladeball::debug_output, rg);
			c.check("bb_focus", "Focus menu in game", &settings::bladeball::focus_menu_in_game, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_experimental_chams(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		static const char* kExpChamsStyles[] = {
			"Flat", "Lit", "Clay", "Glass", "Crystal", "Ice", "Prism", "Heat", "Core"
		};

		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("Chams style", dpi);
			c.check("ex_on", "Enable chams styles", &settings::experimental::chams_enabled, rg);
			c.combo("ex_style", "Style", &settings::experimental::chams_style, kExpChamsStyles, 9, sg);
			c.slider("ex_alpha", "Alpha", &settings::experimental::chams_alpha, 0.f, 1.f, sg);
			c.check("ex_pulse", "Pulse", &settings::experimental::chams_pulse, rg);
			c.slider("ex_pspd", "Pulse speed", &settings::experimental::pulse_speed, 0.1f, 6.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Glow", dpi);
			c.slider("ex_glow", "Strength", &settings::experimental::glow_strength, 0.f, 1.f, sg);
			c.color("ex_glowcol", "Glow color", settings::experimental::glow_color, sg);
			c.slider("ex_gw", "Width", &settings::experimental::glow_width, 1.f, 10.f, sg);
			c.slider_int("ex_gl", "Layers", &settings::experimental::glow_layers, 1, 6, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Edges", dpi);
			c.check("ex_edge", "Edge ring", &settings::experimental::edge_enabled, rg);
			c.color("ex_edgecol", "Edge color", settings::experimental::edge_color, sg);
			c.slider("ex_et", "Thickness", &settings::experimental::edge_thickness, 1.f, 5.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		return (ly > ry ? ly : ry) - origin.y + pad;
	}

	float draw_panel_experimental_render(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			card_t c("Occlusion culling", dpi);
			c.check("ex_occ", "Disable culling", &settings::experimental::occlusion_disable, rg);
			c.check("ex_occ_fast", "Fast cluster", &settings::experimental::occlusion_fastcluster, rg);
			c.check("ex_occ_model", "Model cluster", &settings::experimental::occlusion_disable_model, rg);
			c.check("ex_occ_light", "Light culling", &settings::experimental::occlusion_disable_light, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Status", dpi);
			c.label_row(settings::experimental::status_client_attached ? "client: attached" : "client: waiting", sg);
			c.label_row(settings::experimental::status_occlusion_active ? "occlusion flags: active" : "occlusion flags: idle", sg);
			c.label_row(settings::experimental::chams_enabled ? "chams styles: on" : "chams styles: off", 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		return (ly > ry ? ly : ry) - origin.y + pad;
	}

	float draw_panel_settings_menu(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		{
			const float sw = std::floor(16.f * dpi + 0.5f);
			const float card_h = card_header_h(dpi) + sw + kCardBottomPad * dpi;
			const ImVec2 a(x0, ly);
			const ImVec2 b(x0 + col_w, ly + card_h);
			const float cy = draw_card(a, b, "Theme", dpi);
			const float cx = a.x + kCardTitlePadX * dpi;
			draw_theme_presets("mn_theme", ImVec2(cx, cy), col_w - kCardTitlePadX * dpi * 2.f, dpi);
			ly = b.y + gap;
		}

		{
			card_t c("Menu", dpi);
			c.color("mn_accent", "Accent", settings::menu::titan_accent, rg);
			c.check("mn_logo", "Show logo", &g_show_logo, rg);
			c.check("mn_glow", "Glow", &g_glow, rg);
			c.color("mn_glowcol", "Glow colour", settings::menu::titan_glow_color, rg);
			c.slider("mn_glowspd", "Glow speed", &g_glow_speed, 0.f, 100.f, sg);
			c.slider("mn_glowstr", "Glow strength", &g_glow_strength, 0.f, 100.f, sg);
			c.slider("mn_gloww", "Glow width", &g_glow_width, 0.f, 100.f, sg);
			c.slider("mn_glowsz", "Glow size", &g_glow_size, 0.f, 100.f, sg);
			c.slider("mn_glowamt", "Glow amount", &g_glow_amount, 0.f, 100.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Client", dpi);
			c.key("mn_key", "Menu key", nullptr, &settings::menu::menu_keybind, &settings::menu::menu_keybind_activation_mode, rg);
			c.check("mn_wm", "Watermark", &settings::menu::watermark, rg);
			c.check("mn_stream", "Stream proof", &settings::menu::streamproof, rg);
			c.check("mn_vsync", "VSync", &settings::menu::vsync, rg);
			c.check("mn_console", "Hide console", &settings::menu::hide_console, rg);
			c.check("mn_perf", "Performance mode", &settings::menu::performance_mode, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		{
			card_t c("Animations", dpi);
			c.check("mn_anim", "Animate title", &g_anim_title, rg);
			c.slider("mn_animint", "Intensity", &g_anim_intensity, 0.f, 8.f, sg);
			c.slider("mn_animtmp", "Tempo", &g_anim_tempo, 0.f, 10.f, sg);
			c.slider("mn_animspc", "Spacing", &g_anim_spacing, 0.f, 8.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		{
			card_t c("Watermark", dpi);
			c.check("wm_name", "Cheat name", &settings::watermark::show_cheat_name, rg);
			c.check("wm_display", "Display name", &settings::watermark::show_display_name, rg);
			c.check("wm_user", "Username", &settings::watermark::show_username, rg);
			c.check("wm_fps", "FPS", &settings::watermark::show_fps, rg);
			c.check("wm_ping", "Ping", &settings::watermark::show_ping, rg);
			c.check("wm_ip", "Server IP", &settings::watermark::show_server_ip, rg);
			c.combo("wm_sep", "Separator", &settings::watermark::separator_type, kSepItems, 4, sg);
			c.color("wm_col", "Text colour", settings::watermark::text_color, rg);
			c.check("wm_rainbow", "Rainbow", &settings::watermark::rainbow, rg);
			c.slider("wm_rainbowspeed", "Rainbow speed", &settings::watermark::rainbow_speed, 0.f, 5.f, 0.f);
			ry = draw_card_auto(c, x1, ry, col_w, dpi) + gap;
		}

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_settings_configs(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float x1 = x0 + col_w + gap;
		const float rg = kCheckRowGap * dpi;
		float ly = origin.y + pad;
		float ry = ly;

		static std::vector<config::config_info_t> s_list;
		static bool s_dirty = true;
		static char s_name[64] = "";
		if (s_dirty)
		{
			s_list = config::get_config_list();
			s_dirty = false;
		}

		bool do_save = false;
		bool do_open = false;
		bool do_reset = false;

		{
			card_t c("Configs", dpi);
			c.input("cf_name", "Name", s_name, (int)sizeof(s_name), rg);
			c.button("cf_save", "Save", &do_save, rg);
			c.button("cf_open", "Open folder", &do_open, rg);
			c.button("cf_reset", "Reset to defaults", &do_reset, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		int delete_index = -1;
		{
			const float row_h = checkbox_h(dpi);
			const int count = (int)s_list.size();
			float list_h = row_h;
			if (count > 0)
				list_h = count * (row_h + rg);
			const float card_h = card_header_h(dpi) + list_h + kCardBottomPad * dpi;
			const ImVec2 a(x1, ry);
			const ImVec2 b(x1 + col_w, ry + card_h);
			float cy = draw_card(a, b, "Saved", dpi);
			const float cx = a.x + kCardTitlePadX * dpi;
			const float cw = col_w - kCardTitlePadX * dpi * 2.f;
			ImDrawList* draw = ImGui::GetWindowDrawList();

			if (count == 0)
			{
				draw_row_text("no configs", ImVec2(cx, cy), dpi, colors::text_muted);
			}

			ImGui::PushFont(titan_fonts::body);
			for (int i = 0; i < count; ++i)
			{
				const config::config_info_t& info = s_list[i];
				const float del_w = row_h;
				const ImVec2 rp(cx, cy);

				ImGui::PushID(5000 + i);
				ImGui::SetCursorScreenPos(rp);
				ImGui::InvisibleButton("##open", ImVec2(cw - del_w - rg, row_h));
				const bool hovered = ImGui::IsItemHovered();
				if (hovered)
				{
					ImVec4 lip = colors::accent;
					lip.w = 0.14f;
					draw->AddRectFilled(rp, ImVec2(rp.x + cw - del_w - rg, rp.y + row_h), u32(lip));
				}
				if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
				{
					if (config::load_config(info.name))
					{
						std::snprintf(s_name, sizeof(s_name), "%s", info.name.c_str());
						s_dirty = true;
					}
				}
				draw->AddText(ImVec2(rp.x + 1.f, rp.y + 1.f), ImGui::GetColorU32(IM_COL32(0, 0, 0, 255)), info.name.c_str());
				draw->AddText(rp, u32(hovered ? colors::text : colors::text_muted), info.name.c_str());
				ImGui::PopID();

				ImGui::PushID(6000 + i);
				const bool deleted = draw_button("cf_del", "x", ImVec2(cx + cw - del_w, cy), ImVec2(del_w, row_h - 1.f), dpi);
				ImGui::PopID();
				if (deleted)
					delete_index = i;

				cy += row_h + rg;
			}
			ImGui::PopFont();

			ry = b.y + gap;
		}

		if (delete_index >= 0 && delete_index < (int)s_list.size())
		{
			if (config::delete_config(s_list[delete_index].name))
				s_dirty = true;
		}
		if (do_save && s_name[0] != '\0')
		{
			if (config::save_config(s_name))
				s_dirty = true;
		}
		if (do_open)
			config::open_file_location();
		if (do_reset)
			config::reset_to_defaults();

		const float bottom = ly > ry ? ly : ry;
		return bottom - origin.y + pad;
	}

	float draw_panel_settings_animations(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const float gap = kCardGap * dpi;
		const float inner_w = size.x - pad * 2.f;
		if (inner_w < gap + 2.f)
			return pad * 2.f;

		const float col_w = (inner_w - gap) * 0.5f;
		const float x0 = origin.x + pad;
		const float rg = kCheckRowGap * dpi;
		const float sg = kSliderRowGap * dpi;
		float ly = origin.y + pad;

		{
			card_t c("Animations", dpi);
			c.check("an_title", "Animate", &g_anim_title, rg);
			c.slider("an_int", "Intensity", &g_anim_intensity, 0.f, 8.f, sg);
			c.slider("an_tmp", "Tempo", &g_anim_tempo, 0.f, 10.f, sg);
			c.slider("an_spc", "Spacing", &g_anim_spacing, 0.f, 8.f, 0.f);
			ly = draw_card_auto(c, x0, ly, col_w, dpi) + gap;
		}

		return ly - origin.y + pad;
	}

	float draw_panel_scripts(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float pad = kCardPad * dpi;
		const ImVec2 pos(origin.x + pad, origin.y + pad);
		const ImVec2 area((std::max)(1.f, size.x - pad * 2.f), (std::max)(1.f, size.y - pad * 2.f));
		ImGui::SetCursorScreenPos(pos);
		lua_editor::render(area);
		return size.y;
	}

	void draw_content(const ImVec2& origin, const ImVec2& size, float dpi)
	{
		const float dt = ImGui::GetIO().DeltaTime;
		const int cur_sub = g_subtab[g_tab];
		const bool tab_changed = (g_tab != g_content_tab) || (cur_sub != g_content_subtab);
		if (tab_changed)
		{
			g_content_tab = g_tab;
			g_content_subtab = cur_sub;
			g_content_alpha = 0.f;
			close_popups();
		}

		g_content_alpha = approach(g_content_alpha, 1.f, 6.5f, dt);
		if (g_content_alpha > 0.995f)
			g_content_alpha = 1.f;

		const float t = g_content_alpha * g_content_alpha * (3.f - 2.f * g_content_alpha);
		if (t <= 0.001f)
			return;

		ImGui::SetCursorScreenPos(origin);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.f, 0.f));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.f, 0.f));
		ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 0.f);
		ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * t);
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.f, 0.f, 0.f, 0.f));

		ImGui::BeginChild(
			"##tab_body",
			size,
			ImGuiChildFlags_None,
			ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoBackground |
			ImGuiWindowFlags_NoSavedSettings);

		if (tab_changed)
			ImGui::SetScrollY(0.f);

		const ImVec2 draw_origin = ImGui::GetCursorScreenPos();
		float body_h = size.y;

		const int tab = g_content_tab;
		const int sub = g_content_subtab;
		if (tab == 0)
			body_h = (sub == 0) ? draw_panel_aimbot(draw_origin, size, dpi)
				: (sub == 1) ? draw_panel_silent(draw_origin, size, dpi)
				: (sub == 2) ? draw_panel_triggerbot(draw_origin, size, dpi)
				: draw_panel_rage(draw_origin, size, dpi);
		else if (tab == 1)
			body_h = (sub == 0) ? draw_panel_players(draw_origin, size, dpi)
				: (sub == 1) ? draw_panel_client(draw_origin, size, dpi)
				: draw_panel_world(draw_origin, size, dpi);
		else if (tab == 2)
			body_h = (sub == 0) ? draw_panel_movement(draw_origin, size, dpi)
				: (sub == 1) ? draw_panel_teleport(draw_origin, size, dpi)
				: (sub == 2) ? draw_panel_exploits(draw_origin, size, dpi)
				: draw_panel_scripts(draw_origin, size, dpi);
		else if (tab == 3)
			body_h = (sub == 0) ? draw_panel_experimental_chams(draw_origin, size, dpi)
				: draw_panel_experimental_render(draw_origin, size, dpi);
		else
			body_h = (sub == 0) ? draw_panel_settings_menu(draw_origin, size, dpi)
				: (sub == 1) ? draw_panel_settings_configs(draw_origin, size, dpi)
				: draw_panel_settings_animations(draw_origin, size, dpi);

		ImGui::SetCursorPos(ImVec2(0.f, 0.f));
		ImGui::Dummy(ImVec2(size.x, body_h));

		ImGui::EndChild();
		ImGui::PopStyleColor();
		ImGui::PopStyleVar(4);
	}
}

void render(float dpi_scale)
{
	colors::accent = ImVec4(
		settings::menu::titan_accent[0],
		settings::menu::titan_accent[1],
		settings::menu::titan_accent[2],
		settings::menu::titan_accent[3]);
	sync_accent_variants();
	g_glow_color = ImVec4(
		settings::menu::titan_glow_color[0],
		settings::menu::titan_glow_color[1],
		settings::menu::titan_glow_color[2],
		settings::menu::titan_glow_color[3]);

	const float dt = ImGui::GetIO().DeltaTime;
	g_menu_alpha = approach(g_menu_alpha, g_menu_open ? 1.f : 0.f, 12.f, dt);
	if (g_menu_open && g_menu_alpha > 0.995f)
		g_menu_alpha = 1.f;
	if (!g_menu_open && g_menu_alpha < 0.005f)
		g_menu_alpha = 0.f;
	const float fade = g_menu_alpha * g_menu_alpha * (3.f - 2.f * g_menu_alpha);

	if (fade <= 0.f)
	{
		close_popups();
		return;
	}

	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, fade);

	if (g_want_size)
	{
		ImGui::SetNextWindowSize(g_next_size);
		g_want_size = false;
	}
	else
	{
		ImGui::SetNextWindowSize(ImVec2(kWindowWidth * dpi_scale, kWindowHeight * dpi_scale), ImGuiCond_Once);
	}

	if (g_want_pos)
	{
		ImGui::SetNextWindowPos(g_next_pos);
		g_want_pos = false;
	}
	else
	{
		ImGui::SetNextWindowPos(ImVec2(80.f * dpi_scale, 80.f * dpi_scale), ImGuiCond_Once);
	}

	ImGui::SetNextWindowSizeConstraints(
		ImVec2(kMinWidth * dpi_scale, kMinHeight * dpi_scale),
		ImVec2(FLT_MAX, FLT_MAX));

	ImGuiWindowFlags flags =
		ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoResize |
		ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoScrollbar |
		ImGuiWindowFlags_NoScrollWithMouse |
		ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_NoBackground;

	if (!g_menu_open)
		flags |= ImGuiWindowFlags_NoInputs;

	ImGui::Begin("##titan", nullptr, flags);

	const float outer_pad = kOuterPad * dpi_scale;
	const float outline = (1.f + kOuterAccent + 1.f) * dpi_scale;
	const float header_gap = kHeaderGap * dpi_scale;
	const float band = kBand * dpi_scale;
	const float header_h = kHeaderHeight * dpi_scale;
	const float rail_h = std::floor(kRailHeight * dpi_scale);
	const float sub_rail_h = rail_h;
	const float frame_band = 1.f + band + 1.f;

	const ImVec2 win_pos = ImGui::GetWindowPos();
	const ImVec2 win_size = ImGui::GetWindowSize();
	g_menu_clip_min = win_pos;
	g_menu_clip_max = ImVec2(win_pos.x + win_size.x, win_pos.y + win_size.y);

	draw_shell(win_pos, win_size, dpi_scale);

	const float x = outer_pad + outline;
	const float y0 = outer_pad + outline;
	const float inner_w = win_size.x - x * 2.f;

	const ImVec2 header_origin(win_pos.x + x, win_pos.y + y0);
	ImGui::SetCursorScreenPos(header_origin);
	draw_header(ImVec2(inner_w, header_h), dpi_scale);

	const float frame_y = y0 + header_h + header_gap;
	const ImVec2 frame_a(win_pos.x + x, win_pos.y + frame_y);
	const ImVec2 frame_b(win_pos.x + win_size.x - x, win_pos.y + win_size.y - outer_pad - outline);
	draw_pinstripe_frame(ImGui::GetWindowDrawList(), frame_a, frame_b, band);

	const float body_x = x + frame_band;
	const float body_w = win_size.x - body_x * 2.f;
	const float rail_x = x + band;
	const float rail_w = win_size.x - rail_x * 2.f;
	const float rail_y = frame_y + band + 1.f;
	ImGui::SetCursorScreenPos(ImVec2(win_pos.x + rail_x, win_pos.y + rail_y));
	draw_rail(ImVec2(rail_w > 1.f ? rail_w : 1.f, rail_h), dpi_scale);

	const float sub_y = rail_y + rail_h;
	ImGui::SetCursorScreenPos(ImVec2(win_pos.x + rail_x, win_pos.y + sub_y));
	draw_subrail(ImVec2(rail_w > 1.f ? rail_w : 1.f, sub_rail_h), dpi_scale);

	const float content_frame_y = sub_y + sub_rail_h;
	const float content_frame_bottom = win_size.y - outer_pad - outline - frame_band + 1.f;
	const ImVec2 content_frame_a(win_pos.x + body_x - 1.f, win_pos.y + content_frame_y);
	const ImVec2 content_frame_b(win_pos.x + body_x + body_w + 1.f, win_pos.y + content_frame_bottom);
	draw_pinstripe_frame(ImGui::GetWindowDrawList(), content_frame_a, content_frame_b, band);

	const float content_origin_x = body_x - 1.f + frame_band;
	const float content_origin_y = content_frame_y + frame_band;
	const ImVec2 content_origin(win_pos.x + content_origin_x, win_pos.y + content_origin_y);
	const float content_w = body_w + 2.f - frame_band * 2.f;
	const float content_h = content_frame_bottom - content_frame_y - frame_band * 2.f;
	ImGui::SetCursorScreenPos(content_origin);
	draw_content(content_origin, ImVec2(content_w > 1.f ? content_w : 1.f, content_h > 1.f ? content_h : 1.f), dpi_scale);

	handle_resize(dpi_scale);

	ImGui::End();
	ImGui::PopStyleVar();

	settings::menu::titan_accent[0] = colors::accent.x;
	settings::menu::titan_accent[1] = colors::accent.y;
	settings::menu::titan_accent[2] = colors::accent.z;
	settings::menu::titan_accent[3] = colors::accent.w;
	settings::menu::titan_glow_color[0] = g_glow_color.x;
	settings::menu::titan_glow_color[1] = g_glow_color.y;
	settings::menu::titan_glow_color[2] = g_glow_color.z;
	settings::menu::titan_glow_color[3] = g_glow_color.w;
}
}
