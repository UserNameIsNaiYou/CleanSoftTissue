package config

import (
	"fmt"
	"math"
	"os"
	"sort"
	"strings"
)

// 共享配置表的文件名
const (
	fileCharacter = "DT_Character_Import.csv"
	filePet       = "DT_Pet_Import.csv"
	fileTrick     = "DT_Trick_Import.csv"
	fileOccultism = "DT_Occultism_Import.csv"
	fileEffect    = "DT_BattleEffect_Import.csv"
	filePill      = "DT_Pill_Import.csv"
	fileShopRule  = "DT_ShopRule_Import.csv"
	fileSoloStage = "DT_SoloStage_Import.csv"
	fileDaoBody   = "DT_DaoBody_Import.csv"
)

// Config持有全部共享配置表，Go服务端与UE客户端共用同一份CSV真源
type Config struct {
	Dir        string
	Characters map[string]*CharacterRow
	Pets       map[string]*PetRow
	Tricks     map[string]*SkillRow
	Occultisms map[string]*SkillRow
	Effects    map[string]*EffectRow
	Pills      map[string]*PillRow
	ShopRules  map[int]*ShopRuleRow
	SoloStages []*SoloStageRow
	DaoBodies  map[string]*DaoBodyRow
}

// skillCategories列出全部合法技能类别
var skillCategories = map[string]bool{
	"NormalAttack": true, "ActiveUlt": true, "Counter": true,
	"Death": true, "PetActive": true, "PassiveTrigger": true,
}

// triggerTimings列出全部合法触发时机
var triggerTimings = map[string]bool{
	"ActiveCast": true, "OnBattleStart": true, "OnRoundStart": true, "OnBeforeAttack": true,
	"OnHit": true, "OnCrit": true, "OnDodge": true, "OnDamaged": true, "OnHpBelowThreshold": true,
}

// animationSlots列出全部合法语义动画槽位
var animationSlots = map[string]bool{
	"Idle": true, "Attack": true, "Skill": true, "Hit": true, "Death": true, "Run": true,
}

// atomicEffectTypes列出全部合法原子效果原语
var atomicEffectTypes = map[string]bool{
	"DirectDamage": true, "Heal": true, "AddShield": true, "ModifyEnergy": true,
	"ApplyStatBuff": true, "ApplyControl": true, "ApplyDot": true, "GrantExtraAction": true,
}

// scaleStats列出全部合法缩放来源
var scaleStats = map[string]bool{
	"Attack": true, "OwnerAttack": true, "TargetMaxHp": true, "SelfMaxHp": true, "Flat": true,
}

// modifierOps列出全部合法属性修正方式
var modifierOps = map[string]bool{"AddFlat": true, "AddPercentBps": true}

// tickTimings列出全部合法Buff结算时机
var tickTimings = map[string]bool{"RoundStart": true, "OwnerAction": true}

// refreshPolicies列出全部合法Buff重复施加策略
var refreshPolicies = map[string]bool{
	"RefreshDuration": true, "StackAndRefresh": true, "IgnoreIfPresent": true,
}

// dotKinds列出全部合法持续效果种类
var dotKinds = map[string]bool{"Damage": true, "Heal": true}

// effectConditions列出全部合法原子效果前置条件
var effectConditions = map[string]bool{
	"None": true, "TargetHasTag": true, "SelfHpBelowPct": true,
	"TargetHpBelowPct": true, "PreviousHitLanded": true,
}

// effectAttachTypes列出全部合法特效挂接方式
var effectAttachTypes = map[string]bool{
	"Caster": true, "Target": true, "Projectile": true, "FullScreen": true, "BuffLoop": true,
}

// shopTriggerTimings列出全部合法商店触发时机。
var shopTriggerTimings = map[string]bool{
	"OnBuy": true, "OnSell": true, "OnRoll": true, "OnTurnEnd": true,
}

