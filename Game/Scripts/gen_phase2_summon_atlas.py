# -*- coding: utf-8 -*-
"""Generate Phase 2 Summon Atlas (2048x2048, 4x2 of 512x512) and manifest JSON.

Outputs:
  - Game/Content/Art/summons/T_SummonAtlas_2048.png
  - Game/Content/Art/summons/summon_atlas_manifest.json
  - Game/Content/Art/summons/preview/summon_<idx>_<key>.png (8 tiles for visual QA)
"""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import tempfile
from pathlib import Path
from PIL import Image

SCRIPT_DIR = Path(__file__).resolve().parent
GAME_DIR = SCRIPT_DIR.parent
OUT_DIR = GAME_DIR / "Content" / "Art" / "summons"
PREVIEW_DIR = OUT_DIR / "preview"

ATLAS_W = 2048
ATLAS_H = 2048
COLS = 4
ROWS = 2
TILE_SIZE = 512
RENDER_TILE_SIZE = 1024  # 2x supersampled rasterization -> LANCZOS downsample to 512
SAFE_MARGIN_PX = 24
FOOT_ANCHOR_Y_NORM = 0.88  # 88% from top (y = 450.56px inside 512x512)

# Qinglan ink-wash spirit palette (Unlit compatible)
INK = "#1B2420"
INK_MID = "#44524C"
INK_DARK = "#121815"
PAPER = "#FAF9F5"
QINGLU = "#2C6B57"
QINGLU_DEEP = "#1F4F40"
QINGLU_BRIGHT = "#52A88B"
QINGLU_LIGHT = "#DDF0E8"
VERMILION = "#C4543E"
VERMILION_BRIGHT = "#E87158"
VERMILION_DARK = "#7D2B1D"
GOLD = "#C9A227"
GOLD_BRIGHT = "#F0CE62"
GOLD_LIGHT = "#F7F0DA"
THUNDER = "#7C52B8"
THUNDER_LIGHT = "#D8C6F5"
BLOOD_DARK = "#5E191B"
BLOOD_LIGHT = "#E6A5A0"


def find_browser() -> str:
    env_bin = os.environ.get("CST_BROWSER_BIN", "").strip()
    if env_bin and os.path.isfile(env_bin):
        return env_bin
    for cmd in ("chrome", "msedge", "google-chrome", "chromium"):
        resolved = shutil.which(cmd)
        if resolved:
            return resolved
    roots = [
        os.environ.get("PROGRAMFILES", ""),
        os.environ.get("PROGRAMFILES(X86)", ""),
        os.environ.get("LOCALAPPDATA", ""),
    ]
    rels = [
        os.path.join("Google", "Chrome", "Application", "chrome.exe"),
        os.path.join("Microsoft", "Edge", "Application", "msedge.exe"),
    ]
    for root in roots:
        if not root:
            continue
        for rel in rels:
            cand = os.path.join(root, rel)
            if os.path.isfile(cand):
                return cand
    raise FileNotFoundError("Chrome/Edge browser executable not found")


def render_html_to_png(browser: str, html_text: str, width: int, height: int, out_png: Path) -> None:
    with tempfile.TemporaryDirectory() as tmp_dir:
        html_path = Path(tmp_dir) / "atlas.html"
        html_path.write_text(html_text, encoding="utf-8")
        url = "file:///" + str(html_path).replace("\\", "/")
        cmd = [
            browser,
            "--headless=new",
            "--disable-gpu",
            "--default-background-color=00000000",
            "--hide-scrollbars",
            "--no-first-run",
            "--no-default-browser-check",
            f"--window-size={width},{height}",
            "--force-device-scale-factor=1",
            "--run-all-compositor-stages-before-draw",
            f"--screenshot={out_png}",
            url,
        ]
        subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def base_ground_aura(cx: float, rx: float, col_main: str, col_glow: str) -> str:
    """Grounded spiritual seal ellipse centered at y=450 (88% of 512)."""
    return f"""
    <ellipse cx="{cx}" cy="448" rx="{rx}" ry="14" fill="{col_glow}" fill-opacity="0.28"/>
    <ellipse cx="{cx}" cy="448" rx="{rx * 0.78:.1f}" ry="9.5" fill="none" stroke="{col_main}" stroke-opacity="0.72" stroke-width="2.6"/>
    <ellipse cx="{cx}" cy="448" rx="{rx * 0.45:.1f}" ry="5" fill="{col_main}" fill-opacity="0.35"/>"""


