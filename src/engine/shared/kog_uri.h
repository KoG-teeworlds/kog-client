#ifndef ENGINE_SHARED_KOG_URI_H
#define ENGINE_SHARED_KOG_URI_H

#include <cstddef>
#include <string>

// Strict RFC 3986 URI parser. Whatever the grammar does not allow is rejected, never repaired: no
// whitespace, control characters, backslashes, stray percent signs or zone ids.
// Every decision about a URL (allow-lists, origin checks, what may be opened) goes through here,
// so that the check and the later use of the string cannot disagree.
namespace KogUri
{
struct SUri
{
	std::string m_Scheme; // lower case
	bool m_HasAuthority = false;
	bool m_HasUserInfo = false;
	std::string m_Host; // lower case, brackets kept for IP literals
	bool m_IsIpLiteral = false;
	bool m_HasPort = false;
	bool m_EmptyPort = false; // "host:" is valid in the grammar, callers decide
	long m_Port = 0; // saturates at 100000
	std::string m_Path;
	bool m_HasQuery = false;
	bool m_HasFragment = false;
};

bool Parse(const char *pUrl, size_t Length, SUri *pUri);
bool Parse(const char *pUrl, SUri *pUri);

struct SWebOrigin
{
	bool m_Https = false;
	std::string m_Host; // lower case, brackets kept for IPv6
	int m_Port = 0; // explicit or the default of the scheme
	bool m_HasPath = false; // a path, query or fragment follows the authority
};

// http or https with a host, no user info, no percent-encoding in the host, a port of 1 to 65535 if present
bool ParseWebOrigin(const char *pUrl, size_t Length, SWebOrigin *pOrigin);

// Whether the string is a web URL that may be opened or fetched: https, or http if AllowHttp
bool IsWebUrl(const char *pUrl, bool AllowHttp);

// Host of a web URL for logs, never the path or query. False if the string is not a web URL.
bool WebHostForLog(const char *pUrl, std::string *pHost);

// Whether a path has a segment "." or ".." in any percent-encoded form or a percent-encoded separator
bool PathHasDotOrEncodedSeparator(const std::string &Path);
}

#endif
