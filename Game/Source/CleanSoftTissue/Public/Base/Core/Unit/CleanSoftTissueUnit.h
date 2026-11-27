#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Base/Core/Unit/Component/CleanSoftTissueUnitVisualComponent.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "CleanSoftTissueUnit.generated.h"

class UAbilitySystemComponent;
class UCleanSoftTissueAbilitySystemComponent;
class UCleanSoftTissueSpineRegistryAsset;

//通用单位按GameplayTag执行动作的委托, 由具体玩法组件按需绑定以保持Base层与玩法层单向解耦
DECLARE_DELEGATE_RetVal_OneParam(bool, FCleanSoftTissueUnitActionHandler, const FGameplayTag&);

//跨玩法通用2D单位抽象基类
UCLASS(Abstract)
class CLEANSOFTTISSUE_API ACleanSoftTissueUnit : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:

	ACleanSoftTissueUnit();

	//ASC
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override; //返回unit技能系统组件
	UCleanSoftTissueAbilitySystemComponent* GetUnitAbilitySystemComponent() const; 	//返回通用ASC具体类型
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Ability") TObjectPtr<UCleanSoftTissueAbilitySystemComponent> AbilitySystemComponent; //Unit默认持有的通用GAS组件
	//ASC

	//Spine
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") bool ApplySpineByTag(const FGameplayTag& InSpineTag); //按GameplayTag找到并应用Spine骨骼
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") FGameplayTag GetSpineTag() const; //获取当前应用的骨骼标签
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") bool PlayAnimationByName(FName AnimationName, bool bLoop); //按统一约定名称播放2D动作(idle/attack/hit/dead)
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") UCleanSoftTissueUnitVisualComponent* GetVisualComponent() const; //获取2D视觉表现组件
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Visual") TObjectPtr<UCleanSoftTissueUnitVisualComponent> VisualComponent; //2D视觉表现组件
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Unit|Visual") TObjectPtr<UCleanSoftTissueSpineRegistryAsset> SpineRegistry = nullptr; //GameplayTag到Spine骨骼DA
	//Spine

	//Facing
	UFUNCTION(BlueprintCallable, Category = "Unit|Visual") void SetFacing(ECleanSoftTissueUnitFacing InFacing); //切换2D视觉朝向
	UFUNCTION(BlueprintPure, Category = "Unit|Visual") ECleanSoftTissueUnitFacing GetFacing() const; //查询当前2D视觉朝向
	//Facing

	//单位显示名
	void SetUnitDisplayName(const FString& InDisplayName); //设置单位显示名
	const FString& GetUnitDisplayName() const; //获取单位显示名
	//单位显示名

	//动作执行委托插座
	bool ExecuteActionByTag(const FGameplayTag& ActionTag); //按标签转发执行当前玩法绑定的单位动作, 未绑定或执行失败返回false
	void SetActionHandler(FCleanSoftTissueUnitActionHandler InActionHandler); //绑定当前玩法的动作执行回调
	void ClearActionHandler(); //解绑当前玩法的动作执行回调
	//动作执行委托插座

protected:

	//组件初始化后立即绑定ASC宿主信息, 不依赖BeginPlay时序
	virtual void PostInitializeComponents() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit") FString UnitDisplayName; //显示名
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Unit|Visual") FGameplayTag SpineTag; //当前应用的骨骼标签

private:

	FCleanSoftTissueUnitActionHandler ActionHandler; //当前挂载玩法绑定的动作执行委托
};
