/**
 * saintsrow-nx (2026-12-20): Saints Row's D3D device (XDK 2.0.3215) against Katamari's (XDK 2.0.5632), whose offsets
 * Renut's code is written in.
 *
 * The code keeps Katamari's numbers and names the game's through GAME_OFF(katamari offset), evaluated as the code
 * compiles: an offset this map does not know stops the build ("GameOffsetUnmapped"), so no field is read or written at
 * a guessed place. Each band below is from tools/renut_device_layout_saintsrow.txt (the game's own code that stores or
 * reads the field, named there); a field outside them is added here once found.
 */
#pragma once

#include <cstdint>

namespace renut::gpu::d3d {

// Not constexpr: reaching it in a constant evaluation is the compile error.
inline uint32_t GameOffsetUnmapped(uint32_t katamari_offset) { return katamari_offset; }

constexpr uint32_t kGameRenderStates = 96;  // InitializeApiState (825E1DB0); Katamari 101
constexpr uint32_t kGameDeviceAllocSize = 0x5080;  // Direct3D_CreateDevice (825DAB58)
constexpr uint32_t kGameTitleMinusOneWords = 6;     // 825E25B0 sets 6 words to -1; Katamari 41

// Katamari device state Saints Row's XDK does not have; the code that keeps it is left out (#if) where these are 0.
// m_Predicated_PendingMask2 (Katamari +0x28): the game's device goes from m_Pending to m_pRing.
#define RENUT_GAME_HAS_PENDING2 0
// D3D::ConfigureForOnePassZPass and the words it sets (Katamari 0x3370): nothing in the game writes them.
#define RENUT_GAME_HAS_ONE_PASS_ZPASS 0
// The Swap's count and fence tag (Katamari 0x4098, 0x2AB0): the game's Swap (825E54A8) keeps the present fence tag and
// the one before it (+0x34E4, +0x34E8) only.
#define RENUT_GAME_HAS_SWAP_COUNT 0
// The gamma update flags (Katamari 0x412C): the game's StoreGamma (825DD140) writes the ramp into the ring at once.
#define RENUT_GAME_HAS_GAMMA_UPDATE_FLAGS 0
// BeginExport / EndExport's words (Katamari 0x34A8-0x34B0): Katamari's XDK has no memexport either; nor has the game.
#define RENUT_GAME_HAS_MEMEXPORT 0

constexpr uint32_t GameOffset(uint32_t k) {
  // m_Pending[5]
  if (k < 0x28)
    return k;
  // m_Predicated_PendingMask2: not in Saints Row's device
  if (k < 0x30)
    return GameOffsetUnmapped(k);
  // m_pRing, m_pRingLimit, m_pRingGuarantee, m_ReferenceCount (825E2828)
  if (k < 0x40)
    return k - 0x08;
  // the call tables (InitializeApiState): 96 render states, 20 samplers
  if (k < 0x1D4)
    return (k - 0x40) / 4 < kGameRenderStates ? k - 0x40 + 0x38 : GameOffsetUnmapped(k);
  if (k < 0x224)
    return k - 0x1D4 + 0x1B8;
  if (k < 0x3B8)
    return (k - 0x224) / 4 < kGameRenderStates ? k - 0x224 + 0x208 : GameOffsetUnmapped(k);
  if (k < 0x408)
    return k - 0x3B8 + 0x388;
  if (k < 0x480)
    return GameOffsetUnmapped(k);
  // m_Constants and the register packets (the flush 825DB5C8), the private header to the screen extent mode (825DEEE8
  // stores 14 at +0x2A24, Katamari +0x2AA4), the GPR allocation (SetShaderGPRAllocation 825D15D0 at +0x2A28) and the
  // word after it (825E49C0 at +0x2A2C)
  if (k < 0x2AB0)
    return k - 0x80;
  // Katamari's Swap fence tag: not in the game's device (RENUT_GAME_HAS_SWAP_COUNT)
  if (k < 0x2AB4)
    return GameOffsetUnmapped(k);
  // TilePredication, RunPredication, the flags bytes (SetPredication 825D91E0)
  if (k < 0x2AC0)
    return k - 0x84;
  // Katamari's 0x2AC0-0x2DF3: not found in the game's code (nothing reads its +0x2BCC..+0x2D1F)
  if (k < 0x2DF4)
    return GameOffsetUnmapped(k);
  // the private words before the vertex declaration, at the declaration's shift (no code of the game reads them; the
  // band only places the state tag chunk and DrawField bounds, d3d_native.h and render/draw.h)
  if (k < 0x2E24)
    return k - 0x104;
  // the vertex declaration (SetFVF 825D14A0 stores it at +0x2D20)
  if (k < 0x2E28)
    return k - 0x104;
  // the -1 qword (825DEEE8), the declaration's stream strides
  if (k < 0x2E40)
    return k - 0x100;
  // the private render state to the viewport (the getters; SetViewport 825CFD70 at +0x3068)
  if (k < 0x317C)
    return k - 0xF8;
  // the scissor rect (825CFCA8 at +0x3080), the shaders (825D1090, 825D1350), predication (825D91E0), BeginTiling's
  // surfaces, tile count, rects and origins (825D9368 at +0x30B4, +0x30C8, +0x30CC, +0x31BC), the Z-pass tile list
  // (825DB000 reads +0x3234) and its pitch (SetDepthStencilSurface 825D0480 reads +0x3270)
  if (k < 0x3370)
    return k - 0xFC;
  // Katamari's 0x3370 (ConfigureForOnePassZPass's width): Saints Row's XDK has no one-pass Z pass, nothing writes it
  if (k < 0x3374)
    return GameOffsetUnmapped(k);
  // the tiling extent, the clear colour, Z and stencil (825D9368 at +0x3274, +0x3280, +0x3290, +0x3294), InKickOff
  // (MakeSpace 825D38C0 returns while +0x32A0 is set)
  if (k < 0x33A4)
    return k - 0x100;
  // the vertices' saved ring end: the game's inline EndVertices (12 copies, as 82240810) restores m_pRing from +0x3324
  if (k >= 0x3474 && k < 0x3478)
    return k - 0x150;
  // the command buffer being recorded and the words BeginCommandBuffer (825D9C40) clears after it (+0x3368..+0x3380),
  // PresentInterval (its getter 825CF2A0 at +0x33B8)
  // the presentation parameters' copy (InitializePresentationParameters 825E2018 copies 124 bytes to +0x3384), the
  // front buffer format word (+0x33C4) and the scaler parameters, 14 words (the Swap 825E54A8 and 825E1C78 pass +0x3438)
  if (k >= 0x34B4 && k < 0x35BC)
    return k - 0x14C;
  // the presentation surfaces (InitializePresentationParameters 825E2018 at +0x3470..+0x3478), the allocator size and
  // the words BeginCommandBuffer sets (+0x34C8, +0x34CC, +0x34D8), the fence ring bits (SetFence 825D3580 at +0x34D0),
  // a -1 word (825E2828 at +0x34E0) and the present fence tag (Swap 825E54A8 at +0x34E4; it keeps the one before at
  // +0x34E8, a word Katamari lacks)
  if (k >= 0x39D0 && k < 0x3A48)
    return k - 0x560;
  // the two critical sections (825E25B0) and the gamma ramp, red, green and blue, 256 halfwords each (SetGammaRamp
  // 825D0760 compares and copies 1536 bytes at +0x3528)
  if (k >= 0x3A48 && k < 0x4084)
    return k - 0x55C;
  // the side buffer's address (825E25B0 allocates 4800 bytes and keeps the pointer at +0x3B48)
  if (k >= 0x4140 && k < 0x4144)
    return k - 0x5F8;
  // SetFence's no-write switch (825D3580 writes the completion only while +0x4E0C is 0) and the display mode words
  // InitializePresentationParameters stores (+0x4E14..+0x4E20)
  if (k >= 0x5404 && k < 0x541C)
    return k - 0x5F8;
  if (k >= 0x541C && k < 0x5424)  // the two -1 words (825E25B0, 825E2828)
    return k - 0x5F4;
  if (k >= 0x5438 && k < 0x5440)  // the performance frequency and its reciprocal (825E25B0)
    return k - 0x5F0;
  if (k >= 0x54A8 && k < 0x54A8 + 4 * kGameTitleMinusOneWords)  // the words 825E25B0 sets to -1 (+0x4EA8)
    return k - 0x600;
  if (k >= 0x56F8 && k < 0x56FC)  // the behaviour flags (Direct3D_CreateDevice)
    return k - 0x720;
  return GameOffsetUnmapped(k);
}

template <uint32_t K>
inline constexpr uint32_t kGameOffset = GameOffset(K);

}  // namespace renut::gpu::d3d

