#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""CleanSoftTissue 极简架构白板生成与本地服务脚本.

定位:
    1. 自动扫描 Source/CleanSoftTissue 目录结构与类/结构体/枚举/Lua 节点 (不解析变量与函数).
    2. 画布卡片只承载你对类的「架构备注」与「设计约束」.
    3. 画布连线完全由用户主动创建与编辑 (支持拖拽连线端口与连线模式), 零自动连线噪声.
    4. 权限唯一真源为 Docs/Architecture/prototype_permissions.yaml (单节点 NO/ASK/YES).
    5. 多端同步友好: 全部状态以无本机路径的 UTF-8 LF 文件保存在 Docs/Architecture/,
       双击 OpenArchitectureBoard.bat 启动本地服务后, Ctrl+S 一次落盘全部配置并同步刷新 HTML.

用法:
    python Docs/Architecture/architecture_board.py
    python Docs/Architecture/architecture_board.py --serve
    python Docs/Architecture/architecture_board.py --serve --port 8765 --no-open
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
import urllib.parse
import urllib.request
import webbrowser
from collections import defaultdict
from datetime import datetime
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
DOCS_DIR = SCRIPT_DIR
REPO_DIR = SCRIPT_DIR.parent.parent
PROJECT_DIR = REPO_DIR / "Game"
SOURCE_DIR = PROJECT_DIR / "Source" / "CleanSoftTissue"
LUA_DIR = SOURCE_DIR / "Lua"

OUTPUT_HTML_PATH = DOCS_DIR / "ArchitectureBoard.html"
PROTO_PERM_PATH = DOCS_DIR / "prototype_permissions.yaml"
PROTO_LAYOUT_PATH = DOCS_DIR / "prototype_layout.json"
PROTO_NOTES_PATH = DOCS_DIR / "prototype_notes.json"
PROTO_VISIBILITY_PATH = DOCS_DIR / "prototype_visibility.json"
PROTO_EDGES_PATH = DOCS_DIR / "prototype_edges.json"

FILE_KIND_ORDER = {
    "class": 0,
    "namespace": 1,
    "struct": 2,
    "enum": 3,
    "lua": 4,
    "file": 5,
}

ROOT_DIR_ORDER = {
    "Public": 0,
    "Private": 1,
    "Lua": 2,
}

PUNCTUATION = {
    "，": ",",
    "。": ".",
    "：": ":",
    "；": ";",
    "、": ",",
    "！": "!",
    "？": "?",
    "（": "(",
    "）": ")",
    "【": "[",
    "】": "]",
    "“": '"',
    "”": '"',
    "‘": "'",
    "’": "'",
    "…": "...",
    "－": "-",
    "—": "-",
    "\u3000": " ",
}

VALID_EDGE_KINDS = ("assoc", "inherits", "owns", "event")


# ---------------------------------------------------------------- 基础工具


def read_text(path: Path) -> str:
    """读取文本并统一为 LF 换行."""
    return path.read_text(encoding="utf-8-sig", errors="replace").replace("\r\n", "\n").replace("\r", "\n")


def write_utf8(path: Path, content: str) -> None:
    """以 UTF-8 LF 写入文本 (兼容跨机 Git 同步)."""
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        handle.write(content)


def sanitize(text: str, max_len: int = 0) -> str:
    """清洗全角标点为 ASCII 并压缩空白."""
    for src, dst in PUNCTUATION.items():
        text = text.replace(src, dst)
    text = re.sub(r"\s+", " ", text).strip().strip("-=/ ")
    if max_len and len(text) > max_len:
        text = text[: max_len - 3].rstrip() + "..."
    return text


def rel_source(path: Path) -> str:
    """返回相对 Source/CleanSoftTissue 的 posix 路径."""
    return path.relative_to(SOURCE_DIR).as_posix()


def file_dir_of(rel: str) -> str:
    """返回文件相对 Source/CleanSoftTissue 的所属目录."""
    parent = Path(rel).parent.as_posix()
    return "" if parent == "." else parent


def mirror_cpp(header_rel: str) -> str:
    """返回与头文件配对的 .cpp 相对路径."""
    if header_rel.startswith("Public/"):
        return "Private/" + header_rel[len("Public/") : -2] + ".cpp"
    if header_rel.startswith("Private/"):
        return header_rel[:-2] + ".cpp"
    return ""


def is_hidden_source_path(path: Path) -> bool:
    """跳过隐藏目录."""
    return any(part.startswith(".") for part in path.relative_to(SOURCE_DIR).parts)


def is_base_path(rel: str) -> bool:
    """判断路径是否位于底层 Base 目录."""
    return rel.startswith("Public/Base/") or rel.startswith("Private/Base/")


def is_upper_path(rel: str) -> bool:
    """判断路径是否位于 Gameplay / Editor / Tests / Lua 上层."""
    return (
        rel.startswith("Public/Gameplay/")
        or rel.startswith("Private/Gameplay/")
        or rel.startswith("Public/Editor/")
        or rel.startswith("Private/Editor/")
        or rel.startswith("Public/Z_Editor/")
        or rel.startswith("Private/Z_Editor/")
        or rel.startswith("Public/Z_Tests/")
        or rel.startswith("Private/Z_Tests/")
        or rel.startswith("Public/Tests/")
        or rel.startswith("Private/Tests/")
        or rel.startswith("Lua/")
    )


def find_matching(text: str, start: int, open_ch: str, close_ch: str) -> int:
    """查找配对括号下标, 跳过字符串字面量."""
    depth = 0
    index = start
    quote = ""
    while index < len(text):
        ch = text[index]
        if quote:
            if ch == "\\":
                index += 2
                continue
            if ch == quote:
                quote = ""
        elif ch in "\"'":
            quote = ch
        elif ch == open_ch:
            depth += 1
        elif ch == close_ch:
            depth -= 1
            if depth == 0:
                return index
        index += 1
    return -1


def blank_comments(text: str) -> str:
    """把注释替换为空格, 保持偏移不变."""
    out = list(text)
    index = 0
    while index < len(text):
        if text.startswith("//", index):
            end = text.find("\n", index)
            if end < 0:
                end = len(text)
            for pos in range(index, end):
                out[pos] = " "
            index = end
        elif text.startswith("/*", index):
            end = text.find("*/", index + 2)
            end = len(text) if end < 0 else end + 2
            for pos in range(index, end):
                if out[pos] != "\n":
                    out[pos] = " "
            index = end
        elif text[index] in "\"'":
            quote = text[index]
            index += 1
            while index < len(text):
                if text[index] == "\\":
                    index += 2
                    continue
                if text[index] == quote:
                    index += 1
                    break
                index += 1
        else:
            index += 1
    return "".join(out)


def blank_preprocessor(text: str) -> str:
    """把预处理指令替换为空格."""
    lines = text.split("\n")
    continued = False
    for index, line in enumerate(lines):
        if continued or line.lstrip().startswith("#"):
            continued = line.rstrip().endswith("\\")
            lines[index] = " " * len(line)
    return "\n".join(lines)


def leading_comment(text: str, offset: int) -> str:
    """取声明正上方连续 // 注释 (最多 3 行)."""
    before = text[:offset]
    lines = before.split("\n")
    index = len(lines) - 2
    collected = []
    while index >= 0 and len(collected) < 3:
        line = lines[index].strip()
        if not line:
            break
        if line.startswith("//"):
            collected.insert(0, line[2:].strip())
            index -= 1
            continue
        break
    return sanitize(" ".join(collected), 140)


def skip_space(text: str, index: int) -> int:
    while index < len(text) and text[index] in " \t\n\r":
        index += 1
    return index


def skip_api_macro(text: str, index: int) -> int:
    match = re.compile(r"\s*([A-Za-z_]\w*)\s+").match(text, index)
    if match and re.fullmatch(r"[A-Z][A-Z0-9_]{2,}", match.group(1)):
        return match.end()
    return index


def read_identifier(text: str, index: int) -> str:
    match = re.compile(r"[A-Za-z_]\w*").search(text, index)
    return match.group(0) if match else ""


# ---------------------------------------------------------------- 轻量类型与文件扫描 (不解析成员)


def scan_header_types(path: Path) -> tuple[list[dict], list[str], bool]:
    """仅抽取头文件中的顶层类型名与顶注释, 以及 #include 列表 (不扫描变量和函数)."""
    text = read_text(path)
    includes = re.findall(r'#include\s+"([^"]+)"', text)
    clean = blank_preprocessor(blank_comments(text))

    types: list[dict] = []
    parsed_spans: list[tuple[int, int]] = []
    parsed_names: set[str] = set()

    # 1. UE 反射类型: UCLASS / USTRUCT / UENUM / UINTERFACE
    position = 0
    ue_pattern = re.compile(r"\b(UCLASS|USTRUCT|UENUM|UINTERFACE)\s*\(")
    while True:
        match = ue_pattern.search(clean, position)
        if not match:
            break
        position = match.end()
        kw_match = re.search(r"\b(class|struct|enum)\b", clean[position:])
        if not kw_match:
            break
        kw_start = position + kw_match.start()
        keyword = kw_match.group(1)
        expected = {"UCLASS": "class", "USTRUCT": "struct", "UENUM": "enum", "UINTERFACE": "class"}[match.group(1)]
        if keyword != expected:
            position = kw_start + len(keyword)
            continue
        cursor = kw_start + len(keyword)
        if keyword == "enum":
            extra = re.compile(r"\s*(class|struct)\b").match(clean, cursor)
            if extra:
                cursor = extra.end()
        else:
            cursor = skip_api_macro(clean, cursor)
            cursor = skip_space(clean, cursor)
        name = read_identifier(clean, cursor)
        if not name:
            continue
        name_end = clean.find(name, cursor) + len(name)
        body_open = clean.find("{", name_end)
        if body_open < 0:
            continue
        body_close = find_matching(clean, body_open, "{", "}")
        if body_close < 0:
            break
        types.append(
            {
                "name": name,
                "kind": keyword,
                "comment": leading_comment(text, match.start()) or leading_comment(text, kw_start),
            }
        )
        parsed_spans.append((body_open, body_close))
        parsed_names.add(name)
        position = body_close + 1

    # 2. 顶层纯 C++ class / struct (如无 USTRUCT 的辅助结构体与接口 Ixxx)
    plain_pattern = re.compile(r"(?m)^[ \t]*(class|struct)\s+(?:[A-Z][A-Z0-9_]{2,}\s+)?([A-Za-z_]\w*)\b")
    for match in plain_pattern.finditer(clean):
        pos = match.start()
        if any(s <= pos <= e for s, e in parsed_spans):
            continue
        keyword = match.group(1)
        name = match.group(2)
        if name in parsed_names or name in ("class", "struct", "enum"):
            continue
        name_end = match.end()
        semi_pos = clean.find(";", name_end)
        body_open = clean.find("{", name_end)
        if body_open < 0 or (0 <= semi_pos < body_open):
            continue
        body_close = find_matching(clean, body_open, "{", "}")
        if body_close < 0:
            continue
        types.append(
            {
                "name": name,
                "kind": keyword,
                "comment": leading_comment(text, match.start()),
            }
        )
        parsed_spans.append((body_open, body_close))
        parsed_names.add(name)

    has_namespace = bool(
        re.search(r"\bnamespace\s+[A-Za-z_]\w*\s*\{", clean)
        or re.search(r"\bUE_DECLARE_GAMEPLAY_TAG_EXTERN\s*\(", text)
        or re.search(r"(?m)^\s*(?:inline\s+)?(?:CLEANSOFTTISSUE_API\s+)?[A-Za-z_][\w:<>,\s\*&]+\s+[A-Za-z_]\w*\s*\(", clean)
    )
    return types, includes, has_namespace


def scan_lua_header(path: Path) -> tuple[str, list[str]]:
    """仅抽取 Lua 文件顶部注释与 require 列表 (不解析函数)."""
    text = read_text(path)
    lines = text.split("\n")
    comments = []
    for raw_line in lines[:8]:
        s = raw_line.strip()
        if not s:
            if comments:
                break
            continue
        if s.startswith("--"):
            body = re.sub(r"^职责\s*[:：]\s*", "", s.lstrip("-").strip())
            if body:
                comments.append(body)
            if len(comments) >= 2:
                break
        else:
            break
    requires = re.findall(r"""\brequire\s*(?:\(\s*)?["']([^"']+)["']\s*\)?""", text)
    return sanitize(" ".join(comments), 140), requires


def collect_includes_from_file(path: Path) -> list[str]:
    if not path.exists():
        return []
    return re.findall(r'#include\s+"([^"]+)"', read_text(path))


# ---------------------------------------------------------------- 权限与状态文件读写


def read_proto_permissions() -> dict[str, str]:
    """读取 Docs/Architecture/prototype_permissions.yaml."""
    if not PROTO_PERM_PATH.exists():
        return {}
    result = {}
    for line in read_text(PROTO_PERM_PATH).split("\n"):
        match = re.match(r"^\s*([A-Za-z0-9_.\-]+)\s*:\s*(NO|ASK|YES)\s*$", line)
        if match:
            result[match.group(1)] = match.group(2)
    return result


def write_proto_permissions(perms: dict[str, str]) -> None:
    """将权限字典按节点 ID 排序写入 prototype_permissions.yaml."""
    lines = [
        "# AI edit permissions (source of truth: Docs/Architecture/prototype_permissions.yaml)",
        "# Ctrl+S saves layout, visibility, notes, edges and permissions to Docs/Architecture/",
        "nodes:",
    ]
    for node_id in sorted(perms.keys()):
        perm = perms[node_id]
        if perm in ("NO", "ASK", "YES"):
            lines.append("  %s: %s" % (node_id, perm))
    write_utf8(PROTO_PERM_PATH, "\n".join(lines) + "\n")


def write_proto_permissions_yaml(yaml_text: str) -> bool:
    """校验并写入按目录分组的 prototype_permissions.yaml."""
    normalized = yaml_text.replace("\r\n", "\n").replace("\r", "\n")
    has_nodes_header = False
    valid_entries = 0
    for raw_line in normalized.split("\n"):
        stripped = raw_line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        if stripped == "nodes:":
            has_nodes_header = True
            continue
        if re.match(r"^[A-Za-z0-9_.\-]+\s*:\s*(NO|ASK|YES)$", stripped):
            valid_entries += 1
            continue
        return False
    if not has_nodes_header or valid_entries == 0:
        return False
    write_utf8(PROTO_PERM_PATH, normalized.rstrip("\n") + "\n")
    return True


def read_json_dict(path: Path) -> dict:
    if not path.exists():
        return {}
    try:
        data = json.loads(read_text(path))
        return data if isinstance(data, dict) else {}
    except Exception:
        return {}


def read_json_list(path: Path) -> list:
    if not path.exists():
        return []
    try:
        data = json.loads(read_text(path))
        return data if isinstance(data, list) else []
    except Exception:
        return []


def write_json_file(path: Path, data) -> None:
    write_utf8(path, json.dumps(data, ensure_ascii=False, indent=2, sort_keys=True) + "\n")


def normalize_notes_map(raw: dict) -> dict[str, dict]:
    """统一备注结构为 { nodeId: { note, constraints, pendingDelete? } }, 兼容旧纯字符串."""
    out: dict[str, dict] = {}
    for k, v in raw.items():
        nid = str(k)
        pending_delete = False
        if isinstance(v, dict):
            note = str(v.get("note", "") or "")
            constraints = str(v.get("constraints", "") or "")
            pending_delete = bool(v.get("pendingDelete", False))
        elif isinstance(v, str):
            note = v
            constraints = ""
        else:
            continue
        if note.strip() or constraints.strip() or pending_delete:
            entry: dict = {"note": note, "constraints": constraints}
            if pending_delete:
                entry["pendingDelete"] = True
            out[nid] = entry
    return out


def normalize_edges_list(raw: list) -> list[dict]:
    """校验并清洗用户手动连线列表."""
    cleaned = []
    seen_ids = set()
    for idx, item in enumerate(raw):
        if not isinstance(item, dict):
            continue
        src = str(item.get("source", "") or "").strip()
        tgt = str(item.get("target", "") or "").strip()
        if not src or not tgt or src == tgt:
            continue
        kind = str(item.get("kind", "assoc") or "assoc")
        if kind not in VALID_EDGE_KINDS:
            kind = "assoc"
        label = str(item.get("label", "") or "")
        eid = str(item.get("id", "") or f"me_{idx}_{src}_{tgt}")
        if eid in seen_ids:
            eid = f"{eid}_{idx}"
        seen_ids.add(eid)
        cleaned.append(
            {
                "id": eid,
                "source": src,
                "target": tgt,
                "kind": kind,
                "label": label,
            }
        )
    return cleaned


def normalize_layout_map(raw: dict) -> dict[str, dict]:
    """清洗卡片布局坐标 (只保留 x, y 与合理范围内的自定义宽度 w)."""
    out: dict[str, dict] = {}
    for k, v in raw.items():
        if not isinstance(v, dict):
            continue
        x = v.get("x")
        y = v.get("y")
        if not isinstance(x, (int, float)) or not isinstance(y, (int, float)):
            continue
        entry: dict[str, int] = {"x": int(round(x)), "y": int(round(y))}
        w = v.get("w")
        if isinstance(w, (int, float)):
            entry["w"] = max(220, min(520, int(round(w))))
        out[str(k)] = entry
    return out


# ---------------------------------------------------------------- 文件树与图数据构建


def build_file_tree(file_entries: dict[str, dict], node_by_id: dict[str, dict]) -> list[dict]:
    """按磁盘物理目录组装源码文件树."""
    root_children: dict[str, dict] = {}

    for rel, entry in file_entries.items():
        raw_ids = entry.get("nodeIds", [])
        indexed = list(enumerate(raw_ids))
        indexed.sort(
            key=lambda pair: (
                FILE_KIND_ORDER.get(node_by_id[pair[1]]["kind"], 9) if pair[1] in node_by_id else 9,
                pair[0],
            )
        )
        ordered_ids = [nid for _, nid in indexed]

        parts = rel.split("/")
        cursor = root_children
        prefix_parts = []
        for seg in parts[:-1]:
            prefix_parts.append(seg)
            dir_path = "/".join(prefix_parts)
            if seg not in cursor:
                cursor[seg] = {"kind": "dir", "name": seg, "path": dir_path, "_children": {}}
            cursor = cursor[seg]["_children"]

        file_name = parts[-1]
        cursor["__file__" + file_name] = {
            "kind": "file",
            "name": file_name,
            "path": rel,
            "nodeIds": ordered_ids,
            "pairedFile": entry.get("pairedFile", ""),
            "isPairedCpp": bool(entry.get("isPairedCpp", False)),
            "pairedHeader": entry.get("pairedHeader", ""),
        }

    def finalize_dir(children_map: dict[str, dict], is_root: bool = False) -> list[dict]:
        dirs = []
        files = []
        for item in children_map.values():
            if item["kind"] == "dir":
                dirs.append(
                    {
                        "kind": "dir",
                        "name": item["name"],
                        "path": item["path"],
                        "children": finalize_dir(item["_children"], is_root=False),
                    }
                )
            else:
                files.append(item)
        if is_root:
            dirs.sort(key=lambda d: (ROOT_DIR_ORDER.get(d["name"], 99), d["name"].lower()))
        else:
            dirs.sort(key=lambda d: d["name"].lower())
        files.sort(key=lambda f: f["name"].lower())
        return dirs + files

    return finalize_dir(root_children, is_root=True)


