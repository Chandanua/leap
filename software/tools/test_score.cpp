// Laptop test for the algorithm (no ESP32 needed).
//   g++ -std=c++17 -I firmware/pond_unit tools/test_score.cpp -o test_score && ./test_score
// Also writes tools/cases.txt so tools/test_web_algo.js can check the web app uses the same rules.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include "danger_score.h"
#include "predictor.h"

static int fails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } else printf("ok:   %s\n", msg); } while (0)

ScoreInputs base() { ScoreInputs i{}; i.minuteOfDay = 12 * 60; i.topOk = i.bottomOk = true; i.waterTop = 25; i.waterBottom = 25; return i; }

int main(int argc, char** argv) {
  // ---- 1. single rules ----
  { auto i = base(); CHECK(computeScore(i).score == 0, "calm noon day = 0"); }
  { auto i = base(); i.dark = true; CHECK(computeScore(i).score == 2, "dark = +2"); }
  { auto i = base(); i.minuteOfDay = 3 * 60; CHECK(computeScore(i).score == 2, "3 am = +2"); }
  { auto i = base(); i.minuteOfDay = 6 * 60; CHECK(computeScore(i).score == 0, "6:00 am exactly is no longer pre-dawn"); }
  { auto i = base(); i.waterTop = 30.5; i.waterBottom = 29; CHECK(computeScore(i).score == 2, "water > 30 = +2 (gap 1.5 no layer point)"); }
  { auto i = base(); i.waterTop = 28; i.waterBottom = 28; CHECK(computeScore(i).score == 1, "water 28 = +1"); }
  { auto i = base(); i.waterTop = 29; i.waterBottom = 26.5; CHECK(computeScore(i).score == 2, "warm + layer gap 2.5 = 2"); }
  { auto i = base(); i.topOk = false; i.waterTop = NAN; i.waterBottom = 31; CHECK(computeScore(i).score == 2, "only bottom probe works, 31 C = +2"); }
  { auto i = base(); i.topOk = i.bottomOk = false; CHECK(computeScore(i).score == 0, "no probes in daytime = 0 (no fake points)"); }
  { auto i = base(); i.cloudyDay = i.lowLevel = i.phFalling = i.faultAtNight = true; CHECK(computeScore(i).score == 4, "cloudy+low+pH+fault = 4"); }
  { auto i = base(); i.dark = true; i.minuteOfDay = 150; i.waterTop = 31; i.waterBottom = 28; i.cloudyDay = i.lowLevel = i.phFalling = i.faultAtNight = true;
    CHECK(computeScore(i).score == 10, "everything bad is capped at 10"); }
  CHECK(levelForScore(3) == LVL_GREEN && levelForScore(4) == LVL_YELLOW && levelForScore(6) == LVL_YELLOW && levelForScore(7) == LVL_RED, "levels 0-3 / 4-6 / 7+");

  // ---- 2. trend + prediction ----
  { Trend<30> t; for (int k = 0; k < 30; k++) t.add(30.0f + 0.05f * k);
    CHECK(fabs(t.slope() - 0.05f) < 1e-4, "slope of a rising line is found");
    CHECK(fabs(t.project(60, 3) - (31.45f + 3.0f)) < 1e-3, "projection is capped at +3 C"); }
  { Trend<30> t; t.add(1); t.add(2); CHECK(std::isnan(t.slope()), "too few samples = no trend"); }
  { auto i = base(); i.minuteOfDay = 60; i.dark = true; i.waterTop = 30.5; i.waterBottom = 28;   // 1 am, now 2+2+1 = 5
    PredictInputs p{i, 30.6f, 28.0f, NAN, NAN, 3, 15};
    CHECK(computeScore(i).score == 5 && predictIn60(p).score == 7, "1 am score 5 -> predicted 7 at 2 am (pre-dawn coming)"); }

  // ---- 3. full scripted night (same story as the pond unit's demo mode) ----
  printf("\nScripted hot cloudy night (5 min steps):\n time  score pred level pre\n");
  Trend<30> tT, tB, tP; float phEve = NAN; int level = 0; float lastChange = -1000, total = 0; bool pre = false; float preSince = -1000;
  int firstPreAt = -1, firstRedAt = -1, firstYellowAt = -1; bool greenAtEnd = false;
  for (int m = 18 * 60 + 5; ; m = (m + 5) % 1440) {
    total += 5;
    int t = (m - 18 * 60 + 1440) % 1440; bool night = t < 720; float f = night ? t / 720.0f : 1.0f;
    int light = t < 40 ? 60 - t * 55 / 40 : night ? 3 : std::min(80, 3 + (t - 720) * 2);
    float top = night ? 32.0f - 2.3f * f : 29.5f, bot = night ? top - (1.0f + 1.8f * f) : top - 0.8f, ph = night ? 8.3f - 0.8f * f : 8.1f;
    if (!night) phEve = NAN;
    if (m >= 18 * 60 && m < 18 * 60 + 30) phEve = ph;
    tT.add(top); tB.add(bot); tP.add(ph);
    ScoreInputs in{}; in.dark = light < 15; in.minuteOfDay = m; in.topOk = in.bottomOk = true; in.waterTop = top; in.waterBottom = bot;
    in.cloudyDay = true; in.phFalling = !std::isnan(phEve) && ph < phEve - 0.3f;
    ScoreResult s = computeScore(in);
    PredictInputs p{in, tT.project(12, 3), tB.project(12, 3), tP.project(12, 1), phEve, light, 15};
    ScoreResult pr = predictIn60(p);
    int want = levelForScore(s.score);
    if (want > level) { level = want; lastChange = total; } else if (want < level && total - lastChange >= 20) { level--; lastChange = total; }
    if (levelForScore(pr.score) == 2 && level < 2) { pre = true; preSince = total; } else if (pre && (level == 2 || total - preSince >= 20)) pre = false;
    if (pre && firstPreAt < 0) firstPreAt = t;
    if (level == 1 && firstYellowAt < 0) firstYellowAt = t;
    if (level == 2 && firstRedAt < 0) firstRedAt = t;
    if (m % 60 == 0) printf(" %02d:%02d  %2d    %2d    %d    %d\n", m / 60, m % 60, s.score, pr.score, level, pre);
    if (m == 7 * 60 + 30) { greenAtEnd = level == 0; break; }
  }
  CHECK(firstYellowAt >= 0 && firstYellowAt < 120, "YELLOW in the evening (before 8 pm)");
  CHECK(firstRedAt >= 0, "RED happens during the night");
  CHECK(firstPreAt >= 0 && firstPreAt < firstRedAt, "prediction warns BEFORE red (pump 1 starts early)");
  printf("      prediction at +%d min after 6 pm, red at +%d min (warning %d min early)\n", firstPreAt, firstRedAt, firstRedAt - firstPreAt);
  CHECK(greenAtEnd, "back to GREEN after sunrise");

  // ---- 4. random cases for the JS cross-check ----
  FILE* fp = fopen(argc > 1 ? argv[1] : "tools/cases.txt", "w");
  unsigned seed = 12345; auto rnd = [&]() { seed = seed * 1103515245u + 12345u; return (seed >> 8) % 10000 / 10000.0f; };
  for (int k = 0; k < 3000 && fp; k++) {
    ScoreInputs i{}; i.dark = rnd() < .5; i.minuteOfDay = (int)(rnd() * 1440); i.topOk = rnd() < .85; i.bottomOk = rnd() < .85;
    i.waterTop = 24 + rnd() * 9; i.waterBottom = 23 + rnd() * 9; i.cloudyDay = rnd() < .5; i.lowLevel = rnd() < .3; i.phFalling = rnd() < .3; i.faultAtNight = rnd() < .1;
    ScoreResult r = computeScore(i);
    PredictInputs p{i, i.waterTop + (rnd() - .5f) * 2, i.waterBottom + (rnd() - .5f) * 2, 7 + rnd() * 2, rnd() < .5 ? NAN : 7.5f + rnd(), 0, 15};
    ScoreResult pr = predictIn60(p);
    fprintf(fp, "%d %d %d %d %.4f %d %.4f %d %d %d %d %.4f %.4f %.4f %.4f %d %u %d %u\n", i.dark, i.minuteOfDay, i.topOk, i.bottomOk ? 1 : 0, i.waterTop, 0, i.waterBottom,
            i.cloudyDay, i.lowLevel, i.phFalling, i.faultAtNight, p.topIn60, p.botIn60, p.phIn60, std::isnan(p.phEvening) ? -1.0f : p.phEvening, r.score, r.reasons, pr.score, pr.reasons);
  }
  if (fp) fclose(fp);
  printf("\n%s (%d failures)\n", fails ? "SOME TESTS FAILED" : "ALL TESTS PASSED", fails);
  return fails ? 1 : 0;
}
