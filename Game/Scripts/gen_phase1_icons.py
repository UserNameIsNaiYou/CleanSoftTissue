# -*- coding: utf-8 -*-
"""Generate Phase 1 pill/talisman icons (36) and stage monster icons into Game/Content/Art/icons/.

Follows the Qinglan Bento palette (CleanSoftTissueUIStyle.h) and uses headless Chromium
to rasterize crisp 120x120 RGBA PNGs compatible with UI.SetAvatarPNG round clipping.
"""

from __future__ import annotations

import argparse
import base64
import json
import os
import subprocess
import tempfile
from pathlib import Path
from PIL import Image, ImageDraw

SCRIPT_DIR = Path(__file__).resolve().parent
GAME_DIR = SCRIPT_DIR.parent
REPO_ROOT = GAME_DIR.parent
PILLS_DIR = GAME_DIR / "Content" / "Art" / "icons" / "pills"
MONSTERS_DIR = GAME_DIR / "Content" / "Art" / "icons" / "monsters"
OCCULTISMS_DIR = GAME_DIR / "Content" / "Art" / "icons" / "occultisms"
MON_UASSET_DIR = GAME_DIR / "Content" / "Art" / "spines" / "monsters"
XDDQ_MONSTER_ICONS = REPO_ROOT / "XDDQ" / "art" / "05_monster" / "icon"
XDDQ_MONSTER_SPINE = REPO_ROOT / "XDDQ" / "art" / "05_monster" / "spine"

# Qinglan Bento palette
PAPER = "#FAF9F5"
PAPER_2 = "#F4F2EC"
INK = "#1B2420"
INK_MID = "#5C6762"
INK_DIM = "#8B9791"
QINGLU = "#2C6B57"
QINGLU_DEEP = "#1F4F40"
QINGLU_LIGHT = "#E7F1EC"
VERMILION = "#C4543E"
VERMILION_LIGHT = "#F7E9E5"
GOLD = "#C9A227"
GOLD_TEXT = "#8A6D12"
GOLD_LIGHT = "#F7F0DA"

TIER_RING = {
    1: (INK_MID, "#E6E4DC", INK_MID),
    2: (QINGLU, QINGLU_LIGHT, QINGLU),
    3: (QINGLU_DEEP, "#DCEBE3", GOLD),
    4: (GOLD, GOLD_LIGHT, VERMILION),
    5: (VERMILION, GOLD_LIGHT, GOLD),
}

READY_MONSTER_IDS = [
    "100001", "100002", "100003", "100004", "100005",
    "100009",
    "101001", "101002", "101003", "101004", "101005",
]

# Monsters missing from XDDQ/art/05_monster/icon/ but backed by Spine atlases in XDDQ/art/05_monster/spine/
# Tuple: (monster_id, crop_norm_cx, crop_norm_cy, crop_norm_half, slot_overrides)
SPINE_MONSTER_HEAD_CROPS = [
    ("100006", 0.38, 0.34, 0.24, {}),             # 血蜈蚣: head & upper shoulder armor
    ("100007", 0.50, 0.33, 0.22, {"5": "6"}),     # 黄耳: open-eye attachment '6' + wolf head/hood
    ("100008", 0.45, 0.28, 0.23, {}),             # 沙罗慢蛇: lizard head & red scarf
]


def find_browser() -> str:
    env_bin = os.environ.get("CST_BROWSER_BIN", "").strip()
    if env_bin and os.path.isfile(env_bin):
        return env_bin
    for cmd in ("chrome", "msedge", "google-chrome", "chromium"):
        resolved = shutil.which(cmd) if "shutil" in globals() else None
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
        html_path = Path(tmp_dir) / "render.html"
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


def tier_pips_svg(tier: int, color: str) -> str:
    spacing = 8
    start_x = 60 - ((tier - 1) * spacing) / 2.0
    pips = []
    for i in range(tier):
        cx = start_x + i * spacing
        pips.append(f'<circle cx="{cx:.1f}" cy="100" r="2.5" fill="{color}"/>')
    return "".join(pips)


