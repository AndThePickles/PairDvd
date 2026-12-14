# PairDvd flash-analysis milestone: scope and status

This milestone separates source-level understanding from a generic offline
flash-behavior model. The model is deliberately not connected to the console,
drive, SCSI/ATA transport, or firmware payloads.

| Checklist item | Work represented here | Boundary |
|---|---|---|
| 1. Transfer-header execution and status | Generic descriptor validation, payload-length check, CRC32 check, and explicit header/erase/program/verify phase status | The descriptor is invented for the test harness; it is not the recovered Hitachi upload header |
| 2. Erase dispatch | Generic erase-block geometry is configurable | No real manufacturer IDs, vendor table, or drive-specific erase routine |
| 3. Program and verify | Generic page programming, NOR bit-transition rules, full-block readback verification | No embedded Code1/Code2 payloads or real device command sequence |
| 4. 4 KiB / 8 KiB interaction | Unsafe partial-block example and preserving read-modify-erase-program planner | Synthetic geometry only; not evidence of any specific chip's physical behavior |
| 5. Host planning and failure propagation | Group updates by physical erase block, snapshot original bytes, retry a block from its saved image, stop at first exhausted failure | No physical-drive calls or firmware write orchestration |
| 6. Test coverage | Five synthetic geometry profiles, adjacent-region preservation, retry, failure, and descriptor-validation tests | Profiles are not mapped to actual manufacturers |

## Source-level observations retained separately

The JungleFlasherEx host source compares firmware in 4 KiB chunks and has
separate comparison policies for ordinary flashing, LT+ flashing, and stock
restore. Its restore path explicitly handles several special regions outside
its ordinary comparison loop.

The embedded code arrays are executable MN10300 routines. This project does
not turn those arrays into a host-executable writer or reproduce the drive's
manufacturer-specific command payloads. They remain subjects for static,
read-only analysis.

## Important correctness distinction

A 4 KiB host-side comparison unit does not establish a 4 KiB physical erase
unit. If a physical erase block is larger than the requested host update, a
partial update must preserve the entire untouched portion of that physical
block. The offline test suite demonstrates both the data-loss case and a
generic preservation strategy.

The model is not power-fail atomic. If a physical-block operation fails after
an erase or partial program, that block may be incomplete. The host planner
does stop before starting later blocks and reports the failed stage.
