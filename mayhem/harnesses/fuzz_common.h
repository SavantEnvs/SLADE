// Shared one-time setup for the SLADE harnesses: the subset of app::init (src/Application/App.cpp)
// that the parsers need, with no window, splash or resource archive: registration of SLADE's builtin
// format tables (read-only afterwards) and a private temp directory (app::Dir::Temp, which
// ZipArchiveHandler::open(MemChunk) writes the zip to and deletes again before it returns).
// State an input can change is reset after every input by reset(): SLADE's global message log
// (log::log, appended to by every log::info/warning/error) and the global error string.
#pragma once
#include "Main.h"
#include "General/Log.h"
#include "Archive/EntryType/EntryDataFormat.h"
#include "Archive/EntryType/EntryType.h"
#include "Graphics/SImage/SIFormat.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

namespace slade::log
{
extern vector<Message> log; // src/General/Log.cpp
}
namespace slade::app
{
extern string dir_temp;      // src/Application/App.cpp
extern string dir_separator; // src/Application/App.cpp
} // namespace slade::app

namespace fuzz_common
{
inline void init()
{
	static bool done = false;
	if (done)
		return;
	done = true;
	slade::EntryDataFormat::initBuiltinFormats();
	slade::EntryType::initTypes();
	slade::SIFormat::initFormats();

	// app::init sets dir_temp to the user's temp dir; use a fresh one under $TMPDIR instead.
	const char* tmp = std::getenv("TMPDIR");
	std::string tmpl = std::string(tmp && *tmp ? tmp : "/tmp") + "/slade-fuzz-XXXXXX";
	if (mkdtemp(tmpl.data()))
		slade::app::dir_temp = tmpl;
	slade::app::dir_separator = "/";
}

// Called after every input: nothing logged or set by one input survives into the next.
inline void reset()
{
	slade::log::log.clear();
	slade::global::error.clear();
}

// SLADE's static destructors are not safe to run at process exit: the global gl::Shader objects
// (e.g. OpenGL/LineBuffer.cpp:59) are destroyed after the vector they unregister from
// (OpenGL/Shader.cpp:231), a heap-use-after-free on every normal exit of any program linking them,
// independent of input. libFuzzer and the standalone driver only exit() after all inputs ran
// cleanly (crashes, timeouts and sanitizer reports use _exit), so skipping the destructors there
// changes nothing but that teardown. Registered after static init, this handler runs first.
inline void skip_static_destructors()
{
	std::atexit([] {
		std::fflush(nullptr);
		_exit(0);
	});
}

} // namespace fuzz_common
