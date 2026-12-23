#include "CityCars.h"

#include "CityView.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

namespace
{
	constexpr float CarScale = 1.35f; // bigger than life, to be easy to see from above
	constexpr float WheelRadius = 39.0f;
	constexpr float LaneOffset = 115.0f; // cars keep to one side of the road
	constexpr float GroundHeight = 18.0f;
}

ACityCars::ACityCars()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ACityCars::AddCar(bool bPolice)
{
	FCar Car;
	Car.Root = NewObject<USceneComponent>(this);
	Car.Root->SetupAttachment(RootComponent);
	Car.Root->RegisterComponent();
	Car.Root->SetRelativeScale3D(FVector(CarScale));

	const auto AddPart = [&](const TCHAR* Model, const FVector& Offset, float Yaw, bool bShadow)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
		Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Model));
		Part->SetupAttachment(Car.Root);
		Part->SetRelativeLocationAndRotation(Offset, FRotator(0, Yaw, 0));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(bShadow);
		Part->RegisterComponent();
		return Part;
	};
	const auto AddFlat = [&](const TCHAR* Model, const TCHAR* Material, const FVector& Offset, const FVector& Size)
	{
		UStaticMeshComponent* Part = AddPart(Model, Offset, 0, false);
		Part->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Material));
		Part->SetRelativeScale3D(Size);
		Part->SetTranslucentSortPriority(2);
	};

	UStaticMeshComponent* Body = AddPart(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar.SM_SportsCar"), FVector::ZeroVector, 0, true);
	if (UMaterialInstanceDynamic* Paint = Body->CreateDynamicMaterialInstance(1))
	{
		Paint->SetVectorParameterValue(TEXT("Paint Tint"), bPolice ? FLinearColor(0.85f, 0.90f, 1.0f) : FLinearColor(1.0f, 0.02f, 0.16f));
	}
	AddPart(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar_Glass.SM_SportsCar_Glass"), FVector::ZeroVector, 0, false);
	for (const FVector& Axle : { FVector(135, 90, 25), FVector(-129.2, 90, 26.5) })
	{
		// The wheel model is for the left side, so turn it around for the right.
		Car.Wheels.Add(AddPart(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar_Wheel.SM_SportsCar_Wheel"), Axle * FVector(1, -1, 1), 0, false));
		Car.Wheels.Add(AddPart(TEXT("/Game/Vehicles/SportsCar/SM_SportsCar_Wheel.SM_SportsCar_Wheel"), Axle, 180, false));
	}
	AddFlat(TEXT("/Game/City/SM_Strip.SM_Strip"), TEXT("/Game/City/MI_Headlight.MI_Headlight"), FVector(610, 0, 6), FVector(7.5, 3.2, 1));
	AddFlat(TEXT("/Game/City/SM_Disc.SM_Disc"), bPolice ? TEXT("/Game/City/MI_CopRing.MI_CopRing") : TEXT("/Game/City/MI_RobberRing.MI_RobberRing"),
		FVector(0, 0, 5), FVector(bPolice ? 5.6 : 6.4));

	if (bPolice)
	{
		AddPart(TEXT("/Game/City/SM_LightBar.SM_LightBar"), FVector(-25, 0, 119), 0, false);
		Car.Siren = NewObject<UPointLightComponent>(this);
		Car.Siren->SetupAttachment(Car.Root);
		Car.Siren->SetRelativeLocation(FVector(-25, 0, 260));
		Car.Siren->SetCastShadows(false);
		Car.Siren->SetAttenuationRadius(1900);
		Car.Siren->RegisterComponent();
	}
	Cars.Add(MoveTemp(Car));
}

void ACityCars::Reset()
{
	for (FCar& Car : Cars)
	{
		Car.bPlaced = false;
	}
}

void ACityCars::Place(FCar& Car, const FVector& At, const FVector& Direction, float Seconds)
{
	const float Wanted = Direction.IsNearlyZero() ? Car.Yaw : Direction.Rotation().Yaw;
	if (Car.bPlaced)
	{
		Car.Yaw = FMath::FixedTurn(Car.Yaw, Wanted, 420 * Seconds);
		const float Roll = FMath::RadiansToDegrees(FVector::Dist(At, Car.Last) / (WheelRadius * CarScale));
		for (UStaticMeshComponent* Wheel : Car.Wheels)
		{
			// The wheels on the right are turned around, so they roll the other way.
			const bool bRight = Wheel->GetRelativeLocation().Y > 0;
			Wheel->AddLocalRotation(FRotator(bRight ? Roll : -Roll, 0, 0));
		}
	}
	else
	{
		Car.Yaw = Wanted;
		Car.bPlaced = true;
	}
	Car.Last = At;
	Car.Root->SetWorldLocationAndRotation(At + FVector(0, 0, GroundHeight), FRotator(0, Car.Yaw, 0));
}

void ACityCars::Show(const cr::Game& Game, float Progress, float Seconds)
{
	const cr::City& City = Game.GetCity();
	const auto Position = [&City](int Intersection) { return ACityView::ToWorld(City.positions[Intersection]); };
	while (Cars.Num() < Game.Cops().Num() + 1)
	{
		AddCar(!Cars.IsEmpty());
	}
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		const bool bUsed = i <= Game.Cops().Num();
		if (Cars[i].Root->IsVisible() != bUsed)
		{
			Cars[i].Root->SetVisibility(bUsed, true);
		}
	}

	// Where a car is on a road, keeping to its own side between the junctions.
	const auto OnRoad = [&Position](int From, int To, float Along, float StopShort)
	{
		const FVector A = Position(From);
		const FVector B = Position(To);
		const FVector Forward = (B - A).GetSafeNormal();
		const FVector Right(-Forward.Y, Forward.X, 0);
		const float Length = FVector::Dist(A, B);
		const float Driven = FMath::Min(Along * Length, Length - StopShort);
		const float Side = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(Driven, Length - Driven) / 420.0f);
		return A + Forward * Driven + Right * LaneOffset * Side;
	};

	const int RobberFrom = Game.PreviousRobber();
	const int RobberTo = Game.Robber();
	if (RobberFrom == RobberTo)
	{
		Place(Cars[0], Position(RobberTo), FVector::ZeroVector, Seconds);
	}
	else
	{
		Place(Cars[0], OnRoad(RobberFrom, RobberTo, Progress, 0), Position(RobberTo) - Position(RobberFrom), Seconds);
	}

	// The buildings turn see-through where they hide this place.
	GetWorld()->GetParameterCollectionInstance(LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/City/MPC_City.MPC_City")))
		->SetVectorParameterValue(TEXT("Car"), FLinearColor(Cars[0].Last + FVector(0, 0, 80)));

	Clock += Seconds;
	const int TurnTime = Game.Turn() > 0 ? City.graph.RoadTime(RobberFrom, RobberTo) : 0;
	for (int i = 0; i < Game.Cops().Num(); ++i)
	{
		FCar& Car = Cars[i + 1];
		const cr::Cop& Cop = Game.Cops()[i];
		const cr::DynArray<cr::DriveLeg>& Drives = Game.LastDrives()[i];

		// Red and blue light on the houses around.
		const float Phase = FMath::Frac(Clock * 1.7f + i * 0.31f);
		Car.Siren->SetLightColor(Phase < 0.5f ? FLinearColor(1.0f, 0.04f, 0.04f) : FLinearColor(0.05f, 0.15f, 1.0f));
		Car.Siren->SetIntensity(FMath::Frac(Phase * 6) > 0.35f ? 60000.0f : 6000.0f);

		if (Drives.IsEmpty())
		{
			// A parked car stays where it stopped, just before its junction.
			if (Car.bPlaced && FVector::Dist2D(Car.Last, Position(Cop.at)) < 200)
			{
				Place(Car, Car.Last, FVector::ZeroVector, Seconds);
			}
			else
			{
				// At the start of a game, facing the first road.
				Car.bPlaced = false;
				const cr::DynArray<cr::Road>& Roads = City.graph.RoadsFrom(Cop.at);
				Place(Car, Position(Cop.at), Roads.IsEmpty() ? FVector::ZeroVector : Position(Roads[0].to) - Position(Cop.at), Seconds);
			}
			continue;
		}
		// Find the leg the cop is on at this moment of the turn.
		float Elapsed = Progress * TurnTime;
		int Leg = 0;
		while (Leg < Drives.Num() - 1 && Elapsed > Drives[Leg].duration)
		{
			Elapsed -= Drives[Leg].duration;
			++Leg;
		}
		const cr::DriveLeg& Drive = Drives[Leg];
		const float Along = (Drive.startedAt + FMath::Min(Elapsed, static_cast<float>(Drive.duration))) / City.graph.RoadTime(Drive.from, Drive.to);
		// Stop a little before the middle when parking, so cars at one junction do not overlap.
		const bool bParks = Leg == Drives.Num() - 1 && Cop.IsStanding();
		Place(Car, OnRoad(Drive.from, Drive.to, Along, bParks ? 130 : 0), Position(Drive.to) - Position(Drive.from), Seconds);
	}
}
