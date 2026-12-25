#ifndef GAME_KOG_VERSION_H
#define GAME_KOG_VERSION_H

// Placeholder brand: the only place to rename it. Must not be "TClient" or "DDNet" (zlib condition 2).
#define KOG_CLIENT_NAME "KoG Client"
#define KOG_CLIENT_EXECUTABLE "KoG-Client"
#define KOG_STORAGE_NAME "KoG-Client"

// CMakeLists.txt reads the base version from this line and adds -canary.N or -dev.N for those channels
#ifndef KOG_CLIENT_VERSION
#define KOG_CLIENT_VERSION "0.1.0"
#endif

// The short form a player reads and pastes into a report, as a literal so that log and crash texts can concatenate it
#define KOG_VERSION_DISPLAY "KoG " KOG_CLIENT_VERSION

#ifndef KOG_CLIENT_CHANNEL
#define KOG_CLIENT_CHANNEL "stable"
#endif

// Log in with KoG is on by default in canary and dev builds only (CMake sets it)
#ifndef KOG_LOGIN_DEFAULT
#define KOG_LOGIN_DEFAULT 0
#endif

// The signed list of the KoG master. Empty = the client does not ask for one. Set it to the master address of the channel
// (src/engine/client/kog_master_pubkey.h) when that master is deployed and its root keys are in that header
#ifndef KOG_MASTER_URL_DEFAULT
#define KOG_MASTER_URL_DEFAULT ""
#endif

// Reading the signed client policy is on by default in canary and dev builds only (CMake sets it)
#ifndef KOG_POLICY_DEFAULT
#define KOG_POLICY_DEFAULT 0
#endif

// Requiring a KoG certificate before answering a login challenge is on by default in canary and dev builds only (CMake sets it)
#ifndef KOG_REQUIRE_CERT_DEFAULT
#define KOG_REQUIRE_CERT_DEFAULT 0
#endif

// The KoG hello (announce capabilities to KoG servers) is on by default in canary and dev builds only (CMake sets it)
#ifndef KOG_HELLO_DEFAULT
#define KOG_HELLO_DEFAULT 0
#endif

// Canary and dev builds (CMake sets it)
#ifndef KOG_PRERELEASE_BUILD
#define KOG_PRERELEASE_BUILD 0
#endif

// TEMPORARY: until the canary servers are online, canary and dev builds use the dev environment. Account, master and trust
// list all derive from this one name. To undo it, put "canary.kog.tw" here.
#define KOG_PRERELEASE_HOST "dev.kog.tw"

#if KOG_PRERELEASE_BUILD
#define KOG_ACCOUNT_URL_DEFAULT "https://" KOG_PRERELEASE_HOST
#define KOG_MASTER_HOST "master." KOG_PRERELEASE_HOST
#else
#define KOG_ACCOUNT_URL_DEFAULT "https://kog.tw"
#define KOG_MASTER_HOST "master.kog.tw"
#endif

// The upstream versions are the constants of version.h, never typed a second time (docs/VERSIONS.md)
#define KOG_BASED_ON_TCLIENT TCLIENT_VERSION
#define KOG_BASED_ON_DDNET GAME_RELEASE_VERSION

#define KOG_HOME_URL "https://kog.tw/"
#define KOG_WEBSITE_URL "https://client.kog.tw/"
#define KOG_REPOSITORY_URL "https://github.com/KoG-teeworlds/kog-client"
#define KOG_ISSUES_URL KOG_REPOSITORY_URL "/issues"
#define KOG_UPSTREAM_TCLIENT_URL "https://github.com/TaterClient/TClient"

#define KOG_UPDATE_BASE_URL "https://client.kog.tw"
#define KOG_UPDATE_FALLBACK_URL "https://raw.githubusercontent.com/KoG-teeworlds/kog-client-updates/published"

#endif
