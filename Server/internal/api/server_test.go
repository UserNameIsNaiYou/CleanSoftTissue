package api

import (
	"bytes"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"runtime"
	"testing"

	"cleansofttissue/server/internal/auth"
	"cleansofttissue/server/internal/config"
	"cleansofttissue/server/internal/match"
	"cleansofttissue/server/internal/shop"
	"cleansofttissue/server/internal/store"
	"cleansofttissue/server/internal/ws"
)

// newTestAPIServer装配完整HTTP服务、临时SQLite与游客Token。
func newTestAPIServer(t *testing.T) (*Server, string) {
	t.Helper()
	_, file, _, ok := runtime.Caller(0)
	if !ok {
		t.Fatalf("resolve test file location failed")
	}
	csvDir := filepath.Clean(filepath.Join(filepath.Dir(file), "..", "..", "..", "Game", "Config", "Csv"))
	cfg, err := config.Load(csvDir)
	if err != nil {
		t.Fatalf("load config failed: %v", err)
	}
	dataStore, err := store.Open(filepath.Join(t.TempDir(), "api_test.db"))
	if err != nil {
		t.Fatalf("open sqlite failed: %v", err)
	}
	t.Cleanup(func() {
		_ = dataStore.Close()
	})
	authService, err := auth.NewService(dataStore, "0123456789abcdef0123456789abcdef_test_secret")
	if err != nil {
		t.Fatalf("new auth service failed: %v", err)
	}
	shopEngine := shop.NewEngine(cfg)
	wsHub := ws.NewHub()
	matchService := match.NewService(cfg, dataStore, shopEngine, wsHub)
	server := NewServer(cfg, dataStore, authService, matchService, wsHub, true)

	login, err := authService.GuestLogin("device_api_choose_1", "接口剑修")
	if err != nil {
		t.Fatalf("guest login failed: %v", err)
	}
	return server, login.Token
}

// doJSONRequest向测试API发送带鉴权的JSON请求。
func doJSONRequest(t *testing.T, handler http.Handler, method string, path string, token string, body interface{}) *httptest.ResponseRecorder {
	t.Helper()
	var buf bytes.Buffer
	if body != nil {
		if err := json.NewEncoder(&buf).Encode(body); err != nil {
			t.Fatalf("encode request body failed: %v", err)
		}
	}
	req := httptest.NewRequest(method, path, &buf)
	req.Header.Set("Content-Type", "application/json")
	if token != "" {
		req.Header.Set("Authorization", "Bearer "+token)
	}
	rec := httptest.NewRecorder()
	handler.ServeHTTP(rec, req)
	return rec
}

