# KoG hello: which KoG features this client uses with a server

A KoG server can offer features that other servers do not have (today: proving your KoG account with the device key
when you join). Client and server first tell each other what they support and then use **only what both support**.
Everything else stays off, without an error and without a message to you. Servers that are not KoG servers are never
asked.

## What the client sends, and to whom

One message, `kog-client-hello@kog.tw`, right after the normal DDNet version report when you connect:

| Field | Meaning |
| --- | --- |
| revision | version of this layout, now `1`; a newer revision only adds fields at the end |
| ids | the numbers of the KoG features this client supports right now (at most 64) |
| build | the client version, for example `0.1.0` or `0.2.0-canary.57` |
| channel | `stable`, `canary` or `dev` |
| key id | optional, only with `client_pass` (id 11): 16 raw bytes, the first 16 bytes of SHA-256 of the install public key |

It contains no account name, no device id, no key, no address of yours and no random per-install value. (The id 9 only says that the client can send an install ID; the ID itself goes in a separate message, only after you said yes, see [KOG_INSTALL_INFO.md](KOG_INSTALL_INFO.md).) It is not
encrypted (the game connection is not), so treat the build and the channel as public.

**The client sends it only if all of these are true:**

1. `kog_hello` is on.
2. The server's address is listed for the `kog` community in the server list. A server cannot claim that for itself.
   Typing an address of a KoG server that the list does not show means no hello.
3. It is the main connection (not the dummy) and not a 0.7 connection.
4. The client has at least one feature to offer.

If one is false, nothing is sent, and the connection is exactly the one a stock DDNet client would make. A vanilla
server never sees a byte of it.

## Features

The numbers are written once and never reused. They are the same on every client and server.

| Id | Name | Offered when | What it enables |
| --- | --- | --- | --- |
| 1 | `client_login` | `cl_kog_login` and `cl_kog_auto_login` are on and this device has a key | the client may prove your account at join (see [LOGIN.md](LOGIN.md)) |
| 2 | `notices` | always | the server sends achievements, quests and maintenance as the message `kog-notice@kog.tw` instead of a chat line; the client shows a toast and writes the same text into the chat log (see [KOG-NOTICE.md](KOG-NOTICE.md)) |
| 4 | `client_attest` | the same as `client_login` | the client may answer a fresh challenge with the install key (see [CLIENT-ATTEST.md](CLIENT-ATTEST.md)) |
| 6 | `puzzle` | `cl_kog_puzzle` (on) | the client solves one small SHA-256 puzzle if the server asks while it is under pressure: one thread, at most 5 seconds, never above difficulty 24; the server only counts it for now (shadow). See `docs/protocol/connect-puzzle.md` in `kog-2.0-server` |
| 9 | `install_info` | the install ID file could be read or created | the client may send `kog-install-info@kog.tw` (a random install ID and coarse environment buckets), only if `kog_share_install_id` is on; the first time it asks you in a popup, default no. See [KOG_INSTALL_INFO.md](KOG_INSTALL_INFO.md) |
| 10 | `install_proof` | `kog_install_proof` (off) | the client may answer a fresh challenge with its own install key, see [INSTALL-PROOF.md](INSTALL-PROOF.md) |
| 11 | `client_pass` | `cl_kog_client_pass` (off), the account server says this key holds an active pass (see below), the key is usable and `client_attest` is offered | the key id follows the channel in the hello, so the server can ask for the attestation before you join. The id is a hint, the server still requires the proof. See the client pass design in `kog-2.0-server` (issue 520) |

The list is generated from one table in `src/engine/shared/kog_protocol.h` (`KOG_CAPABILITIES`); adding a feature is
one line there. A feature is offered only if its own settings are on.

## What the client does with the answer

The server answers once with `kog-server-hello@kog.tw`: its revision and the ids it agrees to. The client keeps the ids
that it also offered, for this connection only. Ids it does not know are ignored, a malformed answer counts as no
answer, only the first answer after a hello is read, and an answer without a hello is ignored. No answer means no
feature, and the game goes on as normal.

Features ask the component and never look at a version number: `GameClient()->m_KogHello.Has(EKogCap::CLIENT_LOGIN)`.
The join proof answers a challenge only if `client_login` was agreed in this connection (in addition to the checks in
[LOGIN.md](LOGIN.md)); without it the challenge, the proof and the result messages are never read or sent.

## How the client learns it holds a pass

With `cl_kog_client_pass` on and a usable device key, the client asks the account server once on the first frame, and again after the key is made, unlocked or removed: `GET /api/client/features`, signed with the device key (the same signed question as the tester upload, see [TESTER-UPLOAD.md](TESTER-UPLOAD.md)). The answer lists `client_pass` and its end (`client_pass.expires_at`, UTC) only when this key holds an active `vpn_allow` pass; nothing else of the pass is sent. There is no timer: a pass that ends is noticed by the clock, a pass that is revoked is noticed at the next start. An older server, a switched-off one, an error or an answer that cannot be read means no pass, and nothing is announced. This answer is a hint like the key id itself: the game server still asks for the key proof, and the backend decides. With the setting off the client sends no such request.

## Settings

| Setting | Default | Effect |
| --- | --- | --- |
| `cl_kog_client_pass` | off | Off: the key id is never announced; the hello is byte for byte the one without the feature |
| `kog_hello` | off in stable, on in canary and dev builds | Off: no hello is ever sent, the client behaves as a stock client towards every server |

Console: `kog_caps` prints what this client offers, whether a hello was sent and answered on this connection, and what
was agreed. `kog_version` prints the version.

## Tests

`src/test/kog_hello_test.cpp`: the table (ids unique, `client_login` is 1), the two message UUIDs, the bytes of a
hello (also with the key id, and byte identical with the setting off), only the offered ids are listed, long texts, every malformed answer, unknown ids and a newer revision, that a
server cannot enable what the client did not offer, and the decision to send (vanilla server, switch off, dummy, 0.7,
empty offer: nothing). The test of the join proof decision also checks that it needs the agreed feature. Not tested
automatically: the exchange with a running KoG server.

## See also

What the client can and cannot prove about itself, and the planned `client_attest` proof: [CLIENT-ATTESTATION.md](https://github.com/KoG-teeworlds/kog-2.0-server/blob/main/docs/CLIENT-ATTESTATION.md) in `kog-2.0-server` (design, not built).
