# Upload to the KoG test server, and "My test server"

Status: design only, nothing of it is built in this client. The design is `docs/TESTER-SERVERS-AND-EDITOR-UPLOAD.md` in the `web2` repository. This page says what the client will do, so a change here stays inside it.

What the client gets, for accounts that may test maps:

- One entry in the map editor, **Upload to KoG test server**. The editor saves first, the client then sends the saved file over HTTPS to the account server (`cl_kog_account_url`, with the origin checks of [LOGIN.md](LOGIN.md)).
- The request is signed with the device key of [LOGIN.md](LOGIN.md), with its own prefix `KoG-draft-upload-v1`, so it cannot be used as a login or registration proof. No new key, no token, nothing is stored. A locked key cannot sign: the editor says so.
- The entry shows only when the account server lists the account feature `tester_upload` for this device (`GET /api/client/features`, device-signed with the prefix `KoG-client-features-v1`, empty name and body). The answer also holds the size limit, the consent version and the consent text to show once; the server side is web2 #619. An older server, an error, no answer, or an account that is not a tester means the entry stays hidden. This is not the KoG hello of [KOG-HELLO.md](KOG-HELLO.md): the upload does not use the game connection.
- A small panel to start, join, extend and end the account's own test server. **Join** is the ordinary `password` and `connect` of any Teeworlds or DDNet client.
- Plain error lines with a reason code. No secret, file path or host name goes into a log or a request.

Not changed: stock and vanilla clients, the game connection, the server list, and every default of an existing setting. Nothing is sent without a click, and nothing is retried in the background.

## The requests, so the client can be written against them

Both are signed with the device key of [LOGIN.md](LOGIN.md) (Ed25519, or ECDSA P-256 over the SHA-256 of the message) and carry the headers `X-KoG-Device` (the device id), `X-KoG-Time` (unix seconds, at most 120 seconds from the server), `X-KoG-Nonce` (16 random bytes, base64url, never reused) and `X-KoG-Signature` (64 bytes, base64url).

```
message = prefix || u8 len(host) || host || u8 len(path) || path || u64 time (little endian) || nonce[16] || device id[16]
          || u8 len(name) || name || SHA-256(body)[32]
```

| Request | Prefix | Name | Body |
| --- | --- | --- | --- |
| `GET /api/client/features` | `KoG-client-features-v1` and a zero byte | empty | empty |
| `POST /api/client/maps/drafts` (web2 #614) | `KoG-draft-upload-v1` and a zero byte | the draft name, `X-KoG-Draft-Name` | the map file, `Content-Type: application/vnd.teeworlds.map`, `Content-Length` required, at most 8 MiB |

The host and path are the ones the client connected to (`cl_kog_account_url`), never a redirect target. A 401 whose code is `clock` means the computer's clock is wrong; any other 401 is one answer for every reason, so the client says only that the account was not accepted. The codes of a refused upload and the plain sentence for each are in the table of the design (section 7.2); `422` carries the reason the map was refused, for example `setting_not_allowed`.
