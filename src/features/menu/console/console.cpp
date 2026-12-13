#include "console.h"
#include "../../../settings.h"
#include <features/config/config.h>
#include <features/movement/teleport/teleport.h>
#include <cache/cache.h>
#include <memory/memory.h>
#include <windows.h>
#include <thread>
#include <chrono>
#include <iostream>
#include <sstream>
#include <string>

namespace menu
{
	namespace console
	{
		static void print_usage()
		{
			printf("commands:\n");
			printf("  tp <x> <y> <z>        teleport to coordinates\n");
			printf("  tp player <name>      teleport to a player\n");
			printf("  help                  show this help\n");
		}

		static bool was_injected = false;
		static bool was_game_active = false;
		static bool was_fflags_ready = false;

		static void print_status_line()
		{
			const bool injected = memory->attached.load(std::memory_order_relaxed);
			const bool game_active = settings::globals::is_game_active;
			const bool fflags_ready = settings::globals::fflags_usable;

			if (injected && !was_injected)
				printf("[status] injected\n");
			if (injected && game_active && !was_game_active)
				printf("[status] in game\n");
			if (injected && fflags_ready && !was_fflags_ready)
				printf("[status] fflags applied\n");

			was_injected = injected;
			was_game_active = game_active;
			was_fflags_ready = fflags_ready;
		}

		static void handle_command(const std::string& line)
		{
			std::istringstream iss(line);
			std::string cmd;
			iss >> cmd;

			if (cmd == "help")
			{
				print_usage();
				return;
			}

			if (cmd == "tp")
			{
				std::string sub;
				iss >> sub;

				if (sub == "player")
				{
					std::string name;
					std::getline(iss, name);

					const size_t first = name.find_first_not_of(" \t");
					if (first != std::string::npos)
					{
						name = name.substr(first);
					}
					else
					{
						name.clear();
					}

					if (name.empty())
					{
						printf("usage: tp player <name>\n");
						return;
					}

					const auto snap = cache::get_snapshot();
					if (!snap)
					{
						printf("cache not ready yet\n");
						return;
					}

					for (const auto& entry : snap->players)
					{
						if (_stricmp(entry.name.c_str(), name.c_str()) == 0)
						{
							teleport::teleport_to_player(entry.instance.address);
							printf("teleporting to '%s' (0x%llx)\n", entry.name.c_str(), (unsigned long long)entry.instance.address);
							return;
						}
					}

					printf("player '%s' not found\n", name.c_str());
					return;
				}

				float x = 0.0f, y = 0.0f, z = 0.0f;
				if (iss >> x >> y >> z)
				{
					teleport::teleport_to_position(x, y, z);
					printf("teleporting to %.2f %.2f %.2f\n", x, y, z);
				}
				else
				{
					printf("usage: tp <x> <y> <z>\n");
				}
				return;
			}

			if (!cmd.empty())
			{
				printf("unknown command '%s' - type 'help'\n", cmd.c_str());
			}
		}

		static void command_loop()
		{
			std::string line;
			while (std::getline(std::cin, line))
			{
				handle_command(line);
			}
		}

		void run()
		{
			using namespace std::chrono_literals;

			HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
			if (input != INVALID_HANDLE_VALUE)
			{
				DWORD mode = 0;
				if (GetConsoleMode(input, &mode))
				{
					mode &= ~(ENABLE_QUICK_EDIT_MODE | ENABLE_INSERT_MODE);
					mode |= ENABLE_EXTENDED_FLAGS;
					SetConsoleMode(input, mode);
				}
			}

			std::thread(command_loop).detach();
			print_usage();

			static bool was_hidden = false;

			for (;;)
			{
				std::this_thread::sleep_for(50ms);
				print_status_line();

				bool should_hide = external_config::hide_console;

				HWND console_window = GetConsoleWindow();
				if (!console_window)
				{
					continue;
				}

				if (should_hide)
				{
					if (!was_hidden || IsWindowVisible(console_window))
					{
						ShowWindow(console_window, SW_HIDE);
						was_hidden = true;
					}
				}
				else
				{
					if (was_hidden || !IsWindowVisible(console_window))
					{
						ShowWindow(console_window, SW_SHOW);
						was_hidden = false;
					}
				}
			}
		}
	}
}
