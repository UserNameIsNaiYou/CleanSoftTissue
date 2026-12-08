package battle

import (
	"math"
	"sort"
	"strings"

	"cleansofttissue/server/internal/config"
)

// tickPhase表示Buff寿命的结算时机
type tickPhase int

const (
	phaseRoundStart tickPhase = iota
	phaseOwnerAction
)

// 属性修正分层：Flat按绝对点/万分比叠加，Percent按原始值百分比叠加。
const (
	buffLayerFlat = iota
	buffLayerPercent
)

// buffEntry表示一个运行时Buff实例，属性幅度与叠层由本结构记账
type buffEntry struct {
	handle            int
	buffID            int
	hasStat           bool
	statKind          config.StatKind
	modifierOp        string
	layer             int
	rawMagnitude      float64
	perStackMagnitude float64
	stateTag          string
	maxStacks         int
	stacks            int
	remaining         int
	phase             tickPhase
	isDot             bool
	dotKind           string
	dotAmount         float64
	defKey            string
}

// skillInstance表示单位本局授予的一个技能实例
type skillInstance struct {
	tag         string
	row         *config.SkillRow
	spec        *SkillSpec
	category    string
	owner       *unit
	executed    int
	active      bool
	eventTag    string
	hpThreshold float64
	scaleBps    int
}

// unit表示一个参战单位的运行时状态
type unit struct {
	tag                 string
	team                Team
	displayName         string
	spineTag            string
	scale               float64
	isPet               bool
	isSummon            bool
	summonTag           string
	order               int
	slotID              int
	isHero              bool
	canBeTargeted       bool
	allowCounter        bool
	hasEnergyBar        bool
	visualKind          VisualKind
	visualTemplateIndex int
	mergeStacks         int
	targetPolicy        TargetPolicy
	pierceRatioBps      int
	deathEffects        []AtomicEffectSpec
	deathSkillTag       string
	daoBody             string
	derived             DerivedBonus
	cataclysmStacks     int
	base                [config.StatArraySize]float64
	maxEnergy           float64
	hp                  float64
	shield              float64
	energy              float64
	buffs               []*buffEntry
	skills              []*skillInstance
	deathBroadcast      bool
	deathStepEmitted    bool
	nextBuffHandle      int
}

// alive判断单位是否仍存活
func (u *unit) alive() bool {
	return u.hp > 0
}

// rawStat读取未叠加派生结果的原始属性值，允许受控负值与超10000的溢出值。
// 分层口径：基础值与Flat层相加后，再乘Percent层的万分比。
func (u *unit) rawStat(kind config.StatKind) float64 {
	flat := u.base[kind]
	percent := 0.0
	for _, entry := range u.buffs {
		if !entry.hasStat || entry.statKind != kind {
			continue
		}
		amount := entry.perStackMagnitude * float64(entry.stacks)
		if entry.layer == buffLayerPercent {
			percent += amount
		} else {
			flat += amount
		}
	}
	if u.cataclysmStacks > 0 {
		switch kind {
		case config.StatFinalDamageBonus:
			flat += float64(u.cataclysmStacks) * CataclysmDamageBpsPerStack
		case config.StatHealBonus:
			flat += float64(u.cataclysmStacks) * CataclysmHealBpsPerStack
		}
	}
	return flat * (1 + percent/BasisPointScale)
}

// stat读取指定面板属性的当前生效值，等于原始值叠加道体派生结果。
// 该函数不做钳制，概率判定处统一钳制，派生公式因此可以读取负值与溢出值。
func (u *unit) stat(kind config.StatKind) float64 {
	if u.derived.StatOverrides != nil {
		if fixed, ok := u.derived.StatOverrides[kind]; ok {
			return fixed
		}
	}
	value := u.rawStat(kind)
	value += u.derived.Flat[kind]
	return value * (1 + u.derived.Pct[kind]/BasisPointScale)
}

// clampRateBps把概率型属性钳制到万分比合法区间，供掷骰前统一调用。
func clampRateBps(value float64) float64 {
	return clamp(value, 0, BasisPointScale)
}

