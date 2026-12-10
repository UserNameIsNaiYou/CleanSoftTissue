#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "XunDaoTypes.generated.h"

//稀有度
UENUM(BlueprintType)
enum class EXunDaoRarity : uint8
{
	Common UMETA(DisplayName = "凡品"),
	Rare UMETA(DisplayName = "灵品"),
	Epic UMETA(DisplayName = "玄品"),
	Legendary UMETA(DisplayName = "道品"),
};

//装备属性种类
UENUM(BlueprintType)
enum class EXunDaoStat : uint8
{
	Attack UMETA(DisplayName = "攻击"),
	MaxHP UMETA(DisplayName = "生命"),
	Defense UMETA(DisplayName = "防御"),
	CritRate UMETA(DisplayName = "暴击率"),
	CritDamage UMETA(DisplayName = "暴击伤害"),
	Speed UMETA(DisplayName = "速度"),
	EnergyRegen UMETA(DisplayName = "充能"),
	DamageReduction UMETA(DisplayName = "减伤"),
	LifeSteal UMETA(DisplayName = "吸血"),
	HPRegen UMETA(DisplayName = "回血"),
};

//装备部位
UENUM(BlueprintType)
enum class EXunDaoEquipSlot : uint8
{
	Slot01 UMETA(DisplayName = "部位一"),
	Slot02 UMETA(DisplayName = "部位二"),
	Slot03 UMETA(DisplayName = "部位三"),
	Slot04 UMETA(DisplayName = "部位四"),
	Slot05 UMETA(DisplayName = "部位五"),
	Slot06 UMETA(DisplayName = "部位六"),
	Slot07 UMETA(DisplayName = "部位七"),
	Slot08 UMETA(DisplayName = "部位八"),
	Slot09 UMETA(DisplayName = "部位九"),
	Slot10 UMETA(DisplayName = "部位十"),
	Slot11 UMETA(DisplayName = "部位十一"),
	Slot12 UMETA(DisplayName = "部位十二"),
};

//招式分类
UENUM(BlueprintType)
enum class EXunDaoSkillCategory : uint8
{
	SingleBurst UMETA(DisplayName = "单体爆发"),
	AreaOfEffect UMETA(DisplayName = "群攻"),
	DamageOverTime UMETA(DisplayName = "持续伤害"),
	HealShield UMETA(DisplayName = "治疗护盾"),
	Stun UMETA(DisplayName = "控制眩晕"),
};

//秘法触发器
UENUM(BlueprintType)
enum class EXunDaoSecretTrigger : uint8
{
	BattleStart UMETA(DisplayName = "战斗开始"),
	HealthThreshold UMETA(DisplayName = "血量阈值"),
	CombatEvent UMETA(DisplayName = "战斗事件"),
};

//秘法事件类型
UENUM(BlueprintType)
enum class EXunDaoCombatEvent : uint8
{
	OnCrit UMETA(DisplayName = "暴击后"),
	OnHitReceived UMETA(DisplayName = "受击后"),
	OnKill UMETA(DisplayName = "击杀后"),
};

//秘法效果类型
UENUM(BlueprintType)
enum class EXunDaoSecretEffect : uint8
{
	DamageBoost UMETA(DisplayName = "增伤"),
	Survival UMETA(DisplayName = "生存"),
	Counter UMETA(DisplayName = "反制"),
};

//抽卡池
UENUM(BlueprintType)
enum class EXunDaoPoolType : uint8
{
	Equipment UMETA(DisplayName = "装备池"),
	Skill UMETA(DisplayName = "招式池"),
	SecretArt UMETA(DisplayName = "秘法池"),
	Pet UMETA(DisplayName = "灵宠池"),
};

//召唤物插入位置
UENUM(BlueprintType)
enum class EXunDaoSummonInsert : uint8
{
	Front UMETA(DisplayName = "最前排"),
	Middle UMETA(DisplayName = "中间"),
	Back UMETA(DisplayName = "最后排"),
};

//灵宠站位
UENUM(BlueprintType)
enum class EXunDaoPetPosition : uint8
{
	NotDeployed UMETA(DisplayName = "不上阵"),
	InFrontOfHero UMETA(DisplayName = "主角前面"),
	BehindHero UMETA(DisplayName = "主角后面"),
};

