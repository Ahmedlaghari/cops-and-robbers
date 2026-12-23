#include "CopsHUD.h"

#include "CanvasItem.h"
#include "CopsGameMode.h"
#include "CopsPlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "HUDStyle.h"
#include "TextureResource.h"
#include "UObject/ConstructorHelpers.h"

using namespace HUDStyle;

ACopsHUD::ACopsHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> FontFinder(TEXT("/Engine/EngineFonts/Roboto"));
	Font = FontFinder.Object;
}

void ACopsHUD::DrawHUD()
{
	Super::DrawHUD();
	const ACopsGameMode* Mode = GetWorld()->GetAuthGameMode<ACopsGameMode>();
	if (!Mode || !Mode->GetGame() || !Canvas)
	{
		return;
	}
	Scale = Canvas->ClipY / 1080.0f;
	Wide = Canvas->ClipX / Scale;
	if (Mode->IsMenuOpen())
	{
		DrawMenu(*Mode);
		return;
	}
	DrawLabels(*Mode);
	if (Mode->IsThinking())
	{
		DrawThinkingLabels(*Mode);
		DrawThinking(*Mode);
		return;
	}
	if (Mode->IsPlayingPolice())
	{
		DrawPoliceLabels(*Mode);
		DrawPoliceStatus(*Mode);
		DrawPoliceKeys(*Mode);
	}
	else
	{
		DrawStatus(*Mode);
		DrawKeyPanels(*Mode);
	}
	if (Mode->GetGame()->GetOutcome() != cr::Outcome::Playing && !Mode->IsMoving())
	{
		DrawResult(*Mode);
	}
}

void ACopsHUD::Panel(float X, float Y, float Width, float Height, const FLinearColor& Color, float Radius)
{
	constexpr int32 Size = 64;
	if (!Circle)
	{
		Circle = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
		FTexture2DMipMap& Mip = Circle->GetPlatformData()->Mips[0];
		FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		for (int32 i = 0; i < Size * Size; ++i)
		{
			const float FromMiddle = FVector2f(i % Size + 0.5f - Size / 2, i / Size + 0.5f - Size / 2).Size();
			Pixels[i] = FColor(255, 255, 255, FMath::RoundToInt32(255 * FMath::Clamp(Size / 2 - FromMiddle, 0.0f, 1.0f)));
		}
		Mip.BulkData.Unlock();
		Circle->UpdateResource();
	}
	// Whole pixels, so the pieces meet without gaps.
	const float Left = FMath::RoundToFloat(X * Scale), Top = FMath::RoundToFloat(Y * Scale);
	const float Right = FMath::RoundToFloat((X + Width) * Scale), Bottom = FMath::RoundToFloat((Y + Height) * Scale);
	const float R = FMath::Min(FMath::RoundToFloat(Radius * Scale), FMath::FloorToFloat(FMath::Min(Right - Left, Bottom - Top) / 2));
	DrawTexture(Circle, Left, Top, R, R, 0, 0, 0.5f, 0.5f, Color);
	DrawTexture(Circle, Right - R, Top, R, R, 0.5f, 0, 0.5f, 0.5f, Color);
	DrawTexture(Circle, Left, Bottom - R, R, R, 0, 0.5f, 0.5f, 0.5f, Color);
	DrawTexture(Circle, Right - R, Bottom - R, R, R, 0.5f, 0.5f, 0.5f, 0.5f, Color);
	DrawRect(Color, Left + R, Top, Right - Left - 2 * R, R);
	DrawRect(Color, Left, Top + R, Right - Left, Bottom - Top - 2 * R);
	DrawRect(Color, Left + R, Bottom - R, Right - Left - 2 * R, R);
}

FSlateFontInfo ACopsHUD::Style(float Size, bool bBold) const
{
	return FSlateFontInfo(Font, FMath::Max(7, FMath::RoundToInt32(Size * Scale)), bBold ? "Bold" : "Regular");
}

void ACopsHUD::Write(const FString& Words, float X, float Y, float Size, const FLinearColor& Color, bool bCentred, bool bBold)
{
	const float Left = bCentred ? X - WidthOf(Words, Size, bBold) / 2 : X;
	FCanvasTextItem Item(FVector2D(Left, Y) * Scale, FText::FromString(Words), Style(Size, bBold), Color);
	if (Color.GetLuminance() > 0.1f)
	{
		Item.EnableShadow(FLinearColor(0, 0, 0, 0.6f));
	}
	Canvas->DrawItem(Item);
}

float ACopsHUD::WidthOf(const FString& Words, float Size, bool bBold) const
{
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Words, Style(Size, bBold)).X / Scale;
}

