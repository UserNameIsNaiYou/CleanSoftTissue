package store

import (
	"database/sql"
	"encoding/json"
	"errors"
	"fmt"
	"math"
	"os"
	"path/filepath"
	"strings"
	"time"

	_ "modernc.org/sqlite"
)

//ErrNotFound表示查询目标记录不存在
var ErrNotFound = errors.New("record not found")

//Store封装SQLite连接与全部表读写操作
type Store struct {
	db *sql.DB
}

//Open打开或创建SQLite单文件数据库并自动执行建表迁移
func Open(dbPath string) (*Store, error) {
	if dbPath == "" {
		return nil, fmt.Errorf("database path is empty")
	}
	if dbPath != ":memory:" {
		parentDir := filepath.Dir(dbPath)
		if parentDir != "" && parentDir != "." {
			if err := os.MkdirAll(parentDir, 0o755); err != nil {
				return nil, fmt.Errorf("create database directory failed: %w", err)
			}
		}
	}

	db, err := sql.Open("sqlite", dbPath)
	if err != nil {
		return nil, fmt.Errorf("open sqlite failed: %w", err)
	}
	//SQLite单写连接池，避免并发写触发SQLITE_BUSY
	db.SetMaxOpenConns(1)
	db.SetMaxIdleConns(1)

	pragmas := []string{
		"PRAGMA journal_mode=WAL;",
		"PRAGMA foreign_keys=ON;",
		"PRAGMA busy_timeout=5000;",
		"PRAGMA synchronous=NORMAL;",
	}
	for _, pragma := range pragmas {
		if _, err := db.Exec(pragma); err != nil {
			_ = db.Close()
			return nil, fmt.Errorf("apply sqlite pragma %s failed: %w", pragma, err)
		}
	}

	instance := &Store{db: db}
	if err := instance.migrate(); err != nil {
		_ = db.Close()
		return nil, err
	}
	return instance, nil
}

//Close关闭数据库连接
func (s *Store) Close() error {
	if s == nil || s.db == nil {
		return nil
	}
	return s.db.Close()
}

//migrate创建全部核心业务表与索引
func (s *Store) migrate() error {
	statements := []string{
		`CREATE TABLE IF NOT EXISTS users (
			id TEXT PRIMARY KEY,
			display_name TEXT NOT NULL,
			elo_rating INTEGER NOT NULL DEFAULT 1000,
			created_at INTEGER NOT NULL,
			updated_at INTEGER NOT NULL
		);`,
		`CREATE TABLE IF NOT EXISTS user_identities (
			provider TEXT NOT NULL,
			external_id TEXT NOT NULL,
			user_id TEXT NOT NULL,
			created_at INTEGER NOT NULL,
			PRIMARY KEY (provider, external_id),
			FOREIGN KEY (user_id) REFERENCES users(id)
		);`,
		`CREATE TABLE IF NOT EXISTS matches (
			id TEXT PRIMARY KEY,
			mode TEXT NOT NULL,
			state TEXT NOT NULL,
			current_turn INTEGER NOT NULL,
			max_lives INTEGER NOT NULL,
			target_victories INTEGER NOT NULL,
			turn_duration_sec INTEGER NOT NULL DEFAULT 0,
			turn_end_unix_ms INTEGER NOT NULL DEFAULT 0,
			winner_user_id TEXT NOT NULL DEFAULT '',
			created_at INTEGER NOT NULL,
			updated_at INTEGER NOT NULL
		);`,
		`CREATE TABLE IF NOT EXISTS participations (
			id TEXT PRIMARY KEY,
			match_id TEXT NOT NULL,
			user_id TEXT NOT NULL,
			state TEXT NOT NULL,
			lives INTEGER NOT NULL,
			victories INTEGER NOT NULL,
			losses INTEGER NOT NULL,
			build_json TEXT NOT NULL,
			version INTEGER NOT NULL,
			last_battle_id TEXT NOT NULL DEFAULT '',
			updated_at INTEGER NOT NULL,
			FOREIGN KEY (match_id) REFERENCES matches(id),
			FOREIGN KEY (user_id) REFERENCES users(id)
		);`,
		`CREATE UNIQUE INDEX IF NOT EXISTS idx_participations_match_user ON participations(match_id, user_id);`,
		`CREATE INDEX IF NOT EXISTS idx_participations_user_updated ON participations(user_id, updated_at DESC);`,
		`CREATE TABLE IF NOT EXISTS rooms (
			room_code TEXT PRIMARY KEY,
			host_user_id TEXT NOT NULL,
			guest_user_id TEXT NOT NULL DEFAULT '',
			match_id TEXT NOT NULL DEFAULT '',
			settings_json TEXT NOT NULL DEFAULT '{}',
			status TEXT NOT NULL,
			created_at INTEGER NOT NULL,
			updated_at INTEGER NOT NULL
		);`,
		`CREATE TABLE IF NOT EXISTS ghost_snapshots (
			id TEXT PRIMARY KEY,
			user_id TEXT NOT NULL,
			turn INTEGER NOT NULL,
			victories INTEGER NOT NULL,
			snapshot_json TEXT NOT NULL,
			power_score INTEGER NOT NULL DEFAULT 0,
			created_at INTEGER NOT NULL
		);`,
		`CREATE INDEX IF NOT EXISTS idx_ghost_turn_victories ON ghost_snapshots(turn, victories);`,
		`CREATE TABLE IF NOT EXISTS battles (
			id TEXT PRIMARY KEY,
			match_id TEXT NOT NULL,
			turn INTEGER NOT NULL,
			attacker_user_id TEXT NOT NULL,
			defender_user_id TEXT NOT NULL DEFAULT '',
			attacker_name TEXT NOT NULL DEFAULT '',
			defender_name TEXT NOT NULL DEFAULT '',
			seed INTEGER NOT NULL,
			winner_side TEXT NOT NULL,
			replay_json TEXT NOT NULL,
			created_at INTEGER NOT NULL
		);`,
		`CREATE INDEX IF NOT EXISTS idx_battles_match_turn ON battles(match_id, turn);`,
		`CREATE TABLE IF NOT EXISTS idempotency_keys (
			user_id TEXT NOT NULL,
			request_id TEXT NOT NULL,
			endpoint TEXT NOT NULL,
			status_code INTEGER NOT NULL,
			response_json TEXT NOT NULL,
			created_at INTEGER NOT NULL,
			PRIMARY KEY (user_id, request_id, endpoint)
		);`,
	}

	for _, statement := range statements {
		if _, err := s.db.Exec(statement); err != nil {
			return fmt.Errorf("migrate sqlite schema failed: %w", err)
		}
	}
	if err := s.ensureBattleNameColumns(); err != nil {
		return err
	}
	return nil
}

