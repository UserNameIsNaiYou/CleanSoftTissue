package shop

import (
	"errors"
	"fmt"
	"math"
	"sort"

	"cleansofttissue/server/internal/battle"
	"cleansofttissue/server/internal/config"
)

const (
	ItemKindPet       = "pet"
	ItemKindTrick     = "trick"
	ItemKindOccultism = "occultism"
	ItemKindPill      = "pill"

	MaxOccultismSlots = 6
	MaxStarLevel      = 3
	DefaultItemPrice  = 3
	DefaultHeroTag    = "Unit.Character.Hero.Default"
)

//商店操作业务错误
var (
	ErrInvalidSlot     = errors.New("invalid shop slot index")
	ErrSlotAlreadySold = errors.New("shop slot already sold")
	ErrNotEnoughGold   = errors.New("not enough gold")
	ErrAlreadyMaxStar  = errors.New("item already at max star")
	ErrOccultismFull   = errors.New("occultism slots full (max 6), sell one first")
	ErrItemNotOwned    = errors.New("item not owned")
	ErrInvalidItemKind = errors.New("invalid item kind")
)

//OwnedItem表示玩家已持有的灵宠，主动招式或秘术
type OwnedItem struct {
	ItemKind string `json:"item_kind"`
	Tag      string `json:"tag"`
	Star     int    `json:"star"`
}

//SlotState表示商店中单个货架槽位的持久化状态
type SlotState struct {
	SlotIndex int    `json:"slot_index"`
	ItemKind  string `json:"item_kind"`
	ItemTag   string `json:"item_tag"`
	ShopTier  int    `json:"shop_tier"`
	Price     int    `json:"price"`
	Frozen    bool   `json:"frozen"`
	Sold      bool   `json:"sold"`
}

//BuildState表示持久化在participations.build_json中的构筑账本
type BuildState struct {
	Turn          int                `json:"turn"`
	ShopTier      int                `json:"shop_tier"`
	Gold          int                `json:"gold"`
	FreeRolls     int                `json:"free_rolls"`
	RollCost      int                `json:"roll_cost"`
	HeroTag       string             `json:"hero_tag"`
	Pet           *OwnedItem         `json:"pet,omitempty"`
	ActiveTrick   *OwnedItem         `json:"active_trick,omitempty"`
	Occultisms    []OwnedItem        `json:"occultisms"`
	BonusStats    map[string]float64 `json:"bonus_stats"`
	PillsConsumed int                `json:"pills_consumed"`
	Slots         []SlotState        `json:"slots"`
	RngState      uint64             `json:"rng_state"`
}

//SlotView表示下发给客户端展示的富商品槽位视图
type SlotView struct {
	SlotIndex    int     `json:"slot_index"`
	ItemKind     string  `json:"item_kind"`
	ItemTag      string  `json:"item_tag"`
	DisplayName  string  `json:"display_name"`
	Description  string  `json:"description"`
	IconPath     string  `json:"icon_path"`
	ShopTier     int     `json:"shop_tier"`
	Price        int     `json:"price"`
	Frozen       bool    `json:"frozen"`
	Sold         bool    `json:"sold"`
	CanUpgrade   bool    `json:"can_upgrade"`
	CurrentStar  int     `json:"current_star"`
	StatTag      string  `json:"stat_tag,omitempty"`
	AddFlatValue float64 `json:"add_flat_value,omitempty"`
}

//OwnedItemView表示下发给客户端展示的已持有条目视图
type OwnedItemView struct {
	ItemKind     string  `json:"item_kind"`
	ItemTag      string  `json:"item_tag"`
	DisplayName  string  `json:"display_name"`
	Description  string  `json:"description"`
	IconPath     string  `json:"icon_path"`
	ShopTier     int     `json:"shop_tier"`
	Star         int     `json:"star"`
	SellPrice    int     `json:"sell_price"`
	BonusAttack  float64 `json:"bonus_attack,omitempty"`
	BonusDefense float64 `json:"bonus_defense,omitempty"`
	BonusMaxHP   float64 `json:"bonus_max_hp,omitempty"`
}

//OpponentPreviewView表示下回合对手情报预览
type OpponentPreviewView struct {
	DisplayName     string  `json:"display_name"`
	CharacterTag    string  `json:"character_tag"`
	IconPath        string  `json:"icon_path"`
	IsBoss          bool    `json:"is_boss"`
	IsGhost         bool    `json:"is_ghost"`
	SourceLabel     string  `json:"source_label"`
	Attack          float64 `json:"attack"`
	Defense         float64 `json:"defense"`
	MaxHP           float64 `json:"max_hp"`
	Speed           float64 `json:"speed"`
	PetName         string  `json:"pet_name"`
	ActiveTrickName string  `json:"active_trick_name"`
	OccultismCount  int     `json:"occultism_count"`
}

