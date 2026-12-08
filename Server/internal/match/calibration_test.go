package match

import (
	"encoding/json"
	"math"
	"sort"
	"testing"

	"cleansofttissue/server/internal/battle"
	"cleansofttissue/server/internal/shop"
)

// calibrationArchetype表示20局真实构筑标定中的单流派构筑蓝图。
type calibrationArchetype struct {
	daoBodyTag  string
	label       string
	petTag      string
	petStar     int
	trickTag    string
	trickStar   int
	occultisms  []string
	occStar     int
	pills       []string
	tempCounter string
}

// buildCalibrationState按真实商店Buy流程装配中后期构筑，确保完全复用正式引擎口径。
func buildCalibrationState(t *testing.T, engine *shop.Engine, arch calibrationArchetype, seed uint64) *shop.BuildState {
	t.Helper()
	state := engine.NewInitialBuild(seed)
	state.Turn = 8
	state.ShopTier = engine.ResolveShopTier(8)
	state.Gold = 500
	state.PendingChoice = nil
	state.DaoBodyTag = arch.daoBodyTag
	if arch.petTag != "" {
		state.Pet = &shop.OwnedItem{ItemKind: shop.ItemKindPet, Tag: arch.petTag, Star: arch.petStar}
	}
	if arch.trickTag != "" {
		state.ActiveTrick = &shop.OwnedItem{ItemKind: shop.ItemKindTrick, Tag: arch.trickTag, Star: arch.trickStar}
	}
	for _, occTag := range arch.occultisms {
		state.Occultisms = append(state.Occultisms, shop.OwnedItem{
			ItemKind: shop.ItemKindOccultism,
			Tag:      occTag,
			Star:     arch.occStar,
		})
	}
	for _, pillTag := range arch.pills {
		state.Slots[0] = shop.SlotState{SlotIndex: 0, ItemKind: shop.ItemKindPill, ItemTag: pillTag, ShopTier: 4, Price: 2}
		if err := engine.Buy(state, 0); err != nil {
			t.Fatalf("buy pill %s for %s failed: %v", pillTag, arch.daoBodyTag, err)
		}
	}
	if arch.tempCounter != "" {
		state.Slots[0] = shop.SlotState{SlotIndex: 0, ItemKind: shop.ItemKindPill, ItemTag: arch.tempCounter, ShopTier: 3, Price: 2}
		if err := engine.Buy(state, 0); err != nil {
			t.Fatalf("buy counter %s for %s failed: %v", arch.tempCounter, arch.daoBodyTag, err)
		}
	}
	return state
}

// percentileInt从已升序排序的整数切片按线性插值近似取分位数。
func percentileInt(sorted []int, p float64) float64 {
	if len(sorted) == 0 {
		return 0
	}
	if len(sorted) == 1 {
		return float64(sorted[0])
	}
	pos := p * float64(len(sorted)-1)
	low := int(math.Floor(pos))
	high := int(math.Ceil(pos))
	if low == high {
		return float64(sorted[low])
	}
	weight := pos - float64(low)
	return float64(sorted[low])*(1-weight) + float64(sorted[high])*weight
}

