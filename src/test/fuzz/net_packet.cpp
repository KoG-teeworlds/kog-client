// Fuzz target: a UDP datagram from a server, as the client's network layer reads it: the packet header, the
// decompression (Huffman) and the chunk headers inside. Also a compress and decompress round trip.
#include <engine/shared/network.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *pData, size_t Size)
{
	if(Size < 1 || Size > NET_MAX_PACKETSIZE + 1)
		return 0;
	const bool AllowDecompression = (pData[0] & 1) != 0;
	const size_t DatagramSize = Size - 1;

	unsigned char aBuffer[NET_MAX_PACKETSIZE];
	memset(aBuffer, 0, sizeof(aBuffer));
	memcpy(aBuffer, pData + 1, DatagramSize > sizeof(aBuffer) ? sizeof(aBuffer) : DatagramSize);

	CNetPacketConstruct Packet;
	bool Sixup = (pData[0] & 2) != 0;
	SECURITY_TOKEN SecurityToken = 0;
	SECURITY_TOKEN ResponseToken = 0;
	bool Decompressed = false;
	if(CNetBase::UnpackPacket(aBuffer, static_cast<int>(DatagramSize), &Packet, Sixup, AllowDecompression, &SecurityToken, &ResponseToken, &Decompressed) == 0)
	{
		if(Packet.m_DataSize < 0 || Packet.m_DataSize > static_cast<int>(sizeof(Packet.m_aChunkData)))
			__builtin_trap();
		// the chunk headers as the connection walks them: a chunk that does not fit ends the packet
		unsigned char *pChunk = Packet.m_aChunkData;
		unsigned char *pEnd = Packet.m_aChunkData + Packet.m_DataSize;
		for(int i = 0; i < Packet.m_NumChunks && pChunk < pEnd; i++)
		{
			CNetChunkHeader Header;
			unsigned char *pNext = Header.Unpack(pChunk, 4);
			if(pNext > pEnd + NET_MAX_CHUNKHEADERSIZE || Header.m_Size < 0)
				break;
			if(Header.m_Size > pEnd - pNext)
				break;
			pChunk = pNext + Header.m_Size;
		}
	}

	// whatever compression produces must come back unchanged
	unsigned char aCompressed[NET_MAX_PACKETSIZE * 2];
	unsigned char aBack[NET_MAX_PACKETSIZE];
	const int Plain = static_cast<int>(DatagramSize > sizeof(aBack) ? sizeof(aBack) : DatagramSize);
	const int CompressedSize = CNetBase::Compress(pData + 1, Plain, aCompressed, sizeof(aCompressed));
	if(CompressedSize > 0)
	{
		const int BackSize = CNetBase::Decompress(aCompressed, CompressedSize, aBack, sizeof(aBack));
		if(BackSize != Plain || memcmp(aBack, pData + 1, static_cast<size_t>(Plain)) != 0)
			__builtin_trap();
	}
	return 0;
}
