#pragma once

// ELINK Configurable Windows Phone Metro Home Layout Engine (v1995+)
//
// Design goals for open-source users & developers:
//   - Bounded Metro tile grid: kMinTiles (5) <= N <= kMaxTiles (12).
//   - Core reading essentials ("reading", "shelf", "settings") are always protected
//     from accidental lockout; "reading" stays anchored at slot 0 (Hero Cover).
//   - Clean Public Reader default (8 tiles: reading, shelf, stats, pomodoro,
//     transfer, invert, apps, settings) — works out-of-the-box with zero external servers.
//   - Optional built-in power modules ("vocab", "todos", "sync") plus any installed
//     third-party Lua / ELF app ("app:<id>") from apps::registry().
//   - Per-tile Black/White Yin-Yang polarity and custom ordering persisted in
//     human-editable JSON at `/elink/home_layout.json`.

#include <ArduinoJson.h>
#include <bobo/storage.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "apps/AppRegistry.h"
#include "components/PlannerUi.h"
#include "util/PsramJson.h"

namespace elink_metro {

constexpr int kMinHomeTiles = 5;
constexpr int kMaxHomeTiles = 12;
constexpr const char* kHomeLayoutPath = "/elink/home_layout.json";
constexpr const char* kHomeLayoutTmpPath = "/elink/home_layout.json.tmp";

struct HomeTileSpec {
  std::string id;           // "reading", "shelf", ..., or "app:<slug>"
  bool black = false;       // true = solid black tile (white text), false = white framed tile (black text)
  std::string customLabel;  // optional display override from JSON
};

struct PlacedTile {
  std::string id;
  std::string label;
  int x = 0, y = 0, w = 0, h = 0;
  bool black = false;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct BuiltinTileMeta {
  const char* id;
  const char* label;
  const char* desc;
  bool defaultBlack;
  bool corePinned;  // cannot be removed
};

inline const BuiltinTileMeta* builtinTileCatalog(int& outCount) {
  static constexpr BuiltinTileMeta kCatalog[] = {
      {"reading", "正在阅读", "当前图书封面 · 固定首位", false, true},
      {"shelf", "书架", "本地书库 · 核心固定", true, true},
      {"stats", "阅读统计", "今日与本周阅读时长", false, false},
      {"pomodoro", "番茄钟", "25 分钟专注计时", true, false},
      {"transfer", "传书", "USB / Wi-Fi 传输图书", false, false},
      {"invert", "夜间", "一键切换日夜反色", true, false},
      {"apps", "应用", "全部已安装轻应用与工具", false, false},
      {"settings", "设置", "系统设置 · 核心固定", true, true},
      {"vocab", "背单词", "离线词库 FSRS-5 记忆卡", true, false},
      {"todos", "今日待办", "离线可勾选待办清单", false, false},
      {"sync", "本地同步", "手动局域网同步与校时", false, false},
  };
  outCount = static_cast<int>(sizeof(kCatalog) / sizeof(kCatalog[0]));
  return kCatalog;
}

inline const BuiltinTileMeta* findBuiltinTile(const std::string& id) {
  int n = 0;
  const BuiltinTileMeta* cat = builtinTileCatalog(n);
  for (int i = 0; i < n; ++i) {
    if (id == cat[i].id) return &cat[i];
  }
  return nullptr;
}

inline bool isAppTileId(const std::string& id) { return id.rfind("app:", 0) == 0 && id.size() > 4; }

inline std::string appSlugFromTileId(const std::string& id) {
  return isAppTileId(id) ? id.substr(4) : std::string();
}

inline bool isCoreTileId(const std::string& id) {
  const BuiltinTileMeta* m = findBuiltinTile(id);
  return m && m->corePinned;
}

inline std::string resolveTileLabel(const HomeTileSpec& spec) {
  if (!spec.customLabel.empty()) return spec.customLabel;
  if (const BuiltinTileMeta* m = findBuiltinTile(spec.id)) return m->label;
  if (isAppTileId(spec.id)) {
    const std::string slug = appSlugFromTileId(spec.id);
    if (const apps::AppInfo* app = apps::registry().find(slug)) {
      const char* lbl = app->label();
      if (lbl && lbl[0]) return lbl;
      if (!app->name.empty()) return app->name;
    }
    return slug;
  }
  return spec.id;
}

// Clean 8-tile open-source public reader default (no external server or private deck required).
inline std::vector<HomeTileSpec> makePublicDefaultLayout() {
  return {
      {"reading", false, ""},
      {"shelf", true, ""},
      {"stats", false, ""},
      {"pomodoro", true, ""},
      {"transfer", false, ""},
      {"invert", true, ""},
      {"apps", false, ""},
      {"settings", true, ""},
  };
}

// Full 11-tile personal ELINK preset (matches v1994 layout: reading + vocab + todos + shelf + sync + ...).
inline std::vector<HomeTileSpec> makeFullElinkLayout() {
  return {
      {"reading", false, ""},
      {"vocab", true, ""},
      {"todos", false, ""},
      {"shelf", true, ""},
      {"sync", false, ""},
      {"stats", false, ""},
      {"invert", true, ""},
      {"pomodoro", true, ""},
      {"apps", false, ""},
      {"transfer", false, ""},
      {"settings", true, ""},
  };
}

inline void normalizeHomeLayout(std::vector<HomeTileSpec>& tiles) {
  std::vector<HomeTileSpec> clean;
  clean.reserve(kMaxHomeTiles);

  auto hasId = [&](const std::string& id) {
    return std::any_of(clean.begin(), clean.end(), [&](const HomeTileSpec& t) { return t.id == id; });
  };

  // 1. Always place "reading" first (Hero Book Cover slot).
  HomeTileSpec readingSpec{"reading", false, ""};
  for (const auto& t : tiles) {
    if (t.id == "reading") {
      readingSpec = t;
      break;
    }
  }
  clean.push_back(std::move(readingSpec));

  // 2. Keep valid, deduplicated tiles in user-defined order.
  for (const auto& t : tiles) {
    if (t.id.empty() || t.id == "reading" || hasId(t.id)) continue;
    if (!findBuiltinTile(t.id) && !isAppTileId(t.id)) continue;
    clean.push_back(t);
  }

  // 3. Ensure core tiles ("shelf", "settings") cannot be lost.
  auto ensureCore = [&](const char* id, bool defBlack) {
    if (hasId(id)) return;
    if (static_cast<int>(clean.size()) >= kMaxHomeTiles) {
      for (int i = static_cast<int>(clean.size()) - 1; i >= 1; --i) {
        if (!isCoreTileId(clean[i].id)) {
          clean.erase(clean.begin() + i);
          break;
        }
      }
    }
    clean.push_back({id, defBlack, ""});
  };
  ensureCore("shelf", true);
  ensureCore("settings", true);

  // 4. Enforce upper bound (<= kMaxHomeTiles) while preserving core tiles.
  while (static_cast<int>(clean.size()) > kMaxHomeTiles) {
    int dropIdx = -1;
    for (int i = static_cast<int>(clean.size()) - 1; i >= 1; --i) {
      if (!isCoreTileId(clean[i].id)) {
        dropIdx = i;
        break;
      }
    }
    if (dropIdx < 0) break;
    clean.erase(clean.begin() + dropIdx);
  }

  // 5. Enforce lower bound (>= kMinHomeTiles) from public default pool.
  if (static_cast<int>(clean.size()) < kMinHomeTiles) {
    const auto fallback = makePublicDefaultLayout();
    for (const auto& fb : fallback) {
      if (static_cast<int>(clean.size()) >= kMinHomeTiles) break;
      if (!hasId(fb.id)) clean.push_back(fb);
    }
  }

  tiles = std::move(clean);
}

struct HomeLayoutStore {
  std::vector<HomeTileSpec> tiles;
  bool loaded = false;
  uint32_t storageStamp = 0;

