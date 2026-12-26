# ADR-0007 — `develop` as the only permanent branch

Status: Accepted (owner decision, 20 December 2026). Supersedes the branch model of [ADR-0006](0006-release-governance.md); its release gates stay in force. Requirements: P-01…P-09.

## Context

`main` was meant to hold stable versions only. No stable version had been published from it: it held a snapshot of `develop` from 13 December 2026, 627 commits behind, plus two README commits, and as the default branch it showed an outdated README. OTA updates read GitHub releases, not a branch. The second branch added a merge step and a second README without protecting anything that tags and release gates do not already protect.

## Alternatives

Keep `main` for stable versions only, with `develop` as the default branch; rename `develop` to `main`; or keep `develop` alone and mark every version, the stable one included, with a tag and a GitHub release.

## Decision

`develop` is the only permanent branch and the default branch. Betas, release candidates and stable versions are all built from it by `release.yml`. A stable `X.Y.Z` is built only on the commit of a published release candidate `vX.Y.Z-rc.N`, or on a later commit that changes Markdown files only (release notes, changelog, README); the workflow checks it. An urgent fix of a stable version uses a temporary `hotfix/X.Y.Z` branch, with the owner's approval, as before. The last head of `main` is kept by the tag `archive/main`. The `gh-pages` branch, which hosts the website and the downloads of versions up to 2.1.0-beta.10, is publication output, not a development branch.

## Consequences

No merge step before a stable release; the code of a stable version is provably the code of its validated candidate. `develop` stays frozen during the RC phase, as the development cycle already requires. The stable release is the GitHub release marked "latest", which the Stable update channel reads. `main` can be recreated from `archive/main` if ever needed.

Sources: [development cycle](../../cycle-de-developpement.md), [release workflow](../../../.github/workflows/release.yml).