// TestBuildChooseEndpointIdempotencyAndConflict验证POST /api/build/choose契约、幂等、版本冲突与重连恢复。
func TestBuildChooseEndpointIdempotencyAndConflict(t *testing.T) {
	server, token := newTestAPIServer(t)

	//健康检查包含daoBodies计数。
	healthRec := doJSONRequest(t, server, http.MethodGet, "/health", "", nil)
	if healthRec.Code != http.StatusOK {
		t.Fatalf("/health status: got %d, want 200", healthRec.Code)
	}
	var healthResp struct {
		Tables map[string]int `json:"tables"`
	}
	if err := json.Unmarshal(healthRec.Body.Bytes(), &healthResp); err != nil {
		t.Fatalf("decode /health failed: %v", err)
	}
	if healthResp.Tables["daoBodies"] != 4 {
		t.Fatalf("/health daoBodies: got %d, want 4", healthResp.Tables["daoBodies"])
	}

	//开启单机对局，拿取PendingChoice。
	startRec := doJSONRequest(t, server, http.MethodPost, "/api/match/start", token, map[string]interface{}{
		"mode": "solo",
	})
	if startRec.Code != http.StatusOK {
		t.Fatalf("/api/match/start status=%d body=%s", startRec.Code, startRec.Body.String())
	}
	var started match.MatchPayload
	if err := json.Unmarshal(startRec.Body.Bytes(), &started); err != nil {
		t.Fatalf("decode start payload failed: %v", err)
	}
	if started.Build.PendingChoice == nil || len(started.Build.PendingChoice.Options) != 3 {
		t.Fatalf("expected 3 pending options, got %+v", started.Build.PendingChoice)
	}

	matchID := started.Match.MatchID
	choiceID := started.Build.PendingChoice.ChoiceID
	chosenTag := started.Build.PendingChoice.Options[0].Tag

	//1. 非法选项返回400。
	badRec := doJSONRequest(t, server, http.MethodPost, "/api/build/choose", token, map[string]interface{}{
		"match_id":   matchID,
		"version":    started.Version,
		"choice_id":  choiceID,
		"option_tag": "DaoBody.Invalid",
		"request_id": "req_choose_bad",
	})
	if badRec.Code != http.StatusBadRequest {
		t.Fatalf("invalid option status: got %d, want 400", badRec.Code)
	}

	//2. 正常选择返回200，附带DaoBodyTag与DerivedPreview。
	okRec := doJSONRequest(t, server, http.MethodPost, "/api/build/choose", token, map[string]interface{}{
		"match_id":   matchID,
		"version":    started.Version,
		"choice_id":  choiceID,
		"option_tag": chosenTag,
		"request_id": "req_choose_ok_1",
	})
	if okRec.Code != http.StatusOK {
		t.Fatalf("choose status=%d body=%s", okRec.Code, okRec.Body.String())
	}
	var chosen match.MatchPayload
	if err := json.Unmarshal(okRec.Body.Bytes(), &chosen); err != nil {
		t.Fatalf("decode choose payload failed: %v", err)
	}
	if chosen.Build.DaoBodyTag != chosenTag || chosen.Build.PendingChoice != nil || chosen.Build.DerivedPreview == nil {
		t.Fatalf("choose response missing dao body or derived preview: %+v", chosen.Build)
	}

	//3. 相同request_id重放返回200幂等快照，不重复变更版本。
	replayRec := doJSONRequest(t, server, http.MethodPost, "/api/build/choose", token, map[string]interface{}{
		"match_id":   matchID,
		"version":    started.Version,
		"choice_id":  choiceID,
		"option_tag": chosenTag,
		"request_id": "req_choose_ok_1",
	})
	if replayRec.Code != http.StatusOK {
		t.Fatalf("idempotent replay status: got %d, want 200", replayRec.Code)
	}
	if replayRec.Body.String() != okRec.Body.String() {
		t.Fatalf("idempotent replay body mismatch")
	}

	//4. 新request_id + 旧version返回409冲突并携带最新match/build。
	staleRec := doJSONRequest(t, server, http.MethodPost, "/api/build/choose", token, map[string]interface{}{
		"match_id":   matchID,
		"version":    started.Version,
		"choice_id":  choiceID,
		"option_tag": chosenTag,
		"request_id": "req_choose_stale",
	})
	if staleRec.Code != http.StatusConflict {
		t.Fatalf("stale version status: got %d, want 409", staleRec.Code)
	}

	//5. 新request_id + 新version重复提交已解决的选择返回409冲突并携带最新状态。
	dupRec := doJSONRequest(t, server, http.MethodPost, "/api/build/choose", token, map[string]interface{}{
		"match_id":   matchID,
		"version":    chosen.Version,
		"choice_id":  choiceID,
		"option_tag": chosenTag,
		"request_id": "req_choose_dup",
	})
	if dupRec.Code != http.StatusConflict {
		t.Fatalf("duplicate choose status: got %d, want 409", dupRec.Code)
	}

	//6. GET /api/match/{id}断线重连恢复已选道体与派生面板。
	getRec := doJSONRequest(t, server, http.MethodGet, "/api/match/"+matchID, token, nil)
	if getRec.Code != http.StatusOK {
		t.Fatalf("GET /api/match status=%d body=%s", getRec.Code, getRec.Body.String())
	}
	var recovered match.MatchPayload
	if err := json.Unmarshal(getRec.Body.Bytes(), &recovered); err != nil {
		t.Fatalf("decode recovered match failed: %v", err)
	}
	if recovered.Build.DaoBodyTag != chosenTag || recovered.Build.PendingChoice != nil {
		t.Fatalf("recovered match mismatch: dao=%q pending=%+v", recovered.Build.DaoBodyTag, recovered.Build.PendingChoice)
	}
}
