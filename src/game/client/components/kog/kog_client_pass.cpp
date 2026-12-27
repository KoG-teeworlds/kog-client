#include "kog_client_pass.h"

#include <base/secure.h>
#include <base/str.h>
#include <base/time.h>

#include <engine/shared/config.h>
#include <engine/shared/kog_client_pass.h>
#include <engine/shared/kog_uri.h>

#include <game/client/gameclient.h>

static_assert(static_cast<int>(KogClientPass::SEED_SIZE) == static_cast<int>(KogLogin::SEED_SIZE) && static_cast<int>(KogClientPass::SIGNATURE_SIZE) == static_cast<int>(KogLogin::SIGNATURE_SIZE) && static_cast<int>(KogClientPass::DEVICE_ID_SIZE) == static_cast<int>(KogLogin::UUID_SIZE), "sizes of kog_login.h");

void CKogClientPass::Clear()
{
	if(m_pRequest)
	{
		if(m_pRequest->Done())
			m_pRequest->WipeSecrets();
		m_pRequest = nullptr;
	}
	m_ExpiresAt = 0;
}

bool CKogClientPass::Holds() const
{
	return g_Config.m_ClKogClientPass != 0 && m_ExpiresAt > (int64_t)time_timestamp();
}

void CKogClientPass::OnKeyChanged()
{
	Clear();
	Ask();
}

bool CKogClientPass::BaseHost(char *pHost, size_t HostSize, char *pBase, size_t BaseSize) const
{
	str_copy(pBase, g_Config.m_ClKogAccountUrl, BaseSize);
	size_t Length = str_length(pBase);
	while(Length > 0 && pBase[Length - 1] == '/')
		pBase[--Length] = '\0';
	KogUri::SWebOrigin Origin;
	if(!KogUri::IsWebUrl(pBase, g_Config.m_HttpAllowInsecure != 0) || !KogUri::ParseWebOrigin(pBase, Length, &Origin) || Origin.m_HasPath || Origin.m_Host.empty() || Origin.m_Host.size() >= HostSize)
		return false;
	str_copy(pHost, Origin.m_Host.c_str(), HostSize);
	return true;
}

void CKogClientPass::Ask()
{
	if(g_Config.m_ClKogClientPass == 0 || !GameClient()->m_KogLogin.KeyUsable())
		return;
	char aHost[256], aBase[256], aUrl[300], aDeviceId[64];
	uint8_t aSeed[KogLogin::SEED_SIZE];
	if(!BaseHost(aHost, sizeof(aHost), aBase, sizeof(aBase)) || !GameClient()->m_KogLogin.LoadDeviceId(aDeviceId, sizeof(aDeviceId)) || !GameClient()->m_KogLogin.LoadSeed(aSeed))
		return;
	uint8_t aDevice[KogLogin::UUID_SIZE];
	uint8_t aNonce[KogClientPass::NONCE_SIZE];
	uint8_t aSignature[KogLogin::SIGNATURE_SIZE];
	const int64_t Now = time_timestamp();
	secure_random_fill(aNonce, sizeof(aNonce));
	const bool Signed = KogLogin::ParseUuid(aDeviceId, aDevice) && KogClientPass::SignFeatures(aSeed, aHost, Now, aNonce, aDevice, aSignature);
	KogLogin::Wipe(aSeed, sizeof(aSeed));
	if(!Signed)
		return;
	char aNonceText[KogClientPass::NONCE_LENGTH + 1];
	char aSignatureText[KogLogin::PROOF_LENGTH + 1];
	KogLogin::Base64UrlEncode(aNonceText, sizeof(aNonceText), aNonce, sizeof(aNonce));
	KogLogin::Base64UrlEncode(aSignatureText, sizeof(aSignatureText), aSignature, sizeof(aSignature));
	str_format(aUrl, sizeof(aUrl), "%s%s", aBase, KogClientPass::FEATURES_PATH);
	std::shared_ptr<IHttpRequest> pRequest = HttpGet(aUrl);
	char aHeader[160];
	str_format(aHeader, sizeof(aHeader), "X-KoG-Device: %s", aDeviceId);
	pRequest->Header(aHeader);
	str_format(aHeader, sizeof(aHeader), "X-KoG-Time: %lld", (long long)Now);
	pRequest->Header(aHeader);
	str_format(aHeader, sizeof(aHeader), "X-KoG-Nonce: %s", aNonceText);
	pRequest->Header(aHeader);
	str_format(aHeader, sizeof(aHeader), "X-KoG-Signature: %s", aSignatureText);
	pRequest->Header(aHeader);
	pRequest->KogUserAgent();
	pRequest->LogProgress(HTTPLOG::NONE);
	pRequest->FailOnErrorStatus(false);
	pRequest->FollowRedirects(false);
	pRequest->Sensitive(true);
	pRequest->MaxResponseSize(16 * 1024);
	pRequest->Timeout(CTimeout{5000, 10000, 0, 0});
	m_pRequest = pRequest;
	Http()->Run(pRequest);
}

void CKogClientPass::OnRender()
{
	const bool Wanted = g_Config.m_ClKogClientPass != 0;
	if(Wanted != m_Wanted)
	{
		m_Wanted = Wanted;
		OnKeyChanged();
	}
	if(m_pRequest && m_pRequest->Done())
		Finish();
}

void CKogClientPass::Finish()
{
	unsigned char *pBody = nullptr;
	size_t Length = 0;
	int64_t ExpiresAt = 0;
	KogClientPass::EOutcome Outcome = KogClientPass::EOutcome::OTHER;
	if(m_pRequest->State() == EHttpState::DONE)
	{
		m_pRequest->Result(&pBody, &Length);
		Outcome = KogClientPass::ReadFeatures(m_pRequest->StatusCode(), (const char *)pBody, Length, (int64_t)time_timestamp(), &ExpiresAt);
	}
	m_pRequest->WipeSecrets();
	m_pRequest = nullptr;
	m_ExpiresAt = Outcome == KogClientPass::EOutcome::HOLDS ? ExpiresAt : 0;
}
