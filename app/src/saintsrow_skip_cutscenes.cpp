// saintsrow-nx (2026-12-20): saintsrow_skip_cutscenes, a testing switch: every in-game (gameplay) cutscene ended a
// moment after it starts, to reach play sooner. Off by default. Bink movies all play (the logos, attract mode and the
// front end's looping city backgrounds): the user, 2026-12-20, "skip the gameplay cutscenes"; refusing the movies had
// also left the main menu on black ("I see no background in the test").
//
// An in-game cutscene (CutsceneOn, 0x8370D991) is ended by the game's own Cutscene_End (sub_821F9700), as the theater
// does before playing another (SaintsRow-XEXRecomp's debug.cpp; MIT, TGP482). It waits kSettleFrames first: Saints
// Reborn's co-op holds a forced end while the cutscene's start is still being set up.
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc.h>

REXCVAR_DEFINE_BOOL(saintsrow_skip_cutscenes, false, "Saints Row/Testing",
                    "End every in-game cutscene as it starts (for testing; movies still play)")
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

// Movie_Play(name, file, fullscreen): every movie plays. Kept as a pass-through hook (no direct-call pass needed);
// (Returning without the call makes the game treat the movie as finished, if a test ever needs that again.)
REX_EXTERN(__imp__sub_821FB318);
REX_HOOK_RAW(sub_821FB318) {
  const auto text = [&](uint32_t va) {
    return va >= 0x10000 ? std::string(reinterpret_cast<const char*>(base + va), strnlen(reinterpret_cast<const char*>(base + va), 128))
                         : std::string();
  };
  const std::string name = text(ctx.r3.u32), file = text(ctx.r4.u32);
  const uint32_t fullscreen = ctx.r5.u32;
  __imp__sub_821FB318(ctx, base);
  REXLOG_INFO("[movie] play '{}' '{}' fullscreen {} -> {:#x}", name, file, fullscreen, ctx.r3.u32);
}

// saintsrow-nx (2026-12-20, diagnosis: the Bink movies play but none shows): how often the movie frame is drawn.
// 821FB400 (Movie_Render) draws through Movie_Draw (82107768) when MovieHandle (0x8370D9B4) is set and the screen
// and movie sizes are at least 1.
namespace {
uint32_t g_movie_render_calls = 0, g_movie_draw_calls = 0;
}
REX_EXTERN(__imp__sub_821FB400);
REX_HOOK_RAW(sub_821FB400) {
  const uint32_t handle = __builtin_bswap32(*reinterpret_cast<const uint32_t*>(base + 0x8370D9B4));
  uint32_t w = 0, h = 0;
  if (handle) {
    w = __builtin_bswap32(*reinterpret_cast<const uint32_t*>(base + handle));
    h = __builtin_bswap32(*reinterpret_cast<const uint32_t*>(base + handle + 4));
  }
  const uint32_t draws_before = g_movie_draw_calls;
  __imp__sub_821FB400(ctx, base);
  if (handle && (++g_movie_render_calls % 120) == 1) {
    // The frame buffers 82107AB0 flushes: count at 0x8370D9B8 + 64, set i's plane j at +92 + i*48 + j*12 with its
    // size at +16 + i*32 + j*4. How many of a plane's first 64 KiB are not zero, and their sum.
    const auto be32 = [&](uint32_t va) { return __builtin_bswap32(*reinterpret_cast<const uint32_t*>(base + va)); };
    constexpr uint32_t kMovie = 0x8370D9B8;
    const uint32_t sets = be32(kMovie + 64);
    std::string planes;
    for (uint32_t i = 0; i < sets && i < 2; ++i)
      for (uint32_t j = 0; j < 4; ++j) {
        const uint32_t size = be32(kMovie + 16 + i * 32 + j * 4), va = be32(kMovie + 92 + i * 48 + j * 12);
        uint32_t nonzero = 0, sum = 0;
        if (size && va >= 0x10000)
          for (uint32_t k = 0; k < std::min<uint32_t>(size, 65536); ++k) {
            const uint8_t v = base[va + k];
            nonzero += v != 0, sum += v;
          }
        planes += fmt::format(" [{}.{} {:#x} {} B: {} nonzero, sum {}]", i, j, va, size, nonzero, sum);
      }
    REXLOG_INFO("[movie] render {} (movie {:#x}, {}x{}): drawn {}; {} sets{}", g_movie_render_calls, handle, w, h,
                g_movie_draw_calls != draws_before, sets, planes);
  }
}
REX_EXTERN(__imp__sub_82107768);
REX_HOOK_RAW(sub_82107768) {
  ++g_movie_draw_calls;
  __imp__sub_82107768(ctx, base);
}
