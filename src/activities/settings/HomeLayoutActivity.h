#pragma once

// ELINK In-Device Home Metro Tile Layout Editor (Settings > Display > Home > 首页磁贴布局)
//
// Allows readers and developers to directly customize the Windows Phone Metro Home on-device:
//   - Enable / disable optional modules & installed third-party Lua/ELF apps (bounded 5..12 tiles)
//   - Reorder tiles up / down (earlier tiles get larger Metro slots)
//   - Toggle Black / White Yin-Yang tile polarity independently for every tile
//   - Switch between Public Reader (8 tiles) and Full ELINK (11 tiles) presets
//   - Persists atomically to human-editable JSON `/elink/home_layout.json`.

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <bobo/storage.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "MappedInputManager.h"
#include "activities/Activity.h"
#include "activities/home/ElinkHomeLayout.h"
#include "activities/home/ElinkMetroHome.h"
#include "apps/AppRegistry.h"
#include "components/UITheme.h"
#include "fontIds.h"

class HomeLayoutActivity final : public Activity {
 public:
  HomeLayoutActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("HomeLayout", renderer, mappedInput) {}

  void onEnter() override {
    Activity::onEnter();
    auto& store = elink_metro::homeLayoutStore();
    store.reload(true);
    draft_ = store.tiles;
    rebuildRows();
    page_ = 0;
    notice_.clear();
    requestUpdate();
  }

