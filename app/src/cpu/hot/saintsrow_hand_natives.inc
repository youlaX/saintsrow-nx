// saintsrow-nx (2026-12-21, the user: "hand optimise 10 hot functions"): Saints Row's own hand-written natives, from the
// PC profile out/pc_runs/prof1 (docs/hand-and-machine-optimising-guide.md, section 3). Included inside namespace
// banjo::hand by banjo_hand_natives.h; listed in hand.txt and localized.txt. Each one was read instruction by
// instruction from app/generated/renut_recomp.N.cpp (the comment lines of the original PowerPC code) and keeps its
// exact results: the same stores, in guest memory, the same bytes, the same stack slots the original leaves.
// Each has its own key (banjo_hot_guest.cpp, saintsrow_hand_*), and declines (the generated copy runs) whatever it
// does not cover.

namespace saintsrow {

[[gnu::always_inline]] inline uint32_t LoadW(const uint8_t* p) {
  uint32_t w;
  std::memcpy(&w, p, 4);
  return __builtin_bswap32(w);
}
[[gnu::always_inline]] inline uint16_t LoadH(const uint8_t* p) {
  uint16_t h;
  std::memcpy(&h, p, 2);
  return __builtin_bswap16(h);
}
[[gnu::always_inline]] inline void StoreW(uint8_t* p, uint32_t w) {
  const uint32_t be = __builtin_bswap32(w);
  std::memcpy(p, &be, 4);
}
[[gnu::always_inline]] inline void StoreD(uint8_t* p, uint64_t d) {
  const uint64_t be = __builtin_bswap64(d);
  std::memcpy(p, &be, 8);
}
// [a, a + n) and [b, b + m) share a byte (n, m >= 1; neither wraps).
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint32_t n, uint32_t b, uint32_t m) {
  return uint32_t(a - b) < m || uint32_t(b - a) < n;
}
// PowerPC slw: a shift of 32 to 63 (the low six bits of the amount) gives 0.
[[gnu::always_inline]] inline uint32_t Slw(uint32_t v, uint32_t n) {
  n &= 63u;
  return n >= 32u ? 0u : v << n;
}
[[gnu::always_inline]] inline uint32_t Srw(uint32_t v, uint32_t n) {
  n &= 63u;
  return n >= 32u ? 0u : v >> n;
}
// __savegprlr_N's stores: r<first>..r31 (their 64-bit values as the function got them) at r1 - 8 * (33 - k), and the
// link register's low word at r1 - 8. Every function here saves through it; the restore puts the same values back.
[[gnu::always_inline]] inline void SaveGprLr(PPCContext& ctx, uint8_t* sp_host_top, uint32_t first) {
  static constexpr PPCRegister PPCContext::* kGpr[18] = {
      &PPCContext::r14, &PPCContext::r15, &PPCContext::r16, &PPCContext::r17, &PPCContext::r18, &PPCContext::r19,
      &PPCContext::r20, &PPCContext::r21, &PPCContext::r22, &PPCContext::r23, &PPCContext::r24, &PPCContext::r25,
      &PPCContext::r26, &PPCContext::r27, &PPCContext::r28, &PPCContext::r29, &PPCContext::r30, &PPCContext::r31};
  for (uint32_t k = first; k <= 31u; ++k) StoreD(sp_host_top - 8 * (33 - k), (ctx.*kGpr[k - 14]).u64);
  StoreW(sp_host_top - 8, uint32_t(ctx.lr));
}
// Byte-by-byte forward copy (the original's lbz / stb loops): memmove where that is the same result, the byte loop
// where the source runs into what this copy writes (LZ77's repeated pattern).
[[gnu::always_inline]] inline void CopyForward(uint8_t* d, const uint8_t* p, uint32_t n) {
  if (uintptr_t(d - p) >= n) {  // the source is not just below the destination
    if (n <= 16) {
      for (uint32_t i = 0; i < n; ++i) d[i] = p[i];
    } else {
      std::memmove(d, p, n);
    }
    return;
  }
  const uintptr_t dist = uintptr_t(d - p);
  if (dist == 1) {
    std::memset(d, p[0], n);
    return;
  }
  if (dist >= 8) {  // whole 8-byte steps never read what this step writes
    uint32_t i = 0;
    for (; i + 8 <= n; i += 8) {
      uint64_t v;
      std::memcpy(&v, p + i, 8);
      std::memcpy(d + i, &v, 8);
    }
    for (; i < n; ++i) d[i] = p[i];
    return;
  }
  for (uint32_t i = 0; i < n; ++i) d[i] = p[i];
}

}  // namespace saintsrow

// sub_82656CA8 - zlib 1.2.x inflate_fast(strm = r3, start = r4), the decompressor of the game's packfiles (the stream
// thread's 56 % on the PC; the city streams through it). PowerPC build (OFF = 1: pointers point one before the next
// byte). strm: next_in +0, avail_in +4, next_out +12, avail_out +16, msg +24, state +28. state: mode +0, wsize +32,
// whave +36, write +40, window +44, hold +48, bits +52, lencode +68, distcode +72, lenbits +76, distbits +80.
// A code ("this") is a big-endian word: op byte, bits byte, val halfword; the original passes each one through the stack
// word at r1 - 144 (stw, then lbz / lhz), so the last one it read is left there.
// The same algorithm, statement for statement: the same refills (two bytes when fewer than 15 bits, one or two for the
// extra bits), so the loop stops at the same input and output; the same copies (from the window in its two or three
// pieces, then from the output, byte-forward); the exit returns the unused whole bytes the same way. The errors write
// the same message pointer (0x82089138 "invalid distance too far back", 0x82089120 "invalid distance code",
// 0x82089104 "invalid literal/length code") and mode 27; the end of a block mode 11.
// Stack: __savegprlr_17's saves at r1 - 128 .. r1 - 8, the last code at r1 - 144.
// Declined: buffers that wrap around or are not one straight range (detail::Straight), an output that overlaps the
// input, the window, the tables' first entries, strm, state or the stack slots; a guard run (Logged) with more than
// 1 MB of output room (each byte of it is noted).
// Scratch not reproduced (hand.txt): r4-r11.
namespace n_82656CA8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(kSrInflateFast)) [[unlikely]] return false;
  const uint32_t strm = ctx.r3.u32, start = ctx.r4.u32, sp = ctx.r1.u32;
  if (!detail::Straight(strm, 32) || !detail::Straight(sp - 144u, 144)) [[unlikely]] return false;
  uint8_t* ps = ::banjo::hot::Raw(base, strm);
  const uint32_t state = LoadW(ps + 28);
  if (!detail::Straight(state, 84)) [[unlikely]] return false;
  uint8_t* pst = ::banjo::hot::Raw(base, state);
  const uint32_t next_in = LoadW(ps + 0), avail_in = LoadW(ps + 4);
  const uint32_t next_out = LoadW(ps + 12), avail_out = LoadW(ps + 16);
  const uint32_t wsize = LoadW(pst + 32), whave = LoadW(pst + 36), wwrite = LoadW(pst + 40), window = LoadW(pst + 44);
  const uint32_t lencode = LoadW(pst + 68), distcode = LoadW(pst + 72);
  const uint32_t lenbits = LoadW(pst + 76), distbits = LoadW(pst + 80);
  // inflate() calls this only with avail_in >= 6 and avail_out >= 258; anything else: the original.
  if (avail_in < 6u || avail_out < 258u || avail_in > 0x40000000u || avail_out > 0x40000000u) [[unlikely]] return false;
  if (lenbits > 15u || distbits > 15u || wsize > 0x10000u || whave > wsize || wwrite > wsize) [[unlikely]] return false;
  if (!detail::Straight(next_in, avail_in) || !detail::Straight(next_out, avail_out)) [[unlikely]] return false;
  if (wsize && !detail::Straight(window, wsize)) [[unlikely]] return false;
  if (Overlap(next_out, avail_out, next_in, avail_in) || Overlap(next_out, avail_out, strm, 32) ||
      Overlap(next_out, avail_out, state, 84) || Overlap(next_out, avail_out, sp - 144u, 144) ||
      (wsize && Overlap(next_out, avail_out, window, wsize)) || Overlap(next_out, avail_out, lencode, 8192) ||
      Overlap(next_out, avail_out, distcode, 8192))
    [[unlikely]] return false;
  if constexpr (!std::is_same_v<S, ::banjo::hot::Fast>) {
    if (avail_out > (1u << 20)) return false;
  }
  s.Hand(kSrInflateFast, avail_in);

  // __savegprlr_17
  if (!s.Note(sp - 128u, 128)) [[unlikely]] return true;
  SaveGprLr(ctx, ::banjo::hot::Raw(base, sp), 17);

  const uint8_t* const in0 = ::banjo::hot::Raw(base, next_in);
  uint8_t* const out0 = ::banjo::hot::Raw(base, next_out);
  const uint8_t* const win = wsize ? ::banjo::hot::Raw(base, window) : nullptr;
  if (!s.Note(next_out, avail_out)) [[unlikely]] return true;
  ::banjo::hot::Card(base, next_out, avail_out);

  // Positions as offsets: in = index of the last byte read (next_in - 1 + in), out the same for the output.
  uint32_t in = 0;                                   // bytes read
  const uint32_t last = avail_in - 5u;               // in < last: the loop goes on
  uint32_t out = 0;                                  // bytes written
  const uint32_t end = avail_out - 257u;             // out < end: the loop goes on
  const uint32_t lmask = Slw(1u, lenbits) - 1u, dmask = Slw(1u, distbits) - 1u;
  uint32_t hold = LoadW(pst + 48), bits = LoadW(pst + 52);
  uint32_t here = 0;
  uint32_t mode = 0, msg = 0;  // 0: no change; 11 end of block, 27 error
  auto code = [&](uint32_t table, uint32_t index) { return LoadW(::banjo::hot::Raw(base, table + index * 4u)); };

  do {
    if (bits < 15u) {
      hold += Slw(in0[in], bits);
      ++in;
      bits += 8u;
      hold += Slw(in0[in], bits);
      ++in;
      bits += 8u;
    }
    here = code(lencode, hold & lmask);
    for (;;) {  // dolen
      uint32_t op = here >> 24;
      const uint32_t nb = (here >> 16) & 0xFFu;
      bits -= nb;
      hold = Srw(hold, nb);
      if (op == 0u) {  // literal
        out0[out++] = uint8_t(here);
        break;
      }
      if (op & 16u) {  // length base
        uint32_t len = here & 0xFFFFu;
        op &= 15u;
        if (op) {
          if (bits < op) {
            hold += Slw(in0[in], bits);
            ++in;
            bits += 8u;
          }
          len += hold & (Slw(1u, op) - 1u);
          hold = Srw(hold, op);
          bits -= op;
        }
        if (bits < 15u) {
          hold += Slw(in0[in], bits);
          ++in;
          bits += 8u;
          hold += Slw(in0[in], bits);
          ++in;
          bits += 8u;
        }
        here = code(distcode, hold & dmask);
        for (;;) {  // dodist
          op = here >> 24;
          const uint32_t db = (here >> 16) & 0xFFu;
          bits -= db;
          hold = Srw(hold, db);
          if (op & 16u) {  // distance base
            uint32_t dist = here & 0xFFFFu;
            op &= 15u;
            if (bits < op) {
              hold += Slw(in0[in], bits);
              ++in;
              bits += 8u;
              if (bits < op) {
                hold += Slw(in0[in], bits);
                ++in;
                bits += 8u;
              }
            }
            dist += hold & (Slw(1u, op) - 1u);
            hold = Srw(hold, op);
            bits -= op;
            // op = out - beg: the output behind the copy point (out + start - avail_out, unsigned as the original's)
            const uint32_t behind = out + (start - avail_out) ;
            uint8_t* o = out0 + out;
            if (dist > behind) {  // some from the window
              uint32_t w = dist - behind;
              if (w > whave) {
                msg = 0x82089138u;  // "invalid distance too far back"
                mode = 27u;
                goto done;
              }
              if (wwrite == 0u) {  // very common case
                const uint8_t* from = win + (wsize - w);
                if (w < len) {
                  len -= w;
                  CopyForward(o, from, w);
                  o += w;
                  out += w;
                  from = o - dist;
                  CopyForward(o, from, len);
                } else {
                  CopyForward(o, from, len);
                }
              } else if (wwrite < w) {  // wrap around the window
                const uint8_t* from = win + (wsize + wwrite - w);
                w -= wwrite;
                if (w < len) {
                  len -= w;
                  CopyForward(o, from, w);
                  o += w;
                  out += w;
                  from = win;
                  if (wwrite < len) {
                    w = wwrite;
                    len -= w;
                    CopyForward(o, from, w);
                    o += w;
                    out += w;
                    from = o - dist;
                  }
                  CopyForward(o, from, len);
                } else {
                  CopyForward(o, from, len);
                }
              } else {  // contiguous in the window
                const uint8_t* from = win + (wwrite - w);
                if (w < len) {
                  len -= w;
                  CopyForward(o, from, w);
                  o += w;
                  out += w;
                  from = o - dist;
                }
                CopyForward(o, from, len);
              }
              out += len;
            } else {  // copy direct from the output
              CopyForward(o, o - dist, len);
              out += len;
            }
            break;
          }
          if ((op & 64u) == 0u) {  // second-level distance code
            here = code(distcode, (here & 0xFFFFu) + (hold & (Slw(1u, op) - 1u)));
            continue;
          }
          msg = 0x82089120u;  // "invalid distance code"
          mode = 27u;
          goto done;
        }
        break;
      }
      if ((op & 64u) == 0u) {  // second-level length code
        here = code(lencode, (here & 0xFFFFu) + (hold & (Slw(1u, op) - 1u)));
        continue;
      }
      if (op & 32u) {  // end of block
        mode = 11u;
        goto done;
      }
      msg = 0x82089104u;  // "invalid literal/length code"
      mode = 27u;
      goto done;
    }
  } while (in < last && out < end);
