#include "hitbox_expander.h"

#include <game/game.h>
#include <cache/cache.h>
#include <sdk/sdk.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <settings.h>

#include <thread>
#include <chrono>

void rage::hitbox_expander::run()
{
	while (true)
	{
            if (!memory->attached.load(std::memory_order_acquire)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }
		try
		{
			if (!game::datamodel.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			if (!settings::rage::hitbox_expander::enabled)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			if (settings::rage::hitbox_expander::size_x <= 0.0f ||
				settings::rage::hitbox_expander::size_y <= 0.0f ||
				settings::rage::hitbox_expander::size_z <= 0.0f)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			std::vector<cache::entity_t> snapshot;
			std::uint64_t local_address = 0;
			std::string local_name;
			std::uint64_t local_target_address = 0;
			std::uint64_t local_primitive_address = 0;
			{
				auto snap = cache::get_snapshot();
				if (!snap)
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(100));
					continue;
				}

				snapshot = snap->players;
				local_address = snap->local_player.instance.address;
				local_name = snap->local_player.name;

				auto local_part_it = snap->local_player.parts.find("HumanoidRootPart");
				if (local_part_it != snap->local_player.parts.end() && local_part_it->second.address != 0)
				{
					local_target_address = local_part_it->second.address;
					local_primitive_address = memory->read<std::uint64_t>(local_target_address + Offsets::BasePart::Primitive);
				}
			}

			for (auto& entity : snapshot)
			{
				if (!entity.instance.address)
				{
					continue;
				}

				if ((local_address != 0 && entity.instance.address == local_address) ||
					(!local_name.empty() && entity.name == local_name))
				{
					continue;
				}

				if (settings::rage::hitbox_expander::knock_check && entity.knocked)
				{
					continue;
				}

				math::vector3 new_size = {
					settings::rage::hitbox_expander::size_x,
					settings::rage::hitbox_expander::size_y,
					settings::rage::hitbox_expander::size_z
				};

				auto part_it = entity.parts.find("HumanoidRootPart");
				if (part_it == entity.parts.end() || part_it->second.address == 0)
				{
					continue;
				}

				if (local_target_address != 0 && part_it->second.address == local_target_address)
				{
					continue;
				}

				rbx::part_t target_part = part_it->second;
				std::uint64_t primitive_address = memory->read<std::uint64_t>(target_part.address + Offsets::BasePart::Primitive);
				if (!primitive_address)
				{
					continue;
				}

				if (local_primitive_address != 0 && primitive_address == local_primitive_address)
				{
					continue;
				}

				try
				{
					memory->write<math::vector3>(primitive_address + Offsets::Primitive::Size, new_size);

					std::uint8_t primitive_flags = memory->read<std::uint8_t>(primitive_address + Offsets::Primitive::Flags);
					primitive_flags &= ~0x08;
					memory->write<std::uint8_t>(primitive_address + Offsets::Primitive::Flags, primitive_flags);
				}
				catch (const std::exception& e)
				{
					(void)e;
					continue;
				}
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(50));
		}
		catch (const std::exception& e)
		{
			(void)e;
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	}
}