float ACopsHUD::DrawKeys(std::initializer_list<const TCHAR*> Keys, const FString& Words, float X, float Y, const FLinearColor& Color)
{
	for (const TCHAR* Key : Keys)
	{
		const float Width = FMath::Max(28.0f, WidthOf(Key, 12, true) + 16);
		Panel(X, Y, Width, 28, KeyCap, 7);
		Write(Key, X + Width / 2, Y + 3, 12, White, true, true);
		X += Width + 5;
	}
	Write(Words, X + 4, Y + 2, 13, Color);
	return X + 4 + WidthOf(Words, 13) + 26;
}

void ACopsHUD::DrawMenu(const ACopsGameMode& Mode)
{
	const ACopsPlayerController* Controller = Cast<ACopsPlayerController>(GetOwningPlayerController());
	const int32 Selected = Controller ? Controller->GetMenuRow() : 0;
	const FGameChoices& Choices = Mode.Choices;
	const float Middle = Wide / 2;
	constexpr float Width = 720;
	const float Left = Middle - Width / 2;

	DrawRect(FLinearColor(0.002f, 0.004f, 0.010f, 0.45f), 0, 0, Canvas->ClipX, Canvas->ClipY);
	Panel(Left, 160, Width, 760, Back, 26);
	Panel(Middle - 60, 160, 120, 6, Orange, 3);
	Write(TEXT("COPS AND ROBBERS"), Middle, 200, 40, White, true, true);
	Write(Choices.bPlayPolice ? TEXT("Catch the robber before it reaches a highway exit.") : TEXT("Rob the bank and reach a highway exit."), Middle, 266, 18, Yellow, true);
	Write(Choices.bPlayPolice ? TEXT("The robber is the computer. It thinks ahead with minimax.") : TEXT("The police drive for exactly as long as you do."), Middle, 300, 15, Grey, true);

	const TPair<FString, FString> Rows[ACopsPlayerController::MenuRows] = {
		{ TEXT("You play as"), Choices.bPlayPolice ? TEXT("The police") : TEXT("The robber") },
		{ TEXT("City number"), FString::Printf(TEXT("%llu"), Choices.Seed) },
		{ TEXT("City size"), FString::Printf(TEXT("about %d junctions"), Choices.Intersections) },
		{ TEXT("Police cars"), FString::FromInt(Choices.Cops) },
		Choices.bPlayPolice ? TPair<FString, FString>(TEXT("Robber looks ahead"), FString::Printf(TEXT("%d move%s"), Choices.RobberDepth, Choices.RobberDepth == 1 ? TEXT("") : TEXT("s")))
			: TPair<FString, FString>(TEXT("Roadblocks at once"), FString::FromInt(Choices.Roadblocks)),
		{ TEXT("Police plan"), Choices.bPlayPolice ? TEXT("Your orders") : Choices.bMinimumCutPolice ? TEXT("Minimum cut") : TEXT("Simple chase") } };
	for (int32 Row = 0; Row < ACopsPlayerController::MenuRows; ++Row)
	{
		const float Y = 348 + Row * 62;
		const bool bSelected = Row == Selected;
		Panel(Left + 40, Y, Width - 80, 56, bSelected ? FLinearColor(0.42f, 0.13f, 0.015f, 0.85f) : FLinearColor(0.05f, 0.06f, 0.08f, 0.6f), 12);
		Write(Rows[Row].Key, Left + 64, Y + 12, 18, bSelected ? White : Grey);
		const float Value = Left + Width - 190;
		Write(Rows[Row].Value, Value, Y + 12, 18, White, true, true);
		if (bSelected)
		{
			Write(TEXT("<"), Value - 130, Y + 12, 18, Yellow, true, true);
			Write(TEXT(">"), Value + 130, Y + 12, 18, Yellow, true, true);
		}
	}
	Write(TEXT("Use the arrow keys, or type a city number"), Middle, 740, 14, Grey, true);
	Panel(Middle - 170, 786, 340, 70, Orange, 18);
	Write(TEXT("Press Enter to start"), Middle, 803, 21, FLinearColor(0.02f, 0.01f, 0.005f), true, true);
}

