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
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI", meta=(WorldContext="WorldContextObject")) static UCleanSoftTissueUISubsystem* Get(const UObject* WorldContextObject); //按世界上下文获取UI子系统
	static UCleanSoftTissueUISubsystem* GetGlobal(); //按全局实例获取UI子系统
	//获取UI子系统

	//UIList数据表
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") void SetUIListPath(const FString& InPath); //设置UIList数据表资产路径
	//UIList数据表

	//增删改查
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") void ShowUI(FName KeyName); //显示指定UI
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") UUserWidget* ShowNativeUI(FName KeyName, TSubclassOf<UUserWidget> WidgetClass, int32 ZOrder = 0); //按原生UUserWidget类创建并显示UI
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") void HideUI(FName KeyName); //隐藏指定UI
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") UUserWidget* GetWidget(FName KeyName); //获取指定UI实例
	UFUNCTION(BlueprintCallable, Category="CleanSoftTissue|UI") bool IsWidgetVisible(FName KeyName); //查询指定UI是否可见
	//增删改查

	//Debug
	void DebugDump(); //打印当前UI状态
	//Debug

	//子系统生命周期
	virtual void Initialize(FSubsystemCollectionBase& Collection) override; //初始化子系统
	virtual void Deinitialize() override; //反初始化子系统
	//子系统生命周期

private:

	//工具函数
	const FUIListRow* FindUIListRow(FName KeyName) const; //按KeyName查UIList行
	UUserWidget* CreateView(FName KeyName); //创建UI实例
	void LoadUIList(); //加载UIList数据表
	void DestroyAllViews(); //销毁全部UI实例
	//工具函数

	//变量
	UPROPERTY() TObjectPtr<UDataTable> UIListTable = nullptr; //UIList数据表实例
	UPROPERTY() TMap<FName, FCurrentEnabledUI> CurrentEnabledUI = {}; //当前使用的所有UI
	UPROPERTY(EditDefaultsOnly) FString UIListPath = FString(); //UIList数据表资产路径
	//变量
};
