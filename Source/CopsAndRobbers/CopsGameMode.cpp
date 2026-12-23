#include "CopsGameMode.h"

#include "CopsCamera.h"
#include "CopsHUD.h"
#include "Async/Async.h"
#include "CopsPlayerController.h"
#include "FairCity.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ScriptedRobber.h"
#include "TimerManager.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogCops, Log, All);

ACopsGameMode::ACopsGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ACopsCamera::StaticClass();
	PlayerControllerClass = ACopsPlayerController::StaticClass();
	HUDClass = ACopsHUD::StaticClass();
}

void ACopsGameMode::BeginPlay()
{
	Super::BeginPlay();
	View = GetWorld()->SpawnActor<ACityView>();
	Thinking = GetWorld()->SpawnActor<AThinkingView>();
	ReadCommandLine();
}

void ACopsGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	WaitForRobber();
	Super::EndPlay(Reason);
}

void ACopsGameMode::WaitForRobber()
{
	// The search reads the game, so the game must not change or go away until it ends.
	if (RobberSearch.IsValid())
	{
		RobberSearch.Wait();
		RobberSearch.Reset();
	}
}

void ACopsGameMode::OpenMenu()
{
	StopThinking();
	WaitForRobber();
	bMenuOpen = true;
}

void ACopsGameMode::StartGame()
{
	StopThinking();
	WaitForRobber();
	if (Choices.bPlayPolice)
	{
		Choices.Roadblocks = Choices.Cops; // the fair-city check assumes every car can block
	}
	cr::CitySettings Settings;
	Settings.seed = Choices.Seed;
	Settings.intersections = Choices.Intersections;
	Settings.cops = Choices.Cops;
	cr::FairCity Fair = cr::GenerateFairCity(Settings, Choices.Roadblocks);
	if (!Fair.found)
	{
		UE_LOG(LogCops, Warning, TEXT("No fair city found for seed %llu, using the last one tried"), Choices.Seed);
	}
	CitySeed = Fair.seed;
	RejectedCities = Fair.rejectedEasy + Fair.rejectedImpossible;
	const cr::PoliceAI Police = Choices.bPlayPolice ? cr::PoliceAI::Player : Choices.bMinimumCutPolice ? cr::PoliceAI::MinimumCut : cr::PoliceAI::Chase;
	Game = MakeUnique<cr::Game>(MoveTemp(Fair.city), Police, Choices.Roadblocks);

	const cr::City& City = Game->GetCity();
	ClickGrid = MakeUnique<cr::SpatialGrid>(City.spacing);
	for (int i = 0; i < City.positions.Num(); ++i)
	{
		ClickGrid->Add(City.positions[i], i);
	}

	Log = FString::Printf(TEXT("# seed %llu (city seed %llu), %d intersections, %d cops, %d roadblocks, %s police\nturn,time,robber,plan,cut size,roadblocks,result\n"),
		Choices.Seed, CitySeed, City.positions.Num(), Choices.Cops, Choices.Roadblocks,
		Choices.bPlayPolice ? TEXT("player's") : Choices.bMinimumCutPolice ? TEXT("min-cut") : TEXT("chase"));
	AddLogLine();

	bMenuOpen = false;
	Hovered = -1;
	Progress = 1.0f;
	Extras = FOverlayExtras();
	Extras.SelectedCop = Choices.bPlayPolice ? 0 : -1;
	History = cr::ArrayStack<cr::GameState>();
	OrderHistory = cr::ArrayStack<cr::DynArray<int>>();
	bHasSearch = false;
	News = Choices.bPlayPolice ? TEXT("Click a police car, then the junction it should drive to. Press Enter when all have their orders.") : TEXT("");
	View->ShowCity(City, CitySeed);
	View->ShowCars(*Game, 1.0f, 0);
	RefreshOverlays();
}

void ACopsGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Game)
	{
		return;
	}
	if (IsMoving())
	{
		Progress = FMath::Min(1.0f, Progress + DeltaSeconds / TurnSeconds);
		if (!IsMoving())
		{
			RefreshOverlays();
		}
	}
	// Give the robber at least a moment, so the player sees that it thinks.
	RobberThinkingSeconds += DeltaSeconds;
	if (RobberSearch.IsValid() && RobberSearch.IsReady() && RobberThinkingSeconds > 0.6f)
	{
		LastSearch = RobberSearch.Get();
		RobberSearch.Reset();
		bHasSearch = true;
		const TCHAR* Belief = LastSearch.value >= cr::Sure ? TEXT("It is sure it can escape.")
			: LastSearch.value <= -cr::Sure ? TEXT("It thinks it is trapped.")
			: LastSearch.value >= 0 ? TEXT("It thinks it is ahead.") : TEXT("It thinks it is behind, and plays for time.");
		News = FString::Printf(TEXT("The robber looked %d move%s ahead: %lld positions, alpha-beta skipped %lld times. %s"), LastSearch.depth,
			LastSearch.depth == 1 ? TEXT("") : TEXT("s"), LastSearch.positions, LastSearch.cutoffs, Belief);
		MoveRobber(LastSearch.move);
	}
	View->ShowCars(*Game, Progress, DeltaSeconds);
}

FString ACopsGameMode::CompareWithDijkstra(const cr::DynArray<cr::StartPoint>& Starts, int Goal, const cr::AStarResult& Found) const
{
	const cr::AStarResult Blind = cr::AStar(Game->GetCity().graph, Game->GetCity().positions).Find(Starts, Goal, false);
	return FString::Printf(TEXT("A* looked at %d junctions, where Dijkstra looks at %d."), Found.expanded, Blind.expanded);
}

void ACopsGameMode::SelectCop(int32 Cop)
{
	if (IsPlayingPolice() && Cop >= 0 && Cop < Game->Cops().Num())
	{
		Extras.SelectedCop = Cop;
		RefreshOverlays();
	}
}

void ACopsGameMode::SelectNextCop()
{
	if (IsPlayingPolice())
	{
		SelectCop((Extras.SelectedCop + 1) % Game->Cops().Num());
	}
}

int32 ACopsGameMode::JunctionNear(const FVector& Ground) const
{
	if (!Game || bMenuOpen || IsMoving() || IsThinking())
	{
		return -1;
	}
	return ClickGrid->FindNearest(ACityView::ToMap(Ground), Game->GetCity().spacing / 2);
}

void ACopsGameMode::GiveOrder(int32 Junction)
{
	if (!IsPlayingPolice() || IsMoving() || IsRobberThinking() || Game->GetOutcome() != cr::Outcome::Playing || Extras.SelectedCop < 0)
	{
		return;
	}
	const int32 Cop = Extras.SelectedCop;
	OrderHistory.Push(Game->Orders());
	const cr::AStarResult Found = Game->SetCopTarget(Cop, Junction);
	cr::DynArray<cr::StartPoint> Starts;
	cr::AddStarts(Game->GetCity().graph, Game->Cops()[Cop], Starts);
	News = Junction == -1 ? FString::Printf(TEXT("Police car %d stops."), Cop + 1)
		: FString::Printf(TEXT("Police car %d drives to junction %d. %s"), Cop + 1, Junction, *CompareWithDijkstra(Starts, Game->Plan().targetOfCop[Cop], Found));
	Extras.SelectedCop = (Cop + 1) % Game->Cops().Num();
	RefreshOverlays();
}

