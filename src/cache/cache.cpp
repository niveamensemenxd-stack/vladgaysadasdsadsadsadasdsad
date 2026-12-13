#include "cache.h"
#include <thread>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstdint>
#include <cctype>
#include <unordered_set>
#include <functional>
#include <game/game.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <gamesupport/gamesupport.h>

static std::uint64_t hash_team_bytes(const void* p, std::size_t n)
{
	const auto* b = static_cast<const std::uint8_t*>(p);
	std::uint64_t h = 5381;
	for (std::size_t i = 0; i < n; ++i) h = ((h << 5) + h) ^ static_cast<std::uint64_t>(b[i]);
	if (h == 0) h = 1;
	return h;
}

static std::uint64_t resolve_alt_team_id(rbx::instance_t root)
{
	if (root.address == 0) return 0;

	static const char* name_candidates[] = {
		"Team", "TeamName", "TeamColor", "team", "TEAM",
		"Faction", "faction", "Group", "Squad", "Side"
	};

	for (const char* nm : name_candidates)
	{
		rbx::instance_t node = root.find_first_child(nm);
		if (node.address == 0) continue;

		std::string cls = node.get_class_name();
		try
		{
			if (cls == "StringValue")
			{
				std::string s = memory->read_string(node.address + Offsets::Misc::Value);
				if (!s.empty())
				{
					std::string lower;
					lower.reserve(s.size());
					for (char c : s) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
					return hash_team_bytes(lower.data(), lower.size());
				}
			}
			else if (cls == "IntValue" || cls == "NumberValue")
			{
				std::int64_t v = 0;
				if (cls == "IntValue") v = static_cast<std::int64_t>(memory->read<int>(node.address + Offsets::Misc::Value));
				else                    v = static_cast<std::int64_t>(memory->read<double>(node.address + Offsets::Misc::Value));
				if (v != 0)
				{
					return hash_team_bytes(&v, sizeof(v));
				}
			}
			else if (cls == "BrickColorValue" || cls == "Color3Value")
			{
				int raw = memory->read<int>(node.address + Offsets::Misc::Value);
				if (raw != 0) return hash_team_bytes(&raw, sizeof(raw));
			}
			else if (cls == "ObjectValue")
			{
				std::uint64_t ptr = memory->read<std::uint64_t>(node.address + Offsets::Misc::Value);
				if (ptr) return hash_team_bytes(&ptr, sizeof(ptr));
			}
		}
		catch (...) {}
	}

	rbx::instance_t stats = root.find_first_child("Stats");
	if (stats.address == 0) stats = root.find_first_child("Configuration");
	if (stats.address != 0)
	{
		for (const char* nm : name_candidates)
		{
			rbx::instance_t node = stats.find_first_child(nm);
			if (node.address == 0) continue;
			try
			{
				std::string cls = node.get_class_name();
				if (cls == "StringValue")
				{
					std::string s = memory->read_string(node.address + Offsets::Misc::Value);
					if (!s.empty())
					{
						std::string lower;
						lower.reserve(s.size());
						for (char c : s) lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
						return hash_team_bytes(lower.data(), lower.size());
					}
				}
				else if (cls == "IntValue")
				{
					int v = memory->read<int>(node.address + Offsets::Misc::Value);
					if (v != 0) return hash_team_bytes(&v, sizeof(v));
				}
			}
			catch (...) {}
		}
	}

	return 0;
}

