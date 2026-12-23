#pragma once

#include "CoreMinimal.h"
#include "Game.h"
#include "GameFramework/Actor.h"
#include "ModelLayer.h"
#include "ThinkingView.generated.h"

// One step of the police's thinking.
struct FThinkingStep
{
	enum class EKind
	{
		RobberTimes, // Dijkstra from the robber
		CopTimes,    // Dijkstra from all cops at once
		Flow,        // Edmonds-Karp, one search after the other
		Cut,         // the roadblocks of a smallest cut
		LikelyRoutes, // where to wait if the city cannot be sealed
		Matching,    // the Hungarian algorithm
		Plan         // where every cop goes
	};
	EKind Kind;
	FString Title;
	TArray<FString> Lines;
	FString Conclusion; // shown when the drawing is finished
	FLinearColor Color;
	float Seconds = 1; // how long the drawing takes
	const cr::DynArray<int>* Cut = nullptr; // for Cut
	const cr::Assignment* Assignment = nullptr; // for Matching
};

// Shows how the police came to their plan, one algorithm at a time. It draws
// what cr::PoliceThinking recorded and computes nothing new about the plan.
UCLASS()
class AThinkingView : public AActor
{
	GENERATED_BODY()

public:
	AThinkingView();

	// The game must stay as it is until Stop.
	void Start(const cr::Game& InGame);
	void Stop();
	bool IsOn() const { return Game != nullptr; }

	// Finishes the drawing of this step, or goes to the next one. Returns false
	// at the end.
	bool Next();
	void Back();
	// Development helper: 3.4 is 40% through step 3, and 3 is all of it.
	void JumpTo(float Place);

	const FThinkingStep& GetStep() const { return Steps[StepIndex]; }
	int32 GetStepIndex() const { return StepIndex; }
	int32 NumSteps() const { return Steps.Num(); }
	// From 0 to 1, when the drawing is finished.
	float GetProgress() const { return FMath::Clamp(Clock / GetStep().Seconds, 0.0f, 1.0f); }
	// What is happening at this moment, or the conclusion at the end.
	FString GetLiveLine() const;

	virtual void Tick(float Seconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void AddSteps();
	void AddStep(FThinkingStep::EKind Kind, const TCHAR* Title, std::initializer_list<FString> Lines, const FString& Conclusion, const FLinearColor& Color, float Seconds);
	void GoTo(int32 Index);

	void Draw();
	// The areas that the robber and the cops have reached by some time.
	void DrawTimes(float RobberTime, float CopTime);
	void DrawJunctions();
	void DrawFlow();
	void DrawCut(const cr::DynArray<int>& Cut);
	void DrawLikelyRoutes();
	void DrawMatching(const cr::Assignment& Assignment);
	void DrawPlan();

	FVector Position(int Intersection) const;
	FVector CopPosition(int Cop) const;
	void AddLine(FModelLayer& Layer, const FVector& From, const FVector& To, float Width, float Height, float Start = 0);
	void AddDot(FModelLayer& Layer, int Intersection, float Size, float Height);
	// The first part of a route through these places.
	void AddRoute(FModelLayer& Layer, const TArray<FVector>& Places, float Part, float Width, float Height);
	void AddCopRoute(int Cop, float Part);
	// How far one of several equal parts of the step is, from 0 to 1.
	float PartOf(int32 Index, int32 Count) const;

	FModelLayer RobberRoads, CopRoads, RobberDots, CopDots;
	FModelLayer FlowRoads, FlowDots, NewRoute, Pairs, Blocks, BlockRoutes, ChaseRoutes;
	TArray<FModelLayer*> Layers;

	const cr::Game* Game = nullptr;
	TArray<FThinkingStep> Steps;
	int32 StepIndex = 0;
	float Clock = 0;
	float LastTime = 0; // when Dijkstra reaches the last junction
	bool bDrawn = false;
};
