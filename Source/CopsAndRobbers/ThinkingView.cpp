#include "ThinkingView.h"

#include "ArrayStack.h"
#include "CityView.h"
#include "HUDStyle.h"
#include "Hungarian.h"

using namespace HUDStyle;

namespace
{
	constexpr float LowHeight = 25.0f;
	constexpr float MiddleHeight = 30.0f;
	constexpr float HighHeight = 35.0f;

	const TCHAR* Plural(int Count)
	{
		return Count == 1 ? TEXT("") : TEXT("s");
	}
}

AThinkingView::AThinkingView()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AThinkingView::BeginPlay()
{
	Super::BeginPlay();
	const auto Create = [this](FModelLayer& Layer, const TCHAR* Model, const TCHAR* Material)
	{
		Layer.Create(*this, Model, Material, 3, false, 10 + Layers.Num());
		Layers.Add(&Layer);
	};
	Create(RobberRoads, TEXT("SM_Strip"), TEXT("MI_RobberArea"));
	Create(CopRoads, TEXT("SM_Strip"), TEXT("MI_CopArea"));
	Create(RobberDots, TEXT("SM_Disc"), TEXT("MI_RobberDot"));
	Create(CopDots, TEXT("SM_Disc"), TEXT("MI_CopDot"));
	Create(Pairs, TEXT("SM_Strip"), TEXT("MI_Pair"));
	Create(FlowRoads, TEXT("SM_Strip"), TEXT("MI_Flow"));
	Create(FlowDots, TEXT("SM_Disc"), TEXT("MI_FlowDot"));
	Create(NewRoute, TEXT("SM_Strip"), TEXT("MI_NewRoute"));
	Create(ChaseRoutes, TEXT("SM_Strip"), TEXT("MI_ChaseRoute"));
	Create(BlockRoutes, TEXT("SM_Strip"), TEXT("MI_BlockRoute"));
	Create(Blocks, TEXT("SM_Disc"), TEXT("MI_PlannedBlock"));
}

void AThinkingView::Start(const cr::Game& InGame)
{
	Game = &InGame;
	LastTime = 1;
	for (const cr::DynArray<int>* Times : { &Game->Plan().robberTime, &Game->Plan().copTime })
	{
		for (const int Time : *Times)
		{
			LastTime = Time == cr::Unreachable ? LastTime : FMath::Max(LastTime, Time);
		}
	}
	Steps.Reset();
	AddSteps();
	GoTo(0);
}

void AThinkingView::Stop()
{
	Game = nullptr;
	for (FModelLayer* Layer : Layers)
	{
		if (Layer->Num() > 0)
		{
			Layer->Clear();
			Layer->Show();
		}
	}
}

void AThinkingView::GoTo(int32 Index)
{
	StepIndex = Index;
	Clock = 0;
	bDrawn = false;
}

bool AThinkingView::Next()
{
	if (GetProgress() < 1)
	{
		Clock = GetStep().Seconds;
		bDrawn = false;
		return true;
	}
	if (StepIndex + 1 == Steps.Num())
	{
		return false;
	}
	GoTo(StepIndex + 1);
	return true;
}

void AThinkingView::Back()
{
	GoTo(FMath::Max(StepIndex - 1, 0));
}

void AThinkingView::JumpTo(float Place)
{
	GoTo(FMath::Clamp(FMath::FloorToInt32(Place) - 1, 0, Steps.Num() - 1));
	const float Part = FMath::Frac(Place);
	Clock = GetStep().Seconds * (Part > 0 ? Part : 1);
	Draw();
	bDrawn = true;
}

void AThinkingView::Tick(float Seconds)
{
	Super::Tick(Seconds);
	if (Game && !bDrawn)
	{
		Clock += Seconds;
		bDrawn = GetProgress() >= 1; // then nothing moves any more
		Draw();
	}
}

void AThinkingView::AddStep(FThinkingStep::EKind Kind, const TCHAR* Title, std::initializer_list<FString> Lines, const FString& Conclusion, const FLinearColor& Color, float Seconds)
{
	FThinkingStep Step;
	Step.Kind = Kind;
	Step.Title = Title;
	Step.Lines = Lines;
	Step.Conclusion = Conclusion;
	Step.Color = Color;
	Step.Seconds = Seconds;
	Steps.Add(MoveTemp(Step));
}

