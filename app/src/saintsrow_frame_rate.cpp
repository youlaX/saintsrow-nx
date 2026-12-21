// saintsrow-nx (2026-12-20): the game's frame rate limit (saintsrow_frame_rate).
//
// Saints Row holds itself at 30 fps with a floor on the frame time: Frame_Limit (sub_8262FFE0) waits until the frame
// has taken FrameTimeMin (the float at 0x827AA6D8, 1/30 s in play, 1/120 s in menus) and then measures it; the game
// steps by the time it measured. The community "Unlock FPS" patch for the Xbox 360 game (illusion and Tervel; ported
// by Saints Reborn as its "60 FPS" mod) lowers that floor. Here Frame_Limit is hooked and the floor is set before each
// call, as SaintsRow-XEXRecomp's frame_limit.cpp does (MIT, TGP482; see THIRD_PARTY_NOTICES.md); its symbol addresses
// (config/game.toml) are this default.xex's too.
//
// In-game cutscenes are timed for 30 fps ticks: at a higher rate their objects drift away from the audio. So while one
// plays (CutsceneOn, 0x8370D991) the game still steps in whole 1/30 s ticks: a frame drawn between two ticks steps by
// next to nothing and the time it took is added to the next tick's (SaintsRow-XEXRecomp's approach, without its
// interpolation of the frames between ticks: those draw the last tick's picture again).
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc.h>

REXCVAR_DEFINE_STRING(saintsrow_frame_rate, "30", "Saints Row/Performance",
                      "The game's frame rate limit: 30 (the Xbox 360's), 60, another number of frames a second, or "
                      "Unlocked (no floor: the display or frame_cap paces the game). Above 30, cutscenes still step "
                      "in 30 fps ticks so they keep to their audio. Live (the in-game menu sets it)");

namespace {

constexpr uint32_t kFrameTimeMin = 0x827AA6D8;       // float seconds, the limiter's floor
constexpr uint32_t kFrameTime = 0x827AA61C;          // float seconds the game steps the frame by
constexpr uint32_t kFrameTimeRaw = 0x827AA6C8;       // float seconds the frame took
constexpr uint32_t kFrameTimeUnscaled = 0x827AA6CC;  // float, FrameTime before the time scale
constexpr uint32_t kGameMs = 0x83710328;             // u32 ms of game time Frame_Limit adds up
constexpr uint32_t kCutsceneOn = 0x8370D991;         // u8, an in-game cutscene plays

uint32_t Read32(uint8_t* base, uint32_t va) {
  uint32_t v;
  __builtin_memcpy(&v, base + va, 4);
  return __builtin_bswap32(v);
}
void Write32(uint8_t* base, uint32_t va, uint32_t value) {
  value = __builtin_bswap32(value);
  __builtin_memcpy(base + va, &value, 4);
}
float ReadF(uint8_t* base, uint32_t va) { return std::bit_cast<float>(Read32(base, va)); }
void WriteF(uint8_t* base, uint32_t va, float value) { Write32(base, va, std::bit_cast<uint32_t>(value)); }

// < 0: the game's own floor (30 fps); 0: no floor; else the floor in seconds. saintsrow-nx (2026-12-21, the user: the
// ports' menu with the fps target): read each frame, worked out again only when the value changes (the menu sets it).
float Floor() {
  static std::string last;
  static float floor = -1.0f;
  const std::string& s = REXCVAR_GET(saintsrow_frame_rate);
  if (s.empty() || s != last) {
    last = s;
    float result = -1.0f;
    if (s == "Unlocked" || s == "unlocked" || s == "Off" || s == "off" || s == "0") {
      result = 0.0f;
    } else {
      const double fps = std::atof(s.c_str());
      if (fps > 30.5) result = float(1.0 / fps);
    }
    if (result < 0.0f)
      REXLOG_INFO("[frame_rate] saintsrow_frame_rate = \"{}\": the game's own limit (30 fps)", s);
    else if (result == 0.0f)
      REXLOG_INFO("[frame_rate] saintsrow_frame_rate = \"{}\": no floor on the frame time", s);
    else
      REXLOG_INFO("[frame_rate] saintsrow_frame_rate = \"{}\": the frame time's floor {:.3f} ms", s, result * 1000.0f);
    floor = result;
  }
  return floor;
}

// The game's own floor (1/30 s in play, 1/120 s in menus), kept so that going back to 30 from the menu gives the game
// its value again: whatever FrameTimeMin holds that is not what was last written here is the game's.
float g_written = -2.0f;
float g_game_floor = 1.0f / 30.0f;

constexpr uint32_t kTimes[] = {kFrameTime, kFrameTimeRaw, kFrameTimeUnscaled};
constexpr float kHeldFrame = 1e-6f;  // seconds; not 0, the game divides by the frame time

using Clock = std::chrono::steady_clock;
constexpr auto kTick = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / 30.0));
constexpr int kMostBehind = 4;  // ticks; further behind (a load) restarts the count
Clock::time_point g_next_tick{};
float g_held[3] = {};