def build_graph_data() -> dict:
    """扫描源码文件与类型, 加载持久化白板数据 (备注, 约束, 手动连线, 布局, 显隐, 权限)."""
    proto_perms = read_proto_permissions()
    proto_layout = normalize_layout_map(read_json_dict(PROTO_LAYOUT_PATH))
    proto_notes = normalize_notes_map(read_json_dict(PROTO_NOTES_PATH))
    proto_visibility = {str(k): True for k, v in read_json_dict(PROTO_VISIBILITY_PATH).items() if v}
    proto_edges = normalize_edges_list(read_json_list(PROTO_EDGES_PATH))

    headers = [p for p in sorted(SOURCE_DIR.rglob("*.h")) if not is_hidden_source_path(p)]
    cpp_files = [p for p in sorted(SOURCE_DIR.rglob("*.cpp")) if not is_hidden_source_path(p)]

    covered: set[str] = set()
    nodes: list[dict] = []
    seen_node_ids: set[str] = set()
    file_entries: dict[str, dict] = {}
    file_includes: dict[str, list[str]] = {}
    header_to_rel: dict[str, str] = {}

    def register_file_entry(
        rel_path: str,
        node_ids: list[str] | None = None,
        paired_file: str = "",
        is_paired_cpp: bool = False,
        paired_header: str = "",
    ) -> None:
        entry = file_entries.get(rel_path)
        if entry is None:
            entry = {
                "nodeIds": [],
                "pairedFile": paired_file,
                "isPairedCpp": is_paired_cpp,
                "pairedHeader": paired_header,
            }
            file_entries[rel_path] = entry
        if paired_file:
            entry["pairedFile"] = paired_file
        if is_paired_cpp:
            entry["isPairedCpp"] = True
            entry["pairedHeader"] = paired_header
        if node_ids:
            for nid in node_ids:
                if nid not in entry["nodeIds"]:
                    entry["nodeIds"].append(nid)

    def resolve_perm(node_id: str) -> str:
        return proto_perms.get(node_id, "NO")

    def resolve_note_entry(node_id: str) -> tuple[str, str, bool]:
        entry = proto_notes.get(node_id)
        if not entry:
            return "", "", False
        return entry.get("note", ""), entry.get("constraints", ""), bool(entry.get("pendingDelete", False))

    def add_node(node_id: str, title: str, kind: str, primary_file: str, files: list[str], header_comment: str) -> None:
        if node_id in seen_node_ids:
            return
        note_text, constraints_text, pending_delete = resolve_note_entry(node_id)
        nodes.append(
            {
                "id": node_id,
                "title": title,
                "kind": kind,
                "primaryFile": primary_file,
                "fileDir": file_dir_of(primary_file),
                "permission": resolve_perm(node_id),
                "headerComment": header_comment,
                "files": files,
                "note": note_text,
                "constraints": constraints_text,
                "pendingDelete": pending_delete,
            }
        )
        seen_node_ids.add(node_id)

    # 1. 模块入口与 Build.cs
    mod_h = "Public/CleanSoftTissue.h"
    mod_cpp = "Private/CleanSoftTissue.cpp"
    mod_files = [f for f in (mod_h, mod_cpp) if (SOURCE_DIR / f).exists()]
    if mod_files:
        mod_id = "cls_CleanSoftTissueModule"
        primary_mod = mod_files[0]
        add_node(mod_id, "CleanSoftTissueModule", "file", primary_mod, mod_files, "模块入口")
        covered.update(mod_files)
        has_mod_cpp = (SOURCE_DIR / mod_cpp).exists()
        register_file_entry(primary_mod, [mod_id], paired_file=mod_cpp if has_mod_cpp and primary_mod == mod_h else "")
        if has_mod_cpp and primary_mod == mod_h:
            register_file_entry(mod_cpp, is_paired_cpp=True, paired_header=mod_h)

    if (SOURCE_DIR / "CleanSoftTissue.Build.cs").exists():
        b_id = "file_CleanSoftTissue.Build.cs"
        add_node(b_id, "CleanSoftTissue.Build.cs", "file", "CleanSoftTissue.Build.cs", ["CleanSoftTissue.Build.cs"], "构建依赖配置")
        register_file_entry("CleanSoftTissue.Build.cs", [b_id])

    # 2. C++ 头文件 (只扫类型名与顶注释, 不扫变量与函数)
    for header in headers:
        rel = rel_source(header)
        if rel == "Public/CleanSoftTissue.h":
            continue
        types, includes, has_namespace = scan_header_types(header)
        files = [rel]
        mate = mirror_cpp(rel)
        has_mate = bool(mate and (SOURCE_DIR / mate).exists())
        if has_mate:
            files.append(mate)
            covered.add(mate)
            includes.extend(collect_includes_from_file(SOURCE_DIR / mate))
            register_file_entry(mate, is_paired_cpp=True, paired_header=rel)
        covered.add(rel)
        file_includes[rel] = includes
        header_to_rel[rel] = rel
        header_to_rel[header.name] = rel
        if rel.startswith("Public/"):
            header_to_rel[rel[len("Public/") :]] = rel
        elif rel.startswith("Private/"):
            header_to_rel[rel[len("Private/") :]] = rel

        header_node_ids: list[str] = []
        if not types:
            if has_namespace:
                node_id = "ns_" + header.stem
                add_node(node_id, header.stem, "namespace", rel, files, leading_comment(read_text(header), 0) or "命名空间 / 标签定义")
            else:
                node_id = "file_" + rel.replace("/", "_").replace(".", "_")
                add_node(node_id, header.name, "file", rel, files, leading_comment(read_text(header), 0) or "头文件")
            header_node_ids.append(node_id)
            register_file_entry(rel, header_node_ids, paired_file=mate if has_mate else "")
            continue

        for t in types:
            prefix = "enum_" if t["kind"] == "enum" else "cls_"
            node_id = prefix + t["name"]
            if node_id in seen_node_ids:
                continue
            add_node(node_id, t["name"], t["kind"], rel, files, t["comment"])
            header_node_ids.append(node_id)

        register_file_entry(rel, header_node_ids, paired_file=mate if has_mate else "")

    # 3. 独立 .cpp
    for cpp in cpp_files:
        rel = rel_source(cpp)
        if rel in covered:
            continue
        node_id = "file_" + rel.replace("/", "_").replace(".", "_")
        role_hint = "自动化测试" if ("/Z_Tests/" in rel or "/Tests/" in rel) else "独立源文件"
        add_node(node_id, cpp.stem, "file", rel, [rel], role_hint)
        file_includes[rel] = collect_includes_from_file(cpp)
        register_file_entry(rel, [node_id])

    # 4. Lua 脚本
    if LUA_DIR.exists():
        for lua in sorted(LUA_DIR.rglob("*.lua")):
            if is_hidden_source_path(lua):
                continue
            rel = rel_source(lua)
            node_id = "lua_" + rel.replace("/", "_").replace(".", "_")
            file_comment, _ = scan_lua_header(lua)
            add_node(node_id, lua.name, "lua", rel, [rel], file_comment or "Lua 脚本")
            register_file_entry(rel, [node_id])

    real_node_ids = set(seen_node_ids)

    node_by_id = {n["id"]: n for n in nodes}
    file_tree = build_file_tree(file_entries, node_by_id)

    # 5. 轻量架构越层检查 (仅用于「越层检查」弹窗, 不在画布上自动画任何线)
    violations: list[dict] = []
    seen_viol: set[tuple[str, str]] = set()
    for src_file, incs in file_includes.items():
        if not is_base_path(src_file):
            continue
        for inc in incs:
            tgt_file = header_to_rel.get(inc) or header_to_rel.get(Path(inc).name)
            if tgt_file and is_upper_path(tgt_file):
                pair = (src_file, tgt_file)
                if pair not in seen_viol:
                    seen_viol.add(pair)
                    violations.append({"sourceFile": src_file, "targetFile": tgt_file, "include": inc})

    orphan_perms = sorted(set(proto_perms.keys()) - real_node_ids)

    # 过滤掉端点已不存在的手动连线 (仅做防御保护, 不丢失有效连线)
    valid_manual_edges = [e for e in proto_edges if e["source"] in node_by_id and e["target"] in node_by_id]

    # 计算磁盘状态指纹 (用于多端同步后自动使离线旧 localStorage 失效)
    sig_payload = json.dumps(
        {
            "perms": {n["id"]: n["permission"] for n in nodes},
            "layout": proto_layout,
            "visibility": proto_visibility,
            "notes": proto_notes,
            "edges": valid_manual_edges,
        },
        ensure_ascii=False,
        sort_keys=True,
    )
    state_signature = hashlib.sha256(sig_payload.encode("utf-8")).hexdigest()[:16]

    return {
        "generatedAt": datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
        "stateSignature": state_signature,
        "projectName": "CleanSoftTissue",
        "fileTree": file_tree,
        "nodes": nodes,
        "manualEdges": valid_manual_edges,
        "violations": violations,
        "orphanPerms": orphan_perms,
        "savedLayout": proto_layout,
        "savedVisibility": proto_visibility,
        "hasVisibilityFile": PROTO_VISIBILITY_PATH.exists(),
    }


# ---------------------------------------------------------------- 单页交互式 HTML 模板


