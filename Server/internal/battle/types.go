package battle

// Team表示战斗阵营
type Team string

const (
	TeamMyself  Team = "Myself"
	TeamEnemy   Team = "Enemy"
	TeamInvalid Team = "Invalid"
)

// EndReason表示战斗结束原因
type EndReason string

const (
	EndSuccess EndReason = "Success"
	EndFail    EndReason = "Fail"
	EndTimeout EndReason = "Timeout"
	EndAborted EndReason = "Aborted"
	EndError   EndReason = "Error"
)

// 战斗规则常量，与CleanSoftTissueBattleRule保持一致
const (
	RoundDistance          = 10000.0
	MaxRoundLimit          = 30
	BasisPointScale        = 10000
	DefaultMaxEnergy       = 10000
	NormalAttackEnergyGain = 2000
	MaxDamagedEnergyGain   = 5000
	MaxComboHitCount       = 5
	BaseCritDamageBps      = 15000.0
	PermanentBuffDuration  = 999
	DamageConstantK        = 61500.0
	MinimumMultiplier      = 0.1
	StunBuffID             = 8101
	StunBuffDuration       = 1
	TimeEpsilon            = 0.0001
	MaxIterations          = 10000
	DefaultPetAttackBps    = 3000
	DefaultPetInterval     = 1
	ProtocolVersion        = 1
)

// 战斗内使用的标签常量
const (
	TagStateStunned       = "Battle.State.Stunned"
	TagStateBurn          = "Battle.State.Burn"
	TagCounterDefault     = "Battle.Trick.Counter.Default"
	TagDeathDefault       = "Battle.Trick.Death.Default"
	TagNormalRoot         = "Battle.Trick.Normal"
	TagActiveRoot         = "Battle.Trick.Active"
	TagPetRoot            = "Battle.Trick.Pet"
	TagPassiveRoot        = "Battle.Occultism"
	TagUnitMyselfRoot     = "Battle.Unit.Myself"
	TagUnitEnemyRoot      = "Battle.Unit.Enemy"
	TagUnitMyselfChar     = "Battle.Unit.Myself.Character"
	TagUnitMyselfPet      = "Battle.Unit.Myself.Pet"
	TagUnitEnemyChar      = "Battle.Unit.Enemy.Character"
	TagUnitEnemyPet       = "Battle.Unit.Enemy.Pet"
	TagEventBeforeAttack  = "Battle.Event.BeforeAttack"
	TagEventOnHit         = "Battle.Event.OnHit"
	TagEventOnCrit        = "Battle.Event.OnCrit"
	TagEventOnDodge       = "Battle.Event.OnDodge"
	TagEventOnDamaged     = "Battle.Event.Damaged"
	TagCueFlagCrit        = "Battle.CueFlag.Crit"
	TagCueFlagCombo       = "Battle.CueFlag.Combo"
	TagCueFlagCounter     = "Battle.CueFlag.Counter"
	TagCueFlagPet         = "Battle.CueFlag.Pet"
	TagCueFlagDot         = "Battle.CueFlag.Dot"
	TagCueFlagStunSkipped = "Battle.CueFlag.StunSkipped"
)

// 战报步骤类型
const (
	StepRoundStart  = "RoundStart"
	StepAction      = "Action"
	StepStunSkipped = "StunSkipped"
	StepDotTick     = "DotTick"
	StepBuffExpired = "BuffExpired"
	StepUnitDied    = "UnitDied"
)

// UnitSnapshot表示某个单位在某一时刻的权威快照
type UnitSnapshot struct {
	UnitTag     string   `json:"unit_tag"`
	Team        Team     `json:"team"`
	DisplayName string   `json:"display_name"`
	SpineTag    string   `json:"spine_tag"`
	Scale       float64  `json:"scale"`
	HP          float64  `json:"hp"`
	MaxHP       float64  `json:"max_hp"`
	Shield      float64  `json:"shield"`
	Energy      float64  `json:"energy"`
	MaxEnergy   float64  `json:"max_energy"`
	Attack      float64  `json:"attack"`
	Defense     float64  `json:"defense"`
	Speed       float64  `json:"speed"`
	States      []string `json:"states"`
}

// AppliedBuff表示一次成功施加或刷新的Buff描述
type AppliedBuff struct {
	BuffID     int     `json:"buff_id"`
	StatTag    string  `json:"stat_tag,omitempty"`
	StateTag   string  `json:"state_tag,omitempty"`
	ModifierOp string  `json:"modifier_op,omitempty"`
	Magnitude  float64 `json:"magnitude"`
	Stacks     int     `json:"stacks"`
	Duration   int     `json:"duration"`
}

// Outcome表示一次行动或被动触发对单个目标产生的结算结果
type Outcome struct {
	TargetTeam          Team          `json:"target_team"`
	TargetUnitTag       string        `json:"target_unit_tag"`
	Hit                 bool          `json:"hit"`
	Crit                bool          `json:"crit"`
	Dodged              bool          `json:"dodged"`
	Stunned             bool          `json:"stunned"`
	Damage              float64       `json:"damage"`
	ShieldAbsorbed      float64       `json:"shield_absorbed"`
	HPLoss              float64       `json:"hp_loss"`
	Heal                float64       `json:"heal"`
	ShieldGain          float64       `json:"shield_gain"`
	EnergyDelta         float64       `json:"energy_delta"`
	Buffs               []AppliedBuff `json:"buffs,omitempty"`
	ExtraActionTag      string        `json:"extra_action_tag,omitempty"`
	SourceFlags         []string      `json:"source_flags,omitempty"`
	ProjectileEffectTag string        `json:"projectile_effect_tag,omitempty"`
	HitEffectTag        string        `json:"hit_effect_tag,omitempty"`
	ActorHPAfter        float64       `json:"actor_hp_after"`
	ActorShieldAfter    float64       `json:"actor_shield_after"`
	ActorEnergyAfter    float64       `json:"actor_energy_after"`
	TargetHPAfter       float64       `json:"target_hp_after"`
	TargetShieldAfter   float64       `json:"target_shield_after"`
	TargetEnergyAfter   float64       `json:"target_energy_after"`
	TargetStates        []string      `json:"target_states"`
	ActorSnapshot       *UnitSnapshot `json:"actor_snapshot,omitempty"`
	TargetSnapshot      *UnitSnapshot `json:"target_snapshot,omitempty"`
}

