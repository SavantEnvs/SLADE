// Text lumps: the Tokenizer (incl. //$ editor comments, Tokenizer::parseEditorComment), the
// SLADE config/script Parser (#include/#define/#ifdef, parse trees), and ZScript definitions
// parsing of a ZSCRIPT lump inside an in-memory WAD (as the map editor does for a resource archive).
#include "fuzz_common.h"
#include "Archive/Archive.h"
#include "Archive/ArchiveEntry.h"
#include "Archive/ArchiveFormat.h"
#include "Game/ZScript.h"
#include "Utility/Parser.h"
#include "Utility/Tokenizer.h"

using namespace slade;

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
	fuzz_common::init();
	fuzz_common::skip_static_destructors();
	return 0;
}

static int test_one_input(const uint8_t* data, size_t size)
{
	string_view text(reinterpret_cast<const char*>(data), size);

	Tokenizer tz(Tokenizer::CommentTypes::Default);
	tz.openString(text);
	size_t n = 0;
	while (!tz.atEnd() && n++ < 100000)
	{
		const auto& tok = tz.current().text;
		if (tok.size() > 3 && tok[0] == '/' && tok[1] == '/' && tok[2] == '$')
			Tokenizer::parseEditorComment(tok);
		tz.adv();
	}

	Parser parser;
	parser.parseText(text, "fuzz");

	auto archive = std::make_shared<Archive>(ArchiveFormat::Wad);
	auto entry   = std::make_shared<ArchiveEntry>("ZSCRIPT", static_cast<u32>(size), data);
	archive->addEntry(entry);
	zscript::Definitions defs;
	defs.parseZScript(entry.get());
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const int rc = test_one_input(data, size);
	fuzz_common::reset();
	return rc;
}
