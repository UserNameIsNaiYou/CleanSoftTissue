package main

import (
	"flag"
	"log"
	"net/http"
	"os"
	"time"

	"cleansofttissue/server/internal/api"
	"cleansofttissue/server/internal/auth"
	"cleansofttissue/server/internal/config"
	"cleansofttissue/server/internal/match"
	"cleansofttissue/server/internal/shop"
	"cleansofttissue/server/internal/store"
)

func main() {
	addr := flag.String("addr", "127.0.0.1:18080", "http listen address")
	csvDir := flag.String("csv", "../Game/Config/Csv", "shared csv directory")
	dbPath := flag.String("db", "./data/cleansofttissue.db", "sqlite database file path")
	jwtSecret := flag.String("jwt-secret", "", "optional jwt signing secret")
	flag.Parse()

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
	log.Printf("sqlite opened path=%s", *dbPath)

	secret := *jwtSecret
	if secret == "" {
		secret = os.Getenv("CST_JWT_SECRET")
	}
	authService := auth.NewService(dataStore, secret)
	shopEngine := shop.NewEngine(cfg)
	matchService := match.NewService(cfg, dataStore, shopEngine)
	apiServer := api.NewServer(cfg, dataStore, authService, matchService)

	httpServer := &http.Server{
		Addr:              *addr,
		Handler:           apiServer,
		ReadHeaderTimeout: 10 * time.Second,
	}
	log.Printf("cleansofttissue server listening addr=%s", *addr)
	if err := httpServer.ListenAndServe(); err != nil {
		log.Fatalf("server stopped: %v", err)
	}
}
