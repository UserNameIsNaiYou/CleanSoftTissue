#pragma once

#include "CoreMinimal.h"
#include "Base/Support/UI/CleanSoftTissueUITypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CleanSoftTissueUISubsystem.generated.h"

class UUserWidget;
class UDataTable;

//UI子系统
UCLASS(blueprintable)
class CLEANSOFTTISSUE_API UCleanSoftTissueUISubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	//获取UI子系统
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI", meta=(WorldContext="WorldContextObject"))
	static UCleanSoftTissueUISubsystem* Get(const UObject* WorldContextObject);
	static UCleanSoftTissueUISubsystem* GetGlobal();
	//获取UI子系统

	//UIList数据表
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") void SetUIListPath(const FString& InPath);
	//UIList数据表

	//增删改查
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") void ShowUI(FName KeyName);
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") void HideUI(FName KeyName);
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") UUserWidget* GetWidget(FName KeyName);
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") bool IsWidgetVisible(FName KeyName);
	//增删改查

	//Debug
	void DebugDump();
	//Debug

	//子系统生命周期
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//子系统生命周期

private:

	//工具函数
	const FUIListRow* FindUIListRow(FName KeyName) const;
	UUserWidget* CreateView(FName KeyName);
	void LoadUIList();
	void DestroyAllViews();
	//工具函数

	//变量
	UPROPERTY() TObjectPtr<UDataTable> UIListTable; //UIList数据表实例
	UPROPERTY() TMap<FName, FCurrentEnabledUI> CurrentEnabledUI; //当前使用的所有UI
	UPROPERTY(EditDefaultsOnly) FString UIListPath; //UIList数据表资产路径
	//变量
};