//ensureBattleNameColumns为历史数据库补齐攻守双方显示名列并一次性回填，避免历史列表反序列化完整战报
func (s *Store) ensureBattleNameColumns() error {
	existing := map[string]bool{}
	rows, err := s.db.Query(`PRAGMA table_info(battles)`)
	if err != nil {
		return err
	}
	for rows.Next() {
		var cid int
		var name, colType string
		var notNull, pk int
		var dflt sql.NullString
		if scanErr := rows.Scan(&cid, &name, &colType, &notNull, &dflt, &pk); scanErr == nil {
			existing[name] = true
		}
	}
	_ = rows.Close()

	added := false
	if !existing["attacker_name"] {
		if _, err := s.db.Exec(`ALTER TABLE battles ADD COLUMN attacker_name TEXT NOT NULL DEFAULT ''`); err != nil {
			return err
		}
		added = true
	}
	if !existing["defender_name"] {
		if _, err := s.db.Exec(`ALTER TABLE battles ADD COLUMN defender_name TEXT NOT NULL DEFAULT ''`); err != nil {
			return err
		}
		added = true
	}
	if !added {
		return nil
	}

	type legacyRow struct {
		id         string
		replayJSON string
	}
	legacyRows, err := s.db.Query(`SELECT id, replay_json FROM battles WHERE attacker_name = '' AND defender_name = ''`)
	if err != nil {
		return nil
	}
	pending := make([]legacyRow, 0, 32)
	for legacyRows.Next() {
		var r legacyRow
		if scanErr := legacyRows.Scan(&r.id, &r.replayJSON); scanErr == nil {
			pending = append(pending, r)
		}
	}
	_ = legacyRows.Close()

	for _, r := range pending {
		attName := extractSideDisplayName(r.replayJSON, true)
		defName := extractSideDisplayName(r.replayJSON, false)
		_, _ = s.db.Exec(`UPDATE battles SET attacker_name = ?, defender_name = ? WHERE id = ?`, attName, defName, r.id)
	}
	return nil
}

//FindOrCreateIdentityUser按外部身份查找玩家，不存在时新建用户与身份绑定
func (s *Store) FindOrCreateIdentityUser(provider string, externalID string, newUserID string, defaultDisplayName string) (*UserRecord, error) {
	now := time.Now().UnixMilli()
	tx, err := s.db.Begin()
	if err != nil {
		return nil, err
	}
	defer func() {
		_ = tx.Rollback()
	}()

	var existingUserID string
	err = tx.QueryRow(
		`SELECT user_id FROM user_identities WHERE provider = ? AND external_id = ?`,
		provider, externalID,
	).Scan(&existingUserID)
	if err == nil {
		user := &UserRecord{}
		err = tx.QueryRow(
			`SELECT id, display_name, elo_rating, created_at, updated_at FROM users WHERE id = ?`,
			existingUserID,
		).Scan(&user.ID, &user.DisplayName, &user.EloRating, &user.CreatedAt, &user.UpdatedAt)
		if err != nil {
			return nil, err
		}
		if err := tx.Commit(); err != nil {
			return nil, err
		}
		return user, nil
	}
	if !errors.Is(err, sql.ErrNoRows) {
		return nil, err
	}

	user := &UserRecord{
		ID:          newUserID,
		DisplayName: defaultDisplayName,
		EloRating:   1000,
		CreatedAt:   now,
		UpdatedAt:   now,
	}
	if _, err := tx.Exec(
		`INSERT INTO users (id, display_name, elo_rating, created_at, updated_at) VALUES (?, ?, ?, ?, ?)`,
		user.ID, user.DisplayName, user.EloRating, user.CreatedAt, user.UpdatedAt,
	); err != nil {
		return nil, err
	}
	if _, err := tx.Exec(
		`INSERT INTO user_identities (provider, external_id, user_id, created_at) VALUES (?, ?, ?, ?)`,
		provider, externalID, user.ID, now,
	); err != nil {
		return nil, err
	}

	if err := tx.Commit(); err != nil {
		return nil, err
	}
	return user, nil
}

