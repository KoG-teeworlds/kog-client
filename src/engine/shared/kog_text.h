#ifndef ENGINE_SHARED_KOG_TEXT_H
#define ENGINE_SHARED_KOG_TEXT_H

namespace KogText
{
// Direction marks, overrides and isolates (U+200E, U+200F, U+202A to U+202E, U+2066 to U+2069) that reorder text on screen, read from UTF-8
inline bool IsDirectionMark(const unsigned char *p)
{
	return p[0] == 0xe2 && ((p[1] == 0x80 && (p[2] == 0x8e || p[2] == 0x8f || (p[2] >= 0xaa && p[2] <= 0xae))) || (p[1] == 0x81 && p[2] >= 0xa6 && p[2] <= 0xa9));
}
}

#endif