// shopItemKinds列出全部合法商店商品类型。
var shopItemKinds = map[string]bool{
	"pet": true, "trick": true, "occultism": true, "pill": true,
}

// pillTagCategories列出全部合法丹药分类标签。
var pillTagCategories = map[string]bool{
	"Base": true, "Dual": true, "Counter": true,
}

// Load从CSV目录直读全部九张配置表并完成启动自检
func Load(dir string) (*Config, error) {
	info, err := os.Stat(dir)
	if err != nil || !info.IsDir() {
		return nil, fmt.Errorf("csv directory %s is not accessible", dir)
	}

	result := &Config{
		Dir:        dir,
		Characters: map[string]*CharacterRow{},
		Pets:       map[string]*PetRow{},
		Tricks:     map[string]*SkillRow{},
		Occultisms: map[string]*SkillRow{},
		Effects:    map[string]*EffectRow{},
		Pills:      map[string]*PillRow{},
		ShopRules:  map[int]*ShopRuleRow{},
		DaoBodies:  map[string]*DaoBodyRow{},
	}

	characterTable, err := readTable(dir, fileCharacter)
	if err != nil {
		return nil, err
	}
	if err := characterTable.requireColumns("Name", "CharacterTag", "DisplayName", "SpineTag", "Attributes",
		"NormalAttackTrickTag", "ActiveTrickTag", "OccultismTags", "DefaultPetTag"); err != nil {
		return nil, err
	}
	for _, row := range characterTable.rows {
		character := parseCharacterRow(characterTable, row)
		if character.CharacterTag == "" {
			return nil, fmt.Errorf("%s row %s has empty CharacterTag", fileCharacter, character.RowName)
		}
		if _, exists := result.Characters[character.CharacterTag]; exists {
			return nil, fmt.Errorf("%s duplicate CharacterTag %s", fileCharacter, character.CharacterTag)
		}
		result.Characters[character.CharacterTag] = character
	}

	petTable, err := readTable(dir, filePet)
	if err != nil {
		return nil, err
	}
	if err := petTable.requireColumns("Name", "PetTag", "DisplayName", "SpineTag", "ActiveTrickTag",
		"ActionIntervalRounds"); err != nil {
		return nil, err
	}
	for _, row := range petTable.rows {
		pet, err := parsePetRow(petTable, row)
		if err != nil {
			return nil, err
		}
		if pet.PetTag == "" {
			return nil, fmt.Errorf("%s row %s has empty PetTag", filePet, pet.RowName)
		}
		if _, exists := result.Pets[pet.PetTag]; exists {
			return nil, fmt.Errorf("%s duplicate PetTag %s", filePet, pet.PetTag)
		}
		result.Pets[pet.PetTag] = pet
	}

	trickTable, err := readTable(dir, fileTrick)
	if err != nil {
		return nil, err
	}
	if err := trickTable.requireColumns("Name", "SkillTag", "Category", "TriggerTiming", "EnergyCost",
		"CooldownRounds", "MaxTriggerCount", "AnimationSlot", "DamageMultiplierBps", "AtomicEffects",
		"ShopTier"); err != nil {
		return nil, err
	}
	for _, row := range trickTable.rows {
		skill, err := parseSkillRow(trickTable, row, true)
		if err != nil {
			return nil, err
		}
		if skill.SkillTag == "" {
			return nil, fmt.Errorf("%s row %s has empty SkillTag", fileTrick, skill.RowName)
		}
		if _, exists := result.Tricks[skill.SkillTag]; exists {
			return nil, fmt.Errorf("%s duplicate SkillTag %s", fileTrick, skill.SkillTag)
		}
		result.Tricks[skill.SkillTag] = skill
	}

	occultismTable, err := readTable(dir, fileOccultism)
	if err != nil {
		return nil, err
	}
	if err := occultismTable.requireColumns("Name", "SkillTag", "Quality", "Category", "TriggerTiming",
		"MaxTriggerCount", "AnimationSlot", "AtomicEffects"); err != nil {
		return nil, err
	}
	for _, row := range occultismTable.rows {
		skill, err := parseSkillRow(occultismTable, row, false)
		if err != nil {
			return nil, err
		}
		if skill.SkillTag == "" {
			return nil, fmt.Errorf("%s row %s has empty SkillTag", fileOccultism, skill.RowName)
		}
		if _, exists := result.Occultisms[skill.SkillTag]; exists {
			return nil, fmt.Errorf("%s duplicate SkillTag %s", fileOccultism, skill.SkillTag)
		}
		result.Occultisms[skill.SkillTag] = skill
	}

	effectTable, err := readTable(dir, fileEffect)
	if err != nil {
		return nil, err
	}
	if err := effectTable.requireColumns("Name", "EffectTag", "SpineTag", "AttachType"); err != nil {
		return nil, err
	}
	for _, row := range effectTable.rows {
		effect := parseEffectRow(effectTable, row)
		if effect.EffectTag == "" {
			return nil, fmt.Errorf("%s row %s has empty EffectTag", fileEffect, effect.RowName)
		}
		if _, exists := result.Effects[effect.EffectTag]; exists {
			return nil, fmt.Errorf("%s duplicate EffectTag %s", fileEffect, effect.EffectTag)
		}
		result.Effects[effect.EffectTag] = effect
	}

	pillTable, err := readTable(dir, filePill)
	if err != nil {
		return nil, err
	}
	if err := pillTable.requireColumns("Name", "PillTag", "DisplayName", "ShopTier", "Price", "StatTag",
		"AddFlatValue"); err != nil {
		return nil, err
	}
	for _, row := range pillTable.rows {
		pill, err := parsePillRow(pillTable, row)
		if err != nil {
			return nil, err
		}
		if pill.PillTag == "" {
			return nil, fmt.Errorf("%s row %s has empty PillTag", filePill, pill.RowName)
		}
		if _, exists := result.Pills[pill.PillTag]; exists {
			return nil, fmt.Errorf("%s duplicate PillTag %s", filePill, pill.PillTag)
		}
		result.Pills[pill.PillTag] = pill
	}

	shopRuleTable, err := readTable(dir, fileShopRule)
	if err != nil {
		return nil, err
	}
	if err := shopRuleTable.requireColumns("Name", "ShopTier", "UnlockTurn", "SlotCount", "RollCost",
		"FreeRollsPerTurn", "TurnGold", "TierWeightsJson", "StarMultipliersJson"); err != nil {
		return nil, err
	}
	for _, row := range shopRuleTable.rows {
		rule, err := parseShopRuleRow(shopRuleTable, row)
		if err != nil {
			return nil, err
		}
		if _, exists := result.ShopRules[rule.ShopTier]; exists {
			return nil, fmt.Errorf("%s duplicate ShopTier %d", fileShopRule, rule.ShopTier)
		}
		result.ShopRules[rule.ShopTier] = rule
	}

	soloStageTable, err := readTable(dir, fileSoloStage)
	if err != nil {
		return nil, err
	}
	if err := soloStageTable.requireColumns("Name", "StageTurn", "DisplayName", "CharacterTag", "PetTag",
		"ActiveTrickTag", "OccultismTags", "bIsBoss"); err != nil {
		return nil, err
	}
	for _, row := range soloStageTable.rows {
		stage := parseSoloStageRow(soloStageTable, row)
		result.SoloStages = append(result.SoloStages, stage)
	}
	sort.Slice(result.SoloStages, func(left int, right int) bool {
		return result.SoloStages[left].StageTurn < result.SoloStages[right].StageTurn
	})

	daoBodyTable, err := readTable(dir, fileDaoBody)
	if err != nil {
		return nil, err
	}
	if err := daoBodyTable.requireColumns("Name", "DaoBodyTag", "DisplayName", "Description",
		"DerivedRulesJson", "PenaltiesJson", "MaxUnitsOverride", "bForbidSummon"); err != nil {
		return nil, err
	}
	for _, row := range daoBodyTable.rows {
		daoBody, err := parseDaoBodyRow(daoBodyTable, row)
		if err != nil {
			return nil, err
		}
		if daoBody.DaoBodyTag == "" {
			return nil, fmt.Errorf("%s row %s has empty DaoBodyTag", fileDaoBody, daoBody.RowName)
		}
		if _, exists := result.DaoBodies[daoBody.DaoBodyTag]; exists {
			return nil, fmt.Errorf("%s duplicate DaoBodyTag %s", fileDaoBody, daoBody.DaoBodyTag)
		}
		result.DaoBodies[daoBody.DaoBodyTag] = daoBody
	}

	if err := result.Validate(); err != nil {
		return nil, err
	}
	return result, nil
}

