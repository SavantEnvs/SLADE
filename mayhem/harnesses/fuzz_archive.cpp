// Archive loading from memory, any format: archive::detectArchiveFormat picks the handler
// (wad, zip, pk3, pak, grp, rff, wolf, dat, res, hog, lfd, pod, bsp, gob, lab, tar, gzip, bz2, 7z, ...)
// exactly as SLADE does when a user opens a file, then every entry's data is read back.
#include "fuzz_common.h"
#include "Archive/Archive.h"
#include "Archive/ArchiveEntry.h"
#include "Archive/ArchiveFormatHandler.h"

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
	auto     fmt = archive::detectArchiveFormat(mc);
	if (fmt == ArchiveFormat::Unknown || fmt == ArchiveFormat::Dir)
		return 0;
	auto a = std::make_shared<Archive>(fmt);
	if (!a->open(mc))
		return 0;
	vector<ArchiveEntry*> entries;
	a->putEntryTreeAsList(entries);
	size_t sum = 0;
	for (auto* e : entries)
	{
		if (!e)
			continue;
		auto& d = e->data();
		for (unsigned i = 0; i < d.size(); i += 64)
			sum += d[i];
		sum += e->name().size();
	}
	MemChunk out;
	a->write(out);
	return sum == 0x7fffffff ? 0 : 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const int rc = test_one_input(data, size);
	fuzz_common::reset();
	return rc;
}
