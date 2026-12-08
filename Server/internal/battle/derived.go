package battle

import (
	"fmt"
	"math"

	"cleansofttissue/server/internal/config"
)

// DerivedContext表示派生计算上下文，Phase 2 的空槽乘区、友军数量与召唤继承系数都从这里注入。
type DerivedContext struct {
	EmptySlotCount     int     `json:"empty_slot_count,omitempty"`
	SlotCapacity       int     `json:"slot_capacity,omitempty"`
	AllyCount          int     `json:"ally_count,omitempty"`
	EnemyAllyCount     int     `json:"enemy_ally_count,omitempty"`
	SelfHeroSpeed      float64 `json:"self_hero_speed,omitempty"`
	EnemyHeroSpeed     float64 `json:"enemy_hero_speed,omitempty"`
	InheritFactor      float64 `json:"inherit_factor,omitempty"`
	Phase2StackEnabled bool    `json:"phase2_stack_enabled,omitempty"`
}

// DerivedInput表示一次派生评估的输入，battle与shop共用同一份实现。
// Attributes取“未叠加派生结果”的原始面板，允许受控负值与超10000的溢出值。
type DerivedInput struct {
	DaoBodyTag string                        `json:"dao_body_tag,omitempty"`
	Attributes [config.StatArraySize]float64 `json:"-"`
	Context    DerivedContext                `json:"context,omitempty"`
}

// DerivedMeta表示无法落到单一属性上的派生结果。
type DerivedMeta struct {
	RoundShieldDefensePct        float64 `json:"round_shield_defense_pct,omitempty"`
	DotDamageBps                 float64 `json:"dot_damage_bps,omitempty"`
	BigHitEnergyGain             float64 `json:"big_hit_energy_gain,omitempty"`
	CounterDefenseDamageBps      float64 `json:"counter_defense_damage_bps,omitempty"`
	ForbidSummon                 bool    `json:"forbid_summon,omitempty"`
	MaxUnitsOverride             int     `json:"max_units_override,omitempty"`
	SummonHpInheritBonusBps      float64 `json:"summon_hp_inherit_bonus_bps,omitempty"`
	SummonDefenseInheritBonusBps float64 `json:"summon_defense_inherit_bonus_bps,omitempty"`
	AutoSummonOnRoundStart       bool    `json:"auto_summon_on_round_start,omitempty"`
	UltLockHero                  bool    `json:"ult_lock_hero,omitempty"`
	LianKuiExplodeHpRatioBps     float64 `json:"lian_kui_explode_hp_ratio_bps,omitempty"`
	LianKuiExplodeEnergyGain     float64 `json:"lian_kui_explode_energy_gain,omitempty"`
}

// DerivedBonus表示派生结果：Flat按绝对点/万分比叠加，Pct按原始值百分比叠加。
type DerivedBonus struct {
	Flat [config.StatArraySize]float64 `json:"-"`
	Pct  [config.StatArraySize]float64 `json:"-"`
	Meta DerivedMeta                   `json:"meta,omitempty"`
	// StatOverrides表示硬性锁定值（如闪避锁0、治疗加成固定），优先于一切叠加。
	StatOverrides map[config.StatKind]float64 `json:"stat_overrides,omitempty"`
}

// daoBodyRule表示一个道体的派生规则参数表，新增道体只需加一行。
type daoBodyRule struct {
	Tag string

	//万兽真君：防御转灵宠增伤与回合护盾，代价攻击下降；Phase 2追加召唤继承与每回合自动召唤护卫灵傀
	PetDamagePerDefenseBps      float64
	PetDamageCapBps             float64
	AttackPenaltyBps            float64
	RoundShieldDefensePct       float64
	SummonHpPerDefenseBps       float64
	SummonHpCapBps              float64
	SummonDefensePerDefenseBps  float64
	AutoSummonOnRoundStart      bool

	//绝影剑尊：速度差转暴击，暴击溢出转爆伤，代价最大生命下降；Phase 2追加大招斩首与上限3单位
	CritPerSpeedBps         float64
	CritCapBps              float64
	CritOverflowRatio       float64
	CritDamageCapBps        float64
	MaxHpPenaltyBps         float64
	Phase2MaxUnitsOverride  int
	Phase2UltLockHero       bool

	//炼傀魔尊：最大生命转DoT增伤，大额掉血回能，代价闪避锁0与治疗下降；Phase 2追加从属阵亡/溢出爆破与回能
	DotPerMaxHpBps           float64
	DotCapBps                float64
	BigHitEnergyGain         float64
	HealBonusOverride        *float64
	DodgeOverride            *float64
	LianKuiExplodeHpRatioBps float64
	LianKuiExplodeEnergyGain float64

	//无垢剑体：空槽乘区、防御转反击与反击真伤，代价禁止战内召唤
	FinalDamagePerEmptySlotBps    float64
	FinalReductionPerEmptySlotBps float64
	CounterPerDefenseBps          float64
	CounterCapBps                 float64
	CounterDefenseDamageBps       float64
	ForbidSummon                  bool
	MaxUnitsOverride              int
}

