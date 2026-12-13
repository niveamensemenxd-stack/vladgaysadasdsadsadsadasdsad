#include "titan_fonts.h"

#include <imgui/imgui.h>

namespace titan_fonts
{
	ImFont* body = nullptr;
	ImFont* title = nullptr;

	void load()
	{
		ImGuiIO& io = ImGui::GetIO();

		body = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 15.f);
		title = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\seguisb.ttf", 18.f);

		if (!body)
			body = io.Fonts->AddFontDefault();
		if (!title)
			title = body;
	}
}
