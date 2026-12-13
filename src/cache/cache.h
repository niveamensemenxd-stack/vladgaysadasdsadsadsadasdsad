#pragma once
#include <string>
#include <mutex>
#include <unordered_map>

#include <sdk/sdk.h>
#include <sdk/math/math.h>

namespace cache
{
	inline std::mutex mtx;

	struct part_data_t
	{
		rbx::part_t part;
		std::string name;
		math::vector3 position;
		math::vector3 size;
		math::matrix3 rotation;
	};

	struct entity_t final
	{
		rbx::instance_t instance;
		std::string name;
		std::string display_name;

		std::uint8_t rig_type;

		rbx::humanoid_t humanoid;
		std::unordered_map<std::string, rbx::part_t> parts;

		std::uint64_t team{ 0 };
		int team_color{ 0 };
		std::uint64_t alt_team_id{ 0 };
		bool is_npc{ false };
		float health{ 0.0f };
		float max_health{ 0.0f };
		bool knocked{ false };

		std::string tool_name;
		float armor_percent{ 0.0f };
		int armor_value{ -1 };
	};

	struct snapshot_t final
	{
		std::vector<cache::entity_t> players;
		std::vector<cache::entity_t> npcs;
		cache::entity_t local_player;
	};

	inline std::mutex publish_mtx;
	inline std::shared_ptr<const snapshot_t> current;

	std::shared_ptr<const snapshot_t> get_snapshot();
	void publish_snapshot(std::shared_ptr<snapshot_t> snap);
	cache::entity_t get_local_player();

	bool same_team(const cache::entity_t& a, const cache::entity_t& b);

	void run();
}