def motif_svg(kind: str, primary: str, accent: str) -> str:
    if kind == "attack":
        return f"""
        <g transform="translate(60,57)">
          <path d="M-2,-28 L5,-18 L4,14 L-4,14 L-5,-18 Z" fill="{primary}" stroke="{INK}" stroke-width="1.8" stroke-linejoin="round"/>
          <path d="M-12,12 L12,12" stroke="{accent}" stroke-width="3.2" stroke-linecap="round"/>
          <path d="M-2,14 L2,14 L2,24 L-2,24 Z" fill="{INK}"/>
          <circle cx="0" cy="26" r="3.2" fill="{accent}"/>
          <path d="M-19,-8 Q-12,-20 -6,-23 M19,-8 Q12,-20 6,-23" stroke="{accent}" stroke-width="2" fill="none" stroke-linecap="round"/>
        </g>"""
    if kind == "defense":
        return f"""
        <g transform="translate(60,57)">
          <path d="M0,-25 L20,-16 L18,4 Q15,20 0,27 Q-15,20 -18,4 L-20,-16 Z"
                fill="{primary}" fill-opacity="0.16" stroke="{primary}" stroke-width="3" stroke-linejoin="round"/>
          <path d="M0,-17 L13,-11 L11,3 Q9,14 0,19 Q-9,14 -11,3 L-13,-11 Z"
                fill="{accent}" fill-opacity="0.24" stroke="{INK}" stroke-width="1.6"/>
          <path d="M0,-12 V14 M-8,-2 H8" stroke="{INK}" stroke-width="2.2" stroke-linecap="round"/>
        </g>"""
    if kind == "maxhp":
        return f"""
        <g transform="translate(60,57)">
          <path d="M0,-25 C12,-10 19,0 19,10 A19,19 0 1 1 -19,10 C-19,0 -12,-10 0,-25 Z"
                fill="{primary}" fill-opacity="0.22" stroke="{primary}" stroke-width="2.8" stroke-linejoin="round"/>
          <path d="M-7,7 A9,9 0 0 0 8,14" stroke="{accent}" stroke-width="2.4" fill="none" stroke-linecap="round"/>
          <path d="M0,1 V13 M-6,7 H6" stroke="{INK}" stroke-width="2.4" stroke-linecap="round"/>
        </g>"""
    if kind == "speed":
        return f"""
        <g transform="translate(60,57)">
          <path d="M-22,12 Q-6,-18 22,-22 Q12,-2 6,10 Q-4,16 -22,12 Z"
                fill="{primary}" fill-opacity="0.22" stroke="{primary}" stroke-width="2.6" stroke-linejoin="round"/>
          <path d="M-16,4 Q2,-8 17,-17" stroke="{INK}" stroke-width="2" fill="none" stroke-linecap="round"/>
          <path d="M-20,18 H6 M-13,24 H14" stroke="{accent}" stroke-width="2.4" stroke-linecap="round"/>
        </g>"""
    if kind == "dual_atk_def":
        return f"""
        <g transform="translate(60,57)">
          <path d="M-6,-22 L8,-14 L7,6 Q5,16 -6,21 Q-17,16 -19,6 L-20,-14 Z"
                fill="{VERMILION_LIGHT}" stroke="{VERMILION}" stroke-width="2.2"/>
          <path d="M-12,18 L20,-20" stroke="{QINGLU}" stroke-width="3.6" stroke-linecap="round"/>
          <path d="M12,-20 L21,-21 L20,-12" fill="none" stroke="{QINGLU}" stroke-width="2.4" stroke-linecap="round"/>
          <path d="M-15,9 L-6,18" stroke="{INK}" stroke-width="2.6" stroke-linecap="round"/>
        </g>"""
    if kind == "dual_def_spd":
        return f"""
        <g transform="translate(60,57)">
          <path d="M-22,16 L-10,-12 L0,2 L11,-17 L22,16 Z"
                fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.4" stroke-linejoin="round"/>
          <path d="M-16,22 H16" stroke="{INK}" stroke-width="2.4" stroke-linecap="round"/>
          <path d="M-20,-16 H-2 M-14,-22 H4" stroke="{VERMILION}" stroke-width="2.2" stroke-linecap="round" stroke-dasharray="4 3"/>
        </g>"""
    if kind == "dual_hp_def":
        return f"""
        <g transform="translate(60,57)">
          <path d="M0,-24 C11,-10 17,0 17,9 A17,17 0 1 1 -17,9 C-17,0 -11,-10 0,-24 Z"
                fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.6"/>
          <path d="M0,-8 Q9,-1 6,10 Q0,16 -6,10 Q-9,-1 0,-8 Z" fill="{VERMILION}" fill-opacity="0.82"/>
        </g>"""
    if kind == "dual_spd_hp":
        return f"""
        <g transform="translate(60,57)">
          <path d="M-18,12 C-16,-10 4,-22 22,-18 C12,-4 10,8 -4,14 Z"
                fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.5" stroke-linejoin="round"/>
          <path d="M-18,-6 Q0,-14 14,-12" stroke="{INK}" stroke-width="1.8" fill="none"/>
          <path d="M6,10 L18,22 M18,10 L6,22" stroke="{VERMILION}" stroke-width="2.6" stroke-linecap="round"/>
        </g>"""
    if kind == "dual_dodge_atk":
        return f"""
        <g transform="translate(60,57)">
          <ellipse cx="-7" cy="2" rx="11" ry="18" fill="none" stroke="{INK_DIM}" stroke-width="2" stroke-dasharray="4 3"/>
          <ellipse cx="6" cy="-2" rx="11" ry="18" fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.6"/>
          <path d="M2,-10 L10,-2 L2,6" fill="none" stroke="{VERMILION}" stroke-width="2.4" stroke-linecap="round"/>
        </g>"""
    if kind == "dual_crit_dodge":
        return f"""
        <g transform="translate(60,57)">
          <path d="M4,-24 L-12,2 H1 L-6,24 L15,-4 H2 Z"
                fill="{GOLD_LIGHT}" stroke="{QINGLU}" stroke-width="2.4" stroke-linejoin="round"/>
          <circle cx="-13" cy="-14" r="5" fill="none" stroke="{VERMILION}" stroke-width="2"/>
          <path d="M-17,-18 L-9,-10" stroke="{VERMILION}" stroke-width="2"/>
        </g>"""
    if kind == "dual_def_crit":
        return f"""
        <g transform="translate(60,57)">
          <polygon points="0,-24 20,-12 20,12 0,24 -20,12 -20,-12"
                   fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.6"/>
          <polygon points="0,-13 11,-6 11,6 0,13 -11,6 -11,-6"
                   fill="none" stroke="{GOLD}" stroke-width="2"/>
          <path d="M-10,10 L10,-10" stroke="{VERMILION}" stroke-width="2.4" stroke-linecap="round"/>
        </g>"""
    if kind == "dual_gold_hp":
        return f"""
        <g transform="translate(60,57)">
          <circle cx="0" cy="-2" r="20" fill="{GOLD_LIGHT}" stroke="{GOLD}" stroke-width="2.8"/>
          <rect x="-7" y="-9" width="14" height="14" fill="{PAPER}" stroke="{QINGLU}" stroke-width="2.2"/>
          <path d="M-14,20 H14" stroke="{VERMILION}" stroke-width="2.6" stroke-linecap="round"/>
        </g>"""
    if kind == "dual_combo_def":
        return f"""
        <g transform="translate(60,57)">
          <circle cx="-13" cy="10" r="6" fill="{QINGLU}" stroke="{INK}" stroke-width="1.4"/>
          <circle cx="0" cy="-2" r="7" fill="{GOLD}" stroke="{INK}" stroke-width="1.4"/>
          <circle cx="13" cy="-14" r="6" fill="{QINGLU}" stroke="{INK}" stroke-width="1.4"/>
          <path d="M-13,10 L0,-2 L13,-14" stroke="{INK}" stroke-width="2"/>
          <path d="M6,10 L18,22 M18,10 L6,22" stroke="{VERMILION}" stroke-width="2.4" stroke-linecap="round"/>
        </g>"""
    if kind == "dual_pet_atk":
        return f"""
        <g transform="translate(60,57)">
          <ellipse cx="0" cy="7" rx="12" ry="10" fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.5"/>
          <circle cx="-14" cy="-7" r="4.5" fill="{QINGLU}"/>
          <circle cx="-4" cy="-15" r="4.5" fill="{QINGLU}"/>
          <circle cx="7" cy="-15" r="4.5" fill="{QINGLU}"/>
          <circle cx="15" cy="-6" r="4.5" fill="{QINGLU}"/>
          <path d="M-15,19 L15,-3" stroke="{VERMILION}" stroke-width="2.2" stroke-linecap="round"/>
        </g>"""
    if kind == "dual_stun_spd":
        return f"""
        <g transform="translate(60,57)">
          <path d="M-14,14 L-11,-8 Q0,-24 11,-8 L14,14 Z"
                fill="{GOLD_LIGHT}" stroke="{QINGLU}" stroke-width="2.5" stroke-linejoin="round"/>
          <line x1="-18" y1="14" x2="18" y2="14" stroke="{INK}" stroke-width="2.4" stroke-linecap="round"/>
          <circle cx="0" cy="19" r="3.5" fill="{VERMILION}"/>
        </g>"""
    if kind == "dual_berserk":
        return f"""
        <g transform="translate(60,57)">
          <path d="M-4,-24 L6,-14 L4,14 L-6,14 L-8,-14 Z" fill="{VERMILION}" stroke="{INK}" stroke-width="1.8"/>
          <path d="M-16,-14 Q-10,-26 0,-22 M16,-14 Q10,-26 0,-22" fill="none" stroke="{QINGLU}" stroke-width="2.8" stroke-linecap="round"/>
          <path d="M-14,14 H10" stroke="{GOLD}" stroke-width="3" stroke-linecap="round"/>
          <circle cx="-1" cy="22" r="3" fill="{VERMILION}"/>
        </g>"""
    if kind == "dual_titan":
        return f"""
        <g transform="translate(60,57)">
          <path d="M-23,18 L-12,-14 L0,-24 L12,-14 L23,18 Z"
                fill="{GOLD_LIGHT}" stroke="{QINGLU_DEEP}" stroke-width="2.6" stroke-linejoin="round"/>
          <path d="M0,-24 V18 M-12,-4 H12" stroke="{GOLD_TEXT}" stroke-width="2"/>
          <path d="M-18,22 H18" stroke="{VERMILION}" stroke-width="2.6" stroke-linecap="round"/>
        </g>"""
    if kind == "counter_antidodge":
        return f"""
        <g transform="translate(60,60)">
          <path d="M-20,0 Q0,-16 20,0 Q0,16 -20,0 Z" fill="{PAPER}" stroke="{INK}" stroke-width="2.4"/>
          <circle cx="0" cy="0" r="6.5" fill="{QINGLU}"/>
          <circle cx="0" cy="0" r="2.5" fill="{GOLD_LIGHT}"/>
          <path d="M0,-18 V-11 M0,11 V18" stroke="{VERMILION}" stroke-width="2.2" stroke-linecap="round"/>
        </g>"""
    if kind == "counter_anticrit":
        return f"""
        <g transform="translate(60,60)">
          <circle cx="0" cy="0" r="18" fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.4"/>
          <polygon points="0,-11 10,0 0,11 -10,0" fill="{PAPER}" stroke="{INK}" stroke-width="2"/>
          <circle cx="0" cy="0" r="3" fill="{VERMILION}"/>
        </g>"""
    if kind == "counter_antistun":
        return f"""
        <g transform="translate(60,60)">
          <path d="M0,-18 Q10,-4 0,16 Q-10,-4 0,-18 Z" fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.2"/>
          <path d="M0,16 Q16,8 17,-8 Q5,-3 0,16 Z" fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2"/>
          <path d="M0,16 Q-16,8 -17,-8 Q-5,-3 0,16 Z" fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2"/>
          <circle cx="0" cy="18" r="2.5" fill="{VERMILION}"/>
        </g>"""
    if kind == "occ_131001":
        # 招财灵鼠: T1 素墨/浅青, 灵鼠 + 铜钱/元宝
        return f"""
        <g transform="translate(60,57)">
          <ellipse cx="-2" cy="8" rx="15" ry="12" fill="{QINGLU_LIGHT}" stroke="{INK}" stroke-width="2.2"/>
          <circle cx="-11" cy="-6" r="5" fill="{QINGLU_LIGHT}" stroke="{INK}" stroke-width="2"/>
          <circle cx="7" cy="-6" r="5" fill="{QINGLU_LIGHT}" stroke="{INK}" stroke-width="2"/>
          <circle cx="-6" cy="5" r="1.8" fill="{INK}"/>
          <circle cx="3" cy="5" r="1.8" fill="{INK}"/>
          <path d="M12,12 Q22,8 20,-4" fill="none" stroke="{INK_MID}" stroke-width="2" stroke-linecap="round"/>
          <circle cx="11" cy="-14" r="9.5" fill="{GOLD_LIGHT}" stroke="{GOLD_TEXT}" stroke-width="2"/>
          <rect x="7.5" y="-17.5" width="7" height="7" fill="{PAPER}" stroke="{GOLD_TEXT}" stroke-width="1.4"/>
          <path d="M-21,15 Q-14,12 -9,14 M-21,20 Q-14,18 -9,19" stroke="{INK_MID}" stroke-width="1.4" stroke-linecap="round"/>
        </g>"""
    if kind == "occ_131002":
        # 炼丹童子: T1 素墨/浅青, 丹炉 + 小葫芦
        return f"""
        <g transform="translate(60,57)">
          <ellipse cx="-5" cy="8" rx="14" ry="11" fill="{QINGLU_LIGHT}" stroke="{INK}" stroke-width="2.2"/>
          <path d="M-15,-1 H5" stroke="{INK}" stroke-width="2.4" stroke-linecap="round"/>
          <path d="M-12,18 L-14,24 M2,18 L4,24" stroke="{INK}" stroke-width="2.4" stroke-linecap="round"/>
          <path d="M-8,-4 Q-12,-14 -4,-19 Q2,-24 -2,-29" fill="none" stroke="{QINGLU}" stroke-width="2" stroke-linecap="round"/>
          <circle cx="15" cy="-4" r="5.5" fill="{GOLD_LIGHT}" stroke="{INK_MID}" stroke-width="1.8"/>
          <circle cx="15" cy="7" r="7.5" fill="{GOLD_LIGHT}" stroke="{INK_MID}" stroke-width="1.8"/>
          <path d="M11,1 H19" stroke="{VERMILION}" stroke-width="2" stroke-linecap="round"/>
        </g>"""
    if kind == "occ_132001":
        # 疾风货郎: T2 松绿, 风翼 + 行囊/货铃
        return f"""
        <g transform="translate(60,57)">
          <path d="M-22,2 Q-8,-20 18,-22 Q10,-5 2,5 Q-10,10 -22,2 Z"
                fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.4" stroke-linejoin="round"/>
          <path d="M-16,-4 Q0,-14 14,-17" fill="none" stroke="{INK}" stroke-width="1.8" stroke-linecap="round"/>
          <path d="M-2,6 L14,6 L17,22 L-5,22 Z" fill="{GOLD_LIGHT}" stroke="{QINGLU_DEEP}" stroke-width="2.2" stroke-linejoin="round"/>
          <path d="M2,6 Q6,-1 10,6" fill="none" stroke="{QINGLU_DEEP}" stroke-width="2"/>
          <circle cx="6" cy="14" r="3" fill="{GOLD}"/>
        </g>"""
    if kind == "occ_132002":
        # 化灵鼎: T2 松绿, 青铜小鼎 + 灵气回流
        return f"""
        <g transform="translate(60,57)">
          <path d="M-14,-4 H14 L12,12 Q0,20 -12,12 Z"
                fill="{QINGLU_LIGHT}" stroke="{QINGLU}" stroke-width="2.4" stroke-linejoin="round"/>
          <path d="M-18,-6 Q-18,-13 -12,-10 M18,-6 Q18,-13 12,-10" fill="none" stroke="{QINGLU_DEEP}" stroke-width="2.4" stroke-linecap="round"/>
          <path d="M-9,15 L-11,23 M9,15 L11,23 M0,17 V24" stroke="{INK}" stroke-width="2.4" stroke-linecap="round"/>
          <path d="M-14,-16 A16,12 0 0 1 14,-16" fill="none" stroke="{GOLD}" stroke-width="2.2" stroke-linecap="round"/>
          <path d="M10,-20 L15,-16 L10,-12" fill="none" stroke="{GOLD}" stroke-width="2" stroke-linecap="round"/>
        </g>"""
    if kind == "occ_133001":
        # 聚星台: T3 松绿/鎏金, 星盘 + 三星升阶光芒
        return f"""
        <g transform="translate(60,57)">
          <polygon points="0,-24 19,-13 19,11 0,22 -19,11 -19,-13"
                   fill="{QINGLU_LIGHT}" stroke="{QINGLU_DEEP}" stroke-width="2.2"/>
          <circle cx="0" cy="-1" r="13" fill="none" stroke="{GOLD}" stroke-width="1.6" stroke-dasharray="4 3"/>
          <polygon points="0,-16 2.6,-9 9.5,-9 4,-4.5 6,2 0,-2 -6,2 -4,-4.5 -9.5,-9 -2.6,-9" fill="{GOLD}"/>
          <circle cx="-11" cy="8" r="3.5" fill="{QINGLU}" stroke="{GOLD}" stroke-width="1.2"/>
          <circle cx="11" cy="8" r="3.5" fill="{QINGLU}" stroke="{GOLD}" stroke-width="1.2"/>
          <path d="M0,-22 V-27 M-17,-12 L-22,-15 M17,-12 L22,-15" stroke="{GOLD}" stroke-width="2" stroke-linecap="round"/>
        </g>"""
    if kind == "occ_134001":
        # 玄铁熔炉: T4 鎏金, 玄铁锻炉 + 金铁护盾
        return f"""
        <g transform="translate(60,57)">
          <path d="M-18,-2 H18 L15,19 Q0,26 -15,19 Z"
                fill="{INK}" fill-opacity="0.88" stroke="{GOLD}" stroke-width="2.4" stroke-linejoin="round"/>
          <path d="M-9,-2 Q-6,-18 0,-24 Q6,-18 9,-2" fill="{VERMILION}" stroke="{GOLD}" stroke-width="1.8"/>
          <path d="M0,-18 L8,-13 L7,-3 Q5,4 0,7 Q-5,4 -7,-3 L-8,-13 Z"
                fill="{GOLD_LIGHT}" stroke="{GOLD_TEXT}" stroke-width="1.6" transform="translate(0,11)"/>
          <path d="M-21,6 H-16 M16,6 H21" stroke="{GOLD}" stroke-width="2.6" stroke-linecap="round"/>
        </g>"""
    raise ValueError(f"Unknown motif kind: {kind}")