void ACopsGameMode::LetComputerGiveOrders()
{
	if (!IsPlayingPolice() || IsMoving() || IsRobberThinking() || Game->GetOutcome() != cr::Outcome::Playing)
	{
		return;
	}
	const cr::City& City = Game->GetCity();
	const cr::PolicePlan Plan = cr::PlanMinimumCut({ City.graph, City.exits, Game->Robber(), Game->Cops(), Game->Cops().Num() }, nullptr);
	OrderHistory.Push(Game->Orders());
	for (int i = 0; i < Game->Cops().Num(); ++i)
	{
		Game->SetCopTarget(i, Plan.targetOfCop[i]);
	}
	News = Plan.kind == cr::PlanKind::Sealed ? FString::Printf(TEXT("Our police AI found a minimum cut of %d junctions that seals the city."), Plan.cutSize)
		: Plan.exitIsSafe ? FString(TEXT("Our police AI sees that the robber can reach an exit first. Every car chases."))
		: FString::Printf(TEXT("Our police AI cannot seal the city (smallest cut: %d), so it guards the robber's likely routes."), Plan.cutSize);
	RefreshOverlays();
}

void ACopsGameMode::EndPoliceTurn()
{
	if (!IsPlayingPolice() || IsMoving() || IsRobberThinking() || Game->GetOutcome() != cr::Outcome::Playing)
	{
		return;
	}
	cr::SearchSettings Settings;
	Settings.depth = Choices.RobberDepth;
	Settings.timeLimitMs = 1500;
	const cr::Game* Current = Game.Get();
	RobberSearch = Async(EAsyncExecution::Thread, [Current, Settings]() { return cr::SearchRobberMove(*Current, Settings); });
	RobberThinkingSeconds = 0;
	News = TEXT("The robber is thinking...");
	Hovered = -1;
	RefreshOverlays();
}

void ACopsGameMode::Undo()
{
	if (!Game || bMenuOpen)
	{
		return;
	}
	StopThinking();
	if (IsRobberThinking())
	{
		WaitForRobber(); // its answer is thrown away
		News = TEXT("Undone: the end of your turn. Change your orders, or press Enter again.");
		RefreshOverlays();
		return;
	}
	if (IsPlayingPolice() && !OrderHistory.IsEmpty() && Game->GetOutcome() == cr::Outcome::Playing)
	{
		const cr::DynArray<int> Before = OrderHistory.Pop();
		int32 Changed = -1, Count = 0;
		for (int i = 0; i < Before.Num(); ++i)
		{
			if (Before[i] != Game->Orders()[i])
			{
				Game->SetCopTarget(i, Before[i]);
				Changed = i;
				++Count;
			}
		}
		if (Changed != -1)
		{
			Extras.SelectedCop = Changed;
		}
		News = Count == 1 ? FString::Printf(TEXT("Undone: the order for police car %d."), Changed + 1)
			: FString::Printf(TEXT("Undone: the orders for %d police cars."), Count);
		RefreshOverlays();
		return;
	}
	if (History.IsEmpty())
	{
		News = TEXT("There is nothing to undo.");
		return;
	}
	Game->LoadState(History.Pop());
	OrderHistory = cr::ArrayStack<cr::DynArray<int>>();
	Progress = 1.0f;
	Hovered = -1;
	Extras.Hint.Reset();
	View->JumpCars(*Game);
	Log += TEXT("undo\n");
	News = FString::Printf(TEXT("Undone: turn %d. %s"), Game->Turn() + 1,
		IsPlayingPolice() ? TEXT("Give new orders, or press Enter.") : TEXT("Choose another road."));
	RefreshOverlays();
}

