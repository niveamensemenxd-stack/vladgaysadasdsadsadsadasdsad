#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>
#include <deque>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <sdk/sdk.h>
#include <cache/cache.h>
#include <imgui/imgui.h>

namespace settings
{

	namespace aimbot
	{
		inline bool enabled{ false };
		inline int keybind{ 0 };
		inline int activation_mode{ 1 };

		inline int mode{ 1 };

		inline int target_part{ 1 };
		inline bool air_part_enabled{ false };
		inline int air_part{ 1 };

		inline float fov{ 100.f };
		inline bool use_fov{ false };
		inline bool draw_fov{ false };
		inline float fov_circle_colour[4]{ 1.f, 1.f, 1.f, 1.f };
		inline float fov_outline_colour[4]{ 0.f, 0.f, 0.f, 1.f };

		inline bool smoothing{ false };
		inline float smoothingx{ 10.f };
		inline float smoothingy{ 10.f };

		inline bool enable_prediction{ false };
		inline float prediction_x{ 10.f };
		inline float prediction_y{ 10.f };

		inline bool air_prediction_enabled{ false };
		inline float air_prediction_x{ 10.f };
		inline float air_prediction_y{ 10.f };

		inline int smoothing_style{ 0 };

		inline bool teamcheck{ false };
		inline bool knock_check{ false };
		inline bool sticky_aim{ false };

		inline bool health_check_enabled{ false };
		inline float min_health{ 0.0f };

		inline bool offset_enabled{ false };
		inline float offset_x{ 0.0f };
		inline float offset_y{ 0.0f };
	}

	namespace rage
	{
		inline bool hitsounds{ false };
		inline int hitsound_type{ 0 };
		inline int hitsound_method{ 0 };
		inline bool rapidfire{ false };
		inline bool noclip{ false };
		inline bool hit_tracers{ false };
		inline float hit_tracers_color[4]{ 1.0f, 1.0f, 1.0f, 1.0f };
		inline float hit_tracers_duration{ 1.0f };

		namespace hitlogs
		{
			inline bool enabled{ false };
			inline float color[4]{ 1.0f, 1.0f, 1.0f, 1.0f };
		}

		namespace hipheight
		{
			inline bool enabled{ false };
			inline float height{ 2.0f };
		}

		namespace hitbox_expander
		{
			inline bool enabled{ false };
			inline float size_x{ 2.2f };
			inline float size_y{ 2.2f };
			inline float size_z{ 1.2f };
			inline bool knock_check{ false };
		}

		namespace spin360
		{
			inline bool enabled{ false };
			inline int keybind{ 0 };
			inline int activation_mode{ 1 };
			inline float speed{ 10.0f };
		}

		namespace playerlist
		{
			inline bool enabled{ false };
			inline int selected_index{ -1 };
			inline std::uint64_t selected_address{ 0 };
			inline std::string selected_name{};

			inline bool is_spectating{ false };
			inline std::string spectate_target_name{};
			inline std::uint64_t original_camera_subject{ 0 };

			inline math::vector3 saved_position{};
			inline bool has_saved_position{ false };

			inline std::unordered_set<std::string> whitelist{};
		}

		inline bool is_whitelisted(const std::string& name)
		{
			return playerlist::whitelist.count(name) > 0;
		}
	}

	namespace custom_entities
	{
		struct custom_entity_t
		{
			rbx::instance_t instance;
			std::string name;
			std::string container_path;
			float distance = 0.f;
			std::unordered_map<std::string, cache::part_data_t> parts;
			cache::part_data_t root_part;
			cache::part_data_t head;
			bool enabled = true;
		};

		struct custom_container_t
		{
			std::string path;
			std::string name;
			bool enabled = true;
			std::vector<custom_entity_t> entities;
		};

		inline std::vector<custom_container_t> containers;
		inline std::string current_input = "Workspace.Bots";
		inline bool show_custom_entities = false;
		inline bool auto_refresh = false;
		inline float refresh_rate = 0.005f;
	}

	namespace silentaim
	{
		inline bool enabled{ false };
		inline int keybind{ 0 };
		inline int activation_mode{ 1 };

