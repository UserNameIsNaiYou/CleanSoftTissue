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

//GhostSnapshotRecord表示ghost_snapshots表中的异步真人幽灵快照
type GhostSnapshotRecord struct {
	ID           string `json:"id"`
	UserID       string `json:"user_id"`
	Turn         int    `json:"turn"`
	Victories    int    `json:"victories"`
	SnapshotJSON string `json:"-"`
	PowerScore   int    `json:"power_score"`
	CreatedAt    int64  `json:"created_at"`
}

//RoomRecord表示rooms表中的双人好友房间记录
type RoomRecord struct {
	RoomCode     string `json:"room_code"`
	HostUserID   string `json:"host_user_id"`
	GuestUserID  string `json:"guest_user_id"`
	MatchID      string `json:"match_id"`
	SettingsJSON string `json:"-"`
	Status       string `json:"status"`
	CreatedAt    int64  `json:"created_at"`
	UpdatedAt    int64  `json:"updated_at"`
}

//IdempotencyRecord表示幂等键对应的历史响应
type IdempotencyRecord struct {
	StatusCode   int
	ResponseJSON string
}

//BattleHistoryEntry表示历史对局中单场战报摘要
type BattleHistoryEntry struct {
	BattleID        string `json:"battle_id"`
	Turn            int    `json:"turn"`
	WinnerSide      string `json:"winner_side"`
	OpponentName    string `json:"opponent_name"`
	OpponentIsGhost bool   `json:"opponent_is_ghost"`
	CreatedAt       int64  `json:"created_at"`
}

//MatchHistoryItem表示历史对局查询单条摘要
type MatchHistoryItem struct {
	MatchID         string               `json:"match_id"`
	Mode            string               `json:"mode"`
	State           string               `json:"state"`
	Outcome         string               `json:"outcome"`
	CurrentTurn     int                  `json:"current_turn"`
	Lives           int                  `json:"lives"`
	MaxLives        int                  `json:"max_lives"`
	Victories       int                  `json:"victories"`
	TargetVictories int                  `json:"target_victories"`
	Losses          int                  `json:"losses"`
	BattleIDs       []string             `json:"battle_ids"`
	Battles         []BattleHistoryEntry `json:"battles"`
	UpdatedAt       int64                `json:"updated_at"`
}

//UserStatsSummary表示玩家在随机匹配中的积分，胜率与连胜统计
type UserStatsSummary struct {
	EloRating        int     `json:"elo_rating"`
	TotalMatches     int     `json:"total_matches"`
	TotalTenWins     int     `json:"total_ten_wins"`
	BattleWins       int     `json:"battle_wins"`
	BattleLosses     int     `json:"battle_losses"`
	WinRatePct       float64 `json:"win_rate_pct"`
	CurrentWinStreak int     `json:"current_win_streak"`
	BestWinStreak    int     `json:"best_win_streak"`
	GhostPoolCount   int     `json:"ghost_pool_count"`
}
