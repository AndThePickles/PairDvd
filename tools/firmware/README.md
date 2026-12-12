# PairDvd firmware analyzer

Read-only desktop and command-line tool for 256 KiB plaintext Hitachi GDR-3120L images. Requires Python 3.9+ and Tk for the optional desktop view. No XDK or drive connection. Keep personal dumps outside the repository.

From the repository root in PowerShell, open the viewer and select **Open baseline**, then **Compare files**.

    py -3.12 .\tools\firmware\analyze.py

For text or JSON, the first file is the baseline. Each remaining file is compared independently against it.

    py -3.12 .\tools\firmware\analyze.py .\orig46.bin .\LTPlus-46-2.0.bin
    py -3.12 .\tools\firmware\analyze.py --json .\orig46.bin .\Hitachi0046.bin > report.json

## Reading a report

- Revision is inferred from a partial checksum. Embedded is the separately read inquiry revision. Missing or inconsistent identification yields UNKNOWN classification.
- STOCK and LT+ require a matching template MD5 or a known code profile. The catalog covers 15 builds and 30 template hashes, including LT+ 2.0 for earlier models and 3.0 for 0078/0079. MD5 is a historical identifier, not proof of provenance.
- Code profiles use SHA-256 over the image excluding the first 4 KiB of the parameter area and the four-byte checksum word. This recognizes device personalization while retaining coverage of the second half of the parameter area. The profiles cover stock 0046, all eight stock 0078/0079 variants and LT+ 2.0 for 0046. Excluded bytes remain unverified. Full SHA-256 and block comparison include every byte.
- A zero stored checksum means DISABLED, common in templates. INVALID forces UNKNOWN. A valid checksum alone never grants a classification. Other releases, encrypted images and damaged files may return UNKNOWN. Input size errors stop the report.
- Comparisons show only changed 4 KiB logical sectors, numbered 0 through 63. Counts are positional differences, not physical flash geometry. No key bytes are printed. A classification does not establish safe installation or pairing.

The revision and firmware sums reproduce the previous-word accumulation in [JungleFlasherEx Form1.h](https://github.com/mitchellwaite/JungleFlasherEx/blob/df9df486a6222a7f9a0a6b9007eab13162c9c282/src/JungleFlasher/Form1.h#L30097-L30145). Both negate the little-endian word sum modulo 2^32 and exclude the final loaded word. The same file's AutoLoadStockFirmware and AutoLoadLtPlusFirmware supply the template fingerprints.

Run synthetic tests from this directory with `py -3.12 test_analyze.py`.
