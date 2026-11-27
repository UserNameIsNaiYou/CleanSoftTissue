# -*- coding: utf-8 -*-
"""通过 MCP 往 WBP_BattleMain 追加属性键盘输入区:
每队 4 个 EditableTextBox(攻/防/血/速, Ed_Stat_Tx_Atk/Def/Hp/Spd)+ 1 个应用按钮(Btn_Apply_Tx).
幂等: 按名存在即跳过. 不清树."""
import unreal

LOG = "[MCP_StatInput]"
wbp = unreal.load_object(None, "/Game/UserWidget/Test/WBP_BattleMain.WBP_BattleMain")
if not wbp:
    print("NO_WBP")
    raise SystemExit
tree = unreal.MCPWidgetHelpers.get_widget_tree(wbp)
root = unreal.MCPWidgetHelpers.get_tree_root(tree)

existing = set()
if isinstance(root, unreal.PanelWidget):
    for i in range(root.get_children_count()):
        existing.add(root.get_child_at(i).get_name())

def v2(x, y):
    return unreal.Vector2D(x, y)

def mk(cls, name, pos, size, z=2):
    if name in existing:
        print("SKIP %s (exists)" % name)
        return None, None
    w = unreal.new_object(cls, tree, name)
    slot = unreal.MCPWidgetHelpers.add_child_to_panel(root, w)
    slot.set_anchors(unreal.Anchors(minimum=v2(0, 0), maximum=v2(0, 0)))
    slot.set_position(v2(*pos))
    slot.set_size(v2(*size))
    slot.set_z_order(z)
    return w, slot

FIELDS = [("Atk", u"攻"), ("Def", u"防"), ("Hp", u"血"), ("Spd", u"速")]
BASE_X = {0: 260, 1: 1140}
for team in (0, 1):
    x = BASE_X[team]
    for fld, hint in FIELDS:
        box, _ = mk(unreal.EditableTextBox, "Ed_Stat_T%d_%s" % (team, fld), (x, 478), (88, 34))
        if box:
            def _hint(b=box, h=hint):
                b.set_editor_property("hint_text", unreal.Text(h))
            try:
                _hint()
            except Exception as e:
                print("WARN hint: %s" % e)
        x += 96
    btn, _ = mk(unreal.Button, "Btn_Apply_T%d" % team, (x, 478), (134, 34))
    if btn:
        tb = unreal.new_object(unreal.TextBlock, tree, "Txt_Btn_Apply_T%d" % team)
        tb.set_editor_property("text", unreal.Text(u"应用属性"))
        try:
            f = tb.get_editor_property("font")
            f.size = 14
            tb.set_editor_property("font", f)
        except Exception:
            pass
        unreal.MCPWidgetHelpers.add_child_to_panel(btn, tb)

ok = unreal.MCPWidgetHelpers.compile_widget_blueprint(wbp)
print("COMPILE:", ok)
print("SAVE:", unreal.EditorAssetLibrary.save_loaded_asset(wbp, False))
print("STAT_INPUT_DONE")
