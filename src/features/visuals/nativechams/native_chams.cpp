#include "native_chams.h"

#include <settings.h>
#include <cache/cache.h>
#include <features/esp/parser/meshparser.h>
#include <game/game.h>
#include <sdk/math/math.h>
#include <sdk/sdk.h>

#include <d3dcompiler.h>

#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "d3dcompiler.lib")

namespace native_chams
{
	void diag(const char* fmt, ...)
	{
		static std::mutex mtx;
		static FILE* file = nullptr;
		static bool opened = false;

		std::lock_guard<std::mutex> lock(mtx);
		if (!opened)
		{
			opened = true;
			char base[MAX_PATH]{};
			if (GetEnvironmentVariableA("LOCALAPPDATA", base, MAX_PATH))
			{
				char dir[MAX_PATH * 2]{};
				std::snprintf(dir, sizeof(dir), "%s\\vladgay", base);
				CreateDirectoryA(dir, nullptr);
				char path[MAX_PATH * 4]{};
				std::snprintf(path, sizeof(path), "%s\\chams.log", dir);
				if (fopen_s(&file, path, "a") != 0)
					file = nullptr;
			}
		}
		if (!file)
			return;

		SYSTEMTIME st{};
		GetLocalTime(&st);
		std::fprintf(file, "[%02d:%02d:%02d.%03d] ", st.wHour, st.wMinute,
			st.wSecond, st.wMilliseconds);
		va_list ap;
		va_start(ap, fmt);
		std::vfprintf(file, fmt, ap);
		va_end(ap);
		std::fputc('\n', file);
		std::fflush(file);
	}

	namespace
	{
		bool diag_due(long long& last, long long period_ms)
		{
			const long long now = std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count();
			if (now - last < period_ms)
				return false;
			last = now;
			return true;
		}

