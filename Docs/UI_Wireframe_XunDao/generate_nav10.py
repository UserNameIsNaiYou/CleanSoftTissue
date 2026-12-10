# -*- coding: utf-8 -*-
"""左侧导航 6 页（挂机 / 抽卡 / 装备 / 招式 / 秘术 / 灵宠）的 10 套风格白模。

用法：python generate_nav10.py
产出：o01..o10.html、index-nav10.html（同目录）。

信息架构固定：
- 左侧导航 6 项；抽卡页内再分装备 / 招式 / 秘术 / 灵宠 四个池子分页。
- 抽卡页参考原神：海报区 + 池内一览 + 概率与保底 + 单抽 / 十连。
- 装备 / 招式 / 秘术 / 灵宠 四页是各自的配装页。

差别只在风格：底色、线宽、圆角、字号层级、导航形态、信息密度、拼贴方式。
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import generate as G  # noqa: E402
from generate import (  # noqa: E402
    a, wrap_abs, res_strip, arena_block, hero_block, line_tags, tags, pips,
    SLOTS, STATS, modal_detail, modal_report, modal_decision,
)

NAV6 = [
    ("挂机", "hud", "本场战斗与产出"),
    ("抽卡", "gacha-equip", "四池抽取与保底"),
    ("装备", "equip", "12 部位配装"),
    ("招式", "skill", "1 槽主动招式"),
    ("秘术", "art", "3 槽被动秘术"),
    ("灵宠", "pet", "0/1 出战与站位"),
]

PAGE_TABS = [
    ("equip", "装备池"),
    ("skill", "招式池"),
    ("art", "秘术池"),
    ("pet", "灵宠池"),
]

POOLS = {
    "equip": dict(
        title="装备池", sub="12 部位 · 纯属性", total="池内 12 件",
        desc="按最高层决定掉落等级；12 个部位等概率，属性条数与数值随等级提升。",
        cost="100", pity=("12", "50"),
        rates=[("稀有", "3%"), ("精良", "17%"), ("普通", "80%")],
        rare=[("青锋护腕", "Slot_03 · 防御 +12"), ("玄铁护腕", "Slot_03 · 防御 +18"), ("流云战靴", "Slot_08 · 速度 +4")],
        fine=[("素麻衣袍", "Slot_02 · 生命 +80"), ("青铜护腕", "Slot_03 · 防御 +6"), ("云纹腰带", "Slot_07 · 暴击 +2%")],
        common=[("木符", "Slot_11 · 减伤 +1%"), ("粗玉佩", "Slot_10 · 吸血 +1%"), ("石珠", "Slot_12 · 回血 +4")],
    ),
    "skill": dict(
        title="招式池", sub="5 类招式 · 满星转灵光", total="池内 5 件",
        desc="单体爆发 / 群攻 / 持续伤害 / 治疗护盾 / 控制；重复抽到只升星提倍率。",
        cost="100", pity=("12", "50"),
        rates=[("稀有", "3%"), ("精良", "17%"), ("普通", "80%")],
        rare=[("斩仙剑诀", "单体爆发 · ×2.4"), ("定身咒", "控制 · 眩晕"), ("万剑归宗", "群攻 · 打 3 目标")],
        fine=[("回春诀", "治疗护盾 · 盾 120"), ("焚心咒", "持续伤害 · 灼烧")],
        common=[("劈山式", "单体爆发 · ×1.6")],
    ),
    "art": dict(
        title="秘术池", sub="3 触发 × 3 效果", total="池内 5 件",
        desc="开场 / 血量阈值 / 事件三类触发，增伤 / 生存 / 反制三类效果，固定 3 槽。",
        cost="100", pity=("12", "50"),
        rates=[("稀有", "3%"), ("精良", "17%"), ("普通", "80%")],
        rare=[("玄光护体", "开场 · 生存"), ("荆棘反噬", "受击 · 反制"), ("残血狂意", "阈值 · 增伤")],
        fine=[("连环击", "击杀 · 增伤"), ("嗜血", "暴击 · 生存")],
        common=[("铁骨", "开场 · 减伤")],
    ),
    "pet": dict(
        title="灵宠池", sub="0/1 出战 · 可换站位", total="池内 2 只",
        desc="灵宠阵亡不判负，只释放队列位置；出战时可摆在主角前或主角后。",
        cost="100", pity=("12", "50"),
        rates=[("稀有", "2%"), ("精良", "18%"), ("普通", "80%")],
        rare=[("玄龟", "承伤型 · 生 2,400")],
        fine=[("青雀", "输出型 · 攻 180")],
        common=[("灵狐", "辅助型 · 速 220")],
    ),
}

BASE_CSS = """
.page-el { display: none; }
.gachatab { height: 38px; padding: 0 18px; font-size: 13px; color: #5C5C5C;
  border: 1px solid #C6C6C6; border-bottom: 0; background: #FFFFFF; }
.gachatab.is-on { background: #2A2A2A; border-color: #2A2A2A; color: #FFFFFF; font-weight: 700; }
.poster { position: relative; overflow: hidden; border: 1px solid #C6C6C6; background: #FFFFFF; }
.poster > .ph { position: absolute; inset: 0; border: 0; }
.poster-cap { position: absolute; left: 0; right: 0; bottom: 0; padding: 14px 16px;
  background: rgba(255,255,255,.9); border-top: 1px solid #C6C6C6; }
.rate-row { display: flex; align-items: center; justify-content: space-between;
  padding: 6px 0; border-bottom: 1px solid #E2E2E2; font-size: 12px; }
.rate-row:last-child { border-bottom: 0; }
.item-strip { display: flex; gap: 12px; }
.item-group { flex: 1; min-width: 0; border: 1px solid #DCDCDC; padding: 10px 12px; background: #FFFFFF; }
.item-row { display: flex; align-items: center; gap: 8px; padding: 5px 0; font-size: 12px; }
.item-ico { width: 26px; height: 26px; flex: none; border: 1px solid #C6C6C6;
  background: repeating-linear-gradient(45deg,#DFDFDF 0 5px,#EFEFEF 5px 10px); }
.rowcard { display: flex; align-items: center; gap: 10px; padding: 9px 10px;
  border: 1px solid #DCDCDC; background: #FFFFFF; font-size: 12px; }
.rowcard.is-on { border-width: 2px; border-color: #2A2A2A; }
.eqhead { font-size: 11px; letter-spacing: .12em; color: #8C8C8C; }
"""


# --------------------------------------------------------------------------
# 导航 6 项：10 种形态
# --------------------------------------------------------------------------


def nav_items(cls, active="hud"):
    return "".join(
        '<button type="button" class="%s%s" data-view-btn="%s">'
        '<span class="nav-k">%s</span><span class="nav-v">%s</span></button>'
        % (cls, " is-on" if target == active else "", target, label, sub)
        for label, target, sub in NAV6)


def nav_o01(rect):
    inner = ('<div style="position:absolute;inset:0;background:#1E1E1E;color:#F2F2F2;display:flex;flex-direction:column;">'
             '<div style="padding:26px 20px 20px;font-size:17px;font-weight:700;letter-spacing:.12em;'
             'border-bottom:1px solid #3A3A3A;">寻道挂机</div>'
             '<div style="padding-top:8px;">%s</div>'
             '<span style="flex:1;"></span>'
             '<div style="padding:16px 20px;border-top:1px solid #3A3A3A;font-size:10px;'
             'letter-spacing:.2em;color:#8A8A8A;">1x / AUTO</div></div>') % nav_items("navdark")
    return wrap_abs(rect, inner, "导航 · 深色立板")


def nav_o02(rect):
    cells = "".join(
        '<button type="button" class="navvert%s" data-view-btn="%s">%s</button>'
        % (" is-on" if target == "hud" else "", target, label)
        for label, target, _ in NAV6)
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:row-reverse;'
             'justify-content:center;gap:6px;padding:22px 10px;border-left:1px solid #D6D2C8;">'
             '<div class="navvert-title">寻道挂机</div>%s</div>') % cells
    return wrap_abs(rect, inner, "导航 · 竖排右起")


def nav_o03(rect):
    cells = "".join(
        '<button type="button" class="navedit%s" data-view-btn="%s">'
        '<span class="num">%02d</span><span>%s</span></button>'
        % (" is-on" if target == "hud" else "", target, i + 1, label)
        for i, (label, target, _) in enumerate(NAV6))
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;padding:28px 22px;">'
             '<div style="font-size:26px;font-weight:700;letter-spacing:.04em;padding-bottom:20px;'
             'border-bottom:3px solid #2A2A2A;">寻道挂机</div>'
             + cells
             + '<span style="flex:1;"></span>'
             '<div style="font-size:10px;letter-spacing:.2em;color:#8C8C8C;border-top:1px solid #DCDCDC;'
             'padding-top:10px;">ISSUE 01 / MVP</div></div>')
    return wrap_abs(rect, inner, "导航 · 杂志页码")


def nav_o04(rect):
    cells = "".join(
        '<button type="button" class="navterm%s" data-view-btn="%s">'
        '<span class="num">%03d</span><span class="nav-v">%s</span><span class="dot"></span></button>'
        % (" is-on" if target == "hud" else "", target, (i + 1) * 100, label)
        for i, (label, target, _) in enumerate(NAV6))
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;'
             'border-right:1px solid #B8B8B8;">'
             '<div style="padding:14px 12px;font-size:11px;letter-spacing:.2em;color:#7A7A7A;'
             'border-bottom:1px solid #C6C6C6;">NAV / 6</div>'
             + cells
             + '<span style="flex:1;"></span>'
             '<div style="padding:10px 12px;font-size:10px;color:#8C8C8C;border-top:1px solid #C6C6C6;">'
             "STATUS: RUNNING</div></div>")
    return wrap_abs(rect, inner, "导航 · 终端表")


def nav_o05(rect):
    cells = "".join(
        '<button type="button" class="navskew%s" data-view-btn="%s">%s</button>'
        % (" is-on" if target == "hud" else "", target, label)
        for label, target, _ in NAV6)
    inner = ('<div style="position:absolute;inset:0;background:#2A2A2A;color:#F2F2F2;'
             'display:flex;flex-direction:column;gap:2px;padding:24px 0 0;'
             'clip-path:polygon(0 0,100% 0,88% 100%,0 100%);">'
             '<div style="padding:0 22px 20px;font-size:17px;font-weight:800;letter-spacing:.14em;">寻道挂机</div>'
             + cells + "</div>")
    return wrap_abs(rect, inner, "导航 · 斜切")


def nav_o06(rect):
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;'
             'background:#F2F2F2;border-right:1px solid #C9C9C9;">'
             '<div style="padding:30px 26px 24px;font-size:22px;font-weight:800;letter-spacing:.1em;">'
             '寻道挂机</div>'
             + nav_items("navwide")
             + '<span style="flex:1;"></span>'
             '<div style="padding:20px 26px;border-top:1px solid #D5D5D5;font-size:11px;color:#8C8C8C;">'
             "六页导航 · 抽卡内含四池</div></div>")
    return wrap_abs(rect, inner, "导航 · 超宽")


def nav_o07(rect):
    cells = "".join(
        '<button type="button" class="navwin%s" data-view-btn="%s">%s</button>'
        % (" is-on" if target == "hud" else "", target, label)
        for label, target, _ in NAV6)
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;gap:6px;padding:10px;">'
             '<div style="font-size:11px;letter-spacing:.16em;color:#8C8C8C;padding:4px 2px;">导航</div>'
             + cells + "</div>")
    return wrap_abs(rect, inner, "导航 · 窗口列表")


def nav_o08(rect):
    cells = "".join(
        '<button type="button" class="navgrid%s" data-view-btn="%s">%s</button>'
        % (" is-on" if target == "hud" else "", target, label)
        for label, target, _ in NAV6)
    inner = ('<div style="position:absolute;inset:0;display:grid;grid-template-rows:repeat(6,1fr);'
             'background:#EDEDED;">%s</div>') % cells
    return wrap_abs(rect, inner, "导航 · 等分棋盘")


def nav_o09(rect):
    cells = "".join(
        '<button type="button" class="navtab%s" data-view-btn="%s">%s</button>'
        % (" is-on" if target == "hud" else "", target, label)
        for label, target, _ in NAV6)
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;gap:6px;padding:16px 0 16px 12px;">'
             '<div style="font-size:15px;font-weight:700;padding:0 6px 14px;">寻道挂机</div>'
             + cells + "</div>")
    return wrap_abs(rect, inner, "导航 · 文件夹标签")


def nav_o10(rect):
    cells = "".join(
        '<button type="button" class="navdoc%s" data-view-btn="%s">'
        '<span>%s</span><span class="num">%02d</span></button>'
        % (" is-on" if target == "hud" else "", target, label, i + 1)
        for i, (label, target, _) in enumerate(NAV6))
    inner = ('<div style="position:absolute;inset:0;display:flex;flex-direction:column;'
             'border-right:1px solid #DCDCDC;padding:30px 14px 30px 16px;">'
             '<div style="font-size:12px;letter-spacing:.3em;color:#8C8C8C;padding-bottom:18px;">寻道</div>'
             + cells
             + '<span style="flex:1;"></span>'
             '<div style="font-size:10px;letter-spacing:.2em;color:#A0A0A0;">P.01</div>'
             + "</div>")
    return wrap_abs(rect, inner, "导航 · 文档目录")


# --------------------------------------------------------------------------
# 页面外壳
# --------------------------------------------------------------------------


def page_shell(title, head_extra, body, footer_left, footer_right):
    return ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;">'
            '<div class="p-hd"><span class="t-lg">%s</span>%s<span class="grow"></span>'
            '<button type="button" class="btn btn--sm btn--icon" data-view-btn="hud">✕</button></div>'
            '<div class="p-bd" style="display:flex;flex-direction:column;gap:14px;">%s</div>'
            '<div class="p-ft"><span class="t-xs faint" style="flex:1;">%s</span>%s</div>'
            "</div>") % (title, head_extra, body, footer_left, footer_right)


def page_el(key, inner, anno):
    return '<div id="page-%s" class="el page-el" data-anno="%s">%s</div>' % (key, anno, inner)


# --------------------------------------------------------------------------
# 抽卡页（原神式）
# --------------------------------------------------------------------------


def poster(rect_w, rect_h, pool):
    return ('<div class="poster" style="width:%dpx;height:%dpx;flex:none;">'
            '<div class="ph">海报位 3:4</div>'
            '<span class="tag" style="position:absolute;left:12px;top:12px;">UP</span>'
            '<span class="tag tag--line" style="position:absolute;right:12px;top:12px;">限时</span>'
            '<div class="poster-cap">'
            '<div class="t-lg">%s</div>'
            '<div class="t-xs faint">%s</div>'
            "</div></div>") % (rect_w, rect_h, pool["title"], pool["sub"])


def rate_block(pool):
    rows = "".join('<div class="rate-row"><span>%s</span><b class="num">%s</b></div>' % (k, v)
                   for k, v in pool["rates"])
    return ('<div><div class="eqhead">概率</div><div class="card" style="margin-top:6px;padding:4px 10px;">'
            "%s</div></div>") % rows


def gacha_info(pool, w):
    got, cap = pool["pity"]
    pct = int(float(got) / float(cap) * 100)
    ten = str(int(pool["cost"]) * 10)
    return (
        '<div style="flex:1;min-width:0;display:flex;flex-direction:column;gap:10px;">'
        '<div><div class="row" style="justify-content:space-between;">'
        '<span class="t-lg">' + pool["title"] + '</span>'
        '<span class="tag">' + pool["total"] + "</span></div>"
        '<div class="t-sm muted" style="margin-top:4px;">' + pool["desc"] + "</div></div>"
        "<div>" + rate_block(pool) + "</div>"
        '<div><div class="row" style="justify-content:space-between;">'
        '<span class="eqhead">软保底</span><b class="num t-sm">' + got + " / " + cap + "</b></div>"
        '<div class="bar" style="margin-top:6px;"><i style="width:' + str(pct) + '%;"></i></div></div>'
        '<div class="row" style="justify-content:space-between;border-top:1px solid #E2E2E2;padding-top:8px;">'
        '<span class="t-xs faint">单抽消耗</span><b class="num t-md">' + pool["cost"] + " 灵光</b></div>"
        '<div class="row" style="gap:10px;margin-top:auto;flex-wrap:nowrap;">'
        '<button type="button" class="btn" style="flex:1;height:56px;flex-direction:column;gap:0;">'
        "单抽 ×1" + '<span class="t-xs">' + pool["cost"] + " 灵光</span></button>"
        '<button type="button" class="btn btn--pri" style="flex:1;height:56px;flex-direction:column;gap:0;">'
        "十连 ×10" + '<span class="t-xs">' + ten + " 灵光</span></button></div>"
        '<div class="row" style="gap:14px;">'
        '<button type="button" class="btn btn--sm btn--ghost">抽取历史</button>'
        '<button type="button" class="btn btn--sm btn--ghost">池子详情</button>'
        '<span class="grow"></span><span class="t-xs faint">四池按最高层解锁</span></div>'
        "</div>")


def item_group(name, items):
    rows = "".join(
        '<div class="item-row"><span class="item-ico"></span><span style="flex:1;min-width:0;" class="ellip">%s</span>'
        '<span class="t-xs faint ellip" style="max-width:130px;">%s</span></div>' % (n, note)
        for n, note in items)
    return ('<div class="item-group"><div class="row" style="justify-content:space-between;">'
            '<span class="eqhead">%s</span><span class="t-xs faint num">%d 件</span></div>'
            '<div style="margin-top:4px;">%s</div></div>') % (name, len(items), rows)


def gacha_body(w, h, key, ratio=None):
    pool = POOLS[key]
    strip_h = 168 if h < 760 else 190
    ratio = ratio if ratio else (0.4 if w >= 1120 else 0.34)
    poster_w = int(w * ratio)
    poster_h = h - strip_h - 14
    body = ('<div style="display:flex;gap:14px;min-height:0;">%s%s</div>'
            % (poster(poster_w, poster_h, pool), gacha_info(pool, w - poster_w - 14)))
    body += ('<div style="height:%dpx;flex:none;">%s</div>'
             % (strip_h, item_strip(pool, strip_h)))
    return body


def item_strip(pool, height):
    groups = (item_group("稀有", pool["rare"])
              + item_group("精良", pool["fine"])
              + item_group("普通", pool["common"]))
    return '<div class="item-strip" style="height:%dpx;">%s</div>' % (height, groups)


# --------------------------------------------------------------------------
# 四个配装页
# --------------------------------------------------------------------------


def eq_cells(cols, cell_h):
    out = []
    for slot_id, label, stat, rarity, empty in SLOTS:
        cls = "slot slot--empty eq-cell" if empty else "slot eq-cell"
        body = '<span class="idx%s">%s</span>' % ("" if empty else " idx--ink", slot_id)
        body += '<span class="t-xs" style="font-weight:700;">%s</span>' % label
        if not empty:
            body += '<span class="t-xs faint num">%s</span>' % stat
            body += '<span class="tag tag--sm">%s</span>' % rarity
        out.append('<div class="%s" style="height:%dpx;">%s</div>' % (cls, cell_h, body))
    return '<div class="g%d">%s</div>' % (cols, "".join(out))


def stat_cells(cols):
    return ('<div class="g%d">%s</div>' % (cols, "".join(
        '<div class="stat-cell card card--flat"><span class="t-xs faint">%s</span><b class="num t-sm">%s</b></div>'
        % (k, v) for k, v in STATS)))


def equip_body(w, h):
    if w >= 1300:
        body = ('<div class="p-col" style="width:%dpx;"><div class="eqhead">12 部位装备</div>%s</div>'
                '<div class="p-col" style="width:420px;"><div class="eqhead">属性汇总</div>%s'
                '<div class="card card--flat" style="padding:10px;"><span class="t-xs muted">'
                "空位由抽卡直接穿上；同部位替换在抽卡页做二选一。</span></div></div>"
                ) % (int(w * 0.56), eq_cells(6, 104), stat_cells(2))
    else:
        body = ('<div class="p-col p-scroll" style="flex:1;"><div class="eqhead">12 部位装备</div>%s'
                '<div class="eqhead">属性汇总</div>%s</div>') % (eq_cells(4, 92), stat_cells(5))
    return body


def skill_body(w, h):
    compact = h < 740
    left_w = int(w * 0.36) if w >= 1100 else w - 28
    icon = 88 if compact else 120
    pad = 12 if compact else 16
    left = ('<div class="card card--flat" style="width:%dpx;padding:%dpx;display:flex;flex-direction:column;gap:%dpx;">'
            '<div class="ph" style="width:%dpx;height:%dpx;">招式图标</div>'
            '<div class="t-lg">斩仙剑诀</div>'
            '<div class="row">%s%s</div>'
            '<div class="t-sm muted">满能量自动释放，释放后能量清零；无冷却、无额外条件。</div>'
            '<div class="row" style="justify-content:space-between;"><span class="t-xs faint">当前星级</span>%s</div>'
            '<div class="row" style="justify-content:space-between;"><span class="t-xs faint">倍率</span>'
            '<b class="num t-md">×2.4</b></div>'
            '<span class="grow"></span>'
            '<button type="button" class="btn btn--block">卸下招式</button></div>') % (
        left_w, pad, 8 if compact else 10, icon, icon, tags("单体爆发"), line_tags("无冷却"), pips(2))

    rows = "".join(
        '<div class="rowcard%s"><span class="item-ico"></span>'
        '<span style="flex:1;min-width:0;"><span class="t-sm" style="font-weight:700;">%s</span>'
        '<span class="t-xs faint" style="display:block;">%s</span></span>'
        '<span class="t-xs num">%s</span><span class="tag tag--sm">%s</span></div>'
        % (" is-on" if i == 0 else "", name, kind, mult, "已装备" if i == 0 else "切换")
        for i, (name, kind, mult) in enumerate([
            ("斩仙剑诀", "单体爆发", "×2.4"), ("万剑归宗", "群攻", "×1.8"),
            ("焚心咒", "持续伤害", "×0.6/跳"), ("回春诀", "治疗护盾", "盾 120"),
            ("定身咒", "控制 · 眩晕", "1 回合")]))
    right = ('<div class="p-col" style="flex:1;"><div class="eqhead">已拥有招式 · 5</div>'
             '<div style="display:flex;flex-direction:column;gap:6px;">%s</div>'
             '<div class="t-xs faint">重复抽到升星只提倍率，满星后转灵光。</div></div>') % rows
    if w >= 1100:
        return left + right
    return '<div class="p-col p-scroll" style="flex:1;">%s%s</div>' % (left, right)


def art_body(w, h):
    slots = [("秘法 1", "玄光护体", "开场触发", "生存", "盾 120", True),
             ("秘法 2", "残血狂意", "血量阈值", "增伤", "+18%", True),
             ("秘法 3", "荆棘反噬", "受击触发", "反制", "反伤 35%", True)]
    top = ('<div class="g3">%s</div>' % "".join(
        '<div class="card" style="padding:12px;display:flex;flex-direction:column;gap:6px;">'
        '<div class="row" style="justify-content:space-between;"><span class="eqhead">%s</span>%s</div>'
        '<div class="t-md" style="font-weight:700;">%s</div>'
        '<div class="row">%s%s</div>'
        '<div class="row" style="justify-content:space-between;"><span class="t-xs faint">数值</span>'
        '<b class="num t-sm">%s</b></div>'
        '<button type="button" class="btn btn--sm btn--block">卸下</button></div>'
        % (name, tags("已装备"), n2, trigger, effect, value)
        for name, n2, trigger, effect, value, on in slots))

    owned = [("玄光护体", "开场", "生存", "盾 120", True), ("残血狂意", "阈值", "增伤", "+18%", True),
             ("荆棘反噬", "受击", "反制", "反 35%", True), ("连环击", "击杀", "增伤", "+12%", False),
             ("嗜血", "暴击", "生存", "吸 6%", False)]
    rows = "".join(
        '<div class="rowcard%s"><span style="flex:1;min-width:0;"><span class="t-sm" style="font-weight:700;">%s</span>'
        '<span class="t-xs faint" style="display:block;">%s · %s</span></span>'
        '<span class="t-xs num">%s</span><span class="tag tag--sm%s">%s</span></div>'
        % (" is-on" if on else "", name, trig, eff, val, "" if on else " tag--lock", "已装备" if on else "装备")
        for name, trig, eff, val, on in owned)
    return ('<div class="p-col p-scroll" style="flex:1;"><div class="eqhead">3 个秘法槽</div>%s'
            '<div class="eqhead">已拥有秘术 · 5</div>'
            '<div style="display:flex;flex-direction:column;gap:6px;">%s</div>'
            '<div class="t-xs faint">触发器与效果各 3 类；反伤等间接伤害必须打上间接标记，避免互相反伤死循环。</div>'
            "</div>") % (top, rows)


def pet_body(w, h):
    left = ('<div class="card card--flat" style="width:%dpx;padding:16px;display:flex;flex-direction:column;gap:10px;">'
            '<div class="ph" style="width:140px;height:140px;">灵宠 Spine</div>'
            '<div class="t-lg">玄龟 · 承伤型</div>'
            '<div class="t-xs faint num">生 2,400 · 防 120 · 速 180</div>'
            '<div class="row" style="justify-content:space-between;align-items:center;">'
            '<span class="t-xs faint">站位</span>'
            '<div class="tabs-pill"><button type="button" class="tab is-on" style="height:28px;font-size:11px;">主角前</button>'
            '<button type="button" class="tab" style="height:28px;font-size:11px;">主角后</button></div></div>'
            '<div class="t-xs faint">阵亡不判负，只释放队列位置。</div>'
            '<span class="grow"></span>'
            '<button type="button" class="btn btn--block">下阵</button></div>'
            ) % (int(w * 0.34) if w >= 1100 else w - 28)

    rows = "".join(
        '<div class="rowcard%s"><span class="item-ico"></span>'
        '<span style="flex:1;min-width:0;"><span class="t-sm" style="font-weight:700;">%s</span>'
        '<span class="t-xs faint" style="display:block;">%s</span></span>'
        '<span class="t-xs num">%s</span><span class="tag tag--sm%s">%s</span></div>'
        % (" is-on" if on else "", name, role, stats, "" if on else " tag--lock", "已上阵" if on else "上阵")
        for name, role, stats, on in [
            ("玄龟", "承伤型", "生 2,400 · 防 120", True),
            ("青雀", "输出型", "攻 180 · 速 240", False),
            ("灵狐", "辅助型", "速 220 · 回血", False)])
    right = ('<div class="p-col" style="flex:1;"><div class="eqhead">已拥有灵宠 · 3</div>'
             '<div style="display:flex;flex-direction:column;gap:6px;">%s</div>'
             '<div class="t-xs faint">同时只能出战 1 只；不带宠时最多 4 个召唤物，带宠时 3 个。</div></div>') % rows
    if w >= 1100:
        return left + right
    return '<div class="p-col p-scroll" style="flex:1;">%s%s</div>' % (left, right)


# --------------------------------------------------------------------------
# 页面装配
# --------------------------------------------------------------------------

TEMPLATE = """<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>__TITLE__</title>
<link rel="stylesheet" href="wire.css">
<style>
.modal { display: none; }
#m-detail { left: 650px; top: 210px; width: 620px; height: 660px; }
#m-report { left: 580px; top: 240px; width: 760px; height: 600px; }
#m-decision { left: 510px; top: 220px; width: 900px; height: 640px; }
body[data-screen="detail"] #scrim,
body[data-screen="report"] #scrim,
body[data-screen="decision"] #scrim { display: block; }
body[data-screen="detail"] #m-detail,
body[data-screen="report"] #m-report,
body[data-screen="decision"] #m-decision { display: block; }
__BASE__
__CSS__
</style>
</head>
<body class="show-annot" data-screen="hud">

<div class="pagebar">
  <div class="pb-id"><a class="pb-back" href="index-nav10.html">← 10 套导航稿</a><b>__NAME__</b><span>__TAG__</span></div>
  <nav class="pb-screens">__NAV__</nav>
  <span class="pb-hint" id="pbHint"></span>
  <div class="pb-switches">
    <label><input type="checkbox" id="tgAnnot" checked> 尺寸标注</label>
    <label><input type="checkbox" id="tgGrid"> 栅格</label>
    <label><input type="checkbox" id="tgSafe"> 安全区</label>
  </div>
</div>

<div class="viewport">
<div class="stage-wrap" id="stageWrap">
<div class="stage" id="stage">
  <div class="gridlayer"></div>
  <div class="safeframe"></div>
__CONTENT__
  <div class="scrim" id="scrim"></div>
__MODALS__
</div>
</div>
</div>

<script src="wire.js"></script>
</body>
</html>
"""

PAGEBAR = [
    ("hud", "挂机"), ("gacha-equip", "抽卡"), ("equip", "装备"), ("skill", "招式"),
    ("art", "秘术"), ("pet", "灵宠"), ("detail", "查怪"), ("report", "战报"), ("decision", "二选一"),
]


def build_css(spec):
    out = ["#arena{%s}" % a(*spec["arena"])]
    out.append("#page-equip, #page-skill, #page-art, #page-pet, #page-mail {%s}" % a(*spec["page"]))
    out.append("#page-gacha-equip, #page-gacha-skill, #page-gacha-art, #page-gacha-pet {%s}" % a(*spec["page"]))
    for key in ("gacha-equip", "gacha-skill", "gacha-art", "gacha-pet", "equip", "skill", "art", "pet"):
        out.append('body[data-screen="%s"] #page-%s{display:block;}' % (key, key))
        out.append('body[data-screen="%s"] #arena{display:none;}' % key)
        for ident in ("hero", "entries") + tuple(spec.get("extra_hide", ())):
            out.append('body[data-screen="%s"] #%s{display:none;}' % (key, ident))
    out.append('body[data-screen="decision"] #page-gacha-equip{display:block;}')
    out.append('body[data-screen="decision"] #arena{display:none;}')
    for ident in ("hero", "entries") + tuple(spec.get("extra_hide", ())):
        out.append('body[data-screen="decision"] #%s{display:none;}' % ident)
    out.append(spec.get("css", ""))
    return "\n".join(out)


def build_page(spec):
    nav = ""
    for key, label in PAGEBAR:
        extra = ' data-group="gacha"' if key == "gacha-equip" else ""
        nav += '<button type="button" data-view-btn="%s"%s>%s</button>' % (key, extra, label)

    nav_html = spec["nav"].replace('data-view-btn="gacha-equip"',
                                   'data-view-btn="gacha-equip" data-group="gacha"')
    content = [nav_html]
    content.append(arena_block(spec["arena"]))
    content.extend(spec["hud"])

    for key, _ in PAGE_TABS:
        pool = POOLS[key]
        tabs = "".join(
            '<button type="button" class="gachatab%s" data-view-btn="gacha-%s">%s</button>'
            % (" is-on" if k == key else "", k, label) for k, label in PAGE_TABS)
        content.append(page_el("gacha-" + key, page_shell(
            "抽卡", '<span class="tag tag--live">战斗中</span>' + tabs,
            gacha_body(spec["page"][2], spec["page"][3] - 132, key, spec.get("poster_ratio")),
            "四池按最高层逐个解锁 · 单抽与十连同价 · 结果逐件翻开",
            '<button type="button" class="btn btn--sm btn--ghost" data-view-btn="decision">看二选一</button>'
            '<button type="button" class="btn btn--sm btn--pri" data-view-btn="hud">返回挂机</button>'),
            "抽卡 · %s" % pool["title"]))

    content.append(page_el("equip", page_shell(
        "装备", '<span class="tag tag--live">战斗中</span>'
        '<span class="t-sm muted">改动只写编辑态，下一场生效</span>',
        equip_body(spec["page"][2], spec["page"][3] - 132),
        "12 部位 · 纯属性 · 无特殊词条",
        '<button type="button" class="btn btn--sm" data-view-btn="gacha-equip">去抽装备</button>'
        '<button type="button" class="btn btn--sm btn--pri" data-view-btn="hud">返回挂机</button>'), "装备页"))

    content.append(page_el("skill", page_shell(
        "招式", '<span class="tag tag--live">战斗中</span>'
        '<span class="t-sm muted">1 个槽位 · 免费切换</span>',
        skill_body(spec["page"][2], spec["page"][3] - 132),
        "满能量自动释放 · 释放后清零 · 无冷却",
        '<button type="button" class="btn btn--sm" data-view-btn="gacha-skill">去抽招式</button>'
        '<button type="button" class="btn btn--sm btn--pri" data-view-btn="hud">返回挂机</button>'), "招式页"))

    content.append(page_el("art", page_shell(
        "秘术", '<span class="tag tag--live">战斗中</span>'
        '<span class="t-sm muted">固定 3 个槽位 · 纯被动</span>',
        art_body(spec["page"][2], spec["page"][3] - 132),
        "3 类触发 × 3 类效果 · 无冷却、无频率限制字段",
        '<button type="button" class="btn btn--sm" data-view-btn="gacha-art">去抽秘术</button>'
        '<button type="button" class="btn btn--sm btn--pri" data-view-btn="hud">返回挂机</button>'), "秘术页"))

    content.append(page_el("pet", page_shell(
        "灵宠", '<span class="tag tag--live">战斗中</span>'
        '<span class="t-sm muted">0 或 1 只出战</span>',
        pet_body(spec["page"][2], spec["page"][3] - 132),
        "灵宠阵亡不判负 · 不带宠最多 4 召唤",
        '<button type="button" class="btn btn--sm" data-view-btn="gacha-pet">去抽灵宠</button>'
        '<button type="button" class="btn btn--sm btn--pri" data-view-btn="hud">返回挂机</button>'), "灵宠页"))

    page = TEMPLATE
    page = page.replace("__TITLE__", spec["name"] + " · 寻道挂机 UI 白模")
    page = page.replace("__NAME__", spec["name"])
    page = page.replace("__TAG__", spec["tag"])
    page = page.replace("__NAV__", nav)
    page = page.replace("__BASE__", BASE_CSS)
    page = page.replace("__CSS__", build_css(spec))
    page = page.replace("__CONTENT__", "\n".join(content))
    page = page.replace("__MODALS__", modal_detail() + modal_report() + modal_decision())
    return page


# --------------------------------------------------------------------------
# 10 套风格
# --------------------------------------------------------------------------

S01 = """
.stage { background: #1E1E1E; color: #F2F2F2; }
.card { background: #262626; border-color: #4A4A4A; color: #F2F2F2; }
.card--flat { background: #2E2E2E; border-color: #4A4A4A; }
.btn { background: #2E2E2E; border-color: #6A6A6A; color: #F2F2F2; }
.btn--pri { background: #F2F2F2; border-color: #F2F2F2; color: #1E1E1E; }
.btn--ghost { border-color: #5A5A5A; color: #B9B9B9; }
.tag { background: #2E2E2E; border-color: #5A5A5A; color: #D6D6D6; }
.tag--line { background: transparent; }
.tag--ink { background: #F2F2F2; border-color: #F2F2F2; color: #1E1E1E; }
.tag--live::before { background: #F2F2F2; }
.slot, .unit-art, .item-ico, .rowcard, .poster, .item-group { background: #2A2A2A; border-color: #4A4A4A; }
.ph { background: repeating-linear-gradient(45deg,#333 0 7px,#3A3A3A 7px 14px); border-color: #4A4A4A; color: #8A8A8A; }
.bar { background: #333; border-color: #5A5A5A; }
.bar > i { background: #F2F2F2; }
.hdr, .eqhead, .t-xs.faint { color: #8A8A8A; }
.navdark .nav-k { display: block; font-size: 14px; }
.navdark .nav-v { display: none; }
.navdark { display: block; width: 100%; text-align: left; padding: 15px 20px; color: #B0B0B0;
  border-left: 3px solid transparent; }
.navdark:hover { background: #2A2A2A; color: #FFFFFF; }
.navdark.is-on { background: #2E2E2E; color: #FFFFFF; border-left-color: #FFFFFF; font-weight: 700; }
.nav-k { font-size: 14px; }
.nav-v { display: none; }
.modal, .p-hd, .p-ft { background: #262626; border-color: #4A4A4A; }
"""

S02 = """
.stage { background: #F7F5F0; }
.card { background: #FFFDF9; border-color: #D8D2C4; }
.card--flat { background: #F3EFE6; }
.btn { border-color: #C9C2B2; background: #FFFDF9; }
.btn--pri { background: #2A2A2A; border-color: #2A2A2A; }
.tag { background: #F3EFE6; border-color: #D8D2C4; }
.slot { border-color: #D8D2C4; }
.unit-art, .ph { border-color: #D8D2C4; }
.bar { background: #E6E0D2; border-color: #D8D2C4; }
.navvert-title { writing-mode: vertical-rl; text-orientation: upright; font-size: 16px;
  letter-spacing: .3em; color: #8C846F; padding-bottom: 26px; }
.navvert { writing-mode: vertical-rl; text-orientation: upright; height: 100%;
  padding: 18px 0; font-size: 14px; letter-spacing: .34em; color: #7A7263;
  border-right: 1px solid #D8D2C4; }
.navvert:hover { color: #2A2A2A; }
.navvert.is-on { color: #2A2A2A; font-weight: 700; background: #FFFDF9; }
.nav-k, .nav-v { display: none; }
.ellip { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
"""

S03 = """
.stage { background: #FCFCFA; }
.card { background: #FFFFFF; border-color: #E0E0DC; border-radius: 0; }
.card--flat { background: #F6F6F4; }
.btn { border-color: #C9C9C4; border-radius: 0; }
.btn--pri { background: #2A2A2A; }
.tag { border-radius: 0; }
.t-lg, .t-xl { font-family: "Songti SC", "SimSun", serif; }
.eqhead { letter-spacing: .24em; }
.poster-cap { padding: 18px 18px 16px; border-top: 2px solid #2A2A2A; background: rgba(255,255,255,.95); }
.poster-cap .t-lg { font-size: 30px; letter-spacing: .02em; }
.poster { border-width: 0 0 0 0; }
.navedit { display: flex; align-items: baseline; gap: 14px; width: 100%; text-align: left;
  padding: 14px 0; border-bottom: 1px solid #E4E4E0; font-size: 15px; color: #5C5C5C; }
.navedit .num { font-size: 11px; letter-spacing: .1em; color: #A8A8A8; }
.navedit:hover { color: #2A2A2A; }
.navedit.is-on { color: #2A2A2A; font-weight: 700; border-bottom: 3px solid #2A2A2A; }
.nav-k, .nav-v { display: none; }
.panel-el .p-hd, .p-hd { border-bottom: 3px solid #2A2A2A; }
"""

S04 = """
.stage { background: #F3F3F1; font-family: Consolas, "Courier New", "Microsoft YaHei", monospace; }
.card { background: #FAFAF8; border-color: #C4C4C0; }
.card--flat { background: #ECECE8; }
.btn { border-color: #B8B8B4; border-radius: 0; font-size: 12px; }
.btn--pri { background: #2A2A2A; }
.tag { border-radius: 0; border-color: #C4C4C0; background: #FFFFFF; font-size: 10px; }
.slot { border-radius: 0; }
.unit-art, .ph { border-radius: 0; }
.navterm { display: grid; grid-template-columns: 42px 1fr 12px; align-items: center; gap: 8px;
  width: 100%; text-align: left; padding: 12px; font-size: 12px; color: #6A6A6A;
  border-bottom: 1px solid #DEDEDA; }
.navterm .num { font-size: 10px; color: #9A9A9A; }
.navterm .dot { width: 6px; height: 6px; border: 1px solid #9A9A9A; }
.navterm.is-on { background: #2A2A2A; color: #FFFFFF; }
.navterm.is-on .num { color: #B9B9B9; }
.navterm.is-on .dot { background: #FFFFFF; border-color: #FFFFFF; }
.nav-k, .nav-v { display: none; }
.hdr, .eqhead { letter-spacing: .18em; }
"""

S05 = """
.stage { background: #EDEDED; }
.card { background: #FFFFFF; border: 2px solid #2A2A2A; }
.card--flat { background: #F2F2F2; }
.btn { border: 2px solid #2A2A2A; border-radius: 0; font-weight: 700; }
.btn--pri { background: #2A2A2A; }
.tag { border-radius: 0; border: 2px solid #2A2A2A; background: #FFFFFF; font-weight: 700; }
.unit-art, .slot { border-width: 2px; border-color: #2A2A2A; }
.poster { border-width: 2px; border-color: #2A2A2A; clip-path: polygon(0 0,100% 0,100% 92%,94% 100%,0 100%); }
.navskew { display: block; width: 100%; text-align: left; padding: 18px 24px; font-size: 15px;
  color: #D6D6D6; background: #3A3A3A; margin-bottom: 2px;
  clip-path: polygon(0 0,100% 0,86% 100%,0 100%); }
.navskew.is-on { background: #FFFFFF; color: #2A2A2A; font-weight: 800; }
.nav-k, .nav-v { display: none; }
"""

S06 = """
.stage { background: #F4F4F2; }
.card { background: #FFFFFF; border-color: #D4D4D0; }
.card--flat { background: #EFEFEC; }
.btn { border-color: #C0C0BC; }
.btn--pri { background: #2A2A2A; }
.navwide { display: block; width: 100%; text-align: left; padding: 16px 26px;
  border-bottom: 1px solid #E2E2DE; }
.navwide .nav-k { display: block; font-size: 20px; font-weight: 700; color: #2A2A2A; }
.navwide .nav-v { display: block; font-size: 11px; color: #8C8C8C; margin-top: 2px; }
.navwide:hover { background: #EDEDEA; }
.navwide.is-on { background: #2A2A2A; }
.navwide.is-on .nav-k { color: #FFFFFF; }
.navwide.is-on .nav-v { color: #B9B9B9; }
"""

S07 = """
.stage { background: #E8E8E8; }
.card { background: #FBFBFB; border-color: #B4B4B4; box-shadow: 0 0 0 1px #FFFFFF, 0 2px 0 #C9C9C9; }
.card--flat { background: #F1F1F1; }
.btn { border-color: #B4B4B4; }
.btn--pri { background: #2A2A2A; }
.navwin { display: block; width: 100%; text-align: left; padding: 12px 14px; font-size: 13px;
  background: #FBFBFB; border: 1px solid #B4B4B4; color: #5C5C5C; }
.navwin.is-on { background: #2A2A2A; color: #FFFFFF; border-color: #2A2A2A; font-weight: 700; }
.nav-k, .nav-v { display: none; }
.panel-el .p-hd { background: #F1F1F1; border-bottom: 1px solid #B4B4B4; }
"""

S08 = """
.stage { background: #F0F0F0; }
.card { background: #FFFFFF; border-color: #C6C6C6; }
.card--flat { background: #EDEDED; }
.btn { border-color: #BEBEBE; border-radius: 0; }
.btn--pri { background: #2A2A2A; }
.tag { border-radius: 0; }
.slot { border-radius: 0; }
.navgrid { display: flex; align-items: center; justify-content: center; font-size: 15px;
  border-bottom: 1px solid #D6D6D6; color: #5C5C5C; background: #FFFFFF; }
.navgrid:hover { background: #E8E8E8; }
.navgrid.is-on { background: #2A2A2A; color: #FFFFFF; font-weight: 700; border-color: #2A2A2A; }
.nav-k, .nav-v { display: none; }
"""

S09 = """
.stage { background: #F6F4EE; }
.card { background: #FFFFFF; border-color: #D6D0C0; }
.card--flat { background: #F4F0E6; }
.btn { border-color: #C9C2B0; }
.btn--pri { background: #2A2A2A; }
.navtab { display: block; width: 100%; text-align: left; padding: 14px 16px; font-size: 14px;
  color: #6A6558; border: 1px solid #D6D0C0; border-right: 0; background: #EFEADF; }
.navtab.is-on { background: #FFFFFF; color: #2A2A2A; font-weight: 700;
  border-right: 1px solid #FFFFFF; margin-right: -1px; }
.nav-k, .nav-v { display: none; }
"""

S10 = """
.stage { background: #FBFBFB; }
.card { background: #FFFFFF; border-color: #E0E0E0; }
.card--flat { background: #F5F5F5; }
.btn { border-color: #CFCFCF; border-bottom-width: 2px; }
.btn--pri { background: #2A2A2A; }
.navdoc { display: flex; justify-content: space-between; width: 100%; text-align: left;
  padding: 12px 0; font-size: 13px; color: #6A6A6A; border-bottom: 1px solid #E6E6E6; }
.navdoc .num { font-size: 10px; color: #B0B0B0; }
.navdoc:hover { color: #2A2A2A; }
.navdoc.is-on { color: #2A2A2A; font-weight: 700; }
.nav-k, .nav-v { display: none; }
.ellip { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
"""


def side_panel(rect, ident="side"):
    inner = ('<div class="card" style="position:absolute;inset:0;padding:14px;display:flex;flex-direction:column;gap:10px;">'
             '<div class="eqhead">本场</div>'
             '<div class="num" style="font-size:46px;line-height:1;">01</div>'
             '<div class="t-xs faint">当前层 · 寒潭 · 普通层</div>'
             '<div class="divider"></div>'
             '<div class="mini-row"><span>最高层</span><b class="num">01</b></div>'
             '<div class="mini-row"><span>灵光</span><b class="num">1,024</b></div>'
             '<div class="mini-row"><span>每秒</span><b class="num">+12</b></div>'
             '<div class="divider"></div>'
             '<div class="eqhead">状态</div>'
             '<div class="row">' + line_tags("护盾 0", "DoT 0", "眩晕 0", "秘法 3 / 3") + "</div>"
             '<span style="flex:1;"></span>'
             '<div class="t-xs faint">待应用改动 2 项 · 下一场生效</div>'
             "</div>")
    return wrap_abs(rect, inner, "本场状态", ident)


def running_head(rect, anno="刊头"):
    inner = ('<div style="position:absolute;inset:0;display:flex;align-items:center;justify-content:space-between;'
             'border-bottom:2px solid #2A2A2A;">'
             '<span style="font-size:13px;letter-spacing:.24em;">寻道挂机 · 第 01 层 · 寒潭</span>'
             '<span class="num" style="font-size:10px;letter-spacing:.2em;color:#8C8C8C;">CH.01 — 挂机</span>'
             "</div>")
    return wrap_abs(rect, inner, anno, "head")


def stat_band(rect, anno="刊头数据带"):
    cells = [("当前层", "01"), ("最高层", "01"), ("灵光", "1,024"), ("产出", "+12 / 秒")]
    body = ""
    for i, (key, value) in enumerate(cells):
        border = "" if i == 0 else "border-left:1px solid #DCDCDC;"
        body += ('<div style="flex:1;padding:0 18px;%sdisplay:flex;flex-direction:column;justify-content:center;">'
                 '<span class="eqhead">%s</span>'
                 '<b class="num" style="font-size:34px;line-height:1.05;letter-spacing:-.01em;">%s</b></div>'
                 % (border, key, value))
    inner = '<div style="position:absolute;inset:0;display:flex;">%s</div>' % body
    return wrap_abs(rect, inner, anno)


def fig_caption(rect, text, ident="fig"):
    inner = ('<div style="position:absolute;inset:0;display:flex;align-items:center;gap:10px;'
             'font-size:10px;letter-spacing:.2em;color:#8C8C8C;">%s</div>') % text
    return wrap_abs(rect, inner, "图注", ident)


def entries_editorial(rect, anno="功能入口"):
    data = [("01", "抽卡", "gacha-equip", "四池 · 保底 · 逐件"),
            ("02", "装备", "equip", "12 部位 · 纯属性"),
            ("03", "招式", "skill", "1 槽 · 满能释放"),
            ("04", "秘术", "art", "3 槽 · 被动"),
            ("05", "灵宠", "pet", "0/1 · 前后站位")]
    cells = "".join(
        '<button type="button" data-view-btn="%s"%s style="flex:1;text-align:left;padding:10px 14px 10px 0;'
        'border-left:1px solid #DCDCDC;padding-left:16px;display:flex;flex-direction:column;gap:2px;">'
        '<span class="num" style="font-size:10px;letter-spacing:.2em;color:#A8A8A8;">%s</span>'
        '<span style="font-size:16px;font-weight:700;">%s</span>'
        '<span style="font-size:11px;color:#8C8C8C;">%s</span></button>'
        % (target, ' data-group="gacha"' if target.startswith("gacha") else "", num, label, sub)
        for num, label, target, sub in data)
    inner = ('<div style="position:absolute;inset:0;display:flex;border-top:2px solid #2A2A2A;">%s</div>') % cells
    return wrap_abs(rect, inner, anno, "entries")


def entries_row(rect):
    inner = ('<div style="position:absolute;inset:0;display:flex;align-items:center;gap:10px;">'
             '<button type="button" class="btn btn--sm" data-view-btn="gacha-equip" data-group="gacha">抽卡</button>'
             '<button type="button" class="btn btn--sm" data-view-btn="equip">装备</button>'
             '<button type="button" class="btn btn--sm" data-view-btn="skill">招式</button>'
             '<button type="button" class="btn btn--sm" data-view-btn="art">秘术</button>'
             '<button type="button" class="btn btn--sm" data-view-btn="pet">灵宠</button>'
             '<span class="grow"></span>'
             '<span class="t-xs faint">改动下一场生效 · 战斗不暂停 · 无倍速</span></div>')
    return wrap_abs(rect, inner, "功能入口", "entries")


def build_sets():
    sets = []

    sets.append(dict(
        key="o01", name="O01 · 深色反白", tag="暗底 / 白线 / 高对比",
        desc="唯一深色方案：底色压到近黑，只用白线白字分组，抽卡海报在暗底上最突出。",
        nav=nav_o01((0, 0, 220, 1080)),
        hud=[res_strip((240, 24, 1640, 64), "资源条", "res"),
             hero_block((240, 760, 1640, 120), "主角条", "hero"),
             entries_row((240, 896, 1640, 84))],
        arena=(240, 104, 1640, 640),
        page=(240, 104, 1640, 932),
        css=S01,
    ))

    sets.append(dict(
        key="o02", name="O02 · 竖排右起", tag="竖排文字 / 纸色 / 古典",
        desc="导航文字竖排右起，整体米纸底色，抽卡海报做成竖幅。",
        nav=nav_o02((0, 0, 240, 1080)),
        hud=[res_strip((280, 40, 1600, 72), "资源条", "res"),
             hero_block((280, 744, 1600, 112), "主角条", "hero"),
             entries_row((280, 872, 1600, 120))],
        arena=(280, 128, 1600, 600),
        page=(280, 128, 1600, 908),
        css=S02,
    ))

    sets.append(dict(
        key="o03", name="O03 · 杂志编辑", tag="刊头 / 数据带 / 图注 / 编号目录",
        desc="像杂志跨页：顶部刊头与四格数据带，左侧战区带图注，右栏本场，底部 01–05 编号目录；抽卡页是封面版式。",
        nav=nav_o03((0, 0, 300, 1080)),
        hud=[running_head((340, 32, 1540, 40)),
             stat_band((340, 80, 1540, 104)),
             fig_caption((340, 196, 1000, 20), "FIG.01 — 第 01 层 · 寒潭 · 普通层 · 敌方 3 单位"),
             side_panel((1364, 220, 516, 520)),
             hero_block((340, 756, 1540, 110), "主角条", "hero"),
             entries_editorial((340, 882, 1540, 140)),
             wrap_abs((340, 1034, 1540, 18), '<div style="position:absolute;inset:0;display:flex;'
                      'justify-content:space-between;font-size:10px;letter-spacing:.2em;color:#A8A8A8;">'
                      '<span>寻道挂机 / MVP 白模</span><span class="num">P.01</span></div>', "页脚", "foot")],
        arena=(340, 220, 1000, 520),
        page=(340, 220, 1540, 832),
        extra_hide=("fig", "side", "foot"),
        poster_ratio=0.5,
        css=S03,
    ))

    sets.append(dict(
        key="o04", name="O04 · 数据终端", tag="等宽字 / 表格式 / 状态点",
        desc="整屏按表格排：等宽字体、细横线、每行带序号与状态点，抽卡概率与保底也走表格。",
        nav=nav_o04((0, 0, 240, 1080)),
        hud=[res_strip((264, 32, 1632, 56), "资源条", "res"),
             hero_block((264, 680, 1632, 96), "主角条", "hero"),
             entries_row((264, 792, 1632, 96)),
             wrap_abs((264, 904, 1632, 132), '<div class="card" style="position:absolute;inset:0;padding:10px 14px;'
                      'display:grid;grid-template-columns:repeat(4,1fr);gap:0;">'
                      '<div style="border-right:1px solid #DEDEDA;padding-right:10px;"><div class="eqhead">出手</div>'
                      '<b class="num" style="font-size:18px;">12</b></div>'
                      '<div style="border-right:1px solid #DEDEDA;padding:0 10px;"><div class="eqhead">伤害</div>'
                      '<b class="num" style="font-size:18px;">4,120</b></div>'
                      '<div style="border-right:1px solid #DEDEDA;padding:0 10px;"><div class="eqhead">承伤</div>'
                      '<b class="num" style="font-size:18px;">980</b></div>'
                      '<div style="padding-left:10px;"><div class="eqhead">能量</div>'
                      '<b class="num" style="font-size:18px;">0 / 100</b></div></div>', "数据表", "table")],
        arena=(264, 104, 1632, 560),
        page=(264, 104, 1632, 932),
        extra_hide=("table",),
        css=S04,
    ))

    sets.append(dict(
        key="o05", name="O05 · 斜切分割", tag="斜切边 / 硬块 / 对角张力",
        desc="导航与海报都做斜切边，主区被斜线切开，硬块对比最强烈。",
        nav=nav_o05((0, 0, 260, 1080)),
        hud=[res_strip((280, 20, 1600, 72), "资源条", "res"),
             hero_block((280, 720, 1180, 110), "主角条", "hero"),
             entries_row((280, 846, 1180, 110)),
             side_panel((1480, 104, 400, 600)),
             wrap_abs((280, 972, 1600, 84), '<div style="position:absolute;inset:0;display:flex;align-items:center;'
                      'gap:14px;padding:0 18px;border:2px solid #2A2A2A;background:#FFFFFF;">'
                      '<span class="tag">提示</span><span class="t-sm">改动下一场生效 · 战斗不暂停 · 无倍速</span></div>',
                      "提示条", "note")],
        arena=(280, 104, 1180, 600),
        page=(300, 104, 1560, 932),
        extra_hide=("note", "side"),
        css=S05,
    ))

    sets.append(dict(
        key="o06", name="O06 · 超宽导航", tag="520 宽导航 / 标题+说明",
        desc="导航占掉四分之一屏并带副标题，主区收窄；导航本身就是一页目录。",
        nav=nav_o06((0, 0, 520, 1080)),
        hud=[res_strip((560, 40, 1320, 88), "资源条", "res"),
             hero_block((560, 720, 1320, 112), "主角条", "hero"),
             entries_row((560, 848, 1320, 140))],
        arena=(560, 144, 1320, 560),
        page=(560, 144, 1320, 892),
        css=S06,
    ))

    sets.append(dict(
        key="o07", name="O07 · 多层窗口", tag="窗口标题栏 / 叠放 / 桌面感",
        desc="所有区块都做成带标题栏的窗口，大小不一地叠在桌面上，层级靠窗口而非栏位。",
        nav=nav_o07((0, 0, 220, 1080)),
        hud=[res_strip((240, 24, 1640, 64), "资源条", "res"),
             hero_block((240, 720, 1640, 160), "主角条", "hero"),
             entries_row((240, 896, 1640, 140)),
             wrap_abs((1340, 104, 540, 290), '<div class="card" style="position:absolute;inset:0;padding:12px;'
                      'display:flex;flex-direction:column;gap:6px;"><div class="eqhead">抽卡摘要 · 窗口</div>'
                      '<div class="mini-row"><span>装备池</span><span class="tag tag--sm">已解锁</span></div>'
                      '<div class="mini-row"><span>招式池</span><span class="tag tag--sm">已解锁</span></div>'
                      '<div class="mini-row"><span>秘术池</span><span class="tag tag--sm tag--lock">第 2 层</span></div>'
                      '<div class="mini-row"><span>灵宠池</span><span class="tag tag--sm tag--lock">第 3 层</span></div></div>',
                      "窗口 · 抽卡", "win2"),
             wrap_abs((1340, 410, 540, 294), '<div class="card" style="position:absolute;inset:0;padding:12px;'
                      'display:flex;flex-direction:column;gap:6px;"><div class="eqhead">配装摘要 · 窗口</div>'
                      '<div class="mini-row"><span>装备</span><span>9 / 12 部位</span></div>'
                      '<div class="mini-row"><span>招式</span><span>斩仙剑诀 ×2.4</span></div>'
                      '<div class="mini-row"><span>秘术</span><span>3 / 3 槽</span></div>'
                      '<div class="mini-row"><span>灵宠</span><span>玄龟 · 主角前</span></div></div>',
                      "窗口 · 配装", "win3")],
        arena=(240, 104, 1080, 600),
        page=(240, 104, 1640, 932),
        extra_hide=("win2", "win3"),
        css=S07,
    ))

    sets.append(dict(
        key="o08", name="O08 · 等分棋盘", tag="强网格 / 等分格 / 零圆角",
        desc="全部切成等分格子，块与块只有接缝没有间距，像棋盘；抽卡四池也按格排。",
        nav=nav_o08((0, 0, 240, 1080)),
        hud=[res_strip((264, 24, 1616, 72), "资源条", "res"),
             hero_block((264, 736, 1616, 120), "主角条", "hero"),
             entries_row((264, 856, 1616, 180)),
             wrap_abs((1476, 96, 404, 640), '<div class="card" style="position:absolute;inset:0;padding:12px;'
                      'display:flex;flex-direction:column;gap:8px;"><div class="eqhead">本场</div>'
                      '<div class="num" style="font-size:54px;line-height:1;">01</div>'
                      '<div class="t-xs faint">当前层 · 寒潭</div><div class="divider"></div>'
                      '<div class="mini-row"><span>最高层</span><b class="num">01</b></div>'
                      '<div class="mini-row"><span>灵光</span><b class="num">1,024</b></div>'
                      '<div class="mini-row"><span>每秒</span><b class="num">+12</b></div>'
                      '<span style="flex:1;"></span><div class="t-xs faint">待应用改动 2 项</div></div>',
                      "本场信息", "info")],
        arena=(264, 96, 1212, 640),
        page=(264, 96, 1616, 940),
        extra_hide=("info",),
        css=S08,
    ))

    sets.append(dict(
        key="o09", name="O09 · 文件夹标签", tag="标签页 / 索引卡 / 纸感",
        desc="导航做成左侧文件夹标签，当前页与内容连成一张卡；抽卡页像索引卡册。",
        nav=nav_o09((0, 0, 200, 1080)),
        hud=[res_strip((220, 24, 1660, 64), "资源条", "res"),
             hero_block((220, 760, 1660, 120), "主角条", "hero"),
             entries_row((220, 896, 1660, 96))],
        arena=(220, 104, 1660, 640),
        page=(220, 104, 1660, 932),
        css=S09,
    ))

    sets.append(dict(
        key="o10", name="O10 · 文档窄列", tag="窄栏 / 大留白 / 页眉页脚",
        desc="内容收成 1020 宽的文档列，两侧留白；带页眉规则线与页脚注，最克制但最贵气。",
        nav=nav_o10((0, 0, 160, 1080)),
        hud=[wrap_abs((460, 40, 1020, 48), '<div style="position:absolute;inset:0;display:flex;align-items:center;'
                      'justify-content:space-between;border-bottom:2px solid #2A2A2A;">'
                      '<span class="t-sm" style="font-weight:700;letter-spacing:.1em;">寻道挂机 · 第 01 层</span>'
                      '<span class="t-xs faint">自动战斗 / 1x / 不暂停</span></div>', "页眉", "head"),
             res_strip((460, 100, 1020, 72), "资源条", "res"),
             hero_block((460, 684, 1020, 110), "主角条", "hero"),
             entries_row((460, 810, 1020, 110)),
             wrap_abs((460, 936, 1020, 100), '<div style="position:absolute;inset:0;border-top:1px solid #DCDCDC;'
                      'padding-top:10px;font-size:11px;color:#8C8C8C;line-height:1.7;">'
                      '注：本页只画骨架；数值、文案、图标均为占位。<br>'
                      '改动写入编辑态，下一场开局生效。</div>', "页脚注", "foot")],
        arena=(460, 188, 1020, 480),
        page=(460, 188, 1020, 848),
        extra_hide=("foot",),
        css=S10,
    ))

    return sets


GALLERY = """<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>六页导航 · 10 套风格白模</title>
<style>
:root { --bg:#EDEDED; --card:#FFFFFF; --line:#C9C9C9; --ink:#262626; --ink2:#5C5C5C; --ink3:#8C8C8C; }
* { box-sizing:border-box; margin:0; padding:0; }
body { background:var(--bg); color:var(--ink); font-family:"PingFang SC","Microsoft YaHei",sans-serif; }
.wrap { max-width:1600px; margin:0 auto; padding:32px 32px 64px; }
h1 { font-size:28px; }
.lede { margin-top:10px; font-size:15px; line-height:1.7; color:var(--ink2); max-width:72em; }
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
  <h1>左侧六页导航 · 10 套风格白模</h1>
  <p class="lede">导航固定六页：挂机 / 抽卡 / 装备 / 招式 / 秘术 / 灵宠。抽卡页内再分装备、招式、秘术、灵宠四个池子分页，按原神那种「海报 + 池内一览 + 概率保底 + 单抽十连」排；装备、招式、秘术、灵宠四页各自是配装页。十套只有风格不同。</p>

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
        with open(os.path.join(HERE, spec["key"] + ".html"), "w", encoding="utf-8") as handle:
            handle.write(build_page(spec))
        print("wrote", spec["key"] + ".html")
    with open(os.path.join(HERE, "index-nav10.html"), "w", encoding="utf-8") as handle:
        handle.write(build_gallery(sets))
    print("wrote index-nav10.html")


if __name__ == "__main__":
    main()
