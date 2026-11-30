#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""CleanSoftTissue AGENTS.md 可视化规则工作台生成与本地服务脚本.

功能:
    1. 直接以仓库根 AGENTS.md 为唯一真源, 解析为结构化章节/段落/规则卡片.
    2. 生成单文件零外部依赖的 Docs/Rules/RulesBoard.html, 双击即可离线浏览;
       通过 --serve 启动本地服务 (默认端口 8766), 支持行内编辑,
       跳过反引号与代码块的 ASCII 标点自动清洗, 差异对比确认与 Ctrl+S 直写 AGENTS.md.

用法:
    python Docs/Rules/rules_board.py
    python Docs/Rules/rules_board.py --serve
    python Docs/Rules/rules_board.py --serve --port 8766 --no-open
"""

from __future__ import annotations

import argparse
import copy
import difflib
import json
import re
import sys
import urllib.request
import webbrowser
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any

SCRIPT_DIR = Path(__file__).resolve().parent
DOCS_DIR = SCRIPT_DIR.parent
REPO_DIR = DOCS_DIR.parent
AGENTS_PATH = REPO_DIR / "AGENTS.md"
OUTPUT_HTML_PATH = SCRIPT_DIR / "RulesBoard.html"
DEFAULT_PORT = 8766

CODE_TOKEN_RE = re.compile(r"(```[\s\S]*?```|`+[^`]*?`+)")
ORDERED_ITEM_RE = re.compile(r"^(\d+)\.\s+(.*)$")
UNORDERED_ITEM_RE = re.compile(r"^-\s+(.*)$")
SUB_ITEM_RE = re.compile(r"^(\s+)-\s+(.*)$")

FULLWIDTH_MAP = {
    "，": ", ",
    "。": ". ",
    "：": ": ",
    "；": "; ",
    "、": ", ",
    "！": "! ",
    "？": "? ",
    "（": " (",
    "）": ") ",
    "【": "[",
    "】": "]",
    "“": '"',
    "”": '"',
    "‘": "'",
    "’": "'",
    "…": "...",
    "—": "-",
    "－": "-",
    "\u3000": " ",
}
FULLWIDTH_CHAR_SET = set(FULLWIDTH_MAP.keys())


def read_agents_raw() -> tuple[str, str]:
    """读取 AGENTS.md 文本并返回 (标准化 LF 文本, 原始换行符)."""
    raw_bytes = AGENTS_PATH.read_bytes()
    text = raw_bytes.decode("utf-8-sig", errors="replace")
    eol = "\r\n" if "\r\n" in text else "\n"
    normalized = text.replace("\r\n", "\n").replace("\r", "\n")
    return normalized, eol


def sanitize_segment(segment: str, strip_last_eol_space: bool = True) -> tuple[str, int]:
    """仅对非代码片段中的全角标点做 ASCII 清洗; 若无全角字符则原样返回."""
    if not any(ch in FULLWIDTH_CHAR_SET for ch in segment):
        return segment, 0

    replaced = 0
    out_chars: list[str] = []
    for ch in segment:
        if ch in FULLWIDTH_MAP:
            out_chars.append(FULLWIDTH_MAP[ch])
            replaced += 1
        else:
            out_chars.append(ch)
    result = "".join(out_chars)

    # 整理因全角替换产生的多余空格, 保持括号紧贴内容, 保留行首缩进与行内反引号前的空格.
    lines = result.split("\n")
    cleaned_lines: list[str] = []
    last_idx = len(lines) - 1
    for idx, line in enumerate(lines):
        leading_len = len(line) - len(line.lstrip(" "))
        leading = line[:leading_len]
        body = line[leading_len:]
        body = re.sub(r" {2,}", " ", body)
        body = re.sub(r"\(\s+", "(", body)
        body = re.sub(r"\s+\)", ")", body)
        body = re.sub(r"\s+([,.;:!?])", r"\1", body)
        if idx < last_idx or strip_last_eol_space:
            body = body.rstrip(" ")
        cleaned_lines.append(leading + body)
    return "\n".join(cleaned_lines), replaced


def sanitize_text_outside_code(text: str) -> tuple[str, int]:
    """清洗 Markdown 文本中的全角标点, 严格跳过代码块与行内反引号."""
    parts = [p for p in CODE_TOKEN_RE.split(text) if p]
    total_replaced = 0
    rebuilt: list[str] = []
    last_idx = len(parts) - 1
    for idx, part in enumerate(parts):
        if part.startswith("`"):
            rebuilt.append(part)
        else:
            cleaned, count = sanitize_segment(part, strip_last_eol_space=(idx == last_idx))
            rebuilt.append(cleaned)
            total_replaced += count
    return "".join(rebuilt), total_replaced


def sanitize_doc(doc: dict[str, Any]) -> tuple[dict[str, Any], int]:
    """递归清洗整个规则文档对象并返回 (清洗后文档, 替换的全角标点总数)."""
    cleaned = copy.deepcopy(doc)
    total = 0

    cleaned["title"], c = sanitize_text_outside_code(str(cleaned.get("title", "")).strip())
    total += c

    callout = str(cleaned.get("callout", "")).strip()
    if callout:
        cleaned["callout"], c = sanitize_text_outside_code(callout)
        total += c
    else:
        cleaned["callout"] = ""

    clean_sections: list[dict[str, Any]] = []
    for sec in cleaned.get("sections", []):
        heading, c = sanitize_text_outside_code(str(sec.get("heading", "")).strip())
        total += c
        clean_blocks: list[dict[str, Any]] = []
        for blk in sec.get("blocks", []):
            btype = blk.get("type", "paragraph")
            if btype == "paragraph":
                text, c = sanitize_text_outside_code(str(blk.get("text", "")).strip())
                total += c
                if text:
                    clean_blocks.append({"type": "paragraph", "text": text})
            elif btype == "list":
                ordered = bool(blk.get("ordered", False))
                clean_items: list[dict[str, Any]] = []
                for item in blk.get("items", []):
                    item_text, c = sanitize_text_outside_code(str(item.get("text", "")).strip())
                    total += c
                    clean_children: list[dict[str, str]] = []
                    for child in item.get("children", []):
                        child_text, cc = sanitize_text_outside_code(str(child.get("text", "")).strip())
                        total += cc
                        if child_text:
                            clean_children.append({"text": child_text})
                    if item_text or clean_children:
                        clean_items.append({"text": item_text, "children": clean_children})
                if clean_items:
                    clean_blocks.append({"type": "list", "ordered": ordered, "items": clean_items})
            elif btype == "raw":
                raw_text, c = sanitize_text_outside_code(str(blk.get("text", "")).rstrip("\n"))
                total += c
                if raw_text.strip():
                    clean_blocks.append({"type": "raw", "text": raw_text})
        clean_sections.append({"heading": heading, "blocks": clean_blocks})

    cleaned["sections"] = clean_sections
    return cleaned, total


def parse_section_blocks(lines: list[str]) -> list[dict[str, Any]]:
    """把单个 ## 章节内的正文行解析为段落, 列表或兜底 raw 块."""
    blocks: list[dict[str, Any]] = []
    i = 0
    total = len(lines)

    while i < total:
        line = lines[i]
        if not line.strip():
            i += 1
            continue

        # 围栏代码块按 raw 块无损保留.
        if line.startswith("```"):
            buf = [line]
            i += 1
            while i < total:
                buf.append(lines[i])
                if lines[i].startswith("```"):
                    i += 1
                    break
                i += 1
            blocks.append({"type": "raw", "text": "\n".join(buf)})
            continue

        # 三级标题, 表格, 引用块或分隔线按 raw 块保留.
        if line.startswith("### ") or line.startswith("|") or line.startswith("> ") or line.strip() == "---":
            buf = [line]
            i += 1
            while i < total and lines[i].strip():
                buf.append(lines[i])
                i += 1
            blocks.append({"type": "raw", "text": "\n".join(buf)})
            continue

        ord_m = ORDERED_ITEM_RE.match(line)
        unord_m = UNORDERED_ITEM_RE.match(line)
        if ord_m or unord_m:
            ordered = bool(ord_m)
            items: list[dict[str, Any]] = []
            while i < total:
                cur = lines[i]
                if not cur.strip():
                    break
                cur_ord = ORDERED_ITEM_RE.match(cur)
                cur_unord = UNORDERED_ITEM_RE.match(cur)
                cur_sub = SUB_ITEM_RE.match(cur)
                if ordered and cur_ord:
                    items.append({"text": cur_ord.group(2), "children": []})
                    i += 1
                elif (not ordered) and cur_unord:
                    items.append({"text": cur_unord.group(1), "children": []})
                    i += 1
                elif cur_sub and items:
                    items[-1]["children"].append({"text": cur_sub.group(2)})
                    i += 1
                else:
                    break
            blocks.append({"type": "list", "ordered": ordered, "items": items})
            continue

        # 普通段落.
        para_lines = [line]
        i += 1
        while i < total:
            nxt = lines[i]
            if (
                not nxt.strip()
                or nxt.startswith("```")
                or nxt.startswith("### ")
                or nxt.startswith("|")
                or nxt.startswith("> ")
                or ORDERED_ITEM_RE.match(nxt)
                or UNORDERED_ITEM_RE.match(nxt)
            ):
                break
            para_lines.append(nxt)
            i += 1
        blocks.append({"type": "paragraph", "text": "\n".join(para_lines)})

    return blocks


def parse_agents_markdown(markdown_text: str) -> dict[str, Any]:
    """将 AGENTS.md 解析为结构化文档对象."""
    lines = markdown_text.replace("\r\n", "\n").replace("\r", "\n").split("\n")
    title = ""
    callout_lines: list[str] = []
    sections: list[dict[str, Any]] = []

    i = 0
    total = len(lines)

    while i < total and not lines[i].strip():
        i += 1

    if i < total and lines[i].startswith("# "):
        title = lines[i][2:].strip()
        i += 1

    while i < total and not lines[i].strip():
        i += 1

    while i < total and lines[i].startswith("> "):
        callout_lines.append(lines[i][2:])
        i += 1

    current_heading: str | None = None
    current_lines: list[str] = []

    while i < total:
        line = lines[i]
        if line.startswith("## "):
            if current_heading is not None:
                sections.append(
                    {
                        "heading": current_heading,
                        "blocks": parse_section_blocks(current_lines),
                    }
                )
            current_heading = line[3:].strip()
            current_lines = []
        else:
            if current_heading is not None:
                current_lines.append(line)
            elif line.strip():
                # H1 下未归属任何 H2 的零散内容, 放入首个匿名段落块防丢失.
                current_heading = "总则"
                current_lines.append(line)
        i += 1

    if current_heading is not None:
        sections.append(
            {
                "heading": current_heading,
                "blocks": parse_section_blocks(current_lines),
            }
        )

    return {
        "title": title or "AGENTS.md",
        "callout": "\n".join(callout_lines).strip(),
        "sections": sections,
    }