void AThinkingView::AddSteps()
{
	using EKind = FThinkingStep::EKind;
	const cr::PolicePlan& Plan = Game->Plan();
	const cr::PoliceThinking& Thinking = Plan.thinking;

	AddStep(EKind::RobberTimes, TEXT("Dijkstra from your car"), {
		TEXT("How soon can you be at each junction?"),
		TEXT("The search spreads out along the roads. It always takes the nearest junction next, which a binary heap finds quickly.") },
		TEXT("Now the police know your fastest time to every junction."), Pink, 4);
	AddStep(EKind::CopTimes, TEXT("Dijkstra from all police cars at once"), {
		TEXT("How soon can the first cop be at each junction?"),
		TEXT("Blue: a cop is there first, or it is a tie. Pink: you are first.") },
		TEXT("Roadblocks can only go on blue junctions."), LightBlue, 4);

	const FString Cheapest = TEXT("It gives each roadblock its own cop, with the least total driving.");
	const FString Late = TEXT("A cop who would be there after you cannot be used (\"late\").");
	const auto AddMatching = [&](const cr::Assignment& Assignment, const TCHAR* Conclusion)
	{
		if (!Assignment.copOfPlace.IsEmpty())
		{
			AddStep(EKind::Matching, TEXT("Hungarian algorithm: who goes where"), { Cheapest, Late }, Conclusion, LightBlue, 3);
			Steps.Last().Assignment = &Assignment;
		}
	};

	const cr::MinimumCut& Cut = Thinking.cut;
	if (Thinking.lookedForCut)
	{
		const FString Meaning = Cut.possible
			? FString::Printf(TEXT("Maximum flow = %d. The police need at least %d roadblock%s."), Cut.flow, Cut.flow, Plural(Cut.flow))
			: FString(TEXT("The last route has no blue junction, so nobody can block it. There is no cut."));
		AddStep(EKind::Flow, TEXT("Maximum flow: Edmonds-Karp"), {
			TEXT("How many routes to the exits fit, if each blue junction takes only one?"),
			TEXT("Each search is a BFS that finds the shortest route with room left. It may move an earlier route out of the way.") },
			Meaning, Green, 1.3f * Cut.searches.Num());
	}
	if (Thinking.lookedForCut && Cut.possible)
	{
		const int Allowed = Game->MaxRoadblocks();
		const auto AddCut = [&](const cr::DynArray<int>& Places, const TCHAR* Which, const FString& Conclusion)
		{
			AddStep(EKind::Cut, TEXT("Minimum cut: where to block"), {
				FString::Printf(TEXT("Max-flow = min-cut: %d roadblock%s can stop every route."), Cut.flow, Plural(Cut.flow)),
				Which, TEXT("Pink is all you could still reach.") }, Conclusion, Red, 2.5f);
			Steps.Last().Cut = &Places;
		};
		const bool bEnough = Cut.flow <= Allowed;
		AddCut(Cut.nearRobber, TEXT("This is the smallest cut closest to you."), bEnough
			? FString::Printf(TEXT("The police may hold %d roadblock%s, so they try it."), Allowed, Plural(Allowed))
			: FString::Printf(TEXT("The police may hold only %d, so they cannot seal the city."), Allowed));
		for (int i = 0; i < Thinking.assignments.Num() && bEnough; ++i)
		{
			const cr::Assignment& Assignment = Thinking.assignments[i];
			if (i == 2)
			{
				break; // the one for the likely routes, which comes later
			}
			if (i == 1)
			{
				bool bSame = true;
				for (int p = 0; p < Assignment.places.Num(); ++p)
				{
					bSame &= Assignment.places[p] == Thinking.assignments[0].places[p];
				}
				if (bSame)
				{
					break; // there is only one smallest cut, and it has been shown
				}
				AddCut(Cut.nearExits, TEXT("This is the smallest cut closest to the exits."),
					TEXT("The first one failed, so the police try this one."));
			}
			AddMatching(Assignment, Assignment.inTime
				? TEXT("Every roadblock has a cop in time: the city is sealed.")
				: TEXT("Some roadblock would always be late, so this cut fails."));
		}
	}
	else if (!Thinking.lookedForCut && Plan.kind == cr::PlanKind::Sealed)
	{
		AddMatching(Thinking.assignments.Last(), TEXT("The city was sealed on an earlier turn, so the roadblocks stay the same."));
	}

	if (!Thinking.likelyRoutes.IsEmpty())
	{
		AddStep(EKind::LikelyRoutes, TEXT("Second choice: wait on your likely routes"), {
			TEXT("The city cannot be sealed, so the police look at your fastest route to each exit, nearest exit first."),
			TEXT("They block the first junction on it where a free cop can be in time.") },
			FString::Printf(TEXT("%d roadblock%s for your %d fastest routes."), Plan.roadblocks.Num(), Plural(Plan.roadblocks.Num()), Thinking.likelyRoutes.Num()), Orange, 1.1f * Thinking.likelyRoutes.Num());
		if (!Plan.roadblocks.IsEmpty())
		{
			AddMatching(Thinking.assignments.Last(), TEXT("Every roadblock has a cop in time."));
		}
	}

	int Chasing = 0;
	for (const int Target : Plan.targetOfCop)
	{
		Chasing += Target == Game->Robber();
	}
	const int Blocking = Plan.targetOfCop.Num() - Chasing;
	const FString Blockers = FString::Printf(TEXT("%d police car%s to the roadblocks."), Blocking, Blocking == 1 ? TEXT(" drives") : TEXT("s drive"));
	const FString Chasers = FString::Printf(TEXT("%d without a roadblock drive%s straight at you."), Chasing, Chasing == 1 ? TEXT("s") : TEXT(""));
	const FString YourTurn = TEXT("Now it is your move.");
	if (Blocking == 0)
	{
		AddStep(EKind::Plan, TEXT("The plan: chase"), { TEXT("Every police car takes the fastest road to you."),
			Thinking.lookedForCut ? TEXT("No roadblock would be in time.") : TEXT("The simple chase does not use roadblocks.") }, YourTurn, LightBlue, 1.5f);
	}
	else
	{
		AddStep(EKind::Plan, Plan.kind == cr::PlanKind::Sealed ? TEXT("The plan: the city is sealed") : TEXT("The plan: guard your likely routes"),
			{ Blockers, Chasing > 0 ? Chasers : FString(TEXT("Nobody is left to chase you.")) }, YourTurn, Plan.kind == cr::PlanKind::Sealed ? Red : Orange, 1.5f);
	}
}

