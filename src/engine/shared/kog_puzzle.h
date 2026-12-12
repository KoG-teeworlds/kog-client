#ifndef ENGINE_SHARED_KOG_PUZZLE_H
#define ENGINE_SHARED_KOG_PUZZLE_H

#include <cstddef>
#include <cstdint>
#include <memory>

// The stateless puzzle a KoG client may be asked to solve before it gets a slot, see docs/protocol/connect-puzzle.md
// and infra-github docs/adr/0056-cost-asymmetry-before-encryption.md.
//
// The server keeps no state per challenge. A challenge is (nonce, key id, expiry, difficulty) and a MAC that binds
// it to the sender's address and port. The answer is a counter such that SHA-256(challenge || counter) has at least
// `difficulty` leading zero bits. Checking costs one SipHash and one SHA-256 block. This file is shared word for word
// with the KoG client; the tests of both use the vector in docs/protocol/connect-puzzle.md.

namespace KogPuzzle {

enum
{
	REVISION = 1,
	NONCE_SIZE = 16,
	MAC_SIZE = 8,
	KEY_ID = 1,
	// a challenge lives this long
	EXPIRY_SECONDS = 10,
	// the server never asks for more, the client never works on more (a hostile server cannot burn its CPU)
	MAX_DIFFICULTY_SERVER = 22,
	MAX_DIFFICULTY_CLIENT = 24,
	// the longest the input of the hash can be: an IPv6 address
	MAX_INPUT_SIZE = 13 + NONCE_SIZE + 4 + 16 + 2 + 4 + 1,
	// what the control messages carry after the code byte (and, for a solution, the token of the client)
	// the sender as the server sees it, so that a client behind a NAT knows what to hash: length (4 or 16), 16 bytes, port
	SENDER_WIRE_SIZE = 1 + 16 + 2,
	CHALLENGE_WIRE_SIZE = 1 + 1 + 4 + NONCE_SIZE + 4 + MAC_SIZE + SENDER_WIRE_SIZE,
	SOLUTION_WIRE_SIZE = CHALLENGE_WIRE_SIZE + 8,
};

typedef unsigned char TKey[16];

struct SChallenge
{
	unsigned char m_aNonce[NONCE_SIZE] = {};
	uint32_t m_KeyId = KEY_ID;
	uint32_t m_Expiry = 0; // seconds since 1970
	uint8_t m_Difficulty = 0;
	unsigned char m_aMac[MAC_SIZE] = {};
};

enum class EResult
{
	OK = 0,
	MALFORMED,
	EXPIRED,
	BAD_MAC,
	TOO_HARD,
	REPLAY,
	BAD_WORK,
	COUNT
};

const char *ResultName(EResult Result);

// The sender as bytes: 4 for IPv4, 16 for IPv6, and the port
struct SSender
{
	const unsigned char *m_pAddress;
	int m_AddressSize;
	uint16_t m_Port;
};

// A sender that owns its bytes, for what was read from the wire
struct SSenderBytes
{
	unsigned char m_aAddress[16] = {};
	int m_AddressSize = 0;
	uint16_t m_Port = 0;
	SSender View() const { return {m_aAddress, m_AddressSize, m_Port}; }
};

// Number of leading zero bits of a SHA-256 digest
int LeadingZeroBits(const unsigned char (&aDigest)[32]);

// How hard a puzzle is at a stage of pressure: 0 and 1 none, 2 and 3 as in the ADR, never above the cap
int DifficultyForStage(int Stage);

// Fills the MAC of a challenge whose other fields are set
void Seal(const TKey &Key, SSender Sender, SChallenge *pChallenge);

// Checks everything that does not need the hash: size, expiry, MAC, difficulty
EResult CheckChallenge(const TKey &Key, SSender Sender, const SChallenge &Challenge, int64_t Now);

// Whether the counter solves the challenge; `pDigest` gets the hash
bool Work(SSender Sender, const SChallenge &Challenge, uint64_t Counter, unsigned char (*pDigest)[32] = nullptr);

// A new challenge. The nonce comes from the key and a counter that the caller keeps (no system call under a flood: the
// MAC is what a client cannot make, the nonce only has to differ).
SChallenge MakeChallenge(const TKey &Key, uint64_t *pNonceCounter, SSender Sender, int64_t Now, int Difficulty);

// What the server does with an answer, cheapest first: the MAC, then one hash, then the table of used answers. OK adds
// the answer to the table.
EResult Verify(const TKey &Key, SSender Sender, const SChallenge &Challenge, uint64_t Counter, int64_t Now, class CReplayTable *pReplay);

// Looks for a counter, for the client and the tests. False when `MaxTries` were not enough.
bool Solve(SSender Sender, const SChallenge &Challenge, uint64_t MaxTries, uint64_t *pCounter);

// The challenge as the CHALLENGE_WIRE_SIZE raw bytes of kog-puzzle@kog.tw: revision, difficulty, expiry, nonce, key id,
// MAC, and the sender as the server sees it. The server never reads the sender back: it uses its own.
void PackChallenge(const SChallenge &Challenge, SSender Sender, unsigned char *pOut);
bool UnpackChallenge(const unsigned char *pData, int Size, SChallenge *pChallenge, SSenderBytes *pSender);

// The answer: the challenge as received and the counter, 8 bytes big endian
void PackSolution(const SChallenge &Challenge, SSender Sender, uint64_t Counter, unsigned char *pOut);
bool UnpackSolution(const unsigned char *pData, int Size, SChallenge *pChallenge, SSenderBytes *pSender, uint64_t *pCounter);

// Used solutions, so that one answer opens one door. Two tables of 2^20 bits, the older one is dropped when a window
// (twice the life of a challenge) is over. A solution is found if its last 20 bits were seen in either table, so
// a rare new answer is refused as a replay; the client then asks again.
class CReplayTable
{
public:
	CReplayTable() = default;
	bool Seen(const unsigned char (&aDigest)[32]) const;
	void Add(const unsigned char (&aDigest)[32], int64_t Now);

private:
	enum
	{
		BITS = 1 << 20,
		WINDOW_SECONDS = 2 * EXPIRY_SECONDS,
	};
	static size_t Index(const unsigned char (&aDigest)[32]);
	void Roll(int64_t Now);
	std::unique_ptr<uint64_t[]> m_apTable[2];
	int64_t m_WindowStart = 0;
	int m_Current = 0;
};

// How much pressure the server is under, from the CONNECTs it sees with a valid token: the highest stage that
// the rate of the last second reached, held for HOLD_SECONDS so a flood in pulses does not switch it on and off.
class CPressure
{
public:
	enum
	{
		STAGE2_PER_SECOND = 20,
		STAGE3_PER_SECOND = 100,
		HOLD_SECONDS = 30,
	};
	void OnConnect(int64_t Now);
	int Stage(int64_t Now) const;

private:
	int64_t m_SecondStart = 0;
	int m_InSecond = 0;
	int m_Held = 0;
	int64_t m_HeldUntil = 0;
};

}

#endif