		inline int target_part{ 1 };

		inline float fov{ 100.f };
		inline bool use_fov{ false };
		inline bool draw_fov{ false };
		inline bool attach_fov_to_target{ false };
		inline float fov_circle_colour[4]{ 1.f, 1.f, 1.f, 1.f };
		inline float fov_outline_colour[4]{ 0.f, 0.f, 0.f, 1.f };

		inline bool enable_prediction{ false };
		inline float prediction_x{ 10.f };
		inline float prediction_y{ 10.f };

		inline bool sticky_aim{ false };
		inline bool use_aimbot_target{ false };

		inline bool raycast_enabled{ false };
		inline bool raycast_wallbang{ false };
		inline float raycast_wallbang_strength{ 2.5f };
		inline int   raycast_hitchance{ 100 };
		inline int   raycast_target_hold_ms{ 400 };
		inline bool  raycast_no_spread{ true };
		inline bool  raycast_show_status{ false };
		inline bool  raycast_force_center{ true };
		inline float head_offset{ 0.0f };

		inline bool teamcheck{ false };
		inline bool guncheck{ false };
		inline bool knock_check{ false };
		inline bool target_npcs{ false };
		inline bool ignore_team_on_npcs{ true };

		inline int priorities{ 0 };
		inline bool health_check_enabled{ false };
		inline float min_health{ 0.0f };

		inline bool draw_target_dot{ false };
		inline float target_dot_color[4]{ 1.f, 0.f, 0.f, 1.f };
		inline float target_dot_size{ 4.0f };

		inline bool draw_snap_line{ false };
		inline float snap_line_color[4]{ 1.f, 1.f, 1.f, 1.f };
	}

	namespace norecoil
	{
		inline bool  enabled{ false };
		inline float strength{ 100.0f };
		inline int   mode{ 2 };
		inline bool  only_while_firing{ false };
	}

	namespace triggerbot
	{
		inline bool enabled{ false };
		inline int keybind{ 0 };
		inline int activation_mode{ 1 };
		inline bool silent{ false };
		inline bool use_fov{ false };
		inline float fov{ 100.f };
		inline int min_delay_ms{ 25 };
		inline int max_delay_ms{ 75 };
		inline bool teamcheck{ false };
		inline bool knock_check{ false };
		inline bool aimbot_target_only{ false };
	}

	namespace humanization
	{
		inline bool enabled{ false };
		inline int jitter_percent{ 8 };
		inline bool randomize_cadence{ false };
	}

	namespace antifling
	{
		inline bool enabled{ false };
	}

	namespace teleport
	{
		inline int mode{ 0 };
		inline float speed{ 100.0f };
		inline bool anti_fling{ false };
		inline bool verify_position{ false };
		inline float verify_threshold{ 6.0f };
		inline bool click_teleport{ false };
		inline int click_teleport_keybind{ 0 };
		inline int click_teleport_activation_mode{ 1 };
		inline bool smooth_playerlist_tp{ false };
	}

	namespace visuals
	{
		inline bool radar_enabled{ false };
		inline float radar_size{ 0.f };

		inline bool enable_enemies{ false };
		inline bool enable_client{ false };

		inline bool box{ false };
		inline int box_type{ 0 };
		inline float box_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline bool box_fill{ false };
		inline float box_fill_color[4]{ 0.2f, 0.2f, 0.2f, 0.3f };

		inline bool name{ false };
		inline int name_display_type{ 0 };
		inline float name_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline float name_color_blend_start[4]{ 1.f, 1.f, 1.f, 1.f };
		inline float name_color_blend_end[4]{ 0.f, 0.f, 1.f, 1.f };
		inline bool blend{ false };
		inline bool avatar{ false };

		inline bool healthbar{ false };
		inline float healthbar_color[4]{ 0.f, 1.f, 0.f, 1.f };
		inline bool health_based_healthbar{ false };
		inline bool health_percent{ false };
		inline float health_percent_color[4]{ 1.f, 1.f, 1.f, 1.f };

