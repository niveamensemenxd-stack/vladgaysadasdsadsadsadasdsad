#pragma once
#include <cstdint>

namespace teleport
{

	void teleport_to_position(float x, float y, float z);
	void teleport_to_player(std::uint64_t player_instance_address);
	void run();
}
