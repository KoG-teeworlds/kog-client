#ifndef ENGINE_SHARED_KOG_INSTALL_KEY_H
#define ENGINE_SHARED_KOG_INSTALL_KEY_H

#include <cstdint>

// The install key: a random Ed25519 seed in its own file in the save folder, mode 0600 where the system has modes. It is
// not the device key of the account (docs/LOGIN.md): it exists without an account, only for a player who turned
// kog_install_proof on, and is made when the first challenge is answered, not before. Never sent, never logged.
// See docs/INSTALL-PROOF.md.
namespace KogInstallKey {

constexpr const char *FILENAME = "kog_install.key";
constexpr int SEED_SIZE = 32;

enum class EResult
{
	LOADED,
	CREATED,
	FAILED, // a file that is there and cannot be read is left alone: Remove it first
};

// Reads the seed, or makes a new one if there is no file
EResult LoadOrCreate(const char *pPath, uint8_t (&aSeed)[SEED_SIZE]);
bool Exists(const char *pPath);
bool Remove(const char *pPath);

}

#endif
