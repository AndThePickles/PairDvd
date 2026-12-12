# AuthProbe for PairDvd

AuthProbe is a standalone research viewer. The main PairDvd build does not compile or deploy it. It uses the same XDK, ATG framework and tools as PairDvd.

Run from the checkout root in PowerShell. For a local build use

    .\research\AuthProbe\build_probe.bat

To build and copy to the default XDK console use

    .\research\AuthProbe\build_probe.bat deploy

Local output is bin\AuthProbe\AuthProbe.xex. The destination is devkit:\AuthProbe\AuthProbe.xex. This build ignores DVDP_DEST. If an old extensionless file named AuthProbe already exists at the drive root, rename it before deploying. Deployment replaces only AuthProbe.xex. Launch it manually. No firmware files are required.

## Observations from one RGLoader 17559 console

| Boot configuration | Open status | Bytes | Cached result | Stored status |
|---|---|---:|---:|---|
| Replacement Hitachi GDR-3120L 0046, stock, unpaired | 0 | 48 | 6 | 0 |
| Original Lite-On DG-16D2S, paired | 0 | 48 | 7 | 0 |
| Drive disconnected | 0xC000000E | — | — | — |

The last case failed at device open, so there was no cached result to inspect. The two connected drives differ in both model and pairing. These observations cannot isolate a key mismatch as the sole cause of code 6. The retail hypervisor also initializes its result to 7 with status 0. Neither value alone establishes a fresh authentication.

These tests used the standalone viewer before it moved under `research/`. They did not test LT+ 2.0 or a key write. The [0046 firmware warning](../../HITACHI.md#why-stealth-firmware-bricks) still applies. The existing key-write operation can erase code that LT+ 2.0 depends on. Never use a cached result to override the firmware safety check.

## What to test

1. Start with the stock drive installed, tray closed and empty. Launch AuthProbe.xex. No query should run until X. A and Y do nothing. BACK exits.
2. Press X once and record the kernel version, open/query/completion codes, byte count and stored result/status. If unavailable, stop and report that screen. A rejected query cannot diagnose pairing.
3. With a complete result, press X again after a few seconds. Record both screens. A stable 7 with zero status is unconfirmed.
4. Optional comparison after a normal retail disc attempt on the same setup. Exit, use a known-good original game normally, record the dashboard outcome and reopen the viewer. X reads the cached result. A relaunch does not establish freshness. No change is inconclusive. Never swap hardware while powered.
5. Compare with a known paired setup if available. Record platform differences. A transport failure does not identify a key mismatch.

## Limits

This experimental viewer only queries cached results. The dispatch was inferred from kernel.txt (version build field 17489) and the result shape cross-checked with a different retail HV listing (17559). One RGLoader 17559 console returned the expected result length. No forced authentication or direct HV calls. No firmware, key or NAND operations. No permanent log is created by the viewer. The existing OutputConsole wrapper also sends screen text to the debug channel.

Only a successful 48-byte snapshot is decoded. The first two words are the stored drive fields. Disc data remains opaque. The viewer supplies no independent evidence, so VERIFIED THIS ATTEMPT is intentionally unreachable. Raw failures may be stale. Do not infer a permanent pairing from this viewer.

The host-only DriveAuthDraftTest.cpp exercises classification rules. It is excluded from the console build. Run on Linux with g++ from this directory

    g++ -std=c++03 -Wall -Wextra -Werror DriveAuthDraftTest.cpp -o /tmp/auth_states && /tmp/auth_states