done:
  {
    // return unused bytes (on entry, bits < 8, so in won't go too far back)
    const uint32_t len = bits >> 3;
    in -= len;
    bits -= len << 3;
    hold &= Slw(1u, bits) - 1u;
    uint8_t* top = ::banjo::hot::Raw(base, sp);
    if (!s.Note(sp - 144u, 4) || !s.Note(strm, 28) || !s.Note(state, 56)) [[unlikely]] return true;
    StoreW(top - 144, here);
    ::banjo::hot::Card(base, strm, 28);
    ::banjo::hot::Card(base, state, 56);
    if (mode == 27u) StoreW(ps + 24, msg);
    if (mode) StoreW(pst + 0, mode);
    // strm->next_in = in + OFF (in counts from next_in - 1 + 1), avail_in = 5 + (last - in) unsigned
    StoreW(ps + 0, next_in + in);
    StoreW(ps + 4, (last - in) + 5u);
    StoreW(ps + 12, next_out + out);
    StoreW(ps + 16, (end - out) + 257u);
    StoreW(pst + 48, hold);
    StoreW(pst + 52, bits);
  }
  return true;
}

}  // namespace n_82656CA8

// sub_826574A8 - zlib 1.2.1 inflate_table(type = r3, lens = r4, codes = r5, table = r6, bits = r7, work = r8): the
// Huffman tables of each dynamic block of the packfiles (the stream thread's 24 % on the PC). Read instruction by
// instruction; this is the same algorithm in the same order (zlib 1.2.1: "max == 0" returns -1, ENOUGH - MAXD = 1286).
// Stack (all as the original leaves them): __savegprlr_16's saves at r1 - 136 .. r1 - 8; count[16] at r1 - 208,
// offs[1..15] at r1 - 174 (from where the original computes them), the code word "this" at r1 - 224 (the last one made).
// The value tables: lbase / lext at 0x8201BFB6 / 0x8201BFF6 (minus 257 entries), dbase / dext at 0x8201C238 /
// 0x8201C278, read from guest memory as the original does. Returns r3 = 0, 1 (out of table room) or -1.
// Declined: codes over 320 or with an upper half, a length over 15 (the original's count[] index would leave the
// array), buffers that wrap or overlap each other or the frame.
// Scratch not reproduced (hand.txt): r4-r11; r3 exact.
namespace n_826574A8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(kSrInflateTable)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t type = ctx.r3.u32, lens = ctx.r4.u32, codes = ctx.r5.u32, tablep = ctx.r6.u32, bitsp = ctx.r7.u32,
                 work = ctx.r8.u32, sp = ctx.r1.u32;
  const uint32_t frame = sp - 224u;
  constexpr uint32_t kTable = 1440u * 4u;
  if (codes > 320u) [[unlikely]] return false;
  const uint32_t lbytes = codes ? 2u * codes : 2u;
  if (!detail::Straight(lens, lbytes) || !detail::Straight(work, lbytes) || !detail::Straight(tablep, 4) ||
      !detail::Straight(bitsp, 4) || !detail::Straight(frame, 224))
    [[unlikely]] return false;
  const uint8_t* pl = ::banjo::hot::Raw(base, lens);
  for (uint32_t k = 0; k < codes; ++k)
    if (LoadH(pl + 2 * k) > 15u) [[unlikely]] return false;
  uint8_t* ptp = ::banjo::hot::Raw(base, tablep);
  const uint32_t table0 = LoadW(ptp);
  if (!detail::Straight(table0, kTable)) [[unlikely]] return false;
  if (Overlap(table0, kTable, lens, lbytes) || Overlap(table0, kTable, work, lbytes) ||
      Overlap(table0, kTable, tablep, 4) || Overlap(table0, kTable, bitsp, 4) || Overlap(table0, kTable, frame, 224) ||
      Overlap(work, lbytes, lens, lbytes) || Overlap(work, lbytes, frame, 224) || Overlap(work, lbytes, tablep, 4) ||
      Overlap(work, lbytes, bitsp, 4) || Overlap(lens, lbytes, frame, 224) || Overlap(tablep, 4, frame, 224) ||
      Overlap(bitsp, 4, frame, 224) || Overlap(tablep, 4, bitsp, 4))
    [[unlikely]] return false;
  s.Hand(kSrInflateTable, codes);
  if (!s.Note(frame, 224)) [[unlikely]] return true;
  uint8_t* top = ::banjo::hot::Raw(base, sp);
  SaveGprLr(ctx, top, 16);

  uint16_t count[16] = {};
  uint16_t offs[16] = {};
  bool offs_made = false, this_made = false;
  uint32_t this_word = 0;
  int32_t ret = 0;
  auto finish = [&]() {
    for (uint32_t k = 0; k < 16; ++k) {
      const uint16_t be = __builtin_bswap16(count[k]);
      std::memcpy(top - 208 + 2 * k, &be, 2);
    }
    if (offs_made)
      for (uint32_t k = 1; k < 16; ++k) {
        const uint16_t be = __builtin_bswap16(offs[k]);
        std::memcpy(top - 176 + 2 * k, &be, 2);
      }
    if (this_made) StoreW(top - 224, this_word);
    ctx.r3.s64 = ret;
  };

  for (uint32_t sym = 0; sym < codes; ++sym) ++count[LoadH(pl + 2 * sym)];
  uint8_t* pb = ::banjo::hot::Raw(base, bitsp);
  uint32_t root = LoadW(pb);
  uint32_t max = 15;
  for (;;) {
    if (count[max] != 0) break;
    --max;
    if (max < 1u) break;
  }
  if (root > max) root = max;
  if (max == 0) {
    ret = -1;
    finish();
    return true;
  }
  uint32_t min = 1;
  for (;;) {
    if (count[min] != 0) break;
    ++min;
    if (min > 15u) break;
  }
  if (root < min) root = min;
  int32_t left = 1;
  for (uint32_t len = 1; len <= 15u; ++len) {
    left <<= 1;
    left -= count[len];
    if (left < 0) {
      ret = -1;
      finish();
      return true;
    }
  }
  if (left > 0 && (type == 0u || uint32_t(codes - count[0]) != 1u)) {
    ret = -1;
    finish();
    return true;
  }
  offs[1] = 0;
  for (uint32_t len = 1; len < 15u; ++len) offs[len + 1] = uint16_t(offs[len] + count[len]);
  offs_made = true;
  if (!s.Note(work, lbytes)) [[unlikely]] return true;
  ::banjo::hot::Card(base, work, lbytes);
  uint8_t* pw = ::banjo::hot::Raw(base, work);
  for (uint32_t sym = 0; sym < codes; ++sym) {
    const uint32_t l = LoadH(pl + 2 * sym);
    if (l != 0) {
      const uint16_t be = __builtin_bswap16(uint16_t(sym));
      std::memcpy(pw + 2u * offs[l], &be, 2);
      offs[l] = uint16_t(offs[l] + 1u);
    }
  }
  uint32_t op_tab, val_tab;
  int32_t end;
  if (type == 0u) {
    op_tab = val_tab = work;
    end = 19;
  } else if (type == 1u) {
    val_tab = 0x8201C1B8u - 514u;
    op_tab = 0x8201C1F8u - 514u;
    end = 256;
  } else {
    val_tab = 0x8201C238u;
    op_tab = 0x8201C278u;
    end = -1;
  }
  uint32_t huff = 0, drop = 0, low = 0xFFFFFFFFu;
  uint32_t used = Slw(1u, root);
  uint32_t fill_curr = used;  // 1 << curr
  const uint32_t mask = used - 1u;
  uint32_t len = min, sym = 0;
  uint32_t next = table0;
  if (type == 1u && used >= 1286u) {
    ret = 1;
    finish();
    return true;
  }
  if (!s.Note(table0, kTable) || !s.Note(tablep, 4) || !s.Note(bitsp, 4)) [[unlikely]] return true;
  ::banjo::hot::Card(base, table0, kTable);
  auto put = [&](uint32_t addr, uint32_t word) { StoreW(::banjo::hot::Raw(base, addr), word); };
  for (;;) {
    const uint32_t w = LoadH(pw + 2 * sym);
    const uint32_t tbits = (len - drop) & 0xFFu;
    uint32_t top8, val;
    if (int32_t(w) < end) {
      top8 = 0;
      val = w;
    } else if (int32_t(w) > end) {
      top8 = LoadH(::banjo::hot::Raw(base, op_tab + 2u * w)) & 0xFFu;
      val = LoadH(::banjo::hot::Raw(base, val_tab + 2u * w));
    } else {
      top8 = 96;
      val = 0;
    }
    this_word = (top8 << 24) | (tbits << 16) | val;
    this_made = true;
    {
      const uint32_t incr = Slw(1u, len - drop);
      uint32_t fill = fill_curr;
      const uint32_t at = next + 4u * Srw(huff, drop);
      do {
        fill -= incr;
        put(at + 4u * fill, this_word);
      } while (fill != 0);
    }
    {
      uint32_t incr = Slw(1u, len - 1u);
      while (huff & incr) incr >>= 1;
      if (incr != 0) {
        huff &= incr - 1u;
        huff += incr;
      } else {
        huff = 0;
      }
    }
    ++sym;
    count[len] = uint16_t(count[len] - 1u);
    if (count[len] == 0) {
      if (len == max) break;
      len = LoadH(pl + 2u * LoadH(pw + 2 * sym));
    }
    if (len > root) {
      const uint32_t hl = huff & mask;
      if (hl != low) {
        if (drop == 0) drop = root;
        next += 4u * fill_curr;
        uint32_t curr = len - drop;
        uint32_t at = curr + drop;
        if (at < max) {
          int32_t lft = int32_t(Slw(1u, curr));
          for (;;) {
            lft -= count[at];
            if (lft <= 0) break;
            ++at;
            ++curr;
            lft <<= 1;
            if (at >= max) break;
          }
        }
        fill_curr = Slw(1u, curr);
        used += fill_curr;
        if (type == 1u && used >= 1286u) {
          ret = 1;
          finish();
          return true;
        }
        low = hl;
        const uint32_t t = LoadW(ptp);
        uint8_t* e = ::banjo::hot::Raw(base, t + 4u * low);
        e[0] = uint8_t(curr);
        e[1] = uint8_t(root);
        const uint16_t v = __builtin_bswap16(uint16_t(int32_t(next - t) >> 2));
        std::memcpy(e + 2, &v, 2);
      }
    }
  }
  // the rest of the table for incomplete codes
  this_word = (64u << 24) | (((len - drop) & 0xFFu) << 16);
  while (huff != 0) {
    if (drop != 0 && (huff & mask) != low) {
      next = LoadW(ptp);
      drop = 0;
      len = root;
      this_word = (this_word & 0xFF00FFFFu) | ((root & 0xFFu) << 16);
    }
    put(next + 4u * Srw(huff, drop), this_word);
    uint32_t incr = Slw(1u, len - 1u);
    while (huff & incr) incr >>= 1;
    if (incr != 0) {
      huff &= incr - 1u;
      huff += incr;
    } else {
      huff = 0;
    }
  }
  StoreW(ptp, LoadW(ptp) + 4u * used);
  StoreW(pb, root);
  ::banjo::hot::Card(base, tablep, 4);
  ::banjo::hot::Card(base, bitsp, 4);
  ret = 0;
  finish();
  return true;
}

}  // namespace n_826574A8

