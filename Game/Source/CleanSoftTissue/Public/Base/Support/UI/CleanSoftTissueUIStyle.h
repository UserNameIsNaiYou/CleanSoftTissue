#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "UObject/UObjectGlobals.h"

//青岚Bento视觉规范：色板、圆角、描边、字号档位与画刷工厂
namespace CleanSoftTissueUIStyle
{
	//色板
	inline FLinearColor FromSrgb(uint8 Red, uint8 Green, uint8 Blue, uint8 Alpha = 255)
	{
		return FLinearColor::FromSRGBColor(FColor(Red, Green, Blue, Alpha));
	}

	inline const FLinearColor CanvasColor = FromSrgb(0xF4, 0xF2, 0xEC); //全屏底色
	inline const FLinearColor Card = FromSrgb(0xFF, 0xFF, 0xFF); //卡片底色
	inline const FLinearColor CardSub = FromSrgb(0xFA, 0xF9, 0xF5); //次级卡片底色
	inline const FLinearColor Line = FromSrgb(0xE6, 0xE4, 0xDC); //常规细线
	inline const FLinearColor LineStrong = FromSrgb(0xD4, 0xD1, 0xC6); //强调细线
	inline const FLinearColor Ink = FromSrgb(0x1B, 0x24, 0x20); //主文字
	inline const FLinearColor InkMid = FromSrgb(0x5C, 0x67, 0x62); //说明文字
	inline const FLinearColor InkDim = FromSrgb(0x8B, 0x97, 0x91); //微标签与占位文字
	inline const FLinearColor Green = FromSrgb(0x2C, 0x6B, 0x57); //主色
	inline const FLinearColor GreenHover = FromSrgb(0x34, 0x7A, 0x63); //主色悬停
	inline const FLinearColor GreenPress = FromSrgb(0x1F, 0x4F, 0x40); //主色按下
	inline const FLinearColor GreenLight = FromSrgb(0xE7, 0xF1, 0xEC); //主色浅底
	inline const FLinearColor GreenLine = FromSrgb(0xCF, 0xE0, 0xD8); //主色浅底描边
	inline const FLinearColor Vermilion = FromSrgb(0xC4, 0x54, 0x3E); //朱砂
	inline const FLinearColor VermilionHover = FromSrgb(0xD4, 0x61, 0x4A); //朱砂悬停
	inline const FLinearColor VermilionLight = FromSrgb(0xF7, 0xE9, 0xE5); //朱砂浅底
	inline const FLinearColor Gold = FromSrgb(0xC9, 0xA2, 0x27); //金
	inline const FLinearColor GoldText = FromSrgb(0x8A, 0x6D, 0x12); //金文字
	inline const FLinearColor GoldLight = FromSrgb(0xF7, 0xF0, 0xDA); //金浅底
	inline const FLinearColor Scrim = FromSrgb(0x1B, 0x24, 0x20, 112); //弹层遮罩
	inline const FLinearColor Transparent = FLinearColor(0.0f, 0.0f, 0.0f, 0.0f); //透明
	//色板

	//圆角与描边
	inline constexpr float CanvasWidth = 2560.0f; //设计画布宽
	inline constexpr float CanvasHeight = 1440.0f; //设计画布高
	inline constexpr float SafeMargin = 53.0f; //安全边距
	inline constexpr float CardRadius = 35.0f; //卡片圆角
	inline constexpr float SubRadius = 21.0f; //子卡圆角
	inline constexpr float HairlineWidth = 1.5f; //常规描边宽
	inline constexpr float EmphasisWidth = 2.0f; //强调描边宽
	inline constexpr float GridGap = 16.0f; //栅格间隙
	inline constexpr float CardPadding = 24.0f; //卡片内边距

	inline float PillRadius(float Height)
	{
		return Height * 0.5f;
	}
	//圆角与描边

	//字号档位
	inline constexpr int32 FontSizeMicro = 12; //微标签
	inline constexpr int32 FontSizeCaption = 14; //说明
	inline constexpr int32 FontSizeBody = 16; //正文
	inline constexpr int32 FontSizeTitle = 20; //标题
	inline constexpr int32 FontSizeHero = 28; //主标题
	inline constexpr int32 FontSizeDisplay = 38; //展示标题
	//字号档位

	//画刷工厂
	inline UTexture2D* GetWhiteSquareTexture()
	{
		UTexture2D* WhiteTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
		if (!WhiteTexture)
		{
			WhiteTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
		}
		return WhiteTexture;
	}

	inline FSlateBrush MakeRoundedBrush(const FLinearColor& FillColor, float Radius = 0.0f,
		const FLinearColor& OutlineColor = Transparent, float OutlineWidth = 0.0f)
	{
		FSlateBrush Brush;
		if (UTexture2D* Texture = GetWhiteSquareTexture())
		{
			Brush.SetResourceObject(Texture);
		}
		if (Radius <= 0.0f && OutlineWidth <= 0.0f)
		{
			Brush.DrawAs = ESlateBrushDrawType::Box;
		}
		else
		{
			Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
			Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
			Brush.OutlineSettings.Color = OutlineColor;
			Brush.OutlineSettings.Width = OutlineWidth;
		}
		Brush.TintColor = FSlateColor(FillColor);
		return Brush;
	}

	inline FSlateBrush MakeCardBrush()
	{
		return MakeRoundedBrush(Card, CardRadius, Line, HairlineWidth);
	}

	inline FSlateBrush MakeSubCardBrush()
	{
		return MakeRoundedBrush(CardSub, SubRadius, Line, HairlineWidth);
	}

	inline FSlateBrush MakeGreenCardBrush()
	{
		return MakeRoundedBrush(GreenLight, CardRadius, GreenLine, HairlineWidth);
	}

	inline FSlateBrush MakeGoldCardBrush()
	{
		return MakeRoundedBrush(GoldLight, CardRadius, Gold, EmphasisWidth);
	}

	inline FSlateBrush MakePillBrush(const FLinearColor& FillColor, float Height,
		const FLinearColor& OutlineColor = Transparent, float OutlineWidth = 0.0f)
	{
		return MakeRoundedBrush(FillColor, PillRadius(Height), OutlineColor, OutlineWidth);
	}

	inline FSlateBrush MakeCircleBrush(float Diameter, const FLinearColor& FillColor,
		const FLinearColor& OutlineColor = Transparent, float OutlineWidth = 0.0f)
	{
		return MakeRoundedBrush(FillColor, Diameter * 0.5f, OutlineColor, OutlineWidth);
	}
	//画刷工厂
}
