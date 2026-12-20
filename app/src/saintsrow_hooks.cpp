// saintsrow-nx: mid-function hooks inserted by the code generator (app/config/renut_hooks.toml).
//
// From Saints Reborn (https://github.com/whompay/SaintsReborn, project/src/stubs.cpp, Apache License 2.0; see
// THIRD_PARTY_NOTICES.md), made for the same default.xex (SHA-1 C2646093FF3926141FCF4FD630E876873D1CAECE).

#include <rex/ppc.h>

// sub_821061xx @ 0x821061BC: a loop over the audio engine's voice list that can meet empty (null) slots. On the
// console the dispatch through a null slot reads harmless memory; here it would fault, so an empty slot jumps past the
// dispatch to 0x821061D8.
bool SrSkipNullVoiceDispatch(PPCRegister& r28) { return r28.u32 == 0; }

// sub_8265F4F0 @ 0x8265F50C / 0x8265F554 / 0x8265F660: byte loads that bound the following loops, whose 8-bit
// counters could otherwise never reach a value above 255. Keep them 8-bit.
void SrClampByteR10(PPCRegister& r10) { r10.u64 &= 0xFFu; }
void SrClampByteR7(PPCRegister& r7) { r7.u64 &= 0xFFu; }
void SrClampByteR8(PPCRegister& r8) { r8.u64 &= 0xFFu; }
