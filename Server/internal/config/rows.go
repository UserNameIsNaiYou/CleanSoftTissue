package config

import (
	"encoding/json"
	"fmt"
	"strconv"
	"strings"
)

// StatKind表示面板属性下标，与UnitAttributeSet的属性一一对应
type StatKind int

const (
	StatAttack StatKind = iota
	StatDefense
	StatMaxHP
	StatSpeed
	StatCrit
	StatCombo
	StatDodge
	StatCounter
	StatStun
	StatLifeSteal
	StatAntiCrit
	StatAntiCombo
	StatAntiDodge
	StatAntiCounter
	StatAntiStun
	StatAntiLifeSteal
	StatCritDamageBonus
	StatCritDamageReduction
	StatFinalDamageBonus
	StatFinalDamageReduction
	StatPetDamageBonus
	StatPetDamageReduction
	StatHealBonus
	StatCount
)

// StatArraySize表示面板属性数组长度，类型为int以便直接用于数组类型
const StatArraySize = int(StatHealBonus) + 1

// statTagToKind把配置表里的属性标签映射为面板属性下标
var statTagToKind = map[string]StatKind{
	"Battle.Stat.Attack":               StatAttack,
	"Battle.Stat.Defense":              StatDefense,
	"Battle.Stat.MaxHP":                StatMaxHP,
	"Battle.Stat.Speed":                StatSpeed,
	"Battle.Stat.Crit":                 StatCrit,
	"Battle.Stat.Combo":                StatCombo,
	"Battle.Stat.Dodge":                StatDodge,
	"Battle.Stat.Counter":              StatCounter,
	"Battle.Stat.Stun":                 StatStun,
	"Battle.Stat.LifeSteal":            StatLifeSteal,
	"Battle.Stat.AntiCrit":             StatAntiCrit,
	"Battle.Stat.AntiCombo":            StatAntiCombo,
	"Battle.Stat.AntiDodge":            StatAntiDodge,
	"Battle.Stat.AntiCounter":          StatAntiCounter,
	"Battle.Stat.AntiStun":             StatAntiStun,
	"Battle.Stat.AntiLifeSteal":        StatAntiLifeSteal,
	"Battle.Stat.CritDamageBonus":      StatCritDamageBonus,
	"Battle.Stat.CritDamageReduction":  StatCritDamageReduction,
	"Battle.Stat.FinalDamageBonus":     StatFinalDamageBonus,
	"Battle.Stat.FinalDamageReduction": StatFinalDamageReduction,
	"Battle.Stat.PetDamageBonus":       StatPetDamageBonus,
	"Battle.Stat.PetDamageReduction":   StatPetDamageReduction,
	"Battle.Stat.HealBonus":            StatHealBonus,
}

// ResolveStatKind按属性标签解析面板属性下标
func ResolveStatKind(tag string) (StatKind, bool) {
	kind, ok := statTagToKind[tag]
	return kind, ok
}

// StatTagNames返回全部合法属性标签
func StatTagNames() []string {
	names := make([]string, 0, len(statTagToKind))
	for tag := range statTagToKind {
		names = append(names, tag)
	}
	return names
}

// AttributeFieldNames按StatKind顺序给出CSV里Attributes结构体的字段名
var AttributeFieldNames = [StatArraySize]string{
	"Attack", "Defense", "MaxHp", "Speed", "Crit", "Combo", "Dodge", "Counter", "Stun", "LifeSteal",
	"AntiCrit", "AntiCombo", "AntiDodge", "AntiCounter", "AntiStun", "AntiLifeSteal",
	"CritDamageBonus", "CritDamageReduction", "FinalBonus", "FinalReduction",
	"PetDamageBonus", "PetDamageReduction", "HealBonus",
}

// DefaultAttributes返回与FBattleAttributeValues一致的默认面板
func DefaultAttributes() [StatArraySize]float64 {
	defaults := [StatArraySize]float64{}
	defaults[StatAttack] = 600
	defaults[StatDefense] = 300
	defaults[StatMaxHP] = 20000
	defaults[StatSpeed] = 100
	return defaults
}