FString AThinkingView::GetLiveLine() const
{
	if (GetProgress() >= 1)
	{
		return GetStep().Conclusion;
	}
	const cr::PoliceThinking& Thinking = Game->Plan().thinking;
	switch (GetStep().Kind)
	{
	case FThinkingStep::EKind::RobberTimes:
	case FThinkingStep::EKind::CopTimes:
	{
		const cr::DynArray<int>& Times = GetStep().Kind == FThinkingStep::EKind::RobberTimes ? Game->Plan().robberTime : Game->Plan().copTime;
		int Reached = 0;
		for (const int Time : Times)
		{
			Reached += Time <= GetProgress() * LastTime;
		}
		return FString::Printf(TEXT("%d of %d junctions reached"), Reached, Times.Num());
	}
	case FThinkingStep::EKind::Flow:
	{
		const int32 Count = Thinking.cut.searches.Num();
		const int32 Now = FMath::Min(FMath::FloorToInt32(GetProgress() * Count), Count - 1);
		bool bUndoes = false;
		for (const cr::FlowStep& Step : Thinking.cut.searches[Now])
		{
			bUndoes |= Step.undo;
		}
		return FString::Printf(TEXT("Search %d%s"), Now + 1, bUndoes ? TEXT(": moves an earlier route to make room") : TEXT(": found a route"));
	}
	case FThinkingStep::EKind::LikelyRoutes:
	{
		const int32 Count = Thinking.likelyRoutes.Num();
		const int32 Now = FMath::Min(FMath::FloorToInt32(GetProgress() * Count), Count - 1);
		return FString::Printf(TEXT("Route %d of %d: %s"), Now + 1, Count, Thinking.likelyRoutes[Now].roadblock == -1 ? TEXT("no free cop is in time") : TEXT("a cop can be in time"));
	}
	case FThinkingStep::EKind::Matching:
		return GetProgress() < 0.5f ? TEXT("These cops would be in time") : TEXT("The best total");
	default:
		return FString();
	}
}

