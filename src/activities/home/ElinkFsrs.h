#pragma once

// ELINK FSRS-5 Spaced Repetition Scheduler (Pure Logic — Zero UI/Storage Dependencies).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>

namespace elink_metro::fsrs {

enum State : uint8_t { New = 0, Learning = 1, Review = 2, Relearning = 3 };
enum Rating : uint8_t { Again = 1, Hard = 2, Good = 3, Easy = 4 };

struct Card {
  uint8_t state = New;
  uint8_t step = 0;
  uint32_t reps = 0;
  uint32_t lapses = 0;
  double stability = 0.0;
  double difficulty = 0.0;
  uint32_t dueMin = 0;
  uint32_t lastMin = 0;
};

constexpr double kW[19] = {0.40255, 1.18385, 3.173,   15.69105, 7.1949, 0.5345, 1.4604,  0.0046,
                           1.54575, 0.1192,  1.01925, 1.9395,   0.11,   0.29605, 2.2698, 0.2315,
                           2.9898,  0.51655, 0.6621};
constexpr double kDecay = -0.5;
constexpr double kFactor = 19.0 / 81.0;
constexpr double kDesiredR = 0.9;
constexpr uint32_t kLearnSteps[2] = {1u, 10u};
constexpr uint32_t kRelearnStep = 10u;

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
inline double d0Raw(uint8_t g) { return kW[4] - std::exp(kW[5] * (double)(g - 1)) + 1.0; }
inline double initD(uint8_t g) { return clampd(d0Raw(g), 1.0, 10.0); }
inline double initS(uint8_t g) { return kW[(g >= 1 && g <= 4 ? g : 3) - 1]; }

inline double nextD(double d, uint8_t g) {
  const double delta = -kW[6] * (double)(g - 3);
  const double n = d + delta * (10.0 - d) / 9.0;
  return clampd(kW[7] * d0Raw(Easy) + (1.0 - kW[7]) * n, 1.0, 10.0);
}

inline double retrievability(double s, uint32_t elapsedDays) {
  return s <= 0.0 ? 0.0 : std::pow(1.0 + kFactor * (double)elapsedDays / s, kDecay);
}

inline double intervalDays(double s) {
  if (s <= 0.0) return 1.0;
  const double iv = s / kFactor * (std::pow(kDesiredR, 1.0 / kDecay) - 1.0);
  return clampd(iv, 1.0, 36500.0);
}

inline double nextS(double d, double s, double r, uint8_t g) {
  if (g == Again) {
    const double f = kW[11] * std::pow(d, -kW[12]) * (std::pow(s + 1.0, kW[13]) - 1.0) * std::exp(kW[14] * (1.0 - r));
    return clampd(f, 0.01, s);
  }
  double inc = std::exp(kW[8]) * (11.0 - d) * std::pow(s, -kW[9]) * (std::exp(kW[10] * (1.0 - r)) - 1.0);
  if (g == Hard) inc *= kW[15];
  if (g == Easy) inc *= kW[16];
  return s * (1.0 + (inc > 0.0 ? inc : 0.0));
}

inline double shortS(double s, uint8_t g) { return s * std::exp(kW[17] * ((double)g - 3.0 + kW[18])); }

inline uint32_t nowMin() {
  const std::time_t now = std::time(nullptr);
  return now > 1700000000 ? static_cast<uint32_t>(now / 60) : 100000u;
}

inline uint32_t todayYmd() {
  const std::time_t now = std::time(nullptr);
  struct tm tmv {};
  if (now > 1700000000 && localtime_r(&now, &tmv)) {
    return static_cast<uint32_t>((tmv.tm_year + 1900) * 10000 + (tmv.tm_mon + 1) * 100 + tmv.tm_mday);
  }
  return 20261222u;
}

inline bool isDueReview(const Card& c, uint32_t now) { return c.state != New && c.dueMin <= now; }

inline Card review(const Card& in, uint8_t g, uint32_t now, uint32_t& outDeltaMin) {
  Card w = in;
  if (g < Again || g > Easy) g = Good;
  const uint32_t elapsed = (w.state != New && w.lastMin > 0 && now > w.lastMin) ? ((now - w.lastMin) / 1440u) : 0u;
  double s = w.stability, d = w.difficulty;
  if (w.state == New) {
    s = initS(g);
    d = initD(g);
    w.reps = 1;
    if (g == Again) {
      w.state = Learning; w.step = 0; outDeltaMin = kLearnSteps[0];
    } else if (g == Hard) {
      w.state = Learning; w.step = 0; outDeltaMin = (kLearnSteps[0] + kLearnSteps[1] + 1u) / 2u;
    } else if (g == Good) {
      w.state = Learning; w.step = 1; outDeltaMin = kLearnSteps[1];
    } else {
      w.state = Review; w.step = 0; outDeltaMin = static_cast<uint32_t>(intervalDays(s) * 1440.0 + 0.5);
    }
  } else {
    w.reps += 1;
    const double r = retrievability(s, elapsed);
    s = elapsed < 1u ? shortS(s, g) : nextS(d, s, r, g);
    d = nextD(d, g);
    if (w.state == Review) {
      if (g == Again) {
        w.lapses += 1; w.state = Relearning; w.step = 0; outDeltaMin = kRelearnStep;
      } else {
        w.state = Review; outDeltaMin = static_cast<uint32_t>(intervalDays(s) * 1440.0 + 0.5);
      }
    } else {
      if (g == Again) {
        w.step = 0; outDeltaMin = (w.state == Relearning ? kRelearnStep : kLearnSteps[0]);
      } else if (g == Hard) {
        outDeltaMin = w.state == Relearning ? 15u : (w.step == 0 ? 6u : 10u);
      } else if (g == Good) {
        if (w.state == Learning && w.step == 0) {
          w.step = 1; outDeltaMin = kLearnSteps[1];
        } else {
          w.state = Review; w.step = 0; outDeltaMin = static_cast<uint32_t>(intervalDays(s) * 1440.0 + 0.5);
        }
      } else {
        w.state = Review; w.step = 0; outDeltaMin = static_cast<uint32_t>(intervalDays(s) * 1440.0 + 0.5);
      }
    }
  }
  w.stability = s;
  w.difficulty = d;
  w.lastMin = now;
  w.dueMin = now + outDeltaMin;
  return w;
}

inline void formatIntervalZh(uint32_t deltaMin, char* buf, size_t cap) {
  if (deltaMin < 60u) snprintf(buf, cap, "%u 分钟", static_cast<unsigned>(std::max<uint32_t>(1u, deltaMin)));
  else if (deltaMin < 1440u) snprintf(buf, cap, "%u 小时", static_cast<unsigned>((deltaMin + 30u) / 60u));
  else if (deltaMin < 43200u) snprintf(buf, cap, "%u 天", static_cast<unsigned>((deltaMin + 720u) / 1440u));
  else snprintf(buf, cap, "%u 月", static_cast<unsigned>((deltaMin + 21600u) / 43200u));
}

}  // namespace elink_metro::fsrs
