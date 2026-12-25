#include "kog_uri.h"

#include <cstdlib>
#include <cstring>

namespace KogUri
{
namespace
{
bool IsAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool IsDigit(char c) { return c >= '0' && c <= '9'; }
bool IsHex(char c) { return IsDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
bool IsUnreserved(char c) { return IsAlpha(c) || IsDigit(c) || c == '-' || c == '.' || c == '_' || c == '~'; }
bool IsSubDelim(char c) { return c != '\0' && strchr("!$&'()*+,;=", c) != nullptr; }
char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

// Every character is unreserved, a sub-delim, well-formed %HH or in pExtra
bool AllowedRun(const char *p, const char *pEnd, const char *pExtra)
{
	for(; p < pEnd; p++)
	{
		if(*p == '%')
		{
			if(pEnd - p < 3 || !IsHex(p[1]) || !IsHex(p[2]))
				return false;
			p += 2;
		}
		else if(!IsUnreserved(*p) && !IsSubDelim(*p) && (*p == '\0' || strchr(pExtra, *p) == nullptr))
			return false;
	}
	return true;
}

bool ValidIpv4(const char *p, size_t Length)
{
	int Parts = 0;
	size_t i = 0;
	while(i <= Length)
	{
		size_t j = i;
		int Value = 0;
		while(j < Length && p[j] != '.')
		{
			if(!IsDigit(p[j]) || j - i >= 3)
				return false;
			Value = Value * 10 + (p[j] - '0');
			j++;
		}
		if(j == i || (j - i > 1 && p[i] == '0') || Value > 255)
			return false;
		Parts++;
		i = j + 1;
	}
	return Parts == 4;
}

bool ValidIpv6(const char *p, size_t Length)
{
	int Groups = 0;
	bool Double = false;
	size_t i = 0;
	if(Length >= 2 && p[0] == ':' && p[1] == ':')
	{
		Double = true;
		i = 2;
	}
	else if(Length > 0 && p[0] == ':')
		return false;
	while(i < Length)
	{
		size_t j = i;
		while(j < Length && p[j] != ':')
			j++;
		const size_t TokenLength = j - i;
		if(TokenLength == 0)
			return false;
		if(j == Length && memchr(p + i, '.', TokenLength))
		{
			if(!ValidIpv4(p + i, TokenLength))
				return false;
			Groups += 2;
		}
		else
		{
			if(TokenLength > 4)
				return false;
			for(size_t k = i; k < j; k++)
			{
				if(!IsHex(p[k]))
					return false;
			}
			Groups++;
		}
		if(Groups > 8)
			return false;
		if(j == Length)
			break;
		if(j + 1 < Length && p[j + 1] == ':')
		{
			if(Double)
				return false;
			Double = true;
			i = j + 2;
		}
		else
		{
			i = j + 1;
			if(i == Length)
				return false;
		}
	}
	return Double ? Groups <= 7 : Groups == 8;
}

bool ValidIpLiteral(const char *p, size_t Length)
{
	if(Length > 0 && (p[0] == 'v' || p[0] == 'V'))
	{
		size_t i = 1;
		while(i < Length && IsHex(p[i]))
			i++;
		if(i == 1 || i >= Length || p[i] != '.' || i + 1 >= Length)
			return false;
		return memchr(p + i + 1, '%', Length - i - 1) == nullptr && AllowedRun(p + i + 1, p + Length, ":");
	}
	return ValidIpv6(p, Length);
}

bool ParseAuthority(const char *p, const char *pEnd, SUri *pUri)
{
	const char *pAt = static_cast<const char *>(memchr(p, '@', static_cast<size_t>(pEnd - p)));
	if(pAt)
	{
		if(!AllowedRun(p, pAt, ":"))
			return false;
		pUri->m_HasUserInfo = true;
		p = pAt + 1;
	}
	const char *pPort = nullptr;
	const char *pHostEnd = pEnd;
	if(p < pEnd && *p == '[')
	{
		const char *pClose = static_cast<const char *>(memchr(p, ']', static_cast<size_t>(pEnd - p)));
		if(!pClose || !ValidIpLiteral(p + 1, static_cast<size_t>(pClose - p - 1)))
			return false;
		pUri->m_IsIpLiteral = true;
		pHostEnd = pClose + 1;
		if(pHostEnd < pEnd)
		{
			if(*pHostEnd != ':')
				return false;
			pPort = pHostEnd + 1;
		}
	}
	else
	{
		const char *pColon = static_cast<const char *>(memchr(p, ':', static_cast<size_t>(pEnd - p)));
		if(pColon)
		{
			pHostEnd = pColon;
			pPort = pColon + 1;
		}
		if(!AllowedRun(p, pHostEnd, ""))
			return false;
	}
	for(const char *q = p; q < pHostEnd; q++)
		pUri->m_Host.push_back(Lower(*q));
	if(pPort)
	{
		pUri->m_HasPort = true;
		pUri->m_EmptyPort = pPort == pEnd;
		for(const char *q = pPort; q < pEnd; q++)
		{
			if(!IsDigit(*q))
				return false;
			if(pUri->m_Port < 100000)
				pUri->m_Port = pUri->m_Port * 10 + (*q - '0');
		}
		if(pUri->m_Port > 100000)
			pUri->m_Port = 100000;
	}
	return true;
}
}

bool Parse(const char *pUrl, size_t Length, SUri *pUri)
{
	*pUri = SUri();
	if(pUrl == nullptr || memchr(pUrl, '\0', Length) != nullptr)
		return false;
	const char *pEnd = pUrl + Length;
	const char *p = pUrl;
	if(p == pEnd || !IsAlpha(*p))
		return false;
	while(p < pEnd && (IsAlpha(*p) || IsDigit(*p) || *p == '+' || *p == '-' || *p == '.'))
		pUri->m_Scheme.push_back(Lower(*p++));
	if(p == pEnd || *p != ':')
		return false;
	p++;

	const char *pFragment = static_cast<const char *>(memchr(p, '#', static_cast<size_t>(pEnd - p)));
	const char *pBodyEnd = pFragment ? pFragment : pEnd;
	if(pFragment)
	{
		if(!AllowedRun(pFragment + 1, pEnd, ":@/?"))
			return false;
		pUri->m_HasFragment = true;
	}
	const char *pQuery = static_cast<const char *>(memchr(p, '?', static_cast<size_t>(pBodyEnd - p)));
	const char *pPathEnd = pQuery ? pQuery : pBodyEnd;
	if(pQuery)
	{
		if(!AllowedRun(pQuery + 1, pBodyEnd, ":@/?"))
			return false;
		pUri->m_HasQuery = true;
	}
	if(pPathEnd - p >= 2 && p[0] == '/' && p[1] == '/')
	{
		const char *pAuthorityEnd = p + 2;
		while(pAuthorityEnd < pPathEnd && *pAuthorityEnd != '/')
			pAuthorityEnd++;
		pUri->m_HasAuthority = true;
		if(!ParseAuthority(p + 2, pAuthorityEnd, pUri))
			return false;
		p = pAuthorityEnd;
	}
	if(!AllowedRun(p, pPathEnd, ":@/"))
		return false;
	pUri->m_Path.assign(p, pPathEnd);
	return true;
}

bool Parse(const char *pUrl, SUri *pUri)
{
	return Parse(pUrl, pUrl ? strlen(pUrl) : 0, pUri);
}

bool ParseWebOrigin(const char *pUrl, size_t Length, SWebOrigin *pOrigin)
{
	*pOrigin = SWebOrigin();
	SUri Uri;
	if(!Parse(pUrl, Length, &Uri) || !Uri.m_HasAuthority || Uri.m_HasUserInfo || Uri.m_Host.empty())
		return false;
	if(Uri.m_Scheme == "https")
		pOrigin->m_Https = true;
	else if(Uri.m_Scheme != "http")
		return false;
	if(Uri.m_Host.find('%') != std::string::npos || (Uri.m_IsIpLiteral && Uri.m_Host.size() > 1 && Uri.m_Host[1] == 'v'))
		return false;
	pOrigin->m_Port = pOrigin->m_Https ? 443 : 80;
	if(Uri.m_HasPort)
	{
		if(Uri.m_EmptyPort || Uri.m_Port < 1 || Uri.m_Port > 65535)
			return false;
		pOrigin->m_Port = static_cast<int>(Uri.m_Port);
	}
	pOrigin->m_Host = Uri.m_Host;
	pOrigin->m_HasPath = !Uri.m_Path.empty() || Uri.m_HasQuery || Uri.m_HasFragment;
	return true;
}

bool IsWebUrl(const char *pUrl, bool AllowHttp)
{
	SWebOrigin Origin;
	return pUrl != nullptr && ParseWebOrigin(pUrl, strlen(pUrl), &Origin) && (Origin.m_Https || AllowHttp);
}

bool WebHostForLog(const char *pUrl, std::string *pHost)
{
	SWebOrigin Origin;
	if(pUrl == nullptr || !ParseWebOrigin(pUrl, strlen(pUrl), &Origin))
		return false;
	*pHost = Origin.m_Host;
	return true;
}

bool PathHasDotOrEncodedSeparator(const std::string &Path)
{
	std::string Segment;
	for(size_t i = 0; i <= Path.size(); i++)
	{
		if(i == Path.size() || Path[i] == '/')
		{
			if(Segment == "." || Segment == "..")
				return true;
			Segment.clear();
			continue;
		}
		if(Path[i] == '%' && i + 2 < Path.size())
		{
			const char Decoded = static_cast<char>(strtol(Path.substr(i + 1, 2).c_str(), nullptr, 16));
			if(Decoded == '/' || Decoded == '\\')
				return true;
			Segment.push_back(Decoded);
			i += 2;
		}
		else
			Segment.push_back(Path[i]);
	}
	return false;
}
}
