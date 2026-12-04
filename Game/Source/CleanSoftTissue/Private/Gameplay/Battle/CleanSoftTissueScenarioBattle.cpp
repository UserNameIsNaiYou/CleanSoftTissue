#include "Gameplay/Battle/CleanSoftTissueScenarioBattle.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/World.h"

namespace
{
	const FName BattleHudUIKey(TEXT("hud")); //战斗HUD在UIList中的主键
}

//*******************************************************************生命周期*******************************************************************//
//构造战斗玩法入口与无Tick流程组件
ACleanSoftTissueScenarioBattle::ACleanSoftTissueScenarioBattle()
{
	BattleFlowComponent = CreateDefaultSubobject<UCleanSoftTissueBattleFlowComponent>(TEXT("BattleFlowComponent"));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

//进入战斗玩法
void ACleanSoftTissueScenarioBattle::OnEnter()
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnEnter Begin"));
	Super::OnEnter();
	if (BattleFlowComponent)
	{
		//确保2D正交舞台相机就绪并锁定视角
		BattleFlowComponent->InitializeStage();
		//绑定战斗结果
		BattleFlowComponent->OnBattleResultReturned.RemoveAll(this);
		BattleFlowComponent->OnBattleResultReturned.AddDynamic(this, &ACleanSoftTissueScenarioBattle::ReceiveBattleResult);
	}
	if (UWorld* World = GetWorld(); World && World->GetGameInstance())
	{
		ShowUI(BattleHudUIKey);
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnEnter End"));
}

//Tick
void ACleanSoftTissueScenarioBattle::OnTick(float DeltaSeconds)
{
	Super::OnTick(DeltaSeconds);
}

//退出战斗玩法
void ACleanSoftTissueScenarioBattle::OnExit(const FString& AbortedReason)
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnExit Begin"));
	HideUI(BattleHudUIKey);
	if (BattleFlowComponent)
	{
		//先停止战斗并清理终局定格保留的舞台单位
		BattleFlowComponent->TryStopBattle(AbortedReason, EBattleEndReason::Aborted, EBattleTeam::Invalid);
		BattleFlowComponent->ClearBattleStage();
		BattleFlowComponent->OnBattleResultReturned.RemoveAll(this);
		print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnExit Handle BattleFlowComponent"));
	}
	Super::OnExit(AbortedReason);
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnExit End"));
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************战斗流程*******************************************************************//
//开始战斗
void ACleanSoftTissueScenarioBattle::BeginBattle()
{
	FStartBattleData StartBattleData;
	AcquireStartData(StartBattleData);
	if (StartBattleData.RoundCap <= 0 || StartBattleData.RoundCap > CleanSoftTissueBattleRule::MaxRoundLimit)
	{
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioBattle::BeginBattle invalid roundCap=%d fallback to limit"), StartBattleData.RoundCap);
		StartBattleData.RoundCap = CleanSoftTissueBattleRule::MaxRoundLimit;
	}
	if (!BattleFlowComponent)
	{
		print(Scenario, Error, TEXT("ACleanSoftTissueScenarioBattle::BeginBattle flow component missing"));
		return;
	}
	BattleFlowComponent->TryStartBattle(StartBattleData);
}

//中断战斗
void ACleanSoftTissueScenarioBattle::FinishBattle(const FString& AbortedReason)
{
	if (BattleFlowComponent)
	{
		BattleFlowComponent->TryStopBattle(AbortedReason, EBattleEndReason::Aborted, EBattleTeam::Invalid);
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::FinishBattle stopped"));
}

//获取战斗流程组件
UCleanSoftTissueBattleFlowComponent* ACleanSoftTissueScenarioBattle::GetBattleFlowComponent() const
{
	return BattleFlowComponent;
}
//*******************************************************************战斗流程*******************************************************************//


//*******************************************************************数据传输*******************************************************************//
//写入待开战输入
void ACleanSoftTissueScenarioBattle::SetStartBattleData(const FStartBattleData& InStartBattleData)
{
	PendingStartBattleData = InStartBattleData;
}

//读取待开战输入
const FStartBattleData& ACleanSoftTissueScenarioBattle::GetStartBattleData() const
{
	return PendingStartBattleData;
}

//清空待开战输入并写入回合上限
void ACleanSoftTissueScenarioBattle::ClearPendingStartBattleData(int32 InRoundCap)
{
	PendingStartBattleData = FStartBattleData();
	PendingStartBattleData.RoundCap = FMath::Clamp(InRoundCap, 1, CleanSoftTissueBattleRule::MaxRoundLimit);
}

//按阵营与单位标签名向待开战输入写入单个单位配置，规避Lua动态操作TMap<FGameplayTag,...>触发反射哈希断言
bool ACleanSoftTissueScenarioBattle::SetPendingBattleUnit(EBattleTeam BattleTeam, FName UnitTagName, const FBattleUnitData& InUnitData)
{
	if (BattleTeam == EBattleTeam::Invalid || UnitTagName.IsNone())
	{
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioBattle::SetPendingBattleUnit invalid team or tag"));
		return false;
	}

	const FGameplayTag UnitTag = FGameplayTag::RequestGameplayTag(UnitTagName, false);
	if (!UnitTag.IsValid())
	{
		print(Scenario, Warning, TEXT("ACleanSoftTissueScenarioBattle::SetPendingBattleUnit unregistered unit tag=%s"), *UnitTagName.ToString());
		return false;
	}

	FBattleUnitData NormalizedData = InUnitData;
	if (NormalizedData.SpineTag.IsValid())
	{
		const FGameplayTag RegisteredSpineTag = FGameplayTag::RequestGameplayTag(NormalizedData.SpineTag.GetTagName(), false);
		if (RegisteredSpineTag.IsValid())
		{
			NormalizedData.SpineTag = RegisteredSpineTag;
		}
	}
	TArray<FGameplayTag> DeduplicatedSkills;
	DeduplicatedSkills.Reserve(NormalizedData.BattleSkillTags.Num());
	for (const FGameplayTag& SkillTag : NormalizedData.BattleSkillTags)
	{
		if (!SkillTag.IsValid())
		{
			continue;
		}
		const FGameplayTag RegisteredSkillTag = FGameplayTag::RequestGameplayTag(SkillTag.GetTagName(), false);
		const FGameplayTag EffectiveTag = RegisteredSkillTag.IsValid() ? RegisteredSkillTag : SkillTag;
		DeduplicatedSkills.AddUnique(EffectiveTag);
	}
	NormalizedData.BattleSkillTags = MoveTemp(DeduplicatedSkills);

	FBattleTeamData& TeamData = PendingStartBattleData.TeamDatas.FindOrAdd(BattleTeam);
	TeamData.Units.Add(UnitTag, NormalizedData);
	return true;
}

//按阵营与单位标签名读取待开战单位配置
bool ACleanSoftTissueScenarioBattle::GetPendingBattleUnit(EBattleTeam BattleTeam, FName UnitTagName, FBattleUnitData& OutUnitData) const
{
	OutUnitData = FBattleUnitData();
	if (BattleTeam == EBattleTeam::Invalid || UnitTagName.IsNone())
	{
		return false;
	}

	const FGameplayTag UnitTag = FGameplayTag::RequestGameplayTag(UnitTagName, false);
	const FBattleTeamData* TeamData = PendingStartBattleData.TeamDatas.Find(BattleTeam);
	if (!UnitTag.IsValid() || !TeamData)
	{
		return false;
	}

	if (const FBattleUnitData* FoundUnit = TeamData->Units.Find(UnitTag))
	{
		OutUnitData = *FoundUnit;
		return true;
	}
	return false;
}

//获取战斗输入
void ACleanSoftTissueScenarioBattle::AcquireStartData(FStartBattleData& StartBattleData)
{
	StartBattleData = PendingStartBattleData;
}


//接收流程组件唯一完成通知并缓存结果
void ACleanSoftTissueScenarioBattle::ReceiveBattleResult(const FBattleResult& InResult)
{
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::ReceiveBattleResult reason=%d winner=%d round=%d"), static_cast<int32>(InResult.Reason), static_cast<int32>(InResult.Winner), InResult.EndRound);
}
//*******************************************************************数据传输*******************************************************************//
