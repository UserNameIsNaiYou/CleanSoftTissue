package ws

import (
	"bufio"
	"crypto/sha1"
	"encoding/base64"
	"encoding/binary"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log"
	"net"
	"net/http"
	"strings"
	"sync"
	"time"
)

const (
	wsMagicGUID     = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"
	opContinuation  = 0x0
	opText          = 0x1
	opBinary        = 0x2
	opClose         = 0x8
	opPing          = 0x9
	opPong          = 0xA
	maxInboundBytes = 64 * 1024
	writeTimeout    = 5 * time.Second
)

//EventMessage表示服务端通过WebSocket推送给客户端的标准事件包
type EventMessage struct {
	Type         string      `json:"type"`
	ServerUnixMs int64       `json:"server_unix_ms"`
	Payload      interface{} `json:"payload,omitempty"`
}

//clientConn表示单个已升级的RFC 6455客户端连接，带异步发送缓冲避免阻塞业务锁
type clientConn struct {
	userID  string
	conn    net.Conn
	reader  *bufio.Reader
	sendCh  chan []byte
	writeMu sync.Mutex
	closed  bool
}

//Hub按用户维度维护活跃WebSocket连接池并提供单向事件推送
type Hub struct {
	mu      sync.RWMutex
	clients map[string]map[*clientConn]struct{}
}

//NewHub构造WebSocket连接中心
func NewHub() *Hub {
	return &Hub{
		clients: map[string]map[*clientConn]struct{}{},
	}
}

//ServeClient将已鉴权的HTTP请求升级为WebSocket并阻塞服务直至断开
func (h *Hub) ServeClient(writer http.ResponseWriter, request *http.Request, userID string) {
	client, err := upgradeHTTPToWebSocket(writer, request, userID)
	if err != nil {
		log.Printf("ws upgrade failed user=%s err=%v", userID, err)
		return
	}

	h.register(client)
	go client.writeLoop(h)
	defer func() {
		h.unregister(client)
		client.close()
	}()

	log.Printf("ws connected user=%s remote=%s", userID, request.RemoteAddr)
	client.enqueueJSON(EventMessage{
		Type:         "connected",
		ServerUnixMs: time.Now().UnixMilli(),
		Payload:      map[string]string{"user_id": userID},
	})

	for {
		opcode, payload, err := client.readFrame()
		if err != nil {
			break
		}
		switch opcode {
		case opPing:
			_ = client.writeControl(opPong, payload)
		case opClose:
			_ = client.writeControl(opClose, nil)
			return
		case opText:
			trimmed := strings.TrimSpace(string(payload))
			if trimmed == "ping" || strings.Contains(trimmed, `"ping"`) {
				client.enqueueJSON(EventMessage{
					Type:         "pong",
					ServerUnixMs: time.Now().UnixMilli(),
				})
			}
		}
	}
	log.Printf("ws disconnected user=%s", userID)
}

//SendToUser向指定用户的全部活跃连接异步投递JSON事件，永不阻塞调用方锁
func (h *Hub) SendToUser(userID string, eventType string, payload interface{}) {
	if h == nil || strings.TrimSpace(userID) == "" {
		return
	}
	msg := EventMessage{
		Type:         eventType,
		ServerUnixMs: time.Now().UnixMilli(),
		Payload:      payload,
	}
	rawBytes, err := json.Marshal(msg)
	if err != nil {
		return
	}

	h.mu.RLock()
	userSet := h.clients[userID]
	targets := make([]*clientConn, 0, len(userSet))
	for conn := range userSet {
		targets = append(targets, conn)
	}
	h.mu.RUnlock()

	for _, client := range targets {
		if !client.enqueueText(rawBytes) {
			h.unregister(client)
			client.close()
		}
	}
}

//SendToUsers向多名用户广播同一事件
func (h *Hub) SendToUsers(userIDs []string, eventType string, payload interface{}) {
	seen := map[string]bool{}
	for _, uid := range userIDs {
		if uid == "" || seen[uid] {
			continue
		}
		seen[uid] = true
		h.SendToUser(uid, eventType, payload)
	}
}

//register将新连接登记至用户连接集合
func (h *Hub) register(client *clientConn) {
	h.mu.Lock()
	defer h.mu.Unlock()
	if h.clients[client.userID] == nil {
		h.clients[client.userID] = map[*clientConn]struct{}{}
	}
	h.clients[client.userID][client] = struct{}{}
}

//unregister从用户连接集合移除已断开连接
func (h *Hub) unregister(client *clientConn) {
	h.mu.Lock()
	defer h.mu.Unlock()
	userSet := h.clients[client.userID]
	if userSet == nil {
		return
	}
	delete(userSet, client)
	if len(userSet) == 0 {
		delete(h.clients, client.userID)
	}
}