void ACopsHUD::DrawStatus(const ACopsGameMode& Mode)
{
	const cr::Game& Game = *Mode.GetGame();
	const cr::PolicePlan& Plan = Game.Plan();
	FString First, Second;
	FLinearColor Color = White;
	if (Game.GetOutcome() != cr::Outcome::Playing)
	{
		First = TEXT("Game over");
		Second = TEXT("Play the same city again, or try the next one.");
	}
	else if (Plan.exitIsSafe)
	{
		First = TEXT("You can reach an exit before any cop!");
		Second = TEXT("Follow the green roads to a yellow exit.");
		Color = Green;
	}
	else if (Plan.kind == cr::PlanKind::Sealed)
	{
		First = FString::Printf(TEXT("The city is sealed with %d roadblock%s"), Plan.roadblocks.Num(), Plan.roadblocks.Num() == 1 ? TEXT("") : TEXT("s"));
		Second = TEXT("Every way out will be blocked before you get there.");
		Color = Red;
	}
	else if (Plan.kind == cr::PlanKind::Intercept)
	{
		First = TEXT("The police cannot seal the city yet");
		Second = FString::Printf(TEXT("Smallest cut: %d. They are guarding %d of your likely routes."), Plan.cutSize, Plan.roadblocks.Num());
		Color = Yellow;
	}
	else
	{
		First = TEXT("The police are chasing you");
		Second = TEXT("They all take the fastest road to you.");
		Color = Blue;
	}

	DrawStatusPanel(Game.Turn(), First, Color, Mode.GetNews().IsEmpty() ? Second : Mode.GetNews(), TEXT(""));

	const FString Details = FString::Printf(TEXT("City %llu   |   %d junctions   |   %d police cars   |   %s   |   %d unfair skipped"), Mode.Choices.Seed,
		Game.GetCity().positions.Num(), Game.Cops().Num(), Mode.Choices.bMinimumCutPolice ? TEXT("minimum cut") : TEXT("simple chase"), Mode.GetRejectedCities());
	const float DetailsWidth = WidthOf(Details, 12) + 32;
	Panel(Wide - Margin - DetailsWidth, Margin, DetailsWidth, 36, Back, 12);
	Write(Details, Wide - Margin - DetailsWidth + 16, Margin + 7, 12, Grey);
}

void ACopsHUD::DrawStatusPanel(int32 Turn, const FString& First, const FLinearColor& Color, const FString& Second, const FString& Third)
{
	const float Width = FMath::Max3(WidthOf(First, 18, true), WidthOf(Second, 13), WidthOf(Third, 13)) + 158;
	const float Height = Third.IsEmpty() ? 104 : 128;
	Panel(Margin, Margin, Width, Height, Back, 16);
	Panel(Margin + 14, Margin + 14, 76, 76, FLinearColor(0.05f, 0.06f, 0.08f, 0.9f), 12);
	Write(TEXT("TURN"), Margin + 52, Margin + 20, 10, Grey, true, true);
	Write(FString::FromInt(Turn), Margin + 52, Margin + 38, 25, White, true, true);
	Panel(Margin + 104, Margin + 20, 5, Height - 40, Color, 2.5f);
	Write(First, Margin + 124, Margin + 18, 18, Color, false, true);
	Write(Second, Margin + 124, Margin + 56, 13, White);
	if (!Third.IsEmpty())
	{
		Write(Third, Margin + 124, Margin + 82, 13, Grey);
	}
}

// In the bottom corners, where there is only countryside.
void ACopsHUD::DrawKeyPanels(const ACopsGameMode& Mode)
{
	constexpr float Height = 140;
	const float Top = 1080 - Margin - Height;

	Panel(Margin, Top - 52, 336, Height + 52, Back, 16);
	const float AfterT = DrawKeys({ TEXT("T") }, TEXT("Police thinking"), Margin + 20, Top - 33, Orange);
	DrawKeys({ TEXT("H") }, Mode.IsHintShown() ? TEXT("Hide hint") : TEXT("A* hint"), AfterT, Top - 33, Orange);
	float Y = Top + 17;
	const auto Overlay = [&](const TCHAR* Key, const TCHAR* Words, const FLinearColor& Color, bool bOn)
	{
		Panel(Margin + 20, Y + 6, 16, 16, bOn ? Color : FLinearColor(0.06f, 0.07f, 0.09f), 8);
		DrawKeys({ Key }, FString(Words) + (bOn ? TEXT("") : TEXT(" (off)")), Margin + 46, Y, bOn ? White : Grey);
		Y += 39;
	};
	Overlay(TEXT("1"), TEXT("Safe: you get there first"), FLinearColor(0.03f, 0.60f, 0.15f), Mode.Overlays.bSafeArea);
	Overlay(TEXT("2"), TEXT("Planned roadblocks"), FLinearColor(0.95f, 0.03f, 0.02f), Mode.Overlays.bRoadblocks);
	Overlay(TEXT("3"), TEXT("Where each cop goes"), FLinearColor(0.03f, 0.22f, 1.0f), Mode.Overlays.bCopRoutes);

	constexpr float Width = 486;
	const float Left = Wide - Margin - Width;
	Panel(Left, Top, Width, Height, Back, 16);
	float X = Left + 20;
	Write(TEXT("Click a white ring to drive"), X, Top + 18, 14, Orange, false, true);
	X = DrawKeys({ TEXT("WASD") }, TEXT("move"), X, Top + 56, Grey);
	X = DrawKeys({ TEXT("Q"), TEXT("E") }, TEXT("turn"), X, Top + 56, Grey);
	DrawKeys({ TEXT("F") }, TEXT("my car"), X, Top + 56, Grey);
	X = Left + 20;
	X = DrawKeys({ TEXT("C") }, TEXT("city"), X, Top + 95, Grey);
	X = DrawKeys({ TEXT("R") }, TEXT("retry"), X, Top + 95, Grey);
	X = DrawKeys({ TEXT("N") }, TEXT("next"), X, Top + 95, Grey);
	X = DrawKeys({ TEXT("M") }, TEXT("menu"), X, Top + 95, Grey);
	DrawKeys({ TEXT("U") }, TEXT("undo"), X, Top + 95, Mode.CanUndo() ? White : Grey);
}

