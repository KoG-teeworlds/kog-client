// This file can be included several times.

#include <game/kog_version.h>

#ifndef MACRO_CONFIG_INT
#error "The config macros must be defined"
#define MACRO_CONFIG_INT(Tcme, ScriptName, Def, Min, Max, Save, Desc) ;
#define MACRO_CONFIG_COL(Tcme, ScriptName, Def, Save, Desc) ;
#define MACRO_CONFIG_STR(Tcme, ScriptName, Len, Def, Save, Desc) ;
#endif

MACRO_CONFIG_INT(KogHello, kog_hello, KOG_HELLO_DEFAULT, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tell KoG servers (only those listed for the KoG community) which KoG features this client supports, and use only what both sides have. Off: nothing is sent; stock behaviour")
MACRO_CONFIG_INT(KogShareInstallId, kog_share_install_id, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Share a random install ID and coarse environment buckets with KoG servers that ask for them (opt-in, off by default; see docs/KOG_INSTALL_INFO.md)")
MACRO_CONFIG_INT(KogShareAsked, kog_share_asked, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Set once the question about sharing was shown; the answer is kog_share_install_id")
MACRO_CONFIG_INT(KogInstallProof, kog_install_proof, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Let KoG servers check that this install holds its own key: shares a proof that this install holds its key, no hardware or personal data (off by default; no key is made while off)")
MACRO_CONFIG_INT(ClKogClientPass, cl_kog_client_pass, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Kill switch: tell KoG servers that agree to it the id of this install key when you hold a client pass, so they can ask for the proof before you join. The id is a hint, the server still asks for the proof. Off: nothing is announced; the hello is the same as without the feature")
MACRO_CONFIG_INT(ClKogPuzzle, cl_kog_puzzle, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Kill switch: solve the small puzzle that a KoG server may ask for while it is under attack (one hash loop on one thread, at most five seconds, never more than difficulty 24). Off: the client does not offer it; the server then lets it wait or play as it decides")
MACRO_CONFIG_INT(KogTelemetry, kog_telemetry, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Send client-side network statistics to servers that ask for them (opt-in, not implemented yet)")
MACRO_CONFIG_INT(KogCheckUpdates, kog_check_updates, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Look for a new version of this client on client.kog.tw (the manifest is signed; nothing is installed without asking)")
MACRO_CONFIG_INT(KogBackupAllConfig, kog_backup_all_config, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Kill switch: when the client version changes, back up every config file (also profiles, chat binds and the warlist) and keep only the last 3 copies of each. Off: only settings_ddnet.cfg and settings_tclient.cfg, all copies kept")
MACRO_CONFIG_STR(KogUpdateChannel, kog_update_channel, 16, KOG_CLIENT_CHANNEL, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Update channel: stable, canary or dev. Only set it here or in the settings, never from a server")
MACRO_CONFIG_STR(KogUpdateUrl, kog_update_url, 256, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Override the host of the update manifest (https only; empty = the built-in KoG address)")
MACRO_CONFIG_INT(KogShellDdnetProtocol, kog_shell_ddnet_protocol, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Windows: also register this client for ddnet:// links (0 = only kog://, so a DDNet install keeps its links; 1 = the old behaviour, this client takes ddnet:// from DDNet)")
MACRO_CONFIG_INT(KogMaster, kog_master, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Add the servers of the KoG master list to the server browser (the list is signed; off: only the DDNet list is used)")
MACRO_CONFIG_STR(KogMasterUrl, kog_master_url, 200, KOG_MASTER_URL_DEFAULT, CFGFLAG_CLIENT | CFGFLAG_SAVE, "URL of the signed KoG master list (https://*.kog.tw only). Empty = no KoG master list. The signature is always checked against the keys built into the client")
MACRO_CONFIG_INT(KogMasterDdnetFallback, kog_master_ddnet_fallback, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Keep the DDNet server list as a fallback for KoG servers (reserved: the DDNet list is always loaded in this version)")
MACRO_CONFIG_INT(KogMasterDns, kog_master_dns, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Look up master addresses in DNS (not implemented yet: the DNS lookup is not decided)")
MACRO_CONFIG_INT(ClKogLogin, cl_kog_login, KOG_LOGIN_DEFAULT, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Switch for Log in with KoG (browser login, device key). Off: no browser flow and no automatic login; the /login code still works")
MACRO_CONFIG_INT(ClKogLoginAnnounce, cl_kog_login_announce, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Tell the account server that a login is starting, before the browser opens, and show the two words that the browser page shows too. Off: the login is not announced, and the page warns about that")
MACRO_CONFIG_INT(ClKogPolicy, cl_kog_policy, KOG_POLICY_DEFAULT, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Read the signed policy of this channel (notices of an incident, builds that must be updated). Off: nothing is fetched and nothing is shown or blocked. A policy that cannot be fetched or checked never blocks anything")
MACRO_CONFIG_INT(ClKogAutoLogin, cl_kog_auto_login, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Prove this device to KoG servers when joining, only with a device key, to servers listed for the KoG community that agreed to it. Off: the client never answers a login challenge")
MACRO_CONFIG_INT(ClKogStreamerMode, cl_kog_streamer_mode, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Streamer mode: hide the password, the login key, the account and the device name in the menus, the console and the chat. Never prints a secret itself")
MACRO_CONFIG_INT(ClKogServerCert, cl_kog_server_cert, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Check the KoG certificate of a server before answering its login challenge, and fetch the signed trust list (revocations) for that, only when a login challenge is possible. Off: no check, no fetch, the server list alone decides")
MACRO_CONFIG_INT(ClKogRequireServerCert, cl_kog_require_server_cert, KOG_REQUIRE_CERT_DEFAULT, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Answer a login challenge only from a server that proves with a valid KoG certificate that KoG enrolled it. Off: a server without a certificate is still answered if it is listed for the KoG community; a certificate that is present but wrong is never answered")
MACRO_CONFIG_STR(ClKogTrustUrl, cl_kog_trust_url, 200, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Where to look first for the signed trust list (https, a *.kog.tw host; empty = the built-in addresses). It never changes which keys are trusted")
MACRO_CONFIG_STR(ClKogAccountUrl, cl_kog_account_url, 128, KOG_ACCOUNT_URL_DEFAULT, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Base URL of the KoG account server (https), for staging")
MACRO_CONFIG_STR(ClKogAccountExtraOrigins, cl_kog_account_extra_origins, 256, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Origins besides the account URL's own and *.kog.tw that its login description may name (https://host[:port], separated by spaces)")
MACRO_CONFIG_STR(ClKogDeviceName, cl_kog_device_name, 161, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Name of this device on your account, at most 40 characters (empty = KoG Client plus the system)")
MACRO_CONFIG_STR(ClKogAccountName, cl_kog_account_name, 64, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Account name shown in the settings after Log in with KoG (not a secret)")
MACRO_CONFIG_STR(KogInstallId, kog_install_id, 40, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Random value of this install that picks its place in a staged rollout. Never sent anywhere")
MACRO_CONFIG_INT(ClKogDdnetFiles, cl_kog_ddnet_files, KOG_DDNET_FILES_DEFAULT, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Also read skins, assets, maps and demos from the user folder of DDNet, which is never changed (from the next start). 0: only the folders of this client")
MACRO_CONFIG_INT(ClKogDefaultCommunity, cl_kog_default_community, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Select the KoG community in the server browser on the first start (0 = old default, DDNet). Players who already have a config are never changed")
MACRO_CONFIG_INT(ClKogTheme, cl_kog_theme, 3, 0, 4, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Look of the menus and the HUD: 0 = classic (as upstream), 1 = KoG dark, 2 = KoG light, 3 = KoG glass, 4 = high contrast (v2 look only)")
MACRO_CONFIG_INT(ClKogUiV2, cl_kog_ui_v2, -1, -1, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "The v2 look of the KoG menus (kill switch): -1 = on in canary and dev builds, off in stable, 0 = off, 1 = on")
MACRO_CONFIG_STR(ClKogThemeSeason, cl_kog_theme_season, 32, "auto", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Seasonal colours of the v2 look, as on the website: auto = by the date, off, or pin:<christmas|birthday|newyear|halloween>")
MACRO_CONFIG_INT(ClKogReduceMotion, cl_kog_reduce_motion, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "No transitions in the KoG look: panels and toasts appear at once")
