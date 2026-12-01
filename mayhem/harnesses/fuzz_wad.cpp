// WAD archives (the main SLADE format) opened without detection, then the archive queries SLADE runs
// on a freshly opened WAD: map detection + map preview loading (Doom/Hexen/Doom64/UDMF map lumps),
// namespace detection and namespace-scoped searches (findFirst/findLast/findAll).
#include "fuzz_common.h"
#include "Archive/Archive.h"
#include "Archive/ArchiveEntry.h"
#include "Archive/ArchiveFormat.h"
#include "Archive/MapDesc.h"
#include "General/MapPreviewData.h"

using namespace slade;

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
	fuzz_common::init();
	fuzz_common::skip_static_destructors();
	return 0;
}

static int test_one_input(const uint8_t* data, size_t size)
{
	MemChunk mc(data, size);
	auto     a = std::make_shared<Archive>(ArchiveFormat::Wad);
	if (!a->open(mc))
		return 0;

	for (const auto& map : a->detectMaps())
	{
		MapPreviewData preview;
		preview.openMap(map);
	}

	unsigned n = a->numEntries();
	for (unsigned i = 0; i < n && i < 4096; ++i)
		a->detectNamespace(i);

	static const char* namespaces[] = { "sprites", "flats", "patches", "textures", "hires", "colormaps",
										"acs", "voices", "voxels", "sounds", "music", "graphics" };
	for (auto* ns : namespaces)
	{
		ArchiveSearchOptions opt;
		opt.match_namespace = ns;
		a->findFirst(opt);
		a->findLast(opt);
		a->findAll(opt);
		opt.match_name = "*A*";
		a->findAll(opt);
	}
	ArchiveSearchOptions byname;
	byname.match_name = "MAP01";
	a->findFirst(byname);
	a->findLast(byname);
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const int rc = test_one_input(data, size);
	fuzz_common::reset();
	return rc;
}
