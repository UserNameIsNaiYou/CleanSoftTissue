#include "Base/Support/GM/CleanSoftTissueGMTypes.h"

namespace
{
	//检查数值范围
	bool CheckRange(const FGMParamDefinition& Schema, double Value, FString& OutError)
	{
		if (!Schema.bHasRange)
		{
			return true;
		}
		if (Value < Schema.Min || Value > Schema.Max)
		{
			OutError = FString::Printf(TEXT("CleanSoftTissueGMTypes::CheckRange param %s out of range [%g, %g], got %g"),
				*Schema.Name.ToString(), Schema.Min, Schema.Max, Value);
			return false;
		}
		return true;
	}

	//bool是否命中
	bool TryParseBool(const FString& In, bool& bOutValue)
	{
		if (In.Equals(TEXT("1")) || In.Equals(TEXT("true"), ESearchCase::IgnoreCase) || In.Equals(TEXT("yes"), ESearchCase::IgnoreCase))
		{
			bOutValue = true;
			return true;
		}
		if (In.Equals(TEXT("0")) || In.Equals(TEXT("false"), ESearchCase::IgnoreCase) || In.Equals(TEXT("no"), ESearchCase::IgnoreCase))
		{
			bOutValue = false;
			return true;
		}
		return false;
	}
}

//*******************************************************************校验*******************************************************************//
bool FGMParamDefinition::ValidateRaw(const FString& Raw, FString& OutNormalized, FString& OutError) const
{
	OutNormalized.Reset();
	OutError.Reset();

	//去空白
	const FString Trimmed = Raw.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		//必须给值
		if (bRequired)
		{
			OutError = FString::Printf(TEXT("FGMParamDefinition::ValidateRaw param %s is missing"), *Name.ToString());
			return false;
		}
		//设置默认值
		OutNormalized = DefaultValue;
		return true;
	}

	//非空白文本
	switch (Type)
	{
	case EGMParamType::Bool:
	{
		bool bValue = false;
		if (!TryParseBool(Trimmed, bValue)) //是否属于1/0/true/false/yes/no中的一种
		{
			OutError = FString::Printf(TEXT("FGMParamDefinition::ValidateRaw param %s expects bool (true/false/1/0), got '%s'"), *Name.ToString(), *Trimmed);
			return false;
		}
		OutNormalized = bValue ? TEXT("true") : TEXT("false");//下游判断 == TEXT("true")
		return true;
	}

	case EGMParamType::Int:
	{
		if (!Trimmed.IsNumeric()) //是否属于 正负号 + 数字 + 一个小数点
		{
			OutError = FString::Printf(TEXT("FGMParamDefinition::ValidateRaw param %s expects int, got '%s'"), *Name.ToString(), *Trimmed);
			return false;
		}
		const double Value = FCString::Atod(*Trimmed); //把这段文本解析成double
		if (!CheckRange(*this, Value, OutError)) //不在范围内
		{
			return false;
		}
		OutNormalized = FString::FromInt(FMath::RoundToInt32(Value)); //把double转化成int
		return true;
	}

	case EGMParamType::Float:
	{
		if (!Trimmed.IsNumeric())
		{
			OutError = FString::Printf(TEXT("FGMParamDefinition::ValidateRaw param %s expects float, got '%s'"), *Name.ToString(), *Trimmed);
			return false;
		}
		const double Value = FCString::Atod(*Trimmed); //把这段文本解析成double
		if (!CheckRange(*this, Value, OutError)) //不在范围内
		{
			return false;
		}
		OutNormalized = FString::SanitizeFloat(Value); //把double转化成Float
		return true;
	}

	case EGMParamType::Enum:
	{
		//列表为准，输入去找到
		for (const FString& Candidate : EnumValues)
		{
			if (Candidate.Equals(Trimmed, ESearchCase::IgnoreCase)) //忽略大小写的方式查找
			{
				OutNormalized = Candidate; //返回枚举里的规范写法
				return true;
			}
		}
		//枚举字符串拼接
		OutError = FString::Printf(TEXT("FGMParamDefinition::ValidateRaw param %s expects one of [%s], got '%s'"),	*Name.ToString(), *FString::Join(EnumValues, TEXT("|")), *Trimmed);
		return false;
	}

	case EGMParamType::String:
	case EGMParamType::ActorPath:
	default:
		OutNormalized = Trimmed;
		return true;
	}
}

bool FGMParamDefinition::GetPrefillValue(FString& OutValue) const
{
	if (DefaultValue.IsEmpty())
	{
		return false;
	}
	OutValue = DefaultValue;
	return true;
}
//*******************************************************************校验*******************************************************************//
