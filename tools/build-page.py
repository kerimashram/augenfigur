#!/usr/bin/env python3
"""Baut web/index.html und web/karte.html aus den Vorlagen.

- erzeugt einen QR-Code für die Ziel-URL und bettet ihn ein
- bettet die Vorschaubilder der Augen ein (base64), damit die Seite
  als eine einzige Datei verschickt / hochgeladen werden kann

Aufruf:  python3 tools/build-page.py https://beispiel.de/augenfigur/
"""
import base64
import io
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
WEB = ROOT / "web"


def data_uri(png_bytes: bytes) -> str:
    return "data:image/png;base64," + base64.b64encode(png_bytes).decode()


def make_qr(url: str) -> bytes:
    import segno

    qr = segno.make(url, error="m")
    buf = io.BytesIO()
    qr.save(buf, kind="png", scale=20, border=2, dark="#000000", light="#ffffff")
    return buf.getvalue()


def build(template: str, out: str, url: str, qr_uri: str) -> None:
    html = (WEB / template).read_text(encoding="utf-8")
    html = html.replace("{{PAGE_URL}}", url).replace("{{QR_IMG}}", qr_uri)
    # Vorschau des 0,71"-Displays (160x160), sonst die 240er Variante
    moods = ROOT / "preview" / "augen_160.png"
    if not moods.exists():
        moods = ROOT / "preview" / "augen_240.png"
    html = html.replace("{{IMG_MOODS}}", data_uri(moods.read_bytes()) if moods.exists() else "")
    (WEB / out).write_text(html, encoding="utf-8")
    print(f"geschrieben: {WEB / out}  ({(WEB / out).stat().st_size / 1024:.0f} kB)  URL={url}")


def main() -> int:
    url = sys.argv[1] if len(sys.argv) > 1 else "https://example.org/augenfigur/"
    qr_uri = data_uri(make_qr(url))
    build("index.template.html", "index.html", url, qr_uri)
    build("karte.template.html", "karte.html", url, qr_uri)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
