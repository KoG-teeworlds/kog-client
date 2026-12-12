// Written by protocol scripts/reasons.py from diagnostics/reasons.yaml. Do not edit.
#ifndef ENGINE_SHARED_KOG_REASONS_H
#define ENGINE_SHARED_KOG_REASONS_H

#include <cstddef>
#include <cstdint>
#include <cstring>

enum class EReason : uint16_t
{
	UnknownValue = 0,
	LoginRequestExpired = 1001,
	LoginRequestUnusable = 1002,
	LoginPkceMissing = 1003,
	LoginFromNotAllowed = 1004,
	LoginRedirectNotRegistered = 1005,
	LoginCallbackNotReceived = 1006,
	LoginKeyExpired = 1007,
	LoginDisabled = 1008,
	LoginUnreachable = 1009,
	LoginDiscoveryInvalid = 1010,
	LoginHostNotAllowed = 1011,
	LoginRefusedUnknown = 1012,
	DeviceUnknown = 2001,
	DeviceLimitReached = 2002,
	DeviceKeyRegistered = 2003,
	DeviceProofInvalid = 2004,
	DeviceUnauthorized = 2005,
	MasterUnreachable = 3001,
	MasterSignatureInvalid = 3002,
	MasterListEmpty = 3003,
	MasterEntryInvalid = 3004,
	MasterCertInvalid = 3005,
	CertChainInvalid = 4001,
	CertExpired = 4002,
	CertRevoked = 4003,
	CertAnchorMismatch = 4004,
	CertTrustListExpired = 4005,
	EdgeRelayDisconnected = 5001,
	EdgeRelaySilent = 5002,
	EdgeUnreachable = 5003,
	NavAborted = 6001,
	NavNetwork = 6002,
	NavHttp4xx = 6003,
	NavHttp5xx = 6004,
	NavChallenge = 6005,
	NavStaleChunk = 6006,
	NavNotFound = 6007,
	NavMethodNotAllowed = 6008,
	NetDnsFailed = 7001,
	NetTimeout = 7002,
	NetClockSkew = 7003,
	JoinServerFull = 8001,
	JoinBanned = 8002,
	JoinPasswordWrong = 8003,
	JoinMaintenance = 8004,
	JoinVersionMismatch = 8005,
	JoinMapMismatch = 8006,
	CommandPermissionDenied = 9001,
	LimitRateLimited = 10001,
	LimitRefused = 10002,
	UpdateUnreachable = 11001,
	UpdateSignatureInvalid = 11002,
	GenericUnknown = 12001,
	GenericBadRequest = 12002,
	GenericUnauthorized = 12003,
	GenericForbidden = 12004,
	GenericServerError = 12005,
	GenericUnavailable = 12006,
};

enum class EReasonAction
{
	Retry,
	Wait,
	Relogin,
	UpdateClient,
	CheckClock,
	ContactStaff,
	None,
};

struct SReasonInfo
{
	EReason m_Reason;
	const char *m_pSlug;
	const char *m_pReference;
	const char *m_pSentence;
	EReasonAction m_Action;
	int m_Http;
	bool m_Retryable;
};

