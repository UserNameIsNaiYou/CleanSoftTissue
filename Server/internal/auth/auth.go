package auth

import (
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"strings"
	"time"
	"unicode/utf8"

	"cleansofttissue/server/internal/store"
)

const (
	tokenTTL         = 30 * 24 * time.Hour
	maxDisplayName   = 24
	MinSecretBytes   = 32
)

//ErrUnauthorized表示鉴权令牌缺失或无效
var ErrUnauthorized = errors.New("invalid or expired token")

//Claims表示HS256 JWT载荷
type Claims struct {
	UserID      string `json:"sub"`
	DisplayName string `json:"name"`
	IssuedAt    int64  `json:"iat"`
	ExpiresAt   int64  `json:"exp"`
}

//GuestLoginResult表示游客登录后的完整返回
type GuestLoginResult struct {
	UserID        string `json:"user_id"`
	DisplayName   string `json:"display_name"`
	Token         string `json:"token"`
	ActiveMatchID string `json:"active_match_id"`
	EloRating     int    `json:"elo_rating"`
}

//Service负责游客账号签发，昵称修改与JWT签名校验
type Service struct {
	store  *store.Store
	secret []byte
}

//NewService构造鉴权服务，要求密钥非空且至少32字节，严禁回退仓库内硬编码密钥
func NewService(dataStore *store.Store, secret string) (*Service, error) {
	trimmed := strings.TrimSpace(secret)
	if len(trimmed) < MinSecretBytes {
		return nil, fmt.Errorf("jwt secret must be at least %d bytes", MinSecretBytes)
	}
	return &Service{
		store:  dataStore,
		secret: []byte(trimmed),
	}, nil
}

//GuestLogin按设备编号查找或注册游客账号并签发JWT
func (s *Service) GuestLogin(deviceID string, optionalDisplayName string) (*GuestLoginResult, error) {
	cleanedDeviceID := strings.TrimSpace(deviceID)
	if cleanedDeviceID == "" {
		return nil, fmt.Errorf("device_id is required")
	}
	if len(cleanedDeviceID) > 128 {
		return nil, fmt.Errorf("device_id is too long")
	}

	defaultName := sanitizeDisplayName(optionalDisplayName)
	if defaultName == "" {
		suffix := cleanedDeviceID
		if len(suffix) > 4 {
			suffix = suffix[len(suffix)-4:]
		}
		defaultName = "剑修" + suffix
	}

	user, err := s.store.FindOrCreateIdentityUser("guest", cleanedDeviceID, generateID("usr"), defaultName)
	if err != nil {
		return nil, fmt.Errorf("guest login store failed: %w", err)
	}

	token, err := s.SignToken(user)
	if err != nil {
		return nil, err
	}
	activeMatchID, err := s.store.FindActiveMatchID(user.ID)
	if err != nil {
		return nil, err
	}

	return &GuestLoginResult{
		UserID:        user.ID,
		DisplayName:   user.DisplayName,
		Token:         token,
		ActiveMatchID: activeMatchID,
		EloRating:     user.EloRating,
	}, nil
}

//UpdateDisplayName修改玩家昵称并返回最新登录凭据
func (s *Service) UpdateDisplayName(userID string, rawDisplayName string) (*GuestLoginResult, error) {
	cleaned := sanitizeDisplayName(rawDisplayName)
	if cleaned == "" {
		return nil, fmt.Errorf("display_name is required")
	}
	user, err := s.store.UpdateUserDisplayName(userID, cleaned)
	if err != nil {
		return nil, err
	}
	token, err := s.SignToken(user)
	if err != nil {
		return nil, err
	}
	activeMatchID, err := s.store.FindActiveMatchID(user.ID)
	if err != nil {
		return nil, err
	}
	return &GuestLoginResult{
		UserID:        user.ID,
		DisplayName:   user.DisplayName,
		Token:         token,
		ActiveMatchID: activeMatchID,
		EloRating:     user.EloRating,
	}, nil
}

//SignToken为指定玩家签发HS256 JWT
func (s *Service) SignToken(user *store.UserRecord) (string, error) {
	now := time.Now()
	headerJSON := `{"alg":"HS256","typ":"JWT"}`
	claims := Claims{
		UserID:      user.ID,
		DisplayName: user.DisplayName,
		IssuedAt:    now.Unix(),
		ExpiresAt:   now.Add(tokenTTL).Unix(),
	}
	payloadBytes, err := json.Marshal(claims)
	if err != nil {
		return "", err
	}

	encodedHeader := base64.RawURLEncoding.EncodeToString([]byte(headerJSON))
	encodedPayload := base64.RawURLEncoding.EncodeToString(payloadBytes)
	signingInput := encodedHeader + "." + encodedPayload
	signature := s.signHS256(signingInput)
	return signingInput + "." + base64.RawURLEncoding.EncodeToString(signature), nil
}

//VerifyToken校验HS256 JWT并返回载荷
func (s *Service) VerifyToken(token string) (*Claims, error) {
	parts := strings.Split(strings.TrimSpace(token), ".")
	if len(parts) != 3 {
		return nil, ErrUnauthorized
	}

	signingInput := parts[0] + "." + parts[1]
	expectedSig := s.signHS256(signingInput)
	providedSig, err := base64.RawURLEncoding.DecodeString(parts[2])
	if err != nil || !hmac.Equal(providedSig, expectedSig) {
		return nil, ErrUnauthorized
	}

	payloadBytes, err := base64.RawURLEncoding.DecodeString(parts[1])
	if err != nil {
		return nil, ErrUnauthorized
	}
	claims := &Claims{}
	if err := json.Unmarshal(payloadBytes, claims); err != nil {
		return nil, ErrUnauthorized
	}
	if claims.UserID == "" || time.Now().Unix() > claims.ExpiresAt {
		return nil, ErrUnauthorized
	}
	return claims, nil
}

//signHS256对JWT头部与载荷拼接串做HMAC-SHA256签名
func (s *Service) signHS256(signingInput string) []byte {
	mac := hmac.New(sha256.New, s.secret)
	_, _ = mac.Write([]byte(signingInput))
	return mac.Sum(nil)
}

//sanitizeDisplayName清理昵称首尾空白并截断到允许长度
func sanitizeDisplayName(raw string) string {
	trimmed := strings.TrimSpace(raw)
	if trimmed == "" {
		return ""
	}
	if utf8.RuneCountInString(trimmed) <= maxDisplayName {
		return trimmed
	}
	runes := []rune(trimmed)
	return string(runes[:maxDisplayName])
}

//generateID生成带前缀的随机唯一标识
func generateID(prefix string) string {
	randomBytes := make([]byte, 8)
	_, _ = rand.Read(randomBytes)
	return fmt.Sprintf("%s_%d_%s", prefix, time.Now().UnixMilli(), hex.EncodeToString(randomBytes))
}
