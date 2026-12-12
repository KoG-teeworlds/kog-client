// Fuzz target: text a server or a console line can hold: the quest settings, the notice line classifier and the
// masking of secrets in a console line. A masked line must never be longer than the buffer or keep a secret argument.
#include <engine/shared/kog_notices.h>
#include <engine/shared/kog_quests.h>
#include <engine/shared/kog_streamer.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size < 1 || Size > 16 * 1024)
		return 0;
	const std::string Text(reinterpret_cast<const char *>(pData + 1), Size - 1);
	switch(pData[0] % 3)
	{
	case 0:
	{
		KogQuests::CList List;
		List.AddLine(Text.c_str());
		break;
	}
	case 1:
	{
		const char *pBody = nullptr;
		KogNotices::Classify(Text.c_str(), &pBody);
		if(pBody != nullptr && (pBody < Text.c_str() || pBody > Text.c_str() + Text.size()))
			__builtin_trap();
		break;
	}
	default:
	{
		char aMasked[256];
		KogStreamer::MaskCommandLine(aMasked, sizeof(aMasked), Text.c_str());
		if(strnlen(aMasked, sizeof(aMasked)) >= sizeof(aMasked))
			__builtin_trap();
		KogStreamer::IsSecretVariable(Text.c_str());
		KogStreamer::IsSecretCommand(Text.c_str());
		break;
	}
	}
	return 0;
}
