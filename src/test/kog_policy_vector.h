#ifndef TEST_KOG_POLICY_VECTOR_H
#define TEST_KOG_POLICY_VECTOR_H

// A copy of test_vectors/client-policy.json of KoG-teeworlds/protocol (written by scripts/client_policy_vector.py there): how a build
// string is read and what a policy decides for it. Copy it again when the protocol repository writes a new one.
inline constexpr const char *KOG_POLICY_VECTOR = R"JSON(
{
  "builds": [
    {
      "build": "0.1.0-canary.54",
      "parsed": [
        0,
        1,
        0,
        "canary",
        54
      ]
    },
    {
      "build": "0.1.0-canary.59",
      "parsed": [
        0,
        1,
        0,
        "canary",
        59
      ]
    },
    {
      "build": "0.1.0-canary.60",
      "parsed": [
        0,
        1,
        0,
        "canary",
        60
      ]
    },
    {
      "build": "0.1.0-canary.68",
      "parsed": [
        0,
        1,
        0,
        "canary",
        68
      ]
    },
    {
      "build": "0.2.0-canary.1",
      "parsed": [
        0,
        2,
        0,
        "canary",
        1
      ]
    },
    {
      "build": "0.1.0",
      "parsed": [
        0,
        1,
        0,
        "stable",
        0
      ]
    },
    {
      "build": "1.0.0",
      "parsed": [
        1,
        0,
        0,
        "stable",
        0
      ]
    },
    {
      "build": "0.1.0-dev.3",
      "parsed": [
        0,
        1,
        0,
        "dev",
        3
      ]
    },
    {
      "build": "0.1.0-canary.0",
      "parsed": null
    },
    {
      "build": "0.1.0-canary",
      "parsed": null
    },
    {
      "build": "0.1",
      "parsed": null
    },
    {
      "build": "2026.12.39",
      "parsed": [
        2026,
        12,
        39,
        "stable",
        0
      ]
    },
    {
      "build": "0.1.0-beta.1",
      "parsed": null
    },
    {
      "build": "",
      "parsed": null
    },
    {
      "build": "0.1.0-canary.68 ",
      "parsed": null
    },
    {
      "build": "00001.0.0",
      "parsed": null
    }
  ],
  "decisions": [
    {
      "build": "0.1.0-canary.68",
      "decision": "ok",
      "name": "canary.68 is above the minimum",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.60",
      "decision": "ok",
      "name": "canary.60 is the minimum",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.59",
      "decision": "hard",
      "name": "canary.59 is below it and there is no grace",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "hard",
      "name": "canary.54 is below it",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.2.0-canary.1",
      "decision": "ok",
      "name": "a later version of the same channel passes",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "soft",
      "name": "below the minimum inside the grace is soft",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": 1800259200,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "hard",
      "name": "below the minimum after the grace is hard",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": 1799999999,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.68",
      "decision": "hard",
      "name": "a revoked build is hard even above the minimum",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [
          "0.1.0-canary.68"
        ],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.68",
      "decision": "hard",
      "name": "a revoked build is hard inside the grace",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": 1800086400,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [
          "0.1.0-canary.68"
        ],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0",
      "decision": "ok",
      "name": "a stable build is not judged by a canary policy",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-dev.3",
      "decision": "ok",
      "name": "a dev build is not judged by a canary policy",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "ok",
      "name": "a policy for another channel is ignored",
      "now": 1800000000,
      "policy": {
        "channel": "stable",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "ok",
      "name": "no policy is ok",
      "now": 1800000000,
      "policy": null
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "ok",
      "name": "an unverified policy is ok",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": false
      }
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "hard",
      "name": "an expired policy still counts for 14 days",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1798876800,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "ok",
      "name": "a policy that expired more than 14 days ago is ignored",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1798704000,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-beta.1",
      "decision": "ok",
      "name": "a build that is not a build string is ok",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0-canary.60",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "ok",
      "name": "a minimum that is not a build is ignored",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "soon",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0-canary.54",
      "decision": "ok",
      "name": "a minimum of another channel is ignored",
      "now": 1800000000,
      "policy": {
        "channel": "canary",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.1.0",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    },
    {
      "build": "0.1.0",
      "decision": "hard",
      "name": "stable minimum judges a stable build",
      "now": 1800000000,
      "policy": {
        "channel": "stable",
        "expires": 1802505600,
        "grace_until": null,
        "issued": 1799913600,
        "min_build": "0.2.0",
        "reason": "KOG-CLI-0001",
        "revoked_builds": [],
        "seq": 7,
        "verified": true
      }
    }
  ],
  "now": 1800000000,
  "stale_after_seconds": 1209600
}
)JSON";

#endif
