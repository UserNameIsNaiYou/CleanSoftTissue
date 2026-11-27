#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""CleanSoftTissue 交互式架构看板生成与本地服务脚本.

功能:
    1. 自动扫描 Source/CleanSoftTissue 下全部 C++ 头文件/源文件与 Lua 脚本, 抽取:
       - 类 / 结构体 / 枚举 / 委托 / 成员变量 / 成员函数 / Lua 函数与注释
       - 继承 (inherits), 接口实现 (implements), 组合持有 (hasA), 以及 #include / Lua 引用关系 (uses)
       - 跨层依赖与双向/循环依赖检测
    2. 以 Docs/Architecture/prototype_permissions.yaml 作为 AI 改动权限唯一真源 (未收录节点默认 NO).
    3. 生成单文件零外部依赖的 Docs/Architecture/ArchitectureBoard.html, 可双击离线打开;
       也可通过 --serve 启动本地服务, 支持实时重新扫描与 Ctrl+S 一键直写布局和权限 YAML.

用法 (在仓库根或 Docs/Architecture 目录下运行均可):
    python Docs/Architecture/architecture_board.py
    python Docs/Architecture/architecture_board.py --serve
    python Docs/Architecture/architecture_board.py --serve --port 8765 --no-open
"""

from __future__ import annotations

import argparse
import json
import re
import sys
import urllib.parse
import urllib.request
import webbrowser
from collections import defaultdict
from dataclasses import dataclass, field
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

MACRO_REMOVE = re.compile(
    r"\b(GENERATED_BODY|GENERATED_UCLASS_BODY|GENERATED_USTRUCT_BODY|ATTRIBUTE_ACCESSORS|UMETA|UPARAM)\s*\("
)
MACRO_KEEP = re.compile(r"\b(UPROPERTY|UFUNCTION)\s*\(")


# ---------------------------------------------------------------- 基础工具


def read_text(path: Path) -> str:
    """读取文本并统一换行."""
    return path.read_text(encoding="utf-8-sig", errors="replace").replace("\r\n", "\n").replace("\r", "\n")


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


def has_top_level_paren(text: str) -> int:
    """在尖括号深度为 0 的位置查找首个 '(' 的偏移, 避免把 TFunction<void(FName)> 误判为函数."""
    angle_depth = 0
    for index, ch in enumerate(text):
        if ch == "<":
            angle_depth += 1
        elif ch == ">":
            angle_depth = max(0, angle_depth - 1)
        elif ch == "(" and angle_depth == 0:
            return index
    return -1


def blank_comments(text: str) -> str:
    """把注释替换为空格, 保持字符偏移不变."""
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


def blank_invocations(text: str, pattern: re.Pattern, record: bool = False):
    """把宏调用替换为空格, 可选记录位置与宏名."""
    spans = []
    index = 0
    while True:
        match = pattern.search(text, index)
        if not match:
            break
        open_index = text.find("(", match.start())
        close_index = find_matching(text, open_index, "(", ")")
        if close_index < 0:
            break
        spans.append((match.start(), close_index + 1, match.group(1)))
        index = close_index + 1
    if spans:
        out = list(text)
        for start, end, _ in spans:
            for pos in range(start, end):
                if out[pos] != "\n":
                    out[pos] = " "
        text = "".join(out)
    return (text, spans) if record else text


def leading_comment(text: str, offset: int) -> str:
    """取声明上方连续 // 注释."""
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
    return sanitize(" ".join(collected), 120)


def trailing_comment(text: str, offset: int) -> str:
    """取声明行尾 // 注释."""
    line_end = text.find("\n", offset)
    if line_end < 0:
        line_end = len(text)
    segment = text[offset:line_end]
    index = segment.find("//")
    if index < 0:
        return ""
    return sanitize(segment[index + 2 :], 100)


def pick_member_comment(text: str, macro_anchor: int, decl_start: int, end_offset: int) -> str:
    """统一抽取成员注释: 优先取宏上方连续 // (或宏与声明之间的 //), 无则取同行行尾 //."""
    above = leading_comment(text, macro_anchor)
    if not above and decl_start > macro_anchor:
        above = leading_comment(text, decl_start)
    inline = trailing_comment(text, end_offset)
    return above or inline


def skip_space(text: str, index: int) -> int:
    while index < len(text) and text[index] in " \t\n\r":
        index += 1
    return index


def read_identifier(text: str, index: int) -> str:
    match = re.compile(r"[A-Za-z_]\w*").search(text, index)
    return match.group(0) if match else ""


def skip_api_macro(text: str, index: int) -> int:
    match = re.compile(r"\s*([A-Za-z_]\w*)\s+").match(text, index)
    if match and re.fullmatch(r"[A-Z][A-Z0-9_]{2,}", match.group(1)):
        return match.end()
    return index


def split_top_level(text: str, delimiter: str = ",") -> list:
    """按顶层分隔符切分, 忽略模板与括号内部."""
    parts = []
    depth_angle = 0
    depth_round = 0
    depth_brace = 0
    start = 0
    for index, ch in enumerate(text):
        if ch == "<":
            depth_angle += 1
        elif ch == ">":
            depth_angle = max(0, depth_angle - 1)
        elif ch == "(":
            depth_round += 1
        elif ch == ")":
            depth_round = max(0, depth_round - 1)
        elif ch == "{":
            depth_brace += 1
        elif ch == "}":
            depth_brace = max(0, depth_brace - 1)
        elif ch == delimiter and depth_angle == 0 and depth_round == 0 and depth_brace == 0:
            parts.append(text[start:index])
            start = index + 1
    parts.append(text[start:])
    return parts


# ---------------------------------------------------------------- C++ / Lua 源码解析


@dataclass
class Member:
    kind: str
    visibility: str
    name: str
    type_text: str = ""
    params: list = field(default_factory=list)
    desc: str = ""
    is_property: bool = False
    is_ufunction: bool = False


@dataclass
class TypeInfo:
    name: str
    kind: str
    header: str
    comment: str = ""
    parents: list = field(default_factory=list)
    members: list = field(default_factory=list)
    enum_items: list = field(default_factory=list)


@dataclass
class HeaderInfo:
    rel: str
    types: list = field(default_factory=list)
    delegates: list = field(default_factory=list)
    includes: list = field(default_factory=list)


def format_param(param: str) -> str:
    """将形参格式化为 name: Type."""
    param = re.sub(r"\s*=\s*.*$", "", param.strip())
    if not param or param == "void":
        return ""
    name_match = re.search(r"([A-Za-z_]\w*)\s*$", param)
    if not name_match:
        return sanitize(param, 48)
    name = name_match.group(1)
    type_text = param[: name_match.start(1)].strip().strip("&*").strip()
    type_text = re.sub(r"^(const|class|struct|enum)\s+", "", type_text)
    type_text = re.sub(r"^(const|class|struct|enum)\s+", "", type_text)
    if not type_text:
        return sanitize(name, 48)
    return sanitize("%s: %s" % (name, type_text), 88)


def parse_function(raw: str, visibility: str, desc: str, is_ufunction: bool = False) -> Member | None:
    """解析成员函数声明."""
    open_index = has_top_level_paren(raw)
    if open_index < 0:
        return None
    before_paren = raw[:open_index].rstrip()
    name_match = re.search(r"([~]?[A-Za-z_]\w*)$", before_paren)
    if not name_match:
        return None
    name = name_match.group(1)
    if name in ("if", "for", "while", "switch", "return", "static_assert") or name.startswith("operator"):
        return None
    close_index = find_matching(raw, open_index, "(", ")")
    if close_index < 0:
        return None
    params_text = raw[open_index + 1 : close_index]
    params = [format_param(part) for part in split_top_level(params_text)]
    params = [item for item in params if item]
    return_type = before_paren[: name_match.start(1)].strip()
    return_type = re.sub(r"template\s*<.*?>", " ", return_type, flags=re.S)
    return_type = re.sub(r"\btypename\b", " ", return_type)
    for token in ("virtual", "static", "inline", "FORCEINLINE", "explicit", "constexpr"):
        return_type = re.sub(r"\b%s\b" % token, "", return_type)
    return_type = sanitize(return_type, 56)
    return Member(
        kind="func",
        visibility=visibility,
        name=name,
        type_text=return_type,
        params=params,
        desc=desc,
        is_ufunction=is_ufunction,
    )


def parse_variable(raw: str, visibility: str, desc: str, is_property: bool) -> Member | None:
    """解析成员变量声明 (支持 TFunction<void(FName)> 等模板类型)."""
    text = raw.strip().rstrip(";").strip()
    text = split_top_level(text, "=")[0].strip()
    text = re.sub(r":\s*\d+\s*$", "", text).strip()
    if not text or has_top_level_paren(text) >= 0:
        return None
    if re.match(r"^(using|typedef|friend|return)\b", text):
        return None
    name_match = re.search(r"([A-Za-z_]\w*)\s*$", text)
    if not name_match:
        return None
    name = name_match.group(1)
    if name.isupper():
        return None
    type_text = text[: name_match.start(1)].strip()
    for token in ("mutable", "static"):
        type_text = re.sub(r"\b%s\b" % token, "", type_text)
    type_text = type_text.strip()
    if not type_text:
        return None
    return Member(
        kind="var",
        visibility=visibility,
        name=name,
        type_text=sanitize(type_text, 96),
        desc=desc,
        is_property=is_property,
    )


def parse_members(clean: str, text: str, body_open: int, body_close: int, default_access: str, macros: list) -> list:
    """扫描类型体并抽取成员变量与函数."""
    members = []
    index = body_open + 1
    statement_start = index
    access = default_access
    last_end = index
    macro_index = 0
    while index < body_close:
        ch = clean[index]
        if ch == "(":
            close_index = find_matching(clean, index, "(", ")")
            index = close_index + 1 if close_index >= 0 else index + 1
            continue
        if ch == ";":
            emit_start = skip_space(clean, statement_start)
            emit_end = index + 1
            if emit_start < emit_end:
                while macro_index < len(macros) and macros[macro_index][1] <= last_end:
                    macro_index += 1
                local = []
                probe = macro_index
                while probe < len(macros) and macros[probe][0] <= emit_start:
                    local.append(macros[probe])
                    probe += 1
                is_property = any(item[2] == "UPROPERTY" for item in local)
                is_ufunction = any(item[2] == "UFUNCTION" for item in local)
                anchor = local[0][0] if local else emit_start
                raw = clean[emit_start:emit_end]
                desc = pick_member_comment(text, anchor, emit_start, emit_end)
                paren_pos = has_top_level_paren(raw)
                eq_pos = raw.find("=")
                is_function = paren_pos >= 0 and (eq_pos < 0 or paren_pos < eq_pos)
                if is_function:
                    member = parse_function(raw, access, desc, is_ufunction)
                else:
                    member = parse_variable(raw, access, desc, is_property)
                if member:
                    members.append(member)
            statement_start = index + 1
            last_end = index + 1
            index += 1
            continue
        if ch == "{":
            has_paren = has_top_level_paren(clean[statement_start:index]) >= 0
            close_index = find_matching(clean, index, "{", "}")
            if close_index < 0:
                break
            if has_paren:
                emit_start = skip_space(clean, statement_start)
                if emit_start < index:
                    while macro_index < len(macros) and macros[macro_index][1] <= last_end:
                        macro_index += 1
                    local = []
                    probe = macro_index
                    while probe < len(macros) and macros[probe][0] <= emit_start:
                        local.append(macros[probe])
                        probe += 1
                    is_ufunction = any(item[2] == "UFUNCTION" for item in local)
                    anchor = local[0][0] if local else emit_start
                    raw = clean[emit_start:index]
                    desc = pick_member_comment(text, anchor, emit_start, close_index + 1)
                    member = parse_function(raw, access, desc, is_ufunction)
                    if member:
                        members.append(member)
            statement_start = close_index + 1
            last_end = close_index + 1
            index = close_index + 1
            continue
        if ch == ":":
            word = clean[statement_start:index].strip()
            if word in ("public", "protected", "private"):
                access = {"public": "+", "protected": "#", "private": "-"}[word]
                statement_start = index + 1
        index += 1
    return members


def parse_enum_items(text: str, body_open: int, body_close: int) -> list:
    items = []
    body = text[body_open + 1 : body_close]
    pending_comments = []
    for raw_line in body.split("\n"):
        stripped = raw_line.strip()
        if not stripped:
            pending_comments = []
            continue
        if stripped.startswith("//"):
            pending_comments.append(stripped[2:].strip())
            if len(pending_comments) > 3:
                pending_comments = pending_comments[-3:]
            continue
        line = re.sub(r"//.*$", "", stripped).strip().rstrip(",").strip()
        if not line:
            pending_comments = []
            continue
        name_match = re.match(r"([A-Za-z_]\w*)", line)
        if not name_match:
            pending_comments = []
            continue
        inline_desc = ""
        comment_match = re.search(r"//\s*(.+)$", raw_line)
        if comment_match:
            inline_desc = sanitize(comment_match.group(1), 80)
        above_desc = sanitize(" ".join(pending_comments), 100) if pending_comments else ""
        pending_comments = []
        items.append({"name": name_match.group(1), "desc": above_desc or inline_desc})
    return items


def parse_header(path: Path) -> HeaderInfo:
    rel = rel_source(path)
    text = read_text(path)
    clean = blank_comments(text)
    clean = blank_preprocessor(clean)
    clean, macros = blank_invocations(clean, MACRO_KEEP, record=True)
    clean = blank_invocations(clean, MACRO_REMOVE)
    info = HeaderInfo(rel=rel)
    for match in re.finditer(r'#include\s+"([^"]+)"', text):
        info.includes.append(match.group(1))
    position = 0
    type_pattern = re.compile(r"\b(UCLASS|USTRUCT|UENUM)\s*\(")
    while True:
        match = type_pattern.search(clean, position)
        if not match:
            break
        position = match.end()
        keyword_match = re.search(r"\b(class|struct|enum)\b", clean[position:])
        if not keyword_match:
            break
        keyword_start = position + keyword_match.start()
        keyword = keyword_match.group(1)
        expected = {"UCLASS": "class", "USTRUCT": "struct", "UENUM": "enum"}[match.group(1)]
        if keyword != expected:
            position = keyword_start + len(keyword)
            continue
        cursor = keyword_start + len(keyword)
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
        declaration = clean[name_end:body_open]
        parents = []
        if keyword != "enum" and ":" in declaration:
            for part in split_top_level(declaration.split(":", 1)[1]):
                part = re.sub(r"^(public|protected|private)\s+", "", part.strip()).strip()
                if part and not part.startswith("uint") and part not in ("UPROPERTY",):
                    parents.append(part)
        type_info = TypeInfo(
            name=name,
            kind=keyword,
            header=rel,
            comment=leading_comment(text, match.start()) or leading_comment(text, keyword_start),
            parents=parents,
        )
        if keyword == "enum":
            type_info.enum_items = parse_enum_items(text, body_open, body_close)
        else:
            default_access = "-" if keyword == "class" else "+"
            body_macros = [item for item in macros if body_open < item[0] < body_close]
            type_info.members = parse_members(clean, text, body_open, body_close, default_access, body_macros)
        info.types.append(type_info)
        position = body_close + 1
    for match in re.finditer(r"\b(DECLARE_[A-Za-z0-9_]*DELEGATE[A-Za-z0-9_]*)\s*\(", clean):
        open_index = clean.find("(", match.start())
        close_index = find_matching(clean, open_index, "(", ")")
        if close_index < 0:
            continue
        args = split_top_level(clean[open_index + 1 : close_index])
        if not args:
            continue
        name = args[0].strip()
        if not name or name == "void":
            continue
        desc = leading_comment(text, match.start())
        info.delegates.append(Member(kind="delegate", visibility="+", name=name, desc=desc))
    return info


def parse_free_api(path: Path) -> HeaderInfo:
    rel = rel_source(path)
    text = read_text(path)
    clean = blank_comments(text)
    clean = blank_preprocessor(clean)
    clean = blank_invocations(clean, MACRO_KEEP)
    clean = blank_invocations(clean, MACRO_REMOVE)
    type_info = TypeInfo(name=path.stem, kind="namespace", header=rel)
    namespace_match = re.search(r"\bnamespace\s+[A-Za-z_]\w*\s*\{", clean)
    type_info.comment = leading_comment(text, namespace_match.start() if namespace_match else 0)
    seen = set()
    pattern = re.compile(
        r"(?m)^\s*(?:inline\s+)?(?:CLEANSOFTTISSUE_API\s+)?([A-Za-z_][\w:<>,\s\*&]*?)\s+([A-Za-z_]\w*)\s*\(([^;{}]*)\)\s*(?:const\s*)?(?:\{|;)"
    )
    for match in pattern.finditer(clean):
        name = match.group(2)
        if name in ("if", "for", "while", "switch", "return", "namespace", "UE_DECLARE_GAMEPLAY_TAG_EXTERN"):
            continue
        if name in seen:
            continue
        params = [format_param(part) for part in split_top_level(match.group(3))]
        params = [part for part in params if part]
        return_type = re.sub(r"^(inline|static|virtual)\s+", "", match.group(1).strip())
        fn_anchor = skip_space(clean, match.start())
        fn_desc = leading_comment(text, fn_anchor) or trailing_comment(text, match.end())
        type_info.members.append(
            Member(kind="func", visibility="+", name=name, type_text=sanitize(return_type, 56), params=params, desc=fn_desc)
        )
        seen.add(name)
    for match in re.finditer(r"UE_DECLARE_GAMEPLAY_TAG_EXTERN\s*\(\s*([A-Za-z_]\w*)\s*\)", text):
        name = match.group(1)
        if name in seen:
            continue
        tag_desc = leading_comment(text, match.start()) or trailing_comment(text, match.end())
        type_info.members.append(
            Member(kind="var", visibility="+", name=name, type_text="FGameplayTag", desc=tag_desc, is_property=True)
        )
        seen.add(name)
    info = HeaderInfo(rel=rel)
    for match in re.finditer(r'#include\s+"([^"]+)"', text):
        info.includes.append(match.group(1))
    info.types.append(type_info)
    return info


def parse_lua_file(path: Path) -> tuple[list[Member], list[str], list[str], str]:
    """解析 Lua 文件的函数定义, 连续多行 -- 注释, 文件顶注释, require 模块和 UE.Class 引用."""
    text = read_text(path)
    lines = text.split("\n")
    # 提取文件顶部连续 -- 注释作为文件职责说明
    header_comments = []
    for raw_line in lines[:8]:
        s = raw_line.strip()
        if not s:
            if header_comments:
                break
            continue
        if s.startswith("--"):
            body = s.lstrip("-").strip()
            body = re.sub(r"^职责\s*[:：]\s*", "", body)
            if body:
                header_comments.append(body)
            if len(header_comments) >= 2:
                break
        else:
            break
    file_comment = sanitize(" ".join(header_comments), 120)

    funcs = []
    fn_pattern = re.compile(r"^\s*(local\s+)?function\s+([A-Za-z_][\w.:]*)\s*\(([^)]*)\)")
    for idx, line in enumerate(lines):
        match = fn_pattern.match(line)
        if not match:
            continue
        vis = "-" if match.group(1) else "+"
        full_name = match.group(2)
        params = [p.strip() for p in match.group(3).split(",") if p.strip()]
        above = []
        probe = idx - 1
        while probe >= 0 and len(above) < 3:
            prev = lines[probe].strip()
            if not prev:
                break
            if prev.startswith("--"):
                above.insert(0, prev.lstrip("-").strip())
                probe -= 1
                continue
            break
        inline = ""
        tail = line[match.end() :]
        c_pos = tail.find("--")
        if c_pos >= 0:
            inline = sanitize(tail[c_pos + 2 :], 90)
        desc = sanitize(" ".join(above), 120) if above else inline
        funcs.append(Member(kind="func", visibility=vis, name=full_name, params=params, desc=desc))
    requires = re.findall(r"""\brequire\s*(?:\(\s*)?["']([^"']+)["']\s*\)?""", text)
    ue_refs = sorted(set(re.findall(r"\bUE\.([AUFE][A-Za-z0-9_]+)\b", text)))
    return funcs, requires, ue_refs, file_comment


def collect_includes_from_file(path: Path) -> list[str]:
    if not path.exists():
        return []
    text = read_text(path)
    return re.findall(r'#include\s+"([^"]+)"', text)


# ---------------------------------------------------------------- 权限与看板配置读写


def read_proto_permissions() -> dict[str, str]:
    """读取 Docs/Architecture/prototype_permissions.yaml (AI 改动权限唯一真源)."""
    if not PROTO_PERM_PATH.exists():
        return {}
    result = {}
    for line in read_text(PROTO_PERM_PATH).split("\n"):
        match = re.match(r"^\s*([A-Za-z0-9_.\-]+)\s*:\s*(NO|ASK|YES)\s*$", line)
        if match:
            result[match.group(1)] = match.group(2)
    return result


def write_utf8(path: Path, content: str) -> None:
    """以 UTF-8 LF 写入文本 (兼容 Python 3.8+)."""
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        handle.write(content)


def write_proto_permissions(perms: dict[str, str]) -> None:
    """将权限字典按节点 ID 排序写入 prototype_permissions.yaml."""
    lines = [
        "# AI edit permissions (source of truth: Docs/Architecture/prototype_permissions.yaml)",
        "# Updated: %s" % datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
        "nodes:",
    ]
    for node_id in sorted(perms.keys()):
        perm = perms[node_id]
        if perm in ("NO", "ASK", "YES"):
            lines.append("  %s: %s" % (node_id, perm))
    write_utf8(PROTO_PERM_PATH, "\n".join(lines) + "\n")


def write_proto_permissions_yaml(yaml_text: str) -> bool:
    """校验并直接写入按目录分组的 prototype_permissions.yaml 文本."""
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


def read_json_file(path: Path) -> dict:
    if not path.exists():
        return {}
    try:
        data = json.loads(read_text(path))
        return data if isinstance(data, dict) else {}
    except Exception:
        return {}


def write_json_file(path: Path, data: dict) -> None:
    write_utf8(path, json.dumps(data, ensure_ascii=False, indent=2) + "\n")


# ---------------------------------------------------------------- 图数据自动构建


def is_base_path(rel: str) -> bool:
    """判断路径是否位于跨玩法 Base 层."""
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


def file_dir_of(rel: str) -> str:
    """返回文件相对 Source/CleanSoftTissue 的所属目录路径."""
    parent = Path(rel).parent.as_posix()
    return "" if parent == "." else parent


def mirror_cpp(header_rel: str) -> str:
    if header_rel.startswith("Public/"):
        return "Private/" + header_rel[len("Public/") : -2] + ".cpp"
    if header_rel.startswith("Private/"):
        return header_rel[:-2] + ".cpp"
    return ""


def pick_primary(info: HeaderInfo) -> TypeInfo | None:
    for kind in ("class", "struct", "enum", "namespace"):
        for item in info.types:
            if item.kind == kind:
                return item
    return None


def is_hidden_source_path(path: Path) -> bool:
    """跳过 .codebuddy 等隐藏目录下的非源码文件."""
    return any(part.startswith(".") for part in path.relative_to(SOURCE_DIR).parts)


def build_file_tree(file_entries: dict[str, dict], node_by_id: dict[str, dict]) -> list[dict]:
    """按磁盘物理目录组装严格对应的源码文件树 (顶层保留 Public / Private / Lua 与根文件)."""
    root_children: dict[str, dict] = {}

    for rel, entry in file_entries.items():
        # 按类型优先级 (class -> namespace -> struct -> enum -> lua -> file) 保持稳定顺序
        raw_ids = entry.get("nodeIds", [])
        indexed = list(enumerate(raw_ids))
        indexed.sort(key=lambda pair: (FILE_KIND_ORDER.get(node_by_id[pair[1]]["kind"], 9) if pair[1] in node_by_id else 9, pair[0]))
        ordered_ids = [nid for _, nid in indexed]

        parts = rel.split("/")
        cursor = root_children
        prefix_parts = []
        for seg in parts[:-1]:
            prefix_parts.append(seg)
            dir_path = "/".join(prefix_parts)
            if seg not in cursor:
                cursor[seg] = {
                    "kind": "dir",
                    "name": seg,
                    "path": dir_path,
                    "_children": {},
                }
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


def serialize_structs(info: HeaderInfo | None, primary: TypeInfo | None) -> list[dict]:
    items = []
    if not info:
        return items
    for type_info in info.types:
        if primary and type_info.name == primary.name and type_info.kind != "enum":
            continue
        if type_info.kind == "enum":
            items.append(
                {
                    "kind": "enum",
                    "name": type_info.name,
                    "desc": type_info.comment,
                    "entries": type_info.enum_items,
                }
            )
        elif type_info.kind == "struct":
            fields = [
                {"name": m.name, "type": m.type_text, "desc": m.desc}
                for m in type_info.members
                if m.kind == "var"
            ]
            items.append(
                {
                    "kind": "struct",
                    "name": type_info.name,
                    "desc": type_info.comment,
                    "fields": fields,
                }
            )
    for d in info.delegates:
        items.append({"kind": "delegate", "name": d.name, "desc": d.desc})
    return items


def serialize_members(members: list[Member]) -> tuple[list[dict], list[dict]]:
    vars_list = []
    funcs_list = []
    for m in members:
        if m.kind == "var":
            vars_list.append(
                {
                    "vis": m.visibility,
                    "name": m.name,
                    "type": m.type_text,
                    "desc": m.desc,
                    "isProperty": m.is_property,
                }
            )
        elif m.kind == "func":
            funcs_list.append(
                {
                    "vis": m.visibility,
                    "name": m.name,
                    "params": m.params,
                    "ret": m.type_text,
                    "desc": m.desc,
                    "isUFunction": m.is_ufunction,
                }
            )
    return vars_list, funcs_list


