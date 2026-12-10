--UserWidget/XunDao/WBP_XunDaoMonsterDetail.lua - 查怪浮窗：名称、描述、技能与实时状态
local M = UnLua.Class()
local Shared = require "UserWidget.XunDao.shared"

function M:Construct()
    Shared.BindModalClose(self, "Btn_CloseDetail", "XunDaoMonsterDetail")
end

function M:Destruct()
end

return M
