#include "CityScenery.h"

#include "CityView.h"
#include "SeededRandom.h"

namespace
{
	constexpr double PavementWidth = 200;
	constexpr double FloorHeight = 165;

	// The map of taken places covers the city and the country around it.
	constexpr double TakenCell = 100;
	constexpr int32 TakenSize = 900;

	const FLinearColor FlatsColours[] = { { 0.30f, 0.105f, 0.065f }, { 0.48f, 0.35f, 0.22f }, { 0.60f, 0.52f, 0.39f }, { 0.43f, 0.18f, 0.09f },
		{ 0.21f, 0.28f, 0.29f }, { 0.60f, 0.58f, 0.54f }, { 0.36f, 0.29f, 0.24f } };
	const FLinearColor HouseColours[] = { { 0.66f, 0.63f, 0.57f }, { 0.62f, 0.50f, 0.30f }, { 0.42f, 0.50f, 0.54f }, { 0.46f, 0.50f, 0.37f }, { 0.60f, 0.38f, 0.28f } };
	const FLinearColor RoofColours[] = { { 0.42f, 0.125f, 0.055f }, { 0.34f, 0.095f, 0.05f }, { 0.095f, 0.11f, 0.14f }, { 0.20f, 0.105f, 0.06f }, { 0.50f, 0.20f, 0.09f } };
	const FLinearColor TowerColours[] = { { 0.09f, 0.12f, 0.16f }, { 0.40f, 0.43f, 0.46f }, { 0.17f, 0.125f, 0.085f }, { 0.055f, 0.06f, 0.07f } };
	// Gravel, tar, pale stone, a roof garden and old copper.
	const FLinearColor FlatRoofColours[] = { { 0.26f, 0.27f, 0.29f }, { 0.11f, 0.12f, 0.135f }, { 0.50f, 0.50f, 0.49f }, { 0.10f, 0.19f, 0.06f }, { 0.34f, 0.17f, 0.11f }, { 0.18f, 0.20f, 0.23f } };
	const FLinearColor CarColours[] = { { 0.55f, 0.55f, 0.55f }, { 0.04f, 0.045f, 0.05f }, { 0.22f, 0.24f, 0.26f }, { 0.30f, 0.05f, 0.035f }, { 0.06f, 0.13f, 0.20f }, { 0.40f, 0.34f, 0.22f } };
	const FLinearColor NeonColours[] = { { 1.0f, 0.12f, 0.35f }, { 0.08f, 0.75f, 1.0f }, { 1.0f, 0.55f, 0.06f }, { 0.35f, 1.0f, 0.30f } };

	FRotator Facing(const FVector2D& Direction)
	{
		return FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)), 0);
	}
}

class FDice
{
public:
	explicit FDice(uint64 Seed) : Random(Seed) {}
	double Between(double Low, double High) { return Random.NextDouble(Low, High); }
	bool Chance(double Probability) { return Between(0, 1) < Probability; }
	template <int32 Size> const FLinearColor& Pick(const FLinearColor (&Colours)[Size])
	{
		return Colours[FMath::Min(Size - 1, static_cast<int32>(Between(0, Size)))];
	}

private:
	cr::SeededRandom Random;
};

