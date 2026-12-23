#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CopsPlayerController.generated.h"

class ACopsCamera;
class ACopsGameMode;

// Turns mouse and keyboard input into moves, camera movement and menu choices.
UCLASS()
class ACopsPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	static constexpr int32 MenuRows = 6;
	int32 GetMenuRow() const { return MenuRow; }

protected:
	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	void UpdateMenu(ACopsGameMode& Mode, ACopsCamera& Camera);
	void UpdateGame(ACopsGameMode& Mode, ACopsCamera& Camera, float DeltaTime);
	bool FindMouseOnGround(FVector& Ground) const;
	// The police car drawn under the mouse, or -1.
	int32 CopUnderMouse(const ACopsGameMode& Mode) const;

	int32 MenuRow = 0;
	bool bTypingSeed = false; // the next digit continues the number, not replaces it
};
