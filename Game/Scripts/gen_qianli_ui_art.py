# -*- coding: utf-8 -*-
"""Generate light-toned Song painting UI textures (Qianli Jiangshan) into Content/Art/ui/.

Uses a local Chromium-based browser in headless mode to rasterize the exact SVG/CSS
visual elements from Docs/UI_Design_V2/v2-3-ink-wash-poetry.html into crisp RGBA PNGs.
"""

import os
import shutil
import subprocess
import tempfile
from PIL import Image

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_DIR = os.path.normpath(os.path.join(SCRIPT_DIR, ".."))
OUT_DIR = os.path.join(PROJECT_DIR, "Content", "Art", "ui")


def find_browser():
    """Find Chrome or Edge binary without machine-specific hardcoded paths."""
    env_bin = os.environ.get("CST_BROWSER_BIN", "").strip()
    if env_bin and os.path.isfile(env_bin):
        return env_bin

    for cmd in ("chrome", "msedge", "google-chrome", "chromium"):
        resolved = shutil.which(cmd)
        if resolved:
            return resolved

    program_roots = [
        os.environ.get("PROGRAMFILES", ""),
        os.environ.get("PROGRAMFILES(X86)", ""),
        os.environ.get("LOCALAPPDATA", ""),
    ]
    candidates = [
        os.path.join("Google", "Chrome", "Application", "chrome.exe"),
        os.path.join("Microsoft", "Edge", "Application", "msedge.exe"),
    ]
    for root in program_roots:
        if not root:
            continue
        for rel in candidates:
            full = os.path.join(root, rel)
            if os.path.isfile(full):
                return full
    raise FileNotFoundError("Chrome/Edge browser executable not found; set CST_BROWSER_BIN")


