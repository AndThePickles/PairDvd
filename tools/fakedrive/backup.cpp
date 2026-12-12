// Synthetic test. The test runner replaces only the temporary 0046 reference hash.
#define main original_main
#include "fakedrive.cpp"
#undef main
#include <cassert>

int main(int argc, char** argv)
{
    assert(argc == 2);
    g_img = argv[1];
    static unsigned char image[HITACHI_IMAGE_SIZE];
    unsigned char digest[20], expected[20];
    for (int test = 0; test < 6; ++test) {
        Reset(46, "synthetic.bin", true, false);
        DVD_DRIVE_INFO di;
        HITACHI_FW_CHECK c;
        assert(Odd_DetectDrive(&di) == 0);
        assert(Odd_CheckHitachiFirmware(&di, &c) == 0);
        assert(c.PairAllowed && c.Result == HITACHI_FW_STOCK);
        assert(D.FlashReads == (0x3E800 - 0x5000) / 1024);
        D.FlashReads = 0;
        if (test == 1) D.CorruptRead = 512;
        if (test == 2) D.FailRead = 12;
        if (test == 3) D.CdOnTray = true;
        if (test == 4) D.Rev = 59;
        if (test == 5) D.Flash[0x6000] ^= 1;
        const char* error = Odd_Backup0046(image, digest);
        printf("case %d: %s (%d reads)\n", test, error ? error : "verified", D.FlashReads);
        assert(D.KeyWrites == 0 && !D.Exec);
        if (!test) {
            assert(!error && D.FlashReads == 512);
            assert(!memcmp(image, &D.Flash[0], sizeof(image)));
            Sha1(image, sizeof(image), expected);
            assert(!memcmp(digest, expected, 20));
        } else {
            assert(error);
            for (unsigned i = 0; i < sizeof(image); ++i) assert(!image[i]);
            if (test == 3 || test == 4) assert(!D.FlashReads);
        }
    }
}
