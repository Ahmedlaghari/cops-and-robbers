#include "CityView.h"

#include "CityCars.h"
#include "CityScenery.h"
#include "CopsGameMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

namespace
{
	constexpr float MapScale = 10.0f;

	// Heights of the flat layers, from the ground up.
	constexpr float RoadHeight = 14.0f;
	constexpr float JunctionHeight = 17.0f;
	constexpr float OverlayHeight = 26.0f;

	constexpr float HighwayWidth = 760.0f;
	constexpr float HighwayLength = 42000.0f;
}

ACityView::ACityView()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ACityView::BeginPlay()
{
	Super::BeginPlay();
	Scenery = GetWorld()->SpawnActor<ACityScenery>();
	Cars = GetWorld()->SpawnActor<ACityCars>();

	Roads.Create(*this, TEXT("SM_Strip"), TEXT("M_Road"), 3, false);
	Junctions.Create(*this, TEXT("SM_Disc"), TEXT("MI_Junction"), 3, false);
	Highways.Create(*this, TEXT("SM_Strip"), TEXT("MI_Highway"), 3, false);
	HighwayEnds.Create(*this, TEXT("SM_Disc"), TEXT("MI_Junction"), 3, false);
	Gantries.Create(*this, TEXT("SM_Gantry"), nullptr, 3, true);
	ExitBeams.Create(*this, TEXT("SM_Beam"), TEXT("MI_ExitBeam"), 0, false, 1);
	ExitPools.Create(*this, TEXT("SM_Disc"), TEXT("MI_ExitRing"), 3, false, 1);
	BankRing.Create(*this, TEXT("SM_Disc"), TEXT("MI_BankRing"), 3, false, 1);
	PlannedBlocks.Create(*this, TEXT("SM_Disc"), TEXT("MI_PlannedBlock"), 3, false, 3);
	ChaseRoutes.Create(*this, TEXT("SM_Strip"), TEXT("MI_ChaseRoute"), 3, false, 4);
	BlockRoutes.Create(*this, TEXT("SM_Strip"), TEXT("MI_BlockRoute"), 3, false, 5);
	Moves.Create(*this, TEXT("SM_Disc"), TEXT("MI_Move"), 3, false, 6);
	HoveredMove.Create(*this, TEXT("SM_Disc"), TEXT("MI_MoveHovered"), 3, false, 7);
	Barriers.Create(*this, TEXT("SM_Barrier"), nullptr, 3, true);
	Selection.Create(*this, TEXT("SM_Disc"), TEXT("MI_ExitRing"), 3, false, 8);
	HintRoute.Create(*this, TEXT("SM_Strip"), TEXT("MI_NewRoute"), 3, false, 5);
}

FVector ACityView::ToWorld(cr::Point Position)
{
	return FVector(Position.x - cr::MapSize / 2, Position.y - cr::MapSize / 2, 0.0) * MapScale;
}

cr::Point ACityView::ToMap(const FVector& World)
{
	return { FMath::RoundToInt32(World.X / MapScale) + cr::MapSize / 2, FMath::RoundToInt32(World.Y / MapScale) + cr::MapSize / 2 };
}

FVector ACityView::CopPosition(const cr::Game& Game, int Index)
{
	const cr::City& City = Game.GetCity();
	const cr::Cop& Cop = Game.Cops()[Index];
	if (Cop.IsStanding())
	{
		return ToWorld(City.positions[Cop.at]);
	}
	const float Driven = 1.0f - static_cast<float>(Cop.timeLeft) / City.graph.RoadTime(Cop.at, Cop.heading);
	return FMath::Lerp(ToWorld(City.positions[Cop.at]), ToWorld(City.positions[Cop.heading]), Driven);
}

void ACityView::ShowCity(const cr::City& City, uint64 Seed)
{
	HideOverlays(false);

	Roads.Clear();
	for (const cr::Edge& Road : City.roads)
	{
		const FVector A = ToWorld(City.positions[Road.a]);
		const FVector B = ToWorld(City.positions[Road.b]);
		// Slightly different heights, so overlapping ends of streets do not flicker.
		Roads.Add(FModelLayer::Strip(A, B, RoadWidth, RoadHeight + (Roads.Num() % 8) * 0.25f), { static_cast<float>(FVector::Dist(A, B)), RoadWidth, 0 });
	}
	Roads.Show();
	Junctions.Clear();
	for (const cr::Point& Position : City.positions)
	{
		Junctions.Add(FModelLayer::Disc(ToWorld(Position), RoadWidth * 1.25f, JunctionHeight), { 0, 0, 0 });
	}
	Junctions.Show();
	RoadGreen.Now.Init(0, City.roads.Num());
	RoadGreen.Wanted.Init(0, City.roads.Num());
	JunctionGreen.Now.Init(0, City.positions.Num());
	JunctionGreen.Wanted.Init(0, City.positions.Num());

	BankRing.Clear();
	BankRing.Add(FModelLayer::Disc(ToWorld(City.positions[City.bank]), RoadWidth * 1.9f, OverlayHeight - 4), { 0, 0, 0 });
	BankRing.Show();

	ShowExits(City);
	Scenery->Show(City, Seed, HighwayWidth, HighwayLength);
	Cars->Reset();
}

