#include "CopsPlayerController.h"

#include "CopsCamera.h"
#include "CopsGameMode.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"

void ACopsPlayerController::BeginPlay()
{
	Super::BeginPlay();
	bShowMouseCursor = true;
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
}

void ACopsPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	ACopsGameMode* Mode = GetWorld()->GetAuthGameMode<ACopsGameMode>();
	ACopsCamera* Camera = GetPawn<ACopsCamera>();
	if (!Mode || !Camera)
	{
		return;
	}
	if (Mode->IsMenuOpen())
	{
		UpdateMenu(*Mode, *Camera);
	}
	else
	{
		UpdateGame(*Mode, *Camera, DeltaTime);
	}
	if (!Mode->IsThinking())
	{
		Camera->GoBack();
	}
}

void ACopsPlayerController::UpdateMenu(ACopsGameMode& Mode, ACopsCamera& Camera)
{
	FGameChoices& Choices = Mode.Choices;
	const int32 OldRow = MenuRow;
	if (WasInputKeyJustPressed(EKeys::Down) || WasInputKeyJustPressed(EKeys::S))
	{
		MenuRow = (MenuRow + 1) % MenuRows;
	}
	if (WasInputKeyJustPressed(EKeys::Up) || WasInputKeyJustPressed(EKeys::W))
	{
		MenuRow = (MenuRow + MenuRows - 1) % MenuRows;
	}
	bTypingSeed = bTypingSeed && MenuRow == OldRow;

	const int32 Change = (WasInputKeyJustPressed(EKeys::Right) || WasInputKeyJustPressed(EKeys::D) ? 1 : 0)
		- (WasInputKeyJustPressed(EKeys::Left) || WasInputKeyJustPressed(EKeys::A) ? 1 : 0);
	if (Change != 0)
	{
		switch (MenuRow)
		{
		case 0: Choices.bPlayPolice = !Choices.bPlayPolice; break;
		case 1: Choices.Seed += Change; bTypingSeed = false; break;
		case 2: Choices.Intersections = FMath::Clamp(Choices.Intersections + 25 * Change, 100, 300); break;
		case 3:
			Choices.Cops = FMath::Clamp(Choices.Cops + Change, 2, 10);
			Choices.Roadblocks = Choices.Cops;
			break;
		case 4:
			if (Choices.bPlayPolice)
			{
				Choices.RobberDepth = FMath::Clamp(Choices.RobberDepth + Change, 1, 5);
			}
			else
			{
				Choices.Roadblocks = FMath::Clamp(Choices.Roadblocks + Change, 1, Choices.Cops);
			}
			break;
		case 5:
			if (!Choices.bPlayPolice)
			{
				Choices.bMinimumCutPolice = !Choices.bMinimumCutPolice;
			}
			break;
		}
	}

	if (MenuRow == 1)
	{
		static const FKey Digits[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		static const FKey PadDigits[] = { EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour,
			EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
		for (int32 Digit = 0; Digit < 10; ++Digit)
		{
			if (WasInputKeyJustPressed(Digits[Digit]) || WasInputKeyJustPressed(PadDigits[Digit]))
			{
				const uint64 Before = bTypingSeed ? Choices.Seed : 0;
				if (Before < 100000000)
				{
					Choices.Seed = Before * 10 + Digit;
				}
				bTypingSeed = true;
			}
		}
		if (WasInputKeyJustPressed(EKeys::BackSpace))
		{
			Choices.Seed /= 10;
			bTypingSeed = true;
		}
	}

	if (WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		bTypingSeed = false;
		Mode.StartGame();
		Camera.ShowWholeCity();
	}
}

void ACopsPlayerController::UpdateGame(ACopsGameMode& Mode, ACopsCamera& Camera, float DeltaTime)
{
	const auto Held = [this](const FKey& A, const FKey& B) { return IsInputKeyDown(A) || IsInputKeyDown(B) ? 1.0f : 0.0f; };
	const FVector2D Pan(Held(EKeys::W, EKeys::Up) - Held(EKeys::S, EKeys::Down), Held(EKeys::D, EKeys::Right) - Held(EKeys::A, EKeys::Left));
	if (!Pan.IsZero())
	{
		Camera.Pan(Pan.GetSafeNormal(), DeltaTime);
	}
	const float Turn = Held(EKeys::E, EKeys::E) - Held(EKeys::Q, EKeys::Q);
	if (Turn != 0)
	{
		Camera.Rotate(Turn * 90 * DeltaTime);
	}
	if (WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		Camera.Zoom(1);
	}
	if (WasInputKeyJustPressed(EKeys::MouseScrollDown))
	{
		Camera.Zoom(-1);
	}

	if (WasInputKeyJustPressed(EKeys::T))
	{
		if (Mode.IsThinking())
		{
			Mode.StopThinking();
		}
		else
		{
			Mode.StartThinking();
			if (Mode.IsThinking())
			{
				Camera.MakeRoom();
			}
		}
	}
	if (Mode.IsThinking())
	{
		if (WasInputKeyJustPressed(EKeys::SpaceBar) && !Mode.GetThinking()->Next())
		{
			Mode.StopThinking();
		}
		else if (WasInputKeyJustPressed(EKeys::BackSpace))
		{
			Mode.GetThinking()->Back();
		}
	}

	const auto Toggle = [this, &Mode](const FKey& Key, bool& bOverlay)
	{
		if (WasInputKeyJustPressed(Key))
		{
			bOverlay = !bOverlay;
			Mode.RefreshOverlays();
		}
	};
	Toggle(EKeys::One, Mode.Overlays.bSafeArea);
	Toggle(EKeys::Two, Mode.Overlays.bRoadblocks);
	Toggle(EKeys::Three, Mode.Overlays.bCopRoutes);

	FVector Ground;
	const bool bOnGround = FindMouseOnGround(Ground);
	if (Mode.IsPlayingPolice())
	{
		const int32 Cop = CopUnderMouse(Mode);
		const int32 Junction = bOnGround && Cop == -1 && !Mode.IsRobberThinking() ? Mode.JunctionNear(Ground) : -1;
		Mode.SetHovered(Junction);
		if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
		{
			if (Cop != -1)
			{
				Mode.SelectCop(Cop);
			}
			else if (Junction != -1)
			{
				Mode.GiveOrder(Junction);
			}
		}
		if (WasInputKeyJustPressed(EKeys::Tab))
		{
			Mode.SelectNextCop();
		}
		if (WasInputKeyJustPressed(EKeys::X))
		{
			Mode.GiveOrder(-1);
		}
		if (WasInputKeyJustPressed(EKeys::H))
		{
			Mode.LetComputerGiveOrders();
		}
		if (WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::SpaceBar))
		{
			Mode.EndPoliceTurn();
		}
	}
	else
	{
		const int32 Move = bOnGround ? Mode.MoveNear(Ground) : -1;
		Mode.SetHovered(Move);
		if (Move != -1 && WasInputKeyJustPressed(EKeys::LeftMouseButton))
		{
			Mode.MoveRobber(Move);
		}
		if (WasInputKeyJustPressed(EKeys::H))
		{
			Mode.ToggleHint();
		}
	}

	if (WasInputKeyJustPressed(EKeys::F))
	{
		Camera.LookAt(ACityView::ToWorld(Mode.GetGame()->GetCity().positions[Mode.GetGame()->Robber()]), 10000);
	}
	if (WasInputKeyJustPressed(EKeys::C))
	{
		if (Mode.IsThinking())
		{
			Camera.MakeRoom();
		}
		else
		{
			Camera.ShowWholeCity();
		}
	}

	if (WasInputKeyJustPressed(EKeys::U) || (WasInputKeyJustPressed(EKeys::Z) && (IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl))))
	{
		Mode.Undo();
	}
	if (WasInputKeyJustPressed(EKeys::R))
	{
		Mode.StartGame(); // keeps the view, because the city is the same
	}
	else if (WasInputKeyJustPressed(EKeys::N))
	{
		++Mode.Choices.Seed;
		Mode.StartGame();
		Camera.ShowWholeCity();
	}
	else if (WasInputKeyJustPressed(EKeys::M))
	{
		Mode.OpenMenu();
	}
}

