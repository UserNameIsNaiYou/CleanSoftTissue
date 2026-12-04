package config

import (
	"encoding/csv"
	"fmt"
	"os"
	"strings"
)

// table表示一张已读入内存的CSV表
type table struct {
	name   string
	header []string
	index  map[string]int
	rows   [][]string
}

// readTable读入一张CSV表并建立列名到下标的索引
func readTable(dir string, fileName string) (*table, error) {
	path := dir + string(os.PathSeparator) + fileName
	file, err := os.Open(path)
	if err != nil {
		return nil, fmt.Errorf("open %s failed: %w", fileName, err)
	}
	defer file.Close()

	reader := csv.NewReader(file)
	reader.FieldsPerRecord = -1
	records, err := reader.ReadAll()
	if err != nil {
		return nil, fmt.Errorf("parse %s failed: %w", fileName, err)
	}
	if len(records) == 0 {
		return nil, fmt.Errorf("%s has no header row", fileName)
	}

	header := records[0]
	index := make(map[string]int, len(header))
	for columnIndex, columnName := range header {
		trimmed := strings.TrimSpace(columnName)
		if trimmed == "" {
			continue
		}
		if _, exists := index[trimmed]; !exists {
			index[trimmed] = columnIndex
		}
	}

	body := make([][]string, 0, len(records)-1)
	for _, record := range records[1:] {
		if len(record) == 0 {
			continue
		}
		if len(record) == 1 && strings.TrimSpace(record[0]) == "" {
			continue
		}
		body = append(body, record)
	}
	return &table{name: fileName, header: header, index: index, rows: body}, nil
}

// cell按键名读取单元格文本，缺列或越界时返回空串
func (t *table) cell(row []string, column string) string {
	columnIndex, ok := t.index[column]
	if !ok || columnIndex < 0 || columnIndex >= len(row) {
		return ""
	}
	return row[columnIndex]
}

// requireColumns确认表头包含全部必需列
func (t *table) requireColumns(columns ...string) error {
	for _, column := range columns {
		if _, ok := t.index[column]; !ok {
			return fmt.Errorf("%s missing required column %s", t.name, column)
		}
	}
	return nil
}
