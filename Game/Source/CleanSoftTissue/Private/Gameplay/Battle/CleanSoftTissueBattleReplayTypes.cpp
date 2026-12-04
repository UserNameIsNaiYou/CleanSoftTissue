#include "Gameplay/Battle/CleanSoftTissueBattleReplayTypes.h"

#include "Base/Support/Log/CleanSoftTissueLog.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	//读取数值字段，缺失时返回兜底值
	double ReadNumber(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName, double Fallback = 0.0)
	{
		double Value = Fallback;
		if (JsonObject.IsValid() && JsonObject->TryGetNumberField(FieldName, Value))
		{
			return Value;
		}
		return Fallback;
	}

	//读取文本字段
	FString ReadString(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName)
	{
		FString Value;
		if (JsonObject.IsValid() && JsonObject->TryGetStringField(FieldName, Value))
		{
			return Value;
		}
		return FString();
	}

	//读取名称字段
	FName ReadName(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName)
	{
		const FString Value = ReadString(JsonObject, FieldName);
		return Value.IsEmpty() ? NAME_None : FName(*Value);
	}

	//读取布尔字段
	bool ReadBool(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName)
	{
		bool Value = false;
		if (JsonObject.IsValid() && JsonObject->TryGetBoolField(FieldName, Value))
		{
			return Value;
		}
		return false;
	}

	//读取名称数组字段
	TArray<FName> ReadNameArray(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName)
	{
		TArray<FName> Result;
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!JsonObject.IsValid() || !JsonObject->TryGetArrayField(FieldName, Values) || !Values)
		{
			return Result;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			FString Text;
			if (Value.IsValid() && Value->TryGetString(Text) && !Text.IsEmpty())
			{
				Result.Add(FName(*Text));
			}
		}
		return Result;
	}

	//读取对象字段
	TSharedPtr<FJsonObject> ReadObject(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName)
	{
		const TSharedPtr<FJsonObject>* Value = nullptr;
		if (JsonObject.IsValid() && JsonObject->TryGetObjectField(FieldName, Value) && Value)
		{
			return *Value;
		}
		return nullptr;
	}

	//把阵营文本映射为阵营枚举
	EBattleTeam ParseTeam(const FString& Text)
	{
		if (Text == TEXT("Myself"))
		{
			return EBattleTeam::Myself;
		}
		if (Text == TEXT("Enemy"))
		{
			return EBattleTeam::Enemy;
		}
		return EBattleTeam::Invalid;
	}

	//把结束原因文本映射为结束原因枚举
	EBattleEndReason ParseEndReason(const FString& Text)
	{
		if (Text == TEXT("Success"))
		{
			return EBattleEndReason::Success;
		}
		if (Text == TEXT("Fail"))
		{
			return EBattleEndReason::Fail;
		}
		if (Text == TEXT("Timeout"))
		{
			return EBattleEndReason::Timeout;
		}
		if (Text == TEXT("Aborted"))
		{
			return EBattleEndReason::Aborted;
		}
		return EBattleEndReason::Error;
	}

	//解析单个单位快照
	bool ParseSnapshot(const TSharedPtr<FJsonObject>& JsonObject, FBattleReplayUnitSnapshot& OutSnapshot)
	{
		if (!JsonObject.IsValid())
		{
			return false;
		}
		OutSnapshot.UnitTag = ReadName(JsonObject, TEXT("unit_tag"));
		OutSnapshot.Team = ParseTeam(ReadString(JsonObject, TEXT("team")));
		OutSnapshot.DisplayName = ReadString(JsonObject, TEXT("display_name"));
		OutSnapshot.SpineTag = ReadName(JsonObject, TEXT("spine_tag"));
		OutSnapshot.Scale = static_cast<float>(ReadNumber(JsonObject, TEXT("scale"), 1.0));
		OutSnapshot.HP = ReadNumber(JsonObject, TEXT("hp"));
		OutSnapshot.MaxHP = ReadNumber(JsonObject, TEXT("max_hp"));
		OutSnapshot.Shield = ReadNumber(JsonObject, TEXT("shield"));
		OutSnapshot.Energy = ReadNumber(JsonObject, TEXT("energy"));
		OutSnapshot.MaxEnergy = ReadNumber(JsonObject, TEXT("max_energy"));
		OutSnapshot.Attack = ReadNumber(JsonObject, TEXT("attack"));
		OutSnapshot.Defense = ReadNumber(JsonObject, TEXT("defense"));
		OutSnapshot.Speed = ReadNumber(JsonObject, TEXT("speed"));
		OutSnapshot.States = ReadNameArray(JsonObject, TEXT("states"));
		return !OutSnapshot.UnitTag.IsNone();
	}

	//解析单条Buff描述
	FBattleReplayAppliedBuff ParseAppliedBuff(const TSharedPtr<FJsonObject>& JsonObject)
	{
		FBattleReplayAppliedBuff AppliedBuff;
		AppliedBuff.BuffID = static_cast<int32>(ReadNumber(JsonObject, TEXT("buff_id")));
		AppliedBuff.StatTag = ReadName(JsonObject, TEXT("stat_tag"));
		AppliedBuff.StateTag = ReadName(JsonObject, TEXT("state_tag"));
		AppliedBuff.ModifierOp = ReadName(JsonObject, TEXT("modifier_op"));
		AppliedBuff.Magnitude = ReadNumber(JsonObject, TEXT("magnitude"));
		AppliedBuff.Stacks = static_cast<int32>(ReadNumber(JsonObject, TEXT("stacks"), 1.0));
		AppliedBuff.Duration = static_cast<int32>(ReadNumber(JsonObject, TEXT("duration")));
		return AppliedBuff;
	}

	//解析单条结算结果
	bool ParseOutcome(const TSharedPtr<FJsonObject>& JsonObject, FBattleReplayOutcome& OutOutcome)
	{
		if (!JsonObject.IsValid())
		{
			return false;
		}
		OutOutcome.TargetTeam = ParseTeam(ReadString(JsonObject, TEXT("target_team")));
		OutOutcome.TargetUnitTag = ReadName(JsonObject, TEXT("target_unit_tag"));
		OutOutcome.bHit = ReadBool(JsonObject, TEXT("hit"));
		OutOutcome.bCrit = ReadBool(JsonObject, TEXT("crit"));
		OutOutcome.bDodged = ReadBool(JsonObject, TEXT("dodged"));
		OutOutcome.bStunned = ReadBool(JsonObject, TEXT("stunned"));
		OutOutcome.Damage = ReadNumber(JsonObject, TEXT("damage"));
		OutOutcome.ShieldAbsorbed = ReadNumber(JsonObject, TEXT("shield_absorbed"));
		OutOutcome.HPLoss = ReadNumber(JsonObject, TEXT("hp_loss"));
		OutOutcome.Heal = ReadNumber(JsonObject, TEXT("heal"));
		OutOutcome.ShieldGain = ReadNumber(JsonObject, TEXT("shield_gain"));
		OutOutcome.EnergyDelta = ReadNumber(JsonObject, TEXT("energy_delta"));
		OutOutcome.ExtraActionTag = ReadName(JsonObject, TEXT("extra_action_tag"));
		OutOutcome.SourceFlags = ReadNameArray(JsonObject, TEXT("source_flags"));
		OutOutcome.ProjectileEffectTag = ReadName(JsonObject, TEXT("projectile_effect_tag"));
		OutOutcome.HitEffectTag = ReadName(JsonObject, TEXT("hit_effect_tag"));
		OutOutcome.ActorHPAfter = ReadNumber(JsonObject, TEXT("actor_hp_after"));
		OutOutcome.ActorShieldAfter = ReadNumber(JsonObject, TEXT("actor_shield_after"));
		OutOutcome.ActorEnergyAfter = ReadNumber(JsonObject, TEXT("actor_energy_after"));
		OutOutcome.TargetHPAfter = ReadNumber(JsonObject, TEXT("target_hp_after"));
		OutOutcome.TargetShieldAfter = ReadNumber(JsonObject, TEXT("target_shield_after"));
		OutOutcome.TargetEnergyAfter = ReadNumber(JsonObject, TEXT("target_energy_after"));
		OutOutcome.TargetStates = ReadNameArray(JsonObject, TEXT("target_states"));

		const TArray<TSharedPtr<FJsonValue>>* BuffValues = nullptr;
		if (JsonObject->TryGetArrayField(TEXT("buffs"), BuffValues) && BuffValues)
		{
			for (const TSharedPtr<FJsonValue>& BuffValue : *BuffValues)
			{
				if (!BuffValue.IsValid())
				{
					continue;
				}
				const TSharedPtr<FJsonObject> BuffObject = BuffValue->AsObject();
				if (BuffObject.IsValid())
				{
					OutOutcome.Buffs.Add(ParseAppliedBuff(BuffObject));
				}
			}
		}

		const TSharedPtr<FJsonObject> ActorObject = ReadObject(JsonObject, TEXT("actor_snapshot"));
		if (ActorObject.IsValid())
		{
			OutOutcome.bHasActorSnapshot = ParseSnapshot(ActorObject, OutOutcome.ActorSnapshot);
		}
		const TSharedPtr<FJsonObject> TargetObject = ReadObject(JsonObject, TEXT("target_snapshot"));
		if (TargetObject.IsValid())
		{
			OutOutcome.bHasTargetSnapshot = ParseSnapshot(TargetObject, OutOutcome.TargetSnapshot);
		}
		return !OutOutcome.TargetUnitTag.IsNone();
	}

	//解析单条步骤
	bool ParseStep(const TSharedPtr<FJsonObject>& JsonObject, FBattleReplayStep& OutStep)
	{
		if (!JsonObject.IsValid())
		{
			return false;
		}
		OutStep.Seq = static_cast<int32>(ReadNumber(JsonObject, TEXT("seq")));
		OutStep.Type = ReadName(JsonObject, TEXT("type"));
		OutStep.Round = static_cast<int32>(ReadNumber(JsonObject, TEXT("round")));
		OutStep.ActorTeam = ParseTeam(ReadString(JsonObject, TEXT("actor_team")));
		OutStep.ActorUnitTag = ReadName(JsonObject, TEXT("actor_unit_tag"));
		OutStep.SkillTag = ReadName(JsonObject, TEXT("skill_tag"));
		OutStep.AnimSlot = ReadName(JsonObject, TEXT("anim_slot"));
		OutStep.CastEffectTag = ReadName(JsonObject, TEXT("cast_effect_tag"));
		OutStep.ProjectileEffectTag = ReadName(JsonObject, TEXT("projectile_effect_tag"));
		OutStep.HitEffectTag = ReadName(JsonObject, TEXT("hit_effect_tag"));
		OutStep.bIsComboHit = ReadBool(JsonObject, TEXT("is_combo_hit"));
		OutStep.bIsCounter = ReadBool(JsonObject, TEXT("is_counter"));
		OutStep.bIsPassive = ReadBool(JsonObject, TEXT("is_passive"));
		OutStep.TargetTeam = ParseTeam(ReadString(JsonObject, TEXT("target_team")));
		OutStep.TargetUnitTag = ReadName(JsonObject, TEXT("target_unit_tag"));
		OutStep.BuffID = static_cast<int32>(ReadNumber(JsonObject, TEXT("buff_id")));
		OutStep.Damage = ReadNumber(JsonObject, TEXT("damage"));
		OutStep.Heal = ReadNumber(JsonObject, TEXT("heal"));

		const TSharedPtr<FJsonObject> ActorObject = ReadObject(JsonObject, TEXT("actor_snapshot"));
		if (ActorObject.IsValid())
		{
			OutStep.bHasActorSnapshot = ParseSnapshot(ActorObject, OutStep.ActorSnapshot);
		}
		const TSharedPtr<FJsonObject> TargetObject = ReadObject(JsonObject, TEXT("target_snapshot"));
		if (TargetObject.IsValid())
		{
			OutStep.bHasTargetSnapshot = ParseSnapshot(TargetObject, OutStep.TargetSnapshot);
		}

		const TArray<TSharedPtr<FJsonValue>>* OutcomeValues = nullptr;
		if (JsonObject->TryGetArrayField(TEXT("outcomes"), OutcomeValues) && OutcomeValues)
		{
			for (const TSharedPtr<FJsonValue>& OutcomeValue : *OutcomeValues)
			{
				if (!OutcomeValue.IsValid())
				{
					continue;
				}
				const TSharedPtr<FJsonObject> OutcomeObject = OutcomeValue->AsObject();
				FBattleReplayOutcome Outcome;
				if (ParseOutcome(OutcomeObject, Outcome))
				{
					OutStep.Outcomes.Add(Outcome);
				}
			}
		}
		return !OutStep.Type.IsNone();
	}

	//解析单方阵营信息
	FBattleReplaySide ParseSide(const TSharedPtr<FJsonObject>& JsonObject)
	{
		FBattleReplaySide Side;
		if (!JsonObject.IsValid())
		{
			return Side;
		}
		Side.DisplayName = ReadString(JsonObject, TEXT("display_name"));
		const TSharedPtr<FJsonObject> CharacterObject = ReadObject(JsonObject, TEXT("character"));
		if (CharacterObject.IsValid())
		{
			Side.bHasCharacter = ParseSnapshot(CharacterObject, Side.Character);
		}
		const TSharedPtr<FJsonObject> PetObject = ReadObject(JsonObject, TEXT("pet"));
		if (PetObject.IsValid())
		{
			Side.bHasPet = ParseSnapshot(PetObject, Side.Pet);
		}
		return Side;
	}

	//解析双方阵营信息
	bool ParseSides(const TSharedPtr<FJsonObject>& JsonObject, const TCHAR* FieldName, FBattleReplaySides& OutSides)
	{
		const TSharedPtr<FJsonObject> SidesObject = ReadObject(JsonObject, FieldName);
		if (!SidesObject.IsValid())
		{
			return false;
		}
		OutSides.Myself = ParseSide(ReadObject(SidesObject, TEXT("myself")));
		OutSides.Enemy = ParseSide(ReadObject(SidesObject, TEXT("enemy")));
		return true;
	}
}