namespace saintsrow {
#if defined(REX_FMADDS_KNOWN)
#define SR_FMADDS(a, b, c) REX_FMADDS_KNOWN((a), (b), (c))
#else
#define SR_FMADDS(a, b, c) REX_FMADDS((a), (b), (c))
#endif
// lfs with the flush mode off (the natives below run only where the original has just switched it off).
[[gnu::always_inline]] inline double Lfs(const uint8_t* p) { return ::rex::ppc::SingleToDoublePure(LoadW(p)); }
[[gnu::always_inline]] inline uint32_t Bits(double d) {
  const float f = float(d);  // already a single-precision value
  uint32_t w;
  std::memcpy(&w, &f, 4);
  return w;
}
}  // namespace saintsrow

// sub_82232D48 - CPU skinning of one mesh piece (job threads: 5-7 % each on the PC): r3 = the skeleton (its matrices,
// 48 bytes each: three rows and a translation, at the word r3 + 256), r4 / r5 = descriptors (r4 + 8: the index list
// header, its count at +10 and the list at +4; r5 + 8: the vertex stream, base +4, stride +16, kind +20), r6 = the
// output, three floats per vertex index. For each listed vertex: position (+0, +4, +8), four weight bytes (+12) and four
// bone bytes (+16); out = sum over the four bones of (M_b * p + t_b) * w_b, then times 1 / (w0 + w1 + w2 + w3).
// The original keeps the running sums in the output itself (stfs, then lfs back before the next bone): this keeps them
// in registers and stores each output once, with the same arithmetic in the same order (fmuls / fmadds / fadds /
// fdivs as the generated code's macros), so the stored values are the same. Every intermediate the original stored is
// overwritten by its final value within the same vertex, and nothing reads the output in between: the result in memory
// is the same unless the output overlaps the inputs, which is declined. Stack: __savegprlr_27's saves, the four weights
// as 64-bit integers at r1 - 96 .. r1 - 72 and their sum at r1 - 64, from the last vertex. The flush mode is switched off
// as the original does (its first lfs). Declined: a vertex kind that is not 1 and not 3 (the original stops there), an
// output overlapping the vertices, the bones, the index list, the descriptors or the stack slots, and any range that
// wraps or is not straight.
// Scratch not reproduced (hand.txt): r4, r7-r10, f0, f4-f13.
namespace n_82232D48 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(kSrSkin)) [[unlikely]] return false;
  const uint32_t skel = ctx.r3.u32, sp = ctx.r1.u32, outp = ctx.r6.u32;
  if (!detail::Straight(ctx.r4.u32 + 8u, 4) || !detail::Straight(ctx.r5.u32 + 8u, 4) || !detail::Straight(skel + 256u, 4) ||
      !detail::Straight(sp - 96u, 96))
    [[unlikely]] return false;
  const uint32_t hdr = LoadW(::banjo::hot::Raw(base, ctx.r4.u32 + 8u));
  const uint32_t desc = LoadW(::banjo::hot::Raw(base, ctx.r5.u32 + 8u));
  if (!detail::Straight(hdr, 12) || !detail::Straight(desc, 24)) [[unlikely]] return false;
  const uint32_t count = LoadH(::banjo::hot::Raw(base, hdr + 10u));
  uint8_t* top = ::banjo::hot::Raw(base, sp);
  if (count == 0) {  // the original returns before its first lfs: only the saves
    s.Hand(kSrSkin, 0);
    if (!s.Note(sp - 48u, 48)) [[unlikely]] return true;
    SaveGprLr(ctx, top, 27);
    return true;
  }
  const uint8_t* pd = ::banjo::hot::Raw(base, desc);
  const uint32_t kind = LoadH(pd + 20);
  if (kind != 1u && kind != 3u) [[unlikely]] return false;
  const uint32_t list = LoadW(::banjo::hot::Raw(base, hdr + 4u));
  const uint32_t vbase = LoadW(pd + 4), stride = LoadH(pd + 16);
  const uint32_t mats = LoadW(::banjo::hot::Raw(base, skel + 256u));
  if (!detail::Straight(list, 2u * count) || !detail::Straight(mats, 48u * 256u)) [[unlikely]] return false;
  const uint8_t* pli = ::banjo::hot::Raw(base, list);
  uint32_t maxi = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t v = LoadH(pli + 2 * i);
    maxi = v > maxi ? v : maxi;
  }
  const uint32_t obytes = 12u * (maxi + 1u), vbytes = stride * maxi + 20u;
  if (!detail::Straight(outp, obytes) || !detail::Straight(vbase, vbytes)) [[unlikely]] return false;
  if (Overlap(outp, obytes, vbase, vbytes) || Overlap(outp, obytes, mats, 48u * 256u) ||
      Overlap(outp, obytes, list, 2u * count) || Overlap(outp, obytes, hdr, 12) || Overlap(outp, obytes, desc, 24) ||
      Overlap(outp, obytes, skel + 256u, 4) || Overlap(outp, obytes, ctx.r4.u32 + 8u, 4) ||
      Overlap(outp, obytes, ctx.r5.u32 + 8u, 4) || Overlap(outp, obytes, sp - 96u, 96))
    [[unlikely]] return false;
  s.Hand(kSrSkin, count);
  if (!s.Note(sp - 96u, 96) || !s.Note(outp, obytes)) [[unlikely]] return true;
  SaveGprLr(ctx, top, 27);
  ctx.fpscr.disableFlushMode();
  katamari::Fence();
  ::banjo::hot::Card(base, outp, obytes);
  const double one = ::rex::ppc::SingleToDoublePure(REX_RO_U32(0x820875F8, 0x3F800000));
  const uint8_t* pv0 = ::banjo::hot::Raw(base, vbase);
  const uint8_t* pm0 = ::banjo::hot::Raw(base, mats);
  uint8_t* po0 = ::banjo::hot::Raw(base, outp);
  uint32_t wl[4] = {0, 0, 0, 0}, wsum = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t idx = LoadH(pli + 2 * i);
    const uint8_t* pv = pv0 + stride * idx;
    uint8_t* po = po0 + 12u * idx;
    const double x = Lfs(pv), y = Lfs(pv + 4), z = Lfs(pv + 8);
    double ox = 0, oy = 0, oz = 0;
    for (uint32_t b = 0; b < 4; ++b) {
      const uint32_t wb = pv[12 + b];
      const uint8_t* m = pm0 + 48u * pv[16 + b];
      const double w = double(wb);  // fcfid of the byte, then frsp: exact
      wl[b] = wb;
      const double rx = REX_FADDS(SR_FMADDS(x, Lfs(m + 0), SR_FMADDS(Lfs(m + 12), y, REX_FMULS(Lfs(m + 24), z))), Lfs(m + 36));
      const double ry = REX_FADDS(SR_FMADDS(Lfs(m + 28), z, SR_FMADDS(Lfs(m + 4), x, REX_FMULS(Lfs(m + 16), y))), Lfs(m + 40));
      const double rz = REX_FADDS(SR_FMADDS(Lfs(m + 32), z, SR_FMADDS(Lfs(m + 8), x, REX_FMULS(Lfs(m + 20), y))), Lfs(m + 44));
      if (b == 0) {
        ox = REX_FMULS(rx, w);
        oy = REX_FMULS(ry, w);
        oz = REX_FMULS(rz, w);
      } else {
        ox = SR_FMADDS(rx, w, ox);
        oy = SR_FMADDS(ry, w, oy);
        oz = SR_FMADDS(rz, w, oz);
      }
    }
    wsum = wl[3] + wl[1] + wl[2] + wl[0];
    const double inv = REX_FDIVS(one, double(int64_t(int32_t(wsum))));
    StoreW(po, Bits(REX_FMULS(inv, ox)));
    StoreW(po + 4, Bits(REX_FMULS(oy, inv)));
    StoreW(po + 8, Bits(REX_FMULS(inv, oz)));
  }
  for (uint32_t b = 0; b < 4; ++b) StoreD(top - 96 + 8 * b, wl[b]);
  StoreD(top - 64, uint64_t(int64_t(int32_t(wsum))));
  return true;
}

}  // namespace n_82232D48

