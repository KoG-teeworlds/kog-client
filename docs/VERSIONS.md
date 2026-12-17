# Versions: one source of truth

The client has three version numbers and they are typed once each.

| What | Where it is typed | How code reads it |
| --- | --- | --- |
| KoG client, `0.1.0` (CMake adds `-canary.N` or `-dev.N` for those channels) | `KOG_CLIENT_VERSION` in `src/game/kog_version.h` | `KogBuild::VERSION`, `KogBuild::DISPLAY` ("KoG 0.1.0-canary.68") in `src/game/kog_build.h` |
| DDNet base, `20.1` | `GAME_RELEASE_VERSION_INTERNAL` in `src/game/version.h` (upstream's constant) | `KogBuild::BASE_DDNET`; `KOG_BASED_ON_DDNET` is that macro, not a copy |
| TClient base, `10.9.0` | `TCLIENT_VERSION` in `src/game/version.h` | `KogBuild::BASE_TCLIENT`; `KOG_BASED_ON_TCLIENT` is that macro |

`scripts/kog/test_brand.py` (class `VersionSingleSource`) fails when one of these numbers appears in a second string literal in `src/`. `src/test/kog_build_test.cpp` parses the version of the build, checks that its suffix matches the channel, and pins the strings of the handshake.

## Where a version is shown or sent (inventory)

| Place | What | Source |
| --- | --- | --- |
| Start page footer | DDNet `GAME_RELEASE_VERSION` and "KoG Client x" | `menus_start.cpp` `RenderStartFooter` |
| Console banner | `v` + `GAME_VERSION` and the client name and version | `console.cpp` |
| Settings, KoG tab and update box | name, version, channel | `menus_settings_ddnet.cpp`, `menus_settings.cpp` |
| Update dialog | version, channel, size of the update | `menus_start.cpp` |
| Window title | `KOG_CLIENT_NAME` | `graphics_threaded.cpp` |
| HTTP user agent | `DDNet <version>` and `KoG-Client/<version>` | `engine/http.cpp` |
| Wire: connection handshake | `GAME_VERSION` ("0.6, 20.1"), `GAME_NETVERSION`, `GAME_NETVERSION7`, `CLIENT_VERSION7`. Vanilla servers compare them; never changed by a KoG version | `game/version.h`, `gameclient.cpp`, `client.cpp` |
| Wire: DDNet version extension | `m_aDDNetVersionStr`: client name, KoG version, commit | `gameclient.cpp` |
| KoG hello and user agent to KoG services | KoG version, channel, based-on versions | `kog_hello.cpp`, `kog_trust.cpp` |
| Updater | the KoG version against the signed manifest, rollback and config backup | `engine/client/updater.cpp`, `engine/shared/kog_update.cpp` |
| Info and master requests | `GAME_RELEASE_VERSION` (DDNet's info service), commit, user data | `client.cpp` |

The policy and the website check of the minimum client version are server and website side; the client sends its version in the hello and the user agent and does not decide.
