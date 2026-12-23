// The part of the HUD for police mode, where the player gives the orders.

#include "CityView.h"
#include "CopsGameMode.h"
#include "CopsHUD.h"
#include "HUDStyle.h"

using namespace HUDStyle;

void ACopsHUD::DrawPoliceStatus(const ACopsGameMode& Mode)
{
	const cr::Game& Game = *Mode.GetGame();
	FString First;
	FLinearColor Color = LightBlue;
	if (Game.GetOutcome() != cr::Outcome::Playing)
	{
		First = TEXT("Game over");
		Color = White;
	}
	else if (Mode.IsRobberThinking())
	{
		First = TEXT("The robber is thinking...");
		Color = Pink;
	}
	else if (Game.Plan().exitIsSafe)
	{
		First = TEXT("The robber can reach an exit before any of you");
		Color = Red;
	}
	else
	{
		First = TEXT("Your turn: give the police their orders");
	}
	FString Third;
	if (const cr::SearchResult* Search = Mode.GetLastSearch(); Search && !Mode.GetNews().StartsWith(TEXT("The robber looked")))
	{
		Third = FString::Printf(TEXT("Last robber move: looked %d moves ahead, %lld positions, %lld alpha-beta cuts."), Search->depth, Search->positions, Search->cutoffs);
	}
	DrawStatusPanel(Game.Turn(), First, Color, Mode.GetNews(), Third);

	const FString Details = FString::Printf(TEXT("City %llu   |   %d junctions   |   %d police cars   |   robber looks %d move%s ahead"), Mode.Choices.Seed,
		Game.GetCity().positions.Num(), Game.Cops().Num(), Mode.Choices.RobberDepth, Mode.Choices.RobberDepth == 1 ? TEXT("") : TEXT("s"));
	const float DetailsWidth = WidthOf(Details, 12) + 32;
	Panel(Wide - Margin - DetailsWidth, Margin, DetailsWidth, 36, Back, 12);
	Write(Details, Wide - Margin - DetailsWidth + 16, Margin + 7, 12, Grey);
}

void ACopsHUD::DrawPoliceKeys(const ACopsGameMode& Mode)
{
	constexpr float Height = 140;
	const float Top = 1080 - Margin - Height;

	Panel(Margin, Top - 52, 336, Height + 52, Back, 16);
	DrawKeys({ TEXT("H") }, TEXT("Let our AI give the orders"), Margin + 46, Top - 33, Orange);
	float Y = Top + 17;
	const auto Overlay = [&](const TCHAR* Key, const TCHAR* Words, const FLinearColor& Color, bool bOn)
	{
		Panel(Margin + 20, Y + 6, 16, 16, bOn ? Color : FLinearColor(0.06f, 0.07f, 0.09f), 8);
		DrawKeys({ Key }, FString(Words) + (bOn ? TEXT("") : TEXT(" (off)")), Margin + 46, Y, bOn ? White : Grey);
		Y += 39;
	};
	Overlay(TEXT("1"), TEXT("The robber gets there first"), FLinearColor(0.03f, 0.60f, 0.15f), Mode.Overlays.bSafeArea);
	Overlay(TEXT("2"), TEXT("Where the robber can go"), FLinearColor(0.85f, 0.92f, 1.0f), Mode.Overlays.bRoadblocks);
	Overlay(TEXT("3"), TEXT("Where each car goes"), FLinearColor(0.03f, 0.22f, 1.0f), Mode.Overlays.bCopRoutes);

	constexpr float Width = 500;
	constexpr float RightHeight = 179;
	const float Left = Wide - Margin - Width, RightTop = 1080 - Margin - RightHeight;
	Panel(Left, RightTop, Width, RightHeight, Back, 16);
	float X = Left + 20;
	Write(TEXT("Click a police car, then a junction"), X, RightTop + 18, 14, Orange, false, true);
	X = DrawKeys({ TEXT("Tab") }, TEXT("next car"), X, RightTop + 56, Grey);
	X = DrawKeys({ TEXT("X") }, TEXT("stop it"), X, RightTop + 56, Grey);
	DrawKeys({ TEXT("Enter") }, TEXT("end turn"), X, RightTop + 56, White);
	X = Left + 20;
	X = DrawKeys({ TEXT("WASD") }, TEXT("move"), X, RightTop + 95, Grey);
	X = DrawKeys({ TEXT("Q"), TEXT("E") }, TEXT("turn"), X, RightTop + 95, Grey);
	DrawKeys({ TEXT("F") }, TEXT("robber"), X, RightTop + 95, Grey);
	X = Left + 20;
	X = DrawKeys({ TEXT("C") }, TEXT("city"), X, RightTop + 134, Grey);
	X = DrawKeys({ TEXT("R") }, TEXT("retry"), X, RightTop + 134, Grey);
	X = DrawKeys({ TEXT("N") }, TEXT("next"), X, RightTop + 134, Grey);
	X = DrawKeys({ TEXT("M") }, TEXT("menu"), X, RightTop + 134, Grey);
	DrawKeys({ TEXT("U") }, TEXT("undo"), X, RightTop + 134, Mode.CanUndo() ? White : Grey);
}

void ACopsHUD::DrawPoliceLabels(const ACopsGameMode& Mode)
{
	if (Mode.IsMoving())
	{
		return;
	}
	const cr::Game& Game = *Mode.GetGame();
	for (int i = 0; i < Game.Cops().Num(); ++i)
	{
		const bool bSelected = i == Mode.GetSelectedCop() && Game.GetOutcome() == cr::Outcome::Playing;
		Label(FString::Printf(TEXT("car %d"), i + 1), ACityView::CopPosition(Game, i), bSelected ? Orange : LightBlue, true);
	}
}
