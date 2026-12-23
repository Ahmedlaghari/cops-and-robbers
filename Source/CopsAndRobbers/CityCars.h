#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game.h"
#include "CityCars.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

// The robber's car and the police cars.
UCLASS()
class ACityCars : public AActor
{
	GENERATED_BODY()

public:
	ACityCars();

	// Call when a new game starts, so cars jump to their places instead of turning.
	void Reset();
	// Progress goes from 0 (start of the last turn) to 1 (now).
	void Show(const cr::Game& Game, float Progress, float Seconds);

private:
	struct FCar
	{
		USceneComponent* Root = nullptr; // all parts are kept alive by the actor
		TArray<UStaticMeshComponent*> Wheels;
		UPointLightComponent* Siren = nullptr; // police only
		float Yaw = 0;
		FVector Last = FVector::ZeroVector;
		bool bPlaced = false;
	};
	void AddCar(bool bPolice);
	void Place(FCar& Car, const FVector& At, const FVector& Direction, float Seconds);

	TArray<FCar> Cars; // the first is the robber
	float Clock = 0;
};