// Step表示战报剧本里的一条离散事件
type Step struct {
	Seq                 int           `json:"seq"`
	Type                string        `json:"type"`
	Round               int           `json:"round"`
	ActorTeam           Team          `json:"actor_team,omitempty"`
	ActorUnitTag        string        `json:"actor_unit_tag,omitempty"`
	SkillTag            string        `json:"skill_tag,omitempty"`
	AnimSlot            string        `json:"anim_slot,omitempty"`
	CastEffectTag       string        `json:"cast_effect_tag,omitempty"`
	ProjectileEffectTag string        `json:"projectile_effect_tag,omitempty"`
	HitEffectTag        string        `json:"hit_effect_tag,omitempty"`
	IsComboHit          bool          `json:"is_combo_hit"`
	IsCounter           bool          `json:"is_counter"`
	IsPassive           bool          `json:"is_passive"`
	ActorSnapshot       *UnitSnapshot `json:"actor_snapshot,omitempty"`
	TargetTeam          Team          `json:"target_team,omitempty"`
	TargetUnitTag       string        `json:"target_unit_tag,omitempty"`
	BuffID              int           `json:"buff_id,omitempty"`
	Damage              float64       `json:"damage,omitempty"`
	Heal                float64       `json:"heal,omitempty"`
	TargetSnapshot      *UnitSnapshot `json:"target_snapshot,omitempty"`
	Outcomes            []Outcome     `json:"outcomes,omitempty"`
}

// SideInfo表示单方阵营的初始或终局快照
type SideInfo struct {
	DisplayName string        `json:"display_name"`
	Character   *UnitSnapshot `json:"character,omitempty"`
	Pet         *UnitSnapshot `json:"pet,omitempty"`
}

// Sides表示双方阵营的初始或终局快照
type Sides struct {
	Myself SideInfo `json:"myself"`
	Enemy  SideInfo `json:"enemy"`
}

// Result表示权威结算摘要
type Result struct {
	EndReason            EndReason `json:"end_reason"`
	Winner               Team      `json:"winner"`
	EndRound             int       `json:"end_round"`
	MaxRound             int       `json:"max_round"`
	MyselfLivesDelta     int       `json:"myself_lives_delta"`
	MyselfVictoriesDelta int       `json:"myself_victories_delta"`
}

// Packet表示一份完整的权威战报剧本
type Packet struct {
	BattleID        string `json:"battle_id"`
	ProtocolVersion int    `json:"protocol_version"`
	Seed            int64  `json:"seed"`
	RoundCap        int    `json:"round_cap"`
	InitialSides    Sides  `json:"initial_sides"`
	Steps           []Step `json:"steps"`
	FinalSides      Sides  `json:"final_sides"`
	Result          Result `json:"result"`
}

// AttributeInput表示请求里单个单位的面板属性
type AttributeInput struct {
	Attack              float64 `json:"attack"`
	Defense             float64 `json:"defense"`
	MaxHP               float64 `json:"max_hp"`
	Speed               float64 `json:"speed"`
	MaxEnergy           float64 `json:"max_energy"`
	Crit                float64 `json:"crit"`
	Combo               float64 `json:"combo"`
	Dodge               float64 `json:"dodge"`
	Counter             float64 `json:"counter"`
	Stun                float64 `json:"stun"`
	LifeSteal           float64 `json:"life_steal"`
	AntiCrit            float64 `json:"anti_crit"`
	AntiCombo           float64 `json:"anti_combo"`
	AntiDodge           float64 `json:"anti_dodge"`
	AntiCounter         float64 `json:"anti_counter"`
	AntiStun            float64 `json:"anti_stun"`
	AntiLifeSteal       float64 `json:"anti_life_steal"`
	CritDamageBonus     float64 `json:"crit_damage_bonus"`
	CritDamageReduction float64 `json:"crit_damage_reduction"`
	FinalBonus          float64 `json:"final_bonus"`
	FinalReduction      float64 `json:"final_reduction"`
	PetDamageBonus      float64 `json:"pet_damage_bonus"`
	PetDamageReduction  float64 `json:"pet_damage_reduction"`
	HealBonus           float64 `json:"heal_bonus"`
}

//UnitInput表示请求里单个参战单位的完整输入
type UnitInput struct {
	UnitTag       string          `json:"unit_tag"`
	DisplayName   string          `json:"display_name"`
	SpineTag      string          `json:"spine_tag"`
	VisualScale   float64         `json:"visual_scale"`
	Attributes    *AttributeInput `json:"attributes"`
	SkillTags     []string        `json:"skill_tags"`
	SkillScaleBps map[string]int  `json:"skill_scale_bps,omitempty"`
}

// Request表示模拟端点的请求体
type Request struct {
	ProtocolVersion int                    `json:"protocol_version"`
	Seed            int64                  `json:"seed"`
	RoundCap        int                    `json:"round_cap"`
	Teams           map[string][]UnitInput `json:"teams"`
}