		constexpr char k_hlsl[] = R"HLSL(
cbuffer Frame : register(b0)
{
    float4 r0;
    float4 r1;
    float4 r2;
    float4 wpos;
    float4 v0;
    float4 v1;
    float4 v2;
    float4 v3;
    float4 viewport;
    float4 inv_size;
};

cbuffer Cham : register(b13)
{
    float4 color;
    float4 glow;
    float time;
    int mode;
    float opacity;
    float3 pad;
};

struct VSIn
{
    float3 pos : POSITION;
    float3 nrm : NORMAL;
};

struct VSOut
{
    float4 pos : SV_POSITION;
    float3 nrm : TEXCOORD0;
    float3 wpos : TEXCOORD1;
};

VSOut vs_main(VSIn i)
{
    float3 wp = float3(dot(r0.xyz, i.pos), dot(r1.xyz, i.pos), dot(r2.xyz, i.pos)) + wpos.xyz;

    float3 nl = i.nrm * inv_size.xyz;
    float3 wn = float3(
        dot(r0.xyz * inv_size.xyz, nl),
        dot(r1.xyz * inv_size.xyz, nl),
        dot(r2.xyz * inv_size.xyz, nl));

    VSOut o;
    o.pos = float4(dot(v0, float4(wp, 1.0)), dot(v1, float4(wp, 1.0)),
                   dot(v2, float4(wp, 1.0)), dot(v3, float4(wp, 1.0)));
    o.pos.x *= viewport.x;
    o.pos.y *= viewport.y;
    o.nrm = float3(dot(v0.xyz, wn), dot(v1.xyz, wn), dot(v2.xyz, wn));
    o.wpos = wp;
    return o;
}

struct Out
{
    float4 c : SV_TARGET;
};

float hash21(float2 p)
{
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float vnoise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + float2(1.0, 0.0));
    float c = hash21(i + float2(0.0, 1.0));
    float d = hash21(i + float2(1.0, 1.0));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float fbm2(float2 p)
{
    float a = 0.0;
    float w = 0.5;
    [unroll] for (int k = 0; k < 4; ++k)
    {
        a += w * vnoise(p);
        p = p * 2.02 + 7.3;
        w *= 0.5;
    }
    return a;
}

float3 hue_rot(float3 c, float h)
{
    float3 k = float3(0.57735, 0.57735, 0.57735);
    return c * cos(h) + cross(k, c) * sin(h) + k * dot(k, c) * (1.0 - cos(h));
}

void add_glow(inout float3 c, inout float a, float mask)
{
    float w = saturate(mask) * glow.a;
    float t = w / (1.0 + w);
    c = lerp(c, glow.rgb, t);
    c += glow.rgb * t * t * 0.65;
    a = saturate(a + t * (1.0 - a) * 0.85);
}

Out ps_main(VSOut i)
{
    float3 N = normalize(i.nrm);
    float3 fill = color.rgb;
    float a = opacity;
    float ndl = saturate(dot(N, normalize(float3(0.40, -0.62, 0.68))));
    float rim = saturate(1.0 - abs(N.z));
    float2 uv = i.wpos.xy + i.wpos.z;
    float3 c = fill;
    float gmask = 0.0;

    switch (mode)
    {
    case 0:
        c = fill * (0.84 + ndl * 0.16);
        gmask = 0.0;
        break;
    case 1:
        c = fill * (0.30 + ndl * 0.78);
        gmask = rim * 0.20;
        break;
    case 2:
        c = fill * (0.34 + saturate(N.y * 0.5 + 0.5) * 0.60);
        gmask = 0.0;
        break;
    case 3:
        c = fill * (0.22 + rim * 0.55);
        a *= saturate(0.16 + rim * 0.90);
        gmask = rim * 0.35;
        break;
    case 4:
    {
        float3 L = normalize(float3(0.42, -0.66, 0.62));
        float3 H = normalize(L + float3(0.0, 0.0, 1.0));
        c = fill * (0.14 + ndl * 0.42) + pow(saturate(dot(N, H)), 48.0) * 0.85;
        a *= saturate(0.38 + rim * 0.62);
        gmask = rim * 0.45;
    }
        break;
    case 5:
    {
        float n = fbm2(uv * 0.045 + time * 0.05);
        c = lerp(fill, float3(0.86, 0.94, 1.0), n * 0.35) * (0.30 + ndl * 0.70);
        a *= saturate(0.42 + rim * 0.58);
        gmask = rim * 0.30 + n * 0.20;
    }
        break;
    case 6:
        c = hue_rot(fill, rim * 3.4 + ndl * 1.2);
        a *= saturate(0.55 + rim * 0.45);
        gmask = rim * 0.30;
        break;
    case 7:
    {
        float n = fbm2(uv * 0.030 + float2(0.0, -time * 0.35));
        n = fbm2(uv * 0.055 + n * 1.3 + time * 0.10);
        float flame = smoothstep(0.28, 0.80, n);
        c = lerp(fill, float3(1.0, 0.45, 0.08), flame * 0.55) * (0.55 + flame * 0.65);
        gmask = flame * 0.55;
    }
        break;
    default:
        c = fill * (0.22 + rim * 0.35);
        gmask = rim * 0.85;
        break;
    }

    add_glow(c, a, gmask);

    Out o;
    o.c = float4(saturate(c), saturate(a));
    return o;
}
)HLSL";

		struct frame_cb
		{
			float r0[4];
			float r1[4];
			float r2[4];
			float wpos[4];
			float v0[4];
			float v1[4];
			float v2[4];
			float v3[4];
			float viewport[4];
			float inv_size[4];
		};
		static_assert(sizeof(frame_cb) % 16 == 0, "frame cbuffer must be 16-byte aligned");

		struct style_cb
		{
			float color[4];
			float glow[4];
			float time;
			int mode;
			float opacity;
			float pad[5];
		};
		static_assert(sizeof(style_cb) == 64, "style cbuffer must match HLSL layout");

		struct vertex
		{
			float x, y, z;
			float nx, ny, nz;
		};

		struct gpu_mesh
		{
			ID3D11Buffer* vb = nullptr;
			ID3D11Buffer* ib = nullptr;
			UINT index_count = 0;
		};

		// Every GPU resource is owned per device: the overlay device and the
		// game's device are different objects and cannot share buffers.
		struct device_ctx
		{
			ID3D11Device* device = nullptr;
			ID3D11DeviceContext* context = nullptr;

