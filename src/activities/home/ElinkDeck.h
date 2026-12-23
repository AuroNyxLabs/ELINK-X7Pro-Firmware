#pragma once

// ELINK Offline Deck, Todo & Home Snapshot Store (Storage-Change-Cached, Zero Redundant SD I/O).

#include <ArduinoJson.h>
#include <HalPowerManager.h>
#include <SdPaths.h>
#include <bobo/input.h>
#include <bobo/net_wifi.h>
#include <bobo/storage.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "activities/home/ElinkFsrs.h"
#include "audio/LocalPlayback.h"
#include "components/PlannerUi.h"
#include "reading/CoverJobs.h"
#include "reading/LocalShelfSource.h"
#include "reading/ReadingStats.h"
#include "util/PsramJson.h"

namespace elink_metro {

// ======================== Offline Word Pronunciation ========================
constexpr bobo::svc::OwnerId kVocabAudioOwner = 0xE11A0001u;

inline bool hasWordAudio(int wordId) {
  if (wordId <= 0) return false;
  char path[64];
  snprintf(path, sizeof(path), "/elink/audio/%02d/%04d.mp3", wordId / 100, wordId);
  return bobo::storage::exists(path);
}

inline bool playWordAudio(int wordId) {
  if (wordId <= 0) return false;
  char path[64];
  snprintf(path, sizeof(path), "/elink/audio/%02d/%04d.mp3", wordId / 100, wordId);
  if (!bobo::storage::exists(path)) return false;
  bobo::audio::playback::revokeOwner(kVocabAudioOwner);
  bobo::svc::MediaRef ref = 0;
  bobo::svc::PlaybackId pid = 0;
  if (bobo::audio::playback::grantLocal(kVocabAudioOwner, path, ref) != bobo::svc::Result::Ok) return false;
  return bobo::audio::playback::play(kVocabAudioOwner, &ref, 1, pid) == bobo::svc::Result::Ok;
}

inline void stopWordAudio() { bobo::audio::playback::revokeOwner(kVocabAudioOwner); }

// ======================== Data Models & Navigation ========================
enum class TileId : int8_t {
  None = -1,
  Reading = 0,
  Vocab,
  Todos,
  Shelf,
  Sync,
  Stats,
  Invert,
  Pomodoro,
  Apps,
  Transfer,
  Settings,
  Count
};

enum class ScreenMode : uint8_t { Home = 0, Decks, AnkiStudy, VocabList, Todos };
enum class AnkiPhase : uint8_t { Prompt = 0, Result, Done };

struct TileRect {
  TileId id = TileId::None;
  int x = 0, y = 0, w = 0, h = 0;
  bool black = false;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct WordCard {
  int idx = -1;
  int id = 0;
  std::string word;
  std::string syllables;
  std::string phonetic;
  std::string pos;
  std::string meaning;
  std::string exEn;
  std::string exZh;
  std::string roots;
  std::string memory;

  const std::string& displayWord() const { return syllables.empty() ? word : syllables; }
};

struct StudiedEntry {
  uint16_t idx = 0;
  fsrs::Card card;
};

struct DeckState {
  bool clips = false;
  const char* tsv() const { return clips ? "/elink/decks/reading.tsv" : kTsvPath; }
  const char* cfg() const { return clips ? "/elink/decks/reading.cfg" : kCfgPath; }
  const char* fsrsPath() const { return clips ? "/elink/decks/reading.fsrs" : kFsrsPath; }
  static constexpr const char* kIdxPath = "/elink/decks/ielts_3661.idx";
  static constexpr const char* kTsvPath = "/elink/decks/ielts_3661.tsv";
  static constexpr const char* kFsrsPath = "/elink/decks/ielts_3661.fsrs";
  static constexpr const char* kCfgPath = "/elink/decks/ielts_3661.cfg";

  bool indexLoaded = false;
  std::vector<uint32_t> offsets;
  std::vector<StudiedEntry> studied;
  std::vector<int> sessionRequeue;
  int dailyNewLimit = 20;
  uint32_t todayDay = 0;
  int todayNewDone = 0;
  int extraNewToday = 0;
  int cachedNextIdx = -2;
  std::string cachedNextWord;