void ACopsGameMode::ToggleHint()
{
	if (!Game || IsPlayingPolice() || IsMoving() || Game->GetOutcome() != cr::Outcome::Playing)
	{
		return;
	}
	if (IsHintShown())
	{
		Extras.Hint.Reset();
		News.Reset();
		RefreshOverlays();
		return;
	}
	const cr::City& City = Game->GetCity();
	const cr::PolicePlan& Plan = Game->Plan();
	int Best = City.exits[0];
	for (const int Exit : City.exits)
	{
		Best = Plan.copTime[Exit] - Plan.robberTime[Exit] > Plan.copTime[Best] - Plan.robberTime[Best] ? Exit : Best;
	}
	cr::DynArray<cr::StartPoint> Starts;
	Starts.Add({ Game->Robber(), 0 });
	const cr::AStarResult Found = cr::AStar(City.graph, City.positions).Find(Starts, Best);
	for (const int Place : Found.route)
	{
		Extras.Hint.Add(Place);
	}
	const int Lead = Plan.copTime[Best] - Plan.robberTime[Best];
	News = FString::Printf(TEXT("Fastest route to the exit where you are furthest ahead (%s). %s"),
		Lead > 0 ? TEXT("you are first there") : TEXT("but a cop is first there"), *CompareWithDijkstra(Starts, Best, Found));
	RefreshOverlays();
}

int32 ACopsGameMode::MoveNear(const FVector& Ground) const
{
	if (!Game || bMenuOpen || IsMoving() || IsThinking() || IsPlayingPolice())
	{
		return -1;
	}
	const int Nearest = ClickGrid->FindNearest(ACityView::ToMap(Ground), Game->GetCity().spacing / 2);
	return Nearest != -1 && Game->CanMoveTo(Nearest) ? Nearest : -1;
}

void ACopsGameMode::SetHovered(int32 Intersection)
{
	if (Hovered != Intersection)
	{
		Hovered = Intersection;
		RefreshOverlays();
	}
}

void ACopsGameMode::RefreshOverlays()
{
	if (Game && !IsMoving() && !IsThinking())
	{
		View->ShowOverlays(*Game, Overlays, Hovered, Extras);
	}
}

void ACopsGameMode::StartThinking()
{
	// After the last turn there is no new plan to explain, and the player's own orders need none.
	if (Game && !IsMoving() && !IsThinking() && !IsPlayingPolice() && Game->GetOutcome() == cr::Outcome::Playing)
	{
		View->HideOverlays(false);
		Thinking->Start(*Game);
	}
}

void ACopsGameMode::StopThinking()
{
	if (IsThinking())
	{
		Thinking->Stop();
		RefreshOverlays();
	}
}

void ACopsGameMode::MoveRobber(int32 Intersection)
{
	if (!Game || IsMoving() || IsThinking() || !Game->CanMoveTo(Intersection))
	{
		return;
	}
	Extras.Hint.Reset();
	if (!IsPlayingPolice())
	{
		News.Reset();
	}
	History.Push(Game->SaveState());
	OrderHistory = cr::ArrayStack<cr::DynArray<int>>();
	const int Time = Game->GetCity().graph.RoadTime(Game->Robber(), Intersection);
	Game->MoveRobber(Intersection);
	AddLogLine();
	if (Game->GetOutcome() != cr::Outcome::Playing)
	{
		SaveLog();
	}
	// Longer roads take longer to drive, so the cars always move at one speed.
	TurnSeconds = 0.8f * Time / Game->GetCity().spacing;
	Progress = 0.0f;
	Hovered = -1;
	View->HideOverlays(true);
}

void ACopsGameMode::AddLogLine()
{
	static const TCHAR* Plans[] = { TEXT("chase"), TEXT("orders"), TEXT("intercept"), TEXT("sealed") };
	static const TCHAR* Outcomes[] = { TEXT("playing"), TEXT("escaped"), TEXT("caught"), TEXT("surrounded"), TEXT("out of time") };
	const cr::PolicePlan& Plan = Game->Plan();
	FString Blocks;
	for (const int Block : Plan.roadblocks)
	{
		Blocks += FString::Printf(TEXT("%s%d"), Blocks.IsEmpty() ? TEXT("") : TEXT(" "), Block);
	}
	Log += FString::Printf(TEXT("%d,%d,%d,%s,%d,%s,%s\n"), Game->Turn(), Game->TimePassed(), Game->Robber(), Plans[static_cast<int>(Plan.kind)],
		Plan.cutSize, *Blocks, Outcomes[static_cast<int>(Game->GetOutcome())]);
}

