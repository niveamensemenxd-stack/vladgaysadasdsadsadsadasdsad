#pragma once

#include <imgui/imgui.h>

namespace colors
{
	inline ImVec4 rgba(int r, int g, int b, int a = 255)
	{
		return ImVec4(r / 255.f, g / 255.f, b / 255.f, a / 255.f);
	}

	inline ImVec4 accent = rgba(186, 145, 253);
	inline ImVec4 accent_glow = rgba(186, 145, 253, 80);

	inline const ImVec4 bg = rgba(16, 16, 16);
	inline const ImVec4 bg_deep = rgba(16, 16, 16);
	inline const ImVec4 bg_card = rgba(16, 16, 16);
	inline const ImVec4 bg_panel = rgba(16, 16, 20);
	inline const ImVec4 bg_header = rgba(16, 16, 20);
	inline const ImVec4 bg_tab_top = rgba(22, 22, 24);
	inline const ImVec4 bg_tab_bot = rgba(10, 10, 12);
	inline const ImVec4 bg_hover = rgba(28, 28, 34);
	inline const ImVec4 bg_active = rgba(34, 34, 42);
	inline const ImVec4 bg_band = rgba(20, 20, 20);
	inline const ImVec4 bg_band_hi0 = rgba(23, 23, 23);
	inline const ImVec4 bg_band_hi1 = rgba(30, 30, 30);

	inline const ImVec4 card_outline_dark = rgba(5, 5, 5);
	inline const ImVec4 card_outline = rgba(34, 34, 34);
	inline const ImVec4 card_border = rgba(40, 40, 47);
	inline const ImVec4 border = rgba(48, 46, 62);
	inline const ImVec4 border_strong = rgba(58, 56, 74);
	inline const ImVec4 sep = rgba(0, 0, 0);

	inline const ImVec4 text = rgba(235, 235, 240);
	inline const ImVec4 text_muted = rgba(130, 130, 136);
	inline const ImVec4 text_off = rgba(120, 120, 126);

	inline const ImVec4 check_off_top = rgba(24, 24, 24);
	inline const ImVec4 check_off_bot = rgba(19, 19, 19);
	inline const ImVec4 slider_track_top = rgba(25, 25, 25);
	inline const ImVec4 slider_track_bot = rgba(18, 18, 18);
}