  int totalWords() const { return static_cast<int>(offsets.size()); }

  const fsrs::Card* findCard(int idx) const {
    if (idx < 0) return nullptr;
    auto it = std::lower_bound(studied.begin(), studied.end(), static_cast<uint16_t>(idx),
                               [](const StudiedEntry& a, uint16_t k) { return a.idx < k; });
    if (it != studied.end() && it->idx == static_cast<uint16_t>(idx)) return &it->card;
    return nullptr;
  }

  fsrs::Card getCard(int idx) const {
    const fsrs::Card* c = findCard(idx);
    return c ? *c : fsrs::Card{};
  }

  void putCard(int idx, const fsrs::Card& c) {
    if (idx < 0 || idx >= totalWords()) return;
    const uint16_t k = static_cast<uint16_t>(idx);
    auto it = std::lower_bound(studied.begin(), studied.end(), k,
                               [](const StudiedEntry& a, uint16_t v) { return a.idx < v; });
    if (it != studied.end() && it->idx == k) it->card = c;
    else studied.insert(it, StudiedEntry{k, c});
    cachedNextIdx = -2;
  }

  int learnedCount() const { return static_cast<int>(studied.size()); }

  int dueReviewCount(uint32_t now) const {
    int n = 0;
    for (const auto& s : studied)
      if (fsrs::isDueReview(s.card, now)) ++n;
    return n;
  }

  int remainingNewToday() const {
    const int cap = dailyNewLimit + extraNewToday;
    const int leftQuota = std::max(0, cap - todayNewDone);
    const int unlearned = std::max(0, totalWords() - learnedCount());
    return std::min(leftQuota, unlearned);
  }

  int todayRemaining(uint32_t now) const {
    int due = dueReviewCount(now);
    int extraReq = 0;
    for (int idx : sessionRequeue) {
      const fsrs::Card* c = findCard(idx);
      if (!c || !fsrs::isDueReview(*c, now)) ++extraReq;
    }
    return due + extraReq + remainingNewToday();
  }

  int pickNextIdx(uint32_t now, int avoidIdx = -1) const {
    for (int idx : sessionRequeue) {
      if (idx != avoidIdx && idx >= 0 && idx < totalWords()) return idx;
    }
    int bestDue = -1;
    uint32_t bestDueMin = 0xFFFFFFFFu;
    for (const auto& s : studied) {
      if (static_cast<int>(s.idx) == avoidIdx) continue;
      if (fsrs::isDueReview(s.card, now) && s.card.dueMin < bestDueMin) {
        bestDueMin = s.card.dueMin;
        bestDue = static_cast<int>(s.idx);
      }
    }
    if (bestDue >= 0) return bestDue;
    if (remainingNewToday() > 0) {
      for (int i = 0; i < totalWords(); ++i) {
        if (!findCard(i)) return i;
      }
    }
    if (!sessionRequeue.empty()) return sessionRequeue.front();
    return -1;
  }

  void requeueInSession(int idx) {
    sessionRequeue.erase(std::remove(sessionRequeue.begin(), sessionRequeue.end(), idx), sessionRequeue.end());
    sessionRequeue.push_back(idx);
    cachedNextIdx = -2;
  }