//GetUser按主键读取玩家主档案
func (s *Store) GetUser(userID string) (*UserRecord, error) {
	user := &UserRecord{}
	err := s.db.QueryRow(
		`SELECT id, display_name, elo_rating, created_at, updated_at FROM users WHERE id = ?`,
		userID,
	).Scan(&user.ID, &user.DisplayName, &user.EloRating, &user.CreatedAt, &user.UpdatedAt)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, ErrNotFound
	}
	if err != nil {
		return nil, err
	}
	return user, nil
}

//UpdateUserDisplayName更新玩家昵称并返回最新档案
func (s *Store) UpdateUserDisplayName(userID string, displayName string) (*UserRecord, error) {
	now := time.Now().UnixMilli()
	result, err := s.db.Exec(
		`UPDATE users SET display_name = ?, updated_at = ? WHERE id = ?`,
		displayName, now, userID,
	)
	if err != nil {
		return nil, err
	}
	affected, _ := result.RowsAffected()
	if affected == 0 {
		return nil, ErrNotFound
	}
	return s.GetUser(userID)
}

//FindActiveMatchID查询玩家当前最近一场未结束的对局编号
func (s *Store) FindActiveMatchID(userID string) (string, error) {
	var matchID string
	err := s.db.QueryRow(
		`SELECT m.id
		 FROM participations p
		 INNER JOIN matches m ON m.id = p.match_id
		 WHERE p.user_id = ? AND m.state NOT IN ('finished', 'abandoned') AND p.state NOT IN ('finished', 'abandoned')
		 ORDER BY p.updated_at DESC
		 LIMIT 1`,
		userID,
	).Scan(&matchID)
	if errors.Is(err, sql.ErrNoRows) {
		return "", nil
	}
	if err != nil {
		return "", err
	}
	return matchID, nil
}

//CreateMatchWithParticipation在单个事务内创建对局与玩家参与记录
func (s *Store) CreateMatchWithParticipation(match *MatchRecord, participation *ParticipationRecord) error {
	tx, err := s.db.Begin()
	if err != nil {
		return err
	}
	defer func() {
		_ = tx.Rollback()
	}()

	if _, err := tx.Exec(
		`INSERT INTO matches (id, mode, state, current_turn, max_lives, target_victories, turn_duration_sec, turn_end_unix_ms, winner_user_id, created_at, updated_at)
		 VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`,
		match.ID, match.Mode, match.State, match.CurrentTurn, match.MaxLives, match.TargetVictories,
		match.TurnDurationSec, match.TurnEndUnixMs, match.WinnerUserID, match.CreatedAt, match.UpdatedAt,
	); err != nil {
		return err
	}
	if _, err := tx.Exec(
		`INSERT INTO participations (id, match_id, user_id, state, lives, victories, losses, build_json, version, last_battle_id, updated_at)
		 VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`,
		participation.ID, participation.MatchID, participation.UserID, participation.State,
		participation.Lives, participation.Victories, participation.Losses,
		participation.BuildJSON, participation.Version, participation.LastBattleID, participation.UpdatedAt,
	); err != nil {
		return err
	}
	return tx.Commit()
}

//GetMatchAndParticipation按对局与玩家编号读取对局及参与记录
func (s *Store) GetMatchAndParticipation(matchID string, userID string) (*MatchRecord, *ParticipationRecord, error) {
	match := &MatchRecord{}
	err := s.db.QueryRow(
		`SELECT id, mode, state, current_turn, max_lives, target_victories, turn_duration_sec, turn_end_unix_ms, winner_user_id, created_at, updated_at
		 FROM matches WHERE id = ?`,
		matchID,
	).Scan(
		&match.ID, &match.Mode, &match.State, &match.CurrentTurn, &match.MaxLives, &match.TargetVictories,
		&match.TurnDurationSec, &match.TurnEndUnixMs, &match.WinnerUserID, &match.CreatedAt, &match.UpdatedAt,
	)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, nil, ErrNotFound
	}
	if err != nil {
		return nil, nil, err
	}

	participation := &ParticipationRecord{}
	err = s.db.QueryRow(
		`SELECT id, match_id, user_id, state, lives, victories, losses, build_json, version, last_battle_id, updated_at
		 FROM participations WHERE match_id = ? AND user_id = ?`,
		matchID, userID,
	).Scan(
		&participation.ID, &participation.MatchID, &participation.UserID, &participation.State,
		&participation.Lives, &participation.Victories, &participation.Losses,
		&participation.BuildJSON, &participation.Version, &participation.LastBattleID, &participation.UpdatedAt,
	)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, nil, ErrNotFound
	}
	if err != nil {
		return nil, nil, err
	}
	return match, participation, nil
}