// sub_8264E598 - clips a polygon against a plane (Sutherland-Hodgman): r3 = n vertices (three floats each) at r4,
// output at r5, plane (a, b, c, d) at r6; returns r3 = the output count. Each edge (i, j = i + 1, wrapping; the first
// j is 1 without the wrap, as the original) classifies both ends by a*x + b*y + c*z + d against +1e-4 (0x38D1B717)
// and -1e-4 (0xB8D1B717): "outside" when greater than +1e-4. An end that is not outside is copied word for word; an
// edge that crosses gets the intersection point. The same arithmetic in the same order as the original (note the
// two different association orders of the plane distance), through the generated code's macros; the plane read once
// (the original reads it again after its stores, which cannot change it: an output over the plane is declined).
// Stack: __savegprlr_29's saves, f31 at r1 - 40, the last intersection point at r1 - 64 (the original passes it
// through there). The flush mode is switched off as the original does (its constant loads) when n > 0.
// Declined: n over 4096, output overlapping the input, the plane or the stack slots, ranges that wrap.
// Scratch not reproduced (hand.txt): r4-r11, f0-f13 (f31 restored by the original); r3 exact.
namespace n_8264E598 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(kSrClip)) [[unlikely]] return false;
  const int32_t n = ctx.r3.s32;
  const uint32_t in = ctx.r4.u32, outp = ctx.r5.u32, plane = ctx.r6.u32, sp = ctx.r1.u32;
  if (n > 4096) [[unlikely]] return false;
  if (!detail::Straight(sp - 64u, 64)) [[unlikely]] return false;
  uint8_t* top = ::banjo::hot::Raw(base, sp);
  if (n <= 0) {
    s.Hand(kSrClip, 0);
    if (!s.Note(sp - 40u, 40)) [[unlikely]] return true;
    SaveGprLr(ctx, top, 29);
    StoreD(top - 40, ctx.f31.u64);
    ctx.r3.u64 = 0;
    return true;
  }
  const uint32_t ibytes = 12u * uint32_t(n < 2 ? 2 : n), obytes = 24u * uint32_t(n);
  if (!detail::Straight(in, ibytes) || !detail::Straight(outp, obytes) || !detail::Straight(plane, 16)) [[unlikely]]
    return false;
  if (Overlap(outp, obytes, in, ibytes) || Overlap(outp, obytes, plane, 16) || Overlap(outp, obytes, sp - 64u, 64))
    [[unlikely]] return false;
  s.Hand(kSrClip, uint32_t(n));
  if (!s.Note(sp - 64u, 64) || !s.Note(outp, obytes)) [[unlikely]] return true;
  SaveGprLr(ctx, top, 29);
  StoreD(top - 40, ctx.f31.u64);
  ctx.fpscr.disableFlushMode();
  katamari::Fence();
  ::banjo::hot::Card(base, outp, obytes);
  const double lo = ::rex::ppc::SingleToDoublePure(REX_RO_U32(0x8208952C, 0xB8D1B717));
  const double hi = ::rex::ppc::SingleToDoublePure(REX_RO_U32(0x82089518, 0x38D1B717));
  const uint8_t* pp = ::banjo::hot::Raw(base, plane);
  const double a = Lfs(pp), b = Lfs(pp + 4), c = Lfs(pp + 8), d = Lfs(pp + 12);
  const uint8_t* pi = ::banjo::hot::Raw(base, in);
  uint8_t* po = ::banjo::hot::Raw(base, outp);
  uint32_t count = 0;
  bool point = false;
  uint32_t px = 0, py = 0, pz = 0;
  auto outside = [&](double v) {  // class 1 (greater than +1e-4): "outside"; the others (incl. NaN): not
    return v > hi;
  };
  (void)lo;
  uint32_t j = 1;
  const uint8_t* cur = pi;
  for (int32_t left = n; left != 0; --left) {
    const double xc = Lfs(cur), yc = Lfs(cur + 4), zc = Lfs(cur + 8);
    const double dc = REX_FADDS(SR_FMADDS(zc, c, SR_FMADDS(xc, a, REX_FMULS(yc, b))), d);
    const uint8_t* nx = pi + 12u * j;
    const double xn = Lfs(nx), yn = Lfs(nx + 4), zn = Lfs(nx + 8);
    const double dn = REX_FADDS(SR_FMADDS(xn, a, SR_FMADDS(yn, b, REX_FMULS(zn, c))), d);
    const bool in_c = !outside(dc), in_n = !outside(dn);
    bool cross;
    if (in_c) {
      std::memcpy(po, cur, 12);  // lwz / stw: the words as they are
      po += 12;
      ++count;
      cross = !in_n;
    } else {
      cross = in_n;
    }
    if (cross) {
      ++count;
      const double f1 = REX_FMULS(zn, c);
      const double f11a = REX_FMULS(zc, c);
      const double f6 = REX_FSUBS(zn, zc);
      const double f2 = SR_FMADDS(yn, b, f1);
      const double f11b = SR_FMADDS(yc, b, f11a);
      const double f7 = REX_FSUBS(yn, yc);
      const double f8 = REX_FSUBS(xn, xc);
      PPCRegister f10;
      f10.f64 = SR_FMADDS(a, xn, f2);
      const double f11c = REX_FNEG_FUSED(SR_FMADDS(xc, a, f11b));
      REX_FNEG(f10, f10);
      const double f9 = REX_FSUBS(d, f11c);
      const double den = REX_FSUBS(f10.f64, f11c);
      const double t = REX_FDIVS(f9, den);
      px = Bits(REX_FADDS(xc, REX_FMULS(f8, t)));
      py = Bits(REX_FADDS(yc, REX_FMULS(f7, t)));
      pz = Bits(REX_FADDS(zc, REX_FMULS(f6, t)));
      point = true;
      StoreW(po, px);
      StoreW(po + 4, py);
      StoreW(po + 8, pz);
      po += 12;
    }
    ++j;
    cur += 12;
    if (j == uint32_t(n)) j = 0;
  }
  if (point) {
    StoreW(top - 64, px);
    StoreW(top - 60, py);
    StoreW(top - 56, pz);
  }
  ctx.r3.u64 = count;
  return true;
}

}  // namespace n_8264E598

// sub_821342A8 - 2D gradient noise (Perlin): f1 = x, f2 = y, r5 = the lattice period; returns f1. The original scales
// x and y by float(r5 * 4), takes the lattice cells (fctiwz, then a divw remainder by r5 * 4) and the fractions (a floor
// helper, sub_826FE078), fades them (6t^5 - 15t^4 + 10t^3), and calls the gradient helper (sub_821340A8: a table of 16
// (gx, gy) pairs, filled once) four times. Here the helpers are inlined; the arithmetic is the generated code's, macro
// for macro (including the _L forms it uses). Declined: the gradient table not filled yet (the original fills it),
// r5 * 4 not a positive int, x or y scaled out of +-2^30, not finite, or a nonzero magnitude under FLT_MIN (the floor
// helper's sign test), so the truncations and floor are the plain ones.
// Stack: __savegprlr_28's saves, f29..f31 at r1 - 64..-48, the back chain at r1 - 160, and the conversion slot
// (r1 - 80: the last fctiwz word, then r5 * 4). Scratch not reproduced (hand.txt): r3, r5-r11, f0, f2-f13, cr6.
namespace n_821342A8 {

[[gnu::always_inline]] inline bool Plain(double v) {
  const double m = v < 0 ? -v : v;
  return m < 1073741824.0 && (m == 0.0 || m >= 1.1754943508222875e-38);
}

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(kSrNoise)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32;
  const int32_t period = int32_t(ctx.r5.u32 << 2);
  if (period <= 0) [[unlikely]] return false;
  if (!(LoadW(::banjo::hot::Raw(base, 0x840B6CFCu)) & 1u)) [[unlikely]] return false;  // the table filled
  if (!detail::Straight(sp - 160u, 160)) [[unlikely]] return false;
  const double scale = double(float(double(int64_t(uint32_t(period)))));
  const double x = REX_FMULS_L(scale, ctx.f1.f64);
  const double y = REX_FMULS_L(scale, ctx.f2.f64);
  if (!Plain(x) || !Plain(y)) [[unlikely]] return false;
  s.Hand(kSrNoise, 1);
  if (!s.Note(sp - 160u, 160)) [[unlikely]] return true;
  ctx.fpscr.disableFlushMode();
  const double one = ::rex::ppc::SingleToDoublePure(REX_RO_U32(0x820875F8, 0x3F800000));
  const int32_t ix = int32_t(x), iy = int32_t(y);
  const int32_t ix1 = int32_t(REX_FADDS(x, one)), iy1 = int32_t(REX_FADDS(y, one));
  const uint32_t cx = uint32_t(ix % period), cy = uint32_t(iy % period);
  const uint32_t cx1 = uint32_t(ix1 % period), cy1 = uint32_t(iy1 % period);
  const double fx = REX_FSUBS_L(x, double(float(std::floor(x))));
  const double fy = REX_FSUBS_L(y, double(float(std::floor(y))));
  const uint8_t* perm = ::banjo::hot::Raw(base, 0x829ACCF8u);
  const uint8_t* grad = ::banjo::hot::Raw(base, 0x840B5D10u);
  auto g = [&](uint32_t h, double gx, double gy) {
    const uint8_t* e = grad + ((h << 3) & 0x78u);
    const double a = double(std::bit_cast<float>(LoadW(e)));
    const double b = double(std::bit_cast<float>(LoadW(e + 4)));
    return REX_FMADDS(b, gy, REX_FMULS_L(a, gx));
  };
  const double c6 = ::rex::ppc::SingleToDoublePure(REX_RO_U32(0x82039F30, 0x40C00000));
  const double c15 = ::rex::ppc::SingleToDoublePure(REX_RO_U32(0x82038160, 0x41700000));
  const double c10 = ::rex::ppc::SingleToDoublePure(REX_RO_U32(0x82038164, 0x41200000));
  double u = REX_FMADDS(fx, c6, -c15);
  double v = REX_FMADDS_KNOWN(fy, c6, -c15);
  u = REX_FMADDS(u, fx, c10);
  v = REX_FMADDS_KNOWN(v, fy, c10);
  u = REX_FMULS_L(u, fx);
  u = REX_FMULS_L(u, fx);
  v = REX_FMULS(v, fy);
  u = REX_FMULS_L(u, fx);
  v = REX_FMULS(v, fy);
  v = REX_FMULS(v, fy);
  const uint32_t r6 = perm[cx & 0xFFu], r7 = cy & 0xFFu;
  const double n00 = g(perm[r7 + r6], fx, fy);
  const double fx1 = REX_FSUBS_L(fx, one);
  const uint32_t r5 = perm[cx1 & 0xFFu];
  const double n10 = g(perm[r5 + r7], fx1, fy);
  const double fy1 = REX_FSUBS_L(fy, one);
  const uint32_t r7b = cy1 & 0xFFu;
  const double n01 = g(perm[r7b + r6], fx, fy1);
  const double iu = REX_FSUBS_L(one, u);
  const double n11 = g(perm[r7b + r5], fx1, fy1);
  double a0 = REX_FMULS_L(n10, u);
  double a1 = REX_FMULS_L(iu, n01);
  const double iv = REX_FSUBS_L(one, v);
  a0 = REX_FMADDS(iu, n00, a0);
  a1 = REX_FMADDS(n11, u, a1);
  a0 = REX_FMULS(a0, iv);
  uint8_t* top = ::banjo::hot::Raw(base, sp);
  SaveGprLr(ctx, top, 28);
  StoreD(top - 64, ctx.f29.u64);
  StoreD(top - 56, ctx.f30.u64);
  StoreD(top - 48, ctx.f31.u64);
  StoreW(top - 160, sp);
  StoreW(top - 80, uint32_t(iy1));
  StoreW(top - 76, uint32_t(period));
  ctx.f1.f64 = REX_FMADDS(a1, v, a0);
  return true;
}

}  // namespace n_821342A8

