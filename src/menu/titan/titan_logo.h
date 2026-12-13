#pragma once

#include <d3d11.h>

namespace titan_logo
{
	void load(ID3D11Device* device);
	void release();
	void* srv();
	int width();
	int height();
}
