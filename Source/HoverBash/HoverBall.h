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
class ARoadActor;
class AEnemyBase;
class AHoverBashGameManager;
struct FInputActionValue;

UCLASS()
class HOVERBASH_API AHoverBall : public APawn
{
	GENERATED_BODY()

public:
	AHoverBall();
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
		class AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Rider|Progress")
	float GetDistanceMeters() const { return DistanceTravelledCm / 100.f; }

	UFUNCTION(BlueprintPure, Category = "Rider|Wall")
	float GetWallEnergy() const { return WallEnergy; }

	UFUNCTION(BlueprintPure, Category = "Rider|Wall")
	float GetWallEnergyPercent() const { return MaxWallEnergy > 0.f ? WallEnergy / MaxWallEnergy : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Rider|Wall")
	bool IsWallRunning() const { return bWallRunning; }

	UFUNCTION(BlueprintPure, Category = "Rider|Wall")
	bool IsWallDescending() const { return bWallDescending; }

	UFUNCTION(BlueprintPure, Category = "Rider|Speed")
	bool IsBoosting() const { return bBoostActive; }

	UFUNCTION(BlueprintPure, Category = "Rider|Stats")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Rider|Stats")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Rider|Stats")
	float GetHealthPercent() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Rider|Stats")
	bool IsDead() const { return bDead; }

	UFUNCTION(BlueprintCallable, Category = "Rider|Stats")
	void Heal(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Rider|Stats")
	void SetMaxHealth(float NewMaxHealth, bool bKeepRatio);

	UFUNCTION(BlueprintImplementableEvent, Category = "Rider|Stats")
	void OnDied();

	UFUNCTION(BlueprintPure, Category = "Rider|Experience")
	int32 GetExperience() const { return Experience; }

	UFUNCTION(BlueprintPure, Category = "Rider|Experience")
	int32 GetExperienceToNextLevel() const;

	UFUNCTION(BlueprintPure, Category = "Rider|Experience")
	float GetExperiencePercent() const;

	UFUNCTION(BlueprintCallable, Category = "Rider|Experience")
	void AddExperience(int32 Amount);

	UFUNCTION(BlueprintImplementableEvent, Category = "Rider|Experience")
	void OnLevelUp(int32 NewLevel);

	UFUNCTION(BlueprintPure, Category = "Rider|Laps")
	int32 GetCurrentLap() const { return CompletedLaps + 1; }

	UFUNCTION(BlueprintPure, Category = "Rider|Laps")
	float GetLapProgress01() const;

	UFUNCTION(BlueprintPure, Category = "Rider|Laps")
	float GetCurrentLapLengthMeters() const { return CurrentLapLength / 100.f; }

	UFUNCTION(BlueprintImplementableEvent, Category = "Rider|Laps")
	void OnLapCompleted(int32 NewLapNumber);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere)
	USphereComponent* Sphere;

	UPROPERTY(VisibleAnywhere)
	USceneComponent* VisualRoot;

	UPROPERTY(VisibleAnywhere)
	USceneComponent* CameraPivot;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* BoardMesh;

	UPROPERTY(VisibleAnywhere)
	USpringArmComponent* SpringArm;

	UPROPERTY(VisibleAnywhere)
	UCameraComponent* Camera;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rider|Stats", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Stats")
	float Health = 100.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Laps", meta = (ClampMin = "100.0"))
	float LapBaseLength = 120000.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Laps", meta = (ClampMin = "1.0"))
	float LapGrowth = 1.3f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Laps")
	int32 CompletedLaps = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Laps")
	float RaceProgressCm = 0.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float MaxSpeed = 3000.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float Acceleration = 900.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float BrakeDeceleration = 2500.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float Drag = 400.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float SlopeSpeedEffect = 3000.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float TurnRate = 90.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float HighSpeedTurnScale = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float NormalGrip = 360.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float AirTurnScale = 0.5f;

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

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	bool bDriftGivesBoost = false;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed", meta = (ClampMin = "0.0"))
	float BoostEnergyDrain = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Rider|Input")
	bool bXboxButtonLayout = false;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float MaxWallEnergy = 5.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float StartingWallEnergy = 3.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float DriftEnergyGain = 1.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallEnergyDrain = 1.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WalkableNormalZ = 0.7f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallMinNormalZ = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallProbeDistance = 60.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall", meta = (ClampMin = "4", ClampMax = "16"))
	int32 WallProbeCount = 8;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallStickAccel = 1500.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallSlopeEffectScale = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall", meta = (ClampMin = "0.05"))
	float WallDescentBlendTime = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallAttachedMinNormalZ = 0.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall", meta = (ClampMin = "0.0"))
	float WallLockDistance = 250.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall", meta = (ClampMin = "0.0"))
	float WallAttachGain = 12.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Wall", meta = (ClampMin = "0.0"))
	float WallAttachMaxSpeed = 3000.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Dash")
	float DashSpeed = 1800.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Dash")
	float DashDuration = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Rider|Dash")
	float DashCooldown = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Rider|Dash")
	float AirDashSpeedScale = 1.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Dash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DashRedirectAmount = 1.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Dash")
	float DashSpinDegrees = 720.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Dash", meta = (ClampMin = "0.0"))
	float DashDamage = 1.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Dash", meta = (ClampMin = "0.0"))
	float DashHitRadius = 250.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Death", meta = (ClampMin = "0.0"))
	float DeathBoardSpeedScale = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Rider|Death")
	float DeathBoardKick = 600.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Death", meta = (ClampMin = "0.0"))
	float DeathBoardSpin = 720.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Death", meta = (ClampMin = "0.1"))
	float DeathCameraFollowSpeed = 4.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Experience", meta = (ClampMin = "1"))
	int32 ExperienceFirstLevel = 5;

	UPROPERTY(EditAnywhere, Category = "Rider|Experience", meta = (ClampMin = "1.0"))
	float ExperienceGrowth = 1.25f;

	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float JumpSpeed = 900.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float ExtraGravityScale = 1.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float GroundStickAccel = 600.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float GroundCheckExtra = 30.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float AirControlAccel = 600.f;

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

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float DriftArmLength = 420.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float DriftFOVOffset = -12.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraZoomSpeed = 4.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraProbeSize = 30.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float PivotHeight = 80.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float PivotMinHeight = 30.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float PivotZSpeed = 8.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraMinArmLength = 120.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraInRate = 2500.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraOutRate = 300.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CameraSlopeFollow = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraMaxSlopePitch = 40.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraPitchSpeed = 4.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraYawSpeed = 6.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera", meta = (ClampMin = "5.0", ClampMax = "60.0"))
	float CameraWallViewAngle = 30.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera", meta = (ClampMin = "0.0"))
	float CameraWallMaxShift = 4000.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CameraWallRoadAlign = 1.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera", meta = (ClampMin = "0.1"))
	float CameraWallBlendSpeed = 4.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	bool bDebugCamera = true;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float MaxBankAngle = 18.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float DriftBankAngle = 32.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float DriftVisualYaw = 25.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float LeanSpeed = 6.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float BoostTiltAngle = 12.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float BrakeTiltAngle = 15.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean", meta = (ClampMin = "0.1"))
	float BoardPitchSpeed = 8.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Progress")
	float DistanceTravelledCm = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Wall")
	float WallEnergy = 0.f;