// floatPointer返回只读浮点指针，用于规则表里的可选覆盖项。
func floatPointer(value float64) *float64 {
	return &value
}

// daoBodyRules是4大道体的派生参数表，数值与Plan_SchemeD_CombatOverhaul保持一致。
var daoBodyRules = map[string]daoBodyRule{
	"DaoBody.WanShou": {
		PetDamagePerDefenseBps:     3.5,
		PetDamageCapBps:            14000,
		AttackPenaltyBps:           -2500,
		RoundShieldDefensePct:      1.2,
		SummonHpPerDefenseBps:      4.0,
		SummonHpCapBps:             16000,
		SummonDefensePerDefenseBps: 5.0,
		AutoSummonOnRoundStart:     true,
	},
	"DaoBody.JueYing": {
		CritPerSpeedBps:        25,
		CritCapBps:             6000,
		CritOverflowRatio:      1.5,
		CritDamageCapBps:       12000,
		MaxHpPenaltyBps:        -1500,
		Phase2MaxUnitsOverride: 3,
		Phase2UltLockHero:      true,
	},
	"DaoBody.LianKui": {
		DotPerMaxHpBps:           1.2,
		DotCapBps:                18000,
		BigHitEnergyGain:         600,
		HealBonusOverride:        floatPointer(-4000),
		DodgeOverride:            floatPointer(0),
		LianKuiExplodeHpRatioBps: 3000,
		LianKuiExplodeEnergyGain: 1500,
	},
	"DaoBody.WuGou": {
		FinalDamagePerEmptySlotBps:    1200,
		FinalReductionPerEmptySlotBps: 900,
		CounterPerDefenseBps:          1.8,
		CounterCapBps:                 5000,
		CounterDefenseDamageBps:       7500,
		ForbidSummon:                  true,
	},
}

// DaoBodyTags返回全部已支持的道体标签，供配置校验与前端选卡使用。
func DaoBodyTags() []string {
	tags := make([]string, 0, len(daoBodyRules))
	for tag := range daoBodyRules {
		tags = append(tags, tag)
	}
	return tags
}

// IsKnownDaoBody判断道体标签是否已实现。
func IsKnownDaoBody(tag string) bool {
	if tag == "" {
		return true
	}
	_, ok := daoBodyRules[tag]
	return ok
}

