# Install proof: this install holds its own key

A KoG server can ask this client to prove that it is the same install as before, without an account. The answer is a
signature with a key that this client made for itself. It shares a proof that this install holds its key: no hardware, no
personal data, no account. It is **off by default**.

The contract (rule, threat table, test vector) is `docs/INSTALL-PROOF.md` of the protocol repository; what the game server does is
`docs/protocol/install-proof.md` of `kog-2.0-server`. This page is the client side.

## The setting

| Setting | Default | Effect |
| --- | --- | --- |
| `kog_install_proof` | 0 | 1: offer `install_proof` in the KoG hello and answer a challenge. 0: nothing is offered, nothing is read, no key is made |

It needs `kog_hello` on, like every KoG feature ([KOG-HELLO.md](KOG-HELLO.md)). Vanilla and other servers, 0.7 connections and
servers that do not agree to `install_proof` never see a byte of it.

## The key

A random Ed25519 seed in `kog_install.key` in the save folder of this client, mode 0600 where the system has modes, written next to the
target and renamed over it ([LOGIN.md](LOGIN.md) has the same file writer). It is **not** the device key of your account: it exists without
an account and is not deleted at logout.

- It is made when the first challenge is answered, not before. With `kog_install_proof 0` no file is made.
- It is never sent (only the public half), never logged, and wiped from memory after the signature.
- A file that is there and cannot be read is left alone and nothing is answered; delete it with `kog_install_proof_reset`.
- `kog_install_proof_reset` deletes the key. Servers see a new install afterwards. Turning the setting off keeps the file but stops all use.

## What is exchanged

```
server -> client   kog-install-proof-challenge   revision (1), nonce (32 raw), server id (string), time to live (30000 ms)
client -> server   kog-install-proof             revision (1), public key (32 raw), signature (64 raw)
```

Signed bytes: `"KoG-install-proof-v1" 00 || u8 len(addr) || addr || u8 len(server_id) || server_id || nonce || install_id`. `addr` is the address
this client dialed (`KogLogin::CanonicalAddress`), never one from a message of the server. The install id is the first 16 bytes of
`SHA-256("KoG-install-id-v1" 00 || public_key)`, so nobody can pick the id of another install.

## When the client answers

All of these (`KogInstallProof::CJoin::Decide`), otherwise nothing is sent and the game goes on:

- `kog_install_proof` is on; the server is listed for the `kog` community; it is not a 0.7 connection;
- the server agreed to `install_proof` in the hello of this connection;
- the challenge is revision 1 and asks for a time to live of 1 to 60 seconds;
- no challenge was answered yet on this connection (one answer per connection; counted before the key is read).

Everything happens when a challenge arrives: no timer, no request, no wait.

## Tests

`src/test/kog_install_proof_test.cpp` with `kog_install_proof_vector.h` (a copy of `test_vectors/kog-install-proof.json`): the message
names and the capability id, the public key and install id of the vector's test seed, the challenge read from the vector's wire bytes,
the signed bytes and the signature (equal to the vector's expected answer, byte for byte, and the bytes after the message id equal the
vector's valid answer), only the inputs of the valid case give that signature (replay, wrong server id, wrong address do not), malformed
challenges, every decision, and the key file (made once, read back, a damaged file left alone, mode 0600). Not tested automatically: the
exchange with a running KoG server.

## How to extend

1. A new revision of the answer: a new `REVISION` value and a new case in the vector of the protocol repository; the domain string keeps the algorithm.
2. A new reason not to answer: a value of `EDecision`, its label in `DecisionLabel`, a line in `Decide`, a case in the test.
3. Another proof with its own key: a new capability line in `KOG_CAPABILITIES`, its own module like this one, its own setting that is off.