ACityScenery::ACityScenery()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ACityScenery::BeginPlay()
{
	Super::BeginPlay();
	const auto Make = [this](FModelLayer& Layer, const TCHAR* Model, const TCHAR* Material, int32 Numbers, bool bShadow)
	{
		Layer.Create(*this, Model, Material, Numbers, bShadow);
		Layers.Add(&Layer);
	};
	Make(Grass, TEXT("SM_Disc"), TEXT("M_Grass"), 0, false);
	Make(Yards, TEXT("SM_Strip"), TEXT("MI_Yard"), 0, false);
	Make(Pavement, TEXT("SM_Strip"), TEXT("M_Paving"), 0, false);
	Make(GlassWalls, TEXT("SM_Walls"), TEXT("MI_FacadeGlass"), 7, true);
	Make(FlatWalls, TEXT("SM_Walls"), TEXT("MI_FacadeFlats"), 7, true);
	Make(HouseWalls, TEXT("SM_Walls"), TEXT("MI_FacadeHouse"), 7, true);
	Make(FlatRoofs, TEXT("SM_FlatRoof"), nullptr, 3, true);
	Make(GableRoofs, TEXT("SM_GableRoof"), nullptr, 3, true);
	Make(HipRoofs, TEXT("SM_HipRoof"), nullptr, 3, true);
	Make(RoofUnits, TEXT("SM_RoofUnit"), nullptr, 3, true);
	Make(WaterTanks, TEXT("SM_WaterTank"), nullptr, 3, true);
	Make(Antennas, TEXT("SM_Antenna"), nullptr, 3, true);
	Make(Chimneys, TEXT("SM_Chimney"), nullptr, 3, true);
	Make(Billboards, TEXT("SM_Billboard"), nullptr, 3, true);
	Make(Bank, TEXT("SM_Bank"), nullptr, 3, true);
	Make(RoundTrees, TEXT("SM_TreeRound"), nullptr, 3, true);
	Make(WideTrees, TEXT("SM_TreeWide"), nullptr, 3, true);
	Make(PineTrees, TEXT("SM_TreePine"), nullptr, 3, true);
	Make(Bushes, TEXT("SM_Bush"), nullptr, 3, true);
	Make(Lamps, TEXT("SM_Lamp"), nullptr, 3, false);
	Make(LampPools, TEXT("SM_Disc"), TEXT("MI_LampPool"), 0, false);
	Make(Sedans, TEXT("SM_Sedan"), nullptr, 3, true);
	Make(Vans, TEXT("SM_Van"), nullptr, 3, true);
}

// Two rectangles are apart exactly when a line along one of their sides
// separates them.
bool ACityScenery::FPlot::Overlaps(const FPlot& Other) const
{
	const FVector2D Between = Other.Centre - Centre;
	const FVector2D Across(-Along.Y, Along.X);
	const FVector2D OtherAcross(-Other.Along.Y, Other.Along.X);
	for (const FVector2D& Axis : { Along, Across, Other.Along, OtherAcross })
	{
		const double Reach = FMath::Abs(Axis | Along) * Half.X + FMath::Abs(Axis | Across) * Half.Y
			+ FMath::Abs(Axis | Other.Along) * Other.Half.X + FMath::Abs(Axis | OtherAcross) * Other.Half.Y;
		if (FMath::Abs(Axis | Between) >= Reach)
		{
			return false;
		}
	}
	return true;
}

bool ACityScenery::IsFree(const FPlot& Plot, int32 OwnStreet) const
{
	for (int32 i = 0; i < Streets.Num(); ++i)
	{
		if (i != OwnStreet && Plot.Overlaps(Streets[i].Surface))
		{
			return false;
		}
	}
	for (const TArray<FPlot>* Others : { &Highways, &Plots })
	{
		for (const FPlot& Other : *Others)
		{
			if (Plot.Overlaps(Other))
			{
				return false;
			}
		}
	}
	return true;
}

void ACityScenery::MarkTaken(const FPlot& Plot, double Margin)
{
	const FVector2D Across(-Plot.Along.Y, Plot.Along.X);
	const FVector2D Half = Plot.Half + FVector2D(Margin);
	const FVector2D Box(FMath::Abs(Plot.Along.X) * Half.X + FMath::Abs(Across.X) * Half.Y, FMath::Abs(Plot.Along.Y) * Half.X + FMath::Abs(Across.Y) * Half.Y);
	const auto Cell = [](double Value) { return FMath::Clamp(FMath::FloorToInt32(Value / TakenCell) + TakenSize / 2, 0, TakenSize - 1); };
	for (int32 X = Cell(Plot.Centre.X - Box.X); X <= Cell(Plot.Centre.X + Box.X); ++X)
	{
		for (int32 Y = Cell(Plot.Centre.Y - Box.Y); Y <= Cell(Plot.Centre.Y + Box.Y); ++Y)
		{
			const FVector2D Away = FVector2D(X - TakenSize / 2 + 0.5, Y - TakenSize / 2 + 0.5) * TakenCell - Plot.Centre;
			if (FMath::Abs(Away | Plot.Along) <= Half.X && FMath::Abs(Away | Across) <= Half.Y)
			{
				Taken[X * TakenSize + Y] = 1;
			}
		}
	}
}

