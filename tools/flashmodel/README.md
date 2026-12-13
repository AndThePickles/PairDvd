# Offline flash behavior model

This is a standalone, host-only model for testing generic flash geometry and
failure-handling assumptions. It does not contain Xbox 360 drive commands,
Hitachi vendor command payloads, firmware images, manufacturer-ID mappings,
or a hardware flashing backend.

## What it models

- A NOR-like memory array with configurable capacity, erase-block size, and
  program-page size.
- The restriction that programming may clear bits but cannot set them without
  an erase.
- A deliberately unsafe partial-block update, used only to demonstrate why a
  smaller host update can destroy untouched bytes when the physical erase block
  is larger.
- A preserving update planner that snapshots complete physical erase blocks,
  merges all host ranges that touch each block, erases once per affected block,
  programs the full preserved block, and verifies the complete block.
- One-shot erase/program fault injection, retry accounting, and fail-fast
  propagation to later blocks.
- A generic descriptor-validation transaction with a CRC32 check. Its header
  format is invented for this offline harness and is not a drive protocol.

## Run

From this directory:

\`\`\`sh
./run.sh
\`\`\`

On Windows with a C++17 compiler:

\`\`\`bat
g++ -std=c++17 -Wall -Wextra -O2 flash_model_device.cpp flash_model_plan.cpp flash_model_tests.cpp -o flash_model_tests.exe
flash_model_tests.exe
\`\`\`

## Synthetic profiles

The test suite exercises five synthetic geometry profiles. They are not
associated with Atmel, Macronix, AMIC, SST, PMC, or any other real flash vendor.
The purpose is to test the geometry-preservation algorithm independently of a
particular drive implementation.

## Explicit boundary

This model is not a firmware writer, drive emulator, SCSI/ATA implementation,
or validation of any Xbox DVD-drive programming sequence. Device-specific
manufacturer dispatch, embedded erase/program payloads, and physical-drive
operations are intentionally excluded. Static analysis of the recovered
sources can be documented separately, without turning it into executable
hardware-writing logic.

A simulated update is not atomic across multiple physical blocks. A failure
can leave earlier blocks completed and the failing block partially changed;
the planner stops before touching later blocks and reports the failure. Real
hardware behavior must not be inferred from this simulation.
