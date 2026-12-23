// Host-Test: rendert die Augen (ohne Hardware) in PPM-Bilder.
// Bauen:  clang++ -O2 -o preview preview.cpp && ./preview
#include <cstdio>
#include <cstdint>
#include <vector>
#include <string>
#include <cmath>
#include "../firmware/augenfigur/augen.h"

static void writePPM(const char *path, int W, int H, const std::vector<uint16_t> &fb) {
  FILE *f = fopen(path, "wb");
  fprintf(f, "P6\n%d %d\n255\n", W, H);
  for (int i = 0; i < W * H; i++) {
    uint16_t c = fb[i];
    unsigned char rgb[3] = {
      (unsigned char)(((c >> 11) & 31) * 255 / 31),
      (unsigned char)(((c >> 5) & 63) * 255 / 63),
      (unsigned char)((c & 31) * 255 / 31) };
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}


// Ein Einzelbild eines Modus rendern
static void frame(Face &fc, int mood, int lidOverridePct, std::vector<uint16_t> &fb) {
  fc.begin(fc.W, fc.H);
  fc.setMood(mood, true);
  fc.nextBlinkAt = 0x7fffffff;   // kein Auto-Blinzeln im Testbild
  fc.tgazeX = 0; fc.tgazeY = 0; fc.gazeX = 0; fc.gazeY = 0;
  const MoodDef &d = MOODS[mood];
  fc.tgazeX = (int16_t)(d.lookX * ((fc.baseW - fc.baseP) / 2 - 4) * 16 / 100);
  fc.tgazeY = (int16_t)(d.lookY * ((fc.baseH - fc.baseP) / 2 - 4) * 16 / 100);
  fc.gazeX = fc.tgazeX; fc.gazeY = fc.tgazeY;
  if (lidOverridePct >= 0) {
    for (int e = 0; e < 2; e++) fc.cur[e].lidTop = (int16_t)(lidOverridePct * 16);
  }
  std::vector<uint16_t> row(fc.W);
  for (int y = 0; y < fc.H; y++) {
    fc.renderRow(y, row.data());
    for (int x = 0; x < fc.W; x++) fb[y * fc.W + x] = row[x];
  }
}

static int testTrig() {
  int bad = 0;
  for (int d = -360; d <= 720; d++) {
    double c = cos(d * 3.14159265358979 / 180.0) * 256.0;
    if (fabs(c - cos_q8(d)) > 3.0) { if (bad < 5) printf("cos_q8(%d)=%d soll %.0f\n", d, cos_q8(d), c); bad++; }
    double s = sin(d * 3.14159265358979 / 180.0) * 256.0;
    if (fabs(s - sin_q8(d)) > 3.0) { if (bad < 5) printf("sin_q8(%d)=%d soll %.0f\n", d, sin_q8(d), s); bad++; }
  }
  printf("Trigonometrie-Test: %s (%d Fehler)\n", bad ? "FEHLER" : "ok", bad);
  return bad;
}

int main() {
  int err = testTrig();
  // ---- Runde Displays: alle Stimmungen in einem Raster (4x2) ----
  for (int S : {240, 160}) {
    const int COLS = 4, ROWS = 2;
    Face fc; fc.begin(S, S); fc.colEye = 0xFFFF;
    std::vector<uint16_t> sheet(S * COLS * S * ROWS, 0);
    std::vector<uint16_t> fb(S * S);
    for (int m = 0; m < FACE_NUM_MOODS; m++) {
      frame(fc, m, -1, fb);
      int ox = (m % COLS) * S, oy = (m / COLS) * S;
      for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++)
          sheet[(oy + y) * S * COLS + ox + x] = fb[y * S + x];
    }
    frame(fc, 0, 55, fb);            // halb geschlossenes Lid (Blinzeln)
    {
      int ox = 3 * S, oy = 1 * S;
      for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++)
          sheet[(oy + y) * S * COLS + ox + x] = fb[y * S + x];
    }
    char path[64]; snprintf(path, sizeof(path), "/tmp/augen_%d.ppm", S);
    writePPM(path, S * COLS, S * ROWS, sheet);
    printf("Blatt %dx%d: %s\n", S, S, path);
  }
  // ---- 40x160 Streifen: alle Stimmungen nebeneinander ----
  {
    const int W = 40, H = 160;
    Face fc; fc.begin(W, H);
    std::vector<uint16_t> sheet(W * FACE_NUM_MOODS * H, 0);
    std::vector<uint16_t> fb(W * H);
    for (int m = 0; m < FACE_NUM_MOODS; m++) {
      frame(fc, m, -1, fb);
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
          sheet[y * W * FACE_NUM_MOODS + m * W + x] = fb[y * W + x];
    }
    writePPM("/tmp/augen_40.ppm", W * FACE_NUM_MOODS, H, sheet);
    printf("40x160 Blatt: %s\n", "/tmp/augen_40.ppm");
  }
  // ---- Animationstest: 2 Sekunden Blinzeln/Blick, 60 Frames als Streifen ----
  {
    const int S = 120;
    Face fc; fc.begin(240, 240); fc.setMood(1, true);
    fc.nextBlinkAt = 300; fc.autoLook = true;
    std::vector<uint16_t> strip(S * 24 * S, 0), fb(240 * 240);
    std::vector<uint16_t> row(240);
    for (int k = 0; k < 24; k++) {
      uint32_t ms = k * 100;
      fc.update(ms);
      for (int y = 0; y < 240; y++) {
        fc.renderRow(y, row.data());
        for (int x = 0; x < 240; x++) fb[y * 240 + x] = row[x];
      }
      // 2x2 herunterrechnen
      for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++)
          strip[y * S * 24 + k * S + x] = fb[(2 * y) * 240 + 2 * x];
    }
    writePPM("/tmp/augen_seq.ppm", S * 24, S, strip);
    printf("Sequenz: %s\n", "/tmp/augen_seq.ppm");
  }
  return 0;
}
