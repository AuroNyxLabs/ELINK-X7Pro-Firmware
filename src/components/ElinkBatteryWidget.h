#pragma once

// Unified ELINK Geometric Sans Battery Capsule Widget.
//
// Drawn with direct 1-bit framebuffer fillRect primitives (NOT drawText), which guarantees:
//   1. 100% crisp white-on-black contrast even during Day Mode Reader `ink4` rendering
//      (where `GfxRenderer::drawText(..., /*black=*/false)` does not erase black fills on the 1-bit plane).
//   2. Modern, clean, bold geometric rounded-sans numerals (Apple/Nothing pill aesthetic)
//      consistent across Home, Reader footer, Bookshelf, Settings, and every sub-screen.
//   3. Zero background timers or wakeups — passive draw only when a page already renders.

#include <GfxRenderer.h>

#include <algorithm>
#include <cstdio>

namespace elink_ui {

namespace detail {

// Crisp 7x12 geometric rounded-sans bitmap glyphs (MSB = leftmost pixel of 7-bit row).
// Digit '1' uses a compact 5-pixel advance for optical balance (e.g. "100" looks centered and crisp).
inline constexpr uint8_t kGlyph7x12[10][12] = {
    // 0
    {0x3C, 0x7E, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x7E, 0x3C},
    // 1 (5px effective width, bits 6..2)
    {0x18, 0x38, 0x78, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x7E},
    // 2
    {0x3C, 0x7E, 0x66, 0x06, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x60, 0x7E, 0x7E},
    // 3
    {0x3C, 0x7E, 0x66, 0x06, 0x06, 0x1C, 0x1C, 0x06, 0x06, 0x66, 0x7E, 0x3C},
    // 4
    {0x0C, 0x1C, 0x1C, 0x3C, 0x6C, 0x6C, 0x6C, 0x7E, 0x7E, 0x0C, 0x0C, 0x0C},
    // 5
    {0x7E, 0x7E, 0x60, 0x60, 0x7C, 0x7E, 0x06, 0x06, 0x06, 0x66, 0x7E, 0x3C},
    // 6
    {0x3C, 0x7E, 0x60, 0x60, 0x7C, 0x7E, 0x66, 0x66, 0x66, 0x66, 0x7E, 0x3C},
    // 7
    {0x7E, 0x7E, 0x06, 0x06, 0x0C, 0x0C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18},
    // 8
    {0x3C, 0x7E, 0x66, 0x66, 0x3C, 0x3C, 0x66, 0x66, 0x66, 0x66, 0x7E, 0x3C},
    // 9
    {0x3C, 0x7E, 0x66, 0x66, 0x66, 0x7E, 0x3E, 0x06, 0x06, 0x66, 0x7E, 0x3C},
};

// Crisp 9x15 geometric rounded-sans bitmap glyphs for the Home / large status bar capsule (bits 8..0).
inline constexpr uint16_t kGlyph9x15[10][15] = {
    // 0
    {0x07C, 0x0FE, 0x1C7, 0x183, 0x183, 0x183, 0x183, 0x183, 0x183, 0x183, 0x183, 0x183, 0x1C7, 0x0FE, 0x07C},
    // 1
    {0x038, 0x078, 0x0F8, 0x1B8, 0x038, 0x038, 0x038, 0x038, 0x038, 0x038, 0x038, 0x038, 0x038, 0x1FF, 0x1FF},
    // 2
    {0x07C, 0x0FE, 0x1C7, 0x183, 0x003, 0x006, 0x00C, 0x018, 0x030, 0x060, 0x0C0, 0x180, 0x180, 0x1FF, 0x1FF},
    // 3
    {0x07C, 0x0FE, 0x1C7, 0x003, 0x003, 0x006, 0x03C, 0x03E, 0x003, 0x003, 0x003, 0x183, 0x1C7, 0x0FE, 0x07C},
    // 4
    {0x00E, 0x01E, 0x03E, 0x06E, 0x06E, 0x0CE, 0x18E, 0x18E, 0x1FF, 0x1FF, 0x00E, 0x00E, 0x00E, 0x00E, 0x00E},
    // 5
    {0x1FE, 0x1FE, 0x180, 0x180, 0x180, 0x1FC, 0x1FE, 0x007, 0x003, 0x003, 0x003, 0x183, 0x1C7, 0x0FE, 0x07C},
    // 6
    {0x07C, 0x0FE, 0x1C7, 0x180, 0x180, 0x1FC, 0x1FE, 0x1C7, 0x183, 0x183, 0x183, 0x183, 0x1C7, 0x0FE, 0x07C},
    // 7
    {0x1FF, 0x1FF, 0x003, 0x006, 0x006, 0x00C, 0x00C, 0x018, 0x018, 0x030, 0x030, 0x030, 0x030, 0x030, 0x030},
    // 8
    {0x07C, 0x0FE, 0x1C7, 0x183, 0x183, 0x1C7, 0x0FE, 0x0FE, 0x1C7, 0x183, 0x183, 0x183, 0x1C7, 0x0FE, 0x07C},
    // 9
    {0x07C, 0x0FE, 0x1C7, 0x183, 0x183, 0x183, 0x1C7, 0x0FF, 0x07F, 0x003, 0x003, 0x183, 0x1C7, 0x0FE, 0x07C},
};

inline void drawDigitsCompact(const GfxRenderer& r, int cx, int cy, const char* num, bool black) {
  int totalW = 0;
  int len = 0;
  for (const char* p = num; *p; ++p) {
    if (*p < '0' || *p > '9') continue;
    if (len > 0) totalW += 2;
    totalW += (*p == '1') ? 6 : 7;
    ++len;
  }
  int x = cx - totalW / 2;
  const int y = cy - 6;
  for (const char* p = num; *p; ++p) {
    if (*p < '0' || *p > '9') continue;
    const int d = *p - '0';
    const int w = (d == 1) ? 6 : 7;
    const int bitShift = (d == 1) ? 1 : 0;
    for (int row = 0; row < 12; ++row) {
      const uint8_t bits = kGlyph7x12[d][row];
      int col = 0;
      while (col < w) {
        const int bitIdx = 6 - (col + bitShift);
        if (bitIdx >= 0 && (bits & (1u << bitIdx))) {
          int run = 1;
          while (col + run < w && (6 - (col + run + bitShift)) >= 0 &&
                 (bits & (1u << (6 - (col + run + bitShift))))) {
            ++run;
          }
          r.fillRect(x + col, y + row, run, 1, black);
          col += run;
        } else {
          ++col;
        }
      }
    }
    x += w + 2;
  }
}

inline void drawDigitsLarge(const GfxRenderer& r, int cx, int cy, const char* num, bool black) {
  int totalW = 0;
  int len = 0;
  for (const char* p = num; *p; ++p) {
    if (*p < '0' || *p > '9') continue;
    if (len > 0) totalW += 3;
    totalW += (*p == '1') ? 7 : 9;
    ++len;
  }
  int x = cx - totalW / 2;
  const int y = cy - 7;
  for (const char* p = num; *p; ++p) {
    if (*p < '0' || *p > '9') continue;
    const int d = *p - '0';
    const int w = (d == 1) ? 7 : 9;
    const int bitShift = (d == 1) ? 1 : 0;
    for (int row = 0; row < 15; ++row) {
      const uint16_t bits = kGlyph9x15[d][row];
      int col = 0;
      while (col < w) {
        const int bitIdx = 8 - (col + bitShift);
        if (bitIdx >= 0 && (bits & (1u << bitIdx))) {
          int run = 1;
          while (col + run < w && (8 - (col + run + bitShift)) >= 0 &&
                 (bits & (1u << (8 - (col + run + bitShift))))) {
            ++run;
          }
          r.fillRect(x + col, y + row, run, 1, black);
          col += run;
        } else {
          ++col;
        }
      }
    }
    x += w + 3;
  }
}

inline void drawChargingBolt(const GfxRenderer& r, int lx, int ly, bool large) {
  if (large) {
    r.fillRect(lx + 5, ly + 0, 3, 2, true);
    r.fillRect(lx + 4, ly + 2, 3, 2, true);
    r.fillRect(lx + 3, ly + 4, 3, 2, true);
    r.fillRect(lx + 2, ly + 6, 7, 2, true);
    r.fillRect(lx + 5, ly + 8, 3, 2, true);
    r.fillRect(lx + 4, ly + 10, 3, 2, true);
    r.fillRect(lx + 3, ly + 12, 3, 2, true);
    r.fillRect(lx + 2, ly + 14, 2, 2, true);
  } else {
    r.fillRect(lx + 4, ly + 0, 2, 2, true);
    r.fillRect(lx + 3, ly + 2, 2, 2, true);
    r.fillRect(lx + 2, ly + 4, 2, 2, true);
    r.fillRect(lx + 1, ly + 6, 6, 2, true);
    r.fillRect(lx + 4, ly + 8, 2, 2, true);
    r.fillRect(lx + 3, ly + 10, 2, 2, true);
    r.fillRect(lx + 2, ly + 12, 2, 1, true);
  }
}

}  // namespace detail

// Compact battery pill (Reader footer, Settings, Bookshelf, sub-pages). Left-aligned at x.
inline int drawBatteryCapsuleCompactLeft(const GfxRenderer& r, int x, int by, int pct, bool charging) {
  pct = std::clamp(pct, 0, 100);
  constexpr int bw = 46;
  constexpr int bh = 22;
  constexpr int nubW = 3;
  constexpr int nubH = 10;
  const bool solid = (pct > 20 || charging);

  if (solid) {
    r.fillRoundedRect(x, by, bw, bh, 5, Color::Black);
  } else {
    r.fillRoundedRect(x, by, bw, bh, 5, Color::White);
    r.drawRoundedRect(x, by, bw, bh, 2, 5, true);
  }
  r.fillRoundedRect(x + bw + 2, by + (bh - nubH) / 2, nubW, nubH, 1, Color::Black);

  char num[8];
  snprintf(num, sizeof(num), "%d", pct);
  detail::drawDigitsCompact(r, x + bw / 2, by + bh / 2, num, !solid);

  int usedW = bw + nubW + 3;
  if (charging) {
    detail::drawChargingBolt(r, x + bw + nubW + 6, by + (bh - 13) / 2, false);
    usedW += 13;
  }
  return usedW;
}

// Compact battery pill right-aligned at rightX (Settings / Bookshelf headers).
inline int drawBatteryCapsuleCompactRight(const GfxRenderer& r, int rightX, int by, int pct, bool charging) {
  pct = std::clamp(pct, 0, 100);
  constexpr int bw = 46;
  constexpr int bh = 22;
  constexpr int nubW = 3;
  constexpr int nubH = 10;
  const int bx = rightX - bw - nubW - 2;
  const bool solid = (pct > 20 || charging);

  if (solid) {
    r.fillRoundedRect(bx, by, bw, bh, 5, Color::Black);
  } else {
    r.fillRoundedRect(bx, by, bw, bh, 5, Color::White);
    r.drawRoundedRect(bx, by, bw, bh, 2, 5, true);
  }
  r.fillRoundedRect(bx + bw + 2, by + (bh - nubH) / 2, nubW, nubH, 1, Color::Black);

  char num[8];
  snprintf(num, sizeof(num), "%d", pct);
  detail::drawDigitsCompact(r, bx + bw / 2, by + bh / 2, num, !solid);

  int usedW = bw + nubW + 3;
  if (charging) {
    detail::drawChargingBolt(r, bx - 12, by + (bh - 13) / 2, false);
    usedW += 14;
  }
  return usedW;
}

// Home status bar battery pill (larger, right-aligned at rightX).
inline int drawBatteryCapsuleHome(const GfxRenderer& r, int rightX, int y, int pct, bool charging) {
  pct = std::clamp(pct, 0, 100);
  constexpr int bw = 58;
  constexpr int bh = 28;
  constexpr int nubW = 4;
  constexpr int nubH = 12;
  const int bx = rightX - bw - nubW - 2;
  const bool solid = (pct > 20 || charging);

  if (solid) {
    r.fillRoundedRect(bx, y, bw, bh, 7, Color::Black);
  } else {
    r.fillRoundedRect(bx, y, bw, bh, 7, Color::White);
    r.drawRoundedRect(bx, y, bw, bh, 2, 7, true);
  }
  r.fillRoundedRect(bx + bw + 2, y + (bh - nubH) / 2, nubW, nubH, 2, Color::Black);

  char num[8];
  snprintf(num, sizeof(num), "%d", pct);
  detail::drawDigitsLarge(r, bx + bw / 2, y + bh / 2, num, !solid);

  int usedW = bw + nubW + 3;
  if (charging) {
    detail::drawChargingBolt(r, bx - 14, y + (bh - 16) / 2, true);
    usedW += 16;
  }
  return usedW;
}

}  // namespace elink_ui
