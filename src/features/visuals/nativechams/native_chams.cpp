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
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "d3dcompiler.lib")

namespace native_chams
{
	namespace
	{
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
};

cbuffer Cham : register(b13)
{
    float4 color;
    float4 glow;
    float time;
    int mode;
    float depth_scale;
    float depth_bias;
};

struct VSIn
{
    float3 pos : POSITION;
};

struct VSOut
{
    float4 pos : SV_POSITION;
};

VSOut vs_main(VSIn i)
{
    float3 lp = i.pos;
    float3 wp = float3(dot(r0.xyz, lp), dot(r1.xyz, lp), dot(r2.xyz, lp)) + wpos.xyz;
    float4 w = float4(wp, 1.0);
    VSOut o;
    o.pos = float4(dot(v0, w), dot(v1, w), dot(v2, w), dot(v3, w));
    o.pos.x *= viewport.x;
    o.pos.y *= viewport.y;
    return o;
}

struct Out
{
    float4 c : SV_TARGET;
    float z : SV_DEPTH;
};

float3 screen_normal(float4 pos)
{
    float2 g = float2(ddx(pos.w), ddy(pos.w)) / max(abs(pos.w), 1e-6) * 480.0;
    return normalize(float3(g, 1.0));
}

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

float3 lit(float3 fill, float3 N, float amb, float k)
{
    return fill * (amb + saturate(dot(N, normalize(float3(0.45, -0.70, 0.55)))) * k);
}

float3 spec(float3 fill, float3 N, float amb, float k, float p)
{
    float3 L = normalize(float3(0.50, -0.80, 0.35));
    float3 H = normalize(L + float3(0.0, 0.0, 1.0));
    return fill * (amb + saturate(dot(N, L)) * k) + pow(saturate(dot(N, H)), p);
}

void add_glow(inout float3 c, inout float a, float mask)
{
    float w = saturate(mask) * glow.a;
    float t = w / (1.0 + w);
    c = lerp(c, glow.rgb, t);
    c += glow.rgb * t * t * 0.75;
    a = saturate(a + t * (1.0 - a) * 0.9);
}

Out ps_main(float4 pos : SV_POSITION)
{
    float3 fill = color.rgb;
    float a = color.a;
    float3 N = screen_normal(pos);
    float rim = saturate(1.0 - saturate(N.z));
    float rp = pow(abs(rim), 2.4);
    float edge = saturate(length(fwidth(N)) * 2.2);
    float3 N5 = normalize(round(N * 5.0) / 5.0);
    float fe5 = saturate(length(fwidth(N5)) * 3.2);
    float2 uv = pos.xy;
    float3 c = fill;
    float gmask = rp * 0.55 + edge * 0.75;

    switch (mode)
    {
    case 0:
        gmask = rp * 0.55 + edge * 0.8;
        break;
    case 1:
        c = lit(fill, N, 0.32, 0.68);
        gmask = pow(abs(rim), 2.0) * 0.7 + edge * 0.55;
        break;
    case 2:
        c = fill * (0.38 + saturate(N.y) * 0.35);
        gmask = edge * 0.7;
        break;
    case 3:
        c = fill * (0.18 + pow(abs(rim), 1.2) * 0.55);
        a *= saturate(0.10 + pow(abs(rim), 1.2) * 0.9);
        gmask = pow(abs(rim), 1.2) * 0.85 + edge * 0.55;
        break;
    case 4:
        c = spec(fill, N, 0.16, 0.45, 64.0);
        a *= saturate(0.18 + rim * 0.7);
        gmask = pow(abs(rim), 1.5) * 0.9 + edge * 0.6;
        break;
    case 5:
        c = fill * (0.22 + saturate(N.y * 0.4 + 0.2));
        a *= saturate(0.30 + rim * 0.55);
        gmask = pow(abs(rim), 1.35) * 0.8 + fe5 * 0.75;
        break;
    case 6:
        c = hue_rot(fill, rim * 4.0 + edge * 2.0);
        a *= saturate(0.20 + rim * 0.65);
        gmask = pow(abs(rim), 1.4) * 0.8;
        break;
    case 7:
    {
        float n = fbm2(uv * 0.010 + float2(0.0, -time * 0.40));
        n = fbm2(uv * 0.016 + n * 1.4 + time * 0.12);
        float flame = smoothstep(0.30, 0.75, n);
        c = fill * (0.14 + flame * 0.22);
        gmask = flame * 0.9 + rp * 0.35;
    }
        break;
    default:
        c = fill * (0.12 + pow(abs(rim), 0.8) * 0.2);
        gmask = pow(abs(rim), 0.9) * 0.95 + edge * 0.4;
        break;
    }

    add_glow(c, a, gmask);
    Out o;
    o.c = float4(saturate(c), saturate(a));
    o.z = saturate(pos.z * depth_scale + depth_bias);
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
		};