// clampStunBps把击晕生效概率钳制到硬上限，杜绝无限硬控死局。
func clampStunBps(value float64) float64 {
	return clamp(value, 0, MaxStunChanceBps)
}

// isScalingStat判断属性是否走“基础值百分比”口径，其余属性一律按绝对万分比叠加。
func isScalingStat(kind config.StatKind) bool {
	switch kind {
	case config.StatAttack, config.StatDefense, config.StatMaxHP, config.StatSpeed:
		return true
	}
	return false
}

// maxHP读取当前生效的最大生命值
func (u *unit) maxHP() float64 {
	return u.stat(config.StatMaxHP)
}

// hpRatioRaw读取未钳制的生命比例
func (u *unit) hpRatioRaw() float64 {
	maxHP := u.maxHP()
	if maxHP <= 0 {
		return 1
	}
	return u.hp / maxHP
}

// hpRatio读取钳制到0至1的生命比例
func (u *unit) hpRatio() float64 {
	return clamp(u.hpRatioRaw(), 0, 1)
}

// states返回当前持有的全部状态标签
func (u *unit) states() []string {
	states := make([]string, 0, len(u.buffs))
	for _, entry := range u.buffs {
		if entry.stateTag == "" {
			continue
		}
		states = append(states, entry.stateTag)
	}
	sort.Strings(states)
	unique := make([]string, 0, len(states))
	for index, state := range states {
		if index == 0 || states[index-1] != state {
			unique = append(unique, state)
		}
	}
	return unique
}

// hasState判断单位是否持有指定状态标签，按标签层级匹配
func (u *unit) hasState(tag string) bool {
	if tag == "" {
		return false
	}
	for _, entry := range u.buffs {
		if entry.stateTag != "" && tagMatches(entry.stateTag, tag) {
			return true
		}
	}
	return false
}

// snapshot导出单位当前权威快照
func (u *unit) snapshot() *UnitSnapshot {
	return &UnitSnapshot{
		UnitTag:             u.tag,
		Team:                u.team,
		DisplayName:         u.displayName,
		SpineTag:            u.spineTag,
		Scale:               u.scale,
		HP:                  u.hp,
		MaxHP:               u.maxHP(),
		Shield:              u.shield,
		Energy:              u.energy,
		MaxEnergy:           u.maxEnergy,
		Attack:              u.stat(config.StatAttack),
		Defense:             u.stat(config.StatDefense),
		Speed:               u.stat(config.StatSpeed),
		States:              u.states(),
		SlotIndex:           u.slotID,
		IsHero:              u.isHero,
		CanBeTargeted:       u.canBeTargeted,
		VisualKind:          u.visualKind,
		VisualTemplateIndex: u.visualTemplateIndex,
		MergeStacks:         u.mergeStacks,
		IsSummon:            u.isSummon,
		SummonTag:           u.summonTag,
	}
}

// findSkill按标签查找本单位已授予的技能实例
func (u *unit) findSkill(tag string) *skillInstance {
	if tag == "" {
		return nil
	}
	for _, instance := range u.skills {
		if instance.tag == tag {
			return instance
		}
	}
	return nil
}

// deathSkill返回本单位的死亡技能实例
func (u *unit) deathSkill() *skillInstance {
	for _, instance := range u.skills {
		if instance.category == "Death" {
			return instance
		}
	}
	return nil
}

// findBuffByHandle按句柄查找Buff实例
func (u *unit) findBuffByHandle(handle int) *buffEntry {
	for _, entry := range u.buffs {
		if entry.handle == handle {
			return entry
		}
	}
	return nil
}

// removeBuffByHandle按句柄移除Buff实例并返回被移除的条目
func (u *unit) removeBuffByHandle(handle int) *buffEntry {
	for index, entry := range u.buffs {
		if entry.handle == handle {
			u.buffs = append(u.buffs[:index], u.buffs[index+1:]...)
			return entry
		}
	}
	return nil
}

// tagMatches判断标签是否等于查询标签或为其子标签
func tagMatches(tag string, query string) bool {
	if tag == query {
		return true
	}
	return strings.HasPrefix(tag, query+".")
}

