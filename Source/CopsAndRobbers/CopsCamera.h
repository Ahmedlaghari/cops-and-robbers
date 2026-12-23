#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "CopsCamera.generated.h"

class UCameraComponent;
class USpringArmComponent;

// Looks down at the city, and carries the sun and the sky. It glides to where
// it is told to go, and looks flatter over the city the closer it gets.
UCLASS()
class ACopsCamera : public APawn
{
	GENERATED_BODY()

public:
	ACopsCamera();
	virtual void Tick(float Seconds) override;

	// Direction is relative to the screen: X is up, Y is right.
	void Pan(const FVector2D& Direction, float Seconds);
	void Rotate(float Degrees);
	void Zoom(float Steps);
	void ShowWholeCity();
	// Close to one place, such as a car.
	void LookAt(const FVector& Place, float Distance);
	// Shows the whole city with room for text on the left, until GoBack.
	void MakeRoom();
	void GoBack();
	// Skips the gliding.
	void JumpThere();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;

	FVector WantedPlace = FVector::ZeroVector;
	float WantedYaw = 0;
	float WantedDistance = 0;
	float Yaw = 0;

	bool bMadeRoom = false;
	FVector OldPlace = FVector::ZeroVector; // the view before MakeRoom
	float OldYaw = 0;
	float OldDistance = 0;
};