//SaveMatchAndParticipation在单个事务内更新对局，参与记录以及可选的新战报
func (s *Store) SaveMatchAndParticipation(match *MatchRecord, participation *ParticipationRecord, battle *BattleRecord) error {
	tx, err := s.db.Begin()
	if err != nil {
		return err
	}
	defer func() {
		_ = tx.Rollback()
	}()

	if _, err := tx.Exec(
		`UPDATE matches
		 SET state = ?, current_turn = ?, turn_end_unix_ms = ?, winner_user_id = ?, updated_at = ?
		 WHERE id = ?`,
		match.State, match.CurrentTurn, match.TurnEndUnixMs, match.WinnerUserID, match.UpdatedAt, match.ID,
	); err != nil {
		return err
	}
	if _, err := tx.Exec(
		`UPDATE participations
		 SET state = ?, lives = ?, victories = ?, losses = ?, build_json = ?, version = ?, last_battle_id = ?, updated_at = ?
		 WHERE id = ?`,
		participation.State, participation.Lives, participation.Victories, participation.Losses,
		participation.BuildJSON, participation.Version, participation.LastBattleID, participation.UpdatedAt,
		participation.ID,
	); err != nil {
		return err
	}
	if battle != nil {
		attackerName := extractSideDisplayName(battle.ReplayJSON, true)
		defenderName := extractSideDisplayName(battle.ReplayJSON, false)
		if _, err := tx.Exec(
			`INSERT INTO battles (id, match_id, turn, attacker_user_id, defender_user_id, attacker_name, defender_name, seed, winner_side, replay_json, created_at)
			 VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`,
			battle.ID, battle.MatchID, battle.Turn, battle.AttackerUserID, battle.DefenderUserID,
			attackerName, defenderName, battle.Seed, battle.WinnerSide, battle.ReplayJSON, battle.CreatedAt,
		); err != nil {
			return err
		}
	}
	return tx.Commit()
}

//GetBattle按战报编号读取权威战报归档
func (s *Store) GetBattle(battleID string) (*BattleRecord, error) {
	record := &BattleRecord{}
	err := s.db.QueryRow(
		`SELECT id, match_id, turn, attacker_user_id, defender_user_id, seed, winner_side, replay_json, created_at
		 FROM battles WHERE id = ?`,
		battleID,
	).Scan(
		&record.ID, &record.MatchID, &record.Turn, &record.AttackerUserID, &record.DefenderUserID,
		&record.Seed, &record.WinnerSide, &record.ReplayJSON, &record.CreatedAt,
	)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, ErrNotFound
	}
	if err != nil {
		return nil, err
	}
	return record, nil
}