		inline bool armorbar{ false };
		inline float armorbar_color[4]{ 0.275f, 0.627f, 1.f, 1.f };

		inline bool distance{ false };
		inline int distance_measurement{ 0 };
		inline float distance_color[4]{ 1.f, 1.f, 1.f, 1.f };

		inline bool tool{ false };
		inline float tool_color[4]{ 1.f, 1.f, 1.f, 1.f };

		inline int esp_font{ 0 };
		inline bool chams{ false };
		inline int chams_type{ 1 };
		inline float chams_fill_color[4]{ 1.f, 0.f, 0.f, 0.5f };
		inline float chams_outline_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline bool chams_fill_enabled{ false };
		inline bool chams_outline_enabled{ false };

		// native D3D11 chams (overlay device, custom HLSL)
		inline int native_mode{ 0 };
		inline bool native_glow{ false };
		inline float native_glow_color[4]{ 1.f, 1.f, 1.f, 0.35f };
		inline float native_glow_strength{ 1.f };
		inline float native_alpha{ 1.f };
		inline bool native_npcs{ false };
		inline bool native_xray{ true };

		inline bool target_warning_icon{ false };

		inline bool flags{ false };
		inline float flags_state_colour[4]{ 1.f, 1.f, 1.f, 1.f };

		inline bool client_box{ false };
		inline float client_box_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline bool client_box_fill{ false };
		inline float client_box_fill_color[4]{ 0.2f, 0.2f, 0.2f, 0.3f };

		inline bool client_name{ false };
		inline float client_name_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline bool client_avatar{ false };

		inline bool client_healthbar{ false };
		inline float client_healthbar_color[4]{ 0.f, 1.f, 0.f, 1.f };
		inline bool client_health_percent{ false };
		inline float client_health_percent_color[4]{ 1.f, 1.f, 1.f, 1.f };

		inline bool client_armorbar{ false };
		inline float client_armorbar_color[4]{ 0.275f, 0.627f, 1.f, 1.f };

		inline bool client_distance{ false };
		inline float client_distance_color[4]{ 1.f, 1.f, 1.f, 1.f };

		inline bool client_tool{ false };
		inline float client_tool_color[4]{ 1.f, 1.f, 1.f, 1.f };

		inline bool client_chams{ false };
		inline float client_chams_fill_color[4]{ 1.f, 0.f, 0.f, 0.5f };
		inline float client_chams_outline_color[4]{ 1.f, 1.f, 1.f, 1.f };

		inline bool client_flags{ false };
		inline float client_flags_state_colour[4]{ 1.f, 1.f, 1.f, 1.f };

		inline bool client_headless{ false };
		inline bool client_korblox{ false };

		inline bool esp_preview_auto_rotate{ false };

		inline bool debug_wallcheck{ false };

		inline bool view_hitbox{ false };
		inline float view_hitbox_color[4]{ 1.f, 0.f, 0.f, 1.f };

		inline float fade_in_speed{ 5.0f };
		inline float fade_out_speed{ 5.0f };

		inline bool knock_check{ false };
		inline bool teamcheck{ false };
		inline bool ignore_whitelisted{ false };

		inline bool max_distance_enabled{ false };
		inline float max_distance{ 500.f };

		inline int hit_tracers_method{ 0 };

		inline bool skeleton{ false };
		inline float skeleton_color[4]{ 1.f, 1.f, 1.f, 1.f };

		inline bool offscreen_arrows{ false };
		inline float offscreen_arrows_color[4]{ 1.f, 0.6f, 0.2f, 1.f };
		inline float offscreen_arrows_distance{ 60.0f };
		inline float offscreen_arrows_size{ 18.0f };

		inline bool item_esp{ false };
		inline float item_esp_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline float item_esp_max_distance{ 100.0f };
		inline bool npc_esp{ false };
		inline float npc_esp_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline float npc_esp_max_distance{ 100.0f };
	}

	namespace experimental
	{
		inline bool chams_enabled{ false };
		inline int chams_style{ 0 };
		inline float chams_alpha{ 1.f };
		inline bool chams_pulse{ false };
		inline float pulse_speed{ 1.5f };

