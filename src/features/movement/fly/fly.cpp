#include "fly.h"

#include <game/game.h>
#include <cache/cache.h>
#include <sdk/math/math.h>
#include <sdk/sdk.h>
#include <memory/memory.h>
#include <Offsets/Offsets.hpp>
#include <settings.h>
#include <menu/keybind/keybind.h>

#include <windows.h>
#include <thread>
#include <chrono>
#include <mutex>

namespace
{
    bool key_down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

    struct fly_state_t
    {
        bool captured_original = false;
        bool orig_platform_stand = false;
        float orig_gravity = 196.2f;
        std::chrono::steady_clock::time_point last_tick{};
    };

    void write_platform_stand(std::uint64_t humanoid, bool value)
    {
        if (!humanoid) return;
        try { memory->write<bool>(humanoid + Offsets::Humanoid::PlatformStand, value); } catch (...) {}
    }
}

static void fly_hack(fly_state_t& st)
{
    if (game::datamodel.address == 0) return;

    auto local = cache::get_local_player();
    if (local.instance.address == 0) return;

    auto root_it = local.parts.find("HumanoidRootPart");
    if (root_it == local.parts.end() || root_it->second.address == 0) return;

    if (game::camera == 0) return;

    rbx::humanoid_t::write_gravity(0.0f);
    write_platform_stand(local.humanoid.address, true);

    try
    {
        rbx::primitive_t prim = root_it->second.get_primitive();
        if (prim.address == 0) return;

        math::matrix3 rotation = memory->read<math::matrix3>(game::camera + Offsets::Camera::Rotation);

        math::vector3 move_direction(0.0f, 0.0f, 0.0f);
        bool is_moving = false;

        if (key_down('W'))               { move_direction.z -= 1.0f; is_moving = true; }
        if (key_down('S'))               { move_direction.z += 1.0f; is_moving = true; }
        if (key_down('A'))               { move_direction.x -= 1.0f; is_moving = true; }
        if (key_down('D'))               { move_direction.x += 1.0f; is_moving = true; }

        if (key_down(VK_SPACE) || key_down('E'))                { move_direction.y += 1.0f; is_moving = true; }
        if (key_down(VK_LCONTROL) || key_down(VK_CONTROL) || key_down('Q')) { move_direction.y -= 1.0f; is_moving = true; }

        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - st.last_tick).count();
        if (dt <= 0.0f || dt > 0.1f) dt = 0.008f;
        st.last_tick = now;

        const bool sprint = key_down(VK_SHIFT);
        const float base_speed = settings::movement::flyhack::speed;
        const float speed = sprint ? base_speed * 2.0f : base_speed;

        math::vector3 current_position = prim.get_position();

        try { memory->write<math::vector3>(prim.address + Offsets::Primitive::AssemblyLinearVelocity, math::vector3(0.0f, 0.0f, 0.0f)); } catch (...) {}

        if (!is_moving)
        {

            if (settings::movement::flyhack::mode == 0)
            {
                if (game::datamodel.address != 0)
                {
                    uint64_t workspace = memory->read<uint64_t>(game::datamodel.address + Offsets::DataModel::Workspace);
                    if (workspace != 0)
                    {
                        uint64_t world = memory->read<uint64_t>(workspace + Offsets::Workspace::ReadOnlyGravity);
                        if (world != 0) memory->write<float>(world + Offsets::World::Gravity, 0.0f);
                    }
                }
                memory->write<math::vector3>(prim.address + Offsets::Primitive::Position, current_position);
            }
            else
            {
                memory->write<math::vector3>(prim.address + Offsets::Primitive::Position, current_position);
            }
            return;
        }

        move_direction = move_direction.normalized();
        math::vector3 rotated_direction = rotation * move_direction;

        if (settings::movement::flyhack::mode == 0)
        {

            if (game::datamodel.address != 0)
            {
                uint64_t workspace = memory->read<uint64_t>(game::datamodel.address + Offsets::DataModel::Workspace);
                if (workspace != 0)
                {
                    uint64_t world = memory->read<uint64_t>(workspace + Offsets::Workspace::ReadOnlyGravity);
                    if (world != 0) memory->write<float>(world + Offsets::World::Gravity, 0.0f);
                }
            }
            math::vector3 new_velocity = rotated_direction * speed;
            memory->write<math::vector3>(prim.address + Offsets::Primitive::AssemblyLinearVelocity, new_velocity);
        }
        else if (settings::movement::flyhack::mode == 1)
        {

            math::vector3 new_position = current_position + (rotated_direction * (speed * dt));
            memory->write<math::vector3>(prim.address + Offsets::Primitive::Position, new_position);
        }
        else if (settings::movement::flyhack::mode == 2)
        {

            math::matrix3 current_rotation = prim.get_rotation();
            math::vector3 new_position = current_position + (rotated_direction * (speed * dt));
            memory->write<math::vector3>(prim.address + Offsets::Primitive::Position, new_position);
            memory->write<math::matrix3>(prim.address + Offsets::Primitive::Rotation, current_rotation);
        }
    }
    catch (...) {}
}

void movement::fly::run()
{
    keybind::keybind_t flyhack_kb{};
    fly_state_t st{};
    bool flyhack_was_active = false;

    for (;;)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));

        flyhack_kb.key = settings::movement::flyhack::keybind;
        flyhack_kb.mode = static_cast<keybind::activation_mode>(settings::movement::flyhack::activation_mode);

        bool flyhack_is_active = settings::movement::flyhack::enabled && keybind::is_active(flyhack_kb);

        if (flyhack_is_active)
        {
            if (!st.captured_original)
            {
                auto local = cache::get_local_player();
                if (local.humanoid.address)
                {
                    try { st.orig_platform_stand = memory->read<bool>(local.humanoid.address + Offsets::Humanoid::PlatformStand); } catch (...) { st.orig_platform_stand = false; }
                }
                st.orig_gravity = 196.2f;
                st.captured_original = true;
                st.last_tick = std::chrono::steady_clock::now();
            }
            fly_hack(st);
            flyhack_was_active = true;
        }
        else if (flyhack_was_active)
        {
            rbx::humanoid_t::write_gravity(st.orig_gravity);
            auto local = cache::get_local_player();
            if (local.humanoid.address) write_platform_stand(local.humanoid.address, st.orig_platform_stand);
            flyhack_was_active = false;
            st.captured_original = false;
        }
    }
}
