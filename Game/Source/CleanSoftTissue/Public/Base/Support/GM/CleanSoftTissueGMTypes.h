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

	//参数定义
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param") FName Name; //参数名
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param") EGMParamType Type = EGMParamType::String; //参数类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param") bool bRequired = true; //执行时给值且非空
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param") FString DefaultValue; //可选参数的默认值
	//参数定义

	//区间与枚举
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param") bool bHasRange = false; //是否检查区间
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param", meta = (EditCondition = "bHasRange")) double Min = 0.0; //区间最小值
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param", meta = (EditCondition = "bHasRange")) double Max = 0.0; //区间最大值
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Param") TArray<FString> EnumValues; //枚举数组
	//区间与枚举

	//校验
	bool ValidateRaw(const FString& Raw, FString& OutNormalized, FString& OutError) const; //检查参数是否规范
	bool GetPrefillValue(FString& OutValue) const; //获取默认值
	//校验
};

//GM命令定义
USTRUCT(BlueprintType)
struct CLEANSOFTTISSUE_API FGMCommandDesc
{
	GENERATED_BODY()

	//命令描述
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Command") FGameplayTag GMGamePlayTag; //全局唯一命令标识，也是GM菜单路径
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Command") FText DisplayName; //GM显示名称
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GM|Command") TArray<FGMParamDefinition> ParamDefinitionTArray; //GM参数数组
	//命令描述
};

//GM注册表里的一条完整记录
USTRUCT()
struct FGMCommandEntry
{
	GENERATED_BODY()

	//注册记录
	UPROPERTY() FGMCommandDesc Desc; //GM描述
	UPROPERTY() TWeakObjectPtr<UObject> OwnerObject; //GM注册者
	FGMCommandHandlerSig Handler; //动态委托，指向实际干活的UFUNCTION
	//注册记录
};