//战斗阶段
UENUM(BlueprintType)
enum class EXunDaoBattleState : uint8
{
	Idle UMETA(DisplayName = "空闲"),
	Preparing UMETA(DisplayName = "准备"),
	Fighting UMETA(DisplayName = "战斗中"),
	DefeatReport UMETA(DisplayName = "失败战报"),
};

//装备装配结论
UENUM(BlueprintType)
enum class EXunDaoEquipAction : uint8
{
	EmptySlotEquipped UMETA(DisplayName = "空位直穿"),
	AutoEquipped UMETA(DisplayName = "自动替换"),
	AutoDiscarded UMETA(DisplayName = "自动分解"),
	NeedDecision UMETA(DisplayName = "等待手动二选一"),
};

//单条属性数值
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoStatValue
{
	GENERATED_BODY()

	//属性
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") EXunDaoStat Stat = EXunDaoStat::Attack; //属性种类
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double Value = 0.0; //属性数值
	//属性
};

//装备属性集合，按属性种类做O（1）读取
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoStatBlock
{
	GENERATED_BODY()

	//读取与累加
	double GetStat(EXunDaoStat Stat) const; //读取指定属性
	void AddStat(EXunDaoStat Stat, double Value); //累加指定属性
	void Clear(); //清零全部属性
	//读取与累加

	//属性表
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double Attack = 0.0; //攻击
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double MaxHP = 0.0; //生命
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double Defense = 0.0; //防御
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double CritRate = 0.0; //暴击率
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double CritDamage = 0.0; //暴击伤害
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double Speed = 0.0; //速度
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double EnergyRegen = 0.0; //充能
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double DamageReduction = 0.0; //减伤
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double LifeSteal = 0.0; //吸血
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Stat") double HPRegen = 0.0; //回血
	//属性表
};

//单件装备实例
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoEquipmentInstance
{
	GENERATED_BODY()

	//标识
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") FName EquipID = NAME_None; //装备基表行键
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") FText DisplayName; //显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") EXunDaoEquipSlot Slot = EXunDaoEquipSlot::Slot01; //所属部位
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") EXunDaoRarity Rarity = EXunDaoRarity::Common; //稀有度
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") int32 ItemLevel = 1; //物品等级
	//标识

	//属性
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") TArray<FXunDaoStatValue> Stats; //本件随机出的属性
	//属性

	//判定
	bool IsValid() const { return !EquipID.IsNone(); } //是否为空装备
	double GetStatValue(EXunDaoStat Stat) const; //读取本件指定属性
	//判定
};

//单条秘法装配
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoSecretArtSlot
{
	GENERATED_BODY()

	//装配
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Loadout") FName SecretArtID = NAME_None; //秘法行键
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Loadout") int32 Star = 0; //星级，0表示未解锁
	//装配
};

//下一场生效的配装快照，开战后只读
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoBattleSnapshot
{
	GENERATED_BODY()

	//装备
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Snapshot") TArray<FXunDaoEquipmentInstance> Equipment; //12部位装备
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Snapshot") FXunDaoStatBlock EquipmentStats; //装备属性汇总
	//装备

	//招式与秘法
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Snapshot") FName SkillID = NAME_None; //招式行键
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Snapshot") int32 SkillStar = 0; //招式星级
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Snapshot") TArray<FXunDaoSecretArtSlot> SecretArts; //最多三槽秘法
	//招式与秘法

	//灵宠
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Snapshot") FName PetID = NAME_None; //灵宠行键
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Snapshot") EXunDaoPetPosition PetPosition = EXunDaoPetPosition::NotDeployed; //灵宠站位
	//灵宠

	//数值
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Snapshot") double StarDamageScale = 1.0; //招式与秘法星级伤害系数
	//数值
};

//伤害占比条目
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoDamageShare
{
	GENERATED_BODY()

	//条目
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Report") FString UnitName; //友方单位名
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Report") double Damage = 0.0; //总伤害
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Report") double Percent = 0.0; //伤害占比，0到1
	//条目
};

