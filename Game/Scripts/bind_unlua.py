# -*- coding: utf-8 -*-
"""[已退役]WBP 的 UnLua 绑定不再需要本脚本.

DefaultUnLuaEditor.ini 已设置 ModuleLocatorClass=/Script/UnLua.LuaModuleLocator_ByPackage:
UnLua 按 BP 包路径自动推导模块名(/Game/UserWidget/Test/WBP_BattleHUD
-> UserWidget.Test.WBP_BattleHUD -> Source/CleanSoftTissue/Lua/UserWidget/Test/WBP_BattleHUD.lua).
BP 挪目录后只需同步挪 Lua 文件, 无需任何绑定操作.

本文件保留仅作历史参考, 请勿运行-它会改写蓝图的 GetModuleName 覆写,
与 ByPackage 定位器并存虽无害, 但模块名字符串会与新约定不一致.
新增/调整 UI 绑定时直接在 Source/CleanSoftTissue/Lua/UserWidget/<域>/ 建同名 .lua 即可.
"""
raise SystemExit("bind_unlua.py 已退役: UnLua 已切换 ByPackage 自动定位, 见文件头说明.")
