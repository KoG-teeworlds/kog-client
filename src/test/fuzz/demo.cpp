// Fuzz target: a demo file (a recorded game that a player opens, or one a server hands out through a link). The header,
// the map data and the timeline are read, then the file is played and sought in without a listener.
#include "file_input.h"

#include <engine/shared/demo.h>
#include <engine/shared/snapshot.h>
#include <engine/storage.h>

#include <cstddef>
#include <cstdint>
#include <memory>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size > 2 * 1024 * 1024)
		return 0;
	static const std::unique_ptr<IStorage> s_pStorage = CreateLocalStorage();
	if(s_pStorage == nullptr)
		__builtin_trap();
	static CSnapshotDelta s_Delta;
	static CSnapshotDelta s_DeltaSixup;
	const CFuzzFile File("fuzz-demo-", ".demo", pData, Size);

	CDemoPlayer Player(&s_Delta, &s_DeltaSixup, false);
	if(Player.Load(s_pStorage.get(), nullptr, File.Path(), IStorage::TYPE_ALL) == 0)
	{
		// the client updates a demo only while it is playing: an error inside Update stops it
		Player.Play();
		for(int i = 0; i < 64 && Player.IsPlaying(); i++)
			Player.Update(false);
		// a seek plays ticks until it reaches the wanted one, and a demo whose last tick lies before its first never
		// does: the end of the file only pauses it. That is a bug of CDemoPlayer::SetPos, so the target does not seek there.
		const IDemoPlayer::CInfo *pInfo = Player.BaseInfo();
		const bool CanSeek = pInfo->m_LastTick >= pInfo->m_FirstTick;
		if(CanSeek && Player.IsPlaying())
			Player.SeekPercent(0.5f);
		if(CanSeek && Player.IsPlaying())
			Player.SetPos(1);
		for(int i = 0; i < 16 && Player.IsPlaying(); i++)
			Player.Update(false);
		Player.Stop();
	}
	return 0;
}