//BuildView表示下发给客户端的完整商店与阵容面板数据
type BuildView struct {
	Turn              int                  `json:"turn"`
	ShopTier          int                  `json:"shop_tier"`
	Gold              int                  `json:"gold"`
	FreeRolls         int                  `json:"free_rolls"`
	RollCost          int                  `json:"roll_cost"`
	MaxOccultismSlots int                  `json:"max_occultism_slots"`
	PillsConsumed     int                  `json:"pills_consumed"`
	HeroName          string               `json:"hero_name"`
	HeroAttack        float64              `json:"hero_attack"`
	HeroDefense       float64              `json:"hero_defense"`
	HeroMaxHP         float64              `json:"hero_max_hp"`
	HeroSpeed         float64              `json:"hero_speed"`
	BonusAttack       float64              `json:"bonus_attack"`
	BonusDefense      float64              `json:"bonus_defense"`
	BonusMaxHP        float64              `json:"bonus_max_hp"`
	BonusSpeed        float64              `json:"bonus_speed"`
	Pet               *OwnedItemView       `json:"pet,omitempty"`
	ActiveTrick       *OwnedItemView       `json:"active_trick,omitempty"`
	Occultisms        []OwnedItemView      `json:"occultisms"`
	ShopSlots         []SlotView           `json:"shop_slots"`
	NextOpponent      *OpponentPreviewView `json:"next_opponent,omitempty"`
}

//poolEntry表示商店按品阶索引的候选条目
type poolEntry struct {
	kind string
	tag  string
	tier int
}

//Engine按共享配置表驱动统一ShopTier商店刷新，买卖，冻结，升星与战力装配
type Engine struct {
	cfg             *config.Config
	petsByTier      map[int][]string
	tricksByTier    map[int][]string
	occultismByTier map[int][]string
	pillsByTier     map[int][]string
}

//NewEngine构造商店规则引擎并建立按品阶有序索引的商品池
func NewEngine(cfg *config.Config) *Engine {
	engine := &Engine{
		cfg:             cfg,
		petsByTier:      map[int][]string{},
		tricksByTier:    map[int][]string{},
		occultismByTier: map[int][]string{},
		pillsByTier:     map[int][]string{},
	}

	for tag, pet := range cfg.Pets {
		tier := clampTier(pet.Quality)
		engine.petsByTier[tier] = append(engine.petsByTier[tier], tag)
	}
	for tag, trick := range cfg.Tricks {
		if trick.Category == "ActiveUlt" && trick.ShopTier >= 1 && trick.ShopTier <= 5 {
			engine.tricksByTier[trick.ShopTier] = append(engine.tricksByTier[trick.ShopTier], tag)
		}
	}
	for tag, occ := range cfg.Occultisms {
		tier := clampTier(occ.Quality)
		engine.occultismByTier[tier] = append(engine.occultismByTier[tier], tag)
	}
	for tag, pill := range cfg.Pills {
		tier := clampTier(pill.ShopTier)
		engine.pillsByTier[tier] = append(engine.pillsByTier[tier], tag)
	}

	for tier := 1; tier <= 5; tier++ {
		sort.Strings(engine.petsByTier[tier])
		sort.Strings(engine.tricksByTier[tier])
		sort.Strings(engine.occultismByTier[tier])
		sort.Strings(engine.pillsByTier[tier])
	}
	return engine
}

//ResolveShopTier按当前回合与DT_ShopRule.UnlockTurn计算商店等级
func (e *Engine) ResolveShopTier(turn int) int {
	if turn < 1 {
		turn = 1
	}
	bestTier := 1
	for tier := 1; tier <= 5; tier++ {
		rule, ok := e.cfg.ShopRules[tier]
		if !ok {
			continue
		}
		if turn >= rule.UnlockTurn && tier > bestTier {
			bestTier = tier
		}
	}
	return bestTier
}

//RuleForTier返回指定商店等级的规则行，缺失时兜底到1级
func (e *Engine) RuleForTier(tier int) *config.ShopRuleRow {
	if rule, ok := e.cfg.ShopRules[tier]; ok {
		return rule
	}
	return e.cfg.ShopRules[1]
}

//StarMultiplierBps从商店规则表读取星级成长万分比系数
func (e *Engine) StarMultiplierBps(shopTier int, star int) int {
	if star < 1 {
		star = 1
	}
	if star > MaxStarLevel {
		star = MaxStarLevel
	}
	rule := e.RuleForTier(shopTier)
	if rule != nil {
		if bps, ok := rule.StarMultipliers[star]; ok && bps > 0 {
			return bps
		}
	}
	return battle.BasisPointScale
}