  void reload(bool force = false) {
    const uint32_t stamp = bobo::storage::ready() ? bobo::storage::changeCount() : 0;
    if (loaded && !force && storageStamp == stamp) return;
    storageStamp = stamp;
    loaded = true;
    tiles.clear();

    if (bobo::storage::ready() && bobo::storage::exists(kHomeLayoutPath)) {
      std::string text;
      if (bobo::storage::readFileToString("ELINK", kHomeLayoutPath, 16 * 1024, text)) {
        JsonDocument doc(psramJson());
        if (!deserializeJson(doc, text)) {
          JsonArrayConst arr = doc["tiles"].as<JsonArrayConst>();
          if (!arr.isNull()) {
            for (JsonVariantConst v : arr) {
              if (v.is<const char*>()) {
                const char* id = v.as<const char*>();
                if (id && id[0]) {
                  const BuiltinTileMeta* m = findBuiltinTile(id);
                  tiles.push_back({id, m ? m->defaultBlack : false, ""});
                }
              } else if (v.is<JsonObjectConst>()) {
                const char* id = v["id"] | "";
                if (id && id[0]) {
                  const BuiltinTileMeta* m = findBuiltinTile(id);
                  const bool blk = v["black"].is<bool>() ? v["black"].as<bool>() : (m ? m->defaultBlack : false);
                  const char* lbl = v["label"] | "";
                  tiles.push_back({id, blk, lbl ? lbl : ""});
                }
              }
            }
          }
        }
      }
    }

    if (tiles.empty()) {
      // Seamless auto-detect: keep full 11-tile ELINK layout if user already has a deck or LAN sync config;
      // otherwise give open-source users a clean 8-tile Public Reader layout out of the box.
      const bool hasPersonalModules =
          bobo::storage::ready() &&
          (bobo::storage::exists("/elink/decks/ielts_3661.idx") || bobo::storage::exists("/.epd/box_config.cfg") ||
           bobo::storage::exists("/elink/box_config.txt") || bobo::storage::exists("/elink/today.json"));
      tiles = hasPersonalModules ? makeFullElinkLayout() : makePublicDefaultLayout();
    }
    normalizeHomeLayout(tiles);
  }

