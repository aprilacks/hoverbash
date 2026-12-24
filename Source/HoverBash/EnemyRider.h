#pragma once

#include "CoreMinimal.h"
#include "EnemyBase.h"
#include "EnemyRider.generated.h"

enum class ERiderState : uint8
{
	Following,
	Braking,
	Spinning,
	Charging
};

UCLASS(Blueprintable)
class HOVERBASH_API AEnemyRider : public AEnemyBase
{
	GENERATED_BODY()

public:
	AEnemyRider();

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
		class AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Enemy|Rider")
	bool IsBraking() const { return State == ERiderState::Braking; }

	UFUNCTION(BlueprintPure, Category = "Enemy|Rider")
	bool IsSpinning() const { return State == ERiderState::Spinning; }

	UFUNCTION(BlueprintPure, Category = "Enemy|Rider")
	bool IsCharging() const { return State == ERiderState::Charging; }

protected:
	virtual void BeginPlay() override;
	virtual void UpdateMovement(float DeltaTime) override;
	virtual void UpdateContactDamage(float DeltaTime) override;
	virtual void ApplyContactDamage(AHoverBall* Player) override;

	virtual void UpdateFollowing(float DeltaTime);
	virtual void UpdateBraking(float DeltaTime);
	virtual void UpdateSpinning(float DeltaTime);
	virtual void UpdateCharging(float DeltaTime);
	virtual FVector GetFollowTarget() const;
	virtual void MoveWithVelocity(const FVector& Velocity, float DeltaTime);

	void EnterState(ERiderState NewState);

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|Rider")
	void BP_OnStartBraking();

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|Rider")
	void BP_OnStartSpinning();

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|Rider")
	void BP_OnStartCharging();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Follow", meta = (ClampMin = "0"))
	float AheadDistance = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Follow", meta = (ClampMin = "0"))
	float LateralWanderAmplitude = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Follow", meta = (ClampMin = "0"))
	float LateralWanderSpeed = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Follow", meta = (ClampMin = "0"))
	float CatchGain = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge", meta = (ClampMin = "0.5"))
	float ChargeInterval = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge", meta = (ClampMin = "0"))
	float ChargeIntervalRandom = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge", meta = (ClampMin = "0"))
	float BrakeDeceleration = 5000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge", meta = (ClampMin = "0"))
	float BrakeStopSpeed = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge", meta = (ClampMin = "0.1"))
	float SpinDuration = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge")
	float SpinSpeed = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge", meta = (ClampMin = "0"))
	float ChargeSpeed = 4500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge", meta = (ClampMin = "0"))
	float MaxChargeSpeed = 14000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge", meta = (ClampMin = "0.1"))
	float ChargeDuration = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Rider|Charge", meta = (ClampMin = "0"))
	float ChargeLeadTime = 0.15f;

private:
	ERiderState State = ERiderState::Following;
	float StateTimer = 0.f;
	float WanderPhase = 0.f;
	FVector CurrentVelocity = FVector::ZeroVector;
};
