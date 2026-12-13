#pragma once

#include <d3d11.h>
#include <cstdint>

namespace native_chams
{
	// Draws 3D character chams into the supplied backbuffer.
	void render_device(ID3D11Device* device, ID3D11DeviceContext* context,
		ID3D11RenderTargetView* rtv, std::uint32_t width, std::uint32_t height);

	// Patches IDXGISwapChain::Present on every DXGI swapchain interface vtable
	// that exists in this process, so the game's own swapchain is captured.
	bool install_d3d11_hook();

	// True while the game's Present is firing (overlay must not double-draw).
	bool game_present_recent();

	// Appends one line to %LOCALAPPDATA%\vladgay\chams.log.
	void diag(const char* fmt, ...);

	void reset();
}
