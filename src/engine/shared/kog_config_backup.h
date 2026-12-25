#ifndef ENGINE_SHARED_KOG_CONFIG_BACKUP_H
#define ENGINE_SHARED_KOG_CONFIG_BACKUP_H

#include <string>
#include <vector>

class IStorage;

// The copy of the config files that is made when the client version changes: <file>.kog-<version>.bak in the save folder
namespace KogConfigBackup
{
// The newest copies of one file that stay, the one just made included
constexpr int KEEP = 3;

struct SOutcome
{
	int m_Written = 0;
	int m_Failed = 0;
	int m_Pruned = 0;
};

// Every config file of config_domains.h, or only the ones that hold variables (what the client did before this existed)
std::vector<std::string> Files(bool All);

// A copy is written next to its name and renamed when whole, so a full disk never leaves a short one. With All, copies
// beyond KEEP of each file are removed, oldest first.
SOutcome Run(IStorage *pStorage, const char *pVersion, bool All);
}

#endif
