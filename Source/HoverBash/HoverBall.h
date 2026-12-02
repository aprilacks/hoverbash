#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "HoverBall.generated.h"

class USphereComponent;
class USceneComponent;
class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS()
class HOVERBASH_API AHoverBall : public APawn
{
	GENERATED_BODY()

public:
	AHoverBall();
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	UFUNCTION(BlueprintPure, Category = "Rider|Progress")
	float GetDistanceMeters() const { return DistanceTravelledCm / 100.f; }

protected:
	virtual void BeginPlay() override;

	// Cuerpo físico
	UPROPERTY(VisibleAnywhere)
	USphereComponent* Sphere;

	// Raíz visual: sigue a la bola pero solo gira con el rumbo (no rueda)
	UPROPERTY(VisibleAnywhere)
	USceneComponent* VisualRoot;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* BoardMesh;

	UPROPERTY(VisibleAnywhere)
	USpringArmComponent* SpringArm;

	UPROPERTY(VisibleAnywhere)
	UCameraComponent* Camera;

	// --- Velocidad ---
	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float MaxSpeed = 3000.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float Acceleration = 900.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float BrakeDeceleration = 2500.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float Drag = 400.f;

	// Cuánto cambia la velocidad objetivo por pendiente (cuesta arriba frena, abajo acelera)
	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float SlopeSpeedEffect = 3000.f;

	// --- Giro ---
	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float TurnRate = 90.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float HighSpeedTurnScale = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float NormalGrip = 360.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float AirTurnScale = 0.5f;

	// --- Drift y turbo ---
	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftMinSpeed = 1200.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftTurnRate = 140.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftGrip = 70.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftSpeedFactor = 0.85f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftChargeTime = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float BoostSpeedBonus = 1500.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float BoostDuration = 1.5f;

	// --- Física ---
	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float JumpSpeed = 900.f;

	// Gravedad extra mientras vuelas (1 = el doble de gravedad en total)
	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float ExtraGravityScale = 1.f;

	// Fuerza que pega la bola al suelo en tierra
	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float GroundStickAccel = 600.f;

	// Margen del rayo de suelo por debajo de la bola
	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float GroundCheckExtra = 30.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float AirControlAccel = 600.f;

	// --- Efecto hoverboard (solo visual) ---
	UPROPERTY(EditAnywhere, Category = "Rider|Hover")
	float HoverStiffness = 120.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Hover")
	float HoverDamping = 9.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Hover")
	float LandingImpact = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Rider|Hover")
	float MaxDip = 35.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Hover")
	float MaxRise = 20.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Hover")
	float FallDip = 20.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Hover")
	float TiltSpeed = 8.f;

	// --- Camera during drift ---
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float DriftArmLength = 420.f; // camera distance while drifting (normal = the SpringArm's own length)

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float DriftFOVOffset = -12.f; // degrees subtracted from the FOV while drifting

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraZoomSpeed = 4.f;

	// --- Board lean ---
	// Roll in degrees when turning normally (negative value = lean the other way)
	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float MaxBankAngle = 18.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float DriftBankAngle = 32.f;

	// How far the board points into the turn while drifting
	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float DriftVisualYaw = 25.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float LeanSpeed = 6.f;

	// --- Progreso ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Progress")
	float DistanceTravelledCm = 0.f;

private:
	void EndDrift();
	void UpdateHover(float DeltaTime, bool bGrounded, const FVector& GroundNormal, const FVector& Vel);

	// Enhanced Input
	void BuildInputMapping();
	void OnSteer(const FInputActionValue& Value);
	void OnSteerReleased();
	void OnBrakePressed();
	void OnBrakeReleased();
	void OnDriftPressed();
	void OnDriftReleased();
	void OnJumpPressed();

	UPROPERTY(Transient)
	UInputMappingContext* InputContext = nullptr;

	UPROPERTY(Transient)
	UInputAction* SteerAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* BrakeAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* DriftAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* JumpAction = nullptr;

	float SteerInput = 0.f;
	bool bBrakeHeld = false;
	bool bDriftHeld = false;
	bool bJumpQueued = false;

	float HeadingYaw = 0.f;
	float CurrentSpeed = 0.f;
	float DriftCharge = 0.f;
	float DriftDir = 0.f;
	float BoostTimeLeft = 0.f;
	bool bDrifting = false;
	bool bWasGrounded = false;
	float JumpGraceTime = 0.f;
	FVector MoveDir = FVector::ZeroVector;

	float HoverDeviation = 0.f;
	float HoverVelocity = 0.f;
	float LastVelocityZ = 0.f;
	FVector BoardBaseLocation = FVector::ZeroVector;
	FQuat BoardBaseRotation = FQuat::Identity;
	FQuat BoardTilt = FQuat::Identity;

	float BaseArmLength = 600.f;
	float SmoothedBank = 0.f;
	float SmoothedYawOffset = 0.f;

	FVector LastPos = FVector::ZeroVector;
	bool bHasLastPos = false;
};