  void removeFromRequeue(int idx) {
    sessionRequeue.erase(std::remove(sessionRequeue.begin(), sessionRequeue.end(), idx), sessionRequeue.end());
    cachedNextIdx = -2;
  }
};

struct TodoEntry {
  std::string id;
  std::string title;
  std::string sub;
  bool done = false;
};

struct Snapshot {
  std::string bookTitle;
  std::string bookAuthor;
  std::string bookPath;
  std::string bookCoverBmp;
  std::vector<TodoEntry> todos;
  int todosUndone = 0;
  int readingMinToday = 0;
  int readingMinWeek = 0;
  int readingStreak = 0;
  bool syncBusy = false;
  std::string syncStatus;
  std::string clockText;
  std::string dateText;
  int batteryPct = 100;
  bool charging = false;
  bool wifiOn = false;
  bool powerSaver = false;
  bool inverted = false;
  std::string nextWordPreview;
  uint32_t todosChangeStamp = 0xFFFFFFFFu;
};

inline void trim(std::string& s) {
  while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
  size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
  if (i) s.erase(0, i);
}

inline bool writeAtomic(const char* dir, const char* tmpPath, const char* finalPath, const std::string& content) {
  bobo::storage::ensureDirectoryExists(dir);
  bobo::storage::File f;
  if (!bobo::storage::openFileForWrite("ELINK", tmpPath, f)) return false;
  size_t off = 0;
  bool ok = true;
  while (off < content.size()) {
    const size_t n = f.write(content.data() + off, content.size() - off);
    if (n == 0) { ok = false; break; }
    off += n;
  }
  ok = f.close() && ok;
  if (ok && bobo::storage::replaceFile(tmpPath, finalPath)) return true;
  bobo::storage::remove(tmpPath);
  return false;
}

extern "C" __attribute__((weak)) int elink_box_is_busy(void);
inline bool appendOutboxOp(const char* line) {
  if (elink_box_is_busy && elink_box_is_busy()) return false;
  bobo::storage::ensureDirectoryExists("/elink");
  std::string text;
  if (bobo::storage::exists("/elink/ops_outbox.jsonl")) {
    bobo::storage::File f;
    if (!bobo::storage::openFileForRead("ELINK", "/elink/ops_outbox.jsonl", f)) return false;
    const auto bytes = f.fileSize64();
    f.close();
    if (bytes > 65536 || !bobo::storage::readFileToString("ELINK", "/elink/ops_outbox.jsonl", 65536, text)
        || bytes != text.size()) return false;
  }
  if (!text.empty() && text.back() != '\n') text.push_back('\n');
  text += line;
  text.push_back('\n');
  if (text.size() > 65536) return false;
  return writeAtomic("/elink", "/elink/ops_outbox.jsonl.tmp", "/elink/ops_outbox.jsonl", text);
}

inline void loadDeckCfg(DeckState& dk) {
  const uint32_t today = fsrs::todayYmd();
  if (dk.todayDay != today) {
    dk.todayDay = today;
    dk.todayNewDone = 0;
    dk.extraNewToday = 0;
  }
  if (!bobo::storage::exists(dk.cfg())) return;
  std::string text;
  if (!bobo::storage::readFileToString("ELINK", dk.cfg(), 2048, text)) return;
  uint32_t savedDay = 0;
  int savedNew = 0, savedLimit = 20, savedExtra = 0;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t nl = text.find('\n', pos);
    std::string line = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
    trim(line);
    if (line.rfind("daily_new=", 0) == 0) savedLimit = atoi(line.c_str() + 10);
    else if (line.rfind("today_day=", 0) == 0) savedDay = static_cast<uint32_t>(strtoul(line.c_str() + 10, nullptr, 10));
    else if (line.rfind("today_new_done=", 0) == 0) savedNew = atoi(line.c_str() + 15);
    else if (line.rfind("extra_new=", 0) == 0) savedExtra = atoi(line.c_str() + 10);
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
  if (savedLimit == 20 || savedLimit == 30 || savedLimit == 50) dk.dailyNewLimit = savedLimit;
  if (savedDay == today) {
    dk.todayNewDone = std::max(0, savedNew);
    dk.extraNewToday = std::max(0, savedExtra);
  }
}

inline void saveDeckCfg(const DeckState& dk) {
  char buf[160];
  snprintf(buf, sizeof(buf), "daily_new=%d\ntoday_day=%lu\ntoday_new_done=%d\nextra_new=%d\n",
           dk.dailyNewLimit, static_cast<unsigned long>(dk.todayDay), dk.todayNewDone, dk.extraNewToday);
  writeAtomic("/elink/decks", (std::string(dk.cfg()) + ".tmp").c_str(), dk.cfg(), buf);
}

inline void loadDeckFsrs(DeckState& dk) {
  dk.studied.clear();
  if (!bobo::storage::exists(dk.fsrsPath())) return;
  std::string text;
  if (!bobo::storage::readFileToString("ELINK", dk.fsrsPath(), 256 * 1024, text)) return;
  size_t pos = 0;
  while (pos < text.size()) {
    size_t nl = text.find('\n', pos);
    std::string line = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
    trim(line);
    if (!line.empty()) {
      unsigned idx = 0, st = 0, step = 0, reps = 0, lapses = 0;
      unsigned long due = 0, last = 0;
      double stab = 0.0, diff = 0.0;
      if (sscanf(line.c_str(), "%u\t%u\t%u\t%u\t%u\t%lf\t%lf\t%lu\t%lu",
                 &idx, &st, &step, &reps, &lapses, &stab, &diff, &due, &last) >= 8) {
        if (static_cast<int>(idx) < dk.totalWords()) {
          fsrs::Card c;
          c.state = static_cast<uint8_t>(st);
          c.step = static_cast<uint8_t>(step);
          c.reps = reps;
          c.lapses = lapses;
          c.stability = stab;
          c.difficulty = diff;
          c.dueMin = static_cast<uint32_t>(due);
          c.lastMin = static_cast<uint32_t>(last);
          dk.putCard(static_cast<int>(idx), c);
        }
      }
    }
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
}

inline void saveDeckFsrs(const DeckState& dk) {
  std::string out;
  out.reserve(dk.studied.size() * 64);
  char line[160];
  for (const auto& s : dk.studied) {
    snprintf(line, sizeof(line), "%u\t%u\t%u\t%u\t%u\t%.4f\t%.4f\t%lu\t%lu\n",
             static_cast<unsigned>(s.idx), s.card.state, s.card.step, static_cast<unsigned>(s.card.reps),
             static_cast<unsigned>(s.card.lapses), s.card.stability, s.card.difficulty,
             static_cast<unsigned long>(s.card.dueMin), static_cast<unsigned long>(s.card.lastMin));
    out += line;
  }
  writeAtomic("/elink/decks", (std::string(dk.fsrsPath()) + ".tmp").c_str(), dk.fsrsPath(), out);
}

inline bool loadDeckIndex(DeckState& dk) {
  if (dk.indexLoaded && !dk.offsets.empty()) return true;
  dk.offsets.clear();
  if (dk.clips) {
    bobo::storage::File in;
    if (!bobo::storage::openFileForRead("ELINK", dk.tsv(), in)) return false;
    char chunk[1024];
    uint32_t pos = 0, start = 0;
    while (pos < in.fileSize64()) {
      const int n = in.read(chunk, sizeof(chunk));
      if (n <= 0) { dk.offsets.clear(); return false; }
      for (int i = 0; i < n; ++i, ++pos) {
        if (chunk[i] == '\n') {
          dk.offsets.push_back(start);
          start = pos + 1;
        }
      }
    }
    in.close();
    dk.indexLoaded = true;
    loadDeckCfg(dk);
    loadDeckFsrs(dk);
    return true;
  }
  if (!bobo::storage::exists(DeckState::kIdxPath)) return false;
  bobo::storage::File f;
  if (!bobo::storage::openFileForRead("ELINK", DeckState::kIdxPath, f)) return false;
  uint8_t hdr[12] = {};
  if (f.read(hdr, 12) != 12 || memcmp(hdr, "ELDX", 4) != 0) { f.close(); return false; }
  uint32_t ver = 0, count = 0;
  memcpy(&ver, hdr + 4, 4);
  memcpy(&count, hdr + 8, 4);
  if (ver != 1 || count == 0 || count > 20000) { f.close(); return false; }
  dk.offsets.resize(count);
  const size_t want = count * sizeof(uint32_t);
  const int got = f.read(dk.offsets.data(), want);
  f.close();
  if (got != static_cast<int>(want)) { dk.offsets.clear(); return false; }
  dk.indexLoaded = true;
  loadDeckCfg(dk);
  loadDeckFsrs(dk);
  return true;
}

inline bool loadCardByIdx(const DeckState& dk, int idx, WordCard& out) {
  out = WordCard{};
  if (idx < 0 || idx >= dk.totalWords()) return false;
  bobo::storage::File f;
  if (!bobo::storage::openFileForRead("ELINK", dk.tsv(), f)) return false;
  if (!f.seek(dk.offsets[idx])) { f.close(); return false; }
  char buf[3072];
  const int n = f.read(buf, sizeof(buf) - 1);
  f.close();
  if (n <= 0) return false;
  buf[n] = '\0';
  char* nl = strchr(buf, '\n');
  if (nl) *nl = '\0';
  const size_t len = strlen(buf);
  if (len > 0 && buf[len - 1] == '\r') buf[len - 1] = '\0';

  std::string line(buf);
  std::string cols[10];
  size_t start = 0;
  for (int c = 0; c < 10; ++c) {
    const size_t tab = line.find('\t', start);
    if (tab == std::string::npos) {
      cols[c] = line.substr(start);
      break;
    }
    cols[c] = line.substr(start, tab - start);
    start = tab + 1;
  }
  out.idx = idx;
  out.id = dk.clips ? 0 : atoi(cols[0].c_str());
  out.word = std::move(cols[1]);
  out.phonetic = std::move(cols[2]);
  out.pos = std::move(cols[3]);
  out.meaning = std::move(cols[4]);
  out.exEn = std::move(cols[5]);
  out.exZh = std::move(cols[6]);
  out.roots = std::move(cols[7]);
  out.memory = std::move(cols[8]);
  out.syllables = std::move(cols[9]);
  trim(out.syllables);
  return !out.word.empty();
}

inline void loadDoneSet(std::vector<std::string>& doneIds) {
  doneIds.clear();
  std::string text;
  if (bobo::storage::exists("/elink/todos_done.dat")) {
    bobo::storage::readFileToString("ELINK", "/elink/todos_done.dat", 32 * 1024, text);
  }
  size_t pos = 0;
  while (pos < text.size()) {
    size_t nl = text.find('\n', pos);
    std::string line = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
    trim(line);
    if (!line.empty()) doneIds.push_back(std::move(line));
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
}

inline void saveDoneSet(const std::vector<TodoEntry>& todos) {
  std::string out;
  for (const auto& t : todos) {
    if (t.done) out += (t.id.empty() ? t.title : t.id) + "\n";
  }
  writeAtomic("/elink", "/elink/todos_done.dat.tmp", "/elink/todos_done.dat", out);
}

inline void loadTodos(std::vector<TodoEntry>& out) {
  out.clear();
  if (!bobo::storage::exists("/elink/today.json")) return;
  std::vector<std::string> doneIds;
  loadDoneSet(doneIds);
  auto isDone = [&](const std::string& key) {
    return std::find(doneIds.begin(), doneIds.end(), key) != doneIds.end();
  };
  std::string text;
  if (!bobo::storage::readFileToString("ELINK", "/elink/today.json", 128 * 1024, text)) return;
  JsonDocument doc(psramJson());
  if (!deserializeJson(doc, text)) {
    JsonArrayConst arr = doc["items"].as<JsonArrayConst>();
    if (arr.isNull()) arr = doc.as<JsonArrayConst>();
    for (JsonVariantConst v : arr) {
      if (out.size() >= 100) break;
      TodoEntry e;
      e.id = v["id"] | "";
      e.title = v["title"] | (v["text"] | "");
      const char* due = v["due"] | (v["due_at"] | (v["time"] | ""));
      if (due && due[0]) e.sub = due;
      const char* st = v["status"] | "";
      const bool statusDone = (strcmp(st, "done") == 0 || strcmp(st, "completed") == 0);
      e.done = (v["done"] | false) || statusDone || isDone(e.id.empty() ? e.title : e.id);
      if (!e.title.empty()) out.push_back(std::move(e));
    }
  }
}

inline Rect readingCoverRect(int screenW, int screenH) {
  const int m = 18;
  const int g = 14;
  const int colW = screenW - 2 * m;
  const int top = 96;
  const int bottom = screenH - 22;
  const int usableH = bottom - top;
  const int zAh = usableH * 43 / 100;
  const int leftA = (colW - g) * 53 / 100;
  const int footerH = 82;
  const int coverH = zAh - footerH;
  return Rect{m + 2, top + 2, leftA - 4, coverH - 2};
}

inline std::string resolveBookCoverBmp(const RecentBook& bk, int coverW, int coverH) {
  if (!bk.path.empty()) {
    if (coverW > 0 && coverH > 0) {
      const std::string sized = covers::CoverJobs::cachedPath(covers::Request{bk.path, coverW, coverH});
      if (!sized.empty()) return sized;
    }
    const std::string legacy = reading::LocalShelfSource::coverPathFor(bk.path);
    if (!legacy.empty() && bobo::storage::exists(legacy.c_str())) return legacy;
    const std::string cacheDir = sdpaths::epubCacheDir(bk.path);
    const std::string c1 = cacheDir + "/cover.bmp";
    if (bobo::storage::exists(c1.c_str())) return c1;
  }
  if (!bk.coverBmpPath.empty() && bobo::storage::exists(bk.coverBmpPath.c_str())) return bk.coverBmpPath;
  return "";
}

inline void refreshLiveStatus(Snapshot& s) {
  s.batteryPct = powerManager.getBatteryPercentage();
  s.charging = powerManager.isCharging();
  s.wifiOn = bobo::net::wifi::connected();
  s.powerSaver = SETTINGS.powerSaver != 0;
  s.inverted = SETTINGS.screenInverted != 0;

  const std::time_t nowT = std::time(nullptr);
  struct tm tmv {};
  if (nowT > 1700000000 && localtime_r(&nowT, &tmv)) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
    s.clockText = buf;
    snprintf(buf, sizeof(buf), "%d月%d日", tmv.tm_mon + 1, tmv.tm_mday);
    s.dateText = buf;
  } else {
    s.clockText = "--:--";
    s.dateText = "ELINK";
  }
}

inline void loadSnapshot(Snapshot& s, DeckState& dk, bool busy, const char* statusText, int coverW = 332,
                         int coverH = 388) {
  const uint32_t stamp = bobo::storage::changeCount();
  const auto& books = RECENT_BOOKS.getBooks();
  if (!books.empty()) {
    const bool bookChanged = (s.bookPath != books.front().path || s.bookTitle != books.front().title);
    s.bookTitle = books.front().title;
    s.bookAuthor = books.front().author;
    s.bookPath = books.front().path;
    if (bookChanged || s.bookCoverBmp.empty() || s.todosChangeStamp != stamp) {
      s.bookCoverBmp = resolveBookCoverBmp(books.front(), coverW, coverH);
    }
  } else {
    s.bookTitle.clear();
    s.bookAuthor.clear();
    s.bookPath.clear();
    s.bookCoverBmp.clear();
  }

  loadDeckIndex(dk);
  if (s.todosChangeStamp != stamp) {
    loadTodos(s.todos);
    s.todosChangeStamp = stamp;
  }
  s.todosUndone = 0;
  for (const auto& t : s.todos)
    if (!t.done) ++s.todosUndone;

  const uint32_t now = fsrs::nowMin();
  const int nextIdx = dk.pickNextIdx(now);
  if (nextIdx != dk.cachedNextIdx) {
    dk.cachedNextIdx = nextIdx;
    dk.cachedNextWord.clear();
    if (nextIdx >= 0) {
      WordCard preview;
      if (loadCardByIdx(dk, nextIdx, preview)) dk.cachedNextWord = preview.displayWord();
    }
  }
  s.nextWordPreview = dk.cachedNextWord;

  const auto rs = readingstats::summary();
  s.readingMinToday = rs.clockValid ? static_cast<int>(rs.today / 60) : 0;
  s.readingMinWeek = rs.clockValid ? static_cast<int>(rs.week / 60) : 0;
  s.readingStreak = rs.clockValid ? rs.streak : 0;
  s.syncBusy = busy;
  s.syncStatus = (statusText && statusText[0]) ? statusText : "默认离线";
  refreshLiveStatus(s);
}

}  // namespace elink_metro