def svg_guard_golem() -> str:
    # Index 0: 护卫灵傀 (青玉玄石傀儡虚影, 厚重盾姿, 面朝右)
    return f"""
    <svg width="1024" height="1024" viewBox="0 0 512 512">
      <defs>
        <linearGradient id="g0_body" x1="0" y1="0" x2="1" y2="1">
          <stop offset="0%" stop-color="{QINGLU_LIGHT}" stop-opacity="0.95"/>
          <stop offset="55%" stop-color="{QINGLU_BRIGHT}" stop-opacity="0.88"/>
          <stop offset="100%" stop-color="{QINGLU_DEEP}" stop-opacity="0.92"/>
        </linearGradient>
        <radialGradient id="g0_aura" cx="50%" cy="50%" r="50%">
          <stop offset="0%" stop-color="{QINGLU_BRIGHT}" stop-opacity="0.45"/>
          <stop offset="100%" stop-color="{QINGLU}" stop-opacity="0"/>
        </radialGradient>
      </defs>
      <circle cx="248" cy="285" r="155" fill="url(#g0_aura)"/>
      {base_ground_aura(252, 130, QINGLU, QINGLU_BRIGHT)}
      <!-- Rear floating shoulder -->
      <path d="M128,215 L178,184 L196,236 L142,258 Z" fill="{QINGLU_DEEP}" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <!-- Legs / heavy stone base -->
      <path d="M174,335 L154,442 L208,446 L226,346 Z" fill="{QINGLU_DEEP}" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <path d="M238,342 L254,444 L310,442 L292,334 Z" fill="url(#g0_body)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <!-- Heavy stone torso -->
      <path d="M150,185 L278,164 L318,224 L290,342 L174,342 L138,242 Z" fill="url(#g0_body)" stroke="{INK}" stroke-width="5.5" stroke-linejoin="round"/>
      <path d="M188,204 L256,196 L272,248 L224,274 L182,248 Z" fill="{PAPER}" fill-opacity="0.32" stroke="{QINGLU_DEEP}" stroke-width="3"/>
      <!-- Head (jade stone helm facing right) -->
      <path d="M204,116 L262,106 L292,144 L276,184 L208,184 L192,148 Z" fill="url(#g0_body)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <path d="M254,142 L280,140 L274,154 L250,154 Z" fill="{GOLD_BRIGHT}" stroke="{INK}" stroke-width="2.5"/>
      <path d="M226,90 L240,114 L214,118 Z" fill="{GOLD}" stroke="{INK}" stroke-width="3.5" stroke-linejoin="round"/>
      <!-- Floating rune shoulder right -->
      <path d="M282,172 L346,184 L334,232 L276,220 Z" fill="{QINGLU_LIGHT}" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <!-- Great Jade Shield held forward (right) -->
      <path d="M308,188 L412,216 L398,354 L346,412 L292,354 L286,222 Z" fill="url(#g0_body)" stroke="{INK}" stroke-width="6" stroke-linejoin="round"/>
      <path d="M318,210 L392,232 L382,342 L346,386 L308,342 L304,236 Z" fill="{PAPER}" fill-opacity="0.45" stroke="{GOLD}" stroke-width="4"/>
      <circle cx="348" cy="296" r="24" fill="{QINGLU_DEEP}" stroke="{GOLD_BRIGHT}" stroke-width="3.5"/>
      <path d="M348,278 A18,18 0 0 1 348,314 A9,9 0 0 1 348,296 A9,9 0 0 0 348,278 Z" fill="{GOLD_LIGHT}"/>
      <!-- Flowing spirit ribbons -->
      <path d="M138,242 Q96,282 110,336" fill="none" stroke="{QINGLU_BRIGHT}" stroke-width="6" stroke-linecap="round" stroke-opacity="0.72"/>
      <path d="M150,214 Q94,232 82,276" fill="none" stroke="{QINGLU_LIGHT}" stroke-width="4" stroke-linecap="round" stroke-opacity="0.8"/>
    </svg>"""


def svg_jade_sword_spirit() -> str:
    # Index 1: 青玉剑影 (凌厉悬空青芒飞剑法相, 面朝右)
    return f"""
    <svg width="1024" height="1024" viewBox="0 0 512 512">
      <defs>
        <linearGradient id="g1_blade" x1="0" y1="0" x2="1" y2="0">
          <stop offset="0%" stop-color="{QINGLU_DEEP}"/>
          <stop offset="50%" stop-color="{QINGLU_BRIGHT}"/>
          <stop offset="100%" stop-color="{PAPER}"/>
        </linearGradient>
        <radialGradient id="g1_aura" cx="50%" cy="48%" r="48%">
          <stop offset="0%" stop-color="{QINGLU_BRIGHT}" stop-opacity="0.42"/>
          <stop offset="100%" stop-color="{QINGLU}" stop-opacity="0"/>
        </radialGradient>
      </defs>
      <circle cx="256" cy="256" r="165" fill="url(#g1_aura)"/>
      {base_ground_aura(256, 126, QINGLU, QINGLU_BRIGHT)}
      <!-- Dynamic ink-wash sword arc trails -->
      <path d="M74,322 Q208,162 426,158" fill="none" stroke="{QINGLU_BRIGHT}" stroke-width="14" stroke-opacity="0.32" stroke-linecap="round"/>
      <path d="M96,356 Q230,224 442,238" fill="none" stroke="{QINGLU_LIGHT}" stroke-width="8" stroke-opacity="0.75" stroke-linecap="round"/>
      <!-- Rear escort sword -->
      <g transform="translate(178,195) rotate(22)">
        <polygon points="-76,-8 48,-10 84,0 48,10 -76,8" fill="url(#g1_blade)" stroke="{INK}" stroke-width="3.5"/>
        <rect x="-86" y="-20" width="12" height="40" rx="4" fill="{GOLD}" stroke="{INK}" stroke-width="3"/>
      </g>
      <!-- Lower escort sword -->
      <g transform="translate(216,338) rotate(-14)">
        <polygon points="-72,-7 46,-9 82,0 46,9 -72,7" fill="url(#g1_blade)" stroke="{INK}" stroke-width="3.5"/>
        <rect x="-82" y="-18" width="11" height="36" rx="4" fill="{GOLD}" stroke="{INK}" stroke-width="3"/>
      </g>
      <!-- Main Hero Jade Flying Sword pointing right-forward -->
      <g transform="translate(268,242) rotate(-6)">
        <path d="M-130,0 Q-168,-26 -196,-12 Q-168,6 -130,0 Z" fill="{QINGLU_BRIGHT}" fill-opacity="0.75"/>
        <polygon points="-108,-18 96,-22 168,0 96,22 -108,18" fill="url(#g1_blade)" stroke="{INK}" stroke-width="5.5" stroke-linejoin="round"/>
        <line x1="-94" y1="0" x2="146" y2="0" stroke="{PAPER}" stroke-width="3.5" stroke-opacity="0.9"/>
        <path d="M-114,-44 L-94,-16 L-94,16 L-114,44 L-128,18 L-128,-18 Z" fill="{GOLD_BRIGHT}" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
        <rect x="-156" y="-8" width="32" height="16" rx="5" fill="{INK}" stroke="{GOLD}" stroke-width="2.5"/>
        <circle cx="-164" cy="0" r="10" fill="{QINGLU_BRIGHT}" stroke="{INK}" stroke-width="3.5"/>
      </g>
      <!-- Flowing spirit tassel -->
      <path d="M108,266 Q66,308 82,366 Q116,342 138,376" fill="none" stroke="{QINGLU}" stroke-width="5" stroke-linecap="round"/>
      <circle cx="384" cy="146" r="6" fill="{GOLD_BRIGHT}"/>
      <circle cx="428" cy="200" r="5" fill="{QINGLU_LIGHT}"/>
    </svg>"""