def render_agents_markdown(doc: dict[str, Any]) -> str:
    """将结构化文档对象确定性地渲染为标准 AGENTS.md (LF 换行, 末尾单换行)."""
    out_parts: list[str] = []

    title = str(doc.get("title", "")).strip() or "AGENTS.md"
    out_parts.append(f"# {title}")

    callout = str(doc.get("callout", "")).strip()
    if callout:
        quoted = "\n".join(f"> {line}" for line in callout.split("\n"))
        out_parts.append(quoted)

    for sec in doc.get("sections", []):
        heading = str(sec.get("heading", "")).strip()
        if not heading:
            continue
        out_parts.append(f"## {heading}")
        for blk in sec.get("blocks", []):
            btype = blk.get("type", "paragraph")
            if btype == "paragraph":
                text = str(blk.get("text", "")).strip()
                if text:
                    out_parts.append(text)
            elif btype == "list":
                ordered = bool(blk.get("ordered", False))
                sub_prefix = "   - " if ordered else "  - "
                list_lines: list[str] = []
                for idx, item in enumerate(blk.get("items", []), start=1):
                    item_text = str(item.get("text", "")).strip()
                    prefix = f"{idx}. " if ordered else "- "
                    list_lines.append(f"{prefix}{item_text}")
                    for child in item.get("children", []):
                        child_text = str(child.get("text", "")).strip()
                        if child_text:
                            list_lines.append(f"{sub_prefix}{child_text}")
                if list_lines:
                    out_parts.append("\n".join(list_lines))
            elif btype == "raw":
                raw_text = str(blk.get("text", "")).rstrip("\n")
                if raw_text.strip():
                    out_parts.append(raw_text)

    return "\n\n".join(out_parts) + "\n"


def build_diff_preview(old_text: str, new_text: str) -> dict[str, Any]:
    """计算结构化行级差异供前端差异弹窗渲染."""
    old_lines = old_text.splitlines()
    new_lines = new_text.splitlines()
    unified = list(
        difflib.unified_diff(
            old_lines,
            new_lines,
            fromfile="AGENTS.md (当前)",
            tofile="AGENTS.md (待写入)",
            lineterm="",
            n=2,
        )
    )
    added = 0
    removed = 0
    diff_rows: list[dict[str, str]] = []
    for line in unified:
        if line.startswith("---") or line.startswith("+++"):
            diff_rows.append({"kind": "meta", "text": line})
        elif line.startswith("@@"):
            diff_rows.append({"kind": "hunk", "text": line})
        elif line.startswith("+"):
            added += 1
            diff_rows.append({"kind": "add", "text": line})
        elif line.startswith("-"):
            removed += 1
            diff_rows.append({"kind": "del", "text": line})
        else:
            diff_rows.append({"kind": "ctx", "text": line})

    return {
        "changed": old_text != new_text,
        "added": added,
        "removed": removed,
        "rows": diff_rows,
    }


def is_server_running(port: int) -> bool:
    """探测本地是否已有规则工作台服务在指定端口运行."""
    url = f"http://127.0.0.1:{port}/api/ping"
    try:
        with urllib.request.urlopen(url, timeout=0.6) as resp:
            if resp.status == 200:
                payload = json.loads(resp.read().decode("utf-8", errors="replace"))
                return payload.get("app") == "cst-rules-board"
    except Exception:
        return False
    return False