//NewInitialBuild创建第1回合初始构筑状态并刷出首轮商店货架
func (e *Engine) NewInitialBuild(seed uint64) *BuildState {
	if seed == 0 {
		seed = 0x9e3779b97f4a7c15
	}
	tier := e.ResolveShopTier(1)
	rule := e.RuleForTier(tier)
	state := &BuildState{
		Turn:       1,
		ShopTier:   tier,
		Gold:       rule.TurnGold,
		FreeRolls:  rule.FreeRollsPerTurn,
		RollCost:   rule.RollCost,
		HeroTag:    e.defaultHeroTag(),
		Occultisms: []OwnedItem{},
		BonusStats: map[string]float64{},
		Slots:      make([]SlotState, rule.SlotCount),
		RngState:   seed,
	}
	for index := range state.Slots {
		state.Slots[index] = SlotState{SlotIndex: index, Sold: true}
	}
	e.rollUnfrozenSlots(state)
	return state
}

//AdvanceTurn进入下一回合，按新ShopTier重置回合金币与免费刷新，保留冻结货架
func (e *Engine) AdvanceTurn(state *BuildState, nextTurn int) {
	if nextTurn < 1 {
		nextTurn = 1
	}
	tier := e.ResolveShopTier(nextTurn)
	rule := e.RuleForTier(tier)
	state.Turn = nextTurn
	state.ShopTier = tier
	state.Gold = rule.TurnGold
	state.FreeRolls = rule.FreeRollsPerTurn
	state.RollCost = rule.RollCost

	//确保槽位数量与规则表一致
	for len(state.Slots) < rule.SlotCount {
		state.Slots = append(state.Slots, SlotState{SlotIndex: len(state.Slots), Sold: true})
	}
	if len(state.Slots) > rule.SlotCount {
		state.Slots = state.Slots[:rule.SlotCount]
	}
	e.rollUnfrozenSlots(state)
}

//Roll消耗免费刷新或金币重随全部未冻结或已售出的商店槽位
func (e *Engine) Roll(state *BuildState) error {
	if state.FreeRolls > 0 {
		state.FreeRolls--
	} else {
		if state.Gold < state.RollCost {
			return ErrNotEnoughGold
		}
		state.Gold -= state.RollCost
	}
	e.rollUnfrozenSlots(state)
	return nil
}

//ToggleFreeze免费切换指定槽位的冻结状态
func (e *Engine) ToggleFreeze(state *BuildState, slotIndex int) error {
	if slotIndex < 0 || slotIndex >= len(state.Slots) {
		return ErrInvalidSlot
	}
	slot := &state.Slots[slotIndex]
	if slot.Sold || slot.ItemTag == "" {
		return ErrSlotAlreadySold
	}
	slot.Frozen = !slot.Frozen
	return nil
}

//Buy购买指定商店槽位，支持同名升星，异名替换返金，6秘术上限校验与丹药即时加属性
func (e *Engine) Buy(state *BuildState, slotIndex int) error {
	if slotIndex < 0 || slotIndex >= len(state.Slots) {
		return ErrInvalidSlot
	}
	slot := &state.Slots[slotIndex]
	if slot.Sold || slot.ItemTag == "" {
		return ErrSlotAlreadySold
	}
	if state.Gold < slot.Price {
		return ErrNotEnoughGold
	}

	refundGold := 0
	switch slot.ItemKind {
	case ItemKindPet:
		if state.Pet != nil && state.Pet.Tag == slot.ItemTag {
			if state.Pet.Star >= MaxStarLevel {
				return ErrAlreadyMaxStar
			}
			state.Pet.Star++
		} else {
			if state.Pet != nil {
				refundGold = state.Pet.Star
			}
			state.Pet = &OwnedItem{ItemKind: ItemKindPet, Tag: slot.ItemTag, Star: 1}
		}

	case ItemKindTrick:
		if state.ActiveTrick != nil && state.ActiveTrick.Tag == slot.ItemTag {
			if state.ActiveTrick.Star >= MaxStarLevel {
				return ErrAlreadyMaxStar
			}
			state.ActiveTrick.Star++
		} else {
			if state.ActiveTrick != nil {
				refundGold = state.ActiveTrick.Star
			}
			state.ActiveTrick = &OwnedItem{ItemKind: ItemKindTrick, Tag: slot.ItemTag, Star: 1}
		}

	case ItemKindOccultism:
		ownedIndex := -1
		for index := range state.Occultisms {
			if state.Occultisms[index].Tag == slot.ItemTag {
				ownedIndex = index
				break
			}
		}
		if ownedIndex >= 0 {
			if state.Occultisms[ownedIndex].Star >= MaxStarLevel {
				return ErrAlreadyMaxStar
			}
			state.Occultisms[ownedIndex].Star++
		} else {
			if len(state.Occultisms) >= MaxOccultismSlots {
				return ErrOccultismFull
			}
			state.Occultisms = append(state.Occultisms, OwnedItem{
				ItemKind: ItemKindOccultism,
				Tag:      slot.ItemTag,
				Star:     1,
			})
		}

	case ItemKindPill:
		pill, ok := e.cfg.Pills[slot.ItemTag]
		if !ok {
			return fmt.Errorf("unknown pill %s", slot.ItemTag)
		}
		if state.BonusStats == nil {
			state.BonusStats = map[string]float64{}
		}
		state.BonusStats[pill.StatTag] += pill.AddFlatValue
		state.PillsConsumed++

	default:
		return ErrInvalidItemKind
	}

	state.Gold = state.Gold - slot.Price + refundGold
	slot.Sold = true
	slot.Frozen = false
	return nil
}

