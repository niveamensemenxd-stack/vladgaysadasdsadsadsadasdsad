#include "config.h"
#include "../../settings.h"
#include "../../menu/keybind/keybind.h"
#include "../../ext/json/json.hpp"
#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <imgui/imgui.h>

namespace config
{
	std::string get_config_directory()
	{
		static std::string dir;
		if (dir.empty())
		{
			wchar_t exe_path[MAX_PATH];
			DWORD len = GetModuleFileNameW(NULL, exe_path, MAX_PATH);
			std::wstring dir_path = len > 0 ? std::wstring(exe_path, len) : L".";
			std::filesystem::path exe_dir = std::filesystem::path(dir_path).parent_path();
			dir = (exe_dir / "configs" / "game").string();
		}
		return dir;
	}

	std::string get_config_path(const std::string& name)
	{
		std::string dir = get_config_directory();
		if (dir.empty())
			return "";

		std::string filename = name;
		if (filename.find(".json") == std::string::npos)
			filename += ".json";

		return dir + "\\" + filename;
	}

	bool ensure_config_directory()
	{
		std::string dir = get_config_directory();
		if (dir.empty())
			return false;

		try
		{
			(void)std::filesystem::create_directories(dir);
			return true;
		}
		catch (...)
		{
			return false;
		}
	}

	std::vector<config_info_t> get_config_list()
	{
		std::vector<config_info_t> configs;
		std::string dir = get_config_directory();

		if (dir.empty() || !std::filesystem::exists(dir))
			return configs;

		try
		{
			for (const auto& entry : std::filesystem::directory_iterator(dir))
			{
				if (entry.is_regular_file() && entry.path().extension() == ".json")
				{
					config_info_t info;
					info.name = entry.path().stem().string();
					info.path = entry.path().string();
					configs.push_back(info);
				}
			}
		}
		catch (...)
		{
		}

		return configs;
	}

	static void write_color(std::ostringstream& ss, const char* name, const float col[4])
	{
		ss << "    \"" << name << "\": [" << col[0] << ", " << col[1] << ", " << col[2] << ", " << col[3] << "],\n";
	}

	static std::string extract_section(const std::string& json, const char* section_name)
	{
		std::string search = "\"" + std::string(section_name) + "\": {";
		size_t start = json.find(search);
		if (start == std::string::npos)
			return "";

		start = json.find("{", start);
		if (start == std::string::npos)
			return "";

		int depth = 0;
		size_t pos = start;
		for (; pos < json.length(); pos++)
		{
			if (json[pos] == '{')
				depth++;
			else if (json[pos] == '}')
			{
				depth--;
				if (depth == 0)
					break;
			}
		}

		if (pos < json.length())
			return json.substr(start, pos - start + 1);
		return "";
	}

	static void read_color(const std::string& json, const char* name, float col[4])
	{
		std::string search = "\"" + std::string(name) + "\": [";
		size_t pos = json.find(search);
		if (pos != std::string::npos)
		{
			pos += search.length();
			size_t end = json.find("]", pos);
			if (end != std::string::npos)
			{
				std::string values = json.substr(pos, end - pos);
				sscanf_s(values.c_str(), "%f, %f, %f, %f", &col[0], &col[1], &col[2], &col[3]);
			}
		}
	}

	static void write_float(std::ostringstream& ss, const char* name, float value)
	{
		ss << "    \"" << name << "\": " << value << ",\n";
	}

	static float read_float(const std::string& json, const char* name, float default_value)
	{
		std::string search = "\"" + std::string(name) + "\": ";
		size_t pos = json.find(search);
		if (pos != std::string::npos)
		{
			pos += search.length();
			size_t end = json.find_first_of(",\n}", pos);
			if (end != std::string::npos)
			{
				std::string value = json.substr(pos, end - pos);
				while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.erase(0, 1);
				while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.pop_back();
				if (!value.empty())
					return static_cast<float>(atof(value.c_str()));
			}
		}
		return default_value;
	}

	static void write_int(std::ostringstream& ss, const char* name, int value)
	{
		ss << "    \"" << name << "\": " << value << ",\n";
	}

