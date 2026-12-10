#include "Gameplay/XunDao/XunDaoScenario.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Engine/World.h"
#include "Gameplay/Battle/CleanSoftTissueBattleFlowComponent.h"
#include "Gameplay/Battle/Framework/AbilitySystem/CleanSoftTissueBattleGameplayTags.h"
#include "Gameplay/CleanSoftTissueConfigRows.h"
#include "Gameplay/XunDao/Subsystems/XunDaoEconomySubsystem.h"
#include "Gameplay/XunDao/Subsystems/XunDaoGachaSubsystem.h"
#include "Gameplay/XunDao/Subsystems/XunDaoGameDataSubsystem.h"
#include "Gameplay/XunDao/Subsystems/XunDaoLoadoutSubsystem.h"
#include "Base/Support/GM/CleanSoftTissueGMLibrary.h"
#include "Base/Support/GM/CleanSoftTissueGMTypes.h"
#include "Base/Support/Library/CleanSoftTissueCommonLibrary.h"
#include "Base/Support/UI/CleanSoftTissueUISubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/Widget.h"
#include "TimerManager.h"

namespace
{
	constexpr int32 MaxUnitsPerSide = 5; //单方存活上限
	constexpr double PetAttributeScale = 0.6; //灵宠按主角面板折算的比例
	const TCHAR* HeroNormalAttackTag = TEXT("Battle.Trick.Normal.Default"); //主角普攻标签
}

//*******************************************************************生命周期*******************************************************************//
AXunDaoScenario::AXunDaoScenario()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AXunDaoScenario::OnEnter()
{
	Super::OnEnter();

	EnsureBattleFlowComponent();
	BindBattleEvents();

	//寻道挂机主界面随玩法一起进退，UIList里注册为XunDaoHud
	ShowUI(FName(TEXT("XunDaoHud")));
	BindXunDaoButtons();

	CurrentFloor = 1;
	if (const UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
	{
		CurrentFloor = FMath::Max(1, Economy->GetCurrentFloor());
	}
	StartFloorBattle();
}

void AXunDaoScenario::OnTick(float DeltaSeconds)
{
	Super::OnTick(DeltaSeconds);

#if WITH_EDITOR
	if (!bGMCommandsRegistered && UCleanSoftTissueGMLibrary::GetGMCheatManager(this))
	{
		SetupGMCommands();
		bGMCommandsRegistered = true;
	}
#endif
}

void AXunDaoScenario::OnExit(const FString& Reason)
{
	HideUI(FName(TEXT("XunDaoHud")));

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RetryTimerHandle);
	}
	if (BattleFlowComponent)
	{
		UnbindBattleEvents();
		BattleFlowComponent->ClearBattleStage();
	}
	Super::OnExit(Reason);
}
//*******************************************************************生命周期*******************************************************************//