//ListMatchHistory按时间倒序查询玩家近期对局与战报列表，双人模式按查看者视角矫正胜负与对手名
func (s *Store) ListMatchHistory(userID string, limit int) ([]MatchHistoryItem, error) {
	if limit <= 0 || limit > 50 {
		limit = 20
	}
	rows, err := s.db.Query(
		`SELECT m.id, m.mode, m.state, m.winner_user_id, m.current_turn, p.lives, m.max_lives, p.victories, m.target_victories, p.losses, p.state, p.updated_at
		 FROM participations p
		 INNER JOIN matches m ON m.id = p.match_id
		 WHERE p.user_id = ?
		 ORDER BY p.updated_at DESC
		 LIMIT ?`,
		userID, limit,
	)
	if err != nil {
		return nil, err
	}
	defer func() {
		_ = rows.Close()
	}()

	items := make([]MatchHistoryItem, 0, limit)
	for rows.Next() {
		item := MatchHistoryItem{
			BattleIDs: []string{},
			Battles:   []BattleHistoryEntry{},
		}
		var winnerUserID string
		var partState string
		if err := rows.Scan(
			&item.MatchID, &item.Mode, &item.State, &winnerUserID, &item.CurrentTurn,
			&item.Lives, &item.MaxLives, &item.Victories, &item.TargetVictories,
			&item.Losses, &partState, &item.UpdatedAt,
		); err != nil {
			return nil, err
		}
		effectiveState := item.State
		if item.Mode == "duo" && partState != "" {
			effectiveState = partState
		}
		if effectiveState == "abandoned" {
			item.Outcome = "abandoned"
		} else if effectiveState == "finished" {
			if item.Mode == "duo" {
				if winnerUserID == userID {
					item.Outcome = "victory"
				} else {
					item.Outcome = "defeat"
				}
			} else if item.TargetVictories > 0 && item.Victories >= item.TargetVictories {
				item.Outcome = "victory"
			} else {
				item.Outcome = "defeat"
			}
		} else {
			item.Outcome = "active"
		}
		items = append(items, item)
	}
	if err := rows.Err(); err != nil {
		return nil, err
	}

	for index := range items {
		battleRows, err := s.db.Query(
			`SELECT id, turn, attacker_user_id, defender_user_id, attacker_name, defender_name, winner_side, created_at
			 FROM battles
			 WHERE match_id = ?
			 ORDER BY turn ASC, created_at ASC`,
			items[index].MatchID,
		)
		if err != nil {
			return nil, err
		}
		for battleRows.Next() {
			var entry BattleHistoryEntry
			var attackerUserID string
			var defenderUserID string
			var attackerName string
			var defenderName string
			if err := battleRows.Scan(&entry.BattleID, &entry.Turn, &attackerUserID, &defenderUserID, &attackerName, &defenderName, &entry.WinnerSide, &entry.CreatedAt); err != nil {
				_ = battleRows.Close()
				return nil, err
			}
			viewerIsDefender := (defenderUserID == userID && attackerUserID != userID)
			if viewerIsDefender {
				if entry.WinnerSide == "Myself" {
					entry.WinnerSide = "Enemy"
				} else if entry.WinnerSide == "Enemy" {
					entry.WinnerSide = "Myself"
				}
				entry.OpponentName = attackerName
			} else {
				entry.OpponentName = defenderName
			}
			entry.OpponentIsGhost = strings.HasPrefix(defenderUserID, "ghost:")
			items[index].BattleIDs = append(items[index].BattleIDs, entry.BattleID)
			items[index].Battles = append(items[index].Battles, entry)
		}
		_ = battleRows.Close()
	}
	return items, nil
}

//InsertGhostSnapshot向幽灵池写入一条玩家历史阵容快照
func (s *Store) InsertGhostSnapshot(record *GhostSnapshotRecord) error {
	if record == nil {
		return nil
	}
	_, err := s.db.Exec(
		`INSERT INTO ghost_snapshots (id, user_id, turn, victories, snapshot_json, power_score, created_at)
		 VALUES (?, ?, ?, ?, ?, ?, ?)`,
		record.ID, record.UserID, record.Turn, record.Victories, record.SnapshotJSON, record.PowerScore, record.CreatedAt,
	)
	return err
}

//ListGhostCandidates按回合与接近胜场优先抽取幽灵池候选列表
func (s *Store) ListGhostCandidates(turn int, victories int, excludeUserID string, limit int) ([]GhostSnapshotRecord, error) {
	if limit <= 0 || limit > 64 {
		limit = 24
	}
	var rows *sql.Rows
	var err error
	if excludeUserID != "" {
		rows, err = s.db.Query(
			`SELECT id, user_id, turn, victories, snapshot_json, power_score, created_at
			 FROM ghost_snapshots
			 WHERE turn = ? AND user_id != ?
			 ORDER BY ABS(victories - ?) ASC, created_at DESC
			 LIMIT ?`,
			turn, excludeUserID, victories, limit,
		)
	} else {
		rows, err = s.db.Query(
			`SELECT id, user_id, turn, victories, snapshot_json, power_score, created_at
			 FROM ghost_snapshots
			 WHERE turn = ?
			 ORDER BY ABS(victories - ?) ASC, created_at DESC
			 LIMIT ?`,
			turn, victories, limit,
		)
	}
	if err != nil {
		return nil, err
	}
	defer func() {
		_ = rows.Close()
	}()

	candidates := make([]GhostSnapshotRecord, 0, limit)
	for rows.Next() {
		var rec GhostSnapshotRecord
		if err := rows.Scan(&rec.ID, &rec.UserID, &rec.Turn, &rec.Victories, &rec.SnapshotJSON, &rec.PowerScore, &rec.CreatedAt); err != nil {
			return nil, err
		}
		candidates = append(candidates, rec)
	}
	if err := rows.Err(); err != nil {
		return nil, err
	}
	return candidates, nil
}

//CountGhostSnapshots统计全库或指定回合的幽灵池快照数量
func (s *Store) CountGhostSnapshots(turn int) (int, error) {
	var count int
	var err error
	if turn > 0 {
		err = s.db.QueryRow(`SELECT COUNT(*) FROM ghost_snapshots WHERE turn = ?`, turn).Scan(&count)
	} else {
		err = s.db.QueryRow(`SELECT COUNT(*) FROM ghost_snapshots`).Scan(&count)
	}
	if err != nil {
		return 0, err
	}
	return count, nil
}

