// UUID(name_in_code, name)
//
// When adding your own extended net messages, choose the name (third
// parameter) as `<name>@<domain>` where `<name>` is a name you can choose
// freely and `<domain>` is a domain you own. If you don't own a domain, try
// choosing a string that is not a domain and uniquely identifies you, e.g. use
// the name of the client/server you develop.
//
// Example:
//
// 1) `i-unfreeze-you@ddnet.org`
// 2) `creeper@minetee`
//
// The first example applies if you own the `ddnet.org` domain, that is, if you
// are adding this message on behalf of the DDNet team.
//
// The second example shows how you could add a message if you don't own a
// domain, but need a message for your minetee client/server.

// This file can be included several times.

#ifndef UUID
// This helps IDEs properly syntax highlight the uses of the macro below.
#define UUID(Id, Name)
#endif

UUID(NETMSG_WHATIS, "what-is@ddnet.tw")
UUID(NETMSG_ITIS, "it-is@ddnet.tw")
UUID(NETMSG_IDONTKNOW, "i-dont-know@ddnet.tw")

UUID(NETMSG_RCONTYPE, "rcon-type@ddnet.tw")
UUID(NETMSG_MAP_DETAILS, "map-details@ddnet.tw")
UUID(NETMSG_CAPABILITIES, "capabilities@ddnet.tw")
UUID(NETMSG_CLIENTVER, "clientver@ddnet.tw")
UUID(NETMSG_PINGEX, "ping@ddnet.tw")
UUID(NETMSG_PONGEX, "pong@ddnet.tw")
UUID(NETMSG_CHECKSUM_REQUEST, "checksum-request@ddnet.tw")
UUID(NETMSG_CHECKSUM_RESPONSE, "checksum-response@ddnet.tw")
UUID(NETMSG_CHECKSUM_ERROR, "checksum-error@ddnet.tw")
UUID(NETMSG_REDIRECT, "redirect@ddnet.org")
UUID(NETMSG_RCON_CMD_GROUP_START, "rcon-cmd-group-start@ddnet.org")
UUID(NETMSG_RCON_CMD_GROUP_END, "rcon-cmd-group-end@ddnet.org")
UUID(NETMSG_MAP_RELOAD, "map-reload@ddnet.org")
UUID(NETMSG_RECONNECT, "reconnect@ddnet.org")
UUID(NETMSG_MAPLIST_ADD, "sv-maplist-add@ddnet.org")
UUID(NETMSG_MAPLIST_GROUP_START, "sv-maplist-start@ddnet.org")
UUID(NETMSG_MAPLIST_GROUP_END, "sv-maplist-end@ddnet.org")

// KoG, only between a KoG client and a KoG server (docs/KOG-HELLO.md)
UUID(NETMSG_KOG_CLIENT_HELLO, "kog-client-hello@kog.tw")
UUID(NETMSG_KOG_SERVER_HELLO, "kog-server-hello@kog.tw")

// KoG connect puzzle, only after puzzle was agreed (docs/protocol/connect-puzzle.md of the server)
UUID(NETMSG_KOG_PUZZLE, "kog-puzzle@kog.tw")
UUID(NETMSG_KOG_PUZZLE_SOLUTION, "kog-puzzle-solution@kog.tw")

// The login with the device key, only after client_login was agreed (docs/LOGIN.md)
UUID(NETMSG_KOG_LOGIN_CHALLENGE, "kog-login-challenge@kog.tw")
UUID(NETMSG_KOG_LOGIN_PROOF, "kog-login-proof@kog.tw")
UUID(NETMSG_KOG_LOGIN_RESULT, "kog-login-result@kog.tw")
// KoG notice, only after notices was agreed (docs/KOG-NOTICE.md)
UUID(NETMSG_KOG_NOTICE, "kog-notice@kog.tw")
UUID(NETMSG_KOG_ATTEST_CHALLENGE, "kog-attest-challenge@kog.tw")
UUID(NETMSG_KOG_ATTEST_RESPONSE, "kog-attest-response@kog.tw")
// KoG install ID and coarse client environment, only after install_info was agreed and the player said yes (docs/KOG_INSTALL_INFO.md)
UUID(NETMSG_KOG_INSTALL_INFO, "kog-install-info@kog.tw")
// The install key signs a challenge, only after the player turned kog_install_proof on and install_proof was agreed (docs/INSTALL-PROOF.md)
UUID(NETMSG_KOG_INSTALL_PROOF_CHALLENGE, "kog-install-proof-challenge@kog.tw")
UUID(NETMSG_KOG_INSTALL_PROOF, "kog-install-proof@kog.tw")
