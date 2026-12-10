# -*- coding: utf-8 -*-
"""《寻道挂机》MVP · UI 白模生成器。

用法：python generate.py
产出：s01..s12.html、index.html、controls.html（同目录）。
约束：只依据 mvp.md 的策划案出骨架；不引用旧项目任何界面与代码；
      无图片、无动效、无阴影过渡；全部控件用灰阶线框表达。
"""

import os

HERE = os.path.dirname(os.path.abspath(__file__))

# --------------------------------------------------------------------------
# 基础工具
# --------------------------------------------------------------------------


def a(x, y, w, h):
    return "left:%dpx;top:%dpx;width:%dpx;height:%dpx;" % (x, y, w, h)


def wrap_abs(rect, inner, anno=None, ident="", cls="el", style=""):
    x, y, w, h = rect
    attr = ""
    if ident:
        attr += ' id="%s"' % ident
    if anno:
        attr += ' data-anno="%s"' % anno
    return '<div class="%s"%s style="%s%s">%s</div>' % (cls, attr, a(x, y, w, h), style, inner)


RES = [
    ("当前层", "01"),
    ("最高层", "01"),
    ("灵光", "1,024"),
    ("产出", "+12/秒"),
    ("下一场", "第 02 层"),
]

SLOTS = [
    ("01", "头冠", "攻 +12", "稀有", False),
    ("02", "衣袍", "生 +80", "精良", False),
    ("03", "护腕", "防 +6", "普通", False),
    ("04", "空位", "", "", True),
    ("05", "空位", "", "", True),
    ("06", "空位", "", "", True),
    ("07", "腰带", "暴 +3%", "稀有", False),
    ("08", "战靴", "速 +4", "精良", False),
    ("09", "副手", "充能 +5", "普通", False),
    ("10", "玉佩", "吸血 +2%", "稀有", False),
    ("11", "符箓", "减伤 +3%", "精良", False),
    ("12", "灵珠", "回血 +8", "普通", False),
]

ABILITIES = [
    ("招式", "斩仙剑诀", "单体爆发 · 无冷却", "×2.4", 2),
    ("秘法 1", "玄光护体", "开场触发 · 生存", "护盾 120", 1),
    ("秘法 2", "残血狂意", "血量阈值 · 增伤", "+18%", 1),
    ("秘法 3", "荆棘反噬", "受击触发 · 反制", "反伤 35%", 1),
]

STATS = [
    ("攻击", "2,400"), ("生命", "12,000"), ("防御", "860"), ("暴击", "5%"), ("暴伤", "150%"),
    ("速度", "320"), ("充能", "+20"), ("减伤", "0%"), ("吸血", "0%"), ("回血", "0"),
]

FILTER_STATS = ["攻击", "生命", "防御", "暴击率", "暴击伤害", "速度", "充能", "减伤", "吸血", "回血"]

SCREENS = [
    ("hud", "主 HUD", "常驻框架：层数 / 灵光 / 5v5 战场 / 能量与招式 / 功能入口"),
    ("detail", "查怪浮窗", "点敌方单位弹出：名称、描述、技能、实时 buff 与 debuff"),
    ("report", "失败战报", "主角阵亡即弹：伤害占比、总承伤、死因、2.5 秒倒计时"),
    ("loadout", "配装", "12 部位 / 1 招式 / 3 秘法 / 0 或 1 灵宠与前后站位"),
    ("gacha", "抽卡", "四池解锁 / 单抽与十连 / 软保底 / 逐件展示队列"),
    ("decision", "装备二选一", "自动装配关闭时的暂停弹窗：替换或放弃"),
    ("mail", "离线邮件", "邮件列表逐条领取，不做一键领取"),
]


def tags(*items):
    return "".join('<span class="tag">%s</span>' % t for t in items)


def line_tags(*items):
    return "".join('<span class="tag tag--line">%s</span>' % t for t in items)


def pips(on=2, total=5):
    cells = "".join('<i class="on"></i>' if i < on else "<i></i>" for i in range(total))
    return '<span class="pips">%s</span>' % cells


# --------------------------------------------------------------------------
# 顶栏资源
# --------------------------------------------------------------------------


def res_cells(vertical=False):
    out = []
    for key, value in RES:
        cls = "res res--v" if vertical else "res"
        out.append('<div class="%s"><i>%s</i><b class="num">%s</b></div>' % (cls, key, value))
    return "".join(out)


def res_strip(rect, anno=None, ident=""):
    inner = '<div class="card" style="position:absolute;inset:0;display:flex;align-items:center;gap:10px;padding:0 14px;">'
    inner += '<span class="t-md" style="font-weight:700;padding-right:14px;">寻道挂机</span>'
    inner += res_cells()
    inner += '<span class="grow"></span><span class="tag tag--live">战斗中 · 1× 自动</span>'
    inner += "</div>"
    return wrap_abs(rect, inner, anno or "资源条", ident)


def res_panel(rect, anno=None, ident=""):
    inner = '<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;">'
    inner += '<div style="padding:12px 14px;border-bottom:1px solid var(--wf-line);"><span class="hdr">挂机进度</span></div>'
    inner += res_cells(vertical=True)
    inner += "</div>"
    return wrap_abs(rect, inner, anno or "资源竖栏", ident)


# --------------------------------------------------------------------------
# 战场
# --------------------------------------------------------------------------


def unit_html(name, idx, hp=None, hero=False, empty=False, uw=80, ah=80):
    cls = "unit"
    if hero:
        cls += " unit--hero"
    if empty:
        cls += " unit--empty"
    art = '<div class="unit-art" style="height:%dpx;">%s</div>' % (ah, "空位" if empty else "Spine")
    body = art + '<div class="unit-name">%s</div>' % ("空位" if empty else name)
    if hp is not None:
        body += '<div class="bar bar--thin bar--hp"><i style="width:%d%%;"></i></div>' % hp
    if hero:
        body += '<div class="bar bar--thin bar--energy"><i style="width:0%;"></i></div>'
    return ('<div class="unit-wrap"><div class="%s" style="width:%dpx;">%s</div>'
            '<span class="t-xs faint">%s</span></div>') % (cls, uw, body, idx)


def arena_card(w, h, chrome=True):
    uw = int(max(44, min(92, (w - 230) / 11)))
    ah = int(max(48, min(92, (h - 120) * 0.42)))
    gap = 10 if uw >= 70 else 6

    parts = []
    parts.append('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;">')

    if chrome:
        parts.append(
            '<div style="display:flex;align-items:center;gap:8px;height:44px;padding:0 14px;'
            'border-bottom:1px solid var(--wf-line);flex:none;overflow:hidden;">'
            '<span class="t-md" style="font-weight:700;white-space:nowrap;">第 01 层 · 寒潭</span>'
            '<span class="tag">普通层</span>'
            '<span class="tag tag--line">敌方 3 单位</span>'
            '<span class="grow"></span>'
            '<span class="t-xs faint num" style="white-space:nowrap;">本场 00:12</span>'
            "</div>"
        )

    ally = [
        unit_html("空位", "A4", empty=True, uw=uw, ah=ah),
        unit_html("空位", "A3", empty=True, uw=uw, ah=ah),
        unit_html("空位", "A2", empty=True, uw=uw, ah=ah),
        unit_html("灵宠", "A1", hp=100, uw=uw, ah=ah),
        unit_html("主角", "A0", hp=100, hero=True, uw=uw, ah=ah),
    ]
    foe = [
        unit_html("妖狼", "E0", hp=78, uw=uw, ah=ah),
        unit_html("山魈", "E1", hp=64, uw=uw, ah=ah),
        unit_html("鬼卒", "E2", hp=91, uw=uw, ah=ah),
        unit_html("空位", "E3", empty=True, uw=uw, ah=ah),
        unit_html("空位", "E4", empty=True, uw=uw, ah=ah),
    ]

    body = ['<div style="position:relative;flex:1;min-height:0;display:flex;align-items:center;'
            'justify-content:center;gap:%dpx;padding:0 12px;overflow:hidden;">' % gap]
    if w >= 900:
        body.append('<span class="t-xs faint" style="position:absolute;left:14px;top:10px;">我方 · 后 → 前</span>')
        body.append('<span class="t-xs faint" style="position:absolute;right:14px;top:10px;">前 → 后 · 敌方</span>')
    body.append('<div style="display:flex;align-items:flex-end;gap:%dpx;">%s</div>' % (gap, "".join(reversed(ally))))
    body.append('<div class="divider--v" style="height:%dpx;margin:0 6px;"></div>' % (ah + 46))
    body.append('<div style="display:flex;align-items:flex-end;gap:%dpx;">%s</div>' % (gap, "".join(foe)))
    body.append("</div>")

    if chrome:
        foot = ('<div style="display:flex;align-items:center;justify-content:space-between;height:36px;'
                'padding:0 14px;border-top:1px solid var(--wf-line);font-size:11px;color:var(--wf-ink-3);'
                'flex:none;overflow:hidden;white-space:nowrap;">')
        if w >= 900:
            foot += "<span>点击敌方单位查看详情 · 前排阵亡后整列前补 · 召唤按前 / 中 / 后插队</span>"
        else:
            foot += "<span>点击敌方单位查看详情</span>"
        foot += '<span class="num">友方存活 2 · 敌方存活 3</span></div>'
        parts.append(foot)

    parts.append("".join(body))
    parts.append("</div>")
    return "".join(parts)