			ID3D11VertexShader* vs = nullptr;
			ID3D11PixelShader* ps = nullptr;
			ID3D11InputLayout* layout = nullptr;
			ID3D11Buffer* frame_cb = nullptr;
			ID3D11Buffer* style_cb = nullptr;
			ID3D11BlendState* blend = nullptr;
			ID3D11RasterizerState* raster = nullptr;
			ID3D11DepthStencilState* depth_on = nullptr;
			ID3D11DepthStencilState* depth_off = nullptr;
			ID3D11Texture2D* depth_tex = nullptr;
			ID3D11DepthStencilView* depth_view = nullptr;
			UINT depth_w = 0;
			UINT depth_h = 0;
			bool ready = false;

			std::unordered_map<std::uint64_t, gpu_mesh> meshes;
		};

		std::unordered_map<ID3D11Device*, device_ctx> g_devices;
		std::mutex g_devices_mtx;
		std::mutex g_render_mtx;

		void release_mesh(gpu_mesh& m)
		{
			if (m.vb) m.vb->Release();
			if (m.ib) m.ib->Release();
			m = {};
		}

		void release_device_ctx(device_ctx& d)
		{
			for (auto& kv : d.meshes)
				release_mesh(kv.second);
			d.meshes.clear();

			if (d.vs) d.vs->Release();
			if (d.ps) d.ps->Release();
			if (d.layout) d.layout->Release();
			if (d.frame_cb) d.frame_cb->Release();
			if (d.style_cb) d.style_cb->Release();
			if (d.blend) d.blend->Release();
			if (d.raster) d.raster->Release();
			if (d.depth_on) d.depth_on->Release();
			if (d.depth_off) d.depth_off->Release();
			if (d.depth_view) d.depth_view->Release();
			if (d.depth_tex) d.depth_tex->Release();

			ID3D11Device* device = d.device;
			d = {};
			d.device = device;
		}

		bool compile_stage(const char* entry, const char* target, ID3DBlob** out)
		{
			ID3DBlob* err = nullptr;
			const HRESULT hr = D3DCompile(
				k_hlsl, sizeof(k_hlsl) - 1, nullptr, nullptr, nullptr,
				entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, out, &err);
			if (err)
				err->Release();
			return SUCCEEDED(hr) && *out != nullptr;
		}

		bool ensure_device(device_ctx& d, ID3D11Device* device, ID3D11DeviceContext* context)
		{
			if (d.ready && d.device == device)
				return true;

			if (d.ready)
				release_device_ctx(d);

			d.device = device;
			d.context = context;

			ID3DBlob* vs_blob = nullptr;
			ID3DBlob* ps_blob = nullptr;
			if (!compile_stage("vs_main", "vs_5_0", &vs_blob) ||
				!compile_stage("ps_main", "ps_5_0", &ps_blob))
			{
				if (vs_blob) vs_blob->Release();
				if (ps_blob) ps_blob->Release();
				return false;
			}

			bool ok = SUCCEEDED(device->CreateVertexShader(
				vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(), nullptr, &d.vs))
				&& SUCCEEDED(device->CreatePixelShader(
					ps_blob->GetBufferPointer(), ps_blob->GetBufferSize(), nullptr, &d.ps));

			if (ok)
			{
				const D3D11_INPUT_ELEMENT_DESC desc[] = {
					{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,
						D3D11_INPUT_PER_VERTEX_DATA, 0 },
					{ "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12,
						D3D11_INPUT_PER_VERTEX_DATA, 0 },
				};
				ok = SUCCEEDED(device->CreateInputLayout(
					desc, 2, vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(),
					&d.layout));
			}

			vs_blob->Release();
			ps_blob->Release();

			if (!ok)
				return false;

			D3D11_BUFFER_DESC cb{};
			cb.Usage = D3D11_USAGE_DYNAMIC;
			cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			cb.ByteWidth = sizeof(frame_cb);
			ok = SUCCEEDED(device->CreateBuffer(&cb, nullptr, &d.frame_cb));
			cb.ByteWidth = sizeof(style_cb);
			ok = ok && SUCCEEDED(device->CreateBuffer(&cb, nullptr, &d.style_cb));

			if (ok)
			{
				D3D11_BLEND_DESC bd{};
				auto& rt = bd.RenderTarget[0];
				rt.BlendEnable = TRUE;
				rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
				rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
				rt.BlendOp = D3D11_BLEND_OP_ADD;
				rt.SrcBlendAlpha = D3D11_BLEND_ONE;
				rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
				rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
				rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
				ok = SUCCEEDED(device->CreateBlendState(&bd, &d.blend));
			}

			if (ok)
			{
				D3D11_RASTERIZER_DESC rd{};
				rd.FillMode = D3D11_FILL_SOLID;
				rd.CullMode = D3D11_CULL_NONE;
				rd.DepthClipEnable = TRUE;
				ok = SUCCEEDED(device->CreateRasterizerState(&rd, &d.raster));
			}

			if (ok)
			{
				D3D11_DEPTH_STENCIL_DESC dd{};
				dd.DepthEnable = TRUE;
				dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
				dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
				ok = SUCCEEDED(device->CreateDepthStencilState(&dd, &d.depth_on));

				dd.DepthEnable = FALSE;
				dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
				ok = ok && SUCCEEDED(device->CreateDepthStencilState(&dd, &d.depth_off));
			}

			d.ready = ok;
			return ok;
		}

