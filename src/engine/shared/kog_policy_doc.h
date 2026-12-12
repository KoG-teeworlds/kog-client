#ifndef ENGINE_SHARED_KOG_POLICY_DOC_H
#define ENGINE_SHARED_KOG_POLICY_DOC_H

#include <engine/shared/kog_network.h>
#include <engine/shared/kog_policy.h>

#include <cstddef>
#include <cstdint>
#include <string>

// The signed document of the client policy (docs/CLIENT-POLICY.md of the protocol repository, "The document", format v1) and what a
// client takes from it. Pure: no clock, no network, no file. The caller passes the time, the pinned root key, the last seq it
// holds and the newest published build of the channel; a document that does not pass is the same as none, the caller keeps what it
// had, and nothing is ever blocked because a document failed.
namespace KogPolicyDoc {

enum
{
	KEY_SIZE = 32,
	// the whole document, signatures and certificates included
	MAX_DOCUMENT = 8192,
	MAX_LIFT_SECONDS = 14 * 24 * 60 * 60,
	// a record issued further ahead than this is refused (clock skew)
	SKEW_SECONDS = 300,
};

enum class EVerdict
{
	OK,
	TOO_BIG,
	BAD_JSON,
	BAD_VERSION,
	BAD_RECORD,
	BAD_SIGNATURE,
	NOT_ENOUGH_SIGNATURES,
	STALE_SEQ, // not above the seq that the client holds: a rollback or a replay
	FROM_THE_FUTURE,
	CAP_TOO_MANY_REVOKED,
	CAP_REVOKE_NEWEST,
	CAP_MIN_ABOVE_NEWEST,
	CAP_LOCKDOWN_ABOVE_NEWEST,
	CAP_LIFT_TOO_FAR,
};

// The name that the protocol vector uses for a verdict ("bad_signature"), null for OK
const char *VerdictName(EVerdict Verdict);

// The notice of an infrastructure incident. The text of it is never in the document: only the ids of reviewed sentences.
struct SServiceStatus
{
	KogNetwork::EPauseLevel m_Level = KogNetwork::EPauseLevel::NONE;
	std::string m_Ref; // the incident id
	int64_t m_Since = 0;
	int64_t m_NextUpdateBy = 0;
	int64_t m_LiftAt = 0;
	std::string m_TextId;
	// false: the id is not one of the sentences compiled into this client, so the record is valid and shows nothing
	bool m_KnownText = false;
	KogNetwork::EPauseText m_Text = KogNetwork::EPauseText::UNKNOWN_YET;
};

struct SRecord
{
	KogPolicy::SPolicy m_Policy;
	bool m_HasServiceStatus = false;
	SServiceStatus m_Status;
};

// What a client shows. Level NONE: nothing.
struct SNotice
{
	KogNetwork::EPauseLevel m_Level = KogNetwork::EPauseLevel::NONE;
	KogNetwork::EPauseText m_Text = KogNetwork::EPauseText::UNKNOWN_YET;
	std::string m_Ref;
	int64_t m_Since = 0;
	int64_t m_NextUpdateBy = 0;
};

// Reads and checks a document. LastSeq is the seq of the record the client holds, -1 for none. pNewestBuild is the version of the
// signed update manifest of the channel (the caps use it). On OK the record is written, on anything else it is left alone.
EVerdict Verify(const char *pText, size_t Length, const uint8_t (&aRootKey)[KEY_SIZE], int64_t Now, int64_t LastSeq, const char *pNewestBuild, SRecord *pOut);

// The notice of a verified record at this time, or none: a record without service_status, a lifted one, an id that this client has no text for.
SNotice NoticeOf(const SRecord &Record, int64_t Now);

}

#endif
