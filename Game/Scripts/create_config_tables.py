# -*- coding: utf-8 -*-
"""创建/刷新 CleanSoftTissue 配置表(DT_Skill / DT_Monster)并导入 CSV.
通过 UnrealMCP 的 execute_python(file=...) 调用.
"""
import unreal


def ensure_table(asset_name, py_struct_name, csv_file_name):
    asset_path = "/Game/Data/Test/" + asset_name
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        table = unreal.load_asset(asset_path)
        unreal.log("[ConfigTables] %s already exists, refilling." % asset_name)
    else:
        row_struct = getattr(unreal, py_struct_name).static_struct()
        if row_struct is None:
            unreal.log_error("[ConfigTables] Row struct not found: " + py_struct_name)
            return
        factory = unreal.DataTableFactory()
        factory.struct = row_struct
        table = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            asset_name, "/Game/Data/Test", unreal.DataTable, factory)
        if table is None:
            unreal.log_error("[ConfigTables] Failed to create " + asset_name)
            return
        unreal.log("[ConfigTables] Created " + asset_name)

    csv_path = unreal.Paths.project_dir() + "Config/Csv/" + csv_file_name
    with open(csv_path, "r", encoding="utf-8") as f:
        csv_text = f.read()

    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, csv_text)
    unreal.EditorAssetLibrary.save_loaded_asset(table, only_if_is_dirty=False)
    unreal.log("[ConfigTables] %s fill_csv=%s" % (asset_name, ok))


ensure_table("DT_Skill", "SkillConfigRow", "DT_Skill_Import.csv")
ensure_table("DT_Monster", "MonsterConfigRow", "DT_Monster_Import.csv")
unreal.log("[ConfigTables] DONE")