//*******************************************************************界面绑定*******************************************************************//
void AXunDaoScenario::BindXunDaoButtons()
{
	UCleanSoftTissueUISubsystem* UISubsystem = UCleanSoftTissueUISubsystem::Get(this);
	if (!UISubsystem)
	{
		print(Battle, Error, TEXT("AXunDaoScenario::BindXunDaoButtons ui subsystem missing"));
		return;
	}

	//按钮名到处理函数，导航与功能入口指向同一批页面
	struct FButtonBinding
	{
		const TCHAR* ButtonName;
		FName HandlerName;
	};
	const FButtonBinding Bindings[] = {
		{ TEXT("Btn_NavHud"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavHud) },
		{ TEXT("Btn_NavGacha"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavGacha) },
		{ TEXT("Btn_NavEquip"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavEquip) },
		{ TEXT("Btn_NavSkill"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavSkill) },
		{ TEXT("Btn_NavArt"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavArt) },
		{ TEXT("Btn_NavPet"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavPet) },
		{ TEXT("Btn_EntryGacha"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavGacha) },
		{ TEXT("Btn_EntryEquip"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavEquip) },
		{ TEXT("Btn_EntrySkill"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavSkill) },
		{ TEXT("Btn_EntryArt"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavArt) },
		{ TEXT("Btn_EntryPet"), GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleNavPet) },
	};

	//六个页面各自带一套导航，先建出来逐个绑定，最后只留挂机页可见
	for (const TCHAR* PageKey : { TEXT("XunDaoHud"), TEXT("XunDaoGacha"), TEXT("XunDaoEquip"),
		TEXT("XunDaoSkill"), TEXT("XunDaoArt"), TEXT("XunDaoPet") })
	{
		UISubsystem->ShowUI(FName(PageKey));
		UUserWidget* PageWidget = UISubsystem->GetWidget(FName(PageKey));
		if (!PageWidget)
		{
			print(Battle, Warning, TEXT("AXunDaoScenario::BindXunDaoButtons page missing key=%s"), PageKey);
			continue;
		}
		for (const FButtonBinding& Binding : Bindings)
		{
			UWidget* FoundWidget = UCleanSoftTissueCommonLibrary::FindWidgetByName(PageWidget, FName(Binding.ButtonName));
			if (UButton* FoundButton = Cast<UButton>(FoundWidget))
			{
				FScriptDelegate ClickDelegate;
				ClickDelegate.BindUFunction(this, Binding.HandlerName);
				FoundButton->OnClicked.AddUnique(ClickDelegate);
			}
		}
	}

	OpenXunDaoPage(TEXT("XunDaoHud"));
}

void AXunDaoScenario::OpenXunDaoPage(FName PageKey)
{
	UCleanSoftTissueUISubsystem* UISubsystem = UCleanSoftTissueUISubsystem::Get(this);
	if (!UISubsystem)
	{
		return;
	}
	for (const TCHAR* Key : { TEXT("XunDaoHud"), TEXT("XunDaoGacha"), TEXT("XunDaoEquip"),
		TEXT("XunDaoSkill"), TEXT("XunDaoArt"), TEXT("XunDaoPet") })
	{
		const FName CandidateKey(Key);
		if (CandidateKey == PageKey)
		{
			UISubsystem->ShowUI(CandidateKey);
		}
		else
		{
			UISubsystem->HideUI(CandidateKey);
		}
	}
}

void AXunDaoScenario::HandleNavHud() { OpenXunDaoPage(TEXT("XunDaoHud")); }
void AXunDaoScenario::HandleNavGacha() { OpenXunDaoPage(TEXT("XunDaoGacha")); }
void AXunDaoScenario::HandleNavEquip() { OpenXunDaoPage(TEXT("XunDaoEquip")); }
void AXunDaoScenario::HandleNavSkill() { OpenXunDaoPage(TEXT("XunDaoSkill")); }
void AXunDaoScenario::HandleNavArt() { OpenXunDaoPage(TEXT("XunDaoArt")); }
void AXunDaoScenario::HandleNavPet() { OpenXunDaoPage(TEXT("XunDaoPet")); }
//*******************************************************************界面绑定*******************************************************************//


//*******************************************************************装配*******************************************************************//
void AXunDaoScenario::EnsureBattleFlowComponent()
{
	if (BattleFlowComponent)
	{
		return;
	}
	BattleFlowComponent = NewObject<UCleanSoftTissueBattleFlowComponent>(this, TEXT("XunDaoBattleFlowComponent"));
	if (!BattleFlowComponent)
	{
		print(Battle, Error, TEXT("AXunDaoScenario::EnsureBattleFlowComponent create component failed"));
		return;
	}
	AddInstanceComponent(BattleFlowComponent);
	BattleFlowComponent->RegisterComponent();
	BattleFlowComponent->InitializeStage();
}