//*******************************************************************战报解析*******************************************************************//
//把战报JSON反序列化为结构体
bool CleanSoftTissueBattleReplayParser::ParsePacket(const FString& JsonBody, FBattleReplayPacket& OutPacket, FString& OutError)
{
	TSharedPtr<FJsonObject> RootObject;
	const TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(JsonBody);
	if (!FJsonSerializer::Deserialize(JsonReader, RootObject) || !RootObject.IsValid())
	{
		OutError = TEXT("battle replay json is not a valid object");
		return false;
	}

	FBattleReplayPacket Packet;
	Packet.BattleID = ReadString(RootObject, TEXT("battle_id"));
	Packet.ProtocolVersion = static_cast<int32>(ReadNumber(RootObject, TEXT("protocol_version"), 1.0));
	Packet.Seed = static_cast<int64>(ReadNumber(RootObject, TEXT("seed")));
	Packet.RoundCap = static_cast<int32>(ReadNumber(RootObject, TEXT("round_cap"), 30.0));

	if (!ParseSides(RootObject, TEXT("initial_sides"), Packet.InitialSides)
		|| !ParseSides(RootObject, TEXT("final_sides"), Packet.FinalSides))
	{
		OutError = TEXT("battle replay json is missing initial or final sides");
		return false;
	}

	const TSharedPtr<FJsonObject> ResultObject = ReadObject(RootObject, TEXT("result"));
	if (!ResultObject.IsValid())
	{
		OutError = TEXT("battle replay json is missing result");
		return false;
	}
	Packet.Result.EndReason = ParseEndReason(ReadString(ResultObject, TEXT("end_reason")));
	Packet.Result.Winner = ParseTeam(ReadString(ResultObject, TEXT("winner")));
	Packet.Result.EndRound = static_cast<int32>(ReadNumber(ResultObject, TEXT("end_round")));
	Packet.Result.MaxRound = static_cast<int32>(ReadNumber(ResultObject, TEXT("max_round")));
	Packet.Result.MyselfLivesDelta = static_cast<int32>(ReadNumber(ResultObject, TEXT("myself_lives_delta")));
	Packet.Result.MyselfVictoriesDelta = static_cast<int32>(ReadNumber(ResultObject, TEXT("myself_victories_delta")));

	const TArray<TSharedPtr<FJsonValue>>* StepValues = nullptr;
	if (!RootObject->TryGetArrayField(TEXT("steps"), StepValues) || !StepValues)
	{
		OutError = TEXT("battle replay json is missing steps");
		return false;
	}
	for (const TSharedPtr<FJsonValue>& StepValue : *StepValues)
	{
		if (!StepValue.IsValid())
		{
			continue;
		}
		FBattleReplayStep Step;
		if (ParseStep(StepValue->AsObject(), Step))
		{
			Packet.Steps.Add(Step);
		}
	}

	if (Packet.Steps.IsEmpty())
	{
		OutError = TEXT("battle replay json has no valid step");
		return false;
	}

	OutPacket = MoveTemp(Packet);
	return true;
}

