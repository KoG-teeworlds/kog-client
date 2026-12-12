#ifndef ENGINE_SHARED_KOG_POLICY_JSON_H
#define ENGINE_SHARED_KOG_POLICY_JSON_H

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

// The one JSON that a signed client policy may be (docs/CLIENT-POLICY.md of the protocol repository, "Strict reading"). It is not a
// general JSON parser: printable ASCII only, escapes only for quote, backslash and slash, whole numbers up to 2 to the 53, no duplicate
// key, at most 4 deep, a bounded number of values, one space between tokens (and any white space around the whole text). Everything
// else is refused, so what reaches the code behind it is small and typed. It is a fuzz target (src/test/fuzz/kog_policy.cpp).
namespace KogPolicyJson {

enum
{
	MAX_DEPTH = 4,
	MAX_NODES = 512,
	MAX_MEMBERS = 16,
	MAX_ITEMS = 128,
	MAX_TEXT = 16 * 1024,
	MAX_STRING = 8 * 1024,
	MAX_DIGITS = 16,
};

constexpr int64_t INT_LIMIT = int64_t(1) << 53;

enum class EType : uint8_t
{
	OBJECT,
	ARRAY,
	STRING,
	INT,
	BOOL,
	NUL,
};

struct SValue
{
	EType m_Type = EType::NUL;
	std::string m_String;
	int64_t m_Int = 0;
	bool m_Bool = false;
	std::vector<std::pair<std::string, int>> m_vMembers; // an object: key and the index of the value
	std::vector<int> m_vItems; // an array: the indexes of the values
};

class CTree
{
public:
	// False for anything that is not exactly this JSON. The tree is empty then.
	bool Parse(const char *pText, size_t Length);
	const SValue &Root() const { return m_vNodes[0]; }

	// The member of an object, or null when it is not an object or has no such key
	const SValue *Member(const SValue &Object, const char *pKey) const;
	const SValue *Item(const SValue &Array, size_t Index) const;
	// Every key of the object is one of these
	static bool OnlyKeys(const SValue &Object, std::initializer_list<const char *> Keys);

private:
	int Value(const char *&pCur, const char *pEnd, int Depth);
	int Container(const char *&pCur, const char *pEnd, int Depth);
	int Number(const char *&pCur, const char *pEnd);
	int String(const char *&pCur, const char *pEnd);
	int NewNode(EType Type);

	std::vector<SValue> m_vNodes;
};

}

#endif
