---
id: r-336d7fdc
tag: 代码.C++规范.日志
title: 日志只用项目封装的 print/print_dev，正文纯 ASCII 英文
createdAt: 2026-12-11T06:40:56.000Z
updatedAt: 2026-12-11T06:40:56.000Z
enabled: true
---

## 适用场景
在 `Game/Source` 新增或修改日志输出时，包括 C++ 的 `print`／`print_dev` 调用与供 Lua 调用的日志出口。适用于关键排障日志与高频调试日志的取舍。"日志正文"指打印给开发者看的文本，与中文注释（见注释规则）适用场景不同。

## 正例
- 只用 `Base/Support/Log/CleanSoftTissueLog.h` 暴露的 `print`／`print_dev`，不直接用 `UE_LOG`。
- 正文纯 ASCII 英文，开头手写 `类名::函数名`，如 `print(UI, Display, TEXT("UCleanSoftTissueUISubsystem::ShowUI created key=%s"), *Key)`。
- `Flow` 取 `Core/User/Battle/UI/GM/Scenario/Animation` 中与场景相符者；`Level` 按 `Display/Warning/Error/Fatal` 选取，不滥用 `Error`。
- Shipping/Test 也必须看到的关键错误用 `print`；仅开发期排查的高频日志用 `print_dev`（该宏在 Debug/Development/Editor 生效，其余编译为空，已核对宏定义）。
- 传给格式化重载的额外参数用可打印简单类型，`FString` 传 `*FString`。

## 反例
- 使用 `UE_LOG` 或其他直接日志宏，或自建日志出口。
- 正文写中文或全角标点，如 `TEXT("战斗开始")`。
- 用 `print_dev` 记录 Shipping 必须可见的关键错误，或在 Shipping 依赖其输出做判断。
- 正文不写 `类名::函数名` 前缀，多个模块日志混在一起难以定位。
- 把 `FString` 直接当格式化参数传入（应传 `*FString`）。

## 检查清单
- 无 `UE_LOG`，日志均来自 `CleanSoftTissueLog.h` 的 `print`／`print_dev`。
- 正文为 ASCII 英文且以 `类名::函数名` 开头。
- `Flow`／`Level` 与场景匹配，未滥用 `Error`／`Fatal`。
- 按构建目标正确选择：Shipping 关键信息用 `print`。
- 格式化参数为简单类型，`FString` 已解引用。