// sub_82125E30 - is a shape behind all of an object's planes? r4 = the object: its plane count at +0 (3..9), for each
// plane i a point index at +20 + 16 i and the plane (a, b, c, d) at +176 + 16 i; r3 = the points (three floats each).
// For each plane (from the last down, as the original's jump table enters), a*px + b*py + c*pz + d is taken through
// the generated code's macros in its order, fsel'd to 1.0 or 0.0, and summed; returns r3 = 1 when the sum is not above
// 0.0 (the constant at 0x820875EC), else 0. A count outside 3..9 returns 1 without reading. Stack: the lr word at
// r1 - 8 and __savefpr_25's saves (f25..f31 at r1 - 64..-16). Scratch not reproduced (hand.txt): r0, r9-r12, ctr,
// f0, f2-f13, cr6 (f25..f31 are restored by the original).
namespace n_82125E30 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(kSrPlanes)) [[unlikely]] return false;
  const uint32_t obj = ctx.r4.u32, pts = ctx.r3.u32, sp = ctx.r1.u32;
  if (!detail::Straight(sp - 64u, 64) || !detail::Straight(obj, 320)) [[unlikely]] return false;
  const uint8_t* o = ::banjo::hot::Raw(base, obj);
  const uint32_t k = LoadW(o) - 3u;
  ctx.fpscr.disableFlushMode();
  const double zero = ::rex::ppc::SingleToDoublePure(REX_RO_U32(0x820875EC, 0x00000000));
  uint32_t result = 1;
  if (k <= 6u) {
    const double f13 = std::bit_cast<double>(REX_RO_U64(0x82089248, 0x3FF0000000000000ull));
    const double f12 = std::bit_cast<double>(REX_RO_U64(0x82089238, 0x0000000000000000ull));
    double sum = zero;
    bool first = (k == 6u);
    for (int32_t i = int32_t(k) + 2; i >= 0; --i) {
      const uint32_t at = pts + 12u * LoadW(o + 20 + 16 * i);
      if (!detail::Straight(at, 12)) [[unlikely]] return false;
      const uint8_t* p = ::banjo::hot::Raw(base, at);
      const uint8_t* pl = o + 176 + 16 * i;
      const double px = double(std::bit_cast<float>(LoadW(p))), py = double(std::bit_cast<float>(LoadW(p + 4)));
      const double pz = double(std::bit_cast<float>(LoadW(p + 8)));
      const double a = double(std::bit_cast<float>(LoadW(pl))), b = double(std::bit_cast<float>(LoadW(pl + 4)));
      const double c = double(std::bit_cast<float>(LoadW(pl + 8))), d = double(std::bit_cast<float>(LoadW(pl + 12)));
      const double dist = REX_FADDS(REX_FMADDS_KNOWN(px, a, REX_FMADDS_KNOWN(pz, c, REX_FMULS(py, b))), d);
      const double hit = double(float(::rex::ppc::GeZeroAnyMode(dist) ? f13 : f12));
      sum = first ? hit : REX_FADDS(hit, sum);
      first = false;
    }
    result = sum > zero ? 0u : 1u;
  }
  s.Hand(kSrPlanes, 1);
  if (!s.Note(sp - 64u, 64)) [[unlikely]] return true;
  uint8_t* top = ::banjo::hot::Raw(base, sp);
  StoreW(top - 8, uint32_t(ctx.lr));
  StoreD(top - 64, ctx.f25.u64);
  StoreD(top - 56, ctx.f26.u64);
  StoreD(top - 48, ctx.f27.u64);
  StoreD(top - 40, ctx.f28.u64);
  StoreD(top - 32, ctx.f29.u64);
  StoreD(top - 24, ctx.f30.u64);
  StoreD(top - 16, ctx.f31.u64);
  ctx.r3.u64 = result;
  return true;
}

}  // namespace n_82125E30

// sub_82603670 - a 256-sample two-tap filter over a 512-entry ring (the audio decoder of sub_826016B8, on the stream
// threads): r3 = the state (taps at +0/+12/+24, gains at +4/+16/+28, the carried outputs at +8/+32, the write index at
// +36, the ring at +44), r4 = 256 input samples, r5/r6 = the two outputs (257 each: the carried value, then one per
// sample). Each sample: out1 = g4 * ring[(i - t12 + t0) & 511] + g16 * ring[(i - ...) & 511], out2 = g28 * ring[...],
// and the input sample stored at ring[w + i] (unmasked, as the original). The same order of loads and stores per
// sample, so aliasing between the buffers behaves the same; the same macros. Declined: a write index over 511 or
// buffers that wrap. Stack: __savegprlr_27's saves. Scratch not reproduced (hand.txt): r4-r11, f0, f8-f13, cr6.
namespace saintsrow {

// The two-tap ring filter of sub_82603670 (a 512-entry ring) and sub_826039D8 (2048): N the ring size.
template <uint32_t N, uint32_t Key, class S>
[[gnu::always_inline]] inline bool TwoTap(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(Key)) [[unlikely]] return false;
  const uint32_t st = ctx.r3.u32, in = ctx.r4.u32, o1 = ctx.r5.u32, o2 = ctx.r6.u32, sp = ctx.r1.u32;
  if (!detail::Straight(st, 44 + 4 * (N + 256)) || !detail::Straight(in, 1024) || !detail::Straight(o1, 1028) ||
      !detail::Straight(o2, 1028) || !detail::Straight(sp - 40u, 40)) [[unlikely]]
    return false;
  uint8_t* ps = ::banjo::hot::Raw(base, st);
  const uint32_t w = LoadW(ps + 36);
  if (w > N - 1) [[unlikely]] return false;
  s.Hand(Key, 256);
  if (!s.Note(sp - 40u, 40) || !s.Note(st + 8u, 4) || !s.Note(st + 32u, 4) || !s.Note(st + 36u, 4) ||
      !s.Note(st + 44u + 4u * w, 1024) || !s.Note(o1, 1028) || !s.Note(o2, 1028)) [[unlikely]]
    return true;
  SaveGprLr(ctx, ::banjo::hot::Raw(base, sp), 27);
  ctx.fpscr.disableFlushMode();
  katamari::Fence();
  ::banjo::hot::Card(base, st + 44u + 4u * w, 1024);
  ::banjo::hot::Card(base, o1, 1028);
  ::banjo::hot::Card(base, o2, 1028);
  ::banjo::hot::Card(base, st, 40);
  const uint32_t t12 = LoadW(ps + 12);
  const uint32_t d0 = t12 - LoadW(ps + 0), d24 = t12 - LoadW(ps + 24);
  uint32_t r11 = w - t12;
  const uint32_t carry1 = LoadW(ps + 8), carry2 = LoadW(ps + 32);
  const double g16 = double(std::bit_cast<float>(LoadW(ps + 16)));
  const double g4 = double(std::bit_cast<float>(LoadW(ps + 4)));
  const double g28 = double(std::bit_cast<float>(LoadW(ps + 28)));
  uint8_t* ring = ps + 44;
  const uint8_t* pi = ::banjo::hot::Raw(base, in);
  uint8_t* p1 = ::banjo::hot::Raw(base, o1);
  uint8_t* p2 = ::banjo::hot::Raw(base, o2);
  uint8_t* pw = ring + 4u * w;
  StoreW(p1, carry1);
  StoreW(p2, carry2);
  double v1 = 0, v2 = 0;
  for (uint32_t i = 0; i < 256; ++i) {
    const uint32_t x = LoadW(pi + 4 * i);
    double a = double(std::bit_cast<float>(LoadW(ring + ((r11 << 2) & ((N - 1) << 2)))));
    a = REX_FMULS(a, g16);
    const double b = double(std::bit_cast<float>(LoadW(ring + (((d0 + r11) << 2) & ((N - 1) << 2)))));
    const double c = double(std::bit_cast<float>(LoadW(ring + (((d24 + r11) << 2) & ((N - 1) << 2)))));
    ++r11;
    StoreW(pw + 4 * i, x);
    v2 = REX_FMULS(c, g28);
    StoreW(p2 + 4 * (i + 1), Bits(v2));
    v1 = REX_FMADDS_KNOWN(b, g4, a);
    StoreW(p1 + 4 * (i + 1), Bits(v1));
  }
  StoreW(ps + 8, Bits(v1));
  StoreW(ps + 32, Bits(v2));
  StoreW(ps + 36, (w + 256u) & (N - 1));
  return true;
}

}  // namespace saintsrow

namespace n_82603670 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  return saintsrow::TwoTap<512, kSrFilter>(ctx, base, s);
}

}  // namespace n_82603670