void AXunDaoScenario::BindBattleEvents()
{
	if (!BattleFlowComponent)
	{
		return;
	}
	BattleFlowComponent->OnBattleStarted.AddDynamic(this, &AXunDaoScenario::HandleBattleStarted);
	BattleFlowComponent->OnBattleResultReturned.AddDynamic(this, &AXunDaoScenario::HandleBattleResultReturned);
}

void AXunDaoScenario::UnbindBattleEvents()
{
	if (!BattleFlowComponent)
	{
		return;
	}
	BattleFlowComponent->OnBattleStarted.RemoveAll(this);
	BattleFlowComponent->OnBattleResultReturned.RemoveAll(this);
}
//*******************************************************************装配*******************************************************************//


//*******************************************************************战斗流程*******************************************************************//
bool AXunDaoScenario::IsFighting() const
{
	return BattleFlowComponent && BattleFlowComponent->IsBattleRunning();
}

void AXunDaoScenario::StartFloorBattle()
{
	if (!BattleFlowComponent)
	{
		EnsureBattleFlowComponent();
	}
	if (!BattleFlowComponent)
	{
		return;
	}
	if (BattleFlowComponent->IsBattleRunning())
	{
		BattleFlowComponent->TryStopBattle(TEXT("RestartFloor"), EBattleEndReason::Aborted, EBattleTeam::Invalid);
	}

	SetBattleState(EXunDaoBattleState::Preparing);

	if (const UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this))
	{
		CurrentSnapshot = Loadout->BuildBattleSnapshot();
	}
	else
	{
		CurrentSnapshot = FXunDaoBattleSnapshot();
	}

	if (const UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
	{
		CurrentFloor = FMath::Max(1, Economy->GetCurrentFloor());
	}

	TArray<FBattleUnitData> AllyUnits;
	TArray<FBattleUnitData> EnemyUnits;
	if (!BuildAllyFormation(AllyUnits) || !BuildEnemyFormation(CurrentFloor, EnemyUnits))
	{
		print(Battle, Error, TEXT("AXunDaoScenario::StartFloorBattle formation build failed floor=%d"), CurrentFloor);
		return;
	}

	OnFloorStarted.Broadcast(CurrentFloor);
	BattleFlowComponent->TryStartBattleWithFormation(AllyUnits, EnemyUnits, RoundCap);
}

void AXunDaoScenario::RestartFloorBattle()
{
	StartFloorBattle();
}
//*******************************************************************战斗流程*******************************************************************//


//*******************************************************************编队*******************************************************************//
FBattleAttributeValues AXunDaoScenario::ApplySnapshotStats(const FBattleAttributeValues& BaseAttributes) const
{
	FBattleAttributeValues Attributes = BaseAttributes;
	const FXunDaoStatBlock& Stats = CurrentSnapshot.EquipmentStats;

	//装备纯属性按万分比与固定值口径叠加到面板
	Attributes.Attack += Stats.Attack;
	Attributes.MaxHp += Stats.MaxHP;
	Attributes.Defense += Stats.Defense;
	Attributes.Crit += Stats.CritRate;
	Attributes.CritDamageBonus += Stats.CritDamage;
	Attributes.Speed += Stats.Speed;
	Attributes.EnergyRegen += Stats.EnergyRegen;
	Attributes.FinalReduction += Stats.DamageReduction;
	Attributes.LifeSteal += Stats.LifeSteal;
	Attributes.HPRegen += Stats.HPRegen;
	return Attributes;
}

