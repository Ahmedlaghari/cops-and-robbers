#pragma once

#include "CoreMinimal.h"
#include "City.h"
#include "GameFramework/Actor.h"
#include "ModelLayer.h"
#include "CityScenery.generated.h"

class FDice;

// Everything that is only there to look good: the ground, buildings, trees,
// street lamps and parked cars. The same seed always gives the same scenery.
UCLASS()
class ACityScenery : public AActor
{
	GENERATED_BODY()

public:
	ACityScenery();
	void Show(const cr::City& City, uint64 Seed, float HighwayWidth, float HighwayLength);

protected:
	virtual void BeginPlay() override;

private:
	// A rectangle on the ground that something stands on.
	struct FPlot
	{
		FVector2D Centre;
		FVector2D Along; // unit vector of the first side
		FVector2D Half;  // half the length of each side
		bool Overlaps(const FPlot& Other) const;
	};
	struct FStreet
	{
		FVector2D From, Along, Across;
		double Length;
		FPlot Surface;
	};

	bool IsFree(const FPlot& Plot, int32 OwnStreet) const;
	void PlaceBank(const FVector2D& Junction);
	void PlaceBuildings(FDice& Dice);
	void PlaceTower(FDice& Dice, const FPlot& Plot);
	void PlaceFlats(FDice& Dice, const FPlot& Plot, const FVector2D& ToStreet, double Centrality);
	void PlaceHouse(FDice& Dice, const FPlot& Plot);
	void PlaceWalls(FModelLayer& Layer, const FPlot& Plot, double Bottom, int32 Floors, double WindowSpacing, const FLinearColor& Colour, float Seed);
	void PlaceStreetFurniture(FDice& Dice);
	void PlaceTrees(FDice& Dice, uint64 Seed);

	// A coarse map of which places are taken, for scattering trees quickly.
	void MarkTaken(const FPlot& Plot, double Margin);
	bool IsTaken(const FVector2D& Place) const;
	TArray<uint8> Taken;

	TArray<FStreet> Streets;
	TArray<FPlot> Highways;
	TArray<FPlot> Plots; // of the buildings
	double CityRadius = 1;

	FModelLayer Grass, Yards, Pavement;
	FModelLayer GlassWalls, FlatWalls, HouseWalls;
	FModelLayer FlatRoofs, GableRoofs, HipRoofs, RoofUnits, WaterTanks, Antennas, Chimneys, Billboards, Bank;
	FModelLayer RoundTrees, WideTrees, PineTrees, Bushes;
	FModelLayer Lamps, LampPools, Sedans, Vans;
	TArray<FModelLayer*> Layers;
};
