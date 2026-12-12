# Links that open the client (Windows)

The client registers `kog://ip:port` and handles it, and still understands `ddnet://` and `ddnet:` when they are given to it on the command line.
It does **not** register `ddnet://` any more: that link belongs to a DDNet install on the same computer.

| Setting | Default | Meaning |
| --- | --- | --- |
| `kog_shell_ddnet_protocol` | `0` | `1`: also register `ddnet://` as this client (the old behaviour). The setting is the switch back |

## If this client had taken `ddnet://` before

Registrations are written at every start of a client, so the one that ran last owns the link. Nothing is deleted here: start the DDNet client once
and it registers `ddnet://` for itself again. "Unregister protocol and file extensions" in the settings removes `kog://` only (and `ddnet://` when
the setting above is on).

Not changed: the website join link stays `ddnet://` (vanilla DDNet clients open it); the Discord activity command keeps `ddnet://` (separate registration by the Discord SDK). Not run: this was written without a Windows build.