// FindSkill按技能标签查找配置行，先查招式表再查秘术表
func (c *Config) FindSkill(tag string) *SkillRow {
	if tag == "" {
		return nil
	}
	if skill, ok := c.Tricks[tag]; ok {
		return skill
	}
	if skill, ok := c.Occultisms[tag]; ok {
		return skill
	}
	return nil
}

// Summary返回各表行数摘要，供启动日志使用
func (c *Config) Summary() string {
	return fmt.Sprintf("characters=%d pets=%d tricks=%d occultisms=%d effects=%d pills=%d shopRules=%d soloStages=%d daoBodies=%d",
		len(c.Characters), len(c.Pets), len(c.Tricks), len(c.Occultisms), len(c.Effects),
		len(c.Pills), len(c.ShopRules), len(c.SoloStages), len(c.DaoBodies))
}

// Validate对全部配置做引用完整性与枚举合法性自检
func (c *Config) Validate() error {
	problems := make([]string, 0, 16)
	addProblem := func(format string, args ...interface{}) {
		if len(problems) < 40 {
			problems = append(problems, fmt.Sprintf(format, args...))
		}
	}

	for tag, character := range c.Characters {
		if tag == "" {
			addProblem("character row %s has empty tag", character.RowName)
			continue
		}
		if character.SpineTag == "" {
			addProblem("character %s missing spine tag", tag)
		}
		c.validateSkillReference(character.NormalAttackTrickTag, "character "+tag, &problems)
		c.validateSkillReference(character.ActiveTrickTag, "character "+tag, &problems)
		for _, occultismTag := range character.OccultismTags {
			if _, ok := c.Occultisms[occultismTag]; !ok {
				addProblem("character %s references unknown occultism %s", tag, occultismTag)
			}
		}
		if character.DefaultPetTag != "" {
			if _, ok := c.Pets[character.DefaultPetTag]; !ok {
				addProblem("character %s references unknown pet %s", tag, character.DefaultPetTag)
			}
		}
	}

	for tag, pet := range c.Pets {
		if pet.SpineTag == "" {
			addProblem("pet %s missing spine tag", tag)
		}
		c.validateSkillReference(pet.ActiveTrickTag, "pet "+tag, &problems)
		if pet.ActionIntervalRounds <= 0 {
			addProblem("pet %s has non positive action interval", tag)
		}
		if pet.VisualScale <= 0 {
			addProblem("pet %s has non positive visual scale %.4f", tag, pet.VisualScale)
		}
	}

	for tag, skill := range c.Tricks {
		c.validateSkillRow(skill, "trick "+tag, &problems)
		if skill.ShopTier < 0 || skill.ShopTier > 5 {
			addProblem("trick %s has shop tier %d out of range", tag, skill.ShopTier)
		}
	}
	for tag, skill := range c.Occultisms {
		c.validateSkillRow(skill, "occultism "+tag, &problems)
		if skill.Quality < 1 || skill.Quality > 5 {
			addProblem("occultism %s has quality %d out of range", tag, skill.Quality)
		}
		c.validateShopTriggerRow(skill, "occultism "+tag, &problems)
	}

	for tag, effect := range c.Effects {
		if !effectAttachTypes[effect.AttachType] {
			addProblem("effect %s has unknown attach type %s", tag, effect.AttachType)
		}
		if effect.SpineTag == "" {
			addProblem("effect %s missing spine tag", tag)
		}
	}

	pillTiers := map[int]bool{}
	for tag, pill := range c.Pills {
		if pill.ShopTier < 1 || pill.ShopTier > 5 {
			addProblem("pill %s has shop tier %d out of range", tag, pill.ShopTier)
			continue
		}
		pillTiers[pill.ShopTier] = true
		if pill.DisplayName == "" {
			addProblem("pill %s missing display name", tag)
		}
		if pill.StatTag != "" {
			if _, ok := ResolveStatKind(pill.StatTag); !ok {
				addProblem("pill %s references unknown stat tag %s", tag, pill.StatTag)
			}
		}
		for index, modifier := range pill.Modifiers {
			if _, ok := ResolveStatKind(modifier.StatTag); !ok {
				addProblem("pill %s modifier %d references unknown stat tag %s", tag, index, modifier.StatTag)
			}
			if modifier.Value == 0 || math.IsNaN(modifier.Value) || math.IsInf(modifier.Value, 0) {
				addProblem("pill %s modifier %d has invalid value %v", tag, index, modifier.Value)
			}
		}
		if pill.StatTag == "" && len(pill.Modifiers) == 0 && pill.GoldPerTurn <= 0 {
			addProblem("pill %s has no stat modifier or gold effect", tag)
		}
		if pill.Price <= 0 {
			addProblem("pill %s has non positive price", tag)
		}
		if pill.GoldPerTurn < 0 {
			addProblem("pill %s has negative gold per turn %d", tag, pill.GoldPerTurn)
		}
		if pill.MaxStacks < 0 {
			addProblem("pill %s has negative max stacks %d", tag, pill.MaxStacks)
		}
		if pill.IsNextBattleOnly && pill.GoldPerTurn > 0 {
			addProblem("pill %s cannot combine IsNextBattleOnly with GoldPerTurn", tag)
		}
		if pill.TagCategory != "" && !pillTagCategories[pill.TagCategory] {
			addProblem("pill %s has unknown tag category %s", tag, pill.TagCategory)
		}
	}
	for tier := 1; tier <= 5; tier++ {
		if !pillTiers[tier] {
			addProblem("pill table has no row for shop tier %d", tier)
		}
	}

	for tier := 1; tier <= 5; tier++ {
		rule, ok := c.ShopRules[tier]
		if !ok {
			addProblem("shop rule table has no row for shop tier %d", tier)
			continue
		}
		if rule.SlotCount <= 0 || rule.TurnGold <= 0 || rule.FreeRollsPerTurn < 0 || rule.RollCost < 0 {
			addProblem("shop rule tier %d has invalid economy fields", tier)
		}
		totalWeight := 0
		for weightTier, weight := range rule.TierWeights {
			if weightTier < 1 || weightTier > 5 || weight < 0 {
				addProblem("shop rule tier %d has invalid weight entry %d", tier, weightTier)
			}
			totalWeight += weight
		}
		if totalWeight <= 0 {
			addProblem("shop rule tier %d has no positive tier weight", tier)
		}
		for star := 1; star <= 3; star++ {
			if _, ok := rule.StarMultipliers[star]; !ok {
				addProblem("shop rule tier %d missing star multiplier %d", tier, star)
			}
		}
	}

	stageTurns := map[int]bool{}
	for _, stage := range c.SoloStages {
		if stage.StageTurn < 1 || stage.StageTurn > 15 {
			addProblem("solo stage %s has turn %d out of range", stage.RowName, stage.StageTurn)
			continue
		}
		if stageTurns[stage.StageTurn] {
			addProblem("solo stage turn %d is duplicated", stage.StageTurn)
		}
		stageTurns[stage.StageTurn] = true
		if _, ok := c.Characters[stage.CharacterTag]; !ok {
			addProblem("solo stage %s references unknown character %s", stage.RowName, stage.CharacterTag)
		}
		if stage.PetTag != "" {
			if _, ok := c.Pets[stage.PetTag]; !ok {
				addProblem("solo stage %s references unknown pet %s", stage.RowName, stage.PetTag)
			}
		}
		c.validateSkillReference(stage.ActiveTrickTag, "solo stage "+stage.RowName, &problems)
		for _, occultismTag := range stage.OccultismTags {
			if _, ok := c.Occultisms[occultismTag]; !ok {
				addProblem("solo stage %s references unknown occultism %s", stage.RowName, occultismTag)
			}
		}
	}
	for turn := 1; turn <= 15; turn++ {
		if !stageTurns[turn] {
			addProblem("solo stage table has no row for turn %d", turn)
		}
	}

	if len(c.DaoBodies) == 0 {
		addProblem("dao body table has no rows")
	}
	for tag, daoBody := range c.DaoBodies {
		c.validateDaoBodyRow(tag, daoBody, &problems)
	}

	if len(problems) > 0 {
		sort.Strings(problems)
		return fmt.Errorf("config validation failed: %s", strings.Join(problems, "; "))
	}
	return nil
}

