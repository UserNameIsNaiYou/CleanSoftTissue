#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Import the external xddq monster/effect pack into the project battle tables.

The pack directory must be passed with --pack-dir, no machine path is hardcoded.
Outputs:
  1. Spine 4.3 assets staged under Game/Saved/ImportStaging/spine43/<category>/
  2. Four normalized CSV tables under Game/Config/Csv/
  3. Extra gameplay tags appended to Game/Config/DefaultGameplayTags.ini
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
CACHE_DIR = GAME_DIR / "Saved" / "ImportStaging"
SPINE38_STAGING = CACHE_DIR / "spine38"
SPINE43_OUTPUT = CACHE_DIR / "spine43"
CSV_OUTPUT = GAME_DIR / "Config" / "Csv"
TAGS_INI = GAME_DIR / "Config" / "DefaultGameplayTags.ini"
CONVERTER = SCRIPT_DIR / "convert_spine38_to_43.py"

# Curated starter pets: pet id, display hint, appearance id, interval rounds, atomic effects
STARTER_PETS = [
    (111001, "灵狐", "1110010", 3, [("DirectDamage", 10000, 6000), ("ApplyStatBuff", 10000, 2000)]),
    (111003, "山猿", "1110030", 4, [("DirectDamage", 10000, 3700), ("ApplyControl", 10000, 0)]),
    (112002, "封豨", "1120020", 4, [("DirectDamage", 10000, 9000), ("ApplyStatBuffEnemy", 10000, -2000)]),
    (112005, "蜂翁", "1120050", 1, [("DirectDamage", 10000, 3000)]),
    (113001, "白泽", "1130010", 3, [("DirectDamage", 10000, 9000), ("ApplyStatBuffCrit", 10000, 2000)]),
    (113006, "狌狌", "1130060", 3, [("Heal", 10000, 7500), ("ApplyStatBuffSpeed", 10000, 1000)]),
    (114001, "应龙", "1140010", 5, [("DirectDamage", 10000, 35000)]),
    (114004, "九尾狐", "1140040", 2, [("DirectDamage", 10000, 10000), ("ApplyStatBuffEnemyDefense", 10000, -4000)]),
    (115001, "青龙", "1150010", 1, [("DirectDamage", 10000, 6000), ("ApplyStatBuffCritStack", 999, 1000)]),
    (115003, "朱雀", "1150030", 2, [("DirectDamageConditional", 10000, 12000)]),
]

# Curated starter monsters: monster id, display hint, appearance id, boss flag, default pet id
STARTER_MONSTERS = [
    (100001, "黑翅狂鸟", "1000090", False, 0),
    (100002, "猪哥", "1000020", False, 0),
    (100003, "符灵笤帚", "1000030", False, 0),
    (100004, "菜市妖猫", "1000040", False, 0),
    (100005, "天蝎座", "1000050", False, 0),
    (100006, "血蜈蚣", "1000060", False, 0),
    (100007, "黄耳", "1000070", False, 0),
    (100008, "沙罗慢蛇", "1000080", False, 0),
    (100010, "往生无路", "1000100", False, 0),
    (100009, "黑翅狂鸟精英", "1000090", False, 112005),
    (101001, "镇双山", "1010010", True, 113001),
    (101002, "千针坊主", "1010020", True, 111003),
    (101003, "丝夫人", "1010030", True, 114004),
    (101004, "沙坡狼王", "1010040", True, 112002),
    (101005, "镇岳罗刹", "1010050", True, 115001),
]

