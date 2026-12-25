#include "kog_config_backup.h"

#include <base/io.h>
#include <base/str.h>

#include <engine/storage.h>

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <ctime>
#include <iterator>

namespace KogConfigBackup
{
namespace
{
	struct SDomain
	{
		const char *m_pFile;
		bool m_HasVars;
	};

	constexpr SDomain DOMAINS[] = {
#define CONFIG_DOMAIN(Name, ConfigPath, HasVars) {ConfigPath, HasVars},
#include <engine/shared/config_domains.h>
#undef CONFIG_DOMAIN
	};

	constexpr const char *INFIX = ".kog-";
	constexpr const char *SUFFIX = ".bak";

	struct SCopy
	{
		std::string m_Name;
		time_t m_Modified;
	};

	struct SListing
	{
		std::string m_Prefix;
		std::vector<SCopy> m_vCopies;
	};

	int CollectCopy(const CFsFileInfo *pInfo, int IsDir, int, void *pUser)
	{
		SListing *pListing = static_cast<SListing *>(pUser);
		const char *pName = pInfo->m_pName;
		if(!IsDir && str_startswith(pName, pListing->m_Prefix.c_str()) && str_endswith(pName, SUFFIX))
			pListing->m_vCopies.push_back({pName, pInfo->m_TimeModified});
		return 0;
	}

	bool WriteWhole(IStorage *pStorage, const char *pName, const void *pData, unsigned Length)
	{
		char aTmp[IO_MAX_PATH_LENGTH];
		str_format(aTmp, sizeof(aTmp), "%s.tmp", pName);
		IOHANDLE File = pStorage->OpenFile(aTmp, IOFLAG_WRITE, IStorage::TYPE_SAVE);
		if(!File)
			return false;
		bool Ok = io_write(File, pData, Length) == Length;
		Ok = io_sync(File) == 0 && Ok;
		Ok = io_close(File) == 0 && Ok;
		Ok = Ok && pStorage->RenameFile(aTmp, pName, IStorage::TYPE_SAVE);
		if(!Ok)
			(void)pStorage->RemoveFile(aTmp, IStorage::TYPE_SAVE);
		return Ok;
	}

	int Prune(IStorage *pStorage, const char *pFile, const char *pKeepName)
	{
		SListing Listing;
		Listing.m_Prefix = std::string(pFile) + INFIX;
		pStorage->ListDirectoryInfo(IStorage::TYPE_SAVE, "", CollectCopy, &Listing);
		std::erase_if(Listing.m_vCopies, [pKeepName](const SCopy &Copy) { return Copy.m_Name == pKeepName; });
		std::sort(Listing.m_vCopies.begin(), Listing.m_vCopies.end(), [](const SCopy &A, const SCopy &B) {
			return A.m_Modified != B.m_Modified ? A.m_Modified > B.m_Modified : A.m_Name > B.m_Name;
		});
		int Pruned = 0;
		for(size_t i = static_cast<size_t>(KEEP - 1); i < Listing.m_vCopies.size(); i++)
			Pruned += pStorage->RemoveFile(Listing.m_vCopies[i].m_Name.c_str(), IStorage::TYPE_SAVE) ? 1 : 0;
		return Pruned;
	}
} // namespace

std::vector<std::string> Files(bool All)
{
	std::vector<std::string> vFiles;
	for(const SDomain &Domain : DOMAINS)
	{
		if(All || Domain.m_HasVars)
			vFiles.emplace_back(Domain.m_pFile);
	}
	return vFiles;
}

SOutcome Run(IStorage *pStorage, const char *pVersion, bool All)
{
	SOutcome Outcome;
	for(const std::string &File : Files(All))
	{
		char aBackup[IO_MAX_PATH_LENGTH];
		str_format(aBackup, sizeof(aBackup), "%s%s%s%s", File.c_str(), INFIX, pVersion, SUFFIX);
		if(!pStorage->FileExists(aBackup, IStorage::TYPE_SAVE))
		{
			void *pData = nullptr;
			unsigned Length = 0;
			if(pStorage->ReadFile(File.c_str(), IStorage::TYPE_SAVE, &pData, &Length))
			{
				if(WriteWhole(pStorage, aBackup, pData, Length))
					Outcome.m_Written++;
				else
					Outcome.m_Failed++;
				free(pData);
			}
		}
		// the older copies pay for a new one only when it exists
		if(All && pStorage->FileExists(aBackup, IStorage::TYPE_SAVE))
			Outcome.m_Pruned += Prune(pStorage, File.c_str(), aBackup);
	}
	return Outcome;
}
}