		inline float glow_strength{ 0.65f };
		inline float glow_color[4]{ 0.73f, 0.57f, 0.99f, 1.f };
		inline float glow_width{ 2.5f };
		inline int glow_layers{ 3 };

		inline bool edge_enabled{ false };
		inline float edge_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline float edge_thickness{ 1.f };

		inline bool occlusion_disable{ false };
		inline bool occlusion_disable_light{ false };
		inline bool occlusion_disable_model{ false };
		inline bool occlusion_fastcluster{ false };

		inline bool status_occlusion_active{ false };
		inline bool status_client_attached{ false };
	}

	namespace movement
	{
		namespace speedhack
		{
			inline bool enabled{ false };
			inline int mode{ 0 };
			inline float speed{ 50.0f };
			inline int keybind{ 0 };
			inline int activation_mode{ 1 };
		}

		namespace jumphack
		{
			inline bool enabled{ false };
			inline float value{ 50.0f };
			inline int keybind{ 0 };
			inline int activation_mode{ 1 };
		}

		namespace flyhack
		{
			inline bool enabled{ false };
			inline int mode{ 0 };
			inline float speed{ 50.0f };
			inline int keybind{ 0 };
			inline int activation_mode{ 1 };
		}

		namespace tickrate
		{
			inline bool enabled{ false };
			inline float value{ 240.0f };
		}

		namespace orbit
		{
			inline bool enabled{ false };
			inline int orbit_type{ 0 };
			inline float speed{ 30.0f };
			inline float radius{ 10.0f };
			inline float height_offset{ 10.0f };
			inline bool spectate_target{ false };
			inline bool randomize{ false };
			inline float randomize_x{ 5.0f };
			inline float randomize_y{ 5.0f };
		}

		namespace gravity
		{
			inline bool enabled{ false };
			inline float value{ 196.2f };
		}

		namespace freecam
		{
			inline bool enabled{ false };
			inline int keybind{ 0 };
			inline int activation_mode{ 1 };
			inline float speed{ 30.0f };
			inline float sprint_speed{ 90.0f };
			inline bool revert_on_disable{ false };
		}
	}

	namespace watermark
	{

		inline bool show_cheat_name{ false };
		inline bool show_display_name{ false };
		inline bool show_username{ false };
		inline bool show_fps{ false };
		inline bool show_ping{ false };
		inline bool show_server_ip{ false };

		inline int separator_type{ 0 };

		inline float text_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline bool rainbow{ false };
		inline float rainbow_speed{ 1.0f };

		inline float pos_x{ 20.0f };
		inline float pos_y{ 100.0f };
		inline bool pos_initialized{ false };
		inline bool pos_dirty{ true };
	}

	namespace menu
	{
		inline int menu_keybind{ VK_INSERT };
		inline int menu_keybind_activation_mode{ 0 };
		inline bool watermark{ false };
		inline bool streamproof{ false };
		inline bool vsync{ false };
		inline bool hide_console{ false };
		inline bool performance_mode{ false };

		inline float titan_accent[4]{ 186.f / 255.f, 145.f / 255.f, 253.f / 255.f, 1.f };
		inline bool titan_show_tuning{ false };
		inline bool titan_show_logo{ true };
		inline bool titan_glow{ true };
		inline float titan_glow_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline float titan_glow_speed{ 40.f };
		inline float titan_glow_strength{ 100.f };
		inline float titan_glow_width{ 49.f };
		inline float titan_glow_size{ 29.f };
		inline float titan_glow_amount{ 23.f };
		inline bool titan_anim_title{ false };
		inline float titan_anim_intensity{ 7.7f };
		inline float titan_anim_tempo{ 9.f };
		inline float titan_anim_spacing{ 1.9f };
	}

	namespace lighting
	{
		namespace fog
		{
			inline bool enabled{ false };
			inline float fog_start{ 0.0f };
			inline float fog_end{ 500.0f };
			inline float fog_r{ 0.75f };
			inline float fog_g{ 0.75f };
			inline float fog_b{ 0.75f };
		}

