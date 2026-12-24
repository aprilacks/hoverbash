#include "EnemyBase.h"
#include "HoverBall.h"
#include "HoverBashGameManager.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "DrawDebugHelpers.h"

AEnemyBase::AEnemyBase()
{
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(100.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Overlap);
	Collision->SetGenerateOverlapEvents(true);
	SetRootComponent(Collision);

	EnemyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EnemyMesh"));
	EnemyMesh->SetupAttachment(Collision);
	EnemyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeAsset.Succeeded())
	{
		EnemyMesh->SetStaticMesh(CubeAsset.Object);
		EnemyMesh->SetRelativeScale3D(FVector(1.5f));
	}
}

void AEnemyBase::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	bDead = false;
	ContactCooldown = 0.f;
	ConnectToManager();
	OnEnemyHealthChanged.Broadcast(Health, MaxHealth);
}

void AEnemyBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bDead)
	{
		return;
	}

	if (!Manager)
	{
		ConnectToManager();
	}

	UpdateMovement(DeltaTime);
	UpdateContactDamage(DeltaTime);

	if (bDebugEnemy && GEngine)
	{
		DrawDebugSphere(GetWorld(), GetActorLocation(), ContactRadius, 12, FColor::Red, false, 0.f);
		GEngine->AddOnScreenDebugMessage(
			reinterpret_cast<uint64>(this), 0.f, FColor::Red,
			FString::Printf(TEXT("%s  vida %.0f/%.0f  vel %.0f  dano %.0f  xp %d  dist jugador %.0f  delante %.0f"),
				*GetName(), Health, MaxHealth, MoveSpeed, ContactDamage, ExperienceValue,
				GetDistanceToPlayer(), GetDistanceAheadOfPlayer()));
	}
}

void AEnemyBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Manager)
	{
		Manager->UnregisterEnemy(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AEnemyBase::ConnectToManager()
{
	Manager = AHoverBashGameManager::Get(this);
	if (Manager)
	{
		Manager->RegisterEnemy(this);
	}
}

AHoverBashGameManager* AEnemyBase::GetManager() const
{
	return Manager;
}

FVector AEnemyBase::GetPlayerLocation() const
{
	return Manager ? Manager->GetPlayerLocation() : FVector::ZeroVector;
}

FVector AEnemyBase::GetPlayerVelocity() const
{
	return Manager ? Manager->GetPlayerVelocity() : FVector::ZeroVector;
}

float AEnemyBase::GetDistanceToPlayer() const
{
	if (!Manager || !Manager->HasPlayer())
	{
		return 0.f;
	}
	return FVector::Dist(GetActorLocation(), Manager->GetPlayerLocation());
}

FVector AEnemyBase::GetDirectionToPlayer() const
{
	if (!Manager || !Manager->HasPlayer())
	{
		return GetActorForwardVector();
	}
	return (Manager->GetPlayerLocation() - GetActorLocation()).GetSafeNormal();
}

FVector AEnemyBase::PredictPlayerLocation(float Seconds) const
{
	return Manager ? Manager->PredictPlayerLocation(Seconds) : GetActorLocation();
}

float AEnemyBase::GetDistanceAheadOfPlayer() const
{
	return Manager ? Manager->GetDistanceAheadOfPlayer(GetActorLocation()) : 0.f;
}

void AEnemyBase::UpdateMovement(float DeltaTime)
{
	if (MoveSpeed <= 0.f)
	{
		return;
	}

	if (bFollowRoad && Manager && Manager->HasRoad())
	{
		MoveAlongRoad(DeltaTime);
		if (bSnapToGround)
		{
			SnapToGround(DeltaTime);
		}
		return;
	}

	if (bMovesForward)
	{
		AddActorWorldOffset(GetActorForwardVector() * MoveSpeed * DeltaTime, false);
	}
}

void AEnemyBase::MoveAlongRoad(float DeltaTime)
{
	const FVector Location = GetActorLocation();

	FVector Center;
	FVector RoadForward;
	if (!Manager->GetRoadFrameAtLocation(Location, Center, RoadForward))
	{
		if (bMovesForward)
		{
			AddActorWorldOffset(GetActorForwardVector() * MoveSpeed * DeltaTime, false);
		}
		return;
	}

	const FVector RoadRight = FVector::CrossProduct(FVector::UpVector, RoadForward);
	const float HalfWidth = Manager->GetRoadWidth() * 0.5f;
	const float TargetLateral = FMath::Clamp(RoadLateralOffset, -HalfWidth + ContactRadius, HalfWidth - ContactRadius);
	const float CurrentLateral = (Location.X - Center.X) * RoadRight.X + (Location.Y - Center.Y) * RoadRight.Y;
	const float Correction = FMath::Clamp((TargetLateral - CurrentLateral) * LateralCorrectionGain, -MoveSpeed, MoveSpeed);

	const FVector Forward = bMoveAgainstRoad ? -RoadForward : RoadForward;
	const FVector Velocity = Forward * MoveSpeed + RoadRight * Correction;

	AddActorWorldOffset(FVector(Velocity.X, Velocity.Y, 0.f) * DeltaTime, false);

	if (TurnSpeed > 0.f && !Velocity.IsNearlyZero())
	{
		const FRotator Target(0.f, Velocity.Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Target, DeltaTime, TurnSpeed));
	}
}

void AEnemyBase::SnapToGround(float DeltaTime)
{
	FVector Point;
	FVector Normal;
	if (!Manager->GetGroundPoint(GetActorLocation(), Point, Normal))
	{
		return;
	}

	FVector Location = GetActorLocation();
	const float TargetZ = Point.Z + GroundHeightOffset;
	Location.Z = GroundFollowSpeed > 0.f ? FMath::FInterpTo(Location.Z, TargetZ, DeltaTime, GroundFollowSpeed) : TargetZ;
	SetActorLocation(Location);
}

void AEnemyBase::KeepOnRoad(FVector& InOutLocation) const
{
	if (!Manager)
	{
		return;
	}

	FVector Center;
	FVector Forward;
	if (!Manager->GetRoadFrameAtLocation(InOutLocation, Center, Forward))
	{
		return;
	}

	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const float Lateral = (InOutLocation.X - Center.X) * Right.X + (InOutLocation.Y - Center.Y) * Right.Y;
	const float Limit = FMath::Max(0.f, Manager->GetRoadWidth() * 0.5f - RoadEdgeMargin);

	if (FMath::Abs(Lateral) > Limit)
	{
		const float Excess = Lateral - FMath::Sign(Lateral) * Limit;
		InOutLocation.X -= Right.X * Excess;
		InOutLocation.Y -= Right.Y * Excess;
	}
}

void AEnemyBase::FaceDirection(const FVector& Direction, float DeltaTime)
{
	if (TurnSpeed <= 0.f || Direction.IsNearlyZero())
	{
		return;
	}

	const FRotator Target(0.f, Direction.Rotation().Yaw, 0.f);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Target, DeltaTime, TurnSpeed));
}

