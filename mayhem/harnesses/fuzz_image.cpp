// Image loading: SImage::open (SIFormat::determineFormat + load), then every SIFormat whose
// isThisFormat accepts the data loads it (Doom/Hexen/Jedi/Quake/ROTT/ZDoom/Build/PNG/... formats),
// plus the palette readers (Palette::loadMem for each Palette::Format).
#include "fuzz_common.h"
#include "Graphics/SImage/SImage.h"
#include "Graphics/Palette/Palette.h"

using namespace slade;

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
	fuzz_common::init();
	fuzz_common::skip_static_destructors();
	return 0;
}

static int test_one_input(const uint8_t* data, size_t size)
{
	// Zero-size entries never reach format detection or loading: EntryType::detectEntryType types them
	// as markers (src/Archive/EntryType/EntryType.cpp:542), so an empty buffer is outside the contract.
	if (size == 0)
		return -1;
	MemChunk mc(data, size);
	{
		SImage img;
		img.open(mc);
	}
	vector<SIFormat*> formats;
	SIFormat::putAllFormats(formats);
	for (auto* f : formats)
	{
		if (!f || !f->isThisFormat(mc))
			continue;
		SImage img;
		f->loadImage(img, mc, 0);
		if (img.size() > 1)
			f->loadImage(img, mc, 1);
	}
	for (auto pf : { Palette::Format::Raw, Palette::Format::Image, Palette::Format::CSV, Palette::Format::JASC,
					 Palette::Format::GIMP })
	{
		Palette pal;
		MemChunk copy(data, size);
		pal.loadMem(copy, pf);
	}
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const int rc = test_one_input(data, size);
	fuzz_common::reset();
	return rc;
}