def svg_karma_flame_imp() -> str:
    # Index 2: 业火灵童 (朱砂赤焰小灵体, 带业火纹路, 面朝右)
    return f"""
    <svg width="1024" height="1024" viewBox="0 0 512 512">
      <defs>
        <linearGradient id="g2_flame" x1="0" y1="1" x2="0.4" y2="0">
          <stop offset="0%" stop-color="{VERMILION_DARK}"/>
          <stop offset="50%" stop-color="{VERMILION}"/>
          <stop offset="100%" stop-color="{GOLD_BRIGHT}"/>
        </linearGradient>
        <radialGradient id="g2_aura" cx="50%" cy="52%" r="48%">
          <stop offset="0%" stop-color="{VERMILION_BRIGHT}" stop-opacity="0.45"/>
          <stop offset="100%" stop-color="{VERMILION}" stop-opacity="0"/>
        </radialGradient>
      </defs>
      <circle cx="256" cy="272" r="152" fill="url(#g2_aura)"/>
      {base_ground_aura(252, 118, VERMILION, VERMILION_BRIGHT)}
      <!-- Trailing flame tail -->
      <path d="M188,358 Q112,350 96,290 Q138,312 162,286 Q128,246 154,202 Q188,246 218,246 Z" fill="url(#g2_flame)" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <!-- Lower wisp legs -->
      <path d="M214,336 L192,438 L234,442 L252,350 Z" fill="{VERMILION_DARK}" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <path d="M262,340 L282,442 L322,434 L296,328 Z" fill="{VERMILION}" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <!-- Torso with karma lotus mark -->
      <path d="M196,220 Q254,200 304,226 L296,342 Q250,356 204,340 Z" fill="{PAPER}" fill-opacity="0.92" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <path d="M236,258 Q258,236 276,258 Q258,296 236,258 Z" fill="{VERMILION}"/>
      <path d="M220,278 Q256,304 292,276" fill="none" stroke="{VERMILION}" stroke-width="4.5" stroke-linecap="round"/>
      <!-- Flame scarf & shoulder halo -->
      <path d="M182,216 Q256,192 322,226 Q296,250 250,248 Q206,246 182,216 Z" fill="{VERMILION}" stroke="{INK}" stroke-width="4.5"/>
      <!-- Head & flaming crown -->
      <path d="M194,140 Q176,82 224,96 Q246,48 272,92 Q314,68 302,134 Q322,166 294,198 Q252,216 208,196 Q180,174 194,140 Z" fill="url(#g2_flame)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <circle cx="256" cy="158" r="40" fill="{PAPER}" stroke="{INK}" stroke-width="4.5"/>
      <!-- Fierce right-looking eye + brow -->
      <path d="M254,144 L292,138" stroke="{INK}" stroke-width="5" stroke-linecap="round"/>
      <ellipse cx="272" cy="156" rx="9" ry="7" fill="{VERMILION}" stroke="{INK}" stroke-width="3"/>
      <circle cx="275" cy="156" r="3" fill="{GOLD_BRIGHT}"/>
      <!-- Right arm thrusting karma fireball forward -->
      <path d="M294,240 L358,238 L348,274 L286,272 Z" fill="{PAPER}" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <circle cx="386" cy="248" r="34" fill="url(#g2_flame)" stroke="{INK}" stroke-width="4.5"/>
      <circle cx="390" cy="246" r="14" fill="{GOLD_BRIGHT}"/>
    </svg>"""


