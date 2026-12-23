// ---------------------------------------------------------------------------
//  bezel.scad – Gehäuse für das 0,71"-TFT (GC9D01, 160x160) am ESP32-C3 Super Mini
//
//  Öffnen in OpenSCAD (kostenlos, openscad.org), Maße unten prüfen,
//  F6 drücken → Datei → Exportieren → als STL exportieren.
//  Zwei Teile:  body()  (Kopf)  und  lid()  (Deckel)  – einzeln exportieren,
//  dazu unten bei  part = ...  umschalten.
//
//  Alle Maße in Millimetern, am echten Modul gemessen.
// ---------------------------------------------------------------------------

// ---------- 1. Maße des Display-Moduls (gemessen) ---------------------------
imgD    = 20.0;   // Durchmesser des sichtbaren Bildes
modW    = 21.1;   // Breite des Moduls (Rundglas)
modH    = 27.2;   // Gesamthöhe des Moduls inkl. Steckerleiste
modT    = 3.0;    // Dicke des Moduls  <-- bitte nachmessen (Körper ohne Stecker)
gap     = 0.4;    // Spiel ringsum (0,3–0,5 je nach Drucker)

// ---------- 2. Kopf ---------------------------------------------------------
outerD  = 48.0;   // Außendurchmesser des Kopfes
depth   = 26.0;   // Gesamttiefe des Kopfes
faceT   = 1.4;    // Wandstärke der Front (Blende um das Display)
wall    = 2.5;    // Wandstärke außen
cableD  = 0;      // Loch für das USB-C-Kabel im Deckel (0 = keins, z.B. 9)

// ESP32-C3 Super Mini: 22,5 x 18 mm, ca. 4–5 mm hoch (mit USB-C-Buchse)
espL    = 23.5;
espW    = 19.0;
espT    = 5.0;
espSlot = false;  // true = flache Aussparung im Deckel, damit das Board nicht rutscht

// ---------- 3. Deckel -------------------------------------------------------
lidT    = 2.0;    // Dicke des Deckels
lidLip  = 2.0;    // Einsteck-Ring des Deckels

$fn = 96;

// Tasche für das Display: "Stadion"-Form (Rundglas oben, Steckerleiste unten)
module displayPocket(extra, h) {
  hull() {
    translate([0, -(modH - modW) / 2, 0]) cylinder(d = modW + extra, h = h);
    translate([0,  (modH - modW) / 2, 0]) cylinder(d = modW + extra, h = h);
  }
}

module body() {
  difference() {
    // Außenkörper
    cylinder(d = outerD, h = depth);
    // Fenster für das sichtbare Bild
    translate([0, 0, -1]) cylinder(d = imgD, h = faceT + 2);
    // Tasche für das Modul
    // 0,5 mm tiefer als nötig, damit Tasche und Elektronikraum sich
    // überlappen (keine deckungsgleichen Flächen -> saubere STL)
    translate([0, 0, faceT]) displayPocket(2 * gap, modT + gap + 0.5);
    // Elektronikraum dahinter
    translate([0, 0, faceT + modT + gap])
      cylinder(d = outerD - 2 * wall, h = depth);
  }
}

module lid() {
  innerD = outerD - 2 * wall;
  plugD  = innerD - 0.3;                 // Einsteck-Ring mit leichtem Spiel
  difference() {
    union() {
      cylinder(d = outerD, h = lidT);
      translate([0, 0, lidT - 0.01]) cylinder(d = plugD, h = lidLip);
    }
    if (cableD > 0) {
      translate([0, 0, -1]) cylinder(d = cableD, h = lidT + lidLip + 2);
    }
    if (espSlot) {
      // flache Tasche für das ESP32-Board auf der Deckel-Innenseite
      translate([-espL / 2, -espW / 2, lidT + lidLip - espT])
        cube([espL, espW, espT + 0.2]);
    }
  }
}

// ---------- 4. Was wird gezeigt / exportiert -------------------------------
part = "beide";        // "body" | "lid" | "beide"

if (part == "body")      body();
else if (part == "lid")  lid();
else {
  body();
  translate([outerD + 8, 0, 0]) lid();
}
