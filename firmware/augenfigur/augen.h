// ---------------------------------------------------------------------------
//  augen.h  –  Reine Rechenlogik für animierte Augen (keine Arduino-Abhängig-
//              keit).  Wird vom Sketch (augenfigur.ino) UND vom Host-Test
//              (preview/preview.cpp) benutzt, damit man die Augen am Mac
//              ansehen kann, ohne Hardware zu flashen.
//
//  Alle Längen sind Festkomma Q4 (1/16 Pixel), Winkel in Grad.
// ---------------------------------------------------------------------------
#pragma once
#include <stdint.h>
#include <string.h>

// --- Kosinus-Tabelle 0..90 Grad, Q8 (256 = 1.0) ----------------------------
static const int16_t COS_Q8[91] = {
  256, 256, 256, 256, 255, 255, 255, 254, 254, 253,
  252, 251, 250, 249, 248, 247, 246, 245, 243, 242,
  241, 239, 237, 236, 234, 232, 230, 228, 226, 224,
  222, 219, 217, 215, 212, 210, 207, 204, 202, 199,
  196, 193, 190, 187, 184, 181, 178, 175, 171, 168,
  165, 161, 158, 154, 150, 147, 143, 139, 136, 132,
  128, 124, 120, 116, 112, 108, 104, 100, 96, 92,
  88, 83, 79, 75, 71, 66, 62, 58, 53, 49,
  44, 40, 36, 31, 27, 22, 18, 13, 9, 4,
  0
};

static inline int16_t cos_q8(int deg) {
  int a = deg % 360;
  if (a < 0) a += 360;
  if (a <= 90) return COS_Q8[a];
  if (a <= 180) return (int16_t)(-COS_Q8[180 - a]);   // cos(90+x) = -cos(90-x)
  if (a <= 270) return (int16_t)(-COS_Q8[a - 180]);   // cos(180+x) = -cos(x)
  return COS_Q8[360 - a];                              // cos(270+x) = cos(90-x)
}
static inline int16_t sin_q8(int deg) { return cos_q8(deg - 90); }

static inline uint32_t isqrt32(uint32_t n) {
  uint32_t res = 0, bit = 1UL << 30;
  while (bit > n) bit >>= 2;
  while (bit) {
    if (n >= res + bit) { n -= res + bit; res = (res >> 1) + bit; }
    else res >>= 1;
    bit >>= 2;
  }
  return res;
}

// --- Farbmischung RGB565 ---------------------------------------------------
static inline uint16_t blend565(uint16_t a, uint16_t b, int cov) {
  if (cov <= 0) return a;
  if (cov >= 16) return b;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  int r = (ar * (16 - cov) + br * cov) >> 4;
  int g = (ag * (16 - cov) + bg * cov) >> 4;
  int l = (ab * (16 - cov) + bb * cov) >> 4;
  return (uint16_t)((r << 11) | (g << 5) | l);
}

// --- Stimmungen ------------------------------------------------------------
// wf/hf/pf = Breite/Höhe/Pupille in Prozent der Grundgröße
// tilt = Neigung in Grad (+ = im Uhrzeigersinn), lidTop/lidBot = % zugeklappt
struct EyeShape { int16_t wf, hf, pf, tilt, lidTop, lidBot; };
struct MoodDef  { EyeShape L, R; int8_t lookX, lookY; const char *name; };

#define ES(wf_, hf_, pf_, tilt_, lt_, lb_) { wf_, hf_, pf_, tilt_, lt_, lb_ }

static const MoodDef MOODS[] = {
  // 0 neutral
  { ES(100,100,100,   0, 0, 0), ES(100,100,100,   0, 0, 0),   0,   0, "neutral" },
  // 1 froehlich (Augen etwas zusammen, unten abgeschnitten)
  { ES(104, 78, 84,   0, 0, 32), ES(104, 78, 84,   0, 0, 32),  0, -10, "froehlich" },
  // 2 wuetend (Innenecken runter, obere Lider zu)
  { ES(100,100, 88,  11,22, 0), ES(100,100, 88, -11,22, 0),   0,  10, "wuetend" },
  // 3 traurig (Aussenecken runter, Blick nach unten)
  { ES(100,100, 94, -14, 0, 0), ES(100,100, 94,  14, 0, 0),   0,  55, "traurig" },
  // 4 ueberrascht (gross, kleine Pupille)
  { ES(112,114, 66,   0, 0, 0), ES(112,114, 66,   0, 0, 0),   0,   0, "ueberrascht" },
  // 5 muede (Lider halb zu)
  { ES(100,100, 94,   0,55, 0), ES(100,100, 94,   0,55, 0),   0,  20, "muede" },
  // 6 zwinkern (rechtes Auge zu)
  { ES(100,100,100,   0, 0, 0), ES(100,100,100,   0,100,0),   0,   0, "zwinkern" },
};
#define FACE_NUM_MOODS ((int)(sizeof(MOODS) / sizeof(MOODS[0])))