def build_graph_data() -> dict:
    """自动扫描源码并按磁盘物理目录组装完整架构图 JSON 数据."""
    proto_perms = read_proto_permissions()
    proto_layout = read_json_file(PROTO_LAYOUT_PATH)
    proto_notes = read_json_file(PROTO_NOTES_PATH)
    proto_visibility = read_json_file(PROTO_VISIBILITY_PATH)

    headers = [p for p in sorted(SOURCE_DIR.rglob("*.h")) if not is_hidden_source_path(p)]
    cpp_files = [p for p in sorted(SOURCE_DIR.rglob("*.cpp")) if not is_hidden_source_path(p)]
    covered = set()
    nodes = []
    node_meta_extra = {}  # id -> {parents, raw_vars, includes, lua_requires, lua_ue_refs, scan_events}
    file_entries: dict[str, dict] = {}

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

    def resolve_perm(node_id: str, files: list[str]) -> str:
        # 唯一真源为 prototype_permissions.yaml, 未收录节点默认 NO
        if node_id in proto_perms:
            return proto_perms[node_id]
        return "NO"

    def resolve_note(node_id: str) -> str:
        if node_id in proto_notes:
            return str(proto_notes[node_id])
        return ""

    # 1. 模块入口与 Build.cs
    mod_h = "Public/CleanSoftTissue.h"
    mod_cpp = "Private/CleanSoftTissue.cpp"
    mod_files = [f for f in (mod_h, mod_cpp) if (SOURCE_DIR / f).exists()]
    if mod_files:
        mod_id = "cls_CleanSoftTissueModule"
        primary_mod = mod_files[0]
        nodes.append(
            {
                "id": mod_id,
                "title": "CleanSoftTissueModule",
                "kind": "file",
                "defaultVisible": False,
                "primaryFile": primary_mod,
                "fileDir": file_dir_of(primary_mod),
                "permission": resolve_perm(mod_id, mod_files),
                "role": "模块入口",
                "files": mod_files,
                "structs": [],
                "vars": [],
                "funcs": [],
                "note": resolve_note(mod_id),
                "isExternal": False,
            }
        )
        node_meta_extra[mod_id] = {
            "parents": [],
            "raw_vars": [],
            "includes": collect_includes_from_file(SOURCE_DIR / mod_h)
            + collect_includes_from_file(SOURCE_DIR / mod_cpp),
            "lua_requires": [],
            "lua_ue_refs": [],
            "scan_events": True,
        }
        covered.update(mod_files)
        has_mod_cpp = (SOURCE_DIR / mod_cpp).exists()
        register_file_entry(primary_mod, [mod_id], paired_file=mod_cpp if has_mod_cpp and primary_mod == mod_h else "")
        if has_mod_cpp and primary_mod == mod_h:
            register_file_entry(mod_cpp, is_paired_cpp=True, paired_header=mod_h)

    if (SOURCE_DIR / "CleanSoftTissue.Build.cs").exists():
        b_id = "file_CleanSoftTissue.Build.cs"
        nodes.append(
            {
                "id": b_id,
                "title": "CleanSoftTissue.Build.cs",
                "kind": "file",
                "defaultVisible": False,
                "primaryFile": "CleanSoftTissue.Build.cs",
                "fileDir": "",
                "permission": resolve_perm(b_id, ["CleanSoftTissue.Build.cs"]),
                "role": "构建依赖配置",
                "files": ["CleanSoftTissue.Build.cs"],
                "structs": [],
                "vars": [],
                "funcs": [],
                "note": resolve_note(b_id),
                "isExternal": False,
            }
        )
        node_meta_extra[b_id] = {
            "parents": [],
            "raw_vars": [],
            "includes": [],
            "lua_requires": [],
            "lua_ue_refs": [],
            "scan_events": False,
        }
        register_file_entry("CleanSoftTissue.Build.cs", [b_id])

    # 2. C++ 头文件 (及配对 cpp): 全部类型默认不上画布, 由用户在文件树中按文件/类型自由勾选
    header_primary_class: dict[str, dict] = {}
    header_type_nodes: dict[str, list[dict]] = defaultdict(list)
    seen_node_ids: set[str] = {n["id"] for n in nodes}

    def register_header_keys(rel_h: str, target_dict: dict, value, is_list: bool = False) -> None:
        keys = [rel_h, Path(rel_h).name]
        if rel_h.startswith("Public/"):
            keys.append(rel_h[len("Public/") :])
        elif rel_h.startswith("Private/"):
            keys.append(rel_h[len("Private/") :])
        for k in keys:
            if is_list:
                if value not in target_dict[k]:
                    target_dict[k].append(value)
            else:
                target_dict[k] = value

    for header in headers:
        rel = rel_source(header)
        if rel == "Public/CleanSoftTissue.h":
            continue
        info = parse_header(header)
        files = [rel]
        mate = mirror_cpp(rel)
        has_mate = bool(mate and (SOURCE_DIR / mate).exists())
        includes = list(info.includes)
        if has_mate:
            files.append(mate)
            covered.add(mate)
            includes.extend(collect_includes_from_file(SOURCE_DIR / mate))
            register_file_entry(mate, is_paired_cpp=True, paired_header=rel)
        covered.add(rel)

        fdir = file_dir_of(rel)
        header_node_ids: list[str] = []
        classes_in_header = [t for t in info.types if t.kind == "class"]
        structs_in_header = [t for t in info.types if t.kind == "struct"]
        enums_in_header = [t for t in info.types if t.kind == "enum"]

        if not info.types:
            api_info = parse_free_api(header)
            synthetic = pick_primary(api_info)
            if synthetic and synthetic.members:
                node_id = "ns_" + header.stem
                vars_list, funcs_list = serialize_members(synthetic.members)
                node_obj = {
                    "id": node_id,
                    "title": header.stem,
                    "kind": "namespace",
                    "defaultVisible": False,
                    "primaryFile": rel,
                    "fileDir": fdir,
                    "permission": resolve_perm(node_id, files),
                    "role": synthetic.comment or "命名空间 / 自由函数",
                    "files": files,
                    "structs": [],
                    "vars": vars_list,
                    "funcs": funcs_list,
                    "note": resolve_note(node_id),
                    "isExternal": False,
                }
                nodes.append(node_obj)
                seen_node_ids.add(node_id)
                header_node_ids.append(node_id)
                register_header_keys(rel, header_primary_class, node_obj, is_list=False)
                node_meta_extra[node_id] = {
                    "parents": [],
                    "raw_vars": [],
                    "includes": includes,
                    "lua_requires": [],
                    "lua_ue_refs": [],
                    "scan_events": True,
                }
            else:
                node_id = "file_" + rel.replace("/", "_").replace(".", "_")
                node_obj = {
                    "id": node_id,
                    "title": header.name,
                    "kind": "file",
                    "defaultVisible": False,
                    "primaryFile": rel,
                    "fileDir": fdir,
                    "permission": resolve_perm(node_id, files),
                    "role": leading_comment(read_text(header), 0) or "头文件",
                    "files": files,
                    "structs": [],
                    "vars": [],
                    "funcs": [],
                    "note": resolve_note(node_id),
                    "isExternal": False,
                }
                nodes.append(node_obj)
                seen_node_ids.add(node_id)
                header_node_ids.append(node_id)
                register_header_keys(rel, header_primary_class, node_obj, is_list=False)
                node_meta_extra[node_id] = {
                    "parents": [],
                    "raw_vars": [],
                    "includes": includes,
                    "lua_requires": [],
                    "lua_ue_refs": [],
                    "scan_events": True,
                }
            register_file_entry(rel, header_node_ids, paired_file=mate if has_mate else "")
            continue

        # 2a. 发射头文件内所有 UCLASS
        for idx, cls_info in enumerate(classes_in_header):
            node_id = "cls_" + cls_info.name
            if node_id in seen_node_ids:
                continue
            vars_list, funcs_list = serialize_members(cls_info.members)
            structs_list = serialize_structs(info, cls_info) if idx == 0 else []
            node_obj = {
                "id": node_id,
                "title": cls_info.name,
                "kind": "class",
                "defaultVisible": False,
                "primaryFile": rel,
                "fileDir": fdir,
                "permission": resolve_perm(node_id, files),
                "role": cls_info.comment or cls_info.name,
                "files": files,
                "structs": structs_list,
                "vars": vars_list,
                "funcs": funcs_list,
                "note": resolve_note(node_id),
                "isExternal": False,
            }
            nodes.append(node_obj)
            seen_node_ids.add(node_id)
            header_node_ids.append(node_id)
            if idx == 0:
                register_header_keys(rel, header_primary_class, node_obj, is_list=False)
            node_meta_extra[node_id] = {
                "parents": list(cls_info.parents),
                "raw_vars": [(m.name, m.type_text) for m in cls_info.members if m.kind == "var"],
                "includes": includes if idx == 0 else list(info.includes),
                "lua_requires": [],
                "lua_ue_refs": [],
                "scan_events": idx == 0,
            }

        # 2b. 发射头文件内所有 USTRUCT
        for st_info in structs_in_header:
            node_id = "cls_" + st_info.name
            if node_id in seen_node_ids:
                continue
            vars_list, funcs_list = serialize_members(st_info.members)
            node_obj = {
                "id": node_id,
                "title": st_info.name,
                "kind": "struct",
                "defaultVisible": False,
                "primaryFile": rel,
                "fileDir": fdir,
                "permission": resolve_perm(node_id, files),
                "role": st_info.comment or ("结构体 (" + header.name + ")"),
                "files": files,
                "structs": [],
                "vars": vars_list,
                "funcs": funcs_list,
                "note": resolve_note(node_id),
                "isExternal": False,
            }
            nodes.append(node_obj)
            seen_node_ids.add(node_id)
            header_node_ids.append(node_id)
            register_header_keys(rel, header_type_nodes, node_obj, is_list=True)
            node_meta_extra[node_id] = {
                "parents": list(st_info.parents),
                "raw_vars": [(m.name, m.type_text) for m in st_info.members if m.kind == "var"],
                "includes": [],
                "lua_requires": [],
                "lua_ue_refs": [],
                "scan_events": False,
            }

        # 2c. 发射头文件内所有 UENUM
        for en_info in enums_in_header:
            node_id = "enum_" + en_info.name
            if node_id in seen_node_ids:
                continue
            enum_entry_vars = [
                {"vis": "+", "name": item["name"], "type": "enum", "desc": item.get("desc", ""), "isProperty": False}
                for item in en_info.enum_items
            ]
            node_obj = {
                "id": node_id,
                "title": en_info.name,
                "kind": "enum",
                "defaultVisible": False,
                "primaryFile": rel,
                "fileDir": fdir,
                "permission": resolve_perm(node_id, files),
                "role": en_info.comment or ("枚举 (" + header.name + ")"),
                "files": files,
                "structs": [{"kind": "enum", "name": en_info.name, "desc": en_info.comment, "entries": en_info.enum_items}],
                "vars": enum_entry_vars,
                "funcs": [],
                "note": resolve_note(node_id),
                "isExternal": False,
            }
            nodes.append(node_obj)
            seen_node_ids.add(node_id)
            header_node_ids.append(node_id)
            register_header_keys(rel, header_type_nodes, node_obj, is_list=True)
            node_meta_extra[node_id] = {
                "parents": [],
                "raw_vars": [],
                "includes": [],
                "lua_requires": [],
                "lua_ue_refs": [],
                "scan_events": False,
            }

        register_file_entry(rel, header_node_ids, paired_file=mate if has_mate else "")

    # 3. 独立 cpp (如测试文件)
    for cpp in cpp_files:
        rel = rel_source(cpp)
        if rel in covered:
            continue
        node_id = "file_" + rel.replace("/", "_").replace(".", "_")
        nodes.append(
            {
                "id": node_id,
                "title": cpp.stem,
                "kind": "file",
                "defaultVisible": False,
                "primaryFile": rel,
                "fileDir": file_dir_of(rel),
                "permission": resolve_perm(node_id, [rel]),
                "role": "自动化测试" if ("/Z_Tests/" in rel or "/Tests/" in rel) else "独立源文件",
                "files": [rel],
                "structs": [],
                "vars": [],
                "funcs": [],
                "note": resolve_note(node_id),
                "isExternal": False,
            }
        )
        node_meta_extra[node_id] = {
            "parents": [],
            "raw_vars": [],
            "includes": collect_includes_from_file(cpp),
            "lua_requires": [],
            "lua_ue_refs": [],
            "scan_events": True,
        }
        register_file_entry(rel, [node_id])

    # 4. Lua 脚本
    if LUA_DIR.exists():
        for lua in sorted(LUA_DIR.rglob("*.lua")):
            if is_hidden_source_path(lua):
                continue
            rel = rel_source(lua)
            node_id = "lua_" + rel.replace("/", "_").replace(".", "_")
            funcs, requires, ue_refs, file_comment = parse_lua_file(lua)
            _, funcs_list = serialize_members(funcs)
            nodes.append(
                {
                    "id": node_id,
                    "title": lua.name,
                    "kind": "lua",
                    "defaultVisible": False,
                    "primaryFile": rel,
                    "fileDir": file_dir_of(rel),
                    "permission": resolve_perm(node_id, [rel]),
                    "role": file_comment or "Lua 脚本",
                    "files": [rel],
                    "structs": [],
                    "vars": [],
                    "funcs": funcs_list,
                    "note": resolve_note(node_id),
                    "isExternal": False,
                }
            )
            node_meta_extra[node_id] = {
                "parents": [],
                "raw_vars": [],
                "includes": [],
                "lua_requires": requires,
                "lua_ue_refs": ue_refs,
                "scan_events": True,
            }
            register_file_entry(rel, [node_id])

    # 建立快速查表 (title -> node, header_suffix -> node, lua_module -> node)
    node_by_id = {n["id"]: n for n in nodes}
    node_by_title = {n["title"]: n for n in nodes if n["kind"] in ("class", "struct", "enum")}
    node_by_lua_mod: dict[str, dict] = {}
    for n in nodes:
        for f in n["files"]:
            if f.endswith(".lua"):
                mod = f[len("Lua/") : -4].replace("/", ".") if f.startswith("Lua/") else f[:-4].replace("/", ".")
                node_by_lua_mod[mod] = n
                node_by_lua_mod[mod.replace(".", "/")] = n

    # 5. 自动抽取全部连线 (inherits / implements / owns / weakRef / classRef / event / uses)
    edges = []
    edge_by_key: dict[tuple[str, str, str], dict] = {}

    delegate_types: set[str] = set()
    for n in nodes:
        for s in n.get("structs", []):
            if s.get("kind") == "delegate" and s.get("name"):
                delegate_types.add(s["name"])

    delegate_owners: dict[str, list[str]] = defaultdict(list)
    for n in nodes:
        meta = node_meta_extra[n["id"]]
        for var_name, type_text in meta["raw_vars"]:
            if any(tok in delegate_types for tok in re.findall(r"\b([A-Za-z_]\w*)\b", type_text)):
                if n["id"] not in delegate_owners[var_name]:
                    delegate_owners[var_name].append(n["id"])

    def classify_var_ref_kind(type_text: str, match_start: int) -> str:
        # 从匹配位置向左回溯最近的一层模板参数名, 区分弱引用 / 类与软引用 / 强持有
        pos = match_start - 1
        depth = 0
        while pos >= 0:
            ch = type_text[pos]
            if ch == ">":
                depth += 1
            elif ch == "<":
                if depth == 0:
                    prefix = type_text[:pos].rstrip()
                    tmpl_m = re.search(r"([A-Za-z_]\w*)$", prefix)
                    tmpl = tmpl_m.group(1) if tmpl_m else ""
                    if tmpl == "TWeakObjectPtr":
                        return "weakRef"
                    if tmpl in ("TSubclassOf", "TSoftClassPtr", "TSoftObjectPtr"):
                        return "classRef"
                    return "owns"
                depth -= 1
            pos -= 1
        return "owns"

    def add_edge(source_id: str, target_id: str, kind: str, label: str) -> None:
        if not source_id or not target_id or source_id == target_id:
            return
        if kind == "uses" and target_id == "cls_UCleanSoftTissueLogLibrary":
            return
        key = (source_id, target_id, kind)
        if key in edge_by_key:
            existing = edge_by_key[key]
            if label:
                parts = [p.strip() for p in existing["label"].split(",") if p.strip()] if existing["label"] else []
                if label not in parts:
                    parts.append(label)
                    existing["label"] = ", ".join(parts)
            return
        src_node = node_by_id.get(source_id)
        tgt_node = node_by_id.get(target_id)
        if not src_node or not tgt_node:
            return
        # Base 目录不应反向依赖 Gameplay / Editor / Lua 目录
        is_upward_violation = (
            is_base_path(src_node.get("primaryFile", ""))
            and is_upper_path(tgt_node.get("primaryFile", ""))
        )
        edge_obj = {
            "id": "e_%s_%s_%s" % (source_id, kind, target_id),
            "source": source_id,
            "target": target_id,
            "kind": kind,
            "label": label,
            "isExternal": False,
            "isViolation": is_upward_violation,
        }
        edge_by_key[key] = edge_obj
        edges.append(edge_obj)

    cpp_bind_re = re.compile(
        r"([A-Za-z_]\w*(?:\s*(?:->|\.)\s*[A-Za-z_]\w*)*)\s*(?:->|\.)\s*([A-Za-z_]\w*)\s*\.\s*"
        r"(AddUObject|AddDynamic|AddLambda|AddRaw|AddSP|AddUniqueDynamic|BindUObject|BindDynamic|BindLambda|BindRaw)\s*\("
    )
    cpp_local_type_re = re.compile(
        r"\b(?:const\s+)?(?:T(?:Object|WeakObject|SoftObject)Ptr\s*<\s*)?([AUF][A-Z]\w*)\s*(?:>|\*)\s*([A-Za-z_]\w*)\b"
    )
    lua_bind_re = re.compile(r"([A-Za-z_]\w*)\s*\.\s*([A-Za-z_]\w*)\s*:\s*(Add|Bind)\s*\(")

    # 缓存去注释后的源码文本, 供精准结构体引用与事件提取复用
    stripped_cache: dict[str, str] = {}
    token_cache: dict[str, set[str]] = {}

    def get_stripped_and_tokens(rel_file: str) -> tuple[str, set[str]]:
        if rel_file not in stripped_cache:
            fpath = SOURCE_DIR / rel_file
            if fpath.exists():
                s = blank_comments(read_text(fpath))
                stripped_cache[rel_file] = s
                token_cache[rel_file] = set(re.findall(r"\b([A-Za-z_]\w*)\b", s))
            else:
                stripped_cache[rel_file] = ""
                token_cache[rel_file] = set()
        return stripped_cache[rel_file], token_cache[rel_file]

    for n in list(nodes):
        meta = node_meta_extra[n["id"]]
        strong_targets = set()
        var_type_names: dict[str, str] = {}

        # inherits / implements
        for parent in meta["parents"]:
            if parent in node_by_title:
                tgt = node_by_title[parent]
                add_edge(n["id"], tgt["id"], "inherits", "")
                strong_targets.add(tgt["id"])

        # owns / weakRef / classRef (按成员变量类型与智能指针/类引用包装细分, 含结构体与枚举)
        for var_name, type_text in meta["raw_vars"]:
            for m in re.finditer(r"\b([AUFE][A-Z]\w*)\b", type_text):
                token = m.group(1)
                if var_name not in var_type_names and token not in (
                    "TArray", "TMap", "TSet", "TObjectPtr", "TWeakObjectPtr",
                    "TSubclassOf", "TSoftClassPtr", "TSoftObjectPtr", "FGameplayTag",
                ):
                    var_type_names[var_name] = token
                tgt = node_by_title.get(token)
                if not tgt or tgt["id"] == n["id"]:
                    continue
                ref_kind = classify_var_ref_kind(type_text, m.start())
                add_edge(n["id"], tgt["id"], ref_kind, var_name)
                strong_targets.add(tgt["id"])

        # 准备当前节点的源码词表
        file_texts = []
        node_tokens: set[str] = set()
        if meta.get("scan_events") or meta["includes"]:
            for rel_file in n["files"]:
                stripped, toks = get_stripped_and_tokens(rel_file)
                if stripped:
                    file_texts.append((rel_file, stripped))
                    node_tokens.update(toks)

        # uses (#include 依赖: 优先连到头文件主类, 对纯结构体/枚举头文件只连源码里实际用到的类型)
        seen_uses = set()
        for inc in meta["includes"]:
            primary_tgt = header_primary_class.get(inc) or header_primary_class.get(Path(inc).name)
            if primary_tgt and primary_tgt["id"] != n["id"] and primary_tgt["id"] not in strong_targets and primary_tgt["id"] not in seen_uses:
                seen_uses.add(primary_tgt["id"])
                add_edge(n["id"], primary_tgt["id"], "uses", "#include")
            type_tgts = header_type_nodes.get(inc) or header_type_nodes.get(Path(inc).name) or []
            for tt in type_tgts:
                if tt["id"] == n["id"] or tt["id"] in strong_targets or tt["id"] in seen_uses:
                    continue
                if tt["title"] in node_tokens:
                    seen_uses.add(tt["id"])
                    add_edge(n["id"], tt["id"], "uses", "#include")

        # Lua require / UE.Class / UE.Enum 引用
        for req in meta["lua_requires"]:
            tgt = node_by_lua_mod.get(req) or node_by_lua_mod.get(req.replace("/", "."))
            if tgt and tgt["id"] != n["id"] and tgt["id"] not in seen_uses:
                seen_uses.add(tgt["id"])
                add_edge(n["id"], tgt["id"], "uses", "require")
        for ue_cls in meta["lua_ue_refs"]:
            tgt = node_by_title.get(ue_cls)
            if tgt and tgt["id"] != n["id"] and tgt["id"] not in seen_uses:
                seen_uses.add(tgt["id"])
                add_edge(n["id"], tgt["id"], "uses", "UE." + ue_cls)

        if not meta.get("scan_events"):
            continue

        # event (委托/事件订阅提取)
        local_type_names = dict(var_type_names)
        for rel_file, stripped in file_texts:
            if rel_file.endswith((".h", ".cpp")):
                for tm in cpp_local_type_re.finditer(stripped):
                    local_type_names.setdefault(tm.group(2), tm.group(1))

        known_deps = strong_targets | seen_uses
        for rel_file, stripped in file_texts:
            if rel_file.endswith(".lua"):
                for lm in lua_bind_re.finditer(stripped):
                    d_name = lm.group(2)
                    cands = delegate_owners.get(d_name, [])
                    if len(cands) == 1:
                        add_edge(n["id"], cands[0], "event", d_name)
                continue
            if not rel_file.endswith((".h", ".cpp")):
                continue
            for bm in cpp_bind_re.finditer(stripped):
                recv_expr = bm.group(1)
                d_name = bm.group(2)
                bind_fn = bm.group(3)
                recv_ident = re.findall(r"([A-Za-z_]\w*)$", recv_expr)
                recv_var = recv_ident[0] if recv_ident else ""
                recv_type = local_type_names.get(recv_var, "")

                pub_id = ""
                cands = delegate_owners.get(d_name, [])
                if cands:
                    if recv_type and recv_type in node_by_title and node_by_title[recv_type]["id"] in cands:
                        pub_id = node_by_title[recv_type]["id"]
                    else:
                        dep_cands = [cid for cid in cands if cid in known_deps]
                        if len(dep_cands) == 1:
                            pub_id = dep_cands[0]
                        elif len(cands) == 1:
                            pub_id = cands[0]
                elif bind_fn in ("AddDynamic", "AddUObject", "AddUniqueDynamic", "BindDynamic", "BindUObject"):
                    if recv_type and recv_type in node_by_title:
                        pub_id = node_by_title[recv_type]["id"]
                if pub_id:
                    add_edge(n["id"], pub_id, "event", d_name)

    all_nodes = nodes
    file_tree = build_file_tree(file_entries, node_by_id)

    # 6. 检测双向依赖对 (统计非 external 类/模块, 并区分安全弱引用/事件回指)
    pair_map = defaultdict(set)
    for e in edges:
        if not e["isExternal"]:
            sn = node_by_id.get(e["source"])
            tn = node_by_id.get(e["target"])
            if sn and tn and sn["kind"] not in ("struct", "enum") and tn["kind"] not in ("struct", "enum"):
                pair_map[(e["source"], e["target"])].add(e["kind"])
    safe_backref_kinds = {"weakRef", "event"}
    mutual_pairs = []
    seen_pair = set()
    for (a, b) in list(pair_map.keys()):
        if (b, a) in pair_map:
            canon = tuple(sorted((a, b)))
            if canon not in seen_pair:
                seen_pair.add(canon)
                a_to_b = sorted(pair_map[(canon[0], canon[1])])
                b_to_a = sorted(pair_map[(canon[1], canon[0])])
                is_safe = bool(
                    set(a_to_b).issubset(safe_backref_kinds)
                    or set(b_to_a).issubset(safe_backref_kinds)
                )
                mutual_pairs.append(
                    {
                        "a": canon[0],
                        "b": canon[1],
                        "aTitle": node_by_id[canon[0]]["title"],
                        "bTitle": node_by_id[canon[1]]["title"],
                        "aToB": a_to_b,
                        "bToA": b_to_a,
                        "isSafe": is_safe,
                    }
                )
    for e in edges:
        if (e["target"], e["source"]) in pair_map and not e["isExternal"]:
            e["isMutual"] = True
        else:
            e["isMutual"] = False

    return {
        "generatedAt": datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
        "projectName": "CleanSoftTissue",
        "fileTree": file_tree,
        "nodes": all_nodes,
        "edges": edges,
        "mutualPairs": mutual_pairs,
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
<title>CleanSoftTissue 架构看板</title>
<style>
  :root {
    --catalog-w: 360px;
    --bg: #f4f6f9;
    --bg-dot: #d6dde8;
    --panel: #ffffff;
    --panel-alt: #f8fafc;
    --border: #dfe5ef;
    --text: #162032;
    --text-muted: #5c6b82;
    --accent: #2563eb;
    --accent-soft: #dbeafe;
    --tree-guide: #c4d0e2;
    --tree-guide-active: #2563eb;
    --tree-dir-on-bg: #e0ecff;
    --tree-file-on-bg: #cfe2ff;
    --tree-sym-on-bg: #dbeafe;
    --tree-sym-on-border: #2563eb;
    --tree-on-text: #1d4ed8;
    --tree-sel-bg: #2563eb;
    --tree-sel-text: #ffffff;
    --tree-caret-bg: #e7eef8;
    --upstream: #0284c7;
    --downstream: #7c3aed;
    --mutual: #e11d48;
    --edge-inherits: #475569;
    --edge-owns: #9333ea;
    --edge-weak: #0d9488;
    --edge-class: #d97706;
    --edge-event: #db2777;
    --edge-uses: #0284c7;
    --no-bg: #fef2f2;
    --no-border: #dc2626;
    --no-text: #991b1b;
    --ask-bg: #fffbeb;
    --ask-border: #d97706;
    --ask-text: #92400e;
    --yes-bg: #f0fdf4;
    --yes-border: #16a34a;
    --yes-text: #166534;
    --ext-bg: #f8fafc;
    --ext-border: #94a3b8;
    --ext-text: #475569;
    --band-bg: rgba(255, 255, 255, 0.72);
    --shadow: 0 4px 14px rgba(15, 23, 42, 0.08);
    --shadow-lg: 0 12px 32px rgba(15, 23, 42, 0.14);
    --mono: "JetBrains Mono", "Cascadia Code", Consolas, monospace;
    --sans: "Segoe UI", "PingFang SC", "Microsoft YaHei", system-ui, sans-serif;
  }

  [data-theme="dark"] {
    --bg: #0d1320;
    --bg-dot: #1f2b42;
    --panel: #141c2f;
    --panel-alt: #1a243b;
    --border: #283552;
    --text: #e6edf8;
    --text-muted: #8fa1be;
    --accent: #60a5fa;
    --accent-soft: rgba(59, 130, 246, 0.2);
    --tree-guide: #334568;
    --tree-guide-active: #60a5fa;
    --tree-dir-on-bg: rgba(59, 130, 246, 0.22);
    --tree-file-on-bg: rgba(59, 130, 246, 0.30);
    --tree-sym-on-bg: rgba(59, 130, 246, 0.28);
    --tree-sym-on-border: #60a5fa;
    --tree-on-text: #93c5fd;
    --tree-sel-bg: #2563eb;
    --tree-sel-text: #ffffff;
    --tree-caret-bg: #24324d;
    --upstream: #38bdf8;
    --downstream: #c084fc;
    --mutual: #fb7185;
    --edge-inherits: #94a3b8;
    --edge-owns: #c084fc;
    --edge-weak: #2dd4bf;
    --edge-class: #fbbf24;
    --edge-event: #f472b6;
    --edge-uses: #38bdf8;
    --no-bg: #2c151b;
    --no-border: #ef4444;
    --no-text: #fca5a5;
    --ask-bg: #2c2212;
    --ask-border: #f59e0b;
    --ask-text: #fcd34d;
    --yes-bg: #11291e;
    --yes-border: #22c55e;
    --yes-text: #86efac;
    --ext-bg: #182135;
    --ext-border: #64748b;
    --ext-text: #94a3b8;
    --band-bg: rgba(20, 28, 47, 0.65);
    --shadow: 0 6px 18px rgba(0, 0, 0, 0.35);
    --shadow-lg: 0 14px 36px rgba(0, 0, 0, 0.55);
  }

  * { box-sizing: border-box; }
  html, body {
    margin: 0; padding: 0; width: 100%; height: 100%;
    font-family: var(--sans); background: var(--bg); color: var(--text);
    overflow: hidden; user-select: none;
  }

  /* 顶部工具栏 */
  .topbar {
    position: fixed; top: 0; left: 0; right: 0; height: 54px; z-index: 40;
    background: var(--panel); border-bottom: 1px solid var(--border);
    display: flex; align-items: center; gap: 6px; padding: 0 10px;
    box-shadow: 0 1px 4px rgba(0, 0, 0, 0.04);
    overflow-x: auto;
  }
  .brand {
    display: flex; align-items: center; gap: 5px; font-weight: 700; font-size: 13px;
    white-space: nowrap;
  }
  .brand-pill {
    font-size: 10px; font-weight: 600; padding: 2px 5px; border-radius: 999px;
    background: var(--accent-soft); color: var(--accent);
  }
  .sep { width: 1px; height: 22px; background: var(--border); flex-shrink: 0; }

  .search-wrap { position: relative; width: 168px; flex-shrink: 0; }
  .search-input {
    width: 100%; height: 30px; padding: 0 10px;
    border: 1px solid var(--border); border-radius: 7px;
    background: var(--panel-alt); color: var(--text); font-size: 12px;
    outline: none;
  }
  .search-input:focus { border-color: var(--accent); box-shadow: 0 0 0 2px var(--accent-soft); }
  .search-results {
    position: fixed; top: 50px; left: 260px; width: 320px; max-height: 380px; overflow-y: auto;
    background: var(--panel); border: 1px solid var(--border); border-radius: 9px;
    box-shadow: var(--shadow-lg); display: none; z-index: 70;
  }
  .search-results.open { display: block; }
  .search-item {
    padding: 8px 10px; cursor: pointer; border-bottom: 1px solid var(--border);
    display: flex; flex-direction: column; gap: 2px;
  }
  .search-item:last-child { border-bottom: none; }
  .search-item:hover { background: var(--panel-alt); }
  .search-item-title { font-size: 12.5px; font-weight: 600; display: flex; justify-content: space-between; gap: 8px; }
  .search-item-sub { font-size: 11px; color: var(--text-muted); font-family: var(--mono); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }

  .tool-group { display: flex; align-items: center; gap: 4px; flex-wrap: nowrap; }
  .btn {
    height: 29px; padding: 0 8px; border-radius: 6px; border: 1px solid var(--border);
    background: var(--panel-alt); color: var(--text); font-size: 11.5px; font-weight: 500;
    cursor: pointer; display: inline-flex; align-items: center; gap: 4px; white-space: nowrap;
    transition: all 0.12s ease;
  }
  .btn:hover { border-color: var(--accent); color: var(--accent); }
  .btn.active { background: var(--accent); border-color: var(--accent); color: #fff; }
  .btn.tiny { height: 24px; padding: 0 7px; font-size: 11px; }

  .chip-toggle {
    height: 27px; padding: 0 7px; border-radius: 6px; border: 1.5px solid var(--border);
    background: transparent; color: var(--text-muted); font-size: 11px; cursor: pointer;
    display: inline-flex; align-items: center; gap: 4px; white-space: nowrap;
    transition: all 0.12s ease; opacity: 0.62;
  }
  .chip-toggle:hover { opacity: 0.95; }
  .chip-toggle.on {
    opacity: 1; font-weight: 700;
    background: var(--panel-alt); color: var(--text); border-color: var(--accent);
  }
  /* 每种连线开关与画布实际连线 100% 同色同线型 */
  .chip-toggle[data-edge="inherits"].on {
    border-color: var(--edge-inherits); color: var(--edge-inherits);
    background: rgba(71, 85, 105, 0.11);
  }
  .chip-toggle[data-edge="owns"].on {
    border-color: var(--edge-owns); color: var(--edge-owns);
    background: rgba(147, 51, 234, 0.11);
  }
  .chip-toggle[data-edge="weakRef"].on {
    border-color: var(--edge-weak); color: var(--edge-weak);
    background: rgba(13, 148, 136, 0.11);
  }
  .chip-toggle[data-edge="classRef"].on {
    border-color: var(--edge-class); color: var(--edge-class);
    background: rgba(217, 119, 6, 0.12);
  }
  .chip-toggle[data-edge="event"].on {
    border-color: var(--edge-event); color: var(--edge-event);
    background: rgba(219, 39, 119, 0.11);
  }
  .chip-toggle[data-edge="uses"].on {
    border-color: var(--edge-uses); color: var(--edge-uses);
    background: rgba(2, 132, 199, 0.11);
  }
  .chip-line {
    width: 18px; height: 0; display: inline-block; flex-shrink: 0;
    border-top-width: 2.5px; border-top-style: solid;
  }
  .dot { width: 9px; height: 9px; border-radius: 50%; display: inline-block; flex-shrink: 0; }

  .spacer { flex: 1; }
  .stat-pill {
    font-size: 11.5px; padding: 3px 8px; border-radius: 6px; font-weight: 600;
    display: inline-flex; align-items: center; gap: 4px; white-space: nowrap; cursor: pointer;
    border: 1px solid transparent;
  }
  .stat-pill.no { background: var(--no-bg); color: var(--no-text); border-color: var(--no-border); }
  .stat-pill.ask { background: var(--ask-bg); color: var(--ask-text); border-color: var(--ask-border); }
  .stat-pill.yes { background: var(--yes-bg); color: var(--yes-text); border-color: var(--yes-border); }
  .stat-pill.dim { opacity: 0.38; }

  /* 左侧可折叠源码文件树 (严格按磁盘物理目录展示, 末级文件内勾选类与结构体) */
  .catalog-panel {
    position: fixed; top: 54px; left: 0; bottom: 0; width: var(--catalog-w); z-index: 38;
    background: var(--panel); border-right: 1px solid var(--border);
    box-shadow: 4px 0 20px rgba(15, 23, 42, 0.08);
    display: none; flex-direction: column; user-select: none;
  }
  .catalog-panel.open { display: flex; }
  .catalog-resizer {
    position: absolute; top: 0; right: -3px; bottom: 0; width: 6px;
    cursor: ew-resize; z-index: 42;
  }
  .catalog-resizer:hover, .catalog-resizer.dragging { background: rgba(37, 99, 235, 0.28); }
  .catalog-head {
    padding: 10px 12px; border-bottom: 1px solid var(--border); background: var(--panel-alt);
    display: flex; flex-direction: column; gap: 7px;
  }
  .catalog-title-row { display: flex; align-items: center; justify-content: space-between; font-size: 13px; font-weight: 700; }
  .catalog-sub-hint { font-size: 11px; color: var(--text-muted); font-weight: 400; }
  .catalog-search {
    width: 100%; height: 28px; padding: 0 9px; border-radius: 6px;
    border: 1px solid var(--border); background: var(--panel); color: var(--text);
    font-size: 12px; outline: none;
  }
  .catalog-search:focus { border-color: var(--accent); }
  .catalog-actions { display: flex; gap: 3px; flex-wrap: nowrap; overflow-x: auto; }
  .catalog-actions .btn.tiny { padding: 0 6px; font-size: 10.5px; flex-shrink: 0; }
  .catalog-breadcrumb {
    height: 40px; min-height: 40px; max-height: 40px; overflow-y: auto;
    padding: 4px 8px; border-radius: 6px; border: 1px solid var(--border);
    background: var(--panel); color: var(--text-muted);
    font-family: var(--mono); font-size: 11px; line-height: 15px;
    word-break: break-all; display: flex; align-items: flex-start; align-content: flex-start; gap: 4px; flex-wrap: wrap;
  }
  .catalog-breadcrumb .bc-seg { color: var(--text); font-weight: 600; }
  .catalog-breadcrumb .bc-seg.last { color: var(--tree-on-text); font-weight: 700; }
  .catalog-breadcrumb .bc-sep { color: var(--text-muted); opacity: 0.7; }
  .catalog-list {
    flex: 1; overflow-y: auto; padding: 8px 8px 20px 8px;
    display: flex; flex-direction: column; gap: 2px;
  }
  .tree-branch {
    margin-left: 11px; padding-left: 9px;
    border-left: 2px solid var(--tree-guide);
    display: flex; flex-direction: column; gap: 2px;
    margin-top: 1px; margin-bottom: 3px;
  }
  .tree-branch.is-active { border-left-color: var(--tree-guide-active); }
  .tree-dir-row, .tree-file-row, .tree-paired-row {
    display: flex; align-items: center; gap: 6px; min-height: 30px;
    padding: 3px 7px; border-radius: 7px; cursor: pointer; font-size: 12px;
    border: 1px solid transparent;
    transition: background 0.12s ease, border-color 0.12s ease;
  }
  .tree-dir-row.depth-0 {
    margin-top: 4px; background: var(--panel-alt); border-color: var(--border);
    min-height: 32px;
  }
  .tree-dir-row.depth-0:first-child { margin-top: 0; }
  .tree-dir-row:hover, .tree-file-row:hover, .tree-paired-row:hover {
    background: var(--panel-alt); border-color: var(--border);
  }
  .tree-dir-row.muted { opacity: 0.68; }
  .tree-dir-row.has-selected {
    background: var(--tree-dir-on-bg);
    border-color: rgba(37, 99, 235, 0.35);
    box-shadow: inset 3px 0 0 var(--tree-guide-active);
  }
  .tree-dir-row.has-selected .tree-label { color: var(--tree-on-text); font-weight: 700; }
  .tree-file-row.has-selected {
    background: var(--tree-file-on-bg);
    border-color: rgba(37, 99, 235, 0.45);
    box-shadow: inset 3.5px 0 0 var(--tree-guide-active);
  }
  .tree-file-row.has-selected .tree-label { color: var(--tree-on-text); font-weight: 700; }
  .tree-file-row.tree-flash { animation: treeflash 1.5s ease; }
  @keyframes treeflash {
    0% { background: rgba(37, 99, 235, 0.48); box-shadow: inset 4px 0 0 var(--accent); }
    100% { background: transparent; }
  }
  .tree-caret {
    width: 20px; height: 20px; display: inline-flex; align-items: center; justify-content: center;
    color: var(--text); background: var(--tree-caret-bg); flex-shrink: 0; border-radius: 5px;
    transition: background 0.12s ease, color 0.12s ease;
  }
  .tree-caret svg { transition: transform 0.14s ease; }
  .tree-caret.is-open svg { transform: rotate(90deg); }
  .tree-dir-row:hover .tree-caret, .tree-file-row:hover .tree-caret {
    background: var(--accent-soft); color: var(--tree-on-text);
  }
  .tree-dir-row.has-selected .tree-caret, .tree-file-row.has-selected .tree-caret {
    background: rgba(37, 99, 235, 0.18); color: var(--tree-on-text);
  }
  .tree-caret.empty { visibility: hidden; background: transparent; }
  .tree-cb { margin: 0; cursor: pointer; flex-shrink: 0; accent-color: var(--accent); width: 15px; height: 15px; }
  .tree-cb-spacer { width: 15px; height: 15px; flex-shrink: 0; display: inline-block; }
  .tree-icon { width: 16px; height: 16px; flex-shrink: 0; display: inline-flex; align-items: center; justify-content: center; color: var(--text-muted); }
  .tree-icon.dir { color: #f59e0b; }
  .tree-icon.file-h { color: var(--accent); }
  .tree-icon.file-cpp { color: var(--text-muted); }
  .tree-icon.file-lua { color: var(--edge-owns); }
  .tree-icon.file-cs { color: var(--edge-weak); }
  .tree-label {
    flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap;
    font-family: var(--mono); font-size: 12px; color: var(--text);
  }
  .tree-dir-row .tree-label { font-weight: 700; }
  .tree-dir-row.depth-0 .tree-label { font-size: 12.5px; letter-spacing: 0.2px; }
  .tree-paired-row .tree-label { color: var(--text-muted); font-size: 11.5px; }
  .tree-count {
    font-size: 10.5px; font-family: var(--mono); color: var(--text-muted);
    padding: 1px 6px; border-radius: 999px; background: var(--panel); border: 1px solid var(--border);
    flex-shrink: 0; font-weight: 600;
  }
  .tree-count.has-on {
    color: #ffffff; border-color: var(--accent); background: var(--accent); font-weight: 700;
    box-shadow: 0 1px 4px rgba(37, 99, 235, 0.28);
  }
  .tree-paired-pill {
    font-size: 10px; font-family: var(--mono); padding: 1px 6px; border-radius: 4px;
    border: 1px dashed var(--border); color: var(--text-muted); flex-shrink: 0; font-weight: 600;
  }
  .tree-paired-row:hover .tree-paired-pill { border-color: var(--accent); color: var(--accent); background: var(--accent-soft); }
  .tree-file-symbols {
    margin: 2px 0 6px 11px; padding: 4px 5px 4px 9px;
    border-left: 2.5px solid var(--tree-guide); background: var(--panel-alt);
    border-radius: 0 7px 7px 0; display: flex; flex-direction: column; gap: 3px;
  }
  .tree-file-symbols.has-selected { border-left-color: var(--tree-guide-active); }
  .tree-sym-row {
    display: flex; align-items: center; gap: 6px; padding: 4px 7px; border-radius: 6px;
    cursor: pointer; font-size: 11.5px; border: 1px solid transparent;
    transition: background 0.12s ease, border-color 0.12s ease;
  }
  .tree-sym-row:hover { background: var(--panel); border-color: var(--border); }
  .tree-sym-row.is-checked {
    background: var(--tree-sym-on-bg);
    border-color: rgba(37, 99, 235, 0.45);
    box-shadow: inset 3px 0 0 var(--tree-sym-on-border);
  }
  .tree-sym-row.is-checked .tree-sym-name { color: var(--tree-on-text); font-weight: 700; }
  .tree-sym-row.is-selected {
    background: var(--tree-sel-bg);
    border-color: var(--tree-sel-bg);
    box-shadow: 0 2px 8px rgba(37, 99, 235, 0.35);
  }
  .tree-sym-row.is-selected .tree-sym-name { color: var(--tree-sel-text); font-weight: 700; }
  .tree-sym-row.is-selected .cat-item-kind {
    background: rgba(255, 255, 255, 0.18); border-color: rgba(255, 255, 255, 0.5); color: #ffffff;
  }
  .tree-sym-row.is-selected .tree-sym-locate { color: #ffffff; opacity: 1; }
  .tree-sym-name {
    flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap;
    font-family: var(--mono); font-size: 11.5px; color: var(--text);
  }
  .tree-sym-locate {
    border: none; background: transparent; color: var(--tree-on-text); cursor: pointer;
    font-size: 12px; padding: 1px 4px; border-radius: 4px; flex-shrink: 0; opacity: 0.72;
  }
  .tree-sym-row.is-checked:hover .tree-sym-locate,
  .tree-sym-row.is-selected .tree-sym-locate { opacity: 1; }
  .tree-sym-locate:hover { background: rgba(37, 99, 235, 0.18); }
  .cat-item-kind {
    font-size: 10px; padding: 1px 5px; border-radius: 4px; flex-shrink: 0; font-family: var(--mono);
    background: var(--panel); border: 1px solid var(--border); color: var(--text-muted); font-weight: 600;
  }
  .cat-item-kind.k-struct, .cat-item-kind.k-enum { border-color: var(--edge-class); color: var(--edge-class); }
  .cat-item-kind.k-class { border-color: var(--edge-uses); color: var(--edge-uses); }
  .cat-item-kind.k-lua { border-color: var(--edge-owns); color: var(--edge-owns); }
  .cat-item-kind.k-namespace { border-color: var(--edge-weak); color: var(--edge-weak); }
  .cat-perm-dot { width: 8px; height: 8px; border-radius: 50%; flex-shrink: 0; }
  .cat-perm-dot.p-NO { background: var(--no-border); }
  .cat-perm-dot.p-ASK { background: var(--ask-border); }
  .cat-perm-dot.p-YES { background: var(--yes-border); }

  /* 画布主区 */
  .viewport {
    position: fixed; top: 54px; left: 0; right: 0; bottom: 0;
    background-color: var(--bg);
    background-image: radial-gradient(var(--bg-dot) 1.2px, transparent 1.2px);
    background-size: 20px 20px;
    overflow: hidden; cursor: grab;
  }
  .viewport.dragging { cursor: grabbing; }
  .viewport.with-catalog { left: var(--catalog-w); }
  .viewport.with-drawer { right: 410px; }
  .hud-bottom-left.with-catalog { left: calc(var(--catalog-w) + 14px); }

  .world {
    position: absolute; top: 0; left: 0; transform-origin: 0 0;
  }

  /* 空画布引导提示 */
  .empty-canvas-hint {
    position: absolute; inset: 0; z-index: 12; pointer-events: none;
    display: none; align-items: center; justify-content: center; padding: 24px;
  }
  .empty-canvas-hint.open { display: flex; }
  .empty-canvas-card {
    pointer-events: auto; max-width: 440px; text-align: center;
    background: var(--panel); border: 1.5px dashed var(--border); border-radius: 14px;
    padding: 24px 28px; box-shadow: var(--shadow);
    display: flex; flex-direction: column; align-items: center; gap: 10px;
  }
  .empty-canvas-title { font-size: 15px; font-weight: 700; color: var(--text); }
  .empty-canvas-desc { font-size: 12.5px; color: var(--text-muted); line-height: 1.6; }
  .empty-canvas-actions { display: flex; gap: 8px; flex-wrap: wrap; justify-content: center; margin-top: 4px; }

  /* 框选矩形 */
  .marquee-box {
    position: fixed; z-index: 50; display: none; pointer-events: none;
    border: 1.5px solid var(--accent); background: rgba(37, 99, 235, 0.12); border-radius: 4px;
  }

  /* SVG 连线层 */
  svg.edges-layer {
    position: absolute; top: 0; left: 0; width: 1px; height: 1px; overflow: visible; pointer-events: none; z-index: 5;
  }
  .edge-halo {
    fill: none; stroke: var(--panel); stroke-width: 7; stroke-linecap: round;
    opacity: 0; pointer-events: none; transition: opacity 0.16s ease;
  }
  .edge-halo.hl { opacity: 0.92; }
  .edge-path {
    fill: none; pointer-events: stroke; transition: opacity 0.16s ease, stroke-width 0.16s ease;
  }
  .edge-path.dim { opacity: 0.07 !important; }
  /* 聚焦高亮保留连线原始类型颜色与线型, 仅加粗并叠加底层光晕, 绝不改变颜色 */
  .edge-path.hl-focus { stroke-width: 3.4 !important; opacity: 1 !important; }
  .edge-path.hl-dash-flow { animation: dashflow 0.9s linear infinite; }
  @keyframes dashflow { to { stroke-dashoffset: -24; } }

  .edge-label-bg { fill: var(--panel); stroke: var(--border); stroke-width: 1; rx: 4; }
  .edge-label-text { font-size: 10px; font-family: var(--mono); fill: var(--text-muted); }
  .edge-label-group.dim { opacity: 0.06; }
  .edge-label-group.hl .edge-label-text { fill: var(--text); font-weight: 700; }

  /* 节点卡片 */
  .node-card {
    position: absolute; z-index: 10; border-radius: 10px;
    background: var(--panel); border: 2px solid var(--border);
    box-shadow: var(--shadow); cursor: grab;
    transition: opacity 0.16s ease, box-shadow 0.16s ease, border-color 0.16s ease;
    display: flex; flex-direction: column;
  }
  .node-card:hover { box-shadow: var(--shadow-lg); z-index: 20; }
  .node-card.is-dragging, .node-card.is-resizing {
    z-index: 45 !important; transition: none !important;
    box-shadow: 0 18px 38px rgba(15, 23, 42, 0.24) !important;
  }
  .node-card.is-dragging { cursor: grabbing !important; }
  .node-card.is-resizing { border-color: var(--accent) !important; }
  .node-card.multi-sel {
    box-shadow: 0 0 0 2.5px #f59e0b, var(--shadow-lg); z-index: 26;
  }
  .node-card.perm-NO { border-color: var(--no-border); }
  .node-card.perm-ASK { border-color: var(--ask-border); }
  .node-card.perm-YES { border-color: var(--yes-border); }
  .node-card.perm-EXT { border-color: var(--ext-border); border-style: dashed; background: var(--ext-bg); }

  .node-card.dim { opacity: 0.16; filter: grayscale(0.55); }
  .node-card.selected {
    z-index: 30; border-color: var(--accent);
    box-shadow: 0 0 0 4px var(--accent), 0 0 24px rgba(37, 99, 235, 0.42);
  }
  .node-card.hl-up {
    z-index: 22; border-color: var(--upstream);
    box-shadow: 0 0 0 3.5px var(--upstream), 0 0 18px rgba(2, 132, 199, 0.36);
  }
  .node-card.hl-down {
    z-index: 22; border-color: var(--downstream);
    box-shadow: 0 0 0 3.5px var(--downstream), 0 0 18px rgba(124, 58, 237, 0.36);
  }
  .node-card.hl-both {
    z-index: 24; border-color: var(--mutual);
    box-shadow: 0 0 0 3.5px var(--mutual), 0 0 20px rgba(225, 29, 72, 0.40);
  }

  .node-head {
    padding: 9px 10px 6px 8px; display: flex; align-items: flex-start; justify-content: space-between; gap: 6px;
    flex-shrink: 0; border-radius: 8px 8px 0 0;
  }
  .drag-grip {
    color: var(--text-muted); opacity: 0.55; font-size: 12px; line-height: 1.25;
    flex-shrink: 0; padding-top: 1px; letter-spacing: -1px;
  }
  .node-card:hover .drag-grip { opacity: 1; color: var(--accent); }
  .perm-NO .node-head { background: var(--no-bg); }
  .perm-ASK .node-head { background: var(--ask-bg); }
  .perm-YES .node-head { background: var(--yes-bg); }
  .perm-EXT .node-head { background: var(--ext-bg); }

  .node-title-wrap { min-width: 0; flex: 1; }
  .node-title {
    font-size: 12.5px; font-weight: 700; font-family: var(--mono);
    overflow-wrap: anywhere; word-break: normal; line-height: 1.25; color: var(--text);
  }
  .node-kind {
    font-size: 10px; color: var(--text-muted); margin-top: 2px;
    display: flex; gap: 5px; align-items: center; min-width: 0;
  }
  .node-file-path {
    overflow: hidden; text-overflow: ellipsis; white-space: nowrap;
    font-family: var(--mono); font-size: 9.5px;
  }

  .perm-badge {
    font-size: 10px; font-weight: 800; padding: 2px 6px; border-radius: 5px;
    flex-shrink: 0; letter-spacing: 0.3px; cursor: pointer; transition: transform 0.1s ease;
  }
  .perm-badge:hover { transform: scale(1.08); }
  .perm-EXT .perm-badge { cursor: default; }
  .perm-EXT .perm-badge:hover { transform: none; }
  .node-card.kind-struct, .node-card.kind-enum { border-style: dashed; }
  .kind-pill {
    font-size: 9px; font-weight: 700; padding: 0 4px; border-radius: 3px;
    background: var(--panel); border: 1px solid var(--border); color: var(--edge-class);
  }
  .perm-NO .perm-badge { background: var(--no-border); color: #fff; }
  .perm-ASK .perm-badge { background: var(--ask-border); color: #fff; }
  .perm-YES .perm-badge { background: var(--yes-border); color: #fff; }
  .perm-EXT .perm-badge { background: var(--ext-border); color: #fff; }

  .chain-tag {
    position: absolute; top: -13px; left: 10px; font-size: 11px; font-weight: 800;
    padding: 2px 9px; border-radius: 999px; color: #fff; display: none; z-index: 35;
    border: 2px solid var(--panel); box-shadow: 0 2px 8px rgba(15, 23, 42, 0.25);
    letter-spacing: 0.3px; white-space: nowrap; pointer-events: none;
  }
  .node-card.selected .chain-tag.cur { display: inline-block; background: var(--accent); }
  .node-card.hl-up .chain-tag.up { display: inline-block; background: var(--upstream); }
  .node-card.hl-down .chain-tag.down { display: inline-block; background: var(--downstream); }
  .node-card.hl-both .chain-tag.both { display: inline-block; background: var(--mutual); }

  .node-body { padding: 6px 10px 8px 10px; font-size: 11.5px; color: var(--text-muted); line-height: 1.4; flex-shrink: 0; }
  .node-card:not(.uml-open) .node-body { border-radius: 0 0 8px 8px; }
  .node-card.custom-h:not(.uml-open) .node-body {
    flex: 1; min-height: 0; display: flex; flex-direction: column;
  }
  .node-role {
    color: var(--text); font-size: 11.5px; margin-bottom: 5px;
    overflow-wrap: anywhere; word-break: break-word;
  }
  .node-card.custom-h:not(.uml-open) .node-role {
    flex: 1; min-height: 0; overflow-y: auto;
  }
  .node-meta-bar {
    display: flex; align-items: center; justify-content: space-between; gap: 6px;
    font-size: 10.5px; font-family: var(--mono); color: var(--text-muted);
    padding-top: 4px; border-top: 1px solid var(--border); flex-shrink: 0;
  }
  .node-card.custom-h:not(.uml-open) .node-meta-bar { margin-top: auto; }
  .node-expand-btn {
    border: none; background: transparent; color: var(--accent); cursor: pointer;
    font-size: 10.5px; font-weight: 600; padding: 0 3px;
  }
  .node-expand-btn:hover { text-decoration: underline; }

  /* 卡片内展开的 UML 成员区 */
  .node-uml {
    display: none; border-top: 1px solid var(--border); background: var(--panel-alt);
    padding: 6px 8px; max-height: 280px; overflow-y: auto; border-radius: 0 0 8px 8px;
    font-family: var(--mono); font-size: 10.5px; line-height: 1.45;
  }
  .node-card.uml-open .node-uml { display: block; }
  .node-card.custom-h.uml-open .node-uml { flex: 1; min-height: 0; max-height: none; }

  /* 单卡边角拖拽手柄 */
  .resize-handle { position: absolute; z-index: 32; }
  .resize-handle.n  { top: 0; left: 8px; right: 8px; height: 5px; cursor: ns-resize; }
  .resize-handle.s  { bottom: 0; left: 8px; right: 8px; height: 5px; cursor: ns-resize; }
  .resize-handle.e  { top: 8px; right: 0; bottom: 8px; width: 5px; cursor: ew-resize; }
  .resize-handle.w  { top: 8px; left: 0; bottom: 8px; width: 5px; cursor: ew-resize; }
  .resize-handle.nw { top: 0; left: 0; width: 10px; height: 10px; cursor: nwse-resize; }
  .resize-handle.ne { top: 0; right: 0; width: 10px; height: 10px; cursor: nesw-resize; }
  .resize-handle.sw { bottom: 0; left: 0; width: 10px; height: 10px; cursor: nesw-resize; }
  .resize-handle.se { bottom: 0; right: 0; width: 12px; height: 12px; cursor: nwse-resize; }
  .resize-handle.se::after {
    content: ""; position: absolute; right: 3px; bottom: 3px; width: 6px; height: 6px;
    border-right: 1.8px solid var(--text-muted); border-bottom: 1.8px solid var(--text-muted);
    opacity: 0; transition: opacity 0.14s ease; pointer-events: none;
  }
  .node-card:hover .resize-handle.se::after,
  .node-card.is-resizing .resize-handle.se::after { opacity: 0.7; border-color: var(--accent); }
  .uml-sec-title {
    font-size: 9.5px; font-weight: 700; text-transform: uppercase; letter-spacing: 0.6px;
    color: var(--text-muted); margin: 4px 0 2px 0;
  }
  .uml-line {
    white-space: normal; overflow-wrap: anywhere; word-break: break-word;
    padding: 1.5px 0 1.5px 12px; text-indent: -12px; line-height: 1.42; color: var(--text);
  }
  .uml-vis { font-weight: 700; margin-right: 3px; }
  .uml-vis.pub { color: #16a34a; }
  .uml-vis.pro { color: #d97706; }
  .uml-vis.pri { color: #dc2626; }
  .uml-type { color: var(--text-muted); }
  .uml-code-desc {
    display: inline-block; max-width: 100%; text-indent: 0; vertical-align: top;
    white-space: normal; overflow-wrap: anywhere; word-break: break-word;
    color: var(--text-muted); font-family: var(--sans); font-style: italic; opacity: 0.92;
  }

  /* 左下角聚焦状态条与图例 */
  .hud-bottom-left {
    position: fixed; left: 14px; bottom: 14px; z-index: 35;
    display: flex; flex-direction: column; gap: 8px; pointer-events: none;
    transition: left 0.16s ease, bottom 0.16s ease;
  }
  .hud-bottom-left.with-catalog { left: calc(var(--catalog-w) + 14px); bottom: 54px; max-width: calc(100vw - var(--catalog-w) - 28px); }
  .hud-bottom-left.with-drawer { bottom: 54px; max-width: calc(100vw - 440px); }
  .hud-bottom-left.with-catalog.with-drawer { max-width: calc(100vw - var(--catalog-w) - 440px); }
  .focus-banner {
    pointer-events: auto; display: none; align-items: center; gap: 10px;
    background: var(--panel); border: 1.5px solid var(--accent); border-radius: 10px;
    padding: 8px 12px; box-shadow: var(--shadow-lg); font-size: 12px;
  }
  .focus-banner.open { display: flex; }
  .legend-bar {
    pointer-events: auto; display: flex; align-items: center; gap: 10px; flex-wrap: wrap;
    background: var(--panel); border: 1px solid var(--border); border-radius: 9px;
    padding: 6px 10px; box-shadow: var(--shadow); font-size: 11px; color: var(--text-muted);
  }
  .legend-item { display: inline-flex; align-items: center; gap: 5px; }
  .legend-line { width: 18px; height: 2px; display: inline-block; }

  .hud-bottom-right {
    position: fixed; right: 14px; bottom: 14px; z-index: 36;
    display: flex; align-items: center; gap: 4px; flex-wrap: nowrap;
    background: var(--panel); border: 1px solid var(--border); border-radius: 9px;
    padding: 4px 7px; box-shadow: var(--shadow); font-size: 11px; font-family: var(--mono);
    transition: right 0.16s ease;
  }
  .hud-bottom-right.with-drawer { right: 424px; }
  .save-status {
    font-family: var(--sans); font-size: 11px; color: var(--yes-text);
    background: var(--yes-bg); border: 1px solid var(--yes-border);
    padding: 2px 7px; border-radius: 5px; white-space: nowrap;
  }

  /* 右侧详情抽屉 */
  .drawer {
    position: fixed; top: 54px; right: 0; bottom: 0; width: 410px; z-index: 38;
    background: var(--panel); border-left: 1px solid var(--border);
    box-shadow: -4px 0 20px rgba(15, 23, 42, 0.08);
    display: none; flex-direction: column; user-select: text;
  }
  .drawer.open { display: flex; }
  .drawer-head {
    padding: 14px 16px 12px 16px; border-bottom: 1px solid var(--border);
    background: var(--panel-alt);
  }
  .drawer-title-row { display: flex; align-items: flex-start; justify-content: space-between; gap: 8px; }
  .drawer-title { font-size: 15px; font-weight: 700; font-family: var(--mono); word-break: break-all; }
  .drawer-close {
    border: none; background: transparent; color: var(--text-muted); font-size: 18px;
    cursor: pointer; line-height: 1; padding: 2px 6px; border-radius: 5px;
  }
  .drawer-close:hover { background: var(--border); color: var(--text); }
  .drawer-role { font-size: 12.5px; color: var(--text); margin-top: 6px; line-height: 1.45; }
  .drawer-files { margin-top: 8px; display: flex; flex-direction: column; gap: 4px; }
  .file-chip {
    font-size: 11px; font-family: var(--mono); color: var(--text-muted);
    background: var(--panel); border: 1px solid var(--border); border-radius: 5px;
    padding: 3px 7px; cursor: pointer; display: flex; justify-content: space-between; align-items: center; gap: 8px;
  }
  .file-chip span:first-child { min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .file-chip span:last-child { flex-shrink: 0; white-space: nowrap; }
  .file-chip:hover { border-color: var(--accent); color: var(--accent); }

  /* 权限切换器 */
  .perm-switcher {
    margin-top: 10px; display: flex; gap: 6px; align-items: center;
  }
  .perm-opt {
    flex: 1; height: 30px; border-radius: 6px; border: 1.5px solid var(--border);
    background: var(--panel); color: var(--text-muted); font-size: 11.5px; font-weight: 700;
    cursor: pointer; transition: all 0.12s ease;
  }
  .perm-opt.active-NO { background: var(--no-bg); border-color: var(--no-border); color: var(--no-text); }
  .perm-opt.active-ASK { background: var(--ask-bg); border-color: var(--ask-border); color: var(--ask-text); }
  .perm-opt.active-YES { background: var(--yes-bg); border-color: var(--yes-border); color: var(--yes-text); }

  .drawer-body { flex: 1; overflow-y: auto; padding: 12px 16px 24px 16px; display: flex; flex-direction: column; gap: 14px; }
  .sec-head {
    font-size: 11.5px; font-weight: 700; color: var(--text-muted); text-transform: uppercase;
    letter-spacing: 0.4px; margin-bottom: 6px; display: flex; align-items: center; justify-content: space-between;
  }
  .rel-list { display: flex; flex-wrap: wrap; gap: 5px; }
  .rel-chip {
    font-size: 11px; font-family: var(--mono); padding: 3px 8px; border-radius: 6px;
    border: 1px solid var(--border); background: var(--panel-alt); cursor: pointer;
    display: inline-flex; align-items: center; gap: 5px; max-width: 100%;
  }
  .rel-chip:hover { border-color: var(--accent); color: var(--accent); }
  .rel-chip.off-canvas { border-style: dashed; opacity: 0.78; background: transparent; }
  .rel-chip.off-canvas:hover { opacity: 1; background: var(--panel-alt); }
  .rel-chip-add { font-size: 9.5px; color: var(--accent); font-weight: 700; }
  .rel-chip .rel-k { font-size: 9.5px; padding: 1px 4px; border-radius: 4px; font-weight: 700; white-space: nowrap; flex-shrink: 0; }
  .rel-chip.up .rel-k { background: rgba(2, 132, 199, 0.14); color: var(--upstream); }
  .rel-chip.down .rel-k { background: rgba(124, 58, 237, 0.14); color: var(--downstream); }

  .member-filter-bar { display: flex; gap: 6px; margin-bottom: 8px; flex-wrap: wrap; }
  .member-search {
    flex: 1; min-width: 140px; height: 28px; padding: 0 8px; font-size: 12px;
    border: 1px solid var(--border); border-radius: 6px; background: var(--panel-alt); color: var(--text);
  }
  .member-list { display: flex; flex-direction: column; gap: 5px; }
  .member-item {
    padding: 6px 8px; border-radius: 7px; border: 1px solid var(--border); background: var(--panel-alt);
    font-family: var(--mono); font-size: 11.5px; line-height: 1.45;
  }
  .member-sig { word-break: break-word; color: var(--text); }
  .member-name { font-weight: 700; }
  .member-type { color: var(--upstream); }
  .member-badge {
    font-size: 9.5px; font-weight: 700; padding: 1px 5px; border-radius: 4px;
    background: var(--accent-soft); color: var(--accent); margin-left: 5px; vertical-align: middle;
  }
  .member-desc { font-family: var(--sans); font-size: 11.5px; color: var(--text-muted); margin-top: 2px; }

  .note-box {
    width: 100%; min-height: 76px; padding: 8px; border-radius: 7px;
    border: 1px solid var(--border); background: var(--panel-alt); color: var(--text);
    font-family: var(--sans); font-size: 12px; resize: vertical;
  }

  /* 弹窗 (YAML 预览 / 双向依赖检查) */
  .modal-backdrop {
    position: fixed; inset: 0; background: rgba(15, 23, 42, 0.52); z-index: 80;
    display: none; align-items: center; justify-content: center; padding: 20px;
  }
  .modal-backdrop.open { display: flex; }
  .modal {
    width: min(760px, 100%); max-height: 85vh; background: var(--panel);
    border: 1px solid var(--border); border-radius: 12px; box-shadow: var(--shadow-lg);
    display: flex; flex-direction: column; overflow: hidden; user-select: text;
  }
  .modal-head {
    padding: 12px 16px; border-bottom: 1px solid var(--border);
    display: flex; align-items: center; justify-content: space-between; font-weight: 700; font-size: 14px;
  }
  .modal-body { padding: 14px 16px; overflow-y: auto; flex: 1; }
  .code-pre {
    margin: 0; padding: 12px; border-radius: 8px; background: var(--panel-alt);
    border: 1px solid var(--border); font-family: var(--mono); font-size: 12px;
    line-height: 1.55; white-space: pre-wrap; color: var(--text);
  }
  .toast {
    position: fixed; top: 66px; left: 50%; transform: translateX(-50%); z-index: 95;
    background: #0f172a; color: #fff; padding: 7px 14px; border-radius: 8px;
    font-size: 12px; opacity: 0; pointer-events: none; transition: opacity 0.2s ease;
  }
  .toast.show { opacity: 0.94; }
</style>
</head>
<body>

<div class="topbar">
  <div class="brand">
    <span>CleanSoftTissue</span>
    <span class="brand-pill">架构看板</span>
  </div>
  <div class="sep"></div>

  <div class="tool-group">
    <button id="btnCatalog" class="btn active" title="展开/收起源码文件树, 勾选文件下的类与结构体上画布">文件树 <b id="catalogCount">0/0</b></button>
  </div>

  <div class="search-wrap">
    <input id="globalSearch" class="search-input" type="text" placeholder="搜索类名 / 结构体 / 成员 (Ctrl+K)..." autocomplete="off" />
    <div id="searchResults" class="search-results"></div>
  </div>

  <div class="tool-group" title="控制画布显示的连线类型 (按钮颜色与线型与画布连线完全一致)">
    <button class="chip-toggle on" data-edge="inherits"><span class="chip-line" style="border-top-color:var(--edge-inherits);border-top-style:solid"></span>继承</button>
    <button class="chip-toggle on" data-edge="owns" title="强持有 / 值成员 (TObjectPtr / 指针 / 值结构体)"><span class="chip-line" style="border-top-color:var(--edge-owns);border-top-style:solid"></span>强持有</button>
    <button class="chip-toggle on" data-edge="weakRef" title="弱引用回指 (TWeakObjectPtr, 不阻止 GC)"><span class="chip-line" style="border-top-color:var(--edge-weak);border-top-style:dashed"></span>弱引用</button>
    <button class="chip-toggle on" data-edge="classRef" title="类或资产配置 (TSubclassOf / TSoftClassPtr / TSoftObjectPtr)"><span class="chip-line" style="border-top-color:var(--edge-class);border-top-style:dotted"></span>类/软引</button>
    <button class="chip-toggle on" data-edge="event" title="委托 / 事件订阅 (AddUObject / AddDynamic / AddLambda)"><span class="chip-line" style="border-top-color:var(--edge-event);border-top-style:dashed"></span>事件</button>
    <button class="chip-toggle on" data-edge="uses" title="#include / Lua require 编译与脚本引用"><span class="chip-line" style="border-top-color:var(--edge-uses);border-top-style:dashed"></span>引用</button>
  </div>

  <div class="sep"></div>

  <div class="tool-group">
    <button id="btnDepth" class="btn active" title="切换点击节点时的链路追踪范围">链路: 全部上下游</button>
    <button id="btnUmlAll" class="btn active" title="在画布卡片内直接展开/收起类成员">画布: UML展开</button>
  </div>

  <div class="spacer"></div>

  <div class="tool-group" id="permFilters" title="当前画布上 NO/ASK/YES 卡片数量 (点击按权限高亮)">
    <span class="stat-pill no" data-perm="NO">NO <b id="cntNO">0</b></span>
    <span class="stat-pill ask" data-perm="ASK">ASK <b id="cntASK">0</b></span>
    <span class="stat-pill yes" data-perm="YES">YES <b id="cntYES">0</b></span>
  </div>

  <div class="sep"></div>

  <div class="tool-group">
    <button id="btnCommentRules" class="btn" title="查看源码注释自动导入规则">注释规则</button>
    <button id="btnYaml" class="btn">权限 YAML</button>
    <button id="btnHealth" class="btn">依赖体检</button>
    <button id="btnRescan" class="btn" style="display:none">重新扫描</button>
    <button id="btnTheme" class="btn" title="切换浅色/深色主题">深色</button>
  </div>
</div>

<!-- 左侧源码文件树 (严格按磁盘物理目录展示, 末级文件下勾选类/结构体上画布) -->
<aside id="catalogPanel" class="catalog-panel open">
  <div class="catalog-head">
    <div class="catalog-title-row">
      <span>源码文件树 <span class="catalog-sub-hint">Source/CleanSoftTissue</span></span>
      <button id="catalogClose" class="drawer-close" title="收起文件树">&times;</button>
    </div>
    <input id="catalogSearch" class="catalog-search" type="text" placeholder="过滤目录 / 文件名 / 类 / 结构体 / 枚举..." autocomplete="off" />
    <div class="catalog-actions">
      <button id="btnTreeExpandAll" class="btn tiny" title="展开全部目录">展开目录</button>
      <button id="btnTreeCollapseAll" class="btn tiny" title="折叠到顶层目录">折叠目录</button>
      <button id="btnTogglePairedCpp" class="btn tiny active" title="显示/隐藏 Private 下与头文件配对的 .cpp 文件">配对.cpp</button>
      <button id="btnCatClearAll" class="btn tiny" title="取消全部勾选, 清空画布">清空画布</button>
      <button id="btnExportVis" class="btn tiny" title="保存勾选到 Docs/Architecture/prototype_visibility.json">导出</button>
      <button id="btnImportVis" class="btn tiny" title="自动读取 Docs/Architecture/prototype_visibility.json (按住 Shift 点击可手动选文件)">导入</button>
    </div>
    <div id="catalogBreadcrumb" class="catalog-breadcrumb" title="当前悬停或选中项的完整路径">
      <span>路径:</span><span class="bc-seg last">Source/CleanSoftTissue</span>
    </div>
  </div>
  <div id="catalogList" class="catalog-list"></div>
  <div id="catalogResizer" class="catalog-resizer" title="拖拽调整文件树宽度"></div>
</aside>

<div id="viewport" class="viewport with-catalog">
  <div id="emptyCanvasHint" class="empty-canvas-hint">
    <div class="empty-canvas-card">
      <div class="empty-canvas-title">画布当前为空</div>
      <div class="empty-canvas-desc">
        请在左侧 <b>源码文件树</b>（<code>Public/</code> · <code>Private/</code> · <code>Lua/</code>）勾选文件，或点开文件单独勾选其中的 <b>类 / 结构体 / 枚举</b>。<br />
        只有你勾选的内容才会显示在画布上，位置与勾选记录均可保存。
      </div>
      <div class="empty-canvas-actions">
        <button id="btnEmptyOpenTree" class="btn active">打开左侧文件树</button>
      </div>
    </div>
  </div>
  <div id="world" class="world">
    <svg id="edgesLayer" class="edges-layer">
      <defs>
        <marker id="arr-inherits" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="9" markerHeight="9" orient="auto-start-reverse">
          <path d="M 1 2 L 10 6 L 1 10 z" style="fill:var(--panel);stroke:var(--edge-inherits)" stroke-width="1.8" />
        </marker>
        <marker id="arr-inherits-up" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="9" markerHeight="9" orient="auto-start-reverse">
          <path d="M 1 2 L 10 6 L 1 10 z" style="fill:var(--panel);stroke:var(--upstream)" stroke-width="1.9" />
        </marker>
        <marker id="arr-inherits-down" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="9" markerHeight="9" orient="auto-start-reverse">
          <path d="M 1 2 L 10 6 L 1 10 z" style="fill:var(--panel);stroke:var(--downstream)" stroke-width="1.9" />
        </marker>
        <marker id="arr-owns" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 1 6 L 6 2 L 11 6 L 6 10 z" style="fill:var(--edge-owns)" />
        </marker>
        <marker id="arr-owns-up" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 1 6 L 6 2 L 11 6 L 6 10 z" style="fill:var(--upstream)" />
        </marker>
        <marker id="arr-owns-down" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 1 6 L 6 2 L 11 6 L 6 10 z" style="fill:var(--downstream)" />
        </marker>
        <marker id="arr-weakRef" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 1 6 L 6 2 L 11 6 L 6 10 z" style="fill:var(--panel);stroke:var(--edge-weak)" stroke-width="1.8" />
        </marker>
        <marker id="arr-weakRef-up" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 1 6 L 6 2 L 11 6 L 6 10 z" style="fill:var(--panel);stroke:var(--upstream)" stroke-width="1.9" />
        </marker>
        <marker id="arr-weakRef-down" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 1 6 L 6 2 L 11 6 L 6 10 z" style="fill:var(--panel);stroke:var(--downstream)" stroke-width="1.9" />
        </marker>
        <marker id="arr-classRef" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <rect x="2.5" y="2.5" width="7" height="7" rx="1.2" style="fill:var(--panel);stroke:var(--edge-class)" stroke-width="1.8" />
        </marker>
        <marker id="arr-classRef-up" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <rect x="2.5" y="2.5" width="7" height="7" rx="1.2" style="fill:var(--panel);stroke:var(--upstream)" stroke-width="1.9" />
        </marker>
        <marker id="arr-classRef-down" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <rect x="2.5" y="2.5" width="7" height="7" rx="1.2" style="fill:var(--panel);stroke:var(--downstream)" stroke-width="1.9" />
        </marker>
        <marker id="arr-event" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 2 2 L 10 6 L 2 10 L 4.5 6 z" style="fill:var(--edge-event)" />
        </marker>
        <marker id="arr-event-up" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 2 2 L 10 6 L 2 10 L 4.5 6 z" style="fill:var(--upstream)" />
        </marker>
        <marker id="arr-event-down" viewBox="0 0 12 12" refX="10" refY="6" markerWidth="8" markerHeight="8" orient="auto">
          <path d="M 2 2 L 10 6 L 2 10 L 4.5 6 z" style="fill:var(--downstream)" />
        </marker>
        <marker id="arr-uses" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="7" markerHeight="7" orient="auto">
          <path d="M 1 1.5 L 8.5 5 L 1 8.5" fill="none" style="stroke:var(--edge-uses)" stroke-width="1.8" />
        </marker>
        <marker id="arr-uses-up" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="7" markerHeight="7" orient="auto">
          <path d="M 1 1.5 L 8.5 5 L 1 8.5" fill="none" style="stroke:var(--upstream)" stroke-width="1.9" />
        </marker>
        <marker id="arr-uses-down" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="7" markerHeight="7" orient="auto">
          <path d="M 1 1.5 L 8.5 5 L 1 8.5" fill="none" style="stroke:var(--downstream)" stroke-width="1.9" />
        </marker>
        <marker id="arr-mutual" viewBox="0 0 10 10" refX="8" refY="5" markerWidth="7" markerHeight="7" orient="auto">
          <path d="M 1 1.5 L 8.5 5 L 1 8.5 z" style="fill:var(--mutual)" />
        </marker>
      </defs>
      <g id="edgeHalosGroup"></g>
      <g id="edgesGroup"></g>
      <g id="edgeLabelsGroup"></g>
    </svg>
    <div id="nodesLayer"></div>
  </div>
  <div id="marqueeBox" class="marquee-box"></div>
</div>

<div id="hudBottomLeft" class="hud-bottom-left with-catalog">
  <div id="focusBanner" class="focus-banner">
    <span id="focusText"></span>
    <button id="btnClearFocus" class="btn tiny">退出聚焦 (Esc)</button>
  </div>
  <div class="legend-bar">
    <span class="legend-item"><span class="legend-line" style="background:var(--edge-inherits)"></span>继承/实现</span>
    <span class="legend-item"><span class="legend-line" style="background:var(--edge-owns)"></span>强持有</span>
    <span class="legend-item"><span class="legend-line" style="border-top:2px dashed var(--edge-weak);height:0"></span>弱引用</span>
    <span class="legend-item"><span class="legend-line" style="border-top:2px dotted var(--edge-class);height:0"></span>类/软引</span>
    <span class="legend-item"><span class="legend-line" style="border-top:2px dashed var(--edge-event);height:0"></span>事件订阅</span>
    <span class="legend-item"><span class="legend-line" style="border-top:2px dashed var(--edge-uses);height:0"></span>#include/Lua</span>
    <span class="legend-item"><span class="dot" style="background:var(--upstream)"></span>上游卡片</span>
    <span class="legend-item"><span class="dot" style="background:var(--downstream)"></span>下游卡片</span>
    <span class="legend-item"><span class="dot" style="background:var(--mutual)"></span>双向卡片</span>
    <span class="legend-item" style="color:var(--text)">点卡片徽章改权限 · 拖拽卡片/八向缩放 · Shift+框选多移 · Ctrl+S 保存布局与权限 · Ctrl+Z 撤销</span>
  </div>
</div>

<div id="hudZoom" class="hud-bottom-right">
  <span id="saveStatus" class="save-status">就绪</span>
  <button id="btnSnap" class="btn tiny active" title="拖拽时自动对齐 10px 网格">网格吸附</button>
  <button id="btnSaveLayout" class="btn tiny" title="Ctrl+S: 同时保存 prototype_layout.json 与 prototype_permissions.yaml 到 Docs/Architecture/">保存 (Ctrl+S)</button>
  <button id="btnImportLayout" class="btn tiny" title="自动读取 Docs/Architecture/prototype_layout.json (按住 Shift 点击可手动选择其他 JSON 文件)">导入布局</button>
  <input id="layoutFileInput" type="file" accept=".json" style="display:none" />
  <input id="visibilityFileInput" type="file" accept=".json" style="display:none" />
  <button id="btnZoomOut" class="btn tiny">-</button>
  <span id="zoomLabel">100%</span>
  <button id="btnZoomIn" class="btn tiny">+</button>
  <button id="btnFit" class="btn tiny">适应全屏</button>
  <button id="btnResetLayout" class="btn tiny" title="将当前画布上已勾选卡片重新无重叠整理排布">整理排版</button>
</div>

<aside id="drawer" class="drawer">
  <div class="drawer-head">
    <div class="drawer-title-row">
      <div id="dTitle" class="drawer-title"></div>
      <button id="dClose" class="drawer-close" title="关闭面板">&times;</button>
    </div>
    <div id="dRole" class="drawer-role"></div>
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
const DISK_BAKED_LAYOUT = JSON.parse(JSON.stringify((INITIAL_GRAPH && INITIAL_GRAPH.savedLayout) || {}));
const DISK_BAKED_VISIBILITY = JSON.parse(JSON.stringify((INITIAL_GRAPH && INITIAL_GRAPH.savedVisibility) || {}));

const STORAGE_PREFIX = "cst_arch_proto_v1_";
const STORAGE_GEN_KEY = STORAGE_PREFIX + "gen_at";
const VIEW_PREFS_KEY = STORAGE_PREFIX + "view_prefs_v3";
const LAYOUT_STORAGE_KEY = STORAGE_PREFIX + "layout_v2";
const VISIBILITY_STORAGE_KEY = STORAGE_PREFIX + "visibility_v2";
const CARD_W = 310;
const CARD_MIN_W = 190;
const CARD_MIN_H = 92;
const CARD_MAX_W = 900;
const CARD_MAX_H = 1200;
const CARD_GAP_X = 76;
const CARD_GAP_Y = 64;

const state = {
  graph: INITIAL_GRAPH,
  nodeMap: new Map(),
  cardEls: new Map(),   // id -> HTMLElement
  edgeEls: new Map(),   // edgeId -> { edge, halo, path, labelGroup, rect, text, textLen }
  pos: {},              // id -> {x, y}
  customSizes: {},      // id -> {w?, h?}
  dims: {},             // id -> {w, h}
  expanded: new Set(),
  collapsed: new Set(), // 全局 UML 展开模式下单张手动收起的卡片
  multiSelected: new Set(),
  undoStack: [],
  snapGrid: true,
  umlAll: true,         // 默认 UML 展开
  selectedId: null,
  fullChain: true,      // true = 完整上下游链, false = 仅 1 跳
  permFilter: null,     // null | "NO" | "ASK" | "YES"
  edgeToggles: { inherits: true, owns: true, weakRef: true, classRef: true, event: true, uses: true },
  pan: { x: 40, y: 30, scale: 0.9 },
  memberFilter: "",
  memberVis: "ALL",
  visibility: {},       // nodeId -> true (仅勾选的文件下类/结构体显示在画布上)
  catalogOpen: true,    // 默认展开左侧物理文件树
  catalogWidth: 360,
  catalogQuery: "",
  showPairedCpp: true,  // 默认在 Private 下保留配对 .cpp 以还原磁盘物理结构
  expandedDirs: new Set(),
  expandedFiles: new Set(),
  hasSavedTreeState: false,
  docsDirHandle: null,
};

const els = {
  viewport: document.getElementById("viewport"),
  world: document.getElementById("world"),
  emptyCanvasHint: document.getElementById("emptyCanvasHint"),
  edgeHalosGroup: document.getElementById("edgeHalosGroup"),
  edgesGroup: document.getElementById("edgesGroup"),
  edgeLabelsGroup: document.getElementById("edgeLabelsGroup"),
  nodesLayer: document.getElementById("nodesLayer"),
  marqueeBox: document.getElementById("marqueeBox"),
  saveStatus: document.getElementById("saveStatus"),
  layoutFileInput: document.getElementById("layoutFileInput"),
  visibilityFileInput: document.getElementById("visibilityFileInput"),
  catalogPanel: document.getElementById("catalogPanel"),
  catalogResizer: document.getElementById("catalogResizer"),
  catalogSearch: document.getElementById("catalogSearch"),
  catalogBreadcrumb: document.getElementById("catalogBreadcrumb"),
  catalogList: document.getElementById("catalogList"),
  catalogCount: document.getElementById("catalogCount"),
  btnCatalog: document.getElementById("btnCatalog"),
  btnTogglePairedCpp: document.getElementById("btnTogglePairedCpp"),
  hudBottomLeft: document.getElementById("hudBottomLeft"),
  drawer: document.getElementById("drawer"),
  dTitle: document.getElementById("dTitle"),
  dRole: document.getElementById("dRole"),
  dFiles: document.getElementById("dFiles"),
  dPermWrap: document.getElementById("dPermWrap"),
  drawerBody: document.getElementById("drawerBody"),
  focusBanner: document.getElementById("focusBanner"),
  focusText: document.getElementById("focusText"),
  hudZoom: document.getElementById("hudZoom"),
  zoomLabel: document.getElementById("zoomLabel"),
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
  showToast._t = setTimeout(() => els.toast.classList.remove("show"), 2000);
}

function escapeHtml(str) {
  return String(str || "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

function applyCatalogWidth(w) {
  const clamped = Math.max(260, Math.min(640, Math.round(w || 360)));
  state.catalogWidth = clamped;
  document.documentElement.style.setProperty("--catalog-w", clamped + "px");
}

function loadViewPrefs() {
  try {
    const raw = localStorage.getItem(VIEW_PREFS_KEY);
    if (!raw) return;
    const prefs = JSON.parse(raw);
    if (!prefs || typeof prefs !== "object") return;
    if (prefs.edgeToggles && typeof prefs.edgeToggles === "object") {
      Object.keys(state.edgeToggles).forEach(k => {
        if (typeof prefs.edgeToggles[k] === "boolean") {
          state.edgeToggles[k] = prefs.edgeToggles[k];
        }
      });
    }
    if (Array.isArray(prefs.expanded)) state.expanded = new Set(prefs.expanded.map(id => String(id)));
    if (Array.isArray(prefs.collapsed)) state.collapsed = new Set(prefs.collapsed.map(id => String(id)));
    if (typeof prefs.umlAll === "boolean") state.umlAll = prefs.umlAll;
    if (typeof prefs.fullChain === "boolean") state.fullChain = prefs.fullChain;
    if (typeof prefs.snapGrid === "boolean") state.snapGrid = prefs.snapGrid;
    if (typeof prefs.catalogOpen === "boolean") state.catalogOpen = prefs.catalogOpen;
    if (typeof prefs.catalogWidth === "number") applyCatalogWidth(prefs.catalogWidth);
    if (typeof prefs.showPairedCpp === "boolean") state.showPairedCpp = prefs.showPairedCpp;
    if (Array.isArray(prefs.expandedDirs)) {
      state.expandedDirs = new Set(prefs.expandedDirs.map(p => String(p)));
      state.hasSavedTreeState = true;
    }
    if (Array.isArray(prefs.expandedFiles)) {
      state.expandedFiles = new Set(prefs.expandedFiles.map(p => String(p)));
    }
    if (prefs.theme === "dark" || prefs.theme === "light") {
      document.documentElement.setAttribute("data-theme", prefs.theme);
    }
  } catch (e) {}
}

function persistViewPrefs() {
  try {
    const theme = document.documentElement.getAttribute("data-theme") === "dark" ? "dark" : "light";
    localStorage.setItem(VIEW_PREFS_KEY, JSON.stringify({
      edgeToggles: state.edgeToggles,
      expanded: Array.from(state.expanded),
      collapsed: Array.from(state.collapsed),
      umlAll: state.umlAll,
      fullChain: state.fullChain,
      snapGrid: state.snapGrid,
      catalogOpen: state.catalogOpen,
      catalogWidth: state.catalogWidth,
      showPairedCpp: state.showPairedCpp,
      expandedDirs: Array.from(state.expandedDirs),
      expandedFiles: Array.from(state.expandedFiles),
      theme,
    }));
  } catch (e) {}
}

function isCardUmlOpen(nodeId) {
  if (state.umlAll) return !state.collapsed.has(nodeId);
  return state.expanded.has(nodeId);
}

function syncViewPrefsUI() {
  applyCatalogWidth(state.catalogWidth);
  if (els.catalogPanel) els.catalogPanel.classList.toggle("open", state.catalogOpen);
  if (els.btnCatalog) els.btnCatalog.classList.toggle("active", state.catalogOpen);
  if (els.viewport) els.viewport.classList.toggle("with-catalog", state.catalogOpen);
  if (els.hudBottomLeft) els.hudBottomLeft.classList.toggle("with-catalog", state.catalogOpen);
  const btnEmptyOpen = document.getElementById("btnEmptyOpenTree");
  if (btnEmptyOpen) btnEmptyOpen.style.display = state.catalogOpen ? "none" : "inline-flex";
  if (els.btnTogglePairedCpp) els.btnTogglePairedCpp.classList.toggle("active", state.showPairedCpp);
  document.querySelectorAll("[data-edge]").forEach(btn => {
    const k = btn.dataset.edge;
    if (k in state.edgeToggles) btn.classList.toggle("on", Boolean(state.edgeToggles[k]));
  });
  const btnDepth = document.getElementById("btnDepth");
  if (btnDepth) {
    btnDepth.textContent = state.fullChain ? "链路: 全部上下游" : "链路: 仅直接相连";
    btnDepth.classList.toggle("active", state.fullChain);
  }
  const btnUmlAll = document.getElementById("btnUmlAll");
  if (btnUmlAll) {
    btnUmlAll.textContent = state.umlAll ? "画布: UML展开" : "画布: 精简";
    btnUmlAll.classList.toggle("active", state.umlAll);
  }
  const btnSnap = document.getElementById("btnSnap");
  if (btnSnap) btnSnap.classList.toggle("active", state.snapGrid);
  const btnTheme = document.getElementById("btnTheme");
  if (btnTheme) {
    const isDark = document.documentElement.getAttribute("data-theme") === "dark";
    btnTheme.textContent = isDark ? "浅色" : "深色";
  }
}

function restoreVisibilityFromLocalStorage() {
  try {
    const rawVis = localStorage.getItem(VISIBILITY_STORAGE_KEY);
    if (rawVis === null) return false;
    const savedVis = JSON.parse(rawVis || "{}");
    if (!savedVis || typeof savedVis !== "object") return false;
    state.visibility = {};
    Object.keys(savedVis).forEach(k => {
      if (savedVis[k]) state.visibility[k] = true;
    });
    return true;
  } catch (e) {
    return false;
  }
}

function loadLocalOverrides() {
  if (IS_LIVE_SERVER) {
    // 实时服务模式下: 若磁盘已有 prototype_visibility.json 则以磁盘为准; 否则兜底恢复浏览器记忆的勾选并同步到磁盘
    if (state.graph.hasVisibilityFile) {
      try {
        localStorage.setItem(VISIBILITY_STORAGE_KEY, JSON.stringify(cleanVisibilitySnapshot()));
      } catch (e) {}
    } else if (restoreVisibilityFromLocalStorage() && Object.keys(state.visibility).length > 0) {
      persistVisibility(false);
    }
    return;
  }
  try {
    const currentGenAt = String(state.graph.generatedAt || "");
    const cachedGenAt = localStorage.getItem(STORAGE_GEN_KEY) || "";
    if (cachedGenAt && currentGenAt && cachedGenAt !== currentGenAt) {
      // 磁盘已重新生成看板, 清掉旧的权限/布局缓存避免覆盖最新文件, 但保留用户的画布勾选记忆
      localStorage.removeItem(STORAGE_PREFIX + "perms");
      localStorage.removeItem(STORAGE_PREFIX + "notes");
      localStorage.removeItem(LAYOUT_STORAGE_KEY);
      localStorage.setItem(STORAGE_GEN_KEY, currentGenAt);
      if (state.graph.hasVisibilityFile) {
        localStorage.setItem(VISIBILITY_STORAGE_KEY, JSON.stringify(cleanVisibilitySnapshot()));
      } else {
        restoreVisibilityFromLocalStorage();
      }
      return;
    }
    if (currentGenAt) {
      localStorage.setItem(STORAGE_GEN_KEY, currentGenAt);
    }
    const savedPerms = JSON.parse(localStorage.getItem(STORAGE_PREFIX + "perms") || "{}");
    const savedNotes = JSON.parse(localStorage.getItem(STORAGE_PREFIX + "notes") || "{}");
    const savedLayout = JSON.parse(localStorage.getItem(LAYOUT_STORAGE_KEY) || "{}");
    state.graph.nodes.forEach(n => {
      if (savedPerms[n.id]) n.permission = savedPerms[n.id];
      if (savedNotes[n.id] !== undefined) n.note = savedNotes[n.id];
    });
    if (savedLayout && typeof savedLayout === "object") {
      state.graph.savedLayout = Object.assign({}, state.graph.savedLayout || {}, savedLayout);
    }
    restoreVisibilityFromLocalStorage();
  } catch (e) {}
}

function visibleRealNodes() {
  return state.graph.nodes.filter(n => !n.isExternal && Boolean(state.visibility[n.id]));
}

function isNodeOnCanvas(n) {
  return Boolean(n && !n.isExternal && state.visibility[n.id]);
}

function cleanVisibilitySnapshot() {
  const out = {};
  Object.keys(state.visibility).sort().forEach(k => {
    if (state.visibility[k]) out[k] = true;
  });
  return out;
}

function persistVisibility(showFeedback = false) {
  const snap = cleanVisibilitySnapshot();
  try {
    localStorage.setItem(VISIBILITY_STORAGE_KEY, JSON.stringify(snap));
  } catch (e) {}
  if (IS_LIVE_SERVER) {
    fetch("/api/visibility", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(snap),
      keepalive: true,
    }).then(() => {
      if (showFeedback) showToast("勾选配置已保存到 prototype_visibility.json");
    }).catch(() => {});
  } else if (showFeedback) {
    showToast("画布勾选已自动记住, 重新打开会自动恢复画布");
  }
}

async function exportVisibilityJson() {
  const snap = cleanVisibilitySnapshot();
  const payload = JSON.stringify(snap, null, 2) + "\n";
  if (IS_LIVE_SERVER) {
    try {
      const resp = await fetch("/api/visibility", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(snap),
      });
      if (!resp.ok) throw new Error("HTTP " + resp.status);
      showToast("已直接保存到 Docs/Architecture/prototype_visibility.json");
      return;
    } catch (err) {
      showToast("保存勾选失败: 请确认本地服务正在运行");
      return;
    }
  }
  const dirHandle = await ensureDocsDirHandle(false, "readwrite");
  if (dirHandle) {
    try {
      await writeFileInDirectory(dirHandle, "prototype_visibility.json", payload);
      showToast("已直接保存到 " + (dirHandle.name || "Docs/Architecture") + "/prototype_visibility.json");
      return;
    } catch (err) {}
  }
  triggerFileDownload("prototype_visibility.json", payload, "application/json;charset=utf-8");
  showToast("已导出 prototype_visibility.json (双击 OpenArchitectureBoard.bat 可免选路径直写)");
}

function persistPermission(nodeId, perm) {
  if (IS_LIVE_SERVER) {
    const yamlText = synthesizeProtoPermissionsYaml();
    fetch("/api/permission", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ id: nodeId, permission: perm, permissionsYaml: yamlText }),
    }).then(() => {
      setSaveStatus("已保存权限至 prototype_permissions.yaml ✓");
      showToast("已写入 Docs/Architecture/prototype_permissions.yaml: " + perm);
    }).catch(() => showToast("保存失败"));
  } else {
    try {
      const map = JSON.parse(localStorage.getItem(STORAGE_PREFIX + "perms") || "{}");
      map[nodeId] = perm;
      localStorage.setItem(STORAGE_PREFIX + "perms", JSON.stringify(map));
    } catch (e) {}
    setSaveStatus("已改权限 · 按 Ctrl+S 保存至硬盘");
    showToast("权限已切换为 " + perm + " (按 Ctrl+S 同时保存布局与 prototype_permissions.yaml)");
  }
}

function setNodePermission(nodeId, perm) {
  const n = state.nodeMap.get(nodeId);
  if (!n || n.isExternal) return;
  n.permission = perm;
  persistPermission(n.id, perm);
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
  if (state.selectedId === nodeId) renderDrawer(nodeId);
}

function persistNote(nodeId, note) {
  if (IS_LIVE_SERVER) {
    fetch("/api/note", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ id: nodeId, note }),
    });
  } else {
    try {
      const map = JSON.parse(localStorage.getItem(STORAGE_PREFIX + "notes") || "{}");
      map[nodeId] = note;
      localStorage.setItem(STORAGE_PREFIX + "notes", JSON.stringify(map));
    } catch (e) {}
  }
}

function snapVal(v) {
  return state.snapGrid ? Math.round(v / 10) * 10 : Math.round(v);
}

function setSaveStatus(text) {
  if (els.saveStatus) els.saveStatus.textContent = text;
}

function clampCardW(w) {
  return Math.max(CARD_MIN_W, Math.min(CARD_MAX_W, Math.round(w)));
}

function clampCardH(h) {
  return Math.max(CARD_MIN_H, Math.min(CARD_MAX_H, Math.round(h)));
}

function applyCardSizeStyle(card, nodeId) {
  if (!card) return;
  const sz = state.customSizes[nodeId];
  card.style.width = ((sz && typeof sz.w === "number") ? sz.w : CARD_W) + "px";
  if (sz && typeof sz.h === "number") {
    card.style.height = sz.h + "px";
    card.classList.add("custom-h");
  } else {
    card.style.height = "";
    card.classList.remove("custom-h");
  }
}

function pushUndoSnapshot() {
  const posSnap = {};
  const sizeSnap = {};
  Object.keys(state.pos).forEach(k => {
    posSnap[k] = { x: state.pos[k].x, y: state.pos[k].y };
  });
  Object.keys(state.customSizes).forEach(k => {
    const sz = state.customSizes[k];
    if (sz && (typeof sz.w === "number" || typeof sz.h === "number")) {
      sizeSnap[k] = Object.assign({}, sz);
    }
  });
  state.undoStack.push({ pos: posSnap, sizes: sizeSnap });
  if (state.undoStack.length > 40) state.undoStack.shift();
}

function undoLayout() {
  if (!state.undoStack.length) {
    showToast("没有可撤销的排版记录");
    return;
  }
  const prev = state.undoStack.pop();
  const prevPos = prev.pos || prev;
  const prevSizes = prev.sizes || {};
  state.customSizes = {};
  Object.keys(prevSizes).forEach(k => {
    state.customSizes[k] = Object.assign({}, prevSizes[k]);
  });
  Object.keys(prevPos).forEach(k => {
    state.pos[k] = { x: prevPos[k].x, y: prevPos[k].y };
    const card = state.cardEls.get(k);
    if (card) {
      card.style.left = prevPos[k].x + "px";
      card.style.top = prevPos[k].y + "px";
      applyCardSizeStyle(card, k);
    }
  });
  state.cardEls.forEach((card, k) => {
    if (!prevSizes[k]) applyCardSizeStyle(card, k);
  });
  measureCardDims();
  renderEdges();
  applyHighlightState();
  persistLayout(false);
  showToast("已撤销上一步排版");
}

function persistLayout(showFeedback = false) {
  // 同步回内存中的 savedLayout, 防止切换引擎基类/勾选时回弹
  state.graph.savedLayout = Object.assign({}, state.graph.savedLayout || {});
  Object.keys(state.pos).forEach(k => {
    const entry = { x: state.pos[k].x, y: state.pos[k].y };
    const sz = state.customSizes[k];
    if (sz && typeof sz.w === "number") entry.w = sz.w;
    if (sz && typeof sz.h === "number") entry.h = sz.h;
    state.graph.savedLayout[k] = entry;
  });
  try {
    localStorage.setItem(LAYOUT_STORAGE_KEY, JSON.stringify(state.graph.savedLayout));
  } catch (e) {}

  if (IS_LIVE_SERVER) {
    setSaveStatus("正在写入硬盘...");
    fetch("/api/layout", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(state.graph.savedLayout),
      keepalive: true,
    }).then(() => {
      setSaveStatus("已保存至 prototype_layout.json ✓");
      if (showFeedback) showToast("已自动保存到 Docs/Architecture/prototype_layout.json");
    }).catch(() => {
      setSaveStatus("保存失败 (本地服务未响应)");
    });
  } else {
    setSaveStatus("已缓存到浏览器 · Ctrl+S 落盘");
    if (showFeedback) showToast("节点布局已记住 (按 Ctrl+S 同时保存布局与权限 YAML)");
  }
}

function triggerFileDownload(filename, content, mimeType) {
  const blob = new Blob([content], { type: mimeType });
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = filename;
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

const HANDLE_DB_NAME = "cst_arch_board_handles_v1";
const HANDLE_STORE_NAME = "handles";

function openHandleDb() {
  return new Promise((resolve, reject) => {
    if (!window.indexedDB) { reject(new Error("no indexedDB")); return; }
    const req = indexedDB.open(HANDLE_DB_NAME, 1);
    req.onupgradeneeded = () => {
      const db = req.result;
      if (!db.objectStoreNames.contains(HANDLE_STORE_NAME)) db.createObjectStore(HANDLE_STORE_NAME);
    };
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error);
  });
}

async function loadSavedDocsDirHandle() {
  try {
    const db = await openHandleDb();
    return await new Promise(resolve => {
      const tx = db.transaction(HANDLE_STORE_NAME, "readonly");
      const req = tx.objectStore(HANDLE_STORE_NAME).get("docsDir");
      req.onsuccess = () => resolve(req.result || null);
      req.onerror = () => resolve(null);
    });
  } catch (e) {
    return null;
  }
}

async function saveDocsDirHandle(handle) {
  try {
    const db = await openHandleDb();
    await new Promise(resolve => {
      const tx = db.transaction(HANDLE_STORE_NAME, "readwrite");
      tx.objectStore(HANDLE_STORE_NAME).put(handle, "docsDir");
      tx.oncomplete = () => resolve();
      tx.onerror = () => resolve();
    });
  } catch (e) {}
}

async function verifyHandlePermission(handle, mode, interactive) {
  if (!handle) return false;
  try {
    if (typeof handle.queryPermission === "function") {
      const status = await handle.queryPermission({ mode });
      if (status === "granted") return true;
      if (interactive && typeof handle.requestPermission === "function") {
        const asked = await handle.requestPermission({ mode });
        return asked === "granted";
      }
      return false;
    }
    return true;
  } catch (e) {
    return false;
  }
}

async function ensureDocsDirHandle(interactive, mode = "readwrite") {
  if (!window.showDirectoryPicker) return null;
  let handle = state.docsDirHandle;
  if (!handle) {
    handle = await loadSavedDocsDirHandle();
    if (handle) state.docsDirHandle = handle;
  }
  if (handle) {
    const ok = await verifyHandlePermission(handle, mode, interactive);
    if (ok) return handle;
    if (!interactive) return null;
  }
  if (!interactive) return null;
  try {
    const picked = await window.showDirectoryPicker({
      id: "cst-arch-docs",
      mode,
    });
    state.docsDirHandle = picked;
    await saveDocsDirHandle(picked);
    return picked;
  } catch (err) {
    if (err && err.name === "AbortError") throw err;
    state.docsDirHandle = null;
    return null;
  }
}

async function writeFileInDirectory(dirHandle, filename, content) {
  const fileHandle = await dirHandle.getFileHandle(filename, { create: true });
  const writable = await fileHandle.createWritable();
  await writable.write(content);
  await writable.close();
}

async function readJsonInDirectory(dirHandle, filename) {
  const fileHandle = await dirHandle.getFileHandle(filename);
  const file = await fileHandle.getFile();
  const text = await file.text();
  return JSON.parse(text || "{}");
}

async function saveAllToDisk() {
  persistLayout(false);
  const layoutObj = state.graph.savedLayout || state.pos;
  const visObj = cleanVisibilitySnapshot();
  const layoutPayload = JSON.stringify(layoutObj, null, 2) + "\n";
  const visPayload = JSON.stringify(visObj, null, 2) + "\n";
  const permYamlPayload = synthesizeProtoPermissionsYaml();

  if (IS_LIVE_SERVER) {
    setSaveStatus("正在保存布局、勾选与权限...");
    try {
      const resp = await fetch("/api/save_all", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ layout: layoutObj, visibility: visObj, permissionsYaml: permYamlPayload }),
      });
      if (!resp.ok) throw new Error("HTTP " + resp.status);
      setSaveStatus("已保存布局、勾选与权限 ✓");
      showToast("已直接写入 Docs/Architecture/ (布局、勾选与权限)");
    } catch (err) {
      setSaveStatus("保存失败 (本地服务未响应)");
      showToast("保存失败: 请确认 OpenArchitectureBoard.bat 或 --serve 正在运行");
    }
    return;
  }

  // 离线模式下优先复用已记住的 Docs/Architecture 目录句柄 (仅首次选一次目录, 后续免弹窗直写)
  if (window.showDirectoryPicker) {
    try {
      const dirHandle = await ensureDocsDirHandle(true, "readwrite");
      if (dirHandle) {
        await writeFileInDirectory(dirHandle, "prototype_layout.json", layoutPayload);
        await writeFileInDirectory(dirHandle, "prototype_visibility.json", visPayload);
        await writeFileInDirectory(dirHandle, "prototype_permissions.yaml", permYamlPayload);
        setSaveStatus("已保存布局、勾选与权限至磁盘 ✓");
        showToast("已同时写入 " + (dirHandle.name || "Docs/Architecture") + "/ (布局、勾选与权限)");
        return;
      }
    } catch (err) {
      if (err && err.name === "AbortError") return;
      state.docsDirHandle = null;
    }
  }

  // 兜底: 离线 file:// 沙箱禁用目录直写时, 提示改用 OpenArchitectureBoard.bat 启动本地服务
  triggerFileDownload("prototype_layout.json", layoutPayload, "application/json;charset=utf-8");
  setTimeout(() => {
    triggerFileDownload("prototype_permissions.yaml", permYamlPayload, "text/yaml;charset=utf-8");
  }, 150);
  setSaveStatus("已导出布局与权限文件 ✓");
  showToast("离线 file:// 受浏览器沙箱限制已触发下载; 双击 Docs/Architecture/OpenArchitectureBoard.bat 即可免选路径直接读写");
}

async function saveLayoutToDisk() {
  return saveAllToDisk();
}

function applyImportedLayout(obj, opts = {}) {
  if (!obj || typeof obj !== "object") return 0;
  pushUndoSnapshot();
  state.graph.savedLayout = Object.assign({}, state.graph.savedLayout || {});
  let applied = 0;
  Object.keys(obj).forEach(k => {
    const p = obj[k];
    if (p && typeof p.x === "number" && typeof p.y === "number") {
      const entry = { x: Math.round(p.x), y: Math.round(p.y) };
      const sz = {};
      if (typeof p.w === "number") { sz.w = clampCardW(p.w); entry.w = sz.w; }
      if (typeof p.h === "number") { sz.h = clampCardH(p.h); entry.h = sz.h; }
      state.pos[k] = { x: entry.x, y: entry.y };
      state.graph.savedLayout[k] = entry;
      if (typeof sz.w === "number" || typeof sz.h === "number") state.customSizes[k] = sz;
      else delete state.customSizes[k];
      const card = state.cardEls.get(k);
      if (card) {
        card.style.left = state.pos[k].x + "px";
        card.style.top = state.pos[k].y + "px";
        applyCardSizeStyle(card, k);
      }
      applied++;
    }
  });
  measureCardDims();
  renderEdges();
  applyHighlightState();
  if (!opts.skipServerWrite) {
    persistLayout(false);
  } else {
    try {
      localStorage.setItem(LAYOUT_STORAGE_KEY, JSON.stringify(state.graph.savedLayout));
    } catch (e) {}
    setSaveStatus("已读取 prototype_layout.json ✓");
  }
  if (!opts.silent) {
    const srcText = opts.sourceLabel ? ` (${opts.sourceLabel})` : "";
    const emptyHint = visibleNodes().length ? "" : ", 勾选左侧文件后按此位置显示";
    showToast(`已读取 ${applied} 个节点的布局${srcText}${emptyHint}`);
  }
  return applied;
}

async function importLayoutFromDocs(forceFilePicker = false) {
  if (forceFilePicker) {
    els.layoutFileInput.value = "";
    els.layoutFileInput.click();
    return;
  }

  if (IS_LIVE_SERVER) {
    try {
      const resp = await fetch("/api/layout", { cache: "no-store" });
      if (!resp.ok) throw new Error("HTTP " + resp.status);
      const data = await resp.json();
      const layoutObj = data && data.layout && typeof data.layout === "object" ? data.layout : {};
      if (!Object.keys(layoutObj).length) {
        showToast("Docs/Architecture/prototype_layout.json 暂无已保存布局 (按住 Shift 点击可手动选其他文件)");
        return;
      }
      applyImportedLayout(layoutObj, {
        skipServerWrite: true,
        sourceLabel: data.path || "Docs/Architecture/prototype_layout.json",
      });
      return;
    } catch (err) {
      showToast("读取 Docs/Architecture/prototype_layout.json 失败: 请确认本地服务正在运行");
      return;
    }
  }

  // 离线模式 1: 若已记住 Docs/Architecture 目录句柄, 直接无弹窗读取最新文件
  const dirHandle = await ensureDocsDirHandle(false, "read");
  if (dirHandle) {
    try {
      const layoutObj = await readJsonInDirectory(dirHandle, "prototype_layout.json");
      if (layoutObj && Object.keys(layoutObj).length) {
        applyImportedLayout(layoutObj, {
          skipServerWrite: true,
          sourceLabel: (dirHandle.name || "Docs/Architecture") + "/prototype_layout.json",
        });
        return;
      }
    } catch (err) {}
  }

  // 离线模式 2: 若通过静态 HTTP 打开, 尝试同目录 fetch
  try {
    const resp = await fetch("./prototype_layout.json", { cache: "no-store" });
    if (resp.ok) {
      const layoutObj = await resp.json();
      if (layoutObj && Object.keys(layoutObj).length) {
        applyImportedLayout(layoutObj, {
          skipServerWrite: true,
          sourceLabel: "Docs/Architecture/prototype_layout.json",
        });
        return;
      }
    }
  } catch (err) {}

  // 离线模式 3: 直接恢复生成 HTML 时从 Docs/Architecture/prototype_layout.json 内嵌的布局, 无需弹窗选文件
  if (DISK_BAKED_LAYOUT && Object.keys(DISK_BAKED_LAYOUT).length) {
    try { localStorage.removeItem(LAYOUT_STORAGE_KEY); } catch (e) {}
    applyImportedLayout(DISK_BAKED_LAYOUT, {
      skipServerWrite: true,
      sourceLabel: "Docs/Architecture/prototype_layout.json 内嵌快照",
    });
    return;
  }

  // 兜底: 既无服务又无内嵌布局时才手动选择文件
  els.layoutFileInput.value = "";
  els.layoutFileInput.click();
}

async function importVisibilityFromDocs(forceFilePicker = false) {
  if (forceFilePicker) {
    els.visibilityFileInput.value = "";
    els.visibilityFileInput.click();
    return;
  }

  if (IS_LIVE_SERVER) {
    try {
      const resp = await fetch("/api/visibility", { cache: "no-store" });
      if (!resp.ok) throw new Error("HTTP " + resp.status);
      const data = await resp.json();
      const visObj = data && data.visibility && typeof data.visibility === "object" ? data.visibility : {};
      if (!Object.keys(visObj).length) {
        showToast("Docs/Architecture/prototype_visibility.json 暂无勾选配置 (按住 Shift 点击可手动选文件)");
        return;
      }
      applyImportedVisibility(visObj, {
        skipServerWrite: true,
        sourceLabel: data.path || "Docs/Architecture/prototype_visibility.json",
      });
      return;
    } catch (err) {
      showToast("读取 Docs/Architecture/prototype_visibility.json 失败");
      return;
    }
  }

  const dirHandle = await ensureDocsDirHandle(false, "read");
  if (dirHandle) {
    try {
      const visObj = await readJsonInDirectory(dirHandle, "prototype_visibility.json");
      if (visObj && Object.keys(visObj).length) {
        applyImportedVisibility(visObj, {
          skipServerWrite: true,
          sourceLabel: (dirHandle.name || "Docs/Architecture") + "/prototype_visibility.json",
        });
        return;
      }
    } catch (err) {}
  }

  try {
    const resp = await fetch("./prototype_visibility.json", { cache: "no-store" });
    if (resp.ok) {
      const visObj = await resp.json();
      if (visObj && Object.keys(visObj).length) {
        applyImportedVisibility(visObj, {
          skipServerWrite: true,
          sourceLabel: "Docs/Architecture/prototype_visibility.json",
        });
        return;
      }
    }
  } catch (err) {}

  if (DISK_BAKED_VISIBILITY && Object.keys(DISK_BAKED_VISIBILITY).length) {
    applyImportedVisibility(DISK_BAKED_VISIBILITY, {
      skipServerWrite: true,
      sourceLabel: "Docs/Architecture/prototype_visibility.json 内嵌快照",
    });
    return;
  }

  els.visibilityFileInput.value = "";
  els.visibilityFileInput.click();
}

function visibleNodes() {
  return visibleRealNodes();
}

function updateCatalogCount() {
  const realNodes = state.graph.nodes.filter(n => !n.isExternal);
  const shown = realNodes.filter(n => Boolean(state.visibility[n.id])).length;
  if (els.catalogCount) els.catalogCount.textContent = `${shown}/${realNodes.length}`;
}

function toggleCatalog(open) {
  state.catalogOpen = typeof open === "boolean" ? open : !state.catalogOpen;
  if (els.catalogPanel) els.catalogPanel.classList.toggle("open", state.catalogOpen);
  if (els.btnCatalog) els.btnCatalog.classList.toggle("active", state.catalogOpen);
  if (els.viewport) els.viewport.classList.toggle("with-catalog", state.catalogOpen);
  if (els.hudBottomLeft) els.hudBottomLeft.classList.toggle("with-catalog", state.catalogOpen);
  const btnEmptyOpen = document.getElementById("btnEmptyOpenTree");
  if (btnEmptyOpen) btnEmptyOpen.style.display = state.catalogOpen ? "none" : "inline-flex";
  persistViewPrefs();
  if (state.catalogOpen) renderCatalog();
}

const TREE_ICON_CHEVRON = `<svg viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"><path d="M5.5 3.5L10.5 8L5.5 12.5"/></svg>`;
const TREE_ICON_DIR_CLOSED = `<svg viewBox="0 0 16 16" width="16" height="16" fill="currentColor"><path d="M1.5 3A1.5 1.5 0 0 1 3 1.5h3.17a1.5 1.5 0 0 1 1.06.44l.83.83c.14.14.33.23.53.23H13A1.5 1.5 0 0 1 14.5 4.5v8A1.5 1.5 0 0 1 13 14H3a1.5 1.5 0 0 1-1.5-1.5V3z"/></svg>`;
const TREE_ICON_DIR_OPEN = `<svg viewBox="0 0 16 16" width="16" height="16" fill="currentColor"><path d="M1.5 3A1.5 1.5 0 0 1 3 1.5h3.17a1.5 1.5 0 0 1 1.06.44l.83.83c.14.14.33.23.53.23H13A1.5 1.5 0 0 1 14.5 4.5v1H3.2a1.5 1.5 0 0 0-1.45 1.11L1.5 7.5V3zm1.7 3.5h11.3l-1.15 6.27A1.5 1.5 0 0 1 11.88 14H2.74a1.25 1.25 0 0 1-1.22-1.53l1.15-5A1.25 1.25 0 0 1 3.2 6.5z"/></svg>`;
const TREE_ICON_FILE = `<svg viewBox="0 0 16 16" width="15" height="15" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M3.5 1.8h6l3 3v9.4a.8.8 0 0 1-.8.8H3.5a.8.8 0 0 1-.8-.8V2.6a.8.8 0 0 1 .8-.8z"/><path d="M9.5 1.8v3h3"/></svg>`;

function updateCatalogBreadcrumb(relPath, extraSymbol = "") {
  if (!els.catalogBreadcrumb) return;
  const clean = String(relPath || "").trim();
  if (!clean) {
    const sel = state.selectedId ? state.nodeMap.get(state.selectedId) : null;
    if (sel && sel.primaryFile) {
      updateCatalogBreadcrumb(sel.primaryFile, sel.title);
      return;
    }
    els.catalogBreadcrumb.innerHTML = `<span>路径:</span><span class="bc-seg last">Source/CleanSoftTissue</span>`;
    els.catalogBreadcrumb.title = "Source/CleanSoftTissue";
    return;
  }
  const parts = clean.split("/").filter(Boolean);
  if (extraSymbol) parts.push(extraSymbol);
  const segsHtml = parts.map((seg, i) => {
    const isLast = i === parts.length - 1;
    return `<span class="bc-seg${isLast ? " last" : ""}">${escapeHtml(seg)}</span>`;
  }).join(`<span class="bc-sep">/</span>`);
  els.catalogBreadcrumb.innerHTML = segsHtml;
  els.catalogBreadcrumb.title = parts.join("/");
}

function fileIconClass(name) {
  const lower = String(name || "").toLowerCase();
  if (lower.endsWith(".h")) return "file-h";
  if (lower.endsWith(".lua")) return "file-lua";
  if (lower.endsWith(".cs")) return "file-cs";
  return "file-cpp";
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

function jumpToFileInTree(relPath) {
  if (!relPath) return;
  if (!state.catalogOpen) toggleCatalog(true);
  expandAncestorsOfPath(relPath);
  state.expandedFiles.add(relPath);
  state.hasSavedTreeState = true;
  persistViewPrefs();
  renderCatalog();
  const row = els.catalogList.querySelector(`[data-tree-file="${CSS.escape(relPath)}"]`);
  if (row) {
    updateCatalogBreadcrumb(relPath);
    row.scrollIntoView({ behavior: "smooth", block: "center" });
    row.classList.remove("tree-flash");
    void row.offsetWidth;
    row.classList.add("tree-flash");
  }
}

function nodeMatchesCatalogQuery(n, q) {
  if (!q) return true;
  if (n.title.toLowerCase().includes(q)) return true;
  if ((n.role || "").toLowerCase().includes(q)) return true;
  if ((n.primaryFile || "").toLowerCase().includes(q)) return true;
  if ((n.kind || "").toLowerCase().includes(q)) return true;
  if ((n.vars || []).some(v => v.name.toLowerCase().includes(q))) return true;
  if ((n.funcs || []).some(f => f.name.toLowerCase().includes(q))) return true;
  return false;
}

function renderCatalog() {
  updateCatalogCount();
  if (!els.catalogList) return;
  const prevScroll = els.catalogList.scrollTop;
  const q = state.catalogQuery.trim().toLowerCase();
  const tree = state.graph.fileTree || [];
  const kindLabel = k => ({ class: "class", struct: "struct", enum: "enum", lua: "lua", namespace: "ns", file: "file" }[k] || k);

  const dirNodeIdsMap = new Map();  // dirPath -> [nodeIds]
  const fileNodeIdsMap = new Map(); // filePath -> [nodeIds]

  // 先递归评估每棵子树的匹配结果与选中统计
  function evaluateNode(item) {
    if (item.kind === "file") {
      if (item.isPairedCpp) {
        if (!state.showPairedCpp) return null;
        const match = !q || item.path.toLowerCase().includes(q) || (item.pairedHeader || "").toLowerCase().includes(q);
        if (!match) return null;
        return {
          kind: "paired",
          item,
          nodeIds: [],
          selected: 0,
          total: 0,
          matchedNodeIds: [],
        };
      }
      const allIds = (item.nodeIds || []).filter(id => state.nodeMap.has(id));
      const fileMatch = !q || item.path.toLowerCase().includes(q) || (item.pairedFile || "").toLowerCase().includes(q);
      const matchedIds = fileMatch
        ? allIds
        : allIds.filter(id => nodeMatchesCatalogQuery(state.nodeMap.get(id), q));
      if (q && !fileMatch && !matchedIds.length) return null;
      const visibleIds = q ? matchedIds : allIds;
      const selected = visibleIds.filter(id => Boolean(state.visibility[id])).length;
      fileNodeIdsMap.set(item.path, visibleIds);
      return {
        kind: "file",
        item,
        nodeIds: visibleIds,
        selected,
        total: visibleIds.length,
        allTotal: allIds.length,
      };
    }

    const childrenEval = [];
    const subNodeIds = [];
    let selected = 0;
    let total = 0;
    (item.children || []).forEach(child => {
      const ev = evaluateNode(child);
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
    return {
      kind: "dir",
      item,
      children: childrenEval,
      nodeIds: subNodeIds,
      selected,
      total,
    };
  }

  const evaluatedRoot = tree.map(evaluateNode).filter(Boolean);

  function renderTreeNodes(list, depth) {
    let html = "";
    list.forEach(ev => {
      if (ev.kind === "dir") {
        const isOpen = Boolean(q) || state.expandedDirs.has(ev.item.path);
        const hasSelectable = ev.total > 0;
        const hasSelected = ev.selected > 0;
        const isChecked = hasSelectable && ev.selected === ev.total;
        const isIndet = hasSelectable && ev.selected > 0 && ev.selected < ev.total;
        const cbHtml = hasSelectable
          ? `<input type="checkbox" class="tree-cb" data-dir-cb="${escapeHtml(ev.item.path)}" ${isChecked ? "checked" : ""} data-indet="${isIndet ? "1" : "0"}" title="勾选/取消该目录下全部文件类型" />`
          : `<span class="tree-cb-spacer"></span>`;
        const countHtml = hasSelectable
          ? `<span class="tree-count${hasSelected ? " has-on" : ""}">${ev.selected}/${ev.total}</span>`
          : `<span class="tree-count" title="此目录下仅含与头文件配对的 .cpp 实现文件">.cpp</span>`;

        html += `<div class="tree-dir-row${depth === 0 ? " depth-0" : ""}${hasSelectable ? "" : " muted"}${hasSelected ? " has-selected" : ""}" data-dir-toggle="${escapeHtml(ev.item.path)}" data-bc-path="${escapeHtml(ev.item.path)}" title="${escapeHtml(ev.item.path)}">
          <span class="tree-caret${isOpen ? " is-open" : ""}">${TREE_ICON_CHEVRON}</span>
          ${cbHtml}
          <span class="tree-icon dir">${isOpen ? TREE_ICON_DIR_OPEN : TREE_ICON_DIR_CLOSED}</span>
          <span class="tree-label">${escapeHtml(ev.item.name)}</span>
          ${countHtml}
        </div>`;
        if (isOpen) {
          html += `<div class="tree-branch${hasSelected ? " is-active" : ""}">${renderTreeNodes(ev.children, depth + 1)}</div>`;
        }
        return;
      }

      if (ev.kind === "paired") {
        html += `<div class="tree-paired-row" data-jump-header="${escapeHtml(ev.item.pairedHeader)}" data-bc-path="${escapeHtml(ev.item.path)}" title="配对头文件: ${escapeHtml(ev.item.pairedHeader)} (点击跳转到头文件勾选类/结构体)">
          <span class="tree-caret empty">${TREE_ICON_CHEVRON}</span>
          <span class="tree-cb-spacer"></span>
          <span class="tree-icon file-cpp">${TREE_ICON_FILE}</span>
          <span class="tree-label">${escapeHtml(ev.item.name)}</span>
          <span class="tree-paired-pill">→ .h</span>
        </div>`;
        return;
      }

      // 末级文件节点 (对应磁盘上的具体源码文件, 可展开勾选其内部的类/结构体/枚举)
      const isFileOpen = Boolean(q) || state.expandedFiles.has(ev.item.path);
      const hasSelected = ev.selected > 0;
      const isChecked = ev.total > 0 && ev.selected === ev.total;
      const isIndet = ev.selected > 0 && ev.selected < ev.total;
      const singleNode = ev.nodeIds.length === 1 ? state.nodeMap.get(ev.nodeIds[0]) : null;
      const mateTip = ev.item.pairedFile ? ` (配对实现: ${ev.item.pairedFile})` : "";
      const rightBadge = ev.nodeIds.length > 1
        ? `<span class="tree-count${hasSelected ? " has-on" : ""}" title="文件内含 ${ev.nodeIds.length} 个类/结构体/枚举, 点击文件展开单独勾选">${ev.selected}/${ev.nodeIds.length}</span>`
        : (singleNode
          ? `<span class="cat-perm-dot p-${escapeHtml(singleNode.permission)}" title="权限: ${escapeHtml(singleNode.permission)}"></span><span class="cat-item-kind k-${escapeHtml(singleNode.kind)}">${escapeHtml(kindLabel(singleNode.kind))}</span>`
          : "");

      html += `<div class="tree-file-row${hasSelected ? " has-selected" : ""}" data-tree-file="${escapeHtml(ev.item.path)}" data-file-toggle="${escapeHtml(ev.item.path)}" data-bc-path="${escapeHtml(ev.item.path)}" title="${escapeHtml(ev.item.path + mateTip)}${singleNode ? " · " + singleNode.title : " · 点击展开勾选类/结构体"}">
        <span class="tree-caret${isFileOpen ? " is-open" : ""}">${TREE_ICON_CHEVRON}</span>
        <input type="checkbox" class="tree-cb" data-file-cb="${escapeHtml(ev.item.path)}" ${isChecked ? "checked" : ""} data-indet="${isIndet ? "1" : "0"}" title="勾选/取消该文件内全部类与结构体" />
        <span class="tree-icon ${fileIconClass(ev.item.name)}">${TREE_ICON_FILE}</span>
        <span class="tree-label">${escapeHtml(ev.item.name)}</span>
        ${rightBadge}
      </div>`;

      if (isFileOpen && ev.nodeIds.length) {
        html += `<div class="tree-file-symbols${hasSelected ? " has-selected" : ""}">`;
        ev.nodeIds.forEach(nid => {
          const n = state.nodeMap.get(nid);
          if (!n) return;
          const symChecked = Boolean(state.visibility[n.id]);
          const isSel = state.selectedId === n.id;
          html += `<label class="tree-sym-row${symChecked ? " is-checked" : ""}${isSel ? " is-selected" : ""}" data-bc-path="${escapeHtml(ev.item.path)}" data-bc-sym="${escapeHtml(n.title)}" title="${escapeHtml(n.role || n.title)}">
            <input type="checkbox" class="tree-cb" data-sym-id="${escapeHtml(n.id)}" ${symChecked ? "checked" : ""} />
            <span class="cat-perm-dot p-${escapeHtml(n.permission)}" title="权限: ${escapeHtml(n.permission)}"></span>
            <span class="tree-sym-name">${escapeHtml(n.title)}</span>
            ${symChecked ? `<button type="button" class="tree-sym-locate" data-sym-locate="${escapeHtml(n.id)}" title="在画布上定位并查看详情">◎</button>` : ""}
            <span class="cat-item-kind k-${escapeHtml(n.kind)}">${escapeHtml(kindLabel(n.kind))}</span>
          </label>`;
        });
        html += `</div>`;
      }
    });
    return html;
  }

  let html = renderTreeNodes(evaluatedRoot, 0);
  if (!html) {
    html = `<div style="font-size:12px;color:var(--text-muted);padding:14px 8px;">没有匹配的目录、文件或类/结构体</div>`;
  }
  els.catalogList.innerHTML = html;

  // 应用三态半选视觉状态
  els.catalogList.querySelectorAll('input[data-indet="1"]').forEach(cb => {
    cb.indeterminate = true;
  });

  // 折叠/展开目录
  els.catalogList.querySelectorAll("[data-dir-toggle]").forEach(row => {
    row.addEventListener("click", e => {
      if (e.target.closest("input")) return;
      const p = row.dataset.dirToggle;
      if (state.expandedDirs.has(p)) state.expandedDirs.delete(p);
      else state.expandedDirs.add(p);
      state.hasSavedTreeState = true;
      persistViewPrefs();
      renderCatalog();
    });
  });

  // 折叠/展开文件内类与结构体清单
  els.catalogList.querySelectorAll("[data-file-toggle]").forEach(row => {
    row.addEventListener("click", e => {
      if (e.target.closest("input")) return;
      const p = row.dataset.fileToggle;
      if (state.expandedFiles.has(p)) state.expandedFiles.delete(p);
      else state.expandedFiles.add(p);
      persistViewPrefs();
      renderCatalog();
    });
  });

  // 目录三态勾选: 整批加入或移出画布
  els.catalogList.querySelectorAll("[data-dir-cb]").forEach(cb => {
    cb.addEventListener("click", e => e.stopPropagation());
    cb.addEventListener("change", () => {
      const ids = dirNodeIdsMap.get(cb.dataset.dirCb) || [];
      setBatchVisibility(ids, cb.checked);
    });
  });

  // 文件三态勾选: 整文件全部类/结构体加入或移出画布
  els.catalogList.querySelectorAll("[data-file-cb]").forEach(cb => {
    cb.addEventListener("click", e => e.stopPropagation());
    cb.addEventListener("change", () => {
      const fpath = cb.dataset.fileCb;
      const ids = fileNodeIdsMap.get(fpath) || [];
      if (ids.length === 1) {
        setNodeVisibility(ids[0], cb.checked, { focus: cb.checked, toast: false });
      } else {
        if (cb.checked) state.expandedFiles.add(fpath);
        setBatchVisibility(ids, cb.checked);
      }
    });
  });

  // 单个类/结构体/枚举勾选
  els.catalogList.querySelectorAll("[data-sym-id]").forEach(cb => {
    cb.addEventListener("change", () => {
      setNodeVisibility(cb.dataset.symId, cb.checked, { focus: cb.checked, toast: false });
    });
  });

  // 已在画布上的类型定位按钮
  els.catalogList.querySelectorAll("[data-sym-locate]").forEach(btn => {
    btn.addEventListener("click", e => {
      e.preventDefault();
      e.stopPropagation();
      selectNode(btn.dataset.symLocate, true);
    });
  });

  // 配对 .cpp 点击跳转至其头文件
  els.catalogList.querySelectorAll("[data-jump-header]").forEach(row => {
    row.addEventListener("click", () => {
      jumpToFileInTree(row.dataset.jumpHeader);
    });
  });

  els.catalogList.scrollTop = prevScroll;
  updateCatalogBreadcrumb("");
}

function setNodeVisibility(nodeId, visible, options = {}) {
  const n = state.nodeMap.get(nodeId);
  if (!n || n.isExternal) return;
  const wasEmpty = visibleRealNodes().length === 0;
  if (visible) state.visibility[nodeId] = true;
  else delete state.visibility[nodeId];
  if (!visible && state.selectedId === nodeId) {
    clearSelection();
  }
  persistVisibility(Boolean(options.toast));
  layoutAndRender(false);
  renderCatalog();
  if (visible && (options.focus || wasEmpty)) {
    if (visibleNodes().length <= 3) fitToScreen();
    else focusCameraOn(nodeId);
  }
}

function setBatchVisibility(nodeIds, visible) {
  const wasEmpty = visibleRealNodes().length === 0;
  let changed = 0;
  nodeIds.forEach(id => {
    const n = state.nodeMap.get(id);
    if (!n || n.isExternal) return;
    const prev = Boolean(state.visibility[id]);
    if (prev !== Boolean(visible)) changed++;
    if (visible) state.visibility[id] = true;
    else delete state.visibility[id];
    if (!visible && state.selectedId === id) clearSelection();
  });
  if (!changed) return;
  persistVisibility(true);
  layoutAndRender(false);
  renderCatalog();
  if (visible && wasEmpty && visibleNodes().length) {
    fitToScreen();
  }
}

function applyImportedVisibility(obj, opts = {}) {
  if (!obj || typeof obj !== "object") return;
  state.visibility = {};
  Object.keys(obj).forEach(k => {
    if (obj[k]) state.visibility[k] = true;
  });
  if (state.selectedId && !isNodeOnCanvas(state.nodeMap.get(state.selectedId))) {
    clearSelection();
  }
  if (!opts.skipServerWrite) {
    persistVisibility(false);
  } else {
    try {
      localStorage.setItem(VISIBILITY_STORAGE_KEY, JSON.stringify(cleanVisibilitySnapshot()));
    } catch (e) {}
  }
  layoutAndRender(false);
  renderCatalog();
  if (visibleNodes().length) fitToScreen();
  const srcText = opts.sourceLabel ? ` (${opts.sourceLabel})` : "";
  showToast(`已读取画布勾选配置${srcText}`);
}

function activeEdges() {
  const visIds = new Set(visibleNodes().map(n => n.id));
  return state.graph.edges.filter(e => {
    if (!visIds.has(e.source) || !visIds.has(e.target)) return false;
    return isEdgeKindEnabled(e);
  });
}

/* 自由画布智能排序: 继承父子相邻 + 物理路径顺序 */
function sortCanvasNodes(list) {
  const idSet = new Set(list.map(n => n.id));
  const parentOf = new Map();
  const childrenOf = new Map();

  (state.graph.edges || []).forEach(e => {
    if ((e.kind === "inherits" || e.kind === "implements") && idSet.has(e.source) && idSet.has(e.target)) {
      if (!parentOf.has(e.source)) {
        parentOf.set(e.source, e.target);
        if (!childrenOf.has(e.target)) childrenOf.set(e.target, []);
        childrenOf.get(e.target).push(e.source);
      }
    }
  });

  const baseCmp = (a, b) => {
    const pa = a.primaryFile || "";
    const pb = b.primaryFile || "";
    if (pa !== pb) return pa.localeCompare(pb);
    return a.title.localeCompare(b.title);
  };

  const roots = list.filter(n => !parentOf.has(n.id)).sort(baseCmp);
  const byId = new Map(list.map(n => [n.id, n]));
  const ordered = [];
  const visited = new Set();

  const visit = node => {
    if (!node || visited.has(node.id)) return;
    visited.add(node.id);
    ordered.push(node);
    const kids = (childrenOf.get(node.id) || []).map(id => byId.get(id)).filter(Boolean).sort(baseCmp);
    kids.forEach(visit);
  };
  roots.forEach(visit);
  list.forEach(n => { if (!visited.has(n.id)) visit(n); });
  return ordered;
}

function balancedRowCols(count, maxPerRow = 5) {
  if (count <= maxPerRow) return Math.max(1, count);
  const rows = Math.ceil(count / maxPerRow);
  return Math.ceil(count / rows);
}

/* Pass 1: 恢复已保存或当前会话位置, 标记新勾选节点供 Pass 2 无重叠排布 */
function computeLayout(ignoreSaved = false) {
  if (ignoreSaved) state.customSizes = {};
  const nodes = visibleNodes();
  const unsavedIds = new Set();

  nodes.forEach((n, idx) => {
    const saved = !ignoreSaved && state.graph.savedLayout ? state.graph.savedLayout[n.id] : null;
    if (saved && typeof saved.x === "number" && typeof saved.y === "number") {
      state.pos[n.id] = { x: saved.x, y: saved.y };
      const sz = {};
      if (typeof saved.w === "number") sz.w = clampCardW(saved.w);
      if (typeof saved.h === "number") sz.h = clampCardH(saved.h);
      if (typeof sz.w === "number" || typeof sz.h === "number") state.customSizes[n.id] = sz;
      else delete state.customSizes[n.id];
    } else if (!ignoreSaved && state.pos[n.id] && typeof state.pos[n.id].x === "number") {
      // 保留当前会话中已有卡片位置, 避免勾选新节点时已有卡片跳动
    } else {
      state.pos[n.id] = { x: 60 + (idx % 5) * (CARD_W + CARD_GAP_X), y: 60 + Math.floor(idx / 5) * 260 };
      unsavedIds.add(n.id);
    }
  });

  state.lastUnsavedIds = unsavedIds;
}

/* Pass 2: 按真实渲染高度无重叠排布 (全量整理或增量放置新勾选卡片) */
function reflowLayout(ignoreSaved = false) {
  const nodes = visibleNodes();
  if (!nodes.length) {
    state.lastUnsavedIds = new Set();
    renderEdges();
    applyHighlightState();
    return;
  }

  const realList = sortCanvasNodes(nodes.filter(n => !n.isExternal));
  const extList = nodes.filter(n => n.isExternal).sort((a, b) => a.title.localeCompare(b.title));
  const unsaved = state.lastUnsavedIds || new Set();

  function placeRows(list, startX, startY, maxPerRow) {
    if (!list.length) return startY;
    const cols = balancedRowCols(list.length, maxPerRow);
    let rowY = startY;
    for (let i = 0; i < list.length; i += cols) {
      const rowNodes = list.slice(i, i + cols);
      let curX = startX;
      let rowMaxH = 120;
      rowNodes.forEach(n => {
        const d = state.dims[n.id] || { w: CARD_W, h: 160 };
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
    return rowY;
  }

  const existing = nodes.filter(n => !unsaved.has(n.id));
  if (ignoreSaved || !existing.length) {
    let nextY = placeRows(realList, 60, 60, 5);
    if (extList.length) {
      placeRows(extList, 60, nextY + 24, 5);
    }
  } else if (unsaved.size > 0) {
    // 增量放置: 保持已有卡片纹丝不动, 仅将新勾选卡片安全放到右侧或下方空白处
    let minX = Infinity, minY = Infinity, maxRight = -Infinity, maxBottom = -Infinity;
    existing.forEach(n => {
      const p = state.pos[n.id];
      const d = state.dims[n.id] || { w: CARD_W, h: 160 };
      if (!p) return;
      minX = Math.min(minX, p.x);
      minY = Math.min(minY, p.y);
      maxRight = Math.max(maxRight, p.x + d.w);
      maxBottom = Math.max(maxBottom, p.y + d.h);
    });
    const freshReal = realList.filter(n => unsaved.has(n.id));
    const freshExt = extList.filter(n => unsaved.has(n.id));
    const freshAll = freshReal.concat(freshExt);
    const placeRight = Number.isFinite(maxRight) && (maxRight - minX) < 1700 && freshAll.length <= 3;
    const anchorX = placeRight ? maxRight + CARD_GAP_X : (Number.isFinite(minX) ? minX : 60);
    const anchorY = placeRight ? minY : (Number.isFinite(maxBottom) ? maxBottom + CARD_GAP_Y : 60);
    placeRows(freshAll, anchorX, anchorY, 4);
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

function buildNodeUmlHtml(n) {
  let html = "";
  if (n.structs && n.structs.length) {
    html += `<div class="uml-sec-title">Structs / Enums / Delegates (${n.structs.length})</div>`;
    n.structs.forEach(s => {
      const descHtml = s.desc ? ` <span class="uml-code-desc">// ${escapeHtml(s.desc)}</span>` : "";
      html += `<div class="uml-line" title="${escapeHtml(s.desc || s.name)}"><span class="uml-type">${escapeHtml(s.kind)}</span> ${escapeHtml(s.name)}${descHtml}</div>`;
    });
  }
  if (n.vars && n.vars.length) {
    const secTitle = n.kind === "enum" ? `Enum Values (${n.vars.length})` : `Vars (${n.vars.length})`;
    html += `<div class="uml-sec-title">${secTitle}</div>`;
    n.vars.forEach(v => {
      const vc = v.vis === "+" ? "pub" : v.vis === "#" ? "pro" : "pri";
      const codeDesc = v.desc || "";
      const noteHtml = codeDesc ? ` <span class="uml-code-desc">// ${escapeHtml(codeDesc)}</span>` : "";
      const typeHtml = n.kind === "enum" ? "" : ` : <span class="uml-type">${escapeHtml(v.type)}</span>`;
      html += `<div class="uml-line" title="${escapeHtml(codeDesc)}"><span class="uml-vis ${vc}">${v.vis}</span>${escapeHtml(v.name)}${typeHtml}${noteHtml}</div>`;
    });
  }
  if (n.funcs && n.funcs.length) {
    html += `<div class="uml-sec-title">Funcs (${n.funcs.length})</div>`;
    n.funcs.forEach(f => {
      const vc = f.vis === "+" ? "pub" : f.vis === "#" ? "pro" : "pri";
      const ret = f.ret ? " : " + f.ret : "";
      const codeDesc = f.desc || "";
      const noteHtml = codeDesc ? ` <span class="uml-code-desc">// ${escapeHtml(codeDesc)}</span>` : "";
      html += `<div class="uml-line" title="${escapeHtml(codeDesc)}"><span class="uml-vis ${vc}">${f.vis}</span>${escapeHtml(f.name)}(${escapeHtml((f.params || []).join(", "))})<span class="uml-type">${escapeHtml(ret)}</span>${noteHtml}</div>`;
    });
  }
  if (!html) html = `<div class="uml-line" style="color:var(--text-muted)">(无抽取到的成员)</div>`;
  return html;
}

function renderNodes() {
  els.nodesLayer.innerHTML = "";
  state.cardEls.clear();
  const nodes = visibleNodes();
  if (els.emptyCanvasHint) {
    els.emptyCanvasHint.classList.toggle("open", nodes.length === 0);
  }
  const kindLabel = k => ({ class: "class", struct: "struct", enum: "enum", lua: "lua", namespace: "ns", file: "file", external: "UE" }[k] || k);

  nodes.forEach(n => {
    const p = state.pos[n.id] || { x: 60, y: 60 };
    const card = document.createElement("div");
    const isUmlOpen = !n.isExternal && isCardUmlOpen(n.id);
    card.className = `node-card perm-${n.permission} kind-${n.kind}${isUmlOpen ? " uml-open" : ""}${state.multiSelected.has(n.id) ? " multi-sel" : ""}`;
    card.dataset.id = n.id;
    card.style.left = p.x + "px";
    card.style.top = p.y + "px";
    applyCardSizeStyle(card, n.id);

    const statParts = [];
    if (n.structs.length) statParts.push(`${n.structs.length} type`);
    if (n.vars.length) statParts.push(`${n.vars.length} ${n.kind === "enum" ? "val" : "var"}`);
    if (n.funcs.length) statParts.push(`${n.funcs.length} fn`);
    const statText = statParts.length ? statParts.join(" · ") : (n.isExternal ? "external" : n.kind);
    const subPath = n.primaryFile || n.fileDir || "Unreal Engine";

    card.innerHTML = `
      <span class="chain-tag cur">★ 当前选中</span>
      <span class="chain-tag up">↑ 上游</span>
      <span class="chain-tag down">↓ 下游</span>
      <span class="chain-tag both">⇄ 双向</span>
      <div class="node-head" title="按住拖动位置 · 点击高亮关系链 · Shift+点击多选">
        <span class="drag-grip">⋮⋮</span>
        <div class="node-title-wrap">
          <div class="node-title">${escapeHtml(n.title)}</div>
          <div class="node-kind" title="${escapeHtml(subPath)}">
            <span class="cat-item-kind k-${escapeHtml(n.kind)}">${escapeHtml(kindLabel(n.kind))}</span>
            <span class="node-file-path">${escapeHtml(subPath)}</span>
          </div>
        </div>
        <span class="perm-badge" title="${n.isExternal ? "引擎外部类" : "点击快速切换权限 (NO → ASK → YES, 仅写入 prototype_permissions.yaml)"}">${escapeHtml(n.permission)}</span>
      </div>
      <div class="node-body">
        <div class="node-role">${escapeHtml(n.role)}</div>
        <div class="node-meta-bar">
          <span>${escapeHtml(statText)}</span>
          ${!n.isExternal ? `<button class="node-expand-btn" data-expand="${n.id}">${isUmlOpen ? "收起成员" : "展开成员"}</button>` : ""}
        </div>
      </div>
      <div class="node-uml">${buildNodeUmlHtml(n)}</div>
      <div class="resize-handle n" data-dir="n" title="拖拽调整高度 · 双击恢复默认大小"></div>
      <div class="resize-handle s" data-dir="s" title="拖拽调整高度 · 双击恢复默认大小"></div>
      <div class="resize-handle e" data-dir="e" title="拖拽调整宽度 · 双击恢复默认大小"></div>
      <div class="resize-handle w" data-dir="w" title="拖拽调整宽度 · 双击恢复默认大小"></div>
      <div class="resize-handle nw" data-dir="nw" title="拖拽调整大小 · 双击恢复默认大小"></div>
      <div class="resize-handle ne" data-dir="ne" title="拖拽调整大小 · 双击恢复默认大小"></div>
      <div class="resize-handle sw" data-dir="sw" title="拖拽调整大小 · 双击恢复默认大小"></div>
      <div class="resize-handle se" data-dir="se" title="拖拽调整大小 · 双击恢复默认大小"></div>
    `;

    attachCardEvents(card, n);
    state.cardEls.set(n.id, card);
    els.nodesLayer.appendChild(card);
  });

  measureCardDims();
  renderEdges();
  applyHighlightState();
  updateCounters();
  updateCatalogCount();
}

function measureCardDims() {
  state.dims = {};
  els.nodesLayer.querySelectorAll(".node-card").forEach(el => {
    state.dims[el.dataset.id] = { w: el.offsetWidth, h: el.offsetHeight };
  });
}

function attachCardEvents(card, node) {
  card.addEventListener("mousedown", e => {
    if (e.target.closest(".node-expand-btn") || e.target.closest(".resize-handle") || e.target.closest(".perm-badge")) return;
    if (e.button !== 0) return;
    e.stopPropagation();

    // 若当前卡片属于多选集合, 则一起拖动多选集合内全部节点
    const dragIds = state.multiSelected.has(node.id)
      ? Array.from(state.multiSelected)
      : [node.id];
    const movedSet = new Set(dragIds);
    const origins = {};
    dragIds.forEach(id => {
      if (state.pos[id]) origins[id] = { x: state.pos[id].x, y: state.pos[id].y };
    });

    const startMx = e.clientX;
    const startMy = e.clientY;
    const isShiftClick = e.shiftKey;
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
        if (el) {
          el.style.left = nx + "px";
          el.style.top = ny + "px";
        }
      });
      updateConnectedEdges(movedSet);
    };

    const onUp = () => {
      window.removeEventListener("mousemove", onMove);
      window.removeEventListener("mouseup", onUp);
      if (moved) {
        dragIds.forEach(id => state.cardEls.get(id)?.classList.remove("is-dragging"));
        persistLayout(true);
      } else if (isShiftClick) {
        if (state.multiSelected.has(node.id)) state.multiSelected.delete(node.id);
        else state.multiSelected.add(node.id);
        card.classList.toggle("multi-sel", state.multiSelected.has(node.id));
        if (state.multiSelected.size) showToast(`已多选 ${state.multiSelected.size} 个节点, 拖任意一个即可批量移动`);
      } else {
        state.multiSelected.clear();
        state.cardEls.forEach(el => el.classList.remove("multi-sel"));
        selectNode(node.id);
      }
    };

    window.addEventListener("mousemove", onMove);
    window.addEventListener("mouseup", onUp);
  });

  const permBadge = card.querySelector(".perm-badge");
  if (permBadge && !node.isExternal) {
    permBadge.addEventListener("click", e => {
      e.stopPropagation();
      const order = ["NO", "ASK", "YES"];
      const nextPerm = order[(order.indexOf(node.permission) + 1) % order.length];
      setNodePermission(node.id, nextPerm);
    });
  }

  const expBtn = card.querySelector(".node-expand-btn");
  if (expBtn) {
    expBtn.addEventListener("click", e => {
      e.stopPropagation();
      if (state.umlAll) {
        if (state.collapsed.has(node.id)) state.collapsed.delete(node.id);
        else state.collapsed.add(node.id);
      } else {
        if (state.expanded.has(node.id)) state.expanded.delete(node.id);
        else state.expanded.add(node.id);
      }
      const nextOpen = isCardUmlOpen(node.id);
      card.classList.toggle("uml-open", nextOpen);
      expBtn.textContent = nextOpen ? "收起成员" : "展开成员";
      measureCardDims();
      renderEdges();
      applyHighlightState();
      persistViewPrefs();
    });
  }

  // 单卡 8 向边角拖拽调整大小 (双击手柄恢复默认大小)
  const resizeSet = new Set([node.id]);
  card.querySelectorAll(".resize-handle").forEach(handle => {
    handle.addEventListener("mousedown", e => {
      if (e.button !== 0) return;
      e.stopPropagation();
      e.preventDefault();

      const dir = handle.dataset.dir || "se";
      const origPos = state.pos[node.id] || { x: 80, y: 80 };
      const origX = origPos.x;
      const origY = origPos.y;
      const origW = card.offsetWidth;
      const origH = card.offsetHeight;
      const origRight = origX + origW;
      const origBottom = origY + origH;
      const prevCustom = state.customSizes[node.id] ? Object.assign({}, state.customSizes[node.id]) : {};
      const startMx = e.clientX;
      const startMy = e.clientY;
      let resized = false;

      const onMove = ev => {
        const dx = (ev.clientX - startMx) / state.pan.scale;
        const dy = (ev.clientY - startMy) / state.pan.scale;
        if (Math.abs(dx) > 2 || Math.abs(dy) > 2) {
          if (!resized) {
            pushUndoSnapshot();
            card.classList.add("is-resizing");
            resized = true;
          }
        }
        if (!resized) return;

        let nx = origX;
        let ny = origY;
        const nextCustom = Object.assign({}, prevCustom);
        if (dir.includes("e")) {
          nextCustom.w = clampCardW(snapVal(origW + dx));
        } else if (dir.includes("w")) {
          const leftEdge = snapVal(origX + dx);
          const nw = clampCardW(origRight - leftEdge);
          nextCustom.w = nw;
          nx = origRight - nw;
        }
        if (dir.includes("s")) {
          nextCustom.h = clampCardH(snapVal(origH + dy));
        } else if (dir.includes("n")) {
          const topEdge = snapVal(origY + dy);
          const nh = clampCardH(origBottom - topEdge);
          nextCustom.h = nh;
          ny = origBottom - nh;
        }

        state.pos[node.id] = { x: nx, y: ny };
        state.customSizes[node.id] = nextCustom;
        card.style.left = nx + "px";
        card.style.top = ny + "px";
        applyCardSizeStyle(card, node.id);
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
          persistLayout(true);
        }
      };

      window.addEventListener("mousemove", onMove);
      window.addEventListener("mouseup", onUp);
    });

    handle.addEventListener("dblclick", e => {
      e.stopPropagation();
      if (!state.customSizes[node.id]) return;
      pushUndoSnapshot();
      delete state.customSizes[node.id];
      applyCardSizeStyle(card, node.id);
      state.dims[node.id] = { w: card.offsetWidth, h: card.offsetHeight };
      updateConnectedEdges(resizeSet);
      persistLayout(true);
      showToast("已恢复默认卡片大小");
    });
  });
}

function edgeMarkerName(kind, suffix = "") {
  if (kind === "inherits" || kind === "implements") return "url(#arr-inherits" + suffix + ")";
  if (kind === "owns" || kind === "hasA") return "url(#arr-owns" + suffix + ")";
  if (kind === "weakRef") return "url(#arr-weakRef" + suffix + ")";
  if (kind === "classRef") return "url(#arr-classRef" + suffix + ")";
  if (kind === "event") return "url(#arr-event" + suffix + ")";
  return "url(#arr-uses" + suffix + ")";
}

function edgeKindLabel(kind) {
  const labels = {
    inherits: "继承",
    implements: "实现",
    owns: "强持有",
    hasA: "强持有",
    weakRef: "弱引用",
    classRef: "类/软引",
    event: "事件",
    uses: "引用",
  };
  return labels[kind] || kind;
}

/* 优雅连线计算: 从卡片中心方向选择最佳出入锚点并绘制平滑三次贝塞尔曲线 */
function computeEdgeGeometry(srcId, tgtId, curveOffset = 0) {
  const sp = state.pos[srcId];
  const tp = state.pos[tgtId];
  const sd = state.dims[srcId] || { w: CARD_W, h: 110 };
  const td = state.dims[tgtId] || { w: CARD_W, h: 110 };
  if (!sp || !tp) return null;

  const scx = sp.x + sd.w / 2;
  const scy = sp.y + sd.h / 2;
  const tcx = tp.x + td.w / 2;
  const tcy = tp.y + td.h / 2;
  const dx = tcx - scx;
  const dy = tcy - scy;

  let sx, sy, tx, ty, c1x, c1y, c2x, c2y;
  if (Math.abs(dy) >= Math.abs(dx) * 0.45) {
    // 纵向为主
    if (dy >= 0) {
      sx = scx; sy = sp.y + sd.h;
      tx = tcx; ty = tp.y;
    } else {
      sx = scx; sy = sp.y;
      tx = tcx; ty = tp.y + td.h;
    }
    const bend = Math.max(42, Math.min(180, Math.abs(ty - sy) * 0.48));
    c1x = sx; c1y = sy + (dy >= 0 ? bend : -bend);
    c2x = tx; c2y = ty + (dy >= 0 ? -bend : bend);
  } else {
    // 横向为主
    if (dx >= 0) {
      sx = sp.x + sd.w; sy = scy;
      tx = tp.x; ty = tcy;
    } else {
      sx = sp.x; sy = scy;
      tx = tp.x + td.w; ty = tcy;
    }
    const bend = Math.max(42, Math.min(180, Math.abs(tx - sx) * 0.45));
    c1x = sx + (dx >= 0 ? bend : -bend); c1y = sy;
    c2x = tx + (dx >= 0 ? -bend : bend); c2y = ty;
  }

  if (curveOffset) {
    // 使用规范化方向法线, 使双向或并行多条连线向两侧错开而不重叠
    const len = Math.hypot(dx, dy) || 1;
    const sign = srcId < tgtId ? 1 : -1;
    const nx = sign * (-dy / len);
    const ny = sign * (dx / len);
    const shift = curveOffset * 1.6;
    c1x += nx * shift; c1y += ny * shift;
    c2x += nx * shift; c2y += ny * shift;
  }

  const d = `M ${sx} ${sy} C ${c1x} ${c1y}, ${c2x} ${c2y}, ${tx} ${ty}`;
  // 曲线中点 t=0.5
  const mx = 0.125 * sx + 0.375 * c1x + 0.375 * c2x + 0.125 * tx;
  const my = 0.125 * sy + 0.375 * c1y + 0.375 * c2y + 0.125 * ty;
  return { d, mx, my };
}

function renderEdges() {
  els.edgeHalosGroup.innerHTML = "";
  els.edgesGroup.innerHTML = "";
  els.edgeLabelsGroup.innerHTML = "";
  state.edgeEls.clear();
  const edges = activeEdges();

  const pairBuckets = new Map();
  edges.forEach(e => {
    const key = e.source < e.target ? `${e.source}|${e.target}` : `${e.target}|${e.source}`;
    if (!pairBuckets.has(key)) pairBuckets.set(key, []);
    pairBuckets.get(key).push(e.id);
  });

  edges.forEach(e => {
    const pairKey = e.source < e.target ? `${e.source}|${e.target}` : `${e.target}|${e.source}`;
    const bucket = pairBuckets.get(pairKey) || [e.id];
    const idxInBucket = bucket.indexOf(e.id);
    const curveOffset = bucket.length > 1 ? (idxInBucket - (bucket.length - 1) / 2) * 24 : 0;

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
    path.dataset.id = e.id;
    path.dataset.source = e.source;
    path.dataset.target = e.target;
    path.dataset.kind = e.kind;

    let isDashed = false;
    if (e.kind === "inherits") {
      path.setAttribute("stroke", "var(--edge-inherits)");
      path.setAttribute("stroke-width", "2.4");
      path.setAttribute("marker-end", "url(#arr-inherits)");
      path.setAttribute("opacity", "0.92");
    } else if (e.kind === "implements") {
      path.setAttribute("stroke", "var(--edge-inherits)");
      path.setAttribute("stroke-width", "2.3");
      path.setAttribute("stroke-dasharray", "8 4");
      path.setAttribute("marker-end", "url(#arr-inherits)");
      path.setAttribute("opacity", "0.9");
      isDashed = true;
    } else if (e.kind === "owns" || e.kind === "hasA") {
      path.setAttribute("stroke", "var(--edge-owns)");
      path.setAttribute("stroke-width", "2.4");
      path.setAttribute("marker-end", "url(#arr-owns)");
      path.setAttribute("opacity", "0.94");
    } else if (e.kind === "weakRef") {
      path.setAttribute("stroke", "var(--edge-weak)");
      path.setAttribute("stroke-width", "2.2");
      path.setAttribute("stroke-dasharray", "8 4");
      path.setAttribute("marker-end", "url(#arr-weakRef)");
      path.setAttribute("opacity", "0.94");
      isDashed = true;
    } else if (e.kind === "classRef") {
      path.setAttribute("stroke", "var(--edge-class)");
      path.setAttribute("stroke-width", "2.3");
      path.setAttribute("stroke-dasharray", "3 4");
      path.setAttribute("stroke-linecap", "round");
      path.setAttribute("marker-end", "url(#arr-classRef)");
      path.setAttribute("opacity", "0.94");
      isDashed = true;
    } else if (e.kind === "event") {
      path.setAttribute("stroke", "var(--edge-event)");
      path.setAttribute("stroke-width", "2.3");
      path.setAttribute("stroke-dasharray", "10 4 2 4");
      path.setAttribute("stroke-linecap", "round");
      path.setAttribute("marker-end", "url(#arr-event)");
      path.setAttribute("opacity", "0.96");
      isDashed = true;
    } else {
      path.setAttribute("stroke", "var(--edge-uses)");
      path.setAttribute("stroke-width", "1.9");
      path.setAttribute("stroke-dasharray", "6 4");
      path.setAttribute("marker-end", "url(#arr-uses)");
      path.setAttribute("opacity", "0.78");
      isDashed = true;
    }
    path.dataset.dashed = isDashed ? "1" : "0";

    const tip = document.createElementNS("http://www.w3.org/2000/svg", "title");
    const srcTitle = state.nodeMap.get(e.source)?.title || e.source;
    const tgtTitle = state.nodeMap.get(e.target)?.title || e.target;
    tip.textContent = `${srcTitle} --(${edgeKindLabel(e.kind)}${e.label ? ": " + e.label : ""})--> ${tgtTitle}`;
    path.appendChild(tip);

    els.edgesGroup.appendChild(path);

    let entry = { edge: e, halo, path, curveOffset, labelGroup: null, rect: null, text: null, textLen: 0 };

    if (e.label && (e.kind === "owns" || e.kind === "hasA" || e.kind === "weakRef" || e.kind === "classRef" || e.kind === "event")) {
      const labelText = e.kind === "event" ? ("⚡" + e.label) : e.label;
      const g = document.createElementNS("http://www.w3.org/2000/svg", "g");
      g.setAttribute("class", "edge-label-group");
      g.dataset.id = e.id;
      const textLen = Math.max(36, labelText.length * 6.4 + 12);
      const rect = document.createElementNS("http://www.w3.org/2000/svg", "rect");
      rect.setAttribute("class", "edge-label-bg");
      rect.setAttribute("x", geom.mx - textLen / 2);
      rect.setAttribute("y", geom.my - 9);
      rect.setAttribute("width", textLen);
      rect.setAttribute("height", 17);
      const txt = document.createElementNS("http://www.w3.org/2000/svg", "text");
      txt.setAttribute("class", "edge-label-text");
      txt.setAttribute("x", geom.mx);
      txt.setAttribute("y", geom.my + 3);
      txt.setAttribute("text-anchor", "middle");
      txt.textContent = labelText;
      g.appendChild(rect);
      g.appendChild(txt);
      els.edgeLabelsGroup.appendChild(g);
      entry.labelGroup = g;
      entry.rect = rect;
      entry.text = txt;
      entry.textLen = textLen;
    }

    state.edgeEls.set(e.id, entry);
  });
}

/* 60fps 增量刷新与被拖动节点相连的贝塞尔曲线 (零 DOM 重建开销) */
function updateConnectedEdges(movedIds) {
  state.edgeEls.forEach(entry => {
    const e = entry.edge;
    if (!movedIds.has(e.source) && !movedIds.has(e.target)) return;
    const geom = computeEdgeGeometry(e.source, e.target, entry.curveOffset || 0);
    if (!geom) return;
    if (entry.halo) entry.halo.setAttribute("d", geom.d);
    entry.path.setAttribute("d", geom.d);
    if (entry.rect && entry.text) {
      entry.rect.setAttribute("x", geom.mx - entry.textLen / 2);
      entry.rect.setAttribute("y", geom.my - 9);
      entry.text.setAttribute("x", geom.mx);
      entry.text.setAttribute("y", geom.my + 3);
    }
  });
}

/* 核心功能: BFS 追踪完整上游依赖链 & 下游被依赖链 */
function traceChains(startId) {
  const edges = activeEdges();
  const outAdj = new Map(); // id -> [edge]
  const inAdj = new Map();  // id -> [edge]
  edges.forEach(e => {
    if (!outAdj.has(e.source)) outAdj.set(e.source, []);
    outAdj.get(e.source).push(e);
    if (!inAdj.has(e.target)) inAdj.set(e.target, []);
    inAdj.get(e.target).push(e);
  });

  const maxDepth = state.fullChain ? 99 : 1;

  const upNodes = new Set();
  const upEdges = new Set();
  const qUp = [{ id: startId, d: 0 }];
  const visUp = new Set([startId]);
  while (qUp.length) {
    const { id, d } = qUp.shift();
    if (d >= maxDepth) continue;
    for (const e of (outAdj.get(id) || [])) {
      upEdges.add(e.id);
      if (e.target !== startId) upNodes.add(e.target);
      if (!visUp.has(e.target)) {
        visUp.add(e.target);
        qUp.push({ id: e.target, d: d + 1 });
      }
    }
  }

  const downNodes = new Set();
  const downEdges = new Set();
  const qDown = [{ id: startId, d: 0 }];
  const visDown = new Set([startId]);
  while (qDown.length) {
    const { id, d } = qDown.shift();
    if (d >= maxDepth) continue;
    for (const e of (inAdj.get(id) || [])) {
      downEdges.add(e.id);
      if (e.source !== startId) downNodes.add(e.source);
      if (!visDown.has(e.source)) {
        visDown.add(e.source);
        qDown.push({ id: e.source, d: d + 1 });
      }
    }
  }

  return { upNodes, upEdges, downNodes, downEdges, directOut: outAdj.get(startId) || [], directIn: inAdj.get(startId) || [] };
}

function applyHighlightState() {
  const cards = els.nodesLayer.querySelectorAll(".node-card");
  const edgeHalos = els.edgeHalosGroup.querySelectorAll(".edge-halo");
  const edgePaths = els.edgesGroup.querySelectorAll(".edge-path");
  const edgeLabels = els.edgeLabelsGroup.querySelectorAll(".edge-label-group");

  cards.forEach(c => c.classList.remove("selected", "hl-up", "hl-down", "hl-both", "dim"));
  edgeHalos.forEach(h => h.classList.remove("hl"));
  edgePaths.forEach(p => {
    p.classList.remove("dim", "hl-focus", "hl-dash-flow");
    p.setAttribute("marker-end", edgeMarkerName(p.dataset.kind));
  });
  edgeLabels.forEach(g => g.classList.remove("dim", "hl"));

  if (state.selectedId && state.nodeMap.has(state.selectedId)) {
    const { upNodes, upEdges, downNodes, downEdges } = traceChains(state.selectedId);
    const selNode = state.nodeMap.get(state.selectedId);

    cards.forEach(c => {
      const id = c.dataset.id;
      if (id === state.selectedId) {
        c.classList.add("selected");
      } else {
        const isUp = upNodes.has(id);
        const isDown = downNodes.has(id);
        if (isUp && isDown) c.classList.add("hl-both");
        else if (isUp) c.classList.add("hl-up");
        else if (isDown) c.classList.add("hl-down");
        else c.classList.add("dim");
      }
    });

    edgePaths.forEach(p => {
      const id = p.dataset.id;
      const isFocused = upEdges.has(id) || downEdges.has(id);
      if (isFocused) {
        // 严格保持连线自身类型颜色与线型, 与顶部按钮 100% 一致
        p.classList.add("hl-focus");
        if (p.dataset.dashed === "1") p.classList.add("hl-dash-flow");
        const entry = state.edgeEls.get(id);
        if (entry && entry.halo) entry.halo.classList.add("hl");
      } else {
        p.classList.add("dim");
      }
    });

    edgeLabels.forEach(g => {
      const id = g.dataset.id;
      if (upEdges.has(id) || downEdges.has(id)) g.classList.add("hl");
      else g.classList.add("dim");
    });

    const bothCount = Array.from(upNodes).filter(id => downNodes.has(id)).length;
    const onlyUpCount = upNodes.size - bothCount;
    const onlyDownCount = downNodes.size - bothCount;
    els.focusBanner.classList.add("open");
    els.focusText.innerHTML = `聚焦: <b>${escapeHtml(selNode.title)}</b> · <b style="color:var(--upstream)">↑ 上游 ${onlyUpCount}</b> · <b style="color:var(--downstream)">↓ 下游 ${onlyDownCount}</b>${bothCount ? ` · <b style="color:var(--mutual)">⇄ 双向 ${bothCount}</b>` : ""} · 范围: ${state.fullChain ? "整条链路" : "仅直接相连"}`;
    return;
  }

  els.focusBanner.classList.remove("open");

  if (state.permFilter) {
    cards.forEach(c => {
      const n = state.nodeMap.get(c.dataset.id);
      if (n && n.permission !== state.permFilter) c.classList.add("dim");
    });
    edgePaths.forEach(p => {
      const sn = state.nodeMap.get(p.dataset.source);
      const tn = state.nodeMap.get(p.dataset.target);
      if ((!sn || sn.permission !== state.permFilter) && (!tn || tn.permission !== state.permFilter)) {
        p.classList.add("dim");
      }
    });
  }
}

function selectNode(nodeId, centerView = false) {
  state.selectedId = nodeId;
  state.memberFilter = "";
  state.memberVis = "ALL";
  // 选中 LogLibrary 时自动临时显示连向它的边
  renderEdges();
  applyHighlightState();
  renderDrawer(nodeId);
  if (state.catalogOpen) renderCatalog();
  if (centerView) focusCameraOn(nodeId);
}

function clearSelection() {
  state.selectedId = null;
  els.drawer.classList.remove("open");
  els.viewport.classList.remove("with-drawer");
  els.hudZoom.classList.remove("with-drawer");
  els.hudBottomLeft.classList.remove("with-drawer");
  renderEdges();
  applyHighlightState();
  if (state.catalogOpen) renderCatalog();
}

function renderDrawer(nodeId) {
  const n = state.nodeMap.get(nodeId);
  if (!n) return;
  els.drawer.classList.add("open");
  els.viewport.classList.add("with-drawer");
  els.hudZoom.classList.add("with-drawer");
  els.hudBottomLeft.classList.add("with-drawer");

  els.dTitle.textContent = n.title;
  els.dRole.textContent = n.role || "(无职责说明)";
  els.dFiles.innerHTML = "";
  (n.files || []).forEach(f => {
    const chip = document.createElement("div");
    chip.className = "file-chip";
    chip.title = "点击复制相对路径";
    chip.innerHTML = `<span>${escapeHtml(f)}</span><span>复制</span>`;
    chip.addEventListener("click", () => {
      navigator.clipboard?.writeText(f);
      showToast("已复制路径: " + f);
    });
    els.dFiles.appendChild(chip);
  });

  els.dPermWrap.innerHTML = "";
  if (!n.isExternal) {
    ["NO", "ASK", "YES"].forEach(mode => {
      const btn = document.createElement("button");
      const labels = { NO: "NO 只读", ASK: "ASK 先问", YES: "YES 可改" };
      btn.className = "perm-opt" + (n.permission === mode ? ` active-${mode}` : "");
      btn.textContent = labels[mode];
      btn.addEventListener("click", () => {
        setNodePermission(n.id, mode);
      });
      els.dPermWrap.appendChild(btn);
    });
  } else {
    els.dPermWrap.innerHTML = `<span style="font-size:11.5px;color:var(--text-muted)">引擎外部类不参与权限控制</span>`;
  }

  renderDrawerBody(n);
}

function isEdgeKindEnabled(e) {
  if (e.isExternal) return false;
  if (e.kind === "inherits" || e.kind === "implements") return state.edgeToggles.inherits;
  if (e.kind === "owns" || e.kind === "hasA") return state.edgeToggles.owns;
  if (e.kind === "weakRef") return state.edgeToggles.weakRef;
  if (e.kind === "classRef") return state.edgeToggles.classRef;
  if (e.kind === "event") return state.edgeToggles.event;
  if (e.kind === "uses") return state.edgeToggles.uses;
  return false;
}

function renderDrawerBody(n) {
  const { upNodes, downNodes } = traceChains(n.id);
  const allDirectOut = state.graph.edges.filter(e => e.source === n.id && isEdgeKindEnabled(e));
  const allDirectIn = state.graph.edges.filter(e => e.target === n.id && isEdgeKindEnabled(e));
  const filterQ = state.memberFilter.trim().toLowerCase();

  const matchMember = item => {
    if (state.memberVis === "UPROPERTY" && !item.isProperty && !item.isUFunction) return false;
    if (state.memberVis !== "ALL" && state.memberVis !== "UPROPERTY" && item.vis !== state.memberVis) return false;
    if (!filterQ) return true;
    const hay = `${item.name} ${item.type || ""} ${item.ret || ""} ${(item.params || []).join(" ")} ${item.desc || ""}`.toLowerCase();
    return hay.includes(filterQ);
  };

  const filteredVars = (n.vars || []).filter(v => matchMember(v));
  const filteredFuncs = (n.funcs || []).filter(f => matchMember(f));

  const relChipHtml = (edge, dir) => {
    const otherId = dir === "up" ? edge.target : edge.source;
    const other = state.nodeMap.get(otherId);
    if (!other) return "";
    const onCanvas = isNodeOnCanvas(other);
    const kLabel = edgeKindLabel(edge.kind);
    const tag = (edge.label && edge.kind !== "uses") ? `${kLabel}:${edge.label}` : kLabel;
    const tip = onCanvas ? `点击定位到 ${other.title}` : `${other.title} 尚未勾选上画布, 点击直接加入画布`;
    return `<span class="rel-chip ${dir}${onCanvas ? "" : " off-canvas"}" data-jump="${otherId}" title="${escapeHtml(tip)}"><span class="rel-k">${escapeHtml(tag)}</span>${escapeHtml(other.title)}${onCanvas ? "" : `<span class="rel-chip-add">+</span>`}</span>`;
  };

  let html = "";

  // 1. 直接关联关系 (含未上画布邻居, 点击虚线胶囊可直接拉上画布)
  html += `<div>
    <div class="sec-head"><span>上游依赖 (直接 ${allDirectOut.length} · 画布整链 ${upNodes.size})</span></div>
    <div class="rel-list">${allDirectOut.length ? allDirectOut.map(e => relChipHtml(e, "up")).join("") : `<span style="font-size:12px;color:var(--text-muted)">无上游依赖</span>`}</div>
  </div>`;

  html += `<div>
    <div class="sec-head"><span>下游被依赖 (直接 ${allDirectIn.length} · 画布整链 ${downNodes.size})</span></div>
    <div class="rel-list">${allDirectIn.length ? allDirectIn.map(e => relChipHtml(e, "down")).join("") : `<span style="font-size:12px;color:var(--text-muted)">无下游引用</span>`}</div>
  </div>`;

  // 2. Structs / Enums / Delegates
  if (n.structs && n.structs.length) {
    html += `<div><div class="sec-head"><span>Structs / Enums / Delegates (${n.structs.length})</span></div><div class="member-list">`;
    n.structs.forEach(s => {
      let detail = "";
      if (s.kind === "enum" && s.entries) {
        detail = s.entries.map(e => e.name + (e.desc ? `(${e.desc})` : "")).join(", ");
      } else if (s.kind === "struct" && s.fields) {
        detail = s.fields.map(f => `${f.name}: ${f.type}`).join(", ");
      }
      html += `<div class="member-item">
        <div class="member-sig"><span class="member-type">${escapeHtml(s.kind)}</span> <span class="member-name">${escapeHtml(s.name)}</span></div>
        ${s.desc ? `<div class="member-desc">${escapeHtml(s.desc)}</div>` : ""}
        ${detail ? `<div class="member-desc" style="font-family:var(--mono);font-size:10.5px;">${escapeHtml(detail)}</div>` : ""}
      </div>`;
    });
    html += `</div></div>`;
  }

  // 3. 成员过滤条
  if ((n.vars && n.vars.length) || (n.funcs && n.funcs.length)) {
    html += `<div>
      <div class="sec-head">
        <span>类成员清单 (${filteredVars.length} vars · ${filteredFuncs.length} funcs)</span>
      </div>
      <div class="member-filter-bar">
        <input id="memberSearchInput" class="member-search" type="text" placeholder="过滤变量 / 函数 / 注释..." value="${escapeHtml(state.memberFilter)}" />
        ${["ALL", "+", "#", "-", "UPROPERTY"].map(v => `<button class="btn tiny ${state.memberVis === v ? "active" : ""}" data-mvis="${v}">${v === "ALL" ? "全部" : (v === "UPROPERTY" ? "UE宏" : v)}</button>`).join("")}
      </div>`;

    if (filteredVars.length) {
      html += `<div class="sec-head" style="margin-top:6px;"><span>Variables (${filteredVars.length})</span></div><div class="member-list">`;
      filteredVars.forEach(v => {
        const vc = v.vis === "+" ? "pub" : v.vis === "#" ? "pro" : "pri";
        html += `<div class="member-item">
          <div class="member-sig"><span class="uml-vis ${vc}">${v.vis}</span><span class="member-name">${escapeHtml(v.name)}</span> : <span class="member-type">${escapeHtml(v.type)}</span>${v.isProperty ? `<span class="member-badge">UPROPERTY</span>` : ""}</div>
          ${v.desc ? `<div class="member-desc">${escapeHtml(v.desc)}</div>` : ""}
        </div>`;
      });
      html += `</div>`;
    }

    if (filteredFuncs.length) {
      html += `<div class="sec-head" style="margin-top:10px;"><span>Functions (${filteredFuncs.length})</span></div><div class="member-list">`;
      filteredFuncs.forEach(f => {
        const vc = f.vis === "+" ? "pub" : f.vis === "#" ? "pro" : "pri";
        html += `<div class="member-item">
          <div class="member-sig"><span class="uml-vis ${vc}">${f.vis}</span><span class="member-name">${escapeHtml(f.name)}</span>(${escapeHtml((f.params || []).join(", "))})${f.ret ? ` : <span class="member-type">${escapeHtml(f.ret)}</span>` : ""}${f.isUFunction ? `<span class="member-badge">UFUNCTION</span>` : ""}</div>
          ${f.desc ? `<div class="member-desc">${escapeHtml(f.desc)}</div>` : ""}
        </div>`;
      });
      html += `</div>`;
    }

    if (!filteredVars.length && !filteredFuncs.length) {
      html += `<div style="font-size:12px;color:var(--text-muted);padding:8px 0;">没有匹配的成员</div>`;
    }
    html += `</div>`;
  }

  // 4. 手写架构备注
  if (!n.isExternal) {
    html += `<div>
      <div class="sec-head"><span>架构备注 (同步代码时保留)</span></div>
      <textarea id="noteInput" class="note-box" placeholder="记录这个类的设计约束或后续重构想法...">${escapeHtml(n.note || "")}</textarea>
    </div>`;
  }

  els.drawerBody.innerHTML = html;

  els.drawerBody.querySelectorAll("[data-jump]").forEach(el => {
    el.addEventListener("click", () => {
      const targetId = el.dataset.jump;
      const targetNode = state.nodeMap.get(targetId);
      if (targetNode && !targetNode.isExternal && !isNodeOnCanvas(targetNode)) {
        setNodeVisibility(targetId, true, { focus: true, toast: true });
      }
      selectNode(targetId, true);
    });
  });
  const mSearch = document.getElementById("memberSearchInput");
  if (mSearch) {
    mSearch.addEventListener("input", e => {
      state.memberFilter = e.target.value;
      renderDrawerBody(n);
      const nextInput = document.getElementById("memberSearchInput");
      if (nextInput) { nextInput.focus(); nextInput.setSelectionRange(nextInput.value.length, nextInput.value.length); }
    });
  }
  els.drawerBody.querySelectorAll("[data-mvis]").forEach(btn => {
    btn.addEventListener("click", () => {
      state.memberVis = btn.dataset.mvis;
      renderDrawerBody(n);
    });
  });

  const noteBox = document.getElementById("noteInput");
  if (noteBox) {
    noteBox.addEventListener("change", e => {
      n.note = e.target.value;
      persistNote(n.id, n.note);
      showToast("备注已保存");
    });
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
    minY = Math.min(minY, p.y - 50);
    maxX = Math.max(maxX, p.x + d.w + 40);
    maxY = Math.max(maxY, p.y + d.h + 40);
  });
  const vw = els.viewport.clientWidth;
  const vh = els.viewport.clientHeight;
  const scale = Math.min(1.0, Math.max(0.25, Math.min(vw / (maxX - minX), vh / (maxY - minY)) * 0.94));
  state.pan.scale = scale;
  state.pan.x = (vw - (maxX - minX) * scale) / 2 - minX * scale;
  state.pan.y = (vh - (maxY - minY) * scale) / 2 - minY * scale;
  updateWorldTransform();
}

function focusCameraOn(nodeId) {
  const p = state.pos[nodeId];
  const d = state.dims[nodeId] || { w: CARD_W, h: 120 };
  if (!p) return;
  const vw = els.viewport.clientWidth;
  const vh = els.viewport.clientHeight;
  const scale = Math.max(state.pan.scale, 0.88);
  state.pan.scale = scale;
  state.pan.x = vw / 2 - (p.x + d.w / 2) * scale;
  state.pan.y = vh / 2 - (p.y + d.h / 2) * scale;
  updateWorldTransform();
}

function updateCounters() {
  const shownNodes = visibleRealNodes();
  document.getElementById("cntNO").textContent = shownNodes.filter(n => n.permission === "NO").length;
  document.getElementById("cntASK").textContent = shownNodes.filter(n => n.permission === "ASK").length;
  document.getElementById("cntYES").textContent = shownNodes.filter(n => n.permission === "YES").length;
}

/* 合成 prototype_permissions.yaml (按真实磁盘目录分组, 与 python 后端 read_proto_permissions() 100% 兼容) */
function synthesizeProtoPermissionsYaml() {
  const realNodes = state.graph.nodes.filter(n => !n.isExternal);
  const byDir = new Map();
  realNodes.forEach(n => {
    const dirKey = n.fileDir || "(root)";
    if (!byDir.has(dirKey)) byDir.set(dirKey, []);
    byDir.get(dirKey).push(n);
  });

  const lines = [
    "# AI edit permissions (source of truth: Docs/Architecture/prototype_permissions.yaml)",
    "# Ctrl+S saves both prototype_layout.json and prototype_permissions.yaml to Docs/Architecture/",
    "nodes:",
  ];

  Array.from(byDir.keys()).sort().forEach(dirKey => {
    const list = byDir.get(dirKey);
    if (!list || !list.length) return;
    list.sort((a, b) => a.id.localeCompare(b.id));
    lines.push(`  # --- ${dirKey} ---`);
    list.forEach(n => {
      lines.push(`  ${n.id}: ${n.permission}`);
    });
  });

  return lines.join("\n") + "\n";
}

function openModal(title, contentHtml, copyText, downloadOpts = null) {
  els.modalTitle.textContent = title;
  els.modalBody.innerHTML = contentHtml;
  els.modalCopy.style.display = copyText ? "inline-flex" : "none";
  els.modalCopy.onclick = () => {
    navigator.clipboard?.writeText(copyText);
    showToast("已复制到剪贴板");
  };
  if (els.modalDownload) {
    if (downloadOpts && downloadOpts.content && downloadOpts.filename) {
      els.modalDownload.style.display = "inline-flex";
      els.modalDownload.textContent = "下载 " + downloadOpts.filename;
      els.modalDownload.onclick = () => {
        const blob = new Blob([downloadOpts.content], { type: downloadOpts.mime || "text/plain;charset=utf-8" });
        const url = URL.createObjectURL(blob);
        const a = document.createElement("a");
        a.href = url;
        a.download = downloadOpts.filename;
        a.click();
        URL.revokeObjectURL(url);
        showToast("已下载 " + downloadOpts.filename);
      };
    } else {
      els.modalDownload.style.display = "none";
      els.modalDownload.onclick = null;
    }
  }
  els.modalBackdrop.classList.add("open");
}

function openCommentRulesModal() {
  const html = `<div style="display:flex;flex-direction:column;gap:12px;font-size:12.5px;line-height:1.6;">
    <div>统一使用 <b>源码注释自动导入</b>: 运行 <code>python Docs/Architecture/architecture_board.py</code> 时, 会直接从源码抽取注释显示到卡片摘要, UML 成员行与右侧详情抽屉中:</div>

    <div>
      <b>1. C++ 类 / 结构体 / 枚举 (写在 UCLASS / USTRUCT / UENUM 正上方)</b>
      <pre class="code-pre">//战斗流程组件: 负责驱动回合行动队列与阶段推进 (写在 UCLASS/USTRUCT/UENUM 正上方, 最多连续 3 行, 中间无空行)
UCLASS()
class UCleanSoftTissueBattleFlowComponent : public UActorComponent</pre>
    </div>

    <div>
      <b>2. 成员变量 / 成员函数 (写在 UPROPERTY / UFUNCTION 正上方, 或声明同行行尾)</b>
      <pre class="code-pre">//方式 A: 写在 UPROPERTY / UFUNCTION 正上方的连续 // 注释 (最多 3 行, 无空行)
UPROPERTY(EditDefaultsOnly)
int32 MaxHp = 100;

//方式 B: 写在声明同行行尾的 // 注释 (普通成员变量/函数同样支持)
UPROPERTY(EditDefaultsOnly)
float MoveSpeed = 300.f; //基础移动速度

UFUNCTION(BlueprintCallable)
void ExecuteAction(); //执行一次行动

//枚举项: 支持上方 // 或行尾 //
enum class EBattleSide : uint8 {
    Ally, //友方阵营
};</pre>
    </div>

    <div>
      <b>3. Lua 脚本注释 (Source/CleanSoftTissue/Lua/**/*.lua)</b>
      <pre class="code-pre">--战斗主界面 HUD 视图 (文件顶部连续 -- 注释导入为卡片摘要, 最多 3 行)
local View = {}

--刷新当前行动条顺序 (函数正上方连续 -- 注释或行尾 -- 注释导入为函数说明)
function View:RefreshActionOrder(OrderList)</pre>
    </div>

    <div>
      <b>4. 不会被导入的注释 (避免误抓取)</b>
      <ul style="margin:4px 0 0 18px;padding:0;color:var(--text-muted);">
        <li><code>/* ... */</code> 块注释 (且本项目 AGENTS.md 规范禁止使用块注释)</li>
        <li>与声明之间隔了<b>空行</b>的 <code>//</code> 注释 (视为区域分隔注释, 不会误挂到下方成员)</li>
        <li><code>.cpp</code> 函数体内部实现注释 (看板只解析 <code>.h</code> 接口契约与 <code>.lua</code>)</li>
        <li><code>#define</code> 预处理宏注释</li>
      </ul>
    </div>
  </div>`;
  openModal("源码注释自动导入规则 (C++ .h / Lua)", html, "");
}

/* 全局搜索 (类名 / 结构体 / 枚举 / 文件 / 成员 / 职责, 包含未上画布元素) */
function positionSearchDropdown() {
  if (!els.globalSearch || !els.searchResults) return;
  const r = els.globalSearch.getBoundingClientRect();
  els.searchResults.style.left = Math.max(8, Math.min(window.innerWidth - 332, r.left)) + "px";
  els.searchResults.style.top = (r.bottom + 4) + "px";
}

function handleGlobalSearch(query) {
  const q = query.trim().toLowerCase();
  if (!q) {
    els.searchResults.classList.remove("open");
    return;
  }
  positionSearchDropdown();
  const hits = [];
  const pool = state.graph.nodes.filter(n => !n.isExternal);
  pool.forEach(n => {
    const onCanvas = isNodeOnCanvas(n);
    if (n.title.toLowerCase().includes(q) || (n.role || "").toLowerCase().includes(q) || (n.files || []).some(f => f.toLowerCase().includes(q))) {
      hits.push({ node: n, onCanvas, match: n.role || (n.files[0] || "") });
      return;
    }
    const vHit = (n.vars || []).find(v => v.name.toLowerCase().includes(q) || (v.desc || "").toLowerCase().includes(q));
    if (vHit) {
      hits.push({ node: n, onCanvas, match: `var ${vHit.name} : ${vHit.type}` });
      return;
    }
    const fHit = (n.funcs || []).find(f => f.name.toLowerCase().includes(q) || (f.desc || "").toLowerCase().includes(q));
    if (fHit) {
      hits.push({ node: n, onCanvas, match: `func ${fHit.name}(${(fHit.params || []).join(", ")})` });
      return;
    }
    const sHit = (n.structs || []).find(s => s.name.toLowerCase().includes(q));
    if (sHit) {
      hits.push({ node: n, onCanvas, match: `${sHit.kind} ${sHit.name}` });
    }
  });

  if (!hits.length) {
    els.searchResults.innerHTML = `<div class="search-item"><span class="search-item-sub">无匹配类、结构体或成员</span></div>`;
  } else {
    els.searchResults.innerHTML = hits.slice(0, 22).map(h => `
      <div class="search-item" data-hit="${h.node.id}">
        <div class="search-item-title">
          <span>${escapeHtml(h.node.title)}${!h.onCanvas ? ` <span class="kind-pill" style="margin-left:4px;">未上画布·点击加入</span>` : ""}</span>
          <span class="perm-badge" style="background:var(--${h.node.permission.toLowerCase()}-border);color:#fff">${h.node.permission}</span>
        </div>
        <div class="search-item-sub">${escapeHtml(h.match)}</div>
      </div>`).join("");
    els.searchResults.querySelectorAll("[data-hit]").forEach(el => {
      el.addEventListener("click", () => {
        const id = el.dataset.hit;
        els.searchResults.classList.remove("open");
        const n = state.nodeMap.get(id);
        if (n && !isNodeOnCanvas(n)) {
          setNodeVisibility(id, true, { focus: true, toast: true });
        }
        selectNode(id, true);
      });
    });
  }
  els.searchResults.classList.add("open");
}

function bindEvents() {
  // 右键拖动平移画布, Shift+左键框选多节点, 左键单击空白处清除选中
  let panning = false, marquee = false, leftClick = false, startX = 0, startY = 0, panX = 0, panY = 0, panMoved = false;
  // 清空画布选中态 (多选集合与单选高亮)
  const clearCanvasSelection = () => {
    state.multiSelected.clear();
    state.cardEls.forEach(el => el.classList.remove("multi-sel"));
    clearSelection();
  };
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
  // 屏蔽画布区域的浏览器右键菜单, 右键只用于拖动平移
  els.viewport.addEventListener("contextmenu", e => e.preventDefault());
  window.addEventListener("mousemove", e => {
    if (marquee) {
      const x1 = Math.min(startX, e.clientX);
      const y1 = Math.min(startY, e.clientY);
      const w = Math.abs(e.clientX - startX);
      const h = Math.abs(e.clientY - startY);
      els.marqueeBox.style.left = x1 + "px";
      els.marqueeBox.style.top = y1 + "px";
      els.marqueeBox.style.width = w + "px";
      els.marqueeBox.style.height = h + "px";
      return;
    }
    if (!panning) return;
    const dx = e.clientX - startX;
    const dy = e.clientY - startY;
    if (Math.abs(dx) > 4 || Math.abs(dy) > 4) panMoved = true;
    state.pan.x = panX + dx;
    state.pan.y = panY + dy;
    updateWorldTransform();
  });
  window.addEventListener("mouseup", e => {
    if (marquee) {
      marquee = false;
      els.marqueeBox.style.display = "none";
      const rx1 = Math.min(startX, e.clientX);
      const ry1 = Math.min(startY, e.clientY);
      const rx2 = Math.max(startX, e.clientX);
      const ry2 = Math.max(startY, e.clientY);
      state.multiSelected.clear();
      state.cardEls.forEach((card, id) => {
        const cr = card.getBoundingClientRect();
        const hit = !(cr.right < rx1 || cr.left > rx2 || cr.bottom < ry1 || cr.top > ry2);
        if (hit) state.multiSelected.add(id);
        card.classList.toggle("multi-sel", hit);
      });
      if (state.multiSelected.size) {
        showToast(`已框选 ${state.multiSelected.size} 个节点, 拖动任意一个即可批量移动`);
      }
      return;
    }
    // 右键平移结束
    if (panning) {
      panning = false;
      els.viewport.classList.remove("dragging");
      if (!panMoved && !e.target.closest(".node-card") && !e.target.closest(".empty-canvas-card")) {
        clearCanvasSelection();
      }
      return;
    }
    // 左键单击空白处清除选中 (拖动卡片由卡片自身处理)
    if (!leftClick) return;
    leftClick = false;
    if (!e.target.closest(".node-card") && !e.target.closest(".empty-canvas-card")) {
      clearCanvasSelection();
    }
  });

  // 指针居中滚轮缩放
  els.viewport.addEventListener("wheel", e => {
    if (e.target.closest(".node-uml")) return;
    e.preventDefault();
    const rect = els.viewport.getBoundingClientRect();
    const mx = e.clientX - rect.left;
    const my = e.clientY - rect.top;
    const factor = e.deltaY < 0 ? 1.1 : 0.9;
    const nextScale = Math.min(2.0, Math.max(0.22, state.pan.scale * factor));
    state.pan.x = mx - (mx - state.pan.x) * (nextScale / state.pan.scale);
    state.pan.y = my - (my - state.pan.y) * (nextScale / state.pan.scale);
    state.pan.scale = nextScale;
    updateWorldTransform();
  }, { passive: false });

  // 左侧源码文件树抽屉与宽度拖拽
  els.btnCatalog.addEventListener("click", () => toggleCatalog());
  document.getElementById("catalogClose").addEventListener("click", () => toggleCatalog(false));
  const btnEmptyOpenTree = document.getElementById("btnEmptyOpenTree");
  if (btnEmptyOpenTree) {
    btnEmptyOpenTree.addEventListener("click", () => {
      toggleCatalog(true);
      els.catalogSearch.focus();
    });
  }
  els.catalogSearch.addEventListener("input", e => {
    state.catalogQuery = e.target.value;
    renderCatalog();
  });
  els.catalogList.addEventListener("mouseover", e => {
    const row = e.target.closest("[data-bc-path]");
    if (row) updateCatalogBreadcrumb(row.dataset.bcPath, row.dataset.bcSym || "");
  });
  els.catalogList.addEventListener("mouseleave", () => {
    updateCatalogBreadcrumb("");
  });
  document.getElementById("btnTreeExpandAll").addEventListener("click", () => {
    state.expandedDirs = new Set(collectAllDirPaths(state.graph.fileTree || []));
    state.hasSavedTreeState = true;
    persistViewPrefs();
    renderCatalog();
  });
  document.getElementById("btnTreeCollapseAll").addEventListener("click", () => {
    state.expandedDirs = new Set();
    state.expandedFiles = new Set();
    (state.graph.fileTree || []).forEach(item => {
      if (item.kind === "dir") state.expandedDirs.add(item.path);
    });
    state.hasSavedTreeState = true;
    persistViewPrefs();
    renderCatalog();
  });
  els.btnTogglePairedCpp.addEventListener("click", () => {
    state.showPairedCpp = !state.showPairedCpp;
    els.btnTogglePairedCpp.classList.toggle("active", state.showPairedCpp);
    persistViewPrefs();
    renderCatalog();
  });
  document.getElementById("btnCatClearAll").addEventListener("click", () => {
    if (!Object.keys(state.visibility).length) {
      showToast("画布已经为空");
      return;
    }
    state.visibility = {};
    clearSelection();
    persistVisibility(true);
    layoutAndRender(false);
    renderCatalog();
    showToast("已清空画布勾选");
  });
  document.getElementById("btnExportVis").addEventListener("click", exportVisibilityJson);
  document.getElementById("btnImportVis").addEventListener("click", e => {
    importVisibilityFromDocs(Boolean(e.shiftKey));
  });
  els.visibilityFileInput.addEventListener("change", e => {
    const file = e.target.files && e.target.files[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = () => {
      try {
        applyImportedVisibility(JSON.parse(String(reader.result || "{}")));
      } catch (err) {
        showToast("JSON 格式无效, 导入失败");
      }
    };
    reader.readAsText(file, "utf-8");
  });

  if (els.catalogResizer) {
    els.catalogResizer.addEventListener("mousedown", e => {
      if (e.button !== 0) return;
      e.preventDefault();
      e.stopPropagation();
      const startX = e.clientX;
      const startW = state.catalogWidth;
      els.catalogResizer.classList.add("dragging");
      const onMove = ev => {
        applyCatalogWidth(startW + (ev.clientX - startX));
      };
      const onUp = () => {
        window.removeEventListener("mousemove", onMove);
        window.removeEventListener("mouseup", onUp);
        els.catalogResizer.classList.remove("dragging");
        persistViewPrefs();
      };
      window.addEventListener("mousemove", onMove);
      window.addEventListener("mouseup", onUp);
    });
  }

  // 连线过滤开关
  document.querySelectorAll("[data-edge]").forEach(btn => {
    btn.addEventListener("click", () => {
      const k = btn.dataset.edge;
      state.edgeToggles[k] = !state.edgeToggles[k];
      btn.classList.toggle("on", state.edgeToggles[k]);
      persistViewPrefs();
      renderEdges();
      applyHighlightState();
      if (state.selectedId) renderDrawer(state.selectedId);
    });
  });

  // 链路深度
  document.getElementById("btnDepth").addEventListener("click", e => {
    state.fullChain = !state.fullChain;
    e.currentTarget.textContent = state.fullChain ? "链路: 全部上下游" : "链路: 仅直接相连";
    e.currentTarget.classList.toggle("active", state.fullChain);
    persistViewPrefs();
    applyHighlightState();
    if (state.selectedId) renderDrawer(state.selectedId);
  });

  // 画布全局 UML 展开 (无自定义布局时按真实高度重排; 有自定义布局时保留已拖拽位置)
  document.getElementById("btnUmlAll").addEventListener("click", e => {
    state.umlAll = !state.umlAll;
    if (state.umlAll) state.collapsed.clear();
    else state.expanded.clear();
    e.currentTarget.textContent = state.umlAll ? "画布: UML展开" : "画布: 精简";
    e.currentTarget.classList.toggle("active", state.umlAll);
    persistViewPrefs();
    const hasCustomLayout = state.graph.savedLayout && Object.keys(state.graph.savedLayout).length > 0;
    if (!hasCustomLayout) {
      layoutAndRender(true);
    } else {
      renderNodes();
    }
  });

  // 权限计数筛选
  document.querySelectorAll("#permFilters .stat-pill").forEach(pill => {
    pill.addEventListener("click", () => {
      const p = pill.dataset.perm;
      state.permFilter = state.permFilter === p ? null : p;
      document.querySelectorAll("#permFilters .stat-pill").forEach(el => {
        el.classList.toggle("dim", Boolean(state.permFilter && el.dataset.perm !== state.permFilter));
      });
      if (state.selectedId) clearSelection();
      else applyHighlightState();
    });
  });

  // 底部按钮
  document.getElementById("btnClearFocus").addEventListener("click", clearSelection);
  document.getElementById("dClose").addEventListener("click", clearSelection);
  document.getElementById("btnFit").addEventListener("click", fitToScreen);
  document.getElementById("btnSnap").addEventListener("click", e => {
    state.snapGrid = !state.snapGrid;
    e.currentTarget.classList.toggle("active", state.snapGrid);
    persistViewPrefs();
    showToast(state.snapGrid ? "已开启 10px 网格吸附" : "已关闭网格吸附 (自由像素拖动)");
  });
  document.getElementById("btnSaveLayout").addEventListener("click", () => {
    saveLayoutToDisk();
  });
  document.getElementById("btnImportLayout").addEventListener("click", e => {
    importLayoutFromDocs(Boolean(e.shiftKey));
  });
  els.layoutFileInput.addEventListener("change", e => {
    const file = e.target.files && e.target.files[0];
    if (!file) return;
    const reader = new FileReader();
    reader.onload = () => {
      try {
        applyImportedLayout(JSON.parse(String(reader.result || "{}")));
      } catch (err) {
        showToast("JSON 格式无效, 导入失败");
      }
    };
    reader.readAsText(file, "utf-8");
  });
  document.getElementById("btnZoomIn").addEventListener("click", () => {
    state.pan.scale = Math.min(2.0, state.pan.scale * 1.15);
    updateWorldTransform();
  });
  document.getElementById("btnZoomOut").addEventListener("click", () => {
    state.pan.scale = Math.max(0.22, state.pan.scale / 1.15);
    updateWorldTransform();
  });
  document.getElementById("btnResetLayout").addEventListener("click", () => {
    if (!visibleNodes().length) {
      showToast("画布当前为空, 请先在左侧文件树勾选内容");
      return;
    }
    pushUndoSnapshot();
    layoutAndRender(true);
    persistLayout(false);
    fitToScreen();
    showToast("已按无重叠网格整理当前画布排版 (Ctrl+Z 可撤销)");
  });

  // 注释导入规则弹窗
  document.getElementById("btnCommentRules").addEventListener("click", openCommentRulesModal);

  // prototype_permissions.yaml 预览与下载
  document.getElementById("btnYaml").addEventListener("click", () => {
    const yaml = synthesizeProtoPermissionsYaml();
    const modeHint = IS_LIVE_SERVER
      ? "实时服务模式: 每次改权限或按 Ctrl+S 都会直接写入 Docs/Architecture/prototype_permissions.yaml (唯一权限真源)."
      : "离线文件模式: 按 Ctrl+S 可同时保存 prototype_layout.json 与 prototype_permissions.yaml 到 Docs/Architecture/, 也可在此手动下载.";
    openModal(
      "prototype_permissions.yaml (AI 改动权限唯一真源)",
      `<div style="font-size:12px;color:var(--text-muted);margin-bottom:10px;">${escapeHtml(modeHint)}</div><pre class="code-pre">${escapeHtml(yaml)}</pre>`,
      yaml,
      { filename: "prototype_permissions.yaml", content: yaml, mime: "text/yaml;charset=utf-8" }
    );
  });

  // 依赖体检
  document.getElementById("btnHealth").addEventListener("click", () => {
    const violations = state.graph.edges.filter(e => e.isViolation);
    const mutuals = state.graph.mutualPairs || [];
    const riskyMutuals = mutuals.filter(m => !m.isSafe);
    const safeMutuals = mutuals.filter(m => m.isSafe);
    const fmtKinds = ks => (ks || []).map(edgeKindLabel).join("+");
    let html = `<div style="display:flex;flex-direction:column;gap:12px;font-size:13px;">`;
    html += `<div><b>1. 越层依赖检查 (Base/Support 反向依赖 Gameplay/Editor/Lua)</b>: ${
      violations.length
        ? `<span style="color:var(--mutual)">发现 ${violations.length} 处</span>`
        : `<span style="color:var(--yes-border)">0 处违规, 分层单向依赖健康</span>`
    }</div>`;
    if (violations.length) {
      html += `<pre class="code-pre">${escapeHtml(violations.map(v => `${state.nodeMap.get(v.source)?.title} -> ${state.nodeMap.get(v.target)?.title} (${edgeKindLabel(v.kind)})`).join("\n"))}</pre>`;
    }
    html += `<div><b>2. 需关注的双向强耦合 / 编译互引</b>: ${
      riskyMutuals.length
        ? `<span style="color:var(--mutual)">发现 <b>${riskyMutuals.length}</b> 对</span>`
        : `<span style="color:var(--yes-border)">0 对强耦合</span>`
    }</div>`;
    if (riskyMutuals.length) {
      html += `<div class="rel-list">${riskyMutuals.map(m => `<span class="rel-chip down" data-jump-m="${m.a}" title="${escapeHtml(`${m.aTitle} [${fmtKinds(m.aToB)}] -> ${m.bTitle} | 反向 [${fmtKinds(m.bToA)}]`) }">${escapeHtml(m.aTitle)} (${escapeHtml(fmtKinds(m.aToB))}) &harr; (${escapeHtml(fmtKinds(m.bToA))}) ${escapeHtml(m.bTitle)}</span>`).join("")}</div>`;
    }
    html += `<div><b>3. 已通过弱引用 / 事件解耦的双向关联</b>: 发现 <b>${safeMutuals.length}</b> 对 (安全回指)</div>`;
    if (safeMutuals.length) {
      html += `<div class="rel-list">${safeMutuals.map(m => `<span class="rel-chip up" data-jump-m="${m.a}">${escapeHtml(m.aTitle)} (${escapeHtml(fmtKinds(m.aToB))}) &harr; (${escapeHtml(fmtKinds(m.bToA))}) ${escapeHtml(m.bTitle)}</span>`).join("")}</div>`;
    }
    html += `<div style="color:var(--text-muted);font-size:12px;">扫描时间: ${escapeHtml(state.graph.generatedAt)} · 节点总数: ${state.graph.nodes.filter(n => !n.isExternal).length} · 自动抽取连线: ${state.graph.edges.length}</div></div>`;
    openModal("架构依赖体检报告", html, "");
    els.modalBody.querySelectorAll("[data-jump-m]").forEach(el => {
      el.addEventListener("click", () => {
        els.modalBackdrop.classList.remove("open");
        const id = el.dataset.jumpM;
        const n = state.nodeMap.get(id);
        if (n && !isNodeOnCanvas(n)) setNodeVisibility(id, true, { focus: true });
        selectNode(id, true);
      });
    });
  });

  // 主题切换
  document.getElementById("btnTheme").addEventListener("click", e => {
    const isDark = document.documentElement.getAttribute("data-theme") === "dark";
    document.documentElement.setAttribute("data-theme", isDark ? "light" : "dark");
    e.currentTarget.textContent = isDark ? "深色" : "浅色";
    persistViewPrefs();
  });

  // 在线模式重新扫描
  if (IS_LIVE_SERVER) {
    const rescanBtn = document.getElementById("btnRescan");
    rescanBtn.style.display = "inline-flex";
    rescanBtn.addEventListener("click", async () => {
      const resp = await fetch("/api/graph");
      const fresh = await resp.json();
      initFromGraph(fresh);
      showToast("已重新扫描源码 (" + fresh.generatedAt + ")");
    });
  }

  // 搜索与快捷键
  els.globalSearch.addEventListener("input", e => handleGlobalSearch(e.target.value));
  els.globalSearch.addEventListener("focus", () => {
    if (els.globalSearch.value.trim()) handleGlobalSearch(els.globalSearch.value);
  });
  document.addEventListener("click", e => {
    if (!e.target.closest(".search-wrap") && !e.target.closest("#searchResults")) {
      els.searchResults.classList.remove("open");
    }
  });
  document.getElementById("modalClose").addEventListener("click", () => els.modalBackdrop.classList.remove("open"));
  els.modalBackdrop.addEventListener("click", e => {
    if (e.target === els.modalBackdrop) els.modalBackdrop.classList.remove("open");
  });
  window.addEventListener("keydown", e => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "s") {
      e.preventDefault();
      saveAllToDisk();
      return;
    }
    if (e.target && (e.target.tagName === "INPUT" || e.target.tagName === "TEXTAREA")) {
      if (e.key === "Escape") e.target.blur();
      return;
    }
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "k") {
      e.preventDefault();
      els.globalSearch.focus();
      els.globalSearch.select();
    } else if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z") {
      e.preventDefault();
      undoLayout();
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
  state.visibility = {};
  if (graphData.savedVisibility && typeof graphData.savedVisibility === "object") {
    Object.keys(graphData.savedVisibility).forEach(k => {
      if (graphData.savedVisibility[k]) state.visibility[k] = true;
    });
  }
  loadViewPrefs();
  initDefaultTreeExpanded(state.graph.fileTree || []);
  syncViewPrefsUI();
  loadLocalOverrides();
  state.nodeMap = new Map(state.graph.nodes.map(n => [n.id, n]));
  // 清理已不存在的旧节点勾选 ID, 确保重新打开时直接画出有效节点
  Object.keys(state.visibility).forEach(k => {
    const node = state.nodeMap.get(k);
    if (!node || node.isExternal) delete state.visibility[k];
  });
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
    state.pan = { x: 40, y: 30, scale: 0.9 };
    updateWorldTransform();
  }
  const hasSaved = state.graph.savedLayout && Object.keys(state.graph.savedLayout).length > 0;
  if (IS_LIVE_SERVER) {
    setSaveStatus(hasSaved ? "实时模式 · 已直连 Docs/Architecture ✓" : "实时模式 · Ctrl+S 直写硬盘");
  } else {
    setSaveStatus(hasSaved ? "离线模式 · 用 OpenArchitectureBoard.bat 免选路径" : "离线模式 · 用 OpenArchitectureBoard.bat 免选路径");
  }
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
    html = render_html(graph, is_live_server=False)
    write_utf8(OUTPUT_HTML_PATH, html)
    return OUTPUT_HTML_PATH


# ---------------------------------------------------------------- 可选本地服务 (--serve)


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

    def _send_json(self, obj: dict, status: int = HTTPStatus.OK) -> None:
        raw = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(raw)))
        self.end_headers()
        self.wfile.write(raw)

    def do_GET(self):
        route = urllib.parse.urlsplit(self.path).path
        if route in ("/", "/index.html"):
            graph = build_graph_data()
            raw = render_html(graph, is_live_server=True).encode("utf-8")
            self.send_response(HTTPStatus.OK)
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
        if route == "/api/layout":
            self._send_json(
                {
                    "ok": True,
                    "exists": PROTO_LAYOUT_PATH.exists(),
                    "path": PROTO_LAYOUT_PATH.relative_to(REPO_DIR).as_posix(),
                    "layout": read_json_file(PROTO_LAYOUT_PATH),
                }
            )
            return
        if route == "/api/visibility":
            self._send_json(
                {
                    "ok": True,
                    "exists": PROTO_VISIBILITY_PATH.exists(),
                    "path": PROTO_VISIBILITY_PATH.relative_to(REPO_DIR).as_posix(),
                    "visibility": read_json_file(PROTO_VISIBILITY_PATH),
                }
            )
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
        elif self.path == "/api/save_all":
            layout_data = data.get("layout")
            vis_data = data.get("visibility")
            yaml_text = data.get("permissionsYaml")
            perms_map = data.get("permissions")
            saved_perm = False
            if isinstance(yaml_text, str) and write_proto_permissions_yaml(yaml_text):
                saved_perm = True
            elif isinstance(perms_map, dict):
                cleaned_perms = {
                    str(k): str(v)
                    for k, v in perms_map.items()
                    if str(v) in ("NO", "ASK", "YES")
                }
                if cleaned_perms:
                    write_proto_permissions(cleaned_perms)
                    saved_perm = True
            if isinstance(layout_data, dict) and saved_perm:
                write_json_file(PROTO_LAYOUT_PATH, layout_data)
                if isinstance(vis_data, dict):
                    cleaned_vis = {str(k): True for k, v in vis_data.items() if v}
                    write_json_file(PROTO_VISIBILITY_PATH, cleaned_vis)
                self._send_json({"ok": True})
                return
        elif self.path == "/api/layout":
            if isinstance(data, dict):
                write_json_file(PROTO_LAYOUT_PATH, data)
                self._send_json({"ok": True})
                return
        elif self.path == "/api/note":
            node_id = str(data.get("id", ""))
            note = str(data.get("note", ""))
            if node_id:
                notes = read_json_file(PROTO_NOTES_PATH)
                notes[node_id] = note
                write_json_file(PROTO_NOTES_PATH, notes)
                self._send_json({"ok": True})
                return
        elif self.path == "/api/visibility":
            if isinstance(data, dict):
                cleaned = {str(k): True for k, v in data.items() if v}
                write_json_file(PROTO_VISIBILITY_PATH, cleaned)
                self._send_json({"ok": True})
                return
        self.send_error(HTTPStatus.BAD_REQUEST)


def main() -> int:
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except (AttributeError, ValueError):
        pass

    parser = argparse.ArgumentParser(description="CleanSoftTissue interactive architecture board prototype")
    parser.add_argument("--serve", action="store_true", help="start local web server for live rescan and editing")
    parser.add_argument("--port", type=int, default=8765, help="local server port")
    parser.add_argument("--no-open", action="store_true", help="do not open browser automatically")
    args = parser.parse_args()

    graph = build_graph_data()
    out_path = write_standalone_html(graph)
    real_nodes = [n for n in graph["nodes"] if not n["isExternal"]]
    print(
        "GENERATED %s | nodes=%d external=%d edges=%d mutual=%d"
        % (
            out_path.relative_to(REPO_DIR).as_posix(),
            len(real_nodes),
            len(graph["nodes"]) - len(real_nodes),
            len(graph["edges"]),
            len(graph["mutualPairs"]),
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