// --------------------------------------------------------------- drawing

FVector AThinkingView::Position(int Intersection) const
{
	return ACityView::ToWorld(Game->GetCity().positions[Intersection]);
}

FVector AThinkingView::CopPosition(int Index) const
{
	return ACityView::CopPosition(*Game, Index);
}

void AThinkingView::AddLine(FModelLayer& Layer, const FVector& From, const FVector& To, float Width, float Height, float Start)
{
	const float Length = FVector::Dist(From, To);
	if (Length > 1)
	{
		Layer.Add(FModelLayer::Strip(From, To, Width, Height), { Length, Width, Start });
	}
}

void AThinkingView::AddDot(FModelLayer& Layer, int Intersection, float Size, float Height)
{
	Layer.Add(FModelLayer::Disc(Position(Intersection), Size, Height), { 0, 0, 0 });
}

void AThinkingView::AddRoute(FModelLayer& Layer, const TArray<FVector>& Places, float Part, float Width, float Height)
{
	float Total = 0;
	for (int32 i = 1; i < Places.Num(); ++i)
	{
		Total += FVector::Dist(Places[i - 1], Places[i]);
	}
	const float End = Total * Part;
	float Start = 0;
	for (int32 i = 1; i < Places.Num() && Start < End; ++i)
	{
		const float Length = FVector::Dist(Places[i - 1], Places[i]);
		const FVector To = Length > End - Start ? FMath::Lerp(Places[i - 1], Places[i], (End - Start) / Length) : Places[i];
		AddLine(Layer, Places[i - 1], To, Width, Height, Start);
		Start += Length;
	}
}

void AThinkingView::AddCopRoute(int Cop, float Part)
{
	TArray<FVector> Places = { CopPosition(Cop) };
	for (const int Next : Game->Plan().routeOfCop[Cop])
	{
		Places.Add(Position(Next));
	}
	const bool bBlocking = Game->Plan().targetOfCop[Cop] != Game->Robber();
	AddRoute(bBlocking ? BlockRoutes : ChaseRoutes, Places, Part, bBlocking ? 230 : 160, bBlocking ? HighHeight : MiddleHeight);
}

float AThinkingView::PartOf(int32 Index, int32 Count) const
{
	return FMath::Clamp(GetProgress() * Count - Index, 0.0f, 1.0f);
}

void AThinkingView::Draw()
{
	for (FModelLayer* Layer : Layers)
	{
		Layer->Clear();
	}
	switch (GetStep().Kind)
	{
	case FThinkingStep::EKind::RobberTimes: DrawTimes(GetProgress() * LastTime, -1); break;
	case FThinkingStep::EKind::CopTimes: DrawTimes(LastTime, GetProgress() * LastTime); break;
	case FThinkingStep::EKind::Flow: DrawFlow(); break;
	case FThinkingStep::EKind::Cut: DrawCut(*GetStep().Cut); break;
	case FThinkingStep::EKind::LikelyRoutes: DrawLikelyRoutes(); break;
	case FThinkingStep::EKind::Matching: DrawMatching(*GetStep().Assignment); break;
	case FThinkingStep::EKind::Plan: DrawPlan(); break;
	}
	for (FModelLayer* Layer : Layers)
	{
		Layer->Show();
	}
}

