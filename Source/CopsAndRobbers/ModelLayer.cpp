#include "ModelLayer.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

void FModelLayer::Create(AActor& Owner, const TCHAR* Model, const TCHAR* Material, int32 NumbersPerCopy, bool bShadow, int32 SortOrder)
{
	const auto Find = [](const TCHAR* Name) { return FString::Printf(TEXT("/Game/City/%s.%s"), Name, Name); };
	Copies = NewObject<UInstancedStaticMeshComponent>(&Owner);
	Copies->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Find(Model)));
	if (Material)
	{
		Copies->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, *Find(Material)));
	}
	Copies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Copies->SetCastShadow(bShadow);
	Copies->SetNumCustomDataFloats(NumbersPerCopy);
	Copies->SetTranslucentSortPriority(SortOrder);
	Copies->SetupAttachment(Owner.GetRootComponent());
	Copies->RegisterComponent();
}

void FModelLayer::Clear()
{
	Places.Reset();
	AllNumbers.Reset();
}

void FModelLayer::Add(const FTransform& Place, std::initializer_list<float> Numbers)
{
	check(static_cast<int32>(Numbers.size()) == Copies->NumCustomDataFloats);
	Places.Add(Place);
	AllNumbers.Append(Numbers);
}

void FModelLayer::Show()
{
	Copies->ClearInstances();
	if (!Places.IsEmpty())
	{
		Copies->AddInstances(Places, false, true);
		const int32 Width = Copies->NumCustomDataFloats;
		for (int32 i = 0; i < Places.Num() && Width > 0; ++i)
		{
			Copies->SetCustomData(i, MakeArrayView(&AllNumbers[i * Width], Width));
		}
	}
	Copies->MarkRenderStateDirty();
}

FTransform FModelLayer::Strip(const FVector& From, const FVector& To, float Width, float Height)
{
	const FVector Along = To - From;
	return FTransform(Along.Rotation(), (From + To) / 2 + FVector(0, 0, Height), FVector(FMath::Max(Along.Size(), 1.0) / 100, Width / 100, 1));
}

FTransform FModelLayer::Disc(const FVector& At, float Diameter, float Height)
{
	return FTransform(FRotator::ZeroRotator, At + FVector(0, 0, Height), FVector(Diameter / 100, Diameter / 100, 1));
}
