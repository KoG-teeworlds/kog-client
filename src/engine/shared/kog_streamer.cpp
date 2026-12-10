#include "kog_streamer.h"

#include <base/str.h>

#include <engine/shared/config.h>

#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace KogStreamer {

namespace {

const char *const gs_apSecretVariables[] = {
	"password",
	"cl_timeout_seed",
	"cl_run_on_join",
	"cl_kog_account_name",
	"cl_kog_device_name",
};

const char *const gs_apSecretCommands[] = {
	"login",
	"timeout",
	"save",
	"load",
	"code",
	"register",
	"rcon",
	"rcon_auth",
	"password",
	"cl_run_on_join",
	"cl_timeout_seed",
};

const char *const gs_apChatCommands[] = {"say", "say_team", "team"};

bool InList(const char *const *ppList, size_t Count, const char *pName)
{
	for(size_t i = 0; i < Count; ++i)
		if(str_comp_nocase(ppList[i], pName) == 0)
			return true;
	return false;
}

std::string Trim(const std::string &Text)
{
	size_t Begin = 0;
	size_t End = Text.size();
	while(Begin < End && (Text[Begin] == ' ' || Text[Begin] == '\t'))
		++Begin;
	while(End > Begin && (Text[End - 1] == ' ' || Text[End - 1] == '\t'))
		--End;
	return Text.substr(Begin, End - Begin);
}

// Splits at ; that is not inside quotes
std::vector<std::string> SplitStatements(const char *pLine)
{
	std::vector<std::string> vStatements;
	std::string Current;
	bool Quoted = false;
	for(const char *p = pLine; *p; ++p)
	{
		if(*p == '\\' && p[1] != '\0')
		{
			Current += *p;
			Current += *++p;
			continue;
		}
		if(*p == '"')
			Quoted = !Quoted;
		if(*p == ';' && !Quoted)
		{
			vStatements.push_back(Current);
			Current.clear();
			continue;
		}
		Current += *p;
	}
	vStatements.push_back(Current);
	return vStatements;
}

std::string MaskText(const std::string &Line, bool *pMasked, int Depth);

std::string MaskStatement(const std::string &Statement, bool *pMasked, int Depth)
{
	const std::string Text = Trim(Statement);
	size_t NameBegin = 0;
	while(NameBegin < Text.size() && Text[NameBegin] == '/')
		++NameBegin;
	size_t NameEnd = NameBegin;
	while(NameEnd < Text.size() && Text[NameEnd] != ' ' && Text[NameEnd] != '\t')
		++NameEnd;
	const std::string Name = Text.substr(NameBegin, NameEnd - NameBegin);
	const std::string Head = Text.substr(0, NameEnd);
	const std::string Rest = Trim(Text.substr(NameEnd));
	if(Rest.empty() || Depth > 4)
		return Text;

	if(IsSecretCommand(Name.c_str()))
	{
		*pMasked = true;
		return Head + " " + MASK;
	}

	if(InList(gs_apChatCommands, std::size(gs_apChatCommands), Name.c_str()))
	{
		const bool Quoted = Rest.size() >= 2 && Rest.front() == '"' && Rest.back() == '"';
		const std::string Inner = Quoted ? Rest.substr(1, Rest.size() - 2) : Rest;
		if(Inner.empty() || Inner[0] != '/') // only a chat command can hold a secret
			return Text;
		bool InnerMasked = false;
		const std::string Masked = MaskText(Inner, &InnerMasked, Depth + 1);
		if(!InnerMasked)
			return Text;
		*pMasked = true;
		return Head + (Quoted ? " \"" : " ") + Masked + (Quoted ? "\"" : "");
	}

	if(str_comp_nocase(Name.c_str(), "bind") == 0)
	{
		// bind <key> <command>: the command may hold a secret of its own
		const size_t KeyEnd = Rest.find_first_of(" \t");
		if(KeyEnd == std::string::npos)
			return Text;
		const std::string Command = Trim(Rest.substr(KeyEnd));
		const bool Quoted = Command.size() >= 2 && Command.front() == '"' && Command.back() == '"';
		bool InnerMasked = false;
		MaskText(Quoted ? Command.substr(1, Command.size() - 2) : Command, &InnerMasked, Depth + 1);
		if(!InnerMasked)
			return Text;
		*pMasked = true;
		return Head + " " + Rest.substr(0, KeyEnd) + " " + MASK;
	}
	return Text;
}

std::string MaskText(const std::string &Line, bool *pMasked, int Depth)
{
	std::string Result;
	bool First = true;
	for(const std::string &Statement : SplitStatements(Line.c_str()))
	{
		if(!First)
			Result += ";";
		First = false;
		bool StatementMasked = false;
		const std::string Masked = MaskStatement(Statement, &StatementMasked, Depth);
		if(StatementMasked)
		{
			*pMasked = true;
			Result += Masked;
		}
		else
			Result += Statement;
	}
	return Result;
}

} // namespace

bool On()
{
	return g_Config.m_ClKogStreamerMode != 0 || g_Config.m_ClStreamerMode != 0;
}

bool IsSecretVariable(const char *pName)
{
	return InList(gs_apSecretVariables, std::size(gs_apSecretVariables), pName);
}

bool IsSecretCommand(const char *pName)
{
	return InList(gs_apSecretCommands, std::size(gs_apSecretCommands), pName);
}

bool MaskCommandLine(char *pDst, size_t DstSize, const char *pLine)
{
	bool Masked = false;
	const std::string Result = MaskText(pLine, &Masked, 0);
	str_copy(pDst, Result.c_str(), DstSize);
	return Masked;
}

const char *ShownCommand(const char *pLine, char *pBuf, size_t BufSize)
{
	return On() && MaskCommandLine(pBuf, BufSize, pLine) ? pBuf : pLine;
}

const char *MaskPrivate(const char *pText)
{
	return On() ? PRIVATE_TEXT : pText;
}

} // namespace KogStreamer