		struct style_cb
		{
			float color[4];
			float glow[4];
			float time;
			int mode;
			float depth_scale;
			float depth_bias;
		};
		static_assert(sizeof(style_cb) == 48, "style cbuffer must match HLSL layout");

		struct vertex
		{
			float x, y, z;
		};

		struct gpu_mesh
		{
			ID3D11Buffer* vb = nullptr;
			ID3D11Buffer* ib = nullptr;
			UINT index_count = 0;
		};

		struct state_t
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
		};

		state_t g{};
		std::unordered_map<std::uint64_t, gpu_mesh> g_meshes;
		std::mutex g_mesh_mtx;
		frame_cb g_frame_view{};

		void release_mesh(gpu_mesh& m)
		{
			if (m.vb) m.vb->Release();
			if (m.ib) m.ib->Release();
			m = {};
		}

		void release_device_state()
		{
			{
				std::lock_guard<std::mutex> lock(g_mesh_mtx);
				for (auto& kv : g_meshes)
					release_mesh(kv.second);
				g_meshes.clear();
			}

			if (g.vs) g.vs->Release();
			if (g.ps) g.ps->Release();
			if (g.layout) g.layout->Release();
			if (g.frame_cb) g.frame_cb->Release();
			if (g.style_cb) g.style_cb->Release();
			if (g.blend) g.blend->Release();
			if (g.raster) g.raster->Release();
			if (g.depth_on) g.depth_on->Release();
			if (g.depth_off) g.depth_off->Release();
			if (g.depth_view) g.depth_view->Release();
			if (g.depth_tex) g.depth_tex->Release();
			g = {};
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

		bool ensure_device(ID3D11Device* device, ID3D11DeviceContext* context)
		{
			if (g.device == device && g.ready)
				return true;

			if (g.device)
				release_device_state();

			g.device = device;
			g.context = context;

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
				vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(), nullptr, &g.vs))
				&& SUCCEEDED(device->CreatePixelShader(
					ps_blob->GetBufferPointer(), ps_blob->GetBufferSize(), nullptr, &g.ps));

			if (ok)
			{
				const D3D11_INPUT_ELEMENT_DESC desc[] = {
					{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0,
						D3D11_INPUT_PER_VERTEX_DATA, 0 },
				};
				ok = SUCCEEDED(device->CreateInputLayout(
					desc, 1, vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(),
					&g.layout));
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
			ok = SUCCEEDED(device->CreateBuffer(&cb, nullptr, &g.frame_cb));
			cb.ByteWidth = sizeof(style_cb);
			ok = ok && SUCCEEDED(device->CreateBuffer(&cb, nullptr, &g.style_cb));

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
				ok = SUCCEEDED(device->CreateBlendState(&bd, &g.blend));
			}

			if (ok)
			{
				D3D11_RASTERIZER_DESC rd{};
				rd.FillMode = D3D11_FILL_SOLID;
				rd.CullMode = D3D11_CULL_NONE;
				rd.DepthClipEnable = TRUE;
				ok = SUCCEEDED(device->CreateRasterizerState(&rd, &g.raster));
			}

			if (ok)
			{
				D3D11_DEPTH_STENCIL_DESC dd{};
				dd.DepthEnable = TRUE;
				dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
				dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
				ok = SUCCEEDED(device->CreateDepthStencilState(&dd, &g.depth_on));

				dd.DepthEnable = FALSE;
				dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
				ok = ok && SUCCEEDED(device->CreateDepthStencilState(&dd, &g.depth_off));
			}

			g.ready = ok;
			return ok;
		}

		bool ensure_depth(std::uint32_t width, std::uint32_t height)
		{
			if (!width || !height)
				return false;
			if (g.depth_view && g.depth_w == width && g.depth_h == height)
				return true;

			if (g.depth_view) g.depth_view->Release();
			if (g.depth_tex) g.depth_tex->Release();
			g.depth_view = nullptr;
			g.depth_tex = nullptr;

			D3D11_TEXTURE2D_DESC td{};
			td.Width = width;
			td.Height = height;
			td.MipLevels = 1;
			td.ArraySize = 1;
			td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
			td.SampleDesc.Count = 1;
			td.Usage = D3D11_USAGE_DEFAULT;
			td.BindFlags = D3D11_BIND_DEPTH_STENCIL;

			if (FAILED(g.device->CreateTexture2D(&td, nullptr, &g.depth_tex)))
				return false;
			if (FAILED(g.device->CreateDepthStencilView(g.depth_tex, nullptr, &g.depth_view)))
				return false;

			g.depth_w = width;
			g.depth_h = height;
			return true;
		}

		void build_box(gpu_mesh& m)
		{
			const vertex verts[8] = {
				{ -0.5f, -0.5f, -0.5f }, { 0.5f, -0.5f, -0.5f },
				{ -0.5f,  0.5f, -0.5f }, { 0.5f,  0.5f, -0.5f },
				{ -0.5f, -0.5f,  0.5f }, { 0.5f, -0.5f,  0.5f },
				{ -0.5f,  0.5f,  0.5f }, { 0.5f,  0.5f,  0.5f },
			};
			const std::uint32_t idx[36] = {
				0, 1, 2, 2, 1, 3,
				4, 6, 5, 5, 6, 7,
				0, 4, 1, 1, 4, 5,
				2, 3, 6, 6, 3, 7,
				0, 2, 4, 4, 2, 6,
				1, 5, 3, 3, 5, 7,
			};

			D3D11_BUFFER_DESC bd{};
			bd.Usage = D3D11_USAGE_IMMUTABLE;
			bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
			bd.ByteWidth = sizeof(verts);
			D3D11_SUBRESOURCE_DATA sd{};
			sd.pSysMem = verts;
			if (FAILED(g.device->CreateBuffer(&bd, &sd, &m.vb)))
				return;

			bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
			bd.ByteWidth = sizeof(idx);
			sd.pSysMem = idx;
			if (FAILED(g.device->CreateBuffer(&bd, &sd, &m.ib)))
			{
				m.vb->Release();
				m.vb = nullptr;
				return;
			}
			m.index_count = 36;
		}

		bool build_from_mesh(const meshparser::parsed_mesh& mesh, gpu_mesh& m)
		{
			constexpr std::size_t k_max_faces = 24000;
			if (mesh.vertices.empty() || mesh.faces.empty())
				return false;

			std::vector<vertex> verts;
			verts.reserve(mesh.vertices.size());
			for (const auto& v : mesh.vertices)
				verts.push_back({ v.position.x, v.position.y, v.position.z });

			const std::size_t face_count = mesh.faces.size() < k_max_faces
				? mesh.faces.size() : k_max_faces;

			std::vector<std::uint32_t> idx;
			idx.reserve(face_count * 3);
			for (std::size_t i = 0; i < face_count; ++i)
			{
				const auto& f = mesh.faces[i];
				if (f.a >= verts.size() || f.b >= verts.size() || f.c >= verts.size())
					continue;
				idx.push_back(f.a);
				idx.push_back(f.b);
				idx.push_back(f.c);
			}

			if (idx.empty())
				return false;

			D3D11_BUFFER_DESC bd{};
			bd.Usage = D3D11_USAGE_IMMUTABLE;
			bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
			bd.ByteWidth = static_cast<UINT>(verts.size() * sizeof(vertex));
			D3D11_SUBRESOURCE_DATA sd{};
			sd.pSysMem = verts.data();
			if (FAILED(g.device->CreateBuffer(&bd, &sd, &m.vb)))
				return false;

			bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
			bd.ByteWidth = static_cast<UINT>(idx.size() * sizeof(std::uint32_t));
			sd.pSysMem = idx.data();
			if (FAILED(g.device->CreateBuffer(&bd, &sd, &m.ib)))
			{
				m.vb->Release();
				m.vb = nullptr;
				return false;
			}

			m.index_count = static_cast<UINT>(idx.size());
			return true;
		}

		gpu_mesh* get_mesh(std::uint64_t asset_id,
			const meshparser::parsed_mesh* mesh)
		{
			std::lock_guard<std::mutex> lock(g_mesh_mtx);
			auto it = g_meshes.find(asset_id);
			if (it != g_meshes.end())
				return it->second.index_count ? &it->second : nullptr;

			gpu_mesh built{};
			const bool ok = mesh ? build_from_mesh(*mesh, built) : (build_box(built), built.ib != nullptr);
			if (!ok)
				return nullptr;

			auto& slot = g_meshes[asset_id];
			slot = built;
			return &slot;
		}

		void draw_part(gpu_mesh* mesh, rbx::primitive_t& prim)
		{
			if (!mesh || !mesh->index_count)
				return;

			const math::matrix3 rot = prim.get_rotation();
			const math::vector3 size = prim.get_size();
			const math::vector3 pos = prim.get_position();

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

			D3D11_MAPPED_SUBRESOURCE mapped{};
			if (SUCCEEDED(g.context->Map(g.frame_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
			{
				std::memcpy(mapped.pData, &fc, sizeof(fc));
				g.context->Unmap(g.frame_cb, 0);
			}

			const UINT stride = sizeof(vertex);
			const UINT offset = 0;
			g.context->IASetVertexBuffers(0, 1, &mesh->vb, &stride, &offset);
			g.context->IASetIndexBuffer(mesh->ib, DXGI_FORMAT_R32_UINT, 0);
			g.context->DrawIndexed(mesh->index_count, 0, 0);
		}

		bool is_visible_part(const std::string& name)
		{
			return name != "HumanoidRootPart" && name != "Humanoid" && !name.empty();
		}
	}

	void reset()
	{
		release_device_state();
	}

	void render(ID3D11Device* device, ID3D11DeviceContext* context,
		ID3D11RenderTargetView* rtv, std::uint32_t width, std::uint32_t height)
	{
		if (!device || !context || !rtv)
			return;
		if (!settings::visuals::chams || settings::visuals::chams_type != 3)
			return;

		if (!ensure_device(device, context))
			return;
		if (!ensure_depth(width, height))
			return;

		const math::matrix4 view = game::visengine.get_viewmatrix();
		if (view.m[3][3] == 0.f && view.m[0][0] == 0.f)
			return;

		auto snap = cache::get_snapshot();
		if (!snap || snap->players.empty())
			return;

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
		style.depth_scale = 1.f;
		style.depth_bias = 0.f;

		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (SUCCEEDED(context->Map(g.style_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		{
			std::memcpy(mapped.pData, &style, sizeof(style));
			context->Unmap(g.style_cb, 0);
		}

		// view rows into frame constants (row-vector convention, clip = view * world)
		for (int i = 0; i < 4; ++i)
		{
			g_frame_view.v0[i] = view.m[0][i];
			g_frame_view.v1[i] = view.m[1][i];
			g_frame_view.v2[i] = view.m[2][i];
			g_frame_view.v3[i] = view.m[3][i];
		}

		// clip-space -> overlay backbuffer (game viewport may differ in size)
		const math::vector2 game_dims = game::visengine.get_dimensions();
		g_frame_view.viewport[0] = game_dims.x > 1.f ? width / game_dims.x : 1.f;
		g_frame_view.viewport[1] = game_dims.y > 1.f ? height / game_dims.y : 1.f;
		g_frame_view.viewport[2] = 0.f;
		g_frame_view.viewport[3] = 0.f;

		D3D11_VIEWPORT vp{};
		vp.Width = static_cast<float>(width);
		vp.Height = static_cast<float>(height);
		vp.MaxDepth = 1.f;

		context->OMSetRenderTargets(1, &rtv, g.depth_view);
		context->ClearDepthStencilView(g.depth_view, D3D11_CLEAR_DEPTH, 1.f, 0);
		context->RSSetViewports(1, &vp);
		context->IASetInputLayout(g.layout);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(g.vs, nullptr, 0);
		context->PSSetShader(g.ps, nullptr, 0);
		context->PSSetConstantBuffers(13, 1, &g.style_cb);
		context->VSSetConstantBuffers(0, 1, &g.frame_cb);
		context->RSSetState(g.raster);

		const float blend_factor[4]{ 0.f, 0.f, 0.f, 0.f };
		context->OMSetBlendState(g.blend, blend_factor, 0xffffffff);
		context->OMSetDepthStencilState(
			settings::visuals::native_xray ? g.depth_off : g.depth_on, 0);
		context->PSSetShaderResources(0, 0, nullptr);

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

				gpu_mesh* gpu = get_mesh(asset_key, mesh.get());
				if (!gpu)
					continue;

				draw_part(gpu, prim);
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

		context->OMSetRenderTargets(0, nullptr, nullptr);
		context->OMSetDepthStencilState(nullptr, 0);
		context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
	}
}