// EvaluateDerived按道体规则计算派生加成，battle与shop共用此单一实现。
// 空道体返回零加成；未知道体返回错误，绝不静默套用错误规则。
func EvaluateDerived(input DerivedInput) (DerivedBonus, error) {
	bonus := DerivedBonus{}
	if input.DaoBodyTag == "" {
		return bonus, nil
	}
	rule, ok := daoBodyRules[input.DaoBodyTag]
	if !ok {
		return bonus, fmt.Errorf("unknown dao body %q", input.DaoBodyTag)
	}

	attributes := input.Attributes
	defense := math.Max(0, attributes[config.StatDefense])
	maxHP := math.Max(1, attributes[config.StatMaxHP])
	speed := math.Max(0, attributes[config.StatSpeed])
	crit := attributes[config.StatCrit]

	//万兽真君：每100防御+350bps灵宠增伤（上限14000），攻击-2500bps，回合初按防御120%给盾。
	if rule.PetDamagePerDefenseBps > 0 {
		petDamage := math.Min(rule.PetDamageCapBps, defense*rule.PetDamagePerDefenseBps)
		bonus.Flat[config.StatPetDamageBonus] += petDamage
		bonus.Meta.RoundShieldDefensePct = rule.RoundShieldDefensePct
	}
	if rule.AttackPenaltyBps != 0 {
		bonus.Pct[config.StatAttack] += rule.AttackPenaltyBps
	}

	//绝影剑尊：速度差转暴击（上限6000），溢出暴击1:1.5转爆伤（上限12000），最大生命-1500bps。
	if rule.CritPerSpeedBps > 0 {
		speedDiff := math.Max(0, speed-input.Context.EnemyHeroSpeed)
		critBonus := math.Min(rule.CritCapBps, speedDiff*rule.CritPerSpeedBps)
		bonus.Flat[config.StatCrit] += critBonus
		overflow := math.Max(0, crit+critBonus-BasisPointScale)
		bonus.Flat[config.StatCritDamageBonus] += math.Min(rule.CritDamageCapBps, overflow*rule.CritOverflowRatio)
	}
	if rule.MaxHpPenaltyBps != 0 {
		bonus.Pct[config.StatMaxHP] += rule.MaxHpPenaltyBps
	}

	//炼傀魔尊：每1000最大生命+1200bps DoT倍率（上限18000），大额掉血回能，闪避锁0与治疗-4000bps。
	if rule.DotPerMaxHpBps > 0 {
		bonus.Meta.DotDamageBps = math.Min(rule.DotCapBps, maxHP*rule.DotPerMaxHpBps)
	}
	if rule.BigHitEnergyGain != 0 {
		bonus.Meta.BigHitEnergyGain = rule.BigHitEnergyGain
	}
	if rule.HealBonusOverride != nil || rule.DodgeOverride != nil {
		bonus.StatOverrides = map[config.StatKind]float64{}
		if rule.HealBonusOverride != nil {
			bonus.StatOverrides[config.StatHealBonus] = *rule.HealBonusOverride
		}
		if rule.DodgeOverride != nil {
			bonus.StatOverrides[config.StatDodge] = *rule.DodgeOverride
		}
	}

	//无垢剑体：每空置1格+1200bps增伤/+900bps减伤（上限4格），防御转反击（上限5000）并附加75%防御真伤。
	if rule.FinalDamagePerEmptySlotBps > 0 {
		emptySlots := clampFloat(float64(input.Context.EmptySlotCount), 0, 4)
		bonus.Flat[config.StatFinalDamageBonus] += emptySlots * rule.FinalDamagePerEmptySlotBps
		bonus.Flat[config.StatFinalDamageReduction] += emptySlots * rule.FinalReductionPerEmptySlotBps
	}
	if rule.CounterPerDefenseBps > 0 {
		bonus.Flat[config.StatCounter] += math.Min(rule.CounterCapBps, defense*rule.CounterPerDefenseBps)
	}
	if rule.CounterDefenseDamageBps > 0 {
		bonus.Meta.CounterDefenseDamageBps = rule.CounterDefenseDamageBps
	}
	if rule.ForbidSummon {
		bonus.Meta.ForbidSummon = true
	}
	if rule.MaxUnitsOverride > 0 {
		bonus.Meta.MaxUnitsOverride = rule.MaxUnitsOverride
	}

	//Phase 2动态堆栈模式追加道体规则，Phase 1保持零回归。
	if input.Context.Phase2StackEnabled {
		if rule.SummonHpPerDefenseBps > 0 {
			bonus.Meta.SummonHpInheritBonusBps = math.Min(rule.SummonHpCapBps, defense*rule.SummonHpPerDefenseBps)
		}
		if rule.SummonDefensePerDefenseBps > 0 {
			bonus.Meta.SummonDefenseInheritBonusBps = defense * rule.SummonDefensePerDefenseBps
		}
		if rule.AutoSummonOnRoundStart {
			bonus.Meta.AutoSummonOnRoundStart = true
		}
		if rule.Phase2MaxUnitsOverride > 0 {
			bonus.Meta.MaxUnitsOverride = rule.Phase2MaxUnitsOverride
		}
		if rule.Phase2UltLockHero {
			bonus.Meta.UltLockHero = true
		}
		if rule.LianKuiExplodeHpRatioBps > 0 {
			bonus.Meta.LianKuiExplodeHpRatioBps = rule.LianKuiExplodeHpRatioBps
		}
		if rule.LianKuiExplodeEnergyGain > 0 {
			bonus.Meta.LianKuiExplodeEnergyGain = rule.LianKuiExplodeEnergyGain
		}
	}
	return bonus, nil
}

// ApplyDerivedAttributes把EvaluateDerived算出的派生加成按battle同口径叠加到原始面板。
func ApplyDerivedAttributes(raw [config.StatArraySize]float64, bonus DerivedBonus) [config.StatArraySize]float64 {
	result := raw
	for kind := config.StatKind(0); kind < config.StatCount; kind++ {
		if bonus.StatOverrides != nil {
			if fixed, ok := bonus.StatOverrides[kind]; ok {
				result[kind] = fixed
				continue
			}
		}
		value := raw[kind] + bonus.Flat[kind]
		result[kind] = value * (1 + bonus.Pct[kind]/BasisPointScale)
	}
	return result
}

// clampFloat把数值钳制到闭区间。
func clampFloat(value float64, low float64, high float64) float64 {
	if value < low {
		return low
	}
	if value > high {
		return high
	}
	return value
}
