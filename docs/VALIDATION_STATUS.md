# Validation status

**Status date:** 2026-10-20<br>
**Scope:** LeanDoc 0.1.0, tested on branch `test/v0.1` (phase 3 of the
[execution plan](EXECUTION_PLAN.md)) and published from `main`; the Linux
session, GitHub Actions runners for Windows, macOS, and Linux, and the reader
in headless Chromium<br>
**Current public release:** LeanDoc 0.8.0

This page records the result of every ID in the [test plan](TEST_PLAN.md),
with the evidence rules of [ACCEPTANCE.md](ACCEPTANCE.md). The defects found
and how each was fixed are in the [test report](TEST_REPORT.md). Every
figure below is a test-gate figure from a cloud session or a CI runner. None
of them is a product claim: published figures come only from the owner's
laptop run of `tests/owner/`.

## v0.8.0 publication

LeanDoc 0.8.0, a minor release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.8.0).
It adds reading positions and the speed changes of #107. The tag `v0.8.0` is on
`8abafa13303fa861e826f8ba64f1994eab0c4f0e`, the merge commit of #108.
Tag build [run 52843490720](https://github.com/abooodbah/leandoc/actions/runs/52843490720)
published the release.
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for all
four files below.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.8.0-windows-x64.zip` | 1,266,683 | `ea37b77a828e77a72fe2ce314473b09ad646a56859697731d909e6ba65ae3718` |
| `LeanDoc-v0.8.0-linux-x86_64.deb` | 757,288 | `f04c0fae901fed01f53951d3d4301c65d11f76099ff9f50c6b4a250dffdec109` |
| `LeanDoc-v0.8.0-linux-x86_64.AppImage` | 1,681,912 | `26b32ff7a3439ff36b17aac489703da5e078dd3efa2418e0d6c03bc3912508d9` |
| `LeanDoc-v0.8.0-macos-universal-preview.zip` | 1,089,997 | `6887a0d55db750e4cd3487a54af64ec9ead4cd04ff5ba5f8baf2694b75806e3d` |

| Check | Result |
| --- | --- |
| Pull requests in 0.8.0 | #105, #106 (site), #107 (reading positions and speed), #108 (version bump) |
| Distribution | Scoop and Homebrew moved to 0.8.0, Chocolatey 0.8.0 was pushed (in moderation) and winget pull request microsoft/winget-pkgs#522476 was opened on 2026-12-30. The Store submission follows. |

## v0.7.1 publication

LeanDoc 0.7.1, a patch release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.7.1).
It carries six performance changes, #97 to #102, timed on Linux only. The tag
`v0.7.1` is on `36ba56c2f284540b2d9d2d60fa184f4d74cc7fe6`, the merge commit of #103.
Tag build [run 51466067541](https://github.com/abooodbah/leandoc/actions/runs/51466067541)
published the release.
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for all
four files below.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.7.1-windows-x64.zip` | 1,208,656 | `a8c236896aa30df891f9f0e5c360763b577ac4d63871937f6c52d60789cf6b85` |
| `LeanDoc-v0.7.1-linux-x86_64.deb` | 732,412 | `2fec4477b970e947626827fe9e422dd3d64b7a7acaac76c3a3d182f33593d43c` |
| `LeanDoc-v0.7.1-linux-x86_64.AppImage` | 1,657,336 | `a3756ec8ed54fb3b6b859008311ea4360773db8f0d0da98056539bd1f8b74ad1` |
| `LeanDoc-v0.7.1-macos-universal-preview.zip` | 1,061,253 | `e50dbb70d834a7484717670802a7422a8544252fe1177aa52979b5528c7f319e` |

| Check | Result |
| --- | --- |
| Pull requests in 0.7.1 | #97 to #102 (performance), #103 (version bump) |
| Distribution | Scoop and Homebrew moved to 0.7.1, Chocolatey 0.7.1 was pushed (in moderation) and a winget pull request was opened on 2026-12-23. The Store submission follows. |

## v0.7.0 publication

LeanDoc 0.7.0, a minor release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.7.0).
It adds the web editor setting (#93) and the Russian interface (#94). The
annotated tag `v0.7.0` is on `a062c6f204e4329480936902652fa870c5368b87`, the
merge commit of #95. Tag build
[run 50711975246](https://github.com/abooodbah/leandoc/actions/runs/50711975246)
published the release, and
[run 50711975153](https://github.com/abooodbah/leandoc/actions/runs/50711975153)
built the Store package `LeanDoc-v0.7.0-store-msix`.
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for all
four files below.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.7.0-windows-x64.zip` | 1,206,286 | `fe1465e31e5ca4247f86253ce7efbbb5be59f1412f944dfbd25c5fd198afb7d3` |
| `LeanDoc-v0.7.0-linux-x86_64.deb` | 780,892 | `3956259708667f4f0f5fc4245c5b9cfb1f547b952bc76cb8d267add347809581` |
| `LeanDoc-v0.7.0-linux-x86_64.AppImage` | 1,706,488 | `7f9fc56f49814852cc0c847b84cbbec4d233784b4d5de921a144e362173bed98` |
| `LeanDoc-v0.7.0-macos-universal-preview.zip` | 1,056,461 | `b6d10d0c542e1f7c0e19fcd6a32ba4093d65fca3f169cc80a0874e096f05ca6c` |

| Check | Result |
| --- | --- |
| Pull requests in 0.7.0 | #93 (web editor setting), #94 (Russian interface), #95 (version bump) |
| Distribution | Scoop and Homebrew moved to 0.7.0, Chocolatey 0.7.0 was pushed (in moderation) and winget pull request microsoft/winget-pkgs#512732 opened on 2026-12-21. The Store package for 0.7.0 is built; the Store submission follows. |

## v0.6.2 publication

LeanDoc 0.6.2, a patch release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.6.2).
Page view starts more pages where Word does (#85, #86, #87, #88, #89). The
changes are in the reader (`assets/reader.js`, `assets/fixups.js`,
`assets/reader.css`); the Windows, Linux and macOS hosts did not change, and
the installer changed only its fallback version number. The annotated tag
`v0.6.2` is on `db0f614b04feaef426621863edbfe30ed7fc4f39`, the merge commit
of #90. Tag build
[run 49590629499](https://github.com/abooodbah/leandoc/actions/runs/49590629499)
published the release, and
[run 49590629650](https://github.com/abooodbah/leandoc/actions/runs/49590629650)
built the Store package `LeanDoc-v0.6.2-store-msix`.
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for the
Windows ZIP.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.6.2-windows-x64.zip` | 1,197,875 | `cc7d0f1edabedd511c2e595bb7bddcab2e5d67e2be1564128f04927775113728` |
| `LeanDoc-v0.6.2-linux-x86_64.deb` | 774,138 | `4da7a47b6768f6b62d4cf9a828d6ee711c3be8e91710e5546001a3c266f433a7` |
| `LeanDoc-v0.6.2-linux-x86_64.AppImage` | 1,698,296 | `fcae1947bc3a3e381143f747e2da41da3f97c9315625ba3e2bdc38d07752703c` |
| `LeanDoc-v0.6.2-macos-universal-preview.zip` | 1,047,474 | `c60b62a69358d55e9a280e3d7fda89b30b620a5441232ae65162eeab18f4e537` |

| Check | Result |
| --- | --- |
| Pull requests in 0.6.2 | #85, #86, #87, #88, #89 (page starts), #90 (version bump) |
| Word page starts | Windows 11 with Calibri, 38 public documents, seed 802 split: 0.6.1 matched 583/977 scored and 243/319 held-out starts, 0.6.2 matches 624/977 and 253/319; exact page counts 14 to 18 of 27 scored |
| Distribution | Scoop and Homebrew moved to 0.6.2 and Chocolatey 0.6.2 was pushed (in moderation) on 2026-12-15; winget pull request microsoft/winget-pkgs#507341 opened the same day. The Store package for 0.6.2 is built; the Store submission follows. |

## v0.6.1 publication

LeanDoc 0.6.1, a patch release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.6.1).
On macOS the document window now opens at the size and position it was left
at, on the same display (#77, fixing #76). The new window placement code
(`src/core/WindowFrame.h`) is used only by the macOS host. The reader and the
Windows and Linux hosts did not change, and the installer changed only its
fallback version number. The annotated tag `v0.6.1` is on
`11a8b753465331ef2e6caaa77701c43bc5905c5c`, the merge commit of #78, created
by "Tag a release"
([run 48319208012](https://github.com/abooodbah/leandoc/actions/runs/48319208012)).
Tag build
[run 48319252829](https://github.com/abooodbah/leandoc/actions/runs/48319252829)
published the release.
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for the
release assets. No Store package was built for 0.6.1: the Store keeps 0.6.0,
because 0.6.1 changes only macOS.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.6.1-windows-x64.zip` | 1,194,992 | `ca16d2524492d7eed54220db674e5a8dcfb2983a795bd2cc49e6e4d61cef5999` |
| `LeanDoc-v0.6.1-linux-x86_64.deb` | 771,228 | `40f8ade37e19f8c5821250e230ded714dab125c140a9083eb8fccf762c287ab5` |
| `LeanDoc-v0.6.1-linux-x86_64.AppImage` | 1,694,200 | `f980e69005ed87d8d8326e03ff6e60bf362225c7ca49b80f688c87c62de847df` |
| `LeanDoc-v0.6.1-macos-universal-preview.zip` | 1,044,921 | `389ae850b864a30cc9c31d31b2f2907df154c904cb7f2bc8891275d3a84cb9a0` |

| Check | Result |
| --- | --- |
| Pull requests in 0.6.1 | #77 (macOS window size and position), #78 (version bump) |
| Distribution | Scoop and Homebrew moved to 0.6.1 and Chocolatey 0.6.1 was pushed (in moderation) on 2026-12-09; winget pull request microsoft/winget-pkgs#501611 opened the same day. The Store stays on 0.6.0 (submission 13, in certification). |

## v0.6.0 publication

LeanDoc 0.6.0, a minor release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.6.0).
It opens OpenDocument text (`.odt`) in the reading view (#73), adds a Linux
AppImage (#68), and adds "Source and issues" and "Other Lean apps" links to
Settings (#74). The annotated tag `v0.6.0` is on
`fe76451fe9e7fead6c632b1626b2307d7457aeec`, the merge commit of #75, created
by "Tag a release"
([run 47817986383](https://github.com/abooodbah/leandoc/actions/runs/47817986383)).
Tag build
[run 47818010226](https://github.com/abooodbah/leandoc/actions/runs/47818010226)
published the release.
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for the
Windows ZIP. The Store package workflow
([run 47962488300](https://github.com/abooodbah/leandoc/actions/runs/47962488300))
built `LeanDoc-v0.6.0-x64.msix` (1,271,862 bytes, SHA-256
`d0912edb549ef007f9675e4681437362f0c389c8a7b7984f4042546cb5801c02`), version
0.6.0.0, Identity Name `LeanAppsStudio.LeanDoc`. It declares `.odt` among its
file types.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.6.0-windows-x64.zip` | 1,194,995 | `546c20acc0026ff1de0f9fa17efa19fe817f86bb5b4a24feefe8b16e93abeb38` |
| `LeanDoc-v0.6.0-linux-x86_64.deb` | 771,170 | `0bc6111fcb88c9ff0a3134fe1bad2c2d3e764edcf3f829a7c32cc0ed184c4db1` |
| `LeanDoc-v0.6.0-linux-x86_64.AppImage` | 1,694,200 | `171671ba9c15cb3e864f5daf541543fe22b721d1cc02b8c8ab376673a9893fee` |
| `LeanDoc-v0.6.0-macos-universal-preview.zip` | 1,040,544 | `d620a56b075673f6ecb4239ef2d33317130fb9db918dca740bb396126e196ef5` |

| Check | Result |
| --- | --- |
| Pull requests in 0.6.0 | #68 (AppImage), #73 (OpenDocument text), #74 (Settings links), #75 (version bump) |
| Install | The published ZIP's installer put 0.6.0 over 0.5.0 for the current user on the maintainer's laptop |
| Distribution | Scoop and Homebrew moved to 0.6.0 and Chocolatey 0.6.0 was pushed (in moderation) on 2026-12-08; winget pull request microsoft/winget-pkgs#499523 opened the same day and was merged. Store submission 13 went to certification on 2026-12-09. |

## v0.5.0 publication

LeanDoc 0.5.0, a minor release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.5.0).
It draws the equations that showed a marker (#63), shows the version in
Settings with an optional daily update check that is off by default (#64),
and adds a default app button and a first-run panel (#65). The annotated tag
`v0.5.0` is on `a97ef2b8ffe1c5d7036e009e0667994021594778`, the merge commit
of #66, created by "Tag a release"
([run 46765236684](https://github.com/abooodbah/leandoc/actions/runs/46765236684)).
Tag build
[run 46765262347](https://github.com/abooodbah/leandoc/actions/runs/46765262347)
published the release.
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for the
three assets below. The Store package workflow
([run 46768017816](https://github.com/abooodbah/leandoc/actions/runs/46768017816))
built `LeanDoc-v0.5.0-x64.msix` (1,159,095 bytes, SHA-256
`e5b0400569a2147e2bd3538292a117a44b61cb30c2f0c1fe6de0952b56d854b3`), version
0.5.0.0, Identity Name `LeanAppsStudio.LeanDoc`, display name `LeanDoc Word
Viewer`, with no placeholder identity values. Its only capability is
`runFullTrust`, and it declares `en-us` as its only language.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.5.0-windows-x64.zip` | 1,084,903 | `79e9161c75bf4d08d364bd5ab7bd4058887f1100f5c0a8b6996768bb8143a72e` |
| `LeanDoc-v0.5.0-linux-x86_64.deb` | 722,876 | `a8868ad292cbbc5658e19f6278e0a6aceb8dc1404554cf7e0ef8a859e49fdac5` |
| `LeanDoc-v0.5.0-macos-universal-preview.zip` | 945,063 | `9039ad9bf61bac6af3292331e698719d6fe487ef40018b8d5f2891699854c174` |

The downloaded files matched their sidecars; the Windows ZIP's `LeanDoc.exe`
is 655,360 bytes (594,944 in 0.4.1).

| Check | Result |
| --- | --- |
| Pull requests in 0.5.0 | #63 (equations), #64 (version and update check), #65 (default app button and first-run panel), #66 (version bump) |
| Linux performance and memory | `perf-memory (Linux)` passed on #64, #65 and #66 (runs 46745648932, 46760685224 and 46760733335) |
| Install | The published ZIP's installer put 0.5.0 over 0.4.1 for the current user on the maintainer's laptop; the installed `LeanDoc.exe` is the published file |
| Distribution | Scoop and Homebrew moved to 0.5.0, winget pull request microsoft/winget-pkgs#494518 opened, Chocolatey 0.5.0 pushed (in moderation), all on 2026-12-01. The Store update was prepared the same day. |

## v0.4.1 publication

LeanDoc 0.4.1, a patch release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.4.1).
It carries the page parity changes of the November contest (#58; method and
results in [parity-contest-2026-11.md](parity-contest-2026-11.md)) and the
fix for a drawing whose graphic or picture data is missing. The core and
the reader changed in this release; the hosts and the installer did not.
The annotated tag `v0.4.1` is on
`bf090911167fc3ddae85559dae078ec031113135`, the merge commit of #61,
created by "Tag a release"
([run 46127133168](https://github.com/abooodbah/leandoc/actions/runs/46127133168)).
Tag build
[run 46127153025](https://github.com/abooodbah/leandoc/actions/runs/46127153025)
published the release on its first attempt, with no failed job.
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for the
three assets below. The Store package workflow
([run 46128159246](https://github.com/abooodbah/leandoc/actions/runs/46128159246))
built `LeanDoc-v0.4.1-x64.msix` (1,107,719 bytes, SHA-256
`f90cd4405560f27444ec7c9440cb6d7b0e6d6e124aac1c004ce1d57fdf6b56d7`), version
0.4.1.0, Identity Name `LeanAppsStudio.LeanDoc`, display name `LeanDoc Word
Viewer`, with no placeholder identity values. The package still declares
`en-us` as its only language.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.4.1-windows-x64.zip` | 1,033,354 | `a4221afc25e048e0c1da2e3b7953dba7b4bf8b357b990c259f8f0c9ea1974040` |
| `LeanDoc-v0.4.1-linux-x86_64.deb` | 686,324 | `937715cbb05fe093bf0f6dcc56fca1dbc5ee7f5381694a364fd425309acb7183` |
| `LeanDoc-v0.4.1-macos-universal-preview.zip` | 883,421 | `1af32fdf8ea33e3dd6ff3c2dbe19daa4737bf434a249407f7fcb750ce5dc8611` |

The downloaded files matched their sidecars; the Windows ZIP's `LeanDoc.exe`
is 594,944 bytes (593,920 in 0.4.0).

| Check | Result |
| --- | --- |
| Pull requests in 0.4.1 | #58 (page parity, each change tests first), #61 (version bump) |
| Distribution | Scoop and Homebrew moved to 0.4.1, winget pull request microsoft/winget-pkgs#491715 opened, both on 2026-11-28. Chocolatey 0.4.1 waits until 0.3.3 and 0.4.0 leave moderation. The Store update is not submitted yet. |

## v0.4.0 publication

LeanDoc 0.4.0, a minor release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.4.0).
It adds a Simplified Chinese and a Japanese interface that follows the
system language, with a Language choice in Settings (#53), and carries
three fixes: a document whose pictures keep their image inside a
compatibility block opens instead of failing to display (#55), a kept
paragraph taller than a page is split across pages, and nonbreaking hyphens
show (#50). The hosts and the core changed in this release. The annotated
tag `v0.4.0` is on `0be62d9186ba252e60978b916ea79cd9ff2844b9`, the merge
commit of #56, created by "Tag a release"
([run 45642995344](https://github.com/abooodbah/leandoc/actions/runs/45642995344)).
Tag build
[run 45643032208](https://github.com/abooodbah/leandoc/actions/runs/45643032208)
published the release on its first attempt, with no failed job.
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for the
three assets below, signed by `build.yml@refs/tags/v0.4.0`. The Store package
workflow
([run 45645681094](https://github.com/abooodbah/leandoc/actions/runs/45645681094))
built `LeanDoc-v0.4.0-x64.msix` (1,090,287 bytes, SHA-256
`7ccb266c1866abede47ed5fbf3e8cfc2ed19a96fbab9877235eb5cce137ec899`), version
0.4.0.0, Identity Name `LeanAppsStudio.LeanDoc`, display name `LeanDoc Word
Viewer`, with no placeholder identity values. The package still declares
`en-us` as its only language.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.4.0-windows-x64.zip` | 1,016,836 | `efdcb1f18ea033d29c687fa2cdf36598da1a8c5fd730d55ac353f8b65d11dfed` |
| `LeanDoc-v0.4.0-linux-x86_64.deb` | 670,000 | `216e230bdcd88f7207f87d02517bc7f34d732fb46d98909ad22ee7e18139fae6` |
| `LeanDoc-v0.4.0-macos-universal-preview.zip` | 867,064 | `9fdf2e5d791117a4bb6b6b508830459cd20978d17fc4da7b2ade11089c109814` |

The downloaded files matched their sidecars; the Windows ZIP's `LeanDoc.exe`
is 593,920 bytes (582,656 in 0.3.3).

| Check | Result |
| --- | --- |
| Pull requests in 0.4.0 | #53 (interface languages, tests first), #55 (pictures in a compatibility block, tests first), #50 (kept paragraphs and nonbreaking hyphens, tests first), #56 (version bump) |
| Distribution | Scoop and Homebrew moved to 0.4.0, winget pull request microsoft/winget-pkgs#489328 opened, Chocolatey package pushed (in moderation), all on 2026-11-25. The Store update is not submitted yet. |

## v0.3.3 publication

LeanDoc 0.3.3, a patch release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.3.3).
It carries one reader fix (#47): at zooms other than 100%, a section of a
split page grows until its text is back inside it, so nothing is cut off the
bottom of the page; at 100% pages are laid out as in 0.3.2. The native code
is the same as in 0.3.2. The annotated tag `v0.3.3` is on
`1992a7a8ef52b678a3adb5d79114acb653bf0e6e`, the merge commit of #48, created
by "Tag a release"
([run 44588683172](https://github.com/abooodbah/leandoc/actions/runs/44588683172)).
Tag build
[run 44588736785](https://github.com/abooodbah/leandoc/actions/runs/44588736785)
published the release; its job "Windows screenshots (UI-01, light reading)",
which the release does not wait for, failed when LeanDoc.exe stopped starting
on the runner after 10 captures (exit code 0xC0000142); run again, it
passed.
This is the first release with build provenance attestations:
`gh attestation verify <file> --repo abooodbah/leandoc` succeeded for the
three assets below, signed by `build.yml@refs/tags/v0.3.3`. The Store package
workflow
([run 44593317945](https://github.com/abooodbah/leandoc/actions/runs/44593317945))
built `LeanDoc-v0.3.3-x64.msix` (1,070,715 bytes, SHA-256
`321078593b9ae6cf57b69f14f9ed763c53d3060e8a41b58ff6257bac2b41ea68`), version
0.3.3.0, Identity Name `LeanAppsStudio.LeanDoc`, display name `LeanDoc Word
Viewer`, with no placeholder identity values.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.3.3-windows-x64.zip` | 998,164 | `e6dba2cdb971a2a20ae5fb048d0f512911482ef3ebb6f3c789f3f8ff80806b42` |
| `LeanDoc-v0.3.3-linux-x86_64.deb` | 649,710 | `5e72fdbaa583c327d40e12f00827ea5fd4d6c27fb6d082a5670bc0dc29d8fbd8` |
| `LeanDoc-v0.3.3-macos-universal-preview.zip` | 836,688 | `ff90cc2c99de2db5601ebe25201868df2ff290605f71d980f444933faf7f5ee7` |

The downloaded files matched their sidecars; the Windows ZIP's `LeanDoc.exe`
is 582,656 bytes, as in 0.3.2.

| Check | Result |
| --- | --- |
| Pull requests in 0.3.3 | #47 (zoom fix, tests first), #48 (version bump) |
| Distribution | Scoop and Homebrew moved to 0.3.3, winget pull request microsoft/winget-pkgs#484316 opened, Chocolatey package pushed (in moderation), all on 2026-11-19. The Store update is not submitted yet. |

## v0.3.2 publication

LeanDoc 0.3.2, a patch release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.3.2).
The Microsoft Store package shows the name reserved in Partner Center,
LeanDoc Word Viewer (#43); the reader and the native code are the same as in
0.3.1. The annotated tag `v0.3.2` is on
`a0e63d0dec82d5907fcca02146b25e32f1b51fe8`, the merge commit of #44, created
by "Tag a release"
([run 43818358502](https://github.com/abooodbah/leandoc/actions/runs/43818358502)).
Tag build
[run 43818386406](https://github.com/abooodbah/leandoc/actions/runs/43818386406)
published the release with every job green. The Store package workflow
([run 43820017438](https://github.com/abooodbah/leandoc/actions/runs/43820017438))
built `LeanDoc-v0.3.2-x64.msix` (1,068,832 bytes, SHA-256
`27aad69cfebff30341906fa5b0657d972cf7f62470a7d714083a40307fc5f8ae`), version
0.3.2.0. Its manifest names the app `LeanDoc Word Viewer` in
`Properties/DisplayName` and `VisualElements DisplayName`; the Identity Name
`LeanAppsStudio.LeanDoc`, the publisher and `LeanDoc.exe` are the same as in
the 0.3.1 package.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.3.2-windows-x64.zip` | 996,665 | `ca5f4d22c818d5c48df16f3fac03a985c8502a5410a198d4c3a156086c01c712` |
| `LeanDoc-v0.3.2-linux-x86_64.deb` | 648,214 | `a3d23a1b11f4a73dc8b8d9877e7cd49816876de2ac9e98cda643dd85a9efc9b5` |
| `LeanDoc-v0.3.2-macos-universal-preview.zip` | 835,348 | `1da540fb8584675cb9b13dd78802323ef7e1725cc01be95dcd49e2f0ea1ea002` |

The downloaded files matched their sidecars; the Windows ZIP's `LeanDoc.exe`
is 582,656 bytes, as in 0.3.1.

| Check | Result |
| --- | --- |
| Pull requests in 0.3.2 | #43 (Store display name and its release check), #44 (version bump) |
| Distribution | Scoop and Homebrew moved to 0.3.2, winget pull request microsoft/winget-pkgs#481348 opened, Chocolatey package pushed (in moderation), all on 2026-11-16. The Store update is not submitted yet. The release ZIP's installer was run on the maintainer's PC: version 0.3.2, settings and recent files kept. |

## v0.3.1 publication

LeanDoc 0.3.1, a patch release, is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.3.1).
The annotated tag `v0.3.1` is on `21bafd6a79fcefda9fd180471d8c19ea8ed2781b`,
the merge commit of #41, created by "Tag a release"
([run 43794745904](https://github.com/abooodbah/leandoc/actions/runs/43794745904)).
Tag build
[run 43794764429](https://github.com/abooodbah/leandoc/actions/runs/43794764429)
published the release with every job green. The Store package workflow
([run 43795996264](https://github.com/abooodbah/leandoc/actions/runs/43795996264))
built `LeanDoc-v0.3.1-x64.msix` (1,068,781 bytes, SHA-256
`abf8bb892d44fd15079bfecfccb4a1a4392ee0cad2c77613df6d9741d644d609`) with the
Partner Center identity, version 0.3.1.0.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.3.1-windows-x64.zip` | 996,611 | `d7e7e32279dda23aa850ccd9a4129960e9d378b13f0702ed0f1b78785a7b71cb` |
| `LeanDoc-v0.3.1-linux-x86_64.deb` | 648,144 | `e88df93cfe0184fcdfecdb542aa4debf8d79850b6a2163d27bf8741b66b7d2ca` |
| `LeanDoc-v0.3.1-macos-universal-preview.zip` | 835,352 | `67034f17031a2e2717181002a9aa17df12fd6b1f8a82883a62e0de91102fe9b2` |

Each has a `.sha256` sidecar, and the macOS preview a `.metadata.json`. The
downloaded files matched their sidecars; the Windows ZIP's `LeanDoc.exe` is
582,656 bytes, as in 0.3.0.

| Check | Result |
| --- | --- |
| Version bump | [#41](https://github.com/abooodbah/leandoc/pull/41) |
| Pull requests in 0.3.1 | #38 (#40 changed documents, the site and the Store pack only) |
| Reader suite on the final code | 241 tests: 240 pass, 1 todo (Word's justified line breaking), in CI on the tag build, Chromium 141 |
| Page parity against Word | 57 real-world documents: same page count 39 of 57 (0.3.0: 34); 49 laid out exactly as in 0.3.0 (#38) |
| Open time | Headless, one Windows laptop, six documents against 0.3.0's reader: every range overlaps (#38) |
| Distribution | Scoop and Homebrew moved to 0.3.1, winget pull request microsoft/winget-pkgs#481232 opened, Chocolatey package pushed (in moderation), all on 2026-11-15. The Store update is not submitted yet. The release ZIP's installer was run on the maintainer's PC. |

## v0.3.0 publication

LeanDoc 0.3.0 is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.3.0).
The annotated tag `v0.3.0` is on `996cae988289548b71b7a5fd3c0823f43f739b98`,
the merge commit of #39, created by "Tag a release"
([run 43745017270](https://github.com/abooodbah/leandoc/actions/runs/43745017270)).
Tag build
[run 43745033156](https://github.com/abooodbah/leandoc/actions/runs/43745033156)
published the release. One job in it, "Windows screenshots (UI-01, dark
reading)", failed after three captures (the later launches sent no rendered
message) and passed on a re-run of that job; the release job does not depend
on it. The Store package workflow
([run 43746333696](https://github.com/abooodbah/leandoc/actions/runs/43746333696))
built `LeanDoc-v0.3.0-x64.msix` (1,067,040 bytes, SHA-256
`155d561a4281cce61e5421350ffbf4be2cfcf6fecb549885914ea8fd2724f605`) with the
Partner Center identity.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.3.0-windows-x64.zip` | 995,150 | `12d7bf96259a1d51b2bd489fc242791a8e979e458e507b11e189362902137889` |
| `LeanDoc-v0.3.0-linux-x86_64.deb` | 646,610 | `82aa4fc6a40dbfea459c4073899709d624df1e051597657e2f8b93d3d192eaf5` |
| `LeanDoc-v0.3.0-macos-universal-preview.zip` | 833,939 | `1c1dfe06ff6032c44d4b79dff7ef53089e475388697156d43a9ce532570a0c9d` |

Each has a `.sha256` sidecar, and the macOS preview a `.metadata.json`. The
downloaded files matched their sidecars; the Windows ZIP's `LeanDoc.exe` is
582,656 bytes.

| Check | Result |
| --- | --- |
| Version bump | [#39](https://github.com/abooodbah/leandoc/pull/39) |
| Pull requests in 0.3.0 | #37 (#35 and #36 changed documents and the site only) |
| Reader suite on the final code | 219 tests: 218 pass, 1 todo (Word's justified line breaking), in CI on the tag build, Chromium 141 |
| Page parity against Word | 57 real-world documents: same page count 34 of 57 (0.2.0: 30), page starts on Word's line 524 of 1,181 (0.2.0: 502) (#37) |
| Open time and memory | Headless, one Windows laptop, against 0.2.0's reader: a two-column paper 6 to 11 percent slower, Strict OOXML files about 18 percent slower and 27 to 40 MiB more, the 300-page and 1,000-page reports within 3 percent (#37) |
| Distribution | Scoop and Homebrew moved to 0.3.0, winget pull request microsoft/winget-pkgs#481008 opened, Chocolatey package pushed (in moderation), all on 2026-11-15. The Store update is not submitted yet. The release ZIP's installer was run on the maintainer's PC. |

## v0.2.0 publication

LeanDoc 0.2.0 is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.2.0).
The annotated tag `v0.2.0` is on `fb053ba90870fa53e13592264f6b8f9fb6ec46e1`,
the merge commit of #33. Tag build
[run 42229627641](https://github.com/abooodbah/leandoc/actions/runs/42229627641)
passed and published the release; the Store package workflow
([run 42229627670](https://github.com/abooodbah/leandoc/actions/runs/42229627670))
built `LeanDoc-v0.2.0-x64.msix` from it.

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `LeanDoc-v0.2.0-windows-x64.zip` | 972,464 | `8f81c356b247b687cb60ed99d9adb94274053cb5974566aa8c4d282668cfe21b` |
| `LeanDoc-v0.2.0-linux-x86_64.deb` | 625,478 | `b741ca648152c89226f7e04186a22f7ba212255d395bca56a291bec3d4e5143c` |
| `LeanDoc-v0.2.0-macos-universal-preview.zip` | 811,831 | `6d3441d605a78843f7ff3285204e48eb4d1552e7c87f8bcd97efa648f7ae69c7` |

Each has a `.sha256` sidecar, and the macOS preview a `.metadata.json`. The
downloaded Windows ZIP matched its sidecar; its `LeanDoc.exe` is 582,656
bytes.

| Check | Result |
| --- | --- |
| Version bump | [#33](https://github.com/abooodbah/leandoc/pull/33) |
| Pull requests in 0.2.0 | #22 to #32 |
| Reader suite on the final code | 164 tests: 163 pass, 1 todo (Word's justified line breaking), in Chromium 153 and Chromium 141 in CI |
| Host logic checks | Pass on Windows, Linux, and macOS in CI |
| Open time on one Windows runner | v0.1.4 against 0.2.0, six alternating rounds of five launches (AMD EPYC 9V45, WebView2 156): 3 pages 368 against 377 ms, 300 pages 757 against 776 ms; 0.2.0 against itself 377 and 389 ms, 776 and 769 ms (#34) |
| Windows perf (CI, AMD EPYC 7763) | P-01 51.5 ms, P-03 1,282.5 ms, P-04 2,312.5 ms, M-04 386.3 MiB, peak working set 632.7 MiB with 1,000 pages; LeanDoc.exe 582,656 bytes |
| Distribution | Scoop and Homebrew moved to 0.2.0, winget pull request microsoft/winget-pkgs#472383 opened, Chocolatey package pushed (in moderation), Store update submitted for certification, all on 2026-11-06. The release ZIP's installer was run on the maintainer's PC. |

## v0.1.0 publication

LeanDoc 0.1.0 is published on
[GitHub Releases](https://github.com/abooodbah/leandoc/releases/tag/v0.1.0).

| Check | Result |
| --- | --- |
| Release pull request | [#1](https://github.com/abooodbah/leandoc/pull/1) merged as `2c447c1`; every product job passed on its push run. Failed jobs on the other run were runner faults: a lost runner, a frozen Windows job, process starts failing with 0xC0000142, and an unrelated AppX value in L-02. |
| Tag | Annotated `v0.1.0` on `8907e2c` (`main` after [#2](https://github.com/abooodbah/leandoc/pull/2) added the tag workflow), tagger Abdulfatah Bahbouh, created by **Tag a release** because the build session cannot push tags. |
| Tag build | Run 39463574042: Windows, Linux, macOS, reader, release engineering, winget, usage, screenshots, and L-01 passed; the release was published. The tag's website job was refused by the `github-pages` environment, which does not allow tags; the site had already deployed from `main` (run 39458403150), and the tag job is removed after the release. |
| Assets | Seven files: the Windows ZIP, Linux `.deb`, and macOS universal preview ZIP, each with a `.sha256`, and the macOS `.metadata.json`. |
| Checksums | Each downloaded asset passed `sha256sum -c` against its sidecar, and each sidecar matches the digest GitHub reports for the asset. Windows ZIP `3af57596...e7cd5`, `.deb` `ebf146f8...5d971c`, macOS ZIP `bc2beab1...6ee8`. |
| Public package | The published `.deb` installed with APT on Ubuntu 24.04 with its declared GTK 4 and WebKitGTK 6.0 dependencies; the installed `/usr/bin/leandoc` passed `--smoke-test` on the tables, Arabic, and malformed-equation fixtures with no CSP violation and no off-origin request. The Windows ZIP holds `LeanDoc.exe`, `tools/leandoc-inspect.exe`, the installer, the reader assets, `LICENSE`, and `THIRD_PARTY_NOTICES.md`, under the folder the winget manifest names. |
| winget | Manifests filled with the published ZIP's SHA-256 and checked against the live asset (`scripts/Update-WingetManifest.mjs --check`); pushed to the owner's fork, branch `abooodbah.LeanDoc-0.1.0`, for the owner to open as a pull request to `microsoft/winget-pkgs`. |

## Test state

| Area | Current state | Evidence boundary |
| --- | --- | --- |
| Usage, Linux (U-01 to U-15) | Passed | Every task through the real GTK host on WebKitGTK 6.0 under Xvfb, driven by the `--test-script` hook and xdotool, in the session and in the `usage-linux` CI job. |
| Usage, Windows and macOS subsets | Passed on the runners | U-01, U-04, U-07, and U-08 on Windows; U-01, U-07, and U-08 on macOS. These hosts have no script hook, so the subsets are what the launch hooks can observe. |
| UI (UI-01 to UI-10) | Passed, sign-off pending | Linux screenshots reviewed as images; Windows and macOS screenshots checked in CI and reviewed as statistics and text thumbnails (artifact downloads are blocked in the session). A person still signs off the three contact sheets. |
| Performance (P-01 to P-11) | Passed | Every budget met in the session, on the Linux runner, and on the Windows runner (P-01 to P-06 there). P-01 in the session sits close to its budget under Xvfb. |
| Memory (M-01 to M-09) | One open defect | M-01 to M-05 and M-09 met on every layer. The leak checks M-06 to M-08 failed in some Linux runs (D-26, open, analysed); the UI process's freed heap is now returned (D-27). |
| Security in use (S-01 to S-06) | Passed | strace of the whole Linux process tree, Windows endpoint observation, ASan and UBSan, a 30-minute fuzz smoke, the corpus through Chromium and the Linux host, and file hashes. |
| Install and package lifecycle (L-01 to L-04) | Passed | `.deb` in a clean container, Windows ZIP install and uninstall, macOS ZIP signature and architectures, winget manifests. |
| Defects | 27 found, 26 fixed | Each fixed defect has a regression test; see [TEST_REPORT.md](TEST_REPORT.md). |

## Machines and methods

| Layer | Machine | Runtime | Method |
| --- | --- | --- | --- |
| Linux session | Intel Xeon @ 2.80 GHz, 4 logical processors, 15.7 GiB, Ubuntu 24.04.5 | WebKitGTK 2.52.6, GTK 4.14.5, Xvfb 2560 x 1600, Mesa llvmpipe, `WEBKIT_DISABLE_COMPOSITING_MODE=1` | `tests/usage/run-linux.sh` (own D-Bus session and Xvfb display) around the Python harnesses |
| Linux runner | GitHub `ubuntu-24.04`, AMD EPYC (7763 or 9V74, by run; 9V74 for 64535ea), 4 logical processors, 15.6 GiB | as the session | the same harnesses in the `perf-memory (Linux)` and `usage-linux` jobs |
| Windows runner | GitHub `windows-latest`, Windows Server 2025 Datacenter 10.0.26100, AMD EPYC or Intel Xeon by run (AMD EPYC 9V45 for 64535ea), 4 logical processors, 16 GiB | WebView2 154.0.4258.62 | `tests/perf/Measure-LeanDocPerf.ps1`, `tests/usage/Test-WindowsUsage.ps1`, `tests/hosts/*.ps1` |
| macOS runner | GitHub `macos` | WKWebView | `tests/usage/test-macos-usage.sh`, `tests/visual/capture-macos.sh`, `tests/hosts/Test-MacPackage.sh` |
| Reader | headless Chromium 141.0.7390.37 (Playwright headless shell 1194), fake host | | `npm run test:reader`: 76 tests, plus the core-fixture cases with `LEANDOC_INSPECT` |

Memory on Linux is the **private dirty** memory of the whole process tree
(LeanDoc, WebKitWebProcess, WebKitNetworkProcess, xdg-dbus-proxy, and the
bwrap sandboxes), summed from `/proc/<pid>/smaps_rollup` over a `/proc`
walk of the tree. Private clean pages (shared libraries no other process
has mapped yet) move by tens of MiB with what else runs on the machine, so
the gates use private dirty; private, PSS, and RSS are recorded beside it.
Each sample waits until three readings 0.5 s apart agree within 1.5 MiB.
Each launch waits until the previous tree is gone, and a tree without its
web and network processes is excluded. On Windows memory is the private
bytes of the tree, as LeanMark measures it.

## Usage

| ID | Linux session | Windows runner | macOS runner |
| --- | --- | --- | --- |
| U-01 | Pass: first page 109 ms after the reader was ready; "5.2 KB · 3 pages" | Pass: `rendered` with its page count | Pass: `rendered`, then a clean exit |
| U-02 | Pass: Page Down, Space, arrows, Home, End; outline current section from first to last heading | not run (no script hook) | not run |
| U-03 | Pass: LibreOffice, then the default app for the file's own type, then Word for the web with the explanation | static and unit checks only | static checks only |
| U-04 | Pass: one process; later launches to `rendered` 209 to 355 ms after a first of 681 ms | Pass: one process; launch to `rendered` 535 ms, then 20 to 45 ms | not run (LaunchServices) |
| U-05 | Pass: "station" 1/105 in page and reading view; Escape clears | not run | not run |
| U-06 | Pass: 72 headings land on their paragraph; highlight follows scrolling | not run | not run |
| U-07 | Pass: 23 security fixtures, each ready or fallback as the core decides, no dialog | Pass: every security fixture renders or falls back as expected, no crash or hang | Pass: same |
| U-08 | Pass: `.doc`, encrypted, `.odt`, renamed `.xlsx`, 0-byte, RTF each show their own fallback page with the editor action | Pass: exit 1 (fallback) within 20 s for each | Pass: same |
| U-09 | Pass: Arabic fixtures right to left, find on Arabic words, Arabic outline | not run | not run |
| U-10 | Pass: dropped `.docx` opens as a tab; `.txt` refused with a status message | not run | not run |
| U-11 | Pass: reload in 789 ms, position kept (0.50 to 0.50) | not run | not run |
| U-12 | Pass: theme, view, recent files kept; recent opens; Clear empties | not run | not run |
| U-13 | Pass: https, mailto (rebuilt), and http open in the handler only after a click | not run | not run |
| U-14 | Pass: Copy all 114 characters without headers and footers; selection copied | not run | not run |
| U-15 | Pass: deleted and renamed files show "LeanDoc could not find this file."; other tabs unaffected | not run | not run |

## UI

| ID | Result | Evidence |
| --- | --- | --- |
| UI-01 | Pass, sign-off pending | Linux: 84 captures (21 fixtures, page and reading, light and dark) in four contact sheets, each reviewed; the review found D-24 (pictures missing) and D-25 (focus ring). Windows and macOS: 84 captures each in CI; every capture present, none flat, every dark capture darker; text thumbnails of the page view reviewed. |
| UI-02 | Pass with listed differences | LibreOffice 24.2.7 headless to PDF, first page rasterized with pdftoppm, beside LeanDoc's page view. Text, order, lists, tables, and images match after D-24. Remaining differences are listed in the test report's known gaps. |
| UI-03 | Pass | 16 chrome states (empty, document, find, details, reading, fallback, error, status; light and dark) at 0.000 percent changed pixels against `tests/visual/baselines/chromium-141`, in the session and in CI on the same Chromium build. |
| UI-04 | Pass | 800 x 600, 1280 x 800, 1920 x 1080, and 2560 x 1440 at 200 percent on the Linux host: no clipped control, no overlap, outline shown. |
| UI-05 | Pass | System, Light, Dark with the desktop switching while open: chrome follows, pages stay paper. Lowest chrome contrast 6.33:1 light, 6.59:1 dark; fallback page 4.77:1 (eyebrow, light). |
| UI-06 | Pass after D-23 | Every SPEC 4.2 shortcut (14) on the Linux host; Tab order find, Page, Reading, zoom out, zoom, zoom in, theme, editor, Open, tab, outline toggle, outline entry, document, then round again; focus visible on each. |
| UI-07 | Pass | axe-core 4.13.0 on all 16 states: zero serious or critical findings in the chrome after D-20 and D-21. Findings inside the rendered document content (the test document's own colours) are reported, not gated. |
| UI-08 | Pass | Reader tests: fidelity bar wording, counts against the core for every feature fixture (with `LEANDOC_INSPECT`), collapse per tab, one announcement per document. |
| UI-09 | Pass | 50 to 300 percent and fit width with Ctrl+wheel on the Linux host; position ratio kept at 0.400. |
| UI-10 | Pass | Reader tests: missing package, unreadable package, renderer failure, every core error code; the renderer-stopped page (D-03) on Linux. Readable message and editor action, no stack trace. |

## Performance

Median of 10 launches, all three columns on revision 64535ea (the final
product code). On Windows, P-07 to P-11 need the script hook, which only the
Linux host has.

| ID | Budget | Linux session | Linux runner | Windows runner |
| --- | --- | ---: | ---: | ---: |
| P-01 window visible | < 300 ms | 252.0 ms | 172.0 ms | 37 ms |
| P-02 first page, 3 pages | < 1.0 s | 631.0 ms | 516.5 ms | 432.5 ms |
| P-03 first page, 300 pages | < 2.5 s | 1380.0 ms | 987.5 ms | 763 ms |
| P-04 first page, 1,000 pages, responsive | < 6 s; no long stall | 3717.5 ms; longest stall web 339.5 ms, UI 82.7 ms | 2169.0 ms; 215.6 ms, 80.8 ms | 1639 ms |
| P-05 core open and sanitize (worst document) | 50 / 500 / 1500 / 1000 ms | 176.8 ms | 118.8 ms | 105.3 ms |
| P-06 second document as a tab | < 500 ms | 295.5 ms | 249.6 ms | 26.2 ms |
| P-07 tab switch back, 300 pages | < 1.5 s | 1176.5 ms | 738.0 ms | not run |
| P-08 view switch, 300 pages | < 1.5 s | 1048.5 ms | 683.5 ms | not run |
| P-09 find, 300 pages | < 300 ms | 195.5 ms (1/1114) | 161.0 ms | not run |
| P-10 scrolling, 300 pages | 95 percent of frames < 33 ms (Chromium) | Chromium: 100 percent under 33 ms, p95 16.7 ms (809 frames, 3 runs); WebKitGTK p95 91 ms, recorded | WebKitGTK p95 44 ms, recorded | not run |
| P-11 zoom step, 300 pages | < 300 ms | 254.5 ms | 158.0 ms | not run |

Under Xvfb the GTK host renders with Mesa's software GL; about 125 ms of
P-01 in the session is its start-up, and session medians of P-01 ranged from
231 to 295 ms between runs of the same build. P-04 was a budget miss before
D-22 (longest web stall 3,927 ms). P-05's worst document is the 20 MB
image-heavy one; each document met its own budget.

## Memory

| ID | Budget | Linux session | Linux runner | Windows runner |
| --- | --- | ---: | ---: | ---: |
| M-01 empty window | baseline | 148.9 MiB (private 216.6, PSS 277.4) | 191.8 MiB | 89.3 MiB |
| M-02 3 pages | M-01 + 40 | +9.2 | +7.7 | +11.9 |
| M-03 300 pages | M-01 + 120 | +78.1 | +72.6 | +88.8 |
| M-04 1,000 pages | M-01 + 300 | +202.8 | +204.9 | +293.8 |
| M-05 five tabs | M-02 + 25 | 159.9 (budget 183.1) | 205.6 (224.5) | 101.9 (126.2) |
| M-06 open and close 300 pages 30 times | at most +10 % | **+20.1 % (fail, D-26)** | +3.2 % | not run |
| M-07 10 tabs x 50, 50 view switches | growth < 15 MiB | 10.0 MiB | **83.8 MiB (fail, D-26)** | not run |
| M-08 idle 10 minutes | < 5 MiB, no CPU | -0.04 MiB, 0.26 s CPU (0.043 % of a core) | **94.2 MiB (fail, D-26)**, 0.19 s CPU | not run |
| M-09 security fixtures | peak within M-02 | 247.4 MiB UI process peak against 250.8 | 265.8 against 279.4 | not run |

The leak checks are where the runs disagree, and [D-26](TEST_REPORT.md) is
open for them. On the shared Linux CI runner, M-06 to M-08 are therefore
recorded as advisory (`run_perf.py --advisory-leak-checks`: the table shows
"advisory (pass)" or "advisory (fail)" and the job does not fail on them),
because their samples move with WebKit's collection timing and with the
runner image, not with the code. They stay gates in the session run, and
every other memory and timing budget still fails the CI job. Two things move
the Linux figures:

- The WebKit web process keeps the garbage of a closed or re-rendered
  document until JavaScriptCore next collects, which an idle reader does not
  trigger. Its share of the tree moves by up to 35 MiB between samples
  (M-06 in the session: 66.8, 81.3, 69.6, and 101.5 MiB after closes 1, 10,
  20, and 30), so M-06 passed at -14.9 and -13.2 percent in earlier runs
  and failed at +20.1 percent in the final one. The reader holds none of it:
  in Chromium with forced collection, 160 view switches leave a 3.4 MiB
  JavaScript heap with constant DOM nodes and listeners, and over 200 view
  switches on the Linux host the web process levels off at 60 to 66 MiB.
- On some runner images (the ones with M-01 near 192 MiB, against 150 MiB on
  the others and 149 MiB in the session) the UI process's main heap grows by
  live allocations: +75 MiB over the M-07 tab cycles and +94 MiB in minutes
  2 to 4 of M-08, with 0.19 s of CPU in ten minutes. The heap trim (D-27)
  does not release it, and the session does not show it (UI process flat at
  98.5 MiB through M-06 to M-08). heaptrack attached to the idle UI process
  on the runner saw only a few KiB of allocations while the heap's private
  dirty memory rose from 91 to 182 MiB, so the growth is pages of the
  existing heap becoming resident, not new allocations. The cause is the
  runner kernel's transparent huge pages (`always`): `tests/perf/heap_profile.py`
  showed the idle heap's AnonHugePages rise from 16 to 180 MiB with THP on,
  and the heap stay at 88.8 MiB for five minutes with THP disabled for the
  process tree. The session's kernel uses `madvise`.

Same Windows runner, same method (private bytes of the tree): LeanDoc 89.3
MiB empty, 101.2 MiB with a 3-page report, 178.1 MiB with a 300-page
report; LeanMark 0.3.0 112.9 MiB with README.md and 99.9 MiB with a
300-section Markdown file. M-04 on Windows passes with 6 MiB to spare.

## Security in use

| ID | Result | Evidence |
| --- | --- | --- |
| S-01 | Pass | `strace -f -e trace=connect,sendto,sendmsg` around the Linux host (12 processes, including the sandboxed web and network processes) while it opened all 23 security fixtures and chose every remaining item of the link context menu (6 menus): 1,536 calls, connect families AF_UNIX 6 and AF_NETLINK 2, no other address. |
| S-02 | Pass | `tests/hosts/Observe-WindowsNetwork.ps1` on the Windows runner: the TCP connections and UDP endpoints of the whole tree (LeanDoc.exe and 5 WebView2 processes) for 4 s from launch, for each of the 21 `.docx` security fixtures: 15 to 30 samples each, about 210 to 300 ms apart (one gap of 1,384 ms on the first launch), and no endpoint at all from any process of the tree. Polling can miss a connection shorter than the gap. |
| S-03 | Pass | Core built with ASan and UBSan (clang 18): CTest 3 of 3, and `leandoc-inspect` over the 50 corpus files and every fixture (102 files): no finding. |
| S-04 | Pass | libFuzzer `leandoc_fuzz_open`, seeds from every fixture and the corpus (102 files): 126,174 executions in 1,801 s (70 per second), coverage 3,757, 0 crashes, peak RSS 455 MiB. |
| S-05 | Pass | 50 corpus files (29 Apache POI, 21 LibreOffice) through the reader in Chromium: all rendered or fell back cleanly, no CSP violation, no script error, no network attempt, slowest 420 ms. The same 50 through the Linux host in one window: 38 ready, 12 fallback, no crash, slowest 724 ms. |
| S-06 | Pass | SHA-256 of all 73 files opened in S-01 and S-05 identical before and after. |

## Install and package lifecycle

| ID | Result | Evidence |
| --- | --- | --- |
| L-01 | Pass | `tests/hosts/Test-DebLifecycle.sh` in a fresh `ubuntu:24.04` container in CI: apt resolves every dependency, the installed binary passes `--smoke-test`, purge leaves no installed file. |
| L-02 | Pass | `tests/hosts/Test-WindowsLifecycle.ps1` on the runner: extract, smoke, `install.ps1` (Open With entries present, no default taken from another app), `uninstall.ps1` (registry and files restored, WebView2 data removed) after D-02, D-07, and D-19. |
| L-03 | Pass | `tests/hosts/Test-MacPackage.sh`: `codesign --verify --deep --strict`, x86_64 and arm64 in every binary, smoke from the unzipped app. |
| L-04 | Pass | `winget validate` on the Windows runner: valid, with a warning that the runner's older client does not know the 1.12.0 schema header. |

## Open items

- D-26 (the Linux leak checks M-06 to M-08) is mitigated: the Linux host now
  turns transparent huge pages off for its process tree. The checks stay
  advisory on the shared runner and are a written exception in the 0.1.0
  release notes; the test report gives the analysis and the decision.
- The Windows CI job had two infrastructure failures on the last runs
  (processes failing to start with 0xC0000142 after the captures once, and
  a first-launch smoke timeout in L-02 once, with WebView2 155 on the
  image); L-02 now waits for earlier WebView2 processes and retries a
  first-run timeout once, and S-02 and the usage subset run in their own
  job, so no single runner launches LeanDoc about 150 times.
- The owner signs off the three UI-01 contact sheets.
- Published figures and the Word comparison remain the owner's laptop run
  (PERF-EXT); nothing here is a product claim.
