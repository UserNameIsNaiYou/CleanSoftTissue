#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Base/Core/Unit/Character/CleanSoftTissueEnemyCharacter.h"
#include "Base/Core/Unit/Character/CleanSoftTissueFriendlyCharacter.h"
#include "Base/Core/Unit/Pet/CleanSoftTissuePet.h"
#include "CleanSoftTissueBattleTypes.generated.h"

//战斗规则
namespace CleanSoftTissueBattleRule
{
	constexpr float RoundDistance = 10000.0f; //每回合总路程
	constexpr int32 MaxRoundLimit = 30; //回合上限
	constexpr int32 BattleTeamCount = 2; //固定战斗阵营数量
	constexpr int32 BasisPointScale = 10000; //万分比基准，10000即100%
	constexpr int32 DefaultMaxEnergy = 10000; //能量上限
	constexpr int32 NormalAttackEnergyGain = 2000; //普攻出手充能
	constexpr int32 MaxDamagedEnergyGain = 5000; //单次受击充能上限
	constexpr int32 MaxComboHitCount = 5; //单次出手最大连击数
	constexpr double BaseCritDamageBps = 15000.0; //基础暴击伤害倍率，15000即1.5倍
	constexpr int32 PermanentBuffDuration = 999; //常驻Buff的寿命哨兵值
	inline const FVector StageCameraLocation(0.0, 520.0, 130.0); //2D正交舞台相机位置
	inline const FRotator StageCameraRotation(0.0, -90.0, 0.0); //沿-Y正视XZ平面的舞台相机朝向
	constexpr float StageCameraOrthoWidth = 900.0f; //2D正交舞台相机视口宽度
	inline const FVector MyselfCharacterSlotLocation(-320.0, 0.0, 0.0); //我方主角默认站位
	inline const FVector MyselfPetSlotLocation(-560.0, 0.0, 140.0); //我方灵宠默认站位
	inline const FVector EnemyCharacterSlotLocation(320.0, 0.0, 0.0); //敌方主角默认站位
	inline const FVector EnemyPetSlotLocation(560.0, 0.0, 140.0); //敌方灵宠默认站位

	//默认我方主角单位类，用内联函数延迟到运行时解析
	inline TSubclassOf<ACleanSoftTissueUnit> GetDefaultFriendlyUnitClass()
	{
		return ACleanSoftTissueFriendlyCharacter::StaticClass();
	}

	//默认敌方主角单位类
	inline TSubclassOf<ACleanSoftTissueUnit> GetDefaultEnemyUnitClass()
	{
		return ACleanSoftTissueEnemyCharacter::StaticClass();
	}

	//默认伴生灵宠单位类
	inline TSubclassOf<ACleanSoftTissueUnit> GetDefaultPetUnitClass()
	{
		return ACleanSoftTissuePet::StaticClass();
	}


}

//战斗阵营，输入数组下标与该枚举一一对应
UENUM(BlueprintType)
enum class EBattleTeam : uint8
{
	Myself = 0 UMETA(DisplayName = "我方队伍"),
	Enemy = 1 UMETA(DisplayName = "敌方队伍"),
	Invalid = 2 UMETA(DisplayName = "无效队伍"),
};

//战斗结束原因
UENUM(BlueprintType)
enum class EBattleEndReason : uint8
{
	Error UMETA(DisplayName = "战斗异常"),
	Success UMETA(DisplayName = "战斗胜利"),
	Fail UMETA(DisplayName = "战斗失败"),
	Timeout UMETA(DisplayName = "战斗超时"),
	Aborted UMETA(DisplayName = "战斗中断"),
};

//普通攻击结果，记录单段命中判定结论
USTRUCT(BlueprintType)
struct FBattleMainAttackResult
{
	GENERATED_BODY()

	//判定结论
	UPROPERTY(BlueprintReadOnly, Category = "Battle") bool bHit = false; //是否命中
	UPROPERTY(BlueprintReadOnly, Category = "Battle") bool bCrit = false; //是否暴击
	UPROPERTY(BlueprintReadOnly, Category = "Battle") bool bDodged = false; //是否被闪避
	//判定结论

	//结算数值
	UPROPERTY(BlueprintReadOnly, Category = "Battle") double Damage = 0.0; //本次伤害值
	UPROPERTY(BlueprintReadOnly, Category = "Battle") double HpLoss = 0.0; //实际扣血量
	UPROPERTY(BlueprintReadOnly, Category = "Battle") double ShieldAbsorbed = 0.0; //被护盾吸收量
	//结算数值
};

