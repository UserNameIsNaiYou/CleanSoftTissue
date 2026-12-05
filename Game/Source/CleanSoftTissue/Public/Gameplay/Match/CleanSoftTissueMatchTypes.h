#pragma once

#include "CoreMinimal.h"
#include "CleanSoftTissueMatchTypes.generated.h"

//对局阶段枚举
UENUM(BlueprintType)
enum class ECleanSoftTissueMatchPhase : uint8
{
	None UMETA(DisplayName = "无对局"),
	Build UMETA(DisplayName = "商店备战"),
	WaitingOpponent UMETA(DisplayName = "等待对手"),
	Watch UMETA(DisplayName = "战报演出"),
	Finished UMETA(DisplayName = "对局结算"),
	Abandoned UMETA(DisplayName = "已放弃"),
};

//玩家登录档案
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueUserProfile
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match|Auth") FString UserId; //玩家唯一标识
	UPROPERTY(BlueprintReadOnly, Category = "Match|Auth") FString DisplayName; //玩家昵称
	UPROPERTY(BlueprintReadOnly, Category = "Match|Auth") FString ActiveMatchId; //当前未结束对局编号
	UPROPERTY(BlueprintReadOnly, Category = "Match|Auth") int32 EloRating = 1000; //随机匹配积分
	UPROPERTY(BlueprintReadOnly, Category = "Match|Auth") bool bLoggedIn = false; //是否已登录服务端
};

//玩家随机匹配战绩与幽灵池统计
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissuePlayerStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") int32 EloRating = 1000; //随机匹配积分
	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") int32 TotalMatches = 0; //累计随机匹配局数
	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") int32 TotalTenWins = 0; //累计十胜通关次数
	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") int32 BattleWins = 0; //累计小局胜场
	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") int32 BattleLosses = 0; //累计小局败场
	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") double WinRatePct = 0.0; //小局胜率百分比
	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") int32 CurrentWinStreak = 0; //当前连胜
	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") int32 BestWinStreak = 0; //历史最高连胜
	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") int32 GhostPoolCount = 0; //幽灵池当前快照总数
	UPROPERTY(BlueprintReadOnly, Category = "Match|Stats") bool bLoaded = false; //是否已从服务端拉取过统计
};

//历史单场战报摘要
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueBattleHistoryItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match|History") FString BattleId; //战报编号
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") int32 Turn = 1; //所在回合
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") FString WinnerSide; //胜方（Myself/Enemy）
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") FString OpponentName; //对手名称
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") bool bOpponentIsGhost = false; //对手是否为真人幽灵
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") int64 CreatedAt = 0; //生成时间戳
};

//历史对局摘要
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueMatchHistoryItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match|History") FString MatchId; //对局编号
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") FString Mode; //玩法模式（solo/match/duo）
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") FString State; //对局状态
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") FString Outcome; //终局结论
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") int32 CurrentTurn = 1; //最终回合
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") int32 Lives = 5; //剩余心数
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") int32 MaxLives = 5; //最大心数
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") int32 Victories = 0; //胜场
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") int32 TargetVictories = 10; //目标胜场
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") int32 Losses = 0; //败场
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") TArray<FString> BattleIds; //战报编号列表
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") TArray<FCleanSoftTissueBattleHistoryItem> Battles; //战报明细列表
	UPROPERTY(BlueprintReadOnly, Category = "Match|History") int64 UpdatedAt = 0; //更新时间戳
};

//单个商店货架槽位
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueShopSlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") int32 SlotIndex = 0; //槽位索引
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") FString ItemKind; //品类（pet/trick/occultism/pill）
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") FString ItemTag; //配置标签
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") FString DisplayName; //显示名称
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") FString Description; //简短描述
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") FString IconPath; //图标路径
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") int32 ShopTier = 1; //品阶（1~5）
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") int32 Price = 3; //售价
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") bool bFrozen = false; //是否已冻结
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") bool bSold = false; //是否已售出
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") bool bCanUpgrade = false; //购买后是否触发同名升星
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") int32 CurrentStar = 0; //当前已持有星级
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") FString StatTag; //丹药加成属性标签
	UPROPERTY(BlueprintReadOnly, Category = "Match|Shop") double AddFlatValue = 0.0; //丹药固定加成值
};

//已持有构筑条目（灵宠，招式或秘术）
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueOwnedItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString ItemKind; //品类
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString ItemTag; //配置标签
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString DisplayName; //显示名称
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString Description; //描述
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString IconPath; //图标路径
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 ShopTier = 1; //品阶
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 Star = 1; //星级（1~3）
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 SellPrice = 1; //卖出返还金币
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double BonusAttack = 0.0; //攻击加成
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double BonusDefense = 0.0; //防御加成
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double BonusMaxHP = 0.0; //气血加成
};