		bool ensure_depth(device_ctx& d, std::uint32_t width, std::uint32_t height)
		{
			if (!width || !height)
				return false;
			if (d.depth_view && d.depth_w == width && d.depth_h == height)
				return true;

			if (d.depth_view) d.depth_view->Release();
			if (d.depth_tex) d.depth_tex->Release();
			d.depth_view = nullptr;
			d.depth_tex = nullptr;

			D3D11_TEXTURE2D_DESC td{};
			td.Width = width;
			td.Height = height;
			td.MipLevels = 1;
			td.ArraySize = 1;
			td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
			td.SampleDesc.Count = 1;
			td.Usage = D3D11_USAGE_DEFAULT;
			td.BindFlags = D3D11_BIND_DEPTH_STENCIL;

			if (FAILED(d.device->CreateTexture2D(&td, nullptr, &d.depth_tex)))
				return false;
			if (FAILED(d.device->CreateDepthStencilView(d.depth_tex, nullptr, &d.depth_view)))
				return false;

			d.depth_w = width;
			d.depth_h = height;
			return true;
		}

		void build_box(device_ctx& d, gpu_mesh& m)
		{
			const vertex verts[24] = {
				{ -0.5f, -0.5f, -0.5f, -1, 0, 0 }, { -0.5f, -0.5f,  0.5f, -1, 0, 0 },
				{ -0.5f,  0.5f,  0.5f, -1, 0, 0 }, { -0.5f,  0.5f, -0.5f, -1, 0, 0 },
				{  0.5f, -0.5f,  0.5f,  1, 0, 0 }, {  0.5f, -0.5f, -0.5f,  1, 0, 0 },
				{  0.5f,  0.5f, -0.5f,  1, 0, 0 }, {  0.5f,  0.5f,  0.5f,  1, 0, 0 },
				{ -0.5f, -0.5f, -0.5f, 0, -1, 0 }, {  0.5f, -0.5f, -0.5f, 0, -1, 0 },
				{  0.5f, -0.5f,  0.5f, 0, -1, 0 }, { -0.5f, -0.5f,  0.5f, 0, -1, 0 },
				{ -0.5f,  0.5f,  0.5f, 0,  1, 0 }, {  0.5f,  0.5f,  0.5f, 0,  1, 0 },
				{  0.5f,  0.5f, -0.5f, 0,  1, 0 }, { -0.5f,  0.5f, -0.5f, 0,  1, 0 },
				{ -0.5f, -0.5f, -0.5f, 0, 0, -1 }, { -0.5f,  0.5f, -0.5f, 0, 0, -1 },
				{  0.5f,  0.5f, -0.5f, 0, 0, -1 }, {  0.5f, -0.5f, -0.5f, 0, 0, -1 },
				{ -0.5f, -0.5f,  0.5f, 0, 0,  1 }, {  0.5f, -0.5f,  0.5f, 0, 0,  1 },
				{  0.5f,  0.5f,  0.5f, 0, 0,  1 }, { -0.5f,  0.5f,  0.5f, 0, 0,  1 },
			};
			const std::uint32_t idx[36] = {
				0, 1, 2, 0, 2, 3,
				4, 5, 6, 4, 6, 7,
				8, 9, 10, 8, 10, 11,
				12, 13, 14, 12, 14, 15,
				16, 17, 18, 16, 18, 19,
				20, 21, 22, 20, 22, 23,
			};

			D3D11_BUFFER_DESC bd{};
			bd.Usage = D3D11_USAGE_IMMUTABLE;
			bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
			bd.ByteWidth = sizeof(verts);
			D3D11_SUBRESOURCE_DATA sd{};
			sd.pSysMem = verts;
			if (FAILED(d.device->CreateBuffer(&bd, &sd, &m.vb)))
				return;

			bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
			bd.ByteWidth = sizeof(idx);
			sd.pSysMem = idx;
			if (FAILED(d.device->CreateBuffer(&bd, &sd, &m.ib)))
			{
				m.vb->Release();
				m.vb = nullptr;
				return;
			}
			m.index_count = 36;
		}