//Sell卖出玩家已持有的灵宠，主动招式或秘术并按星级返还金币
func (e *Engine) Sell(state *BuildState, itemKind string, itemTag string) error {
	switch itemKind {
	case ItemKindPet:
		if state.Pet == nil {
			return ErrItemNotOwned
		}
		if itemTag != "" && state.Pet.Tag != itemTag {
			return ErrItemNotOwned
		}
		state.Gold += state.Pet.Star
		state.Pet = nil
		return nil

	case ItemKindTrick:
		if state.ActiveTrick == nil {
			return ErrItemNotOwned
		}
		if itemTag != "" && state.ActiveTrick.Tag != itemTag {
			return ErrItemNotOwned
		}
		state.Gold += state.ActiveTrick.Star
		state.ActiveTrick = nil
		return nil

	case ItemKindOccultism:
		for index, item := range state.Occultisms {
			if item.Tag == itemTag {
				state.Gold += item.Star
				state.Occultisms = append(state.Occultisms[:index], state.Occultisms[index+1:]...)
				return nil
			}
		}
		return ErrItemNotOwned

	default:
		return ErrInvalidItemKind
	}
}

//BuildView组装下发给客户端展示的完整构筑视图
func (e *Engine) BuildView(state *BuildState, heroDisplayName string, opponent *OpponentPreviewView) *BuildView {
	heroRow := e.heroRow(state.HeroTag)
	heroName := heroDisplayName
	if heroName == "" && heroRow != nil {
		heroName = heroRow.DisplayName
	}

	effAttrs, petBonusAtk, petBonusDef, petBonusHP := e.computeHeroAttributes(state)
	pillAtk := state.BonusStats["Battle.Stat.Attack"]
	pillDef := state.BonusStats["Battle.Stat.Defense"]
	pillHP := state.BonusStats["Battle.Stat.MaxHP"]
	pillSpd := state.BonusStats["Battle.Stat.Speed"]

	view := &BuildView{
		Turn:              state.Turn,
		ShopTier:          state.ShopTier,
		Gold:              state.Gold,
		FreeRolls:         state.FreeRolls,
		RollCost:          state.RollCost,
		MaxOccultismSlots: MaxOccultismSlots,
		PillsConsumed:     state.PillsConsumed,
		HeroName:          heroName,
		HeroAttack:        effAttrs[config.StatAttack],
		HeroDefense:       effAttrs[config.StatDefense],
		HeroMaxHP:         effAttrs[config.StatMaxHP],
		HeroSpeed:         effAttrs[config.StatSpeed],
		BonusAttack:       pillAtk + petBonusAtk,
		BonusDefense:      pillDef + petBonusDef,
		BonusMaxHP:        pillHP + petBonusHP,
		BonusSpeed:        pillSpd,
		Occultisms:        make([]OwnedItemView, 0, len(state.Occultisms)),
		ShopSlots:         make([]SlotView, 0, len(state.Slots)),
		NextOpponent:      opponent,
	}

	if state.Pet != nil {
		view.Pet = e.makeOwnedItemView(state.ShopTier, *state.Pet)
	}
	if state.ActiveTrick != nil {
		view.ActiveTrick = e.makeOwnedItemView(state.ShopTier, *state.ActiveTrick)
	}
	for _, occ := range state.Occultisms {
		if occView := e.makeOwnedItemView(state.ShopTier, occ); occView != nil {
			view.Occultisms = append(view.Occultisms, *occView)
		}
	}
	for _, slot := range state.Slots {
		view.ShopSlots = append(view.ShopSlots, e.makeSlotView(state, slot))
	}
	return view
}

//ToBattleTeamUnits把玩家当前构筑组装为我方参战单位列表
func (e *Engine) ToBattleTeamUnits(state *BuildState, displayName string) []battle.UnitInput {
	return e.ToBattleTeamUnitsForSide(state, displayName, battle.TeamMyself)
}

