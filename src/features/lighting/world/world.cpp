#include "world.h"

#include <array>
#include <chrono>
#include <string>
#include <thread>

#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <sdk/sdk.h>
#include <sdk/math/math.h>
#include <game/game.h>
#include <settings.h>

namespace lighting
{
	namespace world
	{
		namespace
		{
			constexpr std::size_t k_skybox_face_count = 6;
			constexpr const char* k_default_sun_texture = "rbxassetid://6239837869";
			constexpr const char* k_default_moon_texture = "rbxassetid://6239837869";

			struct skybox_preset_t
			{
				const char* name;
				std::array<const char*, k_skybox_face_count> faces;
			};

			constexpr std::array<skybox_preset_t, 5> k_skybox_presets = { {
				{ "Default",      { "", "", "", "", "", "" } },
				{ "Aurora Blue",  { "rbxassetid://15983968922", "rbxassetid://15983966825", "rbxassetid://15983965025",
									"rbxassetid://15983967420", "rbxassetid://15983966246", "rbxassetid://15983964246" } },
				{ "Nebula",       { "rbxassetid://159454299", "rbxassetid://159454296", "rbxassetid://159454293",
									"rbxassetid://159454286", "rbxassetid://159454288", "rbxassetid://159454300" } },
				{ "Realistic",    { "rbxassetid://144933338", "rbxassetid://144931530", "rbxassetid://144933262",
									"rbxassetid://144933244", "rbxassetid://144933299", "rbxassetid://144931564" } },
				{ "Dark",         { "rbxassetid://17359299523", "rbxassetid://17359302440", "rbxassetid://17359305344",
									"rbxassetid://17359309400", "rbxassetid://17359311050", "rbxassetid://17359315951" } }
			} };

			struct defaults_t
			{
				bool brightness_cached = false;
				float brightness = 0.0f;

				bool ambient_cached = false;
				math::vector3 ambient{};

				bool outdoor_ambient_cached = false;
				math::vector3 outdoor_ambient{};

				bool colorshift_top_cached = false;
				math::vector3 colorshift_top{};

				bool colorshift_bottom_cached = false;
				math::vector3 colorshift_bottom{};

				bool star_count_cached = false;
				int star_count = 0;

				bool sun_texture_cached = false;
				std::string sun_texture{};

				bool moon_texture_cached = false;
				std::string moon_texture{};

				bool skybox_cached = false;
				std::array<std::string, k_skybox_face_count> skybox_values{};
			};

			defaults_t g_defaults;

			bool is_valid_ptr(std::uintptr_t ptr)
			{
				constexpr std::uintptr_t k_min = 0x10000;
				constexpr std::uintptr_t k_max = 0x00007FFFFFFFFFFF;
				return ptr >= k_min && ptr <= k_max;
			}

			rbx::instance_t resolve_lighting()
			{
				if (game::datamodel.address == 0)
					return rbx::instance_t(0);

				rbx::instance_t lighting = game::datamodel.find_first_child_by_class("Lighting");
				if (lighting.address == 0)
					lighting = game::datamodel.find_first_child("Lighting");
				return lighting;
			}

			void apply_brightness(std::uintptr_t base)
			{
				if (!Offsets::Lighting::Brightness)
					return;

				const auto addr = base + Offsets::Lighting::Brightness;
				if (settings::lighting::world::brightness_enabled)
				{
					if (!g_defaults.brightness_cached)
					{
						g_defaults.brightness = memory->read<float>(addr);
						g_defaults.brightness_cached = true;
					}
					memory->write<float>(addr, settings::lighting::world::brightness_value);
				}
				else if (g_defaults.brightness_cached)
				{
					memory->write<float>(addr, g_defaults.brightness);
					g_defaults.brightness_cached = false;
				}
			}

			void apply_ambient(std::uintptr_t base)
			{
				if (!Offsets::Lighting::Ambient)
					return;

				const auto addr = base + Offsets::Lighting::Ambient;
				if (settings::lighting::world::ambient_enabled)
				{
					if (!g_defaults.ambient_cached)
					{
						g_defaults.ambient = memory->read<math::vector3>(addr);
						g_defaults.ambient_cached = true;
					}
					memory->write<math::vector3>(addr, math::vector3{
						settings::lighting::world::ambient_r,
						settings::lighting::world::ambient_g,
						settings::lighting::world::ambient_b });
				}
				else if (g_defaults.ambient_cached)
				{
					memory->write<math::vector3>(addr, g_defaults.ambient);
					g_defaults.ambient_cached = false;
				}
			}

