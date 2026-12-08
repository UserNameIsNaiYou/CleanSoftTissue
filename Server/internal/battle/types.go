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
	EndDraw    EndReason = "Draw"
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
	MaxStunChanceBps       = 7500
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
	TagNormalDefault      = "Battle.Trick.Normal.Default"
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
	TagEventOnSelfDied    = "Battle.Event.OnSelfDied"
	TagEventOnAllyDied    = "Battle.Event.OnAllyDied"
	TagCueFlagCrit        = "Battle.CueFlag.Crit"
	TagCueFlagCombo       = "Battle.CueFlag.Combo"
	TagCueFlagCounter     = "Battle.CueFlag.Counter"
	TagCueFlagPet         = "Battle.CueFlag.Pet"
	TagCueFlagDot         = "Battle.CueFlag.Dot"
	TagCueFlagStunSkipped = "Battle.CueFlag.StunSkipped"
	TagDaoBodyLianKuiExplode = "Battle.DaoBody.LianKui.Explode"
	TagSummonWanShouGuard    = "Battle.Summon.WanShou.GuardGolem"
)

//战报步骤类型
const (
	StepRoundStart   = "RoundStart"
	StepAction       = "Action"
	StepStunSkipped  = "StunSkipped"
	StepDotTick      = "DotTick"
	StepBuffExpired  = "BuffExpired"
	StepUnitDied     = "UnitDied"
	StepUnitSpawned  = "UnitSpawned"
	StepUnitMoved    = "UnitMoved"
	StepUnitOverflow = "UnitOverflow"
)

//SlotMove表示单个单位在动态堆栈中的槽位变更。
type SlotMove struct {
	UnitTag  string `json:"unit_tag"`
	Team     Team   `json:"team"`
	FromSlot int    `json:"from_slot"`
	ToSlot   int    `json:"to_slot"`
}

// UnitSnapshot表示某个单位在某一时刻的权威快照
type UnitSnapshot struct {
	UnitTag             string     `json:"unit_tag"`
	Team                Team       `json:"team"`
	DisplayName         string     `json:"display_name"`
	SpineTag            string     `json:"spine_tag"`
	Scale               float64    `json:"scale"`
	HP                  float64    `json:"hp"`
	MaxHP               float64    `json:"max_hp"`
	Shield              float64    `json:"shield"`
	Energy              float64    `json:"energy"`
	MaxEnergy           float64    `json:"max_energy"`
	Attack              float64    `json:"attack"`
	Defense             float64    `json:"defense"`
	Speed               float64    `json:"speed"`
	States              []string   `json:"states"`
	SlotIndex           int        `json:"slot_index,omitempty"`
	IsHero              bool       `json:"is_hero,omitempty"`
	CanBeTargeted       bool       `json:"can_be_targeted,omitempty"`
	VisualKind          VisualKind `json:"visual_kind,omitempty"`
	VisualTemplateIndex int        `json:"visual_template_index,omitempty"`
	MergeStacks         int        `json:"merge_stacks,omitempty"`
	IsSummon            bool       `json:"is_summon,omitempty"`
	SummonTag           string     `json:"summon_tag,omitempty"`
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
	NonFatal            bool          `json:"non_fatal,omitempty"`
	ActorSnapshot       *UnitSnapshot `json:"actor_snapshot,omitempty"`
	TargetTeam          Team          `json:"target_team,omitempty"`
	TargetUnitTag       string        `json:"target_unit_tag,omitempty"`
	BuffID              int           `json:"buff_id,omitempty"`
	Damage              float64       `json:"damage,omitempty"`
	Heal                float64       `json:"heal,omitempty"`
	TargetSnapshot      *UnitSnapshot  `json:"target_snapshot,omitempty"`
	Outcomes            []Outcome      `json:"outcomes,omitempty"`
	SummonTag           string         `json:"summon_tag,omitempty"`
	SpawnPlacement      SpawnPlacement `json:"spawn_placement,omitempty"`
	OverflowPolicy      OverflowPolicy `json:"overflow_policy,omitempty"`
	TargetPolicy        TargetPolicy   `json:"target_policy,omitempty"`
	MergeStacks         int            `json:"merge_stacks,omitempty"`
	SlotMoves           []SlotMove     `json:"slot_moves,omitempty"`
	ChainTruncated      bool           `json:"chain_truncated,omitempty"`
}