// A highway leaves the city at every exit, with a sign over it.
void ACityView::ShowExits(const cr::City& City)
{
	for (UTextRenderComponent* Sign : Signs)
	{
		Sign->DestroyComponent();
	}
	Signs.Reset();
	for (FModelLayer* Layer : { &Highways, &HighwayEnds, &Gantries, &ExitBeams, &ExitPools })
	{
		Layer->Clear();
	}
	for (int i = 0; i < City.exits.Num(); ++i)
	{
		const FVector At = ToWorld(City.positions[City.exits[i]]);
		const FVector Out = At.GetSafeNormal();
		const FRotator Facing = Out.Rotation();
		Highways.Add(FModelLayer::Strip(At, At + Out * HighwayLength, HighwayWidth, RoadHeight - 3), { HighwayLength, HighwayWidth, 0 });
		HighwayEnds.Add(FModelLayer::Disc(At, HighwayWidth * 1.1f, RoadHeight - 1), { 0, 0, 0 });
		Gantries.Add(FTransform(Facing, At + Out * 900), { 1, 1, 1 });
		ExitPools.Add(FModelLayer::Disc(At, RoadWidth * 2.1f, OverlayHeight - 4), { 0, 0, 0 });
		ExitBeams.Add(FTransform(FRotator::ZeroRotator, At + FVector(0, 0, 20), FVector(5.2, 5.2, 26)), {});

		for (const float Side : { -1.0f, 1.0f })
		{
			UTextRenderComponent* Sign = NewObject<UTextRenderComponent>(this);
			Sign->SetupAttachment(RootComponent);
			Sign->SetText(FText::FromString(FString::Printf(TEXT("EXIT %d"), i + 1)));
			Sign->SetHorizontalAlignment(EHTA_Center);
			Sign->SetVerticalAlignment(EVRTA_TextCenter);
			Sign->SetWorldSize(150);
			Sign->SetTextMaterial(LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/UnlitText.UnlitText")));
			Sign->SetTextRenderColor(FColor::White);
			Sign->SetWorldLocationAndRotation(At + Out * (900 + Side * 28) + FVector(0, 0, 592), FRotator(0, Facing.Yaw + (Side > 0 ? 0 : 180), 0));
			Sign->RegisterComponent();
			Signs.Add(Sign);
		}
	}
	for (FModelLayer* Layer : { &Highways, &HighwayEnds, &Gantries, &ExitBeams, &ExitPools })
	{
		Layer->Show();
	}
}

void ACityView::HideOverlays(bool bKeepGreen)
{
	if (!bKeepGreen)
	{
		RoadGreen.Wanted.Init(0, RoadGreen.Wanted.Num());
		JunctionGreen.Wanted.Init(0, JunctionGreen.Wanted.Num());
	}
	for (FModelLayer* Layer : { &BlockRoutes, &ChaseRoutes, &PlannedBlocks, &Barriers, &Moves, &HoveredMove, &Selection, &HintRoute })
	{
		if (Layer->Num() > 0)
		{
			Layer->Clear();
			Layer->Show();
		}
	}
}

void ACityView::ShowOverlays(const cr::Game& Game, const FOverlays& Overlays, int32 Hovered, const FOverlayExtras& Extras)
{
	const cr::City& City = Game.GetCity();
	const cr::PolicePlan& Plan = Game.Plan();
	const auto Position = [&City](int Intersection) { return ToWorld(City.positions[Intersection]); };
	const bool bPolice = Game.GetPoliceAI() == cr::PoliceAI::Player;
	for (FModelLayer* Layer : { &BlockRoutes, &ChaseRoutes, &PlannedBlocks, &Barriers, &Moves, &HoveredMove, &Selection, &HintRoute })
	{
		Layer->Clear();
	}

	// After the last turn the plan is out of date, so show only the roadblocks.
	const bool bPlaying = Game.GetOutcome() == cr::Outcome::Playing;
	const bool bGreen = Overlays.bSafeArea && bPlaying;
	for (int i = 0; i < City.roads.Num(); ++i)
	{
		RoadGreen.Wanted[i] = bGreen && Plan.IsSafeForRobber(City.roads[i].a) && Plan.IsSafeForRobber(City.roads[i].b) ? 1.0f : 0.0f;
	}
	for (int i = 0; i < City.positions.Num(); ++i)
	{
		JunctionGreen.Wanted[i] = bGreen && Plan.IsSafeForRobber(i) ? 1.0f : 0.0f;
	}

	if (Overlays.bCopRoutes && bPlaying)
	{
		for (int i = 0; i < Game.Cops().Num(); ++i)
		{
			const bool bBlocking = Plan.targetOfCop[i] != Game.Robber();
			FModelLayer& Layer = bBlocking ? BlockRoutes : ChaseRoutes;
			const float Width = bBlocking ? 190.0f : 130.0f;
			// From where the cop is now, along its route.
			FVector From = CopPosition(Game, i);
			float Start = 0;
			for (const int Next : Plan.routeOfCop[i])
			{
				const float Length = FVector::Dist(From, Position(Next));
				Layer.Add(FModelLayer::Strip(From, Position(Next), Width, OverlayHeight + (bBlocking ? 6 : 3)), { Length, Width, Start });
				Start += Length;
				From = Position(Next);
			}
		}
	}

	if (Overlays.bRoadblocks)
	{
		for (const int Block : Plan.roadblocks)
		{
			bool bHeld = false;
			for (const cr::Cop& Cop : Game.Cops())
			{
				bHeld |= Cop.IsStanding() && Cop.at == Block;
			}
			if (bPlaying || bHeld)
			{
				PlannedBlocks.Add(FModelLayer::Disc(Position(Block), RoadWidth * 2.0f, OverlayHeight), { 0, 0, 0 });
			}
			if (bHeld)
			{
				// A barrier across every road.
				for (const cr::Road& Road : City.graph.RoadsFrom(Block))
				{
					const FVector Along = (Position(Road.to) - Position(Block)).GetSafeNormal();
					Barriers.Add(FTransform(Along.Rotation(), Position(Block) + Along * 400 + FVector(0, 0, RoadHeight), FVector(1.5, 1.6, 1.5)), { 1, 1, 1 });
				}
			}
		}
	}

	if (bPlaying && !bPolice)
	{
		for (const cr::Road& Road : City.graph.RoadsFrom(Game.Robber()))
		{
			const bool bHovered = Road.to == Hovered;
			(bHovered ? HoveredMove : Moves).Add(FModelLayer::Disc(Position(Road.to), RoadWidth * (bHovered ? 1.45f : 1.15f), OverlayHeight + 10), { 0, 0, 0 });
		}
	}
	if (bPlaying && bPolice)
	{
		// Where the robber could go next, the junction under the mouse, and the selected car with its target.
		if (Overlays.bRoadblocks)
		{
			for (const cr::Road& Road : City.graph.RoadsFrom(Game.Robber()))
			{
				Moves.Add(FModelLayer::Disc(Position(Road.to), RoadWidth * 1.15f, OverlayHeight + 10), { 0, 0, 0 });
			}
		}
		if (Hovered != -1)
		{
			HoveredMove.Add(FModelLayer::Disc(Position(Hovered), RoadWidth * 1.45f, OverlayHeight + 10), { 0, 0, 0 });
		}
		if (Extras.SelectedCop != -1)
		{
			Selection.Add(FModelLayer::Disc(CopPosition(Game, Extras.SelectedCop), RoadWidth * 2.6f, OverlayHeight + 12), { 0, 0, 0 });
			Selection.Add(FModelLayer::Disc(Position(Plan.targetOfCop[Extras.SelectedCop]), RoadWidth * 1.9f, OverlayHeight + 12), { 0, 0, 0 });
		}
	}
	for (int32 i = 1; i < Extras.Hint.Num(); ++i)
	{
		const FVector A = Position(Extras.Hint[i - 1]), B = Position(Extras.Hint[i]);
		HintRoute.Add(FModelLayer::Strip(A, B, 300, OverlayHeight + 8), { static_cast<float>(FVector::Dist(A, B)), 300, 0 });
	}
	for (FModelLayer* Layer : { &BlockRoutes, &ChaseRoutes, &PlannedBlocks, &Barriers, &Moves, &HoveredMove, &Selection, &HintRoute })
	{
		Layer->Show();
	}
}

void ACityView::Tick(float Seconds)
{
	Super::Tick(Seconds);
	// Fade the green area from the old one to the new one.
	const auto Fade = [Seconds](FGreen& Green, const FModelLayer& Layer)
	{
		bool bChanged = false;
		for (int32 i = 0; i < Green.Now.Num(); ++i)
		{
			if (Green.Now[i] != Green.Wanted[i])
			{
				Green.Now[i] = FMath::FInterpConstantTo(Green.Now[i], Green.Wanted[i], Seconds, 3.0f);
				Layer.Component()->SetCustomDataValue(i, 2, Green.Now[i]);
				bChanged = true;
			}
		}
		if (bChanged)
		{
			Layer.Component()->MarkRenderStateDirty();
		}
	};
	Fade(RoadGreen, Roads);
	Fade(JunctionGreen, Junctions);
}

void ACityView::JumpCars(const cr::Game& Game)
{
	Cars->Reset();
	Cars->Show(Game, 1.0f, 0);
}

void ACityView::ShowCars(const cr::Game& Game, float Progress, float Seconds)
{
	Cars->Show(Game, Progress, Seconds);
}