def render_html_to_png(browser, html_text, width, height, out_png, transparent=True):
    """Render an HTML document to PNG at exact pixel dimensions."""
    with tempfile.TemporaryDirectory() as tmp_dir:
        html_path = os.path.join(tmp_dir, "render.html")
        with open(html_path, "w", encoding="utf-8") as handle:
            handle.write(html_text)
        url = "file:///" + html_path.replace("\\", "/")
        cmd = [
            browser,
            "--headless=new",
            "--disable-gpu",
            "--hide-scrollbars",
            "--no-first-run",
            "--no-default-browser-check",
            f"--window-size={width},{height}",
            "--force-device-scale-factor=1",
            "--run-all-compositor-stages-before-draw",
            f"--screenshot={out_png}",
            url,
        ]
        if transparent:
            cmd.insert(3, "--default-background-color=00000000")
        subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def build_background_html():
    """Full 2560x1440 five-layer Song landscape background matching v2-3-ink-wash-poetry.html."""
    return """<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<style>
  * { box-sizing: border-box; margin: 0; padding: 0; }
  html, body { width: 2560px; height: 1440px; overflow: hidden; background: transparent; }
  .stage {
    position: relative; width: 2560px; height: 1440px; overflow: hidden;
    background:
      radial-gradient(ellipse at 68% 22%, rgba(255, 250, 240, 0.94) 0%, rgba(244, 238, 224, 0.74) 45%, rgba(227, 217, 197, 0.96) 100%),
      linear-gradient(180deg, #F8F3E8 0%, #EDE5D4 60%, #E2D7C2 100%);
  }
  .stage::before {
    content: ""; position: absolute; inset: 16px;
    border: 2px solid rgba(29, 95, 96, 0.34);
    outline: 1.5px solid rgba(169, 125, 71, 0.32); outline-offset: -8px;
    z-index: 10;
  }
  .grain { position: absolute; inset: 0; opacity: 0.14; mix-blend-mode: multiply; z-index: 8; }
</style>
</head>
<body>
<div class="stage">
  <svg style="position:absolute;inset:0;width:2560px;height:1440px;" viewBox="0 0 1920 1080">
    <defs>
      <filter id="silkGrain"><feTurbulence type="fractalNoise" baseFrequency="0.68" numOctaves="3"/><feColorMatrix type="saturate" values="0"/></filter>
      <radialGradient id="morningSun" cx="50%" cy="50%" r="50%">
        <stop offset="0%" stop-color="#C7795C" stop-opacity="0.16"/>
        <stop offset="55%" stop-color="#E8C688" stop-opacity="0.10"/>
        <stop offset="100%" stop-color="#F6F1E5" stop-opacity="0"/>
      </radialGradient>
      <linearGradient id="songPeakFar" x1="0" y1="0" x2="0" y2="1">
        <stop offset="0%" stop-color="#1A5863" stop-opacity="0.34"/>
        <stop offset="55%" stop-color="#3C817A" stop-opacity="0.18"/>
        <stop offset="100%" stop-color="#F6F1E5" stop-opacity="0"/>
      </linearGradient>
      <linearGradient id="songPeakMid" x1="0" y1="0" x2="0" y2="1">
        <stop offset="0%" stop-color="#144F54" stop-opacity="0.56"/>
        <stop offset="48%" stop-color="#2E7D6F" stop-opacity="0.36"/>
        <stop offset="82%" stop-color="#BA935A" stop-opacity="0.24"/>
        <stop offset="100%" stop-color="#ECE4D2" stop-opacity="0"/>
      </linearGradient>
      <linearGradient id="songPeakNear" x1="0" y1="0" x2="0" y2="1">
        <stop offset="0%" stop-color="#192D2F" stop-opacity="0.44"/>
        <stop offset="60%" stop-color="#2D5A58" stop-opacity="0.22"/>
        <stop offset="100%" stop-color="#DFD3BC" stop-opacity="0.05"/>
      </linearGradient>
      <linearGradient id="mistBand" x1="0" y1="0" x2="1" y2="0">
        <stop offset="0%" stop-color="#FAF7EF" stop-opacity="0"/>
        <stop offset="30%" stop-color="#FAF7EF" stop-opacity="0.72"/>
        <stop offset="70%" stop-color="#FAF7EF" stop-opacity="0.72"/>
        <stop offset="100%" stop-color="#FAF7EF" stop-opacity="0"/>
      </linearGradient>
    </defs>

    <circle cx="1320" cy="240" r="185" fill="url(#morningSun)"/>
    <g opacity="0.52" stroke="#1B282A" stroke-width="2" fill="none">
      <path d="M1260,210 Q1274,198 1288,208 Q1300,196 1316,204"/>
      <path d="M1335,248 Q1346,238 1358,246 Q1368,236 1380,242"/>
    </g>

    <path d="M0,560 Q180,410 370,490 T810,410 T1270,480 T1680,390 L1920,455 L1920,1080 L0,1080 Z" fill="url(#songPeakFar)"/>

    <path d="M0,695 Q240,460 510,615 T1050,510 T1580,585 L1920,490 L1920,1080 L0,1080 Z" fill="url(#songPeakMid)"/>
    <path d="M240,545 Q360,575 490,625 M920,540 Q1050,515 1170,565 M1460,560 Q1580,580 1720,535" stroke="rgba(22,40,42,0.22)" stroke-width="2" fill="none"/>
    <g transform="translate(1038,470)" fill="#1D3234" opacity="0.58">
      <path d="M-26,18 Q0,4 26,18 L18,22 L-18,22 Z"/>
      <path d="M-20,26 Q0,16 20,26 L14,29 L-14,29 Z"/>
      <rect x="-11" y="29" width="2.5" height="16"/><rect x="8.5" y="29" width="2.5" height="16"/>
      <rect x="-18" y="45" width="36" height="4"/>
    </g>

    <ellipse cx="780" cy="645" rx="520" ry="44" fill="url(#mistBand)"/>
    <ellipse cx="1440" cy="685" rx="460" ry="36" fill="url(#mistBand)"/>

    <path d="M0,845 Q360,725 760,815 T1540,765 L1920,810 L1920,1080 L0,1080 Z" fill="url(#songPeakNear)"/>

    <g opacity="0.95">
      <path d="M84,0 L87,225 M87,232 L84,480 M84,487 L88,750 M88,757 L85,1080" stroke="#182C2D" stroke-width="5.5" opacity="0.48"/>
      <path d="M62,140 L64,410 M64,417 L61,720 M61,727 L63,1080" stroke="#244747" stroke-width="3" opacity="0.32"/>
      <path d="M87,225 Q138,192 184,162 M87,225 Q128,218 164,212 M84,480 Q140,450 176,422 M88,750 Q146,725 188,694" stroke="#1A3A3A" stroke-width="2" fill="none" opacity="0.42"/>
      <g fill="#1B4646" opacity="0.42">
        <ellipse cx="152" cy="176" rx="22" ry="4.5" transform="rotate(-26 152 176)"/>
        <ellipse cx="176" cy="196" rx="19" ry="4" transform="rotate(-10 176 196)"/>
        <ellipse cx="148" cy="436" rx="24" ry="4.8" transform="rotate(-22 148 436)"/>
        <ellipse cx="164" cy="456" rx="18" ry="3.8" transform="rotate(8 164 456)"/>
        <ellipse cx="162" cy="712" rx="22" ry="4.5" transform="rotate(-20 162 712)"/>
      </g>
    </g>

    <g opacity="0.28" stroke="#192425" fill="none">
      <path d="M1920,120 Q1810,136 1730,175 Q1670,205 1620,192" stroke-width="7" stroke-linecap="round"/>
      <path d="M1790,145 Q1750,115 1705,122" stroke-width="4" stroke-linecap="round"/>
      <ellipse cx="1655" cy="186" rx="46" ry="12" fill="#184746" stroke="none"/>
      <ellipse cx="1715" cy="124" rx="52" ry="13" fill="#1D5552" stroke="none"/>
    </g>

    <text x="1625" y="130" font-family="STZhongsong, SimSun, serif" font-size="176" fill="rgba(22,29,30,0.038)" writing-mode="tb">千里江山</text>
  </svg>
  <svg class="grain" viewBox="0 0 1920 1080"><rect width="1920" height="1080" filter="url(#silkGrain)"/></svg>
</div>
</body>
</html>"""