// SideInfo表示单方阵营的初始或终局快照
type SideInfo struct {
	DisplayName string          `json:"display_name"`
	Character   *UnitSnapshot   `json:"character,omitempty"`
	Pet         *UnitSnapshot   `json:"pet,omitempty"`
	Hero        *UnitSnapshot   `json:"hero,omitempty"`
	Companions  []*UnitSnapshot `json:"companions,omitempty"`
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
	Draw                 bool      `json:"draw,omitempty"`
	EndRound             int       `json:"end_round"`
	MaxRound             int       `json:"max_round"`
	MyselfLivesDelta     int       `json:"myself_lives_delta"`
	MyselfVictoriesDelta int       `json:"myself_victories_delta"`
	ChainTruncated       bool      `json:"chain_truncated,omitempty"`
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

//SummonSpec描述一次动态召唤生成的从属单位模板与属性继承规格。
type SummonSpec struct {
	SummonTag           string             `json:"summon_tag"`
	DisplayName         string             `json:"display_name,omitempty"`
	SpineTag            string             `json:"spine_tag,omitempty"`
	VisualKind          VisualKind         `json:"visual_kind,omitempty"`
	VisualTemplateIndex int                `json:"visual_template_index,omitempty"`
	VisualScale         float64            `json:"visual_scale,omitempty"`
	BaseAttack          float64            `json:"base_attack,omitempty"`
	BaseDefense         float64            `json:"base_defense,omitempty"`
	BaseMaxHP           float64            `json:"base_max_hp,omitempty"`
	BaseSpeed           float64            `json:"base_speed,omitempty"`
	AttackRatioBps      int                `json:"attack_ratio_bps,omitempty"`
	DefenseRatioBps     int                `json:"defense_ratio_bps,omitempty"`
	MaxHpRatioBps       int                `json:"max_hp_ratio_bps,omitempty"`
	SpeedRatioBps       int                `json:"speed_ratio_bps,omitempty"`
	SpawnPlacement      SpawnPlacement     `json:"spawn_placement,omitempty"`
	OverflowPolicy      OverflowPolicy     `json:"overflow_policy,omitempty"`
	TargetPolicy        TargetPolicy       `json:"target_policy,omitempty"`
	PierceRatioBps      int                `json:"pierce_ratio_bps,omitempty"`
	AllowCounter        bool               `json:"allow_counter,omitempty"`
	HasteStart          bool               `json:"haste_start,omitempty"`
	SkillTags           []string           `json:"skill_tags,omitempty"`
	DeathEffects        []AtomicEffectSpec `json:"death_effects,omitempty"`
	DeathSkillTag       string             `json:"death_skill_tag,omitempty"`
}

//SacrificeSpec描述一次献祭己方从属单位的规格与收益。
type SacrificeSpec struct {
	Selector          SacrificeSelector `json:"selector,omitempty"`
	HealHeroPctBps    int               `json:"heal_hero_pct_bps,omitempty"`
	ShieldHeroPctBps  int               `json:"shield_hero_pct_bps,omitempty"`
	EnergyGain        float64           `json:"energy_gain,omitempty"`
	DamageEnemyPctBps int               `json:"damage_enemy_pct_bps,omitempty"`
	TargetPolicy      TargetPolicy      `json:"target_policy,omitempty"`
}

//AtomicEffectSpec表示战斗核原子效果规格，兼容config.AtomicEffect并扩展Phase 2能力。
type AtomicEffectSpec struct {
	EffectType                string         `json:"effect_type"`
	AffectEnemySide           bool           `json:"affect_enemy_side,omitempty"`
	TargetPolicy              TargetPolicy   `json:"target_policy,omitempty"`
	PierceRatioBps            int            `json:"pierce_ratio_bps,omitempty"`
	ScaleStat                 string         `json:"scale_stat,omitempty"`
	MultiplierBps             int            `json:"multiplier_bps,omitempty"`
	LostHpRatioBonusBps       int            `json:"lost_hp_ratio_bonus_bps,omitempty"`
	FlatValue                 float64        `json:"flat_value,omitempty"`
	ChanceBps                 int            `json:"chance_bps,omitempty"`
	CanCrit                   bool           `json:"can_crit,omitempty"`
	IgnoreDodge               bool           `json:"ignore_dodge,omitempty"`
	IsPetDamage               bool           `json:"is_pet_damage,omitempty"`
	BuffID                    int            `json:"buff_id,omitempty"`
	StatTag                   string         `json:"stat_tag,omitempty"`
	StateTag                  string         `json:"state_tag,omitempty"`
	ModifierOp                string         `json:"modifier_op,omitempty"`
	Magnitude                 float64        `json:"magnitude,omitempty"`
	Duration                  int            `json:"duration,omitempty"`
	TickTiming                string         `json:"tick_timing,omitempty"`
	MaxStacks                 int            `json:"max_stacks,omitempty"`
	RefreshPolicy             string         `json:"refresh_policy,omitempty"`
	ExtendDurationIfPresent   bool           `json:"extend_duration_if_present,omitempty"`
	DotKind                   string         `json:"dot_kind,omitempty"`
	Condition                 string         `json:"condition,omitempty"`
	ConditionTag              string         `json:"condition_tag,omitempty"`
	ConditionThresholdPercent float64        `json:"condition_threshold_percent,omitempty"`
	ConditionalBonusBps       int            `json:"conditional_bonus_bps,omitempty"`
	ExtraActionTag            string         `json:"extra_action_tag,omitempty"`
	ProcChanceBps             int            `json:"proc_chance_bps,omitempty"`
	Summon                    *SummonSpec    `json:"summon,omitempty"`
	Sacrifice                 *SacrificeSpec `json:"sacrifice,omitempty"`
}

//SkillSpec允许请求或上层配置接线按标签注入技能规格（含TargetPolicy、SummonUnit、SacrificeUnit、OnSelfDied、OnAllyDied等）。
type SkillSpec struct {
	SkillTag            string             `json:"skill_tag"`
	Category            string             `json:"category"`
	TriggerTiming       string             `json:"trigger_timing,omitempty"`
	EnergyCost          int                `json:"energy_cost,omitempty"`
	CooldownRounds      int                `json:"cooldown_rounds,omitempty"`
	MaxTriggerCount     int                `json:"max_trigger_count,omitempty"`
	AnimationSlot       string             `json:"animation_slot,omitempty"`
	DamageMultiplierBps int                `json:"damage_multiplier_bps,omitempty"`
	TargetPolicy        TargetPolicy       `json:"target_policy,omitempty"`
	PierceRatioBps      int                `json:"pierce_ratio_bps,omitempty"`
	CastEffectTag       string             `json:"cast_effect_tag,omitempty"`
	ProjectileEffectTag string             `json:"projectile_effect_tag,omitempty"`
	HitEffectTag        string             `json:"hit_effect_tag,omitempty"`
	AtomicEffects       []AtomicEffectSpec `json:"atomic_effects,omitempty"`
}

// UnitInput表示请求里单个参战单位的完整输入
type UnitInput struct {
	UnitTag             string             `json:"unit_tag"`
	DisplayName         string             `json:"display_name"`
	SpineTag            string             `json:"spine_tag"`
	VisualScale         float64            `json:"visual_scale"`
	Attributes          *AttributeInput    `json:"attributes"`
	SkillTags           []string           `json:"skill_tags"`
	SkillScaleBps       map[string]int     `json:"skill_scale_bps,omitempty"`
	DaoBodyTag          string             `json:"dao_body_tag,omitempty"`
	SlotIndex           int                `json:"slot_index,omitempty"`
	IsHero              *bool              `json:"is_hero,omitempty"`
	CanBeTargeted       *bool              `json:"can_be_targeted,omitempty"`
	TargetPolicy        TargetPolicy       `json:"target_policy,omitempty"`
	PierceRatioBps      int                `json:"pierce_ratio_bps,omitempty"`
	AllowCounter        *bool              `json:"allow_counter,omitempty"`
	VisualKind          VisualKind         `json:"visual_kind,omitempty"`
	VisualTemplateIndex int                `json:"visual_template_index,omitempty"`
	DeathEffects        []AtomicEffectSpec `json:"death_effects,omitempty"`
	DeathSkillTag       string             `json:"death_skill_tag,omitempty"`
}

// Request表示模拟端点的请求体
type Request struct {
	ProtocolVersion     int                     `json:"protocol_version"`
	Seed                int64                   `json:"seed"`
	RoundCap            int                     `json:"round_cap"`
	Teams               map[string][]UnitInput  `json:"teams"`
	Rules               *Rules                  `json:"rules,omitempty"`
	CompactSnapshots    bool                    `json:"compact_snapshots,omitempty"`
	CustomSkills        map[string]*SkillSpec   `json:"custom_skills,omitempty"`
	SkillTargetPolicies map[string]TargetPolicy `json:"skill_target_policies,omitempty"`
}