struct EyeState {
  int16_t w, h, pupil;   // Q4
  int16_t tilt;          // Grad * 16
  int16_t lidTop, lidBot; // Prozent * 16
};

class Face {
public:
  // --- Konfiguration (vom Sketch gesetzt, vor begin()) ---------------------
  int      W = 240, H = 240;
  uint16_t colBg  = 0x0000;   // Hintergrund (schwarz)
  uint16_t colEye = 0xFFFF;   // Augenfarbe (weiss)
  int      fps    = 30;

  // --- Zustand -------------------------------------------------------------
  int      mood = 0;
  EyeState cur[2], tgt[2];
  int      twoEyes = 1;
  int      tiltDiv = 1;
  int      baseW = 64, baseH = 88, baseP = 32;
  int      cxL = 78, cxR = 162, cyEye = 118;
  int16_t  gazeX = 0, gazeY = 0;      // Q4 Pixel
  int16_t  tgazeX = 0, tgazeY = 0;
  bool     autoLook = true;
  uint32_t nextBlinkAt = 1500, blinkStartAt = 0, nextLookAt = 2000;
  bool     blinking = false;
  uint32_t rngState = 0x2545F491;

  void begin(int w, int h) {
    W = w; H = h;
    if (w >= 120) {                 // rund (160x160 oder 240x240): zwei Augen
      twoEyes = 1;
      // Alles proportional zur Auflösung, damit 160x160 genauso aussieht
      // wie 240x240 (Werte für 240: 64 x 88, Pupille 32, Abstand 2x42).
      baseW = W * 64 / 240;
      baseH = H * 88 / 240;
      baseP = baseW * 32 / 64;
      cxL   = W / 2 - W * 42 / 240;
      cxR   = W / 2 + W * 42 / 240;
      cyEye = H / 2 - H * 2 / 240;
    } else {                        // 40x160 Streifen: ein Auge (Zyklop)
      twoEyes = 0;
      baseW = W * 56 / 100;
      baseH = H * 46 / 100;
      baseP = baseW * 56 / 100;
      cxL = W / 2; cxR = cxL; cyEye = H / 2;
      tiltDiv = 2;                  // hohes Auge: Neigung halbieren
    }
    setMood(0, true);
  }

  uint32_t rnd() {
    rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5;
    return rngState;
  }

  void setMood(int m, bool instant = false) {
    if (m < 0) m = FACE_NUM_MOODS - 1;
    if (m >= FACE_NUM_MOODS) m = 0;
    mood = m;
    const MoodDef &d = MOODS[m];
    for (int e = 0; e < 2; e++) {
      // Bei einem Auge (Streifen) wird die rechte Form benutzt: nur die ist
      // beim Zwinkern geschlossen.
      const EyeShape &s = (e == 0 && twoEyes) ? d.L : d.R;
      tgt[e].w      = (int16_t)(baseW * s.wf / 100 * 16);
      tgt[e].h      = (int16_t)(baseH * s.hf / 100 * 16);
      tgt[e].pupil  = (int16_t)(baseP * s.pf / 100 * 16);
      tgt[e].tilt   = (int16_t)(s.tilt * 16 / tiltDiv);
      tgt[e].lidTop = (int16_t)(s.lidTop * 16);
      tgt[e].lidBot = (int16_t)(s.lidBot * 16);
    }
    nextBlinkAt = 0;                       // beim Stimmungswechsel blinzeln
    if (instant) { memcpy(cur, tgt, sizeof(cur)); }
  }
  void nextMood(bool instant = false) { setMood(mood + 1, instant); }

  void poke() {                            // "Anstupsen": kurzer Schreck
    setMood(4);
    nextBlinkAt = 0;
  }