		namespace shadows
		{
			inline bool disable{ false };
		}

		namespace clocktime
		{
			inline bool enabled{ false };
			inline float clock_time{ 12.0f };
		}

		namespace exposure
		{
			inline bool enabled{ false };
			inline float exposure{ 0.f };
		}

		namespace world
		{
			inline bool brightness_enabled{ false };
			inline float brightness_value{ 1.0f };

			inline bool ambient_enabled{ false };
			inline float ambient_r{ 1.0f };
			inline float ambient_g{ 1.0f };
			inline float ambient_b{ 1.0f };

			inline bool outdoor_ambient_enabled{ false };
			inline float outdoor_ambient_r{ 1.0f };
			inline float outdoor_ambient_g{ 1.0f };
			inline float outdoor_ambient_b{ 1.0f };

			inline bool colorshift_top_enabled{ false };
			inline float colorshift_top_r{ 0.0f };
			inline float colorshift_top_g{ 0.0f };
			inline float colorshift_top_b{ 0.0f };

			inline bool colorshift_bottom_enabled{ false };
			inline float colorshift_bottom_r{ 0.0f };
			inline float colorshift_bottom_g{ 0.0f };
			inline float colorshift_bottom_b{ 0.0f };

			inline bool sky_enabled{ false };
			inline int skybox_preset{ 0 };
			inline bool stars_enabled{ false };
			inline int star_count{ 3000 };
			inline bool sun_texture_enabled{ false };
			inline std::string sun_texture{};
			inline bool moon_texture_enabled{ false };
			inline std::string moon_texture{};
			inline float reapply_interval{ 1.0f };
		}

	}

	namespace exploits
	{
		namespace antiafk
		{
			inline bool enabled{ false };
		}

		namespace displayfps
		{
			inline bool enabled{ false };
		}

		namespace freezeplayer
		{
			inline bool enabled{ false };
			inline int keybind{ 0 };
			inline int activation_mode{ 1 };
		}
	}

	namespace client
	{
		namespace fpscaps
		{
			inline bool enabled{ false };
		}
	}

	namespace globals
	{
		inline bool is_game_active{ false };
		inline bool version_matched{ false };
		inline std::string offset_validation_result{};
		inline std::string live_client_version{};
		inline std::string running_client_version{};
		inline bool client_version_detected{ false };
		inline bool fflags_usable{ false };
	}

	namespace bladeball
	{
		inline bool autoparry{ false };
		inline bool clash_mode{ false };
		inline bool test_mode{ false };
		inline bool debug_output{ false };
		inline float parry_distance{ 18.0f };
		inline bool esp_lines{ false };
		inline float esp_lines_color[4]{ 1.f, 1.f, 1.f, 1.f };
		inline bool draw_parry_dist{ false };
		inline float parry_dist_color[4]{ 1.f, 1.f, 1.f, 1.f };

		inline int  parry_mode{ 2 };
		inline float parry_lead_ms{ 25.0f };

		inline float panic_distance{ 15.0f };

		inline bool predictive_parry{ false };
		inline bool anti_curve{ false };
		inline float anti_curve_deg{ 22.0f };
		inline bool ball_telemetry{ false };
		inline float ball_telemetry_color[4]{ 0.f, 1.f, 1.f, 1.f };
		inline bool emergency_evade{ false };
		inline float emergency_evade_distance{ 10.0f };
		inline bool auto_ability{ false };
		inline int auto_ability_key{ 0 };
		inline bool ping_compensation{ false };
		inline float ping_estimate{ 50.0f };

		inline bool focus_menu_in_game{ false };
	}

	namespace arm_modifier
	{
		inline bool enabled{ false };
		inline int material{ 0 };
		inline float color[4]{ 1.f, 1.f, 1.f, 1.f };
	}

	namespace lua_editor
	{
		inline std::string current_file{};
	}