def arena_block(rect, chrome=True, anno="战场区", ident="arena"):
    x, y, w, h = rect
    inner = arena_card(w, h, chrome)
    if ident:
        return '<div id="%s" class="el" data-anno="%s" style="%s">%s</div>' % (ident, anno, a(x, y, w, h), inner)
    return '<div class="el" data-anno="%s" style="%s">%s</div>' % (anno, a(x, y, w, h), inner)


# --------------------------------------------------------------------------
# 主角条
# --------------------------------------------------------------------------


def hero_card(w, h):
    ah = int(max(40, min(96, h - 28)))
    out = ['<div class="card" style="position:absolute;inset:0;display:flex;align-items:center;gap:14px;padding:12px 16px;overflow:hidden;">']
    out.append('<div class="ph" style="width:%dpx;height:%dpx;flex:none;">立绘</div>' % (ah, ah))
    out.append('<div style="width:%dpx;flex:none;overflow:hidden;">' % int(min(230, w * 0.24)))
    out.append('<div class="row row--nowrap"><span class="t-md" style="font-weight:700;">无名剑修</span>'
               '<span class="tag tag--sm">Lv.1</span></div>')
    sub = "快照 V1 · 待应用 2 项" if w < 900 else "快照 V1 · 待应用改动 2 项 · 下一场生效"
    out.append('<div class="t-xs faint" style="white-space:nowrap;overflow:hidden;text-overflow:ellipsis;">%s</div>' % sub)
    out.append("</div>")

    out.append('<div style="flex:1;min-width:110px;display:flex;flex-direction:column;gap:3px;">')
    out.append('<div class="bar bar--hp" style="height:9px;"><i style="width:100%;"></i></div>')
    out.append('<div class="bar__cap"><span class="num">12,000 / 12,000 · 生命</span><span>护盾 0</span></div>')
    out.append('<div class="bar bar--energy" style="height:9px;"><i style="width:0%;"></i></div>')
    out.append('<div class="bar__cap"><span class="num">能量 0 / 100</span><span>命中或受击累积 · 满即放</span></div>')
    out.append("</div>")

    if w >= 620:
        sh = int(max(48, min(72, h - 40)))
        out.append('<div class="slot" style="width:176px;height:%dpx;flex:none;padding:7px;display:flex;flex-direction:column;justify-content:center;gap:3px;">' % sh)
        out.append('<span class="t-xs faint">招式 1 槽</span>')
        out.append('<div class="row row--nowrap"><span class="t-sm" style="font-weight:700;">斩仙剑诀</span>%s</div>' % pips(2))
        out.append("</div>")

    if w >= 1100:
        out.append('<div class="divider--v" style="height:60px;flex:none;"></div>')
        out.append('<div style="width:300px;flex:none;display:flex;flex-direction:column;gap:5px;overflow:hidden;">')
        out.append('<div class="row">%s%s%s%s</div>' % (line_tags("护盾 0"), line_tags("DoT 0"), line_tags("眩晕 0"), line_tags("秘法 3 / 3")))
        out.append('<div class="row"><span class="tag tag--ink">本场伤害 4,120</span>%s</div>' % line_tags("承伤 980"))
        out.append("</div>")

    out.append("</div>")
    return "".join(out)


def hero_block(rect, anno="主角条", ident=""):
    x, y, w, h = rect
    return wrap_abs(rect, hero_card(w, h), anno, ident)


# --------------------------------------------------------------------------
# 入口与状态
# --------------------------------------------------------------------------


def entry_buttons(vertical=False, compact=False):
    items = [("配装", "loadout"), ("抽卡", "gacha"), ("离线邮件", "mail"), ("模拟离线 +100 抽", "gacha")]
    size = "btn--sm" if compact else ""
    if vertical:
        out = []
        for label, target in items:
            extra = " btn--ghost" if "模拟" in label else ""
            out.append('<button type="button" class="btn %s%s btn--block" data-view-btn="%s" style="justify-content:flex-start;">%s</button>' % (size, extra, target, label))
        return "".join(out)
    out = []
    for label, target in items:
        extra = " btn--ghost" if "模拟" in label else ""
        out.append('<button type="button" class="btn %s%s" data-view-btn="%s">%s</button>' % (size, extra, target, label))
    return "".join(out)


def entries_row(rect, anno="功能入口", ident="entries"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;align-items:center;gap:12px;padding:0 16px;overflow:hidden;">'
             + entry_buttons()
             + '<span class="grow"></span>'
             + '<span class="t-xs faint">改动下一场生效 · 战斗不暂停 · 无倍速</span>'
             + "</div>")
    return wrap_abs(rect, inner, anno, ident)


def entries_col(rect, anno="功能入口（竖排）", ident="entries"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;gap:8px;padding:12px;">'
             '<span class="hdr">功能入口</span>'
             + '<div style="display:flex;flex-direction:column;gap:8px;">' + entry_buttons(vertical=True) + "</div>"
             + '<span class="grow"></span><span class="t-xs faint">改动下一场生效</span>'
             + "</div>")
    return wrap_abs(rect, inner, anno, ident)


def status_block(rect, anno="状态与统计", ident="status"):
    x, y, w, h = rect
    if w < 700:
        chips = line_tags("护盾 0", "DoT 0", "眩晕 0")
        stats = '<span class="tag tag--ink">伤害 4,120</span>' + line_tags("承伤 980")
    else:
        chips = line_tags("护盾 0", "DoT 0", "眩晕 0", "秘法 3 / 3")
        stats = ('<span class="tag tag--ink">本场伤害 4,120</span>'
                 + line_tags("承伤 980", "已过 0 / 10 层"))
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;align-items:center;gap:12px;'
             'padding:0 14px;overflow:hidden;">'
             '<span class="hdr" style="flex:none;">状态</span>'
             '<div class="row" style="flex:1;overflow:hidden;">' + chips + "</div>"
             '<div class="row" style="flex:none;">' + stats + "</div>"
             "</div>")
    return wrap_abs(rect, inner, anno, ident)


def status_col(rect, anno="状态竖栏", ident="status"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;gap:10px;padding:12px;">'
             '<span class="hdr">本场</span>'
             '<div class="card card--flat" style="padding:10px;"><div class="mini-k">灵光 / 秒</div>'
             '<div class="mini-v num">+12</div></div>'
             '<div class="card card--flat" style="padding:10px;"><div class="mini-k">最高层</div>'
             '<div class="mini-v num">01</div></div>'
             '<div class="card card--flat" style="padding:10px;"><div class="mini-k">本场伤害</div>'
             '<div class="mini-v num">4,120</div></div>'
             '<span class="hdr">状态</span>'
             + line_tags("护盾 0", "DoT 0", "眩晕 0", "秘法 3 / 3")
             + '<span class="grow"></span>'
             '<div class="card" style="padding:10px;"><span class="hdr">待应用改动</span>'
             '<div class="t-sm" style="margin-top:4px;">2 项 · 下一场生效</div></div>'
             + "</div>")
    return wrap_abs(rect, inner, anno, ident)


def note_bar(rect, text, anno="约束提示"):
    inner = ('<div class="card card--flat" style="position:absolute;inset:0;display:flex;align-items:center;gap:12px;'
             'padding:0 16px;overflow:hidden;">'
             '<span class="tag tag--line" style="flex:none;">约束</span>'
             '<span class="t-sm muted" style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap;">%s</span>'
             "</div>") % text
    return wrap_abs(rect, inner, anno)


def nav_top(rect, anno="顶部主导航"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;align-items:center;gap:10px;padding:0 12px;">'
             '<span class="t-md" style="font-weight:700;padding-right:12px;">寻道挂机</span>'
             '<div class="tabs" style="border-bottom:0;">'
             '<button type="button" class="tab is-on" data-view-btn="hud">挂机</button>'
             '<button type="button" class="tab" data-view-btn="loadout">配装</button>'
             '<button type="button" class="tab" data-view-btn="gacha">抽卡</button>'
             '<button type="button" class="tab" data-view-btn="mail">离线邮件</button>'
             "</div>"
             '<span class="grow"></span><span class="tag tag--live">第 01 层 · 进行中</span>'
             "</div>")
    return wrap_abs(rect, inner, anno)


def nav_bottom(rect, anno="底部主导航"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;align-items:center;gap:8px;padding:0 12px;">'
             '<button type="button" class="tab is-on" data-view-btn="hud" style="height:44px;padding:0 26px;border:1px solid var(--wf-line);">挂 机</button>'
             '<button type="button" class="tab" data-view-btn="loadout" style="height:44px;padding:0 26px;border:1px solid var(--wf-line);">配 装</button>'
             '<button type="button" class="tab" data-view-btn="gacha" style="height:44px;padding:0 26px;border:1px solid var(--wf-line);">抽 卡</button>'
             '<button type="button" class="tab" data-view-btn="mail" style="height:44px;padding:0 26px;border:1px solid var(--wf-line);">离线邮件</button>'
             '<span class="grow"></span><span class="t-xs faint">战斗不暂停 · 改动下一场生效</span>'
             '<span class="tag tag--live">第 01 层</span>'
             "</div>")
    return wrap_abs(rect, inner, anno)