void AThinkingView::DrawTimes(float RobberTime, float CopTime)
{
	const cr::City& City = Game->GetCity();
	const cr::PolicePlan& Plan = Game->Plan();
	for (const cr::Edge& Road : City.roads)
	{
		const float Length = City.graph.RoadTime(Road.a, Road.b);
		const FVector A = Position(Road.a), B = Position(Road.b);
		const auto Cover = [&](FModelLayer& Layer, float From, float To)
		{
			AddLine(Layer, FMath::Lerp(A, B, From / Length), FMath::Lerp(A, B, To / Length), 260, LowHeight);
		};

		// The part that cops reach first starts at the ends where they are
		// first, and stops where they would meet the robber.
		const float CopA = Plan.copTime[Road.a], CopB = Plan.copTime[Road.b];
		const bool bCopFirstA = !Plan.IsSafeForRobber(Road.a), bCopFirstB = !Plan.IsSafeForRobber(Road.b);
		const float LimitA = !bCopFirstA ? 0 : bCopFirstB ? Length : FMath::Clamp((Plan.robberTime[Road.b] + Length - CopA) / 2, 0.0f, Length);
		const float LimitB = !bCopFirstB ? 0 : bCopFirstA ? Length : FMath::Clamp((Plan.robberTime[Road.a] + Length - CopB) / 2, 0.0f, Length);
		const float FromA = FMath::Clamp(CopTime - CopA, 0.0f, LimitA);
		const float ToB = FMath::Max(Length - FMath::Clamp(CopTime - CopB, 0.0f, LimitB), FromA);
		Cover(CopRoads, 0, FromA);
		Cover(CopRoads, ToB, Length);

		// The robber has the rest, as far as the search has come.
		const float RobberA = FMath::Clamp(RobberTime - Plan.robberTime[Road.a], 0.0f, Length);
		const float RobberB = FMath::Max(Length - FMath::Clamp(RobberTime - Plan.robberTime[Road.b], 0.0f, Length), RobberA);
		Cover(RobberRoads, FromA, FMath::Clamp(RobberA, FromA, ToB));
		Cover(RobberRoads, FMath::Clamp(RobberB, FromA, ToB), ToB);
	}
	for (int i = 0; i < City.positions.Num(); ++i)
	{
		if (!Plan.IsSafeForRobber(i) && Plan.copTime[i] <= CopTime)
		{
			AddDot(CopDots, i, 620, MiddleHeight);
		}
		else if (Plan.robberTime[i] <= RobberTime)
		{
			AddDot(RobberDots, i, 620, MiddleHeight);
		}
	}
}

// Blue where a roadblock is possible, pink where it is not.
void AThinkingView::DrawJunctions()
{
	for (int i = 0; i < Game->GetCity().positions.Num(); ++i)
	{
		AddDot(Game->Plan().IsSafeForRobber(i) ? RobberDots : CopDots, i, 420, LowHeight);
	}
}

void AThinkingView::DrawFlow()
{
	const cr::MinimumCut& Cut = Game->Plan().thinking.cut;
	const int32 Count = Cut.searches.Num();
	const int32 Done = FMath::FloorToInt32(GetProgress() * Count);
	DrawJunctions();
	for (const cr::RoadFlow& Road : Cut.FlowAfter(Done))
	{
		AddLine(FlowRoads, Position(Road.from), Position(Road.to), 280, MiddleHeight);
		if (!Game->Plan().IsSafeForRobber(Road.to))
		{
			AddDot(FlowDots, Road.to, 620, MiddleHeight + 2); // full
		}
	}
	// The route being found. If nobody can block the last one, it stays.
	const int32 Now = Done < Count ? Done : Cut.possible ? -1 : Count - 1;
	if (Now != -1)
	{
		TArray<FVector> Places = { Position(Game->Robber()) };
		for (const cr::FlowStep& Step : Cut.searches[Now])
		{
			Places.Add(Position(Step.to));
		}
		AddRoute(NewRoute, Places, FMath::Min(PartOf(Now, Count) * 1.35f, 1.0f), 340, HighHeight);
	}
}