//把战报动画槽位名映射为语义槽位枚举
bool CleanSoftTissueBattleReplayParser::ResolveAnimSlot(FName AnimSlotName, ECleanSoftTissueUnitAnimSlot& OutSlot)
{
	if (AnimSlotName == TEXT("Idle"))
	{
		OutSlot = ECleanSoftTissueUnitAnimSlot::Idle;
		return true;
	}
	if (AnimSlotName == TEXT("Attack"))
	{
		OutSlot = ECleanSoftTissueUnitAnimSlot::Attack;
		return true;
	}
	if (AnimSlotName == TEXT("Skill"))
	{
		OutSlot = ECleanSoftTissueUnitAnimSlot::Skill;
		return true;
	}
	if (AnimSlotName == TEXT("Hit"))
	{
		OutSlot = ECleanSoftTissueUnitAnimSlot::Hit;
		return true;
	}
	if (AnimSlotName == TEXT("Death"))
	{
		OutSlot = ECleanSoftTissueUnitAnimSlot::Death;
		return true;
	}
	if (AnimSlotName == TEXT("Run"))
	{
		OutSlot = ECleanSoftTissueUnitAnimSlot::Run;
		return true;
	}
	return false;
}

//把战报结算转换为通用战斗结算
FBattleResult CleanSoftTissueBattleReplayParser::ToBattleResult(const FBattleReplayResult& InResult)
{
	FBattleResult BattleResult;
	BattleResult.Reason = InResult.EndReason;
	BattleResult.Winner = InResult.Winner;
	BattleResult.EndRound = InResult.EndRound;
	BattleResult.MaxRound = InResult.MaxRound;
	return BattleResult;
}
//*******************************************************************战报解析*******************************************************************//
