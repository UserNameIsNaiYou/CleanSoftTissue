#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Convert Spine 3.8.99 binary (.bin/.skel) + .atlas + .png into Spine 4.3 JSON ready for UE SpinePlugin."""

from __future__ import annotations

import argparse
import json
import shutil
import struct
import sys
from pathlib import Path


class Spine38BinaryReader:
    def __init__(self, data: bytes):
        self.data = data
        self.pos = 0
        self.strings: list[str | None] = []

    def read_byte(self) -> int:
        val = self.data[self.pos]
        self.pos += 1
        return val

    def read_sbyte(self) -> int:
        val = struct.unpack_from(">b", self.data, self.pos)[0]
        self.pos += 1
        return val

    def read_bool(self) -> bool:
        return self.read_byte() != 0

    def read_short(self) -> int:
        val = struct.unpack_from(">H", self.data, self.pos)[0]
        self.pos += 2
        return val

    def read_int(self) -> int:
        val = struct.unpack_from(">I", self.data, self.pos)[0]
        self.pos += 4
        return val

    def read_float(self) -> float:
        val = struct.unpack_from(">f", self.data, self.pos)[0]
        self.pos += 4
        return val

    def read_varint(self, optimize_positive: bool = True) -> int:
        byte_val = self.read_byte()
        result = byte_val & 0x7F
        if byte_val & 0x80:
            byte_val = self.read_byte()
            result |= (byte_val & 0x7F) << 7
            if byte_val & 0x80:
                byte_val = self.read_byte()
                result |= (byte_val & 0x7F) << 14
                if byte_val & 0x80:
                    byte_val = self.read_byte()
                    result |= (byte_val & 0x7F) << 21
                    if byte_val & 0x80:
                        byte_val = self.read_byte()
                        result |= (byte_val & 0x7F) << 28
        if not optimize_positive:
            result = (result >> 1) ^ -(result & 1)
        return result

    def read_signed_varint_positive_opt(self) -> int:
        val = self.read_varint(True)
        return val - 0x100000000 if val >= 0x80000000 else val

    def read_string(self) -> str | None:
        count = self.read_varint(True)
        if count == 0:
            return None
        if count == 1:
            return ""
        raw = self.data[self.pos : self.pos + count - 1]
        self.pos += count - 1
        return raw.decode("utf-8")

    def read_string_ref(self) -> str | None:
        index = self.read_varint(True)
        return None if index == 0 else self.strings[index - 1]

    def read_float_array(self, count: int) -> list[float]:
        return [self.read_float() for _ in range(count)]

    def read_short_array(self) -> list[int]:
        count = self.read_varint(True)
        return [self.read_short() for _ in range(count)]

    def read_vertices(self, vertex_count: int) -> list[float | int]:
        if not self.read_bool():
            return self.read_float_array(vertex_count << 1)
        verts: list[float | int] = []
        for _ in range(vertex_count):
            bone_count = self.read_varint(True)
            verts.append(bone_count)
            for _ in range(bone_count):
                verts.append(self.read_varint(True))
                verts.append(self.read_float())
                verts.append(self.read_float())
                verts.append(self.read_float())
        return verts

    def read_curve(self):
        curve_type = self.read_byte()
        if curve_type == 0:
            return None
        if curve_type == 1:
            return "stepped"
        if curve_type == 2:
            return (self.read_float(), self.read_float(), self.read_float(), self.read_float())
        raise ValueError(f"Unknown curve type {curve_type} at byte offset {self.pos}")


def rgba_hex(val: int) -> str:
    return f"{val:08x}"


def rgb_hex(val: int) -> str:
    return f"{(val >> 8) & 0xFFFFFF:06x}"


def rgba_floats(val: int) -> tuple[float, float, float, float]:
    return (
        ((val >> 24) & 0xFF) / 255.0,
        ((val >> 16) & 0xFF) / 255.0,
        ((val >> 8) & 0xFF) / 255.0,
        (val & 0xFF) / 255.0,
    )


def rgb_floats(val: int) -> tuple[float, float, float]:
    return (
        ((val >> 24) & 0xFF) / 255.0,
        ((val >> 16) & 0xFF) / 255.0,
        ((val >> 8) & 0xFF) / 255.0,
    )


def convert_bezier(curve, time1: float, time2: float, value_pairs: list[tuple[float, float]]):
    if curve is None:
        return None
    if curve == "stepped":
        return "stepped"
    cx1, cy1, cx2, cy2 = curve
    delta_t = time2 - time1
    out: list[float] = []
    for val1, val2 in value_pairs:
        delta_v = val2 - val1
        out.extend([
            round(time1 + cx1 * delta_t, 6),
            round(val1 + cy1 * delta_v, 6),
            round(time1 + cx2 * delta_t, 6),
            round(val1 + cy2 * delta_v, 6),
        ])
    return out


TRANSFORM_MODES = ["normal", "onlyTranslation", "noRotationOrReflection", "noScale", "noScaleOrReflection"]
BLEND_MODES = ["normal", "additive", "multiply", "screen"]
POS_MODES = ["fixed", "percent"]
SPACING_MODES = ["length", "fixed", "percent"]
ROTATE_MODES = ["tangent", "chain", "chainScale"]


