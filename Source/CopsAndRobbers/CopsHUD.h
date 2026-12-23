#pragma once

#include "CoreMinimal.h"
#include "Game.h"
#include "GameFramework/HUD.h"
#include "CopsHUD.generated.h"

class ACopsGameMode;
class UFont;
class UTexture2D;

// Text and panels: the menu, the state of the game, the keys and the result.
// Positions and sizes are for a screen 1080 high, and are scaled to the real one.
UCLASS()
class ACopsHUD : public AHUD
{
	GENERATED_BODY()

public:
	ACopsHUD();
	virtual void DrawHUD() override;

private:
	void DrawMenu(const ACopsGameMode& Mode);
	void DrawStatus(const ACopsGameMode& Mode);
	void DrawKeyPanels(const ACopsGameMode& Mode);
	void DrawResult(const ACopsGameMode& Mode);
	void DrawLabels(const ACopsGameMode& Mode);
	// Above the place, or below it when another label is already above.
	void Label(const FString& Words, const FVector& Place, const FLinearColor& Color, bool bBelow = false);

	// The police's thinking, in CopsHUDThinking.cpp.
	void DrawThinking(const ACopsGameMode& Mode);

	// Police mode, in CopsHUDPolice.cpp.
	void DrawPoliceStatus(const ACopsGameMode& Mode);
	void DrawPoliceKeys(const ACopsGameMode& Mode);
	void DrawPoliceLabels(const ACopsGameMode& Mode);
	// A panel at the top left with the turn number and up to three lines.
	void DrawStatusPanel(int32 Turn, const FString& First, const FLinearColor& Color, const FString& Second, const FString& Third);
	void DrawThinkingLabels(const ACopsGameMode& Mode);
	void DrawCosts(const cr::Assignment& Assignment, bool bShowChoice, float Bottom);
	// Breaks long text into lines that fit.
	TArray<FString> Wrap(const FString& Words, float Size, float Width, bool bBold = false) const;

	// A rectangle with round corners.
	void Panel(float X, float Y, float Width, float Height, const FLinearColor& Color, float Radius = 14);
	void Write(const FString& Words, float X, float Y, float Size, const FLinearColor& Color, bool bCentred = false, bool bBold = false);
	float WidthOf(const FString& Words, float Size, bool bBold = false) const;
	struct FSlateFontInfo Style(float Size, bool bBold) const;
	// Key caps followed by what they do. Returns where the next one can start.
	float DrawKeys(std::initializer_list<const TCHAR*> Keys, const FString& Words, float X, float Y, const FLinearColor& Color);

	UPROPERTY() TObjectPtr<UFont> Font;
	UPROPERTY() TObjectPtr<UTexture2D> Circle; // its quarters are the round corners
	float Scale = 1.0f;
	float Wide = 1920.0f; // width of the screen when it is 1080 high
};
