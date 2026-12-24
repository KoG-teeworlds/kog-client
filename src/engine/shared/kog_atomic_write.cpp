#include "kog_atomic_write.h"

#include <base/io.h>
#include <base/str.h>

#include <engine/storage.h>

#include <climits>

bool KogAtomicWrite(IStorage *pStorage, const char *pName, const void *pData, size_t Size)
{
	if(Size > UINT_MAX)
		return false;
	char aTmp[IO_MAX_PATH_LENGTH];
	str_format(aTmp, sizeof(aTmp), "%s.tmp", pName);
	IOHANDLE File = pStorage->OpenFile(aTmp, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return false;
	bool Ok = io_write(File, pData, static_cast<unsigned>(Size)) == Size;
	Ok = io_sync(File) == 0 && Ok;
	Ok = io_close(File) == 0 && Ok;
	Ok = Ok && pStorage->RenameFile(aTmp, pName, IStorage::TYPE_SAVE);
	if(!Ok)
		(void)pStorage->RemoveFile(aTmp, IStorage::TYPE_SAVE);
	return Ok;
}
