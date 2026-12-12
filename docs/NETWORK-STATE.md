# The KoG Global Network, as a state

What the client calls the KoG Global Network is the set of services behind the KoG website that it asks over HTTPS: the signed server list (`CKogMasterList`), Log in with KoG (`CKogLogin`), news, events (the calendar) and the update check. There is no persistent connection or websocket in the client today. So "connected" means: the services that were asked answered well.

`src/engine/shared/kog_network.{h,cpp}` is the one typed state machine (`KogNetwork::CState`), a pure model: no clock, no random numbers, no I/O. The caller passes the time and one random number for the jitter, so `src/test/kog_network_test.cpp` drives it with a fake transport and a fake clock.

| State | When |
| --- | --- |
| Connecting | nothing was asked yet, or nothing has answered |
| Connected | every service that was asked answered well |
| Degraded | some answered, some did not (the reason and the services are named) |
| Reconnecting(attempt, next retry) | no service answered, fewer than 4 failures in a row |
| Offline(reason) | no service answered in 4 attempts in a row; it keeps trying with the same backoff |
| Paused(level, sentence) | a signed notice of the client policy (`service_status`, a lockdown) pauses services; one of its reviewed sentences is shown, never free text |

Joining a game server never asks this state and never waits on it: vanilla, DDNet and KoG servers work in every state. Only the network-backed services (server list, login, news, events, updates) become unavailable, and each says so in words.

Retry policy (`BackoffDelayMs`): the wait grows by 2 from 2 s to a cap of 5 minutes, is spread by plus or minus 25 percent so that clients do not return together, is never below 1 s (no busy loop), honors a `Retry-After` of the service (capped at one hour), resets on the first good answer, and a reason that retrying does not help (a bad signature) waits the cap. Reasons are the `EReason` values of the catalogue (`kog_reasons.h`, generated from the protocol repository); no string of this model is typed here.

The levels of a pause: L1 pauses login and events, L2 adds news, L3 pauses every KoG service (the server list too). That mapping is a design assumption for review.

Privacy: the model sends nothing and stores nothing; it reads the answers the client already gets.

Built in steps: this model with its tests, then the indicator in the menus and the About text, then the services reading it.
