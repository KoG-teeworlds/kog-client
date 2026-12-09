#ifndef ENGINE_SHARED_KOG_STREAMER_H
#define ENGINE_SHARED_KOG_STREAMER_H

#include <cstddef>

// Streamer mode: what the client must not show while someone is watching, see docs/LOGIN.md.
// The masking functions are pure; only On() and MaskPrivate() look at the setting.
namespace KogStreamer {

constexpr const char *MASK = "***";
constexpr const char *PRIVATE_TEXT = "(hidden while streamer mode is on)";

// cl_kog_streamer_mode, or the DDNet setting cl_streamer_mode that does a part of the same
bool On();

// A setting whose value must not be printed: the server password, the timeout seed, the run-on-join line, the account and the device name
bool IsSecretVariable(const char *pName);

// A command whose arguments are secret when typed: login, timeout, save, load, code, register, rcon and the secret settings
bool IsSecretCommand(const char *pName);

// Copies pLine and replaces the arguments of secret commands with ***. Looks inside chat messages (say, a leading
// slash), separated commands (;) and bind lines. Returns true if something was replaced.
bool MaskCommandLine(char *pDst, size_t DstSize, const char *pLine);

// What to print for a command line that someone typed or bound: pLine itself, or the masked copy in pBuf while
// streamer mode is on and the line holds a secret
const char *ShownCommand(const char *pLine, char *pBuf, size_t BufSize);

// For text that is private to the player (for example the content of a notification): the text itself, or a neutral
// sentence while streamer mode is on. The result is valid as long as pText is.
const char *MaskPrivate(const char *pText);

} // namespace KogStreamer

#endif