// AtomicEffect表示一条原子效果规格
type AtomicEffect struct {
	EffectType                string
	AffectEnemySide           bool
	ScaleStat                 string
	MultiplierBps             int
	LostHpRatioBonusBps       int
	FlatValue                 float64
	ChanceBps                 int
	CanCrit                   bool
	IgnoreDodge               bool
	IsPetDamage               bool
	BuffID                    int
	StatTag                   string
	StateTag                  string
	ModifierOp                string
	Magnitude                 float64
	Duration                  int
	TickTiming                string
	MaxStacks                 int
	RefreshPolicy             string
	ExtendDurationIfPresent   bool
	DotKind                   string
	Condition                 string
	ConditionTag              string
	ConditionThresholdPercent float64
	ConditionalBonusBps       int
	ExtraActionTag            string
	ProcChanceBps             int
}

// SkillRow表示DT_Trick与DT_Occultism共用的技能配置行
type SkillRow struct {
	RowName             string
	SkillTag            string
	SkillID             int
	DisplayName         string
	Description         string
	Category            string
	LuaModulePath       string
	TriggerTiming       string
	EnergyCost          int
	CooldownRounds      int
	MaxTriggerCount     int
	AnimationSlot       string
	DamageMultiplierBps int
	IconPath            string
	CastEffectTag       string
	ProjectileEffectTag string
	HitEffectTag        string
	AtomicEffects       []AtomicEffect
	Quality             int
	ShopTier            int
	IsTrick             bool
}

// CharacterRow表示DT_Character的角色配置行
type CharacterRow struct {
	RowName              string
	CharacterTag         string
	CharacterID          int
	DisplayName          string
	IsHero               bool
	IsBoss               bool
	Quality              int
	SpineTag             string
	Attributes           [StatArraySize]float64
	MaxEnergy            float64
	NormalAttackTrickTag string
	ActiveTrickTag       string
	OccultismTags        []string
	DefaultPetTag        string
	PortraitPath         string
	VisualScale          float64
}

// PetRow表示DT_Pet的灵宠配置行
type PetRow struct {
	RowName              string
	PetTag               string
	PetID                int
	DisplayName          string
	Quality              int
	SpineTag             string
	BonusAttack          float64
	BonusDefense         float64
	BonusMaxHP           float64
	ActiveTrickTag       string
	ActionIntervalRounds int
	OccultismTags        []string
	ActiveSkillID        int
	PortraitPath         string
	VisualScale          float64
}

// EffectRow表示DT_BattleEffect的特效配置行
type EffectRow struct {
	RowName         string
	EffectTag       string
	EffectID        int
	EffectKey       string
	SpineTag        string
	AttachType      string
	OffsetX         float64
	OffsetY         float64
	Scale           float64
	MoveSpeed       float64
	AnimationName   string
	DurationSeconds float64
}

// PillRow表示DT_Pill的丹药配置行
type PillRow struct {
	RowName      string
	PillTag      string
	DisplayName  string
	ShopTier     int
	Price        int
	StatTag      string
	AddFlatValue float64
	IconPath     string
}

// ShopRuleRow表示DT_ShopRule的商店等级规则行
type ShopRuleRow struct {
	RowName          string
	ShopTier         int
	UnlockTurn       int
	SlotCount        int
	RollCost         int
	FreeRollsPerTurn int
	TurnGold         int
	TierWeights      map[int]int
	StarMultipliers  map[int]int
}

// SoloStageRow表示DT_SoloStage的单机爬塔关卡行
type SoloStageRow struct {
	RowName        string
	StageTurn      int
	DisplayName    string
	CharacterTag   string
	PetTag         string
	ActiveTrickTag string
	OccultismTags  []string
	IsBoss         bool
}

// readTextField按键名读取文本字段
func readTextField(structValue value, name string, fallback string) string {
	field, ok := structValue.field(name)
	if !ok || !field.present() {
		return fallback
	}
	return field.text()
}

// readIntField按键名读取整数字段
func readIntField(structValue value, name string, fallback int) int {
	field, ok := structValue.field(name)
	if !ok || !field.present() {
		return fallback
	}
	return field.int()
}

// readFloatField按键名读取浮点字段
func readFloatField(structValue value, name string, fallback float64) float64 {
	field, ok := structValue.field(name)
	if !ok || !field.present() {
		return fallback
	}
	return field.float()
}