//upgradeHTTPToWebSocket完成RFC 6455握手并接管底层TCP连接
func upgradeHTTPToWebSocket(writer http.ResponseWriter, request *http.Request, userID string) (*clientConn, error) {
	if !strings.EqualFold(request.Header.Get("Upgrade"), "websocket") {
		http.Error(writer, "missing websocket upgrade header", http.StatusBadRequest)
		return nil, errors.New("missing upgrade header")
	}
	wsKey := strings.TrimSpace(request.Header.Get("Sec-WebSocket-Key"))
	if wsKey == "" {
		http.Error(writer, "missing Sec-WebSocket-Key", http.StatusBadRequest)
		return nil, errors.New("missing websocket key")
	}

	hijacker, ok := writer.(http.Hijacker)
	if !ok {
		http.Error(writer, "server does not support hijacking", http.StatusInternalServerError)
		return nil, errors.New("response writer is not a hijacker")
	}

	conn, rw, err := hijacker.Hijack()
	if err != nil {
		return nil, err
	}

	acceptHash := sha1.Sum([]byte(wsKey + wsMagicGUID))
	acceptKey := base64.StdEncoding.EncodeToString(acceptHash[:])

	response := fmt.Sprintf(
		"HTTP/1.1 101 Switching Protocols\r\n"+
			"Upgrade: websocket\r\n"+
			"Connection: Upgrade\r\n"+
			"Sec-WebSocket-Accept: %s\r\n\r\n",
		acceptKey,
	)
	_ = conn.SetWriteDeadline(time.Now().Add(writeTimeout))
	if _, err := rw.WriteString(response); err != nil {
		_ = conn.Close()
		return nil, err
	}
	if err := rw.Flush(); err != nil {
		_ = conn.Close()
		return nil, err
	}
	_ = conn.SetWriteDeadline(time.Time{})

	return &clientConn{
		userID: userID,
		conn:   conn,
		reader: rw.Reader,
		sendCh: make(chan []byte, 32),
	}, nil
}

//readFrame读取单帧RFC 6455消息并解除客户端掩码
func (c *clientConn) readFrame() (byte, []byte, error) {
	var header [2]byte
	if _, err := io.ReadFull(c.reader, header[:]); err != nil {
		return 0, nil, err
	}
	opcode := header[0] & 0x0F
	masked := (header[1] & 0x80) != 0
	length := uint64(header[1] & 0x7F)

	if length == 126 {
		var ext [2]byte
		if _, err := io.ReadFull(c.reader, ext[:]); err != nil {
			return 0, nil, err
		}
		length = uint64(binary.BigEndian.Uint16(ext[:]))
	} else if length == 127 {
		var ext [8]byte
		if _, err := io.ReadFull(c.reader, ext[:]); err != nil {
			return 0, nil, err
		}
		length = binary.BigEndian.Uint64(ext[:])
	}

	if length > maxInboundBytes {
		return 0, nil, errors.New("websocket frame too large")
	}

	var maskKey [4]byte
	if masked {
		if _, err := io.ReadFull(c.reader, maskKey[:]); err != nil {
			return 0, nil, err
		}
	}

	payload := make([]byte, length)
	if length > 0 {
		if _, err := io.ReadFull(c.reader, payload); err != nil {
			return 0, nil, err
		}
		if masked {
			for i := range payload {
				payload[i] ^= maskKey[i%4]
			}
		}
	}
	return opcode, payload, nil
}

//enqueueJSON序列化后非阻塞投入发送队列
func (c *clientConn) enqueueJSON(v interface{}) {
	if raw, err := json.Marshal(v); err == nil {
		c.enqueueText(raw)
	}
}

//enqueueText非阻塞投递文本帧至异步发送通道，队列满时返回false以断慢客户端
func (c *clientConn) enqueueText(payload []byte) bool {
	c.writeMu.Lock()
	if c.closed {
		c.writeMu.Unlock()
		return false
	}
	select {
	case c.sendCh <- payload:
		c.writeMu.Unlock()
		return true
	default:
		c.writeMu.Unlock()
		return false
	}
}

//writeLoop由独立协程顺序写出发送队列，彻底解耦网络写与业务锁
func (c *clientConn) writeLoop(h *Hub) {
	for payload := range c.sendCh {
		if err := c.writeFrame(opText, payload); err != nil {
			h.unregister(c)
			c.close()
			return
		}
	}
}

//writeControl发送Pong或Close控制帧
func (c *clientConn) writeControl(opcode byte, payload []byte) error {
	if len(payload) > 125 {
		payload = payload[:125]
	}
	return c.writeFrame(opcode, payload)
}

//writeFrame线程安全写出RFC 6455帧
func (c *clientConn) writeFrame(opcode byte, payload []byte) error {
	c.writeMu.Lock()
	defer c.writeMu.Unlock()
	if c.closed {
		return net.ErrClosed
	}

	n := len(payload)
	var header []byte
	if n <= 125 {
		header = []byte{0x80 | opcode, byte(n)}
	} else if n <= 65535 {
		header = make([]byte, 4)
		header[0] = 0x80 | opcode
		header[1] = 126
		binary.BigEndian.PutUint16(header[2:4], uint16(n))
	} else {
		header = make([]byte, 10)
		header[0] = 0x80 | opcode
		header[1] = 127
		binary.BigEndian.PutUint64(header[2:10], uint64(n))
	}

	_ = c.conn.SetWriteDeadline(time.Now().Add(writeTimeout))
	if _, err := c.conn.Write(header); err != nil {
		return err
	}
	if n > 0 {
		if _, err := c.conn.Write(payload); err != nil {
			return err
		}
	}
	return nil
}

//close关闭发送队列与底层TCP连接
func (c *clientConn) close() {
	c.writeMu.Lock()
	defer c.writeMu.Unlock()
	if !c.closed {
		c.closed = true
		close(c.sendCh)
		_ = c.conn.Close()
	}
}
