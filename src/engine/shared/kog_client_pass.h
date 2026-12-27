#ifndef ENGINE_SHARED_KOG_CLIENT_PASS_H
#define ENGINE_SHARED_KOG_CLIENT_PASS_H

#include <cstddef>
#include <cstdint>

// Whether this install key holds a client pass, as the account server tells it: GET /api/client/features, signed with the device key
// (docs/CLIENT-PASS.md). The answer is a hint for the hello, never a proof: the game server still asks for the key proof.
namespace KogClientPass {

enum
{
	NONCE_SIZE = 16,
	// base64url without padding of the nonce
	NONCE_LENGTH = 22,
	// the sizes of kog_login.h, which this header does not include
	SEED_SIZE = 32,
	PUBLIC_KEY_SIZE = 32,
	SIGNATURE_SIZE = 64,
	DEVICE_ID_SIZE = 16,
	SIGNATURE_LENGTH = 86,
};

constexpr const char *FEATURES_PATH = "/api/client/features";
constexpr const char *FEATURES_PREFIX = "KoG-client-features-v1";
constexpr const char *FEATURE_NAME = "client_pass";

// "prefix" 0x00 || u8 len(host) || host || u8 len(path) || path || time (8 bytes, little endian) || nonce[16] || device_id[16] || 0x00 || SHA-256 of the
// empty body. The host is the one of the account address, lower case, without a port. Returns 0 if it does not fit or the host is empty or too long.
size_t BuildFeaturesMessage(uint8_t *pOut, size_t OutSize, const char *pHost, int64_t Time, const uint8_t (&aNonce)[NONCE_SIZE], const uint8_t (&aDeviceId)[DEVICE_ID_SIZE]);

// The four headers of the request, as base64url text: the signature is 86 characters, the nonce 22
struct SProof
{
	char m_aNonce[NONCE_LENGTH + 1] = "";
	char m_aSignature[SIGNATURE_LENGTH + 1] = "";
};
// pDeviceId is the UUID text of the device. False: nothing to send.
bool SignFeatures(const uint8_t (&aSeed)[SEED_SIZE], const char *pHost, int64_t Time, const uint8_t (&aNonce)[NONCE_SIZE], const char *pDeviceId, SProof *pProof);
bool VerifyFeatures(const uint8_t (&aPublicKey)[PUBLIC_KEY_SIZE], const char *pHost, int64_t Time, const uint8_t (&aNonce)[NONCE_SIZE], const char *pDeviceId, const uint8_t (&aSignature)[SIGNATURE_SIZE]);

// "2027-01-26T12:00:00Z" (UTC, exactly this form) to seconds since 1970. False for anything else.
bool ParseExpiry(const char *pText, int64_t *pSeconds);

enum class EOutcome
{
	HOLDS, // the key holds an active pass until the time
	NONE, // the server answered and the key holds none
	OTHER, // an error, a switched-off or older server, or an answer that cannot be read: hold nothing, say nothing
};
// Only a 200 that lists "client_pass" and has client_pass.expires_at in the form above, later than Now, is HOLDS.
EOutcome ReadFeatures(int Status, const char *pBody, size_t Length, int64_t Now, int64_t *pExpiresAt);

}

#endif