def build_base_pill_svg(stat_kind: str, tier: int) -> str:
    ring, fill_tint, accent = TIER_RING[tier]
    pips = tier_pips_svg(tier, ring)
    motif = motif_svg(stat_kind, ring, accent)
    return f"""
    <svg width="240" height="240" viewBox="0 0 120 120">
      <defs>
        <radialGradient id="bg_{stat_kind}_{tier}" cx="50%" cy="42%" r="55%">
          <stop offset="0%" stop-color="#FFFFFF"/>
          <stop offset="72%" stop-color="{PAPER}"/>
          <stop offset="100%" stop-color="{fill_tint}"/>
        </radialGradient>
      </defs>
      <circle cx="60" cy="60" r="50" fill="url(#bg_{stat_kind}_{tier})" stroke="{ring}" stroke-width="3.4"/>
      <circle cx="60" cy="60" r="44.5" fill="none" stroke="{accent}" stroke-opacity="0.45" stroke-width="1.3" stroke-dasharray="6 3"/>
      {motif}
      {pips}
    </svg>"""


def build_dual_pill_svg(kind: str, tier: int) -> str:
    pips = tier_pips_svg(tier, GOLD_TEXT if tier >= 3 else INK_MID)
    motif = motif_svg(kind, QINGLU, VERMILION)
    return f"""
    <svg width="240" height="240" viewBox="0 0 120 120">
      <defs>
        <linearGradient id="split_{kind}" x1="0" y1="0" x2="1" y2="0">
          <stop offset="0%" stop-color="{QINGLU_LIGHT}"/>
          <stop offset="48%" stop-color="{PAPER}"/>
          <stop offset="52%" stop-color="{PAPER}"/>
          <stop offset="100%" stop-color="{VERMILION_LIGHT}"/>
        </linearGradient>
      </defs>
      <circle cx="60" cy="60" r="50" fill="url(#split_{kind})"/>
      <path d="M60,10 A50,50 0 0 0 60,110" fill="none" stroke="{QINGLU}" stroke-width="4" stroke-linecap="round"/>
      <path d="M60,10 A50,50 0 0 1 60,110" fill="none" stroke="{VERMILION}" stroke-width="4" stroke-linecap="round"/>
      <circle cx="60" cy="10" r="3" fill="{GOLD}"/>
      <circle cx="60" cy="110" r="3" fill="{GOLD}"/>
      <circle cx="60" cy="60" r="43.5" fill="none" stroke="#D4D1C6" stroke-width="1.2"/>
      {motif}
      {pips}
    </svg>"""


