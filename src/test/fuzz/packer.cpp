// Fuzz target: the message layer between a packet's chunk and the code that reads a message: the extended message id
// (UUID messages), then ints, strings and raw data in every sanitize mode.
#include <engine/message.h>
#include <engine/shared/packer.h>
#include <engine/shared/protocol_ex.h>
#include <engine/shared/uuid_manager.h>

#include <cstddef>
#include <cstdint>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	static const bool s_Registered = []() {
		RegisterUuids(&g_UuidManager);
		return true;
	}();
	(void)s_Registered;
	if(Size < 1 || Size > 1400)
		return 0;
	// the unpacker cleans strings in place, as it does in a packet buffer: it gets its own copy
	const std::vector<uint8_t> Payload(pData + 1, pData + Size);
	CUnpacker Unpacker;
	Unpacker.Reset(Payload.data(), static_cast<int>(Payload.size()));

	if(pData[0] & 1)
	{
		int Id;
		bool Sys;
		CUuid Uuid;
		CMsgPacker Answer(0, true);
		UnpackMessageId(&Id, &Sys, &Uuid, &Unpacker, &Answer);
	}
	// what each byte asks for next: the first byte picks the sanitize modes, the data decides the rest
	const int aModes[] = {CUnpacker::SANITIZE, CUnpacker::SANITIZE_CC, CUnpacker::SANITIZE_CC | CUnpacker::SKIP_START_WHITESPACES, 0};
	const int Mode = aModes[(pData[0] >> 1) & 3];
	for(int i = 0; i < 64 && !Unpacker.Error(); i++)
	{
		switch(Payload[static_cast<size_t>(i) % Payload.size()] & 3)
		{
		case 0:
			Unpacker.GetInt();
			break;
		case 1:
			Unpacker.GetString(Mode);
			break;
		case 2:
			Unpacker.GetRaw(Payload[static_cast<size_t>(i) % Payload.size()] % 64);
			break;
		default:
			Unpacker.GetUncompressedInt();
			break;
		}
	}
	return 0;
}
