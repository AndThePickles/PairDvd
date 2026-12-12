// Standalone, passive Xbox 360 result viewer. No PairDvd startup or pairing code linked.
#include <xtl.h>
#include "AtgConsole.h"
#include "AtgInput.h"
#include "AtgUtil.h"
#include "OutputConsole.h"
#include "DriveAuthDraft.h"

struct ProbeVersion { WORD major, minor, build, qfe; };
extern "C" __declspec(dllimport) ProbeVersion XboxKrnlVersion;
extern "C" {
typedef struct _DVDP_STRING {        // ANSI_STRING
    unsigned short Length;
    unsigned short MaximumLength;
    char*          Buffer;
} DVDP_STRING;
typedef struct _DVDP_OBJECT_ATTRIBUTES {   // OBJECT_ATTRIBUTES (Xbox layout)
    void*          RootDirectory;
    DVDP_STRING*   ObjectName;
    unsigned long  Attributes;
} DVDP_OBJECT_ATTRIBUTES;
typedef struct _DVDP_IO_STATUS_BLOCK {
    long           Status;
    unsigned long  Information;
} DVDP_IO_STATUS_BLOCK;
long NtOpenFile(void** FileHandle, unsigned long DesiredAccess,
                DVDP_OBJECT_ATTRIBUTES* ObjectAttributes, DVDP_IO_STATUS_BLOCK* IoStatusBlock,
                unsigned long ShareAccess, unsigned long OpenOptions);
long NtClose(void* Handle);
long NtDeviceIoControlFile(void* FileHandle, void* Event, void* ApcRoutine, void* ApcContext,
                           DVDP_IO_STATUS_BLOCK* IoStatusBlock, unsigned long IoControlCode,
                           void* InputBuffer, unsigned long InputBufferLength,
                           void* OutputBuffer, unsigned long OutputBufferLength);
long NtWaitForSingleObjectEx(void* Handle, char WaitMode, int Alertable, void* Timeout);
}

using namespace DriveAuthDraft;
static void Sample(unsigned number)
{
    ClearConsole();
    dprintf("PairDvd / AuthProbe   |   READ ONLY   |   Sample %u\n", number);
    dprintf("Kernel %u.%u.%u.%u   |   Platform unvalidated\n\n",
        (unsigned)XboxKrnlVersion.major, (unsigned)XboxKrnlVersion.minor,
        (unsigned)XboxKrnlVersion.build, (unsigned)XboxKrnlVersion.qfe);
    if (number) {
        static char path[] = "\\Device\\CdRom0";
        DVDP_STRING name = {sizeof(path)-1, sizeof(path), path};
        DVDP_OBJECT_ATTRIBUTES attr = {0, &name, 64};
        DVDP_IO_STATUS_BLOCK openIo = {0,0};
        void* h = 0;
        Snapshot sample = {};
        const Evidence cachedOnly = {};
        long opened = NtOpenFile(&h, 0x80100000UL, &attr, &openIo, 1, 0x20);
        dprintf("Open status     0x%08X\n", (unsigned)opened);
        if (opened == 0 && h) {
            const long pending = 0x103;
            DVDP_IO_STATUS_BLOCK io = {pending,0};
            __declspec(align(16)) Results result = {};
            // SataCdRomDeviceControl, cached XGD2 results. No input or raw drive command.
            long rc = NtDeviceIoControlFile(h,0,0,0,&io,0x240A4,0,0,&result,sizeof(result));
            if (rc == pending) {
                long wait = NtWaitForSingleObjectEx(h,0,0,0);
                rc = wait == 0 ? io.Status : wait;
            }
            NtClose(h);
            dprintf("Query status    0x%08X\n", (unsigned)rc);
            if (rc == 0) {
                dprintf("Completion      0x%08X   Bytes %u\n",(unsigned)io.Status,(unsigned)io.Information);
                sample.bytesReturned = (unsigned)io.Information;
                sample.querySucceeded = io.Status == 0 && io.Information == sizeof(result);
                if (sample.querySucceeded) sample.value = result;
            }
        }
        Verdict verdict = Assess(sample,cachedOnly);
        if (verdict != Unavailable) {
            dprintf("Stored result   %u / %s\n", sample.value.driveResult, StateName(sample.value.driveResult));
            dprintf("Stored status   0x%08X\n",sample.value.driveStatus);
        }
        dprintf("\nDrive auth      %s\n",VerdictName(verdict));
    } else dprintf("No sample yet. Press X to read the cached result.\n");
    dprintf("A cached result cannot prove pairing.\n");
    dprintf("Disc auth       Not evaluated\n\n");
    dprintf("X  Read snapshot       BACK  Exit\n");
}

VOID __cdecl main()
{
    MakeConsole("embed:\\font", CONSOLE_COLOR_BLACK, CONSOLE_COLOR_GOLD);
    unsigned number = 0;
    Sample(number);
    for (;;) {
        WORD b = ATG::Input::GetMergedInput()->wPressedButtons;
        if (b & XINPUT_GAMEPAD_BACK) XLaunchNewImage(XLAUNCH_KEYWORD_DEFAULT_APP,0);
        else if (b == XINPUT_GAMEPAD_X) Sample(++number);
        Sleep(16);
    }
}