HTML_TEMPLATE = r"""<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8" />
<meta name="viewport" content="width=device-width, initial-scale=1.0" />
<title>CleanSoftTissue - AGENTS 规则工作台</title>
<style>
  :root {
    --bg: #f4f6f9;
    --panel: #ffffff;
    --panel-alt: #f8fafc;
    --panel-hover: #f1f5f9;
    --border: #dfe5ef;
    --border-strong: #c5d0e2;
    --text: #162032;
    --text-muted: #5c6b82;
    --accent: #2563eb;
    --accent-hover: #1d4ed8;
    --accent-soft: #dbeafe;
    --accent-text: #1d4ed8;
    --red: #dc2626;
    --red-soft: #fef2f2;
    --red-border: #fecaca;
    --red-text: #991b1b;
    --amber: #d97706;
    --amber-soft: #fffbeb;
    --amber-border: #fde68a;
    --amber-text: #92400e;
    --green: #16a34a;
    --green-soft: #f0fdf4;
    --green-border: #bbf7d0;
    --green-text: #166534;
    --teal: #0d9488;
    --teal-soft: #f0fdfa;
    --code-bg: #eef2f8;
    --code-text: #1e3a5f;
    --shadow: 0 2px 10px rgba(15, 23, 42, 0.06);
    --shadow-lg: 0 16px 40px rgba(15, 23, 42, 0.16);
    --radius: 12px;
    --mono: "JetBrains Mono", "Cascadia Code", Consolas, monospace;
    --sans: "Segoe UI", "PingFang SC", "Microsoft YaHei", system-ui, sans-serif;
  }

  [data-theme="dark"] {
    --bg: #0d1320;
    --panel: #141c2f;
    --panel-alt: #1a243b;
    --panel-hover: #212e4a;
    --border: #283552;
    --border-strong: #3a4c74;
    --text: #e6edf8;
    --text-muted: #8fa1be;
    --accent: #60a5fa;
    --accent-hover: #93c5fd;
    --accent-soft: rgba(59, 130, 246, 0.2);
    --accent-text: #93c5fd;
    --red: #f87171;
    --red-soft: rgba(220, 38, 38, 0.16);
    --red-border: rgba(248, 113, 113, 0.35);
    --red-text: #fca5a5;
    --amber: #fbbf24;
    --amber-soft: rgba(217, 119, 6, 0.16);
    --amber-border: rgba(251, 191, 36, 0.35);
    --amber-text: #fde68a;
    --green: #4ade80;
    --green-soft: rgba(22, 163, 74, 0.16);
    --green-border: rgba(74, 222, 128, 0.35);
    --green-text: #86efac;
    --teal: #2dd4bf;
    --teal-soft: rgba(13, 148, 136, 0.16);
    --code-bg: #1e2a45;
    --code-text: #bfdbfe;
    --shadow: 0 2px 12px rgba(0, 0, 0, 0.25);
    --shadow-lg: 0 18px 44px rgba(0, 0, 0, 0.5);
  }

  * { box-sizing: border-box; }
  html, body {
    margin: 0;
    padding: 0;
    background: var(--bg);
    color: var(--text);
    font-family: var(--sans);
    font-size: 14px;
    line-height: 1.65;
  }

  /* 顶部工具栏 */
  .topbar {
    position: sticky;
    top: 0;
    z-index: 40;
    display: flex;
    align-items: center;
    gap: 12px;
    padding: 10px 20px;
    background: var(--panel);
    border-bottom: 1px solid var(--border);
    box-shadow: var(--shadow);
  }
  .brand {
    display: flex;
    align-items: center;
    gap: 10px;
    min-width: 0;
  }
  .brand-title {
    font-size: 15px;
    font-weight: 700;
    white-space: nowrap;
  }
  .pill {
    display: inline-flex;
    align-items: center;
    gap: 6px;
    padding: 2px 9px;
    border-radius: 999px;
    font-size: 12px;
    font-weight: 600;
    white-space: nowrap;
  }
  .pill-live {
    background: var(--green-soft);
    color: var(--green-text);
    border: 1px solid var(--green-border);
  }
  .pill-offline {
    background: var(--amber-soft);
    color: var(--amber-text);
    border: 1px solid var(--amber-border);
  }
  .pill-dirty {
    background: var(--red-soft);
    color: var(--red-text);
    border: 1px solid var(--red-border);
  }
  .dot {
    width: 7px;
    height: 7px;
    border-radius: 50%;
    background: currentColor;
  }

  .search-wrap {
    flex: 1;
    max-width: 360px;
    margin: 0 auto;
    position: relative;
  }
  .search-input {
    width: 100%;
    padding: 7px 32px 7px 12px;
    border-radius: 8px;
    border: 1px solid var(--border);
    background: var(--panel-alt);
    color: var(--text);
    font-family: var(--sans);
    font-size: 13px;
    outline: none;
    transition: border-color 0.15s, background 0.15s;
  }
  .search-input:focus {
    border-color: var(--accent);
    background: var(--panel);
  }
  .search-clear {
    position: absolute;
    right: 8px;
    top: 50%;
    transform: translateY(-50%);
    border: none;
    background: transparent;
    color: var(--text-muted);
    cursor: pointer;
    font-size: 14px;
    padding: 2px 4px;
    display: none;
  }
  .search-clear.show { display: block; }

  .toolbar-actions {
    display: flex;
    align-items: center;
    gap: 8px;
  }
  .seg-group {
    display: inline-flex;
    background: var(--panel-alt);
    border: 1px solid var(--border);
    border-radius: 8px;
    padding: 2px;
  }
  .seg-btn {
    border: none;
    background: transparent;
    color: var(--text-muted);
    padding: 5px 11px;
    border-radius: 6px;
    font-size: 13px;
    font-weight: 600;
    cursor: pointer;
    font-family: var(--sans);
  }
  .seg-btn.active {
    background: var(--panel);
    color: var(--accent-text);
    box-shadow: 0 1px 3px rgba(15, 23, 42, 0.1);
  }

  .btn {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    gap: 6px;
    padding: 6px 12px;
    border-radius: 8px;
    border: 1px solid var(--border);
    background: var(--panel);
    color: var(--text);
    font-family: var(--sans);
    font-size: 13px;
    font-weight: 600;
    cursor: pointer;
    white-space: nowrap;
    transition: background 0.15s, border-color 0.15s, opacity 0.15s;
  }
  .btn:hover:not(:disabled) {
    background: var(--panel-hover);
    border-color: var(--border-strong);
  }
  .btn:disabled {
    opacity: 0.45;
    cursor: not-allowed;
  }
  .btn-primary {
    background: var(--accent);
    border-color: var(--accent);
    color: #ffffff;
  }
  .btn-primary:hover:not(:disabled) {
    background: var(--accent-hover);
    border-color: var(--accent-hover);
  }
  .btn-danger {
    color: var(--red-text);
    border-color: var(--red-border);
    background: var(--red-soft);
  }
  .btn-danger:hover:not(:disabled) {
    filter: brightness(0.96);
  }
  .btn-sm {
    padding: 3px 8px;
    font-size: 12px;
    border-radius: 6px;
  }
  .btn-icon {
    padding: 3px 7px;
    font-size: 12px;
    border-radius: 6px;
    min-width: 26px;
  }

  /* 主体双栏布局 */
  .layout {
    max-width: 1240px;
    margin: 0 auto;
    padding: 20px 20px 64px;
    display: grid;
    grid-template-columns: 248px minmax(0, 1fr);
    gap: 24px;
    align-items: start;
  }
  @media (max-width: 900px) {
    .layout {
      grid-template-columns: 1fr;
    }
    .sidebar {
      position: static !important;
    }
  }

  /* 左侧目录 */
  .sidebar {
    position: sticky;
    top: 72px;
    background: var(--panel);
    border: 1px solid var(--border);
    border-radius: var(--radius);
    padding: 14px 12px;
    box-shadow: var(--shadow);
  }
  .sidebar-title {
    font-size: 12px;
    font-weight: 700;
    color: var(--text-muted);
    letter-spacing: 0.04em;
    text-transform: uppercase;
    padding: 0 8px 8px;
    border-bottom: 1px solid var(--border);
    margin-bottom: 8px;
    display: flex;
    justify-content: space-between;
    align-items: center;
  }
  .toc-list {
    display: flex;
    flex-direction: column;
    gap: 3px;
  }
  .toc-item {
    display: flex;
    align-items: center;
    gap: 8px;
    padding: 7px 9px;
    border-radius: 8px;
    color: var(--text);
    text-decoration: none;
    font-size: 13px;
    font-weight: 500;
    cursor: pointer;
    border: 1px solid transparent;
    transition: background 0.12s, border-color 0.12s;
  }
  .toc-item:hover {
    background: var(--panel-hover);
  }
  .toc-item.active {
    background: var(--accent-soft);
    color: var(--accent-text);
    font-weight: 600;
  }
  .toc-dot {
    width: 8px;
    height: 8px;
    border-radius: 50%;
    flex-shrink: 0;
  }
  .toc-label {
    flex: 1;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }
  .toc-count {
    font-size: 11px;
    color: var(--text-muted);
    background: var(--panel-alt);
    border: 1px solid var(--border);
    border-radius: 999px;
    padding: 0 6px;
  }
  .sidebar-footer {
    margin-top: 12px;
    padding-top: 10px;
    border-top: 1px solid var(--border);
    font-size: 12px;
    color: var(--text-muted);
    display: flex;
    flex-direction: column;
    gap: 8px;
  }

  /* 右侧内容流 */
  .content {
    display: flex;
    flex-direction: column;
    gap: 18px;
    min-width: 0;
  }

  /* 顶部标题与总览卡片 */
  .hero-card {
    background: var(--panel);
    border: 1px solid var(--border);
    border-radius: var(--radius);
    padding: 18px 22px;
    box-shadow: var(--shadow);
  }
  .hero-title-row {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
  }
  .hero-h1 {
    margin: 0;
    font-size: 20px;
    font-weight: 700;
    letter-spacing: -0.01em;
  }
  .hero-callout {
    margin-top: 12px;
    padding: 10px 14px;
    border-radius: 8px;
    background: var(--amber-soft);
    border: 1px solid var(--amber-border);
    border-left: 4px solid var(--amber);
    color: var(--amber-text);
    font-size: 13.5px;
    font-weight: 500;
  }

  /* 章节卡片 */
  .section-card {
    background: var(--panel);
    border: 1px solid var(--border);
    border-radius: var(--radius);
    box-shadow: var(--shadow);
    overflow: hidden;
    scroll-margin-top: 76px;
  }
  .section-card[data-tone="red"] .section-header { border-left: 4px solid var(--red); }
  .section-card[data-tone="amber"] .section-header { border-left: 4px solid var(--amber); }
  .section-card[data-tone="blue"] .section-header { border-left: 4px solid var(--accent); }
  .section-card[data-tone="teal"] .section-header { border-left: 4px solid var(--teal); }

  .section-header {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 10px;
    padding: 14px 18px;
    background: var(--panel-alt);
    border-bottom: 1px solid var(--border);
  }
  .section-head-left {
    display: flex;
    align-items: center;
    gap: 10px;
    min-width: 0;
    flex: 1;
  }
  .section-heading {
    margin: 0;
    font-size: 16px;
    font-weight: 700;
    line-height: 1.35;
  }
  .section-tag {
    font-size: 11px;
    font-weight: 700;
    padding: 2px 7px;
    border-radius: 999px;
    white-space: nowrap;
  }
  .tone-red { background: var(--red-soft); color: var(--red-text); border: 1px solid var(--red-border); }
  .tone-amber { background: var(--amber-soft); color: var(--amber-text); border: 1px solid var(--amber-border); }
  .tone-blue { background: var(--accent-soft); color: var(--accent-text); border: 1px solid transparent; }
  .tone-teal { background: var(--teal-soft); color: var(--teal); border: 1px solid transparent; }

  .section-controls {
    display: flex;
    align-items: center;
    gap: 6px;
    flex-shrink: 0;
  }
  .section-body {
    padding: 16px 18px;
    display: flex;
    flex-direction: column;
    gap: 14px;
  }
  .section-card.collapsed .section-body {
    display: none;
  }

  /* 段落块 */
  .para-block {
    padding: 11px 14px;
    border-radius: 9px;
    background: var(--panel-alt);
    border: 1px solid var(--border);
    position: relative;
  }
  .para-text {
    white-space: pre-wrap;
    word-break: break-word;
  }

  /* 列表与规则条目 */
  .list-block {
    display: flex;
    flex-direction: column;
    gap: 10px;
  }
  .list-toolbar {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 8px;
    padding-bottom: 4px;
  }
  .list-kind-label {
    font-size: 12px;
    color: var(--text-muted);
    font-weight: 600;
  }

  .rule-item {
    border: 1px solid var(--border);
    border-radius: 10px;
    background: var(--panel);
    padding: 11px 14px;
    transition: border-color 0.15s, background 0.15s;
  }
  .rule-item:hover {
    border-color: var(--border-strong);
  }
  .rule-row {
    display: flex;
    align-items: flex-start;
    gap: 11px;
  }
  .rule-marker {
    flex-shrink: 0;
    margin-top: 2px;
  }
  .marker-num {
    display: inline-flex;
    align-items: center;
    justify-content: center;
    width: 22px;
    height: 22px;
    border-radius: 50%;
    background: var(--accent-soft);
    color: var(--accent-text);
    font-size: 12px;
    font-weight: 700;
    font-family: var(--mono);
  }
  .section-card[data-tone="red"] .marker-num {
    background: var(--red-soft);
    color: var(--red-text);
  }
  .marker-dot {
    display: inline-block;
    width: 8px;
    height: 8px;
    margin: 7px 6px 0;
    border-radius: 50%;
    background: var(--accent);
  }
  .section-card[data-tone="amber"] .marker-dot { background: var(--amber); }
  .section-card[data-tone="teal"] .marker-dot { background: var(--teal); }

  .rule-main {
    flex: 1;
    min-width: 0;
    word-break: break-word;
  }
  .rule-prefix {
    font-weight: 700;
    color: var(--text);
    margin-right: 4px;
  }
  .perm-badge {
    display: inline-block;
    padding: 0 7px;
    border-radius: 5px;
    font-family: var(--mono);
    font-size: 12px;
    font-weight: 700;
    margin-right: 6px;
  }
  .perm-YES { background: var(--green-soft); color: var(--green-text); border: 1px solid var(--green-border); }
  .perm-ASK { background: var(--amber-soft); color: var(--amber-text); border: 1px solid var(--amber-border); }
  .perm-NO { background: var(--red-soft); color: var(--red-text); border: 1px solid var(--red-border); }

  .rule-actions {
    display: flex;
    align-items: center;
    gap: 4px;
    flex-shrink: 0;
    opacity: 0.72;
    transition: opacity 0.12s;
  }
  .rule-item:hover .rule-actions,
  .para-block:hover .rule-actions,
  .sub-item:hover .rule-actions {
    opacity: 1;
  }

  /* 子条目 */
  .sub-list {
    margin-top: 9px;
    margin-left: 30px;
    padding-left: 12px;
    border-left: 2px solid var(--border);
    display: flex;
    flex-direction: column;
    gap: 6px;
  }
  .sub-item {
    display: flex;
    align-items: flex-start;
    gap: 8px;
    padding: 6px 10px;
    border-radius: 7px;
    background: var(--panel-alt);
    border: 1px solid transparent;
  }
  .sub-item:hover {
    border-color: var(--border);
  }
  .sub-dot {
    width: 5px;
    height: 5px;
    border-radius: 50%;
    background: var(--text-muted);
    margin-top: 9px;
    flex-shrink: 0;
  }

  /* 兜底 Raw Markdown 块 */
  .raw-block {
    padding: 10px 12px;
    border-radius: 8px;
    background: var(--code-bg);
    border: 1px solid var(--border);
    font-family: var(--mono);
    font-size: 12.5px;
    white-space: pre-wrap;
    overflow-x: auto;
  }

  /* 行内代码与搜索高亮 */
  code.inline-code {
    font-family: var(--mono);
    font-size: 12.5px;
    background: var(--code-bg);
    color: var(--code-text);
    padding: 1px 6px;
    border-radius: 5px;
    border: 1px solid var(--border);
    word-break: break-all;
  }
  mark.hit {
    background: #fde047;
    color: #1e293b;
    padding: 0 2px;
    border-radius: 3px;
  }

  /* 行内编辑器 */
  .editor-box {
    display: flex;
    flex-direction: column;
    gap: 6px;
    width: 100%;
  }
  .inline-input,
  .inline-textarea {
    width: 100%;
    padding: 8px 10px;
    border-radius: 7px;
    border: 1.5px solid var(--accent);
    background: var(--panel);
    color: var(--text);
    font-family: var(--sans);
    font-size: 13.5px;
    line-height: 1.55;
    outline: none;
    resize: vertical;
  }
  .inline-textarea.mono {
    font-family: var(--mono);
    font-size: 12.5px;
  }
  .editor-meta {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 8px;
    flex-wrap: wrap;
    font-size: 12px;
  }
  .fw-hint {
    color: var(--amber-text);
    background: var(--amber-soft);
    border: 1px solid var(--amber-border);
    padding: 2px 8px;
    border-radius: 6px;
  }
  .fw-ok {
    color: var(--text-muted);
  }

  .add-bar {
    display: flex;
    align-items: center;
    gap: 8px;
    padding-top: 4px;
    flex-wrap: wrap;
  }

  .empty-state {
    padding: 36px 20px;
    text-align: center;
    color: var(--text-muted);
    background: var(--panel);
    border: 1px dashed var(--border-strong);
    border-radius: var(--radius);
  }

  /* 差异预览与保存弹窗 */
  .modal-backdrop {
    position: fixed;
    inset: 0;
    z-index: 100;
    background: rgba(15, 23, 42, 0.55);
    display: none;
    align-items: center;
    justify-content: center;
    padding: 20px;
  }
  .modal-backdrop.open { display: flex; }
  .modal {
    width: 100%;
    max-width: 860px;
    max-height: 86vh;
    background: var(--panel);
    border: 1px solid var(--border);
    border-radius: 14px;
    box-shadow: var(--shadow-lg);
    display: flex;
    flex-direction: column;
    overflow: hidden;
  }
  .modal-head {
    padding: 14px 20px;
    border-bottom: 1px solid var(--border);
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
  }
  .modal-title {
    font-size: 16px;
    font-weight: 700;
    margin: 0;
  }
  .modal-summary {
    padding: 10px 20px;
    background: var(--panel-alt);
    border-bottom: 1px solid var(--border);
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
    flex-wrap: wrap;
    font-size: 13px;
  }
  .modal-body {
    flex: 1;
    overflow: auto;
    padding: 16px 20px;
    background: var(--bg);
  }
  .diff-box {
    background: var(--panel);
    border: 1px solid var(--border);
    border-radius: 9px;
    overflow: hidden;
    font-family: var(--mono);
    font-size: 12.5px;
    line-height: 1.55;
  }
  .diff-line {
    padding: 2px 12px;
    white-space: pre-wrap;
    word-break: break-all;
  }
  .diff-add { background: var(--green-soft); color: var(--green-text); }
  .diff-del { background: var(--red-soft); color: var(--red-text); }
  .diff-hunk { background: var(--accent-soft); color: var(--accent-text); font-weight: 600; }
  .diff-meta { color: var(--text-muted); font-weight: 600; background: var(--panel-alt); }
  .diff-ctx { color: var(--text-muted); }
  .md-preview {
    margin: 0;
    padding: 14px 16px;
    background: var(--panel);
    border: 1px solid var(--border);
    border-radius: 9px;
    font-family: var(--mono);
    font-size: 12.5px;
    line-height: 1.6;
    white-space: pre-wrap;
    word-break: break-word;
  }
  .modal-foot {
    padding: 12px 20px;
    border-top: 1px solid var(--border);
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 10px;
    background: var(--panel);
  }

  /* 轻提示 */
  .toast {
    position: fixed;
    right: 22px;
    bottom: 22px;
    z-index: 120;
    padding: 10px 16px;
    border-radius: 10px;
    background: #0f172a;
    color: #f8fafc;
    font-size: 13px;
    font-weight: 600;
    box-shadow: var(--shadow-lg);
    opacity: 0;
    transform: translateY(10px);
    pointer-events: none;
    transition: opacity 0.2s, transform 0.2s;
  }
  .toast.show {
    opacity: 1;
    transform: translateY(0);
  }
</style>
</head>
<body>

<header class="topbar">
  <div class="brand">
    <span class="brand-title">AGENTS 规则工作台</span>
    <span id="modePill" class="pill pill-offline"><span class="dot"></span>离线浏览</span>
    <span id="dirtyPill" class="pill pill-dirty" style="display:none;"><span class="dot"></span>有未保存改动</span>
  </div>

  <div class="search-wrap">
    <input id="searchInput" class="search-input" type="text" placeholder="搜索规则关键词 (按 / 聚焦)..." />
    <button id="searchClear" class="search-clear" title="清空搜索">×</button>
  </div>

  <div class="toolbar-actions">
    <div class="seg-group" role="tablist">
      <button id="btnReadMode" class="seg-btn active" type="button">阅读</button>
      <button id="btnEditMode" class="seg-btn" type="button">编辑</button>
    </div>
    <button id="btnTheme" class="btn" type="button" title="切换深浅主题">深色</button>
    <button id="btnReset" class="btn" type="button" disabled>撤销改动</button>
    <button id="btnSave" class="btn btn-primary" type="button">预览差异并保存 (Ctrl+S)</button>
  </div>
</header>

<div class="layout">
  <aside class="sidebar">
    <div class="sidebar-title">
      <span>章节导航</span>
      <span id="totalRulesBadge">0 条</span>
    </div>
    <nav id="tocList" class="toc-list"></nav>
    <div class="sidebar-footer">
      <button id="btnAddSectionSide" class="btn btn-sm" type="button" style="display:none;">+ 新增章节</button>
      <div>源文件: <code>AGENTS.md</code></div>
      <div id="editTip">提示: 双击任意卡片可快速编辑.</div>
    </div>
  </aside>

  <main id="content" class="content"></main>
</div>

<div id="saveModal" class="modal-backdrop" role="dialog" aria-modal="true">
  <div class="modal">
    <div class="modal-head">
      <h2 class="modal-title">保存前预览 - AGENTS.md</h2>
      <button id="btnCloseModal" class="btn btn-sm" type="button">关闭 (Esc)</button>
    </div>
    <div class="modal-summary">
      <div id="modalStats"></div>
      <div class="seg-group">
        <button id="tabDiff" class="seg-btn active" type="button">差异对比 (Diff)</button>
        <button id="tabFull" class="seg-btn" type="button">完整 Markdown</button>
      </div>
    </div>
    <div id="modalBody" class="modal-body"></div>
    <div class="modal-foot">
      <div id="modalFootNote" style="font-size:12px;color:var(--text-muted);"></div>
      <div style="display:flex;gap:8px;">
        <button id="btnCopyMd" class="btn" type="button">复制 Markdown</button>
        <button id="btnConfirmSave" class="btn btn-primary" type="button">确认写入 AGENTS.md</button>
      </div>
    </div>
  </div>
</div>

<div id="toast" class="toast"></div>

<script id="initial-data" type="application/json">__INITIAL_DATA_JSON__</script>
<script>
(() => {
  "use strict";

  const initialPayload = JSON.parse(document.getElementById("initial-data").textContent);
  const isServer = location.protocol === "http:" || location.protocol === "https:";

  const FULLWIDTH_MAP = {
    "，": ", ", "。": ". ", "：": ": ", "；": "; ", "、": ", ",
    "！": "! ", "？": "? ", "（": " (", "）": ") ", "【": "[", "】": "]",
    "“": '"', "”": '"', "‘": "'", "’": "'", "…": "...", "—": "-", "－": "-", "\u3000": " "
  };
  const CODE_TOKEN_RE = /(```[\s\S]*?```|`+[^`]*?`+)/g;

  const state = {
    baselineDoc: deepClone(initialPayload.doc),
    baselineRaw: initialPayload.raw,
    doc: deepClone(initialPayload.doc),
    mode: "read",
    search: "",
    activeEditKey: null,
    collapsedSections: new Set(),
    modalTab: "diff",
    previewResult: null,
  };

  function deepClone(obj) {
    return JSON.parse(JSON.stringify(obj));
  }

  function escapeHtml(str) {
    return String(str)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;");
  }

  function escapeRegExp(str) {
    return str.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
  }

  function countFullwidthOutsideCode(text) {
    let count = 0;
    const parts = String(text || "").split(CODE_TOKEN_RE);
    for (const part of parts) {
      if (!part || part.startsWith("`")) continue;
      for (const ch of part) {
        if (Object.prototype.hasOwnProperty.call(FULLWIDTH_MAP, ch)) count++;
      }
    }
    return count;
  }

  function sanitizeTextClient(text) {
    const parts = String(text || "").split(CODE_TOKEN_RE).filter((p) => p.length > 0);
    let total = 0;
    const lastPartIdx = parts.length - 1;
    const rebuilt = parts.map((part, pIdx) => {
      if (part.startsWith("`")) return part;
      let hasFw = false;
      for (const ch of part) {
        if (Object.prototype.hasOwnProperty.call(FULLWIDTH_MAP, ch)) {
          hasFw = true;
          break;
        }
      }
      if (!hasFw) return part;
      let out = "";
      for (const ch of part) {
        if (Object.prototype.hasOwnProperty.call(FULLWIDTH_MAP, ch)) {
          out += FULLWIDTH_MAP[ch];
          total++;
        } else {
          out += ch;
        }
      }
      const lines = out.split("\n");
      const lastLineIdx = lines.length - 1;
      return lines.map((line, lIdx) => {
        const leadingLen = line.length - line.replace(/^ +/, "").length;
        const leading = line.slice(0, leadingLen);
        let body = line.slice(leadingLen);
        body = body.replace(/ {2,}/g, " ");
        body = body.replace(/\(\s+/g, "(");
        body = body.replace(/\s+\)/g, ")");
        body = body.replace(/\s+([,.;:!?])/g, "$1");
        if (lIdx < lastLineIdx || pIdx === lastPartIdx) {
          body = body.replace(/ +$/g, "");
        }
        return leading + body;
      }).join("\n");
    });
    return { text: rebuilt.join(""), count: total };
  }

  function sanitizeDocClient(doc) {
    const cloned = deepClone(doc);
    let total = 0;
    let r = sanitizeTextClient((cloned.title || "").trim());
    cloned.title = r.text; total += r.count;

    r = sanitizeTextClient((cloned.callout || "").trim());
    cloned.callout = r.text; total += r.count;

    cloned.sections = (cloned.sections || []).map((sec) => {
      const hr = sanitizeTextClient((sec.heading || "").trim());
      total += hr.count;
      const blocks = [];
      for (const blk of (sec.blocks || [])) {
        if (blk.type === "paragraph") {
          const pr = sanitizeTextClient((blk.text || "").trim());
          total += pr.count;
          if (pr.text) blocks.push({ type: "paragraph", text: pr.text });
        } else if (blk.type === "list") {
          const items = [];
          for (const item of (blk.items || [])) {
            const ir = sanitizeTextClient((item.text || "").trim());
            total += ir.count;
            const children = [];
            for (const ch of (item.children || [])) {
              const cr = sanitizeTextClient((ch.text || "").trim());
              total += cr.count;
              if (cr.text) children.push({ text: cr.text });
            }
            if (ir.text || children.length) items.push({ text: ir.text, children });
          }
          if (items.length) blocks.push({ type: "list", ordered: !!blk.ordered, items });
        } else if (blk.type === "raw") {
          const rr = sanitizeTextClient((blk.text || "").replace(/\n+$/, ""));
          total += rr.count;
          if (rr.text.trim()) blocks.push({ type: "raw", text: rr.text });
        }
      }
      return { heading: hr.text, blocks };
    });
    return { doc: cloned, count: total };
  }

  function renderMarkdownClient(doc) {
    const parts = [];
    const title = (doc.title || "").trim() || "AGENTS.md";
    parts.push("# " + title);
    const callout = (doc.callout || "").trim();
    if (callout) {
      parts.push(callout.split("\n").map((l) => "> " + l).join("\n"));
    }
    for (const sec of (doc.sections || [])) {
      const heading = (sec.heading || "").trim();
      if (!heading) continue;
      parts.push("## " + heading);
      for (const blk of (sec.blocks || [])) {
        if (blk.type === "paragraph") {
          const text = (blk.text || "").trim();
          if (text) parts.push(text);
        } else if (blk.type === "list") {
          const ordered = !!blk.ordered;
          const subPrefix = ordered ? "   - " : "  - ";
          const lines = [];
          (blk.items || []).forEach((item, idx) => {
            const prefix = ordered ? (idx + 1) + ". " : "- ";
            lines.push(prefix + (item.text || "").trim());
            for (const ch of (item.children || [])) {
              const ct = (ch.text || "").trim();
              if (ct) lines.push(subPrefix + ct);
            }
          });
          if (lines.length) parts.push(lines.join("\n"));
        } else if (blk.type === "raw") {
          const rt = (blk.text || "").replace(/\n+$/, "");
          if (rt.trim()) parts.push(rt);
        }
      }
    }
    return parts.join("\n\n") + "\n";
  }

  function buildClientDiff(oldText, newText) {
    const a = oldText.split("\n");
    const b = newText.split("\n");
    const rows = [];
    let added = 0, removed = 0;
    const maxLen = Math.max(a.length, b.length);
    for (let i = 0; i < maxLen; i++) {
      const l1 = i < a.length ? a[i] : undefined;
      const l2 = i < b.length ? b[i] : undefined;
      if (l1 === l2) {
        if (l1 !== undefined) rows.push({ kind: "ctx", text: " " + l1 });
      } else {
        if (l1 !== undefined) { removed++; rows.push({ kind: "del", text: "-" + l1 }); }
        if (l2 !== undefined) { added++; rows.push({ kind: "add", text: "+" + l2 }); }
      }
    }
    return { changed: oldText !== newText, added, removed, rows };
  }

  function getSectionTone(heading) {
    if (/硬规则|红线|禁/.test(heading)) return { tone: "red", label: "红线" };
    if (/权限|看板/.test(heading)) return { tone: "amber", label: "权限门" };
    if (/书写|规范|格式/.test(heading)) return { tone: "blue", label: "规范" };
    return { tone: "teal", label: "约定" };
  }

  function countSectionRules(sec) {
    let n = 0;
    for (const blk of (sec.blocks || [])) {
      if (blk.type === "list") n += (blk.items || []).length;
      else n += 1;
    }
    return n;
  }

  function isDirty() {
    return JSON.stringify(state.doc) !== JSON.stringify(state.baselineDoc);
  }

  function highlightText(htmlSafe, query) {
    if (!query) return htmlSafe;
    const re = new RegExp(escapeRegExp(query), "gi");
    return htmlSafe.replace(re, (m) => '<mark class="hit">' + m + "</mark>");
  }

  function renderRichInline(text) {
    const query = state.search.trim();
    const parts = String(text || "").split(/(`[^`]+`)/g);
    return parts.map((part) => {
      if (part.startsWith("`") && part.endsWith("`") && part.length >= 2) {
        const inner = escapeHtml(part.slice(1, -1));
        return '<code class="inline-code">' + highlightText(inner, query) + "</code>";
      }
      const safe = escapeHtml(part);
      return highlightText(safe, query);
    }).join("");
  }

  function renderRuleText(text) {
    const str = String(text || "");
    const permMatch = str.match(/^`(YES|ASK|NO)`:\s*(.*)$/);
    if (permMatch) {
      return '<span class="perm-badge perm-' + permMatch[1] + '">' + permMatch[1] + "</span>" + renderRichInline(permMatch[2]);
    }
    const kvMatch = str.match(/^([^:`\n]{1,18}):\s+(.*)$/);
    if (kvMatch) {
      return '<span class="rule-prefix">' + renderRichInline(kvMatch[1]) + ":</span>" + renderRichInline(kvMatch[2]);
    }
    return renderRichInline(str);
  }

  function matchesSearch(text) {
    const q = state.search.trim().toLowerCase();
    if (!q) return true;
    return String(text || "").toLowerCase().includes(q);
  }

  function itemMatchesSearch(item) {
    if (matchesSearch(item.text)) return true;
    return (item.children || []).some((ch) => matchesSearch(ch.text));
  }

  function showToast(msg) {
    const el = document.getElementById("toast");
    el.textContent = msg;
    el.classList.add("show");
    clearTimeout(showToast._timer);
    showToast._timer = setTimeout(() => el.classList.remove("show"), 2600);
  }

  function updateHeaderStatus() {
    const modePill = document.getElementById("modePill");
    if (isServer) {
      modePill.className = "pill pill-live";
      modePill.innerHTML = '<span class="dot"></span>本地服务已连接';
    } else {
      modePill.className = "pill pill-offline";
      modePill.innerHTML = '<span class="dot"></span>离线浏览模式';
    }

    const dirty = isDirty();
    document.getElementById("dirtyPill").style.display = dirty ? "inline-flex" : "none";
    document.getElementById("btnReset").disabled = !dirty;

    const btnSave = document.getElementById("btnSave");
    btnSave.textContent = isServer ? "预览差异并保存 (Ctrl+S)" : "预览并复制 Markdown (Ctrl+S)";

    document.getElementById("btnReadMode").classList.toggle("active", state.mode === "read");
    document.getElementById("btnEditMode").classList.toggle("active", state.mode === "edit");
    document.getElementById("btnAddSectionSide").style.display = state.mode === "edit" ? "inline-flex" : "none";
    document.getElementById("editTip").textContent =
      state.mode === "edit"
        ? "编辑模式: 点击文字直接修改, 按 Ctrl+S 预览并保存."
        : "阅读模式: 双击任意条目可快速进入编辑.";
  }

  function makeInlineEditor({ value, multiline = true, mono = false, onCommit, onCancel }) {
    const wrap = document.createElement("div");
    wrap.className = "editor-box";

    const field = document.createElement(multiline ? "textarea" : "input");
    field.className = multiline ? ("inline-textarea" + (mono ? " mono" : "")) : "inline-input";
    if (!multiline) field.type = "text";
    field.value = value;
    if (multiline) {
      field.rows = Math.max(2, Math.min(10, value.split("\n").length + 1));
    }

    const meta = document.createElement("div");
    meta.className = "editor-meta";
    const hint = document.createElement("span");
    const btns = document.createElement("div");
    btns.style.display = "flex";
    btns.style.gap = "6px";

    const btnDone = document.createElement("button");
    btnDone.type = "button";
    btnDone.className = "btn btn-sm btn-primary";
    btnDone.textContent = "完成";

    const btnCancel = document.createElement("button");
    btnCancel.type = "button";
    btnCancel.className = "btn btn-sm";
    btnCancel.textContent = "取消";

    btns.append(btnCancel, btnDone);
    meta.append(hint, btns);
    wrap.append(field, meta);

    function refreshHint() {
      const fw = countFullwidthOutsideCode(field.value);
      if (fw > 0) {
        hint.className = "fw-hint";
        hint.textContent = "检测到 " + fw + " 处全角标点 (保存时自动转 ASCII, 反引号内原样保留)";
      } else {
        hint.className = "fw-ok";
        hint.textContent = multiline ? "Ctrl+Enter 完成, Esc 取消" : "Enter 完成, Esc 取消";
      }
    }

    field.addEventListener("input", refreshHint);
    field.addEventListener("keydown", (e) => {
      if (e.key === "Escape") {
        e.preventDefault();
        onCancel();
      } else if (e.key === "Enter" && (!multiline || e.ctrlKey)) {
        e.preventDefault();
        onCommit(field.value);
      }
    });
    btnDone.addEventListener("click", () => onCommit(field.value));
    btnCancel.addEventListener("click", () => onCancel());

    refreshHint();
    requestAnimationFrame(() => {
      field.focus();
      if (multiline) field.setSelectionRange(field.value.length, field.value.length);
    });
    return wrap;
  }

  function renderToc() {
    const toc = document.getElementById("tocList");
    toc.innerHTML = "";
    let totalRules = 0;

    state.doc.sections.forEach((sec, idx) => {
      const count = countSectionRules(sec);
      totalRules += count;
      const { tone } = getSectionTone(sec.heading);
      const a = document.createElement("a");
      a.className = "toc-item";
      a.href = "#sec-" + idx;
      const colorVar =
        tone === "red" ? "var(--red)" :
        tone === "amber" ? "var(--amber)" :
        tone === "blue" ? "var(--accent)" : "var(--teal)";
      a.innerHTML =
        '<span class="toc-dot" style="background:' + colorVar + '"></span>' +
        '<span class="toc-label">' + escapeHtml(sec.heading || "未命名章节") + "</span>" +
        '<span class="toc-count">' + count + "</span>";
      a.addEventListener("click", (e) => {
        e.preventDefault();
        const target = document.getElementById("sec-" + idx);
        if (target) target.scrollIntoView({ behavior: "smooth", block: "start" });
      });
      toc.appendChild(a);
    });

    document.getElementById("totalRulesBadge").textContent = totalRules + " 条";
  }

  function moveInArray(arr, from, to) {
    if (to < 0 || to >= arr.length) return;
    const [el] = arr.splice(from, 1);
    arr.splice(to, 0, el);
  }

  function renderHero(container) {
    const card = document.createElement("section");
    card.className = "hero-card";

    if (state.activeEditKey === "hero-title") {
      card.appendChild(makeInlineEditor({
        value: state.doc.title,
        multiline: false,
        onCommit: (val) => {
          state.doc.title = val.trim() || "AGENTS.md";
          state.activeEditKey = null;
          render();
        },
        onCancel: () => { state.activeEditKey = null; render(); }
      }));
    } else {
      const row = document.createElement("div");
      row.className = "hero-title-row";
      const h1 = document.createElement("h1");
      h1.className = "hero-h1";
      h1.innerHTML = renderRichInline(state.doc.title);
      row.appendChild(h1);
      if (state.mode === "edit") {
        const btn = document.createElement("button");
        btn.type = "button";
        btn.className = "btn btn-sm";
        btn.textContent = "改标题";
        btn.addEventListener("click", () => { state.activeEditKey = "hero-title"; render(); });
        row.appendChild(btn);
      }
      card.appendChild(row);
    }

    if (state.activeEditKey === "hero-callout") {
      const wrap = document.createElement("div");
      wrap.style.marginTop = "12px";
      wrap.appendChild(makeInlineEditor({
        value: state.doc.callout,
        multiline: true,
        onCommit: (val) => {
          state.doc.callout = val.trim();
          state.activeEditKey = null;
          render();
        },
        onCancel: () => { state.activeEditKey = null; render(); }
      }));
      card.appendChild(wrap);
    } else if (state.doc.callout || state.mode === "edit") {
      const callout = document.createElement("div");
      callout.className = "hero-callout";
      callout.style.display = "flex";
      callout.style.justifyContent = "space-between";
      callout.style.alignItems = "flex-start";
      callout.style.gap = "10px";

      const txt = document.createElement("div");
      txt.innerHTML = state.doc.callout ? renderRichInline(state.doc.callout) : '<span style="opacity:0.7;">(无置顶提示, 点击可添加)</span>';
      callout.appendChild(txt);

      if (state.mode === "edit") {
        const btn = document.createElement("button");
        btn.type = "button";
        btn.className = "btn btn-sm";
        btn.textContent = "编辑";
        btn.addEventListener("click", () => { state.activeEditKey = "hero-callout"; render(); });
        callout.appendChild(btn);
      } else {
        callout.addEventListener("dblclick", () => { state.activeEditKey = "hero-callout"; render(); });
      }
      card.appendChild(callout);
    }

    container.appendChild(card);
  }

  function renderContent() {
    const content = document.getElementById("content");
    content.innerHTML = "";
    renderHero(content);

    const query = state.search.trim();
    let visibleSectionCount = 0;

    state.doc.sections.forEach((sec, sIdx) => {
      const headingMatches = matchesSearch(sec.heading);
      const hasBlockMatch = (sec.blocks || []).some((blk) => {
        if (blk.type === "list") return (blk.items || []).some(itemMatchesSearch);
        return matchesSearch(blk.text);
      });
      if (query && !headingMatches && !hasBlockMatch) return;
      visibleSectionCount++;

      const { tone, label } = getSectionTone(sec.heading);
      const card = document.createElement("section");
      card.className = "section-card" + (state.collapsedSections.has(sIdx) ? " collapsed" : "");
      card.id = "sec-" + sIdx;
      card.dataset.tone = tone;

      const header = document.createElement("div");
      header.className = "section-header";

      const headLeft = document.createElement("div");
      headLeft.className = "section-head-left";

      const secEditKey = "sec-" + sIdx + "-heading";
      if (state.activeEditKey === secEditKey) {
        headLeft.appendChild(makeInlineEditor({
          value: sec.heading,
          multiline: false,
          onCommit: (val) => {
            if (val.trim()) sec.heading = val.trim();
            state.activeEditKey = null;
            render();
          },
          onCancel: () => { state.activeEditKey = null; render(); }
        }));
      } else {
        const tag = document.createElement("span");
        tag.className = "section-tag tone-" + tone;
        tag.textContent = label;
        const h2 = document.createElement("h2");
        h2.className = "section-heading";
        h2.innerHTML = renderRichInline(sec.heading);
        h2.addEventListener("dblclick", () => { state.activeEditKey = secEditKey; render(); });
        headLeft.append(tag, h2);
      }

      const controls = document.createElement("div");
      controls.className = "section-controls";

      if (state.mode === "edit") {
        const btnRename = document.createElement("button");
        btnRename.type = "button";
        btnRename.className = "btn btn-sm";
        btnRename.textContent = "改名";
        btnRename.addEventListener("click", () => { state.activeEditKey = secEditKey; render(); });

        const btnUp = document.createElement("button");
        btnUp.type = "button";
        btnUp.className = "btn btn-icon";
        btnUp.textContent = "↑";
        btnUp.title = "上移章节";
        btnUp.disabled = sIdx === 0;
        btnUp.addEventListener("click", () => { moveInArray(state.doc.sections, sIdx, sIdx - 1); render(); });

        const btnDown = document.createElement("button");
        btnDown.type = "button";
        btnDown.className = "btn btn-icon";
        btnDown.textContent = "↓";
        btnDown.title = "下移章节";
        btnDown.disabled = sIdx === state.doc.sections.length - 1;
        btnDown.addEventListener("click", () => { moveInArray(state.doc.sections, sIdx, sIdx + 1); render(); });

        const btnDel = document.createElement("button");
        btnDel.type = "button";
        btnDel.className = "btn btn-sm btn-danger";
        btnDel.textContent = "删章节";
        btnDel.addEventListener("click", () => {
          if (confirm("确认删除整个章节「" + sec.heading + "」吗? (未保存前可随时撤销)")) {
            state.doc.sections.splice(sIdx, 1);
            render();
          }
        });
        controls.append(btnRename, btnUp, btnDown, btnDel);
      }

      const btnCollapse = document.createElement("button");
      btnCollapse.type = "button";
      btnCollapse.className = "btn btn-sm";
      btnCollapse.textContent = state.collapsedSections.has(sIdx) ? "展开" : "折叠";
      btnCollapse.addEventListener("click", () => {
        if (state.collapsedSections.has(sIdx)) state.collapsedSections.delete(sIdx);
        else state.collapsedSections.add(sIdx);
        render();
      });
      controls.appendChild(btnCollapse);

      header.append(headLeft, controls);
      card.appendChild(header);

      const body = document.createElement("div");
      body.className = "section-body";

      (sec.blocks || []).forEach((blk, bIdx) => {
        if (blk.type === "paragraph") {
          if (query && !headingMatches && !matchesSearch(blk.text)) return;
          const pKey = `s${sIdx}-b${bIdx}-para`;
          const box = document.createElement("div");
          box.className = "para-block";
          if (state.activeEditKey === pKey) {
            box.appendChild(makeInlineEditor({
              value: blk.text,
              multiline: true,
              onCommit: (val) => {
                if (val.trim()) blk.text = val.trim();
                else sec.blocks.splice(bIdx, 1);
                state.activeEditKey = null;
                render();
              },
              onCancel: () => { state.activeEditKey = null; render(); }
            }));
          } else {
            const row = document.createElement("div");
            row.className = "rule-row";
            const main = document.createElement("div");
            main.className = "rule-main para-text";
            main.innerHTML = renderRuleText(blk.text);
            main.addEventListener("dblclick", () => { state.activeEditKey = pKey; render(); });
            row.appendChild(main);

            if (state.mode === "edit") {
              const actions = document.createElement("div");
              actions.className = "rule-actions";
              const bEdit = document.createElement("button");
              bEdit.type = "button"; bEdit.className = "btn btn-sm"; bEdit.textContent = "编辑";
              bEdit.addEventListener("click", () => { state.activeEditKey = pKey; render(); });
              const bDel = document.createElement("button");
              bDel.type = "button"; bDel.className = "btn btn-sm btn-danger"; bDel.textContent = "删";
              bDel.addEventListener("click", () => { sec.blocks.splice(bIdx, 1); render(); });
              actions.append(bEdit, bDel);
              row.appendChild(actions);
            }
            box.appendChild(row);
          }
          body.appendChild(box);
          return;
        }

        if (blk.type === "raw") {
          if (query && !headingMatches && !matchesSearch(blk.text)) return;
          const rKey = `s${sIdx}-b${bIdx}-raw`;
          const box = document.createElement("div");
          box.className = "raw-block";
          if (state.activeEditKey === rKey) {
            box.appendChild(makeInlineEditor({
              value: blk.text,
              multiline: true,
              mono: true,
              onCommit: (val) => {
                if (val.trim()) blk.text = val.replace(/\n+$/, "");
                else sec.blocks.splice(bIdx, 1);
                state.activeEditKey = null;
                render();
              },
              onCancel: () => { state.activeEditKey = null; render(); }
            }));
          } else {
            box.textContent = blk.text;
            box.addEventListener("dblclick", () => { state.activeEditKey = rKey; render(); });
          }
          body.appendChild(box);
          return;
        }

        if (blk.type === "list") {
          const listWrap = document.createElement("div");
          listWrap.className = "list-block";

          if (state.mode === "edit") {
            const tb = document.createElement("div");
            tb.className = "list-toolbar";
            const lbl = document.createElement("span");
            lbl.className = "list-kind-label";
            lbl.textContent = blk.ordered ? "有序规则列表 (自动编号)" : "无序条款列表";
            const toggleBtn = document.createElement("button");
            toggleBtn.type = "button";
            toggleBtn.className = "btn btn-sm";
            toggleBtn.textContent = blk.ordered ? "切为无序 (-)" : "切为有序 (1. 2.)";
            toggleBtn.addEventListener("click", () => { blk.ordered = !blk.ordered; render(); });
            tb.append(lbl, toggleBtn);
            listWrap.appendChild(tb);
          }

          (blk.items || []).forEach((item, iIdx) => {
            if (query && !headingMatches && !itemMatchesSearch(item)) return;
            const iKey = `s${sIdx}-b${bIdx}-i${iIdx}`;
            const itemCard = document.createElement("div");
            itemCard.className = "rule-item";

            const row = document.createElement("div");
            row.className = "rule-row";

            const marker = document.createElement("div");
            marker.className = "rule-marker";
            if (blk.ordered) {
              marker.innerHTML = '<span class="marker-num">' + (iIdx + 1) + "</span>";
            } else {
              marker.innerHTML = '<span class="marker-dot"></span>';
            }

            const main = document.createElement("div");
            main.className = "rule-main";

            if (state.activeEditKey === iKey) {
              main.appendChild(makeInlineEditor({
                value: item.text,
                multiline: true,
                onCommit: (val) => {
                  const trimmed = val.trim();
                  if (trimmed) item.text = trimmed;
                  else if (!(item.children && item.children.length)) blk.items.splice(iIdx, 1);
                  state.activeEditKey = null;
                  render();
                },
                onCancel: () => { state.activeEditKey = null; render(); }
              }));
            } else {
              main.innerHTML = renderRuleText(item.text);
              main.addEventListener("dblclick", () => { state.activeEditKey = iKey; render(); });
            }

            row.append(marker, main);

            if (state.mode === "edit" && state.activeEditKey !== iKey) {
              const actions = document.createElement("div");
              actions.className = "rule-actions";

              const bEdit = document.createElement("button");
              bEdit.type = "button"; bEdit.className = "btn btn-sm"; bEdit.textContent = "编辑";
              bEdit.addEventListener("click", () => { state.activeEditKey = iKey; render(); });

              const bSub = document.createElement("button");
              bSub.type = "button"; bSub.className = "btn btn-sm"; bSub.textContent = "+子条";
              bSub.addEventListener("click", () => {
                item.children = item.children || [];
                item.children.push({ text: "" });
                state.activeEditKey = `s${sIdx}-b${bIdx}-i${iIdx}-c${item.children.length - 1}`;
                render();
              });

              const bUp = document.createElement("button");
              bUp.type = "button"; bUp.className = "btn btn-icon"; bUp.textContent = "↑";
              bUp.disabled = iIdx === 0;
              bUp.addEventListener("click", () => { moveInArray(blk.items, iIdx, iIdx - 1); render(); });

              const bDown = document.createElement("button");
              bDown.type = "button"; bDown.className = "btn btn-icon"; bDown.textContent = "↓";
              bDown.disabled = iIdx === blk.items.length - 1;
              bDown.addEventListener("click", () => { moveInArray(blk.items, iIdx, iIdx + 1); render(); });

              const bDel = document.createElement("button");
              bDel.type = "button"; bDel.className = "btn btn-sm btn-danger"; bDel.textContent = "删";
              bDel.addEventListener("click", () => {
                if (tone === "red" && !confirm("这是一条红线硬规则, 确认删除吗?")) return;
                blk.items.splice(iIdx, 1);
                if (blk.items.length === 0) sec.blocks.splice(bIdx, 1);
                render();
              });

              actions.append(bEdit, bSub, bUp, bDown, bDel);
              row.appendChild(actions);
            }

            itemCard.appendChild(row);

            if (item.children && item.children.length) {
              const subList = document.createElement("div");
              subList.className = "sub-list";
              item.children.forEach((child, cIdx) => {
                const cKey = `s${sIdx}-b${bIdx}-i${iIdx}-c${cIdx}`;
                const subRow = document.createElement("div");
                subRow.className = "sub-item";

                const dot = document.createElement("span");
                dot.className = "sub-dot";

                const subMain = document.createElement("div");
                subMain.className = "rule-main";

                if (state.activeEditKey === cKey) {
                  subMain.appendChild(makeInlineEditor({
                    value: child.text,
                    multiline: true,
                    onCommit: (val) => {
                      const trimmed = val.trim();
                      if (trimmed) child.text = trimmed;
                      else item.children.splice(cIdx, 1);
                      state.activeEditKey = null;
                      render();
                    },
                    onCancel: () => {
                      if (!child.text.trim()) item.children.splice(cIdx, 1);
                      state.activeEditKey = null;
                      render();
                    }
                  }));
                } else {
                  subMain.innerHTML = renderRuleText(child.text);
                  subMain.addEventListener("dblclick", () => { state.activeEditKey = cKey; render(); });
                }

                subRow.append(dot, subMain);

                if (state.mode === "edit" && state.activeEditKey !== cKey) {
                  const subAct = document.createElement("div");
                  subAct.className = "rule-actions";

                  const bCEdit = document.createElement("button");
                  bCEdit.type = "button"; bCEdit.className = "btn btn-sm"; bCEdit.textContent = "改";
                  bCEdit.addEventListener("click", () => { state.activeEditKey = cKey; render(); });

                  const bCUp = document.createElement("button");
                  bCUp.type = "button"; bCUp.className = "btn btn-icon"; bCUp.textContent = "↑";
                  bCUp.disabled = cIdx === 0;
                  bCUp.addEventListener("click", () => { moveInArray(item.children, cIdx, cIdx - 1); render(); });

                  const bCDown = document.createElement("button");
                  bCDown.type = "button"; bCDown.className = "btn btn-icon"; bCDown.textContent = "↓";
                  bCDown.disabled = cIdx === item.children.length - 1;
                  bCDown.addEventListener("click", () => { moveInArray(item.children, cIdx, cIdx + 1); render(); });

                  const bCDel = document.createElement("button");
                  bCDel.type = "button"; bCDel.className = "btn btn-sm btn-danger"; bCDel.textContent = "删";
                  bCDel.addEventListener("click", () => { item.children.splice(cIdx, 1); render(); });

                  subAct.append(bCEdit, bCUp, bCDown, bCDel);
                  subRow.appendChild(subAct);
                }

                subList.appendChild(subRow);
              });
              itemCard.appendChild(subList);
            }

            listWrap.appendChild(itemCard);
          });

          if (state.mode === "edit") {
            const addItemBtn = document.createElement("button");
            addItemBtn.type = "button";
            addItemBtn.className = "btn btn-sm";
            addItemBtn.style.alignSelf = "flex-start";
            addItemBtn.textContent = "+ 新增规则条";
            addItemBtn.addEventListener("click", () => {
              blk.items.push({ text: "", children: [] });
              state.activeEditKey = `s${sIdx}-b${bIdx}-i${blk.items.length - 1}`;
              render();
            });
            listWrap.appendChild(addItemBtn);
          }

          body.appendChild(listWrap);
        }
      });

      if (state.mode === "edit") {
        const addBar = document.createElement("div");
        addBar.className = "add-bar";

        const hasList = (sec.blocks || []).some((b) => b.type === "list");
        if (!hasList) {
          const bAddList = document.createElement("button");
          bAddList.type = "button";
          bAddList.className = "btn btn-sm";
          bAddList.textContent = "+ 新增规则列表";
          bAddList.addEventListener("click", () => {
            sec.blocks.push({ type: "list", ordered: true, items: [{ text: "", children: [] }] });
            state.activeEditKey = `s${sIdx}-b${sec.blocks.length - 1}-i0`;
            render();
          });
          addBar.appendChild(bAddList);
        }

        const bAddPara = document.createElement("button");
        bAddPara.type = "button";
        bAddPara.className = "btn btn-sm";
        bAddPara.textContent = "+ 新增说明段落";
        bAddPara.addEventListener("click", () => {
          sec.blocks.push({ type: "paragraph", text: "" });
          state.activeEditKey = `s${sIdx}-b${sec.blocks.length - 1}-para`;
          render();
        });
        addBar.appendChild(bAddPara);
        body.appendChild(addBar);
      }

      card.appendChild(body);
      content.appendChild(card);
    });

    if (query && visibleSectionCount === 0) {
      const empty = document.createElement("div");
      empty.className = "empty-state";
      empty.textContent = "没有匹配「" + query + "」的规则条目.";
      content.appendChild(empty);
    }
  }

  function render() {
    updateHeaderStatus();
    renderToc();
    renderContent();
  }

  function renderModalBody() {
    const res = state.previewResult;
    if (!res) return;

    const statsEl = document.getElementById("modalStats");
    const bodyEl = document.getElementById("modalBody");
    const footNote = document.getElementById("modalFootNote");
    const btnConfirm = document.getElementById("btnConfirmSave");

    document.getElementById("tabDiff").classList.toggle("active", state.modalTab === "diff");
    document.getElementById("tabFull").classList.toggle("active", state.modalTab === "full");

    const parts = [];
    if (res.diff.changed) {
      parts.push('<strong style="color:var(--green-text)">+' + res.diff.added + " 行</strong>");
      parts.push('<strong style="color:var(--red-text)">-' + res.diff.removed + " 行</strong>");
    } else {
      parts.push("<strong>无内容变更</strong>");
    }
    if (res.cleanedCount > 0) {
      parts.push('<span class="fw-hint">已自动转义 ' + res.cleanedCount + " 处全角标点为 ASCII</span>");
    }
    statsEl.innerHTML = parts.join(" &nbsp;·&nbsp; ");

    if (state.modalTab === "diff") {
      if (!res.diff.changed) {
        bodyEl.innerHTML = '<div class="empty-state">当前规则与磁盘上的 <code>AGENTS.md</code> 完全一致, 无需写入.</div>';
      } else {
        const box = document.createElement("div");
        box.className = "diff-box";
        for (const row of res.diff.rows) {
          const div = document.createElement("div");
          div.className = "diff-line diff-" + row.kind;
          div.textContent = row.text;
          box.appendChild(div);
        }
        bodyEl.innerHTML = "";
        bodyEl.appendChild(box);
      }
    } else {
      const pre = document.createElement("pre");
      pre.className = "md-preview";
      pre.textContent = res.markdown;
      bodyEl.innerHTML = "";
      bodyEl.appendChild(pre);
    }

    if (isServer) {
      btnConfirm.style.display = "inline-flex";
      btnConfirm.disabled = !res.diff.changed;
      footNote.textContent = "确认后直接写入仓库根 AGENTS.md 并刷新离线页面.";
    } else {
      btnConfirm.style.display = "none";
      footNote.textContent = "当前为离线浏览模式: 可复制 Markdown, 或双击 OpenRulesBoard.bat 启用直写.";
    }
  }

  async function openSavePreview() {
    if (state.activeEditKey) {
      showToast("请先点击「完成」结束当前行内编辑");
      return;
    }
    try {
      if (isServer) {
        const resp = await fetch("/api/preview", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ doc: state.doc }),
        });
        if (!resp.ok) throw new Error("HTTP " + resp.status);
        state.previewResult = await resp.json();
      } else {
        const { doc: cleanDoc, count } = sanitizeDocClient(state.doc);
        const md = renderMarkdownClient(cleanDoc);
        state.previewResult = {
          markdown: md,
          sanitizedDoc: cleanDoc,
          cleanedCount: count,
          diff: buildClientDiff(state.baselineRaw, md),
        };
      }
      state.modalTab = "diff";
      renderModalBody();
      document.getElementById("saveModal").classList.add("open");
    } catch (err) {
      showToast("生成差异失败: " + err.message);
    }
  }

  function closeSaveModal() {
    document.getElementById("saveModal").classList.remove("open");
  }

  async function confirmSave() {
    if (!isServer || !state.previewResult || !state.previewResult.diff.changed) return;
    const btn = document.getElementById("btnConfirmSave");
    btn.disabled = true;
    try {
      const resp = await fetch("/api/save", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ doc: state.doc }),
      });
      if (!resp.ok) throw new Error("HTTP " + resp.status);
      const saved = await resp.json();
      state.doc = deepClone(saved.doc);
      state.baselineDoc = deepClone(saved.doc);
      state.baselineRaw = saved.markdown;
      closeSaveModal();
      render();
      showToast(
        saved.cleanedCount > 0
          ? "已写入 AGENTS.md (同时自动转义 " + saved.cleanedCount + " 处全角标点)"
          : "已写入 AGENTS.md"
      );
    } catch (err) {
      showToast("写入失败: " + err.message);
      btn.disabled = false;
    }
  }

  function applyTheme(theme) {
    document.documentElement.setAttribute("data-theme", theme);
    document.getElementById("btnTheme").textContent = theme === "dark" ? "浅色" : "深色";
    try { localStorage.setItem("cst_rules_theme", theme); } catch (_) {}
  }

  // 事件绑定
  document.getElementById("btnReadMode").addEventListener("click", () => {
    state.mode = "read";
    state.activeEditKey = null;
    render();
  });
  document.getElementById("btnEditMode").addEventListener("click", () => {
    state.mode = "edit";
    render();
  });
  document.getElementById("btnTheme").addEventListener("click", () => {
    const cur = document.documentElement.getAttribute("data-theme") || "light";
    applyTheme(cur === "dark" ? "light" : "dark");
  });
  document.getElementById("btnReset").addEventListener("click", () => {
    if (!isDirty()) return;
    if (!confirm("确认放弃所有未保存修改并恢复为当前磁盘版本?")) return;
    state.doc = deepClone(state.baselineDoc);
    state.activeEditKey = null;
    render();
    showToast("已撤销全部未保存修改");
  });
  document.getElementById("btnSave").addEventListener("click", openSavePreview);
  document.getElementById("btnCloseModal").addEventListener("click", closeSaveModal);
  document.getElementById("btnConfirmSave").addEventListener("click", confirmSave);
  document.getElementById("tabDiff").addEventListener("click", () => { state.modalTab = "diff"; renderModalBody(); });
  document.getElementById("tabFull").addEventListener("click", () => { state.modalTab = "full"; renderModalBody(); });
  document.getElementById("btnCopyMd").addEventListener("click", async () => {
    if (!state.previewResult) return;
    try {
      await navigator.clipboard.writeText(state.previewResult.markdown);
      showToast("已复制完整 Markdown 到剪贴板");
    } catch (_) {
      showToast("复制失败, 请切换到「完整 Markdown」手动全选复制");
    }
  });
  document.getElementById("btnAddSectionSide").addEventListener("click", () => {
    const name = prompt("请输入新章节标题:");
    if (!name || !name.trim()) return;
    state.doc.sections.push({
      heading: name.trim(),
      blocks: [{ type: "list", ordered: true, items: [{ text: "", children: [] }] }],
    });
    const newIdx = state.doc.sections.length - 1;
    state.activeEditKey = `s${newIdx}-b0-i0`;
    render();
    requestAnimationFrame(() => {
      const el = document.getElementById("sec-" + newIdx);
      if (el) el.scrollIntoView({ behavior: "smooth", block: "start" });
    });
  });

  const searchInput = document.getElementById("searchInput");
  const searchClear = document.getElementById("searchClear");
  searchInput.addEventListener("input", () => {
    state.search = searchInput.value;
    searchClear.classList.toggle("show", !!state.search);
    renderContent();
  });
  searchClear.addEventListener("click", () => {
    searchInput.value = "";
    state.search = "";
    searchClear.classList.remove("show");
    renderContent();
    searchInput.focus();
  });

  document.getElementById("saveModal").addEventListener("click", (e) => {
    if (e.target.id === "saveModal") closeSaveModal();
  });

  document.addEventListener("keydown", (e) => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "s") {
      e.preventDefault();
      if (document.getElementById("saveModal").classList.contains("open")) {
        confirmSave();
      } else {
        openSavePreview();
      }
      return;
    }
    if (e.key === "Escape" && document.getElementById("saveModal").classList.contains("open")) {
      e.preventDefault();
      closeSaveModal();
      return;
    }
    if (e.key === "/" && !["INPUT", "TEXTAREA"].includes(document.activeElement.tagName)) {
      e.preventDefault();
      searchInput.focus();
    }
  });

  window.addEventListener("beforeunload", (e) => {
    if (isDirty()) {
      e.preventDefault();
      e.returnValue = "";
    }
  });

  // 初始化主题与视图
  let savedTheme = "light";
  try { savedTheme = localStorage.getItem("cst_rules_theme") || "light"; } catch (_) {}
  applyTheme(savedTheme);
  render();
})();
</script>
</body>
</html>
"""