// sub_821287B0 - the distance between two points (r3, r4: three floats each), times a constant (0x82089A60): returns
// f1 = sqrt(dy*dy + dz*dz + dx*dx) * k in the original's order and macros. Declined while the byte at 0x8370D726 is
// set (the original then calls sub_82631398 first). Stack: the lr word at r1 - 8, r31 at r1 - 16, f29..f31 at
// r1 - 40..-24, the back chain at r1 - 144. Scratch not reproduced (hand.txt): r11, f0, f11-f13.
namespace n_821287B0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(kSrDistance)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32, sp = ctx.r1.u32;
  if (*::banjo::hot::Raw(base, 0x8370D726u) != 0) [[unlikely]] return false;
  if (!detail::Straight(a, 12) || !detail::Straight(b, 12) || !detail::Straight(sp - 144u, 144)) [[unlikely]]
    return false;
  if (Overlap(sp - 144u, 144, a, 12) || Overlap(sp - 144u, 144, b, 12)) [[unlikely]] return false;
  s.Hand(kSrDistance, 1);
  if (!s.Note(sp - 144u, 144)) [[unlikely]] return true;
  ctx.fpscr.disableFlushMode();
  const uint8_t* pa = ::banjo::hot::Raw(base, a);
  const uint8_t* pb = ::banjo::hot::Raw(base, b);
  const double x = double(std::bit_cast<float>(LoadW(pa))), y = double(std::bit_cast<float>(LoadW(pa + 4)));
  const double z = double(std::bit_cast<float>(LoadW(pa + 8)));
  const double dy = REX_FSUBS_L(y, double(std::bit_cast<float>(LoadW(pb + 4))));
  const double dz = REX_FSUBS_L(z, double(std::bit_cast<float>(LoadW(pb + 8))));
  const double yy = REX_FMULS(dy, dy);
  const double dx = REX_FSUBS_L(x, double(std::bit_cast<float>(LoadW(pb))));
  const double sum = REX_FMADDS_KNOWN(dx, dx, REX_FMADDS_KNOWN(dz, dz, yy));
  const double k = ::rex::ppc::SingleToDoublePure(REX_RO_U32(0x82089A60, 0x3F450E6E));
  uint8_t* top = ::banjo::hot::Raw(base, sp);
  StoreW(top - 8, uint32_t(ctx.lr));
  StoreD(top - 16, ctx.r31.u64);
  StoreD(top - 40, ctx.f29.u64);
  StoreD(top - 32, ctx.f30.u64);
  StoreD(top - 24, ctx.f31.u64);
  StoreW(top - 144, sp);
  ctx.f1.f64 = REX_FMULS(REX_FSQRTS(sum), k);
  return true;
}

}  // namespace n_821287B0

// sub_826039D8 - the same two-tap ring filter as sub_82603670 over a 2048-entry ring (its masks 0x1FFC and 2047).
namespace n_826039D8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  return saintsrow::TwoTap<2048, kSrFilter2>(ctx, base, s);
}

}  // namespace n_826039D8

// sub_82603EF0 - the decoder's one-tap pair over a 1024-entry ring: r3 = the state (taps at +0/+12, the gains at +4/
// +16, the carried outputs at +8/+20, the write index at +24, the ring at +32), r4 = 256 input samples, r5/r6 = the
// outputs (257 each). Each sample: out1 = ring[(i + w - t0) & 1023] * g4, out2 = ring[(i + w - t12) & 1023] * g16,
// the input stored at ring[w + i] (unmasked); the original's order of loads and stores. Stack: __savegprlr_29's
// saves. Scratch not reproduced (hand.txt): r4-r11, f0, f10-f13, cr6.
namespace n_82603EF0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(kSrOneTap)) [[unlikely]] return false;
  const uint32_t st = ctx.r3.u32, in = ctx.r4.u32, o1 = ctx.r5.u32, o2 = ctx.r6.u32, sp = ctx.r1.u32;
  if (!detail::Straight(st, 32 + 4 * (1024 + 256)) || !detail::Straight(in, 1024) || !detail::Straight(o1, 1028) ||
      !detail::Straight(o2, 1028) || !detail::Straight(sp - 24u, 24)) [[unlikely]]
    return false;
  uint8_t* ps = ::banjo::hot::Raw(base, st);
  const uint32_t w = LoadW(ps + 24);
  if (w > 1023u) [[unlikely]] return false;
  s.Hand(kSrOneTap, 256);
  if (!s.Note(sp - 24u, 24) || !s.Note(st + 8u, 4) || !s.Note(st + 20u, 8) || !s.Note(st + 32u + 4u * w, 1024) ||
      !s.Note(o1, 1028) || !s.Note(o2, 1028)) [[unlikely]]
    return true;
  SaveGprLr(ctx, ::banjo::hot::Raw(base, sp), 29);
  ctx.fpscr.disableFlushMode();
  katamari::Fence();
  ::banjo::hot::Card(base, st + 32u + 4u * w, 1024);
  ::banjo::hot::Card(base, o1, 1028);
  ::banjo::hot::Card(base, o2, 1028);
  ::banjo::hot::Card(base, st, 28);
  uint32_t r9 = w - LoadW(ps + 12), r10 = w - LoadW(ps + 0);
  const uint32_t carry1 = LoadW(ps + 8), carry2 = LoadW(ps + 20);
  const double g4 = double(std::bit_cast<float>(LoadW(ps + 4)));
  const double g16 = double(std::bit_cast<float>(LoadW(ps + 16)));
  uint8_t* ring = ps + 32;
  const uint8_t* pi = ::banjo::hot::Raw(base, in);
  uint8_t* p1 = ::banjo::hot::Raw(base, o1);
  uint8_t* p2 = ::banjo::hot::Raw(base, o2);
  uint8_t* pw = ring + 4u * w;
  StoreW(p1, carry1);
  StoreW(p2, carry2);
  double v1 = 0, v2 = 0;
  for (uint32_t i = 0; i < 256; ++i) {
    const uint32_t x = LoadW(pi + 4 * i);
    const double a = double(std::bit_cast<float>(LoadW(ring + ((r10 << 2) & 0xFFCu))));
    const double b = double(std::bit_cast<float>(LoadW(ring + ((r9 << 2) & 0xFFCu))));
    v1 = REX_FMULS(a, g4);
    StoreW(pw + 4 * i, x);
    v2 = REX_FMULS(b, g16);
    StoreW(p1 + 4 * (i + 1), Bits(v1));
    ++r10;
    StoreW(p2 + 4 * (i + 1), Bits(v2));
    ++r9;
  }
  StoreW(ps + 8, Bits(v1));
  StoreW(ps + 20, Bits(v2));
  StoreW(ps + 24, (w + 256u) & 1023u);
  return true;
}

}  // namespace n_82603EF0

