#pragma once

#include "CoreMinimal.h"
#include "CityView.h"
#include "ArrayStack.h"
#include "Async/Future.h"
#include "Game.h"
#include "RobberSearch.h"
#include "GameFramework/GameModeBase.h"
#include "SpatialGrid.h"
#include "ThinkingView.h"
#include "CopsGameMode.generated.h"

// What the player chooses in the menu.
struct FGameChoices
{
	uint64 Seed = 1;
	int32 Intersections = 200;
	int32 Cops = 6;
	int32 Roadblocks = 6;
	bool bMinimumCutPolice = true;
	bool bPlayPolice = false; // the player gives the police orders, and the robber is the computer
	int32 RobberDepth = 3;    // how many moves the computer robber looks ahead
};

// What the view shows besides the game itself.
struct FOverlayExtras
{
	int32 SelectedCop = -1; // police mode
	TArray<int32> Hint;     // robber mode: a route to show
};

// Runs one game at a time: menu, turns, and the result. The rules themselves
// are in cr::Game.
UCLASS()
class ACopsGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACopsGameMode();
	virtual void Tick(float DeltaSeconds) override;

	FGameChoices Choices;
	FOverlays Overlays;

	bool IsMenuOpen() const { return bMenuOpen; }
	void OpenMenu();
	void StartGame();

	// Null until the first game starts.
	const cr::Game* GetGame() const { return Game.Get(); }
	uint64 GetCitySeed() const { return CitySeed; }
	int32 GetRejectedCities() const { return RejectedCities; }
	bool IsMoving() const { return Progress < 1.0f; }

	// The intersection the robber can move to that is nearest to a place on
	// the ground, or -1.
	int32 MoveNear(const FVector& Ground) const;
	void SetHovered(int32 Intersection);
	void MoveRobber(int32 Intersection);
	void RefreshOverlays();

	// Police mode. The player picks a police car and gives it a target.
	bool IsPlayingPolice() const { return Game && Game->GetPoliceAI() == cr::PoliceAI::Player; }
	int32 GetSelectedCop() const { return Extras.SelectedCop; }
	void SelectCop(int32 Cop);
	void SelectNextCop();
	// Any junction near a place on the ground, or -1.
	int32 JunctionNear(const FVector& Ground) const;
	// Sends the selected car to a junction, or -1 to stop it.
	void GiveOrder(int32 Junction);
	// Gives every car the orders our minimum-cut police would give.
	void LetComputerGiveOrders();
	// The computer robber thinks, on another thread, and then moves.
	void EndPoliceTurn();
	bool IsRobberThinking() const { return RobberSearch.IsValid(); }
	const cr::SearchResult* GetLastSearch() const { return bHasSearch ? &LastSearch : nullptr; }

	// Robber mode: A* finds the fastest route to the exit where the robber is
	// furthest ahead. Pressing again hides it.
	void ToggleHint();
	bool IsHintShown() const { return !Extras.Hint.IsEmpty(); }

	// Takes back the newest thing: an order given this turn (police mode),
	// the robber's search if it is still thinking, or else the last turn.
	void Undo();
	bool CanUndo() const { return Game && (!History.IsEmpty() || !OrderHistory.IsEmpty() || IsRobberThinking()); }

	// The last thing that happened, for the text at the top.
	const FString& GetNews() const { return News; }

	// Shows how the police made their plan. The game waits meanwhile.
	void StartThinking();
	void StopThinking();
	// Null until the first game starts.
	AThinkingView* GetThinking() const { return Thinking; }
	bool IsThinking() const { return Thinking && Thinking->IsOn(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void AddLogLine();
	void SaveLog();
	void WaitForRobber();
	// "looked at 14 junctions, where Dijkstra looks at 71"
	FString CompareWithDijkstra(const cr::DynArray<cr::StartPoint>& Starts, int Goal, const cr::AStarResult& Found) const;

	// Development helpers, see README.md.
	void ReadCommandLine();
	void ScheduleScreenshot(const FString& Path);

	UPROPERTY() TObjectPtr<ACityView> View;
	UPROPERTY() TObjectPtr<AThinkingView> Thinking;
	TUniquePtr<cr::Game> Game;
	TUniquePtr<cr::SpatialGrid> ClickGrid; // finds the intersection under the mouse
	FString Log;
	uint64 CitySeed = 0;
	int32 RejectedCities = 0;
	int32 Hovered = -1;
	float Progress = 1.0f; // of the cars through the current turn
	float TurnSeconds = 1.0f;
	bool bMenuOpen = true;

	FOverlayExtras Extras;
	FString News;
	TFuture<cr::SearchResult> RobberSearch;
	float RobberThinkingSeconds = 0;
	cr::SearchResult LastSearch;
	bool bHasSearch = false;

	// Undo: the game before each turn, and the orders before each change this turn.
	cr::ArrayStack<cr::GameState> History;
	cr::ArrayStack<cr::DynArray<int>> OrderHistory;
};
