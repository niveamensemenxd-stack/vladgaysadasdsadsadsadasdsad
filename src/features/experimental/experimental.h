#pragma once

#include <settings.h>

#include <imgui/imgui.h>

#include <cmath>
#include <cstdint>

namespace experimental
{
	namespace occlusion
	{
		void run();
	}

	inline ImU32 col_alpha(ImU32 c, float mul)
	{
		ImVec4 f = ImGui::ColorConvertU32ToFloat4(c);
		f.w *= mul;
		f.w = f.w < 0.f ? 0.f : (f.w > 1.f ? 1.f : f.w);
		return ImGui::ColorConvertFloat4ToU32(f);
	}

	inline ImU32 col_mix(ImU32 a, ImU32 b, float t)
	{
		ImVec4 fa = ImGui::ColorConvertU32ToFloat4(a);
		ImVec4 fb = ImGui::ColorConvertU32ToFloat4(b);
		return ImGui::ColorConvertFloat4ToU32(ImVec4(
			fa.x + (fb.x - fa.x) * t,
			fa.y + (fb.y - fa.y) * t,
			fa.z + (fb.z - fa.z) * t,
			fa.w + (fb.w - fa.w) * t));
	}

	inline ImU32 col_bright(ImU32 c, float add)
	{
		ImVec4 f = ImGui::ColorConvertU32ToFloat4(c);
		f.x = f.x + add < 0.f ? 0.f : (f.x + add > 1.f ? 1.f : f.x + add);
		f.y = f.y + add < 0.f ? 0.f : (f.y + add > 1.f ? 1.f : f.y + add);
		f.z = f.z + add < 0.f ? 0.f : (f.z + add > 1.f ? 1.f : f.z + add);
		return ImGui::ColorConvertFloat4ToU32(f);
	}

	inline ImU32 col_hue(ImU32 c, float deg)
	{
		ImVec4 f = ImGui::ColorConvertU32ToFloat4(c);
		float h = 0.f;
		float s = 0.f;
		float v = 0.f;
		ImGui::ColorConvertRGBtoHSV(f.x, f.y, f.z, h, s, v);
		h += deg / 360.f;
		h -= std::floor(h);
		ImGui::ColorConvertHSVtoRGB(h, s, v, f.x, f.y, f.z);
		return ImGui::ColorConvertFloat4ToU32(f);
	}

	inline float part_phase(const ImVec2* pts, int n)
	{
		float seed = 0.f;
		if (pts && n > 0)
		{
			seed = (pts[0].x + pts[n / 2].y) * 0.0011f;
		}

		const float speed = settings::experimental::pulse_speed;
		float p = (float)ImGui::GetTime() * 0.25f * speed + seed;
		p -= std::floor(p);
		return p;
	}

	inline void style_colors(int style, float ph, ImU32 base_fill, ImU32 base_outline,
		ImU32& fill, ImU32& outline)
	{
		fill = base_fill;
		outline = base_outline;

		switch (style)
		{
		case 1:
			fill = col_bright(base_fill, 0.12f);
			outline = col_bright(base_outline, 0.08f);
			break;
		case 2:
			fill = col_mix(base_fill, IM_COL32(199, 133, 97, 255), 0.45f);
			outline = col_mix(base_outline, IM_COL32(120, 80, 60, 255), 0.50f);
			break;
		case 3:
			fill = col_alpha(base_fill, 0.35f);
			outline = col_bright(base_outline, 0.25f);
			break;
		case 4:
		{
			fill = col_hue(base_fill, ph * 360.f);
			const float breathe = 0.55f + 0.35f * (0.5f + 0.5f * std::sin(ph * 12.566f));
			fill = col_alpha(fill, breathe);
			outline = col_hue(base_outline, ph * 360.f + 90.f);
			break;
		}
		case 5:
			fill = col_mix(base_fill, IM_COL32(140, 205, 255, 255), 0.60f);
			outline = col_mix(base_outline, IM_COL32(230, 248, 255, 255), 0.70f);
			break;
		case 6:
			fill = col_hue(base_fill, ph * 120.f);
			outline = col_hue(base_outline, ph * 120.f + 180.f);
			break;
		case 7:
			fill = col_mix(base_fill, IM_COL32(255, 60, 0, 255), 0.50f);
			fill = col_hue(fill, ph * 45.f);
			outline = col_hue(base_outline, ph * 45.f + 20.f);
			break;
		case 8:
			fill = col_mix(base_fill, IM_COL32(0, 0, 0, 255), 0.45f);
			outline = col_bright(base_outline, 0.35f);
			break;
		default:
			break;
		}
	}