			void apply_outdoor_ambient(std::uintptr_t base)
			{
				if (!Offsets::Lighting::OutdoorAmbient)
					return;

				const auto addr = base + Offsets::Lighting::OutdoorAmbient;
				if (settings::lighting::world::outdoor_ambient_enabled)
				{
					if (!g_defaults.outdoor_ambient_cached)
					{
						g_defaults.outdoor_ambient = memory->read<math::vector3>(addr);
						g_defaults.outdoor_ambient_cached = true;
					}
					memory->write<math::vector3>(addr, math::vector3{
						settings::lighting::world::outdoor_ambient_r,
						settings::lighting::world::outdoor_ambient_g,
						settings::lighting::world::outdoor_ambient_b });
				}
				else if (g_defaults.outdoor_ambient_cached)
				{
					memory->write<math::vector3>(addr, g_defaults.outdoor_ambient);
					g_defaults.outdoor_ambient_cached = false;
				}
			}

			void apply_colorshift(std::uintptr_t base)
			{
				if (Offsets::Lighting::ColorShift_Top)
				{
					const auto addr = base + Offsets::Lighting::ColorShift_Top;
					if (settings::lighting::world::colorshift_top_enabled)
					{
						if (!g_defaults.colorshift_top_cached)
						{
							g_defaults.colorshift_top = memory->read<math::vector3>(addr);
							g_defaults.colorshift_top_cached = true;
						}
						memory->write<math::vector3>(addr, math::vector3{
							settings::lighting::world::colorshift_top_r,
							settings::lighting::world::colorshift_top_g,
							settings::lighting::world::colorshift_top_b });
					}
					else if (g_defaults.colorshift_top_cached)
					{
						memory->write<math::vector3>(addr, g_defaults.colorshift_top);
						g_defaults.colorshift_top_cached = false;
					}
				}

				if (Offsets::Lighting::ColorShift_Bottom)
				{
					const auto addr = base + Offsets::Lighting::ColorShift_Bottom;
					if (settings::lighting::world::colorshift_bottom_enabled)
					{
						if (!g_defaults.colorshift_bottom_cached)
						{
							g_defaults.colorshift_bottom = memory->read<math::vector3>(addr);
							g_defaults.colorshift_bottom_cached = true;
						}
						memory->write<math::vector3>(addr, math::vector3{
							settings::lighting::world::colorshift_bottom_r,
							settings::lighting::world::colorshift_bottom_g,
							settings::lighting::world::colorshift_bottom_b });
					}
					else if (g_defaults.colorshift_bottom_cached)
					{
						memory->write<math::vector3>(addr, g_defaults.colorshift_bottom);
						g_defaults.colorshift_bottom_cached = false;
					}
				}
			}