def build_counter_talisman_svg(kind: str, tier: int) -> str:
    pips = tier_pips_svg(tier, VERMILION)
    motif = motif_svg(kind, QINGLU, VERMILION)
    return f"""
    <svg width="240" height="240" viewBox="0 0 120 120">
      <circle cx="60" cy="60" r="50" fill="{PAPER_2}" stroke="{GOLD}" stroke-width="2.4"/>
      <rect x="31" y="18" width="58" height="84" rx="6" fill="{GOLD_LIGHT}" stroke="{VERMILION}" stroke-width="2.4"/>
      <rect x="35" y="22" width="50" height="76" rx="4" fill="none" stroke="{GOLD}" stroke-width="1.2"/>
      <rect x="47" y="14" width="26" height="10" rx="2" fill="{VERMILION}"/>
      {motif}
      {pips}
    </svg>"""


PILL_SPECS: list[tuple[str, str]] = []
for stat in ("attack", "defense", "maxhp", "speed"):
    for t in range(1, 6):
        PILL_SPECS.append((f"{stat}_t{t}.png", build_base_pill_svg(stat, t)))

DUAL_SPECS = [
    ("dual_atk_def_t1.png", "dual_atk_def", 1),
    ("dual_def_spd_t1.png", "dual_def_spd", 1),
    ("dual_hp_def_t1.png", "dual_hp_def", 1),
    ("dual_spd_hp_t1.png", "dual_spd_hp", 1),
    ("dual_dodge_atk_t2.png", "dual_dodge_atk", 2),
    ("dual_crit_dodge_t2.png", "dual_crit_dodge", 2),
    ("dual_def_crit_t2.png", "dual_def_crit", 2),
    ("dual_gold_hp_t2.png", "dual_gold_hp", 2),
    ("dual_combo_def_t3.png", "dual_combo_def", 3),
    ("dual_pet_atk_t3.png", "dual_pet_atk", 3),
    ("dual_stun_spd_t3.png", "dual_stun_spd", 3),
    ("dual_berserk_t4.png", "dual_berserk", 4),
    ("dual_titan_t4.png", "dual_titan", 4),
]
for fname, kind, t in DUAL_SPECS:
    PILL_SPECS.append((fname, build_dual_pill_svg(kind, t)))