SPRITE_SPEC = [
    # (filename, x, y, w, h, inner_html)
    ("ui_scroll_panel_light.png", 0, 0, 256, 256, """
      <div style="width:256px;height:256px;background:linear-gradient(180deg,rgba(252,249,242,0.92) 0%,rgba(244,238,225,0.94) 100%);
        border-left:2px solid rgba(29,95,96,0.34);border-right:2px solid rgba(29,95,96,0.34);
        border-top:1px solid rgba(201,156,66,0.28);border-bottom:1px solid rgba(201,156,66,0.28);
        box-shadow:inset 0 0 0 6px rgba(201,156,66,0.10);"></div>"""),

    ("ui_scroll_panel_qinglu.png", 272, 0, 256, 256, """
      <div style="width:256px;height:256px;background:linear-gradient(175deg,rgba(235,245,241,0.92) 0%,rgba(224,238,233,0.94) 55%,rgba(238,244,239,0.92) 100%);
        border-left:2px solid rgba(29,95,96,0.42);border-right:2px solid rgba(29,95,96,0.42);
        border-top:1px solid rgba(29,95,96,0.20);border-bottom:1px solid rgba(29,95,96,0.20);
        box-shadow:inset 0 0 0 6px rgba(255,255,255,0.48);"></div>"""),

    ("ui_scroll_panel_cinnabar.png", 544, 0, 256, 256, """
      <div style="width:256px;height:256px;background:linear-gradient(175deg,rgba(252,247,243,0.92) 0%,rgba(246,237,232,0.94) 100%);
        border-top:3px solid rgba(169,75,62,0.72);border-bottom:1px solid rgba(169,75,62,0.22);
        border-left:1.5px solid rgba(169,75,62,0.26);border-right:1.5px solid rgba(169,75,62,0.26);
        box-shadow:inset 0 0 0 5px rgba(255,255,255,0.45);"></div>"""),

    ("ui_silk_veil_card.png", 816, 0, 256, 256, """
      <div style="width:256px;height:256px;background:rgba(249,245,236,0.88);
        border-top:3px solid #1D5F60;border-bottom:1.5px solid rgba(22,29,30,0.22);
        border-left:1px solid rgba(29,95,96,0.16);border-right:1px solid rgba(29,95,96,0.16);"></div>"""),

    ("ui_rod_bar.png", 0, 276, 1024, 32, """
      <div style="position:relative;width:1024px;height:32px;">
        <div style="position:absolute;left:18px;right:18px;top:6px;height:14px;border-radius:3px;
          background:linear-gradient(180deg,#9C836B 0%,#735D48 68%,#856E58 100%);
          border-top:1px solid rgba(250,240,218,0.78);border-bottom:1px solid #594635;
          box-shadow:0 3px 6px rgba(48,38,28,0.22);"></div>
        <div style="position:absolute;left:4px;top:7px;width:22px;height:12px;border-radius:3px;
          background:linear-gradient(180deg,#FBF6EB,#D7C7A9);border:1px solid #9C836B;"></div>
        <div style="position:absolute;right:4px;top:7px;width:22px;height:12px;border-radius:3px;
          background:linear-gradient(180deg,#FBF6EB,#D7C7A9);border:1px solid #9C836B;"></div>
      </div>"""),

    ("ui_nav_idle.png", 1090, 0, 148, 260, """
      <div style="position:relative;width:148px;height:260px;">
        <div style="position:absolute;left:12px;top:14px;width:124px;height:212px;
          background:linear-gradient(180deg,rgba(251,247,239,0.90) 0%,rgba(240,232,216,0.88) 100%);
          border-left:1.5px solid rgba(22,29,30,0.22);border-right:1.5px solid rgba(22,29,30,0.22);
          box-shadow:0 6px 14px rgba(22,29,30,0.10);"></div>
        <div style="position:absolute;left:4px;top:8px;width:140px;height:9px;border-radius:2px;
          background:linear-gradient(90deg,#F4ECE0 0%,#F4ECE0 9%,#8A715B 10%,#A99077 50%,#8A715B 90%,#F4ECE0 91%,#F4ECE0 100%);
          box-shadow:0 2px 4px rgba(58,46,34,0.18);"></div>
        <div style="position:absolute;left:4px;top:222px;width:140px;height:9px;border-radius:2px;
          background:linear-gradient(90deg,#F4ECE0 0%,#F4ECE0 9%,#8A715B 10%,#A99077 50%,#8A715B 90%,#F4ECE0 91%,#F4ECE0 100%);
          box-shadow:0 2px 4px rgba(58,46,34,0.18);"></div>
      </div>"""),

    ("ui_nav_active.png", 1256, 0, 148, 260, """
      <div style="position:relative;width:148px;height:260px;">
        <div style="position:absolute;left:12px;top:14px;width:124px;height:212px;
          background:linear-gradient(175deg,#E2F1EC 0%,#CCE5DD 58%,#DDEEE8 100%);
          border-left:2.5px solid #1D5F60;border-right:2.5px solid #1D5F60;
          box-shadow:0 10px 22px rgba(29,95,96,0.22),inset 0 0 0 2.5px rgba(255,255,255,0.60);"></div>
        <div style="position:absolute;left:4px;top:8px;width:140px;height:9px;border-radius:2px;
          background:linear-gradient(90deg,#F4ECE0 0%,#F4ECE0 9%,#8A715B 10%,#A99077 50%,#8A715B 90%,#F4ECE0 91%,#F4ECE0 100%);
          box-shadow:0 2px 4px rgba(58,46,34,0.18);"></div>
        <div style="position:absolute;left:4px;top:222px;width:140px;height:9px;border-radius:2px;
          background:linear-gradient(90deg,#F4ECE0 0%,#F4ECE0 9%,#8A715B 10%,#A99077 50%,#8A715B 90%,#F4ECE0 91%,#F4ECE0 100%);
          box-shadow:0 2px 4px rgba(58,46,34,0.18);"></div>
        <div style="position:absolute;left:72px;top:231px;width:4px;height:24px;border-radius:2px;
          background:linear-gradient(180deg,#C99C42,rgba(169,75,62,0.82));"></div>
      </div>"""),

    ("ui_seal_frame.png", 1420, 0, 128, 128, """
      <div style="width:104px;height:104px;margin:12px;background:rgba(251,247,239,0.95);
        border:2.5px solid #A94B3E;box-shadow:0 4px 10px rgba(169,75,62,0.16),inset 0 0 0 3px rgba(169,75,62,0.28);
        transform:rotate(-3deg);"></div>"""),

    ("ui_circle_frame_qinglu.png", 1564, 0, 160, 160, """
      <svg width="160" height="160" viewBox="0 0 160 160">
        <circle cx="80" cy="80" r="72" fill="#F8F4EA" stroke="#1D5F60" stroke-width="3.5"/>
        <circle cx="80" cy="80" r="65" fill="none" stroke="rgba(201,156,66,0.55)" stroke-width="1.5"/>
      </svg>"""),

    ("ui_circle_frame_seal.png", 1740, 0, 160, 160, """
      <svg width="160" height="160" viewBox="0 0 160 160">
        <circle cx="80" cy="80" r="72" fill="#FDF7F2" stroke="#A94B3E" stroke-width="3.5"/>
        <circle cx="80" cy="80" r="65" fill="none" stroke="rgba(201,156,66,0.45)" stroke-width="1.5"/>
      </svg>"""),

    ("ui_ico_home.png", 1090, 276, 96, 96, """
      <svg width="96" height="96" viewBox="0 0 36 36" fill="none">
        <path d="M5 24 L14 11 L20 19 L25 13 L32 24 Z" stroke="#134548" stroke-width="2" stroke-linejoin="round"/>
        <path d="M9 28 Q18 24 27 28" stroke="#134548" stroke-width="2" stroke-linecap="round"/>
        <circle cx="24" cy="8" r="3" stroke="#134548" stroke-width="1.8"/>
      </svg>"""),

    ("ui_ico_loadout.png", 1200, 276, 96, 96, """
      <svg width="96" height="96" viewBox="0 0 36 36" fill="none">
        <path d="M18 4 L23 11 L20 26 L18 32 L16 26 L13 11 Z" stroke="#134548" stroke-width="2" stroke-linejoin="round"/>
        <path d="M11 23 L25 23" stroke="#134548" stroke-width="2.2" stroke-linecap="round"/>
        <circle cx="18" cy="14" r="2" fill="#134548"/>
      </svg>"""),

    ("ui_ico_battle.png", 1310, 276, 96, 96, """
      <svg width="96" height="96" viewBox="0 0 36 36" fill="none">
        <path d="M7 29 L26 10 M21 8 L28 8 L28 15" stroke="#134548" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>
        <path d="M29 29 L10 10 M15 8 L8 8 L8 15" stroke="#134548" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>
        <path d="M9 23 L13 27 M27 23 L23 27" stroke="#134548" stroke-width="2"/>
      </svg>"""),

    ("ui_ico_codex.png", 1420, 276, 96, 96, """
      <svg width="96" height="96" viewBox="0 0 36 36" fill="none">
        <path d="M8 7 H27 V29 H8 Z" stroke="#134548" stroke-width="2"/>
        <path d="M13 7 V29" stroke="#134548" stroke-width="1.8"/>
        <path d="M8 13 H13 M8 18 H13 M8 23 H13" stroke="#134548" stroke-width="1.6"/>
        <path d="M17 13 H23 M17 18 H23 M17 23 H21" stroke="#134548" stroke-width="1.8" stroke-linecap="round"/>
      </svg>"""),

    ("ui_enso_stage.png", 0, 390, 960, 960, """
      <svg width="960" height="960" viewBox="0 0 740 740">
        <defs>
          <filter id="rb"><feTurbulence type="turbulence" baseFrequency="0.036" numOctaves="3" result="n"/><feDisplacementMap in="SourceGraphic" in2="n" scale="9"/></filter>
        </defs>
        <circle cx="370" cy="340" r="292" fill="none" stroke="rgba(29,95,96,0.26)" stroke-width="1.5" stroke-dasharray="3 11"/>
        <text x="370" y="38" fill="#6F8080" font-family="STZhongsong, SimSun, serif" font-size="13" text-anchor="middle" letter-spacing="10">子 · 丑 · 寅 · 卯 · 辰 · 巳</text>
        <circle cx="370" cy="340" r="256" fill="none" stroke="rgba(22,29,30,0.11)" stroke-width="20" filter="url(#rb)"/>
        <circle cx="370" cy="340" r="256" fill="none" stroke="rgba(29,95,96,0.36)" stroke-width="11" stroke-dasharray="1460 148" transform="rotate(-110 370 340)" stroke-linecap="round" filter="url(#rb)"/>
        <path d="M120,565 Q240,510 380,520 Q530,528 625,575 L590,650 Q380,680 155,635 Z" fill="#2A4244" opacity="0.22"/>
        <path d="M145,555 Q370,506 595,558 Q565,595 370,602 Q180,595 145,555 Z" fill="#3B5B5B" opacity="0.34" stroke="#1B3536" stroke-width="1.5"/>
        <g transform="translate(208,522)">
          <ellipse cx="0" cy="18" rx="18" ry="8" fill="#26393A"/>
          <path d="M-12,15 Q0,0 12,15 Z" fill="#A97D47" opacity="0.85"/>
          <path d="M0,0 Q-12,-28 6,-56 Q18,-80 -4,-108" stroke="rgba(29,95,96,0.45)" stroke-width="3" fill="none" stroke-linecap="round"/>
        </g>
      </svg>"""),

    ("ui_octagon_window.png", 980, 390, 960, 880, """
      <svg width="960" height="880" viewBox="0 0 720 660">
        <polygon points="360,36 530,106 600,276 530,446 360,516 190,446 120,276 190,106"
          fill="rgba(29,95,96,0.08)" stroke="#1D5F60" stroke-width="3"/>
        <polygon points="360,54 514,118 578,276 514,434 360,498 206,434 142,276 206,118"
          fill="none" stroke="rgba(201,156,66,0.62)" stroke-width="1.5"/>
        <path d="M142,202 Q224,170 288,212" stroke="#3A4B4D" stroke-width="2.5" fill="none" opacity="0.55"/>
        <circle cx="228" cy="180" r="6" fill="#A94B3E" opacity="0.72"/>
        <circle cx="264" cy="198" r="5" fill="#A94B3E" opacity="0.65"/>
        <circle cx="192" cy="192" r="4.5" fill="#A94B3E" opacity="0.58"/>
      </svg>"""),

    ("ui_fan_halo.png", 0, 1370, 520, 520, """
      <svg width="520" height="520" viewBox="0 0 520 520">
        <defs>
          <radialGradient id="fanBg" cx="50%" cy="50%" r="50%">
            <stop offset="0%" stop-color="#FFFDF8" stop-opacity="0.90"/>
            <stop offset="68%" stop-color="#DCEDE8" stop-opacity="0.56"/>
            <stop offset="100%" stop-color="#1D5F60" stop-opacity="0.10"/>
          </radialGradient>
        </defs>
        <circle cx="260" cy="260" r="244" fill="url(#fanBg)" stroke="rgba(201,156,66,0.68)" stroke-width="2.5"/>
        <circle cx="260" cy="260" r="230" fill="none" stroke="rgba(255,255,255,0.62)" stroke-width="10"/>
      </svg>"""),

    ("ui_slash_vfx.png", 540, 1370, 512, 300, """
      <svg width="512" height="300" viewBox="0 0 360 220" fill="none" style="filter:drop-shadow(4px 4px 0 #A94B3E);">
        <path d="M22 186 Q156 88 338 24 Q205 112 58 202 Z" fill="#0F1718" opacity="0.92"/>
        <path d="M60 40 Q188 118 320 176 Q178 134 42 58 Z" fill="#1D5F60" opacity="0.62"/>
      </svg>"""),

    ("ui_action_river.png", 1070, 1370, 760, 64, """
      <svg width="760" height="64" viewBox="0 0 524 44">
        <path d="M6,22 Q130,8 260,22 T518,22" fill="none" stroke="rgba(29,95,96,0.36)" stroke-width="6" stroke-linecap="round"/>
        <path d="M6,22 Q130,34 260,22 T518,22" fill="none" stroke="rgba(201,156,66,0.52)" stroke-width="2" stroke-dasharray="6 6"/>
      </svg>"""),

    ("ui_skill_banner.png", 540, 1690, 1380, 96, """
      <div style="position:relative;width:1380px;height:96px;
        background:linear-gradient(90deg,transparent 0%,rgba(252,249,242,0.92) 18%,rgba(232,243,239,0.96) 50%,rgba(252,249,242,0.92) 82%,transparent 100%);">
        <div style="position:absolute;left:0;right:0;top:0;height:2px;background:linear-gradient(90deg,transparent 0%,rgba(29,95,96,0.42) 22%,rgba(29,95,96,0.42) 78%,transparent 100%);"></div>
        <div style="position:absolute;left:0;right:0;bottom:0;height:2px;background:linear-gradient(90deg,transparent 0%,rgba(201,156,66,0.48) 22%,rgba(201,156,66,0.48) 78%,transparent 100%);"></div>
      </div>"""),

    ("ui_arena_ground.png", 0, 1910, 1600, 260, """
      <svg width="1600" height="260" viewBox="0 0 1520 210">
        <ellipse cx="760" cy="142" rx="680" ry="56" fill="rgba(29,95,96,0.12)" stroke="rgba(29,95,96,0.28)" stroke-width="1.8"/>
        <ellipse cx="380" cy="142" rx="220" ry="32" fill="rgba(29,95,96,0.15)"/>
        <ellipse cx="1140" cy="142" rx="240" ry="36" fill="rgba(169,75,62,0.15)"/>
      </svg>"""),

    ("ui_hp_track.png", 1070, 1460, 480, 28, """
      <div style="width:480px;height:28px;background:rgba(22,29,30,0.16);clip-path:polygon(12px 0,100% 0,calc(100% - 14px) 100%,0 100%);"></div>"""),

    ("ui_hp_fill_ally.png", 1070, 1504, 480, 28, """
      <div style="width:480px;height:28px;background:linear-gradient(90deg,#3A8682,#6CB6A8);clip-path:polygon(12px 0,100% 0,calc(100% - 14px) 100%,0 100%);"></div>"""),

    ("ui_hp_fill_foe.png", 1070, 1548, 480, 28, """
      <div style="width:480px;height:28px;background:linear-gradient(270deg,#B25E51,#D38577);clip-path:polygon(0 0,calc(100% - 12px) 0,100% 100%,14px 100%);"></div>"""),

    ("ui_hp_trail.png", 1070, 1592, 480, 28, """
      <div style="width:480px;height:28px;background:rgba(232,202,130,0.88);clip-path:polygon(12px 0,100% 0,calc(100% - 14px) 100%,0 100%);"></div>"""),

    ("ui_hp_trail_foe.png", 1070, 1636, 480, 28, """
      <div style="width:480px;height:28px;background:rgba(232,202,130,0.88);clip-path:polygon(0 0,calc(100% - 12px) 0,100% 100%,14px 100%);"></div>"""),

    ("ui_duel_banner.png", 0, 2190, 940, 290, """
      <div style="width:940px;height:290px;
        background:linear-gradient(125deg,rgba(215,235,229,0.94) 0%,rgba(252,248,239,0.97) 50%,rgba(247,227,220,0.94) 100%);
        border:2px solid rgba(29,95,96,0.34);box-shadow:inset 0 0 0 4px rgba(255,255,255,0.48);"></div>"""),
]