  // Wird einmal pro Frame aufgerufen. ms = millis()
  void update(uint32_t ms) {
    // ---- Blinzeln ----
    if (!blinking && (int32_t)(ms - nextBlinkAt) >= 0) { blinking = true; blinkStartAt = ms; }
    int blinkPct = 0;                       // 0..100
    const uint32_t BLINK_MS = 240;
    if (blinking) {
      uint32_t t = ms - blinkStartAt;
      if (t >= BLINK_MS) {
        blinking = false;
        nextBlinkAt = ms + 1600 + (rnd() % 4200);
      } else {
        int half = BLINK_MS / 2;
        blinkPct = (t < (uint32_t)half) ? (int)(t * 100 / half)
                                        : (int)((BLINK_MS - t) * 100 / half);
      }
    }
    // ---- Blickrichtung ----
    if (autoLook && (int32_t)(ms - nextLookAt) >= 0) {
      int maxX = (baseW - baseP) / 2 - 4; if (maxX < 0) maxX = 0;
      int maxY = (baseH - baseP) / 2 - 4; if (maxY < 0) maxY = 0;
      const MoodDef &d = MOODS[mood];
      int lx = d.lookX, ly = d.lookY;
      // Zufallsblick, etwas zur Stimmungsrichtung verschoben
      int r1 = (int)(rnd() % 201) - 100;
      int r2 = (int)(rnd() % 201) - 100;
      int gx = (r1 + lx) / 2, gy = (r2 + ly) / 2;
      if (gx > 100) gx = 100; if (gx < -100) gx = -100;
      if (gy > 100) gy = 100; if (gy < -100) gy = -100;
      tgazeX = (int16_t)(gx * maxX * 16 / 100);
      tgazeY = (int16_t)(gy * maxY * 16 / 100);
      nextLookAt = ms + 900 + (rnd() % 2600);
    }
    gazeX += (tgazeX - gazeX) / 5;
    gazeY += (tgazeY - gazeY) / 5;

    // ---- Formen weich nachführen ----
    for (int e = 0; e < 2; e++) {
      EyeState t = tgt[e];
      int lid = t.lidTop + (blinkPct * 16);
      if (lid > 100 * 16) lid = 100 * 16;
      cur[e].w      += (t.w - cur[e].w) / 3;
      cur[e].h      += (t.h - cur[e].h) / 3;
      cur[e].pupil  += (t.pupil - cur[e].pupil) / 3;
      cur[e].tilt   += (t.tilt - cur[e].tilt) / 3;
      cur[e].lidTop += (int16_t)((lid - cur[e].lidTop) / 3);
      cur[e].lidBot += (t.lidBot - cur[e].lidBot) / 3;
    }
  }

  // Zeichnet Zeile y in out[0..W-1] (RGB565).  out muss W Einträge haben.
  void renderRow(int y, uint16_t *out) {
    for (int x = 0; x < W; x++) out[x] = colBg;
    int nEyes = twoEyes ? 2 : 1;
    int y4 = y * 16 + 8;
    for (int e = 0; e < nEyes; e++) {
      const EyeState s = cur[e];
      if (s.lidTop >= 1600) continue;          // Auge ganz zu
      int cx4 = ((e == 0) ? cxL : cxR) * 16;
      int cy4 = cyEye * 16;
      int hw4 = s.w / 2, hh4 = s.h / 2;
      int r4 = hw4; if (r4 > hh4) r4 = hh4;
      int cA = cos_q8(s.tilt / 16), sA = sin_q8(s.tilt / 16);
      int lidT4 = -hh4 + (int)s.h * (int)s.lidTop / 1600;
      int lidB4 =  hh4 - (int)s.h * (int)s.lidBot / 1600;
      int pR4 = s.pupil / 2;
      int gx4 = gazeX, gy4 = gazeY;
      int R4 = (int)isqrt32((uint32_t)(hw4 * hw4 + hh4 * hh4)) + 48;
      if (y4 + 8 < cy4 - R4 || y4 - 8 > cy4 + R4) continue;
      int x0 = (cx4 - R4) / 16 - 1, x1 = (cx4 + R4) / 16 + 1;
      if (x0 < 0) x0 = 0; if (x1 > W - 1) x1 = W - 1;
      int hr4 = pR4 / 2;                                   // Glanzpunkt-Radius
      int hx4 = gx4 - pR4 * 45 / 100, hy4 = gy4 - pR4 * 45 / 100;

      for (int x = x0; x <= x1; x++) {
        int px = x * 16 + 8 - cx4;
        int py = y4 - cy4;
        int rx = (px * cA - py * sA) >> 8;
        int ry = (px * sA + py * cA) >> 8;
        int qx = (rx < 0 ? -rx : rx) - (hw4 - r4);
        int qy = (ry < 0 ? -ry : ry) - (hh4 - r4);
        int d;
        if (qx > 0 && qy > 0) d = (int)isqrt32((uint32_t)(qx * qx + qy * qy)) - r4;
        else                  d = (qx > qy ? qx : qy) - r4;
        if (s.lidTop > 0) { int dd = lidT4 - ry; if (dd > d) d = dd; }
        if (s.lidBot > 0) { int dd = ry - lidB4; if (dd > d) d = dd; }
        if (d >= 8) continue;
        int cov = 8 - d; if (cov > 16) cov = 16;
        uint16_t c = blend565(out[x], colEye, cov);
        if (pR4 > 4) {
          int dx = rx - gx4, dy = ry - gy4;
          int pd = (int)isqrt32((uint32_t)(dx * dx + dy * dy)) - pR4;
          if (pd < 8) {
            int pc = 8 - pd; if (pc > 16) pc = 16;
            c = blend565(c, colBg, (pc * cov) >> 4);
            int ex = rx - hx4, ey = ry - hy4;
            int hd = (int)isqrt32((uint32_t)(ex * ex + ey * ey)) - hr4;
            if (hd < 8) {
              int hc = 8 - hd; if (hc > 16) hc = 16;
              c = blend565(c, colEye, (hc * cov) >> 4);
            }
          }
        }
        out[x] = c;
      }
    }
  }
};