// validateShopTriggerRow校验秘术的商店触发字段与结构化效果配置。
func (c *Config) validateShopTriggerRow(skill *SkillRow, owner string, problems *[]string) {
	if skill.ShopTriggerTiming == "" {
		if skill.ShopMaxTriggersPerTurn != 0 {
			*problems = append(*problems, fmt.Sprintf("%s sets ShopMaxTriggersPerTurn without ShopTriggerTiming", owner))
		}
		if skill.ShopEffect != nil {
			*problems = append(*problems, fmt.Sprintf("%s sets ShopEffectJson without ShopTriggerTiming", owner))
		}
		return
	}
	if !shopTriggerTimings[skill.ShopTriggerTiming] {
		*problems = append(*problems, fmt.Sprintf("%s has unknown shop trigger timing %s", owner, skill.ShopTriggerTiming))
	}
	if skill.ShopMaxTriggersPerTurn <= 0 {
		*problems = append(*problems, fmt.Sprintf("%s has non positive ShopMaxTriggersPerTurn %d", owner, skill.ShopMaxTriggersPerTurn))
	}
	if skill.ShopEffect == nil {
		*problems = append(*problems, fmt.Sprintf("%s missing ShopEffectJson", owner))
		return
	}
	effect := skill.ShopEffect
	if effect.MinRemainingGold < 0 || effect.EveryNRolls < 0 || effect.PerGoldSpent < 0 ||
		effect.GoldBonus < 0 || effect.FreeRollsBonus < 0 {
		*problems = append(*problems, fmt.Sprintf("%s shop effect has negative numeric field", owner))
	}
	for _, kind := range effect.ItemKinds {
		if !shopItemKinds[kind] {
			*problems = append(*problems, fmt.Sprintf("%s shop effect references unknown item kind %s", owner, kind))
		}
	}
	for index, gold := range effect.NextTurnGoldByStar {
		if gold < 0 {
			*problems = append(*problems, fmt.Sprintf("%s shop effect next_turn_gold_by_star[%d] is negative", owner, index))
		}
	}
	for index, modifier := range effect.PermanentStats {
		if _, ok := ResolveStatKind(modifier.StatTag); !ok {
			*problems = append(*problems, fmt.Sprintf("%s shop effect permanent_stats[%d] unknown stat tag %s", owner, index, modifier.StatTag))
		}
		if modifier.Value == 0 || math.IsNaN(modifier.Value) || math.IsInf(modifier.Value, 0) {
			*problems = append(*problems, fmt.Sprintf("%s shop effect permanent_stats[%d] invalid value %v", owner, index, modifier.Value))
		}
	}
	for index, modifier := range effect.RandomPermanentStats {
		if _, ok := ResolveStatKind(modifier.StatTag); !ok {
			*problems = append(*problems, fmt.Sprintf("%s shop effect random_permanent_stats[%d] unknown stat tag %s", owner, index, modifier.StatTag))
		}
		if modifier.Value == 0 || math.IsNaN(modifier.Value) || math.IsInf(modifier.Value, 0) {
			*problems = append(*problems, fmt.Sprintf("%s shop effect random_permanent_stats[%d] invalid value %v", owner, index, modifier.Value))
		}
	}
	hasReward := len(effect.NextTurnGoldByStar) > 0 || effect.GoldBonus > 0 || effect.FreeRollsBonus > 0 ||
		len(effect.PermanentStats) > 0 || len(effect.RandomPermanentStats) > 0
	if !hasReward {
		*problems = append(*problems, fmt.Sprintf("%s shop effect defines no reward", owner))
	}
}