// readBoolField按键名读取布尔字段
func readBoolField(structValue value, name string, fallback bool) bool {
	field, ok := structValue.field(name)
	if !ok || !field.present() {
		return fallback
	}
	return field.boolean()
}

// readTagField按键名读取GameplayTag字段
func readTagField(structValue value, name string) string {
	field, ok := structValue.field(name)
	if !ok {
		return ""
	}
	return field.tag()
}

// readTagArrayField按键名读取GameplayTag数组字段
func readTagArrayField(structValue value, name string) []string {
	field, ok := structValue.field(name)
	if !ok {
		return nil
	}
	items := field.array()
	tags := make([]string, 0, len(items))
	for _, item := range items {
		tag := item.tag()
		if tag != "" {
			tags = append(tags, tag)
		}
	}
	return tags
}

// parseAtomicEffects把原子效果数组文本解析为规格列表
func parseAtomicEffects(cell string) []AtomicEffect {
	if strings.TrimSpace(cell) == "" {
		return nil
	}
	parsed := parseValue(cell)
	items := parsed.array()
	effects := make([]AtomicEffect, 0, len(items))
	for _, item := range items {
		if item.kind != kindStruct {
			continue
		}
		effects = append(effects, parseAtomicEffect(item))
	}
	return effects
}

// parseAtomicEffect按FBattleAtomicEffectSpec的默认值解析单条原子效果
func parseAtomicEffect(structValue value) AtomicEffect {
	effect := AtomicEffect{
		EffectType:      "DirectDamage",
		AffectEnemySide: true,
		ScaleStat:       "Attack",
		MultiplierBps:   10000,
		ChanceBps:       10000,
		CanCrit:         true,
		ModifierOp:      "AddPercentBps",
		Duration:        1,
		TickTiming:      "RoundStart",
		MaxStacks:       1,
		RefreshPolicy:   "RefreshDuration",
		DotKind:         "Damage",
		Condition:       "None",
		ProcChanceBps:   10000,
	}
	effect.EffectType = readTextField(structValue, "EffectType", effect.EffectType)
	effect.AffectEnemySide = readBoolField(structValue, "bAffectEnemySide", effect.AffectEnemySide)
	effect.ScaleStat = readTextField(structValue, "ScaleStat", effect.ScaleStat)
	effect.MultiplierBps = readIntField(structValue, "MultiplierBps", effect.MultiplierBps)
	effect.LostHpRatioBonusBps = readIntField(structValue, "LostHpRatioBonusBps", 0)
	effect.FlatValue = readFloatField(structValue, "FlatValue", 0)
	effect.ChanceBps = readIntField(structValue, "ChanceBps", effect.ChanceBps)
	effect.CanCrit = readBoolField(structValue, "bCanCrit", effect.CanCrit)
	effect.IgnoreDodge = readBoolField(structValue, "bIgnoreDodge", effect.IgnoreDodge)
	effect.IsPetDamage = readBoolField(structValue, "bIsPetDamage", effect.IsPetDamage)
	effect.BuffID = readIntField(structValue, "BuffId", 0)
	effect.StatTag = readTagField(structValue, "StatTag")
	effect.StateTag = readTagField(structValue, "StateTag")
	effect.ModifierOp = readTextField(structValue, "ModifierOp", effect.ModifierOp)
	effect.Magnitude = readFloatField(structValue, "Magnitude", 0)
	effect.Duration = readIntField(structValue, "Duration", effect.Duration)
	effect.TickTiming = readTextField(structValue, "TickTiming", effect.TickTiming)
	effect.MaxStacks = readIntField(structValue, "MaxStacks", effect.MaxStacks)
	effect.RefreshPolicy = readTextField(structValue, "RefreshPolicy", effect.RefreshPolicy)
	effect.ExtendDurationIfPresent = readBoolField(structValue, "bExtendDurationIfPresent", false)
	effect.DotKind = readTextField(structValue, "DotKind", effect.DotKind)
	effect.Condition = readTextField(structValue, "Condition", effect.Condition)
	effect.ConditionTag = readTagField(structValue, "ConditionTag")
	effect.ConditionThresholdPercent = readFloatField(structValue, "ConditionThresholdPercent", 0)
	effect.ConditionalBonusBps = readIntField(structValue, "ConditionalBonusBps", 0)
	effect.ExtraActionTag = readTagField(structValue, "ExtraActionTag")
	effect.ProcChanceBps = readIntField(structValue, "ProcChanceBps", effect.ProcChanceBps)
	return effect
}

