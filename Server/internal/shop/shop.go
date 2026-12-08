package shop

import (
	"errors"
	"fmt"
	"math"
	"sort"
	"strings"

	"cleansofttissue/server/internal/battle"
	"cleansofttissue/server/internal/config"
)

const (
	ItemKindPet       = "pet"
	ItemKindTrick     = "trick"
	ItemKindOccultism = "occultism"
	ItemKindPill      = "pill"

	ChoiceTypeDaoBody  = "dao_body"
	DaoBodyChoiceCount = 3

	MaxOccultismSlots = 6
	MaxStarLevel      = 3
	DefaultItemPrice  = 3
	DefaultHeroTag    = "Unit.Character.Hero.Default"
)

//商店操作业务错误
var (
	ErrInvalidSlot           = errors.New("invalid shop slot index")
	ErrSlotAlreadySold       = errors.New("shop slot already sold")
	ErrNotEnoughGold         = errors.New("not enough gold")
	ErrAlreadyMaxStar        = errors.New("item already at max star")
	ErrOccultismFull         = errors.New("occultism slots full (max 6), sell one first")
	ErrItemNotOwned          = errors.New("item not owned")
	ErrInvalidItemKind       = errors.New("invalid item kind")
	ErrNoPendingChoice       = errors.New("no pending choice to resolve")
	ErrChoiceMismatch        = errors.New("pending choice id mismatch")
	ErrInvalidChoiceOption   = errors.New("invalid choice option")
	ErrChoiceAlreadyResolved = errors.New("choice already resolved")
	ErrPillMaxStacks         = errors.New("pill reached max stacks")
)

//ChoiceOption表示通用多选一事件中的单个可选项。
type ChoiceOption struct {
	Tag            string `json:"tag"`
	DisplayName    string `json:"display_name"`
	Description    string `json:"description"`
	IconPath       string `json:"icon_path,omitempty"`
	DerivedSummary string `json:"derived_summary,omitempty"`
	PenaltySummary string `json:"penalty_summary,omitempty"`
}

//PendingChoice表示待玩家确认的通用多选一态（开局道体三选一、后续心法强化等共用）。
type PendingChoice struct {
	ChoiceID   string         `json:"choice_id"`
	ChoiceType string         `json:"choice_type"`
	Title      string         `json:"title,omitempty"`
	Options    []ChoiceOption `json:"options"`
}

//DaoBodyView表示已选道体的客户端展示信息。
type DaoBodyView struct {
	Tag            string `json:"tag"`
	DisplayName    string `json:"display_name"`
	Description    string `json:"description"`
	IconPath       string `json:"icon_path,omitempty"`
	DerivedSummary string `json:"derived_summary,omitempty"`
	PenaltySummary string `json:"penalty_summary,omitempty"`
	ForbidSummon   bool   `json:"forbid_summon,omitempty"`
}

//StatPanelView表示完整23项主角属性面板快照。
type StatPanelView struct {
	Attack              float64 `json:"attack"`
	Defense             float64 `json:"defense"`
	MaxHP               float64 `json:"max_hp"`
	Speed               float64 `json:"speed"`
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

//DerivedStatEntry表示单条道体派生属性变化明细。
type DerivedStatEntry struct {
	StatTag       string   `json:"stat_tag"`
	Label         string   `json:"label"`
	FlatBonus     float64  `json:"flat_bonus,omitempty"`
	PercentBps    float64  `json:"percent_bps,omitempty"`
	OverrideValue *float64 `json:"override_value,omitempty"`
	FinalValue    float64  `json:"final_value"`
}

//DerivedPreviewView表示基于battle.EvaluateDerived的单一真源派生预览。
type DerivedPreviewView struct {
	DaoBodyTag     string             `json:"dao_body_tag,omitempty"`
	EmptySlotCount int                `json:"empty_slot_count"`
	EnemyHeroSpeed float64            `json:"enemy_hero_speed,omitempty"`
	RawStats       StatPanelView      `json:"raw_stats"`
	FinalStats     StatPanelView      `json:"final_stats"`
	Meta           battle.DerivedMeta `json:"meta"`
	Entries        []DerivedStatEntry `json:"entries,omitempty"`
}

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
	Turn                 int                `json:"turn"`
	ShopTier             int                `json:"shop_tier"`
	Gold                 int                `json:"gold"`
	FreeRolls            int                `json:"free_rolls"`
	RollCost             int                `json:"roll_cost"`
	HeroTag              string             `json:"hero_tag"`
	DaoBodyTag           string             `json:"dao_body_tag,omitempty"`
	PendingChoice        *PendingChoice     `json:"pending_choice,omitempty"`
	ResolvedChoices      map[string]string  `json:"resolved_choices,omitempty"`
	Pet                  *OwnedItem         `json:"pet,omitempty"`
	ActiveTrick          *OwnedItem         `json:"active_trick,omitempty"`
	Occultisms           []OwnedItem        `json:"occultisms"`
	BonusStats           map[string]float64 `json:"bonus_stats"`
	TempModifiers        map[string]float64 `json:"temp_modifiers,omitempty"`
	PillStacks           map[string]int     `json:"pill_stacks,omitempty"`
	ShopTriggersThisTurn map[string]int     `json:"shop_triggers_this_turn,omitempty"`
	RollsThisTurn        int                `json:"rolls_this_turn,omitempty"`
	GoldSpentThisTurn    int                `json:"gold_spent_this_turn,omitempty"`
	PendingNextTurnGold  int                `json:"pending_next_turn_gold,omitempty"`
	TurnEndResolvedTurn  int                `json:"turn_end_resolved_turn,omitempty"`
	PillsConsumed        int                `json:"pills_consumed"`
	Slots                []SlotState        `json:"slots"`
	RngState             uint64             `json:"rng_state"`
}

