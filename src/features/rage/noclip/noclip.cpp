#include "noclip.h"

#include <game/game.h>
#include <cache/cache.h>
#include <sdk/sdk.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <settings.h>

#include <thread>
#include <chrono>

void rage::noclip::run()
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

			cache::entity_t local = cache::get_local_player();

			if (!local.instance.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(10));
				continue;
			}

			if (settings::rage::noclip)
			{
				static std::chrono::steady_clock::time_point last_write{};

				auto now = std::chrono::steady_clock::now();
				if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last_write).count() < 50)
				{
					std::this_thread::sleep_for(std::chrono::milliseconds(10));
					continue;
				}
				last_write = now;

				for (const auto& part_pair : local.parts)
				{
					if (!part_pair.second.address)
					{
						continue;
					}

					rbx::part_t part = part_pair.second;
					std::uint64_t primitive_address = memory->read<std::uint64_t>(part.address + Offsets::BasePart::Primitive);
					if (!primitive_address)
					{
						continue;
					}

					try
					{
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
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		catch (const std::exception& e)
		{
			(void)e;
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	}
}
