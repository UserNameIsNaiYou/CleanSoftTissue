# -*- coding: utf-8 -*-
"""解析 BattleArt.lua, 生成全量 DT_Monster_Import.csv(Content 相对路径).
Gaps(无美术)也入库: 路径留空, 帧数为 0.
用法: python gen_monster_csv.py
"""
import io
import os
import re

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), ".."))
BA_PATH = os.path.join(ROOT, "Content", "Script", "data", "BattleArt.lua")
OUT_CSV = os.path.join(ROOT, "Config", "Csv", "DT_Monster_Import.csv")
ART_ROOT = os.path.join(ROOT, "Content", "Art")
FRAMES_ROOT = os.path.join(ART_ROOT, "frames")
ICONS_ROOT = os.path.join(ART_ROOT, "icons")

# 万分比基准属性(对齐 Config.BaseStats, 后续逐行可调)
STATS = dict(Attack=600, Defense=300, MaxHP=20000, Speed=100,
             Stun=800, Crit=3000, Combo=1500, Dodge=800)

ENTRY_RE = re.compile(
    r"\[(\d+)\]\s*=\s*\{name='([^']*)',\s*dir='([^']*)',\s*anims=\{([^}]*)\},\s*map=\{([^}]*)\}")
GAP_RE = re.compile(r"\{id=(\d+),\s*name='([^']*)'\}")
KV_RE = re.compile(r"(\w+)=(\d+)")


def parse_anims(text):
    return dict(KV_RE.findall(text))


def parse_stand(text):
    m = re.search(r"stand='(\w+)'", text)
    return m.group(1) if m else "stand"


def parse_sections(src):
    """按节名切分, 返回 {section: text}"""
    sections = {}
    for name in ("pets", "petsGaps", "spirits", "spiritsGaps", "players", "playersGaps"):
        m = re.search(r"\." + name + r"\s*=\s*\{(.*?)\n\}", src, re.S)
        sections[name] = m.group(1) if m else ""
    return sections


def frames_dir(cat_dir):
    p = os.path.join(FRAMES_ROOT, cat_dir)
    return p if os.path.isdir(p) else ""


def icon_path(cat, mid):
    p = os.path.join(ICONS_ROOT, cat, "%s.png" % mid)
    return "Art/icons/%s/%s.png" % (cat, mid) if os.path.isfile(p) else ""


def main():
    with io.open(BA_PATH, "r", encoding="utf-8") as f:
        src = f.read()
    sections = parse_sections(src)

    rows = []
    # 有美术的: pets / spirits / players
    for cat, section in (("pets", "pets"), ("spirits", "spirits"), ("players", "players")):
        for m in ENTRY_RE.finditer(sections[section]):
            mid, name, rel_dir, anims_txt, map_txt = m.groups()
            anims = parse_anims(anims_txt)
            stand_key = parse_stand(map_txt)
            stand_n = anims.get(stand_key, 0)
            attack_n = int(anims.get("attack", 0))
            attack2_n = int(anims.get("attack2", 0))
            run_n = int(anims.get("run", 0))
            extra_keys = [k for k in anims if k not in (stand_key, "attack", "attack2", "run")]
            extras = ",".join("%s=%s" % (k, anims[k]) for k in extra_keys)
            fd = frames_dir(rel_dir)
            art_dir = ("Art/frames/" + rel_dir) if fd else ""
            rows.append(dict(RowName="monster_" + mid, Name="monster_" + mid, MonsterID=int(mid), DisplayName=name,
                             Category=cat, PortraitPath=icon_path(cat, mid),
                             ArtDir=art_dir, AttackFrames=attack_n, Attack2Frames=attack2_n,
                             RunFrames=run_n, StandFrames=stand_n, ExtraAnims=extras, **STATS))
    # Gaps: 无美术, 只有 ID/名字
    for cat, section in (("pets", "petsGaps"), ("spirits", "spiritsGaps"), ("players", "playersGaps")):
        for m in GAP_RE.finditer(sections[section]):
            mid, name = m.groups()
            rows.append(dict(RowName="monster_" + mid, Name="monster_" + mid, MonsterID=int(mid), DisplayName=name,
                             Category=cat, PortraitPath="", ArtDir="",
                             AttackFrames=0, Attack2Frames=0, RunFrames=0, StandFrames=0,
                             ExtraAnims="", **STATS))

    rows.sort(key=lambda r: r["MonsterID"])

    header = ["Name", "MonsterID", "DisplayName", "Category", "PortraitPath", "ArtDir",
              "AttackFrames", "Attack2Frames", "RunFrames", "StandFrames", "ExtraAnims",
              "Attack", "Defense", "MaxHP", "Speed", "Stun", "Crit", "Combo", "Dodge"]
    with io.open(OUT_CSV, "w", encoding="utf-8", newline="") as f:
        f.write(",".join(header) + "\n")
        for r in rows:
            fields = []
            for h in header:
                v = str(r[h])
                if any(c in v for c in ",\"\n"):
                    v = '"' + v.replace('"', '""') + '"'
                fields.append(v)
            f.write(",".join(fields) + "\n")

    print("rows=%d -> %s" % (len(rows), OUT_CSV))
    by_cat = {}
    for r in rows:
        by_cat[r["Category"]] = by_cat.get(r["Category"], 0) + 1
    print("by category:", by_cat)


if __name__ == "__main__":
    main()
