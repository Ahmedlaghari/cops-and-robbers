#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game.h"
#include "ModelLayer.h"
#include "CityView.generated.h"

class ACityCars;
class ACityScenery;
class UTextRenderComponent;

// Which overlays the player has switched on.
struct FOverlays
{
	bool bSafeArea = true;
	bool bRoadblocks = true;
	bool bCopRoutes = true;
};

// Draws a cr::Game: the roads, the exits, the bank and the overlays here, and
// the rest through ACityScenery and ACityCars. It only reads the game and
// never changes it.
UCLASS()
class ACityView : public AActor
{
	GENERATED_BODY()

public:
	ACityView();

	// All sizes are in centimetres. One map unit is 10 cm.
	static constexpr float RoadWidth = 520.0f;
	static FVector ToWorld(cr::Point Position);
	static cr::Point ToMap(const FVector& World);
	// Where a cop is now, which can be halfway along a road.
	static FVector CopPosition(const cr::Game& Game, int Index);

	// Builds everything that does not change during a game.
	void ShowCity(const cr::City& City, uint64 Seed);

	// Redraws the overlays and the places the robber can go. Pass Hovered = -1 for none.
	void ShowOverlays(const cr::Game& Game, const FOverlays& Overlays, int32 Hovered, const struct FOverlayExtras& Extras);
	// Removes them. The green area can stay until the next ShowOverlays.
	void HideOverlays(bool bKeepGreen);

	// Draws the cars. Progress goes from 0 (start of the last turn) to 1 (now).
	void ShowCars(const cr::Game& Game, float Progress, float Seconds);
	// Puts the cars straight where the game has them, after an undo.
	void JumpCars(const cr::Game& Game);

	virtual void Tick(float Seconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void ShowExits(const cr::City& City);

	UPROPERTY() TObjectPtr<ACityScenery> Scenery;
	UPROPERTY() TObjectPtr<ACityCars> Cars;
	UPROPERTY() TArray<TObjectPtr<UTextRenderComponent>> Signs;

	FModelLayer Roads, Junctions, Highways, HighwayEnds;
	FModelLayer Gantries, ExitBeams, ExitPools, BankRing;
	FModelLayer BlockRoutes, ChaseRoutes, PlannedBlocks, Barriers, Moves, HoveredMove, Selection, HintRoute;

	// How green each road and junction is now, and how green it should become.
	struct FGreen
	{
		TArray<float> Now, Wanted;
	};
	FGreen RoadGreen, JunctionGreen;
};