//UpdateUserElo更新玩家随机匹配积分
func (s *Store) UpdateUserElo(userID string, newElo int) error {
	if newElo < 100 {
		newElo = 100
	}
	now := time.Now().UnixMilli()
	_, err := s.db.Exec(
		`UPDATE users SET elo_rating = ?, updated_at = ? WHERE id = ?`,
		newElo, now, userID,
	)
	return err
}

//GetUserMatchStats汇总玩家在随机匹配中的积分，胜率，连胜与全池快照规模
func (s *Store) GetUserMatchStats(userID string) (*UserStatsSummary, error) {
	summary := &UserStatsSummary{
		EloRating: 1000,
	}
	if user, err := s.GetUser(userID); err == nil && user != nil {
		summary.EloRating = user.EloRating
	}

	if err := s.db.QueryRow(
		`SELECT COUNT(*),
		        COALESCE(SUM(CASE WHEN m.state = 'finished' AND p.victories >= m.target_victories THEN 1 ELSE 0 END), 0)
		 FROM participations p
		 INNER JOIN matches m ON m.id = p.match_id
		 WHERE p.user_id = ? AND m.mode = 'match'`,
		userID,
	).Scan(&summary.TotalMatches, &summary.TotalTenWins); err != nil {
		return nil, err
	}

	battleRows, err := s.db.Query(
		`SELECT b.winner_side
		 FROM battles b
		 INNER JOIN matches m ON m.id = b.match_id
		 WHERE b.attacker_user_id = ? AND m.mode = 'match'
		 ORDER BY b.created_at ASC, b.turn ASC`,
		userID,
	)
	if err != nil {
		return nil, err
	}
	defer func() {
		_ = battleRows.Close()
	}()

	streak := 0
	for battleRows.Next() {
		var winnerSide string
		if err := battleRows.Scan(&winnerSide); err != nil {
			return nil, err
		}
		if winnerSide == "Myself" {
			summary.BattleWins++
			streak++
			if streak > summary.BestWinStreak {
				summary.BestWinStreak = streak
			}
		} else {
			summary.BattleLosses++
			streak = 0
		}
	}
	if err := battleRows.Err(); err != nil {
		return nil, err
	}
	summary.CurrentWinStreak = streak

	totalBattles := summary.BattleWins + summary.BattleLosses
	if totalBattles > 0 {
		summary.WinRatePct = math.Round(float64(summary.BattleWins)*1000.0/float64(totalBattles)) / 10.0
	}

	if poolCount, err := s.CountGhostSnapshots(0); err == nil {
		summary.GhostPoolCount = poolCount
	}
	return summary, nil
}

//extractSideDisplayName从战报JSON中轻量提取指定阵营主角显示名称
func extractSideDisplayName(replayJSON string, readMyself bool) string {
	var header struct {
		InitialSides struct {
			Myself struct {
				DisplayName string `json:"display_name"`
			} `json:"myself"`
			Enemy struct {
				DisplayName string `json:"display_name"`
			} `json:"enemy"`
		} `json:"initial_sides"`
	}
	if err := json.Unmarshal([]byte(replayJSON), &header); err == nil {
		if readMyself && header.InitialSides.Myself.DisplayName != "" {
			return header.InitialSides.Myself.DisplayName
		}
		if !readMyself && header.InitialSides.Enemy.DisplayName != "" {
			return header.InitialSides.Enemy.DisplayName
		}
	}
	return "未知对手"
}

//PruneStaleData定期清理过期幂等记录，僵尸等待房与超量幽灵快照，防止单文件库无限膨胀
func (s *Store) PruneStaleData() {
	now := time.Now().UnixMilli()
	idempCutoff := now - 24*int64(time.Hour/time.Millisecond)
	roomCutoff := now - 2*int64(time.Hour/time.Millisecond)
	_, _ = s.db.Exec(`DELETE FROM idempotency_keys WHERE created_at < ?`, idempCutoff)
	_, _ = s.db.Exec(`UPDATE rooms SET status = 'closed', updated_at = ? WHERE status = 'waiting' AND updated_at < ?`, now, roomCutoff)
	//单回合幽灵池保留最近2000条
	_, _ = s.db.Exec(`DELETE FROM ghost_snapshots WHERE id IN (
		SELECT id FROM (
			SELECT id, ROW_NUMBER() OVER (PARTITION BY turn ORDER BY created_at DESC) AS rn
			FROM ghost_snapshots
		) WHERE rn > 2000
	)`)
}

//GetIdempotency查询指定幂等键对应的历史响应
func (s *Store) GetIdempotency(userID string, requestID string, endpoint string) (*IdempotencyRecord, bool, error) {
	if requestID == "" {
		return nil, false, nil
	}
	record := &IdempotencyRecord{}
	err := s.db.QueryRow(
		`SELECT status_code, response_json FROM idempotency_keys WHERE user_id = ? AND request_id = ? AND endpoint = ?`,
		userID, requestID, endpoint,
	).Scan(&record.StatusCode, &record.ResponseJSON)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, false, nil
	}
	if err != nil {
		return nil, false, err
	}
	return record, true, nil
}

