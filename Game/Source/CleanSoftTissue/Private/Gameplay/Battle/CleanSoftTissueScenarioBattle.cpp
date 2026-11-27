#include "Gameplay/Battle/CleanSoftTissueScenarioBattle.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/World.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"

namespace
{
	const FName BattleHudUIKey(TEXT("hud")); //战斗HUD在UIList中的主键
}

//构造战斗玩法入口与无Tick流程组件
ACleanSoftTissueScenarioBattle::ACleanSoftTissueScenarioBattle()
{
	BattleFlowComponent = CreateDefaultSubobject<UCleanSoftTissueBattleFlowComponent>(TEXT("BattleFlowComponent"));
	EnsureDefaultBattleInput();
}

//进入战斗玩法并订阅流程结果
void ACleanSoftTissueScenarioBattle::OnEnter()
{
	Super::OnEnter();
	EnsureDefaultBattleInput();
	if (BattleFlowComponent)
	{
		//先解绑再绑定, 避免重复进入玩法时结果被重复接收
		BattleFlowComponent->OnBattleResultReturned.RemoveAll(this);
		BattleFlowComponent->OnBattleResultReturned.AddUObject(this, &ACleanSoftTissueScenarioBattle::ReceiveBattleResult);
	}
	if (UWorld* World = GetWorld(); World && World->GetGameInstance())
	{
		ShowUI(BattleHudUIKey);
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnEnter"));
}

//退出战斗玩法并停止运行时流程
void ACleanSoftTissueScenarioBattle::OnExit(const FString& AbortedReason)
{
	HideUI(BattleHudUIKey);
	if (BattleFlowComponent)
	{
		//先停止流程, 保证中断结果仍能被本玩法接收, 随后才解绑
		BattleFlowComponent->TryStopBattle(AbortedReason, EBattleEndReason::Aborted, EBattleTeam::Invalid);
		BattleFlowComponent->OnBattleResultReturned.RemoveAll(this);
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::OnExit stopped"));
	Super::OnExit(AbortedReason);
}

//开始战斗
void ACleanSoftTissueScenarioBattle::BeginBattle()
{
	if (!BattleFlowComponent)
	{
		print(Scenario, Error, TEXT("ACleanSoftTissueScenarioBattle::BeginBattle flow component missing"));
		return;
	}

	EnsureDefaultBattleInput();
	LastBattleResult = FBattleResult();
	BattleFlowComponent->TryStartBattle(BattleInput);
}

//主动中断战斗并清理运行时对象
void ACleanSoftTissueScenarioBattle::FinishBattle(const FString& AbortedReason)
{
	if (BattleFlowComponent)
	{
		BattleFlowComponent->TryStopBattle(AbortedReason, EBattleEndReason::Aborted, EBattleTeam::Invalid);
	}
	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::FinishBattle stopped"));
}

//写入完整战斗输入
void ACleanSoftTissueScenarioBattle::SetStartBattleData(const FStartBattleData& InBattleInput)
{
	BattleInput = InBattleInput;
	if (BattleInput.RoundCap <= 0)
	{
		BattleInput.RoundCap = CleanSoftTissueBattleRule::MaxRoundLimit;
	}
}

//从双方属性与标签构造战斗输入
void ACleanSoftTissueScenarioBattle::SetupBattleTeams(
	FName MyselfName, FName MyselfCharacterTagName, FName MyselfPetTagName,
	double MyselfAttack, double MyselfDefense, double MyselfMaxHp, double MyselfSpeed,
	double MyselfFinalBonus, double MyselfFinalReduction,
	FName EnemyName, FName EnemyCharacterTagName, FName EnemyPetTagName,
	double EnemyAttack, double EnemyDefense, double EnemyMaxHp, double EnemySpeed,
	int32 RoundCap)
{
	const FGameplayTag DefaultFriendlyTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Unit.Spine.Character.Friendly")), false);
	const FGameplayTag DefaultEnemyTag = FGameplayTag::RequestGameplayTag(FName(TEXT("Unit.Spine.Character.Enemy")), false);
	const FGameplayTag MyselfCharacterTag = MyselfCharacterTagName.IsNone()
		? DefaultFriendlyTag
		: FGameplayTag::RequestGameplayTag(MyselfCharacterTagName, false);
	const FGameplayTag MyselfPetTag = MyselfPetTagName.IsNone()
		? FGameplayTag()
		: FGameplayTag::RequestGameplayTag(MyselfPetTagName, false);
	const FGameplayTag EnemyCharacterTag = EnemyCharacterTagName.IsNone()
		? DefaultEnemyTag
		: FGameplayTag::RequestGameplayTag(EnemyCharacterTagName, false);
	const FGameplayTag EnemyPetTag = EnemyPetTagName.IsNone()
		? FGameplayTag()
		: FGameplayTag::RequestGameplayTag(EnemyPetTagName, false);

	FBattleTeamData MyselfData;
	MyselfData.UnitName = MyselfName.IsNone() ? FName(TEXT("无名剑修")) : MyselfName;
	MyselfData.CharacterTag = MyselfCharacterTag.IsValid() ? MyselfCharacterTag : DefaultFriendlyTag;
	MyselfData.PetTag = MyselfPetTag;
	MyselfData.Attributes.Attack = MyselfAttack;
	MyselfData.Attributes.Defense = MyselfDefense;
	MyselfData.Attributes.MaxHp = FMath::Max(1.0, MyselfMaxHp);
	MyselfData.Attributes.Speed = FMath::Max(1.0, MyselfSpeed);
	MyselfData.Attributes.FinalBonus = MyselfFinalBonus;
	MyselfData.Attributes.FinalReduction = MyselfFinalReduction;

	FBattleTeamData EnemyData;
	EnemyData.UnitName = EnemyName.IsNone() ? FName(TEXT("寒潭妖王")) : EnemyName;
	EnemyData.CharacterTag = EnemyCharacterTag.IsValid() ? EnemyCharacterTag : DefaultEnemyTag;
	EnemyData.PetTag = EnemyPetTag;
	EnemyData.Attributes.Attack = EnemyAttack;
	EnemyData.Attributes.Defense = EnemyDefense;
	EnemyData.Attributes.MaxHp = FMath::Max(1.0, EnemyMaxHp);
	EnemyData.Attributes.Speed = FMath::Max(1.0, EnemySpeed);

	BattleInput.TeamDatas.Reset();
	BattleInput.TeamDatas.Add(EBattleTeam::Myself, MyselfData);
	BattleInput.TeamDatas.Add(EBattleTeam::Enemy, EnemyData);
	BattleInput.RoundCap = FMath::Clamp(RoundCap, 1, CleanSoftTissueBattleRule::MaxRoundLimit);
}

//接收流程组件唯一完成通知并缓存结果
void ACleanSoftTissueScenarioBattle::ReceiveBattleResult(const FBattleResult& InResult)
{
	LastBattleResult = InResult;

	print(Scenario, Display, TEXT("ACleanSoftTissueScenarioBattle::ReceiveBattleResult reason=%d winner=%d round=%d"), static_cast<int32>(InResult.Reason), static_cast<int32>(InResult.Winner), InResult.EndRound);
}

//获取当前战斗输入
FStartBattleData ACleanSoftTissueScenarioBattle::GetStartBattleData() const
{
	return BattleInput;
}

//获取最近一次战斗结果
FBattleResult ACleanSoftTissueScenarioBattle::GetLastBattleResult() const
{
	return LastBattleResult;
}

//获取战斗流程组件
UCleanSoftTissueBattleFlowComponent* ACleanSoftTissueScenarioBattle::GetBattleFlowComponent() const
{
	return BattleFlowComponent.Get();
}

//查询战斗是否进行中
bool ACleanSoftTissueScenarioBattle::IsBattleRunning() const
{
	return BattleFlowComponent ? BattleFlowComponent->IsBattleRunning() : false;
}

//查询当前回合
int32 ACleanSoftTissueScenarioBattle::GetCurrentRound() const
{
	return BattleFlowComponent ? BattleFlowComponent->GetCurrentRound() : 0;
}

//查询回合上限
int32 ACleanSoftTissueScenarioBattle::GetMaxRound() const
{
	return BattleFlowComponent ? BattleFlowComponent->GetMaxRound() : BattleInput.RoundCap;
}

//获取真实战斗步进回放序列
TArray<FBattlePlaybackEvent> ACleanSoftTissueScenarioBattle::GetBattlePlaybackEvents() const
{
	return BattleFlowComponent ? BattleFlowComponent->GetPlaybackEvents() : TArray<FBattlePlaybackEvent>();
}

//获取行动队列只读快照
TArray<FBattleActionQueueEntry> ACleanSoftTissueScenarioBattle::GetActionQueueSnapshot() const
{
	return BattleFlowComponent ? BattleFlowComponent->GetActionQueueSnapshot() : TArray<FBattleActionQueueEntry>();
}

//查询指定阵营实时生命值
bool ACleanSoftTissueScenarioBattle::GetTeamHealthSnapshot(EBattleTeam Team, double& OutCurrentHp, double& OutMaxHp) const
{
	if (!BattleFlowComponent)
	{
		OutCurrentHp = 0.0;
		OutMaxHp = 0.0;
		return false;
	}
	return BattleFlowComponent->GetTeamHealthSnapshot(Team, OutCurrentHp, OutMaxHp);
}

//确保双方基础配置可用, 避免未通过布阵直接进战时异常
void ACleanSoftTissueScenarioBattle::EnsureDefaultBattleInput()
{
	if (BattleInput.TeamDatas.Num() == CleanSoftTissueBattleRule::BattleTeamCount)
	{
		return;
	}
	SetupBattleTeams(
		FName(TEXT("无名剑修")),
		FName(TEXT("Unit.Spine.Character.Friendly")),
		FName(TEXT("Unit.Spine.Pet.Fly")),
		2400.0, 860.0, 12000.0, 320.0, 0.0, 0.0,
		FName(TEXT("大孔雀明王")),
		FName(TEXT("Unit.Spine.Character.Enemy")),
		NAME_None,
		1980.0, 1120.0, 11200.0, 210.0,
		CleanSoftTissueBattleRule::MaxRoundLimit);
}
