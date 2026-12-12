#include "kog_policy_json.h"

#include <cstring>

namespace KogPolicyJson {

namespace {

bool IsSpace(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

void SkipSpace(const char *&pCur, const char *pEnd)
{
	while(pCur < pEnd && *pCur == ' ')
		pCur++;
}

}

int CTree::NewNode(EType Type)
{
	if(m_vNodes.size() >= static_cast<size_t>(MAX_NODES))
		return -1;
	m_vNodes.emplace_back();
	m_vNodes.back().m_Type = Type;
	return static_cast<int>(m_vNodes.size()) - 1;
}

bool CTree::Parse(const char *pText, size_t Length)
{
	m_vNodes.clear();
	if(pText == nullptr || Length == 0 || Length > static_cast<size_t>(MAX_TEXT))
		return false;
	const char *pCur = pText;
	const char *pEnd = pText + Length;
	while(pCur < pEnd && IsSpace(*pCur))
		pCur++;
	while(pEnd > pCur && IsSpace(*(pEnd - 1)))
		pEnd--;
	if(pCur == pEnd || Value(pCur, pEnd, 1) != 0 || pCur != pEnd)
	{
		m_vNodes.clear();
		return false;
	}
	return true;
}

// The node is made first, so the root has the index 0
int CTree::Value(const char *&pCur, const char *pEnd, int Depth)
{
	if(pCur >= pEnd)
		return -1;
	const char c = *pCur;
	if(c == '{' || c == '[')
		return Container(pCur, pEnd, Depth);
	if(c == '"')
		return String(pCur, pEnd);
	if(c == '-' || (c >= '0' && c <= '9'))
		return Number(pCur, pEnd);
	const auto Literal = [&](const char *pWord, EType Type, bool Bool) {
		const size_t Size = strlen(pWord);
		if(static_cast<size_t>(pEnd - pCur) < Size || memcmp(pCur, pWord, Size) != 0)
			return -1;
		const int Node = NewNode(Type);
		if(Node < 0)
			return -1;
		m_vNodes[static_cast<size_t>(Node)].m_Bool = Bool;
		pCur += Size;
		return 0;
	};
	if(c == 't')
		return Literal("true", EType::BOOL, true);
	if(c == 'f')
		return Literal("false", EType::BOOL, false);
	if(c == 'n')
		return Literal("null", EType::NUL, false);
	return -1;
}

int CTree::Container(const char *&pCur, const char *pEnd, int Depth)
{
	if(Depth > MAX_DEPTH)
		return -1;
	const bool IsObject = *pCur == '{';
	const char Close = IsObject ? '}' : ']';
	const int Self = NewNode(IsObject ? EType::OBJECT : EType::ARRAY);
	if(Self < 0)
		return -1;
	pCur++;
	SkipSpace(pCur, pEnd);
	if(pCur < pEnd && *pCur == Close)
	{
		pCur++;
		return 0;
	}
	while(true)
	{
		std::string Key;
		if(IsObject)
		{
			// the key is a string; its node is thrown away again, only the text is kept
			if(pCur >= pEnd || *pCur != '"')
				return -1;
			const size_t Before = m_vNodes.size();
			if(String(pCur, pEnd) != 0)
				return -1;
			Key = m_vNodes.back().m_String;
			m_vNodes.resize(Before);
			SkipSpace(pCur, pEnd);
			if(pCur >= pEnd || *pCur != ':')
				return -1;
			pCur++;
			SkipSpace(pCur, pEnd);
		}
		const int Child = static_cast<int>(m_vNodes.size());
		if(Value(pCur, pEnd, Depth + 1) != 0)
			return -1;
		SValue &Node = m_vNodes[static_cast<size_t>(Self)];
		if(IsObject)
		{
			if(Node.m_vMembers.size() >= static_cast<size_t>(MAX_MEMBERS))
				return -1;
			for(const auto &Member : Node.m_vMembers)
			{
				if(Member.first == Key)
					return -1; // a duplicate key
			}
			Node.m_vMembers.emplace_back(Key, Child);
		}
		else
		{
			if(Node.m_vItems.size() >= static_cast<size_t>(MAX_ITEMS))
				return -1;
			Node.m_vItems.push_back(Child);
		}
		SkipSpace(pCur, pEnd);
		if(pCur >= pEnd)
			return -1;
		if(*pCur == ',')
		{
			pCur++;
			SkipSpace(pCur, pEnd);
			continue;
		}
		if(*pCur == Close)
		{
			pCur++;
			return 0;
		}
		return -1;
	}
}

int CTree::Number(const char *&pCur, const char *pEnd)
{
	const char *p = pCur;
	bool Negative = false;
	if(*p == '-')
	{
		Negative = true;
		p++;
	}
	if(p >= pEnd || *p < '0' || *p > '9')
		return -1;
	// no leading zero, no fraction, no exponent
	if(*p == '0' && p + 1 < pEnd && p[1] >= '0' && p[1] <= '9')
		return -1;
	int64_t Value = 0;
	int Digits = 0;
	while(p < pEnd && *p >= '0' && *p <= '9')
	{
		if(++Digits > MAX_DIGITS)
			return -1;
		Value = Value * 10 + (*p - '0');
		p++;
	}
	if(p < pEnd && (*p == '.' || *p == 'e' || *p == 'E'))
		return -1;
	if(Value > INT_LIMIT)
		return -1;
	const int Node = NewNode(EType::INT);
	if(Node < 0)
		return -1;
	m_vNodes[static_cast<size_t>(Node)].m_Int = Negative ? -Value : Value;
	pCur = p;
	return 0;
}

int CTree::String(const char *&pCur, const char *pEnd)
{
	const char *p = pCur + 1;
	std::string Text;
	while(true)
	{
		if(p >= pEnd)
			return -1;
		const unsigned char c = static_cast<unsigned char>(*p);
		if(c == '"')
			break;
		if(c < 0x20 || c > 0x7E)
			return -1;
		if(c == '\\')
		{
			if(p + 1 >= pEnd || (p[1] != '"' && p[1] != '\\' && p[1] != '/'))
				return -1;
			Text.push_back(p[1]);
			p += 2;
		}
		else
		{
			Text.push_back(static_cast<char>(c));
			p++;
		}
		if(Text.size() > static_cast<size_t>(MAX_STRING))
			return -1;
	}
	const int Node = NewNode(EType::STRING);
	if(Node < 0)
		return -1;
	m_vNodes[static_cast<size_t>(Node)].m_String = std::move(Text);
	pCur = p + 1;
	return 0;
}

const SValue *CTree::Member(const SValue &Object, const char *pKey) const
{
	if(Object.m_Type != EType::OBJECT)
		return nullptr;
	for(const auto &Member : Object.m_vMembers)
	{
		if(Member.first == pKey)
			return &m_vNodes[static_cast<size_t>(Member.second)];
	}
	return nullptr;
}

const SValue *CTree::Item(const SValue &Array, size_t Index) const
{
	if(Array.m_Type != EType::ARRAY || Index >= Array.m_vItems.size())
		return nullptr;
	return &m_vNodes[static_cast<size_t>(Array.m_vItems[Index])];
}

bool CTree::OnlyKeys(const SValue &Object, std::initializer_list<const char *> Keys)
{
	for(const auto &Member : Object.m_vMembers)
	{
		bool Known = false;
		for(const char *pKey : Keys)
			Known = Known || Member.first == pKey;
		if(!Known)
			return false;
	}
	return true;
}

}
