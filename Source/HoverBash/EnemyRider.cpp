#include "EnemyRider.h"
#include "HoverBall.h"
#include "HoverBashGameManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

AEnemyRider::AEnemyRider()
{
	MaxHealth = 5.f;
	ExperienceValue = 5;
	MoveSpeed = 3000.f;
	ContactDamage = 10.f;
	ContactDamageInterval = 1.f;
	ContactRadius = 220.f;
	bFollowRoad = false;
	TurnSpeed = 10.f;

	EnemyMesh->SetRelativeScale3D(FVector(1.2f, 0.6f, 0.3f));
}

void AEnemyRider::BeginPlay()
{
	Super::BeginPlay();

	WanderPhase = FMath::FRandRange(0.f, 6.2831853f);
	CurrentVelocity = FVector::ZeroVector;
	EnterState(ERiderState::Following);
}

float AEnemyRider::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	float Damage = DamageAmount;
	if (State == ERiderState::Spinning && Cast<AHoverBall>(DamageCauser))
	{
		Damage = FMath::Max(DamageAmount, GetMaxHealth());
	}
	return Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);
}

void AEnemyRider::EnterState(ERiderState NewState)
{
	State = NewState;

	switch (NewState)
	{
	case ERiderState::Following:
		StateTimer = FMath::Max(0.5f, ChargeInterval + FMath::FRandRange(-ChargeIntervalRandom, ChargeIntervalRandom));
		break;
	case ERiderState::Braking:
		BP_OnStartBraking();
		break;
	case ERiderState::Spinning:
		StateTimer = SpinDuration;
		CurrentVelocity = FVector::ZeroVector;
		BP_OnStartSpinning();
		break;
	case ERiderState::Charging:
		StateTimer = ChargeDuration;
		BP_OnStartCharging();
		break;
	}
}

void AEnemyRider::UpdateMovement(float DeltaTime)
{
	if (!Manager || !Manager->HasPlayer())
	{
		return;
	}

	switch (State)
	{
	case ERiderState::Following:
		UpdateFollowing(DeltaTime);
		break;
	case ERiderState::Braking:
		UpdateBraking(DeltaTime);
		break;
	case ERiderState::Spinning:
		UpdateSpinning(DeltaTime);
		break;
	case ERiderState::Charging:
		UpdateCharging(DeltaTime);
		break;
	}

	if (bSnapToGround)
	{
		SnapToGround(DeltaTime);
	}
}

void AEnemyRider::UpdateContactDamage(float DeltaTime)
{
	if (State == ERiderState::Charging)
	{
		Super::UpdateContactDamage(DeltaTime);
	}
}

void AEnemyRider::ApplyContactDamage(AHoverBall* Player)
{
	Super::ApplyContactDamage(Player);
	EnterState(ERiderState::Following);
}

FVector AEnemyRider::GetFollowTarget() const
{
	const float Wander = LateralWanderAmplitude * FMath::Sin(GetWorld()->GetTimeSeconds() * LateralWanderSpeed + WanderPhase);

	if (Manager->HasRoad())
	{
		const float Limit = FMath::Max(0.f, Manager->GetRoadWidth() * 0.5f - RoadEdgeMargin);
		const float Lateral = FMath::Clamp(Manager->GetPlayerLateralOffset() + Wander, -Limit, Limit);

		FVector Location;
		FVector Forward;
		if (Manager->GetRoadSampleAtDistance(Manager->GetPlayerProgress() + AheadDistance, Lateral, Location, Forward))
		{
			return Location;
		}
	}

	return Manager->GetPlayerLocation() + Manager->GetPlayerDirection() * AheadDistance;
}

void AEnemyRider::UpdateFollowing(float DeltaTime)
{
	StateTimer -= DeltaTime;
	if (StateTimer <= 0.f)
	{
		EnterState(ERiderState::Braking);
		return;
	}

	const FVector Location = GetActorLocation();
	const FVector PlayerVelocity = Manager->GetPlayerVelocity();

	FVector ToTarget = GetFollowTarget() - Location;
	ToTarget.Z = 0.f;
	const float Distance = ToTarget.Size();
	const FVector Direction = Distance > KINDA_SMALL_NUMBER ? ToTarget / Distance : FVector::ZeroVector;

	const float CatchSpeed = FMath::Min(MoveSpeed, Distance * CatchGain);
	FVector Velocity = FVector(PlayerVelocity.X, PlayerVelocity.Y, 0.f) + Direction * CatchSpeed;
	Velocity = Velocity.GetClampedToMaxSize(MaxChargeSpeed);

	CurrentVelocity = Velocity;
	MoveWithVelocity(Velocity, DeltaTime);

	FVector FaceDir = Velocity;
	FaceDir.Z = 0.f;
	FaceDirection(FaceDir.GetSafeNormal(), DeltaTime);
}

void AEnemyRider::UpdateBraking(float DeltaTime)
{
	CurrentVelocity = FMath::VInterpConstantTo(CurrentVelocity, FVector::ZeroVector, DeltaTime, BrakeDeceleration);
	MoveWithVelocity(CurrentVelocity, DeltaTime);

	FaceDirection(CurrentVelocity.GetSafeNormal2D(), DeltaTime);

	if (CurrentVelocity.Size2D() <= BrakeStopSpeed)
	{
		EnterState(ERiderState::Spinning);
	}
}

void AEnemyRider::UpdateSpinning(float DeltaTime)
{
	StateTimer -= DeltaTime;

	SetActorRotation(GetActorRotation() + FRotator(0.f, SpinSpeed * DeltaTime, 0.f));

	if (StateTimer <= 0.f)
	{
		EnterState(ERiderState::Charging);
	}
}

void AEnemyRider::UpdateCharging(float DeltaTime)
{
	StateTimer -= DeltaTime;
	if (StateTimer <= 0.f)
	{
		EnterState(ERiderState::Following);
		return;
	}

	const FVector Location = GetActorLocation();
	const FVector PlayerVelocity = Manager->GetPlayerVelocity();

	FVector ToAim = Manager->PredictPlayerLocation(ChargeLeadTime) - Location;
	ToAim.Z = 0.f;
	const FVector Direction = ToAim.GetSafeNormal();

	FVector Velocity = FVector(PlayerVelocity.X, PlayerVelocity.Y, 0.f) + Direction * ChargeSpeed;
	Velocity = Velocity.GetClampedToMaxSize(MaxChargeSpeed);

	CurrentVelocity = Velocity;
	MoveWithVelocity(Velocity, DeltaTime);
	FaceDirection(Direction, DeltaTime);
}

void AEnemyRider::MoveWithVelocity(const FVector& Velocity, float DeltaTime)
{
	FVector NewLocation = GetActorLocation() + FVector(Velocity.X, Velocity.Y, 0.f) * DeltaTime;
	KeepOnRoad(NewLocation);
	SetActorLocation(NewLocation);
}