	static int read_int(const std::string& json, const char* name, int default_value)
	{
		std::string search = "\"" + std::string(name) + "\": ";
		size_t pos = json.find(search);
		if (pos != std::string::npos)
		{
			pos += search.length();
			size_t end = json.find_first_of(",\n}", pos);
			if (end != std::string::npos)
			{
				std::string value = json.substr(pos, end - pos);
				while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.erase(0, 1);
				while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) value.pop_back();
				if (!value.empty())
					return atoi(value.c_str());
			}
		}
		return default_value;
	}

	static void write_bool(std::ostringstream& ss, const char* name, bool value)
	{
		ss << "    \"" << name << "\": " << (value ? "true" : "false") << ",\n";
	}

	static bool read_bool(const std::string& json, const char* name, bool default_value)
	{
		std::string search = "\"" + std::string(name) + "\": ";
		size_t pos = json.find(search);
		if (pos != std::string::npos)
		{
			pos += search.length();
			while (pos < json.length() && (json[pos] == ' ' || json[pos] == '\t'))
				pos++;

			if (json.compare(pos, 4, "true") == 0)
				return true;
			if (json.compare(pos, 5, "false") == 0)
				return false;
		}
		return default_value;
	}

	static std::string finalize_config(std::string json)
	{
		std::string out;
		out.reserve(json.size() + 4);

		for (size_t i = 0; i < json.size(); i++)
		{
			if (json[i] == ',')
			{
				size_t j = i + 1;
				while (j < json.size() && (json[j] == ' ' || json[j] == '\t' || json[j] == '\r' || json[j] == '\n'))
					j++;

				if (j < json.size() && (json[j] == '}' || json[j] == ']'))
				{

					continue;
				}
			}
			out += json[i];
		}

		size_t last_nonspace = out.find_last_not_of(" \t\r\n");
		if (last_nonspace == std::string::npos || out[last_nonspace] != '}')
			out += "\n}\n";

		return out;
	}

	static void write_string(std::ostringstream& ss, const char* name, const char* value)
	{
		ss << "    \"" << name << "\": \"" << value << "\",\n";
	}

	static std::string read_string(const std::string& json, const char* name, const std::string& default_value)
	{
		std::string search = "\"" + std::string(name) + "\": \"";
		size_t pos = json.find(search);
		if (pos != std::string::npos)
		{
			pos += search.length();
			size_t end = json.find("\"", pos);
			if (end != std::string::npos)
			{
				return json.substr(pos, end - pos);
			}
		}
		return default_value;
	}

	static int key_name_to_code(const std::string& key_name)
	{
		for (int i = 0; i < keybind::key_count; i++)
		{
			if (keybind::key_names[i].name && std::string(keybind::key_names[i].name) == key_name)
			{
				return keybind::key_names[i].value;
			}
		}
		return 0;
	}

	bool save_config(const std::string& name)
	{
		if (!ensure_config_directory())
			return false;

		std::string path = get_config_path(name);
		if (path.empty())
			return false;

		std::ostringstream ss;
		ss << "{\n";

		ss << "  \"menu\": {\n";
		write_string(ss, "menu_keybind", keybind::get_key_name(settings::menu::menu_keybind));
		write_int(ss, "menu_keybind_activation_mode", settings::menu::menu_keybind_activation_mode);
		write_bool(ss, "watermark", settings::menu::watermark);
		write_bool(ss, "streamproof", settings::menu::streamproof);
		write_bool(ss, "vsync", settings::menu::vsync);
		write_bool(ss, "performance_mode", settings::menu::performance_mode);
		write_bool(ss, "hide_console", settings::menu::hide_console);
		write_color(ss, "titan_accent", settings::menu::titan_accent);
		write_bool(ss, "titan_show_tuning", settings::menu::titan_show_tuning);
		write_bool(ss, "titan_show_logo", settings::menu::titan_show_logo);
		write_bool(ss, "titan_glow", settings::menu::titan_glow);
		write_color(ss, "titan_glow_color", settings::menu::titan_glow_color);
		write_float(ss, "titan_glow_speed", settings::menu::titan_glow_speed);
		write_float(ss, "titan_glow_strength", settings::menu::titan_glow_strength);
		write_float(ss, "titan_glow_width", settings::menu::titan_glow_width);
		write_float(ss, "titan_glow_size", settings::menu::titan_glow_size);
		write_float(ss, "titan_glow_amount", settings::menu::titan_glow_amount);
		write_bool(ss, "titan_anim_title", settings::menu::titan_anim_title);
		write_float(ss, "titan_anim_intensity", settings::menu::titan_anim_intensity);
		write_float(ss, "titan_anim_tempo", settings::menu::titan_anim_tempo);
		write_float(ss, "titan_anim_spacing", settings::menu::titan_anim_spacing);
		ss << "  },\n";

		ss << "  \"matcha\": {\n";
		const auto& mu = settings::matcha::ui;
		write_int(ss, "aimSub", mu.aimSub);
		write_bool(ss, "aimEnabled", mu.aimEnabled); write_int(ss, "aimKey", mu.aimKey);
		write_bool(ss, "aimTeam", mu.aimTeam); write_bool(ss, "aimVisible", mu.aimVisible); write_bool(ss, "aimHealth", mu.aimHealth); write_bool(ss, "aimSticky", mu.aimSticky);
		write_float(ss, "aimDistance", mu.aimDistance); write_float(ss, "aimSens", mu.aimSens);
		write_int(ss, "aimPart", mu.aimPart); write_int(ss, "aimType", mu.aimType); write_int(ss, "rageType", mu.rageType); write_bool(ss, "rage", mu.rage);
		write_bool(ss, "predEnabled", mu.predEnabled); write_bool(ss, "predAuto", mu.predAuto); write_float(ss, "predX", mu.predX); write_float(ss, "predY", mu.predY);
		write_bool(ss, "smoothEnabled", mu.smoothEnabled); write_float(ss, "smoothX", mu.smoothX); write_float(ss, "smoothY", mu.smoothY); write_int(ss, "smoothStyle", mu.smoothStyle);
		write_bool(ss, "fovShow", mu.fovShow); write_bool(ss, "fovFilled", mu.fovFilled); write_bool(ss, "fovDynamic", mu.fovDynamic); write_float(ss, "fovRadius", mu.fovRadius); write_float(ss, "fovSides", mu.fovSides);
		write_int(ss, "silentSub", mu.silentSub);
		write_bool(ss, "silentEnabled", mu.silentEnabled); write_int(ss, "silentKey", mu.silentKey);
		write_bool(ss, "silentTeam", mu.silentTeam); write_bool(ss, "silentVisible", mu.silentVisible); write_bool(ss, "silentHealth", mu.silentHealth); write_bool(ss, "silentSticky", mu.silentSticky);
		write_float(ss, "silentDistance", mu.silentDistance); write_int(ss, "silentPart", mu.silentPart); write_int(ss, "silentMethod", mu.silentMethod);
		write_bool(ss, "silentPred", mu.silentPred); write_float(ss, "silentPredX", mu.silentPredX); write_float(ss, "silentPredY", mu.silentPredY); write_bool(ss, "silentFovShow", mu.silentFovShow); write_float(ss, "silentFov", mu.silentFov);
		write_bool(ss, "trigEnabled", mu.trigEnabled); write_int(ss, "trigKey", mu.trigKey); write_bool(ss, "trigVisible", mu.trigVisible); write_bool(ss, "trigTeam", mu.trigTeam);
		write_float(ss, "trigHitbox", mu.trigHitbox); write_float(ss, "trigDelay", mu.trigDelay); write_float(ss, "trigRelease", mu.trigRelease); write_bool(ss, "resolver", mu.resolver);
		write_int(ss, "espSub", mu.espSub);
		write_bool(ss, "espEnabled", mu.espEnabled); write_int(ss, "espKey", mu.espKey);
		write_bool(ss, "espBox", mu.espBox); write_bool(ss, "espName", mu.espName); write_bool(ss, "espHealth", mu.espHealth); write_bool(ss, "espDist", mu.espDist); write_bool(ss, "espTracers", mu.espTracers); write_bool(ss, "espTeam", mu.espTeam);
		write_int(ss, "espBoxType", mu.espBoxType); write_int(ss, "espTracerOrigin", mu.espTracerOrigin); write_float(ss, "espMaxDist", mu.espMaxDist);
		write_bool(ss, "chams", mu.chams); write_bool(ss, "chamsVisible", mu.chamsVisible); write_int(ss, "chamsMat", mu.chamsMat); write_float(ss, "chamsFill", mu.chamsFill);
		write_bool(ss, "xhair", mu.xhair); write_float(ss, "xhairSize", mu.xhairSize); write_float(ss, "xhairGap", mu.xhairGap); write_float(ss, "xhairThick", mu.xhairThick);
		write_bool(ss, "radar", mu.radar); write_float(ss, "radarRange", mu.radarRange);
		write_bool(ss, "fullbright", mu.fullbright); write_bool(ss, "noFog", mu.noFog); write_bool(ss, "noShadows", mu.noShadows);
		write_float(ss, "timeOfDay", mu.timeOfDay); write_float(ss, "brightness", mu.brightness); write_int(ss, "skybox", mu.skybox);
		write_float(ss, "camFov", mu.camFov); write_bool(ss, "thirdPerson", mu.thirdPerson); write_int(ss, "thirdKey", mu.thirdKey); write_float(ss, "zoom", mu.zoom);
		write_bool(ss, "speed", mu.speed); write_int(ss, "speedKey", mu.speedKey); write_float(ss, "walkSpeed", mu.walkSpeed); write_float(ss, "jumpPower", mu.jumpPower);
		write_bool(ss, "fly", mu.fly); write_int(ss, "flyKey", mu.flyKey); write_float(ss, "flySpeed", mu.flySpeed);
		write_bool(ss, "noclip", mu.noclip); write_int(ss, "noclipKey", mu.noclipKey); write_bool(ss, "infJump", mu.infJump); write_bool(ss, "antiAfk", mu.antiAfk); write_bool(ss, "autoRespawn", mu.autoRespawn);
		write_int(ss, "menuKey", mu.menuKey); write_bool(ss, "watermark", mu.watermark); write_bool(ss, "keybindList", mu.keybindList); write_bool(ss, "streamproof", mu.streamproof); write_bool(ss, "vsync", mu.vsync);
		write_float(ss, "fpsCap", mu.fpsCap); write_int(ss, "dpi", mu.dpi); write_int(ss, "config", mu.config); write_bool(ss, "autoload", mu.autoload);
		write_bool(ss, "npcAim", mu.npcAim); write_bool(ss, "npcEsp", mu.npcEsp); write_bool(ss, "npcHealth", mu.npcHealth); write_float(ss, "npcDist", mu.npcDist);
		write_bool(ss, "teamsUse", mu.teamsUse); write_bool(ss, "teamsFriends", mu.teamsFriends); write_int(ss, "teamsMode", mu.teamsMode);
		ss << "  },\n";

		ss << "  \"aimbot\": {\n";
		write_bool(ss, "enabled", settings::aimbot::enabled);
		write_int(ss, "keybind", settings::aimbot::keybind);
		write_int(ss, "activation_mode", settings::aimbot::activation_mode);
		write_int(ss, "mode", settings::aimbot::mode);
		write_int(ss, "target_part", settings::aimbot::target_part);
		write_float(ss, "fov", settings::aimbot::fov);
		write_bool(ss, "use_fov", settings::aimbot::use_fov);
		write_bool(ss, "draw_fov", settings::aimbot::draw_fov);
		write_color(ss, "fov_circle_colour", settings::aimbot::fov_circle_colour);
		write_color(ss, "fov_outline_colour", settings::aimbot::fov_outline_colour);
		write_bool(ss, "smoothing", settings::aimbot::smoothing);
		write_float(ss, "smoothingx", settings::aimbot::smoothingx);
		write_float(ss, "smoothingy", settings::aimbot::smoothingy);
		write_int(ss, "smoothing_style", settings::aimbot::smoothing_style);
		write_bool(ss, "enable_prediction", settings::aimbot::enable_prediction);
		write_float(ss, "prediction_x", settings::aimbot::prediction_x);
		write_float(ss, "prediction_y", settings::aimbot::prediction_y);
		write_bool(ss, "air_part_enabled", settings::aimbot::air_part_enabled);
		write_int(ss, "air_part", settings::aimbot::air_part);
		write_bool(ss, "air_prediction_enabled", settings::aimbot::air_prediction_enabled);
		write_float(ss, "air_prediction_x", settings::aimbot::air_prediction_x);
		write_float(ss, "air_prediction_y", settings::aimbot::air_prediction_y);
		write_bool(ss, "teamcheck", settings::aimbot::teamcheck);
		write_bool(ss, "knock_check", settings::aimbot::knock_check);
		write_bool(ss, "sticky_aim", settings::aimbot::sticky_aim);
		write_bool(ss, "health_check_enabled", settings::aimbot::health_check_enabled);
		write_float(ss, "min_health", settings::aimbot::min_health);
		write_bool(ss, "offset_enabled", settings::aimbot::offset_enabled);
		write_float(ss, "offset_x", settings::aimbot::offset_x);
		write_float(ss, "offset_y", settings::aimbot::offset_y);
		ss << "  },\n";

		ss << "  \"silentaim\": {\n";
		write_bool(ss, "enabled", settings::silentaim::enabled);
		write_int(ss, "keybind", settings::silentaim::keybind);
		write_int(ss, "activation_mode", settings::silentaim::activation_mode);
		write_int(ss, "target_part", settings::silentaim::target_part);
		write_float(ss, "fov", settings::silentaim::fov);
		write_bool(ss, "use_fov", settings::silentaim::use_fov);
		write_bool(ss, "draw_fov", settings::silentaim::draw_fov);
		write_bool(ss, "attach_fov_to_target", settings::silentaim::attach_fov_to_target);
		write_color(ss, "fov_circle_colour", settings::silentaim::fov_circle_colour);
		write_color(ss, "fov_outline_colour", settings::silentaim::fov_outline_colour);
		write_bool(ss, "enable_prediction", settings::silentaim::enable_prediction);
		write_float(ss, "prediction_x", settings::silentaim::prediction_x);
		write_float(ss, "prediction_y", settings::silentaim::prediction_y);
		write_bool(ss, "sticky_aim", settings::silentaim::sticky_aim);
		write_bool(ss, "use_aimbot_target", settings::silentaim::use_aimbot_target);
		write_bool(ss, "raycast_enabled", settings::silentaim::raycast_enabled);
		write_bool(ss, "raycast_wallbang", settings::silentaim::raycast_wallbang);
		write_float(ss, "raycast_wallbang_strength", settings::silentaim::raycast_wallbang_strength);
		write_int(ss, "raycast_hitchance", settings::silentaim::raycast_hitchance);
		write_int(ss, "raycast_target_hold_ms", settings::silentaim::raycast_target_hold_ms);
		write_bool(ss, "raycast_no_spread", settings::silentaim::raycast_no_spread);
		write_bool(ss, "raycast_show_status", settings::silentaim::raycast_show_status);
		write_bool(ss, "raycast_force_center", settings::silentaim::raycast_force_center);
		write_bool(ss, "norecoil_enabled", settings::norecoil::enabled);
		write_float(ss, "norecoil_strength", settings::norecoil::strength);
		write_int(ss, "norecoil_mode", settings::norecoil::mode);
		write_bool(ss, "norecoil_only_while_firing", settings::norecoil::only_while_firing);
		write_float(ss, "head_offset", settings::silentaim::head_offset);
		write_bool(ss, "teamcheck", settings::silentaim::teamcheck);
		write_bool(ss, "guncheck", settings::silentaim::guncheck);
		write_bool(ss, "knock_check", settings::silentaim::knock_check);
		write_bool(ss, "target_npcs", settings::silentaim::target_npcs);
		write_bool(ss, "ignore_team_on_npcs", settings::silentaim::ignore_team_on_npcs);
		write_int(ss, "priorities", settings::silentaim::priorities);
		write_bool(ss, "health_check_enabled", settings::silentaim::health_check_enabled);
		write_float(ss, "min_health", settings::silentaim::min_health);
		write_bool(ss, "draw_target_dot", settings::silentaim::draw_target_dot);
		write_color(ss, "target_dot_color", settings::silentaim::target_dot_color);
		write_float(ss, "target_dot_size", settings::silentaim::target_dot_size);
		write_bool(ss, "draw_snap_line", settings::silentaim::draw_snap_line);
		write_color(ss, "snap_line_color", settings::silentaim::snap_line_color);
		ss << "  },\n";

		ss << "  \"rage\": {\n";
		write_bool(ss, "hitsounds", settings::rage::hitsounds);
		write_int(ss, "hitsound_type", settings::rage::hitsound_type);
		write_int(ss, "hitsound_method", settings::rage::hitsound_method);
		write_bool(ss, "rapidfire", settings::rage::rapidfire);
		write_bool(ss, "noclip", settings::rage::noclip);
		write_bool(ss, "hit_tracers", settings::rage::hit_tracers);
		write_color(ss, "hit_tracers_color", settings::rage::hit_tracers_color);
		write_float(ss, "hit_tracers_duration", settings::rage::hit_tracers_duration);
		write_bool(ss, "hitlogs_enabled", settings::rage::hitlogs::enabled);
		write_color(ss, "hitlogs_color", settings::rage::hitlogs::color);
		write_bool(ss, "hipheight_enabled", settings::rage::hipheight::enabled);
		write_float(ss, "hipheight_height", settings::rage::hipheight::height);
		write_bool(ss, "hitbox_expander_enabled", settings::rage::hitbox_expander::enabled);
		write_float(ss, "hitbox_expander_size_x", settings::rage::hitbox_expander::size_x);
		write_float(ss, "hitbox_expander_size_y", settings::rage::hitbox_expander::size_y);
		write_float(ss, "hitbox_expander_size_z", settings::rage::hitbox_expander::size_z);
		write_bool(ss, "hitbox_expander_knock_check", settings::rage::hitbox_expander::knock_check);
		write_bool(ss, "spin360_enabled", settings::rage::spin360::enabled);
		write_int(ss, "spin360_keybind", settings::rage::spin360::keybind);
		write_int(ss, "spin360_activation_mode", settings::rage::spin360::activation_mode);
		write_float(ss, "spin360_speed", settings::rage::spin360::speed);
		ss << "  },\n";

		ss << "  \"visuals\": {\n";
		write_bool(ss, "enable_enemies", settings::visuals::enable_enemies);
		write_bool(ss, "enable_client", settings::visuals::enable_client);
		write_bool(ss, "box", settings::visuals::box);
		write_int(ss, "box_type", settings::visuals::box_type);
		write_color(ss, "box_color", settings::visuals::box_color);
		write_bool(ss, "box_fill", settings::visuals::box_fill);
		write_color(ss, "box_fill_color", settings::visuals::box_fill_color);
		write_bool(ss, "name", settings::visuals::name);
		write_int(ss, "name_display_type", settings::visuals::name_display_type);
		write_color(ss, "name_color", settings::visuals::name_color);
		write_bool(ss, "healthbar", settings::visuals::healthbar);
		write_color(ss, "healthbar_color", settings::visuals::healthbar_color);
		write_bool(ss, "health_based_healthbar", settings::visuals::health_based_healthbar);
		write_bool(ss, "health_percent", settings::visuals::health_percent);
		write_color(ss, "health_percent_color", settings::visuals::health_percent_color);
		write_bool(ss, "armorbar", settings::visuals::armorbar);
		write_color(ss, "armorbar_color", settings::visuals::armorbar_color);
		write_bool(ss, "distance", settings::visuals::distance);
		write_int(ss, "distance_measurement", settings::visuals::distance_measurement);
		write_color(ss, "distance_color", settings::visuals::distance_color);
		write_bool(ss, "tool", settings::visuals::tool);
		write_color(ss, "tool_color", settings::visuals::tool_color);
		write_int(ss, "esp_font", settings::visuals::esp_font);
		write_bool(ss, "chams", settings::visuals::chams);
		write_int(ss, "chams_type", settings::visuals::chams_type);
		write_color(ss, "chams_fill_color", settings::visuals::chams_fill_color);
		write_color(ss, "chams_outline_color", settings::visuals::chams_outline_color);
		write_bool(ss, "chams_fill_enabled", settings::visuals::chams_fill_enabled);
		write_bool(ss, "chams_outline_enabled", settings::visuals::chams_outline_enabled);
		write_int(ss, "native_mode", settings::visuals::native_mode);
		write_bool(ss, "native_glow", settings::visuals::native_glow);
		write_color(ss, "native_glow_color", settings::visuals::native_glow_color);
		write_float(ss, "native_glow_strength", settings::visuals::native_glow_strength);
		write_float(ss, "native_alpha", settings::visuals::native_alpha);
		write_bool(ss, "native_npcs", settings::visuals::native_npcs);
		write_bool(ss, "native_xray", settings::visuals::native_xray);
		write_bool(ss, "exp_chams_enabled", settings::experimental::chams_enabled);
		write_int(ss, "exp_chams_style", settings::experimental::chams_style);
		write_float(ss, "exp_chams_alpha", settings::experimental::chams_alpha);
		write_bool(ss, "exp_chams_pulse", settings::experimental::chams_pulse);
		write_float(ss, "exp_pulse_speed", settings::experimental::pulse_speed);
		write_float(ss, "exp_glow_strength", settings::experimental::glow_strength);
		write_color(ss, "exp_glow_color", settings::experimental::glow_color);
		write_float(ss, "exp_glow_width", settings::experimental::glow_width);
		write_int(ss, "exp_glow_layers", settings::experimental::glow_layers);
		write_bool(ss, "exp_edge_enabled", settings::experimental::edge_enabled);
		write_color(ss, "exp_edge_color", settings::experimental::edge_color);
		write_float(ss, "exp_edge_thickness", settings::experimental::edge_thickness);
		write_bool(ss, "exp_occlusion_disable", settings::experimental::occlusion_disable);
		write_bool(ss, "exp_occlusion_light", settings::experimental::occlusion_disable_light);
		write_bool(ss, "exp_occlusion_model", settings::experimental::occlusion_disable_model);
		write_bool(ss, "exp_occlusion_fastcluster", settings::experimental::occlusion_fastcluster);
		write_bool(ss, "target_warning_icon", settings::visuals::target_warning_icon);
		write_bool(ss, "flags", settings::visuals::flags);
		write_color(ss, "flags_state_colour", settings::visuals::flags_state_colour);
		write_bool(ss, "blend", settings::visuals::blend);
		write_color(ss, "colorblend_start", settings::visuals::name_color_blend_start);
		write_color(ss, "colorblend_end", settings::visuals::name_color_blend_end);
		write_bool(ss, "client_box", settings::visuals::client_box);
		write_color(ss, "client_box_color", settings::visuals::client_box_color);
		write_bool(ss, "client_box_fill", settings::visuals::client_box_fill);
		write_color(ss, "client_box_fill_color", settings::visuals::client_box_fill_color);
		write_bool(ss, "client_name", settings::visuals::client_name);
		write_bool(ss, "client_avatar", settings::visuals::client_avatar);
		write_color(ss, "client_name_color", settings::visuals::client_name_color);
		write_bool(ss, "client_healthbar", settings::visuals::client_healthbar);
		write_color(ss, "client_healthbar_color", settings::visuals::client_healthbar_color);
		write_bool(ss, "client_health_percent", settings::visuals::client_health_percent);
		write_color(ss, "client_health_percent_color", settings::visuals::client_health_percent_color);
		write_bool(ss, "client_armorbar", settings::visuals::client_armorbar);
		write_color(ss, "client_armorbar_color", settings::visuals::client_armorbar_color);
		write_bool(ss, "client_distance", settings::visuals::client_distance);
		write_color(ss, "client_distance_color", settings::visuals::client_distance_color);
		write_bool(ss, "client_tool", settings::visuals::client_tool);
		write_color(ss, "client_tool_color", settings::visuals::client_tool_color);
		write_bool(ss, "client_chams", settings::visuals::client_chams);
		write_color(ss, "client_chams_fill_color", settings::visuals::client_chams_fill_color);
		write_color(ss, "client_chams_outline_color", settings::visuals::client_chams_outline_color);
		write_bool(ss, "client_flags", settings::visuals::client_flags);
		write_color(ss, "client_flags_state_colour", settings::visuals::client_flags_state_colour);
		write_bool(ss, "client_headless", settings::visuals::client_headless);
		write_bool(ss, "client_korblox", settings::visuals::client_korblox);
		write_bool(ss, "esp_preview_auto_rotate", settings::visuals::esp_preview_auto_rotate);
		write_bool(ss, "debug_wallcheck", settings::visuals::debug_wallcheck);
		write_bool(ss, "view_hitbox", settings::visuals::view_hitbox);
		write_color(ss, "view_hitbox_color", settings::visuals::view_hitbox_color);
		write_float(ss, "fade_in_speed", settings::visuals::fade_in_speed);
		write_float(ss, "fade_out_speed", settings::visuals::fade_out_speed);
		write_bool(ss, "radar_enabled", settings::visuals::radar_enabled);
		write_float(ss, "radar_size", settings::visuals::radar_size);
		write_bool(ss, "avatar", settings::visuals::avatar);
		write_bool(ss, "knock_check", settings::visuals::knock_check);
		write_bool(ss, "teamcheck", settings::visuals::teamcheck);
		write_bool(ss, "ignore_whitelisted", settings::visuals::ignore_whitelisted);
		write_bool(ss, "max_distance_enabled", settings::visuals::max_distance_enabled);
		write_float(ss, "max_distance", settings::visuals::max_distance);
		write_int(ss, "hit_tracers_method", settings::visuals::hit_tracers_method);
		write_bool(ss, "skeleton", settings::visuals::skeleton);
		write_color(ss, "skeleton_color", settings::visuals::skeleton_color);
		write_bool(ss, "offscreen_arrows", settings::visuals::offscreen_arrows);
		write_color(ss, "offscreen_arrows_color", settings::visuals::offscreen_arrows_color);
		write_float(ss, "offscreen_arrows_distance", settings::visuals::offscreen_arrows_distance);
		write_float(ss, "offscreen_arrows_size", settings::visuals::offscreen_arrows_size);
		write_bool(ss, "item_esp", settings::visuals::item_esp);
		write_color(ss, "item_esp_color", settings::visuals::item_esp_color);
		write_float(ss, "item_esp_max_distance", settings::visuals::item_esp_max_distance);
		write_bool(ss, "npc_esp", settings::visuals::npc_esp);
		write_color(ss, "npc_esp_color", settings::visuals::npc_esp_color);
		write_float(ss, "npc_esp_max_distance", settings::visuals::npc_esp_max_distance);
		ss << "  },\n";

		ss << "  \"movement\": {\n";
		ss << "    \"speedhack\": {\n";
		write_bool(ss, "enabled", settings::movement::speedhack::enabled);
		write_int(ss, "mode", settings::movement::speedhack::mode);
		write_float(ss, "speed", settings::movement::speedhack::speed);
		write_int(ss, "keybind", settings::movement::speedhack::keybind);
		write_int(ss, "activation_mode", settings::movement::speedhack::activation_mode);
		ss << "    },\n";
		ss << "    \"jumphack\": {\n";
		write_bool(ss, "enabled", settings::movement::jumphack::enabled);
		write_float(ss, "value", settings::movement::jumphack::value);
		write_int(ss, "keybind", settings::movement::jumphack::keybind);
		write_int(ss, "activation_mode", settings::movement::jumphack::activation_mode);
		ss << "    },\n";
		ss << "    \"flyhack\": {\n";
		write_bool(ss, "enabled", settings::movement::flyhack::enabled);
		write_int(ss, "mode", settings::movement::flyhack::mode);
		write_float(ss, "speed", settings::movement::flyhack::speed);
		write_int(ss, "keybind", settings::movement::flyhack::keybind);
		write_int(ss, "activation_mode", settings::movement::flyhack::activation_mode);
		ss << "    },\n";
		ss << "    \"tickrate\": {\n";
		write_bool(ss, "enabled", settings::movement::tickrate::enabled);
		write_float(ss, "value", settings::movement::tickrate::value);
		ss << "    },\n";
		ss << "    \"gravity\": {\n";
		write_bool(ss, "enabled", settings::movement::gravity::enabled);
		write_float(ss, "value", settings::movement::gravity::value);
		ss << "    },\n";
		ss << "    \"orbit\": {\n";
		write_bool(ss, "enabled", settings::movement::orbit::enabled);
		write_int(ss, "orbit_type", settings::movement::orbit::orbit_type);
		write_float(ss, "speed", settings::movement::orbit::speed);
		write_float(ss, "radius", settings::movement::orbit::radius);
		write_float(ss, "height_offset", settings::movement::orbit::height_offset);
		write_bool(ss, "spectate_target", settings::movement::orbit::spectate_target);
		write_bool(ss, "randomize", settings::movement::orbit::randomize);
		write_float(ss, "randomize_x", settings::movement::orbit::randomize_x);
		write_float(ss, "randomize_y", settings::movement::orbit::randomize_y);
		ss << "    },\n";
		ss << "    \"freecam\": {\n";
		write_bool(ss, "enabled", settings::movement::freecam::enabled);
		write_int(ss, "keybind", settings::movement::freecam::keybind);
		write_int(ss, "activation_mode", settings::movement::freecam::activation_mode);
		write_float(ss, "speed", settings::movement::freecam::speed);
		write_float(ss, "sprint_speed", settings::movement::freecam::sprint_speed);
		write_bool(ss, "revert_on_disable", settings::movement::freecam::revert_on_disable);
		ss << "    }\n";
		ss << "  },\n";

		ss << "  \"exploits\": {\n";
		ss << "    \"antiafk\": {\n";
		write_bool(ss, "enabled", settings::exploits::antiafk::enabled);
		ss << "    },\n";
		ss << "    \"displayfps\": {\n";
		write_bool(ss, "enabled", settings::exploits::displayfps::enabled);
		ss << "    },\n";
		ss << "    \"freezeplayer\": {\n";
		write_bool(ss, "enabled", settings::exploits::freezeplayer::enabled);
		write_int(ss, "keybind", settings::exploits::freezeplayer::keybind);
		write_int(ss, "activation_mode", settings::exploits::freezeplayer::activation_mode);
		ss << "    }\n";
		ss << "  },\n";

		ss << "  \"lighting\": {\n";
		ss << "    \"fog\": {\n";
		write_bool(ss, "enabled", settings::lighting::fog::enabled);
		write_float(ss, "fog_start", settings::lighting::fog::fog_start);
		write_float(ss, "fog_end", settings::lighting::fog::fog_end);
		write_float(ss, "fog_r", settings::lighting::fog::fog_r);
		write_float(ss, "fog_g", settings::lighting::fog::fog_g);
		write_float(ss, "fog_b", settings::lighting::fog::fog_b);
		ss << "    },\n";
		ss << "    \"exposure\": {\n";
		write_bool(ss, "enabled", settings::lighting::exposure::enabled);
		write_float(ss, "value", settings::lighting::exposure::exposure);
		ss << "    },\n";
		ss << "    \"shadows\": {\n";
		write_bool(ss, "disable", settings::lighting::shadows::disable);
		ss << "    },\n";
		ss << "    \"clocktime\": {\n";
		write_bool(ss, "enabled", settings::lighting::clocktime::enabled);
		write_float(ss, "clock_time", settings::lighting::clocktime::clock_time);
		ss << "    },\n";
		ss << "    \"world\": {\n";
		write_bool(ss, "brightness_enabled", settings::lighting::world::brightness_enabled);
		write_float(ss, "brightness_value", settings::lighting::world::brightness_value);
		write_bool(ss, "ambient_enabled", settings::lighting::world::ambient_enabled);
		write_float(ss, "ambient_r", settings::lighting::world::ambient_r);
		write_float(ss, "ambient_g", settings::lighting::world::ambient_g);
		write_float(ss, "ambient_b", settings::lighting::world::ambient_b);
		write_bool(ss, "outdoor_ambient_enabled", settings::lighting::world::outdoor_ambient_enabled);
		write_float(ss, "outdoor_ambient_r", settings::lighting::world::outdoor_ambient_r);
		write_float(ss, "outdoor_ambient_g", settings::lighting::world::outdoor_ambient_g);
		write_float(ss, "outdoor_ambient_b", settings::lighting::world::outdoor_ambient_b);
		write_bool(ss, "colorshift_top_enabled", settings::lighting::world::colorshift_top_enabled);
		write_float(ss, "colorshift_top_r", settings::lighting::world::colorshift_top_r);
		write_float(ss, "colorshift_top_g", settings::lighting::world::colorshift_top_g);
		write_float(ss, "colorshift_top_b", settings::lighting::world::colorshift_top_b);
		write_bool(ss, "colorshift_bottom_enabled", settings::lighting::world::colorshift_bottom_enabled);
		write_float(ss, "colorshift_bottom_r", settings::lighting::world::colorshift_bottom_r);
		write_float(ss, "colorshift_bottom_g", settings::lighting::world::colorshift_bottom_g);
		write_float(ss, "colorshift_bottom_b", settings::lighting::world::colorshift_bottom_b);
		write_bool(ss, "sky_enabled", settings::lighting::world::sky_enabled);
		write_int(ss, "skybox_preset", settings::lighting::world::skybox_preset);
		write_bool(ss, "stars_enabled", settings::lighting::world::stars_enabled);
		write_int(ss, "star_count", settings::lighting::world::star_count);
		write_bool(ss, "sun_texture_enabled", settings::lighting::world::sun_texture_enabled);
		write_string(ss, "sun_texture", settings::lighting::world::sun_texture.c_str());
		write_bool(ss, "moon_texture_enabled", settings::lighting::world::moon_texture_enabled);
		write_string(ss, "moon_texture", settings::lighting::world::moon_texture.c_str());
		write_float(ss, "reapply_interval", settings::lighting::world::reapply_interval);
		ss << "    }\n";
		ss << "  },\n";

		ss << "  \"client\": {\n";
		write_bool(ss, "fpscaps_enabled", settings::client::fpscaps::enabled);
		ss << "  },\n";

		ss << "  \"triggerbot\": {\n";
		write_bool(ss, "enabled", settings::triggerbot::enabled);
		write_int(ss, "keybind", settings::triggerbot::keybind);
		write_int(ss, "activation_mode", settings::triggerbot::activation_mode);
		write_bool(ss, "silent", settings::triggerbot::silent);
		write_bool(ss, "use_fov", settings::triggerbot::use_fov);
		write_float(ss, "fov", settings::triggerbot::fov);
		write_int(ss, "min_delay_ms", settings::triggerbot::min_delay_ms);
		write_int(ss, "max_delay_ms", settings::triggerbot::max_delay_ms);
		write_bool(ss, "teamcheck", settings::triggerbot::teamcheck);
		write_bool(ss, "knock_check", settings::triggerbot::knock_check);
		write_bool(ss, "aimbot_target_only", settings::triggerbot::aimbot_target_only);
		ss << "  },\n";

		ss << "  \"humanization\": {\n";
		write_bool(ss, "enabled", settings::humanization::enabled);
		write_int(ss, "jitter_percent", settings::humanization::jitter_percent);
		write_bool(ss, "randomize_cadence", settings::humanization::randomize_cadence);
		ss << "  },\n";

		ss << "  \"arm_modifier\": {\n";
		write_bool(ss, "enabled", settings::arm_modifier::enabled);
		write_int(ss, "material", settings::arm_modifier::material);
		write_float(ss, "color_r", settings::arm_modifier::color[0]);
		write_float(ss, "color_g", settings::arm_modifier::color[1]);
		write_float(ss, "color_b", settings::arm_modifier::color[2]);
		write_float(ss, "color_a", settings::arm_modifier::color[3]);
		ss << "  },\n";

		ss << "  \"lua_editor\": {\n";
		write_string(ss, "current_file", settings::lua_editor::current_file.c_str());
		ss << "  },\n";

		ss << "  \"antifling\": {\n";
		write_bool(ss, "enabled", settings::antifling::enabled);
		ss << "  },\n";

		ss << "  \"teleport\": {\n";
		write_int(ss, "mode", settings::teleport::mode);
		write_float(ss, "speed", settings::teleport::speed);
		write_bool(ss, "anti_fling", settings::teleport::anti_fling);
		write_bool(ss, "verify_position", settings::teleport::verify_position);
		write_float(ss, "verify_threshold", settings::teleport::verify_threshold);
		write_bool(ss, "click_teleport", settings::teleport::click_teleport);
		write_int(ss, "click_teleport_keybind", settings::teleport::click_teleport_keybind);
		write_int(ss, "click_teleport_activation_mode", settings::teleport::click_teleport_activation_mode);
		write_bool(ss, "smooth_playerlist_tp", settings::teleport::smooth_playerlist_tp);
		ss << "  },\n";

		ss << "  \"watermark\": {\n";
		write_bool(ss, "show_cheat_name", settings::watermark::show_cheat_name);
		write_bool(ss, "show_display_name", settings::watermark::show_display_name);
		write_bool(ss, "show_username", settings::watermark::show_username);
		write_bool(ss, "show_fps", settings::watermark::show_fps);
		write_bool(ss, "show_ping", settings::watermark::show_ping);
		write_bool(ss, "show_server_ip", settings::watermark::show_server_ip);
		write_int(ss, "separator_type", settings::watermark::separator_type);
		write_color(ss, "text_color", settings::watermark::text_color);
		write_bool(ss, "rainbow", settings::watermark::rainbow);
		write_float(ss, "rainbow_speed", settings::watermark::rainbow_speed);
		write_float(ss, "pos_x", settings::watermark::pos_x);
		write_float(ss, "pos_y", settings::watermark::pos_y);
		write_bool(ss, "pos_initialized", settings::watermark::pos_initialized);
		ss << "  },\n";

		ss << "  \"bladeball\": {\n";
		write_bool(ss, "autoparry", settings::bladeball::autoparry);
		write_bool(ss, "clash_mode", settings::bladeball::clash_mode);
		write_bool(ss, "test_mode", settings::bladeball::test_mode);
		write_bool(ss, "debug_output", settings::bladeball::debug_output);
		write_float(ss, "parry_distance", settings::bladeball::parry_distance);
		write_bool(ss, "esp_lines", settings::bladeball::esp_lines);
		write_color(ss, "esp_lines_color", settings::bladeball::esp_lines_color);
		write_bool(ss, "draw_parry_dist", settings::bladeball::draw_parry_dist);
		write_color(ss, "parry_dist_color", settings::bladeball::parry_dist_color);
		write_bool(ss, "predictive_parry", settings::bladeball::predictive_parry);
		write_float(ss, "parry_lead_ms", settings::bladeball::parry_lead_ms);
		write_bool(ss, "anti_curve", settings::bladeball::anti_curve);
		write_bool(ss, "ball_telemetry", settings::bladeball::ball_telemetry);
		write_color(ss, "ball_telemetry_color", settings::bladeball::ball_telemetry_color);
		write_bool(ss, "emergency_evade", settings::bladeball::emergency_evade);
		write_float(ss, "emergency_evade_distance", settings::bladeball::emergency_evade_distance);
		write_bool(ss, "auto_ability", settings::bladeball::auto_ability);
		write_int(ss, "auto_ability_key", settings::bladeball::auto_ability_key);
		write_bool(ss, "ping_compensation", settings::bladeball::ping_compensation);
		write_float(ss, "ping_estimate", settings::bladeball::ping_estimate);
		ss << "  },\n";

		std::ofstream file(path);
		if (!file.is_open())
			return false;

		file << finalize_config(ss.str());
		file.close();
		return true;
	}

	void reset_to_defaults()
	{
		settings::matcha::ui = {};
		settings::menu::menu_keybind = VK_INSERT;
		settings::menu::menu_keybind_activation_mode = 0;
		settings::menu::watermark = false;
		settings::menu::streamproof = false;
		settings::menu::vsync = false;
		settings::menu::performance_mode = false;

		settings::menu::titan_accent[0] = 186.f / 255.f; settings::menu::titan_accent[1] = 145.f / 255.f; settings::menu::titan_accent[2] = 253.f / 255.f; settings::menu::titan_accent[3] = 1.f;
		settings::menu::titan_show_tuning = false;
		settings::menu::titan_show_logo = true;
		settings::menu::titan_glow = true;
		settings::menu::titan_glow_color[0] = 1.f; settings::menu::titan_glow_color[1] = 1.f; settings::menu::titan_glow_color[2] = 1.f; settings::menu::titan_glow_color[3] = 1.f;
		settings::menu::titan_glow_speed = 40.f;
		settings::menu::titan_glow_strength = 100.f;
		settings::menu::titan_glow_width = 49.f;
		settings::menu::titan_glow_size = 29.f;
		settings::menu::titan_glow_amount = 23.f;
		settings::menu::titan_anim_title = false;
		settings::menu::titan_anim_intensity = 7.7f;
		settings::menu::titan_anim_tempo = 9.f;
		settings::menu::titan_anim_spacing = 1.9f;

		settings::aimbot::enabled = false;
		settings::aimbot::keybind = 0;
		settings::aimbot::activation_mode = 1;
		settings::aimbot::mode = 1;
		settings::aimbot::target_part = 1;
		settings::aimbot::fov = 100.f;
		settings::aimbot::use_fov = false;
		settings::aimbot::draw_fov = false;
		settings::aimbot::fov_circle_colour[0] = 1.f; settings::aimbot::fov_circle_colour[1] = 1.f; settings::aimbot::fov_circle_colour[2] = 1.f; settings::aimbot::fov_circle_colour[3] = 1.f;
		settings::aimbot::fov_outline_colour[0] = 0.f; settings::aimbot::fov_outline_colour[1] = 0.f; settings::aimbot::fov_outline_colour[2] = 0.f; settings::aimbot::fov_outline_colour[3] = 1.f;
		settings::aimbot::smoothing = false;
		settings::aimbot::smoothingx = 10.f;
		settings::aimbot::smoothingy = 10.f;
		settings::aimbot::smoothing_style = 0;
		settings::aimbot::enable_prediction = false;
		settings::aimbot::prediction_x = 10.f;
		settings::aimbot::prediction_y = 10.f;
		settings::aimbot::air_part_enabled = false;
		settings::aimbot::air_part = 1;
		settings::aimbot::air_prediction_enabled = false;
		settings::aimbot::air_prediction_x = 10.f;
		settings::aimbot::air_prediction_y = 10.f;
		settings::aimbot::teamcheck = false;
		settings::aimbot::knock_check = false;
		settings::aimbot::sticky_aim = false;
		settings::aimbot::health_check_enabled = false;
		settings::aimbot::min_health = 0.0f;

		settings::silentaim::enabled = false;
		settings::silentaim::keybind = 0;
		settings::silentaim::activation_mode = 1;
		settings::silentaim::target_part = 1;
		settings::silentaim::fov = 100.f;
		settings::silentaim::use_fov = false;
		settings::silentaim::draw_fov = false;
		settings::silentaim::fov_circle_colour[0] = 1.f; settings::silentaim::fov_circle_colour[1] = 1.f; settings::silentaim::fov_circle_colour[2] = 1.f; settings::silentaim::fov_circle_colour[3] = 1.f;
		settings::silentaim::fov_outline_colour[0] = 0.f; settings::silentaim::fov_outline_colour[1] = 0.f; settings::silentaim::fov_outline_colour[2] = 0.f; settings::silentaim::fov_outline_colour[3] = 1.f;
		settings::silentaim::enable_prediction = false;
		settings::silentaim::prediction_x = 10.f;
		settings::silentaim::prediction_y = 10.f;
		settings::silentaim::sticky_aim = false;
		settings::silentaim::use_aimbot_target = false;
		settings::silentaim::raycast_enabled = false;
		settings::silentaim::raycast_wallbang = false;
		settings::silentaim::raycast_wallbang_strength = 2.5f;
		settings::silentaim::raycast_hitchance = 100;
		settings::silentaim::raycast_target_hold_ms = 400;
		settings::silentaim::raycast_no_spread = true;
		settings::silentaim::raycast_show_status = false;
		settings::silentaim::raycast_force_center = true;
		settings::norecoil::enabled = false;
		settings::norecoil::strength = 100.0f;
		settings::norecoil::mode = 2;
		settings::norecoil::only_while_firing = false;
		settings::silentaim::head_offset = 0.0f;
		settings::silentaim::teamcheck = false;
		settings::silentaim::guncheck = false;
		settings::silentaim::knock_check = false;
		settings::silentaim::target_npcs = false;
		settings::silentaim::ignore_team_on_npcs = true;
		settings::silentaim::priorities = 0;
		settings::silentaim::health_check_enabled = false;
		settings::silentaim::min_health = 0.0f;

		settings::rage::hitsounds = false;
		settings::rage::hitsound_type = 0;
		settings::rage::rapidfire = false;
		settings::rage::hitlogs::enabled = false;
		settings::rage::hitlogs::color[0] = 1.0f;
		settings::rage::hitlogs::color[1] = 1.0f;
		settings::rage::hitlogs::color[2] = 1.0f;
		settings::rage::hitlogs::color[3] = 1.0f;
		settings::rage::hipheight::enabled = false;
		settings::rage::hipheight::height = 2.0f;

		settings::visuals::enable_enemies = false;
		settings::visuals::enable_client = false;
		settings::visuals::box = false;
		settings::visuals::box_type = 0;
		settings::visuals::box_color[0] = 1.f; settings::visuals::box_color[1] = 1.f; settings::visuals::box_color[2] = 1.f; settings::visuals::box_color[3] = 1.f;
		settings::visuals::box_fill = false;
		settings::visuals::box_fill_color[0] = 0.2f; settings::visuals::box_fill_color[1] = 0.2f; settings::visuals::box_fill_color[2] = 0.2f; settings::visuals::box_fill_color[3] = 0.3f;
		settings::visuals::name = false;
		settings::visuals::name_display_type = 0;
		settings::visuals::name_color[0] = 1.f; settings::visuals::name_color[1] = 1.f; settings::visuals::name_color[2] = 1.f; settings::visuals::name_color[3] = 1.f;
		settings::visuals::healthbar = false;
		settings::visuals::healthbar_color[0] = 0.f; settings::visuals::healthbar_color[1] = 1.f; settings::visuals::healthbar_color[2] = 0.f; settings::visuals::healthbar_color[3] = 1.f;
		settings::visuals::health_based_healthbar = false;
		settings::visuals::blend = false;
		settings::visuals::name_color_blend_start[0] = 1.f; settings::visuals::name_color_blend_start[1] = 1.f; settings::visuals::name_color_blend_start[2] = 1.f; settings::visuals::name_color_blend_start[3] = 1.f;
		settings::visuals::name_color_blend_end[0] = 0.f; settings::visuals::name_color_blend_end[1] = 0.f; settings::visuals::name_color_blend_end[2] = 1.f; settings::visuals::name_color_blend_end[3] = 1.f;
		settings::visuals::health_percent = false;
		settings::visuals::health_percent_color[0] = 1.f; settings::visuals::health_percent_color[1] = 1.f; settings::visuals::health_percent_color[2] = 1.f; settings::visuals::health_percent_color[3] = 1.f;
		settings::visuals::armorbar = false;
		settings::visuals::armorbar_color[0] = 0.275f; settings::visuals::armorbar_color[1] = 0.627f; settings::visuals::armorbar_color[2] = 1.f; settings::visuals::armorbar_color[3] = 1.f;
		settings::visuals::distance = false;
		settings::visuals::distance_measurement = 0;
		settings::visuals::distance_color[0] = 1.f; settings::visuals::distance_color[1] = 1.f; settings::visuals::distance_color[2] = 1.f; settings::visuals::distance_color[3] = 1.f;
		settings::visuals::tool = false;
		settings::visuals::tool_color[0] = 1.f; settings::visuals::tool_color[1] = 1.f; settings::visuals::tool_color[2] = 1.f; settings::visuals::tool_color[3] = 1.f;
		settings::visuals::esp_font = 0;
		settings::visuals::chams = false;
		settings::visuals::chams_type = 1;
		settings::visuals::chams_fill_color[0] = 1.f; settings::visuals::chams_fill_color[1] = 0.f; settings::visuals::chams_fill_color[2] = 0.f; settings::visuals::chams_fill_color[3] = 0.5f;
		settings::visuals::chams_outline_color[0] = 1.f; settings::visuals::chams_outline_color[1] = 1.f; settings::visuals::chams_outline_color[2] = 1.f; settings::visuals::chams_outline_color[3] = 1.f;
		settings::visuals::chams_fill_enabled = true;
		settings::visuals::chams_outline_enabled = true;
		settings::visuals::native_mode = 0;
		settings::visuals::native_glow = false;
		settings::visuals::native_glow_color[0] = 1.f; settings::visuals::native_glow_color[1] = 1.f; settings::visuals::native_glow_color[2] = 1.f; settings::visuals::native_glow_color[3] = 0.35f;
		settings::visuals::native_glow_strength = 1.f;
		settings::visuals::native_alpha = 1.f;
		settings::visuals::native_npcs = false;
		settings::visuals::native_xray = true;
		settings::experimental::chams_enabled = false;
		settings::experimental::chams_style = 0;
		settings::experimental::chams_alpha = 1.f;
		settings::experimental::chams_pulse = false;
		settings::experimental::pulse_speed = 1.5f;
		settings::experimental::glow_strength = 0.65f;
		settings::experimental::glow_color[0] = 0.73f; settings::experimental::glow_color[1] = 0.57f; settings::experimental::glow_color[2] = 0.99f; settings::experimental::glow_color[3] = 1.f;
		settings::experimental::glow_width = 2.5f;
		settings::experimental::glow_layers = 3;
		settings::experimental::edge_enabled = false;
		settings::experimental::edge_color[0] = 1.f; settings::experimental::edge_color[1] = 1.f; settings::experimental::edge_color[2] = 1.f; settings::experimental::edge_color[3] = 1.f;
		settings::experimental::edge_thickness = 1.f;
		settings::experimental::occlusion_disable = false;
		settings::experimental::occlusion_disable_light = false;
		settings::experimental::occlusion_disable_model = false;
		settings::experimental::occlusion_fastcluster = false;
		settings::visuals::flags = false;
		settings::visuals::flags_state_colour[0] = 1.f; settings::visuals::flags_state_colour[1] = 1.f; settings::visuals::flags_state_colour[2] = 1.f; settings::visuals::flags_state_colour[3] = 1.f;
		settings::visuals::client_box = false;
		settings::visuals::client_box_color[0] = 1.f; settings::visuals::client_box_color[1] = 1.f; settings::visuals::client_box_color[2] = 1.f; settings::visuals::client_box_color[3] = 1.f;
		settings::visuals::client_box_fill = false;
		settings::visuals::client_box_fill_color[0] = 0.2f; settings::visuals::client_box_fill_color[1] = 0.2f; settings::visuals::client_box_fill_color[2] = 0.2f; settings::visuals::client_box_fill_color[3] = 0.3f;
		settings::visuals::client_name = false;
		settings::visuals::client_avatar = false;
		settings::visuals::client_name_color[0] = 1.f; settings::visuals::client_name_color[1] = 1.f; settings::visuals::client_name_color[2] = 1.f; settings::visuals::client_name_color[3] = 1.f;
		settings::visuals::client_healthbar = false;
		settings::visuals::client_healthbar_color[0] = 0.f; settings::visuals::client_healthbar_color[1] = 1.f; settings::visuals::client_healthbar_color[2] = 0.f; settings::visuals::client_healthbar_color[3] = 1.f;
		settings::visuals::client_health_percent = false;
		settings::visuals::client_health_percent_color[0] = 1.f; settings::visuals::client_health_percent_color[1] = 1.f; settings::visuals::client_health_percent_color[2] = 1.f; settings::visuals::client_health_percent_color[3] = 1.f;
		settings::visuals::client_armorbar = false;
		settings::visuals::client_armorbar_color[0] = 0.275f; settings::visuals::client_armorbar_color[1] = 0.627f; settings::visuals::client_armorbar_color[2] = 1.f; settings::visuals::client_armorbar_color[3] = 1.f;
		settings::visuals::client_distance = false;
		settings::visuals::client_distance_color[0] = 1.f; settings::visuals::client_distance_color[1] = 1.f; settings::visuals::client_distance_color[2] = 1.f; settings::visuals::client_distance_color[3] = 1.f;
		settings::visuals::client_tool = false;
		settings::visuals::client_tool_color[0] = 1.f; settings::visuals::client_tool_color[1] = 1.f; settings::visuals::client_tool_color[2] = 1.f; settings::visuals::client_tool_color[3] = 1.f;
		settings::visuals::client_chams = false;
		settings::visuals::client_chams_fill_color[0] = 1.f; settings::visuals::client_chams_fill_color[1] = 0.f; settings::visuals::client_chams_fill_color[2] = 0.f; settings::visuals::client_chams_fill_color[3] = 0.5f;
		settings::visuals::client_chams_outline_color[0] = 1.f; settings::visuals::client_chams_outline_color[1] = 1.f; settings::visuals::client_chams_outline_color[2] = 1.f; settings::visuals::client_chams_outline_color[3] = 1.f;
		settings::visuals::client_flags = false;
		settings::visuals::client_flags_state_colour[0] = 1.f; settings::visuals::client_flags_state_colour[1] = 1.f; settings::visuals::client_flags_state_colour[2] = 1.f; settings::visuals::client_flags_state_colour[3] = 1.f;
		settings::visuals::esp_preview_auto_rotate = false;
		settings::visuals::debug_wallcheck = false;
		settings::visuals::view_hitbox = false;
		settings::visuals::view_hitbox_color[0] = 1.f; settings::visuals::view_hitbox_color[1] = 0.f; settings::visuals::view_hitbox_color[2] = 0.f; settings::visuals::view_hitbox_color[3] = 1.f;
		settings::visuals::fade_in_speed = 5.0f;
		settings::visuals::fade_out_speed = 5.0f;
		settings::visuals::client_headless = false;
		settings::visuals::client_korblox = false;

		settings::movement::speedhack::enabled = false;
		settings::movement::speedhack::mode = 0;
		settings::movement::speedhack::speed = 50.0f;
		settings::movement::speedhack::keybind = 0;
		settings::movement::speedhack::activation_mode = 1;

		settings::movement::jumphack::enabled = false;
		settings::movement::jumphack::value = 50.0f;
		settings::movement::jumphack::keybind = 0;
		settings::movement::jumphack::activation_mode = 1;

		settings::movement::flyhack::enabled = false;
		settings::movement::flyhack::mode = 0;
		settings::movement::flyhack::speed = 50.0f;
		settings::movement::flyhack::keybind = 0;
		settings::movement::flyhack::activation_mode = 1;

		settings::movement::tickrate::enabled = false;
		settings::movement::tickrate::value = 240.0f;

		settings::movement::orbit::enabled = false;
		settings::movement::orbit::orbit_type = 0;
		settings::movement::orbit::speed = 30.0f;
		settings::movement::orbit::radius = 10.0f;
		settings::movement::orbit::height_offset = 10.0f;
		settings::movement::orbit::spectate_target = false;

		settings::lighting::fog::enabled = false;
		settings::lighting::fog::fog_start = 0.0f;
		settings::lighting::fog::fog_end = 500.0f;
		settings::lighting::fog::fog_r = 0.75f;
		settings::lighting::fog::fog_g = 0.75f;
		settings::lighting::fog::fog_b = 0.75f;

		settings::lighting::exposure::enabled = false;
		settings::lighting::exposure::exposure = 0.0f;
		settings::lighting::shadows::disable = false;

		settings::lighting::clocktime::enabled = false;
		settings::lighting::clocktime::clock_time = 12.0f;

		settings::lighting::world::brightness_enabled = false;
		settings::lighting::world::brightness_value = 1.0f;
		settings::lighting::world::ambient_enabled = false;
		settings::lighting::world::ambient_r = 1.0f;
		settings::lighting::world::ambient_g = 1.0f;
		settings::lighting::world::ambient_b = 1.0f;
		settings::lighting::world::outdoor_ambient_enabled = false;
		settings::lighting::world::outdoor_ambient_r = 1.0f;
		settings::lighting::world::outdoor_ambient_g = 1.0f;
		settings::lighting::world::outdoor_ambient_b = 1.0f;
		settings::lighting::world::colorshift_top_enabled = false;
		settings::lighting::world::colorshift_top_r = 0.0f;
		settings::lighting::world::colorshift_top_g = 0.0f;
		settings::lighting::world::colorshift_top_b = 0.0f;
		settings::lighting::world::colorshift_bottom_enabled = false;
		settings::lighting::world::colorshift_bottom_r = 0.0f;
		settings::lighting::world::colorshift_bottom_g = 0.0f;
		settings::lighting::world::colorshift_bottom_b = 0.0f;
		settings::lighting::world::sky_enabled = false;
		settings::lighting::world::skybox_preset = 0;
		settings::lighting::world::stars_enabled = false;
		settings::lighting::world::star_count = 3000;
		settings::lighting::world::sun_texture_enabled = false;
		settings::lighting::world::sun_texture.clear();
		settings::lighting::world::moon_texture_enabled = false;
		settings::lighting::world::moon_texture.clear();
		settings::lighting::world::reapply_interval = 1.0f;

		settings::arm_modifier::enabled = false;
		settings::arm_modifier::material = 0;
		settings::arm_modifier::color[0] = 1.0f;
		settings::arm_modifier::color[1] = 1.0f;
		settings::arm_modifier::color[2] = 1.0f;
		settings::arm_modifier::color[3] = 1.0f;

		settings::lua_editor::current_file.clear();

	}

	bool load_config(const std::string& name)
	{
		std::string path = get_config_path(name);
		if (path.empty() || !std::filesystem::exists(path))
			return false;

		std::ifstream file(path);
		if (!file.is_open())
			return false;

		std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		file.close();

		reset_to_defaults();

		std::string menu_section = extract_section(json, "menu");
		std::string matcha_section = extract_section(json, "matcha");
		std::string aimbot_section = extract_section(json, "aimbot");
		std::string silentaim_section = extract_section(json, "silentaim");
		std::string rage_section = extract_section(json, "rage");
		std::string visuals_section = extract_section(json, "visuals");
		std::string movement_section = extract_section(json, "movement");
		std::string exploits_section = extract_section(json, "exploits");
		std::string lighting_section = extract_section(json, "lighting");
		std::string client_section = extract_section(json, "client");
		std::string triggerbot_section = extract_section(json, "triggerbot");
		std::string humanization_section = extract_section(json, "humanization");
		std::string antifling_section = extract_section(json, "antifling");
		std::string teleport_section = extract_section(json, "teleport");
		std::string watermark_section = extract_section(json, "watermark");
		std::string bladeball_section = extract_section(json, "bladeball");

		std::string speedhack_section = extract_section(movement_section, "speedhack");
		std::string flyhack_section = extract_section(movement_section, "flyhack");
		std::string tickrate_section = extract_section(movement_section, "tickrate");
		std::string gravity_section = extract_section(movement_section, "gravity");
		std::string orbit_section = extract_section(movement_section, "orbit");
		std::string jumphack_section = extract_section(movement_section, "jumphack");
		std::string freecam_section = extract_section(movement_section, "freecam");
		std::string fog_section = extract_section(lighting_section, "fog");
		std::string exposure_section = extract_section(lighting_section, "exposure");
		std::string shadows_section = extract_section(lighting_section, "shadows");
		std::string clocktime_section = extract_section(lighting_section, "clocktime");
		std::string world_section = extract_section(lighting_section, "world");
		std::string lua_editor_section = extract_section(json, "lua_editor");
		std::string arm_modifier_section = extract_section(json, "arm_modifier");
		std::string auth_section = extract_section(json, "auth");

		if (!menu_section.empty())
		{
			std::string menu_keybind_str = read_string(menu_section, "menu_keybind", "");
			if (!menu_keybind_str.empty())
			{
				settings::menu::menu_keybind = key_name_to_code(menu_keybind_str);
			}
			else
			{
				settings::menu::menu_keybind = read_int(menu_section, "menu_keybind", settings::menu::menu_keybind);
			}
			settings::menu::menu_keybind_activation_mode = read_int(menu_section, "menu_keybind_activation_mode", settings::menu::menu_keybind_activation_mode);
			settings::menu::watermark = read_bool(menu_section, "watermark", settings::menu::watermark);
			settings::menu::streamproof = read_bool(menu_section, "streamproof", settings::menu::streamproof);
			settings::menu::vsync = read_bool(menu_section, "vsync", settings::menu::vsync);
			settings::menu::performance_mode = read_bool(menu_section, "performance_mode", settings::menu::performance_mode);
			settings::menu::hide_console = read_bool(menu_section, "hide_console", settings::menu::hide_console);
			read_color(menu_section, "titan_accent", settings::menu::titan_accent);
			settings::menu::titan_show_tuning = read_bool(menu_section, "titan_show_tuning", settings::menu::titan_show_tuning);
			settings::menu::titan_show_logo = read_bool(menu_section, "titan_show_logo", settings::menu::titan_show_logo);
			settings::menu::titan_glow = read_bool(menu_section, "titan_glow", settings::menu::titan_glow);
			read_color(menu_section, "titan_glow_color", settings::menu::titan_glow_color);
			settings::menu::titan_glow_speed = read_float(menu_section, "titan_glow_speed", settings::menu::titan_glow_speed);
			settings::menu::titan_glow_strength = read_float(menu_section, "titan_glow_strength", settings::menu::titan_glow_strength);
			settings::menu::titan_glow_width = read_float(menu_section, "titan_glow_width", settings::menu::titan_glow_width);
			settings::menu::titan_glow_size = read_float(menu_section, "titan_glow_size", settings::menu::titan_glow_size);
			settings::menu::titan_glow_amount = read_float(menu_section, "titan_glow_amount", settings::menu::titan_glow_amount);
			settings::menu::titan_anim_title = read_bool(menu_section, "titan_anim_title", settings::menu::titan_anim_title);
			settings::menu::titan_anim_intensity = read_float(menu_section, "titan_anim_intensity", settings::menu::titan_anim_intensity);
			settings::menu::titan_anim_tempo = read_float(menu_section, "titan_anim_tempo", settings::menu::titan_anim_tempo);
			settings::menu::titan_anim_spacing = read_float(menu_section, "titan_anim_spacing", settings::menu::titan_anim_spacing);
		}

		if (!matcha_section.empty())
		{
			auto& u = settings::matcha::ui;
			auto mi = [&](const char* n, int& v) { v = read_int(matcha_section, n, v); };
			auto mb = [&](const char* n, bool& v) { v = read_bool(matcha_section, n, v); };
			auto mf = [&](const char* n, float& v) { v = read_float(matcha_section, n, v); };
			mi("aimSub", u.aimSub); mb("aimEnabled", u.aimEnabled); mi("aimKey", u.aimKey);
			mb("aimTeam", u.aimTeam); mb("aimVisible", u.aimVisible); mb("aimHealth", u.aimHealth); mb("aimSticky", u.aimSticky);
			mf("aimDistance", u.aimDistance); mf("aimSens", u.aimSens);
			mi("aimPart", u.aimPart); mi("aimType", u.aimType); mi("rageType", u.rageType); mb("rage", u.rage);
			mb("predEnabled", u.predEnabled); mb("predAuto", u.predAuto); mf("predX", u.predX); mf("predY", u.predY);
			mb("smoothEnabled", u.smoothEnabled); mf("smoothX", u.smoothX); mf("smoothY", u.smoothY); mi("smoothStyle", u.smoothStyle);
			mb("fovShow", u.fovShow); mb("fovFilled", u.fovFilled); mb("fovDynamic", u.fovDynamic); mf("fovRadius", u.fovRadius); mf("fovSides", u.fovSides);
			mi("silentSub", u.silentSub); mb("silentEnabled", u.silentEnabled); mi("silentKey", u.silentKey);
			mb("silentTeam", u.silentTeam); mb("silentVisible", u.silentVisible); mb("silentHealth", u.silentHealth); mb("silentSticky", u.silentSticky);
			mf("silentDistance", u.silentDistance); mi("silentPart", u.silentPart); mi("silentMethod", u.silentMethod);
			mb("silentPred", u.silentPred); mf("silentPredX", u.silentPredX); mf("silentPredY", u.silentPredY); mb("silentFovShow", u.silentFovShow); mf("silentFov", u.silentFov);
			mb("trigEnabled", u.trigEnabled); mi("trigKey", u.trigKey); mb("trigVisible", u.trigVisible); mb("trigTeam", u.trigTeam);
			mf("trigHitbox", u.trigHitbox); mf("trigDelay", u.trigDelay); mf("trigRelease", u.trigRelease); mb("resolver", u.resolver);
			mi("espSub", u.espSub); mb("espEnabled", u.espEnabled); mi("espKey", u.espKey);
			mb("espBox", u.espBox); mb("espName", u.espName); mb("espHealth", u.espHealth); mb("espDist", u.espDist); mb("espTracers", u.espTracers); mb("espTeam", u.espTeam);
			mi("espBoxType", u.espBoxType); mi("espTracerOrigin", u.espTracerOrigin); mf("espMaxDist", u.espMaxDist);
			mb("chams", u.chams); mb("chamsVisible", u.chamsVisible); mi("chamsMat", u.chamsMat); mf("chamsFill", u.chamsFill);
			mb("xhair", u.xhair); mf("xhairSize", u.xhairSize); mf("xhairGap", u.xhairGap); mf("xhairThick", u.xhairThick);
			mb("radar", u.radar); mf("radarRange", u.radarRange);
			mb("fullbright", u.fullbright); mb("noFog", u.noFog); mb("noShadows", u.noShadows);
			mf("timeOfDay", u.timeOfDay); mf("brightness", u.brightness); mi("skybox", u.skybox);
			mf("camFov", u.camFov); mb("thirdPerson", u.thirdPerson); mi("thirdKey", u.thirdKey); mf("zoom", u.zoom);
			mb("speed", u.speed); mi("speedKey", u.speedKey); mf("walkSpeed", u.walkSpeed); mf("jumpPower", u.jumpPower);
			mb("fly", u.fly); mi("flyKey", u.flyKey); mf("flySpeed", u.flySpeed);
			mb("noclip", u.noclip); mi("noclipKey", u.noclipKey); mb("infJump", u.infJump); mb("antiAfk", u.antiAfk); mb("autoRespawn", u.autoRespawn);
			mi("menuKey", u.menuKey); mb("watermark", u.watermark); mb("keybindList", u.keybindList); mb("streamproof", u.streamproof); mb("vsync", u.vsync);
			mf("fpsCap", u.fpsCap); mi("dpi", u.dpi); mi("config", u.config); mb("autoload", u.autoload);
			mb("npcAim", u.npcAim); mb("npcEsp", u.npcEsp); mb("npcHealth", u.npcHealth); mf("npcDist", u.npcDist);
			mb("teamsUse", u.teamsUse); mb("teamsFriends", u.teamsFriends); mi("teamsMode", u.teamsMode);
		}

		if (!aimbot_section.empty())
		{
			settings::aimbot::enabled = read_bool(aimbot_section, "enabled", settings::aimbot::enabled);
			settings::aimbot::keybind = read_int(aimbot_section, "keybind", settings::aimbot::keybind);
			settings::aimbot::activation_mode = read_int(aimbot_section, "activation_mode", settings::aimbot::activation_mode);
			settings::aimbot::mode = read_int(aimbot_section, "mode", settings::aimbot::mode);
			settings::aimbot::target_part = read_int(aimbot_section, "target_part", settings::aimbot::target_part);
			settings::aimbot::fov = read_float(aimbot_section, "fov", settings::aimbot::fov);
			settings::aimbot::use_fov = read_bool(aimbot_section, "use_fov", settings::aimbot::use_fov);
			settings::aimbot::draw_fov = read_bool(aimbot_section, "draw_fov", settings::aimbot::draw_fov);
			read_color(aimbot_section, "fov_circle_colour", settings::aimbot::fov_circle_colour);
			read_color(aimbot_section, "fov_outline_colour", settings::aimbot::fov_outline_colour);
			settings::aimbot::smoothing = read_bool(aimbot_section, "smoothing", settings::aimbot::smoothing);
			settings::aimbot::smoothingx = read_float(aimbot_section, "smoothingx", settings::aimbot::smoothingx);
			settings::aimbot::smoothingy = read_float(aimbot_section, "smoothingy", settings::aimbot::smoothingy);
			settings::aimbot::smoothing_style = read_int(aimbot_section, "smoothing_style", settings::aimbot::smoothing_style);
			settings::aimbot::enable_prediction = read_bool(aimbot_section, "enable_prediction", settings::aimbot::enable_prediction);
			settings::aimbot::prediction_x = read_float(aimbot_section, "prediction_x", settings::aimbot::prediction_x);
			settings::aimbot::prediction_y = read_float(aimbot_section, "prediction_y", settings::aimbot::prediction_y);
			settings::aimbot::air_part_enabled = read_bool(aimbot_section, "air_part_enabled", settings::aimbot::air_part_enabled);
			settings::aimbot::air_part = read_int(aimbot_section, "air_part", settings::aimbot::air_part);
			settings::aimbot::air_prediction_enabled = read_bool(aimbot_section, "air_prediction_enabled", settings::aimbot::air_prediction_enabled);
			settings::aimbot::air_prediction_x = read_float(aimbot_section, "air_prediction_x", settings::aimbot::air_prediction_x);
			settings::aimbot::air_prediction_y = read_float(aimbot_section, "air_prediction_y", settings::aimbot::air_prediction_y);
			settings::aimbot::teamcheck = read_bool(aimbot_section, "teamcheck", settings::aimbot::teamcheck);
			settings::aimbot::knock_check = read_bool(aimbot_section, "knock_check", settings::aimbot::knock_check);
			settings::aimbot::sticky_aim = read_bool(aimbot_section, "sticky_aim", settings::aimbot::sticky_aim);
			settings::aimbot::health_check_enabled = read_bool(aimbot_section, "health_check_enabled", settings::aimbot::health_check_enabled);
			settings::aimbot::min_health = read_float(aimbot_section, "min_health", settings::aimbot::min_health);
			settings::aimbot::offset_enabled = read_bool(aimbot_section, "offset_enabled", settings::aimbot::offset_enabled);
			settings::aimbot::offset_x = read_float(aimbot_section, "offset_x", settings::aimbot::offset_x);
			settings::aimbot::offset_y = read_float(aimbot_section, "offset_y", settings::aimbot::offset_y);
		}

		if (!silentaim_section.empty())
		{
			settings::silentaim::enabled = read_bool(silentaim_section, "enabled", settings::silentaim::enabled);
			settings::silentaim::keybind = read_int(silentaim_section, "keybind", settings::silentaim::keybind);
			settings::silentaim::activation_mode = read_int(silentaim_section, "activation_mode", settings::silentaim::activation_mode);
			settings::silentaim::target_part = read_int(silentaim_section, "target_part", settings::silentaim::target_part);
			settings::silentaim::fov = read_float(silentaim_section, "fov", settings::silentaim::fov);
			settings::silentaim::use_fov = read_bool(silentaim_section, "use_fov", settings::silentaim::use_fov);
			settings::silentaim::draw_fov = read_bool(silentaim_section, "draw_fov", settings::silentaim::draw_fov);
			settings::silentaim::attach_fov_to_target = read_bool(silentaim_section, "attach_fov_to_target", settings::silentaim::attach_fov_to_target);
			read_color(silentaim_section, "fov_circle_colour", settings::silentaim::fov_circle_colour);
			read_color(silentaim_section, "fov_outline_colour", settings::silentaim::fov_outline_colour);
settings::silentaim::enable_prediction = read_bool(silentaim_section, "enable_prediction", settings::silentaim::enable_prediction);
			settings::silentaim::prediction_x = read_float(silentaim_section, "prediction_x", settings::silentaim::prediction_x);
			settings::silentaim::prediction_y = read_float(silentaim_section, "prediction_y", settings::silentaim::prediction_y);
			settings::silentaim::use_aimbot_target = read_bool(silentaim_section, "use_aimbot_target", settings::silentaim::use_aimbot_target);
			settings::silentaim::raycast_enabled = read_bool(silentaim_section, "raycast_enabled", settings::silentaim::raycast_enabled);
			settings::silentaim::raycast_wallbang = read_bool(silentaim_section, "raycast_wallbang", settings::silentaim::raycast_wallbang);
			settings::silentaim::raycast_wallbang_strength = read_float(silentaim_section, "raycast_wallbang_strength", settings::silentaim::raycast_wallbang_strength);
			settings::silentaim::raycast_hitchance = read_int(silentaim_section, "raycast_hitchance", settings::silentaim::raycast_hitchance);
			settings::silentaim::raycast_target_hold_ms = read_int(silentaim_section, "raycast_target_hold_ms", settings::silentaim::raycast_target_hold_ms);
			settings::silentaim::raycast_no_spread = read_bool(silentaim_section, "raycast_no_spread", settings::silentaim::raycast_no_spread);
			settings::silentaim::raycast_show_status = read_bool(silentaim_section, "raycast_show_status", settings::silentaim::raycast_show_status);
			settings::silentaim::raycast_force_center = read_bool(silentaim_section, "raycast_force_center", settings::silentaim::raycast_force_center);
			settings::norecoil::enabled = read_bool(silentaim_section, "norecoil_enabled", settings::norecoil::enabled);
			settings::norecoil::strength = read_float(silentaim_section, "norecoil_strength", settings::norecoil::strength);
			settings::norecoil::mode = read_int(silentaim_section, "norecoil_mode", settings::norecoil::mode);
			settings::norecoil::only_while_firing = read_bool(silentaim_section, "norecoil_only_while_firing", settings::norecoil::only_while_firing);
			settings::silentaim::head_offset = read_float(silentaim_section, "head_offset", settings::silentaim::head_offset);
			settings::silentaim::teamcheck = read_bool(silentaim_section, "teamcheck", settings::silentaim::teamcheck);
			settings::silentaim::guncheck = read_bool(silentaim_section, "guncheck", settings::silentaim::guncheck);
			settings::silentaim::knock_check = read_bool(silentaim_section, "knock_check", settings::silentaim::knock_check);
			settings::silentaim::target_npcs = read_bool(silentaim_section, "target_npcs", settings::silentaim::target_npcs);
			settings::silentaim::ignore_team_on_npcs = read_bool(silentaim_section, "ignore_team_on_npcs", settings::silentaim::ignore_team_on_npcs);
			settings::silentaim::priorities = read_int(silentaim_section, "priorities", settings::silentaim::priorities);
			settings::silentaim::health_check_enabled = read_bool(silentaim_section, "health_check_enabled", settings::silentaim::health_check_enabled);
			settings::silentaim::min_health = read_float(silentaim_section, "min_health", settings::silentaim::min_health);
			settings::silentaim::draw_target_dot = read_bool(silentaim_section, "draw_target_dot", settings::silentaim::draw_target_dot);
			read_color(silentaim_section, "target_dot_color", settings::silentaim::target_dot_color);
			settings::silentaim::target_dot_size = read_float(silentaim_section, "target_dot_size", settings::silentaim::target_dot_size);
			settings::silentaim::draw_snap_line = read_bool(silentaim_section, "draw_snap_line", settings::silentaim::draw_snap_line);
			read_color(silentaim_section, "snap_line_color", settings::silentaim::snap_line_color);
		}

		if (!rage_section.empty())
		{
			settings::rage::hitsounds = read_bool(rage_section, "hitsounds", settings::rage::hitsounds);
			settings::rage::hitsound_type = read_int(rage_section, "hitsound_type", settings::rage::hitsound_type);
			settings::rage::hitsound_method = read_int(rage_section, "hitsound_method", settings::rage::hitsound_method);
			settings::rage::rapidfire = read_bool(rage_section, "rapidfire", settings::rage::rapidfire);
			settings::rage::noclip = read_bool(rage_section, "noclip", settings::rage::noclip);
			settings::rage::hit_tracers = read_bool(rage_section, "hit_tracers", settings::rage::hit_tracers);
			read_color(rage_section, "hit_tracers_color", settings::rage::hit_tracers_color);
			settings::rage::hit_tracers_duration = read_float(rage_section, "hit_tracers_duration", settings::rage::hit_tracers_duration);
		settings::rage::hitlogs::enabled = read_bool(rage_section, "hitlogs_enabled", settings::rage::hitlogs::enabled);
		read_color(rage_section, "hitlogs_color", settings::rage::hitlogs::color);
			settings::rage::hipheight::enabled = read_bool(rage_section, "hipheight_enabled", settings::rage::hipheight::enabled);
			settings::rage::hipheight::height = read_float(rage_section, "hipheight_height", settings::rage::hipheight::height);
			settings::rage::hitbox_expander::enabled = read_bool(rage_section, "hitbox_expander_enabled", settings::rage::hitbox_expander::enabled);
			settings::rage::hitbox_expander::size_x = read_float(rage_section, "hitbox_expander_size_x", settings::rage::hitbox_expander::size_x);
			settings::rage::hitbox_expander::size_y = read_float(rage_section, "hitbox_expander_size_y", settings::rage::hitbox_expander::size_y);
			settings::rage::hitbox_expander::size_z = read_float(rage_section, "hitbox_expander_size_z", settings::rage::hitbox_expander::size_z);
			settings::rage::hitbox_expander::knock_check = read_bool(rage_section, "hitbox_expander_knock_check", settings::rage::hitbox_expander::knock_check);
			settings::rage::spin360::enabled = read_bool(rage_section, "spin360_enabled", settings::rage::spin360::enabled);
			settings::rage::spin360::keybind = read_int(rage_section, "spin360_keybind", settings::rage::spin360::keybind);
			settings::rage::spin360::activation_mode = read_int(rage_section, "spin360_activation_mode", settings::rage::spin360::activation_mode);
			settings::rage::spin360::speed = read_float(rage_section, "spin360_speed", settings::rage::spin360::speed);
		}

		if (!visuals_section.empty())
		{
			settings::visuals::enable_enemies = read_bool(visuals_section, "enable_enemies", settings::visuals::enable_enemies);
			settings::visuals::enable_client = read_bool(visuals_section, "enable_client", settings::visuals::enable_client);
			settings::visuals::box = read_bool(visuals_section, "box", settings::visuals::box);
			settings::visuals::box_type = read_int(visuals_section, "box_type", settings::visuals::box_type);
			read_color(visuals_section, "box_color", settings::visuals::box_color);
			settings::visuals::box_fill = read_bool(visuals_section, "box_fill", settings::visuals::box_fill);
			read_color(visuals_section, "box_fill_color", settings::visuals::box_fill_color);
			settings::visuals::name = read_bool(visuals_section, "name", settings::visuals::name);
			settings::visuals::name_display_type = read_int(visuals_section, "name_display_type", settings::visuals::name_display_type);
			read_color(visuals_section, "name_color", settings::visuals::name_color);
			settings::visuals::healthbar = read_bool(visuals_section, "healthbar", settings::visuals::healthbar);
			read_color(visuals_section, "healthbar_color", settings::visuals::healthbar_color);
			settings::visuals::health_based_healthbar = read_bool(visuals_section, "health_based_healthbar", settings::visuals::health_based_healthbar);
			settings::visuals::health_percent = read_bool(visuals_section, "health_percent", settings::visuals::health_percent);
			read_color(visuals_section, "health_percent_color", settings::visuals::health_percent_color);
			settings::visuals::armorbar = read_bool(visuals_section, "armorbar", settings::visuals::armorbar);
			read_color(visuals_section, "armorbar_color", settings::visuals::armorbar_color);
			settings::visuals::distance = read_bool(visuals_section, "distance", settings::visuals::distance);
			settings::visuals::distance_measurement = read_int(visuals_section, "distance_measurement", settings::visuals::distance_measurement);
			read_color(visuals_section, "distance_color", settings::visuals::distance_color);
			settings::visuals::tool = read_bool(visuals_section, "tool", settings::visuals::tool);
			read_color(visuals_section, "tool_color", settings::visuals::tool_color);
			settings::visuals::esp_font = read_int(visuals_section, "esp_font", settings::visuals::esp_font);
			settings::visuals::chams = read_bool(visuals_section, "chams", settings::visuals::chams);
			settings::visuals::chams_type = read_int(visuals_section, "chams_type", settings::visuals::chams_type);
			read_color(visuals_section, "chams_fill_color", settings::visuals::chams_fill_color);
			read_color(visuals_section, "chams_outline_color", settings::visuals::chams_outline_color);
			settings::visuals::chams_fill_enabled = read_bool(visuals_section, "chams_fill_enabled", settings::visuals::chams_fill_enabled);
			settings::visuals::chams_outline_enabled = read_bool(visuals_section, "chams_outline_enabled", settings::visuals::chams_outline_enabled);
			settings::visuals::native_mode = read_int(visuals_section, "native_mode", settings::visuals::native_mode);
			settings::visuals::native_glow = read_bool(visuals_section, "native_glow", settings::visuals::native_glow);
			read_color(visuals_section, "native_glow_color", settings::visuals::native_glow_color);
			settings::visuals::native_glow_strength = read_float(visuals_section, "native_glow_strength", settings::visuals::native_glow_strength);
			settings::visuals::native_alpha = read_float(visuals_section, "native_alpha", settings::visuals::native_alpha);
			settings::visuals::native_npcs = read_bool(visuals_section, "native_npcs", settings::visuals::native_npcs);
			settings::visuals::native_xray = read_bool(visuals_section, "native_xray", settings::visuals::native_xray);
			settings::experimental::chams_enabled = read_bool(visuals_section, "exp_chams_enabled", settings::experimental::chams_enabled);
			settings::experimental::chams_style = read_int(visuals_section, "exp_chams_style", settings::experimental::chams_style);
			settings::experimental::chams_alpha = read_float(visuals_section, "exp_chams_alpha", settings::experimental::chams_alpha);
			settings::experimental::chams_pulse = read_bool(visuals_section, "exp_chams_pulse", settings::experimental::chams_pulse);
			settings::experimental::pulse_speed = read_float(visuals_section, "exp_pulse_speed", settings::experimental::pulse_speed);
			settings::experimental::glow_strength = read_float(visuals_section, "exp_glow_strength", settings::experimental::glow_strength);
			read_color(visuals_section, "exp_glow_color", settings::experimental::glow_color);
			settings::experimental::glow_width = read_float(visuals_section, "exp_glow_width", settings::experimental::glow_width);
			settings::experimental::glow_layers = read_int(visuals_section, "exp_glow_layers", settings::experimental::glow_layers);
			settings::experimental::edge_enabled = read_bool(visuals_section, "exp_edge_enabled", settings::experimental::edge_enabled);
			read_color(visuals_section, "exp_edge_color", settings::experimental::edge_color);
			settings::experimental::edge_thickness = read_float(visuals_section, "exp_edge_thickness", settings::experimental::edge_thickness);
			settings::experimental::occlusion_disable = read_bool(visuals_section, "exp_occlusion_disable", settings::experimental::occlusion_disable);
			settings::experimental::occlusion_disable_light = read_bool(visuals_section, "exp_occlusion_light", settings::experimental::occlusion_disable_light);
			settings::experimental::occlusion_disable_model = read_bool(visuals_section, "exp_occlusion_model", settings::experimental::occlusion_disable_model);
			settings::experimental::occlusion_fastcluster = read_bool(visuals_section, "exp_occlusion_fastcluster", settings::experimental::occlusion_fastcluster);
			settings::visuals::target_warning_icon = read_bool(visuals_section, "target_warning_icon", settings::visuals::target_warning_icon);
			settings::visuals::flags = read_bool(visuals_section, "flags", settings::visuals::flags);
			read_color(visuals_section, "flags_state_colour", settings::visuals::flags_state_colour);
			settings::visuals::blend = read_bool(visuals_section, "blend", settings::visuals::blend);
			read_color(visuals_section, "name_color_blend_start", settings::visuals::name_color_blend_start);
			read_color(visuals_section, "name_color_blend_end", settings::visuals::name_color_blend_end);
			read_color(visuals_section, "colorblend_start", settings::visuals::name_color_blend_start);
			read_color(visuals_section, "colorblend_end", settings::visuals::name_color_blend_end);

			{
				bool old_blend_name = read_bool(visuals_section, "blend_name", false);
				if (old_blend_name && !settings::visuals::blend)
					settings::visuals::blend = true;
			}

			settings::visuals::client_box = read_bool(visuals_section, "client_box", settings::visuals::client_box);
			read_color(visuals_section, "client_box_color", settings::visuals::client_box_color);
			settings::visuals::client_box_fill = read_bool(visuals_section, "client_box_fill", settings::visuals::client_box_fill);
			read_color(visuals_section, "client_box_fill_color", settings::visuals::client_box_fill_color);
			settings::visuals::client_name = read_bool(visuals_section, "client_name", settings::visuals::client_name);
			settings::visuals::client_avatar = read_bool(visuals_section, "client_avatar", settings::visuals::client_avatar);
			read_color(visuals_section, "client_name_color", settings::visuals::client_name_color);
			settings::visuals::client_healthbar = read_bool(visuals_section, "client_healthbar", settings::visuals::client_healthbar);
			read_color(visuals_section, "client_healthbar_color", settings::visuals::client_healthbar_color);
			settings::visuals::client_health_percent = read_bool(visuals_section, "client_health_percent", settings::visuals::client_health_percent);
			read_color(visuals_section, "client_health_percent_color", settings::visuals::client_health_percent_color);
			settings::visuals::client_armorbar = read_bool(visuals_section, "client_armorbar", settings::visuals::client_armorbar);
			read_color(visuals_section, "client_armorbar_color", settings::visuals::client_armorbar_color);
			settings::visuals::client_distance = read_bool(visuals_section, "client_distance", settings::visuals::client_distance);
			read_color(visuals_section, "client_distance_color", settings::visuals::client_distance_color);
			settings::visuals::client_tool = read_bool(visuals_section, "client_tool", settings::visuals::client_tool);
			read_color(visuals_section, "client_tool_color", settings::visuals::client_tool_color);
			settings::visuals::client_chams = read_bool(visuals_section, "client_chams", settings::visuals::client_chams);
			read_color(visuals_section, "client_chams_fill_color", settings::visuals::client_chams_fill_color);
			read_color(visuals_section, "client_chams_outline_color", settings::visuals::client_chams_outline_color);
			settings::visuals::client_flags = read_bool(visuals_section, "client_flags", settings::visuals::client_flags);
			read_color(visuals_section, "client_flags_state_colour", settings::visuals::client_flags_state_colour);
			settings::visuals::client_headless = read_bool(visuals_section, "client_headless", settings::visuals::client_headless);
			settings::visuals::client_korblox = read_bool(visuals_section, "client_korblox", settings::visuals::client_korblox);
			settings::visuals::esp_preview_auto_rotate = read_bool(visuals_section, "esp_preview_auto_rotate", settings::visuals::esp_preview_auto_rotate);
			settings::visuals::debug_wallcheck = read_bool(visuals_section, "debug_wallcheck", settings::visuals::debug_wallcheck);
			settings::visuals::view_hitbox = read_bool(visuals_section, "view_hitbox", settings::visuals::view_hitbox);
			read_color(visuals_section, "view_hitbox_color", settings::visuals::view_hitbox_color);
			settings::visuals::fade_in_speed = read_float(visuals_section, "fade_in_speed", settings::visuals::fade_in_speed);
			settings::visuals::fade_out_speed = read_float(visuals_section, "fade_out_speed", settings::visuals::fade_out_speed);
			settings::visuals::radar_enabled = read_bool(visuals_section, "radar_enabled", settings::visuals::radar_enabled);
			settings::visuals::radar_size = read_float(visuals_section, "radar_size", settings::visuals::radar_size);
			settings::visuals::avatar = read_bool(visuals_section, "avatar", settings::visuals::avatar);
			settings::visuals::knock_check = read_bool(visuals_section, "knock_check", settings::visuals::knock_check);
			settings::visuals::teamcheck = read_bool(visuals_section, "teamcheck", settings::visuals::teamcheck);
			settings::visuals::ignore_whitelisted = read_bool(visuals_section, "ignore_whitelisted", settings::visuals::ignore_whitelisted);
			settings::visuals::max_distance_enabled = read_bool(visuals_section, "max_distance_enabled", settings::visuals::max_distance_enabled);
			settings::visuals::max_distance = read_float(visuals_section, "max_distance", settings::visuals::max_distance);
			settings::visuals::hit_tracers_method = read_int(visuals_section, "hit_tracers_method", settings::visuals::hit_tracers_method);
			settings::visuals::skeleton = read_bool(visuals_section, "skeleton", settings::visuals::skeleton);
			read_color(visuals_section, "skeleton_color", settings::visuals::skeleton_color);
			settings::visuals::offscreen_arrows = read_bool(visuals_section, "offscreen_arrows", settings::visuals::offscreen_arrows);
			read_color(visuals_section, "offscreen_arrows_color", settings::visuals::offscreen_arrows_color);
			settings::visuals::offscreen_arrows_distance = read_float(visuals_section, "offscreen_arrows_distance", settings::visuals::offscreen_arrows_distance);
			settings::visuals::offscreen_arrows_size = read_float(visuals_section, "offscreen_arrows_size", settings::visuals::offscreen_arrows_size);
			settings::visuals::item_esp = read_bool(visuals_section, "item_esp", settings::visuals::item_esp);
			read_color(visuals_section, "item_esp_color", settings::visuals::item_esp_color);
			settings::visuals::item_esp_max_distance = read_float(visuals_section, "item_esp_max_distance", settings::visuals::item_esp_max_distance);
			settings::visuals::npc_esp = read_bool(visuals_section, "npc_esp", settings::visuals::npc_esp);
			read_color(visuals_section, "npc_esp_color", settings::visuals::npc_esp_color);
			settings::visuals::npc_esp_max_distance = read_float(visuals_section, "npc_esp_max_distance", settings::visuals::npc_esp_max_distance);
		}

		if (!speedhack_section.empty())
		{
			settings::movement::speedhack::enabled = read_bool(speedhack_section, "enabled", settings::movement::speedhack::enabled);
			settings::movement::speedhack::mode = read_int(speedhack_section, "mode", settings::movement::speedhack::mode);
			settings::movement::speedhack::speed = read_float(speedhack_section, "speed", settings::movement::speedhack::speed);
			settings::movement::speedhack::keybind = read_int(speedhack_section, "keybind", settings::movement::speedhack::keybind);
			settings::movement::speedhack::activation_mode = read_int(speedhack_section, "activation_mode", settings::movement::speedhack::activation_mode);
		}

		if (!jumphack_section.empty())
		{
			settings::movement::jumphack::enabled = read_bool(jumphack_section, "enabled", settings::movement::jumphack::enabled);
			settings::movement::jumphack::value = read_float(jumphack_section, "value", settings::movement::jumphack::value);
			settings::movement::jumphack::keybind = read_int(jumphack_section, "keybind", settings::movement::jumphack::keybind);
			settings::movement::jumphack::activation_mode = read_int(jumphack_section, "activation_mode", settings::movement::jumphack::activation_mode);
		}

		if (!flyhack_section.empty())
		{
			settings::movement::flyhack::enabled = read_bool(flyhack_section, "enabled", settings::movement::flyhack::enabled);
			settings::movement::flyhack::mode = read_int(flyhack_section, "mode", settings::movement::flyhack::mode);
			settings::movement::flyhack::speed = read_float(flyhack_section, "speed", settings::movement::flyhack::speed);
			settings::movement::flyhack::keybind = read_int(flyhack_section, "keybind", settings::movement::flyhack::keybind);
			settings::movement::flyhack::activation_mode = read_int(flyhack_section, "activation_mode", settings::movement::flyhack::activation_mode);
		}

		if (!tickrate_section.empty())
		{
			settings::movement::tickrate::enabled = read_bool(tickrate_section, "enabled", settings::movement::tickrate::enabled);
			settings::movement::tickrate::value = read_float(tickrate_section, "value", settings::movement::tickrate::value);
		}

		if (!gravity_section.empty())
		{
			settings::movement::gravity::enabled = read_bool(gravity_section, "enabled", settings::movement::gravity::enabled);
			settings::movement::gravity::value = read_float(gravity_section, "value", settings::movement::gravity::value);
		}

		if (!orbit_section.empty())
		{
			settings::movement::orbit::enabled = read_bool(orbit_section, "enabled", settings::movement::orbit::enabled);
			settings::movement::orbit::orbit_type = read_int(orbit_section, "orbit_type", settings::movement::orbit::orbit_type);
			settings::movement::orbit::speed = read_float(orbit_section, "speed", settings::movement::orbit::speed);
			settings::movement::orbit::radius = read_float(orbit_section, "radius", settings::movement::orbit::radius);
			settings::movement::orbit::height_offset = read_float(orbit_section, "height_offset", settings::movement::orbit::height_offset);
			settings::movement::orbit::spectate_target = read_bool(orbit_section, "spectate_target", settings::movement::orbit::spectate_target);
			settings::movement::orbit::randomize = read_bool(orbit_section, "randomize", settings::movement::orbit::randomize);
			settings::movement::orbit::randomize_x = read_float(orbit_section, "randomize_x", settings::movement::orbit::randomize_x);
			settings::movement::orbit::randomize_y = read_float(orbit_section, "randomize_y", settings::movement::orbit::randomize_y);
		}

		if (!freecam_section.empty())
		{
			settings::movement::freecam::enabled = read_bool(freecam_section, "enabled", settings::movement::freecam::enabled);
			settings::movement::freecam::keybind = read_int(freecam_section, "keybind", settings::movement::freecam::keybind);
			settings::movement::freecam::activation_mode = read_int(freecam_section, "activation_mode", settings::movement::freecam::activation_mode);
			settings::movement::freecam::speed = read_float(freecam_section, "speed", settings::movement::freecam::speed);
			settings::movement::freecam::sprint_speed = read_float(freecam_section, "sprint_speed", settings::movement::freecam::sprint_speed);
			settings::movement::freecam::revert_on_disable = read_bool(freecam_section, "revert_on_disable", settings::movement::freecam::revert_on_disable);
		}

		std::string antiafk_section = extract_section(exploits_section, "antiafk");
		if (!antiafk_section.empty())
		{
			settings::exploits::antiafk::enabled = read_bool(antiafk_section, "enabled", settings::exploits::antiafk::enabled);
		}

		std::string displayfps_section = extract_section(exploits_section, "displayfps");
		if (!displayfps_section.empty())
		{
			settings::exploits::displayfps::enabled = read_bool(displayfps_section, "enabled", settings::exploits::displayfps::enabled);
		}

		std::string freezeplayer_section = extract_section(exploits_section, "freezeplayer");
		if (!freezeplayer_section.empty())
		{
			settings::exploits::freezeplayer::enabled = read_bool(freezeplayer_section, "enabled", settings::exploits::freezeplayer::enabled);
			settings::exploits::freezeplayer::keybind = read_int(freezeplayer_section, "keybind", settings::exploits::freezeplayer::keybind);
			settings::exploits::freezeplayer::activation_mode = read_int(freezeplayer_section, "activation_mode", settings::exploits::freezeplayer::activation_mode);
		}

		if (!fog_section.empty())
		{
			settings::lighting::fog::enabled = read_bool(fog_section, "enabled", settings::lighting::fog::enabled);
			settings::lighting::fog::fog_start = read_float(fog_section, "fog_start", settings::lighting::fog::fog_start);
			settings::lighting::fog::fog_end = read_float(fog_section, "fog_end", settings::lighting::fog::fog_end);
			settings::lighting::fog::fog_r = read_float(fog_section, "fog_r", settings::lighting::fog::fog_r);
			settings::lighting::fog::fog_g = read_float(fog_section, "fog_g", settings::lighting::fog::fog_g);
			settings::lighting::fog::fog_b = read_float(fog_section, "fog_b", settings::lighting::fog::fog_b);
		}

		if (!exposure_section.empty())
		{
			settings::lighting::exposure::enabled = read_bool(exposure_section, "enabled", settings::lighting::exposure::enabled);
			settings::lighting::exposure::exposure = read_float(exposure_section, "value", settings::lighting::exposure::exposure);
		}
		if (!shadows_section.empty())
		{
			settings::lighting::shadows::disable = read_bool(shadows_section, "disable", settings::lighting::shadows::disable);
		}

		if (!clocktime_section.empty())
		{
			settings::lighting::clocktime::enabled = read_bool(clocktime_section, "enabled", settings::lighting::clocktime::enabled);
			settings::lighting::clocktime::clock_time = read_float(clocktime_section, "clock_time", settings::lighting::clocktime::clock_time);
		}

		if (!world_section.empty())
		{
			settings::lighting::world::brightness_enabled = read_bool(world_section, "brightness_enabled", settings::lighting::world::brightness_enabled);
			settings::lighting::world::brightness_value = read_float(world_section, "brightness_value", settings::lighting::world::brightness_value);
			settings::lighting::world::ambient_enabled = read_bool(world_section, "ambient_enabled", settings::lighting::world::ambient_enabled);
			settings::lighting::world::ambient_r = read_float(world_section, "ambient_r", settings::lighting::world::ambient_r);
			settings::lighting::world::ambient_g = read_float(world_section, "ambient_g", settings::lighting::world::ambient_g);
			settings::lighting::world::ambient_b = read_float(world_section, "ambient_b", settings::lighting::world::ambient_b);
			settings::lighting::world::outdoor_ambient_enabled = read_bool(world_section, "outdoor_ambient_enabled", settings::lighting::world::outdoor_ambient_enabled);
			settings::lighting::world::outdoor_ambient_r = read_float(world_section, "outdoor_ambient_r", settings::lighting::world::outdoor_ambient_r);
			settings::lighting::world::outdoor_ambient_g = read_float(world_section, "outdoor_ambient_g", settings::lighting::world::outdoor_ambient_g);
			settings::lighting::world::outdoor_ambient_b = read_float(world_section, "outdoor_ambient_b", settings::lighting::world::outdoor_ambient_b);
			settings::lighting::world::colorshift_top_enabled = read_bool(world_section, "colorshift_top_enabled", settings::lighting::world::colorshift_top_enabled);
			settings::lighting::world::colorshift_top_r = read_float(world_section, "colorshift_top_r", settings::lighting::world::colorshift_top_r);
			settings::lighting::world::colorshift_top_g = read_float(world_section, "colorshift_top_g", settings::lighting::world::colorshift_top_g);
			settings::lighting::world::colorshift_top_b = read_float(world_section, "colorshift_top_b", settings::lighting::world::colorshift_top_b);
			settings::lighting::world::colorshift_bottom_enabled = read_bool(world_section, "colorshift_bottom_enabled", settings::lighting::world::colorshift_bottom_enabled);
			settings::lighting::world::colorshift_bottom_r = read_float(world_section, "colorshift_bottom_r", settings::lighting::world::colorshift_bottom_r);
			settings::lighting::world::colorshift_bottom_g = read_float(world_section, "colorshift_bottom_g", settings::lighting::world::colorshift_bottom_g);
			settings::lighting::world::colorshift_bottom_b = read_float(world_section, "colorshift_bottom_b", settings::lighting::world::colorshift_bottom_b);
			settings::lighting::world::sky_enabled = read_bool(world_section, "sky_enabled", settings::lighting::world::sky_enabled);
			settings::lighting::world::skybox_preset = read_int(world_section, "skybox_preset", settings::lighting::world::skybox_preset);
			settings::lighting::world::stars_enabled = read_bool(world_section, "stars_enabled", settings::lighting::world::stars_enabled);
			settings::lighting::world::star_count = read_int(world_section, "star_count", settings::lighting::world::star_count);
			settings::lighting::world::sun_texture_enabled = read_bool(world_section, "sun_texture_enabled", settings::lighting::world::sun_texture_enabled);
			settings::lighting::world::sun_texture = read_string(world_section, "sun_texture", settings::lighting::world::sun_texture);
			settings::lighting::world::moon_texture_enabled = read_bool(world_section, "moon_texture_enabled", settings::lighting::world::moon_texture_enabled);
			settings::lighting::world::moon_texture = read_string(world_section, "moon_texture", settings::lighting::world::moon_texture);
			settings::lighting::world::reapply_interval = read_float(world_section, "reapply_interval", settings::lighting::world::reapply_interval);
		}

		if (!client_section.empty())
		{
			settings::client::fpscaps::enabled = read_bool(client_section, "fpscaps_enabled", settings::client::fpscaps::enabled);
		}

		if (!triggerbot_section.empty())
		{
			settings::triggerbot::enabled = read_bool(triggerbot_section, "enabled", settings::triggerbot::enabled);
			settings::triggerbot::keybind = read_int(triggerbot_section, "keybind", settings::triggerbot::keybind);
			settings::triggerbot::activation_mode = read_int(triggerbot_section, "activation_mode", settings::triggerbot::activation_mode);
			settings::triggerbot::silent = read_bool(triggerbot_section, "silent", settings::triggerbot::silent);
			settings::triggerbot::use_fov = read_bool(triggerbot_section, "use_fov", settings::triggerbot::use_fov);
			settings::triggerbot::fov = read_float(triggerbot_section, "fov", settings::triggerbot::fov);
			settings::triggerbot::min_delay_ms = read_int(triggerbot_section, "min_delay_ms", settings::triggerbot::min_delay_ms);
			settings::triggerbot::max_delay_ms = read_int(triggerbot_section, "max_delay_ms", settings::triggerbot::max_delay_ms);
			settings::triggerbot::teamcheck = read_bool(triggerbot_section, "teamcheck", settings::triggerbot::teamcheck);
			settings::triggerbot::knock_check = read_bool(triggerbot_section, "knock_check", settings::triggerbot::knock_check);
			settings::triggerbot::aimbot_target_only = read_bool(triggerbot_section, "aimbot_target_only", settings::triggerbot::aimbot_target_only);
		}

		if (!humanization_section.empty())
		{
			settings::humanization::enabled = read_bool(humanization_section, "enabled", settings::humanization::enabled);
			settings::humanization::jitter_percent = read_int(humanization_section, "jitter_percent", settings::humanization::jitter_percent);
			settings::humanization::randomize_cadence = read_bool(humanization_section, "randomize_cadence", settings::humanization::randomize_cadence);
		}

		if (!antifling_section.empty())
		{
			settings::antifling::enabled = read_bool(antifling_section, "enabled", settings::antifling::enabled);
		}

		if (!arm_modifier_section.empty())
		{
			settings::arm_modifier::enabled = read_bool(arm_modifier_section, "enabled", settings::arm_modifier::enabled);
			settings::arm_modifier::material = read_int(arm_modifier_section, "material", settings::arm_modifier::material);
			settings::arm_modifier::color[0] = read_float(arm_modifier_section, "color_r", settings::arm_modifier::color[0]);
			settings::arm_modifier::color[1] = read_float(arm_modifier_section, "color_g", settings::arm_modifier::color[1]);
			settings::arm_modifier::color[2] = read_float(arm_modifier_section, "color_b", settings::arm_modifier::color[2]);
			settings::arm_modifier::color[3] = read_float(arm_modifier_section, "color_a", settings::arm_modifier::color[3]);
		}

		if (!lua_editor_section.empty())
		{
			settings::lua_editor::current_file = read_string(lua_editor_section, "current_file", settings::lua_editor::current_file);
		}

		if (!teleport_section.empty())
		{
			settings::teleport::mode = read_int(teleport_section, "mode", settings::teleport::mode);
			settings::teleport::speed = read_float(teleport_section, "speed", settings::teleport::speed);
			settings::teleport::anti_fling = read_bool(teleport_section, "anti_fling", settings::teleport::anti_fling);
			settings::teleport::verify_position = read_bool(teleport_section, "verify_position", settings::teleport::verify_position);
			settings::teleport::verify_threshold = read_float(teleport_section, "verify_threshold", settings::teleport::verify_threshold);
			settings::teleport::click_teleport = read_bool(teleport_section, "click_teleport", settings::teleport::click_teleport);
			settings::teleport::click_teleport_keybind = read_int(teleport_section, "click_teleport_keybind", settings::teleport::click_teleport_keybind);
			settings::teleport::click_teleport_activation_mode = read_int(teleport_section, "click_teleport_activation_mode", settings::teleport::click_teleport_activation_mode);
			settings::teleport::smooth_playerlist_tp = read_bool(teleport_section, "smooth_playerlist_tp", settings::teleport::smooth_playerlist_tp);
		}

		if (!watermark_section.empty())
		{
			settings::watermark::show_cheat_name = read_bool(watermark_section, "show_cheat_name", settings::watermark::show_cheat_name);
			settings::watermark::show_display_name = read_bool(watermark_section, "show_display_name", settings::watermark::show_display_name);
			settings::watermark::show_username = read_bool(watermark_section, "show_username", settings::watermark::show_username);
			settings::watermark::show_fps = read_bool(watermark_section, "show_fps", settings::watermark::show_fps);
			settings::watermark::show_ping = read_bool(watermark_section, "show_ping", settings::watermark::show_ping);
			settings::watermark::show_server_ip = read_bool(watermark_section, "show_server_ip", settings::watermark::show_server_ip);
			settings::watermark::separator_type = read_int(watermark_section, "separator_type", settings::watermark::separator_type);
			read_color(watermark_section, "text_color", settings::watermark::text_color);
			settings::watermark::rainbow = read_bool(watermark_section, "rainbow", settings::watermark::rainbow);
			settings::watermark::rainbow_speed = read_float(watermark_section, "rainbow_speed", settings::watermark::rainbow_speed);
			settings::watermark::pos_x = read_float(watermark_section, "pos_x", settings::watermark::pos_x);
			settings::watermark::pos_y = read_float(watermark_section, "pos_y", settings::watermark::pos_y);
			settings::watermark::pos_initialized = read_bool(watermark_section, "pos_initialized", settings::watermark::pos_initialized);
			settings::watermark::pos_dirty = true;
		}

		if (!bladeball_section.empty())
		{
			settings::bladeball::autoparry = read_bool(bladeball_section, "autoparry", settings::bladeball::autoparry);
			settings::bladeball::clash_mode = read_bool(bladeball_section, "clash_mode", settings::bladeball::clash_mode);
			settings::bladeball::test_mode = read_bool(bladeball_section, "test_mode", settings::bladeball::test_mode);
			settings::bladeball::debug_output = read_bool(bladeball_section, "debug_output", settings::bladeball::debug_output);
			settings::bladeball::parry_distance = read_float(bladeball_section, "parry_distance", settings::bladeball::parry_distance);
			settings::bladeball::esp_lines = read_bool(bladeball_section, "esp_lines", settings::bladeball::esp_lines);
			read_color(bladeball_section, "esp_lines_color", settings::bladeball::esp_lines_color);
			settings::bladeball::draw_parry_dist = read_bool(bladeball_section, "draw_parry_dist", settings::bladeball::draw_parry_dist);
			read_color(bladeball_section, "parry_dist_color", settings::bladeball::parry_dist_color);
			settings::bladeball::predictive_parry = read_bool(bladeball_section, "predictive_parry", settings::bladeball::predictive_parry);
			settings::bladeball::parry_lead_ms = read_float(bladeball_section, "parry_lead_ms", settings::bladeball::parry_lead_ms);
			settings::bladeball::anti_curve = read_bool(bladeball_section, "anti_curve", settings::bladeball::anti_curve);
			settings::bladeball::ball_telemetry = read_bool(bladeball_section, "ball_telemetry", settings::bladeball::ball_telemetry);
			read_color(bladeball_section, "ball_telemetry_color", settings::bladeball::ball_telemetry_color);
			settings::bladeball::emergency_evade = read_bool(bladeball_section, "emergency_evade", settings::bladeball::emergency_evade);
			settings::bladeball::emergency_evade_distance = read_float(bladeball_section, "emergency_evade_distance", settings::bladeball::emergency_evade_distance);
			settings::bladeball::auto_ability = read_bool(bladeball_section, "auto_ability", settings::bladeball::auto_ability);
			settings::bladeball::auto_ability_key = read_int(bladeball_section, "auto_ability_key", settings::bladeball::auto_ability_key);
			settings::bladeball::ping_compensation = read_bool(bladeball_section, "ping_compensation", settings::bladeball::ping_compensation);
			settings::bladeball::ping_estimate = read_float(bladeball_section, "ping_estimate", settings::bladeball::ping_estimate);
		}
		return true;
	}

	bool delete_config(const std::string& name)
	{
		std::string path = get_config_path(name);
		if (path.empty() || !std::filesystem::exists(path))
			return false;

		try
		{
			return std::filesystem::remove(path);
		}
		catch (...)
		{
			return false;
		}
	}

	bool config_exists(const std::string& name)
	{
		std::string path = get_config_path(name);
		return !path.empty() && std::filesystem::exists(path);
	}

	void open_file_location()
	{
		std::string dir = get_config_directory();
		if (!dir.empty() && std::filesystem::exists(dir))
		{
			ShellExecuteA(NULL, "open", dir.c_str(), NULL, NULL, SW_SHOWDEFAULT);
		}
	}
}

