#include "titan_logo.h"
#include "titan_logodata.hpp"

#include "../../render/textures/texture.h"

#include <cstring>

namespace
{
	ID3D11ShaderResourceView* g_srv = nullptr;
	int g_width = 0;
	int g_height = 0;

	int read_be32(const unsigned char* p)
	{
		return (static_cast<int>(p[0]) << 24) |
			(static_cast<int>(p[1]) << 16) |
			(static_cast<int>(p[2]) << 8) |
			static_cast<int>(p[3]);
	}

	void read_png_size(const unsigned char* data, unsigned int size)
	{
		g_width = 0;
		g_height = 0;

		static const unsigned char signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
		if (!data || size < 24 || std::memcmp(data, signature, 8) != 0)
			return;
		if (std::memcmp(data + 12, "IHDR", 4) != 0)
			return;

		g_width = read_be32(data + 16);
		g_height = read_be32(data + 20);
	}
}

void titan_logo::load(ID3D11Device* device)
{
	if (g_srv || !device)
		return;

	g_srv = D3D11CreateTextureFromBytes(
		device,
		assets::logo_png,
		assets::logo_png_size);

	read_png_size(assets::logo_png, assets::logo_png_size);
}

void titan_logo::release()
{
	if (g_srv)
	{
		g_srv->Release();
		g_srv = nullptr;
	}
}

void* titan_logo::srv()
{
	return g_srv;
}

int titan_logo::width()
{
	return g_width;
}

int titan_logo::height()
{
	return g_height;
}
