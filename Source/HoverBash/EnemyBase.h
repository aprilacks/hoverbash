#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyBase.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class AHoverBall;
class AHoverBashGameManager;
class AEnemyBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEnemyDied, AEnemyBase*, Enemy, int32, ExperienceValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEnemyHealthChanged, float, Health, float, MaxHealth);

UCLASS(Blueprintable)
class HOVERBASH_API AEnemyBase : public AActor
{
	GENERATED_BODY()

public:
	AEnemyBase();

	virtual void Tick(float DeltaTime) override;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
		class AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintCallable, Category = "Enemy|Health")
	void Heal(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Enemy|Health")
	void SetMaxHealth(float NewMaxHealth, bool bRefill = true);

	UFUNCTION(BlueprintCallable, Category = "Enemy|Health")
	void Die();

	UFUNCTION(BlueprintPure, Category = "Enemy|Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Enemy|Health")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Enemy|Health")
	float GetHealthPercent() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Enemy|Health")
	bool IsDead() const { return bDead; }

	UFUNCTION(BlueprintPure, Category = "Enemy|Stats")
	int32 GetExperienceValue() const { return ExperienceValue; }

	UFUNCTION(BlueprintCallable, Category = "Enemy|Stats")
	void SetExperienceValue(int32 NewValue);

	UFUNCTION(BlueprintPure, Category = "Enemy|Stats")
	float GetMoveSpeed() const { return MoveSpeed; }

	UFUNCTION(BlueprintCallable, Category = "Enemy|Stats")
	void SetMoveSpeed(float NewSpeed);

	UFUNCTION(BlueprintPure, Category = "Enemy|Stats")
	float GetContactDamage() const { return ContactDamage; }

	UFUNCTION(BlueprintCallable, Category = "Enemy|Stats")
	void SetContactDamage(float NewDamage);

	UFUNCTION(BlueprintPure, Category = "Enemy|World")
	AHoverBashGameManager* GetManager() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|World")
	FVector GetPlayerLocation() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|World")
	FVector GetPlayerVelocity() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|World")
	float GetDistanceToPlayer() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|World")
	FVector GetDirectionToPlayer() const;

	UFUNCTION(BlueprintPure, Category = "Enemy|World")
	FVector PredictPlayerLocation(float Seconds) const;

	UFUNCTION(BlueprintPure, Category = "Enemy|World")
	float GetDistanceAheadOfPlayer() const;

	UPROPERTY(BlueprintAssignable, Category = "Enemy|Events")
	FOnEnemyDied OnEnemyDied;

	UPROPERTY(BlueprintAssignable, Category = "Enemy|Events")
	FOnEnemyHealthChanged OnEnemyHealthChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void ConnectToManager();

	virtual void UpdateMovement(float DeltaTime);
	virtual void MoveAlongRoad(float DeltaTime);
	virtual void SnapToGround(float DeltaTime);
	virtual void KeepOnRoad(FVector& InOutLocation) const;
	virtual void FaceDirection(const FVector& Direction, float DeltaTime);
	void GetTravelAxes(FVector& OutForward, FVector& OutRight) const;
	virtual void UpdateContactDamage(float DeltaTime);
	virtual void ApplyContactDamage(AHoverBall* Player);
	virtual void HandleDeath();

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|Events")
	void BP_OnDeath();

	UFUNCTION(BlueprintImplementableEvent, Category = "Enemy|Events")
	void BP_OnDamaged(float Amount);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> EnemyMesh;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Enemy|World")
	TObjectPtr<AHoverBashGameManager> Manager;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Health", meta = (ClampMin = "1"))
	float MaxHealth = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Stats", meta = (ClampMin = "0"))
	int32 ExperienceValue = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Stats", meta = (ClampMin = "0"))
	float MoveSpeed = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Stats", meta = (ClampMin = "0"))
	float ContactDamage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Stats", meta = (ClampMin = "0.05"))
	float ContactDamageInterval = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Stats", meta = (ClampMin = "1"))
	float ContactRadius = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement")
	bool bMovesForward = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement")
	bool bFollowRoad = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement")
	bool bMoveAgainstRoad = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement")
	float RoadLateralOffset = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement", meta = (ClampMin = "0"))
	float LateralCorrectionGain = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement", meta = (ClampMin = "0"))
	float TurnSpeed = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement", meta = (ClampMin = "0"))
	float RoadEdgeMargin = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement")
	bool bSnapToGround = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement")
	float GroundHeightOffset = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Movement", meta = (ClampMin = "0"))
	float GroundFollowSpeed = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Death", meta = (ClampMin = "0"))
	float DeathLifeSpan = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Debug")
	bool bDebugEnemy = false;

private:
	float Health = 0.f;
	float ContactCooldown = 0.f;
	bool bDead = false;
};