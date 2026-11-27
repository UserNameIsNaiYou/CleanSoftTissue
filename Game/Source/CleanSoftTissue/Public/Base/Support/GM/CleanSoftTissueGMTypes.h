#pragma once

#include "CoreMinimal.h"
#include "GameplayTags.h"
#include "CleanSoftTissueGMTypes.generated.h"

//GM系统公共数据结构

//GM回调
DECLARE_DYNAMIC_DELEGATE_OneParam(FGMCommandHandlerSig, const TArray<FString>&, Args);

//GM传入参数可以有什么类型
UENUM(BlueprintType)
enum class EGMParamType : uint8
{
	Bool,        //bool
	Int,         //整数文本
	Float,       //浮点文本
	Enum,        //枚举
	String,      //原样透传
	ActorPath,   //资产/对象软引用路径
};

//GM传入参数定义
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FGMParamDefinition
{
	GENERATED_BODY()

	//参数名
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param")
	FName Name;

	//参数类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param")
	EGMParamType Type = EGMParamType::String;

	//执行时必须给值且非空
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param")
	bool bRequired = true;

	//可选参数的默认值
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param")
	FString DefaultValue;

	//是否检查区间
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param")
	bool bHasRange = false;

	//区间最小值
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param", meta = (EditCondition = "bHasRange"))
	double Min = 0.0;

	//区间最大值
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param", meta = (EditCondition = "bHasRange"))
	double Max = 0.0;

	//枚举数组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param")
	TArray<FString> EnumValues;

	//检查参数是否规范 Raw原始文本 OutNormalized规范化后的参数结果 OutError错误描述
	bool ValidateRaw(const FString& Raw, FString& OutNormalized, FString& OutError) const;

	//获取默认值
	bool GetPrefillValue(FString& OutValue) const;
};

//GM命令定义
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FGMCommandDesc
{
	GENERATED_BODY()

	//全局唯一命令标识
	//也是GM菜单路径
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Command")
	FGameplayTag GMGamePlayTag;

	//GM显示名称
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Command")
	FText DisplayName;

	//GM参数数组
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Command")
	TArray<FGMParamDefinition> ParamDefinitionTArray;
};

//GM注册表里的一条完整记录
USTRUCT()
struct FGMCommandEntry
{
	GENERATED_BODY()

	//GM 描述
	UPROPERTY()
	FGMCommandDesc Desc;

	//GM注册者
	UPROPERTY()
	TWeakObjectPtr<UObject> OwnerObject;

	//动态委托,指向实际干活的UFUNCTION
	FGMCommandHandlerSig Handler;
};
