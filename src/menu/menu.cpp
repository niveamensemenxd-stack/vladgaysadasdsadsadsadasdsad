#include "menu.h"
#include <Offsets/Offsets.hpp>

#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

#include <menu/titan/titan_ui.h>
#include <menu/titan/titan_fonts.h>
#include <menu/titan/titan_logo.h>
#include <menu/titan/titan_colors.hpp>
#include <menu/titan/titan_style.h>

#include <settings.h>
#include <cache/cache.h>
#include <gamesupport/bladeball/bladeball.h>
#include <gamesupport/gamesupport.h>
#include <menu/keybind/keybind.h>
#include <features/explorer/explorer.h>
#include <features/explorer/globals.h>
#include <features/config/config.h>
#include <features/movement/teleport/teleport.h>
#include <cache/custom_entities/custom_entities.h>
#include <memory/memory.h>
#include <game/game.h>
#include <Offsets/Offsets.hpp>
#include <features/aimbot/aimbot.h>
#include <features/avatarmanager/avatarmanager.h>
#include <render/render.h>
#include "../../render/3d/main_api.hpp"
#include "../../render/3d/texture/texture_cache.hpp"
#include "../../ext/font/config/font_config.h"
#include "../../ext/font/tahoma.h"
#include "../../ext/font/sp7.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

extern ImFont* esp_font;
extern ImFont* esp_font_tahoma;
extern ImFont* esp_font_sp7;
extern ImFont* esp_font_arial;

class AvatarManager;
extern std::unique_ptr<AvatarManager> g_avatar_manager;

namespace helper
{
    void draw_text_outlined(ImDrawList* draw, ImFont* font, float font_size, ImVec2 pos, ImU32 col, const char* text_begin, const char* text_end = nullptr);
    void corner_box(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 col, float thickness = 1.f);
}

#define PROJECT_NAME    external_config::cheat_name.c_str()

bool Menu::Initialize(HWND hWnd, ID3D11Device* pDevice, ID3D11DeviceContext* pDeviceContext)
{
    (void)hWnd;
    (void)pDeviceContext;

    IMGUI_CHECKVERSION();
    if (!ImGui::GetCurrentContext())
        ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImGui::StyleColorsDark();

    colors::accent = ImVec4(
        settings::menu::titan_accent[0],
        settings::menu::titan_accent[1],
        settings::menu::titan_accent[2],
        settings::menu::titan_accent[3]);

    titan_style::apply();
    titan_fonts::load();
    titan_logo::load(pDevice);

    m_bInitialized = true;
    return true;
}

void Menu::Render()
{
    if (!m_bInitialized) return;
    DrawMenu();
}