private:
	void EndDrift();
	void ApplyDashHits();
	void HandleDeath();
	void TickDead(float DeltaTime);
	void HideWorldForDeath();
	void OnRestartPressed();
	void UpdateHover(float DeltaTime, bool bGrounded, const FVector& GroundNormal, const FVector& Vel);

	bool FindSurface(const FVector& Pos, float Radius, bool bAllowWall, FVector& OutNormal, float& OutGap) const;

	void BuildInputMapping();
	void OnSteer(const FInputActionValue& Value);
	void OnSteerReleased();
	void OnBrakePressed();
	void OnBrakeReleased();
	void OnDriftPressed();
	void OnDriftReleased();
	void OnJumpPressed();
	void OnBoostPressed();
	void OnBoostReleased();
	void OnDashLeftPressed();
	void OnDashRightPressed();

	UPROPERTY(Transient)
	UInputMappingContext* InputContext = nullptr;

	UPROPERTY(Transient)
	UInputAction* RestartAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* DashLeftAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* DashRightAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* SteerAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* BrakeAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* DriftAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* JumpAction = nullptr;

	UPROPERTY(Transient)
	UInputAction* BoostAction = nullptr;

	float SteerInput = 0.f;
	bool bBrakeHeld = false;
	bool bDriftHeld = false;
	bool bJumpQueued = false;
	bool bBoostHeld = false;
	bool bBoostActive = false;

	float HeadingYaw = 0.f;
	float CurrentSpeed = 0.f;
	float DriftCharge = 0.f;
	float DriftDir = 0.f;
	float BoostTimeLeft = 0.f;
	bool bDrifting = false;
	bool bWasGrounded = false;
	float JumpGraceTime = 0.f;
	FVector MoveDir = FVector::ZeroVector;

	bool bDead = false;

	int32 Level = 1;
	int32 Experience = 0;

	TWeakObjectPtr<AHoverBashGameManager> GameManager;
	TSet<TWeakObjectPtr<AEnemyBase>> DashHitEnemies;

	TWeakObjectPtr<ARoadActor> Road;
	float CurrentLapLength = 0.f;
	float LapStartCm = 0.f;
	float LapEndCm = 0.f;

	int32 DashQueued = 0;
	float DashSign = 0.f;
	float DashTimeLeft = 0.f;
	float DashCooldownLeft = 0.f;
	float DashSpinAngle = 0.f;
	FVector DashHorizDir = FVector::ZeroVector;
	FVector DashAppliedVel = FVector::ZeroVector;

	bool bWallRunning = false;
	bool bWallDescending = false;
	float WallDescentAlpha = 0.f;
	FVector SurfaceNormal = FVector::UpVector;

	float HoverDeviation = 0.f;
	float HoverVelocity = 0.f;
	float LastVelocityZ = 0.f;
	FVector BoardBaseLocation = FVector::ZeroVector;
	FQuat BoardBaseRotation = FQuat::Identity;
	FQuat BoardTilt = FQuat::Identity;

	float BaseArmLength = 600.f;
	float CameraPivotZ = 0.f;
	float CameraYaw = 0.f;
	float CameraPitch = 0.f;
	float CameraWallShift = 0.f;
	float CameraWallAlpha = 0.f;
	FVector CameraWallRight = FVector::RightVector;
	float CameraDesiredLen = 600.f;
	float CameraAppliedLen = 600.f;
	float SmoothedBank = 0.f;
	float SmoothedBoardPitch = 0.f;
	float SmoothedYawOffset = 0.f;

	FVector LastPos = FVector::ZeroVector;
	bool bHasLastPos = false;
};