bool AXunDaoScenario::BuildCharacterUnitData(FName RowName, bool bIsHero, FBattleUnitData& OutUnitData) const
{
	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	if (!GameData)
	{
		return false;
	}
	const FCharacterConfigRow* CharacterRow = GameData->FindCharacter(RowName);
	if (!CharacterRow)
	{
		print(Battle, Warning, TEXT("AXunDaoScenario::BuildCharacterUnitData missing row=%s"), *RowName.ToString());
		return false;
	}

	OutUnitData = FBattleUnitData();
	OutUnitData.UnitName = FName(*CharacterRow->DisplayName);
	OutUnitData.SpineTag = CharacterRow->SpineTag;
	OutUnitData.VisualScale = FMath::Max(0.1f, CharacterRow->VisualScale);
	OutUnitData.Attributes = bIsHero ? ApplySnapshotStats(CharacterRow->Attributes) : CharacterRow->Attributes;
	OutUnitData.bIsHero = bIsHero;

	if (CharacterRow->NormalAttackTrickTag.IsValid())
	{
		OutUnitData.BattleSkillTags.Add(CharacterRow->NormalAttackTrickTag);
	}
	if (CharacterRow->ActiveTrickTag.IsValid())
	{
		OutUnitData.BattleSkillTags.Add(CharacterRow->ActiveTrickTag);
	}
	OutUnitData.BattleSkillTags.Append(CharacterRow->OccultismTags);
	return true;
}

bool AXunDaoScenario::BuildAllyFormation(TArray<FBattleUnitData>& OutUnits) const
{
	OutUnits.Reset();

	FBattleUnitData HeroUnitData;
	if (!BuildCharacterUnitData(HeroRowName, true, HeroUnitData))
	{
		return false;
	}

	//主角装备的招式替换默认大招，秘法进入统一技能池
	HeroUnitData.BattleSkillTags.Reset();
	HeroUnitData.SkillDamageScale = FMath::Max(0.0, CurrentSnapshot.StarDamageScale);
	if (const FGameplayTag NormalAttackTag = FGameplayTag::RequestGameplayTag(FName(HeroNormalAttackTag), false); NormalAttackTag.IsValid())
	{
		HeroUnitData.BattleSkillTags.Add(NormalAttackTag);
	}
	if (!CurrentSnapshot.SkillID.IsNone())
	{
		const FGameplayTag SkillTag = FGameplayTag::RequestGameplayTag(CurrentSnapshot.SkillID, false);
		if (SkillTag.IsValid())
		{
			HeroUnitData.BattleSkillTags.Add(SkillTag);
		}
	}
	for (const FXunDaoSecretArtSlot& ArtSlot : CurrentSnapshot.SecretArts)
	{
		if (ArtSlot.SecretArtID.IsNone())
		{
			continue;
		}
		const FGameplayTag ArtTag = FGameplayTag::RequestGameplayTag(ArtSlot.SecretArtID, false);
		if (ArtTag.IsValid())
		{
			HeroUnitData.BattleSkillTags.Add(ArtTag);
		}
	}

	//灵宠独立单位：从灵宠表取骨骼与显示名，面板按主角折算
	FBattleUnitData PetUnitData;
	bool bHasPet = false;
	if (!CurrentSnapshot.PetID.IsNone() && CurrentSnapshot.PetPosition != EXunDaoPetPosition::NotDeployed)
	{
		if (const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this))
		{
			if (const FPetConfigRow* PetRow = GameData->FindPet(CurrentSnapshot.PetID))
			{
				PetUnitData = FBattleUnitData();
				PetUnitData.UnitName = FName(*PetRow->DisplayName);
				PetUnitData.SpineTag = PetRow->SpineTag;
				PetUnitData.VisualScale = FMath::Max(0.1f, PetRow->VisualScale);
				PetUnitData.Attributes = HeroUnitData.Attributes;
				PetUnitData.Attributes.Attack *= PetAttributeScale;
				PetUnitData.Attributes.MaxHp *= PetAttributeScale;
				PetUnitData.Attributes.Defense *= PetAttributeScale;
				if (PetRow->ActiveTrickTag.IsValid())
				{
					PetUnitData.BattleSkillTags.Add(PetRow->ActiveTrickTag);
				}
				PetUnitData.BattleSkillTags.Append(PetRow->OccultismTags);
				bHasPet = true;
			}
		}
	}

	//灵宠在前时占用0号位，主角随后
	if (bHasPet && CurrentSnapshot.PetPosition == EXunDaoPetPosition::InFrontOfHero)
	{
		OutUnits.Add(PetUnitData);
		OutUnits.Add(HeroUnitData);
	}
	else
	{
		OutUnits.Add(HeroUnitData);
		if (bHasPet)
		{
			OutUnits.Add(PetUnitData);
		}
	}

	OutUnits.SetNum(FMath::Min(OutUnits.Num(), MaxUnitsPerSide));
	return OutUnits.Num() > 0;
}