void ACopsGameMode::SaveLog()
{
	const FString Path = FPaths::ProjectSavedDir() / TEXT("GameLogs") / FString::Printf(TEXT("%s-seed%llu.csv"), *FDateTime::Now().ToString(), Choices.Seed);
	if (FFileHelper::SaveStringToFile(Log, *Path))
	{
		UE_LOG(LogCops, Display, TEXT("Saved game log: %s"), *Path);
	}
	else
	{
		UE_LOG(LogCops, Warning, TEXT("Could not save the game log: %s"), *Path);
	}
}

void ACopsGameMode::ReadCommandLine()
{
	const TCHAR* Line = FCommandLine::Get();
	FParse::Value(Line, TEXT("CopsSeed="), Choices.Seed);
	FParse::Value(Line, TEXT("CopsSize="), Choices.Intersections);
	if (FParse::Value(Line, TEXT("CopsCount="), Choices.Cops))
	{
		Choices.Roadblocks = Choices.Cops;
	}
	Choices.bPlayPolice = FParse::Param(Line, TEXT("CopsPolice"));
	FParse::Value(Line, TEXT("CopsDepth="), Choices.RobberDepth);
	StartGame();
	int32 Moves = 0;
	if (!FParse::Value(Line, TEXT("CopsMoves="), Moves))
	{
		OpenMenu(); // with the city behind it
	}
	else
	{
		for (int32 i = 0; i < Moves && Game->GetOutcome() == cr::Outcome::Playing; ++i)
		{
			if (IsPlayingPolice())
			{
				LetComputerGiveOrders();
			}
			MoveRobber(cr::ChooseMove(*Game, IsPlayingPolice() ? cr::RobberAI::Minimax : cr::RobberAI::Careful));
			Progress = 1.0f;
		}
		View->ShowCars(*Game, 1.0f, 0);
		RefreshOverlays();
	}
	if (FParse::Param(Line, TEXT("CopsHint")))
	{
		ToggleHint();
	}
	ACopsCamera* Camera = Cast<ACopsCamera>(GetWorld()->GetFirstPlayerController()->GetPawn());
	float Step = 0;
	if (FParse::Value(Line, TEXT("CopsThink="), Step))
	{
		StartThinking();
		if (IsThinking())
		{
			Thinking->JumpTo(Step);
			Camera->MakeRoom();
		}
	}
	float Close = 0;
	if (Camera && FParse::Value(Line, TEXT("CopsZoom="), Close))
	{
		Camera->LookAt(ACityView::ToWorld(Game->GetCity().positions[Game->Robber()]), Close);
		float Turn = 0;
		FParse::Value(Line, TEXT("CopsTurn="), Turn);
		Camera->Rotate(Turn);
	}
	FString ShotPath;
	if (FParse::Value(Line, TEXT("CopsShot="), ShotPath))
	{
		ScheduleScreenshot(ShotPath);
	}
}

void ACopsGameMode::ScheduleScreenshot(const FString& Path)
{
	float Delay = 10.0f;
	FParse::Value(FCommandLine::Get(), TEXT("CopsShotDelay="), Delay);
	Delay = FMath::Max(Delay, 0.1f);

	FTimerHandle ShotTimer;
	GetWorldTimerManager().SetTimer(ShotTimer, FTimerDelegate::CreateLambda([Path]()
	{
		FScreenshotRequest::RequestScreenshot(Path, /*bInShowUI*/ true, /*bAddFilenameSuffix*/ false);
	}), Delay, false);

	// Leave a moment for the file to be written.
	FTimerHandle QuitTimer;
	GetWorldTimerManager().SetTimer(QuitTimer, FTimerDelegate::CreateLambda([]()
	{
		FPlatformMisc::RequestExit(false);
	}), Delay + 3.0f, false);
}