		bool build_from_mesh(device_ctx& d, const meshparser::parsed_mesh& mesh, gpu_mesh& m)
		{
			constexpr std::size_t k_max_faces = 20000;
			if (mesh.vertices.empty() || mesh.faces.empty())
				return false;

			const std::size_t face_count = mesh.faces.size() < k_max_faces
				? mesh.faces.size() : k_max_faces;

			std::vector<vertex> verts;
			verts.reserve(face_count * 3);

			for (std::size_t i = 0; i < face_count; ++i)
			{
				const auto& f = mesh.faces[i];
				if (f.a >= mesh.vertices.size() || f.b >= mesh.vertices.size() ||
					f.c >= mesh.vertices.size())
					continue;

				const auto& pa = mesh.vertices[f.a].position;
				const auto& pb = mesh.vertices[f.b].position;
				const auto& pc = mesh.vertices[f.c].position;

				const float e1x = pb.x - pa.x, e1y = pb.y - pa.y, e1z = pb.z - pa.z;
				const float e2x = pc.x - pa.x, e2y = pc.y - pa.y, e2z = pc.z - pa.z;
				float nx = e1y * e2z - e1z * e2y;
				float ny = e1z * e2x - e1x * e2z;
				float nz = e1x * e2y - e1y * e2x;
				const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
				if (len > 1e-9f)
				{
					nx /= len; ny /= len; nz /= len;
				}
				else
				{
					nx = mesh.vertices[f.a].normal.x;
					ny = mesh.vertices[f.a].normal.y;
					nz = mesh.vertices[f.a].normal.z;
				}

				verts.push_back({ pa.x, pa.y, pa.z, nx, ny, nz });
				verts.push_back({ pb.x, pb.y, pb.z, nx, ny, nz });
				verts.push_back({ pc.x, pc.y, pc.z, nx, ny, nz });
			}

			if (verts.size() < 3)
				return false;

			std::vector<std::uint32_t> idx(verts.size());
			for (std::size_t i = 0; i < idx.size(); ++i)
				idx[i] = static_cast<std::uint32_t>(i);

			D3D11_BUFFER_DESC bd{};
			bd.Usage = D3D11_USAGE_IMMUTABLE;
			bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
			bd.ByteWidth = static_cast<UINT>(verts.size() * sizeof(vertex));
			D3D11_SUBRESOURCE_DATA sd{};
			sd.pSysMem = verts.data();
			if (FAILED(d.device->CreateBuffer(&bd, &sd, &m.vb)))
				return false;

			bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
			bd.ByteWidth = static_cast<UINT>(idx.size() * sizeof(std::uint32_t));
			sd.pSysMem = idx.data();
			if (FAILED(d.device->CreateBuffer(&bd, &sd, &m.ib)))
			{
				m.vb->Release();
				m.vb = nullptr;
				return false;
			}

			m.index_count = static_cast<UINT>(idx.size());
			return true;
		}

		gpu_mesh* get_mesh(device_ctx& d, std::uint64_t asset_id,
			const meshparser::parsed_mesh* mesh)
		{
			auto it = d.meshes.find(asset_id);
			if (it != d.meshes.end())
				return it->second.index_count ? &it->second : nullptr;

			gpu_mesh built{};
			const bool ok = mesh
				? build_from_mesh(d, *mesh, built)
				: (build_box(d, built), built.ib != nullptr);
			if (!ok)
				return nullptr;

			auto& slot = d.meshes[asset_id];
			slot = built;
			return &slot;
		}