def build_html_text(doc: dict[str, Any], raw_text: str) -> str:
    """将当前规则数据内联注入单文件 HTML."""
    payload = json.dumps({"doc": doc, "raw": raw_text}, ensure_ascii=False)
    safe_payload = payload.replace("</", "<\\/")
    return HTML_TEMPLATE.replace("__INITIAL_DATA_JSON__", safe_payload)


def write_standalone_html(doc: dict[str, Any], raw_text: str) -> Path:
    """写出离线可读的单文件 RulesBoard.html."""
    html = build_html_text(doc, raw_text)
    with open(OUTPUT_HTML_PATH, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(html)
    return OUTPUT_HTML_PATH


class RulesBoardHandler(BaseHTTPRequestHandler):
    """本地规则工作台 HTTP 处理器, 仅绑定 127.0.0.1."""

    def log_message(self, format: str, *args: Any) -> None:
        return

    def _send_json(self, data: dict[str, Any], status: HTTPStatus = HTTPStatus.OK) -> None:
        body = json.dumps(data, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _send_html(self, html: str) -> None:
        body = html.encode("utf-8")
        self.send_response(HTTPStatus.OK)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _read_json_body(self) -> dict[str, Any]:
        length = int(self.headers.get("Content-Length", "0"))
        raw = self.rfile.read(length) if length > 0 else b"{}"
        return json.loads(raw.decode("utf-8"))

    def do_GET(self) -> None:
        path = self.path.split("?", 1)[0]
        if path in ("/", "/index.html"):
            raw_text, _ = read_agents_raw()
            doc = parse_agents_markdown(raw_text)
            self._send_html(build_html_text(doc, raw_text))
            return
        if path == "/api/ping":
            self._send_json({"ok": True, "app": "cst-rules-board"})
            return
        if path == "/api/doc":
            raw_text, _ = read_agents_raw()
            doc = parse_agents_markdown(raw_text)
            self._send_json({"doc": doc, "raw": raw_text})
            return
        self.send_error(HTTPStatus.NOT_FOUND)

    def do_POST(self) -> None:
        path = self.path.split("?", 1)[0]
        if path == "/api/preview":
            try:
                body = self._read_json_body()
                raw_text, _ = read_agents_raw()
                sanitized_doc, cleaned_count = sanitize_doc(body["doc"])
                rendered = render_agents_markdown(sanitized_doc)
                diff = build_diff_preview(raw_text, rendered)
                self._send_json(
                    {
                        "markdown": rendered,
                        "sanitizedDoc": sanitized_doc,
                        "cleanedCount": cleaned_count,
                        "diff": diff,
                    }
                )
            except Exception as exc:
                self._send_json({"error": str(exc)}, HTTPStatus.BAD_REQUEST)
            return

        if path == "/api/save":
            try:
                body = self._read_json_body()
                raw_text, orig_eol = read_agents_raw()
                sanitized_doc, cleaned_count = sanitize_doc(body["doc"])
                rendered = render_agents_markdown(sanitized_doc)
                diff = build_diff_preview(raw_text, rendered)
                if diff["changed"]:
                    to_write = rendered.replace("\n", orig_eol)
                    with open(AGENTS_PATH, "w", encoding="utf-8", newline="") as fh:
                        fh.write(to_write)
                write_standalone_html(sanitized_doc, rendered)
                self._send_json(
                    {
                        "ok": True,
                        "doc": sanitized_doc,
                        "markdown": rendered,
                        "cleanedCount": cleaned_count,
                        "diff": diff,
                    }
                )
            except Exception as exc:
                self._send_json({"error": str(exc)}, HTTPStatus.BAD_REQUEST)
            return

        self.send_error(HTTPStatus.NOT_FOUND)


def main() -> int:
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except (AttributeError, ValueError):
        pass

    parser = argparse.ArgumentParser(description="CleanSoftTissue AGENTS.md interactive rules board")
    parser.add_argument("--serve", action="store_true", help="start local server for live editing and saving")
    parser.add_argument("--port", type=int, default=DEFAULT_PORT, help="local server port (default 8766)")
    parser.add_argument("--no-open", action="store_true", help="do not open browser automatically")
    args = parser.parse_args()

    if not AGENTS_PATH.is_file():
        print("ERROR: AGENTS.md not found at %s" % AGENTS_PATH)
        return 1

    raw_text, _ = read_agents_raw()
    doc = parse_agents_markdown(raw_text)
    out_path = write_standalone_html(doc, raw_text)
    section_count = len(doc["sections"])
    item_count = sum(
        len(blk.get("items", [])) if blk.get("type") == "list" else 1
        for sec in doc["sections"]
        for blk in sec.get("blocks", [])
    )
    print(
        "GENERATED %s | sections=%d items=%d"
        % (out_path.relative_to(REPO_DIR).as_posix(), section_count, item_count)
    )

    if args.serve:
        url = "http://127.0.0.1:%d/" % args.port
        if is_server_running(args.port):
            print("ALREADY SERVING %s" % url)
            if not args.no_open:
                webbrowser.open(url)
            return 0
        print("SERVING %s (Ctrl+C to stop)" % url)
        server = ThreadingHTTPServer(("127.0.0.1", args.port), RulesBoardHandler)
        if not args.no_open:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            print("STOPPED")
        finally:
            server.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