def svg_iron_shield_guard() -> str:
    # Index 3: 玄铁盾卫 (墨黑鎏金重甲玄盾虚影, 适配反击护卫, 面朝右)
    return f"""
    <svg width="1024" height="1024" viewBox="0 0 512 512">
      <defs>
        <linearGradient id="g3_iron" x1="0" y1="0" x2="1" y2="1">
          <stop offset="0%" stop-color="#3B4742"/>
          <stop offset="55%" stop-color="{INK}"/>
          <stop offset="100%" stop-color="#0E1311"/>
        </linearGradient>
        <radialGradient id="g3_aura" cx="50%" cy="50%" r="50%">
          <stop offset="0%" stop-color="{GOLD}" stop-opacity="0.34"/>
          <stop offset="100%" stop-color="{INK}" stop-opacity="0"/>
        </radialGradient>
      </defs>
      <circle cx="256" cy="276" r="154" fill="url(#g3_aura)"/>
      {base_ground_aura(252, 134, GOLD, GOLD_BRIGHT)}
      <!-- Ink cape billowing left -->
      <path d="M180,180 Q92,228 84,352 Q142,366 190,336 Z" fill="{INK_MID}" fill-opacity="0.82" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <!-- Heavy armored legs -->
      <path d="M172,334 L156,442 L212,444 L224,344 Z" fill="url(#g3_iron)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <path d="M236,338 L254,444 L314,442 L292,332 Z" fill="url(#g3_iron)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <!-- Armored chest with gold trim -->
      <path d="M154,178 L286,162 L316,232 L288,342 L176,342 L144,242 Z" fill="url(#g3_iron)" stroke="{INK}" stroke-width="5.5" stroke-linejoin="round"/>
      <path d="M184,204 L268,196 L282,258 L226,288 L178,256 Z" fill="none" stroke="{GOLD}" stroke-width="4"/>
      <!-- Horned Iron Helm facing right -->
      <path d="M202,114 L268,104 L298,144 L276,184 L204,184 L188,146 Z" fill="url(#g3_iron)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <path d="M214,108 L184,70 L236,96 Z" fill="{GOLD}" stroke="{INK}" stroke-width="3.5" stroke-linejoin="round"/>
      <path d="M256,142 L290,142 L280,156 L252,156 Z" fill="{GOLD_BRIGHT}"/>
      <!-- Massive Gold-rimmed Iron Tower Shield on right -->
      <path d="M298,170 L422,198 L412,364 L350,428 L288,364 L284,206 Z" fill="url(#g3_iron)" stroke="{GOLD}" stroke-width="7" stroke-linejoin="round"/>
      <path d="M312,190 L404,212 L396,354 L350,404 L304,354 L300,222 Z" fill="none" stroke="{INK}" stroke-width="4"/>
      <!-- Gold beast crest on shield -->
      <polygon points="352,248 380,278 368,326 352,340 336,326 324,278" fill="{GOLD_BRIGHT}" stroke="{INK}" stroke-width="3.5" stroke-linejoin="round"/>
      <circle cx="352" cy="288" r="10" fill="{VERMILION}" stroke="{INK}" stroke-width="2.5"/>
      <!-- Counter spike aura -->
      <path d="M416,246 L448,238 L422,272 M414,308 L452,312 L416,334" fill="{GOLD_BRIGHT}" stroke="{INK}" stroke-width="2.5" stroke-linejoin="round"/>
    </svg>"""


def svg_soul_talisman_soldier() -> str:
    # Index 4: 噬魂符兵 (古篆黄纸朱印纸人符兵, 适配穿刺/破防, 面朝右)
    return f"""
    <svg width="1024" height="1024" viewBox="0 0 512 512">
      <defs>
        <linearGradient id="g4_paper" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stop-color="{GOLD_LIGHT}"/>
          <stop offset="100%" stop-color="#E5D3A1"/>
        </linearGradient>
        <radialGradient id="g4_aura" cx="50%" cy="50%" r="50%">
          <stop offset="0%" stop-color="{VERMILION}" stop-opacity="0.32"/>
          <stop offset="100%" stop-color="{INK}" stop-opacity="0"/>
        </radialGradient>
      </defs>
      <circle cx="256" cy="274" r="148" fill="url(#g4_aura)"/>
      {base_ground_aura(252, 114, INK, VERMILION_BRIGHT)}
      <!-- Floating paper talisman aura shards -->
      <rect x="114" y="180" width="28" height="62" rx="4" transform="rotate(-18 128 211)" fill="url(#g4_paper)" stroke="{VERMILION}" stroke-width="3.5"/>
      <rect x="128" y="308" width="24" height="54" rx="4" transform="rotate(14 140 335)" fill="url(#g4_paper)" stroke="{VERMILION}" stroke-width="3.5"/>
      <!-- Paper-soldier lower skirt / legs -->
      <path d="M188,318 L156,438 L216,426 L246,442 L298,430 L282,318 Z" fill="url(#g4_paper)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <!-- Talisman Soldier Torso (folded paper robe) -->
      <path d="M174,192 L292,188 L306,326 L168,326 Z" fill="url(#g4_paper)" stroke="{INK}" stroke-width="5.5" stroke-linejoin="round"/>
      <path d="M184,210 L282,208 L290,312 L180,312 Z" fill="none" stroke="{VERMILION}" stroke-width="3.5"/>
      <!-- Cinnabar seal script on chest -->
      <path d="M234,224 V294 M210,244 H260 M214,268 H258" stroke="{VERMILION}" stroke-width="5" stroke-linecap="round"/>
      <!-- Head with hanging forehead talisman facing right -->
      <circle cx="236" cy="138" r="44" fill="url(#g4_paper)" stroke="{INK}" stroke-width="5"/>
      <path d="M254,132 L274,128 M254,146 L272,144" stroke="{INK}" stroke-width="4" stroke-linecap="round"/>
      <!-- Daoist cap + hanging cinnabar talisman strip -->
      <path d="M198,108 L272,102 L262,74 L212,78 Z" fill="{INK}" stroke="{INK}" stroke-width="3" stroke-linejoin="round"/>
      <rect x="270" y="96" width="24" height="72" rx="3" fill="{GOLD_LIGHT}" stroke="{VERMILION}" stroke-width="3.5"/>
      <path d="M282,108 V156 M276,122 H288 M276,140 H288" stroke="{VERMILION}" stroke-width="3" stroke-linecap="round"/>
      <!-- Piercing ink-cinnabar lance thrust right -->
      <path d="M266,246 L354,232 L346,264 L264,274 Z" fill="url(#g4_paper)" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <polygon points="334,218 456,226 346,272" fill="{INK}" stroke="{VERMILION}" stroke-width="4" stroke-linejoin="round"/>
      <line x1="348" y1="242" x2="438" y2="228" stroke="{VERMILION_BRIGHT}" stroke-width="3.5"/>
    </svg>"""


