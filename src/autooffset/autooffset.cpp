#include "autooffset.h"

#pragma comment(lib, "winhttp.lib")

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <vector>

#include <Offsets/Offsets.hpp>
#include <Offsets/FFlags.hpp>
#include <memory/memory.h>
#include <settings.h>
#include "json.hpp"

namespace fs = std::filesystem;
using nlohmann::json;

namespace autooffset
{
	namespace
	{
		constexpr wchar_t k_host[] = L"getvexor.fyi";

		std::string http_get(const wchar_t* host, const wchar_t* path)
		{
			HINTERNET h_session = WinHttpOpen(
				L"getvexor-offsets/1.0",
				WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
				WINHTTP_NO_PROXY_NAME,
				WINHTTP_NO_PROXY_BYPASS,
				0);
			if (!h_session)
				throw std::runtime_error("WinHttpOpen failed");

			HINTERNET h_connect = WinHttpConnect(h_session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
			if (!h_connect)
			{
				WinHttpCloseHandle(h_session);
				throw std::runtime_error("WinHttpConnect failed");
			}

			HINTERNET h_request = WinHttpOpenRequest(
				h_connect, L"GET", path,
				nullptr, WINHTTP_NO_REFERER,
				WINHTTP_DEFAULT_ACCEPT_TYPES,
				WINHTTP_FLAG_SECURE);
			if (!h_request)
			{
				WinHttpCloseHandle(h_connect);
				WinHttpCloseHandle(h_session);
				throw std::runtime_error("WinHttpOpenRequest failed");
			}

			const BOOL ok = WinHttpSendRequest(
				h_request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
				WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
			if (!ok || !WinHttpReceiveResponse(h_request, nullptr))
			{
				WinHttpCloseHandle(h_request);
				WinHttpCloseHandle(h_connect);
				WinHttpCloseHandle(h_session);
				throw std::runtime_error("request failed");
			}

			DWORD status = 0;
			DWORD status_size = sizeof(status);
			WinHttpQueryHeaders(
				h_request,
				WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
				WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size, WINHTTP_NO_HEADER_INDEX);

			if (status != 200)
			{
				WinHttpCloseHandle(h_request);
				WinHttpCloseHandle(h_connect);
				WinHttpCloseHandle(h_session);
				throw std::runtime_error("HTTP " + std::to_string(status));
			}

			std::string body;
			DWORD available = 0;
			while (WinHttpQueryDataAvailable(h_request, &available) && available > 0)
			{
				std::vector<char> buf(available);
				DWORD read = 0;
				if (!WinHttpReadData(h_request, buf.data(), available, &read))
					break;
				body.append(buf.data(), static_cast<std::size_t>(read));
			}

			WinHttpCloseHandle(h_request);
			WinHttpCloseHandle(h_connect);
			WinHttpCloseHandle(h_session);
			return body;
		}

		fs::path cache_dir()
		{
			wchar_t buf[MAX_PATH * 4] = { 0 };
			if (GetModuleFileNameW(nullptr, buf, MAX_PATH * 4) == 0)
				return fs::current_path();
			fs::path p(buf);
			return p.parent_path();
		}

		std::string hex_string(uintptr_t v)
		{
			char buf[32];
			std::snprintf(buf, sizeof(buf), "%llX", static_cast<unsigned long long>(v));
			return buf;
		}

		std::string trim(std::string s)
		{
			s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char ch) {
				return !std::isspace(ch);
			}));
			s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch) {
				return !std::isspace(ch);
			}).base(), s.end());
			return s;
		}

		std::string read_file(const fs::path& p)
		{
			std::ifstream f(p, std::ios::binary);
			if (!f)
				return {};
			std::ostringstream ss;
			ss << f.rdbuf();
			return ss.str();
		}

		bool write_file_atomic(const fs::path& p, const std::string& body)
		{
			fs::path tmp = p;
			tmp += L".tmp";
			{
				std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
				f << body;
			}

			std::error_code ec;
			if (!fs::exists(tmp) || fs::file_size(tmp, ec) != body.size())
			{

				fs::remove(tmp, ec);
				return false;
			}

			if (MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
				return true;

			fs::remove(tmp, ec);
			return false;
		}

		bool declared_version(const std::string& body, std::string& out_version)
		{
			try
			{
				const json root = json::parse(body);
				if (!root.is_object())
					return false;
				const auto it = root.find("Roblox Version");
				if (it == root.end() || !it->is_string())
					return false;
				out_version = it->get<std::string>();
				return true;
			}
			catch (const std::exception&)
			{
				return false;
			}
		}

		std::string detect_running_client_version()
		{
			const std::uint32_t pid = memory->get_process_id();
			if (!pid)
				return {};

			HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
			if (!h)
				return {};

			wchar_t path[MAX_PATH * 4] = { 0 };
			DWORD path_size = MAX_PATH * 4;
			const bool ok = QueryFullProcessImageNameW(h, 0, path, &path_size);
			CloseHandle(h);
			if (!ok)
				return {};

			const std::wstring view(path, path_size);
			const std::wstring marker = L"version-";
			std::size_t at = view.rfind(marker);
			if (at == std::wstring::npos)
				return {};

			at += marker.size();
			const std::size_t end = view.find_first_of(L"\\/", at);
			const std::size_t len = (end == std::wstring::npos ? view.size() : end) - at;
			if (len < 8)
				return {};

			std::string token;
			token.reserve(len);
			for (std::size_t i = at; i < at + len; i++)
				token.push_back(static_cast<char>(view[i]));
			return "version-" + token;
		}

		struct binding
		{
			const char* cls;
			const char* field;
			uintptr_t* dst;
		};

		const binding k_offset_bindings[] = {
			{ "BasePart", "Color3", &Offsets::BasePart::Color3 },
			{ "BasePart", "Primitive", &Offsets::BasePart::Primitive },
			{ "BasePart", "Transparency", &Offsets::BasePart::Transparency },
			{ "Camera", "CameraSubject", &Offsets::Camera::CameraSubject },
			{ "Camera", "FieldOfView", &Offsets::Camera::FieldOfView },
			{ "Camera", "Position", &Offsets::Camera::Position },
			{ "Camera", "Rotation", &Offsets::Camera::Rotation },
			{ "Camera", "Viewport", &Offsets::Camera::Viewport },
			{ "DataModel", "GameId", &Offsets::DataModel::GameId },
			{ "DataModel", "PlaceId", &Offsets::DataModel::PlaceId },
			{ "DataModel", "ServerIP", &Offsets::DataModel::ServerIP },
			{ "DataModel", "Workspace", &Offsets::DataModel::Workspace },
			{ "FakeDataModel", "Pointer", &Offsets::FakeDataModel::Pointer },
			{ "FakeDataModel", "RealDataModel", &Offsets::FakeDataModel::RealDataModel },
			{ "GuiObject", "Size", &Offsets::GuiObject::Size },
			{ "GuiObject", "Text", &Offsets::GuiObject::Text },
			{ "GuiObject", "Visible", &Offsets::GuiObject::Visible },
			{ "Humanoid", "Health", &Offsets::Humanoid::Health },
			{ "Humanoid", "HipHeight", &Offsets::Humanoid::HipHeight },
			{ "Humanoid", "HumanoidState", &Offsets::Humanoid::HumanoidState },
			{ "Humanoid", "HumanoidStateID", &Offsets::Humanoid::HumanoidStateID },
			{ "Humanoid", "JumpPower", &Offsets::Humanoid::JumpPower },
			{ "Humanoid", "MaxHealth", &Offsets::Humanoid::MaxHealth },
			{ "Humanoid", "RigType", &Offsets::Humanoid::RigType },
			{ "Humanoid", "TargetPoint", &Offsets::Humanoid::TargetPoint },
			{ "Humanoid", "UseJumpPower", &Offsets::Humanoid::UseJumpPower },
			{ "Humanoid", "Walkspeed", &Offsets::Humanoid::Walkspeed },
			{ "Humanoid", "WalkspeedCheck", &Offsets::Humanoid::WalkspeedCheck },
			{ "Instance", "ChildrenEnd", &Offsets::Instance::ChildrenEnd },
			{ "Instance", "ChildrenStart", &Offsets::Instance::ChildrenStart },
			{ "Instance", "ClassDescriptor", &Offsets::Instance::ClassDescriptor },
			{ "Instance", "ClassName", &Offsets::Instance::ClassName },
			{ "Instance", "Name", &Offsets::Instance::Name },
			{ "Instance", "NameContainer", &Offsets::Instance::NameContainer },
			{ "Instance", "Parent", &Offsets::Instance::Parent },
			{ "Lighting", "ClockTime", &Offsets::Lighting::ClockTime },
			{ "Lighting", "EnvironmentDiffuseScale", &Offsets::Lighting::EnvironmentDiffuseScale },
			{ "Lighting", "ExposureCompensation", &Offsets::Lighting::ExposureCompensation },
			{ "Lighting", "FogColor", &Offsets::Lighting::FogColor },
			{ "Lighting", "FogEnd", &Offsets::Lighting::FogEnd },
			{ "Lighting", "FogStart", &Offsets::Lighting::FogStart },
			{ "Lighting", "GeographicLatitude", &Offsets::Lighting::GeographicLatitude },
			{ "Lighting", "GlobalShadows", &Offsets::Lighting::GlobalShadows },
			{ "Lighting", "GradientBottom", &Offsets::Lighting::GradientBottom },
			{ "Lighting", "GradientTop", &Offsets::Lighting::GradientTop },
			{ "Lighting", "LightColor", &Offsets::Lighting::LightColor },
			{ "Lighting", "LightDirection", &Offsets::Lighting::LightDirection },
			{ "Lighting", "MoonPosition", &Offsets::Lighting::MoonPosition },
			{ "Lighting", "Source", &Offsets::Lighting::Source },
			{ "Lighting", "SunPosition", &Offsets::Lighting::SunPosition },
			{ "MeshPart", "MeshId", &Offsets::MeshPart::MeshId },
			{ "Misc", "Value", &Offsets::Misc::Value },
			{ "MouseService", "InputObject", &Offsets::MouseService::InputObject },
			{ "MouseService", "MousePosition", &Offsets::MouseService::MousePosition },
			{ "Player", "DisplayName", &Offsets::Player::DisplayName },
			{ "Player", "LocalPlayer", &Offsets::Player::LocalPlayer },
			{ "Player", "ModelInstance", &Offsets::Player::ModelInstance },
			{ "Player", "Team", &Offsets::Player::Team },
			{ "Player", "TeamColor", &Offsets::Player::TeamColor },
			{ "Player", "UserId", &Offsets::Player::UserId },
			{ "Primitive", "AssemblyAngularVelocity", &Offsets::Primitive::AssemblyAngularVelocity },
			{ "Primitive", "AssemblyLinearVelocity", &Offsets::Primitive::AssemblyLinearVelocity },
			{ "Primitive", "Flags", &Offsets::Primitive::Flags },
			{ "Primitive", "Material", &Offsets::Primitive::Material },
			{ "Primitive", "Position", &Offsets::Primitive::Position },
			{ "Primitive", "Rotation", &Offsets::Primitive::Rotation },
			{ "Primitive", "Size", &Offsets::Primitive::Size },
			{ "Raycast", "RaycastBoundDesc", &Offsets::Raycast::RaycastBoundDesc },
			{ "Raycast", "RaycastDescriptorRva", &Offsets::Raycast::RaycastDescriptorRva },
			{ "Raycast", "RaycastBoundFn", &Offsets::Raycast::RaycastBoundFn },
			{ "WorldRoot", "RaycastBoundFnRva", &Offsets::Raycast::RaycastBoundFnRva },
			{ "RenderView", "LightingValid", &Offsets::RenderView::LightingValid },
			{ "RenderView", "SkyValid", &Offsets::RenderView::SkyValid },
			{ "StatsItem", "Value", &Offsets::StatsItem::Value },
			{ "TaskScheduler", "MaxFPS", &Offsets::TaskScheduler::MaxFPS },
			{ "TaskScheduler", "Pointer", &Offsets::TaskScheduler::Pointer },
			{ "VisualEngine", "Dimensions", &Offsets::VisualEngine::Dimensions },
			{ "VisualEngine", "Pointer", &Offsets::VisualEngine::Pointer },
			{ "VisualEngine", "RenderView", &Offsets::VisualEngine::RenderView },
			{ "VisualEngine", "ViewMatrix", &Offsets::VisualEngine::ViewMatrix },
			{ "Workspace", "CurrentCamera", &Offsets::Workspace::CurrentCamera },
			{ "Workspace", "ReadOnlyGravity", &Offsets::Workspace::ReadOnlyGravity },
			{ "Workspace", "World", &Offsets::Workspace::World },
			{ "World", "Gravity", &Offsets::World::Gravity },
			{ "World", "worldStepsPerSec", &Offsets::World::worldStepsPerSec },
		};

		constexpr std::size_t k_offset_count = sizeof(k_offset_bindings) / sizeof(k_offset_bindings[0]);

		const binding k_ffind_bindings[] = {
			{ "FFlags", "DebugDisableTimeoutDisconnect", &FFlagOffsets::FFlags::DebugDisableTimeoutDisconnect },
			{ "FFlags", "DebugDisplayFPS", &FFlagOffsets::FFlags::DebugDisplayFPS },
			{ "FFlags", "NextGenReplicatorEnabledWrite4", &FFlagOffsets::FFlags::NextGenReplicatorEnabledWrite4 },
			{ "FFlags", "PartyPlayerInactivityTimeoutInSeconds", &FFlagOffsets::FFlags::PartyPlayerInactivityTimeoutInSeconds },
			{ "FFlags", "TargetTimeDelayFacctorTenths", &FFlagOffsets::FFlags::TargetTimeDelayFacctorTenths },
		};

		constexpr std::size_t k_ffind_count = sizeof(k_ffind_bindings) / sizeof(k_ffind_bindings[0]);

		std::string s_live_version = "unknown";
		std::string s_detail;
		bool s_loaded = false;

		bool apply_bindings(const json& root, const char* key, const binding* table, std::size_t n)
		{
			if (!root.contains(key) || !root[key].is_object())
				return false;

			const json& obj = root[key];
			std::size_t applied = 0;
			for (std::size_t i = 0; i < n; i++)
			{
				const std::string cls = table[i].cls;
				const std::string field = table[i].field;
				const auto it = obj.find(cls);
				if (it == obj.end() || !it->is_object())
					continue;
				const auto f = it->find(field);
				if (f == it->end() || !f->is_number_unsigned())
					continue;
				*(table[i].dst) = f->get<uint64_t>();
				applied++;
			}
if (applied == 0)
			return false;

			s_detail += "  " + std::string(key) + ": " + std::to_string(applied) + " offsets synced\n";
			return true;
		}

		bool flag_address_ok(std::uint64_t base, const char* name, uintptr_t offset, bool is_float, std::string& why)
		{
			const std::uint64_t addr = base + offset;

			const std::uint32_t pid = memory->get_process_id();
			bool mapping_checked = false;
			bool mapped_readable = false;
			if (pid)
			{
				HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
				if (h)
				{
					MEMORY_BASIC_INFORMATION mbi{};
					const SIZE_T r = VirtualQueryEx(h, reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi));
					if (r != 0)
					{
						mapping_checked = true;
						const bool in_image = mbi.AllocationBase == reinterpret_cast<void*>(base);
						mapped_readable =
							in_image &&
							mbi.State == MEM_COMMIT &&
							!(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) &&
							(mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
								PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
					}
					CloseHandle(h);
				}
			}

			if (mapping_checked && !mapped_readable)
			{
				why = std::string(name) + ": not mapped/readable inside the client image";
				return false;
			}

			if (!is_float)
			{
				const std::uint8_t v = memory->read<std::uint8_t>(addr);
				if (v != 0 && v != 1)
				{
					why = std::string(name) + ": value '" + std::to_string(v) + "' is not a plausible flag state";
					return false;
				}
			}
			else
			{
				memory->read<float>(addr);
			}
			return true;
		}
	};

		bool loaded()
	{
		return s_loaded;
	}

	const std::string& detail_text()
	{
		return s_detail;
	}

	void run()
	{
		s_detail.clear();

		const fs::path dir = cache_dir();
		const fs::path version_file = dir / L"offsets.version";
		const fs::path offset_file = dir / L"offsets.json";
		const fs::path fflag_file = dir / L"fflags.json";

		std::string offset_body;
		std::string fflag_body;

		try
		{
			const std::string live = trim(http_get(k_host, L"/roblox/version"));
			if (live.empty())
				throw std::runtime_error("empty version");

			const std::string cached = trim(read_file(version_file));

			bool changed = (live != cached) || !fs::exists(offset_file) || !fs::exists(fflag_file);
			if (!changed)
			{
				std::string cached_ofs, cached_ffl;
				changed =
					!declared_version(read_file(offset_file), cached_ofs) || cached_ofs != live ||
					!declared_version(read_file(fflag_file), cached_ffl) || cached_ffl != live;
			}

			if (changed)
			{
				offset_body = http_get(k_host, L"/offsets.json");
				fflag_body = http_get(k_host, L"/fflags.json");

				std::string ofs_decl, ffl_decl;
				const bool ofs_trusted = declared_version(offset_body, ofs_decl) && ofs_decl == live;
				const bool ffl_trusted = declared_version(fflag_body, ffl_decl) && ffl_decl == live;

				if (!ofs_trusted)
				{
					s_detail += "  offsets.json: won't use (declares '" + ofs_decl + "', live '" + live + "')\n";
					offset_body.clear();
				}
				if (!ffl_trusted)
				{
					s_detail += "  fflags.json: won't use (declares '" + ffl_decl + "', live '" + live + "')\n";
					fflag_body.clear();
				}

				const bool offsets_committed =
					ofs_trusted ? write_file_atomic(offset_file, offset_body) : false;
				const bool flags_committed =
					ffl_trusted ? write_file_atomic(fflag_file, fflag_body) : false;

				if (offsets_committed && flags_committed)
					write_file_atomic(version_file, live);
			}
			else
			{
				offset_body = read_file(offset_file);
				fflag_body = read_file(fflag_file);
			}

			s_live_version = live;
		}
		catch (const std::exception&)
		{

			offset_body = read_file(offset_file);
			fflag_body = read_file(fflag_file);
			const std::string cached = trim(read_file(version_file));
			if (!cached.empty())
				s_live_version = cached;
			s_detail += "  offline - using cached dumps\n";
		}

		settings::globals::running_client_version = detect_running_client_version();
		settings::globals::client_version_detected = !settings::globals::running_client_version.empty();
		settings::globals::live_client_version = s_live_version;

		try
		{
			bool applied = false;
			bool applied_flags = false;

			if (!offset_body.empty())
			{
				json root = json::parse(offset_body);
				applied = apply_bindings(root, "Offsets", k_offset_bindings, k_offset_count);
				if (applied)
					s_detail += "  raycast: desc=0x" + hex_string(Offsets::Raycast::RaycastBoundDesc) +
						" fn=0x" + hex_string(Offsets::Raycast::RaycastBoundFn) + "\n";
			}
			if (!fflag_body.empty())
			{
				json root = json::parse(fflag_body);
				std::string ffl_decl;
				const bool ffl_version_ok =
					declared_version(fflag_body, ffl_decl) && ffl_decl == s_live_version;

				if (!ffl_version_ok)
				{
					s_detail += "  fflags: not applied - dump version mismatch\n";
					applied_flags = false;
				}
				else
				{
					applied_flags = apply_bindings(root, "FFlagOffsets", k_ffind_bindings, k_ffind_count);
				}
			}

			s_loaded = applied || applied_flags;

			const bool version_match =
				settings::globals::client_version_detected &&
				settings::globals::running_client_version == settings::globals::live_client_version;

			bool flags_probe_ok = false;
			std::string probe_report;
			if (applied_flags)
			{
				const std::uint64_t base = memory->get_module_address();
				if (base == 0)
				{

					flags_probe_ok = (!settings::globals::client_version_detected || version_match);
				}
				else
				{
					static const struct flag_probe_t
					{
						const char* name;
						uintptr_t* offset;
						bool is_float;
					} k_probes[] = {
						{ "DebugDisableTimeoutDisconnect", &FFlagOffsets::FFlags::DebugDisableTimeoutDisconnect, false },
						{ "DebugDisplayFPS", &FFlagOffsets::FFlags::DebugDisplayFPS, false },
						{ "NextGenReplicatorEnabledWrite4", &FFlagOffsets::FFlags::NextGenReplicatorEnabledWrite4, false },
						{ "PartyPlayerInactivityTimeoutInSeconds", &FFlagOffsets::FFlags::PartyPlayerInactivityTimeoutInSeconds, true },
						{ "TargetTimeDelayFacctorTenths", &FFlagOffsets::FFlags::TargetTimeDelayFacctorTenths, true },
					};

					flags_probe_ok = true;
					probe_report = "";
					for (const auto& p : k_probes)
					{
						std::string why;
						if (!flag_address_ok(base, p.name, *p.offset, p.is_float, why))
						{
							flags_probe_ok = false;
							probe_report += "    " + why + "\n";
						}
					}

					if (flags_probe_ok)
						s_detail += "  fflags: 5/5 runtime probes passed in the client\n";
					else
						s_detail += "  fflags: runtime probe failed (stale for this client)\n" + probe_report;
				}
			}

			const bool flags_usable = applied_flags && flags_probe_ok;

			settings::globals::version_matched = version_match;
			settings::globals::fflags_usable = flags_usable;
			settings::globals::offset_validation_result =
				"client         : " +
				(settings::globals::client_version_detected ? settings::globals::running_client_version : "unknown") + "\n" +
				"offsets for    : " + s_live_version + "\n" +
				"version match  : " +
				(settings::globals::client_version_detected
					? (version_match
						? std::string("yes")
						: (flags_usable ? std::string("no - runtime probe verified") : std::string("no - offsets may be stale")))
					: std::string("unknown (client version not readable)")) + "\n" +
				"auto-offsets   : " + (s_loaded ? "synced" : "compiled defaults") + "\n" +
				"fflags         : " +
				(applied_flags
					? (flags_usable
						? "synced (probe verified)"
						: "applied but probe failed - disabled")
					: "not used (no matching dump)") + "\n" +
				s_detail;
		}
		catch (const std::exception& e)
		{
			s_loaded = false;
			settings::globals::version_matched = false;
			settings::globals::fflags_usable = false;
			settings::globals::offset_validation_result =
				"client         : " +
				(settings::globals::client_version_detected ? settings::globals::running_client_version : "unknown") + "\n" +
				"offsets for    : " + s_live_version + "\n" +
				"version match  : unknown (dump failed to parse)\n" +
				"auto-offsets   : parse failed (" + std::string(e.what()) + ")\n" +
				"fflags         : parse failed\n";
		}
	}
};