// validateDaoBodyRow校验单条道体元数据与派生参数合法性。
func (c *Config) validateDaoBodyRow(tag string, daoBody *DaoBodyRow, problems *[]string) {
	owner := "dao body " + tag
	if daoBody.DisplayName == "" {
		*problems = append(*problems, fmt.Sprintf("%s missing display name", owner))
	}
	if daoBody.Description == "" {
		*problems = append(*problems, fmt.Sprintf("%s missing description", owner))
	}
	if daoBody.MaxUnitsOverride < 0 {
		*problems = append(*problems, fmt.Sprintf("%s has negative MaxUnitsOverride %d", owner, daoBody.MaxUnitsOverride))
	}
	rules := daoBody.DerivedRules
	nonNegativeFields := map[string]float64{
		"pet_damage_per_defense_bps":         rules.PetDamagePerDefenseBps,
		"pet_damage_cap_bps":                 rules.PetDamageCapBps,
		"round_shield_defense_pct":           rules.RoundShieldDefensePct,
		"crit_per_speed_bps":                 rules.CritPerSpeedBps,
		"crit_cap_bps":                       rules.CritCapBps,
		"crit_overflow_ratio":                rules.CritOverflowRatio,
		"crit_damage_cap_bps":                rules.CritDamageCapBps,
		"dot_per_max_hp_bps":                 rules.DotPerMaxHpBps,
		"dot_cap_bps":                        rules.DotCapBps,
		"big_hit_energy_gain":                rules.BigHitEnergyGain,
		"final_damage_per_empty_slot_bps":    rules.FinalDamagePerEmptySlotBps,
		"final_reduction_per_empty_slot_bps": rules.FinalReductionPerEmptySlotBps,
		"counter_per_defense_bps":            rules.CounterPerDefenseBps,
		"counter_cap_bps":                    rules.CounterCapBps,
		"counter_defense_damage_bps":         rules.CounterDefenseDamageBps,
	}
	hasPositiveRule := false
	for fieldName, value := range nonNegativeFields {
		if value < 0 || math.IsNaN(value) || math.IsInf(value, 0) {
			*problems = append(*problems, fmt.Sprintf("%s derived rule %s has invalid value %v", owner, fieldName, value))
		}
		if value > 0 {
			hasPositiveRule = true
		}
	}
	if !hasPositiveRule {
		*problems = append(*problems, fmt.Sprintf("%s has no positive derived rule", owner))
	}
	if daoBody.Penalties.AttackPenaltyBps > 0 {
		*problems = append(*problems, fmt.Sprintf("%s attack_penalty_bps must be <= 0", owner))
	}
	if daoBody.Penalties.MaxHpPenaltyBps > 0 {
		*problems = append(*problems, fmt.Sprintf("%s max_hp_penalty_bps must be <= 0", owner))
	}
	if daoBody.Penalties.DodgeOverride != nil && *daoBody.Penalties.DodgeOverride < 0 {
		*problems = append(*problems, fmt.Sprintf("%s dodge_override must be >= 0", owner))
	}
	c.validateSkillReference(daoBody.OnBattleStartSkillTag, owner, problems)
	c.validateSkillReference(daoBody.OnRoundStartSkillTag, owner, problems)
}

