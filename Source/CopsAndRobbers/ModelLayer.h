#pragma once

#include "CoreMinimal.h"

class AActor;
class UInstancedStaticMeshComponent;

// Many copies of one model, drawn together. Each copy can carry a few numbers
// for its material, such as a colour.
class FModelLayer
{
public:
	// Material may be null to keep the one the model was made with. Models and
	// materials are in Content/City, see Scripts/CreateArt.py.
	void Create(AActor& Owner, const TCHAR* Model, const TCHAR* Material, int32 NumbersPerCopy, bool bShadow, int32 SortOrder = 0);

	void Clear();
	// Takes effect at the next Show.
	void Add(const FTransform& Place, std::initializer_list<float> Numbers);
	void Show();

	int32 Num() const { return Places.Num(); }
	UInstancedStaticMeshComponent* Component() const { return Copies; }

	// A flat piece from one place to another. The strip model is 1 m long and wide.
	static FTransform Strip(const FVector& From, const FVector& To, float Width, float Height);
	static FTransform Disc(const FVector& At, float Diameter, float Height);

private:
	UInstancedStaticMeshComponent* Copies = nullptr; // kept alive by the owner
	TArray<FTransform> Places;
	TArray<float> AllNumbers;
};