# Curated starter battle effects: effect id, key, pack source stem, attach type, move speed
STARTER_EFFECTS = [
    (101, "fx_fireball", "bodyTrial_fireball_skeleton", "Projectile", 900.0),
    (102, "fx_ghost_bullet", "bodyTrial_ghostBullet_skeleton", "Projectile", 800.0),
    (201, "fx_fire_hit", "bodyTrial_fireBeAtk_skeleton", "Target", 0.0),
    (202, "fx_black_hit", "bodyTrial_blackPower_skeleton", "Target", 0.0),
    (301, "fx_magic_shield", "bodyTrial_magicShield_skeleton", "BuffLoop", 0.0),
    (302, "fx_red_shield", "bodyTrial_redShield_skeleton", "BuffLoop", 0.0),
    (303, "fx_ghost_buff", "bodyTrial_ghostBuff_skeleton", "BuffLoop", 0.0),
    (304, "fx_blue_array", "bodyTrial_blueFaZhen_skeleton", "Caster", 0.0),
    (305, "fx_red_array", "bodyTrial_redFaZhen_skeleton", "Caster", 0.0),
    (306, "fx_absorb_line", "bodyTrial_absorbLine_skeleton", "Projectile", 700.0),
]

ATTACK_SKILL_ID = 10001
BOSS_ULT_SKILL_ID = 10002
OPENING_BUFF_SKILL_ID = 10003

ATTACK_SKILL_TAG = "Battle.Skill.Normal.Default"
BOSS_ULT_SKILL_TAG = "Battle.Skill.Active.Default"
OPENING_BUFF_SKILL_TAG = "Battle.Skill.Passive.10003"

DAMAGE_GE_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleDamageGE"
HEAL_SHIELD_GE_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleHealShieldGE"
BUFF_STAT_GE_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleBuffStatGE"
ATTACK_GA_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleAttackGA"
ACTIVE_GA_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattleActiveSkillGA"
PET_GA_PATH = "/Script/CleanSoftTissue.CleanSoftTissueBattlePetActionGA"


def decode_word(text: str) -> str:
    """Decode a LanguageWordDB string with the pack XOR key."""
    decoded = []
    for char in text:
        code = ord(char)
        decoded.append(chr(code ^ XOR_KEY) if code >= XOR_KEY else char)
    return "".join(decoded)


def load_name_map(config_dir: Path) -> dict[str, str]:
    """Build the decoded key to text map from LanguageWordDB.json."""
    path = config_dir / "LanguageWordDB.json"
    if not path.exists():
        return {}

    raw = json.loads(path.read_text(encoding="utf-8"))
    rows = raw.get("LanguageWordDB", []) if isinstance(raw, dict) else raw
    name_map: dict[str, str] = {}
    for row in rows:
        if not isinstance(row, list) or len(row) < 2:
            continue
        key = row[0]
        value = row[1]
        if isinstance(key, str) and isinstance(value, str):
            name_map[key] = decode_word(value)
    return name_map


def resolve_name(name_map: dict[str, str], key: str, fallback: str) -> str:
    """Resolve a display name from the word table, falling back to the curated hint."""
    return name_map.get(key) or fallback


def sanitize_tag_segment(text: str) -> str:
    """Turn an asset key into a gameplay tag segment."""
    return re.sub(r"[^0-9A-Za-z_]", "_", text)


def run_converter(staging_dir: Path, out_dir: Path, asset_name: str, profile: str) -> bool:
    """Run the Spine 3.8 to 4.3 converter with one normalization profile."""
    result = subprocess.run(
        [sys.executable, str(CONVERTER), "--source", str(staging_dir),
         "--out-dir", str(out_dir), "--name", asset_name, "--profile", profile],
        check=False, capture_output=True, text=True,
    )
    if result.returncode != 0:
        print(f"[FAIL] {asset_name}: {result.stderr.strip()[:200]}")
        return False
    for line in result.stdout.splitlines():
        if line.startswith(("NORMALIZED", "CONVERTED")):
            print(f"  {line}")
    return True