//ToBattleTeamUnitsForSide把指定构筑按阵营组装为battle.Simulate所需的参战单位列表
func (e *Engine) ToBattleTeamUnitsForSide(state *BuildState, displayName string, team battle.Team) []battle.UnitInput {
	heroRow := e.heroRow(state.HeroTag)
	effAttrs, _, _, _ := e.computeHeroAttributes(state)
	heroName := displayName
	if heroName == "" && heroRow != nil {
		heroName = heroRow.DisplayName
	}

	charUnitTag := battle.TagUnitMyselfChar
	petUnitTag := battle.TagUnitMyselfPet
	if team == battle.TeamEnemy {
		charUnitTag = battle.TagUnitEnemyChar
		petUnitTag = battle.TagUnitEnemyPet
	}

	spineTag := "Unit.Spine.Character.Friendly"
	visualScale := 1.0
	maxEnergy := float64(battle.DefaultMaxEnergy)
	normalTrick := "Battle.Trick.Normal.Default"
	if heroRow != nil {
		if heroRow.SpineTag != "" {
			spineTag = heroRow.SpineTag
		}
		if heroRow.VisualScale > 0 {
			visualScale = heroRow.VisualScale
		}
		if heroRow.MaxEnergy > 0 {
			maxEnergy = heroRow.MaxEnergy
		}
		if heroRow.NormalAttackTrickTag != "" {
			normalTrick = heroRow.NormalAttackTrickTag
		}
	}

	skillTags := []string{normalTrick}
	skillScaleBps := map[string]int{}
	if state.ActiveTrick != nil && state.ActiveTrick.Tag != "" {
		skillTags = append(skillTags, state.ActiveTrick.Tag)
		skillScaleBps[state.ActiveTrick.Tag] = e.StarMultiplierBps(state.ShopTier, state.ActiveTrick.Star)
	}
	for _, occ := range state.Occultisms {
		skillTags = append(skillTags, occ.Tag)
		skillScaleBps[occ.Tag] = e.StarMultiplierBps(state.ShopTier, occ.Star)
	}
	skillTags = append(skillTags, battle.TagCounterDefault, battle.TagDeathDefault)

	heroUnit := battle.UnitInput{
		UnitTag:       charUnitTag,
		DisplayName:   heroName,
		SpineTag:      spineTag,
		VisualScale:   visualScale,
		Attributes:    attributesToInput(effAttrs, maxEnergy),
		SkillTags:     skillTags,
		SkillScaleBps: skillScaleBps,
	}

	units := []battle.UnitInput{heroUnit}
	if state.Pet != nil {
		if petRow, ok := e.cfg.Pets[state.Pet.Tag]; ok {
			petTrick := petRow.ActiveTrickTag
			if petTrick == "" {
				petTrick = "Battle.Trick.Pet.Default"
			}
			petScale := petRow.VisualScale
			if petScale <= 0 {
				petScale = 1
			}
			petUnit := battle.UnitInput{
				UnitTag:     petUnitTag,
				DisplayName: petRow.DisplayName,
				SpineTag:    petRow.SpineTag,
				VisualScale: petScale,
				Attributes: &battle.AttributeInput{
					MaxHP:     1,
					MaxEnergy: float64(battle.DefaultMaxEnergy),
				},
				SkillTags: []string{petTrick},
				SkillScaleBps: map[string]int{
					petTrick: e.StarMultiplierBps(state.ShopTier, state.Pet.Star),
				},
			}
			units = append(units, petUnit)
		}
	}
	return units
}

//ComputePowerScore计算当前构筑的综合战力分，用于幽灵快照归档与观察
func (e *Engine) ComputePowerScore(state *BuildState) int {
	if state == nil {
		return 0
	}
	effAttrs, _, _, _ := e.computeHeroAttributes(state)
	score := effAttrs[config.StatAttack]*1.2 + effAttrs[config.StatDefense]*1.6 + effAttrs[config.StatMaxHP]*0.15 + effAttrs[config.StatSpeed]*2.0
	if state.Pet != nil {
		score += float64(state.Pet.Star) * 350.0
	}
	if state.ActiveTrick != nil {
		score += float64(state.ActiveTrick.Star) * 400.0
	}
	for _, occ := range state.Occultisms {
		score += float64(occ.Star) * 280.0
	}
	return int(math.Round(score))
}