// TestPhase1CalibrationTwentyMatches基于真实CSV执行4大道体20局交叉对战标定并输出完整报告。
func TestPhase1CalibrationTwentyMatches(t *testing.T) {
	cfg := loadRealConfigForMatchTest(t)
	engine := shop.NewEngine(cfg)

	archetypes := map[string]calibrationArchetype{
		"DaoBody.WanShou": {
			daoBodyTag: "DaoBody.WanShou",
			label:      "万兽真君",
			petTag:     "Unit.Pet.115001",
			petStar:    2,
			trickTag:   "Battle.Trick.Active.JingShi",
			trickStar:  2,
			occultisms: []string{
				"Battle.Occultism.123001",
				"Battle.Occultism.124001",
				"Battle.Occultism.123004",
				"Battle.Occultism.124008",
			},
			occStar: 2,
			pills: []string{
				"Pill.Dual.PET_ATK.T3",
				"Pill.Dual.PET_ATK.T3",
				"Pill.Dual.DEF_CRIT.T2",
				"Pill.Dual.DEF_CRIT.T2",
				"Pill.Dual.TITAN.T4",
				"Pill.Defense.T3",
			},
		},
		"DaoBody.JueYing": {
			daoBodyTag: "DaoBody.JueYing",
			label:      "绝影剑尊",
			petTag:     "Unit.Pet.113001",
			petStar:    2,
			trickTag:   "Battle.Trick.Active.WanJian",
			trickStar:  2,
			occultisms: []string{
				"Battle.Occultism.124002",
				"Battle.Occultism.124004",
				"Battle.Occultism.123007",
				"Battle.Occultism.122008",
			},
			occStar: 2,
			pills: []string{
				"Pill.Dual.SPD_HP.T1",
				"Pill.Dual.SPD_HP.T1",
				"Pill.Dual.CRIT_DODGE.T2",
				"Pill.Dual.CRIT_DODGE.T2",
				"Pill.Dual.COMBO_DEF.T3",
				"Pill.Dual.BERSERK.T4",
				"Pill.Speed.T3",
			},
		},
		"DaoBody.LianKui": {
			daoBodyTag: "DaoBody.LianKui",
			label:      "炼傀魔尊",
			petTag:     "Unit.Pet.114004",
			petStar:    2,
			trickTag:   "Battle.Trick.Active.LiHuo",
			trickStar:  2,
			occultisms: []string{
				"Battle.Occultism.124005",
				"Battle.Occultism.123006",
				"Battle.Occultism.124001",
				"Battle.Occultism.122001",
			},
			occStar: 2,
			pills: []string{
				"Pill.Dual.HP_DEF.T1",
				"Pill.Dual.HP_DEF.T1",
				"Pill.Dual.TITAN.T4",
				"Pill.Dual.ATK_DEF.T1",
				"Pill.MaxHP.T3",
				"Pill.MaxHP.T3",
			},
		},
		"DaoBody.WuGou": {
			daoBodyTag: "DaoBody.WuGou",
			label:      "无垢剑体",
			petTag:     "",
			petStar:    0,
			trickTag:   "Battle.Trick.Active.QingLian",
			trickStar:  2,
			occultisms: []string{
				"Battle.Occultism.123001",
				"Battle.Occultism.123002",
				"Battle.Occultism.123003",
				"Battle.Occultism.123004",
			},
			occStar: 2,
			pills: []string{
				"Pill.Dual.DEF_SPD.T1",
				"Pill.Dual.DEF_SPD.T1",
				"Pill.Dual.TITAN.T4",
				"Pill.Dual.ATK_DEF.T1",
				"Pill.Dual.ATK_DEF.T1",
				"Pill.Dual.DEF_CRIT.T2",
				"Pill.Defense.T3",
				"Pill.MaxHP.T2",
			},
		},
	}

	//20局对称赛程：4大道体各出战10局（先手Myself 5局 + 后手Enemy 5局），覆盖全部6组交叉对阵。
	type fixture struct {
		myself string
		enemy  string
		seed   int64
	}
	schedule := []fixture{
		//万兽 vs 绝影 (4局)
		{"DaoBody.WanShou", "DaoBody.JueYing", 20260101},
		{"DaoBody.WanShou", "DaoBody.JueYing", 20260102},
		{"DaoBody.JueYing", "DaoBody.WanShou", 20260103},
		{"DaoBody.JueYing", "DaoBody.WanShou", 20260104},
		//炼傀 vs 无垢 (4局)
		{"DaoBody.LianKui", "DaoBody.WuGou", 20260201},
		{"DaoBody.LianKui", "DaoBody.WuGou", 20260202},
		{"DaoBody.WuGou", "DaoBody.LianKui", 20260203},
		{"DaoBody.WuGou", "DaoBody.LianKui", 20260204},
		//万兽 vs 炼傀 (3局)
		{"DaoBody.WanShou", "DaoBody.LianKui", 20260301},
		{"DaoBody.WanShou", "DaoBody.LianKui", 20260302},
		{"DaoBody.LianKui", "DaoBody.WanShou", 20260303},
		//绝影 vs 无垢 (3局)
		{"DaoBody.JueYing", "DaoBody.WuGou", 20260401},
		{"DaoBody.JueYing", "DaoBody.WuGou", 20260402},
		{"DaoBody.WuGou", "DaoBody.JueYing", 20260403},
		//万兽 vs 无垢 (3局)
		{"DaoBody.WanShou", "DaoBody.WuGou", 20260501},
		{"DaoBody.WuGou", "DaoBody.WanShou", 20260502},
		{"DaoBody.WuGou", "DaoBody.WanShou", 20260503},
		//绝影 vs 炼傀 (3局)
		{"DaoBody.JueYing", "DaoBody.LianKui", 20260601},
		{"DaoBody.LianKui", "DaoBody.JueYing", 20260602},
		{"DaoBody.LianKui", "DaoBody.JueYing", 20260603},
	}
	if len(schedule) != 20 {
		t.Fatalf("calibration schedule must have 20 matches, got %d", len(schedule))
	}

	type daoStats struct {
		played   int
		wins     int
		losses   int
		draws    int
		survived int
	}
	daoTags := []string{"DaoBody.WanShou", "DaoBody.JueYing", "DaoBody.LianKui", "DaoBody.WuGou"}
	statsByDao := map[string]*daoStats{}
	for _, tag := range daoTags {
		statsByDao[tag] = &daoStats{}
	}

	rounds := make([]int, 0, len(schedule))
	timeouts := 0
	totalHeroes := 0
	survivedHeroes := 0
	totalFullBytes := 0
	totalCompactBytes := 0
	maxFullBytes := 0
	maxCompactBytes := 0

	t.Log("=== Phase 1 20-Match Real Build Calibration Report ===")
	for idx, matchFix := range schedule {
		leftArch := archetypes[matchFix.myself]
		rightArch := archetypes[matchFix.enemy]
		leftState := buildCalibrationState(t, engine, leftArch, uint64(matchFix.seed))
		rightState := buildCalibrationState(t, engine, rightArch, uint64(matchFix.seed+1000))

		leftUnits := engine.ToBattleTeamUnitsForSide(leftState, leftArch.label, battle.TeamMyself)
		rightUnits := engine.ToBattleTeamUnitsForSide(rightState, rightArch.label, battle.TeamEnemy)

		fullPacket, err := battle.Simulate(cfg, &battle.Request{
			ProtocolVersion:  battle.ProtocolVersion,
			Seed:             matchFix.seed,
			RoundCap:         battle.MaxRoundLimit,
			CompactSnapshots: false,
			Teams: map[string][]battle.UnitInput{
				string(battle.TeamMyself): leftUnits,
				string(battle.TeamEnemy):  rightUnits,
			},
		})
		if err != nil {
			t.Fatalf("match %02d (%s vs %s) full simulate failed: %v", idx+1, leftArch.label, rightArch.label, err)
		}
		compactPacket, err := battle.Simulate(cfg, &battle.Request{
			ProtocolVersion:  battle.ProtocolVersion,
			Seed:             matchFix.seed,
			RoundCap:         battle.MaxRoundLimit,
			CompactSnapshots: true,
			Teams: map[string][]battle.UnitInput{
				string(battle.TeamMyself): leftUnits,
				string(battle.TeamEnemy):  rightUnits,
			},
		})
		if err != nil {
			t.Fatalf("match %02d (%s vs %s) compact simulate failed: %v", idx+1, leftArch.label, rightArch.label, err)
		}
		if fullPacket.Result != compactPacket.Result || len(fullPacket.Steps) != len(compactPacket.Steps) {
			t.Fatalf("match %02d compact vs full divergence: result %+v vs %+v steps %d vs %d",
				idx+1, fullPacket.Result, compactPacket.Result, len(fullPacket.Steps), len(compactPacket.Steps))
		}
		if fullPacket.Result.EndReason == battle.EndError {
			t.Fatalf("match %02d ended in error", idx+1)
		}

		fullRaw, err := json.Marshal(fullPacket)
		if err != nil {
			t.Fatalf("marshal full packet failed: %v", err)
		}
		compactRaw, err := json.Marshal(compactPacket)
		if err != nil {
			t.Fatalf("marshal compact packet failed: %v", err)
		}
		fullBytes := len(fullRaw)
		compactBytes := len(compactRaw)
		totalFullBytes += fullBytes
		totalCompactBytes += compactBytes
		if fullBytes > maxFullBytes {
			maxFullBytes = fullBytes
		}
		if compactBytes > maxCompactBytes {
			maxCompactBytes = compactBytes
		}
		savingPct := (1.0 - float64(compactBytes)/float64(fullBytes)) * 100.0

		rounds = append(rounds, fullPacket.Result.EndRound)
		if fullPacket.Result.EndReason == battle.EndTimeout {
			timeouts++
		}

		leftStat := statsByDao[matchFix.myself]
		rightStat := statsByDao[matchFix.enemy]
		leftStat.played++
		rightStat.played++
		if fullPacket.Result.Draw {
			leftStat.draws++
			rightStat.draws++
		} else if fullPacket.Result.Winner == battle.TeamMyself {
			leftStat.wins++
			rightStat.losses++
		} else {
			rightStat.wins++
			leftStat.losses++
		}

		totalHeroes += 2
		leftHP := 0.0
		rightHP := 0.0
		if fullPacket.FinalSides.Myself.Character != nil {
			leftHP = fullPacket.FinalSides.Myself.Character.HP
		}
		if fullPacket.FinalSides.Enemy.Character != nil {
			rightHP = fullPacket.FinalSides.Enemy.Character.HP
		}
		if leftHP > 0 {
			leftStat.survived++
			survivedHeroes++
		}
		if rightHP > 0 {
			rightStat.survived++
			survivedHeroes++
		}

		winnerLabel := "Draw"
		if fullPacket.Result.Winner == battle.TeamMyself {
			winnerLabel = leftArch.label
		} else if fullPacket.Result.Winner == battle.TeamEnemy {
			winnerLabel = rightArch.label
		}
		t.Logf("Match %02d | %s vs %s | seed=%d | round=%2d | reason=%-7s | winner=%s | hp=%.0f/%.0f | json full=%dB compact=%dB (-%.1f%%)",
			idx+1, leftArch.label, rightArch.label, matchFix.seed, fullPacket.Result.EndRound,
			fullPacket.Result.EndReason, winnerLabel, leftHP, rightHP, fullBytes, compactBytes, savingPct)
	}

	sortedRounds := make([]int, len(rounds))
	copy(sortedRounds, rounds)
	sort.Ints(sortedRounds)
	minRound := sortedRounds[0]
	medianRound := percentileInt(sortedRounds, 0.50)
	p90Round := percentileInt(sortedRounds, 0.90)
	maxRound := sortedRounds[len(sortedRounds)-1]

	avgFull := float64(totalFullBytes) / float64(len(schedule))
	avgCompact := float64(totalCompactBytes) / float64(len(schedule))
	avgCompressionPct := (1.0 - avgCompact/avgFull) * 100.0
	heroSurvivalPct := float64(survivedHeroes) / float64(totalHeroes) * 100.0
	timeoutPct := float64(timeouts) / float64(len(schedule)) * 100.0

	//基于20局实测分布推算推荐标定值：
	//CataclysmStartRound取略高于p90且不超过max的收敛点（加速长局收尾又不干扰中位节奏），
	//MaxRoundLimit在CataclysmStartRound之上预留足够天劫层数（至少+10~12回合且覆盖实测max）。
	recCataclysm := int(math.Ceil(p90Round)) + 2
	if recCataclysm < 12 {
		recCataclysm = 12
	}
	if recCataclysm > 24 {
		recCataclysm = 24
	}
	recMaxRound := recCataclysm + 12
	if recMaxRound < maxRound+4 {
		recMaxRound = maxRound + 4
	}
	if recMaxRound < 30 {
		recMaxRound = 30
	}

	t.Log("=== Round Distribution (20 matches) ===")
	t.Logf("min=%d | median=%.1f | p90=%.1f | max=%d | timeouts=%d/%d (%.1f%%) | hero_survival=%d/%d (%.1f%%)",
		minRound, medianRound, p90Round, maxRound, timeouts, len(schedule), timeoutPct, survivedHeroes, totalHeroes, heroSurvivalPct)

	t.Log("=== DaoBody Win Rates ===")
	for _, tag := range daoTags {
		st := statsByDao[tag]
		winRate := float64(st.wins) / float64(st.played) * 100.0
		survRate := float64(st.survived) / float64(st.played) * 100.0
		t.Logf("%-16s (%s) | played=%2d W=%2d L=%2d D=%d | win_rate=%5.1f%% | hero_survival=%5.1f%%",
			tag, archetypes[tag].label, st.played, st.wins, st.losses, st.draws, winRate, survRate)
	}

	t.Log("=== Replay Packet JSON Size Comparison ===")
	t.Logf("CompactSnapshots=false | avg=%.0fB (%.1fKB) | max=%dB (%.1fKB)", avgFull, avgFull/1024.0, maxFullBytes, float64(maxFullBytes)/1024.0)
	t.Logf("CompactSnapshots=true  | avg=%.0fB (%.1fKB) | max=%dB (%.1fKB) | avg_reduction=%.1f%%", avgCompact, avgCompact/1024.0, maxCompactBytes, float64(maxCompactBytes)/1024.0, avgCompressionPct)

	t.Log("=== Recommended Calibration Thresholds ===")
	t.Logf("Recommended CataclysmStartRound=%d, MaxRoundLimit=%d (based on median=%.1f, p90=%.1f, max=%d, timeout_rate=%.1f%%)",
		recCataclysm, recMaxRound, medianRound, p90Round, maxRound, timeoutPct)

	//标定基础门槛断言：无死循环报错、CompactSnapshots有显著压缩效果。
	if avgCompressionPct < 20.0 {
		t.Fatalf("CompactSnapshots compression ratio too low: %.1f%%", avgCompressionPct)
	}
	for _, tag := range daoTags {
		if statsByDao[tag].played != 10 {
			t.Fatalf("%s played %d matches, want 10", tag, statsByDao[tag].played)
		}
	}
}