COUNTER_SPECS = [
    ("counter_antidodge_t2.png", "counter_antidodge", 2),
    ("counter_anticrit_t3.png", "counter_anticrit", 3),
    ("counter_antistun_t3.png", "counter_antistun", 3),
]
for fname, kind, t in COUNTER_SPECS:
    PILL_SPECS.append((fname, build_counter_talisman_svg(kind, t)))

SHOP_OCCULTISM_SPECS = [
    ("131001.png", "occ_131001", 1),
    ("131002.png", "occ_131002", 1),
    ("132001.png", "occ_132001", 2),
    ("132002.png", "occ_132002", 2),
    ("133001.png", "occ_133001", 3),
    ("134001.png", "occ_134001", 4),
]


def render_svg_specs_to_dir(browser: str, specs: list[tuple[str, str]], out_dir: Path, cols: int = 6) -> int:
    out_dir.mkdir(parents=True, exist_ok=True)
    cell = 240
    rows = (len(specs) + cols - 1) // cols
    sheet_w = cols * cell
    sheet_h = rows * cell

    tiles = []
    for idx, (_fname, svg) in enumerate(specs):
        r = idx // cols
        c = idx % cols
        tiles.append(
            f'<div style="position:absolute;left:{c * cell}px;top:{r * cell}px;width:{cell}px;height:{cell}px;">{svg}</div>'
        )
    html = (
        "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
        f"<style>*{{margin:0;padding:0;box-sizing:border-box;}}html,body{{width:{sheet_w}px;height:{sheet_h}px;background:transparent;overflow:hidden;}}</style>"
        "</head><body>" + "".join(tiles) + "</body></html>"
    )

    with tempfile.TemporaryDirectory() as tmp_dir:
        sheet_path = Path(tmp_dir) / "icons_sheet.png"
        render_html_to_png(browser, html, sheet_w, sheet_h, sheet_path)
        sheet = Image.open(sheet_path).convert("RGBA")
        for idx, (fname, _svg) in enumerate(specs):
            r = idx // cols
            c = idx % cols
            tile = sheet.crop((c * cell, r * cell, (c + 1) * cell, (r + 1) * cell))
            out_img = tile.resize((120, 120), Image.Resampling.LANCZOS)
            out_img.save(out_dir / fname, format="PNG")
    return len(specs)


