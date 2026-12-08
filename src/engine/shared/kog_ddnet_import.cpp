#include "kog_ddnet_import.h"

#include <base/io.h>
#include <base/log.h>
#include <base/str.h>

#include <engine/storage.h>

#include <cstdlib>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
	class CSettingsFile
	{
	public:
		const char *m_pFilename;
		bool m_HasVars;
	};

	constexpr CSettingsFile SETTINGS_FILES[] = {
#define CONFIG_DOMAIN(Name, ConfigPath, HasVars) {ConfigPath, HasVars},
#include <engine/shared/config_domains.h>
#undef CONFIG_DOMAIN
	};

	// The lines of a file without line ends and trailing blanks, empty lines left out; nothing when it cannot be read.
	std::vector<std::string> ReadLines(IStorage *pStorage, const char *pFilename, int Type)
	{
		std::vector<std::string> vLines;
		char *pText = pStorage->ReadFileStr(pFilename, Type);
		if(!pText)
			return vLines;
		const char *pLine = pText;
		while(true)
		{
			const char *pNewline = str_find(pLine, "\n");
			std::string Line = pNewline ? std::string(pLine, pNewline) : std::string(pLine);
			while(!Line.empty() && (Line.back() == '\r' || Line.back() == ' ' || Line.back() == '\t'))
				Line.pop_back();
			if(!Line.empty())
				vLines.push_back(std::move(Line));
			if(!pNewline)
				break;
			pLine = pNewline + 1;
		}
		free(pText);
		return vLines;
	}

	// The lines of a list file of DDNet that this client's file does not have, each once, in the order of DDNet's file.
	std::vector<std::string> NewListLines(IStorage *pStorage, const char *pFilename, int DDNetPath)
	{
		const std::vector<std::string> vOwn = ReadLines(pStorage, pFilename, IStorage::TYPE_SAVE);
		std::unordered_set<std::string> Known(vOwn.begin(), vOwn.end());
		std::vector<std::string> vNew;
		for(std::string &Line : ReadLines(pStorage, pFilename, DDNetPath))
		{
			if(Known.insert(Line).second)
				vNew.push_back(std::move(Line));
		}
		return vNew;
	}

	bool KeepCopy(IStorage *pStorage, const char *pFilename)
	{
		char aBackup[IO_MAX_PATH_LENGTH];
		str_format(aBackup, sizeof(aBackup), "%s%s", pFilename, KogDdnetImport::BACKUP_SUFFIX);
		if(!pStorage->FileExists(pFilename, IStorage::TYPE_SAVE) || pStorage->FileExists(aBackup, IStorage::TYPE_SAVE))
			return true;
		void *pData = nullptr;
		unsigned Size = 0;
		if(!pStorage->ReadFile(pFilename, IStorage::TYPE_SAVE, &pData, &Size))
			return false;
		IOHANDLE File = pStorage->OpenFile(aBackup, IOFLAG_WRITE, IStorage::TYPE_SAVE);
		bool Written = File != nullptr && io_write(File, pData, Size) == Size;
		if(File != nullptr)
			Written = io_close(File) == 0 && Written;
		free(pData);
		if(!Written)
			pStorage->RemoveFile(aBackup, IStorage::TYPE_SAVE);
		return Written;
	}
} // namespace

int KogDdnetImport::Run(IStorage *pStorage, const FExecuteFile &ExecuteFile, const FExecuteLine &ExecuteLine, const FSave &Save)
{
	const int DDNetPath = pStorage->DDNetPath();
	if(DDNetPath < 0)
	{
		log_error("kog", "there is no DDNet folder to import settings from, or cl_kog_ddnet_files is 0 (set it to 1 and restart first)");
		return -1;
	}
	int Imported = 0;
	for(const CSettingsFile &File : SETTINGS_FILES)
	{
		if(!pStorage->FileExists(File.m_pFilename, DDNetPath))
			continue;
		const std::vector<std::string> vNewLines = File.m_HasVars ? std::vector<std::string>() : NewListLines(pStorage, File.m_pFilename, DDNetPath);
		if(!File.m_HasVars && vNewLines.empty())
		{
			log_info("kog", "%s of DDNet has nothing that this client's does not have", File.m_pFilename);
			continue;
		}
		if(!KeepCopy(pStorage, File.m_pFilename))
		{
			log_error("kog", "could not copy %s to %s%s, so it was not imported", File.m_pFilename, File.m_pFilename, BACKUP_SUFFIX);
			continue;
		}
		if(File.m_HasVars)
		{
			if(!ExecuteFile(File.m_pFilename, DDNetPath))
				continue;
			log_info("kog", "imported %s from DDNet", File.m_pFilename);
		}
		else
		{
			for(const std::string &Line : vNewLines)
				ExecuteLine(Line.c_str());
			log_info("kog", "imported %d lines of %s from DDNet", static_cast<int>(vNewLines.size()), File.m_pFilename);
		}
		Imported++;
	}
	if(Imported > 0 && !Save())
		log_error("kog", "the imported settings could not be saved");
	log_info("kog", "imported %d settings files from DDNet; the files they replaced end in %s", Imported, BACKUP_SUFFIX);
	return Imported;
}