bool ACityScenery::IsTaken(const FVector2D& Place) const
{
	const int32 X = FMath::FloorToInt32(Place.X / TakenCell) + TakenSize / 2;
	const int32 Y = FMath::FloorToInt32(Place.Y / TakenCell) + TakenSize / 2;
	return X < 0 || Y < 0 || X >= TakenSize || Y >= TakenSize || Taken[X * TakenSize + Y];
}

void ACityScenery::Show(const cr::City& City, uint64 Seed, float HighwayWidth, float HighwayLength)
{
	for (FModelLayer* Layer : Layers)
	{
		Layer->Clear();
	}
	Streets.Reset();
	Highways.Reset();
	Plots.Reset();
	Taken.Init(0, TakenSize * TakenSize);
	CityRadius = cr::MapSize * 5.0;

	for (const cr::Edge& Road : City.roads)
	{
		const FVector A = ACityView::ToWorld(City.positions[Road.a]);
		const FVector B = ACityView::ToWorld(City.positions[Road.b]);
		FStreet Street;
		Street.From = FVector2D(A);
		Street.Length = FVector::Dist(A, B);
		Street.Along = FVector2D(B - A) / Street.Length;
		Street.Across = FVector2D(-Street.Along.Y, Street.Along.X);
		Street.Surface = { FVector2D(A + B) / 2, Street.Along, FVector2D(Street.Length / 2 + 150, ACityView::RoadWidth / 2 + PavementWidth * 0.8) };
		Streets.Add(Street);
		MarkTaken(Street.Surface, 40);

		// Stone yards in the centre, gardens further out.
		Pavement.Add(FModelLayer::Strip(A, B, ACityView::RoadWidth + 2 * PavementWidth, 9), {});
		if (Street.Surface.Centre.Size() < CityRadius * 0.62)
		{
			Yards.Add(FModelLayer::Strip(A, B, ACityView::RoadWidth + 2 * PavementWidth + 1300, 4), {});
		}
	}
	for (const int Exit : City.exits)
	{
		const FVector2D At(ACityView::ToWorld(City.positions[Exit]));
		const FVector2D Out = At.GetSafeNormal();
		Highways.Add({ At + Out * HighwayLength / 2, Out, FVector2D(HighwayLength / 2, HighwayWidth / 2 + 150) });
		MarkTaken(Highways.Last(), 100);
	}
	Grass.Add(FModelLayer::Disc(FVector::ZeroVector, 170000, 0), {});

	FDice Dice(Seed);
	PlaceBank(FVector2D(ACityView::ToWorld(City.positions[City.bank])));
	PlaceBuildings(Dice);
	for (const FPlot& Plot : Plots)
	{
		MarkTaken(Plot, 90);
	}
	PlaceStreetFurniture(Dice);
	PlaceTrees(Dice, Seed);
	for (FModelLayer* Layer : Layers)
	{
		Layer->Show();
	}
}

// Next to the junction where the robber starts, wherever there is room.
void ACityScenery::PlaceBank(const FVector2D& Junction)
{
	for (double Size = 1.25; Size > 0.45; Size -= 0.1)
	{
		for (double Distance = 700; Distance < 1500; Distance += 100)
		{
			for (int32 Angle = 0; Angle < 360; Angle += 10)
			{
				const FVector2D Out = FVector2D(1, 0).GetRotated(Angle);
				const FPlot Plot{ Junction + Out * Distance, -Out, FVector2D(390, 450) * Size };
				if (IsFree(Plot, -1))
				{
					Plots.Add(Plot);
					Bank.Add(FTransform(FRotator(0, Angle + 180, 0), FVector(Plot.Centre, 8), FVector(Size)), { 1, 1, 1 });
					return;
				}
			}
		}
	}
}

void ACityScenery::PlaceWalls(FModelLayer& Layer, const FPlot& Plot, double Bottom, int32 Floors, double WindowSpacing, const FLinearColor& Colour, float Seed)
{
	const FVector2D Size = Plot.Half * 2;
	const auto Columns = [WindowSpacing](double Length) { return static_cast<float>(FMath::Max(1, FMath::RoundToInt32(Length / WindowSpacing))); };
	Layer.Add(FTransform(Facing(Plot.Along), FVector(Plot.Centre, Bottom), FVector(Size.X / 100, Size.Y / 100, Floors * FloorHeight / 100)),
		{ Columns(Size.X), Columns(Size.Y), static_cast<float>(Floors), Seed, Colour.R, Colour.G, Colour.B });
}