// clamp把数值钳制到闭区间
func clamp(value float64, low float64, high float64) float64 {
	if value < low {
		return low
	}
	if value > high {
		return high
	}
	return value
}

// roundToInt按四舍五入取整，语义与FMath::RoundToInt32一致
func roundToInt(value float64) int {
	return int(math.Round(value))
}

// isFinite判断数值是否为有限值
func isFinite(value float64) bool {
	return !math.IsNaN(value) && !math.IsInf(value, 0)
}

// oppositeTeam返回对立阵营
func oppositeTeam(team Team) Team {
	switch team {
	case TeamMyself:
		return TeamEnemy
	case TeamEnemy:
		return TeamMyself
	}
	return TeamInvalid
}

// characterUnitTag返回指定阵营的主角身份标签
func characterUnitTag(team Team) string {
	switch team {
	case TeamMyself:
		return TagUnitMyselfChar
	case TeamEnemy:
		return TagUnitEnemyChar
	}
	return ""
}

// petUnitTag返回指定阵营的灵宠身份标签
func petUnitTag(team Team) string {
	switch team {
	case TeamMyself:
		return TagUnitMyselfPet
	case TeamEnemy:
		return TagUnitEnemyPet
	}
	return ""
}

// isPetUnitTag判断身份标签是否属于灵宠
func isPetUnitTag(tag string) bool {
	return tagMatches(tag, TagUnitMyselfPet) || tagMatches(tag, TagUnitEnemyPet)
}

// isAttackTag判断标签是否属于普通攻击族
func isAttackTag(tag string) bool {
	return tag != "" && tagMatches(tag, TagNormalRoot)
}

// isSkillTag判断标签是否属于主动大招族
func isSkillTag(tag string) bool {
	return tag != "" && tagMatches(tag, TagActiveRoot)
}

// isCounterTag判断标签是否属于反击行动
func isCounterTag(tag string) bool {
	return tag != "" && tagMatches(tag, TagCounterDefault)
}

// isDeathTag判断标签是否属于死亡行动
func isDeathTag(tag string) bool {
	return tag != "" && tagMatches(tag, TagDeathDefault)
}

// isPetActiveTag判断标签是否属于灵宠主动族
func isPetActiveTag(tag string) bool {
	return tag != "" && tagMatches(tag, TagPetRoot)
}

// isPassiveTag判断标签是否属于被动触发族
func isPassiveTag(tag string) bool {
	return tag != "" && tagMatches(tag, TagPassiveRoot)
}

// eventTagForTiming按触发时机映射对应的战斗事件标签
func eventTagForTiming(timing string) string {
	switch timing {
	case "OnBeforeAttack":
		return TagEventBeforeAttack
	case "OnHit":
		return TagEventOnHit
	case "OnCrit":
		return TagEventOnCrit
	case "OnDodge":
		return TagEventOnDodge
	case "OnDamaged":
		return TagEventOnDamaged
	case "OnSelfDied":
		return TagEventOnSelfDied
	case "OnAllyDied":
		return TagEventOnAllyDied
	}
	return ""
}

// defaultAnimSlotForCategory按技能类别给出默认语义动画槽位
func defaultAnimSlotForCategory(category string) string {
	switch category {
	case "NormalAttack", "Counter":
		return "Attack"
	case "ActiveUlt", "PetActive":
		return "Skill"
	case "Death":
		return "Death"
	}
	return ""
}

// effectTypeOrdinal返回原子效果类型在枚举里的序号，用于兜底Buff主键
func effectTypeOrdinal(effectType string) int {
	switch effectType {
	case "DirectDamage":
		return 0
	case "Heal":
		return 1
	case "AddShield":
		return 2
	case "ModifyEnergy":
		return 3
	case "ApplyStatBuff":
		return 4
	case "ApplyControl":
		return 5
	case "ApplyDot":
		return 6
	case "GrantExtraAction":
		return 7
	case "SummonUnit":
		return 8
	case "SacrificeUnit":
		return 9
	}
	return 0
}