void external_config::ensure()
{
	namespace fs = std::filesystem;

	std::string dir = config::get_config_directory();
	fs::create_directories(dir);
	fs::create_directories(fs::path(dir).parent_path() / "external");

	std::string path = (fs::path(dir).parent_path() / "external" / "config.json").string();
	if (!fs::exists(path))
	{
		nlohmann::json j;
		j["cheat_name"] = "vladgay.cc";
		j["autoload_config"] = "";
		j["hide_console"] = false;

		std::ofstream f(path);
		if (f.is_open())
		{
			f << j.dump(4);
			f.close();
		}
	}
}

void external_config::load()
{
	ensure();

	std::string path = (std::filesystem::path(config::get_config_directory()).parent_path() / "external" / "config.json").string();
	std::ifstream f(path);
	if (!f.is_open()) return;

	try
	{
		nlohmann::json j = nlohmann::json::parse(f);

		if (j.contains("cheat_name") && j["cheat_name"].is_string())
			external_config::cheat_name = j["cheat_name"].get<std::string>();
		if (external_config::cheat_name == "zisretard.su")
			external_config::cheat_name = "vladgay.cc";

		if (j.contains("autoload_config") && j["autoload_config"].is_string())
			external_config::autoload_config = j["autoload_config"].get<std::string>();

		if (j.contains("hide_console") && j["hide_console"].is_boolean())
			external_config::hide_console = j["hide_console"].get<bool>();

	}
	catch (...) {}
}

void external_config::save()
{
	ensure();

	std::string path = (std::filesystem::path(config::get_config_directory()).parent_path() / "external" / "config.json").string();
	nlohmann::json j;
	j["cheat_name"] = external_config::cheat_name;
	j["autoload_config"] = external_config::autoload_config;
	j["hide_console"] = external_config::hide_console;

	std::ofstream f(path);
	if (f.is_open())
	{
		f << j.dump(4);
		f.close();
	}
}
