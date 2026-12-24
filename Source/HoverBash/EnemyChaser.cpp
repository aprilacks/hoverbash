#include "EnemyChaser.h"
#include "HoverBashGameManager.h"
#include "Components/StaticMeshComponent.h"

AEnemyChaser::AEnemyChaser()
{
	MaxHealth = 1.f;
	ExperienceValue = 1;
	MoveSpeed = 2500.f;
	ContactDamage = 1.f;
	ContactDamageInterval = 0.5f;
	ContactRadius = 220.f;
	bFollowRoad = false;
	TurnSpeed = 10.f;

	EnemyMesh->SetRelativeScale3D(FVector(0.8f));
}

void AEnemyChaser::UpdateMovement(float DeltaTime)
{
	if (!Manager || !Manager->HasPlayer())
	{
		return;
	}

	const float Distance = FVector::Dist(GetActorLocation(), Manager->GetPlayerLocation());

	if (!bAttached && Distance <= AttachDistance)
	{
		const float Angle = FMath::FRandRange(0.f, 6.2831853f);
		AttachOffset = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * AttachRadius;
		bAttached = true;
		bFallingBack = false;
	}
	else if (bAttached && Distance > DetachDistance)
	{
		bAttached = false;
	}

	if (bAttached)
	{
		FollowPlayerAttached(DeltaTime);
	}
	else
	{
		ChasePlayer(DeltaTime);
	}
}

void AEnemyChaser::ChasePlayer(float DeltaTime)
{
	const FVector Location = GetActorLocation();
	const FVector PlayerLocation = Manager->GetPlayerLocation();
	const FVector PlayerVelocity = Manager->GetPlayerVelocity();
	const FVector PlayerPlanar(PlayerVelocity.X, PlayerVelocity.Y, 0.f);

	const float Ahead = GetDistanceAheadOfPlayer();
	if (!bFallingBack && Ahead > OvertakeTolerance)
	{
		bFallingBack = true;
	}
	else if (bFallingBack && Ahead < -FallBackResumeDistance)
	{
		bFallingBack = false;
	}

	FVector Velocity;
	FVector FaceDir;

	if (bFallingBack)
	{
		FVector Forward;
		FVector Right;
		GetTravelAxes(Forward, Right);

		const float LateralError = static_cast<float>(FVector::DotProduct(PlayerLocation - Location, Right));
		const float LateralSpeed = FMath::Clamp(LateralError * ClosingGain, -MoveSpeed, MoveSpeed);
		Velocity = PlayerPlanar - Forward * FallBackSpeed + Right * LateralSpeed;
		FaceDir = Forward;
	}
	else
	{
		const FVector Aim = Manager->PredictPlayerLocation(LeadTime);
		FVector ToAim = Aim - Location;
		ToAim.Z = 0.f;
		const float AimDistance = ToAim.Size();
		const FVector Direction = AimDistance > KINDA_SMALL_NUMBER ? ToAim / AimDistance : FVector::ZeroVector;

		const float ClosingSpeed = FMath::Min(MoveSpeed, AimDistance * ClosingGain);
		Velocity = PlayerPlanar + Direction * ClosingSpeed;
		FaceDir = Direction;
	}

	Velocity = Velocity.GetClampedToMaxSize(MaxChaseSpeed);

	FVector NewLocation = Location + Velocity * DeltaTime;
	KeepOnRoad(NewLocation);
	SetActorLocation(NewLocation);

	if (bSnapToGround)
	{
		SnapToGround(DeltaTime);
	}

	FaceDirection(FaceDir, DeltaTime);
}

void AEnemyChaser::FollowPlayerAttached(float DeltaTime)
{
	const FVector PlayerLocation = Manager->GetPlayerLocation();
	const FVector PlayerVelocity = Manager->GetPlayerVelocity();

	FVector NewLocation = GetActorLocation() + PlayerVelocity * DeltaTime;
	NewLocation = FMath::VInterpTo(NewLocation, PlayerLocation + AttachOffset, DeltaTime, AttachFollowSpeed);
	SetActorLocation(NewLocation);

	FaceDirection(FVector(PlayerVelocity.X, PlayerVelocity.Y, 0.f).GetSafeNormal(), DeltaTime);
}