// parseSkillRow解析DT_Trick或DT_Occultism的一行
func parseSkillRow(sourceTable *table, row []string, isTrick bool) *SkillRow {
	skill := &SkillRow{
		RowName:             sourceTable.cell(row, "Name"),
		SkillTag:            parseTagCell(sourceTable.cell(row, "SkillTag")),
		DisplayName:         sourceTable.cell(row, "DisplayName"),
		Description:         sourceTable.cell(row, "Description"),
		Category:            sourceTable.cell(row, "Category"),
		LuaModulePath:       sourceTable.cell(row, "LuaModulePath"),
		TriggerTiming:       sourceTable.cell(row, "TriggerTiming"),
		AnimationSlot:       sourceTable.cell(row, "AnimationSlot"),
		IconPath:            sourceTable.cell(row, "IconPath"),
		CastEffectTag:       parseTagCell(sourceTable.cell(row, "CastEffectTag")),
		ProjectileEffectTag: parseTagCell(sourceTable.cell(row, "ProjectileEffectTag")),
		HitEffectTag:        parseTagCell(sourceTable.cell(row, "HitEffectTag")),
		IsTrick:             isTrick,
	}
	skill.SkillID = parseIntText(sourceTable.cell(row, "SkillID"))
	skill.EnergyCost = parseIntText(sourceTable.cell(row, "EnergyCost"))
	skill.CooldownRounds = parseIntText(sourceTable.cell(row, "CooldownRounds"))
	skill.MaxTriggerCount = parseIntText(sourceTable.cell(row, "MaxTriggerCount"))
	skill.DamageMultiplierBps = parseIntText(sourceTable.cell(row, "DamageMultiplierBps"))
	skill.Quality = parseIntText(sourceTable.cell(row, "Quality"))
	skill.ShopTier = parseIntText(sourceTable.cell(row, "ShopTier"))
	skill.AtomicEffects = parseAtomicEffects(sourceTable.cell(row, "AtomicEffects"))
	if skill.SkillTag == "" {
		skill.SkillTag = skill.RowName
	}
	return skill
}

// parseCharacterRow解析DT_Character的一行
func parseCharacterRow(sourceTable *table, row []string) *CharacterRow {
	character := &CharacterRow{
		RowName:      sourceTable.cell(row, "Name"),
		CharacterTag: parseTagCell(sourceTable.cell(row, "CharacterTag")),
		DisplayName:  sourceTable.cell(row, "DisplayName"),
		SpineTag:     parseTagCell(sourceTable.cell(row, "SpineTag")),
		PortraitPath: sourceTable.cell(row, "PortraitPath"),
		Attributes:   DefaultAttributes(),
	}
	character.CharacterID = parseIntText(sourceTable.cell(row, "CharacterID"))
	character.Quality = parseIntText(sourceTable.cell(row, "Quality"))
	character.IsHero = strings.EqualFold(sourceTable.cell(row, "bIsHero"), "True")
	character.IsBoss = strings.EqualFold(sourceTable.cell(row, "bIsBoss"), "True")
	character.VisualScale = parseFloatText(sourceTable.cell(row, "VisualScale"), 1)
	character.MaxEnergy = 10000
	character.NormalAttackTrickTag = parseTagCell(sourceTable.cell(row, "NormalAttackTrickTag"))
	character.ActiveTrickTag = parseTagCell(sourceTable.cell(row, "ActiveTrickTag"))
	character.DefaultPetTag = parseTagCell(sourceTable.cell(row, "DefaultPetTag"))
	character.OccultismTags = parseTagArrayCell(sourceTable.cell(row, "OccultismTags"))

	attributesCell := sourceTable.cell(row, "Attributes")
	if strings.TrimSpace(attributesCell) != "" {
		parsed := parseValue(attributesCell)
		for kind := StatKind(0); kind < StatCount; kind++ {
			fieldName := AttributeFieldNames[kind]
			if field, ok := parsed.field(fieldName); ok {
				character.Attributes[kind] = field.float()
			}
		}
		if maxEnergy, ok := parsed.field("MaxEnergy"); ok {
			character.MaxEnergy = maxEnergy.float()
		}
	}
	return character
}