def stage_and_convert(category: str, asset_name: str, source_files: dict[str, Path],
                      profile: str) -> bool:
    """Stage one Spine 3.8 asset triple and convert it to Spine 4.3."""
    staging_dir = SPINE38_STAGING / asset_name
    if staging_dir.exists():
        shutil.rmtree(staging_dir)
    staging_dir.mkdir(parents=True, exist_ok=True)

    targets = {"skel": "skeleton.bin", "atlas": "skeleton.atlas", "png": "skeleton.png"}
    for suffix, target_name in targets.items():
        source = source_files.get(suffix)
        if not source or not source.exists():
            print(f"[SKIP] {asset_name}: missing .{suffix}")
            return False
        shutil.copy2(source, staging_dir / target_name)

    out_dir = SPINE43_OUTPUT / category
    if not run_converter(staging_dir, out_dir, asset_name, profile):
        return False
    print(f"[OK] {asset_name} -> {out_dir.name}")
    return True


def stage_player_from_pack(pack_path: Path, player_id: str, asset_name: str) -> bool:
    """Stage one player skeleton from the player pack (zip or extracted folder) and convert it."""
    members = {suffix: f"player_spine2/{player_id}.{suffix}" for suffix in ("skel", "atlas", "png")}
    staging_dir = SPINE38_STAGING / asset_name
    if staging_dir.exists():
        shutil.rmtree(staging_dir)
    staging_dir.mkdir(parents=True, exist_ok=True)

    targets = {"skel": "skeleton.bin", "atlas": "skeleton.atlas", "png": "skeleton.png"}
    if pack_path.is_file():
        import zipfile
        with zipfile.ZipFile(pack_path) as archive:
            names = set(archive.namelist())
            for suffix, target_name in targets.items():
                member = members[suffix]
                if member not in names:
                    print(f"[SKIP] {asset_name}: missing {member} in {pack_path.name}")
                    return False
                (staging_dir / target_name).write_bytes(archive.read(member))
    else:
        source_root = pack_path / "player_spine2" if (pack_path / "player_spine2").exists() else pack_path
        for suffix, target_name in targets.items():
            source = source_root / f"{player_id}.{suffix}"
            if not source.exists():
                print(f"[SKIP] {asset_name}: missing {source}")
                return False
            shutil.copy2(source, staging_dir / target_name)

    out_dir = SPINE43_OUTPUT / "players"
    if not run_converter(staging_dir, out_dir, asset_name, "character"):
        return False
    print(f"[OK] {asset_name} -> {out_dir.name}")
    return True


def find_spine_triplet(folder: Path, stem: str) -> dict[str, Path]:
    """Collect the .skel/.atlas/.png triple for a stem inside one folder."""
    return {
        "skel": folder / f"{stem}.skel",
        "atlas": folder / f"{stem}.atlas",
        "png": folder / f"{stem}.png",
    }