def svg_spirit_lotus_avatar() -> str:
    # Index 5: 聚灵法相 (青岚太极莲台光影, 适配回能/辅助光环, 面朝右微侧)
    return f"""
    <svg width="1024" height="1024" viewBox="0 0 512 512">
      <defs>
        <linearGradient id="g5_spirit" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0%" stop-color="{PAPER}" stop-opacity="0.96"/>
          <stop offset="65%" stop-color="{QINGLU_LIGHT}" stop-opacity="0.90"/>
          <stop offset="100%" stop-color="{QINGLU_BRIGHT}" stop-opacity="0.85"/>
        </linearGradient>
        <radialGradient id="g5_aura" cx="50%" cy="46%" r="50%">
          <stop offset="0%" stop-color="{QINGLU_BRIGHT}" stop-opacity="0.45"/>
          <stop offset="100%" stop-color="{QINGLU}" stop-opacity="0"/>
        </radialGradient>
      </defs>
      <circle cx="256" cy="242" r="165" fill="url(#g5_aura)"/>
      {base_ground_aura(256, 134, QINGLU, QINGLU_BRIGHT)}
      <!-- Halo ring behind spirit avatar -->
      <circle cx="246" cy="212" r="112" fill="none" stroke="{GOLD}" stroke-width="5" stroke-dasharray="18 8"/>
      <circle cx="246" cy="212" r="96" fill="none" stroke="{QINGLU_BRIGHT}" stroke-width="3.5" stroke-opacity="0.75"/>
      <!-- Lotus Pedestal aligned at y=448 (88%) -->
      <path d="M138,392 Q188,348 256,374 Q324,348 374,392 Q324,444 256,448 Q188,444 138,392 Z" fill="{QINGLU_BRIGHT}" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <path d="M174,386 Q216,338 256,368 Q296,338 338,386 Q296,426 256,430 Q216,426 174,386 Z" fill="{QINGLU_LIGHT}" stroke="{QINGLU_DEEP}" stroke-width="3.5"/>
      <path d="M214,384 Q256,336 298,384 Q256,418 214,384 Z" fill="{PAPER}" stroke="{QINGLU}" stroke-width="3"/>
      <!-- Seated Spirit Avatar Body -->
      <path d="M196,216 Q252,196 302,224 L326,356 Q256,376 178,356 Z" fill="url(#g5_spirit)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <path d="M216,232 Q256,256 292,232" fill="none" stroke="{QINGLU}" stroke-width="4"/>
      <!-- Flowing celestial sash -->
      <path d="M188,236 Q130,270 124,332 M302,238 Q366,266 376,326" fill="none" stroke="{QINGLU_BRIGHT}" stroke-width="6" stroke-linecap="round"/>
      <!-- Serene Head facing slightly right -->
      <circle cx="256" cy="154" r="42" fill="url(#g5_spirit)" stroke="{INK}" stroke-width="5"/>
      <path d="M236,118 Q256,78 278,118 Z" fill="{QINGLU_DEEP}" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>
      <circle cx="257" cy="96" r="8" fill="{GOLD_BRIGHT}" stroke="{INK}" stroke-width="2.5"/>
      <path d="M254,150 Q264,146 272,150 M278,150 Q284,146 290,150" fill="none" stroke="{INK}" stroke-width="3.5" stroke-linecap="round"/>
      <!-- Hands holding glowing spirit orb -->
      <circle cx="282" cy="276" r="22" fill="{GOLD_LIGHT}" stroke="{GOLD}" stroke-width="4"/>
      <circle cx="282" cy="276" r="10" fill="{QINGLU_BRIGHT}"/>
    </svg>"""


