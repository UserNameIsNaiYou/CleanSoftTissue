package config

import (
	"strconv"
	"strings"
)

// valueKind表示UE导出文本值的形态
type valueKind int

const (
	kindScalar valueKind = iota
	kindStruct
	kindArray
)

// value表示一个UE导出文本值，覆盖标量，结构体与数组三种形态
type value struct {
	kind   valueKind
	raw    string
	fields map[string]value
	order  []string
	items  []value
}

// parseValue把一段UE导出文本解析为值树
func parseValue(text string) value {
	trimmed := strings.TrimSpace(text)
	if strings.HasPrefix(trimmed, "(") && strings.HasSuffix(trimmed, ")") && len(trimmed) >= 2 {
		return parseGroup(trimmed[1 : len(trimmed)-1])
	}
	return parseScalar(trimmed)
}

// parseGroup解析一对圆括号内部的内容，形态取决于首个顶层片段是否带键名
func parseGroup(inner string) value {
	inner = strings.TrimSpace(inner)
	if inner == "" {
		return value{kind: kindArray}
	}
	parts := splitTopLevel(inner)
	if len(parts) == 0 {
		return value{kind: kindArray}
	}
	if key, _, ok := splitKeyValue(parts[0]); ok && isIdentifier(key) {
		result := value{kind: kindStruct, fields: make(map[string]value, len(parts))}
		for _, part := range parts {
			fieldKey, fieldRest, ok := splitKeyValue(part)
			if !ok || !isIdentifier(fieldKey) {
				continue
			}
			if _, exists := result.fields[fieldKey]; !exists {
				result.order = append(result.order, fieldKey)
			}
			result.fields[fieldKey] = parseValue(fieldRest)
		}
		return result
	}
	result := value{kind: kindArray, items: make([]value, 0, len(parts))}
	for _, part := range parts {
		result.items = append(result.items, parseValue(part))
	}
	return result
}

// parseScalar解析标量，去掉外层引号并还原双引号转义
func parseScalar(text string) value {
	trimmed := strings.TrimSpace(text)
	if len(trimmed) >= 2 && strings.HasPrefix(trimmed, "\"") && strings.HasSuffix(trimmed, "\"") {
		trimmed = strings.ReplaceAll(trimmed[1:len(trimmed)-1], "\"\"", "\"")
	}
	return value{kind: kindScalar, raw: trimmed}
}

// splitTopLevel按顶层逗号切分，忽略圆括号与引号内部的逗号
func splitTopLevel(text string) []string {
	parts := make([]string, 0, 8)
	depth := 0
	inQuote := false
	start := 0
	runes := []rune(text)
	for index := 0; index < len(runes); index++ {
		current := runes[index]
		if current == '"' {
			if inQuote && index+1 < len(runes) && runes[index+1] == '"' {
				index++
				continue
			}
			inQuote = !inQuote
			continue
		}
		if inQuote {
			continue
		}
		switch current {
		case '(':
			depth++
		case ')':
			if depth > 0 {
				depth--
			}
		case ',':
			if depth == 0 {
				parts = append(parts, strings.TrimSpace(string(runes[start:index])))
				start = index + 1
			}
		}
	}
	tail := strings.TrimSpace(string(runes[start:]))
	if tail != "" {
		parts = append(parts, tail)
	}
	return parts
}

// splitKeyValue按首个顶层等号切出键名与值文本
func splitKeyValue(text string) (string, string, bool) {
	depth := 0
	inQuote := false
	runes := []rune(text)
	for index := 0; index < len(runes); index++ {
		current := runes[index]
		if current == '"' {
			if inQuote && index+1 < len(runes) && runes[index+1] == '"' {
				index++
				continue
			}
			inQuote = !inQuote
			continue
		}
		if inQuote {
			continue
		}
		switch current {
		case '(':
			depth++
		case ')':
			if depth > 0 {
				depth--
			}
		case '=':
			if depth == 0 {
				return strings.TrimSpace(string(runes[:index])), strings.TrimSpace(string(runes[index+1:])), true
			}
		}
	}
	return "", "", false
}

// isIdentifier判断文本是否为合法的UE属性名
func isIdentifier(text string) bool {
	if text == "" {
		return false
	}
	for index, current := range text {
		isLetter := (current >= 'a' && current <= 'z') || (current >= 'A' && current <= 'Z') || current == '_'
		isDigit := current >= '0' && current <= '9'
		if !isLetter && !(isDigit && index > 0) {
			return false
		}
	}
	return true
}

// field按键名读取结构体字段
func (v value) field(name string) (value, bool) {
	if v.kind != kindStruct {
		return value{}, false
	}
	found, ok := v.fields[name]
	return found, ok
}

// text返回标量文本，结构体与数组返回空串
func (v value) text() string {
	if v.kind == kindScalar {
		return v.raw
	}
	return ""
}

// tag返回GameplayTag文本，兼容结构体与裸标签两种写法
func (v value) tag() string {
	if v.kind == kindStruct {
		if tagName, ok := v.field("TagName"); ok {
			return tagName.text()
		}
		return ""
	}
	return v.text()
}

// float读取浮点值，解析失败时返回0
func (v value) float() float64 {
	parsed, err := strconv.ParseFloat(v.text(), 64)
	if err != nil {
		return 0
	}
	return parsed
}

// int读取整数值，解析失败时返回0
func (v value) int() int {
	parsed, err := strconv.Atoi(strings.TrimSpace(v.text()))
	if err != nil {
		return int(v.float())
	}
	return parsed
}

// boolean读取布尔值，兼容True与False文本
func (v value) boolean() bool {
	text := strings.TrimSpace(v.text())
	return strings.EqualFold(text, "True") || text == "1"
}

// array返回数组元素，单结构体按单元素数组处理
func (v value) array() []value {
	if v.kind == kindArray {
		return v.items
	}
	if v.kind == kindStruct {
		return []value{v}
	}
	return nil
}

// present判断值是否非空
func (v value) present() bool {
	switch v.kind {
	case kindScalar:
		return v.raw != ""
	case kindStruct:
		return len(v.fields) > 0
	case kindArray:
		return len(v.items) > 0
	}
	return false
}