def build_skill_rows() -> list[dict[str, str]]:
    """Build the curated DT_Skill rows keyed by SkillTag with explicit GA and GE classes."""
    rows: list[dict[str, str]] = [
        {
            "Name": ATTACK_SKILL_TAG, "SkillID": str(ATTACK_SKILL_ID),
            "SkillTag": f'(TagName="{ATTACK_SKILL_TAG}")',
            "AbilityClass": ATTACK_GA_PATH,
            "DisplayName": "普攻",
            "Category": "NormalAttack", "TriggerTiming": "ActiveCast", "EnergyCost": "0",
            "CooldownRounds": "0", "MaxTriggerCount": "0", "AnimationSlot": "Attack",
            "AtomicEffects": (
                f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},'
                f'ScaleStat=Attack,MultiplierBps=10000))'
            ),
        },
        {
            "Name": BOSS_ULT_SKILL_TAG, "SkillID": str(BOSS_ULT_SKILL_ID),
            "SkillTag": f'(TagName="{BOSS_ULT_SKILL_TAG}")',
            "AbilityClass": ACTIVE_GA_PATH,
            "DisplayName": "重击",
            "Category": "ActiveUlt", "TriggerTiming": "ActiveCast", "EnergyCost": "10000",
            "CooldownRounds": "0", "MaxTriggerCount": "0", "AnimationSlot": "Skill",
            "AtomicEffects": (
                f'((EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},'
                f'ScaleStat=Attack,MultiplierBps=16000))'
            ),
        },
        {
            "Name": OPENING_BUFF_SKILL_TAG, "SkillID": str(OPENING_BUFF_SKILL_ID),
            "SkillTag": f'(TagName="{OPENING_BUFF_SKILL_TAG}")',
            "AbilityClass": "None",
            "DisplayName": "开场增益",
            "Category": "PassiveTrigger", "TriggerTiming": "OnBattleStart", "EnergyCost": "0",
            "CooldownRounds": "0", "MaxTriggerCount": "1", "AnimationSlot": "Skill",
            "AtomicEffects": (
                f'((EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},'
                f'bAffectEnemySide=False,BuffId=7001,StatTag=(TagName="Battle.Stat.Attack"),'
                f'ModifierOp=AddPercentBps,Magnitude=1000,Duration=999,TickTiming=RoundStart))'
            ),
        },
    ]

    for pet_id, _hint, _appearance, _interval, effect_specs in STARTER_PETS:
        skill_id = pet_skill_id(pet_id)
        skill_tag = f"Battle.Skill.Pet.{skill_id}"
        rows.append({
            "Name": skill_tag, "SkillID": str(skill_id),
            "SkillTag": f'(TagName="{skill_tag}")',
            "AbilityClass": PET_GA_PATH,
            "DisplayName": f"pet_{pet_id}",
            "Category": "PetActive", "TriggerTiming": "ActiveCast", "EnergyCost": "0",
            "CooldownRounds": "0", "MaxTriggerCount": "0", "AnimationSlot": "Skill",
            "AtomicEffects": build_atomic_effects(effect_specs),
        })
    return rows


