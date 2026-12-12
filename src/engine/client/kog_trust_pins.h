#ifndef ENGINE_CLIENT_KOG_TRUST_PINS_H
#define ENGINE_CLIENT_KOG_TRUST_PINS_H

// Hex public keys of the KoG certificate authority (the trust anchor), per client channel. They are the public
// halves of the keys that infra-github publishes as DNS TXT records (_kogkey) and web2 signs the trust list with.
// "" = not set: without a pinned key the client does not check certificates and answers as before.
// Stable uses the production anchor, still not published. Canary and dev pin both staging anchors of
// cloudflare/zone/trust-anchors.yaml (dev.kog.tw and canary.kog.tw): their builds use the dev environment until the canary
// servers are online (KOG_PRERELEASE_HOST), and the two roots are not used for anything else.
// Two entries so a rotation overlaps: the new key is added one release before the old one is dropped.
// A key is the base64 of that file turned into hex (docs/SERVER-CERTIFICATES.md).
// BEGIN stable
static const char *const KOG_TRUST_ANCHORS_STABLE[] = {"", ""};
#define KOG_TRUST_ENVIRONMENT_STABLE "production"
// END stable

// BEGIN canary
static const char *const KOG_TRUST_ANCHORS_CANARY[] = {
	"443c59da64418d368a8c20eb7fc8a13c5013845e672a1539f36eecb2ab27947a", // canary.kog.tw
	"b0d4b164c321f15729c41c4de17dc0d08fe29f258a8f73abf91fa36868c413a1", // dev.kog.tw
};
#define KOG_TRUST_ENVIRONMENT_CANARY "staging"
// END canary

// BEGIN dev
static const char *const KOG_TRUST_ANCHORS_DEV[] = {
	"b0d4b164c321f15729c41c4de17dc0d08fe29f258a8f73abf91fa36868c413a1", // dev.kog.tw
	"443c59da64418d368a8c20eb7fc8a13c5013845e672a1539f36eecb2ab27947a", // canary.kog.tw
};
#define KOG_TRUST_ENVIRONMENT_DEV "staging"
// END dev

#endif