	inline void draw_poly(ImDrawList* draw, const ImVec2* pts, int n, bool concave,
		ImU32 fill, ImU32 outline, bool fill_on, bool outline_on)
	{
		if (!draw || !pts || n < 3)
		{
			return;
		}

		const bool exp_on = settings::experimental::chams_enabled;

		if (!exp_on)
		{
			if (fill_on)
			{
				if (concave)
					draw->AddConcavePolyFilled(pts, n, fill);
				else
					draw->AddConvexPolyFilled(pts, n, fill);
			}
			if (outline_on && (outline & 0xFF000000) != 0)
			{
				draw->AddPolyline(pts, n, outline, ImDrawFlags_Closed, 1.0f);
			}
			return;
		}

		const float ph = part_phase(pts, n);

		ImU32 styled_fill = fill;
		ImU32 styled_outline = outline;
		style_colors(settings::experimental::chams_style, ph, fill, outline, styled_fill, styled_outline);

		styled_fill = col_alpha(styled_fill, settings::experimental::chams_alpha);
		styled_outline = col_alpha(styled_outline, settings::experimental::chams_alpha);

		if (settings::experimental::chams_pulse)
		{
			const float k = 0.55f + 0.45f * (0.5f + 0.5f * std::sin(ph * 6.2832f));
			styled_fill = col_alpha(styled_fill, k);
			styled_outline = col_alpha(styled_outline, k);
		}

		if (settings::experimental::glow_strength > 0.001f &&
			settings::experimental::glow_layers > 0)
		{
			ImU32 glow = ImGui::ColorConvertFloat4ToU32(ImVec4(
				settings::experimental::glow_color[0],
				settings::experimental::glow_color[1],
				settings::experimental::glow_color[2],
				settings::experimental::glow_color[3]));

			int layers = settings::experimental::glow_layers;
			if (layers < 1) layers = 1;
			if (layers > 6) layers = 6;

			for (int i = layers; i >= 1; --i)
			{
				const float t = (float)i / (float)layers;
				const ImU32 gc = col_alpha(glow,
					settings::experimental::glow_strength * 0.32f * (1.15f - t));
				const float width =
					settings::experimental::glow_width * (1.f + t * 1.6f);
				draw->AddPolyline(pts, n, gc, ImDrawFlags_Closed, width);
			}
		}

		if (fill_on)
		{
			if (concave)
				draw->AddConcavePolyFilled(pts, n, styled_fill);
			else
				draw->AddConvexPolyFilled(pts, n, styled_fill);
		}

		if (outline_on)
		{
			float thickness = 1.0f;
			ImU32 oc = styled_outline;

			if (settings::experimental::edge_enabled)
			{
				thickness = settings::experimental::edge_thickness < 1.f
					? 1.f : settings::experimental::edge_thickness;
				oc = ImGui::ColorConvertFloat4ToU32(ImVec4(
					settings::experimental::edge_color[0],
					settings::experimental::edge_color[1],
					settings::experimental::edge_color[2],
					settings::experimental::edge_color[3]));
				oc = col_alpha(oc, settings::experimental::chams_alpha);
			}

			if ((oc & 0xFF000000) != 0)
			{
				draw->AddPolyline(pts, n, oc, ImDrawFlags_Closed, thickness);
			}
		}
	}

	inline bool chams_active()
	{
		return settings::experimental::chams_enabled;
	}
}
