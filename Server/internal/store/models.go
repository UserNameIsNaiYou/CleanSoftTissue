package store

//UserRecord表示users表中的玩家主档案
type UserRecord struct {
	ID          string `json:"user_id"`
	DisplayName string `json:"display_name"`
	EloRating   int    `json:"elo_rating"`
	CreatedAt   int64  `json:"created_at"`
	UpdatedAt   int64  `json:"updated_at"`
}

//MatchRecord表示matches表中的对局主记录
type MatchRecord struct {
	ID              string `json:"match_id"`
	Mode            string `json:"mode"`
	State           string `json:"state"`
	CurrentTurn     int    `json:"current_turn"`
	MaxLives        int    `json:"max_lives"`
	TargetVictories int    `json:"target_victories"`
	TurnDurationSec int    `json:"turn_duration_sec"`
	TurnEndUnixMs   int64  `json:"turn_end_unix_ms"`
	WinnerUserID    string `json:"winner_user_id"`
	CreatedAt       int64  `json:"created_at"`
	UpdatedAt       int64  `json:"updated_at"`
}

//ParticipationRecord表示participations表中玩家在某局内的状态与棋盘
type ParticipationRecord struct {
	ID           string `json:"id"`
	MatchID      string `json:"match_id"`
	UserID       string `json:"user_id"`
	State        string `json:"state"`
	Lives        int    `json:"lives"`
	Victories    int    `json:"victories"`
	Losses       int    `json:"losses"`
	BuildJSON    string `json:"-"`
	Version      int    `json:"version"`
	LastBattleID string `json:"last_battle_id"`
	UpdatedAt    int64  `json:"updated_at"`
}

//BattleRecord表示battles表中的权威战报归档
type BattleRecord struct {
	ID             string `json:"battle_id"`
	MatchID        string `json:"match_id"`
	Turn           int    `json:"turn"`
	AttackerUserID string `json:"attacker_user_id"`
	DefenderUserID string `json:"defender_user_id"`
	Seed           int64  `json:"seed"`
	WinnerSide     string `json:"winner_side"`
	ReplayJSON     string `json:"-"`
	CreatedAt      int64  `json:"created_at"`
}

//IdempotencyRecord表示幂等键对应的历史响应
type IdempotencyRecord struct {
	StatusCode   int
	ResponseJSON string
}

//MatchHistoryItem表示历史对局查询单条摘要
type MatchHistoryItem struct {
	MatchID         string   `json:"match_id"`
	Mode            string   `json:"mode"`
	State           string   `json:"state"`
	CurrentTurn     int      `json:"current_turn"`
	Lives           int      `json:"lives"`
	MaxLives        int      `json:"max_lives"`
	Victories       int      `json:"victories"`
	TargetVictories int      `json:"target_victories"`
	Losses          int      `json:"losses"`
	BattleIDs       []string `json:"battle_ids"`
	UpdatedAt       int64    `json:"updated_at"`
}