//computeHeroAttributes汇总主角基础属性，丹药永久加成与星级灵宠三维加成
func (e *Engine) computeHeroAttributes(state *BuildState) ([config.StatArraySize]float64, float64, float64, float64) {
	attrs := config.DefaultAttributes()
	if heroRow := e.heroRow(state.HeroTag); heroRow != nil {
		attrs = heroRow.Attributes
	}
	for statTag, flatValue := range state.BonusStats {
		if kind, ok := config.ResolveStatKind(statTag); ok {
			attrs[kind] += flatValue
		}
	}

	petBonusAtk := 0.0
	petBonusDef := 0.0
	petBonusHP := 0.0
	if state.Pet != nil {
		if petRow, ok := e.cfg.Pets[state.Pet.Tag]; ok {
			factor := float64(e.StarMultiplierBps(state.ShopTier, state.Pet.Star)) / float64(battle.BasisPointScale)
			petBonusAtk = math.Round(petRow.BonusAttack * factor)
			petBonusDef = math.Round(petRow.BonusDefense * factor)
			petBonusHP = math.Round(petRow.BonusMaxHP * factor)
			attrs[config.StatAttack] += petBonusAtk
			attrs[config.StatDefense] += petBonusDef
			attrs[config.StatMaxHP] += petBonusHP
		}
	}
	return attrs, petBonusAtk, petBonusDef, petBonusHP
}

//rollUnfrozenSlots重随所有未冻结或已售出的商店槽位
func (e *Engine) rollUnfrozenSlots(state *BuildState) {
	rule := e.RuleForTier(state.ShopTier)
	usedTags := map[string]bool{}
	for _, slot := range state.Slots {
		if slot.Frozen && !slot.Sold && slot.ItemTag != "" {
			usedTags[slot.ItemTag] = true
		}
	}

	for index := range state.Slots {
		if state.Slots[index].Frozen && !state.Slots[index].Sold && state.Slots[index].ItemTag != "" {
			state.Slots[index].SlotIndex = index
			continue
		}
		rolledTier := e.rollTier(state, rule.TierWeights)
		entry := e.rollPoolEntry(state, rolledTier, usedTags)
		usedTags[entry.tag] = true

		price := DefaultItemPrice
		if entry.kind == ItemKindPill {
			if pill, ok := e.cfg.Pills[entry.tag]; ok && pill.Price > 0 {
				price = pill.Price
			}
		}
		state.Slots[index] = SlotState{
			SlotIndex: index,
			ItemKind:  entry.kind,
			ItemTag:   entry.tag,
			ShopTier:  entry.tier,
			Price:     price,
			Frozen:    false,
			Sold:      false,
		}
	}
}

//rollTier按权重表抽取目标商品品阶
func (e *Engine) rollTier(state *BuildState, weights map[int]int) int {
	total := 0
	for tier := 1; tier <= 5; tier++ {
		if weight := weights[tier]; weight > 0 {
			total += weight
		}
	}
	if total <= 0 {
		return 1
	}
	roll := int(nextRandUint64(&state.RngState) % uint64(total))
	acc := 0
	for tier := 1; tier <= 5; tier++ {
		weight := weights[tier]
		if weight <= 0 {
			continue
		}
		acc += weight
		if roll < acc {
			return tier
		}
	}
	return 1
}

//rollPoolEntry按品阶与品类权重抽取单件商品，优先避开当前货架重复项
func (e *Engine) rollPoolEntry(state *BuildState, targetTier int, usedTags map[string]bool) poolEntry {
	type kindWeight struct {
		kind   string
		weight int
		pool   map[int][]string
	}
	categories := []kindWeight{
		{kind: ItemKindPet, weight: 25, pool: e.petsByTier},
		{kind: ItemKindTrick, weight: 20, pool: e.tricksByTier},
		{kind: ItemKindOccultism, weight: 35, pool: e.occultismByTier},
		{kind: ItemKindPill, weight: 20, pool: e.pillsByTier},
	}

	available := make([]kindWeight, 0, len(categories))
	totalWeight := 0
	for _, cat := range categories {
		if len(e.resolvePoolAtOrBelow(cat.pool, targetTier)) > 0 {
			available = append(available, cat)
			totalWeight += cat.weight
		}
	}
	if len(available) == 0 {
		return poolEntry{kind: ItemKindPill, tag: "Pill.Attack.T1", tier: 1}
	}

	pick := int(nextRandUint64(&state.RngState) % uint64(totalWeight))
	chosen := available[0]
	acc := 0
	for _, cat := range available {
		acc += cat.weight
		if pick < acc {
			chosen = cat
			break
		}
	}

	candidates, actualTier := e.resolvePoolWithTier(chosen.pool, targetTier)
	fresh := make([]string, 0, len(candidates))
	for _, tag := range candidates {
		if !usedTags[tag] {
			fresh = append(fresh, tag)
		}
	}
	source := fresh
	if len(source) == 0 {
		source = candidates
	}
	chosenTag := source[int(nextRandUint64(&state.RngState)%uint64(len(source)))]
	return poolEntry{
		kind: chosen.kind,
		tag:  chosenTag,
		tier: actualTier,
	}
}