// An office tower of glass, narrower at the top.
void ACityScenery::PlaceTower(FDice& Dice, const FPlot& Plot)
{
	const FLinearColor& Colour = Dice.Pick(TowerColours);
	const float Seed = Dice.Between(0, 100);
	const int32 Floors = FMath::RoundToInt32(Dice.Between(5, 8.4));
	const bool bStepped = Floors >= 6 && Dice.Chance(0.7);
	const int32 LowFloors = bStepped ? FMath::RoundToInt32(Floors * 0.6) : Floors;
	const float Grey = Dice.Between(0.10, 0.30);
	PlaceWalls(GlassWalls, Plot, 0, LowFloors, 105, Colour, Seed);
	FlatRoofs.Add(FTransform(Facing(Plot.Along), FVector(Plot.Centre, LowFloors * FloorHeight), FVector(Plot.Half.X / 50, Plot.Half.Y / 50, 1)), { Grey, Grey, Grey });
	FPlot Top = Plot;
	if (bStepped)
	{
		Top.Half *= Dice.Between(0.6, 0.75);
		PlaceWalls(GlassWalls, Top, LowFloors * FloorHeight + 8, Floors - LowFloors, 105, Colour, Seed + 3);
		FlatRoofs.Add(FTransform(Facing(Plot.Along), FVector(Plot.Centre, Floors * FloorHeight), FVector(Top.Half.X / 50, Top.Half.Y / 50, 1)), { Grey, Grey, Grey });
	}
	const double Roof = Floors * FloorHeight + 8;
	RoofUnits.Add(FTransform(Facing(Plot.Along), FVector(Top.Centre + Top.Along * Top.Half.X * 0.25, Roof), FVector(1.1)), { 1, 1, 1 });
	if (Dice.Chance(0.6))
	{
		Antennas.Add(FTransform(FRotator::ZeroRotator, FVector(Top.Centre - Top.Along * Top.Half.X * 0.4, Roof)), { 1, 1, 1 });
	}
}

// A block of flats over a row of shops.
void ACityScenery::PlaceFlats(FDice& Dice, const FPlot& Plot, const FVector2D& ToStreet, double Centrality)
{
	const int32 Floors = FMath::RoundToInt32(Dice.Between(2.6, 3.6 + 2.6 * Centrality));
	const FLinearColor& Colour = Dice.Pick(FlatsColours);
	const float Seed = Dice.Between(0, 100);
	const FLinearColor& Top = Dice.Pick(FlatRoofColours);
	const double Roof = Floors * FloorHeight;
	PlaceWalls(FlatWalls, Plot, 0, Floors, 150, Colour, Seed);
	FlatRoofs.Add(FTransform(Facing(Plot.Along), FVector(Plot.Centre, Roof), FVector(Plot.Half.X / 50, Plot.Half.Y / 50, 1)), { Top.R, Top.G, Top.B });

	const FVector2D Across(-Plot.Along.Y, Plot.Along.X);
	const auto OnRoof = [&](double X, double Y) { return FVector(Plot.Centre + Plot.Along * Plot.Half.X * X + Across * Plot.Half.Y * Y, Roof + 8); };
	if (Dice.Chance(0.75))
	{
		const double X = Dice.Between(-0.5, -0.1);
		const double Y = Dice.Between(-0.4, 0.4);
		RoofUnits.Add(FTransform(Facing(Dice.Chance(0.5) ? Plot.Along : Across), OnRoof(X, Y), FVector(0.95)), { 1, 1, 1 });
	}
	if (Dice.Chance(0.3))
	{
		const double X = Dice.Between(0.3, 0.5);
		const double Y = Dice.Between(-0.4, 0.4);
		WaterTanks.Add(FTransform(Facing(Plot.Along), OnRoof(X, Y), FVector(1.05)), { 1, 1, 1 });
	}
	else if (Centrality > 0.35 && Plot.Half.X > 300 && Dice.Chance(0.3))
	{
		const FLinearColor& Neon = Dice.Pick(NeonColours);
		Billboards.Add(FTransform(Facing(ToStreet), FVector(Plot.Centre + ToStreet * Plot.Half.Y * 0.75, Roof + 8), FVector(1.0)), { Neon.R, Neon.G, Neon.B });
	}
}