// parsePetRow解析DT_Pet的一行
func parsePetRow(sourceTable *table, row []string) *PetRow {
	pet := &PetRow{
		RowName:      sourceTable.cell(row, "Name"),
		PetTag:       parseTagCell(sourceTable.cell(row, "PetTag")),
		DisplayName:  sourceTable.cell(row, "DisplayName"),
		SpineTag:     parseTagCell(sourceTable.cell(row, "SpineTag")),
		PortraitPath: sourceTable.cell(row, "PortraitPath"),
	}
	pet.PetID = parseIntText(sourceTable.cell(row, "PetID"))
	pet.Quality = parseIntText(sourceTable.cell(row, "Quality"))
	pet.BonusAttack = parseFloatText(sourceTable.cell(row, "BonusAttack"), 0)
	pet.BonusDefense = parseFloatText(sourceTable.cell(row, "BonusDefense"), 0)
	pet.BonusMaxHP = parseFloatText(sourceTable.cell(row, "BonusMaxHP"), 0)
	pet.ActiveTrickTag = parseTagCell(sourceTable.cell(row, "ActiveTrickTag"))
	pet.ActionIntervalRounds = parseIntText(sourceTable.cell(row, "ActionIntervalRounds"))
	pet.ActiveSkillID = parseIntText(sourceTable.cell(row, "ActiveSkillID"))
	pet.OccultismTags = parseTagArrayCell(sourceTable.cell(row, "OccultismTags"))
	pet.VisualScale = parseFloatText(sourceTable.cell(row, "VisualScale"), 1)
	return pet
}

// parseEffectRow解析DT_BattleEffect的一行
func parseEffectRow(sourceTable *table, row []string) *EffectRow {
	effect := &EffectRow{
		RowName:       sourceTable.cell(row, "Name"),
		EffectTag:     parseTagCell(sourceTable.cell(row, "EffectTag")),
		EffectKey:     sourceTable.cell(row, "EffectKey"),
		SpineTag:      parseTagCell(sourceTable.cell(row, "SpineTag")),
		AttachType:    sourceTable.cell(row, "AttachType"),
		AnimationName: sourceTable.cell(row, "AnimationName"),
	}
	effect.EffectID = parseIntText(sourceTable.cell(row, "EffectID"))
	effect.Scale = parseFloatText(sourceTable.cell(row, "Scale"), 1)
	effect.MoveSpeed = parseFloatText(sourceTable.cell(row, "MoveSpeed"), 0)
	effect.DurationSeconds = parseFloatText(sourceTable.cell(row, "DurationSeconds"), 0)

	offsetCell := sourceTable.cell(row, "Offset")
	if strings.TrimSpace(offsetCell) != "" {
		parsed := parseValue(offsetCell)
		if xValue, ok := parsed.field("X"); ok {
			effect.OffsetX = xValue.float()
		}
		if yValue, ok := parsed.field("Y"); ok {
			effect.OffsetY = yValue.float()
		}
	}
	return effect
}

// parsePillRow解析DT_Pill的一行
func parsePillRow(sourceTable *table, row []string) *PillRow {
	pill := &PillRow{
		RowName:     sourceTable.cell(row, "Name"),
		PillTag:     sourceTable.cell(row, "PillTag"),
		DisplayName: sourceTable.cell(row, "DisplayName"),
		StatTag:     parseTagCell(sourceTable.cell(row, "StatTag")),
		IconPath:    sourceTable.cell(row, "IconPath"),
	}
	pill.ShopTier = parseIntText(sourceTable.cell(row, "ShopTier"))
	pill.Price = parseIntText(sourceTable.cell(row, "Price"))
	pill.AddFlatValue = parseFloatText(sourceTable.cell(row, "AddFlatValue"), 0)
	return pill
}

