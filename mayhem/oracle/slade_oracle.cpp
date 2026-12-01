// Functional oracle for mayhem/test.sh: drives the same SLADE entry points the fuzz targets use and
// prints what SLADE parsed, so test.sh can diff it against known answers.
//   slade_oracle archive <file>   detected archive format, then "<path> <size> <type>" per entry
//   slade_oracle maps <file>      maps found in a WAD and their preview vertex/line/thing counts
//   slade_oracle tokens <file>    one Tokenizer token per line
//   slade_oracle image <file>     detected SIFormat id and width x height
//   slade_oracle mus <file>       size of the MIDI produced by conversion::musToMidi
#include "fuzz_common.h"
#include "Archive/Archive.h"
#include "Archive/ArchiveEntry.h"
#include "Archive/ArchiveFormatHandler.h"
#include "Archive/ArchiveFormat.h"
#include "Archive/MapDesc.h"
#include "General/MapPreviewData.h"
#include "Graphics/SImage/SImage.h"
#include "MainEditor/Conversions.h"
#include "Utility/Tokenizer.h"
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace slade;

static int run(int argc, char** argv)
{
	if (argc != 3)
		return 2;
	fuzz_common::init();
	std::ifstream     f(argv[2], std::ios::binary);
	std::vector<char> buf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
	MemChunk          mc(reinterpret_cast<const u8*>(buf.data()), buf.size());
	string            mode = argv[1];

	if (mode == "archive" || mode == "maps")
	{
		auto fmt = archive::detectArchiveFormat(mc);
		auto a   = std::make_shared<Archive>(fmt);
		if (!a->open(mc))
			return 1;
		if (mode == "archive")
		{
			printf("format %d\n", static_cast<int>(fmt));
			vector<ArchiveEntry*> entries;
			a->putEntryTreeAsList(entries);
			for (auto* e : entries)
				if (e)
					printf("%s %u\n", e->path(true).c_str(), static_cast<unsigned>(e->size()));
		}
		else
		{
			for (const auto& m : a->detectMaps())
			{
				MapPreviewData p;
				bool           ok = p.openMap(m);
				printf("%s ok=%d vertices=%zu lines=%zu things=%zu\n", m.name.c_str(), ok ? 1 : 0, p.vertices.size(),
					   p.lines.size(), p.things.size());
			}
		}
	}
	else if (mode == "tokens")
	{
		Tokenizer tz;
		tz.openString(string_view(buf.data(), buf.size()));
		while (!tz.atEnd())
		{
			printf("%s\n", tz.current().text.c_str());
			tz.adv();
		}
	}
	else if (mode == "image")
	{
		SImage img;
		if (!img.open(mc))
			return 1;
		printf("%s %dx%d\n", img.format()->id().c_str(), img.width(), img.height());
	}
	else if (mode == "mus")
	{
		MemChunk out;
		if (!conversion::musToMidi(mc, out))
			return 1;
		printf("midi %u %c%c%c%c\n", static_cast<unsigned>(out.size()), out[0], out[1], out[2], out[3]);
	}
	else
		return 2;
	return 0;
}

// Exit without SLADE's static destructors (see fuzz_common::skip_static_destructors), keeping the status.
int main(int argc, char** argv)
{
	int rc = run(argc, argv);
	std::fflush(nullptr);
	_exit(rc);
}