void ACopsHUD::Label(const FString& Words, const FVector& Place, const FLinearColor& Color, bool bBelow)
{
	const FVector Screen = Project(Place + FVector(0, 0, bBelow ? 0 : 900));
	if (Screen.Z > 0)
	{
		const float X = Screen.X / Scale, Y = Screen.Y / Scale + (bBelow ? 20 : -36);
		const float Width = WidthOf(Words, 12, true) + 20;
		Panel(X - Width / 2, Y, Width, 26, FLinearColor(0.008f, 0.011f, 0.019f, 0.78f), 13);
		Write(Words, X, Y + 2, 12, Color, true, true);
	}
}

void ACopsHUD::DrawLabels(const ACopsGameMode& Mode)
{
	const cr::City& City = Mode.GetGame()->GetCity();
	const auto Position = [&City](int Intersection) { return ACityView::ToWorld(City.positions[Intersection]); };
	for (const int Exit : City.exits)
	{
		if (Exit != Mode.GetGame()->Robber())
		{
			Label(TEXT("EXIT"), Position(Exit), Yellow);
		}
	}
	if (Mode.GetGame()->Robber() != City.bank)
	{
		Label(TEXT("BANK"), Position(City.bank), White);
	}
	if (!Mode.IsMoving())
	{
		Label(Mode.IsPlayingPolice() ? TEXT("ROBBER") : TEXT("YOU"), Position(Mode.GetGame()->Robber()), Pink);
	}
}

void ACopsHUD::DrawResult(const ACopsGameMode& Mode)
{
	const cr::Game& Game = *Mode.GetGame();
	FString Title, Reason;
	FLinearColor Color = Red;
	if (Mode.IsPlayingPolice())
	{
		switch (Game.GetOutcome())
		{
		case cr::Outcome::Escaped:
			Title = TEXT("THE ROBBER ESCAPED");
			Reason = TEXT("It reached the highway before you");
			break;
		case cr::Outcome::Caught:
			Title = TEXT("CAUGHT!");
			Reason = TEXT("The robber drove into one of your cars");
			Color = Green;
			break;
		case cr::Outcome::Surrounded:
			Title = TEXT("SURROUNDED!");
			Reason = TEXT("Your cars block every way out");
			Color = Green;
			break;
		default:
			Title = TEXT("TIME IS UP");
			Reason = TEXT("The robber could not get out in time");
			Color = Green;
			break;
		}
	}
	else switch (Game.GetOutcome())
	{
	case cr::Outcome::Escaped:
		Title = TEXT("YOU ESCAPED");
		Reason = TEXT("You reached the highway before the police");
		Color = Green;
		break;
	case cr::Outcome::Caught:
		Title = TEXT("CAUGHT");
		Reason = TEXT("You drove into the police");
		break;
	case cr::Outcome::Surrounded:
		Title = TEXT("SURROUNDED");
		Reason = TEXT("A cop is standing on every way out");
		break;
	default:
		Title = TEXT("OUT OF TIME");
		Reason = TEXT("You took too long and the army arrived");
		break;
	}
	const float Middle = Wide / 2;
	const float Top = 1080 - Margin - 196;
	Panel(Middle - 310, Top, 620, 196, Back, 22);
	Panel(Middle - 50, Top, 100, 6, Color, 3);
	Write(Title, Middle, Top + 18, 40, Color, true, true);
	Write(FString::Printf(TEXT("%s, after %d turn%s"), *Reason, Game.Turn(), Game.Turn() == 1 ? TEXT("") : TEXT("s")), Middle, Top + 92, 16, White, true);
	float X = Middle - 255;
	X = DrawKeys({ TEXT("U") }, TEXT("undo"), X, Top + 142, White);
	X = DrawKeys({ TEXT("R") }, TEXT("same city"), X, Top + 142, White);
	X = DrawKeys({ TEXT("N") }, TEXT("next city"), X, Top + 142, White);
	DrawKeys({ TEXT("M") }, TEXT("menu"), X, Top + 142, White);
}