// True when this frame falls between two cutscene ticks.
bool BetweenCutsceneTicks(uint8_t* base) {
  const auto now = Clock::now();
  if (!base[kCutsceneOn]) {
    g_next_tick = now;
    return false;
  }
  if (now < g_next_tick) return true;
  g_next_tick = now - g_next_tick > kTick * kMostBehind ? now + kTick : g_next_tick + kTick;
  return false;
}

// The game's frames a second, logged every 10 s (Frame_Limit runs once a frame), with the time it steps by.
void CountFrame(uint8_t* base) {
  static Clock::time_point start = Clock::now();
  static uint32_t frames = 0;
  static uint32_t held = 0;
  static double stepped = 0.0;
  ++frames;
  const float step = ReadF(base, kFrameTime);
  stepped += step;
  if (step <= kHeldFrame) ++held;
  const auto now = Clock::now();
  const double span = std::chrono::duration<double>(now - start).count();
  if (span < 10.0) return;
  REXLOG_INFO("[frame_rate] {:.1f} game frames a second ({} in {:.1f} s, {} between cutscene ticks); game time "
              "{:.2f} s", frames / span, frames, span, held, stepped);
  start = now;
  frames = held = 0;
  stepped = 0.0;
}

}  // namespace

void SaintsRowSkipCutscene(PPCContext& ctx, uint8_t* base);  // saintsrow_skip_cutscenes.cpp

REX_EXTERN(__imp__sub_8262FFE0);
REX_HOOK_RAW(sub_8262FFE0) {  // Frame_Limit
  SaintsRowSkipCutscene(ctx, base);
  const float floor = Floor();
  const float current = ReadF(base, kFrameTimeMin);
  if (current != g_written) g_game_floor = current;
  if (floor < 0.0f) {
    if (g_written > -1.0f) {  // set from the menu before: the game's own floor back
      if (current == g_written) WriteF(base, kFrameTimeMin, g_game_floor);
      g_written = -2.0f;
    }
    __imp__sub_8262FFE0(ctx, base);
    CountFrame(base);
    return;
  }
  WriteF(base, kFrameTimeMin, floor);
  g_written = floor;
  const bool held = BetweenCutsceneTicks(base);
  __imp__sub_8262FFE0(ctx, base);
  if (held) {
    // The frame runs and draws, but no game time passes; the time it took is kept for the next tick.
    for (int i = 0; i < 3; ++i) {
      g_held[i] += ReadF(base, kTimes[i]);
      WriteF(base, kTimes[i], kHeldFrame);
    }
    CountFrame(base);
    return;
  }
  // A tick (or no cutscene): it steps by its own time and the held frames'. Frame_Limit added only this frame's
  // milliseconds to the game time; the held frames' are added here.
  if (g_held[0] != 0.0f || g_held[1] != 0.0f || g_held[2] != 0.0f) {
    const float own = ReadF(base, kFrameTime);
    for (int i = 0; i < 3; ++i) {
      WriteF(base, kTimes[i], ReadF(base, kTimes[i]) + g_held[i]);
      g_held[i] = 0.0f;
    }
    const float total = ReadF(base, kFrameTime);
    const long held_ms = std::lround(total * 1000.0f) - std::lround(own * 1000.0f);
    Write32(base, kGameMs, Read32(base, kGameMs) + uint32_t(held_ms));
  }
  CountFrame(base);
}