//SlotView表示下发给客户端展示的富商品槽位视图
type SlotView struct {
	SlotIndex        int                   `json:"slot_index"`
	ItemKind         string                `json:"item_kind"`
	ItemTag          string                `json:"item_tag"`
	DisplayName      string                `json:"display_name"`
	Description      string                `json:"description"`
	IconPath         string                `json:"icon_path"`
	ShopTier         int                   `json:"shop_tier"`
	Price            int                   `json:"price"`
	Frozen           bool                  `json:"frozen"`
	Sold             bool                  `json:"sold"`
	CanUpgrade       bool                  `json:"can_upgrade"`
	CurrentStar      int                   `json:"current_star"`
	StatTag          string                `json:"stat_tag,omitempty"`
	AddFlatValue     float64               `json:"add_flat_value,omitempty"`
	Modifiers        []config.StatModifier `json:"modifiers,omitempty"`
	IsNextBattleOnly bool                  `json:"is_next_battle_only,omitempty"`
	GoldPerTurn      int                   `json:"gold_per_turn,omitempty"`
	MaxStacks        int                   `json:"max_stacks,omitempty"`
	CurrentStacks    int                   `json:"current_stacks,omitempty"`
	TagCategory      string                `json:"tag_category,omitempty"`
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
	Turn                int                  `json:"turn"`
	ShopTier            int                  `json:"shop_tier"`
	Gold                int                  `json:"gold"`
	FreeRolls           int                  `json:"free_rolls"`
	RollCost            int                  `json:"roll_cost"`
	ExtraGoldPerTurn    int                  `json:"extra_gold_per_turn,omitempty"`
	PendingNextTurnGold int                  `json:"pending_next_turn_gold,omitempty"`
	MaxOccultismSlots   int                  `json:"max_occultism_slots"`
	PillsConsumed       int                  `json:"pills_consumed"`
	HeroName            string               `json:"hero_name"`
	DaoBodyTag          string               `json:"dao_body_tag,omitempty"`
	DaoBody             *DaoBodyView         `json:"dao_body,omitempty"`
	PendingChoice       *PendingChoice       `json:"pending_choice,omitempty"`
	HeroAttack          float64              `json:"hero_attack"`
	HeroDefense         float64              `json:"hero_defense"`
	HeroMaxHP           float64              `json:"hero_max_hp"`
	HeroSpeed           float64              `json:"hero_speed"`
	BonusAttack         float64              `json:"bonus_attack"`
	BonusDefense        float64              `json:"bonus_defense"`
	BonusMaxHP          float64              `json:"bonus_max_hp"`
	BonusSpeed          float64              `json:"bonus_speed"`
	BonusStats          map[string]float64   `json:"bonus_stats,omitempty"`
	TempModifiers       map[string]float64   `json:"temp_modifiers,omitempty"`
	Stats               StatPanelView        `json:"stats"`
	DerivedPreview      *DerivedPreviewView  `json:"derived_preview,omitempty"`
	Pet                 *OwnedItemView       `json:"pet,omitempty"`
	ActiveTrick         *OwnedItemView       `json:"active_trick,omitempty"`
	Occultisms          []OwnedItemView      `json:"occultisms"`
	ShopSlots           []SlotView           `json:"shop_slots"`
	NextOpponent        *OpponentPreviewView `json:"next_opponent,omitempty"`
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

//NormalizeBuildState补齐旧版build_json反序列化缺失的容器，保证向后兼容。
func (e *Engine) NormalizeBuildState(state *BuildState) {
	if state == nil {
		return
	}
	if state.BonusStats == nil {
		state.BonusStats = map[string]float64{}
	}
	if state.Occultisms == nil {
		state.Occultisms = []OwnedItem{}
	}
	if state.HeroTag == "" {
		state.HeroTag = e.defaultHeroTag()
	}
}

//NewInitialBuild创建第1回合初始构筑状态、开局道体三选一态并刷出首轮商店货架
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
	state.PendingChoice = e.generateDaoBodyChoice(state)
	for index := range state.Slots {
		state.Slots[index] = SlotState{SlotIndex: index, Sold: true}
	}
	e.rollUnfrozenSlots(state)
	return state
}

//Choose提交一次通用PendingChoice选择（当前支持开局道体三选一），校验幂等与合法性。
func (e *Engine) Choose(state *BuildState, choiceID string, optionTag string) error {
	e.NormalizeBuildState(state)
	trimmedChoiceID := strings.TrimSpace(choiceID)
	trimmedOption := strings.TrimSpace(optionTag)
	if trimmedOption == "" {
		return ErrInvalidChoiceOption
	}
	if state.PendingChoice == nil {
		if trimmedChoiceID != "" && state.ResolvedChoices != nil {
			if _, ok := state.ResolvedChoices[trimmedChoiceID]; ok {
				return ErrChoiceAlreadyResolved
			}
		}
		if state.DaoBodyTag != "" || len(state.ResolvedChoices) > 0 {
			return ErrChoiceAlreadyResolved
		}
		return ErrNoPendingChoice
	}
	if trimmedChoiceID != "" && state.PendingChoice.ChoiceID != trimmedChoiceID {
		return ErrChoiceMismatch
	}

	found := false
	for _, option := range state.PendingChoice.Options {
		if option.Tag == trimmedOption {
			found = true
			break
		}
	}
	if !found {
		return ErrInvalidChoiceOption
	}

	switch state.PendingChoice.ChoiceType {
	case ChoiceTypeDaoBody:
		if _, ok := e.cfg.DaoBodies[trimmedOption]; !ok || !battle.IsKnownDaoBody(trimmedOption) {
			return ErrInvalidChoiceOption
		}
		state.DaoBodyTag = trimmedOption
	default:
		return ErrInvalidChoiceOption
	}

	if state.ResolvedChoices == nil {
		state.ResolvedChoices = map[string]string{}
	}
	state.ResolvedChoices[state.PendingChoice.ChoiceID] = trimmedOption
	state.PendingChoice = nil
	return nil
}