//SaveIdempotency持久化幂等键对应的响应快照
func (s *Store) SaveIdempotency(userID string, requestID string, endpoint string, statusCode int, responseJSON string) error {
	if requestID == "" {
		return nil
	}
	now := time.Now().UnixMilli()
	_, err := s.db.Exec(
		`INSERT OR REPLACE INTO idempotency_keys (user_id, request_id, endpoint, status_code, response_json, created_at)
		 VALUES (?, ?, ?, ?, ?, ?)`,
		userID, requestID, endpoint, statusCode, responseJSON, now,
	)
	return err
}

//CreateRoom创建新的双人等待房间
func (s *Store) CreateRoom(room *RoomRecord) error {
	_, err := s.db.Exec(
		`INSERT INTO rooms (room_code, host_user_id, guest_user_id, match_id, settings_json, status, created_at, updated_at)
		 VALUES (?, ?, ?, ?, ?, ?, ?, ?)`,
		room.RoomCode, room.HostUserID, room.GuestUserID, room.MatchID, room.SettingsJSON, room.Status, room.CreatedAt, room.UpdatedAt,
	)
	return err
}

//GetRoom按房间码读取双人房记录
func (s *Store) GetRoom(roomCode string) (*RoomRecord, error) {
	room := &RoomRecord{}
	err := s.db.QueryRow(
		`SELECT room_code, host_user_id, guest_user_id, match_id, settings_json, status, created_at, updated_at
		 FROM rooms WHERE room_code = ?`,
		roomCode,
	).Scan(&room.RoomCode, &room.HostUserID, &room.GuestUserID, &room.MatchID, &room.SettingsJSON, &room.Status, &room.CreatedAt, &room.UpdatedAt)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, ErrNotFound
	}
	if err != nil {
		return nil, err
	}
	return room, nil
}

//FindWaitingRoomForUser查询玩家当前所在的未开局双人房间
func (s *Store) FindWaitingRoomForUser(userID string) (*RoomRecord, error) {
	room := &RoomRecord{}
	err := s.db.QueryRow(
		`SELECT room_code, host_user_id, guest_user_id, match_id, settings_json, status, created_at, updated_at
		 FROM rooms
		 WHERE status = 'waiting' AND (host_user_id = ? OR guest_user_id = ?)
		 ORDER BY updated_at DESC
		 LIMIT 1`,
		userID, userID,
	).Scan(&room.RoomCode, &room.HostUserID, &room.GuestUserID, &room.MatchID, &room.SettingsJSON, &room.Status, &room.CreatedAt, &room.UpdatedAt)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	return room, nil
}