HTML_TEMPLATE = r"""<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8" />
<meta name="viewport" content="width=device-width, initial-scale=1.0" />
<title>CleanSoftTissue 架构白板</title>
<style>
  :root {
    --catalog-w: 320px;
    --drawer-w: 390px;
    --bg: #e6ebf1;
    --bg-dot: #c9d2df;
    --panel: #f7f8fa;
    --panel-alt: #eef2f6;
    --panel-hover: #e4eaf2;
    --border: #cfd8e4;
    --border-strong: #b1bfd2;
    --text: #1b2434;
    --text-muted: #526177;
    --accent: #2563eb;
    --accent-soft: rgba(37, 99, 235, 0.12);
    --tree-guide: #c0ccd9;
    --tree-guide-active: #2563eb;
    --tree-dir-on-bg: #dce7f8;
    --tree-file-on-bg: #cfe0f9;
    --tree-sym-on-bg: #d9e6fa;
    --tree-on-text: #1d4ed8;
    --tree-sel-bg: #2563eb;
    --tree-sel-text: #ffffff;
    --tree-caret-bg: #e2e8f2;
    --edge-assoc: #0369a1;
    --edge-inherits: #475569;
    --edge-owns: #7e22ce;
    --edge-event: #be185d;
    --constraint-bg: #f9efe2;
    --constraint-border: #d98218;
    --constraint-text: #7a4408;
    --no-bg: #f6e7ea;
    --no-border: #c53030;
    --no-text: #8b1e24;
    --ask-bg: #f6efe0;
    --ask-border: #c47d0e;
    --ask-text: #805008;
    --yes-bg: #e5f2ea;
    --yes-border: #1e874b;
    --yes-text: #145c33;
    --shadow: 0 2px 8px rgba(15, 23, 42, 0.08);
    --shadow-lg: 0 10px 26px rgba(15, 23, 42, 0.14);
    --mono: "JetBrains Mono", "Cascadia Code", Consolas, monospace;
    --sans: "Segoe UI", "PingFang SC", "Microsoft YaHei", system-ui, sans-serif;
  }

  [data-theme="dark"] {
    --bg: #171a20;
    --bg-dot: #2b313d;
    --panel: #22262f;
    --panel-alt: #2a2f3a;
    --panel-hover: #323846;
    --border: #3a4252;
    --border-strong: #515c72;
    --text: #eaedf3;
    --text-muted: #a4b0c3;
    --accent: #6aa6ff;
    --accent-soft: rgba(106, 166, 255, 0.18);
    --tree-guide: #3e4759;
    --tree-guide-active: #6aa6ff;
    --tree-dir-on-bg: rgba(106, 166, 255, 0.16);
    --tree-file-on-bg: rgba(106, 166, 255, 0.22);
    --tree-sym-on-bg: rgba(106, 166, 255, 0.20);
    --tree-on-text: #a5c9ff;
    --tree-sel-bg: #2563eb;
    --tree-sel-text: #ffffff;
    --tree-caret-bg: #2f3644;
    --edge-assoc: #56bdf8;
    --edge-inherits: #a0aec0;
    --edge-owns: #c490fd;
    --edge-event: #f472b6;
    --constraint-bg: rgba(217, 155, 38, 0.14);
    --constraint-border: #d99b26;
    --constraint-text: #fcd34d;
    --no-bg: rgba(224, 90, 90, 0.16);
    --no-border: #e05a5a;
    --no-text: #fca5a5;
    --ask-bg: rgba(217, 155, 38, 0.16);
    --ask-border: #d99b26;
    --ask-text: #fcd34d;
    --yes-bg: rgba(56, 183, 108, 0.16);
    --yes-border: #38b76c;
    --yes-text: #86efac;
    --shadow: 0 4px 14px rgba(0, 0, 0, 0.36);
    --shadow-lg: 0 12px 30px rgba(0, 0, 0, 0.52);
  }

  * { box-sizing: border-box; }
  html, body {
    margin: 0; padding: 0; width: 100%; height: 100%;
    font-family: var(--sans); background: var(--bg); color: var(--text);
    overflow: hidden; user-select: none;
  }

  /* 顶部工具栏 */
  .topbar {
    position: fixed; top: 0; left: 0; right: 0; height: 52px; z-index: 40;
    background: var(--panel); border-bottom: 1px solid var(--border);
    display: flex; align-items: center; gap: 6px; padding: 0 10px;
    overflow-x: auto;
  }
  .brand { display: flex; align-items: center; gap: 6px; font-weight: 700; font-size: 13px; white-space: nowrap; }
  .brand-pill { font-size: 10px; font-weight: 700; padding: 2px 6px; border-radius: 999px; background: var(--accent-soft); color: var(--accent); }
  .sep { width: 1px; height: 22px; background: var(--border); flex-shrink: 0; }
  .spacer { flex: 1; }
  .tool-group { display: flex; align-items: center; gap: 4px; flex-wrap: nowrap; }

  .search-wrap { position: relative; width: 190px; flex-shrink: 0; }
  .search-input {
    width: 100%; height: 30px; padding: 0 10px;
    border: 1px solid var(--border); border-radius: 7px;
    background: var(--panel-alt); color: var(--text); font-size: 12px; outline: none;
  }
  .search-input:focus { border-color: var(--accent); box-shadow: 0 0 0 2px var(--accent-soft); }
  .search-results {
    position: fixed; top: 50px; left: 260px; width: 340px; max-height: 380px; overflow-y: auto;
    background: var(--panel); border: 1px solid var(--border); border-radius: 9px;
    box-shadow: var(--shadow-lg); display: none; z-index: 70;
  }
  .search-results.open { display: block; }
  .search-item { padding: 8px 10px; cursor: pointer; border-bottom: 1px solid var(--border); display: flex; flex-direction: column; gap: 2px; }
  .search-item:last-child { border-bottom: none; }
  .search-item:hover { background: var(--panel-alt); }
  .search-item-title { font-size: 12.5px; font-weight: 600; display: flex; justify-content: space-between; gap: 8px; }
  .search-item-sub { font-size: 11px; color: var(--text-muted); font-family: var(--mono); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }

  .btn {
    height: 29px; padding: 0 9px; border-radius: 6px; border: 1px solid var(--border);
    background: var(--panel-alt); color: var(--text); font-size: 11.5px; font-weight: 500;
    cursor: pointer; display: inline-flex; align-items: center; gap: 4px; white-space: nowrap;
    transition: all 0.12s ease;
  }
  .btn:hover { border-color: var(--accent); color: var(--accent); }
  .btn.active { background: var(--accent); border-color: var(--accent); color: #fff; }
  .btn.danger { border-color: var(--no-border); color: var(--no-text); background: var(--no-bg); }
  .btn.danger:hover { background: var(--no-border); color: #fff; }
  .btn.tiny { height: 24px; padding: 0 7px; font-size: 11px; }

  .kind-seg {
    display: inline-flex; border: 1px solid var(--border); border-radius: 6px; overflow: hidden;
    background: var(--panel-alt);
  }
  .kind-seg-btn {
    height: 27px; padding: 0 8px; border: none; border-right: 1px solid var(--border);
    background: transparent; color: var(--text-muted); font-size: 11px; font-weight: 600;
    cursor: pointer; display: inline-flex; align-items: center; gap: 4px; white-space: nowrap;
  }
  .kind-seg-btn:last-child { border-right: none; }
  .kind-seg-btn:hover { color: var(--text); background: var(--panel-hover); }
  .kind-seg-btn.active { background: var(--accent-soft); color: var(--accent); }
  .kind-line-icon { width: 14px; height: 0; border-top-width: 2px; display: inline-block; }

  .stat-pill {
    font-size: 11px; padding: 3px 8px; border-radius: 6px; font-weight: 700;
    display: inline-flex; align-items: center; gap: 4px; white-space: nowrap; cursor: pointer;
    border: 1px solid transparent;
  }
  .stat-pill.no { background: var(--no-bg); color: var(--no-text); border-color: var(--no-border); }
  .stat-pill.ask { background: var(--ask-bg); color: var(--ask-text); border-color: var(--ask-border); }
  .stat-pill.yes { background: var(--yes-bg); color: var(--yes-text); border-color: var(--yes-border); }
  .stat-pill.dim { opacity: 0.38; }

  /* 左侧源码文件树 */
  .catalog-panel {
    position: fixed; top: 52px; left: 0; bottom: 0; width: var(--catalog-w); z-index: 38;
    background: var(--panel); border-right: 1px solid var(--border);
    display: none; flex-direction: column; user-select: none;
  }
  .catalog-panel.open { display: flex; }
  .catalog-resizer { position: absolute; top: 0; right: -3px; bottom: 0; width: 6px; cursor: ew-resize; z-index: 42; }
  .catalog-resizer:hover, .catalog-resizer.dragging { background: rgba(37, 99, 235, 0.28); }
  .catalog-head { padding: 10px 12px; border-bottom: 1px solid var(--border); background: var(--panel-alt); display: flex; flex-direction: column; gap: 7px; }
  .catalog-title-row { display: flex; align-items: center; justify-content: space-between; font-size: 13px; font-weight: 700; }
  .catalog-sub-hint { font-size: 11px; color: var(--text-muted); font-weight: 400; }
  .catalog-search {
    width: 100%; height: 28px; padding: 0 9px; border-radius: 6px;
    border: 1px solid var(--border); background: var(--panel); color: var(--text); font-size: 12px; outline: none;
  }
  .catalog-search:focus { border-color: var(--accent); }
  .catalog-actions { display: flex; gap: 4px; flex-wrap: nowrap; overflow-x: auto; }
  .catalog-list { flex: 1; overflow-y: auto; padding: 8px 8px 20px 8px; display: flex; flex-direction: column; gap: 2px; }
  .tree-branch { margin-left: 11px; padding-left: 9px; border-left: 2px solid var(--tree-guide); display: flex; flex-direction: column; gap: 2px; margin-top: 1px; margin-bottom: 3px; }
  .tree-branch.is-active { border-left-color: var(--tree-guide-active); }
  .tree-dir-row, .tree-file-row, .tree-paired-row {
    display: flex; align-items: center; gap: 6px; min-height: 29px;
    padding: 3px 7px; border-radius: 6px; cursor: pointer; font-size: 12px; border: 1px solid transparent;
  }
  .tree-dir-row.depth-0 { margin-top: 4px; background: var(--panel-alt); border-color: var(--border); min-height: 31px; }
  .tree-dir-row.depth-0:first-child { margin-top: 0; }
  .tree-dir-row:hover, .tree-file-row:hover, .tree-paired-row:hover { background: var(--panel-alt); border-color: var(--border); }
  .tree-dir-row.muted { opacity: 0.65; }
  .tree-dir-row.has-selected { background: var(--tree-dir-on-bg); box-shadow: inset 3px 0 0 var(--tree-guide-active); }
  .tree-dir-row.has-selected .tree-label { color: var(--tree-on-text); font-weight: 700; }
  .tree-file-row.has-selected { background: var(--tree-file-on-bg); box-shadow: inset 3px 0 0 var(--tree-guide-active); }
  .tree-file-row.has-selected .tree-label { color: var(--tree-on-text); font-weight: 700; }
  .tree-caret { width: 18px; height: 18px; display: inline-flex; align-items: center; justify-content: center; color: var(--text); background: var(--tree-caret-bg); flex-shrink: 0; border-radius: 4px; }
  .tree-caret svg { transition: transform 0.14s ease; }
  .tree-caret.is-open svg { transform: rotate(90deg); }
  .tree-caret.empty { visibility: hidden; background: transparent; }
  .tree-cb { margin: 0; cursor: pointer; flex-shrink: 0; accent-color: var(--accent); width: 14px; height: 14px; }
  .tree-cb-spacer { width: 14px; height: 14px; flex-shrink: 0; display: inline-block; }
  .tree-icon { width: 15px; height: 15px; flex-shrink: 0; display: inline-flex; align-items: center; justify-content: center; color: var(--text-muted); }
  .tree-icon.dir { color: #d99b26; }
  .tree-icon.file-h { color: var(--accent); }
  .tree-icon.file-lua { color: var(--edge-owns); }
  .tree-label { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-family: var(--mono); font-size: 11.5px; color: var(--text); }
  .tree-dir-row .tree-label { font-weight: 700; }
  .tree-paired-row .tree-label { color: var(--text-muted); font-size: 11px; }
  .tree-count { font-size: 10px; font-family: var(--mono); color: var(--text-muted); padding: 1px 6px; border-radius: 999px; background: var(--panel); border: 1px solid var(--border); flex-shrink: 0; font-weight: 600; }
  .tree-count.has-on { color: #fff; border-color: var(--accent); background: var(--accent); }
  .tree-paired-pill { font-size: 10px; font-family: var(--mono); padding: 1px 5px; border-radius: 4px; border: 1px dashed var(--border); color: var(--text-muted); flex-shrink: 0; }
  .tree-file-symbols { margin: 2px 0 5px 11px; padding: 4px 5px 4px 8px; border-left: 2px solid var(--tree-guide); background: var(--panel-alt); border-radius: 0 6px 6px 0; display: flex; flex-direction: column; gap: 3px; }
  .tree-file-symbols.has-selected { border-left-color: var(--tree-guide-active); }
  .tree-sym-row { display: flex; align-items: center; gap: 6px; padding: 4px 6px; border-radius: 5px; cursor: pointer; font-size: 11.5px; border: 1px solid transparent; }
  .tree-sym-row:hover { background: var(--panel); border-color: var(--border); }
  .tree-sym-row.is-checked { background: var(--tree-sym-on-bg); box-shadow: inset 3px 0 0 var(--tree-guide-active); }
  .tree-sym-row.is-checked .tree-sym-name { color: var(--tree-on-text); font-weight: 700; }
  .tree-sym-row.is-selected { background: var(--tree-sel-bg); border-color: var(--tree-sel-bg); }
  .tree-sym-row.is-selected .tree-sym-name, .tree-sym-row.is-selected .tree-sym-locate { color: #fff; }
  .tree-sym-name { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-family: var(--mono); font-size: 11.5px; color: var(--text); }
  .tree-sym-locate { border: none; background: transparent; color: var(--tree-on-text); cursor: pointer; font-size: 12px; padding: 0 4px; border-radius: 4px; flex-shrink: 0; }
  .cat-item-kind { font-size: 9.5px; padding: 1px 5px; border-radius: 4px; flex-shrink: 0; font-family: var(--mono); background: var(--panel); border: 1px solid var(--border); color: var(--text-muted); font-weight: 600; }
  .cat-item-kind.k-class { border-color: var(--edge-assoc); color: var(--edge-assoc); }
  .cat-item-kind.k-struct, .cat-item-kind.k-enum { border-color: var(--constraint-border); color: var(--constraint-border); }
  .cat-item-kind.k-lua { border-color: var(--edge-owns); color: var(--edge-owns); }
  .cat-perm-dot { width: 8px; height: 8px; border-radius: 50%; flex-shrink: 0; }
  .cat-perm-dot.p-NO { background: var(--no-border); }
  .cat-perm-dot.p-ASK { background: var(--ask-border); }
  .cat-perm-dot.p-YES { background: var(--yes-border); }

  /* 画布主区 */
  .viewport {
    position: fixed; top: 52px; left: 0; right: 0; bottom: 0;
    background-color: var(--bg);
    background-image: radial-gradient(var(--bg-dot) 1.2px, transparent 1.2px);
    background-size: 20px 20px;
    overflow: hidden; cursor: grab;
  }
  .viewport.dragging { cursor: grabbing; }
  .viewport.with-catalog { left: var(--catalog-w); }
  .viewport.with-drawer { right: var(--drawer-w); }
  .world { position: absolute; top: 0; left: 0; transform-origin: 0 0; }

  .empty-canvas-hint { position: absolute; inset: 0; z-index: 12; pointer-events: none; display: none; align-items: center; justify-content: center; padding: 24px; }
  .empty-canvas-hint.open { display: flex; }
  .empty-canvas-card {
    pointer-events: auto; max-width: 440px; text-align: center;
    background: var(--panel); border: 1.5px dashed var(--border); border-radius: 14px;
    padding: 24px 28px; box-shadow: var(--shadow);
    display: flex; flex-direction: column; align-items: center; gap: 10px;
  }
  .empty-canvas-title { font-size: 15px; font-weight: 700; color: var(--text); }
  .empty-canvas-desc { font-size: 12.5px; color: var(--text-muted); line-height: 1.6; }

  .marquee-box { position: fixed; z-index: 50; display: none; pointer-events: none; border: 1.5px solid var(--accent); background: rgba(37, 99, 235, 0.12); border-radius: 4px; }

  /* SVG 手动连线层 */
  svg.edges-layer { position: absolute; top: 0; left: 0; width: 1px; height: 1px; overflow: visible; pointer-events: none; z-index: 8; }
  .edge-hit { fill: none; stroke: transparent; stroke-width: 16; pointer-events: stroke; cursor: pointer; }
  .edge-halo { fill: none; stroke: var(--panel); stroke-width: 7; stroke-linecap: round; opacity: 0; pointer-events: none; }
  .edge-halo.hl { opacity: 0.9; }
  .edge-path { fill: none; pointer-events: none; transition: opacity 0.14s ease, stroke-width 0.14s ease; }
  .edge-path.selected { stroke-width: 3.4 !important; opacity: 1 !important; }
  .edge-path.dim { opacity: 0.22 !important; }
  .edge-draft { fill: none; stroke: var(--accent); stroke-width: 2.4; stroke-dasharray: 6 4; pointer-events: none; }
  .edge-label-group { cursor: pointer; pointer-events: auto; }
  .edge-label-bg { fill: var(--panel); stroke: var(--border-strong); stroke-width: 1; rx: 5; }
  .edge-label-text { font-size: 11px; font-family: var(--sans); font-weight: 600; fill: var(--text); }
  .edge-label-group.selected .edge-label-bg { stroke: var(--accent); stroke-width: 1.8; }
  .edge-label-group.dim { opacity: 0.22; }

  /* 节点卡片 (只承载类名 + 权限 + 架构备注 + 设计约束) */
  .node-card {
    position: absolute; z-index: 12; border-radius: 9px;
    background: var(--panel); border: 1.5px solid var(--border);
    border-left: 4px solid var(--border-strong);
    box-shadow: var(--shadow); cursor: grab;
    transition: opacity 0.15s ease, box-shadow 0.15s ease, border-color 0.15s ease;
    display: flex; flex-direction: column;
  }
  .node-card:hover { box-shadow: var(--shadow-lg); border-color: var(--border-strong); z-index: 20; }
  .node-card.is-dragging, .node-card.is-resizing { z-index: 45 !important; transition: none !important; box-shadow: 0 16px 34px rgba(15, 23, 42, 0.28) !important; }
  .node-card.is-dragging { cursor: grabbing !important; }
  .node-card.multi-sel { box-shadow: 0 0 0 2.5px #d99b26, var(--shadow-lg); z-index: 26; }
  .node-card.perm-NO { border-left-color: var(--no-border); }
  .node-card.perm-ASK { border-left-color: var(--ask-border); }
  .node-card.perm-YES { border-left-color: var(--yes-border); }
  .node-card.kind-struct, .node-card.kind-enum { border-top-style: dashed; border-right-style: dashed; border-bottom-style: dashed; }
  .node-card.is-pending-delete {
    border-color: var(--no-border); border-left-width: 4px; border-style: dashed;
    background: color-mix(in srgb, var(--panel) 88%, var(--no-border) 12%);
  }
  .node-card.is-pending-delete::after {
    content: ""; position: absolute; inset: 0; border-radius: 7px; pointer-events: none; z-index: 25;
    background: repeating-linear-gradient(
      -45deg,
      rgba(220, 38, 38, 0.11) 0 8px,
      rgba(220, 38, 38, 0.025) 8px 16px
    );
  }
  .node-card.is-pending-delete .node-head { background: var(--no-bg); border-bottom-color: rgba(220, 38, 38, 0.32); }
  .node-card.is-pending-delete .node-title { text-decoration: line-through; color: var(--no-text); }
  .pending-delete-pill {
    font-size: 9.5px; font-weight: 800; padding: 1px 5px; border-radius: 4px;
    background: var(--no-border); color: #fff; letter-spacing: 0.2px; flex-shrink: 0;
  }
  .node-card.dim { opacity: 0.34; filter: grayscale(0.35); }
  .node-card.selected { z-index: 30; border-color: var(--accent); box-shadow: 0 0 0 2.5px var(--accent), 0 8px 24px rgba(37, 99, 235, 0.26); }
  .node-card.connect-hover { z-index: 32; border-color: var(--yes-border); box-shadow: 0 0 0 3px var(--yes-border); }

  /* 四边主动连线锚点 */
  .conn-port {
    position: absolute; width: 12px; height: 12px; border-radius: 50%;
    background: var(--panel); border: 2px solid var(--accent);
    opacity: 0; pointer-events: none; cursor: crosshair; z-index: 36;
    transition: opacity 0.12s ease, transform 0.12s ease, background 0.12s ease;
  }
  .node-card:hover .conn-port,
  .viewport.is-connecting .conn-port { opacity: 0.92; pointer-events: auto; }
  .conn-port:hover { transform: scale(1.28); background: var(--accent); }
  .conn-port.n { top: -7px; left: calc(50% - 6px); }
  .conn-port.s { bottom: -7px; left: calc(50% - 6px); }
  .conn-port.e { right: -7px; top: calc(50% - 6px); }
  .conn-port.w { left: -8px; top: calc(50% - 6px); }

  .node-head {
    padding: 8px 10px 7px 8px; display: flex; align-items: flex-start; justify-content: space-between; gap: 6px;
    border-radius: 5px 8px 0 0; background: var(--panel-alt); border-bottom: 1px solid var(--border);
  }
  .drag-grip { color: var(--text-muted); opacity: 0.5; font-size: 12px; line-height: 1.25; flex-shrink: 0; padding-top: 1px; letter-spacing: -1px; }
  .node-card:hover .drag-grip { opacity: 1; color: var(--accent); }
  .node-title-wrap { min-width: 0; flex: 1; }
  .node-title { font-size: 12.5px; font-weight: 700; font-family: var(--mono); overflow-wrap: anywhere; line-height: 1.28; color: var(--text); }
  .node-kind { font-size: 10px; color: var(--text-muted); margin-top: 3px; display: flex; gap: 5px; align-items: center; min-width: 0; }
  .node-file-path { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-family: var(--mono); font-size: 9.5px; }

  .node-head-actions { display: flex; align-items: center; gap: 4px; flex-shrink: 0; }
  .perm-badge {
    font-size: 10px; font-weight: 800; padding: 1.5px 6px; border-radius: 5px;
    flex-shrink: 0; letter-spacing: 0.3px; cursor: pointer; border: 1px solid transparent;
    transition: transform 0.1s ease;
  }
  .perm-badge:hover { transform: scale(1.06); }
  .perm-NO .perm-badge { background: var(--no-bg); color: var(--no-text); border-color: var(--no-border); }
  .perm-ASK .perm-badge { background: var(--ask-bg); color: var(--ask-text); border-color: var(--ask-border); }
  .perm-YES .perm-badge { background: var(--yes-bg); color: var(--yes-text); border-color: var(--yes-border); }
  .card-del-btn, .card-remove-btn {
    width: 20px; height: 20px; padding: 0; border-radius: 5px; border: 1px solid transparent;
    background: transparent; color: var(--text-muted); font-size: 12px; line-height: 1;
    cursor: pointer; display: inline-flex; align-items: center; justify-content: center;
    opacity: 0.55; transition: opacity 0.12s ease, background 0.12s ease, color 0.12s ease;
  }
  .card-remove-btn { font-size: 14px; }
  .node-card:hover .card-del-btn, .node-card:hover .card-remove-btn { opacity: 0.9; }
  .card-del-btn:hover, .card-remove-btn:hover { opacity: 1; background: var(--no-bg); border-color: var(--no-border); color: var(--no-text); }
  .card-del-btn.is-on { opacity: 1; background: var(--no-border); border-color: var(--no-border); color: #fff; }
  .sidebar-bottom-wrap {
    margin-top: 12px; padding-top: 10px; border-top: 1px solid var(--border);
    display: flex; flex-direction: column; gap: 8px;
  }
  .delete-group-box {
    padding: 6px; border-radius: 7px;
    border: 1px dashed var(--no-border); background: var(--no-bg);
    display: flex; flex-direction: column; gap: 4px;
  }
  .delete-group-head {
    display: flex; align-items: center; justify-content: space-between;
    font-size: 11px; font-weight: 700; color: var(--no-text); padding: 0 2px 2px 2px;
  }
  .tree-sym-del {
    border: none; background: transparent; color: var(--no-text); cursor: pointer;
    font-size: 11px; padding: 1px 4px; border-radius: 4px; opacity: 0.72; flex-shrink: 0;
  }
  .tree-sym-del:hover { opacity: 1; background: var(--no-bg); }

  .node-body { padding: 8px 10px 9px 10px; display: flex; flex-direction: column; gap: 7px; border-radius: 0 0 8px 5px; }
  .node-note-block { font-size: 12px; line-height: 1.5; color: var(--text); white-space: pre-wrap; word-break: break-word; }
  .node-note-block.is-fallback { color: var(--text-muted); font-size: 11.5px; }
  .node-note-block.is-empty { color: var(--text-muted); opacity: 0.68; font-size: 11px; }
  .node-constraint-block {
    padding: 6px 8px; border-radius: 6px;
    background: var(--constraint-bg); border-left: 3px solid var(--constraint-border);
    color: var(--constraint-text); font-size: 11.5px; line-height: 1.48;
    white-space: pre-wrap; word-break: break-word;
  }
  .node-constraint-label { font-size: 10px; font-weight: 800; letter-spacing: 0.4px; margin-bottom: 2px; opacity: 0.9; }

  /* 左右调宽手柄 (高度始终自适应内容) */
  .resize-handle { position: absolute; z-index: 32; top: 10px; bottom: 10px; width: 6px; cursor: ew-resize; }
  .resize-handle.e { right: -2px; }
  .resize-handle.w { left: -3px; }

  /* 底部 HUD */
  .hud-bottom-left {
    position: fixed; left: 14px; bottom: 14px; z-index: 35;
    display: flex; flex-direction: column; gap: 7px; pointer-events: none;
    transition: left 0.16s ease;
  }
  .hud-bottom-left.with-catalog { left: calc(var(--catalog-w) + 14px); }
  .legend-bar {
    pointer-events: auto; display: flex; align-items: center; gap: 10px; flex-wrap: wrap;
    background: var(--panel); border: 1px solid var(--border); border-radius: 9px;
    padding: 6px 10px; box-shadow: var(--shadow); font-size: 11px; color: var(--text-muted);
  }
  .legend-item { display: inline-flex; align-items: center; gap: 5px; }
  .legend-line { width: 16px; height: 0; border-top-width: 2px; display: inline-block; }

  .hud-bottom-right {
    position: fixed; right: 14px; bottom: 14px; z-index: 36;
    display: flex; align-items: center; gap: 4px; flex-wrap: nowrap;
    background: var(--panel); border: 1px solid var(--border); border-radius: 9px;
    padding: 4px 7px; box-shadow: var(--shadow); font-size: 11px; font-family: var(--mono);
    transition: right 0.16s ease;
  }
  .hud-bottom-right.with-drawer { right: calc(var(--drawer-w) + 14px); }
  .save-status {
    font-family: var(--sans); font-size: 11px; color: var(--yes-text);
    background: var(--yes-bg); border: 1px solid var(--yes-border);
    padding: 2px 7px; border-radius: 5px; white-space: nowrap;
  }

  /* 右侧详情与编辑抽屉 (节点架构备注+约束 / 连线编辑) */
  .drawer {
    position: fixed; top: 52px; right: 0; bottom: 0; width: var(--drawer-w); z-index: 38;
    background: var(--panel); border-left: 1px solid var(--border);
    display: none; flex-direction: column; user-select: text;
  }
  .drawer.open { display: flex; }
  .drawer-head { padding: 14px 16px 12px 16px; border-bottom: 1px solid var(--border); background: var(--panel-alt); }
  .drawer-title-row { display: flex; align-items: flex-start; justify-content: space-between; gap: 8px; }
  .drawer-title { font-size: 15px; font-weight: 700; font-family: var(--mono); word-break: break-all; }
  .drawer-close { border: none; background: transparent; color: var(--text-muted); font-size: 18px; cursor: pointer; line-height: 1; padding: 2px 6px; border-radius: 5px; }
  .drawer-close:hover { background: var(--border); color: var(--text); }
  .drawer-files { margin-top: 8px; display: flex; flex-direction: column; gap: 4px; }
  .file-chip {
    font-size: 11px; font-family: var(--mono); color: var(--text-muted);
    background: var(--panel); border: 1px solid var(--border); border-radius: 5px;
    padding: 3px 7px; cursor: pointer; display: flex; justify-content: space-between; align-items: center; gap: 8px;
  }
  .file-chip span:first-child { min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .file-chip:hover { border-color: var(--accent); color: var(--accent); }

  .perm-switcher { margin-top: 10px; display: flex; gap: 6px; }
  .perm-opt {
    flex: 1; height: 30px; border-radius: 6px; border: 1.5px solid var(--border);
    background: var(--panel); color: var(--text-muted); font-size: 11.5px; font-weight: 700; cursor: pointer;
  }
  .perm-opt.active-NO { background: var(--no-bg); border-color: var(--no-border); color: var(--no-text); }
  .perm-opt.active-ASK { background: var(--ask-bg); border-color: var(--ask-border); color: var(--ask-text); }
  .perm-opt.active-YES { background: var(--yes-bg); border-color: var(--yes-border); color: var(--yes-text); }

  .drawer-body { flex: 1; overflow-y: auto; padding: 14px 16px 24px 16px; display: flex; flex-direction: column; gap: 15px; }
  .sec-head { font-size: 11.5px; font-weight: 700; color: var(--text-muted); letter-spacing: 0.3px; margin-bottom: 6px; display: flex; align-items: center; justify-content: space-between; gap: 8px; }
  .note-box {
    width: 100%; min-height: 200px; padding: 9px 10px; border-radius: 7px;
    border: 1px solid var(--border); background: var(--panel-alt); color: var(--text);
    font-family: var(--sans); font-size: 12.5px; line-height: 1.55; resize: vertical; outline: none;
  }
  .note-box:focus { border-color: var(--accent); box-shadow: 0 0 0 2px var(--accent-soft); }
  .note-help-hint { font-size: 11px; color: var(--text-muted); line-height: 1.5; margin-top: 4px; }
  .text-input {
    width: 100%; height: 34px; padding: 0 10px; border-radius: 7px;
    border: 1px solid var(--border); background: var(--panel-alt); color: var(--text);
    font-family: var(--sans); font-size: 12.5px; outline: none;
  }
  .text-input:focus { border-color: var(--accent); box-shadow: 0 0 0 2px var(--accent-soft); }

  .header-hint-box {
    padding: 8px 10px; border-radius: 7px; border: 1px dashed var(--border);
    background: var(--panel-alt); font-size: 11.5px; color: var(--text-muted); line-height: 1.5;
  }
  .edge-list { display: flex; flex-direction: column; gap: 6px; }
  .edge-item {
    padding: 7px 9px; border-radius: 7px; border: 1px solid var(--border); background: var(--panel-alt);
    display: flex; align-items: center; justify-content: space-between; gap: 8px; cursor: pointer; font-size: 12px;
  }
  .edge-item:hover { border-color: var(--accent); }
  .edge-item-main { min-width: 0; flex: 1; display: flex; flex-direction: column; gap: 2px; }
  .edge-item-title { font-family: var(--mono); font-size: 11.5px; font-weight: 700; color: var(--text); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .edge-item-sub { font-size: 11px; color: var(--text-muted); }

  /* 弹窗 */
  .modal-backdrop { position: fixed; inset: 0; background: rgba(15, 23, 42, 0.52); z-index: 80; display: none; align-items: center; justify-content: center; padding: 20px; }
  .modal-backdrop.open { display: flex; }
  .modal { width: min(740px, 100%); max-height: 85vh; background: var(--panel); border: 1px solid var(--border); border-radius: 12px; box-shadow: var(--shadow-lg); display: flex; flex-direction: column; overflow: hidden; user-select: text; }
  .modal-head { padding: 12px 16px; border-bottom: 1px solid var(--border); display: flex; align-items: center; justify-content: space-between; font-weight: 700; font-size: 14px; }
  .modal-body { padding: 14px 16px; overflow-y: auto; flex: 1; }
  .code-pre { margin: 0; padding: 12px; border-radius: 8px; background: var(--panel-alt); border: 1px solid var(--border); font-family: var(--mono); font-size: 12px; line-height: 1.55; white-space: pre-wrap; color: var(--text); }
  .toast { position: fixed; top: 64px; left: 50%; transform: translateX(-50%); z-index: 95; background: #111827; color: #f9fafb; padding: 7px 14px; border-radius: 8px; font-size: 12px; opacity: 0; pointer-events: none; transition: opacity 0.18s ease; box-shadow: var(--shadow-lg); }
  .toast.show { opacity: 0.96; }
</style>
</head>
<body>

<div class="topbar">
  <div class="brand">
    <span>CleanSoftTissue</span>
    <span class="brand-pill">架构白板</span>
  </div>
  <div class="sep"></div>

  <div class="tool-group">
    <button id="btnCatalog" class="btn active" title="展开/收起源码文件树">文件树 <b id="catalogCount">0/0</b></button>
  </div>

  <div class="search-wrap">
    <input id="globalSearch" class="search-input" type="text" placeholder="搜索类名 / 备注 / 约束 (Ctrl+K)..." autocomplete="off" />
    <div id="searchResults" class="search-results"></div>
  </div>

  <div class="sep"></div>

  <div class="tool-group">
    <div class="kind-seg" title="拖拽卡片边缘圆点主动连线时使用的默认关系类型 (鼠标悬停可看每种关系的含义)">
      <button class="kind-seg-btn active" data-new-edge-kind="assoc" title="调用 / 依赖: A 在逻辑里调用 B 的函数, 或使用 B 的数据结构/接口 (最常见, 实线箭头)"><span class="kind-line-icon" style="border-top-style:solid;border-top-color:var(--edge-assoc)"></span>调用</button>
      <button class="kind-seg-btn" data-new-edge-kind="inherits" title="继承 / 实现: A 继承自父类 B, 或实现接口 B (子类指向父类, 空心三角箭头)"><span class="kind-line-icon" style="border-top-style:solid;border-top-color:var(--edge-inherits)"></span>继承</button>
      <button class="kind-seg-btn" data-new-edge-kind="owns" title="持有 / 组合: A 把 B 作为成员变量长期持有并管理其生命周期 (实心菱形箭头)"><span class="kind-line-icon" style="border-top-style:solid;border-top-color:var(--edge-owns)"></span>持有</button>
      <button class="kind-seg-btn" data-new-edge-kind="event" title="事件 / 数据流: A 通过委托、广播或数据管线单向通知 B, 避免直接强依赖 (虚线箭头)"><span class="kind-line-icon" style="border-top-style:dashed;border-top-color:var(--edge-event)"></span>事件</button>
    </div>
  </div>

  <div class="spacer"></div>

  <div class="tool-group" id="permFilters" title="当前画布卡片权限计数 (点击按权限高亮)">
    <span class="stat-pill no" data-perm="NO">NO <b id="cntNO">0</b></span>
    <span class="stat-pill ask" data-perm="ASK">ASK <b id="cntASK">0</b></span>
    <span class="stat-pill yes" data-perm="YES">YES <b id="cntYES">0</b></span>
  </div>

  <div class="sep"></div>

  <div class="tool-group">
    <button id="btnYaml" class="btn" title="查看并导出 prototype_permissions.yaml (AI 修改源码权限的唯一真源)">权限 YAML</button>
    <button id="btnLayerCheck" class="btn" title="越层检查: 扫描 Base/ 底层代码是否反向 #include 了 Gameplay/Editor/Lua 等上层模块, 检查单向依赖是否违规">越层检查</button>
    <button id="btnPermCheck" class="btn" title="权限检查: 核对 prototype_permissions.yaml 清单与当前源码, 查出已改名/删除但 YAML 仍残留的失效旧条目">权限检查</button>
    <button id="btnRescan" class="btn" style="display:none">重新扫描</button>
    <button id="btnTheme" class="btn" title="切换浅色/深色主题">深色</button>
  </div>
</div>

<aside id="catalogPanel" class="catalog-panel open">
  <div class="catalog-head">
    <div class="catalog-title-row">
      <span>源码文件树 <span class="catalog-sub-hint">Source/CleanSoftTissue</span></span>
      <button id="catalogClose" class="drawer-close" title="收起文件树">&times;</button>
    </div>
    <input id="catalogSearch" class="catalog-search" type="text" placeholder="过滤目录 / 文件 / 类名..." autocomplete="off" />
    <div class="catalog-actions">
      <button id="btnTreeExpandAll" class="btn tiny">展开目录</button>
      <button id="btnTreeCollapseAll" class="btn tiny">折叠目录</button>
      <button id="btnTogglePairedCpp" class="btn tiny active" title="显示/隐藏配对 .cpp">配对.cpp</button>
      <button id="btnCatClearAll" class="btn tiny">清空画布</button>
    </div>
  </div>
  <div id="catalogList" class="catalog-list"></div>
  <div id="catalogResizer" class="catalog-resizer" title="拖拽调整宽度"></div>
</aside>

<div id="viewport" class="viewport with-catalog">
  <div id="emptyCanvasHint" class="empty-canvas-hint">
    <div class="empty-canvas-card">
      <div class="empty-canvas-title">画布当前为空</div>
      <div class="empty-canvas-desc">
        在左侧源码文件树勾选要摆上白板的类，拖卡片边缘圆点主动连线，并在右侧写下<b>架构备注与设计约束</b>。
      </div>
      <div style="display:flex;gap:8px;flex-wrap:wrap;justify-content:center;">
        <button id="btnEmptyOpenTree" class="btn active">打开左侧文件树</button>
      </div>
    </div>
  </div>
  <div id="world" class="world">
    <svg id="edgesLayer" class="edges-layer">
      <defs>
        <marker id="arr-assoc" viewBox="0 0 10 10" refX="8.5" refY="5" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 1 1.5 L 8.5 5 L 1 8.5" fill="none" style="stroke:var(--edge-assoc)" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" />
        </marker>
        <marker id="arr-inherits" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="9" markerHeight="9" orient="auto">
          <path d="M 1.5 2 L 10 6 L 1.5 10 z" style="fill:var(--panel);stroke:var(--edge-inherits)" stroke-width="1.8" />
        </marker>
        <marker id="arr-owns" viewBox="0 0 12 12" refX="10.5" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 1 6 L 6 2 L 11 6 L 6 10 z" style="fill:var(--edge-owns)" />
        </marker>
        <marker id="arr-event" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 2 2 L 10 6 L 2 10 L 4.5 6 z" style="fill:var(--edge-event)" />
        </marker>
      </defs>
      <g id="edgeHalosGroup"></g>
      <g id="edgesGroup"></g>
      <g id="edgeLabelsGroup"></g>
      <path id="edgeDraftPath" class="edge-draft" style="display:none"></path>
    </svg>
    <div id="nodesLayer"></div>
  </div>
  <div id="marqueeBox" class="marquee-box"></div>
</div>

<div id="hudBottomLeft" class="hud-bottom-left with-catalog">
  <div class="legend-bar">
    <span class="legend-item" title="调用 / 依赖: A 在逻辑里调用 B 的函数, 或使用 B 的数据结构/接口 (最常见, 实线箭头)"><span class="legend-line" style="border-top-style:solid;border-top-color:var(--edge-assoc)"></span>调用/依赖</span>
    <span class="legend-item" title="继承 / 实现: A 继承自父类 B, 或实现接口 B (子类指向父类, 空心三角箭头)"><span class="legend-line" style="border-top-style:solid;border-top-color:var(--edge-inherits)"></span>继承/实现</span>
    <span class="legend-item" title="持有 / 组合: A 把 B 作为成员变量长期持有并管理其生命周期 (实心菱形箭头)"><span class="legend-line" style="border-top-style:solid;border-top-color:var(--edge-owns)"></span>持有/组合</span>
    <span class="legend-item" title="事件 / 数据流: A 通过委托、广播或数据管线单向通知 B, 避免直接强依赖 (虚线箭头)"><span class="legend-line" style="border-top-style:dashed;border-top-color:var(--edge-event)"></span>事件/数据流</span>
    <span class="legend-item" style="color:var(--text)">拖卡片边缘圆点主动连线 · 双击卡片写备注/约束 · 点连线改说明或 Del 删除 · Ctrl+S 保存到 Docs/Architecture</span>
  </div>
</div>

<div id="hudZoom" class="hud-bottom-right">
  <span id="saveStatus" class="save-status">就绪</span>
  <button id="btnSnap" class="btn tiny active" title="拖拽对齐 10px 网格">网格吸附</button>
  <button id="btnSaveAll" class="btn tiny" title="Ctrl+S: 保存布局、勾选、备注约束、手动连线与权限到 Docs/Architecture/">保存 (Ctrl+S)</button>
  <button id="btnZoomOut" class="btn tiny">-</button>
  <span id="zoomLabel">100%</span>
  <button id="btnZoomIn" class="btn tiny">+</button>
  <button id="btnFit" class="btn tiny">适应全屏</button>
  <button id="btnResetLayout" class="btn tiny" title="按无重叠网格重新排列当前画布卡片">整理排版</button>
</div>

<aside id="drawer" class="drawer">
  <div class="drawer-head">
    <div class="drawer-title-row">
      <div id="dTitle" class="drawer-title"></div>
      <button id="dClose" class="drawer-close" title="关闭面板">&times;</button>
    </div>
    <div id="dFiles" class="drawer-files"></div>
    <div id="dPermWrap" class="perm-switcher"></div>
  </div>
  <div id="drawerBody" class="drawer-body"></div>
</aside>

<div id="modalBackdrop" class="modal-backdrop">
  <div class="modal">
    <div class="modal-head">
      <span id="modalTitle"></span>
      <div style="display:flex;gap:8px;">
        <button id="modalDownload" class="btn tiny" style="display:none">下载文件</button>
        <button id="modalCopy" class="btn tiny">复制内容</button>
        <button id="modalClose" class="btn tiny">关闭</button>
      </div>
    </div>
    <div id="modalBody" class="modal-body"></div>
  </div>
</div>

<div id="toast" class="toast"></div>

<script>
const INITIAL_GRAPH = __GRAPH_JSON__;
const IS_LIVE_SERVER = __IS_LIVE_SERVER__;
const DEFAULT_SERVER_BASE = "http://127.0.0.1:8765";

const STORAGE_PREFIX = "cst_arch_wb_v2_";
const VIEW_PREFS_KEY = STORAGE_PREFIX + "view_prefs";
const OFFLINE_SIG_KEY = STORAGE_PREFIX + "state_sig";
const OFFLINE_CACHE_KEY = STORAGE_PREFIX + "offline_cache";

const CARD_W = 296;
const CARD_MIN_W = 220;
const CARD_MAX_W = 520;
const CARD_GAP_X = 72;
const CARD_GAP_Y = 56;

const EDGE_META = {
  assoc: {
    label: "调用/依赖",
    color: "var(--edge-assoc)",
    dash: "",
    marker: "url(#arr-assoc)",
    desc: "调用 / 依赖: A 在逻辑里调用 B 的函数, 或使用 B 的数据结构/接口 (最常见, 实线箭头)",
  },
  inherits: {
    label: "继承/实现",
    color: "var(--edge-inherits)",
    dash: "",
    marker: "url(#arr-inherits)",
    desc: "继承 / 实现: A 继承自父类 B, 或实现接口 B (子类指向父类, 空心三角箭头)",
  },
  owns: {
    label: "持有/组合",
    color: "var(--edge-owns)",
    dash: "",
    marker: "url(#arr-owns)",
    desc: "持有 / 组合: A 把 B 作为成员变量长期持有并管理其生命周期 (实心菱形箭头)",
  },
  event: {
    label: "事件/数据流",
    color: "var(--edge-event)",
    dash: "7 4",
    marker: "url(#arr-event)",
    desc: "事件 / 数据流: A 通过委托、广播或数据管线单向通知 B, 避免直接强依赖 (虚线箭头)",
  },
};

function composeCombinedNote(note, constraints) {
  const n = String(note || "").replace(/\s+$/g, "");
  const consLines = String(constraints || "")
    .split(/\r?\n/)
    .map(l => l.trim())
    .filter(Boolean)
    .map(l => (/^[!！]/.test(l) ? l : "! " + l));
  if (n && consLines.length) return n + "\n\n" + consLines.join("\n");
  if (consLines.length) return consLines.join("\n");
  return n;
}

function splitCombinedNote(text) {
  const noteLines = [];
  const consLines = [];
  String(text || "").split(/\r?\n/).forEach(line => {
    const trimmed = line.trim();
    if (/^[!！]/.test(trimmed)) {
      const body = trimmed.replace(/^[!！]+\s*/, "").trim();
      if (body) consLines.push(body);
    } else {
      noteLines.push(line);
    }
  });
  return {
    note: noteLines.join("\n").replace(/^\n+|\n+$/g, ""),
    constraints: consLines.join("\n"),
  };
}

const state = {
  graph: INITIAL_GRAPH,
  nodeMap: new Map(),
  cardEls: new Map(),
  edgeEls: new Map(),
  pos: {},
  customWidths: {},
  dims: {},
  visibility: {},
  manualEdges: [],
  multiSelected: new Set(),
  undoStack: [],
  snapGrid: true,
  selectedNodeId: null,
  selectedEdgeId: null,
  newEdgeKind: "assoc",
  permFilter: null,
  pan: { x: 40, y: 30, scale: 0.92 },
  catalogOpen: true,
  catalogWidth: 320,
  catalogQuery: "",
  showPairedCpp: true,
  expandedDirs: new Set(),
  expandedFiles: new Set(),
  hasSavedTreeState: false,
  docsDirHandle: null,
  dirty: false,
};

const els = {
  viewport: document.getElementById("viewport"),
  world: document.getElementById("world"),
  emptyCanvasHint: document.getElementById("emptyCanvasHint"),
  edgeHalosGroup: document.getElementById("edgeHalosGroup"),
  edgesGroup: document.getElementById("edgesGroup"),
  edgeLabelsGroup: document.getElementById("edgeLabelsGroup"),
  edgeDraftPath: document.getElementById("edgeDraftPath"),
  nodesLayer: document.getElementById("nodesLayer"),
  marqueeBox: document.getElementById("marqueeBox"),
  saveStatus: document.getElementById("saveStatus"),
  catalogPanel: document.getElementById("catalogPanel"),
  catalogResizer: document.getElementById("catalogResizer"),
  catalogSearch: document.getElementById("catalogSearch"),
  catalogList: document.getElementById("catalogList"),
  catalogCount: document.getElementById("catalogCount"),
  btnCatalog: document.getElementById("btnCatalog"),
  btnTogglePairedCpp: document.getElementById("btnTogglePairedCpp"),
  hudBottomLeft: document.getElementById("hudBottomLeft"),
  hudZoom: document.getElementById("hudZoom"),
  zoomLabel: document.getElementById("zoomLabel"),
  drawer: document.getElementById("drawer"),
  dTitle: document.getElementById("dTitle"),
  dFiles: document.getElementById("dFiles"),
  dPermWrap: document.getElementById("dPermWrap"),
  drawerBody: document.getElementById("drawerBody"),
  globalSearch: document.getElementById("globalSearch"),
  searchResults: document.getElementById("searchResults"),
  modalBackdrop: document.getElementById("modalBackdrop"),
  modalTitle: document.getElementById("modalTitle"),
  modalBody: document.getElementById("modalBody"),
  modalCopy: document.getElementById("modalCopy"),
  modalDownload: document.getElementById("modalDownload"),
  toast: document.getElementById("toast"),
};

function showToast(msg) {
  els.toast.textContent = msg;
  els.toast.classList.add("show");
  clearTimeout(showToast._t);
  showToast._t = setTimeout(() => els.toast.classList.remove("show"), 2200);
}

function escapeHtml(str) {
  return String(str || "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

function setSaveStatus(text) {
  if (els.saveStatus) els.saveStatus.textContent = text;
}

function snapVal(v) {
  return state.snapGrid ? Math.round(v / 10) * 10 : Math.round(v);
}

function clampCardW(w) {
  return Math.max(CARD_MIN_W, Math.min(CARD_MAX_W, Math.round(w)));
}

function applyCatalogWidth(w) {
  const clamped = Math.max(240, Math.min(560, Math.round(w || 320)));
  state.catalogWidth = clamped;
  document.documentElement.style.setProperty("--catalog-w", clamped + "px");
}

function loadViewPrefs() {
  try {
    const raw = localStorage.getItem(VIEW_PREFS_KEY);
    if (!raw) return;
    const p = JSON.parse(raw);
    if (!p || typeof p !== "object") return;
    if (typeof p.snapGrid === "boolean") state.snapGrid = p.snapGrid;
    if (typeof p.catalogOpen === "boolean") state.catalogOpen = p.catalogOpen;
    if (typeof p.catalogWidth === "number") applyCatalogWidth(p.catalogWidth);
    if (typeof p.showPairedCpp === "boolean") state.showPairedCpp = p.showPairedCpp;
    if (p.newEdgeKind && EDGE_META[p.newEdgeKind]) state.newEdgeKind = p.newEdgeKind;
    if (Array.isArray(p.expandedDirs)) {
      state.expandedDirs = new Set(p.expandedDirs.map(String));
      state.hasSavedTreeState = true;
    }
    if (Array.isArray(p.expandedFiles)) {
      state.expandedFiles = new Set(p.expandedFiles.map(String));
    }
    if (p.theme === "dark" || p.theme === "light") {
      document.documentElement.setAttribute("data-theme", p.theme);
    }
  } catch (e) {}
}

function persistViewPrefs() {
  try {
    const theme = document.documentElement.getAttribute("data-theme") === "dark" ? "dark" : "light";
    localStorage.setItem(VIEW_PREFS_KEY, JSON.stringify({
      snapGrid: state.snapGrid,
      catalogOpen: state.catalogOpen,
      catalogWidth: state.catalogWidth,
      showPairedCpp: state.showPairedCpp,
      newEdgeKind: state.newEdgeKind,
      expandedDirs: Array.from(state.expandedDirs),
      expandedFiles: Array.from(state.expandedFiles),
      theme,
    }));
  } catch (e) {}
}

function syncViewPrefsUI() {
  applyCatalogWidth(state.catalogWidth);
  els.catalogPanel.classList.toggle("open", state.catalogOpen);
  els.btnCatalog.classList.toggle("active", state.catalogOpen);
  els.viewport.classList.toggle("with-catalog", state.catalogOpen);
  els.hudBottomLeft.classList.toggle("with-catalog", state.catalogOpen);
  const btnEmptyOpen = document.getElementById("btnEmptyOpenTree");
  if (btnEmptyOpen) btnEmptyOpen.style.display = state.catalogOpen ? "none" : "inline-flex";
  els.btnTogglePairedCpp.classList.toggle("active", state.showPairedCpp);
  document.getElementById("btnSnap").classList.toggle("active", state.snapGrid);
  document.querySelectorAll("[data-new-edge-kind]").forEach(btn => {
    btn.classList.toggle("active", btn.dataset.newEdgeKind === state.newEdgeKind);
  });
  const isDark = document.documentElement.getAttribute("data-theme") === "dark";
  document.getElementById("btnTheme").textContent = isDark ? "浅色" : "深色";
}

function buildStatePayload() {
  const layout = Object.assign({}, state.graph.savedLayout || {});
  Object.keys(state.pos).forEach(k => {
    const entry = { x: Math.round(state.pos[k].x), y: Math.round(state.pos[k].y) };
    if (typeof state.customWidths[k] === "number") entry.w = clampCardW(state.customWidths[k]);
    layout[k] = entry;
  });
  const visibility = {};
  Object.keys(state.visibility).sort().forEach(k => {
    if (state.visibility[k]) visibility[k] = true;
  });
  const notes = {};
  state.graph.nodes.forEach(n => {
    const note = String(n.note || "");
    const constraints = String(n.constraints || "");
    const pendingDelete = Boolean(n.pendingDelete);
    if (note.trim() || constraints.trim() || pendingDelete) {
      const entry = { note, constraints };
      if (pendingDelete) entry.pendingDelete = true;
      notes[n.id] = entry;
    }
  });
  const edges = state.manualEdges.map(e => ({
    id: e.id,
    source: e.source,
    target: e.target,
    kind: EDGE_META[e.kind] ? e.kind : "assoc",
    label: String(e.label || ""),
  }));
  return {
    layout,
    visibility,
    notes,
    edges,
    permissionsYaml: synthesizeProtoPermissionsYaml(),
  };
}

function cacheOfflineState() {
  if (IS_LIVE_SERVER) return;
  try {
    localStorage.setItem(OFFLINE_SIG_KEY, String(state.graph.stateSignature || ""));
    localStorage.setItem(OFFLINE_CACHE_KEY, JSON.stringify(buildStatePayload()));
  } catch (e) {}
}

function restoreOfflineCacheIfFresh() {
  if (IS_LIVE_SERVER) return;
  try {
    const diskSig = String(state.graph.stateSignature || "");
    const cachedSig = localStorage.getItem(OFFLINE_SIG_KEY) || "";
    if (!diskSig || cachedSig !== diskSig) {
      // 多端同步后磁盘状态已变更, 自动清掉旧本机缓存以磁盘为准
      localStorage.removeItem(OFFLINE_CACHE_KEY);
      localStorage.setItem(OFFLINE_SIG_KEY, diskSig);
      return;
    }
    const raw = localStorage.getItem(OFFLINE_CACHE_KEY);
    if (!raw) return;
    const cached = JSON.parse(raw);
    if (!cached || typeof cached !== "object") return;
    if (cached.layout && typeof cached.layout === "object") {
      state.graph.savedLayout = Object.assign({}, state.graph.savedLayout || {}, cached.layout);
    }
    if (cached.visibility && typeof cached.visibility === "object") {
      state.visibility = {};
      Object.keys(cached.visibility).forEach(k => { if (cached.visibility[k]) state.visibility[k] = true; });
    }
    if (cached.notes && typeof cached.notes === "object") {
      state.graph.nodes.forEach(n => {
        if (cached.notes[n.id]) {
          n.note = String(cached.notes[n.id].note || "");
          n.constraints = String(cached.notes[n.id].constraints || "");
          n.pendingDelete = Boolean(cached.notes[n.id].pendingDelete);
        }
      });
    }
    if (Array.isArray(cached.edges)) {
      state.manualEdges = cached.edges.slice();
    }
  } catch (e) {}
}

function markDirty(autoLiveEndpoint = "", autoLiveBody = null) {
  state.dirty = true;
  if (IS_LIVE_SERVER && autoLiveEndpoint && autoLiveBody !== null) {
    fetch(autoLiveEndpoint, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(autoLiveBody),
      keepalive: true,
    }).then(r => {
      if (r.ok) setSaveStatus("已实时写入 Docs/Architecture ✓");
    }).catch(() => {
      setSaveStatus("待保存 · Ctrl+S 落盘");
    });
    return;
  }
  cacheOfflineState();
  setSaveStatus("有未保存修改 · 按 Ctrl+S 存至 Docs/Architecture");
}

/* 多端同步友好 Ctrl+S: 优先直连本地服务写入 Docs/Architecture, 离线文件亦会自动探测本地服务 */
async function probeLocalServerBase() {
  if (IS_LIVE_SERVER) return "";
  try {
    const ctrl = new AbortController();
    const timer = setTimeout(() => ctrl.abort(), 500);
    const resp = await fetch(DEFAULT_SERVER_BASE + "/api/ping", { cache: "no-store", signal: ctrl.signal });
    clearTimeout(timer);
    if (resp.ok) {
      const info = await resp.json();
      if (info && info.app === "CleanSoftTissueArchitectureBoard") return DEFAULT_SERVER_BASE;
    }
  } catch (e) {}
  return null;
}

const HANDLE_DB_NAME = "cst_arch_board_handles_v2";
const HANDLE_STORE_NAME = "handles";

function dirHandleKey() {
  return "docsDir::" + String(location.origin || "file") + "::" + String(location.pathname || "");
}

function openHandleDb() {
  return new Promise((resolve, reject) => {
    if (!window.indexedDB) { reject(new Error("no indexedDB")); return; }
    const req = indexedDB.open(HANDLE_DB_NAME, 1);
    req.onupgradeneeded = () => {
      if (!req.result.objectStoreNames.contains(HANDLE_STORE_NAME)) {
        req.result.createObjectStore(HANDLE_STORE_NAME);
      }
    };
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error);
  });
}

async function ensureDocsDirHandle() {
  if (!window.showDirectoryPicker) return null;
  let handle = state.docsDirHandle;
  if (!handle) {
    try {
      const db = await openHandleDb();
      handle = await new Promise(resolve => {
        const tx = db.transaction(HANDLE_STORE_NAME, "readonly");
        const req = tx.objectStore(HANDLE_STORE_NAME).get(dirHandleKey());
        req.onsuccess = () => resolve(req.result || null);
        req.onerror = () => resolve(null);
      });
      if (handle) state.docsDirHandle = handle;
    } catch (e) {}
  }
  if (handle) {
    try {
      let perm = await handle.queryPermission({ mode: "readwrite" });
      if (perm !== "granted") perm = await handle.requestPermission({ mode: "readwrite" });
      if (perm === "granted") return handle;
    } catch (e) {}
  }
  try {
    const picked = await window.showDirectoryPicker({ id: "cst-arch-docs-v2", mode: "readwrite" });
    state.docsDirHandle = picked;
    const db = await openHandleDb();
    await new Promise(resolve => {
      const tx = db.transaction(HANDLE_STORE_NAME, "readwrite");
      tx.objectStore(HANDLE_STORE_NAME).put(picked, dirHandleKey());
      tx.oncomplete = () => resolve();
      tx.onerror = () => resolve();
    });
    return picked;
  } catch (err) {
    if (err && err.name === "AbortError") throw err;
    return null;
  }
}

async function writeFileInDir(dirHandle, filename, content) {
  const fh = await dirHandle.getFileHandle(filename, { create: true });
  const w = await fh.createWritable();
  await w.write(content);
  await w.close();
}

async function saveAllToDisk() {
  const payload = buildStatePayload();
  state.graph.savedLayout = payload.layout;

  const serverBase = await probeLocalServerBase();
  if (serverBase !== null) {
    setSaveStatus("正在写入 Docs/Architecture...");
    try {
      const resp = await fetch(serverBase + "/api/save_all", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(payload),
      });
      if (!resp.ok) throw new Error("HTTP " + resp.status);
      const data = await resp.json();
      if (data && data.stateSignature) {
        state.graph.stateSignature = data.stateSignature;
      }
      state.dirty = false;
      cacheOfflineState();
      setSaveStatus("已保存至 Docs/Architecture ✓");
      showToast("已保存布局、勾选、备注约束、连线与权限至 Docs/Architecture/");
      return;
    } catch (err) {
      setSaveStatus("保存失败 (本地服务未响应)");
      showToast("保存失败: 请确认 OpenArchitectureBoard.bat 正在运行");
      return;
    }
  }

  // 离线 file:// 且未开服务时, 尝试 File System Access API 直写所选 Docs/Architecture 目录
  if (window.showDirectoryPicker) {
    try {
      const dirHandle = await ensureDocsDirHandle();
      if (dirHandle) {
        await writeFileInDir(dirHandle, "prototype_layout.json", JSON.stringify(payload.layout, null, 2) + "\n");
        await writeFileInDir(dirHandle, "prototype_visibility.json", JSON.stringify(payload.visibility, null, 2) + "\n");
        await writeFileInDir(dirHandle, "prototype_notes.json", JSON.stringify(payload.notes, null, 2) + "\n");
        await writeFileInDir(dirHandle, "prototype_edges.json", JSON.stringify(payload.edges, null, 2) + "\n");
        await writeFileInDir(dirHandle, "prototype_permissions.yaml", payload.permissionsYaml);
        state.dirty = false;
        setSaveStatus("已保存至所选目录 ✓");
        showToast("已直接写入 " + (dirHandle.name || "Docs/Architecture") + "/");
        return;
      }
    } catch (err) {
      if (err && err.name === "AbortError") return;
    }
  }

  cacheOfflineState();
  setSaveStatus("离线未直连 · 请双击 OpenArchitectureBoard.bat");
  showToast("浏览器拦截了 file:// 直写磁盘; 请双击 Docs/Architecture/OpenArchitectureBoard.bat 打开后按 Ctrl+S 即可直存");
}

function synthesizeProtoPermissionsYaml() {
  const byDir = new Map();
  state.graph.nodes.forEach(n => {
    const dirKey = n.fileDir || "(root)";
    if (!byDir.has(dirKey)) byDir.set(dirKey, []);
    byDir.get(dirKey).push(n);
  });
  const lines = [
    "# AI edit permissions (source of truth: Docs/Architecture/prototype_permissions.yaml)",
    "# Ctrl+S saves layout, visibility, notes, edges and permissions to Docs/Architecture/",
    "nodes:",
  ];
  Array.from(byDir.keys()).sort().forEach(dirKey => {
    const list = byDir.get(dirKey);
    if (!list || !list.length) return;
    list.sort((a, b) => a.id.localeCompare(b.id));
    lines.push(`  # --- ${dirKey} ---`);
    list.forEach(n => lines.push(`  ${n.id}: ${n.permission}`));
  });
  return lines.join("\n") + "\n";
}

/* 撤销栈 (支持卡片移动、调宽、连线与打算删除状态) */
function pushUndoSnapshot() {
  const posSnap = {};
  Object.keys(state.pos).forEach(k => { posSnap[k] = { x: state.pos[k].x, y: state.pos[k].y }; });
  const wSnap = Object.assign({}, state.customWidths);
  const edgeSnap = state.manualEdges.map(e => Object.assign({}, e));
  const visSnap = Object.assign({}, state.visibility);
  const delSnap = {};
  state.graph.nodes.forEach(n => { if (n.pendingDelete) delSnap[n.id] = true; });
  state.undoStack.push({ pos: posSnap, widths: wSnap, edges: edgeSnap, visibility: visSnap, pendingDeletes: delSnap });
  if (state.undoStack.length > 50) state.undoStack.shift();
}

function undoBoard() {
  if (!state.undoStack.length) {
    showToast("没有可撤销的操作");
    return;
  }
  const prev = state.undoStack.pop();
  state.pos = prev.pos || {};
  state.customWidths = prev.widths || {};
  state.manualEdges = prev.edges || [];
  if (prev.visibility) state.visibility = Object.assign({}, prev.visibility);
  if (prev.pendingDeletes) {
    state.graph.nodes.forEach(n => {
      n.pendingDelete = Boolean(prev.pendingDeletes[n.id]);
    });
  }
  if (state.selectedEdgeId && !state.manualEdges.some(e => e.id === state.selectedEdgeId)) {
    state.selectedEdgeId = null;
    closeDrawer();
  }
  if (state.selectedNodeId && (!state.nodeMap.has(state.selectedNodeId) || !state.visibility[state.selectedNodeId])) {
    state.selectedNodeId = null;
    closeDrawer();
  }
  renderNodes();
  renderCatalog();
  if (state.selectedNodeId) renderNodeDrawer(state.selectedNodeId, false);
  markDirty("/api/edges", state.manualEdges);
  if (IS_LIVE_SERVER) {
    const payload = buildStatePayload();
    fetch("/api/save_all", { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(payload), keepalive: true }).catch(() => {});
  }
  showToast("已撤销上一步");
}

function visibleNodes() {
  return state.graph.nodes.filter(n => Boolean(state.visibility[n.id]));
}

function isNodeOnCanvas(n) {
  return Boolean(n && state.visibility[n.id]);
}

function visibleManualEdges() {
  const visIds = new Set(visibleNodes().map(n => n.id));
  return state.manualEdges.filter(e => visIds.has(e.source) && visIds.has(e.target));
}

function updateCounters() {
  const shown = visibleNodes();
  document.getElementById("cntNO").textContent = shown.filter(n => n.permission === "NO").length;
  document.getElementById("cntASK").textContent = shown.filter(n => n.permission === "ASK").length;
  document.getElementById("cntYES").textContent = shown.filter(n => n.permission === "YES").length;
  els.catalogCount.textContent = `${shown.length}/${state.graph.nodes.length}`;
}

/* 左侧文件树 */
const TREE_ICON_CHEVRON = `<svg viewBox="0 0 16 16" width="12" height="12" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"><path d="M5.5 3.5L10.5 8L5.5 12.5"/></svg>`;
const TREE_ICON_DIR = `<svg viewBox="0 0 16 16" width="15" height="15" fill="currentColor"><path d="M1.5 3A1.5 1.5 0 0 1 3 1.5h3.17a1.5 1.5 0 0 1 1.06.44l.83.83c.14.14.33.23.53.23H13A1.5 1.5 0 0 1 14.5 4.5v8A1.5 1.5 0 0 1 13 14H3a1.5 1.5 0 0 1-1.5-1.5V3z"/></svg>`;
const TREE_ICON_FILE = `<svg viewBox="0 0 16 16" width="14" height="14" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M3.5 1.8h6l3 3v9.4a.8.8 0 0 1-.8.8H3.5a.8.8 0 0 1-.8-.8V2.6a.8.8 0 0 1 .8-.8z"/><path d="M9.5 1.8v3h3"/></svg>`;

function fileIconClass(name) {
  const lower = String(name || "").toLowerCase();
  if (lower.endsWith(".h")) return "file-h";
  if (lower.endsWith(".lua")) return "file-lua";
  return "";
}

function collectAllDirPaths(treeNodes, out = []) {
  (treeNodes || []).forEach(item => {
    if (item.kind === "dir") {
      out.push(item.path);
      collectAllDirPaths(item.children || [], out);
    }
  });
  return out;
}

function initDefaultTreeExpanded(treeNodes) {
  if (state.hasSavedTreeState) return;
  state.expandedDirs = new Set();
  (treeNodes || []).forEach(item => {
    if (item.kind === "dir") state.expandedDirs.add(item.path);
  });
}

function expandAncestorsOfPath(relPath) {
  const parts = String(relPath || "").split("/");
  const acc = [];
  for (let i = 0; i < parts.length - 1; i++) {
    acc.push(parts[i]);
    state.expandedDirs.add(acc.join("/"));
  }
}

function renderCatalog() {
  updateCounters();
  const prevScroll = els.catalogList.scrollTop;
  const q = state.catalogQuery.trim().toLowerCase();
  const tree = state.graph.fileTree || [];
  const kindLabel = k => ({ class: "class", struct: "struct", enum: "enum", lua: "lua", namespace: "ns", file: "file", table: "table", concept: "idea" }[k] || k);

  const dirNodeIdsMap = new Map();
  const fileNodeIdsMap = new Map();

  function nodeMatches(n) {
    if (!q) return true;
    return n.title.toLowerCase().includes(q)
      || (n.primaryFile || "").toLowerCase().includes(q)
      || (n.note || "").toLowerCase().includes(q)
      || (n.constraints || "").toLowerCase().includes(q)
      || (n.headerComment || "").toLowerCase().includes(q);
  }

  function evaluateNode(item) {
    if (item.kind === "file") {
      if (item.isPairedCpp) {
        if (!state.showPairedCpp) return null;
        if (q && !item.path.toLowerCase().includes(q) && !(item.pairedHeader || "").toLowerCase().includes(q)) return null;
        return { kind: "paired", item, nodeIds: [], selected: 0, total: 0 };
      }
      const allIds = (item.nodeIds || []).filter(id => state.nodeMap.has(id));
      const fileMatch = !q || item.path.toLowerCase().includes(q) || (item.pairedFile || "").toLowerCase().includes(q);
      const visibleIds = fileMatch ? allIds : allIds.filter(id => nodeMatches(state.nodeMap.get(id)));
      if (q && !fileMatch && !visibleIds.length) return null;
      const selected = visibleIds.filter(id => Boolean(state.visibility[id])).length;
      fileNodeIdsMap.set(item.path, visibleIds);
      return { kind: "file", item, nodeIds: visibleIds, selected, total: visibleIds.length };
    }
    const childrenEval = [];
    const subNodeIds = [];
    let selected = 0, total = 0;
    (item.children || []).forEach(ch => {
      const ev = evaluateNode(ch);
      if (!ev) return;
      childrenEval.push(ev);
      if (ev.nodeIds.length) {
        subNodeIds.push(...ev.nodeIds);
        selected += ev.selected;
        total += ev.total;
      }
    });
    if (!childrenEval.length) return null;
    dirNodeIdsMap.set(item.path, subNodeIds);
    return { kind: "dir", item, children: childrenEval, nodeIds: subNodeIds, selected, total };
  }

  function renderNodesHtml(list, depth) {
    let html = "";
    list.forEach(ev => {
      if (ev.kind === "dir") {
        const isOpen = Boolean(q) || state.expandedDirs.has(ev.item.path);
        const hasSel = ev.selected > 0;
        const isChecked = ev.total > 0 && ev.selected === ev.total;
        const isIndet = ev.selected > 0 && ev.selected < ev.total;
        const cbHtml = ev.total > 0
          ? `<input type="checkbox" class="tree-cb" data-dir-cb="${escapeHtml(ev.item.path)}" ${isChecked ? "checked" : ""} data-indet="${isIndet ? "1" : "0"}" />`
          : `<span class="tree-cb-spacer"></span>`;
        const countHtml = ev.total > 0
          ? `<span class="tree-count${hasSel ? " has-on" : ""}">${ev.selected}/${ev.total}</span>`
          : `<span class="tree-count">.cpp</span>`;
        html += `<div class="tree-dir-row${depth === 0 ? " depth-0" : ""}${ev.total > 0 ? "" : " muted"}${hasSel ? " has-selected" : ""}" data-dir-toggle="${escapeHtml(ev.item.path)}" title="${escapeHtml(ev.item.path)}">
          <span class="tree-caret${isOpen ? " is-open" : ""}">${TREE_ICON_CHEVRON}</span>
          ${cbHtml}
          <span class="tree-icon dir">${TREE_ICON_DIR}</span>
          <span class="tree-label">${escapeHtml(ev.item.name)}</span>
          ${countHtml}
        </div>`;
        if (isOpen) {
          html += `<div class="tree-branch${hasSel ? " is-active" : ""}">${renderNodesHtml(ev.children, depth + 1)}</div>`;
        }
        return;
      }
      if (ev.kind === "paired") {
        html += `<div class="tree-paired-row" data-jump-header="${escapeHtml(ev.item.pairedHeader)}" title="配对头文件: ${escapeHtml(ev.item.pairedHeader)}">
          <span class="tree-caret empty">${TREE_ICON_CHEVRON}</span>
          <span class="tree-cb-spacer"></span>
          <span class="tree-icon">${TREE_ICON_FILE}</span>
          <span class="tree-label">${escapeHtml(ev.item.name)}</span>
          <span class="tree-paired-pill">→ .h</span>
        </div>`;
        return;
      }
      const isFileOpen = Boolean(q) || state.expandedFiles.has(ev.item.path);
      const hasSel = ev.selected > 0;
      const isChecked = ev.total > 0 && ev.selected === ev.total;
      const isIndet = ev.selected > 0 && ev.selected < ev.total;
      const singleNode = ev.nodeIds.length === 1 ? state.nodeMap.get(ev.nodeIds[0]) : null;
      const rightBadge = ev.nodeIds.length > 1
        ? `<span class="tree-count${hasSel ? " has-on" : ""}">${ev.selected}/${ev.nodeIds.length}</span>`
        : (singleNode ? `<span class="cat-perm-dot p-${singleNode.permission}"></span><span class="cat-item-kind k-${singleNode.kind}">${kindLabel(singleNode.kind)}</span>` : "");
      html += `<div class="tree-file-row${hasSel ? " has-selected" : ""}" data-file-toggle="${escapeHtml(ev.item.path)}" title="${escapeHtml(ev.item.path)}">
        <span class="tree-caret${isFileOpen ? " is-open" : ""}">${TREE_ICON_CHEVRON}</span>
        <input type="checkbox" class="tree-cb" data-file-cb="${escapeHtml(ev.item.path)}" ${isChecked ? "checked" : ""} data-indet="${isIndet ? "1" : "0"}" />
        <span class="tree-icon ${fileIconClass(ev.item.name)}">${TREE_ICON_FILE}</span>
        <span class="tree-label">${escapeHtml(ev.item.name)}</span>
        ${rightBadge}
      </div>`;
      if (isFileOpen && ev.nodeIds.length) {
        html += `<div class="tree-file-symbols${hasSel ? " has-selected" : ""}">`;
        ev.nodeIds.forEach(nid => {
          const n = state.nodeMap.get(nid);
          if (!n) return;
          const checked = Boolean(state.visibility[n.id]);
          const isSel = state.selectedNodeId === n.id;
          html += `<label class="tree-sym-row${checked ? " is-checked" : ""}${isSel ? " is-selected" : ""}">
            <input type="checkbox" class="tree-cb" data-sym-id="${escapeHtml(n.id)}" ${checked ? "checked" : ""} />
            <span class="cat-perm-dot p-${n.permission}" title="权限: ${n.permission}"></span>
            <span class="tree-sym-name">${escapeHtml(n.title)}</span>
            ${checked ? `<button type="button" class="tree-sym-locate" data-sym-locate="${escapeHtml(n.id)}" title="定位到画布">◎</button>` : ""}
            <span class="cat-item-kind k-${n.kind}">${kindLabel(n.kind)}</span>
          </label>`;
        });
        html += `</div>`;
      }
    });
    return html;
  }

  const pendingDeleteNodes = state.graph.nodes.filter(n => n.pendingDelete && nodeMatches(n));

  let bottomHtml = `<div class="sidebar-bottom-wrap">`;
  if (pendingDeleteNodes.length || !q) {
    bottomHtml += `<div class="delete-group-box">
      <div class="delete-group-head">
        <span>打算删除 (${pendingDeleteNodes.length})</span>
      </div>`;
    if (pendingDeleteNodes.length) {
      pendingDeleteNodes.forEach(n => {
        const checked = Boolean(state.visibility[n.id]);
        const isSel = state.selectedNodeId === n.id;
        bottomHtml += `<label class="tree-sym-row${checked ? " is-checked" : ""}${isSel ? " is-selected" : ""}" title="${escapeHtml(n.primaryFile || n.title)}">
          <input type="checkbox" class="tree-cb" data-sym-id="${escapeHtml(n.id)}" ${checked ? "checked" : ""} />
          <span class="tree-sym-name" style="text-decoration:line-through;color:var(--no-text);">${escapeHtml(n.title)}</span>
          ${checked ? `<button type="button" class="tree-sym-locate" data-sym-locate="${escapeHtml(n.id)}" title="定位到画布">◎</button>` : ""}
          <span class="cat-item-kind k-${escapeHtml(n.kind)}">${escapeHtml(kindLabel(n.kind))}</span>
          <button type="button" class="tree-sym-del" data-unmark-delete="${escapeHtml(n.id)}" title="取消打算删除">↩</button>
        </label>`;
      });
    } else {
      bottomHtml += `<div style="font-size:11px;color:var(--text-muted);padding:2px 4px;">暂无标记删除的类，可点卡片右上角「删」标记</div>`;
    }
    bottomHtml += `</div>`;
  }
  bottomHtml += `</div>`;

  const evalRoot = tree.map(evaluateNode).filter(Boolean);
  const treeHtml = renderNodesHtml(evalRoot, 0);
  if (!treeHtml && !pendingDeleteNodes.length && q) {
    els.catalogList.innerHTML = `<div style="font-size:12px;color:var(--text-muted);padding:12px;">没有匹配项</div>`;
  } else {
    els.catalogList.innerHTML = treeHtml + bottomHtml;
  }
  els.catalogList.querySelectorAll('input[data-indet="1"]').forEach(cb => { cb.indeterminate = true; });

  els.catalogList.querySelectorAll("[data-unmark-delete]").forEach(btn => {
    btn.addEventListener("click", e => {
      e.preventDefault(); e.stopPropagation();
      togglePendingDelete(btn.dataset.unmarkDelete, false);
    });
  });

  els.catalogList.querySelectorAll("[data-dir-toggle]").forEach(row => {
    row.addEventListener("click", e => {
      if (e.target.closest("input")) return;
      const p = row.dataset.dirToggle;
      if (state.expandedDirs.has(p)) state.expandedDirs.delete(p); else state.expandedDirs.add(p);
      state.hasSavedTreeState = true;
      persistViewPrefs();
      renderCatalog();
    });
  });
  els.catalogList.querySelectorAll("[data-file-toggle]").forEach(row => {
    row.addEventListener("click", e => {
      if (e.target.closest("input")) return;
      const p = row.dataset.fileToggle;
      if (state.expandedFiles.has(p)) state.expandedFiles.delete(p); else state.expandedFiles.add(p);
      persistViewPrefs();
      renderCatalog();
    });
  });
  els.catalogList.querySelectorAll("[data-dir-cb]").forEach(cb => {
    cb.addEventListener("click", e => e.stopPropagation());
    cb.addEventListener("change", () => setBatchVisibility(dirNodeIdsMap.get(cb.dataset.dirCb) || [], cb.checked));
  });
  els.catalogList.querySelectorAll("[data-file-cb]").forEach(cb => {
    cb.addEventListener("click", e => e.stopPropagation());
    cb.addEventListener("change", () => {
      const fpath = cb.dataset.fileCb;
      const ids = fileNodeIdsMap.get(fpath) || [];
      if (ids.length === 1) setNodeVisibility(ids[0], cb.checked, { focus: cb.checked });
      else {
        if (cb.checked) state.expandedFiles.add(fpath);
        setBatchVisibility(ids, cb.checked);
      }
    });
  });
  els.catalogList.querySelectorAll("[data-sym-id]").forEach(cb => {
    cb.addEventListener("change", () => setNodeVisibility(cb.dataset.symId, cb.checked, { focus: cb.checked }));
  });
  els.catalogList.querySelectorAll("[data-sym-locate]").forEach(btn => {
    btn.addEventListener("click", e => {
      e.preventDefault(); e.stopPropagation();
      selectNode(btn.dataset.symLocate, true);
    });
  });
  els.catalogList.querySelectorAll("[data-jump-header]").forEach(row => {
    row.addEventListener("click", () => {
      const target = row.dataset.jumpHeader;
      if (!target) return;
      expandAncestorsOfPath(target);
      state.expandedFiles.add(target);
      renderCatalog();
    });
  });
  els.catalogList.scrollTop = prevScroll;
}

function setNodeVisibility(nodeId, visible, opts = {}) {
  const n = state.nodeMap.get(nodeId);
  if (!n) return;
  const wasEmpty = visibleNodes().length === 0;
  if (visible) state.visibility[nodeId] = true;
  else delete state.visibility[nodeId];
  if (!visible && state.selectedNodeId === nodeId) clearSelection();
  markDirty("/api/visibility", buildStatePayload().visibility);
  layoutAndRender(false);
  renderCatalog();
  if (visible && (opts.focus || wasEmpty)) {
    if (visibleNodes().length <= 3) fitToScreen();
    else focusCameraOn(nodeId);
  }
}

function setBatchVisibility(nodeIds, visible) {
  const wasEmpty = visibleNodes().length === 0;
  let changed = 0;
  nodeIds.forEach(id => {
    if (!state.nodeMap.has(id)) return;
    if (Boolean(state.visibility[id]) !== Boolean(visible)) changed++;
    if (visible) state.visibility[id] = true;
    else delete state.visibility[id];
    if (!visible && state.selectedNodeId === id) clearSelection();
  });
  if (!changed) return;
  markDirty("/api/visibility", buildStatePayload().visibility);
  layoutAndRender(false);
  renderCatalog();
  if (visible && wasEmpty && visibleNodes().length) fitToScreen();
}

/* 布局与卡片渲染 */
function computeLayout(ignoreSaved = false) {
  if (ignoreSaved) state.customWidths = {};
  const nodes = visibleNodes();
  const unsavedIds = new Set();
  nodes.forEach((n, idx) => {
    const saved = !ignoreSaved && state.graph.savedLayout ? state.graph.savedLayout[n.id] : null;
    if (saved && typeof saved.x === "number" && typeof saved.y === "number") {
      state.pos[n.id] = { x: saved.x, y: saved.y };
      if (typeof saved.w === "number") state.customWidths[n.id] = clampCardW(saved.w);
      else delete state.customWidths[n.id];
    } else if (!ignoreSaved && state.pos[n.id] && typeof state.pos[n.id].x === "number") {
      // keep current session pos
    } else {
      state.pos[n.id] = { x: 60 + (idx % 4) * (CARD_W + CARD_GAP_X), y: 60 + Math.floor(idx / 4) * 200 };
      unsavedIds.add(n.id);
    }
  });
  state.lastUnsavedIds = unsavedIds;
}

function reflowLayout(ignoreSaved = false) {
  const nodes = visibleNodes();
  if (!nodes.length) {
    state.lastUnsavedIds = new Set();
    renderEdges();
    applyHighlightState();
    return;
  }
  const sorted = nodes.slice().sort((a, b) => (a.primaryFile || "").localeCompare(b.primaryFile || "") || a.title.localeCompare(b.title));
  const unsaved = state.lastUnsavedIds || new Set();

  function placeRows(list, startX, startY, maxCols) {
    let rowY = startY;
    for (let i = 0; i < list.length; i += maxCols) {
      const row = list.slice(i, i + maxCols);
      let curX = startX;
      let rowMaxH = 120;
      row.forEach(n => {
        const d = state.dims[n.id] || { w: CARD_W, h: 140 };
        state.pos[n.id] = { x: snapVal(curX), y: snapVal(rowY) };
        const card = state.cardEls.get(n.id);
        if (card) {
          card.style.left = state.pos[n.id].x + "px";
          card.style.top = state.pos[n.id].y + "px";
        }
        curX += d.w + CARD_GAP_X;
        rowMaxH = Math.max(rowMaxH, d.h);
      });
      rowY += rowMaxH + CARD_GAP_Y;
    }
  }

  const existing = nodes.filter(n => !unsaved.has(n.id));
  if (ignoreSaved || !existing.length) {
    placeRows(sorted, 60, 60, 4);
  } else if (unsaved.size > 0) {
    let minX = Infinity, minY = Infinity, maxRight = -Infinity, maxBottom = -Infinity;
    existing.forEach(n => {
      const p = state.pos[n.id];
      const d = state.dims[n.id] || { w: CARD_W, h: 140 };
      if (!p) return;
      minX = Math.min(minX, p.x);
      minY = Math.min(minY, p.y);
      maxRight = Math.max(maxRight, p.x + d.w);
      maxBottom = Math.max(maxBottom, p.y + d.h);
    });
    const fresh = sorted.filter(n => unsaved.has(n.id));
    const placeRight = Number.isFinite(maxRight) && (maxRight - minX) < 1600 && fresh.length <= 3;
    const ax = placeRight ? maxRight + CARD_GAP_X : (Number.isFinite(minX) ? minX : 60);
    const ay = placeRight ? minY : (Number.isFinite(maxBottom) ? maxBottom + CARD_GAP_Y : 60);
    placeRows(fresh, ax, ay, 4);
  }

  state.lastUnsavedIds = new Set();
  renderEdges();
  applyHighlightState();
}

function layoutAndRender(ignoreSaved = false) {
  computeLayout(ignoreSaved);
  renderNodes();
  reflowLayout(ignoreSaved);
}

function buildCardBodyHtml(n) {
  const note = String(n.note || "").trim();
  const constraints = String(n.constraints || "").trim();
  const fallback = String(n.headerComment || "").trim();
  let html = "";
  if (note) {
    html += `<div class="node-note-block">${escapeHtml(note)}</div>`;
  } else if (fallback) {
    html += `<div class="node-note-block is-fallback">${escapeHtml(fallback)}</div>`;
  } else {
    html += `<div class="node-note-block is-empty">双击卡片写架构备注与设计约束...</div>`;
  }
  if (constraints) {
    html += `<div class="node-constraint-block"><div class="node-constraint-label">设计约束</div>${escapeHtml(constraints)}</div>`;
  }
  return html;
}

function refreshCardContent(nodeId) {
  const card = state.cardEls.get(nodeId);
  const n = state.nodeMap.get(nodeId);
  if (!card || !n) return;
  const body = card.querySelector(".node-body");
  if (body) body.innerHTML = buildCardBodyHtml(n);
  state.dims[nodeId] = { w: card.offsetWidth, h: card.offsetHeight };
  updateConnectedEdges(new Set([nodeId]));
}

function renderNodes() {
  els.nodesLayer.innerHTML = "";
  state.cardEls.clear();
  const nodes = visibleNodes();
  els.emptyCanvasHint.classList.toggle("open", nodes.length === 0);
  const kindLabel = k => ({ class: "class", struct: "struct", enum: "enum", lua: "lua", namespace: "ns", file: "file" }[k] || k);

  nodes.forEach(n => {
    const p = state.pos[n.id] || { x: 60, y: 60 };
    const card = document.createElement("div");
    const isPendingDel = Boolean(n.pendingDelete);
    card.className = `node-card perm-${n.permission} kind-${n.kind}${isPendingDel ? " is-pending-delete" : ""}${state.multiSelected.has(n.id) ? " multi-sel" : ""}`;
    card.dataset.id = n.id;
    card.style.left = p.x + "px";
    card.style.top = p.y + "px";
    card.style.width = (typeof state.customWidths[n.id] === "number" ? state.customWidths[n.id] : CARD_W) + "px";

    const fullPath = n.primaryFile || n.fileDir || "";
    const parts = fullPath.split("/");
    const shortPath = parts.length > 2 ? parts.slice(-2).join("/") : fullPath;
    const permText = n.permission;
    const permTip = "点击切换权限 (NO → ASK → YES)";

    card.innerHTML = `
      <div class="conn-port n" data-port="n" title="按住拖到另一张卡片建立连线"></div>
      <div class="conn-port s" data-port="s" title="按住拖到另一张卡片建立连线"></div>
      <div class="conn-port e" data-port="e" title="按住拖到另一张卡片建立连线"></div>
      <div class="conn-port w" data-port="w" title="按住拖到另一张卡片建立连线"></div>
      <div class="node-head" title="拖动调整位置 · 双击编辑备注与约束 · Shift+点击多选">
        <span class="drag-grip">⋮⋮</span>
        <div class="node-title-wrap">
          <div class="node-title">${escapeHtml(n.title)}</div>
          <div class="node-kind" title="${escapeHtml(fullPath)}">
            <span class="cat-item-kind k-${escapeHtml(n.kind)}">${escapeHtml(kindLabel(n.kind))}</span>
            <span class="node-file-path">${escapeHtml(shortPath)}</span>
          </div>
        </div>
        <div class="node-head-actions">
          ${isPendingDel ? `<span class="pending-delete-pill" title="已标记为打算删除">待删</span>` : ""}
          <span class="perm-badge" title="${permTip}">${escapeHtml(permText)}</span>
          <button type="button" class="card-del-btn${isPendingDel ? " is-on" : ""}" data-toggle-del="${escapeHtml(n.id)}" title="${isPendingDel ? "取消打算删除" : "标记为打算删除"}">删</button>
          <button type="button" class="card-remove-btn" data-remove-card="${escapeHtml(n.id)}" title="从画布移除 (不删除源码)">&times;</button>
        </div>
      </div>
      <div class="node-body">${buildCardBodyHtml(n)}</div>
      <div class="resize-handle e" data-dir="e" title="拖拽调宽 · 双击恢复默认宽度"></div>
      <div class="resize-handle w" data-dir="w" title="拖拽调宽 · 双击恢复默认宽度"></div>
    `;

    attachCardEvents(card, n);
    state.cardEls.set(n.id, card);
    els.nodesLayer.appendChild(card);
  });

  measureCardDims();
  renderEdges();
  applyHighlightState();
  updateCounters();
}

function togglePendingDelete(nodeId, forceVal = null) {
  const n = state.nodeMap.get(nodeId);
  if (!n) return;
  const nextVal = forceVal === null ? !Boolean(n.pendingDelete) : Boolean(forceVal);
  if (Boolean(n.pendingDelete) === nextVal) return;
  pushUndoSnapshot();
  n.pendingDelete = nextVal;
  renderNodes();
  renderCatalog();
  if (state.selectedNodeId === nodeId) renderNodeDrawer(nodeId, false);
  markDirty("/api/note", { id: n.id, note: n.note || "", constraints: n.constraints || "", pendingDelete: n.pendingDelete });
  showToast(nextVal ? `已标记打算删除: ${n.title}` : `已取消打算删除: ${n.title}`);
}

function measureCardDims() {
  state.dims = {};
  els.nodesLayer.querySelectorAll(".node-card").forEach(el => {
    state.dims[el.dataset.id] = { w: el.offsetWidth, h: el.offsetHeight };
  });
}

function setNodePermission(nodeId, perm) {
  const n = state.nodeMap.get(nodeId);
  if (!n) return;
  n.permission = perm;
  const card = state.cardEls.get(nodeId);
  if (card) {
    card.classList.remove("perm-NO", "perm-ASK", "perm-YES");
    card.classList.add("perm-" + perm);
    const badge = card.querySelector(".perm-badge");
    if (badge) badge.textContent = perm;
  }
  updateCounters();
  if (state.catalogOpen) renderCatalog();
  applyHighlightState();
  if (state.selectedNodeId === nodeId) renderNodeDrawer(nodeId);
  markDirty("/api/permission", { id: nodeId, permission: perm, permissionsYaml: synthesizeProtoPermissionsYaml() });
}

/* 主动连线逻辑 */
function createManualEdge(sourceId, targetId, kind = state.newEdgeKind, label = "") {
  if (!sourceId || !targetId || sourceId === targetId) return null;
  pushUndoSnapshot();
  const edge = {
    id: "me_" + Date.now().toString(36) + "_" + Math.random().toString(36).slice(2, 6),
    source: sourceId,
    target: targetId,
    kind: EDGE_META[kind] ? kind : "assoc",
    label: String(label || ""),
  };
  state.manualEdges.push(edge);
  renderEdges();
  selectEdge(edge.id, true);
  markDirty("/api/edges", state.manualEdges);
  showToast("已创建连线，可在右侧填写关系说明");
  return edge;
}

function deleteManualEdge(edgeId) {
  const idx = state.manualEdges.findIndex(e => e.id === edgeId);
  if (idx < 0) return;
  pushUndoSnapshot();
  state.manualEdges.splice(idx, 1);
  if (state.selectedEdgeId === edgeId) {
    state.selectedEdgeId = null;
    closeDrawer();
  }
  renderEdges();
  applyHighlightState();
  if (state.selectedNodeId) renderNodeDrawer(state.selectedNodeId);
  markDirty("/api/edges", state.manualEdges);
  showToast("已删除连线 (Ctrl+Z 可撤销)");
}

function screenToWorld(clientX, clientY) {
  const rect = els.viewport.getBoundingClientRect();
  return {
    x: (clientX - rect.left - state.pan.x) / state.pan.scale,
    y: (clientY - rect.top - state.pan.y) / state.pan.scale,
  };
}

function getPortWorldCoord(nodeId, portDir) {
  const p = state.pos[nodeId];
  const d = state.dims[nodeId] || { w: CARD_W, h: 120 };
  if (!p) return { x: 0, y: 0 };
  if (portDir === "n") return { x: p.x + d.w / 2, y: p.y };
  if (portDir === "s") return { x: p.x + d.w / 2, y: p.y + d.h };
  if (portDir === "w") return { x: p.x, y: p.y + d.h / 2 };
  return { x: p.x + d.w, y: p.y + d.h / 2 };
}

function startPortDrag(sourceId, portDir, startEvent) {
  startEvent.stopPropagation();
  startEvent.preventDefault();
  const startPt = getPortWorldCoord(sourceId, portDir);
  let hoverTargetId = null;
  els.viewport.classList.add("is-connecting");
  els.edgeDraftPath.style.display = "block";

  const drawDraft = (tx, ty) => {
    const dx = tx - startPt.x;
    const dy = ty - startPt.y;
    const bend = Math.max(40, Math.min(160, Math.hypot(dx, dy) * 0.35));
    let c1x = startPt.x, c1y = startPt.y;
    if (portDir === "n") c1y -= bend;
    else if (portDir === "s") c1y += bend;
    else if (portDir === "w") c1x -= bend;
    else c1x += bend;
    els.edgeDraftPath.setAttribute("d", `M ${startPt.x} ${startPt.y} Q ${c1x} ${c1y}, ${tx} ${ty}`);
  };

  const w0 = screenToWorld(startEvent.clientX, startEvent.clientY);
  drawDraft(w0.x, w0.y);

  const onMove = ev => {
    const pt = screenToWorld(ev.clientX, ev.clientY);
    drawDraft(pt.x, pt.y);
    const elUnder = document.elementFromPoint(ev.clientX, ev.clientY);
    const targetCard = elUnder ? elUnder.closest(".node-card") : null;
    const nextTargetId = (targetCard && targetCard.dataset.id !== sourceId) ? targetCard.dataset.id : null;
    if (hoverTargetId !== nextTargetId) {
      if (hoverTargetId) state.cardEls.get(hoverTargetId)?.classList.remove("connect-hover");
      hoverTargetId = nextTargetId;
      if (hoverTargetId) state.cardEls.get(hoverTargetId)?.classList.add("connect-hover");
    }
  };

  const onUp = () => {
    window.removeEventListener("mousemove", onMove);
    window.removeEventListener("mouseup", onUp);
    els.viewport.classList.remove("is-connecting");
    els.edgeDraftPath.style.display = "none";
    if (hoverTargetId) {
      state.cardEls.get(hoverTargetId)?.classList.remove("connect-hover");
      createManualEdge(sourceId, hoverTargetId);
    }
  };

  window.addEventListener("mousemove", onMove);
  window.addEventListener("mouseup", onUp);
}

function attachCardEvents(card, node) {
  // 边缘端口拖拽连线
  card.querySelectorAll(".conn-port").forEach(port => {
    port.addEventListener("mousedown", e => {
      if (e.button !== 0) return;
      startPortDrag(node.id, port.dataset.port || "e", e);
    });
  });

  // 卡片点击 / 拖拽
  card.addEventListener("mousedown", e => {
    if (e.target.closest(".perm-badge") || e.target.closest(".card-del-btn") || e.target.closest(".card-remove-btn") || e.target.closest(".resize-handle") || e.target.closest(".conn-port")) return;
    if (e.button !== 0) return;
    e.stopPropagation();

    const dragIds = state.multiSelected.has(node.id) ? Array.from(state.multiSelected) : [node.id];
    const movedSet = new Set(dragIds);
    const origins = {};
    dragIds.forEach(id => { if (state.pos[id]) origins[id] = { x: state.pos[id].x, y: state.pos[id].y }; });
    const startMx = e.clientX, startMy = e.clientY;
    const isShift = e.shiftKey;
    let moved = false;

    const onMove = ev => {
      const dx = (ev.clientX - startMx) / state.pan.scale;
      const dy = (ev.clientY - startMy) / state.pan.scale;
      if (Math.abs(dx) > 4 || Math.abs(dy) > 4) {
        if (!moved) {
          pushUndoSnapshot();
          dragIds.forEach(id => state.cardEls.get(id)?.classList.add("is-dragging"));
        }
        moved = true;
      }
      if (!moved) return;
      dragIds.forEach(id => {
        if (!origins[id]) return;
        const nx = snapVal(origins[id].x + dx);
        const ny = snapVal(origins[id].y + dy);
        state.pos[id] = { x: nx, y: ny };
        const el = state.cardEls.get(id);
        if (el) { el.style.left = nx + "px"; el.style.top = ny + "px"; }
      });
      updateConnectedEdges(movedSet);
    };

    const onUp = () => {
      window.removeEventListener("mousemove", onMove);
      window.removeEventListener("mouseup", onUp);
      if (moved) {
        dragIds.forEach(id => state.cardEls.get(id)?.classList.remove("is-dragging"));
        state.graph.savedLayout = buildStatePayload().layout;
        markDirty("/api/layout", state.graph.savedLayout);
      } else if (isShift) {
        if (state.multiSelected.has(node.id)) state.multiSelected.delete(node.id);
        else state.multiSelected.add(node.id);
        card.classList.toggle("multi-sel", state.multiSelected.has(node.id));
      } else {
        state.multiSelected.clear();
        state.cardEls.forEach(el => el.classList.remove("multi-sel"));
        selectNode(node.id, false);
      }
    };

    window.addEventListener("mousemove", onMove);
    window.addEventListener("mouseup", onUp);
  });

  // 双击卡片: 打开右侧抽屉并聚焦架构备注输入框
  card.addEventListener("dblclick", e => {
    if (e.target.closest(".perm-badge") || e.target.closest(".card-del-btn") || e.target.closest(".card-remove-btn") || e.target.closest(".resize-handle") || e.target.closest(".conn-port")) return;
    e.stopPropagation();
    selectNode(node.id, false, true);
  });

  // 卡片右上角: 标记/取消打算删除
  const delToggleBtn = card.querySelector("[data-toggle-del]");
  if (delToggleBtn) {
    delToggleBtn.addEventListener("click", e => {
      e.stopPropagation();
      togglePendingDelete(node.id);
    });
  }

  // 卡片右上角: 从画布移除 (不删除源码)
  const removeBtn = card.querySelector("[data-remove-card]");
  if (removeBtn) {
    removeBtn.addEventListener("click", e => {
      e.stopPropagation();
      pushUndoSnapshot();
      setNodeVisibility(node.id, false);
      showToast(`已从画布移除 ${node.title}`);
    });
  }

  // 切换单节点权限
  const permBadge = card.querySelector(".perm-badge");
  if (permBadge) {
    permBadge.addEventListener("click", e => {
      e.stopPropagation();
      const order = ["NO", "ASK", "YES"];
      const next = order[(order.indexOf(node.permission) + 1) % order.length];
      setNodePermission(node.id, next);
    });
  }

  // 左右调宽
  const resizeSet = new Set([node.id]);
  card.querySelectorAll(".resize-handle").forEach(handle => {
    handle.addEventListener("mousedown", e => {
      if (e.button !== 0) return;
      e.stopPropagation(); e.preventDefault();
      const dir = handle.dataset.dir || "e";
      const origPos = state.pos[node.id] || { x: 60, y: 60 };
      const origX = origPos.x;
      const origW = card.offsetWidth;
      const origRight = origX + origW;
      const startMx = e.clientX;
      let resized = false;

      const onMove = ev => {
        const dx = (ev.clientX - startMx) / state.pan.scale;
        if (Math.abs(dx) > 2 && !resized) {
          pushUndoSnapshot();
          card.classList.add("is-resizing");
          resized = true;
        }
        if (!resized) return;
        let nx = origX, nw = origW;
        if (dir === "e") {
          nw = clampCardW(snapVal(origW + dx));
        } else {
          const leftEdge = snapVal(origX + dx);
          nw = clampCardW(origRight - leftEdge);
          nx = origRight - nw;
        }
        state.pos[node.id].x = nx;
        state.customWidths[node.id] = nw;
        card.style.left = nx + "px";
        card.style.width = nw + "px";
        state.dims[node.id] = { w: card.offsetWidth, h: card.offsetHeight };
        updateConnectedEdges(resizeSet);
      };

      const onUp = () => {
        window.removeEventListener("mousemove", onMove);
        window.removeEventListener("mouseup", onUp);
        card.classList.remove("is-resizing");
        if (resized) {
          state.dims[node.id] = { w: card.offsetWidth, h: card.offsetHeight };
          updateConnectedEdges(resizeSet);
          state.graph.savedLayout = buildStatePayload().layout;
          markDirty("/api/layout", state.graph.savedLayout);
        }
      };

      window.addEventListener("mousemove", onMove);
      window.addEventListener("mouseup", onUp);
    });

    handle.addEventListener("dblclick", e => {
      e.stopPropagation();
      if (typeof state.customWidths[node.id] !== "number") return;
      pushUndoSnapshot();
      delete state.customWidths[node.id];
      card.style.width = CARD_W + "px";
      state.dims[node.id] = { w: card.offsetWidth, h: card.offsetHeight };
      updateConnectedEdges(resizeSet);
      state.graph.savedLayout = buildStatePayload().layout;
      markDirty("/api/layout", state.graph.savedLayout);
      showToast("已恢复默认卡片宽度");
    });
  });
}

/* 连线几何与渲染 */
function computeEdgeGeometry(srcId, tgtId, curveOffset = 0) {
  const sp = state.pos[srcId];
  const tp = state.pos[tgtId];
  const sd = state.dims[srcId] || { w: CARD_W, h: 120 };
  const td = state.dims[tgtId] || { w: CARD_W, h: 120 };
  if (!sp || !tp) return null;

  const scx = sp.x + sd.w / 2, scy = sp.y + sd.h / 2;
  const tcx = tp.x + td.w / 2, tcy = tp.y + td.h / 2;
  const dx = tcx - scx, dy = tcy - scy;

  let sx, sy, tx, ty, c1x, c1y, c2x, c2y;
  if (Math.abs(dy) >= Math.abs(dx) * 0.48) {
    if (dy >= 0) { sx = scx; sy = sp.y + sd.h; tx = tcx; ty = tp.y; }
    else { sx = scx; sy = sp.y; tx = tcx; ty = tp.y + td.h; }
    const bend = Math.max(44, Math.min(180, Math.abs(ty - sy) * 0.45));
    c1x = sx; c1y = sy + (dy >= 0 ? bend : -bend);
    c2x = tx; c2y = ty + (dy >= 0 ? -bend : bend);
  } else {
    if (dx >= 0) { sx = sp.x + sd.w; sy = scy; tx = tp.x; ty = tcy; }
    else { sx = sp.x; sy = scy; tx = tp.x + td.w; ty = tcy; }
    const bend = Math.max(44, Math.min(180, Math.abs(tx - sx) * 0.45));
    c1x = sx + (dx >= 0 ? bend : -bend); c1y = sy;
    c2x = tx + (dx >= 0 ? -bend : bend); c2y = ty;
  }

  if (curveOffset) {
    const len = Math.hypot(dx, dy) || 1;
    const sign = srcId < tgtId ? 1 : -1;
    const nx = sign * (-dy / len);
    const ny = sign * (dx / len);
    const shift = curveOffset * 1.6;
    c1x += nx * shift; c1y += ny * shift;
    c2x += nx * shift; c2y += ny * shift;
  }

  const d = `M ${sx} ${sy} C ${c1x} ${c1y}, ${c2x} ${c2y}, ${tx} ${ty}`;
  const mx = 0.125 * sx + 0.375 * c1x + 0.375 * c2x + 0.125 * tx;
  const my = 0.125 * sy + 0.375 * c1y + 0.375 * c2y + 0.125 * ty;
  return { d, mx, my };
}

function measureLabelWidth(text) {
  let units = 0;
  for (const ch of String(text || "")) {
    units += ch.charCodeAt(0) > 255 ? 11.5 : 6.6;
  }
  return Math.max(38, units + 16);
}

function renderEdges() {
  els.edgeHalosGroup.innerHTML = "";
  els.edgesGroup.innerHTML = "";
  els.edgeLabelsGroup.innerHTML = "";
  state.edgeEls.clear();

  const edges = visibleManualEdges();
  const pairBuckets = new Map();
  edges.forEach(e => {
    const key = e.source < e.target ? `${e.source}|${e.target}` : `${e.target}|${e.source}`;
    if (!pairBuckets.has(key)) pairBuckets.set(key, []);
    pairBuckets.get(key).push(e.id);
  });

  edges.forEach(e => {
    const meta = EDGE_META[e.kind] || EDGE_META.assoc;
    const pairKey = e.source < e.target ? `${e.source}|${e.target}` : `${e.target}|${e.source}`;
    const bucket = pairBuckets.get(pairKey) || [e.id];
    const idx = bucket.indexOf(e.id);
    const curveOffset = bucket.length > 1 ? (idx - (bucket.length - 1) / 2) * 26 : 0;

    const geom = computeEdgeGeometry(e.source, e.target, curveOffset);
    if (!geom) return;

    const halo = document.createElementNS("http://www.w3.org/2000/svg", "path");
    halo.setAttribute("d", geom.d);
    halo.setAttribute("class", "edge-halo");
    halo.dataset.id = e.id;
    els.edgeHalosGroup.appendChild(halo);

    const path = document.createElementNS("http://www.w3.org/2000/svg", "path");
    path.setAttribute("d", geom.d);
    path.setAttribute("class", "edge-path");
    path.setAttribute("stroke", meta.color);
    path.setAttribute("stroke-width", "2.3");
    if (meta.dash) path.setAttribute("stroke-dasharray", meta.dash);
    path.setAttribute("marker-end", meta.marker);
    path.dataset.id = e.id;
    els.edgesGroup.appendChild(path);

    const hit = document.createElementNS("http://www.w3.org/2000/svg", "path");
    hit.setAttribute("d", geom.d);
    hit.setAttribute("class", "edge-hit");
    hit.dataset.id = e.id;
    hit.addEventListener("mousedown", ev => { ev.stopPropagation(); });
    hit.addEventListener("click", ev => { ev.stopPropagation(); selectEdge(e.id, false); });
    hit.addEventListener("dblclick", ev => { ev.stopPropagation(); selectEdge(e.id, true); });
    els.edgesGroup.appendChild(hit);

    let entry = { edge: e, halo, path, hit, curveOffset, labelGroup: null, rect: null, text: null, textLen: 0 };
    if (e.label && e.label.trim()) {
      const g = document.createElementNS("http://www.w3.org/2000/svg", "g");
      g.setAttribute("class", "edge-label-group");
      g.dataset.id = e.id;
      const textLen = measureLabelWidth(e.label.trim());
      const rect = document.createElementNS("http://www.w3.org/2000/svg", "rect");
      rect.setAttribute("class", "edge-label-bg");
      rect.setAttribute("x", geom.mx - textLen / 2);
      rect.setAttribute("y", geom.my - 10);
      rect.setAttribute("width", textLen);
      rect.setAttribute("height", 20);
      const txt = document.createElementNS("http://www.w3.org/2000/svg", "text");
      txt.setAttribute("class", "edge-label-text");
      txt.setAttribute("x", geom.mx);
      txt.setAttribute("y", geom.my + 4);
      txt.setAttribute("text-anchor", "middle");
      txt.textContent = e.label.trim();
      g.appendChild(rect);
      g.appendChild(txt);
      g.addEventListener("mousedown", ev => { ev.stopPropagation(); });
      g.addEventListener("click", ev => { ev.stopPropagation(); selectEdge(e.id, false); });
      g.addEventListener("dblclick", ev => { ev.stopPropagation(); selectEdge(e.id, true); });
      els.edgeLabelsGroup.appendChild(g);
      entry.labelGroup = g;
      entry.rect = rect;
      entry.text = txt;
      entry.textLen = textLen;
    }

    state.edgeEls.set(e.id, entry);
  });
  applyHighlightState();
}

function updateConnectedEdges(movedIds) {
  state.edgeEls.forEach(entry => {
    const e = entry.edge;
    if (!movedIds.has(e.source) && !movedIds.has(e.target)) return;
    const geom = computeEdgeGeometry(e.source, e.target, entry.curveOffset || 0);
    if (!geom) return;
    entry.halo.setAttribute("d", geom.d);
    entry.path.setAttribute("d", geom.d);
    entry.hit.setAttribute("d", geom.d);
    if (entry.rect && entry.text) {
      entry.rect.setAttribute("x", geom.mx - entry.textLen / 2);
      entry.rect.setAttribute("y", geom.my - 10);
      entry.text.setAttribute("x", geom.mx);
      entry.text.setAttribute("y", geom.my + 4);
    }
  });
}

function applyHighlightState() {
  state.cardEls.forEach((card, id) => {
    card.classList.remove("selected", "dim");
    if (state.selectedNodeId === id) card.classList.add("selected");
  });
  state.edgeEls.forEach((entry, id) => {
    entry.path.classList.remove("selected", "dim");
    entry.halo.classList.remove("hl");
    if (entry.labelGroup) entry.labelGroup.classList.remove("selected", "dim");
    if (state.selectedEdgeId === id) {
      entry.path.classList.add("selected");
      entry.halo.classList.add("hl");
      if (entry.labelGroup) entry.labelGroup.classList.add("selected");
    }
  });

  if (state.selectedEdgeId) {
    const selEdge = state.manualEdges.find(e => e.id === state.selectedEdgeId);
    if (selEdge) {
      state.cardEls.forEach((card, id) => {
        if (id !== selEdge.source && id !== selEdge.target) card.classList.add("dim");
      });
      state.edgeEls.forEach((entry, id) => {
        if (id !== state.selectedEdgeId) {
          entry.path.classList.add("dim");
          if (entry.labelGroup) entry.labelGroup.classList.add("dim");
        }
      });
    }
    return;
  }

  if (state.selectedNodeId) {
    const relatedNodes = new Set([state.selectedNodeId]);
    const relatedEdges = new Set();
    visibleManualEdges().forEach(e => {
      if (e.source === state.selectedNodeId || e.target === state.selectedNodeId) {
        relatedEdges.add(e.id);
        relatedNodes.add(e.source);
        relatedNodes.add(e.target);
      }
    });
    if (relatedEdges.size > 0) {
      state.cardEls.forEach((card, id) => {
        if (!relatedNodes.has(id)) card.classList.add("dim");
      });
      state.edgeEls.forEach((entry, id) => {
        if (relatedEdges.has(id)) entry.halo.classList.add("hl");
        else {
          entry.path.classList.add("dim");
          if (entry.labelGroup) entry.labelGroup.classList.add("dim");
        }
      });
    }
    return;
  }

  if (state.permFilter) {
    state.cardEls.forEach((card, id) => {
      const n = state.nodeMap.get(id);
      if (n && n.permission !== state.permFilter) card.classList.add("dim");
    });
  }
}

/* 右侧抽屉: 节点编辑 / 连线编辑 */
function openDrawerShell() {
  els.drawer.classList.add("open");
  els.viewport.classList.add("with-drawer");
  els.hudZoom.classList.add("with-drawer");
}

function closeDrawer() {
  els.drawer.classList.remove("open");
  els.viewport.classList.remove("with-drawer");
  els.hudZoom.classList.remove("with-drawer");
}

function clearSelection() {
  state.selectedNodeId = null;
  state.selectedEdgeId = null;
  closeDrawer();
  applyHighlightState();
  if (state.catalogOpen) renderCatalog();
}

function selectNode(nodeId, centerView = false, focusNoteInput = false) {
  state.selectedEdgeId = null;
  state.selectedNodeId = nodeId;
  applyHighlightState();
  renderNodeDrawer(nodeId, focusNoteInput);
  if (state.catalogOpen) renderCatalog();
  if (centerView) focusCameraOn(nodeId);
}

function selectEdge(edgeId, focusLabelInput = false) {
  state.selectedNodeId = null;
  state.selectedEdgeId = edgeId;
  applyHighlightState();
  renderEdgeDrawer(edgeId, focusLabelInput);
  if (state.catalogOpen) renderCatalog();
}

function renderNodeDrawer(nodeId, focusNoteInput = false) {
  const n = state.nodeMap.get(nodeId);
  if (!n) return;
  openDrawerShell();
  els.dTitle.textContent = n.title;

  els.dFiles.innerHTML = "";
  (n.files || []).forEach(f => {
    const chip = document.createElement("div");
    chip.className = "file-chip";
    chip.title = "点击复制相对路径";
    chip.innerHTML = `<span>${escapeHtml(f)}</span><span>复制</span>`;
    chip.addEventListener("click", () => {
      navigator.clipboard?.writeText(f);
      showToast("已复制: " + f);
    });
    els.dFiles.appendChild(chip);
  });

  els.dPermWrap.innerHTML = "";
  ["NO", "ASK", "YES"].forEach(mode => {
    const btn = document.createElement("button");
    btn.className = "perm-opt" + (n.permission === mode ? ` active-${mode}` : "");
    btn.textContent = { NO: "NO 只读", ASK: "ASK 先问", YES: "YES 可改" }[mode];
    btn.addEventListener("click", () => setNodePermission(n.id, mode));
    els.dPermWrap.appendChild(btn);
  });
  const delBtn = document.createElement("button");
  delBtn.className = "perm-opt" + (n.pendingDelete ? " active-NO" : "");
  delBtn.style.flex = "0 0 auto";
  delBtn.style.padding = "0 10px";
  delBtn.textContent = n.pendingDelete ? "✓ 打算删除" : "标记删除";
  delBtn.title = "标记或取消该类在后续重构中打算删除";
  delBtn.addEventListener("click", () => togglePendingDelete(n.id));
  els.dPermWrap.appendChild(delBtn);

  const outEdges = state.manualEdges.filter(e => e.source === n.id);
  const inEdges = state.manualEdges.filter(e => e.target === n.id);
  const allEdges = outEdges.map(e => ({ e, dir: "out" })).concat(inEdges.map(e => ({ e, dir: "in" })));

  const combinedText = composeCombinedNote(n.note, n.constraints);
  const notePlaceholder = [
    "写法教学 (一个框同时写架构备注与硬约束):",
    "1. 普通行 = 架构备注 (定位 / 职责 / 思考):",
    "   例: 负责战斗单位出战序列与回合行动槽调度",
    "2. 以 ! 开头 = 硬设计约束 (卡片橙色高亮, AI 开工前必读):",
    "   例: ! 禁止直接持有 Gameplay 关卡或 UI 实例",
    "   例: ! 跨模块只通过委托对外通知",
    "",
    "小技巧: 只需换行加 ! 即可区分约束, 无需两个框.",
  ].join("\n");

  let html = `
    <div>
      <div class="sec-head"><span>架构备注与设计约束</span></div>
      <textarea id="noteInput" class="note-box" placeholder="${escapeHtml(notePlaceholder)}">${escapeHtml(combinedText)}</textarea>
      <div class="note-help-hint">普通行写入架构备注 (note); 以 <code>!</code> 开头的行自动高亮为设计约束 (constraints).</div>
    </div>
    <div>
      <div class="sec-head">
        <span>手动连线 (${allEdges.length})</span>
      </div>
      <div class="edge-list">
        ${allEdges.length ? allEdges.map(({ e, dir }) => {
          const otherId = dir === "out" ? e.target : e.source;
          const other = state.nodeMap.get(otherId);
          const otherTitle = other ? other.title : otherId;
          const kindName = EDGE_META[e.kind]?.label || e.kind;
          const arrow = dir === "out" ? `→ ${otherTitle}` : `← ${otherTitle}`;
          return `<div class="edge-item" data-pick-edge="${escapeHtml(e.id)}">
            <div class="edge-item-main">
              <div class="edge-item-title">${escapeHtml(arrow)}</div>
              <div class="edge-item-sub">${escapeHtml(kindName)}${e.label ? " · " + escapeHtml(e.label) : ""}</div>
            </div>
            <button type="button" class="btn tiny danger" data-del-edge="${escapeHtml(e.id)}" title="删除此连线">删</button>
          </div>`;
        }).join("") : `<div style="font-size:12px;color:var(--text-muted)">暂无手动连线, 鼠标移到卡片边缘拖出圆点即可连线</div>`}
      </div>
    </div>
  `;

  if (n.headerComment) {
    html += `<div>
      <div class="sec-head"><span>源码顶注释参考 (只读)</span></div>
      <div class="header-hint-box">${escapeHtml(n.headerComment)}</div>
    </div>`;
  }

  els.drawerBody.innerHTML = html;

  const noteInput = document.getElementById("noteInput");

  const saveNotes = (sendNow = false) => {
    const parsed = splitCombinedNote(noteInput.value);
    n.note = parsed.note;
    n.constraints = parsed.constraints;
    refreshCardContent(n.id);
    if (sendNow) {
      markDirty("/api/note", { id: n.id, note: n.note, constraints: n.constraints, pendingDelete: Boolean(n.pendingDelete) });
    } else {
      cacheOfflineState();
      state.dirty = true;
    }
  };

  noteInput.addEventListener("input", () => saveNotes(false));
  noteInput.addEventListener("change", () => saveNotes(true));

  els.drawerBody.querySelectorAll("[data-pick-edge]").forEach(el => {
    el.addEventListener("click", ev => {
      if (ev.target.closest("[data-del-edge]")) return;
      selectEdge(el.dataset.pickEdge, false);
    });
  });
  els.drawerBody.querySelectorAll("[data-del-edge]").forEach(btn => {
    btn.addEventListener("click", ev => {
      ev.stopPropagation();
      deleteManualEdge(btn.dataset.delEdge);
    });
  });

  if (focusNoteInput) {
    noteInput.focus();
    noteInput.setSelectionRange(noteInput.value.length, noteInput.value.length);
  }
}

function renderEdgeDrawer(edgeId, focusLabelInput = false) {
  const edge = state.manualEdges.find(e => e.id === edgeId);
  if (!edge) return;
  openDrawerShell();
  const src = state.nodeMap.get(edge.source);
  const tgt = state.nodeMap.get(edge.target);
  els.dTitle.textContent = "编辑手动连线";
  els.dFiles.innerHTML = `
    <div class="file-chip" id="edgeJumpSrc"><span>起点: ${escapeHtml(src ? src.title : edge.source)}</span><span>定位</span></div>
    <div class="file-chip" id="edgeJumpTgt"><span>终点: ${escapeHtml(tgt ? tgt.title : edge.target)}</span><span>定位</span></div>
  `;
  els.dPermWrap.innerHTML = "";

  els.drawerBody.innerHTML = `
    <div>
      <div class="sec-head"><span>关系说明 (显示在线条中点)</span></div>
      <input id="edgeLabelInput" class="text-input" type="text" placeholder="例: 驱动行动队列 / 派发 SkillTag / 只读引用..." value="${escapeHtml(edge.label || "")}" />
    </div>
    <div>
      <div class="sec-head"><span>关系类型 (悬停查看说明)</span></div>
      <div style="display:grid;grid-template-columns:1fr 1fr;gap:6px;">
        ${Object.keys(EDGE_META).map(k => `<button type="button" class="btn ${edge.kind === k ? "active" : ""}" data-edit-edge-kind="${k}" title="${escapeHtml(EDGE_META[k].desc)}">${escapeHtml(EDGE_META[k].label)}</button>`).join("")}
      </div>
    </div>
    <div style="display:flex;gap:8px;margin-top:4px;">
      <button type="button" id="btnSwapEdge" class="btn" style="flex:1;justify-content:center;">⇄ 反转方向</button>
      <button type="button" id="btnDeleteEdge" class="btn danger" style="flex:1;justify-content:center;">删除连线 (Del)</button>
    </div>
  `;

  document.getElementById("edgeJumpSrc").addEventListener("click", () => selectNode(edge.source, true));
  document.getElementById("edgeJumpTgt").addEventListener("click", () => selectNode(edge.target, true));

  const labelInput = document.getElementById("edgeLabelInput");
  labelInput.addEventListener("input", () => {
    edge.label = labelInput.value;
    renderEdges();
    cacheOfflineState();
    state.dirty = true;
  });
  labelInput.addEventListener("change", () => {
    edge.label = labelInput.value.trim();
    renderEdges();
    markDirty("/api/edges", state.manualEdges);
  });

  els.drawerBody.querySelectorAll("[data-edit-edge-kind]").forEach(btn => {
    btn.addEventListener("click", () => {
      pushUndoSnapshot();
      edge.kind = btn.dataset.editEdgeKind;
      renderEdges();
      renderEdgeDrawer(edge.id, false);
      markDirty("/api/edges", state.manualEdges);
    });
  });

  document.getElementById("btnSwapEdge").addEventListener("click", () => {
    pushUndoSnapshot();
    const tmp = edge.source;
    edge.source = edge.target;
    edge.target = tmp;
    renderEdges();
    renderEdgeDrawer(edge.id, false);
    markDirty("/api/edges", state.manualEdges);
  });

  document.getElementById("btnDeleteEdge").addEventListener("click", () => deleteManualEdge(edge.id));

  if (focusLabelInput) {
    labelInput.focus();
    labelInput.select();
  }
}

/* 相机平移与缩放 */
function updateWorldTransform() {
  els.world.style.transform = `translate(${state.pan.x}px, ${state.pan.y}px) scale(${state.pan.scale})`;
  els.zoomLabel.textContent = Math.round(state.pan.scale * 100) + "%";
}

function fitToScreen() {
  const nodes = visibleNodes();
  if (!nodes.length) return;
  let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
  nodes.forEach(n => {
    const p = state.pos[n.id];
    const d = state.dims[n.id] || { w: CARD_W, h: 120 };
    if (!p) return;
    minX = Math.min(minX, p.x - 40);
    minY = Math.min(minY, p.y - 40);
    maxX = Math.max(maxX, p.x + d.w + 40);
    maxY = Math.max(maxY, p.y + d.h + 40);
  });
  const vw = els.viewport.clientWidth, vh = els.viewport.clientHeight;
  const scale = Math.min(1.0, Math.max(0.25, Math.min(vw / Math.max(1, maxX - minX), vh / Math.max(1, maxY - minY)) * 0.92));
  state.pan.scale = scale;
  state.pan.x = (vw - (maxX - minX) * scale) / 2 - minX * scale;
  state.pan.y = (vh - (maxY - minY) * scale) / 2 - minY * scale;
  updateWorldTransform();
}

function focusCameraOn(nodeId) {
  const p = state.pos[nodeId];
  const d = state.dims[nodeId] || { w: CARD_W, h: 120 };
  if (!p) return;
  const vw = els.viewport.clientWidth, vh = els.viewport.clientHeight;
  const scale = Math.max(state.pan.scale, 0.9);
  state.pan.scale = scale;
  state.pan.x = vw / 2 - (p.x + d.w / 2) * scale;
  state.pan.y = vh / 2 - (p.y + d.h / 2) * scale;
  updateWorldTransform();
}

/* 弹窗与全局搜索 */
function openModal(title, contentHtml, copyText, downloadOpts = null) {
  els.modalTitle.textContent = title;
  els.modalBody.innerHTML = contentHtml;
  els.modalCopy.style.display = copyText ? "inline-flex" : "none";
  els.modalCopy.onclick = () => {
    navigator.clipboard?.writeText(copyText);
    showToast("已复制到剪贴板");
  };
  if (downloadOpts && downloadOpts.content && downloadOpts.filename) {
    els.modalDownload.style.display = "inline-flex";
    els.modalDownload.textContent = "下载 " + downloadOpts.filename;
    els.modalDownload.onclick = () => {
      const blob = new Blob([downloadOpts.content], { type: "text/plain;charset=utf-8" });
      const url = URL.createObjectURL(blob);
      const a = document.createElement("a");
      a.href = url; a.download = downloadOpts.filename; a.click();
      setTimeout(() => URL.revokeObjectURL(url), 1000);
    };
  } else {
    els.modalDownload.style.display = "none";
  }
  els.modalBackdrop.classList.add("open");
}

function handleGlobalSearch(query) {
  const q = query.trim().toLowerCase();
  if (!q) { els.searchResults.classList.remove("open"); return; }
  const r = els.globalSearch.getBoundingClientRect();
  els.searchResults.style.left = Math.max(8, Math.min(window.innerWidth - 350, r.left)) + "px";
  els.searchResults.style.top = (r.bottom + 4) + "px";

  const hits = [];
  state.graph.nodes.forEach(n => {
    if (
      n.title.toLowerCase().includes(q)
      || (n.primaryFile || "").toLowerCase().includes(q)
      || (n.note || "").toLowerCase().includes(q)
      || (n.constraints || "").toLowerCase().includes(q)
      || (n.headerComment || "").toLowerCase().includes(q)
    ) {
      hits.push({ node: n, onCanvas: isNodeOnCanvas(n) });
    }
  });

  if (!hits.length) {
    els.searchResults.innerHTML = `<div class="search-item"><span class="search-item-sub">无匹配结果</span></div>`;
  } else {
    els.searchResults.innerHTML = hits.slice(0, 20).map(h => {
      const badgeStyle = `background:var(--${h.node.permission.toLowerCase()}-bg);color:var(--${h.node.permission.toLowerCase()}-text);border-color:var(--${h.node.permission.toLowerCase()}-border)`;
      const badgeText = h.node.permission;
      return `
      <div class="search-item" data-hit="${escapeHtml(h.node.id)}">
        <div class="search-item-title">
          <span>${escapeHtml(h.node.title)}${!h.onCanvas ? ` <span class="cat-item-kind" style="margin-left:4px;">+ 上画布</span>` : ""}</span>
          <span class="perm-badge" style="${badgeStyle}">${badgeText}</span>
        </div>
        <div class="search-item-sub">${escapeHtml(h.node.note || h.node.constraints || h.node.headerComment || h.node.primaryFile)}</div>
      </div>`;
    }).join("");
    els.searchResults.querySelectorAll("[data-hit]").forEach(el => {
      el.addEventListener("click", () => {
        const id = el.dataset.hit;
        els.searchResults.classList.remove("open");
        const n = state.nodeMap.get(id);
        if (n && !isNodeOnCanvas(n)) setNodeVisibility(id, true, { focus: true });
        selectNode(id, true);
      });
    });
  }
  els.searchResults.classList.add("open");
}

function toggleCatalog(open) {
  state.catalogOpen = typeof open === "boolean" ? open : !state.catalogOpen;
  syncViewPrefsUI();
  persistViewPrefs();
  if (state.catalogOpen) renderCatalog();
}

function bindEvents() {
  let panning = false, marquee = false, leftClick = false, startX = 0, startY = 0, panX = 0, panY = 0, panMoved = false;

  els.viewport.addEventListener("mousedown", e => {
    if (e.target.closest(".empty-canvas-card")) return;
    startX = e.clientX; startY = e.clientY;
    panMoved = false;
    if (e.button === 0) {
      if (e.shiftKey) {
        marquee = true;
        els.marqueeBox.style.display = "block";
        els.marqueeBox.style.left = startX + "px";
        els.marqueeBox.style.top = startY + "px";
        els.marqueeBox.style.width = "0px";
        els.marqueeBox.style.height = "0px";
        return;
      }
      leftClick = true;
      return;
    }
    if (e.button !== 2) return;
    e.preventDefault();
    panning = true;
    panX = state.pan.x; panY = state.pan.y;
    els.viewport.classList.add("dragging");
  });

  els.viewport.addEventListener("contextmenu", e => e.preventDefault());

  window.addEventListener("mousemove", e => {
    if (marquee) {
      els.marqueeBox.style.left = Math.min(startX, e.clientX) + "px";
      els.marqueeBox.style.top = Math.min(startY, e.clientY) + "px";
      els.marqueeBox.style.width = Math.abs(e.clientX - startX) + "px";
      els.marqueeBox.style.height = Math.abs(e.clientY - startY) + "px";
      return;
    }
    if (!panning) return;
    const dx = e.clientX - startX, dy = e.clientY - startY;
    if (Math.abs(dx) > 4 || Math.abs(dy) > 4) panMoved = true;
    state.pan.x = panX + dx;
    state.pan.y = panY + dy;
    updateWorldTransform();
  });

  window.addEventListener("mouseup", e => {
    if (marquee) {
      marquee = false;
      els.marqueeBox.style.display = "none";
      const rx1 = Math.min(startX, e.clientX), ry1 = Math.min(startY, e.clientY);
      const rx2 = Math.max(startX, e.clientX), ry2 = Math.max(startY, e.clientY);
      state.multiSelected.clear();
      state.cardEls.forEach((card, id) => {
        const cr = card.getBoundingClientRect();
        const hit = !(cr.right < rx1 || cr.left > rx2 || cr.bottom < ry1 || cr.top > ry2);
        if (hit) state.multiSelected.add(id);
        card.classList.toggle("multi-sel", hit);
      });
      return;
    }
    if (panning) {
      panning = false;
      els.viewport.classList.remove("dragging");
      if (!panMoved && !e.target.closest(".node-card")) clearSelection();
      return;
    }
    if (!leftClick) return;
    leftClick = false;
    if (!e.target.closest(".node-card") && !e.target.closest(".edge-hit") && !e.target.closest(".edge-label-group")) {
      state.multiSelected.clear();
      state.cardEls.forEach(el => el.classList.remove("multi-sel"));
      clearSelection();
    }
  });

  els.viewport.addEventListener("wheel", e => {
    e.preventDefault();
    const rect = els.viewport.getBoundingClientRect();
    const mx = e.clientX - rect.left, my = e.clientY - rect.top;
    const factor = e.deltaY < 0 ? 1.1 : 0.9;
    const nextScale = Math.min(2.0, Math.max(0.22, state.pan.scale * factor));
    state.pan.x = mx - (mx - state.pan.x) * (nextScale / state.pan.scale);
    state.pan.y = my - (my - state.pan.y) * (nextScale / state.pan.scale);
    state.pan.scale = nextScale;
    updateWorldTransform();
  }, { passive: false });

  // 顶栏与侧栏按钮
  els.btnCatalog.addEventListener("click", () => toggleCatalog());
  document.getElementById("catalogClose").addEventListener("click", () => toggleCatalog(false));
  document.getElementById("btnEmptyOpenTree").addEventListener("click", () => toggleCatalog(true));
  els.catalogSearch.addEventListener("input", e => { state.catalogQuery = e.target.value; renderCatalog(); });

  document.getElementById("btnTreeExpandAll").addEventListener("click", () => {
    state.expandedDirs = new Set(collectAllDirPaths(state.graph.fileTree || []));
    state.hasSavedTreeState = true;
    persistViewPrefs();
    renderCatalog();
  });
  document.getElementById("btnTreeCollapseAll").addEventListener("click", () => {
    state.expandedDirs = new Set();
    state.expandedFiles = new Set();
    (state.graph.fileTree || []).forEach(i => { if (i.kind === "dir") state.expandedDirs.add(i.path); });
    state.hasSavedTreeState = true;
    persistViewPrefs();
    renderCatalog();
  });
  els.btnTogglePairedCpp.addEventListener("click", () => {
    state.showPairedCpp = !state.showPairedCpp;
    syncViewPrefsUI();
    persistViewPrefs();
    renderCatalog();
  });
  document.getElementById("btnCatClearAll").addEventListener("click", () => {
    state.visibility = {};
    clearSelection();
    markDirty("/api/visibility", {});
    layoutAndRender(false);
    renderCatalog();
  });

  els.catalogResizer.addEventListener("mousedown", e => {
    if (e.button !== 0) return;
    e.preventDefault(); e.stopPropagation();
    const startX = e.clientX, startW = state.catalogWidth;
    els.catalogResizer.classList.add("dragging");
    const onMove = ev => applyCatalogWidth(startW + (ev.clientX - startX));
    const onUp = () => {
      window.removeEventListener("mousemove", onMove);
      window.removeEventListener("mouseup", onUp);
      els.catalogResizer.classList.remove("dragging");
      persistViewPrefs();
    };
    window.addEventListener("mousemove", onMove);
    window.addEventListener("mouseup", onUp);
  });

  document.querySelectorAll("[data-new-edge-kind]").forEach(btn => {
    btn.addEventListener("click", () => {
      state.newEdgeKind = btn.dataset.newEdgeKind;
      syncViewPrefsUI();
      persistViewPrefs();
    });
  });

  document.querySelectorAll("#permFilters .stat-pill").forEach(pill => {
    pill.addEventListener("click", () => {
      const p = pill.dataset.perm;
      state.permFilter = state.permFilter === p ? null : p;
      document.querySelectorAll("#permFilters .stat-pill").forEach(el => {
        el.classList.toggle("dim", Boolean(state.permFilter && el.dataset.perm !== state.permFilter));
      });
      if (state.selectedNodeId || state.selectedEdgeId) clearSelection();
      else applyHighlightState();
    });
  });

  document.getElementById("dClose").addEventListener("click", clearSelection);
  document.getElementById("btnSnap").addEventListener("click", () => {
    state.snapGrid = !state.snapGrid;
    syncViewPrefsUI();
    persistViewPrefs();
  });
  document.getElementById("btnSaveAll").addEventListener("click", saveAllToDisk);
  document.getElementById("btnZoomIn").addEventListener("click", () => { state.pan.scale = Math.min(2.0, state.pan.scale * 1.15); updateWorldTransform(); });
  document.getElementById("btnZoomOut").addEventListener("click", () => { state.pan.scale = Math.max(0.22, state.pan.scale / 1.15); updateWorldTransform(); });
  document.getElementById("btnFit").addEventListener("click", fitToScreen);
  document.getElementById("btnResetLayout").addEventListener("click", () => {
    if (!visibleNodes().length) return;
    pushUndoSnapshot();
    layoutAndRender(true);
    state.graph.savedLayout = buildStatePayload().layout;
    markDirty("/api/layout", state.graph.savedLayout);
    fitToScreen();
    showToast("已整理排版 (Ctrl+Z 可撤销)");
  });

  document.getElementById("btnYaml").addEventListener("click", () => {
    const yaml = synthesizeProtoPermissionsYaml();
    openModal(
      "prototype_permissions.yaml (AI 改动权限唯一真源)",
      `<pre class="code-pre">${escapeHtml(yaml)}</pre>`,
      yaml,
      { filename: "prototype_permissions.yaml", content: yaml }
    );
  });

  document.getElementById("btnLayerCheck").addEventListener("click", () => {
    const violations = state.graph.violations || [];
    let html = `<div style="display:flex;flex-direction:column;gap:12px;font-size:13px;">`;
    html += `<div style="color:var(--text-muted);line-height:1.5;">检查规则: <code>Base/</code> 底层模块只能被上层调用, 不能反向 <code>#include</code> <code>Gameplay/</code>、<code>Editor/</code> 或 <code>Lua/</code> 模块, 确保单向依赖.</div>`;
    html += `<div><b>越层依赖结果</b>: ${
      violations.length ? `<span style="color:var(--no-border)">发现 ${violations.length} 处反向依赖</span>` : `<span style="color:var(--yes-border)">0 处违规, 分层单向健康</span>`
    }</div>`;
    if (violations.length) {
      html += `<pre class="code-pre">${escapeHtml(violations.map(v => `${v.sourceFile}  -->  ${v.targetFile}`).join("\n"))}</pre>`;
    }
    html += `<div style="font-size:12px;color:var(--text-muted)">扫描时间: ${escapeHtml(state.graph.generatedAt)} · 节点总数: ${state.graph.nodes.length} · 手动连线: ${state.manualEdges.length}</div></div>`;
    openModal("越层检查 (Base 反向依赖扫描)", html, "");
  });

  document.getElementById("btnPermCheck").addEventListener("click", () => {
    const orphans = state.graph.orphanPerms || [];
    const counts = { NO: 0, ASK: 0, YES: 0 };
    state.graph.nodes.forEach(n => { if (counts[n.permission] !== undefined) counts[n.permission]++; });
    let html = `<div style="display:flex;flex-direction:column;gap:12px;font-size:13px;">`;
    html += `<div style="color:var(--text-muted);line-height:1.5;">检查规则: 核对 <code>Docs/Architecture/prototype_permissions.yaml</code> 中记录的节点与当前源码是否一致. 源码改名或删除后残留的旧 key 会在此列出.</div>`;
    html += `<div><b>当前权限分布</b>: NO (只读) <b>${counts.NO}</b> · ASK (先问) <b>${counts.ASK}</b> · YES (可改) <b>${counts.YES}</b></div>`;
    html += `<div><b>YAML 失效旧条目</b>: ${
      orphans.length ? `<span style="color:var(--ask-border)">发现 ${orphans.length} 条 (按 Ctrl+S 保存时会自动清理)</span>` : `<span style="color:var(--yes-border)">0 条失效, 清单与源码完全一致</span>`
    }</div>`;
    if (orphans.length) {
      html += `<pre class="code-pre">${escapeHtml(orphans.join("\n"))}</pre>`;
    }
    html += `<div style="font-size:12px;color:var(--text-muted)">扫描时间: ${escapeHtml(state.graph.generatedAt)} · 已收录源码节点: ${state.graph.nodes.length}</div></div>`;
    openModal("权限检查 (prototype_permissions.yaml 核对)", html, orphans.join("\n"));
  });

  document.getElementById("btnTheme").addEventListener("click", () => {
    const isDark = document.documentElement.getAttribute("data-theme") === "dark";
    document.documentElement.setAttribute("data-theme", isDark ? "light" : "dark");
    syncViewPrefsUI();
    persistViewPrefs();
  });

  if (IS_LIVE_SERVER) {
    const btnRescan = document.getElementById("btnRescan");
    btnRescan.style.display = "inline-flex";
    btnRescan.addEventListener("click", async () => {
      const resp = await fetch("/api/graph", { cache: "no-store" });
      const fresh = await resp.json();
      initFromGraph(fresh);
      showToast("已重新扫描源码 (" + fresh.generatedAt + ")");
    });
  }

  els.globalSearch.addEventListener("input", e => handleGlobalSearch(e.target.value));
  els.globalSearch.addEventListener("focus", () => { if (els.globalSearch.value.trim()) handleGlobalSearch(els.globalSearch.value); });
  document.addEventListener("click", e => {
    if (!e.target.closest(".search-wrap") && !e.target.closest("#searchResults")) {
      els.searchResults.classList.remove("open");
    }
  });
  document.getElementById("modalClose").addEventListener("click", () => els.modalBackdrop.classList.remove("open"));
  els.modalBackdrop.addEventListener("click", e => { if (e.target === els.modalBackdrop) els.modalBackdrop.classList.remove("open"); });

  window.addEventListener("keydown", e => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "s") {
      e.preventDefault();
      saveAllToDisk();
      return;
    }
    const inInput = e.target && (e.target.tagName === "INPUT" || e.target.tagName === "TEXTAREA");
    if (inInput) {
      if (e.key === "Escape") e.target.blur();
      return;
    }
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "k") {
      e.preventDefault();
      els.globalSearch.focus();
      els.globalSearch.select();
    } else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z") {
      e.preventDefault();
      undoBoard();
    } else if ((e.key === "Delete" || e.key === "Backspace") && state.selectedEdgeId) {
      e.preventDefault();
      deleteManualEdge(state.selectedEdgeId);
    } else if (e.key === "Escape") {
      els.modalBackdrop.classList.remove("open");
      els.searchResults.classList.remove("open");
      state.multiSelected.clear();
      state.cardEls.forEach(el => el.classList.remove("multi-sel"));
      clearSelection();
    }
  });
}

function initFromGraph(graphData) {
  state.graph = graphData;
  state.nodeMap = new Map(graphData.nodes.map(n => [n.id, n]));
  state.visibility = {};
  if (graphData.savedVisibility && typeof graphData.savedVisibility === "object") {
    Object.keys(graphData.savedVisibility).forEach(k => {
      if (graphData.savedVisibility[k] && state.nodeMap.has(k)) state.visibility[k] = true;
    });
  }
  state.manualEdges = Array.isArray(graphData.manualEdges) ? graphData.manualEdges.map(e => Object.assign({}, e)) : [];

  loadViewPrefs();
  initDefaultTreeExpanded(graphData.fileTree || []);
  syncViewPrefsUI();
  restoreOfflineCacheIfFresh();

  Object.keys(state.visibility).forEach(k => {
    if (!state.nodeMap.has(k)) delete state.visibility[k];
  });
  state.manualEdges = state.manualEdges.filter(e => state.nodeMap.has(e.source) && state.nodeMap.has(e.target));

  layoutAndRender(false);
  renderCatalog();
  if (visibleNodes().length) {
    fitToScreen();
    requestAnimationFrame(() => {
      measureCardDims();
      renderEdges();
      fitToScreen();
    });
  } else {
    state.pan = { x: 40, y: 30, scale: 0.92 };
    updateWorldTransform();
  }

  setSaveStatus(IS_LIVE_SERVER ? "实时模式 · Ctrl+S 直存 Docs/Architecture ✓" : "离线模式 · 用 OpenArchitectureBoard.bat 可直存");
}

bindEvents();
initFromGraph(INITIAL_GRAPH);
</script>
</body>
</html>
"""