	namespace matcha
	{
		struct ui_config_t
		{
			int aimSub = 0;
			bool aimEnabled = false;   int aimKey = ImGuiKey_MouseX1;
			bool aimTeam = false, aimVisible = false, aimHealth = false, aimSticky = false;
			float aimDistance = 1.0f, aimSens = 0.10f;
			int aimPart = 0, aimType = 0, rageType = 0;
			bool rage = false;
			bool predEnabled = false, predAuto = false;
			float predX = 0.10f, predY = 0.10f;
			bool smoothEnabled = false;
			float smoothX = 1.0f, smoothY = 1.0f;
			int smoothStyle = 0;
			bool fovShow = false, fovFilled = false, fovDynamic = false;
			float fovRadius = 100.0f, fovSides = 64.0f;
			int silentSub = 0;
			bool silentEnabled = false;  int silentKey = ImGuiKey_E;
			bool silentTeam = false, silentVisible = false, silentHealth = false, silentSticky = false;
			float silentDistance = 1.0f;
			int silentPart = 0, silentMethod = 0;
			bool silentPred = false;
			float silentPredX = 0.10f, silentPredY = 0.10f;
			bool silentFovShow = false;
			float silentFov = 100.0f;
			bool trigEnabled = false;  int trigKey = ImGuiKey_Q;
			bool trigVisible = false, trigTeam = false;
			float trigHitbox = 1.0f, trigDelay = 1.0f, trigRelease = 10.0f;
			bool resolver = false;
			bool hitLogs = false;
			int espSub = 0;
			bool espEnabled = false;   int espKey = ImGuiKey_None;
			bool espBox = false, espName = false, espHealth = false, espDist = false, espTracers = false, espTeam = false;
			int espBoxType = 0, espTracerOrigin = 0;
			float espMaxDist = 1000.0f;
			bool chams = false, chamsVisible = false;
			int chamsMat = 0;
			float chamsFill = 0.5f;
			bool xhair = false;
			float xhairSize = 8.0f, xhairGap = 4.0f, xhairThick = 1.0f;
			bool radar = false;
			float radarRange = 250.0f;
			bool fullbright = false, noFog = false, noShadows = false;
			float timeOfDay = 12.0f, brightness = 1.0f;
			int skybox = 0;
			int worldSub = 0, worldRightSub = 0;
			bool wBrightness = false;  float wBrightnessValue = 1.0f;
			bool wAmbient = false;     float wAmbientR = 1.0f, wAmbientG = 1.0f, wAmbientB = 1.0f;
			bool wOutdoor = false;     float wOutdoorR = 1.0f, wOutdoorG = 1.0f, wOutdoorB = 1.0f;
			bool wColorTop = false;    float wColorTopR = 0.0f, wColorTopG = 0.0f, wColorTopB = 0.0f;
			bool wColorBottom = false; float wColorBottomR = 0.0f, wColorBottomG = 0.0f, wColorBottomB = 0.0f;
			bool wSky = false;
			bool wStars = false;       float wStarCount = 3000.0f;
			bool wSun = false, wMoon = false;
			float wReapply = 1.0f;
			float camFov = 70.0f;
			bool thirdPerson = false;  int thirdKey = ImGuiKey_None;
			float zoom = 128.0f;
			bool speed = false;        int speedKey = ImGuiKey_None;
			float walkSpeed = 16.0f, jumpPower = 50.0f;
			bool fly = false;          int flyKey = ImGuiKey_None;
			float flySpeed = 50.0f;
			bool noclip = false;       int noclipKey = ImGuiKey_None;
			bool infJump = false, antiAfk = false, autoRespawn = false;
			bool armMod = false;  int armMaterial = 0;
			float armR = 1.0f, armG = 1.0f, armB = 1.0f;
			int charSub = 0;
			int menuKey = ImGuiKey_Insert;
			bool watermark = true, keybindList = false, streamproof = false, vsync = true;
			float fpsCap = 240.0f;
			int dpi = 2;
			int config = 0;
			bool autoload = false;
			bool npcAim = false, npcEsp = false, npcHealth = false;
			float npcDist = 500.0f;
			bool teamsUse = false, teamsFriends = false;
			int teamsMode = 0;
		};

		inline ui_config_t ui{};

		void sync_from_target();
		void sync_to_target();
	}
}
