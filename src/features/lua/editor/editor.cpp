#include "editor.h"

#include <TextEditor.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <imgui/imgui.h>
#include <features/config/config.h>
#include <settings.h>

namespace lua_editor
{
	namespace
	{
		TextEditor g_editor;
		std::vector<std::string> g_files;
		std::string g_current;
		std::string g_status;
		char g_name_buffer[260] = "script.lua";
		bool g_initialized = false;

		std::string scripts_directory()
		{
			const std::string dir = config::get_config_directory();
			if (dir.empty())
				return {};
			return dir + "\\scripts";
		}

		void refresh_files()
		{
			g_files.clear();
			const std::string dir = scripts_directory();
			if (dir.empty())
				return;

			std::error_code ec;
			std::filesystem::create_directories(dir, ec);
			if (ec)
				return;

			for (const auto& entry : std::filesystem::directory_iterator(dir, ec))
			{
				if (ec)
					break;
				if (!entry.is_regular_file(ec))
					continue;
				if (entry.path().extension() != ".lua")
					continue;
				g_files.push_back(entry.path().filename().string());
			}
			std::sort(g_files.begin(), g_files.end());
		}

		std::string full_path(const std::string& name)
		{
			const std::string dir = scripts_directory();
			if (dir.empty() || name.empty())
				return {};
			if (name.find(':') != std::string::npos)
				return name;
			return dir + "\\" + name;
		}

		void load_file(const std::string& name)
		{
			const std::string path = full_path(name);
			if (path.empty())
			{
				g_status = "no config directory";
				return;
			}

			std::ifstream file(path, std::ios::binary);
			if (!file.is_open())
			{
				g_status = "open failed";
				return;
			}

			std::ostringstream ss;
			ss << file.rdbuf();
			g_editor.SetText(ss.str());
			g_current = name;
			settings::lua_editor::current_file = name;
			std::snprintf(g_name_buffer, sizeof(g_name_buffer), "%s", name.c_str());
			g_status = "loaded " + name;
		}

		void save_file(const std::string& name)
		{
			if (name.empty())
			{
				g_status = "empty name";
				return;
			}

			std::string safe = name;
			if (safe.size() < 4 || safe.substr(safe.size() - 4) != ".lua")
				safe += ".lua";

			const std::string path = full_path(safe);
			if (path.empty())
			{
				g_status = "no config directory";
				return;
			}

			std::error_code ec;
			std::filesystem::create_directories(scripts_directory(), ec);
			std::ofstream file(path, std::ios::binary | std::ios::trunc);
			if (!file.is_open())
			{
				g_status = "save failed";
				return;
			}

			const std::string text = g_editor.GetText();
			file.write(text.data(), static_cast<std::streamsize>(text.size()));
			g_current = safe;
			settings::lua_editor::current_file = safe;
			std::snprintf(g_name_buffer, sizeof(g_name_buffer), "%s", safe.c_str());
			refresh_files();
			g_status = "saved " + safe;
		}

		void initialize()
		{
			if (g_initialized)
				return;
			g_initialized = true;
			g_editor.SetLanguageDefinition(TextEditor::LanguageDefinition::Lua());
			refresh_files();
			if (!settings::lua_editor::current_file.empty())
				load_file(settings::lua_editor::current_file);
			else if (!g_files.empty())
				load_file(g_files.front());
			else
				g_editor.SetText("-- new script\n");
		}
	}

	void render(const ImVec2& size)
	{
		initialize();

		ImGui::PushID("##lua_editor");
		ImGui::BeginChild("##lua_editor_body", size, true,
			ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

		ImGui::InputText("##lua_name", g_name_buffer, sizeof(g_name_buffer));
		ImGui::SameLine();
		if (ImGui::Button("New"))
		{
			g_editor.SetText("-- new script\n");
			g_current.clear();
			g_status = "new buffer";
		}
		ImGui::SameLine();
		if (ImGui::Button("Open"))
			load_file(g_name_buffer);
		ImGui::SameLine();
		if (ImGui::Button("Save"))
			save_file(g_name_buffer);
		ImGui::SameLine();
		if (ImGui::Button("Refresh"))
			refresh_files();

		if (!g_files.empty())
		{
			int current = -1;
			for (std::size_t i = 0; i < g_files.size(); ++i)
			{
				if (g_files[i] == g_current)
				{
					current = static_cast<int>(i);
					break;
				}
			}
			if (ImGui::Combo("##lua_files", &current,
				[](void* data, int idx, const char** out) -> bool
				{
					const auto* files = static_cast<const std::vector<std::string>*>(data);
					if (idx < 0 || idx >= static_cast<int>(files->size()))
						return false;
					*out = (*files)[static_cast<std::size_t>(idx)].c_str();
					return true;
				}, &g_files, static_cast<int>(g_files.size())))
			{
				load_file(g_files[static_cast<std::size_t>(current)]);
			}
		}

		ImGui::TextUnformatted(g_status.c_str());
		ImGui::Separator();

		const ImVec2 editor_size = ImVec2((std::max)(1.0f, ImGui::GetContentRegionAvail().x),
			(std::max)(1.0f, ImGui::GetContentRegionAvail().y));
		g_editor.Render("##lua_text", editor_size, false);

		ImGui::EndChild();
		ImGui::PopID();
	}
}
