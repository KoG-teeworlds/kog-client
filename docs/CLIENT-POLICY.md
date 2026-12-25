---
title: The signed client policy in the client
type: reference
owner: client
status: partial
last_reviewed: 2026-12-12
visibility: public
applies_to: [kog-client]
---

# The signed client policy

The design, the document format and the vectors are in `docs/CLIENT-POLICY.md` of the protocol repository. This page is what this client does.

## What is built

| Part | Where | State |
| --- | --- | --- |
| Reading and checking a document | `src/engine/shared/kog_policy_doc.cpp` (`KogPolicyDoc::Verify`) | built, tested with the vectors of the protocol repository |
| The decision for this build (ok, soft, hard) | `src/engine/shared/kog_policy.cpp` | built |
| Fetching and keeping the last good record | `src/engine/client/kog_policy_fetch.cpp` (`CKogPolicyFetch`, a member of `CClient`) | built |
| The banner of an incident, wired to the network state | | not built: needs the network state of the main menu (`KogNetwork::CState::SetPause`) |
| Lock screen, "update available" banner, `kog client-policy` command | | not built |

## Fetch

One GET of `https://client.kog.tw/<channel>/policy.json`, then the same file on the GitHub mirror of the update manifests only if the first answer failed. No redirects, at most 8192 bytes, `If-Modified-Since` of the held file, the KoG user agent, no cookie and nothing about you. It runs once at start after a random delay of up to 20 seconds, and once more when a server or the master list names a higher seq (`NoteSeq`; the servers do not send that number yet). There is no timer. It does not use the updater and shares no code with it, so a flaw in the updater cannot keep a lock from being read.

A document is used only if all of this is true: it is at most 8192 bytes, a policy-key certificate in it is signed by the root that this channel pins (the anchors of `kog_trust_pins.h`, the `_kogkey` root), enough different keys signed the record (two for a lockdown, else one), it is for this channel, its seq is above the highest one ever taken in (a rollback or a replay is refused, also when the cache is lost: `kog_policy_seq.txt`), it is at most 1000 above the highest one when one is held (on a first install nothing is held: the signature is the anchor and the first record sets the seq) and at most 2^53 (a seq that jumps ahead would lock out every later record), and a cached record is checked the same way against `kog_policy_seq.txt`, so an older cache file is not taken back, it was not issued more than 5 minutes ahead, and the caps hold. Anything else is the same as no document: what was held stays, nothing is shown and nothing is blocked.

The last good document is kept in `kog_policy.json` with the time it was taken in, and is checked again at that time when the client starts, so a revoked build stays revoked after the certificates of the policy keys have run out.

## Switch

| Setting | Default | Effect |
| --- | --- | --- |
| `cl_kog_policy` | on in canary and dev builds, off in stable | Off: nothing is fetched, shown or blocked |

A channel with no pinned root (stable today) does not fetch either.

## Console

`kog_policy` prints what the client holds, read only (it asks for nothing and changes nothing): whether the switch is on and a root is pinned, the held seq with where it came from (cache, first address, mirror) and how long ago, what the policy says about this build (ok, soft, hard), the notice of an incident with its level, state, reference and times, and a lockdown with the time it ends.

## What this client does not check yet

The caps that need the newest published build (never revoke or lock it, a minimum not above it) need the version of the signed update manifest, which this component does not read. They are checked by the servers. The root and the delegated policy keys are not created yet: the tests use test keys only. Once the owner has made them, the client needs nothing embedded except the root of the channel that it already pins; the certificates of the policy keys travel inside `policy.json`.