def generate_pills(browser: str) -> int:
    return render_svg_specs_to_dir(browser, PILL_SPECS, PILLS_DIR, cols=6)


def generate_shop_occultisms(browser: str) -> int:
    specs = [(fname, build_base_pill_svg(kind, tier)) for fname, kind, tier in SHOP_OCCULTISM_SPECS]
    return render_svg_specs_to_dir(browser, specs, OCCULTISMS_DIR, cols=6)


def load_spine_json_from_uasset(mid: str) -> dict:
    b = (MON_UASSET_DIR / f"{mid}-data.uasset").read_bytes()
    idx = b.find(b'{"skeleton":')
    ud, _ = json.JSONDecoder().raw_decode(b[idx:].decode("utf-8", "ignore"))
    return ud


def parse_atlas(atlas_text: str) -> dict:
    lines = [ln.rstrip("\r") for ln in atlas_text.splitlines()]
    regions = {}
    i = 0
    page_w, page_h = 256, 256
    while i < len(lines):
        ln = lines[i].strip()
        if not ln:
            i += 1
            continue
        if ln.endswith(".png"):
            i += 1
            while i < len(lines) and ":" in lines[i]:
                k, _, v = lines[i].strip().partition(":")
                if k.strip() == "size":
                    parts = [int(x.strip()) for x in v.split(",")]
                    page_w, page_h = parts[0], parts[1]
                i += 1
            continue
        if ":" not in ln and i + 1 < len(lines) and ":" in lines[i + 1]:
            rname = ln
            r = {"page_w": page_w, "page_h": page_h, "rotate": False}
            i += 1
            while i < len(lines) and lines[i].startswith("  "):
                k, _, v = lines[i].strip().partition(":")
                k = k.strip()
                v = v.strip()
                if k == "rotate":
                    r["rotate"] = (v == "true" or v == "90")
                elif k in ("xy", "size", "orig", "offset"):
                    r[k] = [int(x.strip()) for x in v.split(",")]
                i += 1
            regions[rname] = r
            continue
        i += 1
    return regions


