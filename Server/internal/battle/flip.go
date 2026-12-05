package battle

import "encoding/json"

//FlipReplayJSONForDefender把以房主为Myself录制的权威战报镜像翻转为客方视角，保证双端均以己方居左观看同一场战斗
func FlipReplayJSONForDefender(rawJSON string) (string, error) {
	var packet Packet
	if err := json.Unmarshal([]byte(rawJSON), &packet); err != nil {
		return "", err
	}

	//1. 互换开场与终局双方快照
	flipSides(&packet.InitialSides)
	flipSides(&packet.FinalSides)

	//2. 互换全部离散步骤与结算明细中的阵营与单位标签
	for i := range packet.Steps {
		step := &packet.Steps[i]
		step.ActorTeam = flipTeam(step.ActorTeam)
		step.ActorUnitTag = flipUnitTag(step.ActorUnitTag)
		step.TargetTeam = flipTeam(step.TargetTeam)
		step.TargetUnitTag = flipUnitTag(step.TargetUnitTag)
		flipUnitSnapshot(step.ActorSnapshot)
		flipUnitSnapshot(step.TargetSnapshot)
		for j := range step.Outcomes {
			out := &step.Outcomes[j]
			out.TargetTeam = flipTeam(out.TargetTeam)
			out.TargetUnitTag = flipUnitTag(out.TargetUnitTag)
			flipUnitSnapshot(out.ActorSnapshot)
			flipUnitSnapshot(out.TargetSnapshot)
		}
	}

	//3. 互换权威胜负与扣心/胜场增量
	packet.Result.Winner = flipTeam(packet.Result.Winner)
	if packet.Result.Winner == TeamMyself {
		packet.Result.MyselfVictoriesDelta = 1
		packet.Result.MyselfLivesDelta = 0
	} else if packet.Result.Winner == TeamEnemy {
		packet.Result.MyselfVictoriesDelta = 0
		packet.Result.MyselfLivesDelta = -1
	}

	flipped, err := json.Marshal(&packet)
	if err != nil {
		return "", err
	}
	return string(flipped), nil
}

//flipSides互换Sides中的Myself与Enemy及其内部单位标签
func flipSides(sides *Sides) {
	if sides == nil {
		return
	}
	origMyself := sides.Myself
	origEnemy := sides.Enemy
	flipSideInfo(&origMyself)
	flipSideInfo(&origEnemy)
	sides.Myself = origEnemy
	sides.Enemy = origMyself
}

//flipSideInfo翻转单方快照内主角与灵宠的阵营标签
func flipSideInfo(side *SideInfo) {
	if side == nil {
		return
	}
	flipUnitSnapshot(side.Character)
	flipUnitSnapshot(side.Pet)
}

//flipUnitSnapshot翻转单个单位快照的Team与UnitTag
func flipUnitSnapshot(snap *UnitSnapshot) {
	if snap == nil {
		return
	}
	snap.Team = flipTeam(snap.Team)
	snap.UnitTag = flipUnitTag(snap.UnitTag)
}

//flipTeam互换Myself与Enemy阵营标识
func flipTeam(team Team) Team {
	switch team {
	case TeamMyself:
		return TeamEnemy
	case TeamEnemy:
		return TeamMyself
	default:
		return team
	}
}

//flipUnitTag互换主角与灵宠的Myself/Enemy单位标签
func flipUnitTag(tag string) string {
	switch tag {
	case TagUnitMyselfChar:
		return TagUnitEnemyChar
	case TagUnitEnemyChar:
		return TagUnitMyselfChar
	case TagUnitMyselfPet:
		return TagUnitEnemyPet
	case TagUnitEnemyPet:
		return TagUnitMyselfPet
	default:
		return tag
	}
}
