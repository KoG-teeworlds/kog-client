# Upload to the KoG test server, and "My test server"

Status: design only, nothing of it is built in this client. The design is `docs/TESTER-SERVERS-AND-EDITOR-UPLOAD.md` in the `web2` repository. This page says what the client will do, so a change here stays inside it.

What the client gets, for accounts that may test maps:

- One entry in the map editor, **Upload to KoG test server**. The editor saves first, the client then sends the saved file over HTTPS to the account server (`cl_kog_account_url`, with the origin checks of [LOGIN.md](LOGIN.md)).
- The request is signed with the device key of [LOGIN.md](LOGIN.md), with its own prefix `KoG-draft-upload-v1`, so it cannot be used as a login or registration proof. No new key, no token, nothing is stored. A locked key cannot sign: the editor says so.
- The entry shows only when the account server lists the account feature `tester_upload` for this device (`GET /api/client/features`, device-signed). An older server, an error, no answer, or an account that is not a tester means the entry stays hidden. This is not the KoG hello of [KOG-HELLO.md](KOG-HELLO.md): the upload does not use the game connection.
- A small panel to start, join, extend and end the account's own test server. **Join** is the ordinary `password` and `connect` of any Teeworlds or DDNet client.
- Plain error lines with a reason code. No secret, file path or host name goes into a log or a request.

Not changed: stock and vanilla clients, the game connection, the server list, and every default of an existing setting. Nothing is sent without a click, and nothing is retried in the background.
