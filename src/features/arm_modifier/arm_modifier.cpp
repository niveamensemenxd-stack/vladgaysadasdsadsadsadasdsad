#include "arm_modifier.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <thread>
#include <vector>

#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <sdk/sdk.h>
#include <sdk/math/math.h>
#include <game/game.h>
#include <settings.h>

namespace arm_modifier
{
	namespace
	{
		constexpr std::size_t k_max_depth = 8;
		constexpr std::size_t k_max_nodes = 4096;
		constexpr int k_validate_value = 0x6;
		constexpr float k_min_size = 0.1f;
		constexpr float k_max_size = 5000.0f;

		bool is_finite_vec(const math::vector3& v)
		{
			return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
		}

		bool size_is_reasonable(const math::vector3& size)
		{
			if (!is_finite_vec(size))
				return false;
			if (size.x < k_min_size || size.y < k_min_size || size.z < k_min_size)
				return false;
			if (size.x > k_max_size || size.y > k_max_size || size.z > k_max_size)
				return false;
			return true;
		}

		bool is_valid_primitive(std::uintptr_t primitive)
		{
			if (!primitive || !Offsets::Primitive::Validate)
				return false;
			return memory->read<int>(primitive + Offsets::Primitive::Validate) == k_validate_value;
		}

		void collect_descendants(const rbx::instance_t& root, std::vector<rbx::instance_t>& out, std::size_t depth)
		{
			if (depth > k_max_depth || out.size() >= k_max_nodes)
				return;

			for (const auto& child : root.get_children())
			{
				if (out.size() >= k_max_nodes)
					return;
				if (child.address == 0)
					continue;
				out.push_back(child);
				collect_descendants(child, out, depth + 1);
			}
		}

		std::uint8_t to_byte(float value)
		{
			return static_cast<std::uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f);
		}

		void write_part_color(std::uintptr_t part_address, std::uint8_t r, std::uint8_t g, std::uint8_t b)
		{
			if (!part_address || !Offsets::BasePart::Color3)
				return;

			const std::uintptr_t addr = part_address + Offsets::BasePart::Color3;
			std::uint32_t current = memory->read<std::uint32_t>(addr);
			const std::uint32_t packed = static_cast<std::uint32_t>(r)
				| (static_cast<std::uint32_t>(g) << 8)
				| (static_cast<std::uint32_t>(b) << 16)
				| (current & 0xFF000000u);
			memory->write<std::uint32_t>(addr, packed);
		}

		rbx::instance_t find_camera()
		{
			rbx::instance_t workspace = game::workspace;
			if (workspace.address == 0 && game::datamodel.address != 0)
				workspace = game::datamodel.find_first_child_by_class("Workspace");
			if (workspace.address == 0)
				return rbx::instance_t(0);

			rbx::instance_t camera = workspace.find_first_child("CurrentCamera");
			if (camera.address == 0)
				camera = workspace.find_first_child_by_class("Camera");
			return camera;
		}

		void apply()
		{
			if (!settings::arm_modifier::enabled)
				return;

			rbx::instance_t camera = find_camera();
			if (camera.address == 0)
				return;

			std::vector<rbx::instance_t> nodes;
			nodes.reserve(64);
			collect_descendants(camera, nodes, 0);
			if (nodes.empty())
				return;

			const int material_index = std::clamp(settings::arm_modifier::material, 0, 6);
			static constexpr int k_material_ids[7] = { 0, 256, 272, 288, 512, 1088, 1568 };
			const std::int16_t material = static_cast<std::int16_t>(k_material_ids[material_index]);
			const bool apply_material = material > 0 && Offsets::Primitive::Material2;

			const std::uint8_t r = to_byte(settings::arm_modifier::color[0]);
			const std::uint8_t g = to_byte(settings::arm_modifier::color[1]);
			const std::uint8_t b = to_byte(settings::arm_modifier::color[2]);

			for (const auto& node : nodes)
			{
				const rbx::part_t part(node.address);
				rbx::primitive_t primitive = part.get_primitive();
				if (primitive.address == 0)
					continue;

				if (!is_valid_primitive(primitive.address))
					continue;

				const math::vector3 size = primitive.get_size();
				if (!size_is_reasonable(size))
					continue;

				if (apply_material)
					memory->write<std::int16_t>(primitive.address + Offsets::Primitive::Material2, material);

				write_part_color(node.address, r, g, b);
			}
		}

		void arm_modifier_thread()
		{
			while (true)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(200));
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
		std::thread(arm_modifier_thread).detach();
	}
}
