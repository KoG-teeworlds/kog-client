#ifndef TEST_KOG_INSTALL_PROOF_VECTOR_H
#define TEST_KOG_INSTALL_PROOF_VECTOR_H

// A copy of test_vectors/kog-install-proof.json of KoG-teeworlds/protocol, the golden vector that the game server and this client
// check. The key behind it is a test key made from the fixed seed 00 01 02 .. 1f; it is public and protects nothing. Copy it again
// when the protocol repository writes a new one.
inline constexpr const char *KOG_INSTALL_PROOF_VECTOR = R"JSON(
{
  "name": "kog-install-proof",
  "doc": "protocol docs/INSTALL-PROOF.md",
  "capability": {
    "id": 10,
    "name": "install_proof"
  },
  "messages": {
    "kog-install-proof-challenge@kog.tw": "bdfc41c7-1d0a-30fe-b005-d2f8548e2661",
    "kog-install-proof@kog.tw": "ea70cc67-f2b2-3629-b93a-6bd1a919b647"
  },
  "revision": 1,
  "domain": "4b6f472d696e7374616c6c2d70726f6f662d763100",
  "id_domain": "4b6f472d696e7374616c6c2d69642d763100",
  "ttl_ms": 30000,
  "layout_challenge": "revision, nonce (32 raw), server_id (zero ended), ttl_ms",
  "layout_response": "revision, public_key (32 raw), signature (64 raw)",
  "layout_signed": "domain, u8 length and addr, u8 length and server_id, nonce (32), install_id (16)",
  "install_id_rule": "first 16 bytes of SHA-256(id_domain || public_key)",
  "test_key_note": "the key is made from the fixed seed 00 01 02 .. 1f of install_proof_vector.py; it is public and protects nothing",
  "public_key": "03a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b8",
  "install_id": "3047ed617f3e777a117953c54a5ba814",
  "ed25519_rfc8032_test1": {
    "public_key": "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",
    "signature_of_empty_message": "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b"
  },
  "challenge": {
    "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
    "server_id": "kog-ger-4",
    "wire": "01bdfc41c71d0a30feb005d2f8548e266101202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f6b6f672d6765722d3400b0d403"
  },
  "signed_bytes": "4b6f472d696e7374616c6c2d70726f6f662d763100103230332e302e3131332e373a38333033096b6f672d6765722d34202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f3047ed617f3e777a117953c54a5ba814",
  "signature": "8b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d",
  "cases": [
    {
      "name": "valid",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470103a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b88b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d",
      "result": "accepted"
    },
    {
      "name": "replay: the proof of an old nonce on a new connection",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "606162636465666768696a6b6c6d6e6f707172737475767778797a7b7c7d7e7f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470103a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b88b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d",
      "result": "bad_signature"
    },
    {
      "name": "wrong server id",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-5",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470103a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b88b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d",
      "result": "bad_signature"
    },
    {
      "name": "wrong address",
      "addr": "203.0.113.8:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470103a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b88b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d",
      "result": "bad_signature"
    },
    {
      "name": "key of another install",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b64701cd14b37f956e953194ff7fb73b3d81dcc561d61a7538094b7c3e1a643ee5f3aa8b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d",
      "result": "bad_signature"
    },
    {
      "name": "one flipped bit in the signature",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470103a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b88b347951aad44b917f563b9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d",
      "result": "bad_signature"
    },
    {
      "name": "s not below the group order",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470103a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b88b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50a679fc80df7df65be0e9abd32db68cb5c6b81861195c26f17c12f068d419d51d",
      "result": "bad_signature"
    },
    {
      "name": "key of small order",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470101000000000000000000000000000000000000000000000000000000000000008b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d",
      "result": "bad_signature"
    },
    {
      "name": "truncated signature",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470103a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b88b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d5",
      "result": "malformed"
    },
    {
      "name": "trailing byte",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470103a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b88b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d00",
      "result": "malformed"
    },
    {
      "name": "unknown revision",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01ea70cc67f2b23629b93a6bd1a919b6470203a107bff3ce10be1d70dd18e74bc09967e4d6309ba50d5f1ddc8664125531b88b347951aad44b917f563a9a62e327edbe411a089744c9ff89ba60e9618cdb50b9a50624c51ae4030a4db4304fbcada0c6b81861195c26f17c12f068d419d50d",
      "result": "malformed"
    },
    {
      "name": "the challenge sent back",
      "addr": "203.0.113.7:8303",
      "server_id": "kog-ger-4",
      "nonce": "202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f",
      "wire": "01bdfc41c71d0a30feb005d2f8548e266101202122232425262728292a2b2c2d2e2f303132333435363738393a3b3c3d3e3f6b6f672d6765722d3400b0d403",
      "result": "malformed"
    }
  ]
}
)JSON";

#endif
