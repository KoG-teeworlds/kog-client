# Fuzzing and hostile-input inventory

The client reads bytes from places it does not control. This page lists each of them, ranked by how exposed it is,
and says which are fuzz targets and which are covered by other tests. It is the plan for the fuzz targets; a row
turns from "planned" to "target" when the target is in `src/test/fuzz/`.

## Attack model

1. **A malicious or broken game server**, joined by a normal player (a server list entry, a typed address, a friend's
   invite). It controls every byte after the connection token.
2. **A malicious or broken web response**: master list, trust list, update manifest, login endpoints, the DDNet info
   file, map and skin hosts (they are configurable and some are served from a community's own host).
3. **Hostile content files** that a player is tricked into opening or that arrive by download: maps, demos, skin PNGs,
   imported config files, key files.

Out of scope here: a local attacker who already runs code as the player.

## Inventory, by exposure

Exposure: **A** = reachable by just joining a server or by one web response, no click needed. **B** = needs one
ordinary action (join a given map, watch a demo). **C** = needs a file placed by the player.

| # | Input | Code | Exposure | Status |
| --- | --- | --- | --- | --- |
| 1 | Packet header, connless packets, control messages, token handshake | `engine/shared/network*.cpp`, `huffman.cpp` | A | target `net_packet` (shared with the server) |
| 2 | Huffman decompress of every packet | `engine/shared/huffman.cpp` | A | target `net_packet` (decompress and a round trip) (shared), `huffman_test` |
| 3 | Chunk headers and sequence numbers, resend, vital chunk queue | `engine/shared/network_conn.cpp`, `network.cpp` | A | planned (shared); break-it harness |
| 4 | Message unpack: ints, strings, raw data (`CUnpacker`), extended UUID messages | `engine/shared/packer.cpp`, `protocol_ex.cpp`, `uuid_manager.cpp` | A | target `packer` (shared), `packer_test` |
| 5 | Snapshot parts, assemble, delta unpack, item validation, int compression | `engine/shared/snapshot.cpp`, `compression.cpp`, `client.cpp` | A | target `snapshot` (delta unpack and validation; shared), `snapshot_test`, `compression_test` |
| 6 | 0.7 translation of messages and snapshots | `sixup_translate_*.cpp`, `protocolglue.cpp` | A | planned |
| 7 | KoG messages: `kog-server-hello`, login challenge and result, attest challenge, `kog-notice` | `engine/shared/kog_hello.cpp`, `kog_login_wire.cpp`, `kog_attest.cpp`, `kog_notice_wire.cpp` | A | target `kog_wire` |
| 8 | Certificate chain in a login challenge (node and server certificate, signature) | `engine/shared/kog_trust.cpp` | A | target `kog_trust` (parsers; signatures do not verify with a throwaway anchor); chain tricks in the break-it harness |
| 9 | Server info (connless, 0.6 and 0.7), server list entries, quest and notice text | `serverinfo.cpp`, `kog_quests.h`, `kog_notices.h` | A | planned |
| 10 | Chat, broadcast, motd, server-sent console lines and `ClientRcon` output (UTF-8, huge strings, format strings) | `base/str.cpp`, `game/client/components/*` | A | planned (`str_*` text targets) |
| 11 | Map download: name, size, chunks, SHA256 and CRC, the HTTP map host | `engine/client/client.cpp` (`MapChange`, `MapData`), `engine/http.cpp` | A | break-it test (name, endless download, size) |
| 12 | Skin and asset downloads by name, PNG decode | `game/client/components/skins.cpp`, `engine/gfx/image_loader.cpp`, `graphics_threaded.cpp` | A | planned (PNG decode), path test |
| 13 | Master list (signed), trust list (signed), update manifest and signatures | `kog_master.cpp`, `kog_master_list.cpp`, `kog_trust.cpp`, `kog_update.cpp` | A | targets `kog_master`, `kog_update`, `kog_trust`; all have unit tests with vectors |
| 13b | The signed client policy: the strict reader, a whole document, a payload signed with throwaway keys (record fields and caps) | `engine/shared/kog_policy_json.cpp`, `kog_policy_doc.cpp` | A | target `kog_policy` (seeds from the protocol vector), `kog_policy_json_test`, `kog_policy_doc_test` |
| 14 | DDNet info and community JSON, server browser HTTP lists | `engine/shared/json.cpp`, `client.cpp`, `serverbrowser_http.cpp` | A | target `json` |
| 15 | Login HTTP answers and the local loopback callback request | `kog_login.cpp` (`ParseCallback`, `ClassifyRegisterAnswer`, `Base64UrlDecode`, `UrlDecode`) | A (callback: any local page) | target `kog_login` |
| 16 | Updater: manifest paths, hashes, file sizes, rename, rollback and failsafe state | `engine/client/updater.cpp`, `kog_update.cpp`, `kog_failsafe.cpp` | A | updater tests (bad signature, downgrade, path, size) |
| 17 | Map file: datafile header, item and data tables, tile layers, images, envelopes, sounds (Ogg/Opus) | `engine/shared/datafile.cpp`, `map.cpp`, `game/mapitems.*`, `game/client/components/maplayers.cpp`, `engine/client/sound.cpp` | B | target `map` (shared), `datafile_test` |
| 18 | Demo file: header, chunks, snapshot and message replay, timeline markers | `engine/shared/demo.cpp` | B | target `demo` |
| 19 | Ghost files | `engine/client/ghost.cpp` | C | planned |
| 20 | Config and console: command line parsing, `exec`, config import, rcon commands | `engine/shared/console.cpp`, `config.cpp`, `linereader.cpp` | B | planned (`console_parse`) |
| 21 | Key file and keystore (device key, passphrase wrap) | `kog_keyfile.cpp`, `engine/client/kog_keystore.cpp`, `kog_login.cpp` (`DecodeKey`) | C | `DecodeKey` in target `kog_login`; the key file is planned; `kog_keyfile_test` |
| 22 | Streamer-mode filter and secret masking of console lines | `kog_streamer.cpp` | B | target `kog_text` |
| 23 | Process spawn and open-URL calls | `os_open_link` (`client.cpp` for links from the server and the website), `base/process.cpp`, `Restart()` | B | review below; no shell is used for links |
| 24 | Favorites, friends, ping cache, saved lists | `favorites.cpp`, `friends.cpp`, `serverbrowser_ping_cache.cpp` | C | low priority |
| 25 | Skin 0.7 parts, sprites and sound files from `data/` | `skins7.cpp`, `sound.cpp` | C | covered by 12 and 17 |

## What is shared with the server

`kog-2.0-server` is a DDNet 18.9.1 fork and the client is a DDNet/T-Client fork; the files in `engine/shared` come
from the same origin but have diverged. Rows 1 to 6, 17 and 18 (network, huffman, packer, snapshot, compression,
datafile, demo, json) are the same code in spirit: a bug found in the client has to be looked up in the server
checkout, and the other way round. Rows 7 to 16 and 21 to 22 are client only.

## Order of work

1. Cheap pure parsers with no state, many already unit tested: rows 7, 8, 13, 14, 15, 22, 21 (`DecodeKey`, key file).
2. Network input: rows 2, 4, 5, then 1 and 3 with a loopback harness.
3. Files: rows 17, 18, 12.
4. Break-it tests (a scripted fake server, path traversal, updater) for 11, 16 and the hostile sequences that need state.

## Running

```
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DDEV=ON -DKOG_FUZZ=ON
cmake --build build --target kog_fuzz
scripts/kog/fuzz.sh build 60 fuzz-work          # 60 seconds per target; corpus and crashes land in fuzz-work/
```

This is meant for CI (`.github/workflows/kog-fuzz.yml`): a 45 second smoke per target on pull requests that touch a
parser, 5 minutes per target every night with the corpus cached, and the crashes with a minimised reproducer as the
artifact `fuzz-crashes`. The switch is the repository variable `KOG_CI_FUZZ` (the flag `kog.ci.fuzz`): `off` skips both.
Seeds are in `src/test/fuzz/corpus/<target>/`: the first byte of an input picks the function, the rest is its input.

## Rules for the targets

- One target per parser, in `src/test/fuzz/`, built only with `-DKOG_FUZZ=ON` (clang, libFuzzer, ASan and UBSan). Never
  part of a release build, and the option refuses to configure a non-clang compiler.
- Seed corpora are small and hand made (test vectors from the unit tests and the protocol repository), no captured
  traffic and no real keys or tokens.
- Dictionaries for the packet and JSON formats.
- CI: a short smoke (30 to 60 seconds per target) on pull requests that touch a parser, a bounded nightly run on the
  heavy lane with the corpus cached. Crashes are uploaded as artifacts with the minimised reproducer. Both jobs sit
  behind the CI kill switches described in `docs/FEATURE-SWITCHES.md` of `infra-github`.
- Every crash, hang or out-of-memory found gets its own small pull request with a regression test. Security relevant
  ones are described as a plain bug in public text.

## Notes from reading the code (not yet verified by a fuzzer)

- Map and skin download names are checked with `str_valid_filename` (client.cpp, `skin.cpp`) before they become a path,
  which rejects separators, `:`, control characters and the usual Windows reserved names; the break-it test keeps it
  that way and adds symlink and overwrite cases.
- Update manifest paths go through `KogUpdate::IsAllowedPath` (only `data/`, a small character set, no leading dot in a
  component, forbidden extensions). The manifest must carry both signatures before any path is looked at.
- Skin downloads have a 10 MiB response cap; the map download size comes from the server and must be capped by a typed
  constant (planned with row 11).
