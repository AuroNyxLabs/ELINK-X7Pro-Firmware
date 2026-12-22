#pragma once

// ELINK v1993 — Pure View Layer:
//   - Passive Percentage-Inside-Battery Capsule (Zero Periodic Refresh!)
//   - Staggered Asymmetric Black/White Yin-Yang Metro Home + Real EPUB Book Cover Hero
//   - 23pt / 15pt Zero-Truncation Paginated 不背单词 FSRS-5 Card + Tap-Word Pronunciation
//   - Indexed Wordbook Browser & Checkable Todos with Strikethrough.

#include <GfxRenderer.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "activities/boboread/BoBoTitleFont.h"
#include "activities/home/ElinkDeck.h"
#include "activities/home/ElinkHomeLayout.h"
#include "components/PlannerUi.h"
#include "fontIds.h"

namespace elink_metro {

// ======================== Crisp E-Ink Typography & Primitives ========================
inline int drawWrapped(GfxRenderer& r, int fontId, int x, int y, int maxW, int maxLines, const char* text, bool black,
                       EpdFontFamily::Style style = EpdFontFamily::REGULAR, int extraGap = 8) {
  if (!text || !text[0] || maxLines <= 0) return y;
  const int lh = r.getLineHeight(fontId) + extraGap;
  std::string rem = text;
  int lines = 0;
  while (!rem.empty() && lines < maxLines) {
    size_t best = 0;
    size_t lastSpace = 0;
    size_t i = 0;
    while (i < rem.size()) {
      size_t step = 1;
      const unsigned char c = static_cast<unsigned char>(rem[i]);
      if ((c & 0xE0) == 0xC0) step = 2;
      else if ((c & 0xF0) == 0xE0) step = 3;
      else if ((c & 0xF8) == 0xF0) step = 4;
      if (i + step > rem.size()) step = rem.size() - i;
      std::string slice = rem.substr(0, i + step);
      if (r.getTextWidth(fontId, slice.c_str(), style) > maxW && best > 0) {
        if (lastSpace > best / 2 && c < 0x80) best = lastSpace;
        break;
      }
      best = i + step;
      if (c == ' ') lastSpace = best;
      i += step;
    }
    if (best == 0) best = rem.size();
    std::string line = rem.substr(0, best);
    if (lines + 1 == maxLines && best < rem.size()) {
      line = r.truncatedText(fontId, rem.c_str(), maxW, style);
      r.drawText(fontId, x, y + lines * lh, line.c_str(), black, style);
      return y + (lines + 1) * lh;
    }
    r.drawText(fontId, x, y + lines * lh, line.c_str(), black, style);
    rem.erase(0, best);
    while (!rem.empty() && rem[0] == ' ') rem.erase(0, 1);
    ++lines;
  }
  return y + lines * lh;
}

inline void wrapAllLines(GfxRenderer& r, int fontId, int maxW, const std::string& text, std::vector<std::string>& out,
                         EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  if (text.empty() || maxW <= 20) return;
  size_t paraStart = 0;
  while (paraStart <= text.size()) {
    size_t nl = text.find('\n', paraStart);
    std::string rem = (nl == std::string::npos) ? text.substr(paraStart) : text.substr(paraStart, nl - paraStart);
    trim(rem);
    while (!rem.empty()) {
      size_t best = 0;
      size_t lastSpace = 0;
      size_t i = 0;
      while (i < rem.size()) {
        size_t step = 1;
        const unsigned char c = static_cast<unsigned char>(rem[i]);
        if ((c & 0xE0) == 0xC0) step = 2;
        else if ((c & 0xF0) == 0xE0) step = 3;
        else if ((c & 0xF8) == 0xF0) step = 4;
        if (i + step > rem.size()) step = rem.size() - i;
        std::string slice = rem.substr(0, i + step);
        if (r.getTextWidth(fontId, slice.c_str(), style) > maxW && best > 0) {
          if (lastSpace > best / 2 && c < 0x80) best = lastSpace;
          break;
        }
        best = i + step;
        if (c == ' ') lastSpace = best;
        i += step;
      }
      if (best == 0) best = rem.size();
      std::string ln = rem.substr(0, best);
      while (!ln.empty() && ln.back() == ' ') ln.pop_back();
      out.push_back(std::move(ln));
      rem.erase(0, best);
      while (!rem.empty() && rem[0] == ' ') rem.erase(0, 1);
    }
    if (nl == std::string::npos) break;
    paraStart = nl + 1;
  }
}

inline void drawTileFrame(GfxRenderer& r, int x, int y, int w, int h, bool black) {
  if (black) {
    r.fillRect(x, y, w, h, true);
  } else {
    r.fillRect(x, y, w, h, false);
    r.drawRect(x, y, w, h, true);
    r.drawRect(x + 1, y + 1, w - 2, h - 2, true);
  }
}

inline void drawTileFrame(GfxRenderer& r, const PlacedTile& t) { drawTileFrame(r, t.x, t.y, t.w, t.h, t.black); }

inline void drawPillButton(GfxRenderer& r, int x, int y, int w, int h, int radius, int fontId, const char* label,
                           bool solid, EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  if (solid) {
    r.fillRoundedRect(x, y, w, h, radius, Color::Black);
  } else {
    r.fillRoundedRect(x, y, w, h, radius, Color::White);
    r.drawRoundedRect(x, y, w, h, 2, radius, true);
  }
  const int lw = r.getTextWidth(fontId, label, style);
  const int lh = r.getLineHeight(fontId);
  r.drawText(fontId, x + (w - lw) / 2, y + (h - lh) / 2 - 2, label, !solid, style);
}

inline void drawSpeakerIcon(GfxRenderer& r, int x, int y, bool black) {
  r.fillRect(x, y + 6, 5, 8, black);
  for (int i = 0; i < 6; ++i) r.drawLine(x + 5 + i, y + 6 - i, x + 5 + i, y + 13 + i, black);
  r.drawLine(x + 14, y + 6, x + 16, y + 10, black);
  r.drawLine(x + 16, y + 10, x + 14, y + 14, black);
  r.drawLine(x + 18, y + 3, x + 21, y + 10, black);
  r.drawLine(x + 21, y + 10, x + 18, y + 17, black);
}

// Crisp iOS-style Battery Capsule with Percentage Inside (passive draw only, zero timer wake!).
// Returns total width consumed (right-aligned at rightX).
inline int drawBatteryInside(GfxRenderer& r, int rightX, int y, int pct, bool charging) {
  pct = std::clamp(pct, 0, 100);
  const int bw = 58;
  const int bh = 30;
  const int nubW = 4;
  const int nubH = 12;
  const int bx = rightX - bw - nubW - 2;
  const bool solid = (pct > 20 || charging);

  if (solid) {
    r.fillRoundedRect(bx, y, bw, bh, 7, Color::Black);
  } else {
    r.fillRoundedRect(bx, y, bw, bh, 7, Color::White);
    r.drawRoundedRect(bx, y, bw, bh, 2, 7, true);
  }
  // Right positive terminal nub
  r.fillRoundedRect(bx + bw + 2, y + (bh - nubH) / 2, nubW, nubH, 2, Color::Black);

  // Centered percentage digits inside capsule
  char num[8];
  snprintf(num, sizeof(num), "%d", pct);
  const int tw = r.getTextWidth(SMALL_FONT_ID, num);
  const int lh = r.getLineHeight(SMALL_FONT_ID);
  r.drawText(SMALL_FONT_ID, bx + (bw - tw) / 2, y + (bh - lh) / 2 - 1, num, !solid);

  int totalW = bw + nubW + 2;
  if (charging) {
    // Crisp solid lightning bolt immediately left of battery capsule
    const int lx = bx - 14;
    const int ly = y + 7;
    r.drawLine(lx + 6, ly + 0, lx + 2, ly + 8, true);
    r.drawLine(lx + 7, ly + 0, lx + 3, ly + 8, true);
    r.drawLine(lx + 2, ly + 8, lx + 8, ly + 8, true);
    r.drawLine(lx + 7, ly + 8, lx + 3, ly + 16, true);
    r.drawLine(lx + 8, ly + 8, lx + 4, ly + 16, true);
    totalW += 16;
  }
  return totalW;
}

inline void drawClipped(GfxRenderer& r, int fontId, int x, int y, int maxW, const char* s, bool blackText,
                        EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  if (!s || !s[0] || maxW <= 8) return;
  const std::string t = r.truncatedText(fontId, s, maxW, style);
  r.drawText(fontId, x, y, t.c_str(), blackText, style);
}

// ======================== Adaptive Tile Renderer (Supports Any Slot Size + Black/White Polarity) ========================
inline void drawPlacedTile(GfxRenderer& r, const PlacedTile& t, const Snapshot& s, const DeckState& dk, int bigFont) {
  const bool fg = !t.black;  // white ink on black tile; black ink on white tile
  char num[32];

  if (t.id == "reading") {
    const int footerH = 82;
    const int coverH = std::max(80, t.h - footerH);
    const Rect coverRect{t.x + 2, t.y + 2, t.w - 4, coverH - 2};
    r.fillRect(t.x, t.y, t.w, t.h, false);
    if (!s.bookTitle.empty()) {
      plannerui::cover(r, "", s.bookCoverBmp, s.bookTitle, coverRect);
    } else {
      r.fillRect(t.x, t.y, t.w, coverH, !t.black);
      const char* openLbl = "打开书架";
      r.drawText(bigFont, t.x + (t.w - r.getTextWidth(bigFont, openLbl)) / 2, t.y + coverH / 2 - 28, openLbl, t.black);
    }
    r.drawRect(t.x, t.y, t.w, t.h, true);
    r.drawRect(t.x + 1, t.y + 1, t.w - 2, t.h - 2, true);
    // Caption footer respects Black/White polarity: default (black=false) has classic black bar; inverted has crisp white bar
    const bool footerSolid = !t.black;
    r.fillRect(t.x, t.y + coverH, t.w, footerH, footerSolid);
    if (!footerSolid) {
      r.fillRect(t.x, t.y + coverH, t.w, 2, true);
      r.drawRect(t.x, t.y, t.w, t.h, true);
      r.drawRect(t.x + 1, t.y + 1, t.w - 2, t.h - 2, true);
    }
    drawClipped(r, UI_10_FONT_ID, t.x + 16, t.y + coverH + 12, t.w - 32,
                s.bookTitle.empty() ? "未打开图书" : s.bookTitle.c_str(), !footerSolid, EpdFontFamily::BOLD);
    drawClipped(r, SMALL_FONT_ID, t.x + 16, t.y + coverH + 48, t.w - 32,
                s.bookAuthor.empty() ? "正在阅读" : s.bookAuthor.c_str(), !footerSolid);
    return;
  }

  drawTileFrame(r, t);
  const bool roomy = (t.w >= 210 && t.h >= 190);
  const bool wideBar = (t.w >= 280 && t.h >= 150);

  if (t.id == "vocab") {
    const uint32_t now = fsrs::nowMin();
    const int rem = dk.todayRemaining(now);
    snprintf(num, sizeof(num), "%d", rem);
    if (roomy) {
      drawClipped(r, UI_10_FONT_ID, t.x + 20, t.y + 18, t.w - 36, t.label.c_str(), fg);
      r.drawText(DIGITS_STAT_FONT_ID, t.x + 20, t.y + 62, num, fg);
      r.drawText(UI_10_FONT_ID, t.x + 26 + r.getTextWidth(DIGITS_STAT_FONT_ID, num), t.y + 88, "词", fg);
      char prog[48];
      snprintf(prog, sizeof(prog), "已学 %d/%d", dk.learnedCount(), dk.totalWords());
      drawClipped(r, UI_10_FONT_ID, t.x + 20, t.y + t.h - 88, t.w - 40, prog, fg);
      drawClipped(r, UI_12_FONT_ID, t.x + 20, t.y + t.h - 50, t.w - 40,
                  dk.totalWords() == 0 ? "未导入词库"
                                       : (s.nextWordPreview.empty() ? "今日完成" : s.nextWordPreview.c_str()),
                  fg, EpdFontFamily::BOLD);
    } else {
      drawClipped(r, UI_10_FONT_ID, t.x + 16, t.y + 14, t.w - 32, t.label.c_str(), fg);
      r.drawText(DIGITS_STAT_FONT_ID, t.x + 16, t.y + (t.h - 68) / 2 + 6, num, fg);
      if (t.h >= 155) {
        char prog[32];
        snprintf(prog, sizeof(prog), "%d/%d 词", dk.learnedCount(), dk.totalWords());
        drawClipped(r, SMALL_FONT_ID, t.x + 16, t.y + t.h - 36, t.w - 32, prog, fg);
      }
    }
    return;
  }

  if (t.id == "todos") {
    if (!t.black) r.fillRect(t.x, t.y, 7, t.h, true);
    const int lx = t.black ? t.x + 18 : t.x + 22;
    const int mw = t.w - (lx - t.x) - 14;
    drawClipped(r, UI_10_FONT_ID, lx, t.y + 16, mw, t.label.c_str(), fg);
    snprintf(num, sizeof(num), "%d", s.todosUndone);
    r.drawText(DIGITS_STAT_FONT_ID, lx, t.y + 52, num, fg);
    r.drawText(UI_10_FONT_ID, lx + 6 + r.getTextWidth(DIGITS_STAT_FONT_ID, num), t.y + 76, "项", fg);
    if (t.h >= 165) {
      const char* nextTodo = "全部已完成";
      for (const auto& td : s.todos) {
        if (!td.done) { nextTodo = td.title.c_str(); break; }
      }
      if (s.todos.empty()) nextTodo = "暂无待办";
      drawClipped(r, t.w >= 220 ? UI_12_FONT_ID : SMALL_FONT_ID, lx, t.y + t.h - 46, mw, nextTodo, fg);
    }
    return;
  }

  if (t.id == "shelf") {
    if (wideBar || roomy) {
      r.drawText(bigFont, t.x + 24, t.y + 26, t.label.c_str(), fg);
      r.fillRect(t.x + 24, t.y + 96, 44, 3, fg);
      drawClipped(r, UI_10_FONT_ID, t.x + 24, t.y + t.h - 52, t.w - 44, "我的书库 · 点击选书", fg);
    } else {
      const int lw = r.getTextWidth(UI_12_FONT_ID, t.label.c_str(), EpdFontFamily::BOLD);
      const int lh = r.getLineHeight(UI_12_FONT_ID);
      r.drawText(UI_12_FONT_ID, t.x + (t.w - lw) / 2, t.y + (t.h - lh) / 2 - 2, t.label.c_str(), fg,
                 EpdFontFamily::BOLD);
    }
    return;
  }

  if (t.id == "sync") {
    drawClipped(r, UI_10_FONT_ID, t.x + 18, t.y + 18, t.w - 32, t.label.c_str(), fg);
    drawClipped(r, UI_12_FONT_ID, t.x + 18, t.y + 62, t.w - 32, s.syncBusy ? "同步中…" : "点击同步", fg,
                EpdFontFamily::BOLD);
    if (t.h >= 145) drawClipped(r, SMALL_FONT_ID, t.x + 18, t.y + t.h - 42, t.w - 32, s.syncStatus.c_str(), fg);
    return;
  }

  if (t.id == "stats") {
    drawClipped(r, UI_10_FONT_ID, t.x + 18, t.y + 18, t.w - 32, t.label.c_str(), fg);
    snprintf(num, sizeof(num), "%d", s.readingMinToday);
    r.drawText(DIGITS_STAT_FONT_ID, t.x + 18, t.y + 62, num, fg);
    r.drawText(UI_10_FONT_ID, t.x + 24 + r.getTextWidth(DIGITS_STAT_FONT_ID, num), t.y + 86, "分", fg);
    if (t.h >= 210) {
      char wk[48];
      snprintf(wk, sizeof(wk), "本周 %d 分钟", s.readingMinWeek);
      drawClipped(r, SMALL_FONT_ID, t.x + 18, t.y + t.h - 70, t.w - 30, wk, fg);
      snprintf(wk, sizeof(wk), "连续 %d 天", s.readingStreak);
      drawClipped(r, SMALL_FONT_ID, t.x + 18, t.y + t.h - 38, t.w - 30, wk, fg);
    } else if (t.h >= 155) {
      char wk[48];
      snprintf(wk, sizeof(wk), "本周 %d 分 · %d 天", s.readingMinWeek, s.readingStreak);
      drawClipped(r, SMALL_FONT_ID, t.x + 18, t.y + t.h - 38, t.w - 30, wk, fg);
    }
    return;
  }

  if (t.id == "pomodoro") {
    drawClipped(r, UI_10_FONT_ID, t.x + 20, t.y + 18, t.w - 36, t.label.c_str(), fg);
    const int py = (t.h >= 180) ? (t.y + 72) : (t.y + 56);
    drawClipped(r, DIGITS_STAT_FONT_ID, t.x + 20, py, t.w - 32, "25:00", fg);
    if (t.h >= 200) drawClipped(r, SMALL_FONT_ID, t.x + 20, t.y + t.h - 42, t.w - 36, "专注计时 · 点击开始", fg);
    return;
  }

  if (t.id == "invert") {
    const char* lbl = s.inverted ? "日间" : "夜间";
    const int lw = r.getTextWidth(UI_12_FONT_ID, lbl, EpdFontFamily::BOLD);
    const int lh = r.getLineHeight(UI_12_FONT_ID);
    r.drawText(UI_12_FONT_ID, t.x + (t.w - lw) / 2, t.y + (t.h - lh) / 2 - 2, lbl, fg, EpdFontFamily::BOLD);
    return;
  }

  if (t.id == "settings") {
    if (t.w >= 215 && t.h >= 180) {
      r.drawText(bigFont, t.x + 22, t.y + 36, t.label.c_str(), fg);
      drawClipped(r, UI_10_FONT_ID, t.x + 22, t.y + t.h - 54, t.w - 36, "方块 · 壁纸 · 网络", fg);
    } else {
      const int lw = r.getTextWidth(UI_12_FONT_ID, t.label.c_str(), EpdFontFamily::BOLD);
      const int lh = r.getLineHeight(UI_12_FONT_ID);
      r.drawText(UI_12_FONT_ID, t.x + (t.w - lw) / 2, t.y + (t.h - lh) / 2 - 2, t.label.c_str(), fg,
                 EpdFontFamily::BOLD);
    }
    return;
  }

  // Generic crisp tile for "apps", "transfer", and any user-pinned third-party "app:<slug>"
  if (isAppTileId(t.id) && t.w >= 215 && t.h >= 175) {
    drawClipped(r, UI_12_FONT_ID, t.x + 20, t.y + 28, t.w - 36, t.label.c_str(), fg, EpdFontFamily::BOLD);
    r.fillRect(t.x + 20, t.y + 78, 36, 3, fg);
    drawClipped(r, SMALL_FONT_ID, t.x + 20, t.y + t.h - 44, t.w - 36, "已安装应用", fg);
  } else {
    const std::string lbl = r.truncatedText(UI_12_FONT_ID, t.label.c_str(), t.w - 24, EpdFontFamily::BOLD);
    const int lw = r.getTextWidth(UI_12_FONT_ID, lbl.c_str(), EpdFontFamily::BOLD);
    const int lh = r.getLineHeight(UI_12_FONT_ID);
    r.drawText(UI_12_FONT_ID, t.x + (t.w - lw) / 2, t.y + (t.h - lh) / 2 - 2, lbl.c_str(), fg, EpdFontFamily::BOLD);
  }
}

inline void drawHome(GfxRenderer& r, const Snapshot& s, const DeckState& dk, std::vector<PlacedTile>& tiles) {
  const int w = r.getScreenWidth();
  const int h = r.getScreenHeight();
  const int bigFont = boboread::titleFont();
  r.clearScreen();

  auto& store = homeLayoutStore();
  store.reload();
  buildDynamicTiles(w, h, store.tiles, tiles);

  // Clean Top Status Bar: Clock + Date (left), Radio badge + Percentage-Inside-Battery Capsule (right)
  r.drawText(UI_12_FONT_ID, 18, 26, s.clockText.c_str(), true, EpdFontFamily::BOLD);
  const int clockW = r.getTextWidth(UI_12_FONT_ID, s.clockText.c_str(), EpdFontFamily::BOLD);
  r.drawText(UI_10_FONT_ID, 18 + clockW + 14, 34, s.dateText.c_str(), true);

  const int battW = drawBatteryInside(r, w - 18, 32, s.batteryPct, s.charging);
  const char* modeLbl = s.wifiOn ? "Wi-Fi" : (s.powerSaver ? "省电" : "离线");
  const int mw = r.getTextWidth(UI_10_FONT_ID, modeLbl);
  r.drawText(UI_10_FONT_ID, w - 18 - battW - 14 - mw, 34, modeLbl, true);
  r.fillRect(18, 82, w - 36, 3, true);

  for (const auto& t : tiles) {
    drawPlacedTile(r, t, s, dk, bigFont);
  }
}

struct DetailRow {
  enum Kind : uint8_t { Header, Text, Divider, Spacer } kind = Text;
  std::string text;
};

// ======================== 23pt / 15pt Ultra-Clear Zero-Truncation 不背单词 Card ========================
inline void drawAnkiStudy(GfxRenderer& r, const DeckState& dk, const WordCard& card, AnkiPhase phase,
                          bool showHintExample, bool lastWasKnow, uint32_t lastDeltaMin, int cardTab,
                          int& cardPage, int& cardTotalPages) {
  const int w = r.getScreenWidth();
  const int h = r.getScreenHeight();
  const int bigFont = boboread::titleFont();
  cardTotalPages = 1;
  r.clearScreen();

  // Top Bar
  r.drawText(UI_12_FONT_ID, 24, 30, "< 首页", true);
  r.drawText(UI_12_FONT_ID, w - 24 - r.getTextWidth(UI_12_FONT_ID, "词表"), 30, "词表", true);
  const uint32_t now = fsrs::nowMin();
  char midHdr[64];
  if (phase == AnkiPhase::Result) {
    char iv[32];
    fsrs::formatIntervalZh(lastDeltaMin, iv, sizeof(iv));
    if (lastWasKnow) snprintf(midHdr, sizeof(midHdr), "下次复习 · %s", iv);
    else snprintf(midHdr, sizeof(midHdr), "本轮重学 · %s", iv);
  } else {
    snprintf(midHdr, sizeof(midHdr), "余 %d · %d/%d", dk.todayRemaining(now), dk.learnedCount(), dk.totalWords());
  }
  r.drawText(UI_10_FONT_ID, (w - r.getTextWidth(UI_10_FONT_ID, midHdr)) / 2, 36, midHdr, true);
  r.fillRect(20, 92, w - 40, 2, true);

  if (dk.totalWords() == 0) {
    drawWrapped(r, UI_12_FONT_ID, 40, h / 2 - 40, w - 80, 3, "未找到词库文件 /elink/decks/ielts_3661.idx", true);
    return;
  }

  if (phase == AnkiPhase::Done || card.idx < 0) {
    const char* title = "今日背词完成";
    r.drawText(bigFont, (w - r.getTextWidth(bigFont, title)) / 2, 310, title, true);
    char stat[64];
    snprintf(stat, sizeof(stat), "累计已学 %d / %d 词", dk.learnedCount(), dk.totalWords());
    r.drawText(UI_12_FONT_ID, (w - r.getTextWidth(UI_12_FONT_ID, stat)) / 2, 410, stat, true);
    drawPillButton(r, 64, h - 220, w - 128, 120, 16, UI_12_FONT_ID, "再来 20 词", true, EpdFontFamily::BOLD);
    return;
  }

  const fsrs::Card st = dk.getCard(card.idx);
  const bool audioReady = hasWordAudio(card.id);
  const std::string& dw = card.displayWord();
  const int wordFont = (r.getTextWidth(bigFont, dw.c_str()) <= w - 48) ? bigFont : UI_12_FONT_ID;

  // ---------------- FRONT (Word Prompt — HUGE 23pt word + 15pt phonetic/hint) ----------------
  if (phase == AnkiPhase::Prompt) {
    char tag[48];
    if (st.state == fsrs::New) snprintf(tag, sizeof(tag), "新词 #%d", card.id);
    else snprintf(tag, sizeof(tag), "复习 #%d · 已记 %lu 次", card.id, static_cast<unsigned long>(st.reps));
    const int tw = r.getTextWidth(UI_10_FONT_ID, tag) + 36;
    r.drawRoundedRect((w - tw) / 2, 132, tw, 46, 2, 23, true);
    r.drawText(UI_10_FONT_ID, (w - r.getTextWidth(UI_10_FONT_ID, tag)) / 2, 140, tag, true);

    const std::string wDisp = r.truncatedText(wordFont, dw.c_str(), w - 44, EpdFontFamily::BOLD);
    r.drawText(wordFont, (w - r.getTextWidth(wordFont, wDisp.c_str(), EpdFontFamily::BOLD)) / 2, 218,
               wDisp.c_str(), true, EpdFontFamily::BOLD);

    std::string subLine = card.phonetic;
    if (!card.pos.empty()) {
      if (!subLine.empty()) subLine += "   ";
      subLine += card.pos;
    }
    if (!subLine.empty()) {
      const std::string pDisp = r.truncatedText(UI_12_FONT_ID, subLine.c_str(), w - 48);
      r.drawText(UI_12_FONT_ID, (w - r.getTextWidth(UI_12_FONT_ID, pDisp.c_str())) / 2, 314, pDisp.c_str(), true);
    }

    const int py = 392, ph = 68, pGap = 18, pw = 230;
    const int px0 = (w - (pw * 2 + pGap)) / 2;
    r.drawRoundedRect(px0, py, pw, ph, 2, 34, true);
    drawSpeakerIcon(r, px0 + 24, py + 24, true);
    r.drawText(UI_12_FONT_ID, px0 + 58, py + 15, audioReady ? "英音发音" : "无音频", true);
    const int px1 = px0 + pw + pGap;
    drawPillButton(r, px1, py, pw, ph, 34, UI_12_FONT_ID, showHintExample ? "隐藏例句" : "看例句提示",
                   showHintExample);

    if (showHintExample && !card.exEn.empty()) {
      const int cy = 486, ch = h - 180 - 20 - cy;
      r.drawRoundedRect(24, cy, w - 48, ch, 2, 16, true);
      r.fillRect(24, cy + 20, 7, ch - 40, true);
      r.drawText(UI_10_FONT_ID, 48, cy + 20, "语境例句", true, EpdFontFamily::BOLD);
      const int lh = r.getLineHeight(UI_12_FONT_ID) + 8;
      const int maxL = std::max(3, (ch - 82) / lh);
      drawWrapped(r, UI_12_FONT_ID, 48, cy + 64, w - 92, maxL, card.exEn.c_str(), true, EpdFontFamily::REGULAR, 8);
    } else {
      r.drawLine(100, 540, w - 100, 540, true);
      const char* tip = "回忆含义后，点击下方两键";
      r.drawText(UI_12_FONT_ID, (w - r.getTextWidth(UI_12_FONT_ID, tip)) / 2, 584, tip, true);
    }

    const int by = h - 180, bh = 130, gap = 20, bw = (w - 48 - gap) / 2;
    drawPillButton(r, 24, by, bw, bh, 16, UI_12_FONT_ID, "不认识", false, EpdFontFamily::BOLD);
    drawPillButton(r, 24 + bw + gap, by, bw, bh, 16, UI_12_FONT_ID, "认识", true, EpdFontFamily::BOLD);
    return;
  }

  // ---------------- BACK (23pt Word + Full Paginated 15pt Body — ZERO Truncation!) ----------------
  int y = 108;
  const int audioBtnW = 148, audioBtnH = 56;
  const int backWordFont = (r.getTextWidth(bigFont, dw.c_str()) <= w - 64 - audioBtnW) ? bigFont : UI_12_FONT_ID;
  drawClipped(r, backWordFont, 26, y, w - 64 - audioBtnW, dw.c_str(), true, EpdFontFamily::BOLD);
  r.drawRoundedRect(w - 26 - audioBtnW, y + 6, audioBtnW, audioBtnH, 2, 28, true);
  drawSpeakerIcon(r, w - 26 - audioBtnW + 18, y + 24, true);
  r.drawText(UI_12_FONT_ID, w - 26 - audioBtnW + 50, y + 14, audioReady ? "发音" : "--", true);
  y += (backWordFont == bigFont ? 70 : 54);

  std::string subLine = card.phonetic;
  if (!card.pos.empty()) {
    if (!subLine.empty()) subLine += "  ·  ";
    subLine += card.pos;
  }
  if (!subLine.empty()) {
    drawClipped(r, UI_12_FONT_ID, 26, y, w - 52, subLine.c_str(), true);
    y += 46;
  }

  const int tabY = y + 4, tabH = 56, tabGap = 14;
  const int tabW = (w - 52 - tabGap) / 2;
  drawPillButton(r, 26, tabY, tabW, tabH, 12, UI_12_FONT_ID, "释义 · 例句", cardTab == 0,
                 cardTab == 0 ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  drawPillButton(r, 26 + tabW + tabGap, tabY, tabW, tabH, 12, UI_12_FONT_ID, "词根 · 记忆", cardTab == 1,
                 cardTab == 1 ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);

  const int cardTop = tabY + tabH + 16;
  const int cardBottom = h - 172;
  const int cardH = cardBottom - cardTop;
  const int textX = 46;
  const int textMaxW = w - 92;

  std::vector<DetailRow> rows;
  auto pushSection = [&](const char* title, const std::string& body, const char* fallback) {
    rows.push_back({DetailRow::Header, title});
    std::vector<std::string> lines;
    wrapAllLines(r, UI_12_FONT_ID, textMaxW, body.empty() ? std::string(fallback) : body, lines);
    for (auto& ln : lines) rows.push_back({DetailRow::Text, std::move(ln)});
  };

  if (cardTab == 0) {
    pushSection("核心释义", card.meaning, "暂无释义");
    rows.push_back({DetailRow::Spacer, ""});
    rows.push_back({DetailRow::Header, "双语例句"});
    if (!card.exEn.empty()) {
      std::vector<std::string> enLines;
      wrapAllLines(r, UI_12_FONT_ID, textMaxW, card.exEn, enLines);
      for (auto& ln : enLines) rows.push_back({DetailRow::Text, std::move(ln)});
      if (!card.exZh.empty()) {
        rows.push_back({DetailRow::Divider, ""});
        std::vector<std::string> zhLines;
        wrapAllLines(r, UI_12_FONT_ID, textMaxW, card.exZh, zhLines);
        for (auto& ln : zhLines) rows.push_back({DetailRow::Text, std::move(ln)});
      }
    } else {
      rows.push_back({DetailRow::Text, "暂无例句"});
    }
  } else {
    pushSection("词根与同根词", card.roots, "本词暂无额外词根记录");
    rows.push_back({DetailRow::Spacer, ""});
    pushSection("记忆方法与搭配", card.memory, "结合例句语境与音节朗读记忆");
  }

  const int lineH = r.getLineHeight(UI_12_FONT_ID) + 8;
  const int hdrH = r.getLineHeight(UI_12_FONT_ID) + 14;
  auto rowHeight = [&](const DetailRow& row) -> int {
    switch (row.kind) {
      case DetailRow::Header: return hdrH;
      case DetailRow::Text: return lineH;
      case DetailRow::Divider: return 22;
      case DetailRow::Spacer: return 18;
    }
    return lineH;
  };

  auto paginate = [&](int availH) {
    std::vector<std::pair<size_t, size_t>> pages;
    size_t idx = 0;
    while (idx < rows.size()) {
      while (idx < rows.size() && (rows[idx].kind == DetailRow::Spacer || rows[idx].kind == DetailRow::Divider)) ++idx;
      if (idx >= rows.size()) break;
      const size_t start = idx;
      int used = 0;
      while (idx < rows.size()) {
        const int rh = rowHeight(rows[idx]);
        if (idx > start && used + rh > availH) break;
        used += rh;
        ++idx;
      }
      if (idx < rows.size() && idx > start + 1 && rows[idx - 1].kind == DetailRow::Header) --idx;
      pages.push_back({start, idx});
    }
    if (pages.empty()) pages.push_back({0, 0});
    return pages;
  };

  const int innerPadTop = 22;
  const int innerPadBot = 18;
  auto pages = paginate(cardH - innerPadTop - innerPadBot);
  const bool multiPage = pages.size() > 1;
  const int pagerBarH = multiPage ? 54 : 0;
  if (multiPage) pages = paginate(cardH - innerPadTop - innerPadBot - pagerBarH);

  cardTotalPages = static_cast<int>(pages.size());
  cardPage = std::clamp(cardPage, 0, cardTotalPages - 1);

  r.drawRoundedRect(26, cardTop, w - 52, cardH, 2, 16, true);
  int ry = cardTop + innerPadTop;
  const auto [pStart, pEnd] = pages[cardPage];
  for (size_t i = pStart; i < pEnd; ++i) {
    const auto& row = rows[i];
    if (row.kind == DetailRow::Header) {
      r.fillRect(textX, ry + 6, 8, 28, true);
      r.drawText(UI_12_FONT_ID, textX + 18, ry, row.text.c_str(), true, EpdFontFamily::BOLD);
      ry += hdrH;
    } else if (row.kind == DetailRow::Text) {
      r.drawText(UI_12_FONT_ID, textX, ry, row.text.c_str(), true);
      ry += lineH;
    } else if (row.kind == DetailRow::Divider) {
      r.drawLine(textX, ry + 10, w - textX, ry + 10, true);
      ry += 22;
    } else {
      ry += 18;
    }
  }

  if (cardTotalPages > 1) {
    const int barY = cardBottom - pagerBarH;
    r.drawLine(40, barY, w - 40, barY, true);
    if (cardPage > 0) r.drawText(UI_10_FONT_ID, 46, barY + 12, "< 上页", true);
    char pgLbl[32];
    snprintf(pgLbl, sizeof(pgLbl), "第 %d / %d 页", cardPage + 1, cardTotalPages);
    r.drawText(UI_10_FONT_ID, (w - r.getTextWidth(UI_10_FONT_ID, pgLbl)) / 2, barY + 12, pgLbl, true);
    if (cardPage + 1 < cardTotalPages) {
      const char* nxt = "下页 >";
      r.drawText(UI_10_FONT_ID, w - 46 - r.getTextWidth(UI_10_FONT_ID, nxt), barY + 12, nxt, true);
    }
  }

  const int by = h - 154, bh = 110;
  if (lastWasKnow) {
    const int gap = 16;
    const int lw = (w - 48 - gap) * 34 / 100;
    const int rw = (w - 48 - gap) - lw;
    drawPillButton(r, 24, by, lw, bh, 16, UI_12_FONT_ID, "记错了", false, EpdFontFamily::BOLD);
    drawPillButton(r, 24 + lw + gap, by, rw, bh, 16, UI_12_FONT_ID, "下一个", true, EpdFontFamily::BOLD);
  } else {
    drawPillButton(r, 24, by, w - 48, bh, 16, UI_12_FONT_ID, "记住了，下一个", true, EpdFontFamily::BOLD);
  }
}

// ======================== Indexed Wordbook Browser (3,661 Words) ========================
inline int viewerPerPage(int screenH) { return std::max(1, (screenH - 220) / 108); }

inline void drawVocabList(GfxRenderer& r, const DeckState& dk, int page, int& totalPages) {
  const int w = r.getScreenWidth();
  const int h = r.getScreenHeight();
  r.clearScreen();
  r.drawText(UI_12_FONT_ID, 24, 30, "< 首页", true);
  char hdr[48];
  snprintf(hdr, sizeof(hdr), "每日 %d 词", dk.dailyNewLimit);
  const int hw = r.getTextWidth(UI_10_FONT_ID, hdr) + 32;
  drawPillButton(r, (w - hw) / 2, 24, hw, 52, 12, UI_10_FONT_ID, hdr, false);
  drawPillButton(r, w - 168, 24, 144, 52, 12, UI_10_FONT_ID, "背单词", true, EpdFontFamily::BOLD);
  r.fillRect(20, 92, w - 40, 2, true);

  const int rowH = 108, topY = 106;
  const int per = viewerPerPage(h);
  totalPages = std::max(1, (dk.totalWords() + per - 1) / per);
  page = std::clamp(page, 0, totalPages - 1);
  const uint32_t now = fsrs::nowMin();
  const int start = page * per;
  WordCard row;
  for (int i = 0; i < per && start + i < dk.totalWords(); ++i) {
    const int idx = start + i;
    if (!loadCardByIdx(dk, idx, row)) continue;
    const int y = topY + i * rowH;
    char title[140];
    snprintf(title, sizeof(title), "%d. %s  %s", row.id, row.displayWord().c_str(), row.phonetic.c_str());
    drawClipped(r, UI_12_FONT_ID, 28, y + 10, w - 104, title, true, EpdFontFamily::BOLD);
    const fsrs::Card* st = dk.findCard(idx);
    const char* badge = !st ? "新" : (fsrs::isDueReview(*st, now) ? "待" : "记");
    r.drawText(UI_10_FONT_ID, w - 34 - r.getTextWidth(UI_10_FONT_ID, badge), y + 14, badge, true);
    drawClipped(r, UI_10_FONT_ID, 28, y + 58, w - 56, row.meaning.c_str(), true);
    r.drawLine(24, y + rowH - 2, w - 24, y + rowH - 2, true);
  }
  r.fillRect(20, h - 98, w - 40, 2, true);
  r.drawText(UI_12_FONT_ID, 36, h - 76, "上页", true);
  char pg[32];
  snprintf(pg, sizeof(pg), "%d / %d", page + 1, totalPages);
  r.drawText(UI_10_FONT_ID, (w - r.getTextWidth(UI_10_FONT_ID, pg)) / 2, h - 72, pg, true);
  r.drawText(UI_12_FONT_ID, w - 36 - r.getTextWidth(UI_12_FONT_ID, "下页"), h - 76, "下页", true);
}

// ======================== Interactive Checkable Todos (With Strikethrough) ========================
inline void drawTodos(GfxRenderer& r, const Snapshot& s, int page, int& totalPages) {
  const int w = r.getScreenWidth();
  const int h = r.getScreenHeight();
  r.clearScreen();
  r.drawText(UI_12_FONT_ID, 24, 30, "< 返回", true);
  char hdr[48];
  snprintf(hdr, sizeof(hdr), "待办 (%d/%d)", s.todosUndone, static_cast<int>(s.todos.size()));
  r.drawText(UI_12_FONT_ID, (w - r.getTextWidth(UI_12_FONT_ID, hdr, EpdFontFamily::BOLD)) / 2, 28, hdr, true,
             EpdFontFamily::BOLD);
  r.fillRect(20, 92, w - 40, 2, true);

  if (s.todos.empty()) {
    const char* empty = "暂无待办事项";
    r.drawText(UI_12_FONT_ID, (w - r.getTextWidth(UI_12_FONT_ID, empty)) / 2, h / 2 - 20, empty, true);
    return;
  }

  const int rowH = 114, topY = 108;
  const int per = std::max(1, (h - 220) / rowH);
  totalPages = std::max(1, (static_cast<int>(s.todos.size()) + per - 1) / per);
  page = std::clamp(page, 0, totalPages - 1);
  const int start = page * per;
  for (int i = 0; i < per && start + i < static_cast<int>(s.todos.size()); ++i) {
    const auto& t = s.todos[start + i];
    const int y = topY + i * rowH;
    const int cx = 28, cy = y + 34, cs = 40;
    if (t.done) {
      r.fillRoundedRect(cx, cy, cs, cs, 6, Color::Black);
      r.drawText(UI_10_FONT_ID, cx + 10, cy + 3, "V", false, EpdFontFamily::BOLD);
    } else {
      r.drawRoundedRect(cx, cy, cs, cs, 2, 6, true);
    }
    const std::string titleDisp = r.truncatedText(UI_12_FONT_ID, t.title.c_str(), w - 112, EpdFontFamily::BOLD);
    r.drawText(UI_12_FONT_ID, 84, y + 16, titleDisp.c_str(), true, EpdFontFamily::BOLD);
    if (t.done) {
      const int tw = r.getTextWidth(UI_12_FONT_ID, titleDisp.c_str(), EpdFontFamily::BOLD);
      const int strikeY = y + 16 + r.getLineHeight(UI_12_FONT_ID) / 2;
      r.fillRect(84, strikeY, tw, 2, true);
    }
    if (!t.sub.empty()) drawClipped(r, UI_10_FONT_ID, 84, y + 64, w - 112, t.sub.c_str(), true);
    r.drawLine(24, y + rowH - 2, w - 24, y + rowH - 2, true);
  }
  r.fillRect(20, h - 98, w - 40, 2, true);
  r.drawText(UI_12_FONT_ID, 36, h - 76, "上页", true);
  char pg[32];
  snprintf(pg, sizeof(pg), "%d / %d", page + 1, totalPages);
  r.drawText(UI_10_FONT_ID, (w - r.getTextWidth(UI_10_FONT_ID, pg)) / 2, h - 72, pg, true);
  r.drawText(UI_12_FONT_ID, w - 36 - r.getTextWidth(UI_12_FONT_ID, "下页"), h - 76, "下页", true);
}

}  // namespace elink_metro