inline constexpr SReasonInfo REASON_INFO[] = {
	{EReason::LoginRequestExpired, "login.request_expired", "KOG-LGN-0001", "This sign-in took too long, or it came back in a different browser than the one you started it in. Go back to the KoG client and press Log in again.", EReasonAction::Relogin, 400, true},
	{EReason::LoginRequestUnusable, "login.request_unusable", "KOG-LGN-0002", "The sign-in request from the KoG client or app is not one this website accepts. Update the client to its newest build and press Log in again.", EReasonAction::UpdateClient, 400, false},
	{EReason::LoginPkceMissing, "login.pkce_missing", "KOG-LGN-0003", "The sign-in request has no safety check in it. Update the client or app to its newest build and try again.", EReasonAction::UpdateClient, 400, false},
	{EReason::LoginFromNotAllowed, "login.from_not_allowed", "KOG-LGN-0004", "This sign-in request was refused because of where it came from. Update the client to its newest build and try again.", EReasonAction::UpdateClient, 400, false},
	{EReason::LoginRedirectNotRegistered, "login.redirect_not_registered", "KOG-LGN-0005", "The address this sign-in wants to return to is not registered for the client. Update the client to its newest build and try again.", EReasonAction::UpdateClient, 400, false},
	{EReason::LoginCallbackNotReceived, "login.callback_not_received", "KOG-LGN-0006", "The browser did not send the sign-in back to the client. Press Log in again and allow the sign-in in the browser tab that opens.", EReasonAction::Retry, 0, true},
	{EReason::LoginKeyExpired, "login.key_expired", "KOG-LGN-0007", "The saved login key of this device has expired. Log in again to make a new one.", EReasonAction::Relogin, 401, false},
	{EReason::LoginDisabled, "login.disabled", "KOG-LGN-0008", "Log in with KoG is not switched on at this address yet.", EReasonAction::None, 404, false},
	{EReason::LoginUnreachable, "login.unreachable", "KOG-LGN-0009", "The account server did not answer. Check your connection and try again in a few minutes.", EReasonAction::Retry, 0, true},
	{EReason::LoginDiscoveryInvalid, "login.discovery_invalid", "KOG-LGN-0010", "The account server sent a login description this client cannot use. Tell us on Discord and say which client build you use.", EReasonAction::ContactStaff, 0, false},
	{EReason::LoginHostNotAllowed, "login.host_not_allowed", "KOG-LGN-0011", "The login description names a host this client does not trust. Update the client to its newest build.", EReasonAction::UpdateClient, 0, false},
	{EReason::LoginRefusedUnknown, "login.refused_unknown", "KOG-LGN-0012", "The account server refused this login and did not say why. Try again, and tell us if it keeps happening.", EReasonAction::Retry, 0, true},
	{EReason::DeviceUnknown, "device.unknown", "KOG-DEV-0001", "This device is not on your account any more. Log in again to add it.", EReasonAction::Relogin, 404, false},
	{EReason::DeviceLimitReached, "device.limit_reached", "KOG-DEV-0002", "Your account already has as many devices as it may. Remove one under your devices on the KoG website, then log in again.", EReasonAction::None, 409, false},
	{EReason::DeviceKeyRegistered, "device.key_registered", "KOG-DEV-0003", "The account server says this key is registered already. Log in again to make a new one.", EReasonAction::Relogin, 409, false},
	{EReason::DeviceProofInvalid, "device.proof_invalid", "KOG-DEV-0004", "The account server did not accept the proof of this device key. Update the client and try again.", EReasonAction::UpdateClient, 400, false},
	{EReason::DeviceUnauthorized, "device.unauthorized", "KOG-DEV-0005", "The account server refused this login. Log in again.", EReasonAction::Relogin, 401, false},
	{EReason::MasterUnreachable, "master.unreachable", "KOG-MST-0001", "The KoG server list could not be loaded. The other lists still work. Try again in a few minutes.", EReasonAction::Retry, 0, true},
	{EReason::MasterSignatureInvalid, "master.signature_invalid", "KOG-MST-0002", "The KoG server list did not pass its signature check, so it was not used. Update the client to its newest build.", EReasonAction::UpdateClient, 0, false},
	{EReason::MasterListEmpty, "master.list_empty", "KOG-MST-0003", "The KoG server list came back with no servers. Try again in a few minutes.", EReasonAction::Wait, 0, true},
	{EReason::MasterEntryInvalid, "master.entry_invalid", "KOG-MST-0004", "Some entries of the KoG server list were not valid and were left out.", EReasonAction::None, 0, false},
	{EReason::MasterCertInvalid, "master.cert_invalid", "KOG-MST-0005", "The certificate of the KoG server list does not verify. Tell us on Discord and say which client build you use.", EReasonAction::ContactStaff, 0, false},
	{EReason::CertChainInvalid, "cert.chain_invalid", "KOG-CRT-0001", "This server did not prove that KoG enrolled it, so the client did not log in to it.", EReasonAction::None, 0, false},
	{EReason::CertExpired, "cert.expired", "KOG-CRT-0002", "The certificate of this server has expired, or the clock of this computer is wrong.", EReasonAction::CheckClock, 0, false},
	{EReason::CertRevoked, "cert.revoked", "KOG-CRT-0003", "KoG has revoked this server, so the client did not log in to it.", EReasonAction::None, 0, false},
	{EReason::CertAnchorMismatch, "cert.anchor_mismatch", "KOG-CRT-0004", "The trust key built into this client does not match the one KoG publishes. Update the client to its newest build.", EReasonAction::UpdateClient, 0, false},
	{EReason::CertTrustListExpired, "cert.trust_list_expired", "KOG-CRT-0005", "The list of revoked servers is out of date. Try again in a few minutes.", EReasonAction::Retry, 0, true},
	{EReason::EdgeRelayDisconnected, "edge.relay_disconnected", "KOG-EDG-0001", "A part of the KoG platform lost its connection and is reconnecting. Try again in a few minutes.", EReasonAction::Wait, 503, true},
	{EReason::EdgeRelaySilent, "edge.relay_silent", "KOG-EDG-0002", "A relay has stopped reporting.", EReasonAction::ContactStaff, 0, false},
	{EReason::EdgeUnreachable, "edge.unreachable", "KOG-EDG-0003", "The game servers could not be reached from here. Try again in a few minutes.", EReasonAction::Wait, 503, true},
	{EReason::NavAborted, "nav.aborted", "KOG-NAV-0001", "The visit was replaced by a newer one.", EReasonAction::None, 0, false},
	{EReason::NavNetwork, "nav.network", "KOG-NAV-0002", "That page could not be loaded because the connection failed. Check your connection and try again.", EReasonAction::Retry, 0, true},
	{EReason::NavHttp4xx, "nav.http_4xx", "KOG-NAV-0003", "The website did not accept that request.", EReasonAction::None, 0, false},
	{EReason::NavHttp5xx, "nav.http_5xx", "KOG-NAV-0004", "Something went wrong on our side. Try again in a moment.", EReasonAction::Retry, 0, true},
	{EReason::NavChallenge, "nav.challenge", "KOG-NAV-0005", "The page needs a quick check first, so it opens as a normal page.", EReasonAction::None, 0, false},
	{EReason::NavStaleChunk, "nav.stale_chunk", "KOG-NAV-0006", "The website was updated while this page was open. Reload the page to continue.", EReasonAction::Retry, 0, true},
	{EReason::NavNotFound, "nav.not_found", "KOG-NAV-0007", "The page you are looking for is not here. It may have moved, or never existed.", EReasonAction::None, 404, false},
	{EReason::NavMethodNotAllowed, "nav.method_not_allowed", "KOG-NAV-0008", "This address does not accept that kind of request.", EReasonAction::None, 405, false},
	{EReason::NetDnsFailed, "net.dns_failed", "KOG-NET-0001", "The name of a KoG host could not be looked up. Check your connection and your DNS settings.", EReasonAction::Retry, 0, true},
	{EReason::NetTimeout, "net.timeout", "KOG-NET-0002", "The answer took too long. Try again in a moment.", EReasonAction::Retry, 504, true},
	{EReason::NetClockSkew, "net.clock_skew", "KOG-NET-0003", "The clock of this computer is far from the real time, which breaks sign-ins and certificates. Set the clock to automatic.", EReasonAction::CheckClock, 0, false},
	{EReason::JoinServerFull, "join.server_full", "KOG-JON-0001", "This server is full.", EReasonAction::Wait, 0, true},
	{EReason::JoinBanned, "join.banned", "KOG-JON-0002", "You cannot join this server.", EReasonAction::ContactStaff, 0, false},
	{EReason::JoinPasswordWrong, "join.password_wrong", "KOG-JON-0003", "The password is wrong.", EReasonAction::None, 0, false},
	{EReason::JoinMaintenance, "join.maintenance", "KOG-JON-0004", "This server is in maintenance. Try again in a few minutes.", EReasonAction::Wait, 0, true},
	{EReason::JoinVersionMismatch, "join.version_mismatch", "KOG-JON-0005", "This server needs a different client version.", EReasonAction::UpdateClient, 0, false},
	{EReason::JoinMapMismatch, "join.map_mismatch", "KOG-JON-0006", "Your copy of the map does not match the server. Try again so the map downloads again.", EReasonAction::Retry, 0, true},
	{EReason::CommandPermissionDenied, "command.permission_denied", "KOG-CMD-0001", "You are not allowed to do that.", EReasonAction::None, 403, false},
	{EReason::LimitRateLimited, "limit.rate_limited", "KOG-LIM-0001", "You sent a lot of requests in a short time. Try again in a moment.", EReasonAction::Wait, 429, true},
	{EReason::LimitRefused, "limit.refused", "KOG-LIM-0002", "This request was refused.", EReasonAction::None, 403, false},
	{EReason::UpdateUnreachable, "update.unreachable", "KOG-UPD-0001", "The update check could not reach the update server. Try again later.", EReasonAction::Retry, 0, true},
	{EReason::UpdateSignatureInvalid, "update.signature_invalid", "KOG-UPD-0002", "The update did not pass its signature check, so it was not installed.", EReasonAction::ContactStaff, 0, false},
	{EReason::GenericUnknown, "generic.unknown", "KOG-SRV-0001", "Something went wrong. Try again, and tell us if it keeps happening.", EReasonAction::Retry, 500, true},
	{EReason::GenericBadRequest, "generic.bad_request", "KOG-SRV-0002", "This request could not be completed.", EReasonAction::None, 400, false},
	{EReason::GenericUnauthorized, "generic.unauthorized", "KOG-SRV-0003", "You need to sign in to do that.", EReasonAction::Relogin, 401, false},
	{EReason::GenericForbidden, "generic.forbidden", "KOG-SRV-0004", "You do not have access to this page.", EReasonAction::None, 403, false},
	{EReason::GenericServerError, "generic.server_error", "KOG-SRV-0005", "Something went wrong on our side, not on yours. Try again in a moment.", EReasonAction::Retry, 500, true},
	{EReason::GenericUnavailable, "generic.unavailable", "KOG-SRV-0006", "The service is busy or being updated. Try again in a moment.", EReasonAction::Wait, 503, true},
};

inline const SReasonInfo *ReasonInfo(EReason Reason)
{
	for(const SReasonInfo &Info : REASON_INFO)
		if(Info.m_Reason == Reason)
			return &Info;
	return nullptr;
}

inline EReason ReasonFromSlug(const char *pSlug)
{
	for(const SReasonInfo &Info : REASON_INFO)
		if(strcmp(Info.m_pSlug, pSlug) == 0)
			return Info.m_Reason;
	return EReason::UnknownValue;
}

#endif