def nav_left(rect, anno="左侧导航栏"):
    items = [("挂 机", "hud", True), ("配 装", "loadout", False), ("抽 卡", "gacha", False), ("离线邮件", "mail", False)]
    rows = []
    for label, target, on in items:
        cls = "btn btn--block" + (" is-on" if on else "")
        rows.append('<button type="button" class="%s" data-view-btn="%s" style="justify-content:flex-start;height:46px;">%s</button>' % (cls, target, label))
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;gap:10px;padding:14px;">'
             '<span class="t-md" style="font-weight:700;">寻道挂机</span>'
             '<div class="divider"></div>'
             + "".join(rows)
             + '<span class="grow"></span>'
             + '<div class="card card--flat" style="padding:10px;">'
             '<div class="mini-k">灵光</div><div class="mini-v num">1,024</div>'
             '<div class="t-xs faint num">+12 / 秒 · 第 01 层</div></div>'
             + "</div>")
    return wrap_abs(rect, inner, anno)


def pills_col(rect, anno="悬浮胶囊入口"):
    items = [("配装", "loadout", False), ("抽卡", "gacha", False), ("邮件", "mail", False), ("+100 抽", "gacha", True)]
    rows = []
    for label, target, ghost in items:
        cls = "pill" + (" is-on" if label == "配装" else "")
        rows.append('<button type="button" class="%s" data-view-btn="%s">%s</button>' % (cls, target, label))
    return wrap_abs(rect, '<div class="pillset">%s</div>' % "".join(rows), anno)


# --------------------------------------------------------------------------
# 仪表盘摘要卡
# --------------------------------------------------------------------------


def summary_loadout(rect, anno="配装摘要", ident="sum-loadout"):
    cells = []
    for slot_id, label, stat, rarity, empty in SLOTS[:6]:
        box_cls = "slot slot--empty" if empty else "slot"
        cells.append('<div class="%s" style="height:44px;padding:4px 5px;"><span class="t-xs" style="font-size:10px;">%s</span></div>' % (box_cls, label))
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;gap:8px;padding:12px;">'
             '<div class="row" style="justify-content:space-between;"><span class="t-md" style="font-weight:700;">配装</span>'
             '<span class="t-xs faint">12 部位 · 招式 1 · 秘法 3</span></div>'
             '<div class="g6">' + "".join(cells) + "</div>"
             '<div class="row"><span class="tag">斩仙剑诀 ×2.4</span>%s%s</div>'
             '<span class="grow"></span>'
             '<button type="button" class="btn btn--sm" data-view-btn="loadout" style="align-self:flex-start;">打开配装</button>'
             "</div>") % (line_tags("玄光护体"), line_tags("荆棘反噬"))
    return wrap_abs(rect, inner, anno, ident)


def summary_gacha(rect, anno="抽卡摘要", ident="sum-gacha"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;gap:6px;padding:12px;">'
             '<div class="row" style="justify-content:space-between;"><span class="t-md" style="font-weight:700;">抽卡</span>'
             '<span class="t-xs faint">单抽 100 灵光</span></div>'
             '<div class="mini-row"><span>装备池</span><span class="tag tag--sm">已解锁</span></div>'
             '<div class="mini-row"><span>招式池</span><span class="tag tag--sm">已解锁</span></div>'
             '<div class="mini-row"><span>秘法池</span><span class="tag tag--sm tag--lock">第 2 层</span></div>'
             '<div class="mini-row"><span>灵宠池</span><span class="tag tag--sm tag--lock">第 3 层</span></div>'
             '<span class="grow"></span>'
             '<div class="row" style="justify-content:space-between;">'
             '<span class="t-xs faint num">软保底 12 / 50</span>'
             '<button type="button" class="btn btn--sm" data-view-btn="gacha">打开抽卡</button></div>'
             "</div>")
    return wrap_abs(rect, inner, anno, ident)


def summary_mail(rect, anno="邮件摘要", ident="sum-mail"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;gap:6px;padding:12px;">'
             '<div class="row" style="justify-content:space-between;"><span class="t-md" style="font-weight:700;">离线邮件</span>'
             '<span class="tag">未领取 1</span></div>'
             '<div class="card card--flat" style="padding:8px 10px;">'
             '<div class="t-xs faint num">离线 2 小时 · 灵光 +10,000</div>'
             '<div class="t-xs faint">预留提示位（GameplayTips）</div></div>'
             '<span class="grow"></span>'
             '<div class="row" style="justify-content:space-between;">'
             '<span class="t-xs faint">逐条领取</span>'
             '<button type="button" class="btn btn--sm" data-view-btn="mail">打开邮件</button></div>'
             "</div>")
    return wrap_abs(rect, inner, anno, ident)


def quick_overview(rect, anno="总览栏", ident="quick-overview"):
    inner = ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;gap:10px;padding:12px;">'
             '<div class="row" style="justify-content:space-between;"><span class="t-md" style="font-weight:700;">总览</span>'
             '<span class="tag tag--live">战斗中</span></div>'
             '<div class="card card--flat" style="padding:10px;"><div class="mini-k">灵光 / 秒</div>'
             '<div class="mini-v num">+12</div></div>'
             '<div class="card card--flat" style="padding:10px;"><div class="mini-k">最高层</div>'
             '<div class="mini-v num">01</div></div>'
             '<span class="hdr">快捷入口</span>'
             + entry_buttons(vertical=True, compact=True)
             + '<span class="grow"></span>'
             '<div class="card card--flat" style="padding:10px;"><div class="mini-k">待应用改动</div>'
             '<div class="t-sm">2 项 · 下一场生效</div></div>'
             + "</div>")
    return wrap_abs(rect, inner, anno, ident)


def workbench(rect, anno="功能台", ident="workbench"):
    x, y, w, h = rect
    cardw = (w - 32 - 16) // 3
    parts = ['<div id="%s" class="el" data-anno="%s" style="%s"><div class="card" style="position:absolute;inset:0;padding:10px;">' % (ident, anno, a(x, y, w, h))]
    parts.append('<div style="display:flex;gap:16px;height:100%;">')
    for index, (title, target) in enumerate([("配装", "loadout"), ("抽卡", "gacha"), ("离线邮件", "mail")]):
        parts.append('<div style="width:%dpx;display:flex;flex-direction:column;gap:6px;">' % cardw)
        parts.append('<div class="row" style="justify-content:space-between;"><span class="t-sm" style="font-weight:700;">%s</span>'
                     '<button type="button" class="btn btn--xs" data-view-btn="%s">展开</button></div>' % (title, target))
        if index == 0:
            parts.append('<div class="g3">%s</div>' % "".join(
                '<div class="slot" style="height:38px;padding:4px;"><span class="t-xs" style="font-size:10px;">%s</span></div>' % (s[1],)
                for s in SLOTS[:6]))
            parts.append('<span class="t-xs faint">12 部位中 9 件已装备</span>')
        elif index == 1:
            parts.append('<div class="g2"><div class="slot" style="height:38px;padding:4px;"><span class="t-xs">装备池</span></div>'
                         '<div class="slot" style="height:38px;padding:4px;"><span class="t-xs">招式池</span></div>'
                         '<div class="slot slot--empty" style="height:38px;padding:4px;"><span class="t-xs">秘法池</span></div>'
                         '<div class="slot slot--empty" style="height:38px;padding:4px;"><span class="t-xs">灵宠池</span></div></div>')
            parts.append('<span class="t-xs faint num">软保底 12 / 50 · 单抽 100</span>')
        else:
            parts.append('<div class="slot" style="height:56px;padding:6px;display:flex;flex-direction:column;gap:2px;">'
                         '<span class="t-xs">离线挂机汇总</span><span class="t-xs faint num">灵光 +10,000</span></div>')
            parts.append('<span class="t-xs faint">1 封未领取 · 逐条领取</span>')
        parts.append("</div>")
    parts.append("</div></div></div>")
    return "".join(parts)


# --------------------------------------------------------------------------
# 面板：配装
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


def ability_cells(cell_h, cols=4):
    out = []
    for kind, name, desc, value, stars in ABILITIES:
        out.append('<div class="slot skill-cell" style="height:%dpx;">'
                   '<span class="t-xs faint">%s</span>'
                   '<span class="t-sm" style="font-weight:700;">%s</span>'
                   '<span class="t-xs faint">%s</span>'
                   '<span class="t-xs num" style="margin-top:auto;">%s</span>'
                   "</div>" % (cell_h, kind, name, desc, value))
    return '<div class="g%d">%s</div>' % (cols, "".join(out))


def pet_card(w=None):
    style = "" if w is None else "width:%dpx;" % w
    return ('<div class="card card--flat" style="%s padding:12px;display:flex;align-items:center;gap:12px;overflow:hidden;">'
            '<div class="ph" style="width:56px;height:56px;flex:none;">Spine</div>'
            '<div style="flex:1;min-width:96px;overflow:hidden;">'
            '<div class="t-sm" style="font-weight:700;white-space:nowrap;">玄龟 · 承伤型</div>'
            '<div class="t-xs faint num" style="white-space:nowrap;overflow:hidden;text-overflow:ellipsis;">生 2,400 · 防 120</div></div>'
            '<div class="tabs-pill" style="flex:none;"><button type="button" class="tab is-on" style="height:28px;font-size:11px;">主角前</button>'
            '<button type="button" class="tab" style="height:28px;font-size:11px;">主角后</button></div>'
            '<button type="button" class="btn btn--sm" style="flex:none;">下阵</button>'
            "</div>") % style


def stat_grid(cols):
    out = []
    for key, value in STATS:
        out.append('<div class="stat-cell card card--flat"><span class="t-xs faint">%s</span><b class="num t-sm">%s</b></div>' % (key, value))
    return '<div class="g%d">%s</div>' % (cols, "".join(out))


