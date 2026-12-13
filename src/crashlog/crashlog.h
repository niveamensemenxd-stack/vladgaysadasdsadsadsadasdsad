#pragma once

namespace crashlog
{
	void install();
	void breadcrumb(const char* fmt, ...);
	const char* last_log_path();
}