bool AXunDaoScenario::BuildEnemyFormation(int32 Floor, TArray<FBattleUnitData>& OutUnits) const
{
	OutUnits.Reset();
	const UXunDaoGameDataSubsystem* GameData = UXunDaoGameDataSubsystem::Get(this);
	if (!GameData)
	{
		return false;
	}

	const FXunDaoFloorConfigRow* FloorRow = GameData->FindFloor(Floor);
	if (!FloorRow)
	{
		print(Battle, Warning, TEXT("AXunDaoScenario::BuildEnemyFormation missing floor=%d"), Floor);
		return false;
	}

	for (const FGameplayTag& EnemyCharacterTag : FloorRow->EnemyFormation)
	{
		if (!EnemyCharacterTag.IsValid())
		{
			continue;
		}
		const FCharacterConfigRow* EnemyRow = GameData->FindCharacterByTag(EnemyCharacterTag);
		if (!EnemyRow)
		{
			print(Battle, Warning, TEXT("AXunDaoScenario::BuildEnemyFormation missing character tag=%s"), *EnemyCharacterTag.ToString());
			continue;
		}

		FBattleUnitData EnemyUnitData;
		EnemyUnitData.UnitName = FName(*EnemyRow->DisplayName);
		EnemyUnitData.SpineTag = EnemyRow->SpineTag;
		EnemyUnitData.VisualScale = FMath::Max(0.1f, EnemyRow->VisualScale);
		EnemyUnitData.Attributes = EnemyRow->Attributes;
		EnemyUnitData.bIsHero = false;
		if (EnemyRow->NormalAttackTrickTag.IsValid())
		{
			EnemyUnitData.BattleSkillTags.Add(EnemyRow->NormalAttackTrickTag);
		}
		if (EnemyRow->ActiveTrickTag.IsValid())
		{
			EnemyUnitData.BattleSkillTags.Add(EnemyRow->ActiveTrickTag);
		}
		EnemyUnitData.BattleSkillTags.Append(EnemyRow->OccultismTags);

		OutUnits.Add(EnemyUnitData);
		if (OutUnits.Num() >= MaxUnitsPerSide)
		{
			break;
		}
	}
	return OutUnits.Num() > 0;
}
//*******************************************************************编队*******************************************************************//


//*******************************************************************结算*******************************************************************//
void AXunDaoScenario::HandleBattleStarted()
{
	if (const UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this))
	{
		//快照在开战后不再变化，UI改动只写入编辑态
		CurrentSnapshot = Loadout->BuildBattleSnapshot();
	}
	SetBattleState(EXunDaoBattleState::Fighting);
}

void AXunDaoScenario::HandleBattleResultReturned(const FBattleResult& BattleResult)
{
	if (BattleResult.Reason == EBattleEndReason::Success)
	{
		if (UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
		{
			Economy->NotifyFloorCleared(CurrentFloor);
			CurrentFloor = Economy->GetCurrentFloor();
		}

		SetBattleState(EXunDaoBattleState::Preparing);
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(RetryTimerHandle);
			World->GetTimerManager().SetTimer(RetryTimerHandle, this, &AXunDaoScenario::HandleRetryElapsed, 0.4f, false);
		}
		return;
	}

	//失败、超时与异常都按战报重开同一层
	FXunDaoBattleReport Report;
	if (BattleFlowComponent)
	{
		Report = BattleFlowComponent->BuildBattleReport(CurrentFloor);
	}
	SetBattleState(EXunDaoBattleState::DefeatReport);
	OnDefeatReportReady.Broadcast(Report, AutoRetrySeconds);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RetryTimerHandle);
		World->GetTimerManager().SetTimer(RetryTimerHandle, this, &AXunDaoScenario::HandleRetryElapsed, FMath::Max(0.1f, AutoRetrySeconds), false);
	}
}