def build_sprite_sheet_html():
    """Assemble all alpha UI pieces onto a single transparent sprite canvas."""
    items = []
    for _name, x, y, w, h, body in SPRITE_SPEC:
        items.append(
            f'<div style="position:absolute;left:{x}px;top:{y}px;width:{w}px;height:{h}px;overflow:visible;">{body}</div>'
        )
    return (
        "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
        "<style>*{box-sizing:border-box;margin:0;padding:0;}html,body{width:2000px;height:2520px;background:transparent;overflow:hidden;}</style>"
        "</head><body>" + "".join(items) + "</body></html>"
    )


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    browser = find_browser()

    bg_png = os.path.join(OUT_DIR, "ui_bg_qianli.png")
    render_html_to_png(browser, build_background_html(), 2560, 1440, bg_png, transparent=False)

    with tempfile.TemporaryDirectory() as tmp_dir:
        sheet_png = os.path.join(tmp_dir, "sheet.png")
        render_html_to_png(browser, build_sprite_sheet_html(), 2000, 2520, sheet_png, transparent=True)
        sheet = Image.open(sheet_png).convert("RGBA")
        for filename, x, y, w, h, _body in SPRITE_SPEC:
            tile = sheet.crop((x, y, x + w, y + h))
            tile.save(os.path.join(OUT_DIR, filename), format="PNG")

    print(f"Generated {1 + len(SPRITE_SPEC)} UI textures in {OUT_DIR}")


if __name__ == "__main__":
    main()
