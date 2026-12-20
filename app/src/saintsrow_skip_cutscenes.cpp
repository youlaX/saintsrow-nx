// saintsrow-nx (2026-12-20): saintsrow_skip_cutscenes, a testing switch: no Bink movies (the THQ and Volition logos,
// the attract videos and any other) and every in-game cutscene ended a moment after it starts. Off by default.
//
// Movie_Play (sub_821FB318, (name, file, fullscreen)) is refused: a movie it does not start is one the game takes as
// finished (SaintsRow-XEXRecomp's intro.cpp does this for the two logo movies; MIT, TGP482). An in-game cutscene
// (CutsceneOn, 0x8370D991) is ended by the game's own Cutscene_End (sub_821F9700), as the theater does before playing
// another (SaintsRow-XEXRecomp's debug.cpp). It waits kSettleFrames first: Saints Reborn's co-op holds a forced end
// while the cutscene's start is still being set up.
#include <cstdint>
#include <cstring>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc.h>

REXCVAR_DEFINE_BOOL(saintsrow_skip_cutscenes, false, "Saints Row/Testing",
                    "Skip every movie and end every in-game cutscene as it starts (for testing)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace {
constexpr uint32_t kCutsceneOn = 0x8370D991;  // u8, an in-game cutscene plays
constexpr int kSettleFrames = 30;
int g_cutscene_frames = 0;
uint32_t g_skipped = 0;
}  // namespace

REX_EXTERN(sub_821F9700);  // Cutscene_End

// Called by the Frame_Limit hook (saintsrow_frame_rate.cpp) once a frame, before the frame is measured.
void SaintsRowSkipCutscene(PPCContext& ctx, uint8_t* base) {
  static const bool on = REXCVAR_GET(saintsrow_skip_cutscenes);
  if (!on)
    return;
  if (!base[kCutsceneOn]) {
    g_cutscene_frames = 0;
    return;
  }
  if (++g_cutscene_frames != kSettleFrames)
    return;
  // Cutscene_End takes no arguments; the caller's registers are put back after it.
  PPCContext saved;
  std::memcpy(&saved, &ctx, sizeof(PPCContext));
  sub_821F9700(ctx, base);
  std::memcpy(&ctx, &saved, sizeof(PPCContext));
  REXLOG_INFO("[skip_cutscenes] in-game cutscene {} ended", ++g_skipped);
}

REX_EXTERN(__imp__sub_821FB318);
REX_HOOK_RAW(sub_821FB318) {  // Movie_Play(name, file, fullscreen)
  static const bool on = REXCVAR_GET(saintsrow_skip_cutscenes);
  if (!on) {
    __imp__sub_821FB318(ctx, base);
    return;
  }
  REXLOG_INFO("[skip_cutscenes] movie refused");
}
