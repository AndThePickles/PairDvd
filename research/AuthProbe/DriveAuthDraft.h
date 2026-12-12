// C++03 presentation model. No I/O, authentication, or drive commands.
// Inputs are decoded host-order words from a single completed snapshot.
#ifndef PAIRDVD_DRIVE_AUTH_DRAFT_H
#define PAIRDVD_DRIVE_AUTH_DRAFT_H
namespace DriveAuthDraft {
typedef unsigned int Word;
struct Results {
    Word driveResult, driveStatus;
    Word disc[10]; // opaque
};
typedef char ResultSizeCheck[sizeof(Results) == 48 ? 1 : -1];

struct Snapshot {
    bool querySucceeded;
    unsigned bytesReturned;
    Results value;
};

// An independent observer must supply these facts for this exact snapshot.
// Leave all fields false when only cached results are available.
struct Evidence {
    bool platformValidated;
    bool freshAttemptBoundToDrive;
    bool completedAndAccepted;
    bool continuousObservation;
    bool sawError;
};

enum Verdict { Unavailable, Unknown, Pending, FailureRecorded,
               Conflicting, Unconfirmed, Verified };

inline const char* StateName(Word state)
{
    static const char* const names[] = {
        "Reset or pending", "Request preparation failed",
        "Request send failed", "Response read failed",
        "Verification returned an error", "Response validation failed",
        "Verification check failed", "Success code or initial default"
    };
    return state < 8 ? names[state] : "Unknown result code";
}

inline Verdict Assess(const Snapshot& s, const Evidence& e)
{
    if (!s.querySucceeded || s.bytesReturned != sizeof(Results)) return Unavailable;
    const Word state = s.value.driveResult;
    if (state > 7) return Unknown;
    if (state == 0) return Pending;
    if (state != 7) return FailureRecorded;
    if (s.value.driveStatus != 0 || e.sawError) return Conflicting;
    if (!e.platformValidated || !e.freshAttemptBoundToDrive ||
        !e.completedAndAccepted || !e.continuousObservation) return Unconfirmed;
    return Verified;
}

inline const char* VerdictName(Verdict v)
{
    switch (v) {
    case Unavailable: return "UNAVAILABLE";
    case Unknown: return "UNKNOWN";
    case Pending: return "NO COMPLETED RESULT";
    case FailureRecorded: return "FAILURE RECORDED";
    case Conflicting: return "CONFLICTING EVIDENCE";
    case Unconfirmed: return "UNCONFIRMED";
    case Verified: return "VERIFIED THIS ATTEMPT";
    }
    return "UNKNOWN";
}
}
#endif
