package store

import (
	"database/sql"
	"errors"
	"fmt"
	"os"
	"path/filepath"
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
		 WHERE p.user_id = ? AND m.state NOT IN ('finished', 'abandoned')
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
		if _, err := tx.Exec(
			`INSERT INTO battles (id, match_id, turn, attacker_user_id, defender_user_id, seed, winner_side, replay_json, created_at)
			 VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)`,
			battle.ID, battle.MatchID, battle.Turn, battle.AttackerUserID, battle.DefenderUserID,
			battle.Seed, battle.WinnerSide, battle.ReplayJSON, battle.CreatedAt,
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

//ListMatchHistory按时间倒序查询玩家近期对局与战报列表
func (s *Store) ListMatchHistory(userID string, limit int) ([]MatchHistoryItem, error) {
	if limit <= 0 || limit > 50 {
		limit = 20
	}
	rows, err := s.db.Query(
		`SELECT m.id, m.mode, m.state, m.current_turn, p.lives, m.max_lives, p.victories, m.target_victories, p.losses, p.updated_at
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
		item := MatchHistoryItem{BattleIDs: []string{}}
		if err := rows.Scan(
			&item.MatchID, &item.Mode, &item.State, &item.CurrentTurn,
			&item.Lives, &item.MaxLives, &item.Victories, &item.TargetVictories,
			&item.Losses, &item.UpdatedAt,
		); err != nil {
			return nil, err
		}
		items = append(items, item)
	}
	if err := rows.Err(); err != nil {
		return nil, err
	}

	for index := range items {
		battleRows, err := s.db.Query(
			`SELECT id FROM battles WHERE match_id = ? ORDER BY turn ASC, created_at ASC`,
			items[index].MatchID,
		)
		if err != nil {
			return nil, err
		}
		for battleRows.Next() {
			var battleID string
			if err := battleRows.Scan(&battleID); err != nil {
				_ = battleRows.Close()
				return nil, err
			}
			items[index].BattleIDs = append(items[index].BattleIDs, battleID)
		}
		_ = battleRows.Close()
	}
	return items, nil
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