void cache::run()
{
	while (true)
	{
		std::vector<cache::entity_t> temp_cache;

		rbx::instance_t workspace = game::datamodel.find_first_child_by_class("Workspace");
		if (workspace.address != 0)
		{
			game::workspace = workspace;
			game::camera = memory->read<std::uint64_t>(workspace.address + Offsets::Workspace::CurrentCamera);
		}

		cache::entity_t local_entity{};

		const std::uint64_t game_id = game::datamodel.address ? memory->read<std::uint64_t>(game::datamodel.address + Offsets::DataModel::GameId) : 0ULL;
		const std::uint64_t place_id = game::datamodel.address ? memory->read<std::uint64_t>(game::datamodel.address + Offsets::DataModel::PlaceId) : 0ULL;
		const auto detection = gamesupport::detect(game_id, place_id);

		if (game::local_player.address != 0)
		{
			rbx::player_t lp_refresh{ game::local_player.address };
			rbx::instance_t fresh_character{ lp_refresh.get_model_instance().address };
			if (fresh_character.address != game::local_character.address)
				game::local_character = fresh_character;
		}

		bool used_custom_cache = false;
		game::is_phantom_forces = (detection.key == gamesupport::GameKey::PhantomForces);
		if (game::is_phantom_forces)
		{
			if (!game::players.address || !game::workspace.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			rbx::player_t local_player_obj{ memory->read<std::uint64_t>(game::players.address + Offsets::Player::LocalPlayer) };
			std::string local_player_name;
			if (local_player_obj.address != 0)
				local_player_name = local_player_obj.get_name();

			std::unordered_map<std::string, int> player_teamcolor_map;
			int local_team_color = -1;
			{
				std::vector<rbx::player_t> service_players = game::players.get_children<rbx::player_t>();
				for (rbx::player_t& sp : service_players)
				{
					std::string pname = sp.get_name();
					int tc = memory->read<int>(sp.address + Offsets::Player::TeamColor);
					if (!pname.empty())
						player_teamcolor_map[pname] = tc;
				}
				if (local_player_obj.address != 0)
					local_team_color = memory->read<int>(local_player_obj.address + Offsets::Player::TeamColor);
			}

			rbx::instance_t pf_players_folder = game::workspace.find_first_child("Players");

			if (pf_players_folder.address != 0)
			{
				std::vector<rbx::instance_t> team_folders = pf_players_folder.get_children();

				for (rbx::instance_t& team_folder : team_folders)
				{
					std::vector<rbx::instance_t> player_models = team_folder.get_children();

					for (rbx::instance_t& model : player_models)
					{
						cache::entity_t entity{};
						entity.instance = { model.address };
						entity.humanoid = { 0 };

						std::vector<rbx::instance_t> parts = model.get_children();
						int limb_index = 0;

						for (rbx::instance_t& part : parts)
						{
							std::string part_class = part.get_class_name();
							if (part_class.find("Part") == std::string::npos)
								continue;

							rbx::instance_t billboard = part.find_first_child_by_class("BillboardGui");
							if (billboard.address != 0)
							{
								rbx::instance_t text_label = billboard.find_first_child_by_class("TextLabel");
								if (text_label.address != 0)
								{
									entity.name = memory->read_string(text_label.address + Offsets::GuiObject::Text);
									entity.display_name = entity.name;
								}
								entity.parts["Head"] = rbx::part_t(part.address);
								continue;
							}

							rbx::instance_t spotlight = part.find_first_child_by_class("SpotLight");
							if (spotlight.address != 0)
							{
								entity.parts["HumanoidRootPart"] = rbx::part_t(part.address);
								entity.parts["UpperTorso"] = rbx::part_t(part.address);
								continue;
							}

							{
								static const char* limb_names[] = {
									"LeftUpperArm", "RightUpperArm",
									"LeftUpperLeg", "RightUpperLeg",
									"LowerTorso"
								};
								if (limb_index < 5)
									entity.parts[limb_names[limb_index]] = rbx::part_t(part.address);
								limb_index++;
							}
						}

						if (entity.parts.find("Head") == entity.parts.end() ||
							entity.parts.find("HumanoidRootPart") == entity.parts.end())
							continue;

						if (entity.name.empty())
							continue;

					auto tc_it = player_teamcolor_map.find(entity.name);
						if (tc_it != player_teamcolor_map.end())
						{
							entity.team = static_cast<std::uint64_t>(tc_it->second);
							entity.team_color = tc_it->second;
						}
						else
						{
						entity.team = team_folder.address;
							entity.team_color = 0;
						}

					entity.rig_type = 1;

					rbx::instance_t humanoid = model.find_first_child_by_class("Humanoid");
						if (humanoid.address != 0)
						{
							entity.humanoid = { humanoid.address };
							entity.health = memory->read<float>(humanoid.address + Offsets::Humanoid::Health);
							entity.max_health = memory->read<float>(humanoid.address + Offsets::Humanoid::MaxHealth);
						}
						else
						{
							entity.health = 100.f;
							entity.max_health = 100.f;
						}

						temp_cache.push_back(entity);
					}
				}
			}

			if (local_player_obj.address != 0)
			{
				local_entity.name = local_player_name;
				local_entity.instance = { local_player_obj.address };
				local_entity.team = (local_team_color >= 0) ? static_cast<std::uint64_t>(local_team_color) : 0;
				local_entity.team_color = (local_team_color >= 0) ? local_team_color : 0;
			}

			used_custom_cache = true;
		}

		if (!used_custom_cache)
		{
		if (!game::players.address && game::datamodel.address)
			{
				game::players = game::datamodel.find_first_child_by_class("Players");
				if (game::players.address)
				{
					game::local_player = memory->read<rbx::instance_t>(game::players.address + Offsets::Player::LocalPlayer);
					if (game::local_player.address)
					{
						rbx::player_t lp_obj = { game::local_player.address };
						game::local_character = { lp_obj.get_model_instance().address };
					}
				}
			}

			if (!game::players.address)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
				continue;
			}

			std::vector<rbx::player_t> players = game::players.get_children<rbx::player_t>();

		if (players.empty() && game::datamodel.address)
			{
				game::players = game::datamodel.find_first_child_by_class("Players");
				if (game::players.address)
					players = game::players.get_children<rbx::player_t>();
			}

			rbx::player_t local_player_obj{ memory->read<std::uint64_t>(game::players.address + Offsets::Player::LocalPlayer) };

			if (local_player_obj.address != 0)
			{
				rbx::instance_t fresh_character{ local_player_obj.get_model_instance().address };
				if (fresh_character.address != game::local_character.address)
					game::local_character = fresh_character;
			}

			for (rbx::player_t& player : players)
			{
				cache::entity_t entity{};

				entity.instance = { player.address };
				entity.name = player.get_name();
				entity.display_name = player.get_display_name();
			entity.team = memory->read<std::uint64_t>(player.address + Offsets::Player::Team);
				entity.team_color = memory->read<int>(player.address + Offsets::Player::TeamColor);

				rbx::model_instance_t model_instance = player.get_model_instance();

				if (model_instance.address != 0)
				{
					std::vector<rbx::instance_t> children = model_instance.get_children();
					for (rbx::instance_t& child : children)
					{
						std::string child_name = child.get_name();
						std::string child_class = child.get_class_name();

						if (child_class.find("Part") != std::string::npos)
						{
							entity.parts[child_name] = rbx::part_t(child.address);
						}
						else if (child_class == "Humanoid")
						{
							entity.humanoid = { child.address };
						}
						else if (child_class == "Tool")
						{
							entity.tool_name = child_name;
						}
						else if (child_name == "BodyEffects")
						{
							static std::vector<const char*> armor_candidates = { "Armor", "Armour", "Defense", "Defence" };
							for (const char* nm : armor_candidates)
							{
								rbx::instance_t armor_node = child.find_first_child(nm);
								if (armor_node.address == 0)
									continue;

								try {
									entity.armor_value = memory->read<int>(armor_node.address + Offsets::Misc::Value);
								} catch (...) {
									try {
										entity.armor_value = static_cast<int>(memory->read<double>(armor_node.address + Offsets::Misc::Value));
									} catch (...) {}
								}
								if (entity.armor_value >= 0) {
									entity.armor_percent = std::clamp(entity.armor_value / 100.0f, 0.0f, 1.0f);
									break;
								}
							}

							rbx::instance_t ko = child.find_first_child("K.O");
							if (ko.address != 0 && ko.get_class_name() == "BoolValue")
							{
								try {
									entity.knocked = memory->read<bool>(ko.address + Offsets::Misc::Value);
								} catch (...) {
									entity.knocked = false;
								}
							}
						}
					}
				}

				if (entity.humanoid.address != 0)
				{
					entity.rig_type = entity.humanoid.get_rig_type();
					entity.health = memory->read<float>(entity.humanoid.address + Offsets::Humanoid::Health);
					entity.max_health = memory->read<float>(entity.humanoid.address + Offsets::Humanoid::MaxHealth);
				}

				try
				{
					if (model_instance.address != 0)
						entity.alt_team_id = resolve_alt_team_id(rbx::instance_t{ model_instance.address });
					if (entity.alt_team_id == 0)
						entity.alt_team_id = resolve_alt_team_id(rbx::instance_t{ player.address });
				}
				catch (...) { entity.alt_team_id = 0; }

			if (local_player_obj.address != 0 && player.address == local_player_obj.address)
			{
				local_entity = entity;
			}

			temp_cache.push_back(entity);
		}
	}

	std::vector<cache::entity_t> npc_cache;
	try
	{
		if (game::workspace.address != 0)
		{
			std::unordered_set<std::uint64_t> player_char_addrs;
			for (const auto& e : temp_cache)
			{
				if (e.instance.address)
				{
					try
					{
						rbx::model_instance_t mi = rbx::player_t(e.instance.address).get_model_instance();
						if (mi.address) player_char_addrs.insert(mi.address);
					}
					catch (...) {}
				}
			}
			if (game::local_character.address) player_char_addrs.insert(game::local_character.address);

			std::function<void(rbx::instance_t, int)> scan;
			scan = [&](rbx::instance_t parent, int depth)
			{
				if (parent.address == 0 || depth < 0) return;
				std::vector<rbx::instance_t> kids;
				try { kids = parent.get_children(); } catch (...) { return; }
				for (auto& kid : kids)
				{
					if (!kid.address) continue;
					std::string cls;
					try { cls = kid.get_class_name(); } catch (...) { continue; }

					if (cls == "Model")
					{
						if (player_char_addrs.count(kid.address)) continue;

						rbx::instance_t humanoid = kid.find_first_child_by_class("Humanoid");
						if (humanoid.address == 0)
						{
							if (depth > 0) scan(kid, depth - 1);
							continue;
						}

						cache::entity_t npc{};
						npc.instance = kid;
						npc.humanoid = { humanoid.address };
						npc.is_npc = true;
						try { npc.name = kid.get_name(); } catch (...) {}
						npc.display_name = npc.name;

						try
						{
							std::vector<rbx::instance_t> mparts = kid.get_children();
							for (auto& mp : mparts)
							{
								std::string pcls;
								try { pcls = mp.get_class_name(); } catch (...) { continue; }
								if (pcls.find("Part") != std::string::npos)
								{
									std::string pname;
									try { pname = mp.get_name(); } catch (...) {}
									if (!pname.empty()) npc.parts[pname] = rbx::part_t(mp.address);
								}
							}
						}
						catch (...) {}

						if (npc.parts.find("Head") == npc.parts.end() &&
						    npc.parts.find("HumanoidRootPart") == npc.parts.end())
							continue;

						try
						{
							npc.health = memory->read<float>(humanoid.address + Offsets::Humanoid::Health);
							npc.max_health = memory->read<float>(humanoid.address + Offsets::Humanoid::MaxHealth);
						}
						catch (...) { npc.health = 100.f; npc.max_health = 100.f; }

						if (npc.max_health > 0.f && npc.health <= 0.f) continue;

						npc_cache.push_back(std::move(npc));
					}
					else if (cls == "Folder" || cls == "Configuration")
					{
						if (depth > 0) scan(kid, depth - 1);
					}
				}
			};
			scan(rbx::instance_t{ game::workspace.address }, 2);
		}
	}
	catch (...) { npc_cache.clear(); }

	{
		auto snap = std::make_shared<cache::snapshot_t>();
		snap->players = std::move(temp_cache);
		snap->npcs = std::move(npc_cache);
		if (local_entity.instance.address != 0)
				snap->local_player = local_entity;
			else if (!used_custom_cache || !snap->players.empty())
				snap->local_player = local_entity;
			publish_snapshot(std::move(snap));
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}

std::shared_ptr<const cache::snapshot_t> cache::get_snapshot()
{
	std::lock_guard<std::mutex> lock(publish_mtx);
	return current;
}

void cache::publish_snapshot(std::shared_ptr<snapshot_t> snap)
{
	std::lock_guard<std::mutex> lock(publish_mtx);
	current = std::move(snap);
}

cache::entity_t cache::get_local_player()
{
	std::lock_guard<std::mutex> lock(publish_mtx);
	return current ? current->local_player : cache::entity_t{};
}

	bool cache::same_team(const cache::entity_t& a, const cache::entity_t& b)
	{

		if (a.is_npc || b.is_npc) return false;

		if (a.team != 0 && b.team != 0)
			return a.team == b.team;
		if (a.team_color != 0 && b.team_color != 0)
			return a.team_color == b.team_color;

		if (a.alt_team_id != 0 && b.alt_team_id != 0)
			return a.alt_team_id == b.alt_team_id;

		return false;
	}
