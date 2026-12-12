// Fuzz target: the snapshot delta a server sends every tick. The delta is applied on top of an empty snapshot and on
// top of one that the first bytes describe, then the result is validated the way the client does before it uses it.
#include <engine/shared/snapshot.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size < 2 || Size > CSnapshot::MAX_SIZE)
		return 0;
	static CSnapshotDelta s_Delta;
	auto pBuffer = std::make_unique<CSnapshotBuffer>();
	auto pFromBuffer = std::make_unique<CSnapshotBuffer>();

	// a past snapshot with up to 4 items of small ints, so that the "diff against the past" path is reached
	const CSnapshot *pFrom = CSnapshot::EmptySnapshot();
	const size_t Items = pData[0] % 5;
	if(Items > 0)
	{
		CSnapshotBuilder Builder;
		Builder.Init();
		bool Ok = true;
		for(size_t i = 0; i < Items && Ok; i++)
		{
			int aItem[2] = {pData[1], static_cast<int>(i)};
			Ok = Builder.NewItem(static_cast<int>(i + 1), static_cast<int>(i), aItem, sizeof(aItem));
		}
		if(Ok)
		{
			Builder.Finish(pFromBuffer.get());
			pFrom = pFromBuffer->AsSnapshot();
		}
	}

	// the delta is a whole number of ints on the wire
	const size_t DeltaSize = (Size - 1) & ~static_cast<size_t>(3);
	if(DeltaSize == 0)
		return 0;
	const auto pDelta = std::make_unique<CSnapshotDeltaBuffer>();
	memcpy(pDelta->m_aData, pData + 1, DeltaSize);
	const int SnapSize = s_Delta.UnpackDelta(pFrom, pBuffer.get(), pDelta->m_aData, static_cast<int>(DeltaSize));
	if(SnapSize >= 0)
	{
		if(static_cast<size_t>(SnapSize) > sizeof(pBuffer->m_aData))
			__builtin_trap();
		if(pBuffer->AsSnapshot()->IsValid(static_cast<size_t>(SnapSize)))
		{
			const CSnapshot *pSnapshot = pBuffer->AsSnapshot();
			pSnapshot->Crc();
			for(int i = 0; i < pSnapshot->NumItems(); i++)
			{
				pSnapshot->GetItemSize(i);
				pSnapshot->GetItemType(i);
				pSnapshot->GetItemIndex(pSnapshot->GetItem(i)->Key());
			}
		}
	}
	s_Delta.DebugDumpDelta(pDelta->m_aData, static_cast<int>(DeltaSize));
	return 0;
}
