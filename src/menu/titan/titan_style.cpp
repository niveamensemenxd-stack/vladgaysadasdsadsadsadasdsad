#include "titan_style.h"
#include "titan_colors.hpp"

#include <imgui/imgui.h>

void titan_style::apply()
{
	ImGuiStyle& imgui_style = ImGui::GetStyle();

	imgui_style.WindowRounding    = 0.f;
	imgui_style.ChildRounding     = 0.f;
	imgui_style.FrameRounding     = 0.f;
	imgui_style.PopupRounding     = 0.f;
	imgui_style.ScrollbarRounding = 0.f;
	imgui_style.GrabRounding      = 0.f;
	imgui_style.TabRounding       = 0.f;

	imgui_style.WindowBorderSize = 0.f;
	imgui_style.ChildBorderSize  = 1.f;
	imgui_style.FrameBorderSize  = 1.f;
	imgui_style.PopupBorderSize  = 1.f;

	imgui_style.WindowPadding    = ImVec2(0.f, 0.f);
	imgui_style.FramePadding     = ImVec2(8.f, 5.f);
	imgui_style.ItemSpacing      = ImVec2(8.f, 6.f);
	imgui_style.ItemInnerSpacing = ImVec2(6.f, 4.f);
	imgui_style.ScrollbarSize    = 8.f;
	imgui_style.GrabMinSize      = 8.f;

	ImVec4* c = imgui_style.Colors;

	c[ImGuiCol_Text]                  = colors::text;
	c[ImGuiCol_TextDisabled]          = colors::text_muted;
	c[ImGuiCol_WindowBg]              = colors::bg;
	c[ImGuiCol_ChildBg]               = colors::bg_panel;
	c[ImGuiCol_PopupBg]               = colors::bg_panel;
	c[ImGuiCol_Border]                = colors::border;
	c[ImGuiCol_BorderShadow]          = ImVec4(0.f, 0.f, 0.f, 0.f);
	c[ImGuiCol_FrameBg]               = colors::bg_deep;
	c[ImGuiCol_FrameBgHovered]        = colors::bg_hover;
	c[ImGuiCol_FrameBgActive]         = colors::bg_active;
	c[ImGuiCol_TitleBg]               = colors::bg_header;
	c[ImGuiCol_TitleBgActive]         = colors::bg_header;
	c[ImGuiCol_TitleBgCollapsed]      = colors::bg_header;
	c[ImGuiCol_MenuBarBg]             = colors::bg_header;
	c[ImGuiCol_ScrollbarBg]           = colors::bg_deep;
	c[ImGuiCol_ScrollbarGrab]         = colors::border;
	c[ImGuiCol_ScrollbarGrabHovered]  = colors::text_muted;
	c[ImGuiCol_ScrollbarGrabActive]   = colors::accent;
	c[ImGuiCol_CheckMark]             = colors::accent;
	c[ImGuiCol_SliderGrab]            = colors::accent;
	c[ImGuiCol_SliderGrabActive]      = colors::accent;
	c[ImGuiCol_Button]                = colors::bg_panel;
	c[ImGuiCol_ButtonHovered]         = colors::bg_hover;
	c[ImGuiCol_ButtonActive]          = colors::bg_active;
	c[ImGuiCol_Header]                = colors::bg_hover;
	c[ImGuiCol_HeaderHovered]         = colors::bg_active;
	c[ImGuiCol_HeaderActive]          = colors::accent_glow;
	c[ImGuiCol_Separator]             = colors::border;
	c[ImGuiCol_SeparatorHovered]      = colors::accent;
	c[ImGuiCol_SeparatorActive]       = colors::accent;
	c[ImGuiCol_ResizeGrip]            = colors::border;
	c[ImGuiCol_ResizeGripHovered]     = colors::accent_glow;
	c[ImGuiCol_ResizeGripActive]      = colors::accent;
	c[ImGuiCol_TextSelectedBg]        = colors::accent_glow;
	c[ImGuiCol_DragDropTarget]        = colors::accent;
	c[ImGuiCol_NavHighlight]          = colors::accent;
	c[ImGuiCol_NavWindowingHighlight] = colors::accent;
	c[ImGuiCol_NavWindowingDimBg]     = ImVec4(0.f, 0.f, 0.f, 0.5f);
	c[ImGuiCol_ModalWindowDimBg]      = ImVec4(0.f, 0.f, 0.f, 0.55f);
}
