#include "hitlogs.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <deque>
#include <mutex>
#include <string>

#include <imgui/imgui.h>
#include <render/render.h>
#include <settings.h>

namespace rage
{
	namespace hitlogs
	{
		namespace
		{
			struct entry_t
			{
				std::uint64_t player_address{ 0 };
				std::string player_name{};
				int total_damage{ 0 };
				int total_hits{ 0 };
				std::chrono::steady_clock::time_point timestamp{};
			};

			std::deque<entry_t> g_entries;
			std::mutex g_mutex;

			constexpr std::size_t k_max_entries = 6;
			constexpr float k_merge_window = 2.0f;
			constexpr float k_lifetime = 5.5f;

			ImU32 color_u32()
			{
				const float* c = settings::rage::hitlogs::color;
				const auto to_byte = [](float v)
				{
					return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
				};
				return IM_COL32(to_byte(c[0]), to_byte(c[1]), to_byte(c[2]), to_byte(c[3]));
			}
		}

		void push(std::uint64_t player_address, const std::string& player_name, int damage)
		{
			if (player_address == 0 || damage <= 0)
				return;

			std::lock_guard<std::mutex> lock(g_mutex);
			const auto now = std::chrono::steady_clock::now();

			auto it = std::find_if(g_entries.begin(), g_entries.end(), [&](const entry_t& entry)
			{
				return entry.player_address == player_address
					&& std::chrono::duration<float>(now - entry.timestamp).count() <= k_merge_window;
			});

			if (it != g_entries.end())
			{
				it->total_damage += damage;
				it->total_hits += 1;
				it->timestamp = now;
				if (!player_name.empty())
					it->player_name = player_name;
				if (it != g_entries.begin())
				{
					entry_t updated = std::move(*it);
					g_entries.erase(it);
					g_entries.push_front(std::move(updated));
				}
			}
			else
			{
				entry_t entry{};
				entry.player_address = player_address;
				entry.player_name = player_name;
				entry.total_damage = damage;
				entry.total_hits = 1;
				entry.timestamp = now;
				g_entries.push_front(std::move(entry));
			}

			while (g_entries.size() > k_max_entries)
				g_entries.pop_back();
		}

		void clear()
		{
			std::lock_guard<std::mutex> lock(g_mutex);
			g_entries.clear();
		}

		void draw()
		{
			if (!settings::rage::hitlogs::enabled)
			{
				clear();
				return;
			}

			ImDrawList* draw = ImGui::GetBackgroundDrawList();
			if (!draw)
				return;

			ImFont* font = ImGui::GetFont();
			if (!font)
				return;

			const auto now = std::chrono::steady_clock::now();
			const ImVec2 display = ImGui::GetIO().DisplaySize;
			const float font_size = font->LegacySize;

			std::lock_guard<std::mutex> lock(g_mutex);
			float y = display.y * 0.5f - 80.0f;
			const float x = 14.0f;

			for (const auto& entry : g_entries)
			{
				const float age = std::chrono::duration<float>(now - entry.timestamp).count();
				if (age > k_lifetime)
					continue;

				const float alpha = std::clamp((k_lifetime - age) / 0.4f, 0.0f, 1.0f);
				const ImU32 base_col = color_u32();
				const ImU32 col = IM_COL32(
					(base_col & 0xFF),
					((base_col >> 8) & 0xFF),
					((base_col >> 16) & 0xFF),
					static_cast<int>(255.0f * alpha));

				char text[256];
				std::snprintf(text, sizeof(text), "%s  %ddmg  x%d",
					entry.player_name.empty() ? "unknown" : entry.player_name.c_str(),
					entry.total_damage, entry.total_hits);
				draw->AddText(font, font_size, ImVec2(x, y), col, text);
				y += font_size + 4.0f;
			}
		}
	}
}