void AThinkingView::DrawCut(const cr::DynArray<int>& Cut)
{
	// What the robber can still reach without passing a roadblock
	// (depth-first search with our own stack).
	const cr::City& City = Game->GetCity();
	cr::DynArray<bool> Blocked, Reached;
	Blocked.Resize(City.positions.Num(), false);
	Reached.Resize(City.positions.Num(), false);
	for (const int Place : Cut)
	{
		Blocked[Place] = true;
	}
	cr::ArrayStack<int> Waiting;
	Waiting.Push(Game->Robber());
	Reached[Game->Robber()] = true;
	while (!Waiting.IsEmpty())
	{
		for (const cr::Road& Road : City.graph.RoadsFrom(Waiting.Pop()))
		{
			if (!Reached[Road.to] && !Blocked[Road.to])
			{
				Reached[Road.to] = true;
				Waiting.Push(Road.to);
			}
		}
	}

	const float Time = FMath::Clamp(GetProgress() * 2 - 1, 0.0f, 1.0f) * LastTime;
	if (Time > 0)
	{
		for (const cr::Edge& Road : City.roads)
		{
			const int RobberTime = FMath::Min(Reached[Road.a] ? Game->Plan().robberTime[Road.a] : cr::Unreachable,
				Reached[Road.b] ? Game->Plan().robberTime[Road.b] : cr::Unreachable);
			if (Time >= RobberTime)
			{
				AddLine(RobberRoads, Position(Road.a), Position(Road.b), 150, LowHeight);
			}
		}
	}
	for (int i = 0; i < City.positions.Num(); ++i)
	{
		if (Reached[i] && Time > 0 && Time >= Game->Plan().robberTime[i])
		{
			AddDot(RobberDots, i, 400, MiddleHeight);
		}
	}
	for (int i = 0; i < Cut.Num(); ++i)
	{
		if (GetProgress() * 2 * Cut.Num() > i)
		{
			AddDot(Blocks, Cut[i], 1700, HighHeight);
		}
	}
}

void AThinkingView::DrawLikelyRoutes()
{
	const cr::DynArray<cr::LikelyRoute>& Routes = Game->Plan().thinking.likelyRoutes;
	for (int i = 0; i < Routes.Num(); ++i)
	{
		const float Part = PartOf(i, Routes.Num());
		TArray<FVector> Places;
		for (const int Place : Routes[i].route)
		{
			Places.Add(Position(Place));
		}
		AddRoute(Part < 1 ? NewRoute : Pairs, Places, FMath::Min(Part * 1.6f, 1.0f), Part < 1 ? 340 : 200, Part < 1 ? HighHeight : LowHeight);
		if (Part > 0.6f && Routes[i].roadblock != -1)
		{
			AddDot(Blocks, Routes[i].roadblock, 1500, HighHeight);
		}
	}
}

void AThinkingView::DrawMatching(const cr::Assignment& Assignment)
{
	const bool bChosen = GetProgress() > 0.5f;
	for (int Row = 0; Row < Assignment.places.Num(); ++Row)
	{
		AddDot(Blocks, Assignment.places[Row], 1500, HighHeight);
		for (int Cop = 0; Cop < Assignment.cost[Row].Num(); ++Cop)
		{
			// First every pair that is in time, then only the best ones.
			const bool bInTime = Assignment.cost[Row][Cop] != cr::NotAllowed;
			if (!bChosen && bInTime && GetProgress() * 2.4f * Assignment.places.Num() > Row)
			{
				AddLine(Pairs, CopPosition(Cop), Position(Assignment.places[Row]), 190, MiddleHeight);
			}
			else if (bChosen && bInTime && Cop == Assignment.copOfPlace[Row])
			{
				const float Part = FMath::Clamp(GetProgress() * 2 - 1, 0.0f, 1.0f);
				if (Assignment.inTime)
				{
					AddCopRoute(Cop, Part);
				}
				else
				{
					AddLine(Pairs, CopPosition(Cop), Position(Assignment.places[Row]), 190, MiddleHeight);
				}
			}
		}
	}
}

void AThinkingView::DrawPlan()
{
	for (const int Block : Game->Plan().roadblocks)
	{
		AddDot(Blocks, Block, 1500, HighHeight);
	}
	for (int Cop = 0; Cop < Game->Cops().Num(); ++Cop)
	{
		AddCopRoute(Cop, GetProgress());
	}
}