def render_html(graph: dict, is_live_server: bool = False) -> str:
    payload = json.dumps(graph, ensure_ascii=False).replace("</script>", "<\\/script>")
    return (
        HTML_TEMPLATE.replace("__GRAPH_JSON__", payload).replace(
            "__IS_LIVE_SERVER__", "true" if is_live_server else "false"
        )
    )


def write_standalone_html(graph: dict) -> Path:
    DOCS_DIR.mkdir(parents=True, exist_ok=True)
    write_utf8(OUTPUT_HTML_PATH, render_html(graph, is_live_server=False))
    return OUTPUT_HTML_PATH


# ---------------------------------------------------------------- 本地实时服务 (--serve)


def is_board_server_running(port: int) -> bool:
    url = "http://127.0.0.1:%d/api/ping" % port
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    try:
        with opener.open(url, timeout=0.6) as resp:
            if resp.status != 200:
                return False
            data = json.loads(resp.read().decode("utf-8", errors="replace"))
            return isinstance(data, dict) and data.get("app") == "CleanSoftTissueArchitectureBoard"
    except Exception:
        return False


class BoardHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        return

    def _send_cors_headers(self) -> None:
        self.send_header("Access-Control-Allow-Origin", "*")
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")

    def _send_json(self, obj: dict, status: int = HTTPStatus.OK) -> None:
        raw = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self._send_cors_headers()
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def do_OPTIONS(self):
        self.send_response(HTTPStatus.NO_CONTENT)
        self._send_cors_headers()
        self.end_headers()

    def do_GET(self):
        route = urllib.parse.urlsplit(self.path).path
        if route in ("/", "/index.html"):
            graph = build_graph_data()
            raw = render_html(graph, is_live_server=True).encode("utf-8")
            self.send_response(HTTPStatus.OK)
            self._send_cors_headers()
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)
            return
        if route == "/api/ping":
            self._send_json(
                {
                    "ok": True,
                    "app": "CleanSoftTissueArchitectureBoard",
                    "docsDir": DOCS_DIR.relative_to(REPO_DIR).as_posix(),
                }
            )
            return
        if route == "/api/graph":
            self._send_json(build_graph_data())
            return
        self.send_error(HTTPStatus.NOT_FOUND)

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        body = self.rfile.read(length).decode("utf-8", errors="replace")
        try:
            data = json.loads(body) if body else {}
        except json.JSONDecodeError:
            self.send_error(HTTPStatus.BAD_REQUEST)
            return

        if self.path == "/api/save_all":
            layout_data = data.get("layout")
            vis_data = data.get("visibility")
            notes_data = data.get("notes")
            edges_data = data.get("edges")
            yaml_text = data.get("permissionsYaml")
            if isinstance(yaml_text, str):
                write_proto_permissions_yaml(yaml_text)
            if isinstance(layout_data, dict):
                write_json_file(PROTO_LAYOUT_PATH, normalize_layout_map(layout_data))
            if isinstance(vis_data, dict):
                write_json_file(PROTO_VISIBILITY_PATH, {str(k): True for k, v in vis_data.items() if v})
            if isinstance(notes_data, dict):
                write_json_file(PROTO_NOTES_PATH, normalize_notes_map(notes_data))
            if isinstance(edges_data, list):
                write_json_file(PROTO_EDGES_PATH, normalize_edges_list(edges_data))
            fresh = build_graph_data()
            write_standalone_html(fresh)
            self._send_json({"ok": True, "stateSignature": fresh["stateSignature"]})
            return

        if self.path == "/api/permission":
            yaml_text = data.get("permissionsYaml")
            if isinstance(yaml_text, str) and write_proto_permissions_yaml(yaml_text):
                self._send_json({"ok": True})
                return
            node_id = str(data.get("id", ""))
            perm = str(data.get("permission", ""))
            if node_id and perm in ("NO", "ASK", "YES"):
                perms = read_proto_permissions()
                perms[node_id] = perm
                write_proto_permissions(perms)
                self._send_json({"ok": True})
                return

        if self.path == "/api/layout" and isinstance(data, dict):
            write_json_file(PROTO_LAYOUT_PATH, normalize_layout_map(data))
            self._send_json({"ok": True})
            return

        if self.path == "/api/visibility" and isinstance(data, dict):
            write_json_file(PROTO_VISIBILITY_PATH, {str(k): True for k, v in data.items() if v})
            self._send_json({"ok": True})
            return

        if self.path == "/api/note" and isinstance(data, dict):
            node_id = str(data.get("id", ""))
            if node_id:
                notes = normalize_notes_map(read_json_dict(PROTO_NOTES_PATH))
                note_val = str(data.get("note", "") or "")
                cons_val = str(data.get("constraints", "") or "")
                pending_del = bool(data.get("pendingDelete", False))
                if note_val.strip() or cons_val.strip() or pending_del:
                    entry = {"note": note_val, "constraints": cons_val}
                    if pending_del:
                        entry["pendingDelete"] = True
                    notes[node_id] = entry
                else:
                    notes.pop(node_id, None)
                write_json_file(PROTO_NOTES_PATH, notes)
                self._send_json({"ok": True})
                return

        if self.path == "/api/edges" and isinstance(data, list):
            write_json_file(PROTO_EDGES_PATH, normalize_edges_list(data))
            self._send_json({"ok": True})
            return

        self.send_error(HTTPStatus.BAD_REQUEST)


def main() -> int:
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except (AttributeError, ValueError):
        pass

    parser = argparse.ArgumentParser(description="CleanSoftTissue architecture whiteboard")
    parser.add_argument("--serve", action="store_true", help="start local web server for live editing and Ctrl+S save")
    parser.add_argument("--port", type=int, default=8765, help="local server port")
    parser.add_argument("--no-open", action="store_true", help="do not open browser automatically")
    args = parser.parse_args()

    graph = build_graph_data()
    out_path = write_standalone_html(graph)
    print(
        "GENERATED %s | nodes=%d manualEdges=%d violations=%d"
        % (
            out_path.relative_to(REPO_DIR).as_posix(),
            len(graph["nodes"]),
            len(graph["manualEdges"]),
            len(graph["violations"]),
        )
    )

    if args.serve:
        url = "http://127.0.0.1:%d/" % args.port
        if is_board_server_running(args.port):
            print("ALREADY SERVING %s" % url)
            if not args.no_open:
                webbrowser.open(url)
            return 0
        print("SERVING %s (Ctrl+C to stop)" % url)
        server = ThreadingHTTPServer(("127.0.0.1", args.port), BoardHandler)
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
