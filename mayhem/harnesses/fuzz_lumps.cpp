// Lump parsers SLADE runs on entries of an opened archive, one per input (the first byte picks it,
// the rest is the lump): PNAMES (PatchTable::loadPNAMES), ZDoom TEXTURES (TextureXList::readTEXTURESData),
// ZMAPINFO (MapInfo::parseZMapInfo, with the lump inside an in-memory WAD so `include` resolves against
// it). These are the readers SLADE's texture editor and map editor run on a WAD/PK3's lumps.
#include "fuzz_common.h"
#include "Archive/Archive.h"
#include "Archive/ArchiveEntry.h"
#include "Archive/ArchiveFormat.h"
#include "Game/MapInfo.h"
#include "Graphics/CTexture/CTexture.h"
#include "Graphics/CTexture/PatchTable.h"
#include "Graphics/CTexture/TextureXList.h"

using namespace slade;

extern "C" int LLVMFuzzerInitialize(int*, char***)
{
	fuzz_common::init();
	fuzz_common::skip_static_destructors();
	return 0;
}

static int test_one_input(const uint8_t* data, size_t size)
{
	if (size < 1)
		return -1;
	const uint8_t sel  = data[0];
	const auto*   body = data + 1;
	const u32     len  = static_cast<u32>(size - 1);

	switch (sel % 3)
	{
	case 0:
	{
		auto       archive = std::make_shared<Archive>(ArchiveFormat::Wad);
		auto       entry   = std::make_shared<ArchiveEntry>("PNAMES", len, body);
		archive->addEntry(entry);
		PatchTable pt;
		pt.loadPNAMES(entry.get(), archive.get());
		break;
	}
	case 1:
	{
		auto         archive = std::make_shared<Archive>(ArchiveFormat::Wad);
		auto         entry   = std::make_shared<ArchiveEntry>("TEXTURES", len, body);
		archive->addEntry(entry);
		TextureXList list;
		list.readTEXTURESData(entry.get());
		break;
	}
	default:
	{
		auto          archive = std::make_shared<Archive>(ArchiveFormat::Wad);
		auto          entry   = std::make_shared<ArchiveEntry>("ZMAPINFO", len, body);
		archive->addEntry(entry);
		game::MapInfo info;
		info.parseZMapInfo(entry.get());
		break;
	}
	}
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const int rc = test_one_input(data, size);
	fuzz_common::reset();
	return rc;
}