//战斗输入属性，覆盖四维 + 六维六抗 + 增减伤 + 治疗加成，概率与倍率统一万分比口径
USTRUCT(BlueprintType)
struct FBattleAttributeValues
{
	GENERATED_BODY()

	//基础四维
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Base") double Attack = 600.0; //攻击力
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Base") double Defense = 300.0; //防御力
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Base") double MaxHp = 20000.0; //最大生命值
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Base") double Speed = 100.0; //速度
	//基础四维

	//动态资源
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Resource") double MaxEnergy = 10000.0; //能量上限
	//动态资源

	//六大战斗属性
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Rate") double Crit = 0.0; //暴击
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Rate") double Combo = 0.0; //连击
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Rate") double Dodge = 0.0; //闪避
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Rate") double Counter = 0.0; //反击
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Rate") double Stun = 0.0; //击晕
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Rate") double LifeSteal = 0.0; //吸血
	//六大战斗属性

	//六大对应抗性
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Anti") double AntiCrit = 0.0; //抗暴击
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Anti") double AntiCombo = 0.0; //抗连击
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Anti") double AntiDodge = 0.0; //抗闪避
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Anti") double AntiCounter = 0.0; //抗反击
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Anti") double AntiStun = 0.0; //抗击晕
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Anti") double AntiLifeSteal = 0.0; //抗吸血
	//六大对应抗性

	//伤害与治疗修正
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Modifier") double CritDamageBonus = 0.0; //暴击伤害加成
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Modifier") double CritDamageReduction = 0.0; //暴击伤害减免
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Modifier") double FinalBonus = 0.0; //最终增伤
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Modifier") double FinalReduction = 0.0; //最终减伤
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Modifier") double PetDamageBonus = 0.0; //灵兽增伤
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Modifier") double PetDamageReduction = 0.0; //灵兽减伤
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Modifier") double HealBonus = 0.0; //治疗加成，可为负
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Modifier") double EnergyRegen = 0.0; //充能效率加成，万分比
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Modifier") double HPRegen = 0.0; //每回合回复，按最大生命万分比
	//伤害与治疗修正
};

class UDataTable;

//单个参战单位输入（主角，怪物，灵宠共用）
USTRUCT(BlueprintType)
struct FBattleUnitData
{
	GENERATED_BODY()

	//标识与外观
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FName UnitName; //单位显示名
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Visual", meta = (Categories = "Unit.Spine")) FGameplayTag SpineTag; //骨骼标签
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Visual") float VisualScale = 1.0f; //舞台体型缩放
	//标识与外观

	//属性与技能
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") FBattleAttributeValues Attributes; //单位属性
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle", meta = (Categories = "Battle.Trick,Battle.Occultism")) TArray<FGameplayTag> BattleSkillTags; //本局该单位授予的全部战斗GA标签
	//属性与技能

	//身份
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Role") bool bIsHero = false; //是否主角，主角死亡即判负
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Role") bool bIsSummon = false; //是否战内召唤物
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Role") bool bIsCompanion = false; //是否从属单位（灵宠或召唤物），伤害按主人攻击结算
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle|Role") double SkillDamageScale = 1.0; //招式星级伤害系数，只放大招式自身倍率
	//身份
};

//单方阵营战斗输入
USTRUCT(BlueprintType)
struct FBattleTeamData
{
	GENERATED_BODY()

	//参战单位
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle", meta = (Categories = "Battle.Unit")) TMap<FGameplayTag, FBattleUnitData> Units; //该阵营全部参战单位
	//参战单位
};

//双方战斗输入
USTRUCT(BlueprintType)
struct FStartBattleData
{
	GENERATED_BODY()

	//双方输入
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") TMap<EBattleTeam, FBattleTeamData> TeamDatas; //Key为阵营，Value为该阵营输入
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Battle") int32 RoundCap = 30; //回合上限
	//双方输入
};

//战斗结算摘要
USTRUCT(BlueprintType)
struct FBattleResult
{
	GENERATED_BODY()

	//结算摘要
	UPROPERTY(BlueprintReadWrite, Category = "Battle") EBattleEndReason Reason = EBattleEndReason::Error; //结束原因
	UPROPERTY(BlueprintReadWrite, Category = "Battle") EBattleTeam Winner = EBattleTeam::Invalid; //胜方阵营
	UPROPERTY(BlueprintReadWrite, Category = "Battle") int32 EndRound = 0; //结束回合
	UPROPERTY(BlueprintReadWrite, Category = "Battle") int32 MaxRound = 0; //回合上限
	//结算摘要
};