def convert_spine38_bin_to_43_dict(bin_path: Path) -> dict:
    data = bin_path.read_bytes()
    reader = Spine38BinaryReader(data)

    skeleton_hash = reader.read_string() or ""
    _source_version = reader.read_string() or ""
    pos_x = reader.read_float()
    pos_y = reader.read_float()
    width = reader.read_float()
    height = reader.read_float()
    nonessential = reader.read_bool()
    fps = 30.0
    images_path = ""
    audio_path = ""
    if nonessential:
        fps = reader.read_float()
        images_path = reader.read_string() or ""
        audio_path = reader.read_string() or ""

    string_count = reader.read_varint(True)
    reader.strings = [reader.read_string() for _ in range(string_count)]

    bone_count = reader.read_varint(True)
    bones = []
    bone_names: list[str] = []
    for index in range(bone_count):
        name = reader.read_string() or ""
        bone_names.append(name)
        bone_entry: dict = {"name": name}
        if index > 0:
            parent_index = reader.read_varint(True)
            bone_entry["parent"] = bone_names[parent_index]
        rotation = reader.read_float()
        bx = reader.read_float()
        by = reader.read_float()
        scale_x = reader.read_float()
        scale_y = reader.read_float()
        shear_x = reader.read_float()
        shear_y = reader.read_float()
        length = reader.read_float()
        inherit_mode = TRANSFORM_MODES[reader.read_varint(True)]
        skin_required = reader.read_bool()
        if nonessential:
            color = reader.read_int()
            if color != 0x9B9B9BFF:
                bone_entry["color"] = rgba_hex(color)
        if length != 0:
            bone_entry["length"] = round(length, 5)
        if bx != 0:
            bone_entry["x"] = round(bx, 5)
        if by != 0:
            bone_entry["y"] = round(by, 5)
        if rotation != 0:
            bone_entry["rotation"] = round(rotation, 5)
        if scale_x != 1:
            bone_entry["scaleX"] = round(scale_x, 5)
        if scale_y != 1:
            bone_entry["scaleY"] = round(scale_y, 5)
        if shear_x != 0:
            bone_entry["shearX"] = round(shear_x, 5)
        if shear_y != 0:
            bone_entry["shearY"] = round(shear_y, 5)
        if inherit_mode != "normal":
            bone_entry["inherit"] = inherit_mode
        if skin_required:
            bone_entry["skin"] = True
        bones.append(bone_entry)

    slot_count = reader.read_varint(True)
    slots = []
    slot_names: list[str] = []
    for _ in range(slot_count):
        name = reader.read_string() or ""
        slot_names.append(name)
        bone_index = reader.read_varint(True)
        color = reader.read_int()
        dark = reader.read_int()
        attachment_name = reader.read_string_ref()
        blend = BLEND_MODES[reader.read_varint(True)]
        slot_entry: dict = {"name": name, "bone": bone_names[bone_index]}
        if color != 0xFFFFFFFF:
            slot_entry["color"] = rgba_hex(color)
        if dark != 0xFFFFFFFF:
            slot_entry["dark"] = rgb_hex(dark)
        if attachment_name is not None:
            slot_entry["attachment"] = attachment_name
        if blend != "normal":
            slot_entry["blend"] = blend
        slots.append(slot_entry)

    constraints_with_order: list[tuple[int, dict]] = []

    ik_count = reader.read_varint(True)
    ik_names: list[str] = []
    for _ in range(ik_count):
        name = reader.read_string() or ""
        ik_names.append(name)
        order = reader.read_varint(True)
        skin_required = reader.read_bool()
        cb_count = reader.read_varint(True)
        cbones = [bone_names[reader.read_varint(True)] for _ in range(cb_count)]
        target = bone_names[reader.read_varint(True)]
        mix = reader.read_float()
        softness = reader.read_float()
        bend_dir = reader.read_sbyte()
        compress = reader.read_bool()
        stretch = reader.read_bool()
        _uniform = reader.read_bool()
        constraint: dict = {"name": name, "type": "ik", "bones": cbones, "target": target}
        if skin_required:
            constraint["skin"] = True
        if mix != 1:
            constraint["mix"] = round(mix, 5)
        if softness != 0:
            constraint["softness"] = round(softness, 5)
        if bend_dir < 0:
            constraint["bendPositive"] = False
        if compress:
            constraint["compress"] = True
        if stretch:
            constraint["stretch"] = True
        constraints_with_order.append((order, constraint))

    tr_count = reader.read_varint(True)
    tr_names: list[str] = []
    for _ in range(tr_count):
        name = reader.read_string() or ""
        tr_names.append(name)
        order = reader.read_varint(True)
        skin_required = reader.read_bool()
        cb_count = reader.read_varint(True)
        cbones = [bone_names[reader.read_varint(True)] for _ in range(cb_count)]
        source_bone = bone_names[reader.read_varint(True)]
        is_local = reader.read_bool()
        is_relative = reader.read_bool()
        off_rot = reader.read_float()
        off_x = reader.read_float()
        off_y = reader.read_float()
        off_sx = reader.read_float()
        off_sy = reader.read_float()
        off_shy = reader.read_float()
        rot_mix = reader.read_float()
        trans_mix = reader.read_float()
        scale_mix = reader.read_float()
        shear_mix = reader.read_float()
        properties: dict = {}
        if rot_mix != 0:
            properties["rotate"] = {"to": {"rotate": {"scale": 1}}}
        if trans_mix != 0:
            properties["x"] = {"to": {"x": {"scale": 1}}}
            properties["y"] = {"to": {"y": {"scale": 1}}}
        if scale_mix != 0:
            properties["scaleX"] = {"to": {"scaleX": {"scale": 1}}}
            properties["scaleY"] = {"to": {"scaleY": {"scale": 1}}}
        if shear_mix != 0:
            properties["shearY"] = {"to": {"shearY": {"scale": 1}}}
        constraint = {
            "name": name,
            "type": "transform",
            "bones": cbones,
            "source": source_bone,
            "properties": properties,
            "mixRotate": round(rot_mix, 5),
            "mixX": round(trans_mix, 5),
            "mixY": round(trans_mix, 5),
            "mixScaleX": round(scale_mix, 5),
            "mixScaleY": round(scale_mix, 5),
            "mixShearY": round(shear_mix, 5),
        }
        if skin_required:
            constraint["skin"] = True
        if is_local:
            constraint["localSource"] = True
            constraint["localTarget"] = True
        if is_relative:
            constraint["additive"] = True
        if off_rot != 0:
            constraint["rotation"] = round(off_rot, 5)
        if off_x != 0:
            constraint["x"] = round(off_x, 5)
        if off_y != 0:
            constraint["y"] = round(off_y, 5)
        if off_sx != 0:
            constraint["scaleX"] = round(off_sx, 5)
        if off_sy != 0:
            constraint["scaleY"] = round(off_sy, 5)
        if off_shy != 0:
            constraint["shearY"] = round(off_shy, 5)
        constraints_with_order.append((order, constraint))

    path_count = reader.read_varint(True)
    path_names: list[str] = []
    for _ in range(path_count):
        name = reader.read_string() or ""
        path_names.append(name)
        order = reader.read_varint(True)
        skin_required = reader.read_bool()
        cb_count = reader.read_varint(True)
        cbones = [bone_names[reader.read_varint(True)] for _ in range(cb_count)]
        slot = slot_names[reader.read_varint(True)]
        pos_mode = POS_MODES[reader.read_varint(True)]
        spacing_mode = SPACING_MODES[reader.read_varint(True)]
        rotate_mode = ROTATE_MODES[reader.read_varint(True)]
        off_rot = reader.read_float()
        position = reader.read_float()
        spacing = reader.read_float()
        rot_mix = reader.read_float()
        trans_mix = reader.read_float()
        constraint = {
            "name": name,
            "type": "path",
            "bones": cbones,
            "slot": slot,
            "positionMode": pos_mode,
            "spacingMode": spacing_mode,
            "rotateMode": rotate_mode,
            "rotation": round(off_rot, 5),
            "position": round(position, 5),
            "spacing": round(spacing, 5),
            "mixRotate": round(rot_mix, 5),
            "mixX": round(trans_mix, 5),
            "mixY": round(trans_mix, 5),
        }
        if skin_required:
            constraint["skin"] = True
        constraints_with_order.append((order, constraint))

    def read_attachment(placeholder: str) -> dict:
        att_name = reader.read_string_ref() or placeholder
        att_type = reader.read_byte()
        att: dict = {}
        if att_name != placeholder:
            att["name"] = att_name
        if att_type == 0:
            path = reader.read_string_ref()
            rot = reader.read_float()
            ax = reader.read_float()
            ay = reader.read_float()
            sx = reader.read_float()
            sy = reader.read_float()
            aw = reader.read_float()
            ah = reader.read_float()
            col = reader.read_int()
            if path and path != att_name:
                att["path"] = path
            if ax != 0:
                att["x"] = round(ax, 5)
            if ay != 0:
                att["y"] = round(ay, 5)
            if sx != 1:
                att["scaleX"] = round(sx, 5)
            if sy != 1:
                att["scaleY"] = round(sy, 5)
            if rot != 0:
                att["rotation"] = round(rot, 5)
            att["width"] = round(aw, 5)
            att["height"] = round(ah, 5)
            if col != 0xFFFFFFFF:
                att["color"] = rgba_hex(col)
        elif att_type == 1:
            att["type"] = "boundingbox"
            vc = reader.read_varint(True)
            att["vertexCount"] = vc
            att["vertices"] = [round(v, 5) for v in reader.read_vertices(vc)]
            if nonessential:
                col = reader.read_int()
                if col != 0xFFFFFFFF:
                    att["color"] = rgba_hex(col)
        elif att_type == 2:
            att["type"] = "mesh"
            path = reader.read_string_ref()
            col = reader.read_int()
            vc = reader.read_varint(True)
            uvs = [round(v, 6) for v in reader.read_float_array(vc << 1)]
            tris = reader.read_short_array()
            verts = [round(v, 5) for v in reader.read_vertices(vc)]
            hull = reader.read_varint(True)
            edges: list[int] = []
            aw = ah = 0.0
            if nonessential:
                edges = reader.read_short_array()
                aw = reader.read_float()
                ah = reader.read_float()
            if path and path != att_name:
                att["path"] = path
            if col != 0xFFFFFFFF:
                att["color"] = rgba_hex(col)
            att["uvs"] = uvs
            att["triangles"] = tris
            att["vertices"] = verts
            if hull:
                att["hull"] = hull
            if edges:
                att["edges"] = edges
            if aw:
                att["width"] = round(aw, 5)
            if ah:
                att["height"] = round(ah, 5)
        elif att_type == 3:
            att["type"] = "linkedmesh"
            path = reader.read_string_ref()
            col = reader.read_int()
            skin_name = reader.read_string_ref()
            parent = reader.read_string_ref()
            inherit_deform = reader.read_bool()
            aw = ah = 0.0
            if nonessential:
                aw = reader.read_float()
                ah = reader.read_float()
            if path and path != att_name:
                att["path"] = path
            if col != 0xFFFFFFFF:
                att["color"] = rgba_hex(col)
            if skin_name:
                att["skin"] = skin_name
            att["source"] = parent
            if not inherit_deform:
                att["timelines"] = False
            if aw:
                att["width"] = round(aw, 5)
            if ah:
                att["height"] = round(ah, 5)
        elif att_type == 4:
            att["type"] = "path"
            closed = reader.read_bool()
            const_speed = reader.read_bool()
            vc = reader.read_varint(True)
            verts = [round(v, 5) for v in reader.read_vertices(vc)]
            lengths = [round(v, 5) for v in reader.read_float_array(vc // 3)]
            if nonessential:
                col = reader.read_int()
                if col != 0xFFFFFFFF:
                    att["color"] = rgba_hex(col)
            if closed:
                att["closed"] = True
            if not const_speed:
                att["constantSpeed"] = False
            att["vertexCount"] = vc
            att["vertices"] = verts
            att["lengths"] = lengths
        elif att_type == 5:
            att["type"] = "point"
            rot = reader.read_float()
            ax = reader.read_float()
            ay = reader.read_float()
            if nonessential:
                col = reader.read_int()
                if col != 0xFFFFFFFF:
                    att["color"] = rgba_hex(col)
            if ax != 0:
                att["x"] = round(ax, 5)
            if ay != 0:
                att["y"] = round(ay, 5)
            if rot != 0:
                att["rotation"] = round(rot, 5)
        elif att_type == 6:
            att["type"] = "clipping"
            end_slot = reader.read_varint(True)
            vc = reader.read_varint(True)
            verts = [round(v, 5) for v in reader.read_vertices(vc)]
            if nonessential:
                col = reader.read_int()
                if col != 0xFFFFFFFF:
                    att["color"] = rgba_hex(col)
            att["end"] = slot_names[end_slot]
            att["vertexCount"] = vc
            att["vertices"] = verts
        else:
            raise ValueError(f"Unknown attachment type {att_type}")
        return att

    def read_skin(is_default: bool) -> dict | None:
        skin: dict = {}
        if is_default:
            sc_count = reader.read_varint(True)
            if sc_count == 0:
                return None
            skin["name"] = "default"
        else:
            skin["name"] = reader.read_string_ref()
            bc = reader.read_varint(True)
            if bc:
                skin["bones"] = [bone_names[reader.read_varint(True)] for _ in range(bc)]
            ikc = reader.read_varint(True)
            if ikc:
                skin["ik"] = [ik_names[reader.read_varint(True)] for _ in range(ikc)]
            trc = reader.read_varint(True)
            if trc:
                skin["transform"] = [tr_names[reader.read_varint(True)] for _ in range(trc)]
            pc = reader.read_varint(True)
            if pc:
                skin["path"] = [path_names[reader.read_varint(True)] for _ in range(pc)]
            sc_count = reader.read_varint(True)
        attachments: dict = {}
        for _ in range(sc_count):
            slot_index = reader.read_varint(True)
            sname = slot_names[slot_index]
            att_count = reader.read_varint(True)
            slot_atts: dict = {}
            for _ in range(att_count):
                key = reader.read_string_ref() or ""
                slot_atts[key] = read_attachment(key)
            attachments[sname] = slot_atts
        if attachments:
            skin["attachments"] = attachments
        return skin

    skins: list[dict] = []
    skin_names: list[str] = []
    default_skin = read_skin(True)
    if default_skin is not None:
        skins.append(default_skin)
        skin_names.append("default")
    extra_skins = reader.read_varint(True)
    for _ in range(extra_skins):
        skin_entry = read_skin(False)
        assert skin_entry is not None
        skins.append(skin_entry)
        skin_names.append(skin_entry["name"])

    event_count = reader.read_varint(True)
    events: dict = {}
    event_names: list[str] = []
    event_has_audio: dict[str, bool] = {}
    for _ in range(event_count):
        ename = reader.read_string_ref() or ""
        event_names.append(ename)
        iv = reader.read_varint(False)
        fv = reader.read_float()
        sv = reader.read_string() or ""
        ap = reader.read_string() or ""
        ev: dict = {}
        if iv != 0:
            ev["int"] = iv
        if fv != 0:
            ev["float"] = round(fv, 5)
        if sv:
            ev["string"] = sv
        event_has_audio[ename] = bool(ap)
        if ap:
            ev["audio"] = ap
            vol = reader.read_float()
            bal = reader.read_float()
            if vol != 1:
                ev["volume"] = round(vol, 5)
            if bal != 0:
                ev["balance"] = round(bal, 5)
        events[ename] = ev

    anim_count = reader.read_varint(True)
    animations: dict = {}
    for _ in range(anim_count):
        aname = reader.read_string() or ""
        anim: dict = {}

        slot_tl_count = reader.read_varint(True)
        if slot_tl_count:
            anim_slots: dict = {}
            for _ in range(slot_tl_count):
                sidx = reader.read_varint(True)
                sname = slot_names[sidx]
                tl_count = reader.read_varint(True)
                stl: dict = {}
                for _ in range(tl_count):
                    ttype = reader.read_byte()
                    fc = reader.read_varint(True)
                    if ttype == 0:
                        keys = []
                        for _ in range(fc):
                            t = reader.read_float()
                            nm = reader.read_string_ref()
                            key_entry: dict = {"time": round(t, 5)}
                            if nm is not None:
                                key_entry["name"] = nm
                            keys.append(key_entry)
                        stl["attachment"] = keys
                    elif ttype == 1:
                        raw_keys = []
                        for fi in range(fc):
                            t = reader.read_float()
                            col = reader.read_int()
                            curve = reader.read_curve() if fi < fc - 1 else None
                            raw_keys.append((t, col, curve))
                        keys = []
                        for fi, (t, col, curve) in enumerate(raw_keys):
                            key_entry = {"time": round(t, 5), "color": rgba_hex(col)}
                            if curve is not None and fi < fc - 1:
                                t2, col2, _ = raw_keys[fi + 1]
                                key_entry["curve"] = convert_bezier(curve, t, t2, list(zip(rgba_floats(col), rgba_floats(col2))))
                            keys.append(key_entry)
                        stl["rgba"] = keys
                    elif ttype == 2:
                        raw_keys = []
                        for fi in range(fc):
                            t = reader.read_float()
                            light = reader.read_int()
                            dark = reader.read_int()
                            curve = reader.read_curve() if fi < fc - 1 else None
                            raw_keys.append((t, light, dark, curve))
                        keys = []
                        for fi, (t, light, dark, curve) in enumerate(raw_keys):
                            key_entry = {"time": round(t, 5), "light": rgba_hex(light), "dark": rgb_hex(dark)}
                            if curve is not None and fi < fc - 1:
                                t2, light2, dark2, _ = raw_keys[fi + 1]
                                c1 = rgba_floats(light) + rgb_floats(dark)
                                c2 = rgba_floats(light2) + rgb_floats(dark2)
                                key_entry["curve"] = convert_bezier(curve, t, t2, list(zip(c1, c2)))
                            keys.append(key_entry)
                        stl["rgba2"] = keys
                    else:
                        raise ValueError(f"Unknown slot timeline type {ttype}")
                anim_slots[sname] = stl
            anim["slots"] = anim_slots

        bone_tl_count = reader.read_varint(True)
        if bone_tl_count:
            anim_bones: dict = {}
            for _ in range(bone_tl_count):
                bidx = reader.read_varint(True)
                bname = bone_names[bidx]
                tl_count = reader.read_varint(True)
                btl: dict = {}
                for _ in range(tl_count):
                    ttype = reader.read_byte()
                    fc = reader.read_varint(True)
                    if ttype == 0:
                        raw_keys = []
                        for fi in range(fc):
                            t = reader.read_float()
                            ang = reader.read_float()
                            curve = reader.read_curve() if fi < fc - 1 else None
                            raw_keys.append((t, ang, curve))
                        keys = []
                        for fi, (t, ang, curve) in enumerate(raw_keys):
                            key_entry = {"time": round(t, 5), "value": round(ang, 5)}
                            if curve is not None and fi < fc - 1:
                                t2, ang2, _ = raw_keys[fi + 1]
                                key_entry["curve"] = convert_bezier(curve, t, t2, [(ang, ang2)])
                            keys.append(key_entry)
                        btl["rotate"] = keys
                    elif ttype in (1, 2, 3):
                        tname = {1: "translate", 2: "scale", 3: "shear"}[ttype]
                        raw_keys = []
                        for fi in range(fc):
                            t = reader.read_float()
                            vx = reader.read_float()
                            vy = reader.read_float()
                            curve = reader.read_curve() if fi < fc - 1 else None
                            raw_keys.append((t, vx, vy, curve))
                        keys = []
                        for fi, (t, vx, vy, curve) in enumerate(raw_keys):
                            key_entry = {"time": round(t, 5), "x": round(vx, 5), "y": round(vy, 5)}
                            if curve is not None and fi < fc - 1:
                                t2, vx2, vy2, _ = raw_keys[fi + 1]
                                key_entry["curve"] = convert_bezier(curve, t, t2, [(vx, vx2), (vy, vy2)])
                            keys.append(key_entry)
                        btl[tname] = keys
                    else:
                        raise ValueError(f"Unknown bone timeline type {ttype}")
                anim_bones[bname] = btl
            anim["bones"] = anim_bones

        ik_tl_count = reader.read_varint(True)
        if ik_tl_count:
            anim_ik: dict = {}
            for _ in range(ik_tl_count):
                idx = reader.read_varint(True)
                fc = reader.read_varint(True)
                raw_keys = []
                for fi in range(fc):
                    t = reader.read_float()
                    mix = reader.read_float()
                    soft = reader.read_float()
                    bend = reader.read_sbyte()
                    comp = reader.read_bool()
                    stretch = reader.read_bool()
                    curve = reader.read_curve() if fi < fc - 1 else None
                    raw_keys.append((t, mix, soft, bend, comp, stretch, curve))
                keys = []
                for fi, (t, mix, soft, bend, comp, stretch, curve) in enumerate(raw_keys):
                    key_entry = {
                        "time": round(t, 5),
                        "mix": round(mix, 5),
                        "softness": round(soft, 5),
                        "bendPositive": bend > 0,
                        "compress": comp,
                        "stretch": stretch,
                    }
                    if curve is not None and fi < fc - 1:
                        t2, mix2, soft2, _, _, _, _ = raw_keys[fi + 1]
                        key_entry["curve"] = convert_bezier(curve, t, t2, [(mix, mix2), (soft, soft2)])
                    keys.append(key_entry)
                anim_ik[ik_names[idx]] = keys
            anim["ik"] = anim_ik

        tr_tl_count = reader.read_varint(True)
        if tr_tl_count:
            anim_tr: dict = {}
            for _ in range(tr_tl_count):
                idx = reader.read_varint(True)
                fc = reader.read_varint(True)
                raw_keys = []
                for fi in range(fc):
                    t = reader.read_float()
                    rm = reader.read_float()
                    tm = reader.read_float()
                    sm = reader.read_float()
                    shm = reader.read_float()
                    curve = reader.read_curve() if fi < fc - 1 else None
                    raw_keys.append((t, rm, tm, sm, shm, curve))
                keys = []
                for fi, (t, rm, tm, sm, shm, curve) in enumerate(raw_keys):
                    key_entry = {
                        "time": round(t, 5),
                        "mixRotate": round(rm, 5),
                        "mixX": round(tm, 5),
                        "mixY": round(tm, 5),
                        "mixScaleX": round(sm, 5),
                        "mixScaleY": round(sm, 5),
                        "mixShearY": round(shm, 5),
                    }
                    if curve is not None and fi < fc - 1:
                        t2, rm2, tm2, sm2, shm2, _ = raw_keys[fi + 1]
                        key_entry["curve"] = convert_bezier(
                            curve, t, t2,
                            [(rm, rm2), (tm, tm2), (tm, tm2), (sm, sm2), (sm, sm2), (shm, shm2)],
                        )
                    keys.append(key_entry)
                anim_tr[tr_names[idx]] = keys
            anim["transform"] = anim_tr

        path_tl_count = reader.read_varint(True)
        if path_tl_count:
            anim_path: dict = {}
            for _ in range(path_tl_count):
                idx = reader.read_varint(True)
                tl_count = reader.read_varint(True)
                ptl: dict = {}
                for _ in range(tl_count):
                    ttype = reader.read_byte()
                    fc = reader.read_varint(True)
                    if ttype in (0, 1):
                        tname = "position" if ttype == 0 else "spacing"
                        raw_keys = []
                        for fi in range(fc):
                            t = reader.read_float()
                            val = reader.read_float()
                            curve = reader.read_curve() if fi < fc - 1 else None
                            raw_keys.append((t, val, curve))
                        keys = []
                        for fi, (t, val, curve) in enumerate(raw_keys):
                            key_entry = {"time": round(t, 5), "value": round(val, 5)}
                            if curve is not None and fi < fc - 1:
                                t2, val2, _ = raw_keys[fi + 1]
                                key_entry["curve"] = convert_bezier(curve, t, t2, [(val, val2)])
                            keys.append(key_entry)
                        ptl[tname] = keys
                    elif ttype == 2:
                        raw_keys = []
                        for fi in range(fc):
                            t = reader.read_float()
                            rm = reader.read_float()
                            tm = reader.read_float()
                            curve = reader.read_curve() if fi < fc - 1 else None
                            raw_keys.append((t, rm, tm, curve))
                        keys = []
                        for fi, (t, rm, tm, curve) in enumerate(raw_keys):
                            key_entry = {"time": round(t, 5), "mixRotate": round(rm, 5), "mixX": round(tm, 5), "mixY": round(tm, 5)}
                            if curve is not None and fi < fc - 1:
                                t2, rm2, tm2, _ = raw_keys[fi + 1]
                                key_entry["curve"] = convert_bezier(curve, t, t2, [(rm, rm2), (tm, tm2), (tm, tm2)])
                            keys.append(key_entry)
                        ptl["mix"] = keys
                    else:
                        raise ValueError(f"Unknown path timeline type {ttype}")
                anim_path[path_names[idx]] = ptl
            anim["path"] = anim_path

        deform_tl_count = reader.read_varint(True)
        if deform_tl_count:
            anim_att: dict = {}
            for _ in range(deform_tl_count):
                sk_idx = reader.read_varint(True)
                sk_name = skin_names[sk_idx]
                sc2 = reader.read_varint(True)
                sk_map = anim_att.setdefault(sk_name, {})
                for _ in range(sc2):
                    sidx = reader.read_varint(True)
                    sname = slot_names[sidx]
                    ac2 = reader.read_varint(True)
                    sl_map = sk_map.setdefault(sname, {})
                    for _ in range(ac2):
                        att_name = reader.read_string_ref() or ""
                        fc = reader.read_varint(True)
                        raw_keys = []
                        for fi in range(fc):
                            t = reader.read_float()
                            end = reader.read_varint(True)
                            offset = 0
                            verts = None
                            if end != 0:
                                offset = reader.read_varint(True)
                                verts = [round(reader.read_float(), 5) for _ in range(end)]
                            curve = reader.read_curve() if fi < fc - 1 else None
                            raw_keys.append((t, offset, verts, curve))
                        keys = []
                        for fi, (t, offset, verts, curve) in enumerate(raw_keys):
                            key_entry: dict = {"time": round(t, 5)}
                            if verts is not None:
                                if offset:
                                    key_entry["offset"] = offset
                                key_entry["vertices"] = verts
                            if curve is not None and fi < fc - 1:
                                t2 = raw_keys[fi + 1][0]
                                key_entry["curve"] = convert_bezier(curve, t, t2, [(0.0, 1.0)])
                            keys.append(key_entry)
                        sl_map[att_name] = {"deform": keys}
            anim["attachments"] = anim_att

        draw_order_count = reader.read_varint(True)
        if draw_order_count:
            dkeys = []
            for _ in range(draw_order_count):
                t = reader.read_float()
                oc = reader.read_varint(True)
                offsets = []
                for _ in range(oc):
                    sidx = reader.read_varint(True)
                    off = reader.read_signed_varint_positive_opt()
                    offsets.append({"slot": slot_names[sidx], "offset": off})
                key_entry = {"time": round(t, 5)}
                if offsets:
                    key_entry["offsets"] = offsets
                dkeys.append(key_entry)
            anim["drawOrder"] = dkeys

        ev_tl_count = reader.read_varint(True)
        if ev_tl_count:
            ekeys = []
            for _ in range(ev_tl_count):
                t = reader.read_float()
                eidx = reader.read_varint(True)
                ename = event_names[eidx]
                iv = reader.read_varint(False)
                fv = reader.read_float()
                sv = reader.read_string() if reader.read_bool() else None
                key_entry = {"time": round(t, 5), "name": ename}
                if iv != 0:
                    key_entry["int"] = iv
                if fv != 0:
                    key_entry["float"] = round(fv, 5)
                if sv is not None:
                    key_entry["string"] = sv
                if event_has_audio.get(ename):
                    key_entry["volume"] = round(reader.read_float(), 5)
                    key_entry["balance"] = round(reader.read_float(), 5)
                ekeys.append(key_entry)
            anim["events"] = ekeys

        animations[aname] = anim

    if reader.pos != len(data):
        raise ValueError(f"Unconsumed bytes in {bin_path}: {reader.pos} != {len(data)}")

    result: dict = {
        "skeleton": {
            "hash": skeleton_hash,
            "spine": "4.3.00",
            "x": round(pos_x, 5),
            "y": round(pos_y, 5),
            "width": round(width, 5),
            "height": round(height, 5),
            "fps": round(fps, 5),
        },
        "bones": bones,
        "slots": slots,
        "skins": skins,
    }
    if images_path:
        result["skeleton"]["images"] = images_path
    if audio_path:
        result["skeleton"]["audio"] = audio_path
    if constraints_with_order:
        constraints_with_order.sort(key=lambda item: item[0])
        result["constraints"] = [c for _, c in constraints_with_order]
    if events:
        result["events"] = events
    if animations:
        result["animations"] = animations
    return result


# Standard slot name to candidate raw animation names, resolved in order.
# character and monster share the same chains; character keeps idle1~idle3 as a last resort
# because the legacy player_140501 sample only exports idle variants.
PROFILE_RULES: dict[str, dict[str, list[str]]] = {
    "character": {
        "idle": ["idle", "stand"],
        "attack": ["attack", "attack01", "attack02", "attack03", "attack04", "idle1"],
        "skill": ["skill", "attack02", "attack03", "attack04", "attack01", "attack", "idle2"],
        "hit": ["hit", "beAtk", "idle3"],
        "death": ["death", "dead", "die", "idle3"],
        "run": ["run", "move"],
    },
    "monster": {
        "idle": ["idle", "stand"],
        "attack": ["attack", "attack01", "attack02", "attack03", "attack04"],
        "skill": ["skill", "attack02", "attack03", "attack04", "attack01"],
        "hit": ["hit", "beAtk"],
        "death": ["death", "dead", "die"],
        "run": ["run", "move"],
    },
    "pet": {
        "idle": ["idle", "stand"],
        "skill": ["skill", "attack", "attack01", "attack02"],
        "run": ["run", "move"],
    },
    "effect": {
        "idle": ["idle", "idle1", "idle2", "idle3"],
    },
}

# Legacy idle variants may be reused by several slots, the old player sample has nothing else.
LEGACY_DUPLICATE_CANDIDATES = {"idle1", "idle2", "idle3"}

# Animation names that mark a hit frame inside a Spine skeleton event timeline.
SHOW_EVENT_NAME = "show"


def normalize_animations(animations: dict, profile: str, overrides: dict[str, str],
                         keep_unmapped: bool) -> tuple[dict, dict[str, str], list[str], list[str]]:
    """Rename raw animation keys to the six semantic slot names used by ECleanSoftTissueUnitAnimSlot."""
    visible = {name: data for name, data in animations.items() if not name.endswith("_NoBg")}
    if profile == "raw" and not overrides:
        return visible, {}, [], []

    rules = PROFILE_RULES.get(profile)
    if rules is None:
        raise ValueError(f"Unknown profile: {profile}")

    normalized: dict = {}
    mapping: dict[str, str] = {}
    used: set[str] = set()

    # Explicit overrides win and occupy their source name first.
    for slot, source_name in overrides.items():
        if slot not in rules:
            raise ValueError(f"Override slot {slot} is not valid for profile {profile}")
        if source_name not in visible:
            print(f"[WARN] override {slot}={source_name} not found in source animations")
            continue
        normalized[slot] = visible[source_name]
        mapping[slot] = source_name
        used.add(source_name)

    for slot, candidates in rules.items():
        if slot in normalized:
            continue
        for candidate in candidates:
            if candidate not in visible:
                continue
            if candidate in used and candidate not in LEGACY_DUPLICATE_CANDIDATES:
                continue
            normalized[slot] = visible[candidate]
            mapping[slot] = candidate
            used.add(candidate)
            break
        else:
            # A skeleton with a single strike animation reuses it for the skill slot.
            if slot == "skill" and mapping.get("attack"):
                attack_source = mapping["attack"]
                normalized[slot] = visible[attack_source]
                mapping[slot] = attack_source

    if keep_unmapped:
        for name, data in visible.items():
            if name not in used and name not in normalized:
                normalized[name] = data

    missing = [slot for slot in rules if slot not in normalized]
    no_show = [slot for slot in ("attack", "skill") if slot in normalized
               and not any(key.get("name") == SHOW_EVENT_NAME
                           for key in normalized[slot].get("events", []))]
    return normalized, mapping, missing, no_show


def parse_anim_map(text: str) -> dict[str, str]:
    """Parse --anim-map such as 'attack=attack03,skill=attack04' into a slot dictionary."""
    overrides: dict[str, str] = {}
    for item in text.split(","):
        item = item.strip()
        if not item:
            continue
        slot, _, source = item.partition("=")
        slot = slot.strip()
        source = source.strip()
        if not slot or not source:
            raise ValueError(f"Bad --anim-map item: {item}")
        overrides[slot] = source
    return overrides


def convert_spine_directory(source_dir: Path, output_dir: Path, asset_base_name: str,
                            profile: str = "raw", overrides: dict[str, str] | None = None,
                            keep_unmapped: bool = False) -> None:
    bin_path = source_dir / "skeleton.bin"
    atlas_path = source_dir / "skeleton.atlas"
    png_path = source_dir / "skeleton.png"
    if not (bin_path.exists() and atlas_path.exists() and png_path.exists()):
        raise FileNotFoundError(f"Missing skeleton.bin/atlas/png in {source_dir}")

    output_dir.mkdir(parents=True, exist_ok=True)
    skeleton_dict = convert_spine38_bin_to_43_dict(bin_path)

    raw_animations = skeleton_dict.get("animations", {})
    normalized, mapping, missing, no_show = normalize_animations(
        raw_animations, profile, overrides or {}, keep_unmapped)
    if normalized:
        skeleton_dict["animations"] = normalized
    else:
        skeleton_dict.pop("animations", None)

    out_json = output_dir / f"{asset_base_name}-data.json"
    out_atlas = output_dir / f"{asset_base_name}-atlas.atlas"
    out_png = output_dir / f"{asset_base_name}.png"

    with out_json.open("w", encoding="utf-8", newline="\n") as handle:
        json.dump(skeleton_dict, handle, ensure_ascii=False, separators=(",", ":"))

    atlas_text = atlas_path.read_text(encoding="utf-8-sig").replace("\r\n", "\n")
    updated_lines = []
    for line in atlas_text.split("\n"):
        if line.strip() == "skeleton.png":
            updated_lines.append(f"{asset_base_name}.png")
        else:
            updated_lines.append(line)
    with out_atlas.open("w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(updated_lines))

    shutil.copy2(png_path, out_png)
    anims = list(skeleton_dict.get("animations", {}).keys())
    print(f"CONVERTED {source_dir.name} -> {out_json.as_posix()} anims={anims}")
    if profile != "raw" or overrides:
        pairs = ", ".join(f"{source}->{slot}" for slot, source in mapping.items())
        print(f"NORMALIZED {asset_base_name} [{profile}]: {pairs} | missing={missing} | no_show={no_show}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Convert Spine 3.8.99 binary assets to Spine 4.3 JSON")
    parser.add_argument("--source", required=True, help="Source directory containing skeleton.bin/.atlas/.png")
    parser.add_argument("--out-dir", required=True, help="Output directory for converted Spine 4.3 files")
    parser.add_argument("--name", required=True, help="Base asset filename (e.g. player_140501)")
    parser.add_argument("--profile", choices=["raw", "character", "monster", "pet", "effect"], default="raw",
                        help="Animation normalization rule set, raw keeps source animation names")
    parser.add_argument("--anim-map", default="", help="Explicit slot overrides, e.g. attack=attack03,skill=attack04")
    parser.add_argument("--keep-unmapped", action="store_true",
                        help="Keep source animation names that were not mapped to a slot")
    args = parser.parse_args()
    convert_spine_directory(Path(args.source), Path(args.out_dir), args.name,
                            args.profile, parse_anim_map(args.anim_map), args.keep_unmapped)
    return 0


if __name__ == "__main__":
    sys.exit(main())