void AXunDaoScenario::HandleRetryElapsed()
{
	StartFloorBattle();
}

void AXunDaoScenario::SetBattleState(EXunDaoBattleState NewState)
{
	if (BattleState == NewState)
	{
		return;
	}
	BattleState = NewState;
	OnBattleStateChanged.Broadcast(BattleState);
}
//*******************************************************************结算*******************************************************************//


//*******************************************************************验收GM命令*******************************************************************//
void AXunDaoScenario::SetupGMCommands()
{
#if WITH_EDITOR
	//UI尚未就位时，用这批命令走完12项验收的经济与抽卡链路
	//跳层
	{
		FGMCommandDesc Desc;
		Desc.GMGamePlayTag = FGameplayTag::RequestGameplayTag(FName(TEXT("GM.XunDao.Floor")), false);
		Desc.DisplayName = FText::FromString(TEXT("XunDao: jump to floor"));
		FGMParamDefinition FloorParam;
		FloorParam.Name = FName(TEXT("Floor"));
		FloorParam.Type = EGMParamType::Int;
		FloorParam.bRequired = true;
		FloorParam.DefaultValue = TEXT("1");
		Desc.ParamDefinitionTArray.Add(FloorParam);
		UCleanSoftTissueGMLibrary::RegisterGMCommand(this, Desc, this,
			GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleGMFloor));
	}

	//发灵光
	{
		FGMCommandDesc Desc;
		Desc.GMGamePlayTag = FGameplayTag::RequestGameplayTag(FName(TEXT("GM.XunDao.Spirit")), false);
		Desc.DisplayName = FText::FromString(TEXT("XunDao: add spirit light"));
		FGMParamDefinition AmountParam;
		AmountParam.Name = FName(TEXT("Amount"));
		AmountParam.Type = EGMParamType::Float;
		AmountParam.bRequired = true;
		AmountParam.DefaultValue = TEXT("10000");
		Desc.ParamDefinitionTArray.Add(AmountParam);
		UCleanSoftTissueGMLibrary::RegisterGMCommand(this, Desc, this,
			GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleGMSpirit));
	}

	//抽卡
	{
		FGMCommandDesc Desc;
		Desc.GMGamePlayTag = FGameplayTag::RequestGameplayTag(FName(TEXT("GM.XunDao.Pull")), false);
		Desc.DisplayName = FText::FromString(TEXT("XunDao: pull gacha"));
		FGMParamDefinition PoolParam;
		PoolParam.Name = FName(TEXT("Pool"));
		PoolParam.Type = EGMParamType::Int;
		PoolParam.bRequired = true;
		PoolParam.DefaultValue = TEXT("0");
		Desc.ParamDefinitionTArray.Add(PoolParam);
		FGMParamDefinition CountParam;
		CountParam.Name = FName(TEXT("Count"));
		CountParam.Type = EGMParamType::Int;
		CountParam.bRequired = false;
		CountParam.DefaultValue = TEXT("10");
		Desc.ParamDefinitionTArray.Add(CountParam);
		UCleanSoftTissueGMLibrary::RegisterGMCommand(this, Desc, this,
			GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleGMPull));
	}

	//领取邮件
	{
		FGMCommandDesc Desc;
		Desc.GMGamePlayTag = FGameplayTag::RequestGameplayTag(FName(TEXT("GM.XunDao.ClaimMails")), false);
		Desc.DisplayName = FText::FromString(TEXT("XunDao: claim all offline mails"));
		UCleanSoftTissueGMLibrary::RegisterGMCommand(this, Desc, this,
			GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleGMClaimMails));
	}

	//生成模拟离线邮件
	{
		FGMCommandDesc Desc;
		Desc.GMGamePlayTag = FGameplayTag::RequestGameplayTag(FName(TEXT("GM.XunDao.GenerateMail")), false);
		Desc.DisplayName = FText::FromString(TEXT("XunDao: generate offline mail"));
		FGMParamDefinition PullParam;
		PullParam.Name = FName(TEXT("PullCount"));
		PullParam.Type = EGMParamType::Int;
		PullParam.bRequired = false;
		PullParam.DefaultValue = TEXT("100");
		Desc.ParamDefinitionTArray.Add(PullParam);
		UCleanSoftTissueGMLibrary::RegisterGMCommand(this, Desc, this,
			GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleGMGenerateMail));
	}

	//自动装配开关
	{
		FGMCommandDesc Desc;
		Desc.GMGamePlayTag = FGameplayTag::RequestGameplayTag(FName(TEXT("GM.XunDao.AutoEquip")), false);
		Desc.DisplayName = FText::FromString(TEXT("XunDao: toggle auto equip"));
		FGMParamDefinition EnableParam;
		EnableParam.Name = FName(TEXT("Enable"));
		EnableParam.Type = EGMParamType::Bool;
		EnableParam.bRequired = false;
		EnableParam.DefaultValue = TEXT("true");
		Desc.ParamDefinitionTArray.Add(EnableParam);
		UCleanSoftTissueGMLibrary::RegisterGMCommand(this, Desc, this,
			GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleGMAutoEquip));
	}

	//状态打印
	{
		FGMCommandDesc Desc;
		Desc.GMGamePlayTag = FGameplayTag::RequestGameplayTag(FName(TEXT("GM.XunDao.Info")), false);
		Desc.DisplayName = FText::FromString(TEXT("XunDao: print state"));
		UCleanSoftTissueGMLibrary::RegisterGMCommand(this, Desc, this,
			GET_FUNCTION_NAME_CHECKED(AXunDaoScenario, HandleGMInfo));
	}