//resolvePoolAtOrBelow返回指定品阶或向下回退最近非空品阶的候选列表
func (e *Engine) resolvePoolAtOrBelow(pool map[int][]string, tier int) []string {
	candidates, _ := e.resolvePoolWithTier(pool, tier)
	return candidates
}

//resolvePoolWithTier返回指定品阶或向下回退最近非空品阶的候选列表及实际品阶
func (e *Engine) resolvePoolWithTier(pool map[int][]string, tier int) ([]string, int) {
	for current := clampTier(tier); current >= 1; current-- {
		if list := pool[current]; len(list) > 0 {
			return list, current
		}
	}
	for current := clampTier(tier) + 1; current <= 5; current++ {
		if list := pool[current]; len(list) > 0 {
			return list, current
		}
	}
	return nil, 1
}

//makeOwnedItemView把已持有条目补充展示名称，描述，图标与星级加成
func (e *Engine) makeOwnedItemView(shopTier int, item OwnedItem) *OwnedItemView {
	factor := float64(e.StarMultiplierBps(shopTier, item.Star)) / float64(battle.BasisPointScale)
	switch item.ItemKind {
	case ItemKindPet:
		pet, ok := e.cfg.Pets[item.Tag]
		if !ok {
			return nil
		}
		desc := fmt.Sprintf("每%d回合出手一次", pet.ActionIntervalRounds)
		if trick := e.cfg.FindSkill(pet.ActiveTrickTag); trick != nil && trick.Description != "" {
			desc = trick.Description
		}
		return &OwnedItemView{
			ItemKind:     ItemKindPet,
			ItemTag:      pet.PetTag,
			DisplayName:  pet.DisplayName,
			Description:  desc,
			IconPath:     pet.PortraitPath,
			ShopTier:     clampTier(pet.Quality),
			Star:         item.Star,
			SellPrice:    item.Star,
			BonusAttack:  math.Round(pet.BonusAttack * factor),
			BonusDefense: math.Round(pet.BonusDefense * factor),
			BonusMaxHP:   math.Round(pet.BonusMaxHP * factor),
		}

	case ItemKindTrick:
		trick, ok := e.cfg.Tricks[item.Tag]
		if !ok {
			return nil
		}
		return &OwnedItemView{
			ItemKind:    ItemKindTrick,
			ItemTag:     trick.SkillTag,
			DisplayName: trick.DisplayName,
			Description: trick.Description,
			IconPath:    trick.IconPath,
			ShopTier:    clampTier(trick.ShopTier),
			Star:        item.Star,
			SellPrice:   item.Star,
		}

	case ItemKindOccultism:
		occ, ok := e.cfg.Occultisms[item.Tag]
		if !ok {
			return nil
		}
		iconPath := occ.IconPath
		if iconPath == "" && occ.SkillID > 0 {
			iconPath = fmt.Sprintf("Art/icons/occultisms/%d.png", occ.SkillID)
		}
		return &OwnedItemView{
			ItemKind:    ItemKindOccultism,
			ItemTag:     occ.SkillTag,
			DisplayName: occ.DisplayName,
			Description: occ.Description,
			IconPath:    iconPath,
			ShopTier:    clampTier(occ.Quality),
			Star:        item.Star,
			SellPrice:   item.Star,
		}
	}
	return nil
}