SPINE_POSE_HTML = r"""<!DOCTYPE html>
<html><head><meta charset="utf-8"><style>html,body{margin:0;padding:0;background:transparent;}</style></head>
<body>
<canvas id="c" width="1024" height="1024"></canvas>
<script>
const DATA = __DATA__;
const ATLAS = __ATLAS__;
const SLOT_OVERRIDES = __OVERRIDES__;
const IMG_SRC = "__IMG__";

function deg2rad(d){ return d * Math.PI / 180; }

function solvePose(skel) {
  const bones = skel.bones || [];
  const idle = (skel.animations && skel.animations.idle && skel.animations.idle.bones) || {};
  const map = {};
  for (const b of bones) {
    let x = b.x || 0, y = b.y || 0, rot = b.rotation || 0;
    let sx = b.scaleX !== undefined ? b.scaleX : 1;
    let sy = b.scaleY !== undefined ? b.scaleY : 1;
    const tl = idle[b.name];
    if (tl) {
      if (tl.translate && tl.translate[0]) { x += tl.translate[0].x || 0; y += tl.translate[0].y || 0; }
      if (tl.rotate && tl.rotate[0]) { rot += tl.rotate[0].value !== undefined ? tl.rotate[0].value : (tl.rotate[0].angle || 0); }
      if (tl.scale && tl.scale[0]) { sx *= (tl.scale[0].x !== undefined ? tl.scale[0].x : 1); sy *= (tl.scale[0].y !== undefined ? tl.scale[0].y : 1); }
    }
    const rad = deg2rad(rot);
    const cos = Math.cos(rad), sin = Math.sin(rad);
    const la = cos * sx, lb = sin * sx, lc = -sin * sy, ld = cos * sy;
    let a, b0, c, d, wx, wy;
    if (b.parent && map[b.parent]) {
      const p = map[b.parent];
      wx = p.a * x + p.c * y + p.wx;
      wy = p.b * x + p.d * y + p.wy;
      a = p.a * la + p.c * lb;
      b0 = p.b * la + p.d * lb;
      c = p.a * lc + p.c * ld;
      d = p.b * lc + p.d * ld;
    } else {
      wx = x; wy = y; a = la; b0 = lb; c = lc; d = ld;
    }
    map[b.name] = {a, b: b0, c, d, wx, wy};
  }
  return map;
}

function drawTri(ctx, img, x0,y0, x1,y1, x2,y2, u0,v0, u1,v1, u2,v2) {
  const cx = (x0+x1+x2)/3, cy = (y0+y1+y2)/3;
  const ex = (px, py) => {
    const dx = px - cx, dy = py - cy;
    const len = Math.hypot(dx, dy) || 1;
    return [px + (dx / len) * 0.45, py + (dy / len) * 0.45];
  };
  const [ax0, ay0] = ex(x0, y0), [ax1, ay1] = ex(x1, y1), [ax2, ay2] = ex(x2, y2);

  ctx.save();
  ctx.beginPath();
  ctx.moveTo(ax0, ay0); ctx.lineTo(ax1, ay1); ctx.lineTo(ax2, ay2);
  ctx.closePath();
  ctx.clip();

  const denom = u0*(v1 - v2) + u1*(v2 - v0) + u2*(v0 - v1);
  if (Math.abs(denom) < 1e-6) { ctx.restore(); return; }
  const m11 = (x0*(v1 - v2) + x1*(v2 - v0) + x2*(v0 - v1)) / denom;
  const m12 = (x0*(u2 - u1) + x1*(u0 - u2) + x2*(u1 - u0)) / denom;
  const m13 = (x0*(u1*v2 - u2*v1) + x1*(u2*v0 - u0*v2) + x2*(u0*v1 - u1*v0)) / denom;
  const m21 = (y0*(v1 - v2) + y1*(v2 - v0) + y2*(v0 - v1)) / denom;
  const m22 = (y0*(u2 - u1) + y1*(u0 - u2) + y2*(u1 - u0)) / denom;
  const m23 = (y0*(u1*v2 - u2*v1) + y1*(u2*v0 - u0*v2) + y2*(u0*v1 - u1*v0)) / denom;

  ctx.transform(m11, m21, m12, m22, m13, m23);
  ctx.drawImage(img, 0, 0);
  ctx.restore();
}

function uvToAtlasPx(reg, u, v) {
  const [ax, ay] = reg.xy;
  const [sw, sh] = reg.size;
  if (!reg.rotate) return [ax + u * sw, ay + v * sh];
  return [ax + v * sh, ay + (1 - u) * sw];
}

const img = new Image();
img.onload = () => {
  const canvas = document.getElementById('c');
  const ctx = canvas.getContext('2d');
  const sk = DATA.skeleton || {};
  const sx = 1024 / Math.max(sk.width || 256, sk.height || 256) * 0.85;
  const ox = 512 - ((sk.x || 0) + (sk.width || 200)/2) * sx;
  const oy = 512 + ((sk.y || 0) + (sk.height || 200)/2) * sx;

  ctx.translate(ox, oy);
  ctx.scale(sx, -sx);

  const map = solvePose(DATA);
  const bones = DATA.bones || [];
  const skinAtts = (DATA.skins && DATA.skins[0] && DATA.skins[0].attachments) || {};
  const idleSlots = (DATA.animations && DATA.animations.idle && DATA.animations.idle.slots) || {};

  for (const slot of (DATA.slots || [])) {
    let attName = slot.attachment;
    const isl = idleSlots[slot.name];
    if (isl && isl.attachment && isl.attachment[0]) attName = isl.attachment[0].name;
    if (SLOT_OVERRIDES[slot.name]) attName = SLOT_OVERRIDES[slot.name];
    if (!attName) continue;
    const slotAtts = skinAtts[slot.name];
    if (!slotAtts || !slotAtts[attName]) continue;
    const att = slotAtts[attName];
    const regName = att.path || attName;
    const reg = ATLAS[regName];
    if (!reg) continue;
    const bone = map[slot.bone];
    if (!bone) continue;

    const atype = att.type || 'region';
    if (atype === 'region') {
      const w = att.width || reg.orig[0], h = att.height || reg.orig[1];
      const ax = att.x || 0, ay = att.y || 0, rot = deg2rad(att.rotation || 0);
      const asx = att.scaleX !== undefined ? att.scaleX : 1;
      const asy = att.scaleY !== undefined ? att.scaleY : 1;
      const cos = Math.cos(rot), sin = Math.sin(rot);
      const la = cos * asx, lb = sin * asx, lc = -sin * asy, ld = cos * asy;
      const corners = [[-w/2, -h/2], [w/2, -h/2], [w/2, h/2], [-w/2, h/2]].map(([lx, ly]) => {
        const bx = la*lx + lc*ly + ax;
        const by = lb*lx + ld*ly + ay;
        return [bone.a*bx + bone.c*by + bone.wx, bone.b*bx + bone.d*by + bone.wy];
      });
      const uvs = [[0,1],[1,1],[1,0],[0,0]].map(([u,v]) => uvToAtlasPx(reg, u, v));
      drawTri(ctx, img, corners[0][0],corners[0][1], corners[1][0],corners[1][1], corners[2][0],corners[2][1], uvs[0][0],uvs[0][1], uvs[1][0],uvs[1][1], uvs[2][0],uvs[2][1]);
      drawTri(ctx, img, corners[0][0],corners[0][1], corners[2][0],corners[2][1], corners[3][0],corners[3][1], uvs[0][0],uvs[0][1], uvs[2][0],uvs[2][1], uvs[3][0],uvs[3][1]);
    } else if (atype === 'mesh') {
      const uvsRaw = att.uvs || [];
      const nVerts = uvsRaw.length / 2;
      const vertsRaw = att.vertices || [];
      const worldPts = [];
      if (vertsRaw.length === uvsRaw.length) {
        for (let i = 0; i < nVerts; i++) {
          const bx = vertsRaw[i*2], by = vertsRaw[i*2+1];
          worldPts.push([bone.a*bx + bone.c*by + bone.wx, bone.b*bx + bone.d*by + bone.wy]);
        }
      } else {
        let p = 0;
        for (let i = 0; i < nVerts; i++) {
          const bc = vertsRaw[p++];
          let wx = 0, wy = 0;
          for (let j = 0; j < bc; j++) {
            const bIdx = vertsRaw[p++], bx = vertsRaw[p++], by = vertsRaw[p++], wt = vertsRaw[p++];
            const bn = map[bones[bIdx].name];
            wx += (bn.a*bx + bn.c*by + bn.wx) * wt;
            wy += (bn.b*bx + bn.d*by + bn.wy) * wt;
          }
          worldPts.push([wx, wy]);
        }
      }
      const tris = att.triangles || [];
      const uvPts = [];
      for (let i = 0; i < nVerts; i++) uvPts.push(uvToAtlasPx(reg, uvsRaw[i*2], uvsRaw[i*2+1]));
      for (let t = 0; t < tris.length; t += 3) {
        const i0 = tris[t], i1 = tris[t+1], i2 = tris[t+2];
        drawTri(ctx, img,
          worldPts[i0][0],worldPts[i0][1], worldPts[i1][0],worldPts[i1][1], worldPts[i2][0],worldPts[i2][1],
          uvPts[i0][0],uvPts[i0][1], uvPts[i1][0],uvPts[i1][1], uvPts[i2][0],uvPts[i2][1]);
      }
    }
  }
};
img.src = IMG_SRC;
</script>
</body></html>
"""