def panel_loadout(w, h):
    if w >= 1180:
        body = ('<div class="p-col" style="width:%dpx;"><span class="hdr">12 部位装备</span>%s</div>'
                '<div class="p-col" style="flex:1;"><span class="hdr">招式 1 · 秘法 3</span>%s'
                '<span class="hdr">灵宠 0 / 1 槽</span>%s</div>'
                '<div class="p-col" style="width:400px;"><span class="hdr">属性汇总</span>%s'
                '<div class="card card--flat" style="padding:10px;"><span class="t-xs muted">装备只做纯属性，无特殊词条；抽到即写入编辑态，下一场生效。</span></div></div>'
                ) % (int(w * 0.36), eq_cells(3, 96), ability_cells(126, 2), pet_card(), stat_grid(2))
    elif w >= 720:
        body = ('<div class="p-col" style="width:%dpx;"><span class="hdr">12 部位装备</span>%s</div>'
                '<div class="p-col p-scroll" style="flex:1;"><span class="hdr">招式 1 · 秘法 3</span>%s'
                '<span class="hdr">灵宠 0 / 1 槽</span>%s<span class="hdr">属性汇总</span>%s</div>'
                ) % (int(w * 0.42), eq_cells(3, 92), ability_cells(104, 2), pet_card(), stat_grid(5))
    else:
        body = ('<div class="p-col p-scroll" style="flex:1;"><span class="hdr">12 部位装备</span>%s'
                '<span class="hdr">招式 1 · 秘法 3</span>%s'
                '<span class="hdr">灵宠 0 / 1 槽</span>%s'
                '<span class="hdr">属性汇总</span>%s</div>'
                ) % (eq_cells(4, 66), ability_cells(96, 2), pet_card(), stat_grid(5))
    return body


# --------------------------------------------------------------------------
# 面板：抽卡
# --------------------------------------------------------------------------


def pool_buttons(compact=False):
    rows = [
        ("装备池", "已解锁 · 层 0", True, True),
        ("招式池", "已解锁 · 层 1", False, True),
        ("秘法池", "第 2 层解锁", False, False),
        ("灵宠池", "第 3 层解锁", False, False),
    ]
    out = []
    for name, note, on, unlocked in rows:
        cls = "btn pool-btn"
        if on:
            cls += " is-on"
        if not unlocked:
            cls += " btn--off"
        out.append('<button type="button" class="%s"><span class="t-sm"%s>%s</span>'
                   '<span class="tag tag--sm%s">%s</span></button>'
                   % (cls, " style=\"font-weight:700;\"" if on else "", name,
                      "" if unlocked else " tag--lock", note))
    return "".join(out)


def filter_block():
    checks = "".join(
        '<label class="chk"><input type="checkbox"%s>%s</label>' % (" checked" if i < 4 else "", s)
        for i, s in enumerate(FILTER_STATS))
    return ('<div class="card" style="padding:10px 12px;">'
            '<div class="row" style="justify-content:space-between;"><span class="t-sm">自动装配</span>'
            '<span class="t-xs faint">稀有度与勾选属性全 ≥，且至少一项 &gt;</span></div>'
            '<div class="row" style="margin-top:8px;gap:4px 14px;">%s</div>'
            '<div class="t-xs faint" style="margin-top:6px;">自动装配开启时按严格支配判定；关闭时同部位弹二选一。</div>'
            "</div>") % checks


def result_block(compact=False):
    q = "".join('<div class="q-slot%s">%d</div>' % (" done" if i < 2 else (" now" if i == 2 else ""), i + 1) for i in range(10))
    out = ['<div class="row" style="justify-content:space-between;"><span class="hdr">逐件展示 3 / 10</span>'
           '<span class="t-xs faint">单抽即长度 1 的同一队列</span></div>']
    out.append('<div class="q-grid">%s</div>' % q)
    out.append('<div class="card" style="padding:12px;display:flex;gap:12px;align-items:center;">'
               '<div class="ph" style="width:%dpx;height:%dpx;flex:none;">图标位</div>'
               '<div style="flex:1;min-width:0;">'
               '<div class="row row--nowrap"><span class="t-md" style="font-weight:700;">青锋护腕</span>'
               '<span class="tag tag--sm">稀有</span><span class="tag tag--line tag--sm">Slot_03</span></div>'
               '<div class="t-xs faint num">防御 +12 · 暴击 +2%%</div>'
               '<div class="bar" style="margin-top:6px;"><i style="width:54%%;"></i></div>'
               '<div class="t-sm" style="margin-top:6px;">已自动替换（旧件分解 +30 灵光）</div>'
               "</div></div>" % (104 if compact else 132, 132 if compact else 132))
    return "".join(out)


def panel_gacha(w, h):
    left_w = int(w * 0.36) if w >= 1000 else w - 28
    left = ('<div class="p-col" style="width:%dpx;"><span class="hdr">四池</span>%s'
            '<div class="card card--flat" style="padding:10px 12px;display:flex;gap:16px;">'
            '<div><span class="t-xs faint">单价</span><br><b class="num t-sm">100</b></div>'
            '<div><span class="t-xs faint">软保底</span><br><b class="num t-sm">12 / 50</b></div>'
            '<div><span class="t-xs faint">掉落等级</span><br><b class="num t-sm">Lv.2</b></div>'
            '<div><span class="t-xs faint">余额</span><br><b class="num t-sm">1,024</b></div></div>'
            '<div class="row" style="gap:8px;flex-wrap:nowrap;">'
            '<button type="button" class="btn" style="flex:1;height:52px;flex-direction:column;gap:0;">单抽 ×1<span class="t-xs">100 灵光</span></button>'
            '<button type="button" class="btn btn--pri" style="flex:1;height:52px;flex-direction:column;gap:0;">十连 ×10<span class="t-xs">1,000 灵光</span></button>'
            "</div>%s</div>") % (left_w, pool_buttons(), filter_block())

    if w >= 1000:
        return left + '<div class="p-col p-scroll" style="flex:1;">%s</div>' % result_block()
    return '<div class="p-col p-scroll" style="flex:1;">%s%s</div>' % (left, result_block())


def panel_mail(w, h):
    rows = ('<div class="mail-row"><div class="ph" style="width:48px;height:48px;flex:none;">信封</div>'
            '<div style="flex:1;min-width:0;">'
            '<div class="row" style="justify-content:space-between;"><span class="t-sm" style="font-weight:700;">离线挂机汇总</span>'
            '<span class="tag">未领取</span></div>'
            '<div class="t-xs faint num">离线 2 小时 00 分 · 灵光 +10,000</div>'
            '<div class="t-xs faint">预留提示位：后续玩法扩展文本（GameplayTips）</div></div>'
            '<button type="button" class="btn btn--sm btn--pri">领取</button></div>'
            '<div class="mail-row is-claimed"><div class="ph" style="width:48px;height:48px;flex:none;">信封</div>'
            '<div style="flex:1;min-width:0;">'
            '<div class="row" style="justify-content:space-between;"><span class="t-sm" style="font-weight:700;">离线挂机汇总</span>'
            '<span class="tag tag--line">已领取</span></div>'
            '<div class="t-xs faint num">离线 0 小时 30 分 · 灵光 +2,500</div>'
            '<div class="t-xs faint">领取时间 10:22</div></div>'
            '<button type="button" class="btn btn--sm btn--off" disabled>已领取</button></div>'
            '<div class="mail-row is-empty"><span class="t-sm">空态占位 · 无更多邮件</span></div>')

    left = ('<div class="p-col" style="width:%dpx;">'
            '<span class="hdr">汇总</span>'
            '<div class="card card--flat" style="padding:14px;">'
            '<div class="row" style="justify-content:space-between;"><span class="t-sm muted">未领取</span><b class="num t-lg">1</b></div>'
            '<div class="divider" style="margin:8px 0;"></div>'
            '<div class="row" style="justify-content:space-between;"><span class="t-sm muted">待领灵光</span><b class="num t-lg">10,000</b></div>'
            '<div class="divider" style="margin:8px 0;"></div>'
            '<div class="row" style="justify-content:space-between;"><span class="t-sm muted">已领取</span><b class="num t-lg">1</b></div></div>'
            '<div class="card" style="padding:12px;"><span class="hdr">规则</span>'
            '<div class="t-xs muted" style="margin-top:6px;line-height:1.7;">'
            '初始化默认生成 1 封「模拟 100 抽」邮件（灵光 = 100 × 单抽价）。<br>'
            '字段：离线时长 / 灵光 / 预留 tips / 是否已领取。<br>领取即入账，列表实时刷新，不推图。</div></div>'
            "</div>") % (int(w * 0.34) if w >= 900 else w - 28)

    if w >= 900:
        return left + '<div class="p-col p-scroll" style="flex:1;">%s%s</div>' % ('<span class="hdr">邮件列表</span>', rows)
    return '<div class="p-col p-scroll" style="flex:1;">%s%s%s</div>' % (left, '<span class="hdr">邮件列表</span>', rows)


# --------------------------------------------------------------------------
# 面板外壳与弹窗
# --------------------------------------------------------------------------


def panel_shell(title, note, body, footer_left, footer_right):
    return ('<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;">'
            '<div class="p-hd"><span class="t-lg">%s</span><span class="tag tag--live">战斗进行中</span>'
            '<span class="t-sm muted" style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap;">%s</span>'
            '<span class="grow"></span>'
            '<button type="button" class="btn btn--sm btn--icon" data-view-btn="hud">✕</button></div>'
            '<div class="p-bd">%s</div>'
            '<div class="p-ft"><span class="t-xs faint" style="flex:1;">%s</span>%s</div>'
            "</div>") % (title, note, body, footer_left, footer_right)


