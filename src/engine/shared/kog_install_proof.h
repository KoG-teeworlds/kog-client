#ifndef ENGINE_SHARED_KOG_INSTALL_PROOF_H
#define ENGINE_SHARED_KOG_INSTALL_PROOF_H

#include <cstddef>
#include <cstdint>

class CAbstractPacker;
class CUnpacker;

// The install key signs the challenge of a KoG server: kog-install-proof-challenge (server to client) and kog-install-proof
// (client to server). Only after the player turned kog_install_proof on and the server agreed to install_proof in the hello.
// Layouts and signed bytes: docs/INSTALL-PROOF.md here and docs/INSTALL-PROOF.md of the protocol repository.
namespace KogInstallProof {

enum
{
	REVISION = 1,
	NONCE_SIZE = 32,
	SEED_SIZE = 32,
	KEY_SIZE = 32,
	SIGNATURE_SIZE = 64,
	ID_SIZE = 16,
	MAX_ADDRESS_SIZE = 255,
	MAX_SERVER_ID_SIZE = 255,
	// the server sends 30 s; a challenge that asks for a much longer or shorter time is not one
	MIN_TTL_MS = 1000,
	MAX_TTL_MS = 60 * 1000,
	MAX_SIGNED_SIZE = 21 + 1 + MAX_ADDRESS_SIZE + 1 + MAX_SERVER_ID_SIZE + NONCE_SIZE + ID_SIZE,
};

constexpr const char *SIGN_DOMAIN = "KoG-install-proof-v1";
constexpr const char *ID_DOMAIN = "KoG-install-id-v1";

struct SChallenge
{
	uint8_t m_aNonce[NONCE_SIZE] = {};
	char m_aServerId[MAX_SERVER_ID_SIZE + 1] = "";
	int m_TtlMs = 0;
};

// Reads the fields after the message id: exactly revision 1. False: not understood, nothing is signed.
bool UnpackChallenge(CUnpacker *pUnpacker, SChallenge *pChallenge);

// The first 16 bytes of SHA-256("KoG-install-id-v1" 00 || public_key)
void DeriveId(const uint8_t (&aPublicKey)[KEY_SIZE], uint8_t (&aId)[ID_SIZE]);

// "KoG-install-proof-v1" 00 || u8 len(addr) || addr || u8 len(server_id) || server_id || nonce || install_id.
// addr is the address this client dialed, never one from a message of the server. Returns 0 if the address or the server
// id is empty or longer than 255 bytes, or the output is too small.
size_t BuildSigned(uint8_t *pOut, size_t OutSize, const char *pAddress, const char *pServerId, const uint8_t (&aNonce)[NONCE_SIZE], const uint8_t (&aId)[ID_SIZE]);

// The public key of an install key
void PublicKey(const uint8_t (&aSeed)[SEED_SIZE], uint8_t (&aPublicKey)[KEY_SIZE]);

// Signs with the install key. Fills the public key and the signature. False if the signed bytes cannot be built.
bool Sign(const uint8_t (&aSeed)[SEED_SIZE], const char *pAddress, const SChallenge &Challenge, uint8_t (&aPublicKey)[KEY_SIZE], uint8_t (&aSignature)[SIGNATURE_SIZE]);

// revision, public key (32 raw), signature (64 raw)
void PackAnswer(CAbstractPacker *pPacker, const uint8_t (&aPublicKey)[KEY_SIZE], const uint8_t (&aSignature)[SIGNATURE_SIZE]);

enum class EDecision
{
	ANSWER,
	SWITCH_OFF, // kog_install_proof is off: the default
	NOT_KOG, // the address is not listed for the KoG community
	SIXUP, // a 0.7 connection
	NO_CAPABILITY, // the server did not agree to install_proof in the hello
	BAD_TTL, // the challenge asks for a time that the server never asks for
	ALREADY_ANSWERED, // one answer per connection
};

struct SDecision
{
	bool m_SwitchOn; // kog_install_proof
	bool m_ServerIsKog;
	bool m_Sixup;
	bool m_CapabilityNegotiated;
};

// One connection answers one challenge. Reset at every new connection.
class CJoin
{
public:
	void Reset() { m_Answered = false; }
	[[nodiscard]] EDecision Decide(const SDecision &Decision, const SChallenge &Challenge) const;
	// Call before signing: a failure is not retried
	void Commit() { m_Answered = true; }
	[[nodiscard]] bool Answered() const { return m_Answered; }

private:
	bool m_Answered = false;
};

const char *DecisionLabel(EDecision Decision);

}

#endif