def svg_thunder_blade_spirit() -> str:
    # Index 6: 雷霆剑灵 (紫电金芒短剑灵影, 适配暴击斩首协战, 面朝右)
    return f"""
    <svg width="1024" height="1024" viewBox="0 0 512 512">
      <defs>
        <linearGradient id="g6_armor" x1="0" y1="0" x2="1" y2="1">
          <stop offset="0%" stop-color="{THUNDER_LIGHT}"/>
          <stop offset="55%" stop-color="{THUNDER}"/>
          <stop offset="100%" stop-color="#351E59"/>
        </linearGradient>
        <radialGradient id="g6_aura" cx="50%" cy="50%" r="50%">
          <stop offset="0%" stop-color="{THUNDER}" stop-opacity="0.45"/>
          <stop offset="100%" stop-color="{THUNDER}" stop-opacity="0"/>
        </radialGradient>
      </defs>
      <circle cx="256" cy="264" r="158" fill="url(#g6_aura)"/>
      {base_ground_aura(252, 124, THUNDER, THUNDER_LIGHT)}
      <!-- Lightning jagged arcs -->
      <polyline points="118,166 164,198 134,234 176,262" fill="none" stroke="{GOLD_BRIGHT}" stroke-width="5.5" stroke-linecap="round" stroke-linejoin="round"/>
      <polyline points="354,116 322,162 356,184 328,224" fill="none" stroke="{GOLD_BRIGHT}" stroke-width="5.5" stroke-linecap="round" stroke-linejoin="round"/>
      <!-- Agile lower wisp legs -->
      <path d="M196,326 L166,440 L214,432 L236,336 Z" fill="#351E59" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <path d="M248,332 L286,440 L328,430 L282,320 Z" fill="url(#g6_armor)" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <!-- Agile torso leaning forward -->
      <path d="M182,196 L284,180 L304,244 L274,332 L192,332 L166,246 Z" fill="url(#g6_armor)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <polygon points="236,216 218,256 238,256 226,298 264,248 242,248" fill="{GOLD_BRIGHT}"/>
      <!-- Sharp helm facing right -->
      <path d="M204,126 L264,110 L298,146 L276,184 L206,184 L192,150 Z" fill="url(#g6_armor)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <polygon points="220,114 196,74 244,102" fill="{GOLD_BRIGHT}" stroke="{INK}" stroke-width="3.5"/>
      <polygon points="256,144 288,142 278,156 254,156" fill="{GOLD_BRIGHT}"/>
      <!-- Thrusting Thunder Short-blade right -->
      <path d="M276,240 L344,230 L340,262 L274,268 Z" fill="{THUNDER_LIGHT}" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>
      <polygon points="342,226 458,214 432,256 340,266" fill="{GOLD_BRIGHT}" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <line x1="354" y1="246" x2="438" y2="226" stroke="{PAPER}" stroke-width="3.5"/>
      <rect x="330" y="216" width="14" height="58" rx="4" transform="rotate(-8 337 245)" fill="{THUNDER}" stroke="{INK}" stroke-width="3.5"/>
    </svg>"""


def svg_blood_bone_golem() -> str:
    # Index 7: 血煞骨傀 (暗红墨煞灵傀虚影, 适配高血献祭/吸血肉盾, 面朝右)
    return f"""
    <svg width="1024" height="1024" viewBox="0 0 512 512">
      <defs>
        <linearGradient id="g7_bone" x1="0" y1="0" x2="1" y2="1">
          <stop offset="0%" stop-color="{PAPER}"/>
          <stop offset="65%" stop-color="{BLOOD_LIGHT}"/>
          <stop offset="100%" stop-color="{BLOOD_DARK}"/>
        </linearGradient>
        <radialGradient id="g7_aura" cx="50%" cy="52%" r="50%">
          <stop offset="0%" stop-color="{VERMILION}" stop-opacity="0.44"/>
          <stop offset="100%" stop-color="{BLOOD_DARK}" stop-opacity="0"/>
        </radialGradient>
      </defs>
      <circle cx="252" cy="276" r="158" fill="url(#g7_aura)"/>
      {base_ground_aura(252, 134, VERMILION_DARK, VERMILION)}
      <!-- Bone spikes behind shoulders -->
      <polygon points="154,186 110,122 184,162" fill="url(#g7_bone)" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <polygon points="274,174 316,108 312,188" fill="url(#g7_bone)" stroke="{INK}" stroke-width="4.5" stroke-linejoin="round"/>
      <!-- Heavy dark blood legs -->
      <path d="M168,334 L152,442 L208,444 L224,344 Z" fill="{BLOOD_DARK}" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <path d="M240,338 L258,444 L318,442 L292,332 Z" fill="{INK}" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <!-- Hulking bone-ribbed torso -->
      <path d="M144,184 L286,166 L320,236 L288,342 L174,342 L134,244 Z" fill="{BLOOD_DARK}" stroke="{INK}" stroke-width="5.5" stroke-linejoin="round"/>
      <!-- Rib cage + glowing crimson core -->
      <path d="M180,214 Q230,228 282,212 M186,244 Q232,258 278,242 M194,274 Q234,286 270,272" fill="none" stroke="url(#g7_bone)" stroke-width="9" stroke-linecap="round"/>
      <polygon points="236,228 256,256 236,288 216,256" fill="{VERMILION_BRIGHT}" stroke="{GOLD_BRIGHT}" stroke-width="3"/>
      <!-- Horned skull mask facing right -->
      <path d="M198,118 L266,106 L300,148 L280,188 L206,188 L188,150 Z" fill="url(#g7_bone)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <polygon points="260,144 288,140 278,156 256,156" fill="{VERMILION_BRIGHT}" stroke="{INK}" stroke-width="2.5"/>
      <path d="M258,176 L270,188 L282,174" fill="none" stroke="{INK}" stroke-width="3.5"/>
      <!-- Massive blood-claw arm thrusting right -->
      <path d="M286,204 L374,236 L362,286 L280,256 Z" fill="url(#g7_bone)" stroke="{INK}" stroke-width="5" stroke-linejoin="round"/>
      <polygon points="370,234 446,216 392,256" fill="{VERMILION_BRIGHT}" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>
      <polygon points="372,256 452,262 382,278" fill="{VERMILION}" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>
      <polygon points="362,276 432,306 360,294" fill="{VERMILION_DARK}" stroke="{INK}" stroke-width="4" stroke-linejoin="round"/>
    </svg>"""


