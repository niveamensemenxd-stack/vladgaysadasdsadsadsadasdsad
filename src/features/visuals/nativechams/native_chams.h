#pragma once

#include <d3d11.h>
#include <cstdint>

namespace native_chams
{
	// Draws 3D character chams straight through the overlay's D3D11 device.
	// Call after the render target is bound/cleared and before ImGui submits.
	void render(ID3D11Device* device, ID3D11DeviceContext* context,
		ID3D11RenderTargetView* rtv, std::uint32_t width, std::uint32_t height);

	void reset();
}