void AEnemyBase::GetTravelAxes(FVector& OutForward, FVector& OutRight) const
{
	OutForward = FVector::ForwardVector;

	if (Manager)
	{
		FVector PlayerDirection = Manager->GetPlayerDirection();
		PlayerDirection.Z = 0.f;
		if (!PlayerDirection.IsNearlyZero())
		{
			OutForward = PlayerDirection.GetSafeNormal();
		}

		FVector Center;
		FVector RoadForward;
		if (Manager->GetRoadFrameAtLocation(GetActorLocation(), Center, RoadForward))
		{
			OutForward = RoadForward;
		}
	}

	OutRight = FVector::CrossProduct(FVector::UpVector, OutForward);
}

void AEnemyBase::UpdateContactDamage(float DeltaTime)
{
	ContactCooldown = FMath::Max(0.f, ContactCooldown - DeltaTime);

	if (ContactDamage <= 0.f || ContactCooldown > 0.f || !Manager)
	{
		return;
	}

	AHoverBall* Player = Manager->GetPlayer();
	if (!Player || Player->IsDead())
	{
		return;
	}

	const float Distance = FVector::Dist(GetActorLocation(), Player->GetActorLocation());
	if (Distance <= ContactRadius)
	{
		ApplyContactDamage(Player);
		ContactCooldown = ContactDamageInterval;
	}
}

void AEnemyBase::ApplyContactDamage(AHoverBall* Player)
{
	UGameplayStatics::ApplyDamage(Player, ContactDamage, nullptr, this, UDamageType::StaticClass());
}

float AEnemyBase::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (bDead || Applied <= 0.f)
	{
		return 0.f;
	}

	Health = FMath::Clamp(Health - Applied, 0.f, MaxHealth);
	OnEnemyHealthChanged.Broadcast(Health, MaxHealth);
	BP_OnDamaged(Applied);

	if (Health <= 0.f)
	{
		Die();
	}
	return Applied;
}

void AEnemyBase::Heal(float Amount)
{
	if (bDead || Amount <= 0.f)
	{
		return;
	}

	Health = FMath::Clamp(Health + Amount, 0.f, MaxHealth);
	OnEnemyHealthChanged.Broadcast(Health, MaxHealth);
}

void AEnemyBase::SetMaxHealth(float NewMaxHealth, bool bRefill)
{
	MaxHealth = FMath::Max(1.f, NewMaxHealth);
	Health = bRefill ? MaxHealth : FMath::Min(Health, MaxHealth);
	OnEnemyHealthChanged.Broadcast(Health, MaxHealth);
}

void AEnemyBase::SetExperienceValue(int32 NewValue)
{
	ExperienceValue = FMath::Max(0, NewValue);
}

void AEnemyBase::SetMoveSpeed(float NewSpeed)
{
	MoveSpeed = FMath::Max(0.f, NewSpeed);
}

void AEnemyBase::SetContactDamage(float NewDamage)
{
	ContactDamage = FMath::Max(0.f, NewDamage);
}

void AEnemyBase::Die()
{
	if (bDead)
	{
		return;
	}

	bDead = true;
	Health = 0.f;
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	OnEnemyDied.Broadcast(this, ExperienceValue);
	HandleDeath();
	BP_OnDeath();

	SetLifeSpan(FMath::Max(0.01f, DeathLifeSpan));
}

void AEnemyBase::HandleDeath()
{
}