package main

import (
	"crypto/rand"
	"encoding/hex"
	"flag"
	"fmt"
	"log"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"time"

	"cleansofttissue/server/internal/api"
	"cleansofttissue/server/internal/auth"
	"cleansofttissue/server/internal/config"
	"cleansofttissue/server/internal/match"
	"cleansofttissue/server/internal/shop"
	"cleansofttissue/server/internal/store"
	"cleansofttissue/server/internal/ws"
)

func main() {
	addr := flag.String("addr", "127.0.0.1:18080", "http listen address")
	csvDir := flag.String("csv", "../Game/Config/Csv", "shared csv directory")
	dbPath := flag.String("db", "./data/cleansofttissue.db", "sqlite database file path")
	jwtSecret := flag.String("jwt-secret", "", "jwt signing secret (required >=32 bytes for non-loopback)")
	enableDebugSim := flag.Bool("enable-debug-simulate", false, "force-enable /api/debug/simulate on non-loopback")
	flag.Parse()

	loopback := isLoopbackAddr(*addr)
	secret := strings.TrimSpace(*jwtSecret)
	if secret == "" {
		secret = strings.TrimSpace(os.Getenv("CST_JWT_SECRET"))
	}
	if secret == "" {
		if !loopback {
			log.Fatalf("refusing to start on non-loopback addr=%s without -jwt-secret or CST_JWT_SECRET (>=32 bytes)", *addr)
		}
		var err error
		secret, err = loadOrCreateLocalDevSecret(*dbPath)
		if err != nil {
			log.Fatalf("initialize local dev jwt secret failed: %v", err)
		}
		log.Printf("using locally generated dev jwt secret stored alongside db")
	}

	cfg, err := config.Load(*csvDir)
	if err != nil {
		log.Fatalf("config load failed: %v", err)
	}
	log.Printf("config loaded dir=%s %s", *csvDir, cfg.Summary())

	dataStore, err := store.Open(*dbPath)
	if err != nil {
		log.Fatalf("sqlite open failed: %v", err)
	}
	defer func() {
		_ = dataStore.Close()
	}()
	dataStore.PruneStaleData()
	log.Printf("sqlite opened path=%s", *dbPath)

	authService, err := auth.NewService(dataStore, secret)
	if err != nil {
		log.Fatalf("auth service init failed: %v", err)
	}
	shopEngine := shop.NewEngine(cfg)
	wsHub := ws.NewHub()
	matchService := match.NewService(cfg, dataStore, shopEngine, wsHub)
	stopCh := make(chan struct{})
	defer close(stopCh)
	go matchService.RunDuoTimeoutLoop(stopCh)

	allowDebugSimulate := loopback || *enableDebugSim
	apiServer := api.NewServer(cfg, dataStore, authService, matchService, wsHub, allowDebugSimulate)

	httpServer := &http.Server{
		Addr:              *addr,
		Handler:           apiServer,
		ReadHeaderTimeout: 10 * time.Second,
		ReadTimeout:       15 * time.Second,
		WriteTimeout:      30 * time.Second,
		IdleTimeout:       60 * time.Second,
	}
	log.Printf("cleansofttissue server listening addr=%s loopback=%v debug_simulate=%v", *addr, loopback, allowDebugSimulate)
	if err := httpServer.ListenAndServe(); err != nil {
		log.Fatalf("server stopped: %v", err)
	}
}

//isLoopbackAddr判断监听地址是否仅绑定本机回环接口
func isLoopbackAddr(addr string) bool {
	host, _, err := net.SplitHostPort(strings.TrimSpace(addr))
	if err != nil {
		host = strings.TrimSpace(addr)
	}
	if strings.EqualFold(host, "localhost") {
		return true
	}
	ip := net.ParseIP(host)
	return ip != nil && ip.IsLoopback()
}

//loadOrCreateLocalDevSecret在被忽略的本地数据目录持久化32字节随机开发密钥，杜绝仓库内置默认密钥
func loadOrCreateLocalDevSecret(dbPath string) (string, error) {
	secretDir := filepath.Dir(dbPath)
	if secretDir == "" || secretDir == "." {
		secretDir = "./data"
	}
	if err := os.MkdirAll(secretDir, 0o755); err != nil {
		return "", err
	}
	secretPath := filepath.Join(secretDir, "jwt_secret.key")
	if existing, err := os.ReadFile(secretPath); err == nil {
		trimmed := strings.TrimSpace(string(existing))
		if len(trimmed) >= auth.MinSecretBytes {
			return trimmed, nil
		}
	}
	raw := make([]byte, 32)
	if _, err := rand.Read(raw); err != nil {
		return "", fmt.Errorf("generate random secret failed: %w", err)
	}
	encoded := hex.EncodeToString(raw)
	if err := os.WriteFile(secretPath, []byte(encoded), 0o600); err != nil {
		return "", err
	}
	return encoded, nil
}