  bool save() {
    normalizeHomeLayout(tiles);
    if (!bobo::storage::ready()) return false;
    if (!bobo::storage::exists("/elink")) bobo::storage::mkdir("/elink");

    JsonDocument doc(psramJson());
    doc["version"] = 1;
    doc["min_tiles"] = kMinHomeTiles;
    doc["max_tiles"] = kMaxHomeTiles;
    JsonArray arr = doc["tiles"].to<JsonArray>();
    for (const auto& t : tiles) {
      JsonObject o = arr.add<JsonObject>();
      o["id"] = t.id;
      o["black"] = t.black;
      if (!t.customLabel.empty()) o["label"] = t.customLabel;
    }

    std::string out;
    serializeJsonPretty(doc, out);
    out.push_back('\n');

    bobo::storage::File f;
    if (!bobo::storage::openFileForWrite("ELINK", kHomeLayoutTmpPath, f)) return false;
    const size_t wrote = f.write(reinterpret_cast<const uint8_t*>(out.data()), out.size());
    f.close();
    if (wrote != out.size()) {
      bobo::storage::remove(kHomeLayoutTmpPath);
      return false;
    }
    bobo::storage::remove(kHomeLayoutPath);
    if (!bobo::storage::rename(kHomeLayoutTmpPath, kHomeLayoutPath)) return false;
    storageStamp = bobo::storage::changeCount();
    loaded = true;
    return true;
  }
};

inline HomeLayoutStore& homeLayoutStore() {
  static HomeLayoutStore store;
  return store;
}

// Compute exact Hero Book Cover artwork rectangle for any tile count N in [5..12].
inline Rect dynamicReadingCoverRect(int screenW, int screenH, int tileCount) {
  const int n = std::clamp(tileCount, kMinHomeTiles, kMaxHomeTiles);
  const int m = 18;
  const int g = 14;
  const int colW = screenW - 2 * m;
  const int top = 96;
  const int bottom = screenH - 22;
  const int usableH = bottom - top;

  int zAhPct = 43;
  int leftAPct = 53;
  if (n == 5) { zAhPct = 52; leftAPct = 55; }
  else if (n == 6) { zAhPct = 47; leftAPct = 54; }
  else if (n == 7) { zAhPct = 46; leftAPct = 53; }
  else if (n == 8) { zAhPct = 45; leftAPct = 53; }
  else if (n == 9) { zAhPct = 44; leftAPct = 53; }
  else if (n == 12) { zAhPct = 42; leftAPct = 53; }

  const int zAh = usableH * zAhPct / 100;
  const int leftA = (colW - g) * leftAPct / 100;
  const int footerH = 82;
  const int coverH = zAh - footerH;
  return Rect{m + 2, top + 2, leftA - 4, coverH - 2};
}

// True Windows Phone Staggered Asymmetric Masonry for every count N in [5..12].
// Consecutive rows deliberately break vertical column alignment so the grid never
// looks like a rigid uniform table, while keeping every tile comfortably tappable.
inline void buildDynamicTiles(int screenW, int screenH, const std::vector<HomeTileSpec>& specs,
                              std::vector<PlacedTile>& out) {
  out.clear();
  if (specs.empty()) return;
  const int n = std::clamp(static_cast<int>(specs.size()), kMinHomeTiles, kMaxHomeTiles);
  out.reserve(n);

  auto push = [&](int idx, int x, int y, int w, int h) {
    if (idx < 0 || idx >= static_cast<int>(specs.size())) return;
    PlacedTile pt;
    pt.id = specs[idx].id;
    pt.label = resolveTileLabel(specs[idx]);
    pt.x = x;
    pt.y = y;
    pt.w = w;
    pt.h = h;
    pt.black = specs[idx].black;
    out.push_back(std::move(pt));
  };

  const int m = 18;
  const int g = 14;
  const int colW = screenW - 2 * m;
  const int top = 96;
  const int bottom = screenH - 22;
  const int usableH = bottom - top;

  if (n == 5) {
    // Zone A (52%): Hero Cover (55%) + Tall Right Anchor (45%)
    const int zAh = usableH * 52 / 100;
    const int leftA = (colW - g) * 55 / 100;
    const int rightA = colW - g - leftA;
    push(0, m, top, leftA, zAh);
    push(1, m + leftA + g, top, rightA, zAh);

    // Zone B (48%): Staggered L-Masonry — Left tall (41%) + Right stacked (59%: 55% / 45%)
    const int zBy = top + zAh + g;
    const int zBh = bottom - zBy;
    const int leftB = (colW - g) * 41 / 100;
    const int rightB = colW - g - leftB;
    const int r1H = (zBh - g) * 55 / 100;
    const int r2H = zBh - g - r1H;
    push(2, m, zBy, leftB, zBh);
    push(3, m + leftB + g, zBy, rightB, r1H);
    push(4, m + leftB + g, zBy + r1H + g, rightB, r2H);
    return;
  }

  if (n == 6) {
    // Zone A (47%): Hero Cover (54%) + Right stacked (58% / 42%)
    const int zAh = usableH * 47 / 100;
    const int leftA = (colW - g) * 54 / 100;
    const int rightA = colW - g - leftA;
    const int r1H = (zAh - g) * 58 / 100;
    const int r2H = zAh - g - r1H;
    push(0, m, top, leftA, zAh);
    push(1, m + leftA + g, top, rightA, r1H);
    push(2, m + leftA + g, top + r1H + g, rightA, r2H);

    // Zone B (53%): Staggered L-Masonry — Left tall (40%) + Right stacked (60%: 53% / 47%)
    const int zBy = top + zAh + g;
    const int zBh = bottom - zBy;
    const int leftB = (colW - g) * 40 / 100;
    const int rightB = colW - g - leftB;
    const int b1H = (zBh - g) * 53 / 100;
    const int b2H = zBh - g - b1H;
    push(3, m, zBy, leftB, zBh);
    push(4, m + leftB + g, zBy, rightB, b1H);
    push(5, m + leftB + g, zBy + b1H + g, rightB, b2H);
    return;
  }

  if (n == 7) {
    // Zone A (46%): Hero Cover (53%) + Right stacked (58% / 42%)
    const int zAh = usableH * 46 / 100;
    const int leftA = (colW - g) * 53 / 100;
    const int rightA = colW - g - leftA;
    const int a1H = (zAh - g) * 58 / 100;
    const int a2H = zAh - g - a1H;
    push(0, m, top, leftA, zAh);
    push(1, m + leftA + g, top, rightA, a1H);
    push(2, m + leftA + g, top + a1H + g, rightA, a2H);

    // Zone B (23%): 64 / 36 (breaks 53%)
    const int zBy = top + zAh + g;
    const int zBh = usableH * 23 / 100;
    const int leftB = (colW - g) * 64 / 100;
    const int rightB = colW - g - leftB;
    push(3, m, zBy, leftB, zBh);
    push(4, m + leftB + g, zBy, rightB, zBh);

    // Zone C (31%): 38 / 62 (breaks 64%)
    const int zCy = zBy + zBh + g;
    const int zCh = bottom - zCy;
    const int leftC = (colW - g) * 38 / 100;
    const int rightC = colW - g - leftC;
    push(5, m, zCy, leftC, zCh);
    push(6, m + leftC + g, zCy, rightC, zCh);
    return;
  }

  if (n == 8) {
    // Zone A (45%): Hero Cover (53%) + Right stacked (58% / 42%)
    const int zAh = usableH * 45 / 100;
    const int leftA = (colW - g) * 53 / 100;
    const int rightA = colW - g - leftA;
    const int a1H = (zAh - g) * 58 / 100;
    const int a2H = zAh - g - a1H;
    push(0, m, top, leftA, zAh);
    push(1, m + leftA + g, top, rightA, a1H);
    push(2, m + leftA + g, top + a1H + g, rightA, a2H);

    // Zone B (20%): 63 / 37 (breaks 53%)
    const int zBy = top + zAh + g;
    const int zBh = usableH * 20 / 100;
    const int leftB = (colW - g) * 63 / 100;
    const int rightB = colW - g - leftB;
    push(3, m, zBy, leftB, zBh);
    push(4, m + leftB + g, zBy, rightB, zBh);

    // Zone C (35%): Staggered L-Masonry — Left tall (38%) + Right stacked (62%: 45% / 55%)
    const int zCy = zBy + zBh + g;
    const int zCh = bottom - zCy;
    const int leftC = (colW - g) * 38 / 100;
    const int rightC = colW - g - leftC;
    const int c1H = (zCh - g) * 45 / 100;
    const int c2H = zCh - g - c1H;
    push(5, m, zCy, leftC, zCh);
    push(6, m + leftC + g, zCy, rightC, c1H);
    push(7, m + leftC + g, zCy + c1H + g, rightC, c2H);
    return;
  }

  if (n == 9) {
    // Zone A (44%): Hero Cover (53%) + Right stacked (58% / 42%)
    const int zAh = usableH * 44 / 100;
    const int leftA = (colW - g) * 53 / 100;
    const int rightA = colW - g - leftA;
    const int a1H = (zAh - g) * 58 / 100;
    const int a2H = zAh - g - a1H;
    push(0, m, top, leftA, zAh);
    push(1, m + leftA + g, top, rightA, a1H);
    push(2, m + leftA + g, top + a1H + g, rightA, a2H);

    // Zone B (18%): 64 / 36
    const int zBy = top + zAh + g;
    const int zBh = usableH * 18 / 100;
    const int leftB = (colW - g) * 64 / 100;
    const int rightB = colW - g - leftB;
    push(3, m, zBy, leftB, zBh);
    push(4, m + leftB + g, zBy, rightB, zBh);

    // Zone C (38%): Asymmetric Brickwork — Left 39% (56/44) vs Right 61% (43/57)
    const int zCy = zBy + zBh + g;
    const int zCh = bottom - zCy;
    const int leftC = (colW - g) * 39 / 100;
    const int rightC = colW - g - leftC;
    const int l1H = (zCh - g) * 56 / 100;
    const int l2H = zCh - g - l1H;
    const int r1H = (zCh - g) * 43 / 100;
    const int r2H = zCh - g - r1H;
    push(5, m, zCy, leftC, l1H);
    push(6, m, zCy + l1H + g, leftC, l2H);
    push(7, m + leftC + g, zCy, rightC, r1H);
    push(8, m + leftC + g, zCy + r1H + g, rightC, r2H);
    return;
  }

  if (n == 10) {
    // Zone A (43%): Hero Cover (53%) + Right stacked (59% / 41%)
    const int zAh = usableH * 43 / 100;
    const int leftA = (colW - g) * 53 / 100;
    const int rightA = colW - g - leftA;
    const int a1H = (zAh - g) * 59 / 100;
    const int a2H = zAh - g - a1H;
    push(0, m, top, leftA, zAh);
    push(1, m + leftA + g, top, rightA, a1H);
    push(2, m + leftA + g, top + a1H + g, rightA, a2H);

    // Zone B (17%): 64 / 36
    const int zBy = top + zAh + g;
    const int zBh = usableH * 17 / 100;
    const int leftB = (colW - g) * 64 / 100;
    const int rightB = colW - g - leftB;
    push(3, m, zBy, leftB, zBh);
    push(4, m + leftB + g, zBy, rightB, zBh);

    // Zone C (40%): Left 36% stacked (57/43) + Right 64% (Top 60/40, Bottom full-width anchor)
    const int zCy = zBy + zBh + g;
    const int zCh = bottom - zCy;
    const int leftC = (colW - g) * 36 / 100;
    const int rightC = colW - g - leftC;
    const int l1H = (zCh - g) * 57 / 100;
    const int l2H = zCh - g - l1H;
    const int r1H = (zCh - g) * 45 / 100;
    const int r2H = zCh - g - r1H;
    const int rx = m + leftC + g;
    const int rtW = (rightC - g) * 58 / 100;
    const int rt2W = rightC - g - rtW;
    push(5, m, zCy, leftC, l1H);
    push(6, m, zCy + l1H + g, leftC, l2H);
    push(7, rx, zCy, rtW, r1H);
    push(8, rx + rtW + g, zCy, rt2W, r1H);
    push(9, rx, zCy + r1H + g, rightC, r2H);
    return;
  }

  if (n == 11) {
    // Exact v1994 signature 11-tile staggered L-Masonry
    const int zAh = usableH * 43 / 100;
    const int leftA = (colW - g) * 53 / 100;
    const int rightA = colW - g - leftA;
    const int a1H = (zAh - g) * 59 / 100;
    const int a2H = zAh - g - a1H;
    push(0, m, top, leftA, zAh);
    push(1, m + leftA + g, top, rightA, a1H);
    push(2, m + leftA + g, top + a1H + g, rightA, a2H);

    const int zBy = top + zAh + g;
    const int zBh = usableH * 17 / 100;
    const int leftB = (colW - g) * 64 / 100;
    const int rightB = colW - g - leftB;
    push(3, m, zBy, leftB, zBh);
    push(4, m + leftB + g, zBy, rightB, zBh);

    const int zCy = zBy + zBh + g;
    const int zCh = bottom - zCy;
    const int leftC = (colW - g) * 36 / 100;
    const int rightC = colW - g - leftC;
    const int l1H = (zCh - g) * 57 / 100;
    const int l2H = zCh - g - l1H;
    const int r1H = (zCh - g) * 43 / 100;
    const int r2H = zCh - g - r1H;
    const int rx = m + leftC + g;
    const int rt1W = (rightC - g) * 60 / 100;
    const int rt2W = rightC - g - rt1W;
    const int rb1W = (rightC - g) * 40 / 100;
    const int rb2W = rightC - g - rb1W;
    push(5, m, zCy, leftC, l1H);
    push(6, m, zCy + l1H + g, leftC, l2H);
    push(7, rx, zCy, rt1W, r1H);
    push(8, rx + rt1W + g, zCy, rt2W, r1H);
    push(9, rx, zCy + r1H + g, rb1W, r2H);
    push(10, rx + rb1W + g, zCy + r1H + g, rb2W, r2H);
    return;
  }

  // n == 12 (MAX): Zone A (42%, 3 tiles) + Zone B (16%, 3 staggered tiles: 46/27/27) + Zone C (42%, 6-tile L-Masonry)
  const int zAh = usableH * 42 / 100;
  const int leftA = (colW - g) * 53 / 100;
  const int rightA = colW - g - leftA;
  const int a1H = (zAh - g) * 58 / 100;
  const int a2H = zAh - g - a1H;
  push(0, m, top, leftA, zAh);
  push(1, m + leftA + g, top, rightA, a1H);
  push(2, m + leftA + g, top + a1H + g, rightA, a2H);

  const int zBy = top + zAh + g;
  const int zBh = usableH * 16 / 100;
  const int b1W = (colW - 2 * g) * 46 / 100;
  const int b2W = (colW - 2 * g) * 27 / 100;
  const int b3W = colW - 2 * g - b1W - b2W;
  push(3, m, zBy, b1W, zBh);
  push(4, m + b1W + g, zBy, b2W, zBh);
  push(5, m + b1W + g + b2W + g, zBy, b3W, zBh);

  const int zCy = zBy + zBh + g;
  const int zCh = bottom - zCy;
  const int leftC = (colW - g) * 36 / 100;
  const int rightC = colW - g - leftC;
  const int l1H = (zCh - g) * 56 / 100;
  const int l2H = zCh - g - l1H;
  const int r1H = (zCh - g) * 44 / 100;
  const int r2H = zCh - g - r1H;
  const int rx = m + leftC + g;
  const int rt1W = (rightC - g) * 58 / 100;
  const int rt2W = rightC - g - rt1W;
  const int rb1W = (rightC - g) * 40 / 100;
  const int rb2W = rightC - g - rb1W;
  push(6, m, zCy, leftC, l1H);
  push(7, m, zCy + l1H + g, leftC, l2H);
  push(8, rx, zCy, rt1W, r1H);
  push(9, rx + rt1W + g, zCy, rt2W, r1H);
  push(10, rx, zCy + r1H + g, rb1W, r2H);
  push(11, rx + rb1W + g, zCy + r1H + g, rb2W, r2H);
}

}  // namespace elink_metro