#endif
}

void AXunDaoScenario::HandleGMFloor(const TArray<FString>& Args)
{
	const int32 Floor = Args.IsValidIndex(0) ? FCString::Atoi(*Args[0]) : 1;
	if (UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
	{
		Economy->SetCurrentFloor(FMath::Max(1, Floor));
	}
	StartFloorBattle();
	print(GM, Display, TEXT("AXunDaoScenario::HandleGMFloor floor=%d"), FMath::Max(1, Floor));
}

void AXunDaoScenario::HandleGMSpirit(const TArray<FString>& Args)
{
	const double Amount = Args.IsValidIndex(0) ? FCString::Atod(*Args[0]) : 10000.0;
	if (UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
	{
		Economy->AddSpiritLight(Amount);
		print(GM, Display, TEXT("AXunDaoScenario::HandleGMSpirit amount=%.0f"), Amount);
	}
}

void AXunDaoScenario::HandleGMPull(const TArray<FString>& Args)
{
	const int32 PoolIndex = Args.IsValidIndex(0) ? FCString::Atoi(*Args[0]) : 0;
	const int32 Count = Args.IsValidIndex(1) ? FMath::Max(1, FCString::Atoi(*Args[1])) : 10;
	if (UXunDaoGachaSubsystem* Gacha = UXunDaoGachaSubsystem::Get(this))
	{
		const EXunDaoPoolType PoolType = static_cast<EXunDaoPoolType>(FMath::Clamp(PoolIndex, 0, 3));
		const bool bPulled = Gacha->Pull(PoolType, Count);
		print(GM, Display, TEXT("AXunDaoScenario::HandleGMPull pool=%d count=%d ok=%d"), PoolIndex, Count, bPulled ? 1 : 0);
	}
}

void AXunDaoScenario::HandleGMClaimMails(const TArray<FString>& Args)
{
	if (UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
	{
		int32 ClaimedCount = 0;
		TArray<FXunDaoOfflineMail> Mails = Economy->GetOfflineMails();
		for (const FXunDaoOfflineMail& Mail : Mails)
		{
			if (!Mail.bClaimed && Economy->ClaimOfflineMail(Mail.MailID))
			{
				++ClaimedCount;
			}
		}
		print(GM, Display, TEXT("AXunDaoScenario::HandleGMClaimMails claimed=%d spirit=%.0f"), ClaimedCount, Economy->GetSpiritLight());
	}
}

void AXunDaoScenario::HandleGMGenerateMail(const TArray<FString>& Args)
{
	const int32 PullCount = Args.IsValidIndex(0) ? FMath::Max(1, FCString::Atoi(*Args[0])) : 100;
	if (UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this))
	{
		const FName MailID = Economy->GenerateDebugOfflineMail(3600.0, PullCount);
		print(GM, Display, TEXT("AXunDaoScenario::HandleGMGenerateMail id=%s pulls=%d"), *MailID.ToString(), PullCount);
	}
}

void AXunDaoScenario::HandleGMAutoEquip(const TArray<FString>& Args)
{
	const bool bEnable = Args.IsValidIndex(0) ? Args[0].ToBool() : true;
	if (UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this))
	{
		Loadout->SetAutoEquipEnabled(bEnable);
		print(GM, Display, TEXT("AXunDaoScenario::HandleGMAutoEquip enable=%d"), bEnable ? 1 : 0);
	}
}

void AXunDaoScenario::HandleGMInfo(const TArray<FString>& Args)
{
	const UXunDaoEconomySubsystem* Economy = UXunDaoEconomySubsystem::Get(this);
	const UXunDaoLoadoutSubsystem* Loadout = UXunDaoLoadoutSubsystem::Get(this);
	const UXunDaoGachaSubsystem* Gacha = UXunDaoGachaSubsystem::Get(this);
	print(GM, Display, TEXT("AXunDaoScenario::HandleGMInfo floor=%d state=%d fighting=%d"),
		CurrentFloor, static_cast<int32>(BattleState), IsFighting() ? 1 : 0);
	if (Economy)
	{
		print(GM, Display, TEXT("AXunDaoScenario::HandleGMInfo spirit=%.0f maxCleared=%d spiritPerSec=%.1f mails=%d"),
			Economy->GetSpiritLight(), Economy->GetMaxClearedFloor(), Economy->GetOnlineSpiritPerSecond(), Economy->GetOfflineMailCount());
	}
	if (Loadout)
	{
		print(GM, Display, TEXT("AXunDaoScenario::HandleGMInfo skill=%s star=%d pet=%s autoequip=%d"),
			*Loadout->GetEquippedSkillID().ToString(), Loadout->GetSkillStar(Loadout->GetEquippedSkillID()),
			*Loadout->GetEquippedPetID().ToString(), Loadout->IsAutoEquipEnabled() ? 1 : 0);
	}
	if (Gacha)
	{
		for (int32 PoolIndex = 0; PoolIndex < 4; ++PoolIndex)
		{
			const EXunDaoPoolType PoolType = static_cast<EXunDaoPoolType>(PoolIndex);
			print(GM, Display, TEXT("AXunDaoScenario::HandleGMInfo pool=%d unlocked=%d pity=%d"),
				PoolIndex, Gacha->IsPoolUnlocked(PoolType) ? 1 : 0, Gacha->GetPityCounter(PoolType));
		}
	}
}
//*******************************************************************验收GM命令*******************************************************************//
