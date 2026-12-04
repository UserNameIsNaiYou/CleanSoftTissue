#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Base/Core/Unit/Visual/CleanSoftTissueUnitVisualComponent.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueUnit.generated.h"

class UCleanSoftTissueAbilitySystemComponent;
class UCleanSoftTissueUnitAttributeSet;

//跨玩法通用2D单位抽象角色基类
UCLASS(Abstract)
class CLEANSOFTTISSUE_API ACleanSoftTissueUnit : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:

	//初始化
	ACleanSoftTissueUnit(); //构造
	virtual void PostInitializeComponents() override; //组件初始化时机
	//初始化

	//GamePlayTag
	void ApplyGamePlayTag(const FGameplayTag& InGamePlayTag); //应用GamePlayTag
	//GamePlayTag

	//ASC与面板属性集
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override; //返回unit技能系统组件
	UCleanSoftTissueAbilitySystemComponent* GetUnitAbilitySystemComponent() const; //返回通用ASC具体类型
	UFUNCTION(BlueprintPure, Category = "Unit|Ability") UCleanSoftTissueUnitAttributeSet* GetUnitAttributeSet() const; //返回通用面板属性
	//ASC与面板属性集

	//AttributeSet
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Ability") TObjectPtr<UCleanSoftTissueAbilitySystemComponent> AbilitySystemComponent; //Unit默认持有的通用GAS组件
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Ability") TObjectPtr<UCleanSoftTissueUnitAttributeSet> UnitAttributeSet; //Unit默认持有的跨玩法面板属性集
	//AttributeSet

	//Spine
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") UCleanSoftTissueUnitVisualComponent* GetVisualComponent() const; //获取2D视觉表现组件
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Visual") TObjectPtr<UCleanSoftTissueUnitVisualComponent> VisualComponent; //2D视觉表现组件
	//Spine

	//DisplayName
	void SetUnitDisplayName(const FString& InDisplayName); //设置单位显示名
	const FString& GetUnitDisplayName() const; //获取单位显示名
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit") FString UnitDisplayName; //显示名
	//DisplayName

protected:

	//当前标签
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Visual") FGameplayTag GamePlayTag = FGameplayTag(); //当前Unit应用的标签
	//当前标签

private:

	//ASC就绪
	void EnsureAbilitySystemReady(); //确保通用ASC宿主信息与默认面板属性集已完成注册
	//ASC就绪

};
