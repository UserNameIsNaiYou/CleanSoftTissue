#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Import the read-only XDDQ archive and repo icons into the normalized 5 battle tables.

Outputs:
  1. Newly staged Spine 4.3 assets under Game/Saved/ImportStaging/spine43/<category>/
  2. Five GameplayTag-keyed CSV tables under Game/Config/Csv/
     (DT_Character, DT_Pet, DT_Trick, DT_Occultism, DT_BattleEffect)
  3. Normalized battle GameplayTags in Game/Config/DefaultGameplayTags.ini
"""

from __future__ import annotations

import argparse
import csv
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

XOR_KEY = 0x1040
SCRIPT_DIR = Path(__file__).resolve().parent
GAME_DIR = SCRIPT_DIR.parent
REPO_ROOT = GAME_DIR.parent
DEFAULT_PACK_DIR = REPO_ROOT / "XDDQ"
CACHE_DIR = GAME_DIR / "Saved" / "ImportStaging"
SPINE38_STAGING = CACHE_DIR / "spine38"
SPINE43_OUTPUT = CACHE_DIR / "spine43"
CSV_OUTPUT = GAME_DIR / "Config" / "Csv"
ICONS_DIR = GAME_DIR / "Content" / "Art" / "icons"
TAGS_INI = GAME_DIR / "Config" / "DefaultGameplayTags.ini"
CONVERTER = SCRIPT_DIR / "convert_spine38_to_43.py"

DAMAGE_GE_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleDamageGE"
HEAL_SHIELD_GE_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleHealShieldGE"
BUFF_STAT_GE_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleBuffStatGE"
ATTACK_GA_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleAttackGA"
ACTIVE_GA_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleActiveSkillGA"
PET_GA_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattlePetActionGA"
DEATH_GA_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleDeathGA"
PASSIVE_GA_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattlePassiveGA"

NORMAL_ATTACK_TRICK_TAG = "Battle.Trick.Normal.Default"
COUNTER_TRICK_TAG = "Battle.Trick.Counter.Default"
DEATH_TRICK_TAG = "Battle.Trick.Death.Default"
HERO_DEFAULT_ACTIVE_TAG = "Battle.Trick.Active.ZhanXian"

# 12 curated pets with complete icon + Spine skeleton (10 already imported + 2 staged from XDDQ spine_cdn)
CURATED_PETS = [
    (111001, "灵狐", "1110010", 3, False, [
        ("DirectDamage", 10000, 6000, {}),
        ("ApplyStatBuff", 10000, 2000, {"buff_id": 7101, "stat": "Battle.Stat.Attack", "duration": 1}),
    ]),
    (111003, "山猿", "1110030", 4, False, [
        ("DirectDamage", 10000, 3700, {}),
        ("ApplyControl", 10000, 0, {"buff_id": 8101, "state": "Battle.State.Stunned", "duration": 1}),
    ]),
    (112002, "封豨", "1120020", 4, False, [
        ("DirectDamage", 10000, 9000, {}),
        ("ApplyStatBuffEnemy", 10000, -2000, {"buff_id": 7102, "stat": "Battle.Stat.Attack", "duration": 1}),
    ]),
    (112005, "蜂翁", "1120050", 1, False, [
        ("DirectDamage", 10000, 3000, {}),
    ]),
    (113001, "白泽", "1130010", 3, False, [
        ("DirectDamage", 10000, 9000, {}),
        ("ApplyStatBuff", 10000, 2000, {"buff_id": 7104, "stat": "Battle.Stat.Crit", "duration": 1}),
    ]),
    (113006, "狌狌", "1130060", 3, False, [
        ("Heal", 10000, 7500, {}),
        ("ApplyStatBuff", 10000, 1000, {"buff_id": 7106, "stat": "Battle.Stat.Speed", "duration": 1}),
    ]),
    (114001, "应龙", "1140010", 5, False, [
        ("DirectDamage", 10000, 35000, {}),
    ]),
    (114004, "九尾狐", "1140040", 2, False, [
        ("DirectDamage", 10000, 10000, {}),
        ("ApplyStatBuffEnemy", 10000, -4000, {"buff_id": 7103, "stat": "Battle.Stat.Defense", "duration": 1}),
    ]),
    (115001, "青龙", "1150010", 1, False, [
        ("DirectDamage", 10000, 6000, {}),
        ("ApplyStatBuffStack", 999, 1000, {"buff_id": 7105, "stat": "Battle.Stat.Crit", "max_stacks": 5}),
    ]),
    (115003, "朱雀", "1150030", 2, False, [
        ("DirectDamageConditional", 10000, 12000, {"cond_tag": "Battle.State.Stunned", "bonus_bps": 6000}),
        ("ApplyControlExtend", 10000, 0, {"buff_id": 8101, "state": "Battle.State.Stunned", "duration": 1}),
    ]),
    (115009, "玄青螳", "1150090", 2, True, [
        ("DirectDamage", 10000, 12000, {}),
        ("ApplyStatBuffStack", 999, 2000, {"buff_id": 7107, "stat": "Battle.Stat.Stun", "max_stacks": 3}),
    ]),
    (115010, "苍蝮龙", "1150100", 3, True, [
        ("DirectDamage", 10000, 21000, {}),
        ("ApplyStatBuff", 10000, 1000, {"buff_id": 7108, "stat": "Battle.Stat.Attack", "duration": 1}),
    ]),
]

# 15 curated monsters & bosses matching the 14 imported Spine skeletons (100009 shares 1000090)
CURATED_MONSTERS = [
    (100001, "黑翅狂鸟", "1000090", False, 1, 0, "", [], (1750, 680, 10500, 260, 800, 600, 500, 400, 300)),
    (100002, "猪哥", "1000020", False, 1, 0, "", [], (1820, 820, 11800, 220, 600, 400, 300, 300, 200)),
    (100003, "符灵笤帚", "1000030", False, 1, 0, "", [], (1880, 740, 11200, 245, 700, 500, 450, 300, 250)),
    (100004, "菜市妖猫", "1000040", False, 1, 0, "", [], (1920, 760, 11500, 270, 900, 800, 600, 350, 200)),
    (100005, "天蝎座", "1000050", False, 2, 0, "", ["Battle.Occultism.121004"], (1960, 840, 12400, 255, 800, 600, 500, 500, 500)),
    (100006, "血蜈蚣", "1000060", False, 2, 0, "", ["Battle.Occultism.121005"], (2020, 880, 12800, 260, 850, 650, 400, 400, 400)),
    (100007, "黄耳", "1000070", False, 2, 0, "", ["Battle.Occultism.122001"], (1980, 920, 13200, 250, 750, 700, 500, 600, 300)),
    (100008, "沙罗慢蛇", "1000080", False, 2, 0, "", ["Battle.Occultism.122004"], (2040, 940, 13600, 235, 700, 500, 450, 500, 600)),
    (100010, "往生无路", "1000100", False, 3, 0, "", ["Battle.Occultism.123001"], (2120, 980, 14600, 275, 1000, 900, 700, 600, 450)),
    (100009, "黑翅狂鸟精英", "1000090", False, 3, 112005, "", ["Battle.Occultism.121001", "Battle.Occultism.122002"], (2050, 950, 15800, 290, 1000, 1800, 1500, 2200, 600)),
    (101001, "镇双山", "1010010", True, 5, 113001, "Battle.Trick.Active.QingLian", ["Battle.Occultism.121001", "Battle.Occultism.123002"], (2350, 1180, 21500, 275, 1200, 1000, 600, 1400, 900)),
    (101002, "千针坊主", "1010020", True, 5, 111003, "Battle.Trick.Active.ShenLei", ["Battle.Occultism.122003", "Battle.Occultism.123004"], (2420, 1140, 22800, 295, 1300, 1200, 800, 1000, 1100)),
    (101003, "丝夫人", "1010030", True, 5, 114004, "Battle.Trick.Active.LiHuo", ["Battle.Occultism.123005", "Battle.Occultism.124001"], (2550, 1200, 24500, 310, 1400, 1100, 1000, 1100, 900)),
    (101004, "沙坡狼王", "1010040", True, 5, 112002, "Battle.Trick.Active.PoJun", ["Battle.Occultism.124003", "Battle.Occultism.124006"], (2680, 1260, 26500, 325, 1500, 1400, 900, 1300, 1000)),
    (101005, "镇岳罗刹", "1010050", True, 5, 115001, "Battle.Trick.Active.TaiXu", ["Battle.Occultism.125001", "Battle.Occultism.125006", "Battle.Occultism.125015"], (2850, 1380, 29500, 340, 1600, 1500, 1000, 1500, 1200)),
]

# 10 battle effects keyed by Battle.Effect.*
CURATED_EFFECTS = [
    (101, "Battle.Effect.Fireball", "fx_fireball", "Projectile", 900.0),
    (102, "Battle.Effect.GhostBullet", "fx_ghost_bullet", "Projectile", 800.0),
    (201, "Battle.Effect.FireHit", "fx_fire_hit", "Target", 0.0),
    (202, "Battle.Effect.BlackHit", "fx_black_hit", "Target", 0.0),
    (301, "Battle.Effect.MagicShield", "fx_magic_shield", "BuffLoop", 0.0),
    (302, "Battle.Effect.RedShield", "fx_red_shield", "BuffLoop", 0.0),
    (303, "Battle.Effect.GhostBuff", "fx_ghost_buff", "BuffLoop", 0.0),
    (304, "Battle.Effect.BlueArray", "fx_blue_array", "Caster", 0.0),
    (305, "Battle.Effect.RedArray", "fx_red_array", "Caster", 0.0),
    (306, "Battle.Effect.AbsorbLine", "fx_absorb_line", "Projectile", 700.0),
]

# 12 selectable hero active tricks (RowName = TrickTag)
HERO_ACTIVE_TRICKS = [
    (
        10101, "Battle.Trick.Active.ZhanXian", "斩仙剑诀",
        "Lua定制绝学: 依已损气血动态放大剑诀伤害(150%~250%), 命中附加2回合灼烧",
        "gameplay.battle.skills.hero_zhanxian_ult",
        "Battle.Effect.RedArray", "", "Battle.Effect.BlackHit",
        f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=15000))',
    ),
    (
        10102, "Battle.Trick.Active.QingLian", "青莲断岳剑诀",
        "240%高倍率直伤并击碎目标25%防御, 持续2回合",
        "",
        "Battle.Effect.BlueArray", "", "Battle.Effect.BlackHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=24000),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},BuffId=7201,'
         f'StatTag=(TagName="Battle.Stat.Defense"),ModifierOp=AddPercentBps,Magnitude=-2500,Duration=2,TickTiming=RoundStart))'),
    ),
    (
        10103, "Battle.Trick.Active.ShenLei", "九霄神雷诀",
        "引九霄神雷造成200%直伤并使目标眩晕1次出手",
        "",
        "Battle.Effect.RedArray", "Battle.Effect.Fireball", "Battle.Effect.BlackHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=20000),'
         f'(EffectType=ApplyControl,GameplayEffectClass={BUFF_STAT_GE_PATH},BuffId=8101,'
         f'StateTag=(TagName="Battle.State.Stunned"),Duration=1,TickTiming=OwnerAction))'),
    ),
    (
        10104, "Battle.Trick.Active.LiHuo", "离火焚天真诀",
        "造成150%直伤并种下3回合业火灼烧DoT(每回合45%攻击)",
        "",
        "Battle.Effect.RedArray", "Battle.Effect.Fireball", "Battle.Effect.FireHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=15000),'
         f'(EffectType=ApplyDot,GameplayEffectClass={HEAL_SHIELD_GE_PATH},BuffId=9202,'
         f'StateTag=(TagName="Battle.State.Burn"),ScaleStat=Attack,MultiplierBps=4500,Duration=3,'
         f'TickTiming=RoundStart,MaxStacks=3,RefreshPolicy=StackAndRefresh,DotKind=Damage))'),
    ),
    (
        10105, "Battle.Trick.Active.YuFeng", "太清御风心经",
        "造成160%直伤并提升自身30%速度, 持续2回合",
        "",
        "Battle.Effect.BlueArray", "", "Battle.Effect.FireHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=16000),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,BuffId=7202,'
         f'StatTag=(TagName="Battle.Stat.Speed"),ModifierOp=AddPercentBps,Magnitude=3000,Duration=2,TickTiming=RoundStart))'),
    ),
    (
        10106, "Battle.Trick.Active.JingShi", "青莲净世障",
        "凝聚25%最大生命护盾, 恢复15%气血并提升自身25%防御",
        "",
        "Battle.Effect.BlueArray", "", "",
        (f'((EffectType=AddShield,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,ScaleStat=SelfMaxHp,MultiplierBps=2500),'
         f'(EffectType=Heal,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,ScaleStat=SelfMaxHp,MultiplierBps=1500),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,BuffId=7203,'
         f'StatTag=(TagName="Battle.Stat.Defense"),ModifierOp=AddPercentBps,Magnitude=2500,Duration=2,TickTiming=RoundStart))'),
    ),
    (
        10107, "Battle.Trick.Active.XuanBing", "玄冰封魂印",
        "造成180%直伤并削弱敌方30%速度与20%攻击, 持续2回合",
        "",
        "Battle.Effect.BlueArray", "Battle.Effect.GhostBullet", "Battle.Effect.BlackHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=18000),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},BuffId=7204,'
         f'StatTag=(TagName="Battle.Stat.Speed"),ModifierOp=AddPercentBps,Magnitude=-3000,Duration=2,TickTiming=RoundStart),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},BuffId=7205,'
         f'StatTag=(TagName="Battle.Stat.Attack"),ModifierOp=AddPercentBps,Magnitude=-2000,Duration=2,TickTiming=RoundStart))'),
    ),
    (
        10108, "Battle.Trick.Active.ShiXue", "血海噬魂斩",
        "造成190%直伤并汲取生机恢复自身12%最大生命",
        "",
        "Battle.Effect.RedArray", "Battle.Effect.AbsorbLine", "Battle.Effect.FireHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=19000),'
         f'(EffectType=Heal,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,ScaleStat=SelfMaxHp,MultiplierBps=1200))'),
    ),
    (
        10109, "Battle.Trick.Active.PoJun", "破军星陨击",
        "造成180%直伤; 若目标处于眩晕则额外追加100%伤害倍率",
        "",
        "Battle.Effect.RedArray", "", "Battle.Effect.BlackHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=18000,'
         f'Condition=TargetHasTag,ConditionTag=(TagName="Battle.State.Stunned"),ConditionalBonusBps=10000))'),
    ),
    (
        10110, "Battle.Trick.Active.WanJian", "万剑归宗诀",
        "造成170%直伤并提升自身30%暴击率与40%爆伤, 持续2回合",
        "",
        "Battle.Effect.BlueArray", "", "Battle.Effect.BlackHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=17000),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,BuffId=7206,'
         f'StatTag=(TagName="Battle.Stat.Crit"),ModifierOp=AddPercentBps,Magnitude=3000,Duration=2,TickTiming=RoundStart),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,BuffId=7207,'
         f'StatTag=(TagName="Battle.Stat.CritDamageBonus"),ModifierOp=AddPercentBps,Magnitude=4000,Duration=2,TickTiming=RoundStart))'),
    ),
    (
        10111, "Battle.Trick.Active.TunTian", "吞天噬灵诀",
        "造成160%直伤并抽取敌方3000能量化为己用",
        "",
        "Battle.Effect.RedArray", "Battle.Effect.AbsorbLine", "Battle.Effect.BlackHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=16000),'
         f'(EffectType=ModifyEnergy,GameplayEffectClass={HEAL_SHIELD_GE_PATH},FlatValue=-3000.0),'
         f'(EffectType=ModifyEnergy,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,FlatValue=3000.0))'),
    ),
    (
        10112, "Battle.Trick.Active.TaiXu", "太虚混元道典",
        "造成220%直伤并全面提升自身20%攻防速, 持续2回合",
        "",
        "Battle.Effect.BlueArray", "", "Battle.Effect.BlackHit",
        (f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=22000),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,BuffId=7208,'
         f'StatTag=(TagName="Battle.Stat.Attack"),ModifierOp=AddPercentBps,Magnitude=2000,Duration=2,TickTiming=RoundStart),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,BuffId=7209,'
         f'StatTag=(TagName="Battle.Stat.Defense"),ModifierOp=AddPercentBps,Magnitude=2000,Duration=2,TickTiming=RoundStart),'
         f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,BuffId=7210,'
         f'StatTag=(TagName="Battle.Stat.Speed"),ModifierOp=AddPercentBps,Magnitude=2000,Duration=2,TickTiming=RoundStart))'),
    ),
]


def decode_word(text: str) -> str:
    """Decode a LanguageWordDB string with the XDDQ XOR key."""
    out: list[str] = []
    for ch in text:
        code = ord(ch)
        out.append(chr(code ^ XOR_KEY) if code >= XOR_KEY else ch)
    return "".join(out)


def load_word_map(pack_dir: Path) -> dict[str, str]:
    """Load decoded LanguageWordDB map from the normalized XDDQ config dir."""
    candidates = [
        pack_dir / "configs" / "_tables_all" / "LanguageWordDB.json",
        pack_dir / "configs" / "LanguageWordDB.json",
    ]
    path = next((p for p in candidates if p.exists()), None)
    if not path:
        return {}

    raw = json.loads(path.read_text(encoding="utf-8"))
    rows = raw.get("rows") or raw.get("LanguageWordDB") or raw if isinstance(raw, dict) else raw
    result: dict[str, str] = {}
    for row in rows:
        if isinstance(row, list) and len(row) >= 2 and isinstance(row[0], str) and isinstance(row[1], str):
            result[row[0]] = decode_word(row[1])
    return result


def load_table_by_id(pack_dir: Path, filename: str) -> dict[int, dict]:
    """Load a normalized XDDQ JSON table keyed by integer id."""
    candidates = [
        pack_dir / "configs" / "_tables_all" / filename,
        pack_dir / "configs" / filename,
    ]
    path = next((p for p in candidates if p.exists()), None)
    if not path:
        return {}

    raw = json.loads(path.read_text(encoding="utf-8"))
    cols = raw.get("columns", [])
    rows = raw.get("rows", [])
    by_id: dict[int, dict] = {}
    for row in rows:
        if not isinstance(row, list) or not row:
            continue
        try:
            row_id = int(row[0])
        except (TypeError, ValueError):
            continue
        by_id[row_id] = {cols[i]: row[i] for i in range(min(len(cols), len(row)))}
    return by_id


def stage_cdn_pet_spines(pack_dir: Path) -> int:
    """Stage and convert the newly added pets (115009/115010) from XDDQ spine_cdn."""
    if SPINE43_OUTPUT.exists():
        shutil.rmtree(SPINE43_OUTPUT)
    SPINE43_OUTPUT.mkdir(parents=True, exist_ok=True)

    converted = 0
    for pet_id, _hint, appearance_id, _interval, need_stage, _specs in CURATED_PETS:
        if not need_stage:
            continue
        cdn_dir = pack_dir / "art" / "02_pet" / "spine_cdn" / appearance_id
        skel = cdn_dir / "skeleton.skel"
        atlas = cdn_dir / "skeleton.atlas"
        png = cdn_dir / "skeleton.png"
        if not (skel.exists() and atlas.exists() and png.exists()):
            print(f"[WARN] missing spine_cdn files for pet {pet_id} at {cdn_dir}")
            continue

        staging_dir = SPINE38_STAGING / f"P{appearance_id}"
        if staging_dir.exists():
            shutil.rmtree(staging_dir)
        staging_dir.mkdir(parents=True, exist_ok=True)
        shutil.copy2(skel, staging_dir / "skeleton.bin")
        shutil.copy2(atlas, staging_dir / "skeleton.atlas")
        shutil.copy2(png, staging_dir / "skeleton.png")

        out_dir = SPINE43_OUTPUT / "pets"
        result = subprocess.run(
            [sys.executable, str(CONVERTER), "--source", str(staging_dir),
             "--out-dir", str(out_dir), "--name", f"P{appearance_id}", "--profile", "pet"],
            check=False, capture_output=True, text=True,
        )
        if result.returncode != 0:
            print(f"[FAIL] P{appearance_id}: {result.stderr.strip()[:200]}")
            continue
        print(f"[OK] staged Spine 4.3 P{appearance_id} -> {out_dir}")
        converted += 1
    return converted


def build_pet_atomic_effects(effect_specs: list[tuple]) -> str:
    """Serialize pet active effect specs into UE struct array text."""
    parts: list[str] = []
    for kind, duration, magnitude, opts in effect_specs:
        if kind == "DirectDamage":
            parts.append(
                f"(EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},"
                f"ScaleStat=OwnerAttack,MultiplierBps={magnitude},bIsPetDamage=True)"
            )
        elif kind == "DirectDamageConditional":
            parts.append(
                f"(EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},"
                f'ScaleStat=OwnerAttack,MultiplierBps={magnitude},ConditionalBonusBps={opts["bonus_bps"]},'
                f'Condition=TargetHasTag,ConditionTag=(TagName="{opts["cond_tag"]}"),bIsPetDamage=True)'
            )
        elif kind == "Heal":
            parts.append(
                f"(EffectType=Heal,GameplayEffectClass={HEAL_SHIELD_GE_PATH},"
                f"ScaleStat=OwnerAttack,MultiplierBps={magnitude},bAffectEnemySide=False)"
            )
        elif kind == "ApplyControl":
            parts.append(
                f"(EffectType=ApplyControl,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'BuffId={opts["buff_id"]},StateTag=(TagName="{opts["state"]}"),Duration={opts["duration"]},'
                f"TickTiming=OwnerAction)"
            )
        elif kind == "ApplyControlExtend":
            parts.append(
                f"(EffectType=ApplyControl,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'BuffId={opts["buff_id"]},StateTag=(TagName="{opts["state"]}"),Duration={opts["duration"]},'
                f"TickTiming=OwnerAction,bExtendDurationIfPresent=True)"
            )
        elif kind == "ApplyStatBuff":
            parts.append(
                f"(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'bAffectEnemySide=False,BuffId={opts["buff_id"]},StatTag=(TagName="{opts["stat"]}"),'
                f'ModifierOp=AddPercentBps,Magnitude={magnitude},Duration={opts["duration"]},TickTiming=RoundStart)'
            )
        elif kind == "ApplyStatBuffEnemy":
            parts.append(
                f"(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'BuffId={opts["buff_id"]},StatTag=(TagName="{opts["stat"]}"),'
                f'ModifierOp=AddPercentBps,Magnitude={magnitude},Duration={opts["duration"]},TickTiming=RoundStart)'
            )
        elif kind == "ApplyStatBuffStack":
            parts.append(
                f"(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'bAffectEnemySide=False,BuffId={opts["buff_id"]},StatTag=(TagName="{opts["stat"]}"),'
                f'ModifierOp=AddPercentBps,Magnitude={magnitude},Duration={duration},TickTiming=RoundStart,'
                f'MaxStacks={opts["max_stacks"]},RefreshPolicy=StackAndRefresh)'
            )
    return "(" + ",".join(parts) + ")" if parts else "()"


def build_character_rows(word_map: dict[str, str]) -> list[dict[str, str]]:
    """Build DT_Character rows (1 hero + 15 monsters/bosses) keyed by Unit.Character.*."""
    hero_attrs = (
        "(Attack=2400.0,Defense=860.0,MaxHp=12000.0,Speed=320.0,MaxEnergy=10000.0,"
        "Crit=1600.0,Combo=1400.0,Dodge=600.0,Counter=800.0,Stun=600.0,LifeSteal=800.0,"
        "AntiCrit=0.0,AntiCombo=0.0,AntiDodge=0.0,AntiCounter=0.0,AntiStun=0.0,AntiLifeSteal=0.0,"
        "CritDamageBonus=2000.0,CritDamageReduction=0.0,FinalBonus=0.0,FinalReduction=0.0,"
        "PetDamageBonus=0.0,PetDamageReduction=0.0,HealBonus=0.0)"
    )
    rows: list[dict[str, str]] = [
        {
            "Name": "Unit.Character.Hero.Default",
            "CharacterTag": '(TagName="Unit.Character.Hero.Default")',
            "CharacterID": "140501",
            "DisplayName": "无名剑修",
            "bIsHero": "True",
            "bIsBoss": "False",
            "Quality": "5",
            "SpineTag": '(TagName="Unit.Spine.Character.Friendly")',
            "Attributes": hero_attrs,
            "NormalAttackTrickTag": f'(TagName="{NORMAL_ATTACK_TRICK_TAG}")',
            "ActiveTrickTag": f'(TagName="{HERO_DEFAULT_ACTIVE_TAG}")',
            "OccultismTags": "()",
            "DefaultPetTag": '(TagName="Unit.Pet.111001")',
            "PortraitPath": "Art/frames/players/140501/idle/0000.png",
            "VisualScale": "1.0",
        }
    ]

    for mid, hint, appearance_id, is_boss, quality, default_pet, active_tag, occ_tags, stats in CURATED_MONSTERS:
        atk, dfn, hp, spd, crit, combo, dodge, counter, stun = stats
        char_tag = f"Unit.Character.Boss.{mid}" if is_boss else f"Unit.Character.Monster.{mid}"
        display_name = word_map.get(f"Moster_Name-{mid}") or hint
        attrs = (
            f"(Attack={atk:.1f},Defense={dfn:.1f},MaxHp={hp:.1f},Speed={spd:.1f},MaxEnergy=10000.0,"
            f"Crit={crit:.1f},Combo={combo:.1f},Dodge={dodge:.1f},Counter={counter:.1f},Stun={stun:.1f},LifeSteal=0.0,"
            f"AntiCrit={300.0 if is_boss else 0.0},AntiCombo=0.0,AntiDodge=0.0,AntiCounter=0.0,AntiStun=0.0,"
            f"AntiLifeSteal=0.0,CritDamageBonus={2500.0 if is_boss else 0.0},CritDamageReduction=0.0,"
            f"FinalBonus=0.0,FinalReduction=0.0,PetDamageBonus=0.0,PetDamageReduction=0.0,HealBonus=0.0)"
        )
        occ_str = "(" + ",".join(f'(TagName="{t}")' for t in occ_tags) + ")" if occ_tags else "()"
        rows.append({
            "Name": char_tag,
            "CharacterTag": f'(TagName="{char_tag}")',
            "CharacterID": str(mid),
            "DisplayName": display_name,
            "bIsHero": "False",
            "bIsBoss": "True" if is_boss else "False",
            "Quality": str(quality),
            "SpineTag": f'(TagName="Unit.Spine.Monster.M{appearance_id}")',
            "Attributes": attrs,
            "NormalAttackTrickTag": f'(TagName="{NORMAL_ATTACK_TRICK_TAG}")',
            "ActiveTrickTag": f'(TagName="{active_tag}")' if active_tag else "",
            "OccultismTags": occ_str,
            "DefaultPetTag": f'(TagName="Unit.Pet.{default_pet}")' if default_pet > 0 else "",
            "PortraitPath": f"Art/icons/monsters/{mid}.png",
            "VisualScale": "1.0",
        })
    return rows


def build_pet_rows(word_map: dict[str, str], pets_db: dict[int, dict]) -> list[dict[str, str]]:
    """Build DT_Pet rows (12 pets with complete icon + Spine) keyed by Unit.Pet.*."""
    rows: list[dict[str, str]] = []
    for pet_id, hint, appearance_id, interval, _stage, _specs in CURATED_PETS:
        db_row = pets_db.get(pet_id, {})
        quality = int(db_row.get("quality") or max(1, (pet_id // 1000) % 10))
        quality = min(5, max(1, quality))
        display_name = word_map.get(f"Pet_Name-{pet_id}") or hint
        pet_tag = f"Unit.Pet.{pet_id}"
        trick_tag = f"Battle.Trick.Pet.{pet_id}"
        active_skill_id = int(db_row.get("activeSkill") or (700000 + pet_id % 100000))
        rows.append({
            "Name": pet_tag,
            "PetTag": f'(TagName="{pet_tag}")',
            "PetID": str(pet_id),
            "DisplayName": display_name,
            "Quality": str(quality),
            "SpineTag": f'(TagName="Unit.Spine.Pet.P{appearance_id}")',
            "BonusAttack": f"{60.0 * quality:.1f}",
            "BonusDefense": f"{25.0 * quality:.1f}",
            "BonusMaxHP": f"{450.0 * quality:.1f}",
            "ActiveTrickTag": f'(TagName="{trick_tag}")',
            "ActionIntervalRounds": str(interval),
            "OccultismTags": "()",
            "ActiveSkillID": str(active_skill_id),
            "PortraitPath": f"Art/icons/pets/{pet_id}.png",
            "VisualScale": "1.0",
        })
    return rows


def build_trick_rows(word_map: dict[str, str], pets_db: dict[int, dict]) -> list[dict[str, str]]:
    """Build DT_Trick rows (3 base + 12 hero active + 12 pet active = 27 rows)."""
    rows: list[dict[str, str]] = [
        {
            "Name": NORMAL_ATTACK_TRICK_TAG,
            "TrickTag": f'(TagName="{NORMAL_ATTACK_TRICK_TAG}")',
            "SkillTag": f'(TagName="{NORMAL_ATTACK_TRICK_TAG}")',
            "SkillID": "10001",
            "DisplayName": "普攻",
            "Description": "基础普通攻击, 命中或闪避均积攒2000点能量",
            "Category": "NormalAttack",
            "AbilityClass": ATTACK_GA_PATH,
            "LuaModulePath": "",
            "TriggerTiming": "ActiveCast",
            "EnergyCost": "0",
            "CooldownRounds": "0",
            "MaxTriggerCount": "0",
            "AnimationSlot": "Attack",
            "DamageMultiplierBps": "10000",
            "IconPath": "",
            "CastEffectTag": "",
            "ProjectileEffectTag": "",
            "HitEffectTag": '(TagName="Battle.Effect.FireHit")',
            "AtomicEffects": f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=10000))',
        },
        {
            "Name": COUNTER_TRICK_TAG,
            "TrickTag": f'(TagName="{COUNTER_TRICK_TAG}")',
            "SkillTag": f'(TagName="{COUNTER_TRICK_TAG}")',
            "SkillID": "10004",
            "DisplayName": "反击",
            "Description": "受击后反击插队, 不充能也不触发二次反击",
            "Category": "Counter",
            "AbilityClass": ATTACK_GA_PATH,
            "LuaModulePath": "",
            "TriggerTiming": "ActiveCast",
            "EnergyCost": "0",
            "CooldownRounds": "0",
            "MaxTriggerCount": "0",
            "AnimationSlot": "Attack",
            "DamageMultiplierBps": "10000",
            "IconPath": "",
            "CastEffectTag": "",
            "ProjectileEffectTag": "",
            "HitEffectTag": '(TagName="Battle.Effect.FireHit")',
            "AtomicEffects": f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},ScaleStat=Attack,MultiplierBps=10000))',
        },
        {
            "Name": DEATH_TRICK_TAG,
            "TrickTag": f'(TagName="{DEATH_TRICK_TAG}")',
            "SkillTag": f'(TagName="{DEATH_TRICK_TAG}")',
            "SkillID": "10005",
            "DisplayName": "身陨",
            "Description": "生命归零时播完死亡动作并触发战斗结算",
            "Category": "Death",
            "AbilityClass": DEATH_GA_PATH,
            "LuaModulePath": "",
            "TriggerTiming": "ActiveCast",
            "EnergyCost": "0",
            "CooldownRounds": "0",
            "MaxTriggerCount": "0",
            "AnimationSlot": "Death",
            "DamageMultiplierBps": "0",
            "IconPath": "",
            "CastEffectTag": "",
            "ProjectileEffectTag": "",
            "HitEffectTag": "",
            "AtomicEffects": "()",
        },
    ]

    for skill_id, trick_tag, name, desc, lua_path, cast_fx, proj_fx, hit_fx, atomic in HERO_ACTIVE_TRICKS:
        rows.append({
            "Name": trick_tag,
            "TrickTag": f'(TagName="{trick_tag}")',
            "SkillTag": f'(TagName="{trick_tag}")',
            "SkillID": str(skill_id),
            "DisplayName": name,
            "Description": desc,
            "Category": "ActiveUlt",
            "AbilityClass": ACTIVE_GA_PATH,
            "LuaModulePath": lua_path,
            "TriggerTiming": "ActiveCast",
            "EnergyCost": "10000",
            "CooldownRounds": "0",
            "MaxTriggerCount": "0",
            "AnimationSlot": "Skill",
            "DamageMultiplierBps": "15000",
            "IconPath": "",
            "CastEffectTag": f'(TagName="{cast_fx}")' if cast_fx else "",
            "ProjectileEffectTag": f'(TagName="{proj_fx}")' if proj_fx else "",
            "HitEffectTag": f'(TagName="{hit_fx}")' if hit_fx else "",
            "AtomicEffects": atomic,
        })

    for pet_id, hint, _app, interval, _stage, specs in CURATED_PETS:
        db_row = pets_db.get(pet_id, {})
        pet_name = word_map.get(f"Pet_Name-{pet_id}") or hint
        raw_skill_id = int(db_row.get("activeSkill") or (700000 + pet_id % 100000))
        skill_name = word_map.get(f"Skills-{raw_skill_id}") or f"{pet_name}绝技"
        trick_tag = f"Battle.Trick.Pet.{pet_id}"
        rows.append({
            "Name": trick_tag,
            "TrickTag": f'(TagName="{trick_tag}")',
            "SkillTag": f'(TagName="{trick_tag}")',
            "SkillID": str(raw_skill_id),
            "DisplayName": f"{pet_name}·{skill_name}",
            "Description": f"每{interval}回合协同主人出手一次",
            "Category": "PetActive",
            "AbilityClass": PET_GA_PATH,
            "LuaModulePath": "",
            "TriggerTiming": "ActiveCast",
            "EnergyCost": "0",
            "CooldownRounds": str(interval),
            "MaxTriggerCount": "0",
            "AnimationSlot": "Skill",
            "DamageMultiplierBps": "10000",
            "IconPath": f"Art/icons/pets/{pet_id}.png",
            "CastEffectTag": '(TagName="Battle.Effect.BlueArray")',
            "ProjectileEffectTag": "",
            "HitEffectTag": '(TagName="Battle.Effect.FireHit")',
            "AtomicEffects": build_pet_atomic_effects(specs),
        })
    return rows


def build_occultism_rows(word_map: dict[str, str], spirits_db: dict[int, dict]) -> list[dict[str, str]]:
    """Build DT_Occultism rows for all 51 icon-backed passive spirits."""
    icon_ids = sorted(int(p.stem) for p in (ICONS_DIR / "occultisms").glob("*.png") if p.stem.isdigit())
    timings = [
        "OnBattleStart",
        "OnRoundStart",
        "OnBeforeAttack",
        "OnHit",
        "OnCrit",
        "OnDodge",
        "OnDamaged",
        "OnHpBelowThreshold",
    ]
    rows: list[dict[str, str]] = []
    for idx, oid in enumerate(icon_ids):
        db_row = spirits_db.get(oid, {})
        quality = min(5, max(1, int(db_row.get("quality") or ((oid // 1000) % 10))))
        display_name = word_map.get(f"Spirit_Name-{oid}") or word_map.get(f"Moster_Name-{oid}") or f"秘术{oid}"
        occ_tag = f"Battle.Occultism.{oid}"
        timing = timings[idx % len(timings)]
        buff_id = 9301 + idx
        scale = 400 + quality * 200  # 600..1400 bps
        max_trig = "1" if timing in ("OnBattleStart", "OnHpBelowThreshold") else "0"

        if timing == "OnBattleStart":
            desc = f"开战时提升自身{scale // 100}%攻击与{scale // 200}%速度(常驻)"
            atomic = (
                f'((EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,'
                f'BuffId={buff_id},StatTag=(TagName="Battle.Stat.Attack"),ModifierOp=AddPercentBps,'
                f'Magnitude={scale},Duration=999,TickTiming=RoundStart),'
                f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,'
                f'BuffId={buff_id + 200},StatTag=(TagName="Battle.Stat.Speed"),ModifierOp=AddPercentBps,'
                f'Magnitude={scale // 2},Duration=999,TickTiming=RoundStart))'
            )
        elif timing == "OnRoundStart":
            desc = f"每回合开始恢复{quality * 2}%最大生命并叠加{quality * 2}%暴击(最多5层)"
            atomic = (
                f'((EffectType=Heal,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,'
                f'ScaleStat=SelfMaxHp,MultiplierBps={quality * 200}),'
                f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,'
                f'BuffId={buff_id},StatTag=(TagName="Battle.Stat.Crit"),ModifierOp=AddPercentBps,'
                f'Magnitude={quality * 200},Duration=999,TickTiming=RoundStart,MaxStacks=5,RefreshPolicy=StackAndRefresh))'
            )
        elif timing == "OnBeforeAttack":
            desc = f"出手前提升自身{scale // 100}%连击与暴击(持续1回合)"
            atomic = (
                f'((EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,'
                f'BuffId={buff_id},StatTag=(TagName="Battle.Stat.Combo"),ModifierOp=AddPercentBps,'
                f'Magnitude={scale},Duration=1,TickTiming=RoundStart))'
            )
        elif timing == "OnHit":
            desc = f"攻击命中后附加2回合灼烧(每回合{quality * 15}%攻击)并削弱目标防御"
            atomic = (
                f'((EffectType=ApplyDot,GameplayEffectClass={HEAL_SHIELD_GE_PATH},BuffId={buff_id},'
                f'StateTag=(TagName="Battle.State.Burn"),ScaleStat=Attack,MultiplierBps={quality * 1500},'
                f'Duration=2,TickTiming=RoundStart,MaxStacks=3,RefreshPolicy=StackAndRefresh,DotKind=Damage))'
            )
        elif timing == "OnCrit":
            desc = f"暴击时恢复{quality * 3}%最大生命并回复{500 + quality * 200}点能量"
            atomic = (
                f'((EffectType=Heal,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,'
                f'ScaleStat=SelfMaxHp,MultiplierBps={quality * 300}),'
                f'(EffectType=ModifyEnergy,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,'
                f'FlatValue={500 + quality * 200}.0))'
            )
        elif timing == "OnDodge":
            desc = f"闪避成功后获得{quality * 4}%最大生命护盾并回复{800 + quality * 200}点能量"
            atomic = (
                f'((EffectType=AddShield,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,'
                f'ScaleStat=SelfMaxHp,MultiplierBps={quality * 400}),'
                f'(EffectType=ModifyEnergy,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,'
                f'FlatValue={800 + quality * 200}.0))'
            )
        elif timing == "OnDamaged":
            desc = f"受击后提升自身{scale // 100}%防御与抗暴(持续2回合)"
            atomic = (
                f'((EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,'
                f'BuffId={buff_id},StatTag=(TagName="Battle.Stat.Defense"),ModifierOp=AddPercentBps,'
                f'Magnitude={scale},Duration=2,TickTiming=RoundStart))'
            )
        else:
            desc = f"气血首次低于40%时获得{10 + quality * 4}%护盾并狂暴加攻{scale // 100}%"
            atomic = (
                f'((EffectType=AddShield,GameplayEffectClass={HEAL_SHIELD_GE_PATH},bAffectEnemySide=False,'
                f'Condition=SelfHpBelowPct,ConditionThresholdPercent=0.40,ScaleStat=SelfMaxHp,MultiplierBps={1000 + quality * 400}),'
                f'(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},bAffectEnemySide=False,'
                f'Condition=SelfHpBelowPct,ConditionThresholdPercent=0.40,BuffId={buff_id},'
                f'StatTag=(TagName="Battle.Stat.Attack"),ModifierOp=AddPercentBps,Magnitude={scale},Duration=999,TickTiming=RoundStart))'
            )

        rows.append({
            "Name": occ_tag,
            "OccultismTag": f'(TagName="{occ_tag}")',
            "SkillTag": f'(TagName="{occ_tag}")',
            "SkillID": str(oid),
            "Quality": str(quality),
            "DisplayName": display_name,
            "Description": desc,
            "Category": "PassiveTrigger",
            "AbilityClass": PASSIVE_GA_PATH,
            "LuaModulePath": "",
            "TriggerTiming": timing,
            "EnergyCost": "0",
            "CooldownRounds": "0",
            "MaxTriggerCount": max_trig,
            "AnimationSlot": "Skill",
            "DamageMultiplierBps": "0",
            "IconPath": f"Art/icons/occultisms/{oid}.png",
            "CastEffectTag": "",
            "ProjectileEffectTag": "",
            "HitEffectTag": "",
            "AtomicEffects": atomic,
        })
    return rows


def build_effect_rows() -> list[dict[str, str]]:
    """Build DT_BattleEffect rows keyed by Battle.Effect.*."""
    rows: list[dict[str, str]] = []
    for effect_id, effect_tag, effect_key, attach_type, move_speed in CURATED_EFFECTS:
        rows.append({
            "Name": effect_tag,
            "EffectTag": f'(TagName="{effect_tag}")',
            "EffectID": str(effect_id),
            "EffectKey": effect_key,
            "SpineTag": f'(TagName="Unit.Spine.Effect.{effect_key}")',
            "AttachType": attach_type,
            "Offset": "(X=0.0,Y=0.0)",
            "Scale": "1.0",
            "MoveSpeed": str(move_speed),
            "AnimationName": "idle",
            "DurationSeconds": "2.0",
        })
    return rows


def write_csv(path: Path, columns: list[str], rows: list[dict[str, str]]) -> None:
    """Write a UE DataTable CSV with Name as the RowName key column."""
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        writer = csv.DictWriter(handle, fieldnames=["Name"] + columns, extrasaction="ignore")
        writer.writeheader()
        for row in rows:
            writer.writerow(row)
    print(f"[CSV] {path.name} rows={len(rows)}")


def update_gameplay_tags(occ_rows: list[dict[str, str]]) -> None:
    """Rewrite battle data tags in DefaultGameplayTags.ini cleanly for the 5-table schema."""
    if not TAGS_INI.exists():
        print(f"[WARN] missing {TAGS_INI}")
        return

    lines = TAGS_INI.read_text(encoding="utf-8-sig").splitlines()
    # Keep non-obsolete lines; strip old Battle.Skill.* and Battle.Action.* tags that migrated to Battle.Trick.*/Battle.Occultism.*
    obsolete_prefixes = ('Tag="Battle.Skill.', 'Tag="Battle.Action.')
    kept = [ln for ln in lines if not any(prefix in ln for prefix in obsolete_prefixes)]

    required: list[str] = [
        "Battle.Trick.Normal",
        NORMAL_ATTACK_TRICK_TAG,
        "Battle.Trick.Active",
        "Battle.Trick.Active.Default",
        "Battle.Trick.Counter",
        COUNTER_TRICK_TAG,
        "Battle.Trick.Death",
        DEATH_TRICK_TAG,
        "Battle.Trick.Pet",
        "Battle.Trick.Pet.Default",
        "Battle.Occultism",
        "Battle.Effect",
        "Unit.Character",
        "Unit.Character.Hero.Default",
        "Unit.Pet",
    ]
    for _sid, trick_tag, *_rest in HERO_ACTIVE_TRICKS:
        required.append(trick_tag)
    for pet_id, _hint, appearance_id, *_rest in CURATED_PETS:
        required.append(f"Unit.Pet.{pet_id}")
        required.append(f"Battle.Trick.Pet.{pet_id}")
        required.append(f"Unit.Spine.Pet.P{appearance_id}")
    for mid, _hint, appearance_id, is_boss, *_rest in CURATED_MONSTERS:
        required.append(f"Unit.Character.Boss.{mid}" if is_boss else f"Unit.Character.Monster.{mid}")
        required.append(f"Unit.Spine.Monster.M{appearance_id}")
    for occ in occ_rows:
        required.append(occ["Name"])
    for _eid, effect_tag, effect_key, *_rest in CURATED_EFFECTS:
        required.append(effect_tag)
        required.append(f"Unit.Spine.Effect.{effect_key}")

    existing_text = "\n".join(kept)
    added = 0
    for tag in sorted(set(required)):
        if f'Tag="{tag}"' in existing_text:
            continue
        kept.append(f'+GameplayTagList=(Tag="{tag}",DevComment="5-table battle tag")')
        added += 1

    TAGS_INI.write_text("\n".join(kept) + "\n", encoding="utf-8")
    print(f"[TAGS] updated DefaultGameplayTags.ini added={added}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate 5 normalized battle tables from XDDQ and repo icons")
    parser.add_argument("--pack-dir", default=str(DEFAULT_PACK_DIR), help="Path to read-only XDDQ archive")
    parser.add_argument("--skip-spine", action="store_true", help="Skip staging Spine 4.3 files")
    args = parser.parse_args()

    pack_dir = Path(args.pack_dir).resolve()
    if not pack_dir.exists():
        print(f"[FAIL] pack directory not found: {pack_dir}")
        return 2

    word_map = load_word_map(pack_dir)
    pets_db = load_table_by_id(pack_dir, "PetsDB.json")
    spirits_db = load_table_by_id(pack_dir, "SpiritsDB.json")
    print(f"[INFO] word_map={len(word_map)} pets_db={len(pets_db)} spirits_db={len(spirits_db)}")

    if not args.skip_spine:
        staged = stage_cdn_pet_spines(pack_dir)
        print(f"[INFO] staged_new_spines={staged}")

    char_rows = build_character_rows(word_map)
    pet_rows = build_pet_rows(word_map, pets_db)
    trick_rows = build_trick_rows(word_map, pets_db)
    occ_rows = build_occultism_rows(word_map, spirits_db)
    fx_rows = build_effect_rows()

    write_csv(CSV_OUTPUT / "DT_Character_Import.csv",
              ["CharacterTag", "CharacterID", "DisplayName", "bIsHero", "bIsBoss", "Quality", "SpineTag",
               "Attributes", "NormalAttackTrickTag", "ActiveTrickTag", "OccultismTags", "DefaultPetTag",
               "PortraitPath", "VisualScale"],
              char_rows)
    write_csv(CSV_OUTPUT / "DT_Pet_Import.csv",
              ["PetTag", "PetID", "DisplayName", "Quality", "SpineTag", "BonusAttack", "BonusDefense",
               "BonusMaxHP", "ActiveTrickTag", "ActionIntervalRounds", "OccultismTags", "ActiveSkillID",
               "PortraitPath", "VisualScale"],
              pet_rows)
    write_csv(CSV_OUTPUT / "DT_Trick_Import.csv",
              ["TrickTag", "SkillTag", "SkillID", "DisplayName", "Description", "Category", "AbilityClass",
               "LuaModulePath", "TriggerTiming", "EnergyCost", "CooldownRounds", "MaxTriggerCount",
               "AnimationSlot", "DamageMultiplierBps", "IconPath", "CastEffectTag", "ProjectileEffectTag",
               "HitEffectTag", "AtomicEffects"],
              trick_rows)
    write_csv(CSV_OUTPUT / "DT_Occultism_Import.csv",
              ["OccultismTag", "SkillTag", "SkillID", "Quality", "DisplayName", "Description", "Category",
               "AbilityClass", "LuaModulePath", "TriggerTiming", "EnergyCost", "CooldownRounds",
               "MaxTriggerCount", "AnimationSlot", "DamageMultiplierBps", "IconPath", "CastEffectTag",
               "ProjectileEffectTag", "HitEffectTag", "AtomicEffects"],
              occ_rows)
    write_csv(CSV_OUTPUT / "DT_BattleEffect_Import.csv",
              ["EffectTag", "EffectID", "EffectKey", "SpineTag", "AttachType", "Offset", "Scale",
               "MoveSpeed", "AnimationName", "DurationSeconds"],
              fx_rows)

    update_gameplay_tags(occ_rows)
    print("[DONE] 5-table CSVs, tags, and Spine 4.3 staging ready for -ImportBattlePack")
    return 0


if __name__ == "__main__":
    sys.exit(main())
