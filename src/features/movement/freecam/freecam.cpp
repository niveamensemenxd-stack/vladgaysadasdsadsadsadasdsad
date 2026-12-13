#include "freecam.h"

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

namespace
{
    bool key_down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

    constexpr int CAMERA_TYPE_SCRIPTABLE = 5;

    struct freecam_state_t
    {
        bool captured = false;
        int orig_camera_type = 0;
        math::vector3 orig_position{};
        std::chrono::steady_clock::time_point last_tick{};
    };
}

void movement::freecam::run()
{
    keybind::keybind_t freecam_kb{};
    freecam_state_t st{};
    bool was_active = false;

    for (;;)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(8));

        if (!memory->attached.load(std::memory_order_acquire))
            continue;

        freecam_kb.key = settings::movement::freecam::keybind;
        freecam_kb.mode = static_cast<keybind::activation_mode>(settings::movement::freecam::activation_mode);

        bool is_active = settings::movement::freecam::enabled && keybind::is_active(freecam_kb);

        if (!is_active)
        {
            if (was_active)
            {
                if (st.captured && game::camera != 0)
                {
                    try
                    {

                        memory->write<int>(game::camera + Offsets::Camera::CameraType, st.orig_camera_type);
                        if (settings::movement::freecam::revert_on_disable)
                            memory->write<math::vector3>(game::camera + Offsets::Camera::Position, st.orig_position);
                    }
                    catch (...) {}
                }
                was_active = false;
                st.captured = false;
            }
            continue;
        }

        if (game::camera == 0 || game::datamodel.address == 0) continue;

        try
        {
            if (!st.captured)
            {
                st.orig_camera_type = memory->read<int>(game::camera + Offsets::Camera::CameraType);
                st.orig_position    = memory->read<math::vector3>(game::camera + Offsets::Camera::Position);
                st.captured = true;
                st.last_tick = std::chrono::steady_clock::now();
            }

            memory->write<int>(game::camera + Offsets::Camera::CameraType, CAMERA_TYPE_SCRIPTABLE);

            math::matrix3 rotation = memory->read<math::matrix3>(game::camera + Offsets::Camera::Rotation);
            math::vector3 current_position = memory->read<math::vector3>(game::camera + Offsets::Camera::Position);

            math::vector3 move_direction(0.0f, 0.0f, 0.0f);
            if (key_down('W')) move_direction.z -= 1.0f;
            if (key_down('S')) move_direction.z += 1.0f;
            if (key_down('A')) move_direction.x -= 1.0f;
            if (key_down('D')) move_direction.x += 1.0f;

            if (key_down(VK_SPACE) || key_down('E'))                { move_direction.y += 1.0f; }
            if (key_down(VK_LCONTROL) || key_down(VK_CONTROL) || key_down('Q')) { move_direction.y -= 1.0f; }

            auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - st.last_tick).count();
            if (dt <= 0.0f || dt > 0.1f) dt = 0.008f;
            st.last_tick = now;

            if (move_direction.length() > 0.0f)
            {
                move_direction = move_direction.normalized();
                math::vector3 rotated_direction = rotation * move_direction;

                float move_speed = key_down(VK_SHIFT)
                    ? settings::movement::freecam::sprint_speed
                    : settings::movement::freecam::speed;

                math::vector3 new_position = current_position + (rotated_direction * (move_speed * dt));
                memory->write<math::vector3>(game::camera + Offsets::Camera::Position, new_position);
            }
            else
            {

                memory->write<math::vector3>(game::camera + Offsets::Camera::Position, current_position);
            }

            was_active = true;
        }
        catch (...) { continue; }
    }
}