def panel_el(key, inner, anno):
    return '<div id="panel-%s" class="el panel-el" data-anno="%s">%s</div>' % (key, anno, inner)


def make_panels(rects):
    out = []
    x, y, w, h = rects["loadout"]
    out.append(panel_el("loadout", panel_shell(
        "配装", "改动只写入编辑态，下一场开局生效；本场按快照 V1 跑完",
        panel_loadout(w, h),
        "12 部位 · 招式 1 · 秘法 3 · 灵宠 0/1",
        '<button type="button" class="btn btn--sm">重置编辑态</button>'
        '<button type="button" class="btn btn--sm btn--pri" data-view-btn="hud">收起</button>'), "配装面板"))
    x, y, w, h = rects["gacha"]
    out.append(panel_el("gacha", panel_shell(
        "抽卡", "四池按最高层逐个解锁 · 单抽与十连同价 · 结果逐件翻开",
        panel_gacha(w, h),
        "逐件展示中 · 自动装配开启时不阻塞队列",
        '<button type="button" class="btn btn--sm btn--ghost" data-view-btn="decision">看二选一</button>'
        '<button type="button" class="btn btn--sm btn--pri" data-view-btn="hud">收起</button>'), "抽卡面板"))
    x, y, w, h = rects["mail"]
    out.append(panel_el("mail", panel_shell(
        "离线邮件", "离线只结算灵光，不推图；逐条领取，不做一键领取",
        panel_mail(w, h),
        "初始化默认生成 1 封「模拟 100 抽」邮件",
        '<button type="button" class="btn btn--sm btn--pri" data-view-btn="hud">收起</button>'), "邮件面板"))
    return "".join(out)


def modal_detail():
    return ('<div class="modal" id="m-detail" data-anno="怪物详情浮窗">'
            '<div class="m-hd"><span class="t-lg">妖狼</span><span class="tag">普通怪</span>'
            '<span class="tag tag--line">第 01 层</span><span class="grow"></span>'
            '<button type="button" class="btn btn--sm btn--icon" data-view-btn="hud">✕</button></div>'
            '<div class="m-bd" style="display:flex;flex-direction:column;gap:12px;">'
            '<div class="row" style="gap:14px;align-items:flex-start;flex-wrap:nowrap;">'
            '<div class="ph" style="width:180px;height:180px;flex:none;">Spine 外形位</div>'
            '<div style="flex:1;min-width:0;">'
            '<span class="hdr">描述</span>'
            '<div class="t-sm muted" style="margin-top:4px;">寒潭外围游荡的妖狼，成群捕猎，撕咬后使目标持续流血。开战前只显示外形，不预先展开机制文字。</div>'
            '<span class="hdr" style="display:block;margin-top:10px;">基础属性</span>'
            '<div class="t-xs faint num">攻 180 · 生 900 · 速 260</div>'
            "</div></div>"
            '<div><span class="hdr">技能</span>'
            '<div class="card" style="margin-top:6px;">'
            '<div class="rowline"><span class="tag tag--line">普攻</span><span class="t-sm" style="flex:1;">裂爪</span><span class="t-xs faint num">×1.0</span></div>'
            '<div class="rowline"><span class="tag tag--line">主动</span><span class="t-sm" style="flex:1;">血腥撕咬</span><span class="t-xs faint num">挂持续伤害</span></div>'
            '<div class="rowline"><span class="tag tag--line">被动</span><span class="t-sm" style="flex:1;">群狼环伺</span><span class="t-xs faint num">同层加攻</span></div>'
            "</div></div>"
            '<div><span class="hdr">实时状态 · 从 ASC 读取</span>'
            '<div class="row" style="margin-top:6px;">%s%s%s%s</div>'
            '<div class="t-xs faint" style="margin-top:6px;">战斗中实时刷新；无 buff 时显示「无」。</div></div>'
            "</div>"
            '<div class="m-ft"><span class="t-xs faint" style="flex:1;">入口：战斗中点击任意敌方单位</span>'
            '<button type="button" class="btn btn--sm btn--pri" data-view-btn="hud">关闭</button></div>'
            "</div>") % (tags("护盾 120"), line_tags("灼烧 3 层"), line_tags("眩晕"), line_tags("减伤 10%"))


def modal_report():
    rows = [("主角", 62, "4,120 · 62%"), ("玄龟", 18, "1,180 · 18%"),
            ("召唤 1", 12, "820 · 12%"), ("召唤 2", 8, "530 · 8%")]
    body = "".join(
        '<div class="rowline"><span class="t-sm" style="width:88px;">%s</span>'
        '<div class="bar" style="flex:1;"><i style="width:%d%%;"></i></div>'
        '<span class="t-xs num" style="width:96px;text-align:right;">%s</span></div>' % (n, p, v)
        for n, p, v in rows)
    return ('<div class="modal" id="m-report" data-anno="失败战报弹窗">'
            '<div class="m-hd"><span class="t-lg">惜败 · 第 01 层</span><span class="tag">主角阵亡</span>'
            '<span class="grow"></span><span class="t-xs faint num">2.5 秒后自动重试</span></div>'
            '<div class="m-bd" style="display:flex;flex-direction:column;gap:12px;">'
            '<div><div class="row" style="justify-content:space-between;"><span class="hdr">本场伤害占比</span>'
            '<span class="t-xs faint">只展示客观数据</span></div>'
            '<div class="card" style="margin-top:6px;">%s</div></div>'
            '<div class="row" style="gap:12px;flex-wrap:nowrap;">'
            '<div class="card card--flat" style="flex:1;padding:10px 12px;"><span class="hdr">主角总承伤</span>'
            '<div class="t-xl num" style="margin-top:2px;">11,860</div></div>'
            '<div class="card card--flat" style="flex:1;padding:10px 12px;"><span class="hdr">死因</span>'
            '<div class="t-sm" style="margin-top:4px;font-weight:700;">妖狼 · 【血腥撕咬】</div>'
            '<div class="t-xs faint">致命一击来源单位与技能名</div></div></div>'
            '<div><div class="row" style="justify-content:space-between;"><span class="hdr">重试倒计时</span>'
            '<span class="t-xs faint num">2.5 / 2.5 秒</span></div>'
            '<div class="bar bar--tall" style="margin-top:6px;"><i style="width:100%%;"></i></div></div>'
            '<div class="card card--flat" style="padding:10px 12px;"><span class="t-xs muted">'
            "此处不出现任何配装建议、战力提示或引导文案；关闭按钮只提前结束倒计时。</span></div>"
            "</div>"
            '<div class="m-ft"><span class="t-xs faint" style="flex:1;">本层不降档 · 灵光按最高层继续产出</span>'
            '<button type="button" class="btn btn--sm" data-view-btn="hud">关闭并重试</button></div>'
            "</div>") % body


def modal_decision():
    return ('<div class="modal" id="m-decision" data-anno="装备二选一弹窗">'
            '<div class="m-hd"><span class="t-lg">装备二选一 · Slot_03</span><span class="tag">自动装配关闭</span>'
            '<span class="grow"></span><span class="t-xs faint num">队列已暂停 3 / 10</span></div>'
            '<div class="m-bd">'
            '<div class="g2" style="gap:14px;">'
            '<div class="card" style="padding:12px;display:flex;flex-direction:column;gap:5px;">'
            '<div class="row" style="justify-content:space-between;"><span class="hdr">当前装备</span><span class="tag">稀有</span></div>'
            '<span class="t-md" style="font-weight:700;">青锋护腕</span>'
            '<span class="t-xs faint num">防御 +18</span><span class="t-xs faint num">暴击 +1%</span>'
            '<div class="divider" style="margin:4px 0;"></div><span class="t-xs faint">来源：第 01 层掉落</span></div>'
            '<div class="card slot--pick" style="padding:12px;display:flex;flex-direction:column;gap:5px;">'
            '<div class="row" style="justify-content:space-between;"><span class="hdr">新抽到</span><span class="tag tag--ink">稀有</span></div>'
            '<span class="t-md" style="font-weight:700;">玄铁护腕</span>'
            '<span class="t-xs num">防御 +12 <span class="faint">▼ 6</span></span>'
            '<span class="t-xs num">暴击 +2% <span class="faint">▲ 1%</span></span>'
            '<div class="divider" style="margin:4px 0;"></div><span class="t-xs faint">同部位替换 · 落选件碎灵光</span></div>'
            "</div>"
            '<div class="card card--flat" style="margin-top:12px;padding:10px 12px;">'
            '<span class="t-xs muted">两件并排对比稀有度与全部属性；不给出「哪件更强」的推荐结论。</span></div>'
            '<div class="row" style="gap:10px;margin-top:12px;flex-wrap:nowrap;">'
            '<button type="button" class="btn btn--lg btn--pri" style="flex:1;">替换（旧件分解 +30 灵光）</button>'
            '<button type="button" class="btn btn--lg" style="flex:1;">放弃（新件分解 +30 灵光）</button></div>'
            '<div class="t-xs faint" style="margin-top:8px;">点击后立即返还灵光并继续下一件；此前队列保持暂停。</div>'
            "</div>"
            '<div class="m-ft"><span class="t-xs faint" style="flex:1;">只在「已有同部位 + 自动装配关闭」时出现</span>'
            '<button type="button" class="btn btn--sm" data-view-btn="gacha">返回抽卡</button></div>'
            "</div>")


# --------------------------------------------------------------------------
# 页面组装
# --------------------------------------------------------------------------