			void apply_sky(const rbx::instance_t& lighting_instance)
			{
				const bool any_sky_setting =
					settings::lighting::world::sky_enabled ||
					settings::lighting::world::stars_enabled ||
					settings::lighting::world::sun_texture_enabled ||
					settings::lighting::world::moon_texture_enabled;

				if (!any_sky_setting && !g_defaults.skybox_cached && !g_defaults.star_count_cached &&
					!g_defaults.sun_texture_cached && !g_defaults.moon_texture_cached)
					return;

				rbx::instance_t sky(0);
				if (lighting_instance.address != 0)
					sky = lighting_instance.find_first_child_by_class("Sky");

				if (sky.address == 0 || !is_valid_ptr(sky.address))
				{
					g_defaults.skybox_cached = false;
					g_defaults.star_count_cached = false;
					g_defaults.sun_texture_cached = false;
					g_defaults.moon_texture_cached = false;
					return;
				}

				const auto sky_base = sky.address;

				const bool sky_offsets_available =
					Offsets::Sky::SkyboxBk && Offsets::Sky::SkyboxDn && Offsets::Sky::SkyboxFt &&
					Offsets::Sky::SkyboxLf && Offsets::Sky::SkyboxRt && Offsets::Sky::SkyboxUp;

				const std::array<std::uintptr_t, k_skybox_face_count> face_addresses = {
					sky_base + Offsets::Sky::SkyboxBk,
					sky_base + Offsets::Sky::SkyboxDn,
					sky_base + Offsets::Sky::SkyboxFt,
					sky_base + Offsets::Sky::SkyboxLf,
					sky_base + Offsets::Sky::SkyboxRt,
					sky_base + Offsets::Sky::SkyboxUp
				};

				if (sky_offsets_available)
				{
					if (settings::lighting::world::sky_enabled)
					{
						const int preset_count = static_cast<int>(k_skybox_presets.size());
						const int preset_index = (settings::lighting::world::skybox_preset < 0)
							? 0
							: (settings::lighting::world::skybox_preset >= preset_count
								? preset_count - 1
								: settings::lighting::world::skybox_preset);

						if (!g_defaults.skybox_cached)
						{
							for (std::size_t i = 0; i < k_skybox_face_count; ++i)
							{
								if (!is_valid_ptr(face_addresses[i]))
									continue;
								g_defaults.skybox_values[i] = memory->read_string(face_addresses[i]);
							}
							g_defaults.skybox_cached = true;
						}

						for (std::size_t i = 0; i < k_skybox_face_count; ++i)
						{
							if (!is_valid_ptr(face_addresses[i]))
								continue;

							if (preset_index == 0)
								memory->write_string(face_addresses[i], g_defaults.skybox_values[i]);
							else
								memory->write_string(face_addresses[i], k_skybox_presets[static_cast<std::size_t>(preset_index)].faces[i]);
						}
					}
					else if (g_defaults.skybox_cached)
					{
						for (std::size_t i = 0; i < k_skybox_face_count; ++i)
						{
							if (!is_valid_ptr(face_addresses[i]))
								continue;
							memory->write_string(face_addresses[i], g_defaults.skybox_values[i]);
						}
						g_defaults.skybox_cached = false;
					}
				}

				if (Offsets::Sky::StarCount)
				{
					const auto addr = sky_base + Offsets::Sky::StarCount;
					if (settings::lighting::world::stars_enabled)
					{
						if (!g_defaults.star_count_cached)
						{
							g_defaults.star_count = memory->read<int>(addr);
							g_defaults.star_count_cached = true;
						}
						memory->write<int>(addr, settings::lighting::world::star_count);
					}
					else if (g_defaults.star_count_cached)
					{
						memory->write<int>(addr, g_defaults.star_count);
						g_defaults.star_count_cached = false;
					}
				}

				if (Offsets::Sky::SunTextureId)
				{
					const auto addr = sky_base + Offsets::Sky::SunTextureId;
					if (settings::lighting::world::sun_texture_enabled)
					{
						if (!g_defaults.sun_texture_cached)
						{
							g_defaults.sun_texture = memory->read_string(addr);
							g_defaults.sun_texture_cached = true;
						}
						const std::string& tex = settings::lighting::world::sun_texture.empty()
							? std::string(k_default_sun_texture)
							: settings::lighting::world::sun_texture;
						memory->write_string(addr, tex);
					}
					else if (g_defaults.sun_texture_cached)
					{
						if (!g_defaults.sun_texture.empty())
							memory->write_string(addr, g_defaults.sun_texture);
						g_defaults.sun_texture_cached = false;
					}
				}

				if (Offsets::Sky::MoonTextureId)
				{
					const auto addr = sky_base + Offsets::Sky::MoonTextureId;
					if (settings::lighting::world::moon_texture_enabled)
					{
						if (!g_defaults.moon_texture_cached)
						{
							g_defaults.moon_texture = memory->read_string(addr);
							g_defaults.moon_texture_cached = true;
						}
						const std::string& tex = settings::lighting::world::moon_texture.empty()
							? std::string(k_default_moon_texture)
							: settings::lighting::world::moon_texture;
						memory->write_string(addr, tex);
					}
					else if (g_defaults.moon_texture_cached)
					{
						if (!g_defaults.moon_texture.empty())
							memory->write_string(addr, g_defaults.moon_texture);
						g_defaults.moon_texture_cached = false;
					}
				}
			}

			void apply()
			{
				const rbx::instance_t lighting_instance = resolve_lighting();
				if (lighting_instance.address == 0)
					return;

				const auto base = lighting_instance.address;

				apply_brightness(base);
				apply_ambient(base);
				apply_outdoor_ambient(base);
				apply_colorshift(base);
				apply_sky(lighting_instance);
			}

			float reapply_seconds()
			{
				float interval = settings::lighting::world::reapply_interval;
				if (!(interval >= 0.1f))
					interval = 0.1f;
				if (interval > 10.0f)
					interval = 10.0f;
				return interval;
			}

			void world_thread()
			{
				using namespace std::chrono_literals;

				while (true)
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(
						static_cast<int>(reapply_seconds() * 1000.0f)));

					try
					{
						apply();
					}
					catch (...)
					{
					}
				}
			}
		}

		void run()
		{
			static bool initialized = false;
			if (!initialized)
			{
				std::thread(world_thread).detach();
				initialized = true;
			}
		}

		const char* const* skybox_preset_names()
		{
			static const char* names[k_skybox_presets.size()] = {
				k_skybox_presets[0].name,
				k_skybox_presets[1].name,
				k_skybox_presets[2].name,
				k_skybox_presets[3].name,
				k_skybox_presets[4].name
			};
			return names;
		}

		int skybox_preset_count()
		{
			return static_cast<int>(k_skybox_presets.size());
		}
	}
}