//makeSlotView把单个商店槽位补充展示元数据与升星提示
func (e *Engine) makeSlotView(state *BuildState, slot SlotState) SlotView {
	view := SlotView{
		SlotIndex: slot.SlotIndex,
		ItemKind:  slot.ItemKind,
		ItemTag:   slot.ItemTag,
		ShopTier:  slot.ShopTier,
		Price:     slot.Price,
		Frozen:    slot.Frozen,
		Sold:      slot.Sold,
	}

	switch slot.ItemKind {
	case ItemKindPet:
		if pet, ok := e.cfg.Pets[slot.ItemTag]; ok {
			view.DisplayName = pet.DisplayName
			view.IconPath = pet.PortraitPath
			view.Description = fmt.Sprintf("攻+%.0f 防+%.0f 血+%.0f 每%d回合协战",
				pet.BonusAttack, pet.BonusDefense, pet.BonusMaxHP, pet.ActionIntervalRounds)
		}
		if state.Pet != nil && state.Pet.Tag == slot.ItemTag {
			view.CurrentStar = state.Pet.Star
			view.CanUpgrade = state.Pet.Star < MaxStarLevel
		}

	case ItemKindTrick:
		if trick, ok := e.cfg.Tricks[slot.ItemTag]; ok {
			view.DisplayName = trick.DisplayName
			view.IconPath = trick.IconPath
			view.Description = trick.Description
		}
		if state.ActiveTrick != nil && state.ActiveTrick.Tag == slot.ItemTag {
			view.CurrentStar = state.ActiveTrick.Star
			view.CanUpgrade = state.ActiveTrick.Star < MaxStarLevel
		}

	case ItemKindOccultism:
		if occ, ok := e.cfg.Occultisms[slot.ItemTag]; ok {
			view.DisplayName = occ.DisplayName
			view.Description = occ.Description
			if occ.IconPath != "" {
				view.IconPath = occ.IconPath
			} else if occ.SkillID > 0 {
				view.IconPath = fmt.Sprintf("Art/icons/occultisms/%d.png", occ.SkillID)
			}
		}
		for _, owned := range state.Occultisms {
			if owned.Tag == slot.ItemTag {
				view.CurrentStar = owned.Star
				view.CanUpgrade = owned.Star < MaxStarLevel
				break
			}
		}

	case ItemKindPill:
		if pill, ok := e.cfg.Pills[slot.ItemTag]; ok {
			view.DisplayName = pill.DisplayName
			view.IconPath = pill.IconPath
			view.StatTag = pill.StatTag
			view.AddFlatValue = pill.AddFlatValue
			view.Description = fmt.Sprintf("永久提升 %s +%.0f", statTagLabel(pill.StatTag), pill.AddFlatValue)
		}
	}
	return view
}

//defaultHeroTag查找配置表中的默认主角标签
func (e *Engine) defaultHeroTag() string {
	if _, ok := e.cfg.Characters[DefaultHeroTag]; ok {
		return DefaultHeroTag
	}
	for tag, character := range e.cfg.Characters {
		if character.IsHero {
			return tag
		}
	}
	return DefaultHeroTag
}

//heroRow按标签查找主角配置行
func (e *Engine) heroRow(heroTag string) *config.CharacterRow {
	if hero, ok := e.cfg.Characters[heroTag]; ok {
		return hero
	}
	return e.cfg.Characters[e.defaultHeroTag()]
}

//attributesToInput把配置数组转换为battle.AttributeInput
func attributesToInput(attrs [config.StatArraySize]float64, maxEnergy float64) *battle.AttributeInput {
	return &battle.AttributeInput{
		Attack:              attrs[config.StatAttack],
		Defense:             attrs[config.StatDefense],
		MaxHP:               attrs[config.StatMaxHP],
		Speed:               attrs[config.StatSpeed],
		MaxEnergy:           maxEnergy,
		Crit:                attrs[config.StatCrit],
		Combo:               attrs[config.StatCombo],
		Dodge:               attrs[config.StatDodge],
		Counter:             attrs[config.StatCounter],
		Stun:                attrs[config.StatStun],
		LifeSteal:           attrs[config.StatLifeSteal],
		AntiCrit:            attrs[config.StatAntiCrit],
		AntiCombo:           attrs[config.StatAntiCombo],
		AntiDodge:           attrs[config.StatAntiDodge],
		AntiCounter:         attrs[config.StatAntiCounter],
		AntiStun:            attrs[config.StatAntiStun],
		AntiLifeSteal:       attrs[config.StatAntiLifeSteal],
		CritDamageBonus:     attrs[config.StatCritDamageBonus],
		CritDamageReduction: attrs[config.StatCritDamageReduction],
		FinalBonus:          attrs[config.StatFinalDamageBonus],
		FinalReduction:      attrs[config.StatFinalDamageReduction],
		PetDamageBonus:      attrs[config.StatPetDamageBonus],
		PetDamageReduction:  attrs[config.StatPetDamageReduction],
		HealBonus:           attrs[config.StatHealBonus],
	}
}

//statTagLabel返回常见丹药属性的中文短名
func statTagLabel(statTag string) string {
	switch statTag {
	case "Battle.Stat.Attack":
		return "攻击"
	case "Battle.Stat.Defense":
		return "防御"
	case "Battle.Stat.MaxHP":
		return "气血"
	case "Battle.Stat.Speed":
		return "速度"
	default:
		return statTag
	}
}

//clampTier把品阶钳制到1至5
func clampTier(tier int) int {
	if tier < 1 {
		return 1
	}
	if tier > 5 {
		return 5
	}
	return tier
}

//nextRandUint64推进SplitMix64确定性随机数状态
func nextRandUint64(state *uint64) uint64 {
	*state += 0x9e3779b97f4a7c15
	z := *state
	z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9
	z = (z ^ (z >> 27)) * 0x94d049bb133111eb
	return z ^ (z >> 31)
}