//AutoResolvePendingChoice在超时期限或锁阵前兜底自动择定第1项，确保绝不卡死对局。
func (e *Engine) AutoResolvePendingChoice(state *BuildState) bool {
	if state == nil || state.PendingChoice == nil || len(state.PendingChoice.Options) == 0 {
		return false
	}
	choiceID := state.PendingChoice.ChoiceID
	firstOption := state.PendingChoice.Options[0].Tag
	return e.Choose(state, choiceID, firstOption) == nil
}

//ClearTempModifiers强制清空临场反制符产生的临时属性修正，返回是否有条目被清理。
func (e *Engine) ClearTempModifiers(state *BuildState) bool {
	if state == nil || len(state.TempModifiers) == 0 {
		return false
	}
	state.TempModifiers = nil
	return true
}

//ExtraGoldPerTurn按当前已购经济丹叠层与上限计算每回合额外固定金币收益。
func (e *Engine) ExtraGoldPerTurn(state *BuildState) int {
	if state == nil || len(state.PillStacks) == 0 {
		return 0
	}
	tags := make([]string, 0, len(state.PillStacks))
	for tag := range state.PillStacks {
		tags = append(tags, tag)
	}
	sort.Strings(tags)

	total := 0
	for _, tag := range tags {
		stacks := state.PillStacks[tag]
		if stacks <= 0 {
			continue
		}
		pill, ok := e.cfg.Pills[tag]
		if !ok || pill.GoldPerTurn <= 0 {
			continue
		}
		if pill.MaxStacks > 0 && stacks > pill.MaxStacks {
			stacks = pill.MaxStacks
		}
		total += stacks * pill.GoldPerTurn
	}
	return total
}

//ApplyTurnEndEffects结算当前回合全部OnTurnEnd商店触发秘术（每回合幂等仅触发一次）。
func (e *Engine) ApplyTurnEndEffects(state *BuildState) bool {
	if state == nil || state.Turn <= 0 || state.TurnEndResolvedTurn == state.Turn {
		return false
	}
	e.NormalizeBuildState(state)
	e.triggerShopOccultisms(state, shopTriggerEvent{timing: "OnTurnEnd"})
	state.TurnEndResolvedTurn = state.Turn
	return true
}

//AdvanceTurn进入下一回合，结算跨回合经济、清空临时词条与回合计数，保留冻结货架
func (e *Engine) AdvanceTurn(state *BuildState, nextTurn int) {
	e.NormalizeBuildState(state)
	if state.Turn > 0 && state.TurnEndResolvedTurn < state.Turn {
		e.ApplyTurnEndEffects(state)
	}
	if nextTurn < 1 {
		nextTurn = 1
	}
	tier := e.ResolveShopTier(nextTurn)
	rule := e.RuleForTier(tier)
	pillGold := e.ExtraGoldPerTurn(state)
	carryGold := state.PendingNextTurnGold

	state.Turn = nextTurn
	state.ShopTier = tier
	state.Gold = rule.TurnGold + pillGold + carryGold
	state.FreeRolls = rule.FreeRollsPerTurn
	state.RollCost = rule.RollCost
	state.PendingNextTurnGold = 0
	state.RollsThisTurn = 0
	state.GoldSpentThisTurn = 0
	state.ShopTriggersThisTurn = nil
	state.TempModifiers = nil

	//确保槽位数量与规则表一致
	for len(state.Slots) < rule.SlotCount {
		state.Slots = append(state.Slots, SlotState{SlotIndex: len(state.Slots), Sold: true})
	}
	if len(state.Slots) > rule.SlotCount {
		state.Slots = state.Slots[:rule.SlotCount]
	}
	e.rollUnfrozenSlots(state)
}