// sub_822447B0 - builds the stencil shadow volume of one mesh piece: the job threads' hottest function on the Switch
// (2026-12-21, console run 7: 31 % of a core, more than any render-thread function). r3 = the volume record (on the
// caller's stack): +0 the mesh (+8: the index list header, the list at +0 and its length at +8), +4 the geometry (+8:
// the vertex header, the hash-size count at +0 and the vertex count at +12), +8 the face planes (12 bytes each) or 0,
// +12 the positions, +16 their stride, +20/+24/+28 the light, +32 (+8: a mask), +36 the caps switch, +40 the strip-group
// count and +44 the groups (8 bytes: first index, index count, -, first plane), +48 the output indices, +0x10030 their
// count. Four passes, the same as the original's: (1) each strip triangle's facing (2 = towards the light, 1 = away;
// 0 = degenerate) by its plane or by the cross product of its edges (the same simde vector operations as the generated
// code: vsubfp, the two vpermwi128, vmulfp128, vnmsubfp, vmsum3fp128 / vmsum4fp128), ORed into the vertices' bytes;
// (2) the silhouette edges into an open-addressing hash on the stack (key * 19, linear probing, 0xFFFF empty, 0xFFFE
// removed); (3) the edges chained into the output, each vertex with its extruded copy (+ vertex count); (4) with the
// caps switch on, the front and back caps as strips. The original keeps every value in its 33 KB frame and reloads it
// (a 16-byte vector store then a 4-byte load of it: the hottest instruction of the function), 30-odd stack stores per
// triangle: this keeps them in registers and writes each stack slot's last value once at the end. Every other store -
// the save area, the back chains, the hash table, the two byte arrays it allocates below its frame, the output, the
// record's words, the size-class counters - is made in guest memory in the original's order, so overlaps between them
// come out the same. With the one flush mode (the Switch) the mode calls are nothing; elsewhere they are made where the
// original makes them. Declined: a stack pointer not 16-aligned (the vector stack slots would sit elsewhere), a group
// that starts below 0 or runs past the index list, a vertex index of a used group at or past the vertex count (its
// byte would land in the frame), a negative first plane, an output (bound: 6 entries per hash slot or the 32758 limit)
// overlapping the stack, the groups, the indices, the planes or the positions, and any range that wraps or is not
// straight. Scratch not reproduced (hand.txt): r0, r3-r12, f0, f9-f13, v0, v8-v13, cr6, ctr (the original's last call,
// the security cookie check, leaves r3 = 0 or the cookie; its caller reloads r3).
namespace n_822447B0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace saintsrow;
  if (!On(kSrShadow)) [[unlikely]] return false;
  const uint32_t obj = ctx.r3.u32, sp0 = ctx.r1.u32;
  if ((sp0 & 15u) != 0 || sp0 < 0x10000u) [[unlikely]] return false;
  const uint32_t fr = sp0 - 33168u;  // r31 (and r1 after the frame)
  auto R = [base](uint32_t a) { return ::banjo::hot::Raw(base, a); };
  auto StH = [](uint8_t* p, uint32_t v) {
    const uint16_t be = __builtin_bswap16(uint16_t(v));
    std::memcpy(p, &be, 2);
  };
  if (!detail::Straight(obj, 0x10034u)) [[unlikely]] return false;
  const uint32_t mesh = LoadW(R(obj)), geo = LoadW(R(obj + 4u)), o32 = LoadW(R(obj + 32u));
  if (!detail::Straight(mesh, 12) || !detail::Straight(geo + 8u, 4) || !detail::Straight(o32 + 8u, 4)) [[unlikely]]
    return false;
  const uint32_t vhdr = LoadW(R(geo + 8u)), ihdr = LoadW(R(mesh + 8u));
  if (!detail::Straight(vhdr, 14) || !detail::Straight(ihdr, 10)) [[unlikely]] return false;
  const uint32_t tsize = LoadH(R(vhdr)), nv = LoadH(R(vhdr + 12u));
  const uint32_t ilist = LoadW(R(ihdr)), m = LoadH(R(ihdr + 8u));
  const uint32_t a1 = (nv + 15u) & ~15u, a2 = (m + 15u) & ~15u;
  const uint32_t sp1 = fr - a1, sp2 = sp1 - a2, f25 = sp1 + 80u, f18 = sp2 + 80u;
  const uint32_t stack_len = sp0 + 24u - sp2;
  if (!detail::Straight(sp2, stack_len) || f25 == 0 || f18 == 0) [[unlikely]] return false;
  uint32_t r20 = 8192, ctr = 0x8370DC80u;
  if (tsize < 512u) {
    r20 = 512, ctr -= 16u;
  } else if (tsize < 1024u) {
    r20 = 1024, ctr -= 12u;
  } else if (tsize < 2048u) {
    r20 = 2048, ctr -= 8u;
  } else if (tsize < 4096u) {
    r20 = 4096, ctr -= 4u;
  }
  if (!detail::Straight(ctr, 4) || !detail::Straight(0x827A84D0u, 4)) [[unlikely]] return false;
  const uint32_t mask = r20 - 1u;
  // The groups: the record's, or the one of the whole list the original builds in its frame.
  const uint32_t g44 = LoadW(R(obj + 44u));
  const uint32_t ngroups = g44 == 0 ? 1u : LoadH(R(obj + 40u));
  const uint32_t gptr = g44 == 0 ? fr + 136u : g44;
  if (g44 != 0 && ngroups != 0 && !detail::Straight(g44, 8u * ngroups)) [[unlikely]] return false;
  const uint32_t planes = LoadW(R(obj + 8u)), vb = LoadW(R(obj + 12u)), stride = LoadW(R(obj + 16u));
  uint64_t pos_end = 0, plane_end = 0;
  bool any_tri = false;
  for (uint32_t g = 0; g < ngroups; ++g) {
    int32_t start, cnt, pb;
    if (g44 == 0) {
      start = 0, cnt = int16_t(m), pb = 0;
    } else {
      const uint8_t* gp = R(g44 + 8u * g);
      start = int16_t(LoadH(gp)), cnt = int16_t(LoadH(gp + 2)), pb = int16_t(LoadH(gp + 6));
    }
    if (start < 0) [[unlikely]] return false;
    if (uint64_t(f18) + uint64_t(start) + 4u > uint64_t(sp0)) [[unlikely]] return false;  // pass 4's flag reads
    const uint64_t span = uint64_t(start) + uint64_t(cnt > 2 ? cnt : 2);
    pos_end = span > pos_end ? span : pos_end;
    if (cnt > 2) {
      if (uint64_t(start) + uint64_t(cnt) > m) [[unlikely]] return false;
      any_tri = true;
      if (planes != 0) {
        if (pb < 0) [[unlikely]] return false;
        const uint64_t pe = uint64_t(pb) + uint64_t(cnt - 2);
        plane_end = pe > plane_end ? pe : plane_end;
      }
    }
  }
  if (pos_end != 0 && !detail::Straight(ilist, uint32_t(2u * pos_end))) [[unlikely]] return false;
  const uint8_t* ip = R(ilist);
  uint32_t maxidx = 0;
  if (any_tri) {
    for (uint32_t g = 0; g < ngroups; ++g) {
      int32_t start, cnt;
      if (g44 == 0) {
        start = 0, cnt = int16_t(m);
      } else {
        const uint8_t* gp = R(g44 + 8u * g);
        start = int16_t(LoadH(gp)), cnt = int16_t(LoadH(gp + 2));
      }
      if (cnt <= 2) continue;
      for (int32_t k = start; k < start + cnt; ++k) {
        const uint32_t v = LoadH(ip + 2 * k);
        maxidx = v > maxidx ? v : maxidx;
      }
    }
    if (maxidx >= nv || stride > 0x1000u) [[unlikely]] return false;
    if (!detail::Straight(vb, stride * maxidx + 12u)) [[unlikely]] return false;
    if (planes != 0 && plane_end != 0 && (plane_end > 0x10000u || !detail::Straight(planes, uint32_t(12u * plane_end))))
      [[unlikely]] return false;
  }
  const uint32_t maxout = (6u * r20 > 32758u ? 6u * r20 : 32758u) + 8u;
  const uint32_t out_lo = obj + 46u, out_len = 2u + 2u * maxout;
  if (!detail::Straight(out_lo, out_len)) [[unlikely]] return false;
  if (Overlap(out_lo, out_len, sp2, stack_len) || (g44 != 0 && ngroups != 0 && Overlap(out_lo, out_len, g44, 8u * ngroups)) ||
      (pos_end != 0 && Overlap(out_lo, out_len, ilist, uint32_t(2u * pos_end))) || Overlap(out_lo, out_len, ctr, 4))
    [[unlikely]] return false;
  if (any_tri) {
    const uint32_t vlen = stride * maxidx + 12u;
    if (Overlap(out_lo, out_len, vb, vlen) || Overlap(sp2, stack_len, vb, vlen) ||
        (planes != 0 && plane_end != 0 &&
         (Overlap(out_lo, out_len, planes, uint32_t(12u * plane_end)) || Overlap(sp2, stack_len, planes, uint32_t(12u * plane_end)))))
      [[unlikely]] return false;
  }
  if ((g44 != 0 && ngroups != 0 && Overlap(sp2, stack_len, g44, 8u * ngroups)) ||
      (pos_end != 0 && Overlap(sp2, stack_len, ilist, uint32_t(2u * pos_end))))
    [[unlikely]] return false;

  s.Hand(kSrShadow, m);
  if (!s.Note(sp2, stack_len) || !s.Note(obj + 40u, 8) || !s.Note(out_lo, out_len) || !s.Note(ctr, 4)) [[unlikely]]
    return true;

  // The prologue's stores, in its order.
  uint8_t* top = R(sp0);
  SaveGprLr(ctx, top, 14);
  StoreW(R(fr), sp0);
  StoreW(R(fr + 33188u), obj);
  StoreW(R(fr + 228u), 0);
  StoreD(R(fr + 33008u), LoadW(R(0x827A84D0u)));
  if (((LoadH(R(mesh)) & 0xC00u) & LoadW(R(o32 + 8u))) == 0) {
    StoreW(R(obj + 0x10030u), 0);
    ::banjo::hot::Card(base, obj + 0x10030u, 4);
  }
  StH(R(fr + 136u), 0), StH(R(fr + 138u), 0), StH(R(fr + 140u), 0), StH(R(fr + 142u), 0);
  StH(R(fr + 160u), 1);
  StoreW(R(fr + 164u), fr + 136u);
  if (g44 == 0) {
    std::memcpy(R(obj + 40u), R(fr + 160u), 8);
    ::banjo::hot::Card(base, obj + 40u, 8);
    StH(R(fr + 138u), LoadH(R(LoadW(R(mesh + 8u)) + 8u)));
  }
  StoreW(R(fr + 88u), r20);
  StoreW(R(ctr), LoadW(R(ctr)) + 1u);
  ::banjo::hot::Card(base, ctr, 4);
  uint8_t* const T = R(fr + 240u);
  std::memset(T, 0xFF, 4u * r20);
  StoreW(R(fr + 232u), nv);
  StoreW(R(fr + 224u), ilist);
  StoreW(R(sp1), LoadW(R(fr)));
  StoreW(R(sp2), LoadW(R(sp1)));
  StoreW(R(fr + 132u), f18);
  uint8_t* const F25 = R(f25);
  uint8_t* const F18 = R(f18);
  std::memset(F25, 0, nv);
  F18[0] = 0, F18[1] = 0;
  StoreW(R(fr + 168u), 0);

  // Pass 1: the facing of each strip triangle. The stack slots' last values, written after the passes.
  const uint32_t n1 = LoadH(R(obj + 40u));
  const uint32_t g1 = LoadW(R(obj + 44u));
  const double d0 = ::rex::ppc::SingleToDoubleAnyMode(REX_RO_U32(0x820875EC, 0x00000000));
  const uint32_t f0b = Bits(d0);
  bool w_grp = false, w_tri = false, w_face = false, w_np = false, w_pl = false;
  uint32_t s80 = 0, s148 = 0, s172 = 0, s152 = 0, s144 = 0, s176 = 0, s84 = 0, s92 = 0, s96 = 0, s100 = 0, s128 = 0;
  uint32_t s112[4] = {0, 0, 0, 0}, s160 = 0, s192 = 0, s208 = 0;
  for (uint32_t g = 0; g < n1; ++g) {
    const uint8_t* gp = R(g1 + 8u * g);
    const int32_t start = int16_t(LoadH(gp)), cnt = int16_t(LoadH(gp + 2));
    int32_t r28 = int16_t(LoadH(gp + 6));
    uint32_t par = 1;
    int32_t r6 = start + 2;
    const int32_t end = start + cnt;
    uint32_t r7 = LoadH(ip + 2 * start), r8 = LoadH(ip + 2 * start + 2);
    w_grp = true, s80 = 1, s148 = uint32_t(r28), s172 = uint32_t(r6), s152 = r7, s144 = r8;
    for (; r6 < end; ++r6) {
      const uint32_t r3 = LoadH(ip + 2 * r6);
      if (r6 + 4 < end) __builtin_prefetch(R(vb + stride * LoadH(ip + 2 * (r6 + 4))));
      w_tri = true, s176 = r3;
      if (r7 == r8 || r8 == r3 || r7 == r3) {
        F18[r6] = 0;
      } else {
        ctx.fpscr.disableFlushMode();
        const uint32_t pc = vb + stride * r3;
        const uint8_t* vc = R(pc);
        const double dx = REX_FSUBS(double(std::bit_cast<float>(LoadW(R(obj + 20u)))), double(std::bit_cast<float>(LoadW(vc))));
        const double dy = REX_FSUBS(double(std::bit_cast<float>(LoadW(R(obj + 24u)))), double(std::bit_cast<float>(LoadW(vc + 4))));
        const double dz = REX_FSUBS(double(std::bit_cast<float>(LoadW(R(obj + 28u)))), double(std::bit_cast<float>(LoadW(vc + 8))));
        const uint32_t bx = Bits(dx), by = Bits(dy), bz = Bits(dz);
        const simde__m128 v11 = simde_mm_castsi128_ps(simde_mm_set_epi32(int(bx), int(by), int(bz), int(f0b)));
        s112[0] = bx, s112[1] = by, s112[2] = bz, s112[3] = f0b, s128 = f0b;
        uint32_t cls;
        PPCCRRegister cr6{};
        if (planes == 0) {
          const uint32_t pa = vb + stride * r7, pbv = vb + stride * r8;
          s92 = pc, s96 = pa, s100 = pbv;
          const uint8_t* va = R(pa);
          const uint8_t* vbp = R(pbv);
          const simde__m128 A = simde_mm_castsi128_ps(simde_mm_set_epi32(int(LoadW(va)), int(LoadW(va + 4)), int(LoadW(va + 8)), 0));
          const simde__m128 B = simde_mm_castsi128_ps(simde_mm_set_epi32(int(LoadW(vbp)), int(LoadW(vbp + 4)), int(LoadW(vbp + 8)), 0));
          const simde__m128 C = simde_mm_castsi128_ps(simde_mm_set_epi32(int(LoadW(vc)), int(LoadW(vc + 4)), int(LoadW(vc + 8)), 0));
          ctx.fpscr.enableFlushModeUnconditional();
          const simde__m128 e1 = simde_mm_sub_ps(B, A);
          const simde__m128 e2 = simde_mm_sub_ps(C, B);
          const simde__m128 q12 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(e1), 0x9C));
          const simde__m128 q10 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(e2), 0x78));
          const simde__m128 q9 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(e2), 0x9C));
          const simde__m128 q13 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(e1), 0x78));
          simde__m128 n = simde_mm_mul_ps(q12, q10);
          n = REX_VNMSUBFP(q13, q9, n);
          const simde__m128 dot = simde_mm_dp_ps(v11, n, 0xEF);
          const uint32_t db = uint32_t(simde_mm_cvtsi128_si32(simde_mm_castps_si128(dot)));
          w_np = true, s192 = db, s160 = ::rex::ppc::QuietSingleBits(db);
          REX_COMPARE_SINGLES(cr6, ::rex::ppc::SingleToDoublePure(db), d0);
          if (par & 0xFFu) {
            cls = cr6.lt ? 2u : 1u;
          } else {
            cls = cr6.lt ? 1u : 2u;
          }
        } else {
          const uint8_t* pp = R(planes + 12u * uint32_t(r28));
          __builtin_prefetch(pp + 12);
          const uint32_t pz = Bits(double(std::bit_cast<float>(LoadW(pp + 8))));
          const uint32_t py = Bits(double(std::bit_cast<float>(LoadW(pp + 4))));
          const uint32_t px = Bits(double(std::bit_cast<float>(LoadW(pp))));
          s100 = pz, s92 = py, s128 = px, s96 = f0b;
          const simde__m128 P = simde_mm_castsi128_ps(simde_mm_set_epi32(int(px), int(py), int(pz), int(f0b)));
          ctx.fpscr.enableFlushMode();
          const simde__m128 dot = simde_mm_dp_ps(v11, P, 0xFF);
          const uint32_t db = uint32_t(simde_mm_cvtsi128_si32(simde_mm_castps_si128(dot)));
          w_pl = true, s208 = db;
          REX_COMPARE_SINGLES(cr6, ::rex::ppc::SingleToDoublePure(db), d0);
          cls = cr6.lt ? 2u : 1u;
        }
        w_face = true, s84 = cls;
        ++r28;
        s148 = uint32_t(r28);
        F18[r6] = uint8_t(cls);
        F25[r7] |= uint8_t(cls);
        F25[r8] |= uint8_t(cls);
        F25[r3] |= uint8_t(cls);
      }
      par = (par & 0xFFu) == 0 ? 1u : 0u;
      r7 = r8, r8 = r3;
      s80 = par, s172 = uint32_t(r6 + 1), s152 = r7, s144 = r8;
    }
  }

  // Pass 2: the silhouette edges (both of whose triangles... one facing each way) into the hash.
  auto K0 = [T](uint32_t i) { return uint32_t(LoadH(T + 4u * i)); };
  auto K1 = [T](uint32_t i) { return uint32_t(LoadH(T + 4u * i + 2u)); };
  auto edge = [&](uint32_t a, uint32_t b) {
    const uint32_t h = (a * 19u) & mask;
    uint32_t i = h;
    for (;;) {  // the search for (a, b)
      const int32_t k0 = int16_t(K0(i));
      if (k0 == -1) break;
      if (k0 == int32_t(a) && int32_t(int16_t(K1(i))) == int32_t(b)) {
        StH(T + 4u * i, 0xFFFEu);
        return;
      }
      i = (i + 1u) & mask;
      if (i == h) break;
    }
    const uint32_t h2 = (b * 19u) & mask;  // not there: (b, a) into the first empty or removed slot
    i = h2;
    for (;;) {
      const uint32_t k = K0(i);
      if (k == 0xFFFFu || k == 0xFFFEu) {
        StH(T + 4u * i, b);
        StH(T + 4u * i + 2u, a);
        return;
      }
      i = (i + 1u) & mask;
      if (i == h2) return;
    }
  };
  const uint32_t n2 = LoadH(R(obj + 40u));
  const uint32_t g2 = LoadW(R(obj + 44u));
  for (uint32_t g = 0; g < n2; ++g) {
    const uint8_t* gp = R(g2 + 8u * g);
    const int32_t start = int16_t(LoadH(gp)), cnt = int16_t(LoadH(gp + 2));
    const int32_t end = cnt + start;
    uint32_t r3 = LoadH(ip + 2 * start), r30 = LoadH(ip + 2 * start + 2);
    uint32_t odd = 0;
    for (int32_t r28 = start + 2; r28 < end; ++r28) {
      const uint32_t r29 = LoadH(ip + 2 * r28);
      if (F18[r28] == 1u) {
        const uint32_t r6 = F25[r30], r5 = F25[r3], r4 = F25[r29];
        if ((r5 | r6 | r4) == 3u) {
          if (odd) {
            if ((r5 & r6) == 3u) edge(r3, r30);
            if ((r6 & r4) == 3u) edge(r30, r29);
            if ((r5 & r4) == 3u) edge(r29, r3);
          } else {
            if ((r5 & r6) == 3u) edge(r30, r3);
            if ((r6 & r4) == 3u) edge(r29, r30);
            if ((r5 & r4) == 3u) edge(r3, r29);
          }
        }
      }
      odd = ~odd & 0xFFu;
      r3 = r30, r30 = r29;
    }
  }

  // Pass 3: the edges chained into the output, each vertex with its extruded copy.
  uint8_t* const O = R(obj + 48u);  // index k at O + 2k (the original reads k = -1 too)
  auto OutH = [O](int32_t k) { return uint32_t(LoadH(O + 2 * k)); };
  auto StO = [O, StH](int32_t k, uint32_t v) { StH(O + 2 * k, v); };
  int32_t r10 = 0, hi = 0;
  auto find = [&](int32_t key) -> int32_t {  // the edge leaving key: removed, its other end returned
    const uint32_t h = (uint32_t(key) * 19u) & mask;
    uint32_t i = h;
    if (K0(i) == 0xFFFFu) return -1;
    for (;;) {
      if (int32_t(int16_t(K0(i))) == key) {
        const uint32_t k1 = K1(i);
        StH(T + 4u * i, 0xFFFEu);
        return int16_t(k1);
      }
      i = (i + 1u) & mask;
      if (i == h || K0(i) == 0xFFFFu) return -1;
    }
  };
  for (uint32_t i = 0; i < r20; ++i) {
    const uint32_t r7 = K0(i);
    const int32_t r8 = int16_t(r7);
    if (r8 < 0) continue;
    if (r10 != 0) {
      const uint32_t r9 = OutH(r10 - 1);
      StO(r10 + 1, r7);
      StO(r10, r9);
      r10 += 2;
    }
    const uint32_t r11 = K1(i);
    StH(T + 4u * i, 0xFFFEu);
    const int32_t v1 = int16_t(r11);
    StO(r10 + 2, r11);
    StO(r10, r7);
    StO(r10 + 1, uint32_t(r8) + nv);
    StO(r10 + 3, uint32_t(v1) + nv);
    r10 += 4;
    for (int32_t nx = find(v1); nx >= 0; nx = find(nx)) {
      StO(r10, uint32_t(nx));
      StO(r10 + 1, uint32_t(nx) + nv);
      r10 += 2;
    }
  }
  hi = r10;

  // Pass 4: the caps.
  const int32_t r17 = r10;
  bool ovf = false;
  if (*R(obj + 36u) != 0) {
    const uint32_t n4 = LoadH(R(obj + 40u));
    for (uint32_t g = 0; g < n4;) {
      const uint32_t ga = LoadW(R(obj + 44u)) + 8u * g;
      if (r10 >= 32758) {
        ovf = true;
        break;
      }
      const int32_t start = int16_t(LoadH(R(ga)));
      int32_t r9;
      uint32_t r21;
      if (F18[start + 2] != 0) {
        r9 = start + 2;
        if (r10 & 1) {
          StO(r10, OutH(r10 - 1));
          ++r10;
          hi = r10 > hi ? r10 : hi;
        }
        r21 = 0;
      } else {
        if (!(r10 & 1)) {
          StO(r10, OutH(r10 - 1));
          ++r10;
          hi = r10 > hi ? r10 : hi;
        }
        r21 = 1;
        r9 = start + 3;
      }
      uint32_t r28 = F18[r9];
      uint32_t A = LoadH(ip + 2 * start), B = LoadH(ip + 2 * start + 2);
      if (r28 != 1u) A += nv, B += nv;
      if (r10 >= 32758) {
        ovf = true;
        break;
      }
      if (r10 == 0) break;
      {
        StO(r10 + 3, B);
        const uint32_t prev = OutH(r10 - 1);
        StO(r10 + 1, A);
        StO(r10 + 2, A);
        StO(r10, prev);
        r10 += 4;
        hi = r10 > hi ? r10 : hi;
      }
      int32_t r29 = r9 - 1;
      for (int32_t r24 = r9; r24 < int32_t(int16_t(LoadH(R(ga + 2)))) + int32_t(int16_t(LoadH(R(ga)))); ++r24) {
        const uint32_t fl = F18[r24];
        if (fl != 0) {
          const uint32_t r30 = fl == 1u ? LoadH(ip + 2 * r24) : LoadH(ip + 2 * r24) + nv;
          bool done = false;
          if (r28 == fl) {
            if (r29 == r24 - 1) {
              if (r10 >= 32758) {
                ovf = true;
                break;
              }
              StO(r10, r30);
              r10 += 1;
              done = true;
            } else if (r29 == r24 - 2) {
              if (r10 >= 32758) {
                ovf = true;
                break;
              }
              const uint32_t q = OutH(r10 - 2);
              StO(r10 + 1, r30);
              StO(r10, q);
              r10 += 2;
              done = true;
            }
          }
          if (!done) {
            uint32_t a = LoadH(ip + 2 * (r24 - 2)), b = LoadH(ip + 2 * (r24 - 1));
            if (fl != 1u) a += nv, b += nv;
            if (r10 >= 32758) {
              ovf = true;
              break;
            }
            const uint32_t q = OutH(r10 - 1);
            if ((r21 & 0xFFu) + uint32_t(r10 & 1) == 1u) {
              StO(r10 + 3, a), StO(r10 + 2, a), StO(r10, q), StO(r10 + 1, a), StO(r10 + 5, r30), StO(r10 + 4, b);
              r10 += 6;
            } else {
              StO(r10 + 2, a), StO(r10, q), StO(r10 + 1, a), StO(r10 + 4, r30), StO(r10 + 3, b);
              r10 += 5;
            }
          }
          hi = r10 > hi ? r10 : hi;
          r28 = F18[r24];
          r29 = r24;
        }
        r21 = ((r21 & 0xFFu) - 1u) & 1u;
      }
      if (ovf) break;
      ++g;
      if (g >= LoadH(R(obj + 40u))) break;
    }
  }
  if (ovf) {
    r10 = 0;
  } else if (*R(obj + 36u) == 0) {
    r10 = r17;
  }
  StoreW(R(obj + 0x10030u), uint32_t(r10));
  if (hi > 0) ::banjo::hot::Card(base, obj + 48u, 2u * uint32_t(hi));
  ::banjo::hot::Card(base, obj + 0x10030u, 4);

  // The stack slots' last values.
  if (n1 != 0) StoreW(R(fr + 168u), n1);
  if (w_grp) {
    *R(fr + 80u) = uint8_t(s80);
    StoreW(R(fr + 148u), s148), StoreW(R(fr + 172u), s172), StoreW(R(fr + 152u), s152), StoreW(R(fr + 144u), s144);
  }
  if (w_tri) StoreW(R(fr + 176u), s176);
  if (w_face) {
    StoreW(R(fr + 84u), s84);
    StoreW(R(fr + 92u), s92), StoreW(R(fr + 96u), s96), StoreW(R(fr + 100u), s100), StoreW(R(fr + 128u), s128);
    for (uint32_t k = 0; k < 4; ++k) StoreW(R(fr + 112u + 4u * k), s112[k]);
  }
  if (w_np) {
    StoreW(R(fr + 160u), s160);
    for (uint32_t k = 0; k < 4; ++k) StoreW(R(fr + 192u + 4u * k), s192);
  }
  if (w_pl) {
    for (uint32_t k = 0; k < 4; ++k) StoreW(R(fr + 208u + 4u * k), s208);
  }
  return true;
}

}  // namespace n_822447B0