		struct saved_state
		{
			ID3D11RenderTargetView* rtv = nullptr;
			ID3D11DepthStencilView* dsv = nullptr;
			ID3D11BlendState* blend = nullptr;
			float blend_factor[4]{};
			UINT sample_mask = 0;
			ID3D11DepthStencilState* dss = nullptr;
			UINT stencil_ref = 0;
			ID3D11RasterizerState* raster = nullptr;
			UINT viewport_count = 0;
			D3D11_VIEWPORT viewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
			ID3D11InputLayout* layout = nullptr;
			D3D11_PRIMITIVE_TOPOLOGY topology{};
			ID3D11VertexShader* vs = nullptr;
			ID3D11PixelShader* ps = nullptr;
			ID3D11Buffer* frame_cb = nullptr;
			ID3D11Buffer* style_cb = nullptr;

			void capture(ID3D11DeviceContext* ctx)
			{
				ctx->OMGetRenderTargets(1, &rtv, &dsv);
				ctx->OMGetBlendState(&blend, blend_factor, &sample_mask);
				ctx->OMGetDepthStencilState(&dss, &stencil_ref);
				ctx->RSGetState(&raster);
				viewport_count = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
				ctx->RSGetViewports(&viewport_count, viewports);
				ctx->IAGetInputLayout(&layout);
				ctx->IAGetPrimitiveTopology(&topology);
				ctx->VSGetShader(&vs, nullptr, nullptr);
				ctx->PSGetShader(&ps, nullptr, nullptr);
				ctx->VSGetConstantBuffers(0, 1, &frame_cb);
				ctx->PSGetConstantBuffers(13, 1, &style_cb);
			}

			void restore(ID3D11DeviceContext* ctx)
			{
				ctx->OMSetRenderTargets(1, &rtv, dsv);
				ctx->OMSetBlendState(blend, blend_factor, sample_mask);
				ctx->OMSetDepthStencilState(dss, stencil_ref);
				ctx->RSSetState(raster);
				ctx->RSSetViewports(viewport_count, viewports);
				ctx->IASetInputLayout(layout);
				ctx->IASetPrimitiveTopology(topology);
				ctx->VSSetShader(vs, nullptr, 0);
				ctx->PSSetShader(ps, nullptr, 0);
				ctx->VSSetConstantBuffers(0, 1, &frame_cb);
				ctx->PSSetConstantBuffers(13, 1, &style_cb);

				if (rtv) rtv->Release();
				if (dsv) dsv->Release();
				if (blend) blend->Release();
				if (dss) dss->Release();
				if (raster) raster->Release();
				if (layout) layout->Release();
				if (vs) vs->Release();
				if (ps) ps->Release();
				if (frame_cb) frame_cb->Release();
				if (style_cb) style_cb->Release();
				*this = {};
			}
		};

		frame_cb g_frame_view{};

