#include "CopsCamera.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "GameFramework/SpringArmComponent.h"

namespace
{
	constexpr float Closest = 3500;
	constexpr float Furthest = 84000;
	constexpr float WholeCity = 76000;
}

ACopsCamera::ACopsCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(RootComponent);
	Arm->bDoCollisionTest = false;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Arm);
	Camera->SetFieldOfView(46);

	// Keep the brightness fixed, so the overlay colours always look the same.
	FPostProcessSettings& Look = Camera->PostProcessSettings;
	Look.bOverride_AutoExposureMethod = true;
	Look.AutoExposureMethod = AEM_Histogram;
	Look.bOverride_AutoExposureMinBrightness = true;
	Look.AutoExposureMinBrightness = 1.0f;
	Look.bOverride_AutoExposureMaxBrightness = true;
	Look.AutoExposureMaxBrightness = 1.0f;
	Look.bOverride_MotionBlurAmount = true;
	Look.MotionBlurAmount = 0.0f;
	Look.bOverride_VignetteIntensity = true;
	Look.VignetteIntensity = 0.45f;
	Look.bOverride_BloomIntensity = true;
	Look.BloomIntensity = 0.7f;
	Look.bOverride_ColorSaturation = true;
	Look.ColorSaturation = FVector4(1.08, 1.08, 1.08, 1);
	Look.bOverride_ColorContrast = true;
	Look.ColorContrast = FVector4(1.06, 1.06, 1.06, 1);
	ShowWholeCity();
}

void ACopsCamera::BeginPlay()
{
	Super::BeginPlay();
	JumpThere();

	// Just before sunset: warm light on the roofs, and the streets dim enough
	// for lamps, windows and overlays to stand out.
	ADirectionalLight* Sun = GetWorld()->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-30, 58, 0));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->GetLightComponent()->SetIntensity(2.4f);
	Sun->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.88f, 0.76f));
	if (UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
	{
		Light->DynamicShadowDistanceMovableLight = 110000;
		Light->DynamicShadowCascades = 4;
		Light->CascadeDistributionExponent = 2.0f;
		Light->MarkRenderStateDirty();
	}

	ASkyAtmosphere* Sky = GetWorld()->SpawnActor<ASkyAtmosphere>();
	Sky->SetActorLocation(FVector(0, 0, -100));

	ASkyLight* Ambient = GetWorld()->SpawnActor<ASkyLight>();
	Ambient->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Ambient->GetLightComponent()->bRealTimeCapture = true;
	Ambient->GetLightComponent()->SetIntensity(2.6f);
	Ambient->GetLightComponent()->SetLightColor(FLinearColor(0.70f, 0.84f, 1.0f));
	Ambient->GetLightComponent()->MarkRenderStateDirty();
}

void ACopsCamera::Tick(float Seconds)
{
	Super::Tick(Seconds);
	constexpr float Speed = 7.0f;
	SetActorLocation(FMath::VInterpTo(GetActorLocation(), WantedPlace, Seconds, Speed));
	Yaw = FMath::FInterpTo(Yaw, WantedYaw, Seconds, Speed);
	Arm->TargetArmLength = FMath::FInterpTo(Arm->TargetArmLength, WantedDistance, Seconds, Speed);
	const float High = FMath::Clamp((Arm->TargetArmLength - Closest) / (WholeCity - Closest), 0.0f, 1.0f);
	Arm->SetRelativeRotation(FRotator(FMath::Lerp(-38.0f, -58.0f, FMath::Pow(High, 0.6f)), Yaw, 0));
}

void ACopsCamera::JumpThere()
{
	SetActorLocation(WantedPlace);
	Yaw = WantedYaw;
	Arm->TargetArmLength = WantedDistance;
}

void ACopsCamera::Pan(const FVector2D& Direction, float Seconds)
{
	const FVector Step = FRotator(0, WantedYaw, 0).RotateVector(FVector(Direction, 0)) * FMath::Max(WantedDistance, 6000.0f) * 0.45f * Seconds;
	WantedPlace = (WantedPlace + Step).GetClampedToMaxSize2D(23000);
}

void ACopsCamera::Rotate(float Degrees)
{
	WantedYaw += Degrees;
}

void ACopsCamera::Zoom(float Steps)
{
	WantedDistance = FMath::Clamp(WantedDistance * FMath::Pow(0.82f, Steps), Closest, Furthest);
}

void ACopsCamera::ShowWholeCity()
{
	WantedPlace = FVector(-2300, 0, 0);
	WantedYaw = FMath::RoundToFloat(WantedYaw / 360) * 360; // turns back the short way
	WantedDistance = WholeCity;
	bMadeRoom = false;
}

void ACopsCamera::MakeRoom()
{
	if (!bMadeRoom)
	{
		OldPlace = WantedPlace;
		OldYaw = WantedYaw;
		OldDistance = WantedDistance;
	}
	ShowWholeCity();
	WantedPlace.Y = -5000;
	bMadeRoom = true;
}

void ACopsCamera::GoBack()
{
	if (bMadeRoom)
	{
		WantedPlace = OldPlace;
		WantedYaw = OldYaw;
		WantedDistance = OldDistance;
		bMadeRoom = false;
	}
}

void ACopsCamera::LookAt(const FVector& Place, float Distance)
{
	WantedPlace = FVector(Place.X, Place.Y, 0);
	WantedDistance = FMath::Clamp(Distance, Closest, Furthest);
}
