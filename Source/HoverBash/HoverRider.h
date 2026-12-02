#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "HoverRider.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS()
class HOVERBASH_API AHoverRider : public ACharacter
{
	GENERATED_BODY()

public:
	AHoverRider();
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

protected:
	UPROPERTY(VisibleAnywhere)
	USpringArmComponent* SpringArm;

	UPROPERTY(VisibleAnywhere)
	UCameraComponent* Camera;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* BoardMesh;

	// --- Velocidad ---
	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float MaxSpeed = 3000.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float Acceleration = 900.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float BrakeDeceleration = 2500.f;

	// Pérdida de velocidad cuando vas por encima del objetivo (tras un turbo)
	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float Drag = 400.f;

	// --- Giro ---
	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float TurnRate = 90.f; // grados/s

	// A velocidad máxima el giro se reduce a esta fracción
	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float HighSpeedTurnScale = 0.6f;

	// Con qué rapidez la dirección de movimiento sigue a la de la tabla (grados/s)
	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float NormalGrip = 360.f;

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

private:
	void EndDrift();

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

	float CurrentSpeed = 0.f;
	float DriftCharge = 0.f;
	float DriftDir = 0.f;
	float BoostTimeLeft = 0.f;
	bool bDrifting = false;
	FVector MoveDir = FVector::ZeroVector;
};