// validateSkillReference确认引用的技能标签能在招式表或秘术表里找到
func (c *Config) validateSkillReference(tag string, owner string, problems *[]string) {
	if tag == "" {
		return
	}
	if c.FindSkill(tag) == nil {
		*problems = append(*problems, fmt.Sprintf("%s references unknown skill %s", owner, tag))
	}
}

// validateSkillRow校验单条技能配置行的枚举取值与引用完整性
func (c *Config) validateSkillRow(skill *SkillRow, owner string, problems *[]string) {
	if !skillCategories[skill.Category] {
		*problems = append(*problems, fmt.Sprintf("%s has unknown category %s", owner, skill.Category))
	}
	if !triggerTimings[skill.TriggerTiming] {
		*problems = append(*problems, fmt.Sprintf("%s has unknown trigger timing %s", owner, skill.TriggerTiming))
	}
	if !animationSlots[skill.AnimationSlot] {
		*problems = append(*problems, fmt.Sprintf("%s has unknown animation slot %s", owner, skill.AnimationSlot))
	}
	for effectTag, effectName := range map[string]string{
		skill.CastEffectTag:       "cast",
		skill.ProjectileEffectTag: "projectile",
		skill.HitEffectTag:        "hit",
	} {
		if effectTag == "" {
			continue
		}
		if _, ok := c.Effects[effectTag]; !ok {
			*problems = append(*problems, fmt.Sprintf("%s references unknown %s effect %s", owner, effectName, effectTag))
		}
	}

	for index, effect := range skill.AtomicEffects {
		prefix := fmt.Sprintf("%s effect %d", owner, index)
		if !atomicEffectTypes[effect.EffectType] {
			*problems = append(*problems, fmt.Sprintf("%s has unknown type %s", prefix, effect.EffectType))
		}
		if !scaleStats[effect.ScaleStat] {
			*problems = append(*problems, fmt.Sprintf("%s has unknown scale stat %s", prefix, effect.ScaleStat))
		}
		if !modifierOps[effect.ModifierOp] {
			*problems = append(*problems, fmt.Sprintf("%s has unknown modifier op %s", prefix, effect.ModifierOp))
		}
		if !tickTimings[effect.TickTiming] {
			*problems = append(*problems, fmt.Sprintf("%s has unknown tick timing %s", prefix, effect.TickTiming))
		}
		if !refreshPolicies[effect.RefreshPolicy] {
			*problems = append(*problems, fmt.Sprintf("%s has unknown refresh policy %s", prefix, effect.RefreshPolicy))
		}
		if !dotKinds[effect.DotKind] {
			*problems = append(*problems, fmt.Sprintf("%s has unknown dot kind %s", prefix, effect.DotKind))
		}
		if !effectConditions[effect.Condition] {
			*problems = append(*problems, fmt.Sprintf("%s has unknown condition %s", prefix, effect.Condition))
		}
		if effect.StatTag != "" {
			if _, ok := ResolveStatKind(effect.StatTag); !ok {
				*problems = append(*problems, fmt.Sprintf("%s references unknown stat tag %s", prefix, effect.StatTag))
			}
		}
		if effect.MaxStacks < 1 {
			*problems = append(*problems, fmt.Sprintf("%s has invalid max stacks %d", prefix, effect.MaxStacks))
		}
		if effect.ChanceBps < 0 || effect.ChanceBps > 10000 {
			*problems = append(*problems, fmt.Sprintf("%s has chance %d out of range", prefix, effect.ChanceBps))
		}
	}
}
