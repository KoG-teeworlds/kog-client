// Fuzz target: a map file, which a server can make the client download and load. The datafile is opened as a map (the
// layer and tile checks of CMap), then every item and every compressed data block is read.
#include "file_input.h"

#include <engine/shared/datafile.h>
#include <engine/shared/map.h>
#include <engine/storage.h>

#include <cstddef>
#include <cstdint>
#include <memory>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size > 4 * 1024 * 1024)
		return 0;
	static const std::unique_ptr<IStorage> s_pStorage = CreateLocalStorage();
	if(s_pStorage == nullptr)
		__builtin_trap();
	const CFuzzFile File("fuzz-map-", ".map", pData, Size);

	CMap Map;
	if(Map.Load(s_pStorage.get(), File.Path(), IStorage::TYPE_ALL))
	{
		for(int i = 0; i < Map.NumItems() && i < 100000; i++)
		{
			int Type, Id;
			Map.GetItem(i, &Type, &Id);
			Map.GetItemSize(i);
		}
		for(int i = 0; i < Map.NumData() && i < 100000; i++)
		{
			Map.GetDataSize(i);
			Map.GetData(i);
			Map.UnloadData(i);
		}
		Map.Sha256();
		Map.Crc();
		Map.Unload();
	}

	CDataFileReader Reader;
	if(Reader.Open(s_pStorage.get(), File.Path(), IStorage::TYPE_ALL))
	{
		for(int i = 0; i < Reader.NumData() && i < 100000; i++)
			Reader.GetDataSwapped(i);
		Reader.Close();
	}
	return 0;
}
