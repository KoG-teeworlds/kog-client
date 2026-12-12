#include <engine/shared/kog_policy_json.h>

#include <gtest/gtest.h>

#include <string>

using namespace KogPolicyJson;

namespace {

bool Parses(const std::string &Text)
{
	CTree Tree;
	return Tree.Parse(Text.data(), Text.size());
}

}

TEST(KogPolicyJson, ReadsWhatAPolicyIsMadeOf)
{
	CTree Tree;
	const std::string Text = "{\"v\":1,\"name\":\"a\\\"b\\\\c\\/d\",\"list\":[1, -2, true, false, null, \"x\"],\"nested\":{\"k\":0}}";
	ASSERT_TRUE(Tree.Parse(Text.data(), Text.size()));
	const SValue &Root = Tree.Root();
	EXPECT_EQ(Root.m_Type, EType::OBJECT);
	ASSERT_NE(Tree.Member(Root, "v"), nullptr);
	EXPECT_EQ(Tree.Member(Root, "v")->m_Int, 1);
	EXPECT_EQ(Tree.Member(Root, "name")->m_String, "a\"b\\c/d");
	const SValue *pList = Tree.Member(Root, "list");
	ASSERT_NE(pList, nullptr);
	EXPECT_EQ(pList->m_vItems.size(), 6u);
	EXPECT_EQ(Tree.Item(*pList, 1)->m_Int, -2);
	EXPECT_TRUE(Tree.Item(*pList, 2)->m_Bool);
	EXPECT_EQ(Tree.Item(*pList, 4)->m_Type, EType::NUL);
	EXPECT_EQ(Tree.Item(*pList, 6), nullptr);
	EXPECT_EQ(Tree.Member(*Tree.Member(Root, "nested"), "k")->m_Int, 0);
	EXPECT_EQ(Tree.Member(Root, "missing"), nullptr);
	EXPECT_EQ(Tree.Member(*pList, "v"), nullptr) << "an array has no members";
	EXPECT_TRUE(CTree::OnlyKeys(Root, {"v", "name", "list", "nested"}));
	EXPECT_FALSE(CTree::OnlyKeys(Root, {"v", "name", "list"}));
	EXPECT_TRUE(Parses("  {\"a\":1}\n")) << "white space around the whole text is fine";
	EXPECT_TRUE(Parses("{}"));
	EXPECT_TRUE(Parses("[]"));
}

TEST(KogPolicyJson, RefusesWhatNoPolicyNeeds)
{
	// the forms of a general JSON parser that this one does not have
	EXPECT_FALSE(Parses(""));
	EXPECT_FALSE(Parses("   "));
	EXPECT_FALSE(Parses("{"));
	EXPECT_FALSE(Parses("{\"a\":1,}"));
	EXPECT_FALSE(Parses("{\"a\":1} x"));
	EXPECT_FALSE(Parses("{\"a\":1}{\"b\":2}"));
	EXPECT_FALSE(Parses("{a:1}"));
	EXPECT_FALSE(Parses("{'a':1}"));
	EXPECT_FALSE(Parses("{\"a\":1.5}")) << "a fraction";
	EXPECT_FALSE(Parses("{\"a\":1e3}")) << "an exponent";
	EXPECT_FALSE(Parses("{\"a\":01}")) << "a leading zero";
	EXPECT_FALSE(Parses("{\"a\":+1}"));
	EXPECT_FALSE(Parses("{\"a\":NaN}"));
	EXPECT_FALSE(Parses("{\"a\":-}"));
	EXPECT_FALSE(Parses("{\"a\":9007199254740993}")) << "above 2 to the 53";
	EXPECT_TRUE(Parses("{\"a\":9007199254740992}"));
	EXPECT_FALSE(Parses("{\"a\":12345678901234567890}"));
	EXPECT_FALSE(Parses("{\"a\":\"\\u0041\"}")) << "an escape other than quote, backslash and slash";
	EXPECT_FALSE(Parses("{\"a\":\"\\n\"}"));
	EXPECT_FALSE(Parses("{\"a\":\"tab\there\"}")) << "a control character";
	EXPECT_FALSE(Parses("{\"a\":\"\xc3\xa9\"}")) << "a byte above ASCII";
	EXPECT_FALSE(Parses("{\"a\":\"open"));
	EXPECT_FALSE(Parses("{\"a\":1,\n\"b\":2}")) << "only a space between tokens";
	EXPECT_FALSE(Parses("{\"a\":1,\"a\":2}")) << "a duplicate key";
	EXPECT_FALSE(Parses("{\"a\":{\"b\":1,\"b\":1}}"));
	EXPECT_FALSE(Parses("[tru]"));
	EXPECT_FALSE(Parses("[nul]"));
}

TEST(KogPolicyJson, IsBounded)
{
	// four containers inside each other is the most
	EXPECT_TRUE(Parses("{\"a\":[[1]]}"));
	EXPECT_TRUE(Parses("[[[[1]]]]"));
	EXPECT_FALSE(Parses("[[[[[1]]]]]")) << "five deep";
	EXPECT_FALSE(Parses("{\"a\":[[[[1]]]]}")) << "five deep with the object";
	EXPECT_FALSE(Parses(std::string(200, '[') + std::string(200, ']'))) << "no recursion that can run away";

	std::string Members = "{";
	for(int i = 0; i <= MAX_MEMBERS; i++)
		Members += std::string(i ? "," : "") + "\"k" + std::to_string(i) + "\":1";
	EXPECT_FALSE(Parses(Members + "}")) << "too many members";

	std::string Items = "[";
	for(int i = 0; i <= MAX_ITEMS; i++)
		Items += std::string(i ? "," : "") + "1";
	EXPECT_FALSE(Parses(Items + "]")) << "too many items";

	EXPECT_FALSE(Parses("{\"a\":\"" + std::string(MAX_STRING + 1, 'x') + "\"}")) << "a string that is too long";
	EXPECT_FALSE(Parses(std::string(MAX_TEXT + 1, ' ') + "{}")) << "a text that is too long";

	// a failure leaves nothing behind
	CTree Tree;
	EXPECT_FALSE(Tree.Parse("{\"a\":", 5));
	EXPECT_EQ(Tree.Member(SValue(), "a"), nullptr);
}