void Menu::DrawWatermark()
{
    if (!settings::menu::watermark)
        return;

    ImGuiStyle& style = ImGui::GetStyle();

    static const char* separators[] = { " | ", " - ", " / ", " :: ", "  ", " \xC2\xB7 " };
    const char* sep = separators[std::clamp(settings::watermark::separator_type, 0, 5)];

    std::string wm_text;
    auto append = [&](const std::string& s) {
        if (s.empty()) return;
        if (!wm_text.empty()) wm_text += sep;
        wm_text += s;
    };

    if (settings::watermark::show_cheat_name)
        append(external_config::cheat_name);

    if (settings::watermark::show_display_name || settings::watermark::show_username)
    {
        std::string player_str;
        auto local = cache::get_local_player();
        if (local.instance.address != 0)
        {
            if (settings::watermark::show_display_name && !local.display_name.empty())
                player_str = local.display_name;
            if (settings::watermark::show_username && !local.name.empty())
            {
                if (!player_str.empty())
                    player_str += " (@" + local.name + ")";
                else
                    player_str = "@" + local.name;
            }
        }
        append(player_str);
    }

    if (settings::watermark::show_fps)
        append(std::to_string(static_cast<int>(ImGui::GetIO().Framerate)) + " fps");

    if (settings::watermark::show_ping)
    {
        try
        {
            if (game::datamodel.address)
            {
                rbx::instance_t stats = game::datamodel.find_first_child_by_class("Stats");
                if (stats.address)
                {
                    rbx::instance_t network = stats.find_first_child("Network");
                    if (network.address)
                    {
                        rbx::instance_t ping_item = network.find_first_child("ServerStatsItem");
                        if (ping_item.address)
                        {
                            float ping_val = memory->read<float>(ping_item.address + Offsets::StatsItem::Value);
                            append(std::to_string(static_cast<int>(ping_val * 1000.0f)) + "ms");
                        }
                    }
                }
            }
        }
        catch (...) {}
    }

    if (settings::watermark::show_server_ip)
    {
        try
        {
            if (game::datamodel.address)
            {
                std::string ip = memory->read_string(game::datamodel.address + Offsets::DataModel::ServerIP);
                if (!ip.empty() && ip != "Unknown")
                    append(ip);
            }
        }
        catch (...) {}
    }

    if (wm_text.empty()) wm_text = external_config::cheat_name;

    ImU32 text_col;
    if (settings::watermark::rainbow)
    {
        float t = static_cast<float>(ImGui::GetTime()) * settings::watermark::rainbow_speed;
        float r = sinf(t) * 0.5f + 0.5f;
        float g = sinf(t + 2.094f) * 0.5f + 0.5f;
        float b = sinf(t + 4.189f) * 0.5f + 0.5f;
        text_col = IM_COL32(static_cast<int>(r * 255), static_cast<int>(g * 255), static_cast<int>(b * 255), 255);
    }
    else
    {
        text_col = ImGui::ColorConvertFloat4ToU32({
            settings::watermark::text_color[0],
            settings::watermark::text_color[1],
            settings::watermark::text_color[2],
            settings::watermark::text_color[3]
        });
    }

    float text_width = ImGui::CalcTextSize(wm_text.c_str()).x;
    float wm_width = text_width + style.FramePadding.x * 2.0f + style.CellPadding.x * 2.0f;
    float wm_height = ImGui::GetFrameHeight() + style.CellPadding.y * 2.0f + style.WindowBorderSize * 5.0f;

    ImGuiWindowFlags wm_flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav;
    if (!render->running)
        wm_flags |= ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs;

    ImGui::SetNextWindowSize(ImVec2(wm_width, wm_height), ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2(settings::watermark::pos_x, settings::watermark::pos_y), settings::watermark::pos_dirty ? ImGuiCond_Always : ImGuiCond_Once);
    if (settings::watermark::pos_dirty)
        settings::watermark::pos_dirty = false;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    bool wm_open = ImGui::Begin("##Watermark", (bool*)0, wm_flags);
    ImGui::PopStyleVar(2);

    if (wm_open)
    {
        ImVec2 pos = ImGui::GetWindowPos();
        settings::watermark::pos_x = pos.x;
        settings::watermark::pos_y = pos.y;

        ImRect window_bb(ImGui::GetCurrentWindow()->Rect());
        ImGuiWindow* window = ImGui::GetCurrentWindow();

        window->DrawList->AddRectFilled(window_bb.Min, window_bb.Max, ImGui::GetColorU32(ImGuiCol_WindowBg));

        if (style.WindowBorderSize > 0.0f)
        {
            window->DrawList->AddRect(window_bb.Min, window_bb.Max, ImGui::GetColorU32(ImGuiCol_Border), style.WindowRounding, ImDrawFlags_None, style.WindowBorderSize);
            window->DrawList->AddLine(window_bb.Min + ImVec2(style.WindowBorderSize, 0.0f), ImVec2(window_bb.Max.x - style.WindowBorderSize, window_bb.Min.y), ImGui::GetColorU32(ImGuiCol_Border), style.WindowBorderSize);

            if (settings::watermark::rainbow)
            {
                float t = static_cast<float>(ImGui::GetTime()) * settings::watermark::rainbow_speed;
                ImU32 c1 = IM_COL32(static_cast<int>((sinf(t) * 0.5f + 0.5f) * 255), static_cast<int>((sinf(t + 2.094f) * 0.5f + 0.5f) * 255), static_cast<int>((sinf(t + 4.189f) * 0.5f + 0.5f) * 255), 255);
                ImU32 c2 = IM_COL32(static_cast<int>((sinf(t + 1.0f) * 0.5f + 0.5f) * 255), static_cast<int>((sinf(t + 3.094f) * 0.5f + 0.5f) * 255), static_cast<int>((sinf(t + 5.189f) * 0.5f + 0.5f) * 255), 255);
                window->DrawList->AddLine(window_bb.Min + ImVec2(style.WindowBorderSize, style.WindowBorderSize * 1.0f), ImVec2(window_bb.Max.x - style.WindowBorderSize, window_bb.Min.y + style.WindowBorderSize * 1.0f), c1, style.WindowBorderSize);
                window->DrawList->AddLine(window_bb.Min + ImVec2(style.WindowBorderSize, style.WindowBorderSize * 2.0f), ImVec2(window_bb.Max.x - style.WindowBorderSize, window_bb.Min.y + style.WindowBorderSize * 2.0f), c2, style.WindowBorderSize);
            }
            else
            {
                window->DrawList->AddLine(window_bb.Min + ImVec2(style.WindowBorderSize, style.WindowBorderSize * 1.0f), ImVec2(window_bb.Max.x - style.WindowBorderSize, window_bb.Min.y + style.WindowBorderSize * 1.0f), ImGui::GetColorU32(ImGuiCol_Header), style.WindowBorderSize);
                window->DrawList->AddLine(window_bb.Min + ImVec2(style.WindowBorderSize, style.WindowBorderSize * 2.0f), ImVec2(window_bb.Max.x - style.WindowBorderSize, window_bb.Min.y + style.WindowBorderSize * 2.0f), ImGui::GetColorU32(ImGuiCol_HeaderActive), style.WindowBorderSize);
            }

            window->DrawList->AddLine(window_bb.Min + ImVec2(style.WindowBorderSize, style.WindowBorderSize * 3.0f), ImVec2(window_bb.Max.x - style.WindowBorderSize, window_bb.Min.y + style.WindowBorderSize * 3.0f), ImGui::GetColorU32(ImGuiCol_Border), style.WindowBorderSize);
            window->DrawList->AddLine(ImVec2(window_bb.Min.x + style.WindowBorderSize, window_bb.Max.y - style.WindowBorderSize), ImVec2(window_bb.Max.x - style.WindowBorderSize, window_bb.Max.y - style.WindowBorderSize), ImGui::GetColorU32(ImGuiCol_Border), style.WindowBorderSize);
        }

        ImVec2 text_pos = window_bb.Min + ImVec2(style.FramePadding.x + style.CellPadding.x, style.CellPadding.y + style.WindowBorderSize * 4.0f);

        window->DrawList->AddText(text_pos + ImVec2(1, 1), IM_COL32(0, 0, 0, 200), wm_text.c_str());
        window->DrawList->AddText(text_pos + ImVec2(-1, -1), IM_COL32(0, 0, 0, 200), wm_text.c_str());
        window->DrawList->AddText(text_pos + ImVec2(1, -1), IM_COL32(0, 0, 0, 200), wm_text.c_str());
        window->DrawList->AddText(text_pos + ImVec2(-1, 1), IM_COL32(0, 0, 0, 200), wm_text.c_str());

        window->DrawList->AddText(text_pos, text_col, wm_text.c_str());
    }
    ImGui::End();
}

void Menu::DrawMenu()
{
    if (!m_bInitialized) return;

    m_bMenuVisible = true;

    float dpi_scale = ImGui_ImplWin32_GetDpiScaleForHwnd(render->detail->window);
    if (dpi_scale <= 0.f)
        dpi_scale = 1.f;

    titan_ui::render(dpi_scale);
}

void Menu::Shutdown()
{
    if (!m_bInitialized) return;
    m_bInitialized = false;
    titan_logo::release();
}

void Menu::InvalidateDeviceObjects()
{
    if (!m_bInitialized) return;

    ImGui_ImplDX11_InvalidateDeviceObjects();
}

void Menu::CreateDeviceObjects()
{
    if (!m_bInitialized) return;

    ImGui_ImplDX11_CreateDeviceObjects();
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
bool Menu::HandleMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (!m_bInitialized) return false;

    return ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam);
}
