# -*- coding: utf-8 -*-
"""基于 S04（左侧导航栏）的 10 套风格变体。

用法：python generate_s04.py
产出：n01..n10.html、index-s04.html（同目录）。
骨架统一：左侧导航 + 主区；面板在导航右侧的主区内整块替换。
风格各自独立：线宽、圆角、字号层级、导航形态、密度、拼贴方式全部不同。
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import generate as G  # noqa: E402
from generate import (  # noqa: E402
    a, wrap_abs, res_cells, arena_card, arena_block, hero_card, hero_block,
    entry_buttons, line_tags, tags, pips, SLOTS, STATS,
    panel_shell, panel_loadout, panel_gacha, panel_mail, panel_el,
    modal_detail, modal_report, modal_decision, PAGE, build_css, SCREENS,
)

NAV_ITEMS = [("挂机", "hud"), ("配装", "loadout"), ("抽卡", "gacha"), ("离线邮件", "mail")]


def nav_buttons(cls, extra="", active="hud"):
    return "".join(
        '<button type="button" class="%s%s" data-view-btn="%s">%s</button>'
        % (cls, " is-on" if target == active else "", target, label)
        for label, target in NAV_ITEMS)


def four_entries(cls, active="hud"):
    items = [("配装", "loadout"), ("抽卡", "gacha"), ("离线邮件", "mail"), ("模拟离线 +100 抽", "gacha")]
    return "".join(
        '<button type="button" class="%s%s" data-view-btn="%s">%s</button>'
        % (cls, " is-on" if target == active else "", target, label)
        for label, target in items)


# --------------------------------------------------------------------------
# 通用部件（各风格复用，样式由 CSS 决定）
# --------------------------------------------------------------------------


def big_stats(rect, items, size="48px", anno="资源与进度"):
    cells = "".join(
        '<div style="flex:1;display:flex;flex-direction:column;gap:4px;padding:0 22px;border-left:1px solid #DCDCDC;">'
        '<span style="font-size:10px;letter-spacing:.24em;color:#9A9A9A;">%s</span>'
        '<b class="num" style="font-size:%s;font-weight:700;line-height:1;">%s</b></div>' % (k, size, v)
        for k, v in items)
    inner = '<div style="position:absolute;inset:0;display:flex;align-items:center;">%s</div>' % cells
    return wrap_abs(rect, inner, anno)


def res_blocks(rect, anno="资源块"):
    cells = "".join(
        '<div style="flex:1;border:2px solid #2A2A2A;display:flex;flex-direction:column;justify-content:center;'
        'padding:0 14px;background:#fff;"><span style="font-size:10px;letter-spacing:.16em;color:#6A6A6A;">%s</span>'
        '<b class="num" style="font-size:24px;">%s</b></div>' % (k, v)
        for k, v in [("当前层", "01"), ("最高层", "01"), ("灵光", "1,024"), ("产出", "+12/秒")])
    inner = '<div style="position:absolute;inset:0;display:flex;gap:10px;">%s</div>' % cells
    return wrap_abs(rect, inner, anno)


def res_cards(rect, anno="资源卡"):
    cells = "".join(
        '<div class="card" style="flex:1;display:flex;flex-direction:column;justify-content:center;padding:0 18px;">'
        '<span style="font-size:10px;letter-spacing:.16em;color:#8C8C8C;">%s</span>'
        '<b class="num" style="font-size:26px;">%s</b></div>' % (k, v)
        for k, v in [("当前层", "01"), ("最高层", "01"), ("灵光", "1,024"), ("产出", "+12/秒")])
    inner = '<div style="position:absolute;inset:0;display:flex;gap:12px;">%s</div>' % cells
    return wrap_abs(rect, inner, anno)


def ruler_strip(rect, anno="标尺资源条"):
    inner = ('<div style="position:absolute;inset:0;display:flex;align-items:center;gap:0;'
             'border-bottom:1px solid #B8B8B8;background:repeating-linear-gradient(90deg,#C9C9C9 0 1px,transparent 1px 12px) '
             'left bottom/100% 6px no-repeat;">'
             '<span style="font-size:10px;letter-spacing:.2em;color:#8C8C8C;padding:0 12px;">LAYER</span>'
             '<b class="num" style="font-size:26px;padding-right:22px;">01</b>'
             '<span style="font-size:10px;letter-spacing:.2em;color:#8C8C8C;padding:0 12px;">MAX</span>'
             '<b class="num" style="font-size:26px;padding-right:22px;">01</b>'
             '<span style="font-size:10px;letter-spacing:.2em;color:#8C8C8C;padding:0 12px;">SPIRIT</span>'
             '<b class="num" style="font-size:26px;padding-right:22px;">1,024</b>'
             '<span style="font-size:10px;letter-spacing:.2em;color:#8C8C8C;padding:0 12px;">RATE</span>'
             '<b class="num" style="font-size:26px;">+12/秒</b>'
             '<span style="flex:1;"></span>'
             '<span style="font-size:10px;letter-spacing:.18em;color:#8C8C8C;padding-right:12px;">AUTO · 1x</span>'
             "</div>")
    return wrap_abs(rect, inner, anno)


def entries_text(rect, anno="功能入口"):
    inner = ('<div style="position:absolute;inset:0;display:flex;align-items:center;justify-content:flex-end;gap:26px;'
             'border-top:1px solid #DCDCDC;">%s</div>') % four_entries("linkbtn")
    return wrap_abs(rect, inner, anno)


def entries_grid(rect, cols=2, anno="功能入口"):
    cells = four_entries("btn btn--block")
    inner = ('<div style="position:absolute;inset:0;display:grid;grid-template-columns:repeat(%d,1fr);gap:12px;">'
             '%s</div>') % (cols, cells)
    return wrap_abs(rect, inner, anno)


def entries_pills(rect, anno="功能入口"):
    inner = ('<div style="position:absolute;inset:0;display:flex;align-items:center;gap:12px;">%s</div>'
             % four_entries("btn"))
    return wrap_abs(rect, inner, anno)


def entries_cards(rect, anno="功能入口"):
    data = [("配装", "loadout", "12 部位 / 招式 / 秘法"), ("抽卡", "gacha", "四池 / 保底 / 逐件"),
            ("离线邮件", "mail", "逐条领取"), ("模拟离线", "gacha", "+100 抽调试")]
    cells = "".join(
        '<button type="button" class="card" data-view-btn="%s" style="text-align:left;padding:14px;display:flex;flex-direction:column;gap:4px;">'
        '<span style="font-size:16px;font-weight:700;">%s</span>'
        '<span style="font-size:11px;color:#8C8C8C;">%s</span></button>' % (target, label, sub)
        for label, target, sub in data)
    inner = '<div style="position:absolute;inset:0;display:grid;grid-template-columns:repeat(4,1fr);gap:12px;">%s</div>' % cells
    return wrap_abs(rect, inner, anno)


def mega_row(rect, anno="巨型资源带"):
    items = [("层", "01"), ("最高", "01"), ("灵光", "1,024"), ("每秒", "+12")]
    cells = "".join(
        '<div style="display:flex;align-items:baseline;gap:12px;padding-right:48px;">'
        '<span style="font-size:13px;letter-spacing:.2em;color:#8C8C8C;">%s</span>'
        '<b class="mega num">%s</b></div>' % (k, v)
        for k, v in items)
    inner = ('<div style="position:absolute;inset:0;display:flex;align-items:center;'
             'border-bottom:2px solid #2A2A2A;">%s</div>') % cells
    return wrap_abs(rect, inner, anno)


def hero_ink(rect, anno="主角条"):
    inner = ('<div style="position:absolute;inset:0;background:#2A2A2A;color:#FFFFFF;display:flex;align-items:center;gap:20px;padding:0 22px;">'
             '<span style="font-size:26px;font-weight:800;letter-spacing:.04em;">无名剑修</span>'
             '<span style="font-size:11px;letter-spacing:.18em;color:#B9B9B9;">LV.1 / 第 01 层</span>'
             '<div style="flex:1;display:flex;flex-direction:column;gap:4px;">'
             '<div class="bar" style="height:8px;background:#4A4A4A;border:0;"><i style="width:100%;background:#FFFFFF;"></i></div>'
             '<div class="bar" style="height:8px;background:#4A4A4A;border:0;"><i style="width:0%;background:#B9B9B9;"></i></div>'
             "</div>"
             '<span class="num" style="font-size:13px;color:#DCDCDC;">12,000 / 12,000</span>'
             '<span class="num" style="font-size:13px;color:#DCDCDC;">能量 0 / 100</span>'
             '<span style="font-size:14px;font-weight:700;border:1px solid #6A6A6A;padding:6px 14px;">斩仙剑诀 ×2.4</span>'
             "</div>")
    return wrap_abs(rect, inner, anno)


def floating_res(rect, anno="悬浮资源"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;align-items:center;gap:18px;padding:0 16px;">'
             '<span style="font-size:11px;letter-spacing:.16em;color:#8C8C8C;">层 01</span>'
             '<span style="font-size:11px;letter-spacing:.16em;color:#8C8C8C;">最高 01</span>'
             '<b class="num" style="font-size:20px;">1,024</b>'
             '<span class="num" style="font-size:12px;color:#6A6A6A;">+12 / 秒</span>'
             '<span style="flex:1;"></span><span class="tag tag--live">战斗中</span></div>')
    return wrap_abs(rect, inner, anno)


def hero_capsule(rect, anno="悬浮主角条"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;align-items:center;gap:12px;padding:0 14px;">'
             '<div class="ph" style="width:56px;height:56px;flex:none;">立绘</div>'
             '<div style="flex:1;min-width:0;display:flex;flex-direction:column;gap:4px;">'
             '<span style="font-size:14px;font-weight:700;">无名剑修</span>'
             '<div class="bar" style="height:7px;"><i style="width:100%;"></i></div>'
             '<div class="bar" style="height:7px;"><i style="width:0%;"></i></div>'
             "</div>"
             '<span class="num" style="font-size:11px;color:#8C8C8C;">0 / 100</span></div>')
    return wrap_abs(rect, inner, anno)


def dock_col(rect, anno="悬浮入口"):
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;gap:8px;">%s</div>'
             % four_entries("pill"))
    return wrap_abs(rect, inner, anno)


def info_column(rect, anno="信息柱"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;gap:12px;padding:16px;">'
             '<span style="font-size:10px;letter-spacing:.2em;color:#8C8C8C;">本场</span>'
             '<div style="font-size:44px;font-weight:800;line-height:1;">01</div>'
             '<span style="font-size:11px;color:#8C8C8C;">当前层 · 寒潭</span>'
             '<div style="height:1px;background:#DCDCDC;"></div>'
             '<div style="display:flex;justify-content:space-between;font-size:12px;"><span>最高层</span><b class="num">01</b></div>'
             '<div style="display:flex;justify-content:space-between;font-size:12px;"><span>灵光</span><b class="num">1,024</b></div>'
             '<div style="display:flex;justify-content:space-between;font-size:12px;"><span>每秒</span><b class="num">+12</b></div>'
             '<div style="height:1px;background:#DCDCDC;"></div>'
             '<span style="font-size:10px;letter-spacing:.2em;color:#8C8C8C;">状态</span>'
             + line_tags("护盾 0", "DoT 0", "眩晕 0")
             + '<span style="flex:1;"></span>'
             '<div style="font-size:11px;color:#8C8C8C;">待应用改动 2 项 · 下一场生效</div>'
             + "</div>")
    return wrap_abs(rect, inner, anno)


def n10_entries(rect, anno="功能入口"):
    data = [("配装", "loadout", "12 部位 / 招式 / 秘法", 500), ("抽卡", "gacha", "四池 / 保底 / 逐件", 380),
            ("离线邮件", "mail", "逐条领取", 420), ("模拟离线", "gacha", "+100 抽调试", 388)]
    cells = "".join(
        '<button type="button" data-view-btn="%s" style="width:%dpx;text-align:left;padding:26px 24px;'
        'display:flex;flex-direction:column;gap:8px;border-right:1px solid #C9C9C9;">'
        '<span style="font-size:26px;font-weight:800;letter-spacing:.04em;">%s</span>'
        '<span style="font-size:12px;color:#8C8C8C;">%s</span></button>' % (target, width, label, sub)
        for label, target, sub, width in data)
    inner = '<div style="position:absolute;inset:0;display:flex;border-top:1px solid #C9C9C9;">%s</div>' % cells
    return wrap_abs(rect, inner, anno)


def note_strip(rect, text, anno="提示"):
    inner = ('<div style="position:absolute;inset:0;display:flex;align-items:center;padding:0 16px;'
             'border:1px solid #D2D2D2;background:#F4F4F4;font-size:12px;color:#5C5C5C;">%s</div>') % text
    return wrap_abs(rect, inner, anno)


# --------------------------------------------------------------------------
# 导航：10 种形态
# --------------------------------------------------------------------------


def nav_line(rect, anno="导航 · 细线文字"):
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;">'
             '<div style="font-size:20px;font-weight:700;letter-spacing:.3em;padding-bottom:26px;">寻 道</div>'
             '<div style="height:1px;background:#DCDCDC;"></div>'
             + nav_buttons("navline")
             + '<span style="flex:1;"></span>'
             '<div style="border-top:1px solid #E2E2E2;padding-top:14px;font-size:10px;letter-spacing:.2em;color:#A0A0A0;">'
             "AUTO BATTLE / 1x</div>"
             + "</div>")
    return wrap_abs(rect, inner, anno)


def nav_heavy(rect, anno="导航 · 重块"):
    items = [("01", "挂机", "hud"), ("02", "配装", "loadout"), ("03", "抽卡", "gacha"), ("04", "离线邮件", "mail")]
    cells = "".join(
        '<button type="button" class="navheavy%s" data-view-btn="%s">'
        '<span class="num" style="font-size:22px;opacity:.55;">%s</span><span>%s</span></button>'
        % (" is-on" if target == "hud" else "", target, num, label)
        for num, label, target in items)
    inner = ('<div style="position:absolute;inset:0;background:#2A2A2A;color:#FFFFFF;'
             'display:flex;flex-direction:column;">'
             '<div style="padding:28px 24px 20px;font-size:20px;font-weight:800;letter-spacing:.18em;'
             'border-bottom:2px solid #5A5A5A;">寻道挂机</div>'
             '<div style="display:flex;flex-direction:column;">%s</div>'
             '<span style="flex:1;"></span>'
             '<div style="padding:18px 24px;border-top:2px solid #5A5A5A;font-size:11px;letter-spacing:.16em;color:#B9B9B9;">'
             "BATTLE RUNNING</div></div>") % cells
    return wrap_abs(rect, inner, anno)


def nav_pill(rect, anno="导航 · 胶囊"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;padding:18px;">'
             '<div style="font-size:17px;font-weight:700;padding:0 10px 18px;">寻道挂机</div>'
             + nav_buttons("navpill")
             + '<span style="flex:1;"></span>'
             '<div class="card card--flat" style="padding:12px;border-radius:18px;">'
             '<div style="font-size:10px;color:#8C8C8C;">灵光</div>'
             '<div class="num" style="font-size:24px;">1,024</div></div>'
             + "</div>")
    return wrap_abs(rect, inner, anno)


def nav_blueprint(rect, anno="导航 · 图纸刻度"):
    items = [("01", "挂机", "hud"), ("02", "配装", "loadout"), ("03", "抽卡", "gacha"), ("04", "离线邮件", "mail")]
    cells = "".join(
        '<button type="button" class="bpnav%s" data-view-btn="%s">'
        '<span class="num">%s</span><span>%s</span></button>' % (" is-on" if n == "01" else "", target, n, label)
        for n, label, target in items)
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;">'
             '<div style="font-size:11px;letter-spacing:.3em;color:#8C8C8C;padding-bottom:14px;">NAV / 01-04</div>'
             + cells
             + '<span style="flex:1;"></span>'
             '<div style="font-size:10px;color:#A0A0A0;border-top:1px dashed #C0C0C0;padding-top:10px;">'
             "1920 x 1080 · SAFE 40</div></div>")
    return wrap_abs(rect, inner, anno)


def nav_tiles(rect, anno="导航 · 错落方块"):
    items = [("挂机", "hud", 0), ("配装", "loadout", 1), ("抽卡", "gacha", 2), ("离线邮件", "mail", 3)]
    cells = "".join(
        '<button type="button" class="navtile%s" data-view-btn="%s" style="margin-left:%dpx;">%s</button>'
        % (" is-on" if target == "hud" else "", target, 0 if i % 2 == 0 else 16, label)
        for i, (label, target, _) in enumerate(items))
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;gap:10px;">'
             '<div style="font-size:13px;letter-spacing:.24em;color:#8C8C8C;">寻道</div>'
             + cells
             + '<span style="flex:1;"></span>'
             + '<div style="border:1px solid #2A2A2A;padding:10px;font-size:11px;line-height:1.6;">'
             "改动下一场生效<br>战斗不暂停</div></div>")
    return wrap_abs(rect, inner, anno)


def nav_mega(rect, anno="导航 · 巨型文字"):
    items = [("挂机", "hud", "01"), ("配装", "loadout", "02"), ("抽卡", "gacha", "03"), ("邮件", "mail", "04")]
    cells = "".join(
        '<button type="button" class="navmega%s" data-view-btn="%s">'
        '<span class="num">%s</span>%s</button>' % (" is-on" if target == "hud" else "", target, n, label)
        for label, target, n in items)
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;justify-content:center;gap:6px;">'
             '<div style="font-size:11px;letter-spacing:.3em;color:#A0A0A0;margin-bottom:18px;">寻道挂机 / MVP</div>'
             + cells
             + "</div>")
    return wrap_abs(rect, inner, anno)


def nav_rail(rect, anno="导航 · 窄轨图标"):
    items = [("挂", "hud"), ("装", "loadout"), ("抽", "gacha"), ("邮", "mail"), ("调", "gacha")]
    cells = "".join(
        '<button type="button" class="railbtn%s" data-view-btn="%s">%s</button>'
        % (" is-on" if target == "hud" else "", target, glyph)
        for glyph, target in items)
    inner = ('<div style="position:absolute;inset:0;background:#2A2A2A;display:flex;flex-direction:column;'
             'align-items:center;gap:8px;padding:14px 0;">%s</div>') % cells
    return wrap_abs(rect, inner, anno)


def nav_duo(rect_rail, rect_sub, anno="导航 · 双列"):
    glyphs = [("挂", "hud"), ("装", "loadout"), ("抽", "gacha"), ("邮", "mail")]
    rail_buttons = "".join(
        '<button type="button" class="railbtn%s" data-view-btn="%s">%s</button>'
        % (" is-on" if target == "hud" else "", target, glyph)
        for glyph, target in glyphs)
    rail = ('<div style="position:absolute;inset:0;background:#EFEFEF;border-right:1px solid #D5D5D5;'
            'display:flex;flex-direction:column;align-items:center;gap:6px;padding:12px 0;">%s</div>'
            % rail_buttons)
    subs = "".join(
        '<button type="button" class="subnav%s" data-view-btn="%s">%s</button>'
        % (" is-on" if target == "hud" else "", target, label)
        for label, target in [("挂机总览", "hud"), ("对局配装", "loadout"), ("抽卡与保底", "gacha"), ("离线邮件", "mail")])
    sub = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;background:#F7F7F7;">'
           '<div style="padding:16px 12px 10px;font-size:11px;letter-spacing:.2em;color:#8C8C8C;">导航</div>'
           + subs
           + '<span style="flex:1;"></span>'
           '<div style="padding:12px;font-size:11px;color:#8C8C8C;border-top:1px solid #E0E0E0;">'
           "← 图标轨 + 二级导航</div></div>")
    return wrap_abs(rect_rail, rail, anno) + wrap_abs(rect_sub, sub, "二级导航")


def nav_tree(rect, anno="导航 · 折叠树"):
    groups = [
        ("挂机", [("战斗总览", "hud", True), ("本场快照", "hud", False)]),
        ("养成", [("配装", "loadout", False), ("抽卡", "gacha", False)]),
        ("资产", [("离线邮件", "mail", False)]),
        ("调试", [("模拟离线 +100 抽", "gacha", False)]),
    ]
    blocks = []
    for title, children in groups:
        rows = "".join(
            '<button type="button" class="treeitem%s" data-view-btn="%s">'
            '<span>%s</span><span class="num" style="opacity:.4;">·</span></button>'
            % (" is-on" if on else "", target, label)
            for label, target, on in children)
        blocks.append('<div class="treegroup">%s ▾</div>%s' % (title, rows))
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;">'
             '<div style="padding:6px 0 12px;font-size:16px;font-weight:700;">寻道挂机</div>'
             '<div style="height:1px;background:#DEDEDE;"></div>'
             '<div style="padding-top:8px;">%s</div>'
             '<span style="flex:1;"></span>'
             '<div style="font-size:11px;color:#8C8C8C;border-top:1px solid #E2E2E2;padding-top:10px;">'
             "快照 V1 · 改动 2 项</div></div>") % "".join(blocks)
    return wrap_abs(rect, inner, anno)


def nav_flush(rect, anno="导航 · 全出血"):
    items = [("挂 机", "hud"), ("配 装", "loadout"), ("抽 卡", "gacha"), ("离线邮件", "mail"), ("模拟 +100", "gacha")]
    cells = "".join(
        '<button type="button" class="navflush%s" data-view-btn="%s">%s</button>'
        % (" is-on" if target == "hud" else "", target, label)
        for label, target in items)
    inner = ('<div style="position:absolute;inset:0;background:#2A2A2A;color:#FFFFFF;display:flex;flex-direction:column;">'
             '<div style="padding:26px 20px 22px;font-size:18px;font-weight:800;letter-spacing:.14em;'
             'border-bottom:1px solid #5A5A5A;">寻道挂机</div>'
             + cells
             + '<span style="flex:1;"></span>'
             '<div style="padding:16px 20px;border-top:1px solid #5A5A5A;font-size:10px;letter-spacing:.2em;color:#B9B9B9;">'
             "1x / AUTO</div></div>")
    return wrap_abs(rect, inner, anno)


# --------------------------------------------------------------------------
# 10 套风格
# --------------------------------------------------------------------------

STYLE_N01 = """
.stage { background: #FCFCFC; }
.card { background: transparent; border-color: #E0E0E0; }
.card--flat { background: #F4F4F4; border-color: #ECECEC; }
.btn { height: 34px; border: 0; border-bottom: 1px solid #C6C6C6; background: transparent; padding: 0 4px; }
.btn--pri { background: #2A2A2A; border: 0; color: #FFFFFF; padding: 0 16px; }
.linkbtn { font-size: 13px; letter-spacing: .12em; color: #5C5C5C; padding: 6px 2px; border-bottom: 1px solid #C6C6C6; }
.linkbtn:hover { color: #2A2A2A; border-color: #2A2A2A; }
.linkbtn.is-on { color: #2A2A2A; border-color: #2A2A2A; font-weight: 700; }
.navline { display: block; width: 100%; text-align: left; padding: 16px 0; font-size: 13px;
  letter-spacing: .3em; color: #8B8B8B; border-top: 1px solid #E2E2E2; }
.navline:hover { color: #2A2A2A; }
.navline.is-on { color: #262626; font-weight: 700; letter-spacing: .34em; }
.tag { border: 0; background: transparent; padding: 0; color: #8C8C8C; }
.tag--live::before { background: #8C8C8C; }
.unit-art { border-color: #E0E0E0; background: #F7F7F7; }
.bar { border: 0; background: #EDEDED; height: 6px; }
.bar > i { background: #2A2A2A; }
.hdr { letter-spacing: .26em; }
"""

STYLE_N02 = """
.stage { background: #F1F1F1; }
.card { border: 3px solid #2A2A2A; }
.card--flat { background: #E9E9E9; border-width: 2px; }
.btn { border: 2px solid #2A2A2A; border-radius: 0; height: 44px; font-weight: 700; letter-spacing: .06em; }
.btn--pri { background: #2A2A2A; }
.tag { border-radius: 0; border-width: 2px; border-color: #2A2A2A; background: #FFFFFF; font-weight: 700; }
.unit-art { border: 2px solid #2A2A2A; background: #E2E2E2; }
.bar { border: 2px solid #2A2A2A; background: #FFFFFF; height: 10px; }
.slot { border-width: 2px; border-color: #2A2A2A; }
.hdr { letter-spacing: .2em; color: #2A2A2A; }
.navheavy { display: flex; align-items: center; gap: 14px; padding: 20px 24px; color: #D6D6D6;
  border-bottom: 1px solid #4A4A4A; font-size: 17px; font-weight: 700; letter-spacing: .1em; text-align: left; }
.navheavy:hover { background: #3A3A3A; color: #FFFFFF; }
.navheavy.is-on { background: #FFFFFF; color: #2A2A2A; }
.panel-el .p-hd { border-bottom-width: 3px; border-color: #2A2A2A; }
"""

STYLE_N03 = """
.stage { background: #F7F6F4; }
.card { border-color: #E4E2DE; border-radius: 26px; background: #FFFFFF; }
.card--flat { background: #F2F1EE; border-radius: 18px; }
.btn { border-radius: 999px; border-color: #D9D6D0; height: 44px; padding: 0 24px; }
.btn--pri { background: #2A2A2A; border-color: #2A2A2A; }
.tag { border-radius: 999px; background: #F2F1EE; border-color: #E4E2DE; }
.slot { border-radius: 16px; }
.unit-art { border-radius: 18px; border-color: #E4E2DE; }
.bar { border: 0; background: #EDEBE7; border-radius: 999px; }
.bar > i { border-radius: 999px; }
.navpill { display: block; width: 100%; text-align: left; padding: 14px 18px; margin-bottom: 8px;
  border-radius: 999px; font-size: 14px; color: #5C5C5C; }
.navpill:hover { background: #F2F1EE; }
.navpill.is-on { background: #2A2A2A; color: #FFFFFF; font-weight: 700; }
.panel-el .p-hd, .modal .m-hd { border-bottom-color: #EDEBE7; }
"""

STYLE_N04 = """
.stage { background: #F6F6F4; background-image: radial-gradient(#D8D8D4 1px, transparent 1px); background-size: 16px 16px; }
.card { background: rgba(255,255,255,.84); border: 1px dashed #8F8F8B; }
.card--flat { background: rgba(240,240,236,.92); border-style: dashed; }
.btn { border: 1px dashed #8F8F8B; background: rgba(255,255,255,.92); }
.btn--pri { background: #2A2A2A; border-style: solid; }
.tag { border: 1px dashed #A5A5A0; background: transparent; }
.unit-art { border: 1px dashed #8F8F8B; background: rgba(255,255,255,.55); }
.bar { border: 1px dashed #A5A5A0; background: transparent; }
.bpnav { display: flex; align-items: center; gap: 10px; padding: 12px 0; text-align: left;
  font-size: 13px; color: #6A6A6A; border-top: 1px dashed #C0C0C0; }
.bpnav .num { font-size: 11px; color: #A0A0A0; letter-spacing: .1em; }
.bpnav:hover { color: #2A2A2A; }
.bpnav.is-on { color: #2A2A2A; font-weight: 700; }
.bpnav.is-on .num { color: #2A2A2A; }
.hdr { letter-spacing: .26em; }
"""

STYLE_N05 = """
.stage { background: #EFEFEF; }
.card { border: 1px solid #2A2A2A; box-shadow: 10px 10px 0 #DCDCDC; }
.card--flat { box-shadow: none; background: #F6F6F6; }
.btn { border: 1px solid #2A2A2A; background: #FFFFFF; box-shadow: 4px 4px 0 #DCDCDC; }
.btn--pri { background: #2A2A2A; color: #FFFFFF; }
.tag { border: 1px solid #2A2A2A; background: #FFFFFF; border-radius: 0; }
.slot { box-shadow: 3px 3px 0 #E2E2E2; }
.unit-art { border: 1px solid #2A2A2A; }
.navtile { display: block; padding: 18px 14px; border: 1px solid #2A2A2A; background: #FFFFFF;
  text-align: left; font-size: 15px; font-weight: 700; box-shadow: 5px 5px 0 #DCDCDC; }
.navtile:hover { background: #F4F4F4; }
.navtile.is-on { background: #2A2A2A; color: #FFFFFF; }
.panel-el .p-hd { border-bottom: 2px solid #2A2A2A; }
"""

STYLE_N06 = """
.stage { background: #FBFBFB; font-size: 18px; }
.card { border: 1px solid #E0E0E0; }
.card--flat { border: 0; border-top: 1px solid #E0E0E0; background: transparent; }
.mega { font-family: var(--wf-num); font-size: 76px; line-height: .92; font-weight: 800; letter-spacing: -.03em; }
.btn { border: 0; border-bottom: 2px solid #2A2A2A; height: 38px; font-size: 15px; letter-spacing: .08em; background: transparent; }
.btn--pri { background: #2A2A2A; color: #FFFFFF; border: 0; }
.tag { border: 0; background: #EFEFEF; }
.unit-art { border-color: #D8D8D8; background: #F2F2F2; }
.navmega { display: flex; align-items: baseline; gap: 10px; padding: 10px 0; text-align: left;
  font-size: 34px; font-weight: 800; color: #C0C0C0; letter-spacing: .06em; }
.navmega .num { font-size: 11px; letter-spacing: .2em; color: #B0B0B0; }
.navmega:hover { color: #6A6A6A; }
.navmega.is-on { color: #2A2A2A; border-bottom: 3px solid #2A2A2A; }
.linkbtn { font-size: 15px; letter-spacing: .1em; color: #5C5C5C; padding: 6px 2px; border-bottom: 2px solid #2A2A2A; }
.linkbtn:hover { color: #2A2A2A; }
.linkbtn.is-on { color: #2A2A2A; font-weight: 800; }
.panel-el .p-hd { border-bottom: 2px solid #2A2A2A; }
"""

STYLE_N07 = """
.stage { background: #F4F4F4; }
.card { border-color: #BFBFBF; }
.pill { border: 1px solid #2A2A2A; background: #FFFFFF; height: 48px; justify-content: center;
  font-weight: 700; letter-spacing: .06em; }
.pill:hover { background: #EFEFEF; }
.pill.is-on { background: #2A2A2A; color: #FFFFFF; }
.railbtn { width: 48px; height: 48px; border: 1px solid #4A4A4A; background: #3A3A3A; color: #D6D6D6;
  font-size: 15px; font-weight: 700; }
.railbtn:hover { background: #4A4A4A; color: #FFFFFF; }
.railbtn.is-on { background: #FFFFFF; color: #2A2A2A; border-color: #FFFFFF; }
.tag { border-radius: 0; }
"""

STYLE_N08 = """
.stage { background: #F5F5F5; }
.card { border-color: #D5D5D5; }
.subnav { display: block; width: 100%; text-align: left; padding: 11px 14px; font-size: 13px;
  color: #6A6A6A; border-left: 2px solid transparent; }
.subnav:hover { background: #EFEFEF; }
.subnav.is-on { border-left-color: #2A2A2A; color: #2A2A2A; font-weight: 700; background: #EDEDED; }
.railbtn { width: 48px; height: 44px; border: 1px solid #D5D5D5; background: #FFFFFF; font-size: 13px; }
.railbtn.is-on { background: #2A2A2A; color: #FFFFFF; border-color: #2A2A2A; }
.btn { border-radius: 0; }
"""

STYLE_N09 = """
.stage { background: #F7F7F7; }
.card { border-color: #DEDEDE; }
.treegroup { font-size: 10px; letter-spacing: .22em; color: #9A9A9A; padding: 14px 10px 4px; }
.treeitem { display: flex; align-items: center; justify-content: space-between; width: 100%;
  padding: 8px 10px 8px 22px; font-size: 13px; color: #5C5C5C; border-left: 2px solid transparent; text-align: left; }
.treeitem:hover { background: #EFEFEF; }
.treeitem.is-on { border-left-color: #2A2A2A; background: #EDEDED; color: #2A2A2A; font-weight: 700; }
.btn { border-radius: 2px; }
"""

STYLE_N10 = """
.stage { background: #F2F2F2; }
.card { border-color: #C9C9C9; border-radius: 0; }
.btn { border-radius: 0; }
.tag { border-radius: 0; }
.unit-art { border-radius: 0; }
.bar { border-radius: 0; }
.slot { border-radius: 0; }
.navflush { display: block; width: 100%; text-align: left; padding: 20px 20px; font-size: 15px;
  color: #D6D6D6; border-bottom: 1px solid #4A4A4A; letter-spacing: .08em; }
.navflush:hover { background: #3A3A3A; color: #FFFFFF; }
.navflush.is-on { background: #FFFFFF; color: #2A2A2A; font-weight: 700; }
"""


def build_sets():
    sets = []

    # N01 细线极简
    sets.append(dict(
        key="n01", name="N01 · 细线极简", tag="留白 / 大字号 / 无框",
        desc="只剩 1px 线与大字号数字，导航是纯文字列表；信息靠留白分组，不用卡片包裹。",
        hud=[
            nav_line((80, 80, 200, 920)),
            big_stats((340, 80, 1500, 180), [("当前层", "01"), ("最高层", "01"), ("灵光", "1,024"), ("产出", "+12 / 秒")], "48px"),
            hero_block((340, 864, 1500, 88)),
            entries_text((340, 960, 1500, 60)),
        ],
        arena=(340, 300, 1500, 540),
        panels={
            "loadout": dict(rect=(340, 240, 1500, 792), arena=None),
            "gacha": dict(rect=(340, 240, 1500, 792), arena=None),
            "mail": dict(rect=(340, 240, 1500, 792), arena=None),
        },
        css=STYLE_N01,
    ))

    # N02 重块工业
    sets.append(dict(
        key="n02", name="N02 · 重块工业", tag="3px 粗框 / 深色导航 / 零圆角",
        desc="所有区块 3px 黑框、零圆角；导航是整条深色立板，编号 01-04 当主视觉。",
        hud=[
            nav_heavy((0, 0, 320, 1080)),
            res_blocks((352, 40, 1528, 96)),
            hero_block((352, 720, 1528, 120)),
            entries_grid((352, 860, 1528, 180), cols=2),
        ],
        arena=(352, 160, 1528, 540),
        panels={
            "loadout": dict(rect=(352, 160, 1528, 880), arena=None),
            "gacha": dict(rect=(352, 160, 1528, 880), arena=None),
            "mail": dict(rect=(352, 160, 1528, 880), arena=None),
        },
        css=STYLE_N02,
    ))

    # N03 圆角软体
    sets.append(dict(
        key="n03", name="N03 · 圆角软体", tag="26px 圆角 / 胶囊 / 软灰",
        desc="全部控件圆角化，导航是胶囊堆；战区是大圆角卡片，整体最松弛。",
        hud=[
            nav_pill((40, 40, 220, 1000)),
            res_cards((300, 40, 1580, 96)),
            hero_block((300, 768, 1580, 120)),
            entries_pills((300, 904, 1580, 136)),
        ],
        arena=(300, 152, 1580, 600),
        panels={
            "loadout": dict(rect=(300, 152, 1580, 888), arena=None),
            "gacha": dict(rect=(300, 152, 1580, 888), arena=None),
            "mail": dict(rect=(300, 152, 1580, 888), arena=None),
        },
        css=STYLE_N03,
    ))

    # N04 工程蓝图
    sets.append(dict(
        key="n04", name="N04 · 工程蓝图", tag="点阵底 / 虚线框 / 刻度",
        desc="点阵背景配虚线框与刻度条，导航像图签；整体是施工图气质。",
        hud=[
            nav_blueprint((56, 56, 168, 968)),
            ruler_strip((256, 56, 1608, 76)),
            hero_block((256, 744, 1608, 96)),
            entries_pills((256, 872, 1608, 128)),
        ],
        arena=(256, 152, 1608, 560),
        panels={
            "loadout": dict(rect=(256, 152, 1608, 848), arena=None),
            "gacha": dict(rect=(256, 152, 1608, 848), arena=None),
            "mail": dict(rect=(256, 152, 1608, 848), arena=None),
        },
        css=STYLE_N04,
    ))

    # N05 拼贴错落
    sets.append(dict(
        key="n05", name="N05 · 拼贴错落", tag="重叠 / 错位 / 硬投影",
        desc="区块故意重叠错位，主角条压在战场左下角，导航是大小不一的方块。",
        hud=[
            nav_tiles((40, 40, 180, 1000)),
            hero_block((240, 520, 760, 200)),
            info_column((1420, 40, 460, 860)),
            entries_grid((1020, 610, 380, 170), cols=2),
            note_strip((260, 760, 740, 120), "本节拍：战场为主，主角条压角，入口浮在右下方。"),
        ],
        arena=(260, 40, 1140, 560),
        panels={
            "loadout": dict(rect=(320, 120, 1400, 880), arena=None),
            "gacha": dict(rect=(320, 120, 1400, 880), arena=None),
            "mail": dict(rect=(320, 120, 1400, 880), arena=None),
        },
        css=STYLE_N05,
    ))

    # N06 巨型排版
    sets.append(dict(
        key="n06", name="N06 · 巨型排版", tag="76px 数字 / 大留白 / 黑色条带",
        desc="资源用 76px 数字直接压在顶上，导航是巨型文字；主角条是一条黑色横带。",
        hud=[
            nav_mega((60, 120, 300, 800)),
            mega_row((400, 70, 1460, 190)),
            hero_ink((400, 780, 1460, 120)),
            entries_text((400, 912, 1460, 64)),
            note_strip((400, 984, 1460, 44), "AUTO / 1x / 不暂停 / 改动下一场生效"),
        ],
        arena=(400, 300, 1460, 460),
        panels={
            "loadout": dict(rect=(400, 240, 1460, 840), arena=None),
            "gacha": dict(rect=(400, 240, 1460, 840), arena=None),
            "mail": dict(rect=(400, 240, 1460, 840), arena=None),
        },
        css=STYLE_N06,
    ))

    # N07 窄轨图标
    sets.append(dict(
        key="n07", name="N07 · 窄轨图标", tag="64px 图标轨 / 全屏战场 / 悬浮件",
        desc="导航只剩 64px 图标轨，战场铺满整屏，资源与入口都是悬浮小件。",
        hud=[
            nav_rail((0, 0, 64, 1080)),
            floating_res((96, 32, 760, 56)),
            hero_capsule((96, 876, 520, 120)),
            dock_col((1792, 300, 96, 420)),
        ],
        arena=(64, 0, 1856, 1080),
        arena_chrome=False,
        panels={
            "loadout": dict(rect=(620, 120, 1180, 840), arena=(64, 0, 1856, 1080)),
            "gacha": dict(rect=(620, 120, 1180, 840), arena=(64, 0, 1856, 1080)),
            "mail": dict(rect=(620, 120, 1180, 840), arena=(64, 0, 1856, 1080)),
        },
        css=STYLE_N07,
    ))

    # N08 双列侧栏
    sets.append(dict(
        key="n08", name="N08 · 双列侧栏", tag="图标轨 + 二级导航",
        desc="最左 72px 图标轨，第二列是 260px 二级导航，主区从 380 起；层级最清楚。",
        hud=[
            nav_duo((0, 0, 72, 1080), (72, 0, 260, 1080)),
            res_cards((380, 40, 1500, 72)),
            hero_block((380, 704, 1500, 112)),
            entries_cards((380, 832, 1500, 160)),
        ],
        arena=(380, 128, 1500, 560),
        panels={
            "loadout": dict(rect=(380, 128, 1500, 864), arena=None),
            "gacha": dict(rect=(380, 128, 1500, 864), arena=None),
            "mail": dict(rect=(380, 128, 1500, 864), arena=None),
        },
        css=STYLE_N08,
    ))

    # N09 折叠树
    sets.append(dict(
        key="n09", name="N09 · 折叠树", tag="分组导航 / 面包屑 / 密度高",
        desc="导航按挂机 / 养成 / 资产 / 调试分组折叠；主区顶部加面包屑与页签。",
        hud=[
            nav_tree((40, 40, 280, 1000)),
            note_strip((340, 40, 1540, 56), "挂机 / 第 01 层 · 寒潭 · 普通层 · 本场 00:12"),
            res_cards((340, 108, 1540, 88)),
            hero_block((340, 740, 1540, 112)),
            entries_cards((340, 864, 1540, 140)),
        ],
        arena=(340, 208, 1540, 520),
        panels={
            "loadout": dict(rect=(340, 208, 1540, 796), arena=None),
            "gacha": dict(rect=(340, 208, 1540, 796), arena=None),
            "mail": dict(rect=(340, 208, 1540, 796), arena=None),
        },
        css=STYLE_N09,
    ))

    # N10 全出血咬合
    sets.append(dict(
        key="n10", name="N10 · 全出血咬合", tag="零边距 / 块块相咬 / 硬网格",
        desc="导航与内容全部贴边，区块之间没有间隙，只靠接缝线分块，最硬朗。",
        hud=[
            nav_flush((0, 0, 232, 1080)),
            res_blocks((232, 0, 1688, 72)),
            hero_block((232, 672, 1688, 120)),
            n10_entries((232, 792, 1688, 288)),
            info_column((1412, 72, 508, 600)),
        ],
        arena=(232, 72, 1180, 600),
        panels={
            "loadout": dict(rect=(232, 0, 1688, 1080), arena=None),
            "gacha": dict(rect=(232, 0, 1688, 1080), arena=None),
            "mail": dict(rect=(232, 0, 1688, 1080), arena=None),
        },
        css=STYLE_N10,
    ))

    return sets


GALLERY = """<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>基于 S04 的 10 套风格白模</title>
<style>
:root { --bg:#EDEDED; --card:#FFFFFF; --line:#C9C9C9; --ink:#262626; --ink2:#5C5C5C; --ink3:#8C8C8C; }
* { box-sizing:border-box; margin:0; padding:0; }
body { background:var(--bg); color:var(--ink); font-family:"PingFang SC","Microsoft YaHei",sans-serif; }
.wrap { max-width:1600px; margin:0 auto; padding:32px 32px 64px; }
h1 { font-size:28px; }
.lede { margin-top:10px; font-size:15px; line-height:1.7; color:var(--ink2); max-width:70em; }
.stage { margin-top:22px; background:var(--card); border:1px solid var(--line); }
.bar { display:flex; align-items:center; gap:10px; padding:10px 14px; border-bottom:1px solid var(--line); font-size:13px; }
.bar a { color:var(--ink); }
.bar span { margin-left:auto; font-size:12px; color:var(--ink3); }
.frame { position:relative; width:100%; aspect-ratio:16/9; background:#F6F6F6; }
.frame iframe { position:absolute; inset:0; width:100%; height:100%; border:0; }
.picker { margin-top:16px; display:flex; gap:8px; flex-wrap:wrap; }
.picker button { padding:8px 14px; font-size:13px; border:1px solid var(--line); background:var(--card); cursor:pointer; }
.picker button.is-on { background:var(--ink); border-color:var(--ink); color:#fff; font-weight:700; }
.cards { margin-top:22px; display:grid; grid-template-columns:repeat(3,minmax(0,1fr)); gap:12px; }
.card { background:var(--card); border:1px solid var(--line); padding:14px 16px; }
.card h3 { font-size:15px; }
.card .tagline { margin-top:2px; font-size:11px; letter-spacing:.1em; color:var(--ink3); }
.card p { margin-top:8px; font-size:12.5px; line-height:1.6; color:var(--ink2); }
.card a { display:inline-block; margin-top:10px; font-size:12px; color:var(--ink); }
.back { display:inline-block; margin-top:20px; font-size:13px; color:var(--ink); }
</style>
</head>
<body>
<div class="wrap">
  <h1>基于 S04 左侧导航栏的 10 套风格白模</h1>
  <p class="lede">骨架统一为「左侧导航 + 主区」，差别全部落在风格层：线宽、圆角、字号层级、导航形态、信息密度、拼贴方式。每套仍然覆盖主 HUD、查怪浮窗、失败战报、配装、抽卡、装备二选一、离线邮件七个状态。</p>

  <div class="stage">
    <div class="bar"><a id="openLink" href="__FIRST__" target="_blank" rel="noopener">在新窗口打开</a><span id="stageName">__FIRST_NAME__</span></div>
    <div class="frame"><iframe id="frame" src="__FIRST__" title="白模预览"></iframe></div>
  </div>

  <div class="picker">__PICKER__</div>
  <div class="cards">__CARDS__</div>

  <a class="back" href="index.html">← 返回 12 套框架总览</a>
</div>
<script>
(function () {
  var frame = document.getElementById('frame');
  var link = document.getElementById('openLink');
  var name = document.getElementById('stageName');
  var picks = document.querySelectorAll('.picker button');
  for (var i = 0; i < picks.length; i += 1) {
    picks[i].addEventListener('click', function () {
      var src = this.getAttribute('data-src');
      frame.src = src;
      link.href = src;
      name.textContent = this.getAttribute('data-name');
      for (var j = 0; j < picks.length; j += 1) {
        picks[j].classList.toggle('is-on', picks[j] === this);
      }
    });
  }
}());
</script>
</body>
</html>
"""


def build_gallery(sets):
    picker = "".join(
        '<button type="button" class="%s" data-src="%s.html" data-name="%s">%s</button>'
        % ("is-on" if i == 0 else "", s["key"], s["name"], s["name"].split(" · ")[0])
        for i, s in enumerate(sets))
    cards = "".join(
        '<div class="card"><h3>%s</h3><div class="tagline">%s</div><p>%s</p>'
        '<a href="%s.html" target="_blank" rel="noopener">打开白模 →</a></div>'
        % (s["name"], s["tag"], s["desc"], s["key"])
        for s in sets)
    page = GALLERY.replace("__FIRST__", sets[0]["key"] + ".html")
    page = page.replace("__FIRST_NAME__", sets[0]["name"])
    page = page.replace("__PICKER__", picker)
    page = page.replace("__CARDS__", cards)
    return page


def main():
    sets = build_sets()
    for spec in sets:
        path = os.path.join(HERE, spec["key"] + ".html")
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(G.build_page(spec))
        print("wrote", os.path.basename(path))
    with open(os.path.join(HERE, "index-s04.html"), "w", encoding="utf-8") as handle:
        handle.write(build_gallery(sets))
    print("wrote index-s04.html")


if __name__ == "__main__":
    main()
