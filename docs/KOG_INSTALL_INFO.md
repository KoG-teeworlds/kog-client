# Install ID and client environment

KoG servers can ask this client for two things, in one message, only if you agreed:

1. an **install ID**: 128 random bits, made on the first start and kept in your client folder (`kog_share_id`, next to the other KoG files; it is not the staged-rollout value `kog_install_id` of the update check, which is never sent);
2. a few **coarse facts** about the client (the environment).

Staff use them as one piece of evidence, never alone, to link rule breakers who return under new names. Nothing here is needed to play, to keep scores or to log in.

## What is sent, exactly

| Field | Values |
| --- | --- |
| install ID | 16 random bytes; not derived from hardware, network or account |
| OS family | windows, macos, linux, android, ios, web, bsd, unknown |
| CPU type | x86_64, x86, arm64, arm, wasm, other |
| graphics vendor class | nvidia, amd, intel, apple, mobile, software, other, unknown (from the driver's vendor and renderer text; the text itself is not sent) |
| screen size class | up to 720p, 1080p, 1440p, 2160p, above (from the pixel count) |
| display scale class | 100, 150, 200, above (percent) |
| time zone | whole hours from UTC, -12 to 14 |
| language | the name of the selected language file in lower case, letters, `-` and `_` only, 15 characters at most |
| client build | the client version, for example `0.1.0` |
| settings hash | 16 bytes of SHA-256 over six settings: `gfx_fullscreen`, `gfx_vsync`, `gfx_fsaa_samples`, `snd_enable`, `cl_predict`, `cl_antiping` |

Never sent: paths, file or account names, your player name, serial numbers, MAC or IP addresses, network information, installed software, chat. Run `kog_share_info_show` in the console to see what this client would send right now.

## Your control

- The question is asked **once**, the first time you are in a game on a KoG server that offers this. The answer is **no** if you close the window.
- `kog_share_install_id 0|1` (also a checkbox in the KoG Client settings) turns sharing on or off at any time.
- **Replace the install ID** (button in the settings, or `kog_share_id_reset`) is always allowed. A server then sees a new install: this is expected, it is not an error and not a penalty.
- `kog_hello 0` (the default) keeps the whole KoG hello off: nothing is announced and this feature does nothing. This is the kill switch of the client side; the server has its own (`sv_kog_cap_install_info`).
- Vanilla DDNet and Teeworlds servers never see any of it: the message is sent only to a server listed for the KoG community that agreed to `install_info` (id 9) in the hello, never on a 0.7 connection or the dummy.

## Honest limits

Reinstalling to a fresh folder, replacing the ID or answering no gives an install without evidence; that is allowed and also what a rule breaker can do. The buckets are coarse on purpose: many players share each value. The settings hash and all buckets are self-reported by the client, so a modified client can lie; servers weigh them low.

## For developers

- Code: `src/engine/shared/kog_install_info.{h,cpp}` (ID, buckets, opt-in decision, wire encode and decode), `src/game/client/components/kog/kog_hello.*` (gathering and sending), `src/game/client/components/menus_kog_privacy.cpp` (question and settings), `src/engine/server/kog_install_signal.h` (server side parser stub: message to typed signals).
- Wire: `kog-install-info@kog.tw`, see the protocol note in the pull request; test vectors are embedded in `src/test/kog_install_info_test.cpp`.
- The hello is [KOG-HELLO.md](KOG-HELLO.md): feature `install_info` (id 9) is one line in `KOG_CAPABILITIES`; `CKogHello::OnServerHello` calls `EvaluateInstallInfo` once the server agreed.

Add a bucket field in three steps: append a value to its enum in `kog_install_info.h` (never renumber), extend `NUM` and the name table in `kog_install_signal.h`, add the case to `kog_install_info_test.cpp` and a vector to the protocol fixture. Add a field to the message: raise `REVISION`, append the field at the end, keep `Decode` accepting the older revision.