// The game's offset of a Katamari device offset, a constant (a field the map lacks does not compile).
#define GAME_OFF(k) (::renut::gpu::d3d::kGameOffset<(k)>)

static_assert(GAME_OFF(0x30) == 0x28);      // m_pRing
static_assert(GAME_OFF(0x480) == 0x400);    // TextureFetch
static_assert(GAME_OFF(0x2934) == 0x28B4);  // DepthControl
static_assert(GAME_OFF(0x2AB4) == 0x2A30);  // TilePredication
static_assert(GAME_OFF(0x2E24) == 0x2D20);  // VertexDeclaration
static_assert(GAME_OFF(0x2E40) == 0x2D48);  // BlendState
static_assert(GAME_OFF(0x3088) == 0x2F90);  // FVF
static_assert(GAME_OFF(0x3160) == 0x3068);  // Viewport
static_assert(GAME_OFF(0x318C) == 0x3090);  // PixelShader
static_assert(GAME_OFF(0x319C) == 0x30A0);  // Predication
static_assert(GAME_OFF(0x31C4) == 0x30C8);  // TileCount
static_assert(GAME_OFF(0x32B8) == 0x31BC);  // TileOrigins
static_assert(GAME_OFF(0x3374) == 0x3274);  // TilingExtent
static_assert(GAME_OFF(0x3390) == 0x3290);  // the tiles' clear Z
static_assert(GAME_OFF(0x33A0) == 0x32A0);  // InKickOff
static_assert(GAME_OFF(0x3474) == 0x3324);  // VerticesRingEnd
static_assert(GAME_OFF(0x34B4) == 0x3368);  // CommandBuffer
static_assert(GAME_OFF(0x3504) == 0x33B8);  // PresentInterval
static_assert(GAME_OFF(0x39D0) == 0x3470);  // AutoDepthStencil
static_assert(GAME_OFF(0x3A30) == 0x34D0);  // FenceRingBits
static_assert(GAME_OFF(0x3A44) == 0x34E4);  // PresentFenceTag
static_assert(GAME_OFF(0x5404) == 0x4E0C);  // FenceNoWrite
static_assert(GAME_OFF(0x2AA8) == 0x2A28);  // GprAllocation
static_assert(GAME_OFF(0x34D0) == 0x3384);  // the presentation parameters
static_assert(GAME_OFF(0x540C) == 0x4E14);  // the display width
static_assert(GAME_OFF(0x3584) == 0x3438);  // ScalerParameters
static_assert(GAME_OFF(0x3A84) == 0x3528);  // GammaRamp
static_assert(GAME_OFF(0x4140) == 0x3B48);  // SideBuffer
static_assert(GAME_OFF(0x54A8) == 0x4EA8);  // TitleMinusOne
static_assert(GAME_OFF(0x3A48) == 0x34EC);  // CriticalSection0
static_assert(GAME_OFF(0x541C) == 0x4E28);  // MinusOne
static_assert(GAME_OFF(0x56F8) == 0x4FD8);  // BehaviorFlags