		void draw_part(device_ctx& d, gpu_mesh* mesh, rbx::primitive_t& prim)
		{
			if (!mesh || !mesh->index_count)
				return;

			const math::matrix3 rot = prim.get_rotation();
			const math::vector3 size = prim.get_size();
			const math::vector3 pos = prim.get_position();
			if (size.x < 1e-4f || size.y < 1e-4f || size.z < 1e-4f)
				return;

			frame_cb fc{};
			fc.r0[0] = rot.m[0][0] * size.x;
			fc.r0[1] = rot.m[0][1] * size.y;
			fc.r0[2] = rot.m[0][2] * size.z;
			fc.r1[0] = rot.m[1][0] * size.x;
			fc.r1[1] = rot.m[1][1] * size.y;
			fc.r1[2] = rot.m[1][2] * size.z;
			fc.r2[0] = rot.m[2][0] * size.x;
			fc.r2[1] = rot.m[2][1] * size.y;
			fc.r2[2] = rot.m[2][2] * size.z;
			fc.wpos[0] = pos.x;
			fc.wpos[1] = pos.y;
			fc.wpos[2] = pos.z;
			std::memcpy(fc.v0, g_frame_view.v0, sizeof(fc.v0));
			std::memcpy(fc.v1, g_frame_view.v1, sizeof(fc.v1));
			std::memcpy(fc.v2, g_frame_view.v2, sizeof(fc.v2));
			std::memcpy(fc.v3, g_frame_view.v3, sizeof(fc.v3));
			std::memcpy(fc.viewport, g_frame_view.viewport, sizeof(fc.viewport));
			fc.inv_size[0] = 1.f / size.x;
			fc.inv_size[1] = 1.f / size.y;
			fc.inv_size[2] = 1.f / size.z;
			fc.inv_size[3] = 1.f;

			D3D11_MAPPED_SUBRESOURCE mapped{};
			if (SUCCEEDED(d.context->Map(d.frame_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
			{
				std::memcpy(mapped.pData, &fc, sizeof(fc));
				d.context->Unmap(d.frame_cb, 0);
			}

			const UINT stride = sizeof(vertex);
			const UINT offset = 0;
			d.context->IASetVertexBuffers(0, 1, &mesh->vb, &stride, &offset);
			d.context->IASetIndexBuffer(mesh->ib, DXGI_FORMAT_R32_UINT, 0);
			d.context->DrawIndexed(mesh->index_count, 0, 0);
		}

		bool is_visible_part(const std::string& name)
		{
			return name != "HumanoidRootPart" && name != "Humanoid" && !name.empty();
		}
	}

	void reset()
	{
		std::lock_guard<std::mutex> lock(g_devices_mtx);
		for (auto& kv : g_devices)
			release_device_ctx(kv.second);
		g_devices.clear();
	}

	void render_device(ID3D11Device* device, ID3D11DeviceContext* context,
		ID3D11RenderTargetView* rtv, std::uint32_t width, std::uint32_t height)
	{
		if (!device || !context || !rtv)
			return;
		if (!settings::visuals::chams || settings::visuals::chams_type != 3)
			return;

		std::lock_guard<std::mutex> render_lock(g_render_mtx);

		device_ctx* d = nullptr;
		{
			std::lock_guard<std::mutex> lock(g_devices_mtx);
			d = &g_devices[device];
		}

		if (!ensure_device(*d, device, context))
		{
			static long long last = 0;
			if (diag_due(last, 2000))
				diag("render: ensure_device failed dev=%p", device);
			return;
		}
		if (!ensure_depth(*d, width, height))
		{
			static long long last = 0;
			if (diag_due(last, 2000))
				diag("render: ensure_depth failed %ux%u", width, height);
			return;
		}

		const math::matrix4 view = game::visengine.get_viewmatrix();
		if (view.m[3][3] == 0.f && view.m[0][0] == 0.f)
		{
			static long long last = 0;
			if (diag_due(last, 2000))
				diag("render: no view matrix");
			return;
		}

		auto snap = cache::get_snapshot();
		if (!snap || snap->players.empty())
		{
			static long long last = 0;
			if (diag_due(last, 2000))
				diag("render: snapshot empty");
			return;
		}

		style_cb style{};
		style.color[0] = settings::visuals::chams_fill_color[0];
		style.color[1] = settings::visuals::chams_fill_color[1];
		style.color[2] = settings::visuals::chams_fill_color[2];
		style.color[3] = settings::visuals::chams_fill_color[3];
		style.glow[0] = settings::visuals::native_glow_color[0];
		style.glow[1] = settings::visuals::native_glow_color[1];
		style.glow[2] = settings::visuals::native_glow_color[2];
		style.glow[3] = settings::visuals::native_glow
			? settings::visuals::native_glow_strength : 0.f;
		style.time = std::chrono::duration<float>(
			std::chrono::steady_clock::now().time_since_epoch()).count();
		style.mode = settings::visuals::native_mode;
		if (style.mode < 0) style.mode = 0;
		if (style.mode > 8) style.mode = 8;
		style.opacity = settings::visuals::native_alpha;
		if (style.opacity < 0.f) style.opacity = 0.f;
		if (style.opacity > 1.f) style.opacity = 1.f;

		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (SUCCEEDED(context->Map(d->style_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		{
			std::memcpy(mapped.pData, &style, sizeof(style));
			context->Unmap(d->style_cb, 0);
		}

		for (int i = 0; i < 4; ++i)
		{
			g_frame_view.v0[i] = view.m[0][i];
			g_frame_view.v1[i] = view.m[1][i];
			g_frame_view.v2[i] = view.m[2][i];
			g_frame_view.v3[i] = view.m[3][i];
		}

		const math::vector2 game_dims = game::visengine.get_dimensions();
		g_frame_view.viewport[0] = game_dims.x > 1.f ? width / game_dims.x : 1.f;
		g_frame_view.viewport[1] = game_dims.y > 1.f ? height / game_dims.y : 1.f;
		g_frame_view.viewport[2] = 0.f;
		g_frame_view.viewport[3] = 0.f;

		saved_state saved;
		saved.capture(context);

		D3D11_VIEWPORT vp{};
		vp.Width = static_cast<float>(width);
		vp.Height = static_cast<float>(height);
		vp.MaxDepth = 1.f;

		context->OMSetRenderTargets(1, &rtv, d->depth_view);
		context->ClearDepthStencilView(d->depth_view, D3D11_CLEAR_DEPTH, 1.f, 0);
		context->RSSetViewports(1, &vp);
		context->IASetInputLayout(d->layout);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(d->vs, nullptr, 0);
		context->PSSetShader(d->ps, nullptr, 0);
		context->VSSetConstantBuffers(0, 1, &d->frame_cb);
		context->PSSetConstantBuffers(13, 1, &d->style_cb);
		context->RSSetState(d->raster);

		const float blend_factor[4]{ 0.f, 0.f, 0.f, 0.f };
		context->OMSetBlendState(d->blend, blend_factor, 0xffffffff);
		context->OMSetDepthStencilState(
			settings::visuals::native_xray ? d->depth_off : d->depth_on, 0);

		int parts_drawn = 0;

		auto draw_entity = [&](const cache::entity_t& entity)
		{
			if (!entity.instance.address || entity.parts.empty())
				return;

			static std::unordered_map<std::uint64_t, std::chrono::steady_clock::time_point> mesh_tick;
			const auto now_tp = std::chrono::steady_clock::now();
			auto tick_it = mesh_tick.find(entity.instance.address);
			if (tick_it == mesh_tick.end() ||
				now_tp - tick_it->second > std::chrono::seconds(5))
			{
				mesh_tick[entity.instance.address] = now_tp;

				std::unordered_map<std::string, std::uint64_t> part_addresses;
				for (const auto& pair : entity.parts)
				{
					if (pair.second.address && is_visible_part(pair.first))
						part_addresses[pair.first] = pair.second.address;
				}

				meshparser::get_or_create_character_cache(entity.instance.address);
				meshparser::update_character_meshes(entity.instance.address, part_addresses);
			}

			for (const auto& pair : entity.parts)
			{
				if (!is_visible_part(pair.first))
					continue;

				const rbx::part_t& part = pair.second;
				if (!part.address)
					continue;

				rbx::primitive_t prim = part.get_primitive();
				if (!prim.address)
					continue;

				const math::vector3 size = prim.get_size();
				if (size.x <= 0.f || size.y <= 0.f || size.z <= 0.f)
					continue;

				auto mesh = meshparser::get_cached_mesh(entity.instance.address, pair.first);
				std::uint64_t asset_key = 0;
				if (mesh)
				{
					asset_key = meshparser::get_mesh_asset_id_from_part(part.address);
					if (!asset_key)
						asset_key = reinterpret_cast<std::uint64_t>(mesh.get());
				}

				gpu_mesh* gpu = get_mesh(*d, asset_key, mesh.get());
				if (!gpu)
					continue;

				draw_part(*d, gpu, prim);
				++parts_drawn;
			}
		};

		for (const auto& entity : snap->players)
		{
			if (entity.health <= 0.f && entity.max_health > 0.f)
				continue;
			draw_entity(entity);
		}

		if (settings::visuals::native_npcs)
		{
			for (const auto& entity : snap->npcs)
			{
				if (entity.health <= 0.f && entity.max_health > 0.f)
					continue;
				draw_entity(entity);
			}
		}

		static long long last_draw = 0;
		if (diag_due(last_draw, 2000))
			diag("render: ok dev=%p size=%ux%u players=%zu parts=%d",
				device, width, height, snap->players.size(), parts_drawn);

		saved.restore(context);
	}
}