//失败战报，只放客观数据
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoBattleReport
{
	GENERATED_BODY()

	//伤害
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Report") TArray<FXunDaoDamageShare> DamageShares; //各友方伤害占比
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Report") double HeroDamageTaken = 0.0; //主角总承伤
	//伤害

	//死因
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Report") FString KillerUnitName; //造成致命一击的敌方单位名
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Report") FString LethalSkillName; //致命一击的技能或普攻名
	//死因

	//结算
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Report") int32 Floor = 1; //失败所在层
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Report") int32 EndRound = 0; //结束回合
	//结算
};

//离线汇总邮件
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoOfflineMail
{
	GENERATED_BODY()

	//邮件体
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Mail") FName MailID = NAME_None; //邮件主键
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Mail") double OfflineSeconds = 0.0; //模拟离线时长
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Mail") double SpiritLightReward = 0.0; //灵光奖励
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Mail") TArray<FString> GameplayTips; //预留玩法扩展提示
	//邮件体

	//状态
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Mail") bool bClaimed = false; //是否已领取
	//状态
};

//抽卡结果单件
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoGachaResult
{
	GENERATED_BODY()

	//池与物品
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") EXunDaoPoolType PoolType = EXunDaoPoolType::Equipment; //来源池
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") FName ItemID = NAME_None; //物品行键
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") FText DisplayName; //显示名
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") EXunDaoRarity Rarity = EXunDaoRarity::Common; //稀有度
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") int32 ItemLevel = 1; //物品等级
	//池与物品

	//装备专用
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") FXunDaoEquipmentInstance Equipment; //抽到的装备实例
	//装备专用

	//结算说明
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") bool bNewUnlock = false; //是否首次解锁
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") bool bStarUp = false; //是否升星
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") int32 StarAfter = 0; //处理后星级
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") double SpiritLightRefund = 0.0; //返还灵光
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") bool bWaitingEquipDecision = false; //是否等待手动二选一
	UPROPERTY(BlueprintReadOnly, Category = "XunDao|Gacha") FString ResolveMessage; //单件展示说明
	//结算说明
};

//楼层配置行
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoFloorConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//关卡
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Floor") int32 FloorID = 1; //层号
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Floor") bool bIsBossFloor = false; //是否Boss层
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Floor") FString DisplayName; //层名
	//关卡

	//敌方阵容，从前排到后排，空标签表示该槽位不生成
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Floor") TArray<FGameplayTag> EnemyFormation; //敌方五个槽位
	//敌方阵容

	//产出与掉落
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Floor") double OnlineSpiritPerSec = 1.0; //挂机每秒灵光
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Floor") double FirstClearSpiritBonus = 10.0; //首通一次性灵光
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Floor") int32 DropItemLevel = 1; //掉落物品等级
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Floor") TArray<double> RarityWeights; //四档稀有度权重
	//产出与掉落
};

//装备基表行
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoEquipmentBaseRow : public FTableRowBase
{
	GENERATED_BODY()

	//标识
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") FText DisplayName; //显示名
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") EXunDaoEquipSlot Slot = EXunDaoEquipSlot::Slot01; //部位
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") FString IconPath; //图标PNG磁盘路径
	//标识

	//随机属性
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") TArray<EXunDaoStat> StatPool; //可随机属性池
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Equipment") int32 StatRollCount = 1; //随机属性条数
	//随机属性
};

//抽卡池配置行
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FXunDaoGachaPoolConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	//池
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Gacha") EXunDaoPoolType PoolType = EXunDaoPoolType::Equipment; //池类型
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Gacha") int32 UnlockFloor = 0; //解锁所需最高通关层
	//池

	//经济
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Gacha") double PullCost = 100.0; //单抽灵光
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Gacha") double DismantleReturnRate = 0.3; //分解返还比例
	//经济

	//保底
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Gacha") int32 SoftPityStart = 50; //软保底起始抽数
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Gacha") double SoftPityBonusPerPull = 0.02; //每抽递增高稀有度权重
	//保底

	//条目
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "XunDao|Gacha") TArray<FName> EntryIDs; //池内条目行键
	//条目
};