//Roll消耗免费刷新或金币重随全部未冻结或已售出的商店槽位，并触发OnRoll商店秘术
func (e *Engine) Roll(state *BuildState) error {
	e.NormalizeBuildState(state)
	if state.FreeRolls > 0 {
		state.FreeRolls--
	} else {
		if state.Gold < state.RollCost {
			return ErrNotEnoughGold
		}
		state.Gold -= state.RollCost
		state.GoldSpentThisTurn += state.RollCost
	}
	state.RollsThisTurn++
	e.rollUnfrozenSlots(state)
	e.triggerShopOccultisms(state, shopTriggerEvent{timing: "OnRoll"})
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

//Buy购买指定商店槽位，支持同名升星、双面多词条丹药、经济丹叠层上限、临场反制符与OnBuy秘术
func (e *Engine) Buy(state *BuildState, slotIndex int) error {
	e.NormalizeBuildState(state)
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
	starredUp := false
	boughtKind := slot.ItemKind
	switch slot.ItemKind {
	case ItemKindPet:
		if state.Pet != nil && state.Pet.Tag == slot.ItemTag {
			if state.Pet.Star >= MaxStarLevel {
				return ErrAlreadyMaxStar
			}
			state.Pet.Star++
			starredUp = true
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
			starredUp = true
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
			starredUp = true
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
		if pill.MaxStacks > 0 && state.PillStacks != nil && state.PillStacks[pill.PillTag] >= pill.MaxStacks {
			return ErrPillMaxStacks
		}
		modifiers := pill.EffectiveModifiers()
		if pill.IsNextBattleOnly {
			if state.TempModifiers == nil {
				state.TempModifiers = map[string]float64{}
			}
			for _, modifier := range modifiers {
				state.TempModifiers[modifier.StatTag] += modifier.Value
			}
		} else {
			for _, modifier := range modifiers {
				state.BonusStats[modifier.StatTag] += modifier.Value
			}
		}
		if state.PillStacks == nil {
			state.PillStacks = map[string]int{}
		}
		state.PillStacks[pill.PillTag]++
		state.PillsConsumed++

	default:
		return ErrInvalidItemKind
	}

	state.Gold = state.Gold - slot.Price + refundGold
	state.GoldSpentThisTurn += slot.Price
	slot.Sold = true
	slot.Frozen = false

	e.triggerShopOccultisms(state, shopTriggerEvent{
		timing:    "OnBuy",
		itemKind:  boughtKind,
		starredUp: starredUp,
	})
	return nil
}

//Sell卖出玩家已持有的灵宠，主动招式或秘术，按星级返还金币并触发OnSell商店秘术
func (e *Engine) Sell(state *BuildState, itemKind string, itemTag string) error {
	e.NormalizeBuildState(state)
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

	case ItemKindTrick:
		if state.ActiveTrick == nil {
			return ErrItemNotOwned
		}
		if itemTag != "" && state.ActiveTrick.Tag != itemTag {
			return ErrItemNotOwned
		}
		state.Gold += state.ActiveTrick.Star
		state.ActiveTrick = nil

	case ItemKindOccultism:
		sold := false
		for index, item := range state.Occultisms {
			if item.Tag == itemTag {
				state.Gold += item.Star
				state.Occultisms = append(state.Occultisms[:index], state.Occultisms[index+1:]...)
				sold = true
				break
			}
		}
		if !sold {
			return ErrItemNotOwned
		}

	default:
		return ErrInvalidItemKind
	}

	e.triggerShopOccultisms(state, shopTriggerEvent{
		timing:   "OnSell",
		itemKind: itemKind,
	})
	return nil
}

//BuildView组装下发给客户端展示的完整构筑视图，并直接调用battle.EvaluateDerived输出实时派生面板
func (e *Engine) BuildView(state *BuildState, heroDisplayName string, opponent *OpponentPreviewView) *BuildView {
	e.NormalizeBuildState(state)
	heroRow := e.heroRow(state.HeroTag)
	heroName := heroDisplayName
	if heroName == "" && heroRow != nil {
		heroName = heroRow.DisplayName
	}

	rawAttrs, finalAttrs, derivedBonus, derivedCtx, petBonusAtk, petBonusDef, petBonusHP := e.evaluateHeroStats(state, opponent)
	permAndTempAtk := state.BonusStats["Battle.Stat.Attack"] + state.TempModifiers["Battle.Stat.Attack"]
	permAndTempDef := state.BonusStats["Battle.Stat.Defense"] + state.TempModifiers["Battle.Stat.Defense"]
	permAndTempHP := state.BonusStats["Battle.Stat.MaxHP"] + state.TempModifiers["Battle.Stat.MaxHP"]
	permAndTempSpd := state.BonusStats["Battle.Stat.Speed"] + state.TempModifiers["Battle.Stat.Speed"]

	view := &BuildView{
		Turn:                state.Turn,
		ShopTier:            state.ShopTier,
		Gold:                state.Gold,
		FreeRolls:           state.FreeRolls,
		RollCost:            state.RollCost,
		ExtraGoldPerTurn:    e.ExtraGoldPerTurn(state),
		PendingNextTurnGold: state.PendingNextTurnGold,
		MaxOccultismSlots:   MaxOccultismSlots,
		PillsConsumed:       state.PillsConsumed,
		HeroName:            heroName,
		DaoBodyTag:          state.DaoBodyTag,
		DaoBody:             e.makeDaoBodyView(state.DaoBodyTag),
		PendingChoice:       clonePendingChoice(state.PendingChoice),
		HeroAttack:          finalAttrs[config.StatAttack],
		HeroDefense:         finalAttrs[config.StatDefense],
		HeroMaxHP:           finalAttrs[config.StatMaxHP],
		HeroSpeed:           finalAttrs[config.StatSpeed],
		BonusAttack:         permAndTempAtk + petBonusAtk,
		BonusDefense:        permAndTempDef + petBonusDef,
		BonusMaxHP:          permAndTempHP + petBonusHP,
		BonusSpeed:          permAndTempSpd,
		BonusStats:          cloneFloatMap(state.BonusStats),
		TempModifiers:       cloneFloatMap(state.TempModifiers),
		Stats:               attributesToPanel(finalAttrs),
		DerivedPreview:      buildDerivedPreview(state.DaoBodyTag, rawAttrs, finalAttrs, derivedBonus, derivedCtx),
		Occultisms:          make([]OwnedItemView, 0, len(state.Occultisms)),
		ShopSlots:           make([]SlotView, 0, len(state.Slots)),
		NextOpponent:        opponent,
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
	e.NormalizeBuildState(state)
	heroRow := e.heroRow(state.HeroTag)
	rawAttrs, _, _, _ := e.computeHeroRawAttributes(state)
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
		if occRow, ok := e.cfg.Occultisms[occ.Tag]; ok && occRow.ShopTriggerTiming != "" && len(occRow.AtomicEffects) == 0 {
			continue
		}
		skillTags = append(skillTags, occ.Tag)
		skillScaleBps[occ.Tag] = e.StarMultiplierBps(state.ShopTier, occ.Star)
	}
	skillTags = append(skillTags, battle.TagCounterDefault, battle.TagDeathDefault)

	heroUnit := battle.UnitInput{
		UnitTag:       charUnitTag,
		DisplayName:   heroName,
		SpineTag:      spineTag,
		VisualScale:   visualScale,
		Attributes:    attributesToInput(rawAttrs, maxEnergy),
		SkillTags:     skillTags,
		SkillScaleBps: skillScaleBps,
		DaoBodyTag:    state.DaoBodyTag,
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
	_, effAttrs, _, _, _, _, _ := e.evaluateHeroStats(state, nil)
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

//computeHeroRawAttributes汇总主角基础属性、永久多词条修饰、临场反制符与星级灵宠三维加成（未叠加道体派生）。
func (e *Engine) computeHeroRawAttributes(state *BuildState) ([config.StatArraySize]float64, float64, float64, float64) {
	attrs := config.DefaultAttributes()
	if heroRow := e.heroRow(state.HeroTag); heroRow != nil {
		attrs = heroRow.Attributes
	}
	for statTag, flatValue := range state.BonusStats {
		if kind, ok := config.ResolveStatKind(statTag); ok {
			attrs[kind] += flatValue
		}
	}
	for statTag, flatValue := range state.TempModifiers {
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
	//生命与速度保底为正数，与battle.newSim输入校验保持一致，其余属性保留受控负值供派生层读取。
	attrs[config.StatMaxHP] = math.Max(1, attrs[config.StatMaxHP])
	attrs[config.StatSpeed] = math.Max(1, attrs[config.StatSpeed])
	return attrs, petBonusAtk, petBonusDef, petBonusHP
}

//evaluateHeroStats计算主角未派生面板与经battle.EvaluateDerived结算后的实时生效面板。
func (e *Engine) evaluateHeroStats(state *BuildState, opponent *OpponentPreviewView) (
	[config.StatArraySize]float64,
	[config.StatArraySize]float64,
	battle.DerivedBonus,
	battle.DerivedContext,
	float64,
	float64,
	float64,
) {
	rawAttrs, petBonusAtk, petBonusDef, petBonusHP := e.computeHeroRawAttributes(state)
	derivedCtx := e.buildDerivedContext(state, rawAttrs, opponent)
	derivedBonus, err := battle.EvaluateDerived(battle.DerivedInput{
		DaoBodyTag: state.DaoBodyTag,
		Attributes: rawAttrs,
		Context:    derivedCtx,
	})
	if err != nil {
		derivedBonus = battle.DerivedBonus{}
	}
	finalAttrs := battle.ApplyDerivedAttributes(rawAttrs, derivedBonus)
	return rawAttrs, finalAttrs, derivedBonus, derivedCtx, petBonusAtk, petBonusDef, petBonusHP
}

//buildDerivedContext按当前携宠状态与已知对手速度构造与battle.sim一致的派生上下文。
func (e *Engine) buildDerivedContext(state *BuildState, rawAttrs [config.StatArraySize]float64, opponent *OpponentPreviewView) battle.DerivedContext {
	subordinates := 0
	if state.Pet != nil {
		if _, ok := e.cfg.Pets[state.Pet.Tag]; ok {
			subordinates = 1
		}
	}
	emptySlots := battle.MaxSlotCapacity - 1 - subordinates
	if emptySlots < 0 {
		emptySlots = 0
	}
	enemySpeed := 0.0
	if opponent != nil && opponent.Speed > 0 {
		enemySpeed = opponent.Speed
	}
	return battle.DerivedContext{
		EmptySlotCount: emptySlots,
		SlotCapacity:   battle.MaxSlotCapacity,
		AllyCount:      1 + subordinates,
		SelfHeroSpeed:  rawAttrs[config.StatSpeed],
		EnemyHeroSpeed: enemySpeed,
		InheritFactor:  1,
	}
}

//shopTriggerEvent表示一次商店触发事件上下文。
type shopTriggerEvent struct {
	timing    string
	itemKind  string
	starredUp bool
}

//triggerShopOccultisms按持有顺序结算指定时机的商店秘术，并严格执行每回合触发次数硬上限。
func (e *Engine) triggerShopOccultisms(state *BuildState, event shopTriggerEvent) {
	if state == nil || len(state.Occultisms) == 0 {
		return
	}
	for _, owned := range state.Occultisms {
		occRow, ok := e.cfg.Occultisms[owned.Tag]
		if !ok || occRow.ShopTriggerTiming != event.timing || occRow.ShopEffect == nil || occRow.ShopMaxTriggersPerTurn <= 0 {
			continue
		}
		used := 0
		if state.ShopTriggersThisTurn != nil {
			used = state.ShopTriggersThisTurn[owned.Tag]
		}
		remaining := occRow.ShopMaxTriggersPerTurn - used
		if remaining <= 0 {
			continue
		}

		effect := occRow.ShopEffect
		if len(effect.ItemKinds) > 0 && !containsString(effect.ItemKinds, event.itemKind) {
			continue
		}
		if effect.OnlyStarUp && !event.starredUp {
			continue
		}
		if effect.EveryNRolls > 0 && (state.RollsThisTurn <= 0 || state.RollsThisTurn%effect.EveryNRolls != 0) {
			continue
		}
		if effect.MinRemainingGold > 0 && state.Gold < effect.MinRemainingGold {
			continue
		}

		triggers := 1
		if effect.PerGoldSpent > 0 {
			triggers = state.GoldSpentThisTurn / effect.PerGoldSpent
			if triggers <= 0 {
				continue
			}
			if triggers > remaining {
				triggers = remaining
			}
		}

		starFactor := float64(e.StarMultiplierBps(state.ShopTier, owned.Star)) / float64(battle.BasisPointScale)
		for count := 0; count < triggers; count++ {
			if len(effect.NextTurnGoldByStar) > 0 {
				starIndex := owned.Star - 1
				if starIndex < 0 {
					starIndex = 0
				}
				if starIndex >= len(effect.NextTurnGoldByStar) {
					starIndex = len(effect.NextTurnGoldByStar) - 1
				}
				state.PendingNextTurnGold += effect.NextTurnGoldByStar[starIndex]
			}
			if effect.GoldBonus > 0 {
				bonusGold := int(math.Round(float64(effect.GoldBonus) * starFactor))
				if bonusGold < 1 {
					bonusGold = 1
				}
				state.Gold += bonusGold
			}
			if effect.FreeRollsBonus > 0 {
				state.FreeRolls += effect.FreeRollsBonus
			}
			for _, modifier := range effect.PermanentStats {
				state.BonusStats[modifier.StatTag] += math.Round(modifier.Value * starFactor)
			}
			if len(effect.RandomPermanentStats) > 0 {
				pick := int(nextRandUint64(&state.RngState) % uint64(len(effect.RandomPermanentStats)))
				chosen := effect.RandomPermanentStats[pick]
				state.BonusStats[chosen.StatTag] += math.Round(chosen.Value * starFactor)
			}
		}

		if state.ShopTriggersThisTurn == nil {
			state.ShopTriggersThisTurn = map[string]int{}
		}
		state.ShopTriggersThisTurn[owned.Tag] = used + triggers
	}
}

//generateDaoBodyChoice从配置表全部道体中确定性随机抽取3选1待确认状态。
func (e *Engine) generateDaoBodyChoice(state *BuildState) *PendingChoice {
	if len(e.cfg.DaoBodies) == 0 {
		return nil
	}
	tags := make([]string, 0, len(e.cfg.DaoBodies))
	for tag := range e.cfg.DaoBodies {
		if battle.IsKnownDaoBody(tag) {
			tags = append(tags, tag)
		}
	}
	sort.Strings(tags)
	if len(tags) == 0 {
		return nil
	}

	pickCount := DaoBodyChoiceCount
	if len(tags) < pickCount {
		pickCount = len(tags)
	}
	for index := 0; index < pickCount; index++ {
		swapOffset := int(nextRandUint64(&state.RngState) % uint64(len(tags)-index))
		tags[index], tags[index+swapOffset] = tags[index+swapOffset], tags[index]
	}

	options := make([]ChoiceOption, 0, pickCount)
	for _, tag := range tags[:pickCount] {
		row := e.cfg.DaoBodies[tag]
		options = append(options, ChoiceOption{
			Tag:            row.DaoBodyTag,
			DisplayName:    row.DisplayName,
			Description:    row.Description,
			IconPath:       row.IconPath,
			DerivedSummary: formatDaoBodyDerivedSummary(row),
			PenaltySummary: formatDaoBodyPenaltySummary(row),
		})
	}
	choiceID := fmt.Sprintf("dao_body_t%d_%08x", state.Turn, nextRandUint64(&state.RngState)&0xffffffff)
	return &PendingChoice{
		ChoiceID:   choiceID,
		ChoiceType: ChoiceTypeDaoBody,
		Title:      "择定开局道体（3选1）",
		Options:    options,
	}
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
			modifiers := pill.EffectiveModifiers()
			view.DisplayName = pill.DisplayName
			view.IconPath = pill.IconPath
			view.StatTag = pill.StatTag
			view.AddFlatValue = pill.AddFlatValue
			view.IsNextBattleOnly = pill.IsNextBattleOnly
			view.GoldPerTurn = pill.GoldPerTurn
			view.MaxStacks = pill.MaxStacks
			view.TagCategory = pill.TagCategory
			if state.PillStacks != nil {
				view.CurrentStacks = state.PillStacks[pill.PillTag]
			}
			if len(modifiers) > 0 {
				view.Modifiers = make([]config.StatModifier, len(modifiers))
				copy(view.Modifiers, modifiers)
			}
			view.Description = formatPillDescription(pill, modifiers)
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

//statTagLabel返回全部23项属性的中文短名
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
	case "Battle.Stat.Crit":
		return "暴击"
	case "Battle.Stat.Combo":
		return "连击"
	case "Battle.Stat.Dodge":
		return "闪避"
	case "Battle.Stat.Counter":
		return "反击"
	case "Battle.Stat.Stun":
		return "击晕"
	case "Battle.Stat.LifeSteal":
		return "吸血"
	case "Battle.Stat.AntiCrit":
		return "抗暴"
	case "Battle.Stat.AntiCombo":
		return "抗连击"
	case "Battle.Stat.AntiDodge":
		return "抗闪避"
	case "Battle.Stat.AntiCounter":
		return "抗反击"
	case "Battle.Stat.AntiStun":
		return "抗击晕"
	case "Battle.Stat.AntiLifeSteal":
		return "抗吸血"
	case "Battle.Stat.CritDamageBonus":
		return "爆伤"
	case "Battle.Stat.CritDamageReduction":
		return "爆抗"
	case "Battle.Stat.FinalDamageBonus":
		return "最终增伤"
	case "Battle.Stat.FinalDamageReduction":
		return "最终减伤"
	case "Battle.Stat.PetDamageBonus":
		return "灵宠增伤"
	case "Battle.Stat.PetDamageReduction":
		return "灵宠减伤"
	case "Battle.Stat.HealBonus":
		return "治疗加成"
	default:
		return statTag
	}
}

//statKindToTag按StatKind返回标准属性标签。
func statKindToTag(kind config.StatKind) string {
	switch kind {
	case config.StatAttack:
		return "Battle.Stat.Attack"
	case config.StatDefense:
		return "Battle.Stat.Defense"
	case config.StatMaxHP:
		return "Battle.Stat.MaxHP"
	case config.StatSpeed:
		return "Battle.Stat.Speed"
	case config.StatCrit:
		return "Battle.Stat.Crit"
	case config.StatCombo:
		return "Battle.Stat.Combo"
	case config.StatDodge:
		return "Battle.Stat.Dodge"
	case config.StatCounter:
		return "Battle.Stat.Counter"
	case config.StatStun:
		return "Battle.Stat.Stun"
	case config.StatLifeSteal:
		return "Battle.Stat.LifeSteal"
	case config.StatAntiCrit:
		return "Battle.Stat.AntiCrit"
	case config.StatAntiCombo:
		return "Battle.Stat.AntiCombo"
	case config.StatAntiDodge:
		return "Battle.Stat.AntiDodge"
	case config.StatAntiCounter:
		return "Battle.Stat.AntiCounter"
	case config.StatAntiStun:
		return "Battle.Stat.AntiStun"
	case config.StatAntiLifeSteal:
		return "Battle.Stat.AntiLifeSteal"
	case config.StatCritDamageBonus:
		return "Battle.Stat.CritDamageBonus"
	case config.StatCritDamageReduction:
		return "Battle.Stat.CritDamageReduction"
	case config.StatFinalDamageBonus:
		return "Battle.Stat.FinalDamageBonus"
	case config.StatFinalDamageReduction:
		return "Battle.Stat.FinalDamageReduction"
	case config.StatPetDamageBonus:
		return "Battle.Stat.PetDamageBonus"
	case config.StatPetDamageReduction:
		return "Battle.Stat.PetDamageReduction"
	case config.StatHealBonus:
		return "Battle.Stat.HealBonus"
	default:
		return ""
	}
}

//attributesToPanel把属性数组映射为完整23项展示结构体。
func attributesToPanel(attrs [config.StatArraySize]float64) StatPanelView {
	return StatPanelView{
		Attack:              attrs[config.StatAttack],
		Defense:             attrs[config.StatDefense],
		MaxHP:               attrs[config.StatMaxHP],
		Speed:               attrs[config.StatSpeed],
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

//buildDerivedPreview整理原始与派生后完整面板及非零派生条目明细。
func buildDerivedPreview(
	daoBodyTag string,
	rawAttrs [config.StatArraySize]float64,
	finalAttrs [config.StatArraySize]float64,
	bonus battle.DerivedBonus,
	ctx battle.DerivedContext,
) *DerivedPreviewView {
	entries := make([]DerivedStatEntry, 0, 8)
	for kind := config.StatKind(0); kind < config.StatCount; kind++ {
		flat := bonus.Flat[kind]
		pct := bonus.Pct[kind]
		var overridePtr *float64
		if bonus.StatOverrides != nil {
			if fixed, ok := bonus.StatOverrides[kind]; ok {
				copyValue := fixed
				overridePtr = &copyValue
			}
		}
		if flat == 0 && pct == 0 && overridePtr == nil {
			continue
		}
		tag := statKindToTag(kind)
		entries = append(entries, DerivedStatEntry{
			StatTag:       tag,
			Label:         statTagLabel(tag),
			FlatBonus:     flat,
			PercentBps:    pct,
			OverrideValue: overridePtr,
			FinalValue:    finalAttrs[kind],
		})
	}
	return &DerivedPreviewView{
		DaoBodyTag:     daoBodyTag,
		EmptySlotCount: ctx.EmptySlotCount,
		EnemyHeroSpeed: ctx.EnemyHeroSpeed,
		RawStats:       attributesToPanel(rawAttrs),
		FinalStats:     attributesToPanel(finalAttrs),
		Meta:           bonus.Meta,
		Entries:        entries,
	}
}

//makeDaoBodyView把已选道体标签组装为展示结构体。
func (e *Engine) makeDaoBodyView(daoBodyTag string) *DaoBodyView {
	if daoBodyTag == "" {
		return nil
	}
	row, ok := e.cfg.DaoBodies[daoBodyTag]
	if !ok {
		return nil
	}
	return &DaoBodyView{
		Tag:            row.DaoBodyTag,
		DisplayName:    row.DisplayName,
		Description:    row.Description,
		IconPath:       row.IconPath,
		DerivedSummary: formatDaoBodyDerivedSummary(row),
		PenaltySummary: formatDaoBodyPenaltySummary(row),
		ForbidSummon:   row.ForbidSummon,
	}
}

//formatDaoBodyDerivedSummary把道体正向派生规则参数格式化为简明说明。
func formatDaoBodyDerivedSummary(row *config.DaoBodyRow) string {
	if row == nil {
		return ""
	}
	parts := make([]string, 0, 4)
	rules := row.DerivedRules
	if rules.PetDamagePerDefenseBps > 0 {
		parts = append(parts, fmt.Sprintf("每100防御+%.0fbps灵宠增伤（上限%.0fbps）", rules.PetDamagePerDefenseBps*100, rules.PetDamageCapBps))
	}
	if rules.RoundShieldDefensePct > 0 {
		parts = append(parts, fmt.Sprintf("每回合初获防御%.0f%%护盾", rules.RoundShieldDefensePct*100))
	}
	if rules.CritPerSpeedBps > 0 {
		parts = append(parts, fmt.Sprintf("每高出10速度+%.0fbps暴击（上限%.0fbps），溢出暴击1:%.1f转爆伤（上限%.0fbps）",
			rules.CritPerSpeedBps*10, rules.CritCapBps, rules.CritOverflowRatio, rules.CritDamageCapBps))
	}
	if rules.DotPerMaxHpBps > 0 {
		parts = append(parts, fmt.Sprintf("每1000生命+%.0fbps持续伤害（上限%.0fbps）", rules.DotPerMaxHpBps*1000, rules.DotCapBps))
	}
	if rules.BigHitEnergyGain > 0 {
		parts = append(parts, fmt.Sprintf("单次掉血超10%%最大生命回能%.0f", rules.BigHitEnergyGain))
	}
	if rules.FinalDamagePerEmptySlotBps > 0 {
		parts = append(parts, fmt.Sprintf("每空置1从属位+%.0fbps最终增伤/+%.0fbps最终减伤（上限4格）",
			rules.FinalDamagePerEmptySlotBps, rules.FinalReductionPerEmptySlotBps))
	}
	if rules.CounterPerDefenseBps > 0 {
		parts = append(parts, fmt.Sprintf("每100防御+%.0fbps反击（上限%.0fbps）并附加%.0f%%防御真伤",
			rules.CounterPerDefenseBps*100, rules.CounterCapBps, rules.CounterDefenseDamageBps/100))
	}
	return strings.Join(parts, "；")
}

//formatDaoBodyPenaltySummary把道体代价参数格式化为简明说明。
func formatDaoBodyPenaltySummary(row *config.DaoBodyRow) string {
	if row == nil {
		return ""
	}
	parts := make([]string, 0, 4)
	penalties := row.Penalties
	if penalties.AttackPenaltyBps < 0 {
		parts = append(parts, fmt.Sprintf("自身攻击%.0f%%", penalties.AttackPenaltyBps/100))
	}
	if penalties.MaxHpPenaltyBps < 0 {
		parts = append(parts, fmt.Sprintf("最大生命%.0f%%", penalties.MaxHpPenaltyBps/100))
	}
	if penalties.DodgeOverride != nil {
		parts = append(parts, fmt.Sprintf("闪避锁定%.0f", *penalties.DodgeOverride))
	}
	if penalties.HealBonusOverride != nil {
		parts = append(parts, fmt.Sprintf("治疗加成固定%.0f%%", *penalties.HealBonusOverride/100))
	}
	if row.ForbidSummon {
		parts = append(parts, "禁止战内召唤")
	}
	if row.MaxUnitsOverride > 0 {
		parts = append(parts, fmt.Sprintf("单方单位上限%d", row.MaxUnitsOverride))
	}
	return strings.Join(parts, "；")
}

//formatPillDescription格式化丹药与临场反制符的多词条正负文案。
func formatPillDescription(pill *config.PillRow, modifiers []config.StatModifier) string {
	parts := make([]string, 0, len(modifiers)+2)
	for _, modifier := range modifiers {
		sign := "+"
		if modifier.Value < 0 {
			sign = ""
		}
		parts = append(parts, fmt.Sprintf("%s%s%.0f", statTagLabel(modifier.StatTag), sign, modifier.Value))
	}
	if pill.GoldPerTurn > 0 {
		parts = append(parts, fmt.Sprintf("每回合+%d金", pill.GoldPerTurn))
	}
	if pill.MaxStacks > 0 {
		parts = append(parts, fmt.Sprintf("上限%d层", pill.MaxStacks))
	}
	prefix := "永久"
	if pill.IsNextBattleOnly {
		prefix = "下场战斗生效"
	}
	if len(parts) == 0 {
		return prefix
	}
	return prefix + "：" + strings.Join(parts, "，")
}

//clonePendingChoice深拷贝PendingChoice，避免视图改动污染账本。
func clonePendingChoice(src *PendingChoice) *PendingChoice {
	if src == nil {
		return nil
	}
	copied := &PendingChoice{
		ChoiceID:   src.ChoiceID,
		ChoiceType: src.ChoiceType,
		Title:      src.Title,
		Options:    make([]ChoiceOption, len(src.Options)),
	}
	copy(copied.Options, src.Options)
	return copied
}

//cloneFloatMap拷贝非空浮点映射，空映射返回nil。
func cloneFloatMap(src map[string]float64) map[string]float64 {
	if len(src) == 0 {
		return nil
	}
	copied := make(map[string]float64, len(src))
	for key, value := range src {
		if value != 0 {
			copied[key] = value
		}
	}
	if len(copied) == 0 {
		return nil
	}
	return copied
}

//containsString判断字符串切片是否包含指定值。
func containsString(items []string, target string) bool {
	for _, item := range items {
		if item == target {
			return true
		}
	}
	return false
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
