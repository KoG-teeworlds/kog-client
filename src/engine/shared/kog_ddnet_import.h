#ifndef ENGINE_SHARED_KOG_DDNET_IMPORT_H
#define ENGINE_SHARED_KOG_DDNET_IMPORT_H

#include <functional>

class IStorage;

// The settings of the user folder of DDNet, taken over by this client on request (kog_import_ddnet, docs/DDNET-FILES.md).
// On a first start nothing of this is needed: the settings files are then found in the DDNet folder by the normal search.
namespace KogDdnetImport
{
	// Each settings file of this client is copied to <name> + BACKUP_SUFFIX before an import changes it, once: a second
	// import keeps the first copy.
	inline constexpr const char *BACKUP_SUFFIX = ".before-ddnet-import";

	// Runs a settings file from the given storage type, as the console's exec does; true when it was read.
	using FExecuteFile = std::function<bool(const char *pFilename, int StorageType)>;
	// Runs one console line.
	using FExecuteLine = std::function<void(const char *pLine)>;
	// Saves the settings of this client; true on success.
	using FSave = std::function<bool()>;

	// Runs the settings files of the DDNet folder over the current settings, then saves. Files with variables
	// (settings_ddnet.cfg, settings_tclient.cfg) are applied over the current values, so what DDNet does not set (the KoG
	// settings among them) stays. Of the list files (profiles, chat binds, war list) only the lines that this client's file
	// does not have already are run, so nothing is listed twice and nothing of either list is lost. A file whose copy cannot
	// be made is not imported. Returns the number of files imported, or -1 when there is no DDNet folder.
	int Run(IStorage *pStorage, const FExecuteFile &ExecuteFile, const FExecuteLine &ExecuteLine, const FSave &Save);
} // namespace KogDdnetImport

#endif
