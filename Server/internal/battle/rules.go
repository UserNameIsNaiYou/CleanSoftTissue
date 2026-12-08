package battle

// Rules表示单场演算可覆盖的规则上限，零值字段回退到DefaultRules。
// 收口点：MaxUnitsPerTeam、MaxRoundLimit、CataclysmStartRound、EnablePhase2Stack 不再散落硬编码。
type Rules struct {
	MaxUnitsPerTeam       int  `json:"max_units_per_team,omitempty"`
	MaxRoundLimit         int  `json:"max_round_limit,omitempty"`
	CataclysmStartRound   int  `json:"cataclysm_start_round,omitempty"`
	EnablePhase2Stack     bool `json:"enable_phase2_stack,omitempty"`
	DefaultPierceRatioBps int  `json:"default_pierce_ratio_bps,omitempty"`
}

// 天劫压制与Phase 2动态堆栈硬规则常量。
const (
	MaxCataclysmStacks          = 9
	CataclysmDamageBpsPerStack  = 2000
	CataclysmHealBpsPerStack    = -1000
	MaxChainDepth               = 8
	MaxMergeStacks              = 5
	DefaultPierceRatioBps       = 5000
	OverflowShieldDefenseBuffID = 8201
	OverflowShieldDefenseBps    = 1000
	Phase2MaxUnitsPerTeam       = 5
)

// DefaultRules返回与现网一致的默认规则，Phase 1保持4/30/0以兼容既有战报。
func DefaultRules() Rules {
	return Rules{
		MaxUnitsPerTeam:       MaxUnitsPerTeam,
		MaxRoundLimit:         MaxRoundLimit,
		CataclysmStartRound:   0,
		EnablePhase2Stack:     false,
		DefaultPierceRatioBps: DefaultPierceRatioBps,
	}
}

// Phase2DefaultRules返回方案D Phase 2动态堆栈五单位模式的默认规则。
func Phase2DefaultRules() Rules {
	return Rules{
		MaxUnitsPerTeam:       Phase2MaxUnitsPerTeam,
		MaxRoundLimit:         MaxRoundLimit,
		CataclysmStartRound:   0,
		EnablePhase2Stack:     true,
		DefaultPierceRatioBps: DefaultPierceRatioBps,
	}
}

// resolve把请求中的覆盖项合并到默认规则，非正值视为不覆盖。
func (r Rules) resolve() Rules {
	merged := DefaultRules()
	if r.EnablePhase2Stack {
		merged = Phase2DefaultRules()
	}
	if r.MaxUnitsPerTeam > 0 {
		merged.MaxUnitsPerTeam = r.MaxUnitsPerTeam
	}
	if r.MaxRoundLimit > 0 {
		merged.MaxRoundLimit = r.MaxRoundLimit
	}
	if r.CataclysmStartRound > 0 {
		merged.CataclysmStartRound = r.CataclysmStartRound
	}
	if r.DefaultPierceRatioBps > 0 {
		merged.DefaultPierceRatioBps = r.DefaultPierceRatioBps
	}
	return merged
}

// TargetPolicy表示寻靶策略，默认FrontFirst，其余为破例策略。
type TargetPolicy string

const (
	TargetFrontFirst TargetPolicy = "FrontFirst"
	TargetLockHero   TargetPolicy = "LockHero"
	TargetSweepAll   TargetPolicy = "SweepAll"
	TargetPierce     TargetPolicy = "Pierce"
	TargetSnipeBack  TargetPolicy = "SnipeBack"
	TargetLowestHp   TargetPolicy = "LowestHp"
)

// targetPolicies列出全部合法寻靶策略。
var targetPolicies = map[TargetPolicy]bool{
	TargetFrontFirst: true,
	TargetLockHero:   true,
	TargetSweepAll:   true,
	TargetPierce:     true,
	TargetSnipeBack:  true,
	TargetLowestHp:   true,
}

// IsValidTargetPolicy判断寻靶策略是否合法。
func IsValidTargetPolicy(policy TargetPolicy) bool {
	return targetPolicies[policy]
}

// SpawnPlacement表示动态堆栈的召唤入位策略。
type SpawnPlacement string

const (
	SpawnPushFront        SpawnPlacement = "PushFront"
	SpawnInsertBeforeHero SpawnPlacement = "InsertBeforeHero"
	SpawnInsertBehindHero SpawnPlacement = "InsertBehindHero"
	SpawnPushBack         SpawnPlacement = "PushBack"
)

// spawnPlacements列出全部合法召唤入位策略。
var spawnPlacements = map[SpawnPlacement]bool{
	SpawnPushFront:        true,
	SpawnInsertBeforeHero: true,
	SpawnInsertBehindHero: true,
	SpawnPushBack:         true,
}

// IsValidSpawnPlacement判断召唤入位策略是否合法。
func IsValidSpawnPlacement(placement SpawnPlacement) bool {
	return spawnPlacements[placement]
}

// OverflowPolicy表示己方存活满员时的召唤溢出转化策略。
type OverflowPolicy string

const (
	OverflowMergeStrongest OverflowPolicy = "MergeStrongest"
	OverflowShieldHero     OverflowPolicy = "ShieldHero"
	OverflowExplodeEnemy   OverflowPolicy = "ExplodeEnemy"
)

// overflowPolicies列出全部合法满员溢出策略。
var overflowPolicies = map[OverflowPolicy]bool{
	OverflowMergeStrongest: true,
	OverflowShieldHero:     true,
	OverflowExplodeEnemy:   true,
}

// IsValidOverflowPolicy判断满员溢出策略是否合法。
func IsValidOverflowPolicy(policy OverflowPolicy) bool {
	return overflowPolicies[policy]
}

// VisualKind表示单位在客户端三层渲染分级中的表现类型。
type VisualKind string

const (
	VisualKindSpine       VisualKind = "Spine"
	VisualKindSpriteToken VisualKind = "SpriteToken"
)

// SacrificeSelector表示献祭选择己方从属单位的策略。
type SacrificeSelector string

const (
	SacrificeFrontCompanion    SacrificeSelector = "FrontCompanion"
	SacrificeBackCompanion     SacrificeSelector = "BackCompanion"
	SacrificeLowestHpCompanion SacrificeSelector = "LowestHpCompanion"
	SacrificeWeakestCompanion  SacrificeSelector = "WeakestCompanion"
)