int32 ACopsPlayerController::CopUnderMouse(const ACopsGameMode& Mode) const
{
	float MouseX, MouseY;
	int32 Width, Height;
	if (!Mode.GetGame() || Mode.IsMoving() || !GetMousePosition(MouseX, MouseY))
	{
		return -1;
	}
	GetViewportSize(Width, Height);
	const float Reach = 46.0f * Height / 1080.0f;
	int32 Best = -1;
	float BestDistance = Reach;
	for (int32 i = 0; i < Mode.GetGame()->Cops().Num(); ++i)
	{
		FVector2D Screen;
		if (ProjectWorldLocationToScreen(ACityView::CopPosition(*Mode.GetGame(), i) + FVector(0, 0, 150), Screen))
		{
			const float Distance = FVector2D::Distance(Screen, FVector2D(MouseX, MouseY));
			if (Distance < BestDistance)
			{
				Best = i;
				BestDistance = Distance;
			}
		}
	}
	return Best;
}

bool ACopsPlayerController::FindMouseOnGround(FVector& Ground) const
{
	FVector From, Direction;
	if (!DeprojectMousePositionToWorld(From, Direction) || Direction.Z >= 0)
	{
		return false;
	}
	Ground = From - Direction * (From.Z / Direction.Z);
	return true;
}