TEMPLATES = [
    {
        "index": 0,
        "key": "guard_golem",
        "name_zh": "护卫灵傀",
        "role": "万兽/护卫挡刀召唤物",
        "svg_fn": svg_guard_golem,
        "recommended_world_size_cm": [155.0, 155.0],
    },
    {
        "index": 1,
        "key": "jade_sword_spirit",
        "name_zh": "青玉剑影",
        "role": "连击/速攻协战召唤物",
        "svg_fn": svg_jade_sword_spirit,
        "recommended_world_size_cm": [155.0, 155.0],
    },
    {
        "index": 2,
        "key": "karma_flame_imp",
        "name_zh": "业火灵童",
        "role": "献祭/亡语灼烧与溢灵爆破召唤物",
        "svg_fn": svg_karma_flame_imp,
        "recommended_world_size_cm": [155.0, 155.0],
    },
    {
        "index": 3,
        "key": "iron_shield_guard",
        "name_zh": "玄铁盾卫",
        "role": "反击护卫召唤物",
        "svg_fn": svg_iron_shield_guard,
        "recommended_world_size_cm": [155.0, 155.0],
    },
    {
        "index": 4,
        "key": "soul_talisman_soldier",
        "name_zh": "噬魂符兵",
        "role": "穿刺/破防召唤物",
        "svg_fn": svg_soul_talisman_soldier,
        "recommended_world_size_cm": [155.0, 155.0],
    },
    {
        "index": 5,
        "key": "spirit_lotus_avatar",
        "name_zh": "聚灵法相",
        "role": "回能/辅助光环召唤物",
        "svg_fn": svg_spirit_lotus_avatar,
        "recommended_world_size_cm": [155.0, 155.0],
    },
    {
        "index": 6,
        "key": "thunder_blade_spirit",
        "name_zh": "雷霆剑灵",
        "role": "暴击斩首协战召唤物",
        "svg_fn": svg_thunder_blade_spirit,
        "recommended_world_size_cm": [155.0, 155.0],
    },
    {
        "index": 7,
        "key": "blood_bone_golem",
        "name_zh": "血煞骨傀",
        "role": "高血献祭/吸血肉盾召唤物",
        "svg_fn": svg_blood_bone_golem,
        "recommended_world_size_cm": [155.0, 155.0],
    },
]


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    PREVIEW_DIR.mkdir(parents=True, exist_ok=True)
    browser = find_browser()

    sheet_w = COLS * RENDER_TILE_SIZE
    sheet_h = ROWS * RENDER_TILE_SIZE
    divs = []
    for item in TEMPLATES:
        idx = item["index"]
        col = idx % COLS
        row = idx // COLS
        divs.append(
            f'<div style="position:absolute;left:{col * RENDER_TILE_SIZE}px;top:{row * RENDER_TILE_SIZE}px;'
            f'width:{RENDER_TILE_SIZE}px;height:{RENDER_TILE_SIZE}px;">{item["svg_fn"]()}</div>'
        )
    html = (
        "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
        f"<style>*{{margin:0;padding:0;box-sizing:border-box;}}html,body{{width:{sheet_w}px;height:{sheet_h}px;background:transparent;overflow:hidden;}}</style>"
        "</head><body>" + "".join(divs) + "</body></html>"
    )

    atlas_img = Image.new("RGBA", (ATLAS_W, ATLAS_H), (0, 0, 0, 0))
    with tempfile.TemporaryDirectory() as tmp_dir:
        raw_sheet_png = Path(tmp_dir) / "raw_4096x2048.png"
        render_html_to_png(browser, html, sheet_w, sheet_h, raw_sheet_png)
        raw_sheet = Image.open(raw_sheet_png).convert("RGBA")

        for item in TEMPLATES:
            idx = item["index"]
            col = idx % COLS
            row = idx // COLS
            hi_tile = raw_sheet.crop((
                col * RENDER_TILE_SIZE,
                row * RENDER_TILE_SIZE,
                (col + 1) * RENDER_TILE_SIZE,
                (row + 1) * RENDER_TILE_SIZE,
            ))
            tile_512 = hi_tile.resize((TILE_SIZE, TILE_SIZE), Image.Resampling.LANCZOS)
            atlas_img.paste(tile_512, (col * TILE_SIZE, row * TILE_SIZE))
            preview_path = PREVIEW_DIR / f"summon_{idx}_{item['key']}.png"
            tile_512.save(preview_path, format="PNG")

    atlas_path = OUT_DIR / "T_SummonAtlas_2048.png"
    atlas_img.save(atlas_path, format="PNG")

    manifest = {
        "schema_version": 1,
        "atlas_texture": "Game/Content/Art/summons/T_SummonAtlas_2048.png",
        "ue_asset_path": "/Game/Art/summons/T_SummonAtlas_2048.T_SummonAtlas_2048",
        "atlas_size": [ATLAS_W, ATLAS_H],
        "grid": {
            "cols": COLS,
            "rows": ROWS,
            "capacity_cols": ATLAS_W // TILE_SIZE,
            "capacity_rows": ATLAS_H // TILE_SIZE,
            "tile_size": [TILE_SIZE, TILE_SIZE],
            "uv_tile_size": [TILE_SIZE / ATLAS_W, TILE_SIZE / ATLAS_H],
            "safe_margin_px": SAFE_MARGIN_PX,
        },
        "default_facing": "Right",
        "foot_anchor_uv_y": FOOT_ANCHOR_Y_NORM,
        "default_world_size_cm": [155.0, 155.0],
        "quad_center_offset_z_cm": round((0.5 - (1.0 - FOOT_ANCHOR_Y_NORM)) * 155.0, 2),
        "nameplate_offset_z_cm": 175.0,
        "custom_data_contract": [
            {"index": 0, "name": "TileIndex", "range": "0..7", "default": 0.0, "desc": "Atlas slot index (col=floor(idx%4), row=floor(idx/4), uvScale=(0.25,0.25))"},
            {"index": 1, "name": "FlipX", "range": "1.0 or -1.0", "default": 1.0, "desc": "1.0=Myself(Right), -1.0=Enemy(Left)"},
            {"index": 2, "name": "HitFlash", "range": "0.0..1.0", "default": 0.0, "desc": "Hit flash blend toward white/vermilion"},
            {"index": 3, "name": "Dissolve", "range": "0.0..1.0", "default": 0.0, "desc": "Death/sacrifice dissolve progress (0=solid, 1=gone)"},
            {"index": 4, "name": "AnimPhase", "range": "float rad", "default": 0.0, "desc": "Idle breath / UV spirit-sway phase"},
            {"index": 5, "name": "ScaleX", "range": "float", "default": 1.0, "desc": "Squash & stretch X multiplier"},
            {"index": 6, "name": "ScaleZ", "range": "float", "default": 1.0, "desc": "Squash & stretch Z multiplier"},
        ],
        "templates": [
            {
                "index": item["index"],
                "key": item["key"],
                "name_zh": item["name_zh"],
                "role": item["role"],
                "col": item["index"] % COLS,
                "row": item["index"] // COLS,
                "uv": {
                    "u0": ((item["index"] % COLS) * TILE_SIZE) / ATLAS_W,
                    "v0": ((item["index"] // COLS) * TILE_SIZE) / ATLAS_H,
                    "u1": (((item["index"] % COLS) + 1) * TILE_SIZE) / ATLAS_W,
                    "v1": (((item["index"] // COLS) + 1) * TILE_SIZE) / ATLAS_H,
                },
                "foot_anchor_px": [TILE_SIZE * 0.5, round(TILE_SIZE * FOOT_ANCHOR_Y_NORM, 2)],
                "foot_anchor_norm": [0.5, FOOT_ANCHOR_Y_NORM],
                "recommended_world_size_cm": item["recommended_world_size_cm"],
                "preview_png": f"Game/Content/Art/summons/preview/summon_{item['index']}_{item['key']}.png",
            }
            for item in TEMPLATES
        ],
    }
    manifest_path = OUT_DIR / "summon_atlas_manifest.json"
    manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    verify_outputs(atlas_path, manifest_path)
    print(f"[ATLAS] {atlas_path} ({ATLAS_W}x{ATLAS_H})")
    print(f"[MANIFEST] {manifest_path} templates={len(manifest['templates'])}")
    return 0


def verify_outputs(atlas_path: Path, manifest_path: Path) -> None:
    if not atlas_path.is_file() or atlas_path.stat().st_size == 0:
        raise RuntimeError(f"Invalid atlas file: {atlas_path}")
    img = Image.open(atlas_path)
    if img.mode != "RGBA" or img.size != (ATLAS_W, ATLAS_H):
        raise RuntimeError(f"Expected {ATLAS_W}x{ATLAS_H} RGBA, got {img.size} {img.mode}")

    data = json.loads(manifest_path.read_text(encoding="utf-8"))
    templates = data.get("templates", [])
    if len(templates) != 8:
        raise RuntimeError(f"Expected 8 templates, got {len(templates)}")

    for idx, entry in enumerate(templates):
        if entry["index"] != idx:
            raise RuntimeError(f"Template index mismatch at {idx}: {entry['index']}")
        uv = entry["uv"]
        px0 = round(uv["u0"] * ATLAS_W)
        py0 = round(uv["v0"] * ATLAS_H)
        px1 = round(uv["u1"] * ATLAS_W)
        py1 = round(uv["v1"] * ATLAS_H)
        if (px1 - px0, py1 - py0) != (TILE_SIZE, TILE_SIZE):
            raise RuntimeError(f"Tile {idx} UV size mismatch: {(px0, py0, px1, py1)}")
        tile = img.crop((px0, py0, px1, py1))
        alpha = tile.split()[3]
        bbox = alpha.getbbox()
        if bbox is None:
            raise RuntimeError(f"Tile {idx} ({entry['key']}) is empty")
        m = SAFE_MARGIN_PX
        borders = (
            alpha.crop((0, 0, TILE_SIZE, m)).getextrema()[1],
            alpha.crop((0, TILE_SIZE - m, TILE_SIZE, TILE_SIZE)).getextrema()[1],
            alpha.crop((0, 0, m, TILE_SIZE)).getextrema()[1],
            alpha.crop((TILE_SIZE - m, 0, TILE_SIZE, TILE_SIZE)).getextrema()[1],
        )
        if any(v > 0 for v in borders):
            raise RuntimeError(f"Tile {idx} ({entry['key']}) violates {m}px margin: {borders}")
        print(f"[VERIFY] idx={idx} {entry['key']} uv=({uv['u0']},{uv['v0']},{uv['u1']},{uv['v1']}) bbox={bbox} margin_max={borders}")


if __name__ == "__main__":
    raise SystemExit(main())
