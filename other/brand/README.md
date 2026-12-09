# KoG brand assets

Unmodified copies of the official King of Gores logos from
[KoG-teeworlds/brand_and_media](https://github.com/KoG-teeworlds/brand_and_media), commit
`212e66b584c3953d2330df825c193ac464df351e` (`brand/logo/` and `LICENSE`), plus the fox recoloured for the dev (blue) and canary (purple) environments, `brand/logo/env/<environment>/`, which the owner approved for internal services and that the canary and dev clients use as their icon (see docs/BRANDING.md).

These files are **not** under the zlib licence of the client code. They are licensed under
[Creative Commons Attribution-NonCommercial-NoDerivatives 4.0](LICENSE). Do not edit, recolour, crop or redraw them.
The KoG design team approved using them in the KoG client. Forks that are not KoG must replace them with their own.
The logo does not mean a build is an official KoG release.

Never copy files here by hand: `scripts/kog/sync_brand.sh` downloads them at the pinned commit and checks
`SHA256SUMS`; `scripts/kog/check_brand_assets.sh` (run in CI) fails if a file differs.