def pet_skill_id(pet_id: int) -> int:
    """Stable skill id for one starter pet active."""
    return 600000 + (pet_id % 1000) + (pet_id // 1000) * 1000


def build_atomic_effects(effect_specs: list[tuple]) -> str:
    """Translate the curated effect list into UE inline struct syntax with explicit GE classes."""
    parts: list[str] = []
    for spec in effect_specs:
        kind = spec[0]
        magnitude = spec[2]
        if kind == "DirectDamage":
            parts.append(
                f"(EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},"
                f"ScaleStat=OwnerAttack,MultiplierBps={magnitude},bIsPetDamage=True)"
            )
        elif kind == "Heal":
            parts.append(
                f"(EffectType=Heal,GameplayEffectClass={HEAL_SHIELD_GE_PATH},"
                f"ScaleStat=OwnerAttack,MultiplierBps={magnitude},bAffectEnemySide=False)"
            )
        elif kind == "ApplyControl":
            parts.append(
                f"(EffectType=ApplyControl,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'BuffId=8101,StateTag=(TagName="Battle.State.Stunned"),Duration=1,TickTiming=OwnerAction)'
            )
        elif kind == "ApplyStatBuff":
            parts.append(
                f"(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'bAffectEnemySide=False,BuffId=7101,StatTag=(TagName="Battle.Stat.Attack"),'
                f"ModifierOp=AddPercentBps,Magnitude={magnitude},Duration=1,TickTiming=RoundStart)"
            )
        elif kind == "ApplyStatBuffEnemy":
            parts.append(
                f"(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'BuffId=7102,StatTag=(TagName="Battle.Stat.Attack"),'
                f"ModifierOp=AddPercentBps,Magnitude={magnitude},Duration=1,TickTiming=RoundStart)"
            )
        elif kind == "ApplyStatBuffEnemyDefense":
            parts.append(
                f"(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'BuffId=7103,StatTag=(TagName="Battle.Stat.Defense"),'
                f"ModifierOp=AddPercentBps,Magnitude={magnitude},Duration=1,TickTiming=RoundStart)"
            )
        elif kind == "ApplyStatBuffCrit":
            parts.append(
                f"(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'bAffectEnemySide=False,BuffId=7104,StatTag=(TagName="Battle.Stat.Crit"),'
                f"ModifierOp=AddPercentBps,Magnitude={magnitude},Duration=1,TickTiming=RoundStart)"
            )
        elif kind == "ApplyStatBuffCritStack":
            parts.append(
                f"(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'bAffectEnemySide=False,BuffId=7105,StatTag=(TagName="Battle.Stat.Crit"),'
                f"ModifierOp=AddPercentBps,Magnitude={magnitude},Duration=999,TickTiming=RoundStart,"
                f"MaxStacks=5,RefreshPolicy=StackAndRefresh)"
            )
        elif kind == "ApplyStatBuffSpeed":
            parts.append(
                f"(EffectType=ApplyStatBuff,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'bAffectEnemySide=False,BuffId=7106,StatTag=(TagName="Battle.Stat.Speed"),'
                f"ModifierOp=AddPercentBps,Magnitude={magnitude},Duration=1,TickTiming=RoundStart)"
            )
        elif kind == "DirectDamageConditional":
            parts.append(
                f"(EffectType=DirectDamage,GameplayEffectClass={DAMAGE_GE_PATH},"
                f'ScaleStat=OwnerAttack,MultiplierBps=12000,ConditionalBonusBps=6000,'
                f'Condition=TargetHasTag,ConditionTag=(TagName="Battle.State.Stunned"),bIsPetDamage=True)'
            )
            parts.append(
                f"(EffectType=ApplyControl,GameplayEffectClass={BUFF_STAT_GE_PATH},"
                f'BuffId=8101,StateTag=(TagName="Battle.State.Stunned"),Duration=1,'
                f"TickTiming=OwnerAction,bExtendDurationIfPresent=True)"
            )
    return "(" + ",".join(parts) + ")" if parts else "()"


def write_csv(path: Path, columns: list[str], rows: list[dict[str, str]]) -> None:
    """Write one UE DataTable CSV with a Name column as the row key."""
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        writer = csv.DictWriter(handle, fieldnames=["Name"] + columns, extrasaction="ignore")
        writer.writeheader()
        for row in rows:
            writer.writerow(row)
    print(f"[CSV] {path.name} rows={len(rows)}")


def build_monster_rows(name_map: dict[str, str]) -> list[dict[str, str]]:
    """Build DT_Monster rows for the curated starter list."""
    rows: list[dict[str, str]] = []
    for monster_id, hint, appearance_id, is_boss, default_pet in STARTER_MONSTERS:
        display_name = resolve_name(name_map, f"Moster_Name-{monster_id}", hint)
        rows.append({
            "Name": str(monster_id),
            "MonsterID": str(monster_id),
            "DisplayName": display_name,
            "Quality": "5" if is_boss else "1",
            "bIsBoss": "True" if is_boss else "False",
            "SpineTag": f"Unit.Spine.Monster.M{appearance_id}",
            "PortraitPath": f"Art/icons/monsters/{monster_id}.png",
            "VisualScale": "1.0",
            "Attributes": ("(Attack=1980.0,Defense=1120.0,MaxHp=11200.0,Speed=210.0,MaxEnergy=10000.0,"
                           "Crit=500.0,Combo=300.0,Dodge=300.0,Counter=200.0,Stun=200.0,LifeSteal=0.0,"
                           "AntiCrit=0.0,AntiCombo=0.0,AntiDodge=0.0,AntiCounter=0.0,AntiStun=0.0,"
                           "AntiLifeSteal=0.0,CritDamageBonus=0.0,CritDamageReduction=0.0,FinalBonus=0.0,"
                           "FinalReduction=0.0,PetDamageBonus=0.0,PetDamageReduction=0.0,HealBonus=0.0)"),
            "NormalAttackSkillTag": f'(TagName="{ATTACK_SKILL_TAG}")',
            "ActiveSkillTag": f'(TagName="{BOSS_ULT_SKILL_TAG}")' if is_boss else "",
            "PassiveSkillTags": f'((TagName="{OPENING_BUFF_SKILL_TAG}"))' if is_boss else "()",
            "NormalAttackSkillID": str(ATTACK_SKILL_ID),
            "ActiveSkillID": str(BOSS_ULT_SKILL_ID if is_boss else 0),
            "PassiveSkillIDs": f"({OPENING_BUFF_SKILL_ID})" if is_boss else "()",
            "DefaultPetID": str(default_pet),
        })
    return rows


def build_pet_rows(name_map: dict[str, str]) -> list[dict[str, str]]:
    """Build DT_Pet rows for the curated starter list."""
    rows: list[dict[str, str]] = []
    for pet_id, hint, appearance_id, interval, _specs in STARTER_PETS:
        display_name = resolve_name(name_map, f"Pet_Name-{pet_id}", hint)
        skill_id = pet_skill_id(pet_id)
        rows.append({
            "Name": str(pet_id),
            "PetID": str(pet_id),
            "DisplayName": display_name,
            "Quality": "1",
            "SpineTag": f"Unit.Spine.Pet.P{appearance_id}",
            "PortraitPath": f"Art/icons/pets/{pet_id}.png",
            "VisualScale": "1.0",
            "BonusAttack": "60.0",
            "BonusDefense": "20.0",
            "BonusMaxHP": "400.0",
            "ActiveSkillTag": f'(TagName="Battle.Skill.Pet.{skill_id}")',
            "PassiveSkillTags": "()",
            "ActiveSkillID": str(skill_id),
            "ActionIntervalRounds": str(interval),
            "PassiveSkillIDs": "()",
        })
    return rows


def build_effect_rows() -> list[dict[str, str]]:
    """Build DT_BattleEffect rows for the curated starter list."""
    rows: list[dict[str, str]] = []
    for effect_id, effect_key, _stem, attach_type, move_speed in STARTER_EFFECTS:
        rows.append({
            "Name": str(effect_id),
            "EffectID": str(effect_id),
            "EffectKey": effect_key,
            "SpineTag": f"Unit.Spine.Effect.{sanitize_tag_segment(effect_key)}",
            "AttachType": attach_type,
            "Offset": "(X=0.0,Y=0.0)",
            "Scale": "1.0",
            "MoveSpeed": str(move_speed),
            "AnimationName": "idle",
            "DurationSeconds": "2.0",
        })
    return rows


def append_gameplay_tags() -> None:
    """Append the Spine and Skill tags required by the generated tables, keeping the file idempotent."""
    required: list[str] = [
        ATTACK_SKILL_TAG,
        BOSS_ULT_SKILL_TAG,
        OPENING_BUFF_SKILL_TAG,
    ]
    for _pid, _hint, appearance_id, _interval, _specs in STARTER_PETS:
        required.append(f"Unit.Spine.Pet.P{appearance_id}")
        required.append(f"Battle.Skill.Pet.{pet_skill_id(_pid)}")
    for _mid, _hint, appearance_id, _boss, _pet in STARTER_MONSTERS:
        required.append(f"Unit.Spine.Monster.M{appearance_id}")
    for _eid, effect_key, _stem, _attach, _speed in STARTER_EFFECTS:
        required.append(f"Unit.Spine.Effect.{sanitize_tag_segment(effect_key)}")

    if not TAGS_INI.exists():
        print(f"[WARN] missing tag ini {TAGS_INI}")
        return

    text = TAGS_INI.read_text(encoding="utf-8-sig")
    added = 0
    for tag in sorted(set(required)):
        if f'Tag="{tag}"' in text:
            continue
        text = text.rstrip("\n") + f'\n+GameplayTagList=(Tag="{tag}",DevComment="battle pack auto tag")\n'
        added += 1
    TAGS_INI.write_text(text, encoding="utf-8")
    print(f"[TAGS] appended={added} total_required={len(set(required))}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Import the xddq battle pack into battle tables")
    parser.add_argument("--pack-dir", default="", help="Path to the extracted resource pack")
    parser.add_argument("--player-pack", default="",
                        help="Optional xddq player pack zip or extracted folder for the friendly character")
    parser.add_argument("--player-id", default="144116", help="Player skeleton id inside --player-pack")
    parser.add_argument("--mode", choices=["starter", "all"], default="starter")
    parser.add_argument("--skip-spine", action="store_true", help="Only regenerate tables and tags")
    parser.add_argument("--skip-tables", action="store_true",
                        help="Only convert spine assets, leave the hand-maintained CSV tables untouched")
    args = parser.parse_args()

    name_map: dict[str, str] = {}
    if args.pack_dir:
        pack_dir = Path(args.pack_dir).resolve()
        config_dir = pack_dir / "configs"
        if not config_dir.exists():
            print(f"[FAIL] configs directory not found under {pack_dir}")
            return 2
        name_map = load_name_map(config_dir)
    elif not args.skip_spine:
        print("[FAIL] --pack-dir is required unless --skip-spine is set")
        return 2
    print(f"[INFO] word map size={len(name_map)} mode={args.mode}")

    if not args.skip_spine:
        pack_dir = Path(args.pack_dir).resolve()
        converted = 0
        for _pid, hint, appearance_id, _interval, _specs in STARTER_PETS:
            triple = find_spine_triplet(pack_dir / "pets_spine", f"remotePetsFight_{appearance_id}")
            converted += 1 if stage_and_convert("pets", f"P{appearance_id}", triple, "pet") else 0
        for _mid, hint, appearance_id, _boss, _pet in STARTER_MONSTERS:
            triple = find_spine_triplet(pack_dir / "monsters_spine", appearance_id)
            converted += 1 if stage_and_convert("monsters", f"M{appearance_id}", triple, "monster") else 0
        for _eid, effect_key, stem, _attach, _speed in STARTER_EFFECTS:
            triple = find_spine_triplet(pack_dir / "battle_effect", stem)
            converted += 1 if stage_and_convert("effects", f"E{sanitize_tag_segment(effect_key)}", triple, "effect") else 0
        if args.player_pack:
            converted += 1 if stage_player_from_pack(Path(args.player_pack).resolve(), args.player_id, "Friendly") else 0
        print(f"[INFO] converted={converted}")

    if args.skip_tables:
        print("[SKIP] --skip-tables set, hand-maintained CSV tables are left untouched")
        append_gameplay_tags()
        return 0

    write_csv(CSV_OUTPUT / "DT_Monster_Import.csv",
              ["MonsterID", "DisplayName", "Quality", "bIsBoss", "SpineTag", "PortraitPath", "VisualScale",
               "Attributes", "NormalAttackSkillTag", "ActiveSkillTag", "PassiveSkillTags",
               "NormalAttackSkillID", "ActiveSkillID", "PassiveSkillIDs", "DefaultPetID"],
              build_monster_rows(name_map))
    write_csv(CSV_OUTPUT / "DT_Pet_Import.csv",
              ["PetID", "DisplayName", "Quality", "SpineTag", "PortraitPath", "VisualScale", "BonusAttack",
               "BonusDefense", "BonusMaxHP", "ActiveSkillTag", "PassiveSkillTags",
               "ActiveSkillID", "ActionIntervalRounds", "PassiveSkillIDs"],
              build_pet_rows(name_map))
    write_csv(CSV_OUTPUT / "DT_Skill_Import.csv",
              ["SkillID", "SkillTag", "AbilityClass", "DisplayName", "Category", "TriggerTiming",
               "EnergyCost", "CooldownRounds", "MaxTriggerCount", "AnimationSlot", "AtomicEffects"],
              build_skill_rows())
    write_csv(CSV_OUTPUT / "DT_BattleEffect_Import.csv",
              ["EffectID", "EffectKey", "SpineTag", "AttachType", "Offset", "Scale", "MoveSpeed",
               "AnimationName", "DurationSeconds"],
              build_effect_rows())
    append_gameplay_tags()
    print("[DONE] tables and tags are ready for the -ImportBattlePack commandlet")
    return 0


if __name__ == "__main__":
    sys.exit(main())