//下回合对手情报预览
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueNextOpponentInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") bool bValid = false; //是否存在预览信息
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString DisplayName; //对手名称
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString CharacterTag; //角色标签
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString IconPath; //头像路径
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") bool bIsBoss = false; //是否妖王关
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") bool bIsGhost = false; //是否为幽灵池对手
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString SourceLabel; //对手来源标签
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double Attack = 0.0; //攻击力
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double Defense = 0.0; //防御力
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double MaxHP = 0.0; //最大气血
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double Speed = 0.0; //速度
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString PetName; //敌方灵宠名
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString ActiveTrickName; //敌方绝技名
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 OccultismCount = 0; //敌方秘术数
};

//当前回合商店与构筑快照
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueBuildModel
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 Turn = 1; //当前回合
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 ShopTier = 1; //商店等级（1~5）
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 Gold = 10; //当前金币
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 FreeRolls = 1; //剩余免费刷新
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 RollCost = 1; //刷新耗金
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 MaxOccultismSlots = 6; //秘术槽上限
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") int32 PillsConsumed = 0; //已服丹药数
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FString HeroName; //主角名
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double HeroAttack = 0.0; //有效攻击
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double HeroDefense = 0.0; //有效防御
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double HeroMaxHP = 0.0; //有效气血
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double HeroSpeed = 0.0; //有效速度
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double BonusAttack = 0.0; //累计攻击加成
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double BonusDefense = 0.0; //累计防御加成
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double BonusMaxHP = 0.0; //累计气血加成
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") double BonusSpeed = 0.0; //累计速度加成
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") bool bHasPet = false; //是否持有灵宠
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FCleanSoftTissueOwnedItem Pet; //当前灵宠
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") bool bHasActiveTrick = false; //是否持有主动招式
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FCleanSoftTissueOwnedItem ActiveTrick; //当前主动招式
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") TArray<FCleanSoftTissueOwnedItem> Occultisms; //已携秘术列表
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") TArray<FCleanSoftTissueShopSlot> ShopSlots; //商店5格货架
	UPROPERTY(BlueprintReadOnly, Category = "Match|Build") FCleanSoftTissueNextOpponentInfo NextOpponent; //下回合对手情报
};

//双人好友房间模型
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueRoomInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") FString RoomCode; //4位房间码
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") FString Status; //房间状态（waiting/in_match/closed）
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") FString HostUserId; //房主用户编号
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") FString HostDisplayName; //房主昵称
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") FString GuestUserId; //客方用户编号
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") FString GuestDisplayName; //客方昵称
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") FString MatchId; //开局后的对局编号
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") int32 MaxLives = 6; //本房初始道心数
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") int32 TurnDurationSec = 60; //单回合备战倒计时秒数
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") bool bIsHost = false; //当前玩家是否为房主
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") bool bCanStart = false; //是否满足房主开局条件
	UPROPERTY(BlueprintReadOnly, Category = "Match|Room") bool bInRoom = false; //当前是否处于有效等待房间中
};

//当前对局元数据快照
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FCleanSoftTissueMatchModel
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match") FString MatchId; //对局编号
	UPROPERTY(BlueprintReadOnly, Category = "Match") FString Mode; //玩法模式（solo/match/duo）
	UPROPERTY(BlueprintReadOnly, Category = "Match") ECleanSoftTissueMatchPhase Phase = ECleanSoftTissueMatchPhase::None; //当前阶段
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 CurrentTurn = 1; //当前回合
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 MaxLives = 5; //最大生命心数
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 TargetVictories = 10; //通关目标胜场
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 Lives = 5; //剩余心数
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 Victories = 0; //累计胜场
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 Losses = 0; //累计败场
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 Version = 0; //乐观锁版本号
	UPROPERTY(BlueprintReadOnly, Category = "Match") FString LastBattleId; //最近一场战报编号
	UPROPERTY(BlueprintReadOnly, Category = "Match") FString Outcome; //终局结论（victory/defeat/abandoned）
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 TurnDurationSec = 0; //双人模式单回合倒计时秒数
	UPROPERTY(BlueprintReadOnly, Category = "Match") int64 TurnEndUnixMs = 0; //当前阶段截止服务端毫秒时间戳
	UPROPERTY(BlueprintReadOnly, Category = "Match") int64 ServerUnixMs = 0; //响应下发时服务端毫秒时间戳
	UPROPERTY(BlueprintReadOnly, Category = "Match") FString OpponentName; //双人模式对手昵称
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 OpponentLives = 0; //双人模式对手剩余心数
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 OpponentMaxLives = 0; //双人模式对手最大心数
	UPROPERTY(BlueprintReadOnly, Category = "Match") int32 OpponentVictories = 0; //双人模式对手累计胜场
	UPROPERTY(BlueprintReadOnly, Category = "Match") bool bOpponentReady = false; //双人模式对手是否已就绪
	UPROPERTY(BlueprintReadOnly, Category = "Match") FString OpponentState; //双人模式对手当前阶段
	UPROPERTY(BlueprintReadOnly, Category = "Match") FString RoomCode; //双人模式所属房间码
	UPROPERTY(BlueprintReadOnly, Category = "Match") bool bHasActiveMatch = false; //是否已加载有效对局
};
