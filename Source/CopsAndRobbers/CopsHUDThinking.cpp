// The part of the HUD that explains how the police think.

#include "CityView.h"
#include "CopsGameMode.h"
#include "CopsHUD.h"
#include "HUDStyle.h"
#include "Hungarian.h"

using namespace HUDStyle;

namespace
{
	constexpr float ColumnWidth = 440;

	// Roadblocks have letters and cops have numbers.
	FString BlockName(int32 Index)
	{
		return FString::Chr(TEXT('A') + Index);
	}
}

void ACopsHUD::DrawThinkingLabels(const ACopsGameMode& Mode)
{
	using EKind = FThinkingStep::EKind;
	const cr::Game& Game = *Mode.GetGame();
	const FThinkingStep& Step = Mode.GetThinking()->GetStep();
	const cr::DynArray<int>* Places = Step.Assignment ? &Step.Assignment->places : Step.Kind == EKind::Plan ? &Game.Plan().roadblocks : nullptr;
	if (Places)
	{
		for (int i = 0; i < Places->Num(); ++i)
		{
			Label(BlockName(i), ACityView::ToWorld(Game.GetCity().positions[(*Places)[i]]), Red, true);
		}
	}
	if (Places || Step.Kind == EKind::CopTimes)
	{
		for (int i = 0; i < Game.Cops().Num(); ++i)
		{
			Label(FString::Printf(TEXT("cop %d"), i + 1), ACityView::CopPosition(Game, i), LightBlue);
		}
	}
}

TArray<FString> ACopsHUD::Wrap(const FString& Words, float Size, float Width, bool bBold) const
{
	TArray<FString> Parts, Lines;
	Words.ParseIntoArray(Parts, TEXT(" "));
	for (const FString& Part : Parts)
	{
		const FString Longer = Lines.IsEmpty() ? Part : Lines.Last() + TEXT(" ") + Part;
		if (Lines.IsEmpty() || WidthOf(Longer, Size, bBold) > Width)
		{
			Lines.Add(Part);
		}
		else
		{
			Lines.Last() = Longer;
		}
	}
	return Lines;
}

// A column on the left: what this step does, the costs and the keys.
void ACopsHUD::DrawThinking(const ACopsGameMode& Mode)
{
	const AThinkingView& Thinking = *Mode.GetThinking();
	const FThinkingStep& Step = Thinking.GetStep();
	const bool bFinished = Thinking.GetProgress() >= 1;
	constexpr float TextLeft = Margin + 34;
	constexpr float TextWidth = ColumnWidth - 52;

	struct FPiece
	{
		TArray<FString> Lines;
		float Size, LineHeight;
		FLinearColor Color;
		bool bBold;
	};
	TArray<FPiece> Pieces;
	Pieces.Add({ { FString::Printf(TEXT("HOW THE POLICE THINK   %d / %d"), Thinking.GetStepIndex() + 1, Thinking.NumSteps()) }, 11, 18, Grey, true });
	Pieces.Add({ Wrap(Step.Title, 20, TextWidth, true), 20, 33, Step.Color, true });
	for (const FString& Line : Step.Lines)
	{
		Pieces.Add({ Wrap(Line, 14, TextWidth), 14, 25, White, false });
	}
	const FString Live = Thinking.GetLiveLine();
	if (!Live.IsEmpty())
	{
		Pieces.Add({ Wrap(Live, 15, TextWidth, true), 15, 27, bFinished ? Step.Color : Yellow, true });
	}
	constexpr float Gap = 9;
	float Height = 34 - Gap;
	for (const FPiece& Piece : Pieces)
	{
		Height += Piece.Lines.Num() * Piece.LineHeight + Gap;
	}
	Panel(Margin, Margin, ColumnWidth, Height, Back, 16);
	Panel(Margin + 14, Margin + 18, 5, Height - 36, Step.Color, 2.5f);
	float Y = Margin + 16;
	for (const FPiece& Piece : Pieces)
	{
		for (const FString& Line : Piece.Lines)
		{
			Write(Line, TextLeft, Y, Piece.Size, Piece.Color, false, Piece.bBold);
			Y += Piece.LineHeight;
		}
		Y += Gap;
	}

	constexpr float KeysHeight = 56;
	const float Top = 1080 - Margin - KeysHeight;
	const bool bLast = Thinking.GetStepIndex() + 1 == Thinking.NumSteps();
	Panel(Margin, Top, ColumnWidth, KeysHeight, Back, 16);
	float X = Margin + 20;
	X = DrawKeys({ TEXT("Space") }, !bFinished ? TEXT("skip") : bLast ? TEXT("play") : TEXT("next"), X, Top + 14, bFinished ? Orange : White);
	X = DrawKeys({ TEXT("Backspace") }, TEXT("back"), X, Top + 14, Grey);
	DrawKeys({ TEXT("T") }, TEXT("close"), X, Top + 14, Grey);

	if (Step.Assignment)
	{
		DrawCosts(*Step.Assignment, Thinking.GetProgress() > 0.5f, Top - 14);
	}
}

// The table that the Hungarian algorithm works on.
void ACopsHUD::DrawCosts(const cr::Assignment& Assignment, bool bShowChoice, float Bottom)
{
	const int Rows = Assignment.cost.Num();
	const int Columns = Assignment.cost[0].Num();
	constexpr float Line = 30, First = 30;
	const float Cell = FMath::Min((ColumnWidth - 36 - First) / Columns, 60.0f);
	const float Height = 84 + Rows * Line + 40;
	const float Left = Margin, Top = Bottom - Height;
	Panel(Left, Top, ColumnWidth, Height, Back, 16);
	Write(TEXT("Driving time of each cop (1, 2...) to each roadblock (A, B...)"), Left + 18, Top + 12, 11, Grey);

	const float X = Left + 18, Y = Top + 46;
	for (int Column = 0; Column < Columns; ++Column)
	{
		Write(FString::FromInt(Column + 1), X + First + (Column + 0.5f) * Cell, Y, 13, LightBlue, true, true);
	}
	int Total = 0;
	for (int Row = 0; Row < Rows; ++Row)
	{
		const float RowY = Y + 28 + Row * Line;
		Write(BlockName(Row), X + First / 2, RowY + 2, 14, Red, true, true);
		for (int Column = 0; Column < Columns; ++Column)
		{
			const int Cost = Assignment.cost[Row][Column];
			const bool bLate = Cost == cr::NotAllowed;
			const bool bChosen = bShowChoice && Assignment.copOfPlace[Row] == Column;
			const float CellX = X + First + Column * Cell;
			if (bChosen)
			{
				Panel(CellX + 2, RowY, Cell - 4, Line - 3, bLate ? FLinearColor(0.50f, 0.03f, 0.02f) : FLinearColor(0.02f, 0.16f, 0.60f), 7);
				Total += bLate ? 0 : Cost;
			}
			Write(bLate ? TEXT("late") : FString::FromInt(Cost), CellX + Cell / 2, RowY + 4, 11, bChosen ? White : bLate ? DarkGrey : Grey, true, bChosen);
		}
	}
	const FString Result = !bShowChoice ? FString(TEXT("Looking for the best total..."))
		: Assignment.inTime ? FString::Printf(TEXT("Least total driving: %d"), Total) : FString(TEXT("Impossible: a roadblock would be late"));
	Write(Result, Left + 18, Top + Height - 36, 14, !bShowChoice ? Grey : Assignment.inTime ? White : Red, false, true);
}