  void loop() override {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      saveAndFinish();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Up) && page_ > 0) {
      --page_;
      notice_.clear();
      requestUpdate();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Down) && page_ + 1 < totalPages_) {
      ++page_;
      notice_.clear();
      requestUpdate();
      return;
    }

    int tx = 0, ty = 0;
    if (!mappedInput.wasScreenTapped(tx, ty)) return;

    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    const auto& m = UITheme::getInstance().getMetrics();
    const int headerBottom = m.topPadding + m.headerHeight;

    // Header back button
    if (ty < headerBottom && tx < 160) {
      saveAndFinish();
      return;
    }

    // Bottom preset & done bar
    const int actionBarY = h - 96;
    if (ty >= actionBarY) {
      const int third = w / 3;
      if (tx < third) {
        draft_ = elink_metro::makePublicDefaultLayout();
        commitDraft("已切换：精简阅读（8 块）");
      } else if (tx < third * 2) {
        draft_ = elink_metro::makeFullElinkLayout();
        commitDraft("已切换：全功能布局（11 块）");
      } else {
        saveAndFinish();
      }
      return;
    }

    // Pagination bar (immediately above bottom action bar)
    const int pagerY = actionBarY - 64;
    if (ty >= pagerY && ty < actionBarY) {
      if (totalPages_ > 1) {
        if (tx < w / 2 && page_ > 0) {
          --page_;
          notice_.clear();
          requestUpdate();
        } else if (tx >= w / 2 && page_ + 1 < totalPages_) {
          ++page_;
          notice_.clear();
          requestUpdate();
        }
      }
      return;
    }

    // Row hit testing
    const int listTop = headerBottom + 66;
    const int rowH = 104;
    if (ty < listTop || ty >= pagerY) return;
    const int perPage = std::max(1, (pagerY - listTop) / rowH);
    const int rowOffset = (ty - listTop) / rowH;
    const int idx = page_ * perPage + rowOffset;
    if (idx < 0 || idx >= static_cast<int>(rows_.size())) return;

    const RowItem& item = rows_[idx];
    if (item.enabled) {
      const int pos = item.enabledIdx;
      // Right-hand buttons layout (right-aligned at w - 18):
      // [黑/白] (w=78), [↑] (w=62), [↓] (w=62) with 10px gaps
      const int downX = w - 18 - 62;
      const int upX = downX - 10 - 62;
      const int colorX = upX - 10 - 78;

      if (tx >= downX && tx < w - 12) {
        if (pos >= 1 && pos + 1 < static_cast<int>(draft_.size())) {
          std::swap(draft_[pos], draft_[pos + 1]);
          commitDraft("已下移顺序");
        }
        return;
      }
      if (tx >= upX && tx < downX) {
        if (pos >= 2 && pos < static_cast<int>(draft_.size())) {
          std::swap(draft_[pos], draft_[pos - 1]);
          commitDraft("已上移顺序");
        }
        return;
      }
      if (tx >= colorX && tx < upX) {
        if (pos >= 0 && pos < static_cast<int>(draft_.size())) {
          draft_[pos].black = !draft_[pos].black;
          commitDraft(draft_[pos].black ? "已切换为黑底白字" : "已切换为白底黑字");
        }
        return;
      }

      // Tapping left side toggles enabled off (unless core pinned or at min bound)
      if (item.corePinned) {
        notice_ = item.id == "reading" ? "正在阅读固定在首位，仅可调黑白" : "核心方块不可移除，可调顺序与黑白";
        requestUpdate();
        return;
      }
      if (static_cast<int>(draft_.size()) <= elink_metro::kMinHomeTiles) {
        char msg[64];
        snprintf(msg, sizeof(msg), "首页最少保留 %d 块方块", elink_metro::kMinHomeTiles);
        notice_ = msg;
        requestUpdate();
        return;
      }
      draft_.erase(draft_.begin() + pos);
      commitDraft("已移出首页");
    } else {
      // Disabled tile: tap anywhere on row to add to Home
      if (static_cast<int>(draft_.size()) >= elink_metro::kMaxHomeTiles) {
        char msg[64];
        snprintf(msg, sizeof(msg), "首页最多 %d 块，请先取消其他方块", elink_metro::kMaxHomeTiles);
        notice_ = msg;
        requestUpdate();
        return;
      }
      draft_.push_back({item.id, item.defaultBlack, ""});
      commitDraft("已添加到首页");
    }
  }

  void render(RenderLock&&) override {
    const int w = renderer.getScreenWidth();
    const int h = renderer.getScreenHeight();
    const auto& m = UITheme::getInstance().getMetrics();
    const int headerBottom = m.topPadding + m.headerHeight;
    renderer.clearScreen();

    GUI.drawHeader(renderer, Rect{0, m.topPadding, w, m.headerHeight}, "首页方块布局", nullptr, true);

    // Sub-header status line
    const int subY = headerBottom + 10;
    char summary[96];
    if (!notice_.empty()) {
      snprintf(summary, sizeof(summary), "%s", notice_.c_str());
    } else {
      snprintf(summary, sizeof(summary), "已选 %d 块（限 %d–%d 块）· 靠前位置面积更大",
               static_cast<int>(draft_.size()), elink_metro::kMinHomeTiles, elink_metro::kMaxHomeTiles);
    }
    elink_metro::drawClipped(renderer, SMALL_FONT_ID, 20, subY + 8, w - 40, summary, true);
    renderer.fillRect(18, headerBottom + 56, w - 36, 2, true);

    const int actionBarY = h - 96;
    const int pagerY = actionBarY - 64;
    const int listTop = headerBottom + 66;
    const int rowH = 104;
    const int perPage = std::max(1, (pagerY - listTop) / rowH);
    totalPages_ = std::max(1, (static_cast<int>(rows_.size()) + perPage - 1) / perPage);
    page_ = std::clamp(page_, 0, totalPages_ - 1);

    const int downX = w - 18 - 62;
    const int upX = downX - 10 - 62;
    const int colorX = upX - 10 - 78;

    const int start = page_ * perPage;
    for (int i = 0; i < perPage && start + i < static_cast<int>(rows_.size()); ++i) {
      const RowItem& item = rows_[start + i];
      const int ry = listTop + i * rowH;

      // Left checkbox / add badge
      const int boxX = 20;
      const int boxY = ry + 26;
      const int boxS = 44;
      if (item.enabled) {
        if (item.corePinned) {
          renderer.fillRoundedRect(boxX, boxY, boxS, boxS, 8, Color::Black);
          const char* mark = "固";
          const int mw = renderer.getTextWidth(SMALL_FONT_ID, mark);
          const int mh = renderer.getLineHeight(SMALL_FONT_ID);
          renderer.drawText(SMALL_FONT_ID, boxX + (boxS - mw) / 2, boxY + (boxS - mh) / 2 - 1, mark, false);
        } else {
          renderer.fillRoundedRect(boxX, boxY, boxS, boxS, 8, Color::Black);
          // Crisp checkmark inside solid black box
          renderer.drawLine(boxX + 11, boxY + 23, boxX + 19, boxY + 32, 3, false);
          renderer.drawLine(boxX + 19, boxY + 32, boxX + 34, boxY + 13, 3, false);
        }
      } else {
        renderer.drawRoundedRect(boxX, boxY, boxS, boxS, 2, 8, true);
        // Plus sign
        renderer.fillRect(boxX + 13, boxY + 20, 18, 4, true);
        renderer.fillRect(boxX + 20, boxY + 13, 4, 18, true);
      }

      // Label + subtitle
      const int textX = boxX + boxS + 16;
      const int textMaxW = (item.enabled ? (colorX - 10) : (w - 130)) - textX;
      char titleBuf[80];
      if (item.enabled) {
        snprintf(titleBuf, sizeof(titleBuf), "%d. %s", item.enabledIdx + 1, item.label.c_str());
      } else {
        snprintf(titleBuf, sizeof(titleBuf), "%s", item.label.c_str());
      }
      elink_metro::drawClipped(renderer, UI_12_FONT_ID, textX, ry + 14, textMaxW, titleBuf, true, EpdFontFamily::BOLD);
      elink_metro::drawClipped(renderer, SMALL_FONT_ID, textX, ry + 58, textMaxW, item.sub.c_str(), true);

      // Right controls
      if (item.enabled) {
        const int btnY = ry + 22;
        const int btnH = 54;
        elink_metro::drawPillButton(renderer, colorX, btnY, 78, btnH, 10, SMALL_FONT_ID,
                                    item.black ? "黑底" : "白底", item.black);
        if (item.enabledIdx >= 2) {
          elink_metro::drawPillButton(renderer, upX, btnY, 62, btnH, 10, SMALL_FONT_ID, "上", false);
        }
        if (item.enabledIdx >= 1 && item.enabledIdx + 1 < static_cast<int>(draft_.size())) {
          elink_metro::drawPillButton(renderer, downX, btnY, 62, btnH, 10, SMALL_FONT_ID, "下", false);
        }
      } else {
        const bool full = static_cast<int>(draft_.size()) >= elink_metro::kMaxHomeTiles;
        elink_metro::drawPillButton(renderer, w - 18 - 100, ry + 22, 100, 54, 10, SMALL_FONT_ID,
                                    full ? "已满" : "+ 添加", false);
      }

      renderer.fillRect(20, ry + rowH - 2, w - 40, 1, true);
    }

    // Pagination bar
    if (totalPages_ > 1) {
      char pbuf[48];
      snprintf(pbuf, sizeof(pbuf), "第 %d / %d 页", page_ + 1, totalPages_);
      renderer.drawText(UI_10_FONT_ID, (w - renderer.getTextWidth(UI_10_FONT_ID, pbuf)) / 2, pagerY + 14, pbuf, true);
      if (page_ > 0) renderer.drawText(UI_10_FONT_ID, 24, pagerY + 14, "< 上页", true);
      if (page_ + 1 < totalPages_) {
        const char* nxt = "下页 >";
        renderer.drawText(UI_10_FONT_ID, w - 24 - renderer.getTextWidth(UI_10_FONT_ID, nxt), pagerY + 14, nxt, true);
      }
    }

    // Bottom preset & save bar
    renderer.fillRect(18, actionBarY - 6, w - 36, 2, true);
    const int btnW = (w - 36 - 24) / 3;
    const int btnY = actionBarY + 10;
    const int btnH = 68;
    elink_metro::drawPillButton(renderer, 18, btnY, btnW, btnH, 12, UI_10_FONT_ID, "精简 8块", false);
    elink_metro::drawPillButton(renderer, 18 + btnW + 12, btnY, btnW, btnH, 12, UI_10_FONT_ID, "全功能 11块", false);
    elink_metro::drawPillButton(renderer, 18 + (btnW + 12) * 2, btnY, btnW, btnH, 12, UI_10_FONT_ID, "完成", true,
                                EpdFontFamily::BOLD);

    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }

 private:
  struct RowItem {
    std::string id;
    std::string label;
    std::string sub;
    bool enabled = false;
    bool black = false;
    bool defaultBlack = false;
    bool corePinned = false;
    int enabledIdx = -1;
  };

  void rebuildRows() {
    rows_.clear();
    elink_metro::normalizeHomeLayout(draft_);

    auto isEnabled = [&](const std::string& id) {
      return std::any_of(draft_.begin(), draft_.end(), [&](const elink_metro::HomeTileSpec& s) { return s.id == id; });
    };

    // 1. Enabled tiles in exact Metro slot order
    for (int i = 0; i < static_cast<int>(draft_.size()); ++i) {
      const auto& s = draft_[i];
      const auto* meta = elink_metro::findBuiltinTile(s.id);
      RowItem r;
      r.id = s.id;
      r.label = elink_metro::resolveTileLabel(s);
      r.enabled = true;
      r.black = s.black;
      r.defaultBlack = meta ? meta->defaultBlack : false;
      r.corePinned = meta ? meta->corePinned : false;
      r.enabledIdx = i;
      if (meta) {
        r.sub = meta->desc;
      } else if (elink_metro::isAppTileId(s.id)) {
        r.sub = "已安装第三方应用 · " + elink_metro::appSlugFromTileId(s.id);
      } else {
        r.sub = "自定义方块";
      }
      rows_.push_back(std::move(r));
    }

    // 2. Disabled built-in tiles
    int catCount = 0;
    const auto* cat = elink_metro::builtinTileCatalog(catCount);
    for (int i = 0; i < catCount; ++i) {
      if (isEnabled(cat[i].id)) continue;
      RowItem r;
      r.id = cat[i].id;
      r.label = cat[i].label;
      r.sub = cat[i].desc;
      r.enabled = false;
      r.black = cat[i].defaultBlack;
      r.defaultBlack = cat[i].defaultBlack;
      r.corePinned = cat[i].corePinned;
      rows_.push_back(std::move(r));
    }

    // 3. Installed third-party Lua / ELF apps from apps::registry()
    for (const apps::AppInfo& app : apps::registry().list()) {
      if (!app.installed() || !app.runnable() || app.id.empty()) continue;
      const std::string tileId = "app:" + app.id;
      if (isEnabled(tileId)) continue;
      RowItem r;
      r.id = tileId;
      const char* lbl = app.label();
      r.label = (lbl && lbl[0]) ? lbl : (app.name.empty() ? app.id : app.name);
      r.sub = std::string(app.light() ? "Lua 轻应用 · " : "原生应用 · ") + app.id;
      r.enabled = false;
      r.black = false;
      r.defaultBlack = false;
      rows_.push_back(std::move(r));
    }
  }

  void commitDraft(const char* msg) {
    auto& store = elink_metro::homeLayoutStore();
    store.tiles = draft_;
    store.save();
    draft_ = store.tiles;
    rebuildRows();
    notice_ = msg ? msg : "";
    requestUpdate();
  }

  void saveAndFinish() {
    auto& store = elink_metro::homeLayoutStore();
    store.tiles = draft_;
    store.save();
    finish();
  }

  std::vector<elink_metro::HomeTileSpec> draft_;
  std::vector<RowItem> rows_;
  std::string notice_;
  int page_ = 0;
  int totalPages_ = 1;
};
