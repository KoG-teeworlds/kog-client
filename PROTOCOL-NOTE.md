# Wire format: `kog-install-info@kog.tw`

Proposal for the protocol repository. Builds on the hello of `docs/protocol/capability-negotiation.md`.

## Capability
Add to `client-features/features.yaml` (the file raises `version` by one, then regenerate `client-features/generated/`):

    install_info:
      wire: 9
      transport: game_hello
      kind: boolean
      status: active
      authority: announcement
      who: every client that announced it and whose player said yes
      default: withheld
      kill_switch: {flag: kog.cap.install_info, setting: sv_kog_cap_install_info}
      vanilla: {fallback: none, text: "Nothing is asked. The player is treated as before."}
      since: {client: null, server: null}
      deprecation: null
      doc: docs/protocol/install-info.md

The server lists id 9 in its hello only if its switch is on. The client sends the message only if the server hello lists 9, `kog_hello` is on, the player agreed, and the connection is not 0.7. The client announces 9 in its hello as "can send" (offered when the install ID file is readable); it sends only after the player said yes. Ids taken in kog-client main (cdf0925): 1 client_login, 2 notices, 4 client_attest, 6 puzzle; in the registry 3 reserved, 5 polls, 7 and 8 account_api. 9 is the next free id.

## Message (client to server, vital, extended message)
Message id varint `1` (system), then the 16 bytes of the uuid of the name `kog-install-info@kog.tw` (`c5e541f0ef893306a84de06b4faf93a5`, name-based uuid v3 of the Teeworlds namespace), then the Teeworlds packer fields:

    int revision            = 1
    int parts               bit0 install_id, bit1 client_env; other bits and 0 are invalid
    [raw 16] install_id     if bit0; all-zero is invalid
    if bit1:
      int os                0 unknown, 1 windows, 2 macos, 3 linux, 4 android, 5 ios, 6 web, 7 bsd
      int cpu               0 unknown, 1 x86_64, 2 x86, 3 arm64, 4 arm, 5 wasm, 6 other
      int gpu               0 unknown, 1 nvidia, 2 amd, 3 intel, 4 apple, 5 mobile, 6 software, 7 other
      int resolution        0 unknown, 1 up to 720p, 2 1080p, 3 1440p, 4 2160p, 5 above
      int ui_scale          0 unknown, 1 100, 2 150, 3 200, 4 above
      int utc_offset_hours  -12 to 14
      string locale         [a-z_-], at most 15 bytes
      string build          [0-9A-Za-z.+_-], at most 31 bytes
      raw 16 settings_hash  first 16 bytes of SHA-256 of "name=value\n" lines of the six allow-listed settings

Rules: one message per connection (a second is ignored); a message that does not parse or has a value out of range is dropped without an error to the client; trailing bytes are ignored so later revisions can append; an unknown revision is dropped. Test vectors: `fixtures/kog-install-info.json` in this overlay, to be copied to `test_vectors/kog-install-info.json`; the client test embeds the same hex.

## Server side
`src/engine/server/kog_install_signal.h` (in the client tree, like the other shared server code) decodes with `KogInstallInfo::Decode` and turns the message into at most two signals of the shared signal event (`tw.kog.signal.install_id.v1`, `tw.kog.signal.client_env.v1`): `value` = HMAC-SHA256 with the per-deployment secret over the canonical string, truncated to 16 bytes, base64url; `parts` = the closed words of the environment; quality 90 and 60; ttl_days 180 and 90. The stub stops at `ISink`: a later PR implements the sink on the bus (outbox) and calls `CReceiver::OnMessage` from the extended message handler and `Forget` when a client slot is freed. The raw install id never leaves the game server process.

## What the protocol repository needs
1. `client-features/features.yaml`: the entry above (+ regenerate C++, PHP, Python, JSON, Markdown).
2. `docs/protocol/install-info.md` (this note) and `test_vectors/kog-install-info.json`; `scripts/test_client_features.py` case for id 9.
3. `bus/producers.yaml` and `events/nats.yaml`: the two types `tw.kog.signal.install_id.v1` and `tw.kog.signal.client_env.v1` (if the shared spec of the signal event is not there yet).
4. `docs/PROTOCOL-INVENTORY.md`: a W row for the message (client-to-server, one per connection, about 80 bytes, switch `sv_kog_cap_install_info` and `kog_hello`) and a CAP-02 line for id 9.
5. Server (kog-2.0-server): the cvar `sv_kog_cap_install_info` (default off in canary and production), the handler, the sink; backend: store, retention per kind, the audit event.