PAGE = """<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>__TITLE__</title>
<link rel="stylesheet" href="wire.css">
<style>
.panel-el { display: none; }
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
__CSS__
</style>
</head>
<body class="show-annot" data-screen="hud">

<div class="pagebar">
  <div class="pb-id"><a class="pb-back" href="index.html">← 全部方案</a><b>__NAME__</b><span>__TAG__</span></div>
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


def build_css(spec):
    out = []
    out.append("#arena{%s}" % a(*spec["arena"]))
    for screen in ("loadout", "gacha", "mail"):
        conf = spec["panels"][screen]
        out.append("#panel-%s{%s}" % (screen, a(*conf["rect"])))
        if conf.get("arena") is None:
            out.append('body[data-screen="%s"] #arena{display:none;}' % screen)
        else:
            out.append('body[data-screen="%s"] #arena{%s}' % (screen, a(*conf["arena"])))
        out.append('body[data-screen="%s"] #panel-%s{display:block;}' % (screen, screen))
        for ident in conf.get("hide", []):
            out.append('body[data-screen="%s"] #%s{display:none;}' % (screen, ident))
    decision = spec["panels"]["gacha"]
    out.append('body[data-screen="decision"] #panel-gacha{display:block;}')
    if decision.get("arena") is None:
        out.append('body[data-screen="decision"] #arena{display:none;}')
    else:
        out.append('body[data-screen="decision"] #arena{%s}' % a(*decision["arena"]))
    for ident in decision.get("hide", []):
        out.append('body[data-screen="decision"] #%s{display:none;}' % ident)
    out.append(spec.get("css", ""))
    return "\n".join(out)


def build_page(spec):
    nav = "".join(
        '<button type="button" data-view-btn="%s" data-hint="%s">%s</button>' % (key, hint, label)
        for key, label, hint in SCREENS)

    content = []
    for block in spec["hud"]:
        content.append(block)
    content.append(arena_block(spec["arena"], chrome=spec.get("arena_chrome", True)))
    content.append(spec.get("extra", ""))

    rects = {k: v["rect"] for k, v in spec["panels"].items()}
    content.append(make_panels(rects))

    page = PAGE
    page = page.replace("__TITLE__", spec["name"] + " · 寻道挂机 UI 白模")
    page = page.replace("__NAME__", spec["name"])
    page = page.replace("__TAG__", spec["tag"])
    page = page.replace("__NAV__", nav)
    page = page.replace("__CSS__", build_css(spec))
    page = page.replace("__CONTENT__", "\n".join(content))
    page = page.replace("__MODALS__", modal_detail() + modal_report() + modal_decision())
    return page


# --------------------------------------------------------------------------
# 12 套方案
# --------------------------------------------------------------------------


def build_sets():
    sets = []

    # S01 顶带全宽
    sets.append(dict(
        key="s01", name="S01 · 顶带全宽", tag="经典横版",
        desc="顶部资源带、全宽战场、底部主角条与功能带；面板整页替换战场。",
        hud=[
            res_strip((40, 24, 1840, 64)),
            hero_block((40, 820, 1840, 124)),
            entries_row((40, 960, 1840, 96)),
        ],
        arena=(40, 104, 1840, 700),
        panels={
            "loadout": dict(rect=(40, 104, 1840, 952), arena=None),
            "gacha": dict(rect=(40, 104, 1840, 952), arena=None),
            "mail": dict(rect=(40, 104, 1840, 952), arena=None),
        },
    ))

    # S02 三栏对称
    sets.append(dict(
        key="s02", name="S02 · 三栏对称", tag="双翼布局",
        desc="左右双翼夹住中央战场；面板只在中央区替换，双翼常驻。",
        hud=[
            res_panel((40, 24, 300, 470)),
            entries_col((40, 506, 300, 298)),
            status_col((1576, 24, 304, 780)),
            hero_block((40, 820, 1840, 140)),
            note_bar((40, 972, 1840, 68), "改动只写编辑态，下一场开局生效；本场继续按已生效快照运行，战斗不暂停。"),
        ],
        arena=(356, 24, 1204, 780),
        panels={
            "loadout": dict(rect=(356, 24, 1204, 780), arena=None),
            "gacha": dict(rect=(356, 24, 1204, 780), arena=None),
            "mail": dict(rect=(356, 24, 1204, 780), arena=None),
        },
    ))

    # S03 右侧抽屉
    sets.append(dict(
        key="s03", name="S03 · 右侧抽屉", tag="常驻战场",
        desc="战场与主角条常驻左侧，右侧 696 宽抽屉承载总览与三个功能面板。",
        hud=[
            res_strip((40, 24, 1840, 56)),
            hero_block((40, 832, 1128, 140)),
            status_block((40, 988, 1128, 52)),
            quick_overview((1184, 96, 696, 944)),
        ],
        arena=(40, 96, 1128, 720),
        panels={
            "loadout": dict(rect=(1184, 96, 696, 944), arena=(40, 96, 1128, 720), hide=["quick-overview"]),
            "gacha": dict(rect=(1184, 96, 696, 944), arena=(40, 96, 1128, 720), hide=["quick-overview"]),
            "mail": dict(rect=(1184, 96, 696, 944), arena=(40, 96, 1128, 720), hide=["quick-overview"]),
        },
    ))

    # S04 左导航
    sets.append(dict(
        key="s04", name="S04 · 左侧导航栏", tag="侧栏主导",
        desc="左侧固定导航栏承载入口，主区顶部资源条常驻，面板只替换资源条以下。",
        hud=[
            nav_left((40, 24, 232, 1016)),
            res_strip((288, 24, 1592, 72)),
            hero_block((288, 768, 1592, 128)),
            entries_row((288, 912, 1592, 128)),
        ],
        arena=(288, 112, 1592, 640),
        panels={
            "loadout": dict(rect=(288, 112, 1592, 928), arena=None, hide=["entries"]),
            "gacha": dict(rect=(288, 112, 1592, 928), arena=None, hide=["entries"]),
            "mail": dict(rect=(288, 112, 1592, 928), arena=None, hide=["entries"]),
        },
        css="#arena{left:288px;top:112px;}",
    ))

    # S05 全屏页 + 底导
    sets.append(dict(
        key="s05", name="S05 · 全屏页 + 底导", tag="移动式分页",
        desc="顶部资源条与底部主导航常驻，战场与功能页互相整页替换。",
        hud=[
            res_strip((40, 24, 1840, 56)),
            hero_block((40, 864, 1840, 96)),
            nav_bottom((40, 976, 1840, 64)),
        ],
        arena=(40, 96, 1840, 752),
        panels={
            "loadout": dict(rect=(40, 96, 1840, 752), arena=None),
            "gacha": dict(rect=(40, 96, 1840, 752), arena=None),
            "mail": dict(rect=(40, 96, 1840, 752), arena=None),
        },
    ))

    # S06 Bento 仪表盘
    sets.append(dict(
        key="s06", name="S06 · Bento 仪表盘", tag="同屏卡片",
        desc="战场大卡配右侧三张功能摘要卡同屏；打开配装时右列整体变成工作台。",
        hud=[
            res_strip((40, 24, 1840, 56)),
            summary_loadout((1208, 96, 680, 240)),
            summary_gacha((1208, 350, 680, 240)),
            summary_mail((1208, 604, 680, 236)),
            hero_block((40, 860, 1840, 180)),
        ],
        arena=(40, 96, 1148, 748),
        panels={
            "loadout": dict(rect=(1208, 96, 680, 748), arena=(40, 96, 1148, 748),
                            hide=["sum-loadout", "sum-gacha", "sum-mail"]),
            "gacha": dict(rect=(1208, 96, 680, 748), arena=(40, 96, 1148, 748),
                          hide=["sum-loadout", "sum-gacha", "sum-mail"]),
            "mail": dict(rect=(1208, 96, 680, 748), arena=(40, 96, 1148, 748),
                         hide=["sum-loadout", "sum-gacha", "sum-mail"]),
        },
    ))

    # S07 上下分割
    sets.append(dict(
        key="s07", name="S07 · 上下分割", tag="上战场下功能台",
        desc="战场压到上方五成高度，下方是常驻的三列功能台；面板全页展开。",
        hud=[
            res_strip((40, 24, 1840, 56)),
            hero_block((40, 612, 1840, 96)),
            workbench((40, 724, 1840, 332)),
        ],
        arena=(40, 96, 1840, 500),
        panels={
            "loadout": dict(rect=(40, 96, 1840, 960), arena=None, hide=["workbench"]),
            "gacha": dict(rect=(40, 96, 1840, 960), arena=None, hide=["workbench"]),
            "mail": dict(rect=(40, 96, 1840, 960), arena=None, hide=["workbench"]),
        },
        css="body[data-screen=\"loadout\"] #entries{display:none;}",
    ))

    # S08 左右 1:1
    left = ('<div class="el" data-anno="左战场 1/2" style="%s">'
            '<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;">'
            '<div style="position:relative;height:64px;border-bottom:1px solid var(--wf-line);">'
            '<div class="card" style="position:absolute;inset:0;display:flex;align-items:center;gap:10px;padding:0 12px;">%s</div></div>'
            '<div style="position:relative;flex:1;">%s</div>'
            '<div style="position:relative;height:172px;border-top:1px solid var(--wf-line);">%s</div>'
            "</div></div>") % (a(40, 24, 916, 1016), res_cells(), arena_card(916, 780), hero_card(916, 172))

    right = ('<div class="el" data-anno="右功能 1/2" style="%s">'
             '<div class="card" style="position:absolute;inset:0;display:flex;flex-direction:column;gap:10px;padding:14px;">'
             '<div class="row" style="justify-content:space-between;"><span class="t-lg">作战台</span>'
             '<span class="tag tag--live">战斗中</span></div>'
             '<div class="card card--flat" style="padding:12px;"><div class="mini-k">灵光 / 秒</div>'
             '<div class="mini-v num">+12</div></div>'
             '<div class="card card--flat" style="padding:12px;display:flex;gap:18px;">'
             '<div><div class="mini-k">最高层</div><div class="mini-v num">01</div></div>'
             '<div><div class="mini-k">下一场</div><div class="mini-v num">02</div></div></div>'
             '<span class="hdr">入口</span>%s'
             '<span class="grow"></span>'
             '<div class="card" style="padding:12px;"><span class="hdr">待应用改动</span>'
             '<div class="t-sm" style="margin-top:4px;">2 项 · 下一场生效</div></div>'
             "</div></div>") % (a(972, 24, 908, 1016), entry_buttons(vertical=True))

    sets.append(dict(
        key="s08", name="S08 · 左右对半", tag="1:1 分屏",
        desc="左半屏战场与主角条，右半屏功能台；功能面板直接替换右半屏。",
        hud=[left, right],
        arena=(0, 0, 1, 1),
        panels={
            "loadout": dict(rect=(972, 24, 908, 1016), arena=None, hide=["panel-host-none"]),
            "gacha": dict(rect=(972, 24, 908, 1016), arena=None, hide=["panel-host-none"]),
            "mail": dict(rect=(972, 24, 908, 1016), arena=None, hide=["panel-host-none"]),
        },
        css="#arena{display:none;}",
    ))

    # S09 中心舞台
    sets.append(dict(
        key="s09", name="S09 · 中心舞台", tag="四角环绕",
        desc="战场居于正中，四角挂资源、状态、入口与摘要；面板以大浮层盖住中央。",
        hud=[
            res_strip((40, 24, 420, 128)),
            status_block((1460, 24, 420, 128)),
            entries_col((40, 780, 420, 260)),
            summary_mail((1460, 780, 420, 260)),
            hero_block((480, 772, 960, 124)),
        ],
        arena=(480, 140, 960, 620),
        panels={
            "loadout": dict(rect=(300, 120, 1320, 900), arena=None, hide=["entries"]),
            "gacha": dict(rect=(300, 120, 1320, 900), arena=None, hide=["entries"]),
            "mail": dict(rect=(300, 120, 1320, 900), arena=None, hide=["entries"]),
        },
    ))

    # S10 顶部页签
    sets.append(dict(
        key="s10", name="S10 · 顶部页签", tag="页签在上",
        desc="顶部即页签，内容区整块切换，底部状态条常驻汇总本场数据。",
        hud=[
            nav_top((40, 24, 1840, 64)),
            res_strip((40, 96, 1840, 56)),
            hero_block((40, 832, 1840, 124)),
            status_block((40, 972, 1840, 84)),
        ],
        arena=(40, 160, 1840, 660),
        panels={
            "loadout": dict(rect=(40, 96, 1840, 860), arena=None, hide=["entries"]),
            "gacha": dict(rect=(40, 96, 1840, 860), arena=None, hide=["entries"]),
            "mail": dict(rect=(40, 96, 1840, 860), arena=None, hide=["entries"]),
        },
        css="#arena{left:40px;top:160px;}",
    ))

    # S11 沉浸 HUD
    sets.append(dict(
        key="s11", name="S11 · 沉浸 HUD", tag="全屏舞台",
        desc="战场铺满整屏，资源、入口、能量以悬浮件压在画面边缘；面板为中央浮层。",
        hud=[
            res_strip((40, 24, 900, 56)),
            pills_col((1752, 320, 128, 292)),
            hero_block((40, 820, 460, 200)),
        ],
        arena=(0, 0, 1920, 1080),
        arena_chrome=False,
        panels={
            "loadout": dict(rect=(460, 120, 1000, 840), arena=(0, 0, 1920, 1080), hide=["entries"]),
            "gacha": dict(rect=(460, 120, 1000, 840), arena=(0, 0, 1920, 1080), hide=["entries"]),
            "mail": dict(rect=(460, 120, 1000, 840), arena=(0, 0, 1920, 1080), hide=["entries"]),
        },
        css="#arena{border:0;}",
    ))

    # S12 纵向卡片流
    sets.append(dict(
        key="s12", name="S12 · 纵向卡片流", tag="移动式纵向",
        desc="720 宽纵向卡片列居中，资源、战场、入口、邮件自上而下；面板占满整列并可滚动。",
        hud=[
            res_strip((600, 24, 720, 64)),
            entries_row((600, 664, 720, 88)),
            summary_mail((600, 764, 720, 150)),
            hero_block((600, 926, 720, 130)),
        ],
        arena=(600, 96, 720, 552),
        panels={
            "loadout": dict(rect=(600, 24, 720, 1032), arena=None, hide=["entries", "sum-mail"]),
            "gacha": dict(rect=(600, 24, 720, 1032), arena=None, hide=["entries", "sum-mail"]),
            "mail": dict(rect=(600, 24, 720, 1032), arena=None, hide=["entries", "sum-mail"]),
        },
        css="#arena{left:600px;top:96px;}",
    ))

    return sets


INDEX = """<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>寻道挂机 · UI 白模 12 套总览</title>
<style>
:root { --bg:#EDEDED; --card:#FFFFFF; --line:#C9C9C9; --ink:#262626; --ink2:#5C5C5C; --ink3:#8C8C8C; }
* { box-sizing:border-box; margin:0; padding:0; }
body { background:var(--bg); color:var(--ink); font-family:"PingFang SC","Microsoft YaHei",sans-serif; }
.wrap { max-width:1600px; margin:0 auto; padding:32px 32px 64px; }
h1 { font-size:30px; }
.lede { margin-top:10px; font-size:15px; line-height:1.7; color:var(--ink2); max-width:70em; }
.rules { margin-top:20px; display:grid; grid-template-columns:repeat(4,minmax(0,1fr)); gap:12px; }
.rule { background:var(--card); border:1px solid var(--line); padding:14px 16px; }
.rule h2 { font-size:12px; letter-spacing:.1em; color:var(--ink3); }
.rule p { margin-top:6px; font-size:13px; line-height:1.6; color:var(--ink2); }
.stage { margin-top:24px; background:var(--card); border:1px solid var(--line); }
.bar { display:flex; align-items:center; gap:10px; padding:10px 14px; border-bottom:1px solid var(--line); font-size:13px; }
.bar a { color:var(--ink); }
.bar span { margin-left:auto; color:var(--ink3); font-size:12px; }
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
.foot { margin-top:26px; background:var(--card); border:1px solid var(--line); padding:18px 20px; }
.foot h2 { font-size:15px; }
.foot ul { margin-top:8px; padding-left:18px; }
.foot li { font-size:13px; line-height:1.8; color:var(--ink2); }
@media (max-width:1100px) { .rules,.cards { grid-template-columns:repeat(2,minmax(0,1fr)); } }
</style>
</head>
<body>
<div class="wrap">
  <h1>《寻道挂机》UI 白模 · 12 套框架</h1>
  <p class="lede">全部按 mvp.md 的规则出骨架：灰阶线框、无图片、无动效、不接数值。每套都包含同一组七个界面状态——主 HUD、查怪浮窗、失败战报、配装、抽卡、装备二选一、离线邮件。差别只在骨架与入口位置。</p>

  <div class="rules">
    <div class="rule"><h2>必须常驻</h2><p>当前层 / 最高层 / 灵光 / 每秒产出 / 5v5 战场 / 主角能量与招式槽。</p></div>
    <div class="rule"><h2>战斗永不暂停</h2><p>改配装、抽卡、看邮件都不断战斗；没有暂停、倍速、跳过。</p></div>
    <div class="rule"><h2>改动下一场生效</h2><p>界面只写编辑态，本场继续按已生效快照运行。</p></div>
    <div class="rule"><h2>只读客观数据</h2><p>战报只给伤害占比、承伤、死因；不给建议与引导。</p></div>
  </div>

  <div class="stage">
    <div class="bar"><a id="openLink" href="__FIRST__" target="_blank" rel="noopener">在新窗口打开</a><span id="stageName">__FIRST_NAME__</span></div>
    <div class="frame"><iframe id="frame" src="__FIRST__" title="白模预览"></iframe></div>
  </div>

  <div class="picker">__PICKER__</div>
  <div class="cards">__CARDS__</div>

  <div class="foot">
    <h2>怎么看</h2>
    <ul>
      <li>每页顶部可切换七个界面状态；键盘左右方向键也能翻。</li>
      <li>「尺寸标注」默认开启，标出每个区块的宽高与左上角坐标，便于直接换算到 UMG 的 Canvas Panel。</li>
      <li>「栅格」是 20px 与 120px 双层参考线；「安全区」是 40px 内缩框，对应 1920×1080 画布。</li>
      <li>斜纹块一律是图片占位（Spine 立绘、图标），白模不放任何美术资源。</li>
      <li>控件基元单独一页：<a href="controls.html">controls.html</a>。</li>
      <li>基于 S04 左侧导航栏的 10 套风格变体：<a href="index-s04.html">index-s04.html</a>。</li>
      <li>左侧六页导航（挂机 / 抽卡 / 装备 / 招式 / 秘术 / 灵宠）的 10 套：<a href="index-nav10.html">index-nav10.html</a>。</li>
    </ul>
  </div>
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


def build_index(sets):
    picker = "".join(
        '<button type="button" class="%s" data-src="%s.html" data-name="%s">%s</button>'
        % ("is-on" if i == 0 else "", s["key"], s["name"], s["name"].split(" · ")[0])
        for i, s in enumerate(sets))
    cards = "".join(
        '<div class="card"><h3>%s</h3><div class="tagline">%s</div><p>%s</p>'
        '<a href="%s.html" target="_blank" rel="noopener">打开白模 →</a></div>'
        % (s["name"], s["tag"], s["desc"], s["key"])
        for s in sets)
    html_doc = INDEX.replace("__FIRST__", sets[0]["key"] + ".html")
    html_doc = html_doc.replace("__FIRST_NAME__", sets[0]["name"])
    html_doc = html_doc.replace("__PICKER__", picker)
    html_doc = html_doc.replace("__CARDS__", cards)
    return html_doc


# --------------------------------------------------------------------------
# 控件库（与 12 套框架无关的公共基元）
# --------------------------------------------------------------------------


def build_controls():
    buttons = (
        '<div class="row"><button type="button" class="btn">次要按钮</button>'
        '<button type="button" class="btn btn--pri">主要按钮</button>'
        '<button type="button" class="btn btn--ghost">幽灵按钮</button>'
        '<button type="button" class="btn btn--sm">小号</button>'
        '<button type="button" class="btn btn--xs">迷你</button>'
        '<button type="button" class="btn btn--lg">大号主行动</button>'
        '<button type="button" class="btn btn--off" disabled>禁用</button>'
        '<button type="button" class="btn btn--icon">✕</button></div>')

    tags_row = ('<div class="row">%s</div>' % (
        '<span class="tag">默认标签</span><span class="tag tag--line">描边标签</span>'
        '<span class="tag tag--ink">反白标签</span><span class="tag tag--live">战斗中</span>'
        '<span class="tag tag--lock">未解锁</span><span class="tag tag--sm">小标签</span>'))

    tabs_row = ('<div class="tabs" style="margin-bottom:10px;">'
                '<button type="button" class="tab is-on">挂机</button>'
                '<button type="button" class="tab">配装</button>'
                '<button type="button" class="tab">抽卡</button></div>'
                '<div class="tabs-pill"><button type="button" class="tab is-on">主角前</button>'
                '<button type="button" class="tab">主角后</button></div>')

    bars = ('<div style="display:flex;flex-direction:column;gap:8px;">'
            '<div class="bar bar--hp"><i style="width:76%;"></i></div>'
            '<div class="bar bar--energy"><i style="width:0%;"></i></div>'
            '<div class="bar bar--tall"><i style="width:42%;"></i></div>'
            '<div class="bar bar--thin"><i style="width:88%;"></i></div>'
            '<div class="bar__cap"><span class="num">12,000 / 12,000</span><span>生命</span></div></div>')

    units = ('<div class="row" style="align-items:flex-end;">'
             '<div class="unit unit--hero" style="width:72px;"><div class="unit-art" style="height:72px;">Spine</div>'
             '<div class="unit-name">主角</div><div class="bar bar--thin bar--hp"><i style="width:100%;"></i></div></div>'
             '<div class="unit" style="width:72px;"><div class="unit-art" style="height:72px;">Spine</div>'
             '<div class="unit-name">敌人</div><div class="bar bar--thin bar--hp"><i style="width:60%;"></i></div></div>'
             '<div class="unit unit--dead" style="width:72px;"><div class="unit-art" style="height:72px;">Spine</div>'
             '<div class="unit-name">阵亡</div></div>'
             '<div class="unit unit--empty" style="width:72px;"><div class="unit-art" style="height:72px;">空位</div>'
             '<div class="unit-name">空</div></div></div>')

    slots = ('<div class="row">'
             '<div class="slot" style="width:96px;height:70px;padding:6px;"><span class="idx idx--ink">01</span>'
             '<span class="t-xs">已装备</span></div>'
             '<div class="slot slot--empty" style="width:96px;height:70px;padding:6px;"><span class="idx">02</span>'
             '<span class="t-xs">空位</span></div>'
             '<div class="slot slot--pick" style="width:96px;height:70px;padding:6px;"><span class="idx idx--ink">03</span>'
             '<span class="t-xs">对比中</span></div></div>')

    forms = ('<div class="row"><label class="chk"><input type="checkbox" checked>勾选</label>'
             '<label class="chk"><input type="checkbox">未选</label>'
             '<button type="button" class="btn btn--sm">普通按钮</button></div>'
             '<div class="row"><div class="input" style="width:160px;">输入框占位</div>'
             '<div class="tabs-pill"><button type="button" class="tab is-on">开</button>'
             '<button type="button" class="tab">关</button></div></div>')

    rows = ('<div class="card"><div class="rowline"><span class="t-sm" style="flex:1;">列表行</span>'
            '<span class="t-xs faint">辅助信息</span></div>'
            '<div class="rowline"><span class="t-sm" style="flex:1;">带按钮的行</span>'
            '<button type="button" class="btn btn--sm btn--pri">领取</button></div></div>')

    modals = ('<div class="card" style="height:120px;display:flex;flex-direction:column;">'
              '<div style="height:32px;border-bottom:1px solid var(--wf-line);display:flex;align-items:center;padding:0 8px;">'
              '<span class="t-xs">标题栏</span></div>'
              '<div style="flex:1;display:flex;align-items:center;justify-content:center;">'
              '<span class="t-xs faint">内容区</span></div>'
              '<div style="height:32px;border-top:1px solid var(--wf-line);display:flex;align-items:center;padding:0 8px;">'
              '<span class="t-xs faint">操作栏</span></div></div>')

    def section(title, hint, content, span=1):
        return ('<div class="card" style="padding:14px;grid-column:span %d;">'
                '<div class="row" style="justify-content:space-between;"><span class="hdr">%s</span>'
                '<span class="t-xs faint">%s</span></div>'
                '<div style="margin-top:10px;display:flex;flex-direction:column;gap:10px;">%s</div>'
                "</div>") % (span, title, hint, content)

    grid = "".join([
        section("按钮", "高度 24 / 30 / 40 / 52 四档", buttons),
        section("标签", "默认 / 描边 / 反白 / 战斗 / 锁定", tags_row),
        section("页签", "下划线页签与胶囊页签", tabs_row),
        section("进度条", "生命 / 能量 / 倒计时 / 占比共用", bars),
        section("战斗单位", "主角 / 敌人 / 阵亡 / 空位", units),
        section("槽位", "已装备 / 空位 / 对比中", slots),
        section("表单", "复选与输入", forms),
        section("列表", "普通行与带操作行", rows),
        section("弹窗骨架", "标题栏 / 内容区 / 操作栏", modals),
    ])

    extra = (
        '<div class="card" style="padding:14px;grid-column:span 3;">'
        '<div class="row" style="justify-content:space-between;"><span class="hdr">本 MVP 的界面硬约束</span>'
        '<span class="t-xs faint">来自 mvp.md</span></div>'
        '<div class="row" style="margin-top:10px;gap:8px;">'
        '<span class="tag tag--line">战斗永远 1× 自动</span><span class="tag tag--line">无暂停 / 无倍速</span>'
        '<span class="tag tag--line">改动下一场生效</span><span class="tag tag--line">每场结束销毁单位</span>'
        '<span class="tag tag--line">无存档读写</span><span class="tag tag--line">无商店 / 无体力</span>'
        '<span class="tag tag--line">战报不给建议</span><span class="tag tag--line">邮件逐条领取</span>'
        "</div>"
        '<div class="t-xs muted" style="margin-top:10px;line-height:1.8;">'
        "白模只表达控件形状与位置关系，不表达材质、配色与动效；斜纹块是图片占位，最终由 Spine 骨骼与图标资源替换。"
        "</div></div>")

    return """<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>寻道挂机 · UI 白模控件库</title>
<link rel="stylesheet" href="wire.css">
<style>
body { overflow: auto; background: #D9D9D9; }
.wrap { max-width: 1560px; margin: 0 auto; padding: 28px 28px 60px; }
h1 { font-size: 26px; }
.lede { margin-top: 8px; font-size: 14px; line-height: 1.7; color: var(--wf-ink-2); }
.grid { margin-top: 18px; display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 12px; }
.back { display: inline-block; margin-top: 16px; font-size: 13px; color: var(--wf-ink); }
</style>
</head>
<body>
<div class="wrap">
  <h1>UI 白模 · 控件基元</h1>
  <p class="lede">12 套方案共用这一套控件。尺寸单位是 1920×1080 画布下的像素，可直接换算到 UMG 的 Canvas Panel Slot。</p>
  <a class="back" href="index.html">← 返回 12 套总览</a>
  <div class="grid">__GRID____EXTRA__</div>
</div>
</body>
</html>
""".replace("__GRID__", grid).replace("__EXTRA__", extra)


# --------------------------------------------------------------------------
# main
# --------------------------------------------------------------------------


def main():
    sets = build_sets()
    for spec in sets:
        path = os.path.join(HERE, spec["key"] + ".html")
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(build_page(spec))
        print("wrote", os.path.basename(path))

    with open(os.path.join(HERE, "index.html"), "w", encoding="utf-8") as handle:
        handle.write(build_index(sets))
    print("wrote index.html")

    with open(os.path.join(HERE, "controls.html"), "w", encoding="utf-8") as handle:
        handle.write(build_controls())
    print("wrote controls.html")


if __name__ == "__main__":
    main()
