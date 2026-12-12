#include "DriveAuthDraft.h"
#include <cassert>
#include <cstring>
using namespace DriveAuthDraft;
int main()
{
    Snapshot s = {true,48,{7,0,{0}}};
    Evidence none = {};
    assert(Assess(s, none) == Unconfirmed);
    for (unsigned mask=0; mask<32; ++mask) {
        Evidence e = {bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16)};
        for (Word state=0; state<=8; ++state) {
            s.value.driveResult=state;
            for (Word status=0; status<=1; ++status) {
                s.value.driveStatus=status;
                Verdict want = state==0 ? Pending : state<7 ? FailureRecorded :
                    state>7 ? Unknown : (status || e.sawError) ? Conflicting :
                    mask==15 ? Verified : Unconfirmed;
                assert(Assess(s,e)==want);
                assert(std::strlen(VerdictName(want)) && std::strlen(StateName(state)));
            }
        }
    }
    Evidence good = {true,true,true,true,false};
    s.value.driveResult=7; s.value.driveStatus=0;
    std::memset(s.value.disc,0xff,sizeof(s.value.disc));
    assert(Assess(s,good)==Verified);
    assert(Assess(s,none)==Unconfirmed);
    s.querySucceeded=false;
    assert(Assess(s,good)==Unavailable);
    s.querySucceeded=true;
    s.bytesReturned=47;
    assert(Assess(s,good)==Unavailable);
    s.bytesReturned=49;
    assert(Assess(s,good)==Unavailable);
}
