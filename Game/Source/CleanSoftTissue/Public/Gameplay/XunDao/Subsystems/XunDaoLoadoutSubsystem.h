#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Gameplay/XunDao/XunDaoTypes.h"
#include "XunDaoLoadoutSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FXunDaoLoadoutChanged); //配装编辑态变更

//配装编辑态与下一场快照
UCLASS()
class CLEANSOFTTISSUE_API UXunDaoLoadoutSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	//生命周期
	virtual void Initialize(FSubsystemCollectionBase& Collection) override; //初始化12部位空槽与默认比较属性
	//生命周期

	//获取
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout", meta = (WorldContext = "WorldContextObject")) static UXunDaoLoadoutSubsystem* Get(const UObject* WorldContextObject); //按世界上下文获取子系统
	//获取

	//装备
	const TArray<FXunDaoEquipmentInstance>& GetEquipment() const { return Equipment; } //取12部位装备
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") FXunDaoStatBlock GetEquipmentStats() const; //汇总当前装备属性
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") EXunDaoEquipAction EvaluateEquipment(const FXunDaoEquipmentInstance& NewEquipment, FXunDaoEquipmentInstance& OutOldEquipment); //按空位或支配不等式判定新装备去向
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") void CommitEquipDecision(bool bReplaceWithNew); //处理手动二选一结果
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") bool HasPendingEquipDecision() const { return PendingEquip.IsValid(); } //是否存在待决装备
	const FXunDaoEquipmentInstance& GetPendingEquip() const { return PendingEquip; } //取待决新装备
	const FXunDaoEquipmentInstance& GetPendingOldEquip() const { return PendingOldEquip; } //取待决件对应的旧装备
	//装备

	//自动装配
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") void SetAutoEquipEnabled(bool bEnabled); //开关自动装配
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") bool IsAutoEquipEnabled() const { return bAutoEquipEnabled; } //查询自动装配开关
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") void SetSelectedFilterStats(const TArray<EXunDaoStat>& InStats); //设置参与比较的属性集合
	const TArray<EXunDaoStat>& GetSelectedFilterStats() const { return SelectedFilterStats; } //取参与比较的属性集合
	//自动装配

	//招式与秘法
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") FName GetEquippedSkillID() const { return EquippedSkillID; } //取已装配招式
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") int32 GetSkillStar(FName SkillID) const; //取招式星级
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") bool IsSkillUnlocked(FName SkillID) const; //招式是否已解锁
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") bool EquipSkill(FName SkillID); //装配招式，免费切换
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") TArray<FXunDaoSecretArtSlot> GetSecretArts() const { return SecretArts; } //取三槽秘法
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") int32 GetSecretArtStar(FName ArtID) const; //取秘法星级
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") bool IsSecretArtUnlocked(FName ArtID) const; //秘法是否已解锁
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") bool EquipSecretArt(int32 SlotIndex, FName ArtID); //装配秘法到指定槽位
	//招式与秘法

	//灵宠
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") FName GetEquippedPetID() const { return EquippedPetID; } //取出战灵宠
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") EXunDaoPetPosition GetPetPosition() const { return PetPosition; } //取灵宠站位
	UFUNCTION(BlueprintPure, Category = "XunDao|Loadout") bool IsPetUnlocked(FName PetID) const; //灵宠是否已解锁
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") bool SetPetDeployment(FName PetID, EXunDaoPetPosition Position); //设置出战灵宠与站位
	//灵宠

	//养成解锁与升星
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") bool UnlockOrStarUpSkill(FName SkillID, int32 MaxStar, int32& OutStar, bool& bOutNewUnlock); //招式解锁或升星
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") bool UnlockOrStarUpSecretArt(FName ArtID, int32 MaxStar, int32& OutStar, bool& bOutNewUnlock); //秘法解锁或升星
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") bool UnlockPet(FName PetID, bool& bOutNewUnlock); //解锁灵宠
	//养成解锁与升星

	//快照
	UFUNCTION(BlueprintCallable, Category = "XunDao|Loadout") FXunDaoBattleSnapshot BuildBattleSnapshot() const; //生成下一场生效的不可变快照
	//快照

	//事件
	UPROPERTY(BlueprintAssignable, Category = "XunDao|Loadout") FXunDaoLoadoutChanged OnLoadoutChanged; //配装编辑态变更
	//事件

private:

	//工具
	int32 GetSlotIndex(EXunDaoEquipSlot Slot) const; //部位转数组下标
	bool IsStrictlyBetter(const FXunDaoEquipmentInstance& Candidate, const FXunDaoEquipmentInstance& Reference) const; //严格支配不等式
	void ApplyEquipmentToSlot(const FXunDaoEquipmentInstance& EquipInstance); //写入指定部位
	//工具

	//装备与自动装配
	TArray<FXunDaoEquipmentInstance> Equipment; //12部位装备
	FXunDaoEquipmentInstance PendingEquip; //待手动二选一的新装备
	FXunDaoEquipmentInstance PendingOldEquip; //待手动二选一的旧装备
	bool bAutoEquipEnabled = false; //自动装配开关
	TArray<EXunDaoStat> SelectedFilterStats; //参与自动比较的属性集合
	//装备与自动装配

	//招式与秘法
	FName EquippedSkillID = NAME_None; //已装配招式
	TArray<FXunDaoSecretArtSlot> SecretArts; //三槽秘法
	TMap<FName, int32> SkillStars; //招式星级表
	TMap<FName, int32> SecretArtStars; //秘法星级表
	//招式与秘法

	//灵宠
	FName EquippedPetID = NAME_None; //出战灵宠
	EXunDaoPetPosition PetPosition = EXunDaoPetPosition::NotDeployed; //灵宠站位
	TSet<FName> UnlockedPets; //已解锁灵宠
	//灵宠
};