//FindRoomByMatchID按对局编号反查关联的双人房间码
func (s *Store) FindRoomByMatchID(matchID string) (*RoomRecord, error) {
	room := &RoomRecord{}
	err := s.db.QueryRow(
		`SELECT room_code, host_user_id, guest_user_id, match_id, settings_json, status, created_at, updated_at
		 FROM rooms WHERE match_id = ? LIMIT 1`,
		matchID,
	).Scan(&room.RoomCode, &room.HostUserID, &room.GuestUserID, &room.MatchID, &room.SettingsJSON, &room.Status, &room.CreatedAt, &room.UpdatedAt)
	if errors.Is(err, sql.ErrNoRows) {
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	return room, nil
}

//UpdateRoom更新双人房间的成员，对局编号与状态
func (s *Store) UpdateRoom(room *RoomRecord) error {
	_, err := s.db.Exec(
		`UPDATE rooms
		 SET guest_user_id = ?, match_id = ?, settings_json = ?, status = ?, updated_at = ?
		 WHERE room_code = ?`,
		room.GuestUserID, room.MatchID, room.SettingsJSON, room.Status, room.UpdatedAt, room.RoomCode,
	)
	return err
}

//CreateDuoMatchWithParticipations在单个事务内创建双人对局，双方参与记录并更新房间状态
func (s *Store) CreateDuoMatchWithParticipations(match *MatchRecord, hostPart *ParticipationRecord, guestPart *ParticipationRecord, room *RoomRecord) error {
	tx, err := s.db.Begin()
	if err != nil {
		return err
	}
	defer func() {
		_ = tx.Rollback()
	}()

	if _, err := tx.Exec(
		`INSERT INTO matches (id, mode, state, current_turn, max_lives, target_victories, turn_duration_sec, turn_end_unix_ms, winner_user_id, created_at, updated_at)
		 VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`,
		match.ID, match.Mode, match.State, match.CurrentTurn, match.MaxLives, match.TargetVictories,
		match.TurnDurationSec, match.TurnEndUnixMs, match.WinnerUserID, match.CreatedAt, match.UpdatedAt,
	); err != nil {
		return err
	}
	for _, part := range []*ParticipationRecord{hostPart, guestPart} {
		if _, err := tx.Exec(
			`INSERT INTO participations (id, match_id, user_id, state, lives, victories, losses, build_json, version, last_battle_id, updated_at)
			 VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`,
			part.ID, part.MatchID, part.UserID, part.State,
			part.Lives, part.Victories, part.Losses,
			part.BuildJSON, part.Version, part.LastBattleID, part.UpdatedAt,
		); err != nil {
			return err
		}
	}
	if room != nil {
		if _, err := tx.Exec(
			`UPDATE rooms SET match_id = ?, status = ?, updated_at = ? WHERE room_code = ?`,
			room.MatchID, room.Status, room.UpdatedAt, room.RoomCode,
		); err != nil {
			return err
		}
	}
	return tx.Commit()
}

//GetMatchParticipations读取指定对局的全部参与记录
func (s *Store) GetMatchParticipations(matchID string) ([]*ParticipationRecord, error) {
	rows, err := s.db.Query(
		`SELECT id, match_id, user_id, state, lives, victories, losses, build_json, version, last_battle_id, updated_at
		 FROM participations WHERE match_id = ? ORDER BY id ASC`,
		matchID,
	)
	if err != nil {
		return nil, err
	}
	defer func() {
		_ = rows.Close()
	}()

	result := make([]*ParticipationRecord, 0, 2)
	for rows.Next() {
		part := &ParticipationRecord{}
		if err := rows.Scan(
			&part.ID, &part.MatchID, &part.UserID, &part.State,
			&part.Lives, &part.Victories, &part.Losses,
			&part.BuildJSON, &part.Version, &part.LastBattleID, &part.UpdatedAt,
		); err != nil {
			return nil, err
		}
		result = append(result, part)
	}
	if err := rows.Err(); err != nil {
		return nil, err
	}
	return result, nil
}

//SaveDuoMatchState在单个事务内同时更新双人对局，双方参与记录与可选新战报
func (s *Store) SaveDuoMatchState(match *MatchRecord, parts []*ParticipationRecord, battle *BattleRecord) error {
	tx, err := s.db.Begin()
	if err != nil {
		return err
	}
	defer func() {
		_ = tx.Rollback()
	}()

	if _, err := tx.Exec(
		`UPDATE matches
		 SET state = ?, current_turn = ?, turn_end_unix_ms = ?, winner_user_id = ?, updated_at = ?
		 WHERE id = ?`,
		match.State, match.CurrentTurn, match.TurnEndUnixMs, match.WinnerUserID, match.UpdatedAt, match.ID,
	); err != nil {
		return err
	}
	for _, part := range parts {
		if _, err := tx.Exec(
			`UPDATE participations
			 SET state = ?, lives = ?, victories = ?, losses = ?, build_json = ?, version = ?, last_battle_id = ?, updated_at = ?
			 WHERE id = ?`,
			part.State, part.Lives, part.Victories, part.Losses,
			part.BuildJSON, part.Version, part.LastBattleID, part.UpdatedAt,
			part.ID,
		); err != nil {
			return err
		}
	}
	if battle != nil {
		attackerName := extractSideDisplayName(battle.ReplayJSON, true)
		defenderName := extractSideDisplayName(battle.ReplayJSON, false)
		if _, err := tx.Exec(
			`INSERT INTO battles (id, match_id, turn, attacker_user_id, defender_user_id, attacker_name, defender_name, seed, winner_side, replay_json, created_at)
			 VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)`,
			battle.ID, battle.MatchID, battle.Turn, battle.AttackerUserID, battle.DefenderUserID,
			attackerName, defenderName, battle.Seed, battle.WinnerSide, battle.ReplayJSON, battle.CreatedAt,
		); err != nil {
			return err
		}
	}
	return tx.Commit()
}

//ListExpiredDuoMatches查询已超过倒计时+宽限期且尚未结算的双人对局编号
func (s *Store) ListExpiredDuoMatches(deadlineCutoffMs int64) ([]*MatchRecord, error) {
	rows, err := s.db.Query(
		`SELECT id, mode, state, current_turn, max_lives, target_victories, turn_duration_sec, turn_end_unix_ms, winner_user_id, created_at, updated_at
		 FROM matches
		 WHERE mode = 'duo' AND state IN ('build', 'watch') AND turn_end_unix_ms > 0 AND turn_end_unix_ms <= ?`,
		deadlineCutoffMs,
	)
	if err != nil {
		return nil, err
	}
	defer func() {
		_ = rows.Close()
	}()

	list := make([]*MatchRecord, 0, 8)
	for rows.Next() {
		m := &MatchRecord{}
		if err := rows.Scan(
			&m.ID, &m.Mode, &m.State, &m.CurrentTurn, &m.MaxLives, &m.TargetVictories,
			&m.TurnDurationSec, &m.TurnEndUnixMs, &m.WinnerUserID, &m.CreatedAt, &m.UpdatedAt,
		); err != nil {
			return nil, err
		}
		list = append(list, m)
	}
	if err := rows.Err(); err != nil {
		return nil, err
	}
	return list, nil
}