void ACityScenery::PlaceHouse(FDice& Dice, const FPlot& Plot)
{
	FPlot Long = Plot; // with the first side the longer one, for the roof
	if (Long.Half.X < Long.Half.Y)
	{
		Long.Along = FVector2D(-Plot.Along.Y, Plot.Along.X);
		Long.Half = FVector2D(Plot.Half.Y, Plot.Half.X);
	}
	const int32 Floors = Dice.Chance(0.65) ? 2 : 1;
	const FLinearColor& Colour = Dice.Pick(HouseColours);
	const FLinearColor& Tiles = Dice.Pick(RoofColours);
	const float Seed = Dice.Between(0, 100);
	const double Height = Long.Half.Y * Dice.Between(0.75, 1.0);
	const double Roof = Floors * FloorHeight;
	PlaceWalls(HouseWalls, Long, 0, Floors, 165, Colour, Seed);
	FModelLayer& Roofs = Dice.Chance(0.65) ? GableRoofs : HipRoofs;
	Roofs.Add(FTransform(Facing(Long.Along), FVector(Long.Centre, Roof), FVector(Long.Half.X / 50, Long.Half.Y / 50, Height / 100)), { Tiles.R, Tiles.G, Tiles.B });
	if (Dice.Chance(0.6))
	{
		Chimneys.Add(FTransform(Facing(Long.Along), FVector(Long.Centre + Long.Along * Long.Half.X * 0.5, Roof + Height * 0.55), FVector(1)), { 1, 1, 1 });
	}
}

// Fills both sides of every street with buildings, shrinking or skipping
// those that would stand on another street or building.
void ACityScenery::PlaceBuildings(FDice& Dice)
{
	const double Corner = ACityView::RoadWidth * 0.8;
	for (int32 Index = 0; Index < Streets.Num(); ++Index)
	{
		const FStreet& Street = Streets[Index];
		for (const double Side : { -1.0, 1.0 })
		{
			double At = Corner;
			while (At < Street.Length - Corner - 350)
			{
				const double Distance = (Street.From + Street.Along * At).Size() / CityRadius;
				const double Centrality = FMath::Clamp(1.0 - Distance + Dice.Between(-0.12, 0.12), 0.0, 1.0);
				const bool bTower = Centrality > 0.56 && Dice.Chance(0.6);
				const bool bHouse = Centrality < 0.36;
				FVector2D Size;
				Size.X = bTower ? Dice.Between(620, 820) : bHouse ? Dice.Between(440, 680) : Dice.Between(520, 1000);
				Size.Y = bTower ? Dice.Between(600, 780) : bHouse ? Dice.Between(420, 560) : Dice.Between(520, 720);
				const double Back = PavementWidth + (bHouse ? Dice.Between(70, 190) : Dice.Between(10, 40));
				bool bPlaced = false;
				for (int32 Try = 0; Try < 4 && !bPlaced; ++Try, Size *= 0.8)
				{
					if (At + Size.X > Street.Length - Corner)
					{
						continue;
					}
					const FPlot Plot{ Street.From + Street.Along * (At + Size.X / 2) + Street.Across * Side * (ACityView::RoadWidth / 2 + Back + Size.Y / 2), Street.Along, Size / 2 };
					FPlot WithGap = Plot;
					WithGap.Half += FVector2D(bHouse ? 45 : 12);
					if (!IsFree(WithGap, Index))
					{
						continue;
					}
					bPlaced = true;
					Plots.Add(Plot);
					if (bHouse || Size.GetMin() < 400)
					{
						PlaceHouse(Dice, Plot);
					}
					else if (bTower)
					{
						PlaceTower(Dice, Plot);
					}
					else
					{
						PlaceFlats(Dice, Plot, -Street.Across * Side, Centrality);
					}
					At += Size.X + (bHouse ? Dice.Between(110, 330) : Dice.Between(25, 110));
				}
				if (!bPlaced)
				{
					At += 130;
				}
			}
		}
	}
}