def generate_monsters(browser: str) -> tuple[list[str], list[str]]:
    MONSTERS_DIR.mkdir(parents=True, exist_ok=True)
    copied = []
    for mid in READY_MONSTER_IDS:
        src = XDDQ_MONSTER_ICONS / f"{mid}.png"
        dst = MONSTERS_DIR / f"{mid}.png"
        if not src.exists():
            raise FileNotFoundError(f"Missing XDDQ monster icon: {src}")
        img = Image.open(src).convert("RGBA")
        if img.size != (120, 120):
            img = img.resize((120, 120), Image.Resampling.LANCZOS)
        img.save(dst, format="PNG")
        copied.append(mid)

    rendered = []
    # Circular mask inside 104px safe circle (8px margin on 120x120)
    mask_2x = Image.new("L", (240, 240), 0)
    ImageDraw.Draw(mask_2x).ellipse((16, 16, 224, 224), fill=255)

    with tempfile.TemporaryDirectory() as tmp_dir:
        tmp = Path(tmp_dir)
        for mid, cx, cy, half, overrides in SPINE_MONSTER_HEAD_CROPS:
            sdir = XDDQ_MONSTER_SPINE / f"{mid}0"
            ud = load_spine_json_from_uasset(f"M{mid}0")
            regions = parse_atlas((sdir / "skeleton.atlas").read_text("utf-8-sig"))
            png_b64 = "data:image/png;base64," + base64.b64encode((sdir / "skeleton.png").read_bytes()).decode("ascii")
            html = (
                SPINE_POSE_HTML
                .replace("__DATA__", json.dumps(ud, ensure_ascii=False))
                .replace("__ATLAS__", json.dumps(regions, ensure_ascii=False))
                .replace("__OVERRIDES__", json.dumps(overrides, ensure_ascii=False))
                .replace("__IMG__", png_b64)
            )
            full_png = tmp / f"{mid}_full.png"
            render_html_to_png(browser, html, 1024, 1024, full_png)
            full = Image.open(full_png).convert("RGBA")
            x0 = int((cx - half) * 1024)
            y0 = int((cy - half) * 1024)
            x1 = int((cx + half) * 1024)
            y1 = int((cy + half) * 1024)
            head = full.crop((x0, y0, x1, y1)).resize((208, 208), Image.Resampling.LANCZOS)

            canvas = Image.new("RGBA", (240, 240), (0, 0, 0, 0))
            ImageDraw.Draw(canvas).ellipse((16, 16, 224, 224), fill=(250, 249, 245, 255))
            head_layer = Image.new("RGBA", (240, 240), (0, 0, 0, 0))
            head_layer.paste(head, (16, 16), head)
            clipped = Image.composite(head_layer, Image.new("RGBA", (240, 240), (0, 0, 0, 0)), mask_2x)
            canvas = Image.alpha_composite(canvas, clipped)
            ImageDraw.Draw(canvas).ellipse((16, 16, 224, 224), outline=(44, 107, 87, 255), width=5)

            out_120 = canvas.resize((120, 120), Image.Resampling.LANCZOS)
            out_120.save(MONSTERS_DIR / f"{mid}.png", format="PNG")
            rendered.append(mid)

    return copied, rendered


def main() -> int:
    import shutil as _shutil
    globals()["shutil"] = _shutil
    parser = argparse.ArgumentParser(description="Generate Phase 1 icons")
    parser.add_argument(
        "--target",
        choices=["all", "pills", "monsters", "shop-occultisms"],
        default="all",
        help="Subset of icons to generate",
    )
    args = parser.parse_args()
    browser = find_browser()
    if args.target in ("all", "pills"):
        pill_count = generate_pills(browser)
        print(f"[PILLS] generated={pill_count} -> {PILLS_DIR}")
    if args.target in ("all", "monsters"):
        copied_monsters, rendered_monsters = generate_monsters(browser)
        print(f"[MONSTERS] copied={len(copied_monsters)} rendered={len(rendered_monsters)} ({','.join(rendered_monsters)}) -> {MONSTERS_DIR}")
    if args.target in ("all", "shop-occultisms"):
        occ_count = generate_shop_occultisms(browser)
        print(f"[OCCULTISMS] generated={occ_count} -> {OCCULTISMS_DIR}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