// parseShopRuleRow解析DT_ShopRule的一行
func parseShopRuleRow(sourceTable *table, row []string) (*ShopRuleRow, error) {
	rule := &ShopRuleRow{
		RowName:  sourceTable.cell(row, "Name"),
		ShopTier: parseIntText(sourceTable.cell(row, "ShopTier")),
	}
	rule.UnlockTurn = parseIntText(sourceTable.cell(row, "UnlockTurn"))
	rule.SlotCount = parseIntText(sourceTable.cell(row, "SlotCount"))
	rule.RollCost = parseIntText(sourceTable.cell(row, "RollCost"))
	rule.FreeRollsPerTurn = parseIntText(sourceTable.cell(row, "FreeRollsPerTurn"))
	rule.TurnGold = parseIntText(sourceTable.cell(row, "TurnGold"))

	tierWeights, err := parseIntKeyedJSON(sourceTable.cell(row, "TierWeightsJson"))
	if err != nil {
		return nil, fmt.Errorf("%s TierWeightsJson invalid: %w", rule.RowName, err)
	}
	starMultipliers, err := parseIntKeyedJSON(sourceTable.cell(row, "StarMultipliersJson"))
	if err != nil {
		return nil, fmt.Errorf("%s StarMultipliersJson invalid: %w", rule.RowName, err)
	}
	rule.TierWeights = tierWeights
	rule.StarMultipliers = starMultipliers
	return rule, nil
}

// parseSoloStageRow解析DT_SoloStage的一行
func parseSoloStageRow(sourceTable *table, row []string) *SoloStageRow {
	stage := &SoloStageRow{
		RowName:        sourceTable.cell(row, "Name"),
		DisplayName:    sourceTable.cell(row, "DisplayName"),
		CharacterTag:   parseTagCell(sourceTable.cell(row, "CharacterTag")),
		PetTag:         parseTagCell(sourceTable.cell(row, "PetTag")),
		ActiveTrickTag: parseTagCell(sourceTable.cell(row, "ActiveTrickTag")),
		OccultismTags:  parseTagArrayCell(sourceTable.cell(row, "OccultismTags")),
	}
	stage.StageTurn = parseIntText(sourceTable.cell(row, "StageTurn"))
	stage.IsBoss = strings.EqualFold(sourceTable.cell(row, "bIsBoss"), "True")
	return stage
}

// parseTagCell解析单个GameplayTag单元格
func parseTagCell(cell string) string {
	if strings.TrimSpace(cell) == "" {
		return ""
	}
	return parseValue(cell).tag()
}

// parseTagArrayCell解析GameplayTag数组单元格
func parseTagArrayCell(cell string) []string {
	if strings.TrimSpace(cell) == "" {
		return nil
	}
	items := parseValue(cell).array()
	tags := make([]string, 0, len(items))
	for _, item := range items {
		tag := item.tag()
		if tag != "" {
			tags = append(tags, tag)
		}
	}
	return tags
}

// parseIntText解析整数文本，失败时返回0
func parseIntText(cell string) int {
	trimmed := strings.TrimSpace(cell)
	if trimmed == "" {
		return 0
	}
	parsed, err := strconv.Atoi(trimmed)
	if err != nil {
		return int(parseFloatText(trimmed, 0))
	}
	return parsed
}

// parseFloatText解析浮点文本，失败时返回兜底值
func parseFloatText(cell string, fallback float64) float64 {
	trimmed := strings.TrimSpace(cell)
	if trimmed == "" {
		return fallback
	}
	parsed, err := strconv.ParseFloat(trimmed, 64)
	if err != nil {
		return fallback
	}
	return parsed
}

// parseIntKeyedJSON解析以数字字符串为键的JSON对象
func parseIntKeyedJSON(cell string) (map[int]int, error) {
	trimmed := strings.TrimSpace(cell)
	if trimmed == "" {
		return map[int]int{}, nil
	}
	raw := map[string]int{}
	if err := json.Unmarshal([]byte(trimmed), &raw); err != nil {
		return nil, err
	}
	result := make(map[int]int, len(raw))
	for key, weight := range raw {
		parsedKey, err := strconv.Atoi(key)
		if err != nil {
			return nil, fmt.Errorf("key %s is not an integer", key)
		}
		result[parsedKey] = weight
	}
	return result, nil
}