// Lamps on both sides of the streets, and cars parked between them.
void ACityScenery::PlaceStreetFurniture(FDice& Dice)
{
	const auto InOtherStreet = [this](const FVector2D& Place, int32 Own, double Margin)
	{
		const FPlot Spot{ Place, FVector2D(1, 0), FVector2D(Margin) };
		for (int32 i = 0; i < Streets.Num(); ++i)
		{
			if (i != Own && Spot.Overlaps(Streets[i].Surface))
			{
				return true;
			}
		}
		return false;
	};
	for (int32 Index = 0; Index < Streets.Num(); ++Index)
	{
		const FStreet& Street = Streets[Index];
		double Side = Dice.Chance(0.5) ? 1 : -1;
		for (double At = 620; At < Street.Length - 450; At += 820)
		{
			Side = -Side;
			const FVector2D Place = Street.From + Street.Along * At + Street.Across * Side * (ACityView::RoadWidth / 2 + 45);
			if (!InOtherStreet(Place, Index, 10))
			{
				const FVector2D ToRoad = -Street.Across * Side;
				Lamps.Add(FTransform(Facing(ToRoad), FVector(Place, 8), FVector(1.1)), { 1, 1, 1 });
				LampPools.Add(FModelLayer::Disc(FVector(Place + ToRoad * 110, 0), 1050, 24), {});
			}
		}
		const double Centrality = 1 - Street.Surface.Centre.Size() / CityRadius;
		for (const double ParkingSide : { -1.0, 1.0 })
		{
			for (double At = 820; At < Street.Length - 820; At += Dice.Between(390, 480))
			{
				const FVector2D Place = Street.From + Street.Along * At + Street.Across * ParkingSide * (ACityView::RoadWidth / 2 + 108);
				if (Dice.Chance(0.18 + 0.4 * Centrality) && !InOtherStreet(Place, Index, 60))
				{
					const FLinearColor& Colour = Dice.Pick(CarColours);
					FModelLayer& Cars = Dice.Chance(0.82) ? Sedans : Vans;
					Cars.Add(FTransform(Facing(Street.Along * ParkingSide), FVector(Place, 9), FVector(0.86)), { Colour.R, Colour.G, Colour.B });
				}
			}
		}
	}
}

// Gardens inside the city, woods around it.
void ACityScenery::PlaceTrees(FDice& Dice, uint64 Seed)
{
	const FVector2D Shift(Seed % 97 + 0.37, Seed % 89 + 0.71);
	constexpr double Step = 340;
	const double Reach = TakenSize * TakenCell / 2 - 200;
	for (double X = -Reach; X < Reach; X += Step)
	{
		for (double Y = -Reach; Y < Reach; Y += Step)
		{
			const double OffsetX = Dice.Between(0, Step);
			const double OffsetY = Dice.Between(0, Step);
			const FVector2D Place(X + OffsetX, Y + OffsetY);
			const double Distance = FMath::Max(FMath::Abs(Place.X), FMath::Abs(Place.Y)) / CityRadius;
			const double Wood = FMath::PerlinNoise2D(Place / 5200 + Shift) + 0.45 * FMath::PerlinNoise2D(Place / 1900 - Shift);
			const double Chance = Distance < 1.0 ? 0.34 : FMath::Clamp(0.30 + Wood * 1.5, 0.02, 0.92);
			if (!Dice.Chance(Chance) || IsTaken(Place))
			{
				continue;
			}
			const double Size = Dice.Between(0.72, 1.25) * (Distance < 1.0 ? 0.85 : 1.1);
			const double Tall = Size * Dice.Between(0.9, 1.15);
			const double Yaw = Dice.Between(0, 360);
			const double Kind = Dice.Between(0, 1);
			const float Light = Dice.Between(0.72, 1.22);
			const float Yellow = Dice.Between(0.85, 1.35);
			const FTransform Transform(FRotator(0, Yaw, 0), FVector(Place, 0), FVector(Size, Size, Tall));
			const bool bPineWood = FMath::PerlinNoise2D(Place / 7000 + Shift * 2) > 0.05;
			if (Distance < 1.0 && Kind < 0.3)
			{
				Bushes.Add(Transform, { Light, Light, Light });
			}
			else if (Distance >= 1.0 && Kind < (bPineWood ? 0.8 : 0.12))
			{
				PineTrees.Add(Transform, { Light, Light, Light });
			}
			else
			{
				(Dice.Chance(0.5) ? RoundTrees : WideTrees).Add(Transform, { Light * Yellow, Light, Light * 0.9f });
			}
		}
	}
}
