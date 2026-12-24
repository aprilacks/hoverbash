#include "HoverBall.h"
#include "Components/SphereComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "Math/RotationMatrix.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Engine/DamageEvents.h"
#include "Kismet/GameplayStatics.h"
#include "RoadActor.h"
#include "EngineUtils.h"
#include "Engine/Light.h"
#include "Engine/SkyLight.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Controller.h"
#include "EnemyBase.h"
#include "HoverBashGameManager.h"
#include "GameFramework/DamageType.h"

AHoverBall::AHoverBall()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Sphere"));
	SetRootComponent(Sphere);
	Sphere->InitSphereRadius(50.f);
	Sphere->SetCollisionProfileName(TEXT("PhysicsActor"));
	Sphere->SetSimulatePhysics(true);
	Sphere->SetEnableGravity(true);
	Sphere->SetLinearDamping(0.f);
	Sphere->SetAngularDamping(1.f);
	Sphere->SetMassOverrideInKg(NAME_None, 100.f, true);
	Sphere->BodyInstance.bUseCCD = true;

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(Sphere);
	VisualRoot->SetUsingAbsoluteRotation(true);

	BoardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardMesh"));
	BoardMesh->SetupAttachment(VisualRoot);
	BoardMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoardMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.f));
	BoardMesh->SetRelativeScale3D(FVector(1.5f, 0.6f, 0.08f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		BoardMesh->SetStaticMesh(CubeMesh.Object);
	}

	CameraPivot = CreateDefaultSubobject<USceneComponent>(TEXT("CameraPivot"));
	CameraPivot->SetupAttachment(Sphere);
	CameraPivot->SetUsingAbsoluteLocation(true);
	CameraPivot->SetUsingAbsoluteRotation(true);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(CameraPivot);
	SpringArm->TargetArmLength = 600.f;
	SpringArm->SocketOffset = FVector(0.f, 0.f, 150.f);
	SpringArm->SetRelativeRotation(FRotator(-15.f, 0.f, 0.f));
	SpringArm->bUsePawnControlRotation = false;

	SpringArm->bInheritPitch = true;
	SpringArm->bInheritRoll = false;

	SpringArm->bDoCollisionTest = false;
	SpringArm->ProbeChannel = ECC_Camera;
	SpringArm->ProbeSize = CameraProbeSize;

	SpringArm->bEnableCameraLag = false;

	SpringArm->bEnableCameraRotationLag = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
}

void AHoverBall::BeginPlay()
{
	Super::BeginPlay();

	HeadingYaw = GetActorRotation().Yaw;
	VisualRoot->SetWorldRotation(FRotator(0.f, HeadingYaw, 0.f));

	BoardBaseLocation = BoardMesh->GetRelativeLocation();
	BoardBaseRotation = BoardMesh->GetRelativeRotation().Quaternion();
	BoardTilt = FRotator(0.f, HeadingYaw, 0.f).Quaternion();

	UPhysicalMaterial* Mat = NewObject<UPhysicalMaterial>(this);
	Mat->Friction = 0.f;
	Mat->StaticFriction = 0.f;
	Mat->Restitution = 0.f;
	Mat->bOverrideFrictionCombineMode = true;
	Mat->FrictionCombineMode = EFrictionCombineMode::Min;
	Sphere->SetPhysMaterialOverride(Mat);
	BaseArmLength = SpringArm->TargetArmLength;

	WallEnergy = FMath::Clamp(StartingWallEnergy, 0.f, MaxWallEnergy);

	SpringArm->ProbeSize = CameraProbeSize;
	CameraPivotZ = GetActorLocation().Z + PivotHeight;
	CameraYaw = HeadingYaw;
	CameraWallShift = 0.f;
	CameraWallAlpha = 0.f;
	CameraPivot->SetWorldLocation(GetActorLocation() + FVector(0.f, 0.f, PivotHeight));
	CameraPitch = 0.f;
	CameraPivot->SetWorldRotation(FRotator(0.f, CameraYaw, 0.f));
	CameraDesiredLen = BaseArmLength;
	CameraAppliedLen = BaseArmLength;

	Health = MaxHealth;
	bDead = false;
	Level = 1;
	Experience = 0;
	DashHitEnemies.Reset();
	GameManager = AHoverBashGameManager::Get(this);

	CompletedLaps = 0;
	RaceProgressCm = 0.f;
	CurrentLapLength = LapBaseLength;
	LapStartCm = 0.f;
	LapEndCm = LapBaseLength;

	Road = Cast<ARoadActor>(UGameplayStatics::GetActorOfClass(this, ARoadActor::StaticClass()));
	if (!Road.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("HoverBall: no hay ningun RoadActor en el nivel, las vueltas no avanzaran."));
	}
}

float AHoverBall::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (bDead || Applied <= 0.f)
	{
		return 0.f;
	}

	Health = FMath::Clamp(Health - Applied, 0.f, MaxHealth);
	if (Health <= 0.f)
	{
		bDead = true;
		HandleDeath();
		OnDied();
	}
	return Applied;
}

void AHoverBall::Heal(float Amount)
{
	if (bDead)
	{
		return;
	}
	Health = FMath::Min(MaxHealth, Health + FMath::Max(Amount, 0.f));
}

void AHoverBall::SetMaxHealth(float NewMaxHealth, bool bKeepRatio)
{
	NewMaxHealth = FMath::Max(NewMaxHealth, 1.f);
	const float Ratio = MaxHealth > 0.f ? Health / MaxHealth : 1.f;
	MaxHealth = NewMaxHealth;
	Health = bKeepRatio ? MaxHealth * Ratio : FMath::Min(Health, MaxHealth);
}

float AHoverBall::GetLapProgress01() const
{
	if (CurrentLapLength <= 0.f)
	{
		return 0.f;
	}
	return FMath::Clamp((RaceProgressCm - LapStartCm) / CurrentLapLength, 0.f, 1.f);
}

void AHoverBall::BuildInputMapping()
{
	InputContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Ball"));

	SteerAction = NewObject<UInputAction>(this, TEXT("IA_Steer"));
	SteerAction->ValueType = EInputActionValueType::Axis1D;

	BrakeAction = NewObject<UInputAction>(this, TEXT("IA_Brake"));
	BrakeAction->ValueType = EInputActionValueType::Boolean;

	DriftAction = NewObject<UInputAction>(this, TEXT("IA_Drift"));
	DriftAction->ValueType = EInputActionValueType::Boolean;

	JumpAction = NewObject<UInputAction>(this, TEXT("IA_Jump"));
	JumpAction->ValueType = EInputActionValueType::Boolean;

	BoostAction = NewObject<UInputAction>(this, TEXT("IA_Boost"));
	BoostAction->ValueType = EInputActionValueType::Boolean;

	DashLeftAction = NewObject<UInputAction>(this, TEXT("IA_DashLeft"));
	DashLeftAction->ValueType = EInputActionValueType::Boolean;

	DashRightAction = NewObject<UInputAction>(this, TEXT("IA_DashRight"));
	DashRightAction->ValueType = EInputActionValueType::Boolean;

	RestartAction = NewObject<UInputAction>(this, TEXT("IA_Restart"));
	RestartAction->ValueType = EInputActionValueType::Boolean;

	InputContext->MapKey(SteerAction, EKeys::D);
	InputContext->MapKey(SteerAction, EKeys::Right);
	{
		FEnhancedActionKeyMapping& Left = InputContext->MapKey(SteerAction, EKeys::A);
		Left.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	}
	{
		FEnhancedActionKeyMapping& LeftArrow = InputContext->MapKey(SteerAction, EKeys::Left);
		LeftArrow.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	}
	{
		FEnhancedActionKeyMapping& Stick = InputContext->MapKey(SteerAction, EKeys::Gamepad_LeftX);
		Stick.Modifiers.Add(NewObject<UInputModifierDeadZone>(this));
	}

	const FKey PadJumpKey = bXboxButtonLayout ? EKeys::Gamepad_FaceButton_Right : EKeys::Gamepad_FaceButton_Bottom;
	const FKey PadBoostKey = bXboxButtonLayout ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Gamepad_FaceButton_Right;

	InputContext->MapKey(BrakeAction, EKeys::S);
	InputContext->MapKey(BrakeAction, EKeys::Down);
	InputContext->MapKey(BrakeAction, EKeys::Gamepad_FaceButton_Left);

	InputContext->MapKey(BoostAction, EKeys::W);
	InputContext->MapKey(BoostAction, EKeys::Up);
	InputContext->MapKey(BoostAction, PadBoostKey);

	InputContext->MapKey(DriftAction, EKeys::LeftShift);
	InputContext->MapKey(DriftAction, EKeys::Gamepad_RightShoulder);

	InputContext->MapKey(JumpAction, EKeys::SpaceBar);
	InputContext->MapKey(JumpAction, PadJumpKey);

	InputContext->MapKey(RestartAction, EKeys::R);
	InputContext->MapKey(RestartAction, EKeys::Gamepad_Special_Right);
	InputContext->MapKey(DashLeftAction, EKeys::LeftMouseButton);
	InputContext->MapKey(DashLeftAction, EKeys::Gamepad_LeftTriggerAxis);
	InputContext->MapKey(DashLeftAction, EKeys::Gamepad_LeftTrigger);
	InputContext->MapKey(DashRightAction, EKeys::RightMouseButton);
	InputContext->MapKey(DashRightAction, EKeys::Gamepad_RightTriggerAxis);
	InputContext->MapKey(DashRightAction, EKeys::Gamepad_RightTrigger);
}

void AHoverBall::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	BuildInputMapping();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LocalPlayer = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
				ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
			{
				Subsystem->AddMappingContext(InputContext, 0);
			}
		}
	}

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EIC->BindAction(SteerAction, ETriggerEvent::Triggered, this, &AHoverBall::OnSteer);
		EIC->BindAction(SteerAction, ETriggerEvent::Completed, this, &AHoverBall::OnSteerReleased);

		EIC->BindAction(BrakeAction, ETriggerEvent::Started, this, &AHoverBall::OnBrakePressed);
		EIC->BindAction(BrakeAction, ETriggerEvent::Completed, this, &AHoverBall::OnBrakeReleased);

		EIC->BindAction(DriftAction, ETriggerEvent::Started, this, &AHoverBall::OnDriftPressed);
		EIC->BindAction(DriftAction, ETriggerEvent::Completed, this, &AHoverBall::OnDriftReleased);

		EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &AHoverBall::OnJumpPressed);

		EIC->BindAction(BoostAction, ETriggerEvent::Started, this, &AHoverBall::OnBoostPressed);
		EIC->BindAction(BoostAction, ETriggerEvent::Completed, this, &AHoverBall::OnBoostReleased);

		EIC->BindAction(DashLeftAction, ETriggerEvent::Started, this, &AHoverBall::OnDashLeftPressed);
		EIC->BindAction(DashRightAction, ETriggerEvent::Started, this, &AHoverBall::OnDashRightPressed);
		EIC->BindAction(RestartAction, ETriggerEvent::Started, this, &AHoverBall::OnRestartPressed);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("HoverBall: el Input Component no es Enhanced. "
			"Revisa Project Settings > Engine > Input > Default Classes."));
	}
}

void AHoverBall::OnSteer(const FInputActionValue& Value) { SteerInput = Value.Get<float>(); }
void AHoverBall::OnSteerReleased() { SteerInput = 0.f; }
void AHoverBall::OnBrakePressed() { bBrakeHeld = true; }
void AHoverBall::OnBrakeReleased() { bBrakeHeld = false; }
void AHoverBall::OnDriftPressed() { bDriftHeld = true; }
void AHoverBall::OnDriftReleased() { bDriftHeld = false; }
void AHoverBall::OnJumpPressed() { bJumpQueued = true; }
void AHoverBall::OnBoostPressed() { bBoostHeld = true; }
void AHoverBall::OnBoostReleased() { bBoostHeld = false; }
void AHoverBall::OnDashLeftPressed() { DashQueued = -1; }
void AHoverBall::OnDashRightPressed() { DashQueued = 1; }

void AHoverBall::OnRestartPressed()
{
	if (!bDead)
	{
		return;
	}

	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void AHoverBall::EndDrift()
{
	if (bDriftGivesBoost && DriftCharge >= DriftChargeTime)
	{
		BoostTimeLeft = BoostDuration;
	}
	bDrifting = false;
	DriftCharge = 0.f;
}

bool AHoverBall::FindSurface(const FVector& Pos, float Radius, bool bAllowWall, FVector& OutNormal, float& OutGap) const
{
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BallSurface), false, this);
	FHitResult Hit;

	auto GapOf = [&Pos](const FHitResult& H) -> float
		{
			return static_cast<float>(FVector::DotProduct(Pos - FVector(H.ImpactPoint), FVector(H.ImpactNormal)));
		};

	if (World->LineTraceSingleByChannel(Hit, Pos, Pos - FVector(0.f, 0.f, Radius + GroundCheckExtra), ECC_Visibility, Params))
	{
		OutNormal = FVector(Hit.ImpactNormal);
		OutGap = GapOf(Hit);
		return true;
	}

	if (!bAllowWall)
	{
		return false;
	}

	const float Reach = Radius + WallProbeDistance;

	if (bWallRunning)
	{
		const float FollowReach = Radius + FMath::Max(WallProbeDistance, WallLockDistance);
		if (World->LineTraceSingleByChannel(Hit, Pos, Pos - SurfaceNormal * FollowReach, ECC_Visibility, Params))
		{
			OutNormal = FVector(Hit.ImpactNormal);
			OutGap = GapOf(Hit);
			return true;
		}
	}

	float BestDist = TNumericLimits<float>::Max();
	bool bFound = false;
	const int32 Count = FMath::Max(WallProbeCount, 4);
	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = 2.f * PI * static_cast<float>(i) / Count;
		const FVector Dir = FVector(FMath::Cos(Angle), FMath::Sin(Angle), -0.3f).GetSafeNormal();

		if (World->LineTraceSingleByChannel(Hit, Pos, Pos + Dir * Reach, ECC_Visibility, Params)
			&& Hit.Distance < BestDist)
		{
			BestDist = Hit.Distance;
			OutNormal = FVector(Hit.ImpactNormal);
			OutGap = GapOf(Hit);
			bFound = true;
		}
	}
	return bFound;
}

void AHoverBall::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsPlayerControlled())
	{
		return;
	}

	DeltaTime = FMath::Min(DeltaTime, 0.05f);

	if (bDead)
	{
		TickDead(DeltaTime);
		return;
	}

	const float Radius = Sphere->GetScaledSphereRadius();
	const FVector Pos = GetActorLocation();
	FVector Vel = Sphere->GetPhysicsLinearVelocity();

	if (bHasLastPos)
	{
		DistanceTravelledCm += FVector::Dist2D(Pos, LastPos);
	}
	LastPos = Pos;
	bHasLastPos = true;

	if (ARoadActor* RoadActorPtr = Road.Get())
	{
		const float Progress = RoadActorPtr->GetProgressAtLocation(Pos);

		if (Progress > RaceProgressCm && Progress < RaceProgressCm + 20000.f)
		{
			RaceProgressCm = Progress;
		}
		while (RaceProgressCm >= LapEndCm)
		{
			++CompletedLaps;
			LapStartCm = LapEndCm;
			CurrentLapLength *= LapGrowth;
			LapEndCm += CurrentLapLength;
			OnLapCompleted(CompletedLaps + 1);
		}
	}

	const bool bCanWallRun = WallEnergy > 0.f || bWallDescending || bWallRunning;
	FVector N = FVector::UpVector;
	float SurfaceGap = Radius;
	bool bGrounded = FindSurface(Pos, Radius, bCanWallRun, N, SurfaceGap);

	const bool bWasAttached = bWallRunning || bWallDescending;
	const float MinNormalZ = bWasAttached ? WallAttachedMinNormalZ : WallMinNormalZ;
	if (bGrounded && N.Z < MinNormalZ)
	{
		bGrounded = false;
	}

	if (bGrounded && N.Z < WalkableNormalZ && !bCanWallRun)
	{
		bGrounded = false;
	}

	if (JumpGraceTime > 0.f)
	{
		JumpGraceTime -= DeltaTime;
		bGrounded = false;
	}
	if (!bGrounded)
	{
		N = FVector::UpVector;
	}

	bWallRunning = bGrounded && N.Z < WalkableNormalZ;
	if (bWallRunning)
	{
		SurfaceNormal = N;
		if (!bWallDescending)
		{
			WallEnergy = FMath::Max(0.f, WallEnergy - WallEnergyDrain * DeltaTime);
			if (WallEnergy <= 0.f)
			{
				bWallDescending = true;
				WallDescentAlpha = 0.f;
			}
		}
	}
	else
	{
		bWallDescending = false;
		WallDescentAlpha = 0.f;
	}

	if (bGrounded && !bWasGrounded)
	{
		HoverVelocity = -FMath::Max(-LastVelocityZ, 0.f) * LandingImpact;
	}
	bWasGrounded = bGrounded;

	bool bJumpedThisFrame = false;
	if (bJumpQueued)
	{
		bJumpQueued = false;
		if (bGrounded)
		{
			Sphere->AddImpulse(N * JumpSpeed, NAME_None, true);
			JumpGraceTime = 0.2f;
			bJumpedThisFrame = true;
			bGrounded = false;
		}
	}

	DashCooldownLeft = FMath::Max(0.f, DashCooldownLeft - DeltaTime);
	bool bRedirectedInAir = false;

	if (DashQueued != 0 && !bJumpedThisFrame)
	{
		if (DashCooldownLeft <= 0.f && DashTimeLeft <= 0.f)
		{
			DashSign = static_cast<float>(DashQueued);
			DashHorizDir = FRotator(0.f, HeadingYaw + 90.f, 0.f).Vector() * DashSign;
			DashTimeLeft = FMath::Max(DashDuration, 0.01f);
			DashCooldownLeft = DashCooldown;
			DashHitEnemies.Reset();

			const FVector HeadFwd = FRotator(0.f, HeadingYaw, 0.f).Vector();
			const FVector HeadRight = FRotator(0.f, HeadingYaw + 90.f, 0.f).Vector();
			const float RedirectAmount = FMath::Clamp(DashRedirectAmount, 0.f, 1.f);
			auto RedirectSide = [&](const FVector& Horizontal) -> FVector
				{
					const float Fwd = static_cast<float>(FVector::DotProduct(Horizontal, HeadFwd));
					const float Side = static_cast<float>(FVector::DotProduct(Horizontal, HeadRight));
					const float NewSide = FMath::Lerp(Side, FMath::Abs(Side) * DashSign, RedirectAmount);
					return HeadFwd * Fwd + HeadRight * NewSide;
				};

			if (MoveDir.IsNearlyZero())
			{
				MoveDir = HeadFwd;
			}
			MoveDir = RedirectSide(MoveDir);
			MoveDir.Z = 0.f;
			MoveDir = MoveDir.GetSafeNormal();

			if (!bGrounded)
			{
				const FVector NewHorizontal = RedirectSide(FVector(Vel.X, Vel.Y, 0.f));
				Vel = FVector(NewHorizontal.X, NewHorizontal.Y, Vel.Z);
				bRedirectedInAir = true;
			}
		}
		DashQueued = 0;
	}

	FVector DashVel = FVector::ZeroVector;
	if (DashTimeLeft > 0.f)
	{
		const float Duration = FMath::Max(DashDuration, 0.01f);
		DashTimeLeft = FMath::Max(0.f, DashTimeLeft - DeltaTime);
		const float Alpha = 1.f - DashTimeLeft / Duration;

		DashSpinAngle = DashSign * DashSpinDegrees * FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f);

		ApplyDashHits();

		if (bGrounded)
		{
			const FVector DashDir = FVector::VectorPlaneProject(DashHorizDir, N).GetSafeNormal();
			DashVel = DashDir * DashSpeed * (1.f - Alpha);
		}
		else
		{
			DashVel = DashHorizDir * DashSpeed * AirDashSpeedScale * (1.f - Alpha);
		}
	}
	else
	{
		DashSpinAngle = 0.f;
	}

	const bool bBrake = bBrakeHeld;
	const bool bDriftKey = bDriftHeld;
	const float Steer = FMath::Clamp(SteerInput, -1.f, 1.f);

	const FVector VelN = N * FVector::DotProduct(Vel, N);
	const FVector VelT = Vel - VelN;
	if (bGrounded && VelT.Size() < CurrentSpeed * 0.6f)
	{
		CurrentSpeed = VelT.Size();
	}

	if (bDrifting && bWallRunning)
	{
		EndDrift();
	}
	if (!bDrifting && bDriftKey && bGrounded && !bWallRunning && Steer != 0.f && CurrentSpeed > DriftMinSpeed)
	{
		bDrifting = true;
		DriftDir = FMath::Sign(Steer);
		DriftCharge = 0.f;
	}
	if (bDrifting)
	{
		if (!bDriftKey || CurrentSpeed < DriftMinSpeed * 0.7f)
		{
			EndDrift();
		}
		else if (bGrounded)
		{
			DriftCharge += DeltaTime;
			WallEnergy = FMath::Min(MaxWallEnergy, WallEnergy + DriftEnergyGain * DeltaTime);
		}
	}

	if (BoostTimeLeft > 0.f)
	{
		BoostTimeLeft -= DeltaTime;
	}

	bBoostActive = bBoostHeld && bGrounded && !bBrake && !bDead && WallEnergy > 0.f;
	if (bBoostActive)
	{
		WallEnergy = FMath::Max(0.f, WallEnergy - BoostEnergyDrain * DeltaTime);
	}
	const bool bBoosting = BoostTimeLeft > 0.f || bBoostActive;

	const float SpeedAlpha = FMath::Clamp(CurrentSpeed / MaxSpeed, 0.f, 1.f);
	const float TurnScale = FMath::Lerp(1.f, HighSpeedTurnScale, SpeedAlpha)
		* FMath::Clamp(CurrentSpeed / 500.f, 0.f, 1.f);

	const float DriftBlend = FMath::Clamp(DriftDir * 0.7f + Steer * 0.3f, -1.f, 1.f);

	float YawRate = bDrifting
		? DriftBlend * DriftTurnRate * TurnScale
		: Steer * TurnRate * TurnScale;
	if (!bGrounded)
	{
		YawRate *= AirTurnScale;
	}

	HeadingYaw += YawRate * DeltaTime;
	const FRotator HeadingRot(0.f, HeadingYaw, 0.f);
	const FVector Forward = HeadingRot.Vector();
	VisualRoot->SetWorldRotation(HeadingRot);

	float WallShiftTarget = 0.f;
	float RoadYaw = HeadingYaw;
	bool bHaveRoadFrame = false;
	if (bWallRunning)
	{
		if (ARoadActor* RoadPtr = Road.Get())
		{
			FVector RoadCenter = FVector::ZeroVector;
			FVector RoadForward = FVector::ForwardVector;
			if (RoadPtr->GetRoadFrameAtLocation(Pos, RoadCenter, RoadForward))
			{
				bHaveRoadFrame = true;
				RoadYaw = RoadForward.Rotation().Yaw;
				CameraWallRight = FVector::CrossProduct(FVector::UpVector, RoadForward).GetSafeNormal();

				const float Lateral = static_cast<float>(FVector::DotProduct(Pos - RoadCenter, CameraWallRight));

				const float ForwardDist = FMath::Max(CameraAppliedLen, 100.f) * 0.9f;
				const float KeepOffCenter = ForwardDist * FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(CameraWallViewAngle, 5.f, 60.f)));
				const float ShiftMag = FMath::Min(FMath::Max(FMath::Abs(Lateral) - KeepOffCenter, 0.f), CameraWallMaxShift);
				WallShiftTarget = -FMath::Sign(Lateral) * ShiftMag;
			}
		}
	}
	CameraWallAlpha = FMath::FInterpTo(CameraWallAlpha, bHaveRoadFrame ? 1.f : 0.f, DeltaTime, CameraWallBlendSpeed);
	CameraWallShift = FMath::FInterpTo(CameraWallShift, WallShiftTarget, DeltaTime, CameraWallBlendSpeed);

	const float CameraYawTarget = HeadingYaw
		+ FMath::FindDeltaAngleDegrees(HeadingYaw, RoadYaw) * CameraWallAlpha * FMath::Clamp(CameraWallRoadAlign, 0.f, 1.f);
	CameraYaw = FMath::RInterpTo(FRotator(0.f, CameraYaw, 0.f), FRotator(0.f, CameraYawTarget, 0.f), DeltaTime, CameraYawSpeed).Yaw;

	if (MoveDir.IsNearlyZero())
	{
		MoveDir = Forward;
	}
	MoveDir = FMath::VInterpNormalRotationTo(MoveDir, Forward, DeltaTime, bDrifting ? DriftGrip : NormalGrip);
	MoveDir.Z = 0.f;
	MoveDir = MoveDir.GetSafeNormal();

	FVector D = bGrounded
		? FVector::VectorPlaneProject(MoveDir, N).GetSafeNormal()
		: MoveDir;

	if (bWallDescending)
	{
		WallDescentAlpha = FMath::Min(1.f, WallDescentAlpha + DeltaTime / FMath::Max(WallDescentBlendTime, 0.05f));
		const FVector DownDir = FVector::VectorPlaneProject(FVector(0.f, 0.f, -1.f), N).GetSafeNormal();
		if (!DownDir.IsNearlyZero() && !D.IsNearlyZero())
		{
			const float Blend = FMath::InterpEaseInOut(0.f, 1.f, WallDescentAlpha, 2.f);
			const float AngleToDown = FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(D, DownDir)), -1.f, 1.f));
			const float Side = FVector::DotProduct(N, FVector::CrossProduct(D, DownDir)) >= 0.f ? 1.f : -1.f;
			D = D.RotateAngleAxis(FMath::RadiansToDegrees(AngleToDown * Blend * Side), N).GetSafeNormal();
		}
	}

	if (bGrounded)
	{
		float TargetSpeed = MaxSpeed * (bDrifting ? DriftSpeedFactor : 1.f);
		if (bBoosting)
		{
			TargetSpeed = MaxSpeed + BoostSpeedBonus;
		}

		const float SlopeScale = bWallRunning ? WallSlopeEffectScale : 1.f;
		TargetSpeed = FMath::Max(TargetSpeed - D.Z * SlopeSpeedEffect * SlopeScale, 0.f);

		float Rate = Drag;
		if (bBrake)
		{
			TargetSpeed = 0.f;
			Rate = BrakeDeceleration;
		}
		else if (CurrentSpeed < TargetSpeed)
		{
			Rate = bBoosting ? Acceleration * 3.f : Acceleration;
		}
		CurrentSpeed = FMath::FInterpConstantTo(CurrentSpeed, TargetSpeed, DeltaTime, Rate);
	}
	else
	{
		CurrentSpeed = (Vel - DashAppliedVel).Size2D();
	}

	if (bGrounded && !bJumpedThisFrame)
	{
		FVector NormalVel = VelN;
		if (bWallRunning)
		{
			const float GapError = SurfaceGap - Radius;
			const float NormalSpeed = FMath::Clamp(-GapError * WallAttachGain, -WallAttachMaxSpeed, WallAttachMaxSpeed);
			NormalVel = N * NormalSpeed;
		}
		Sphere->SetPhysicsLinearVelocity(D * CurrentSpeed + NormalVel + DashVel);
		DashAppliedVel = DashVel;
		Sphere->AddForce(-N * (bWallRunning ? WallStickAccel : GroundStickAccel), NAME_None, true);
	}
	else if (!bGrounded)
	{
		const FVector Right = FRotator(0.f, HeadingYaw + 90.f, 0.f).Vector();
		Sphere->AddForce(Right * Steer * AirControlAccel, NAME_None, true);
		Sphere->AddForce(FVector(0.f, 0.f, GetWorld()->GetGravityZ() * ExtraGravityScale), NAME_None, true);

		if (!bJumpedThisFrame && (bRedirectedInAir || !DashVel.IsNearlyZero() || !DashAppliedVel.IsNearlyZero()))
		{
			Sphere->SetPhysicsLinearVelocity(Vel + DashVel - DashAppliedVel);
			DashAppliedVel = DashVel;
		}
	}
	Sphere->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);

	const float TurnInput = bDrifting ? DriftBlend : Steer;
	const float LeanSpeedScale = FMath::Clamp(CurrentSpeed / 800.f, 0.f, 1.f) * (bGrounded ? 1.f : 0.5f);
	const float TargetBank = TurnInput * (bDrifting ? DriftBankAngle : MaxBankAngle) * LeanSpeedScale;
	const float TargetYawOffset = bDrifting ? DriftDir * DriftVisualYaw : 0.f;
	SmoothedBank = FMath::FInterpTo(SmoothedBank, TargetBank, DeltaTime, LeanSpeed);
	SmoothedYawOffset = FMath::FInterpTo(SmoothedYawOffset, TargetYawOffset, DeltaTime, LeanSpeed);

	float TargetBoardPitch = 0.f;
	if (bBoostActive)
	{
		TargetBoardPitch = -BoostTiltAngle;
	}
	else if (bBrake && bGrounded)
	{
		TargetBoardPitch = BrakeTiltAngle * FMath::Clamp(CurrentSpeed / 800.f, 0.f, 1.f);
	}
	SmoothedBoardPitch = FMath::FInterpTo(SmoothedBoardPitch, TargetBoardPitch, DeltaTime, BoardPitchSpeed);

	UpdateHover(DeltaTime, bGrounded, N, Vel);

	const float TargetFOV = FMath::Lerp(90.f, 115.f, SpeedAlpha) + (bDrifting ? DriftFOVOffset : 0.f);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaTime, CameraZoomSpeed));

	CameraPivotZ = FMath::FInterpTo(CameraPivotZ, Pos.Z + PivotHeight, DeltaTime, PivotZSpeed);
	CameraPivotZ = FMath::Max(CameraPivotZ, Pos.Z + PivotMinHeight);

	const FVector WallCameraOffset = CameraWallRight * CameraWallShift;
	CameraPivot->SetWorldLocation(FVector(Pos.X + WallCameraOffset.X, Pos.Y + WallCameraOffset.Y, CameraPivotZ));

	const float GroundPitch = bGrounded
		? FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(static_cast<float>(D.Z), -1.f, 1.f)))
		: 0.f;
	const float TargetCamPitch = FMath::Clamp(GroundPitch * CameraSlopeFollow, -CameraMaxSlopePitch, CameraMaxSlopePitch);
	CameraPitch = FMath::FInterpTo(CameraPitch, TargetCamPitch, DeltaTime, CameraPitchSpeed);
	CameraPivot->SetWorldRotation(FRotator(CameraPitch, CameraYaw, 0.f));

	const float WantedArm = bDrifting ? DriftArmLength : BaseArmLength;
	CameraDesiredLen = FMath::FInterpTo(CameraDesiredLen, WantedArm, DeltaTime, CameraZoomSpeed);

	float SafeLen = CameraDesiredLen;
	FString CamBlockedBy = TEXT("-");
	bool bCamStartPenetrating = false;
	{
		const FQuat ArmQuat = SpringArm->GetComponentQuat();
		const FVector ArmOrigin = SpringArm->GetComponentLocation() + SpringArm->TargetOffset;
		const FVector ArmEnd = ArmOrigin - ArmQuat.GetForwardVector() * CameraDesiredLen
			+ ArmQuat.RotateVector(SpringArm->SocketOffset);

		FHitResult CamHit;
		FCollisionQueryParams CamParams(SCENE_QUERY_STAT(CameraProbe), false, this);
		if (GetWorld()->SweepSingleByChannel(CamHit, ArmOrigin, ArmEnd, FQuat::Identity, ECC_Camera,
			FCollisionShape::MakeSphere(CameraProbeSize + 10.f), CamParams))
		{
			CamBlockedBy = FString::Printf(TEXT("%s / %s"), *GetNameSafe(CamHit.GetActor()), *GetNameSafe(CamHit.GetComponent()));
			if (CamHit.bStartPenetrating)
			{
				bCamStartPenetrating = true;
				SafeLen = FMath::Min(CameraAppliedLen, CameraDesiredLen);
			}
			else
			{
				SafeLen = FMath::Max(CameraDesiredLen * CamHit.Time, FMath::Min(CameraMinArmLength, CameraDesiredLen));
			}
		}
	}

	const bool bCameraBlocked = SafeLen < CameraDesiredLen - 1.f;
	if (SafeLen > CameraAppliedLen)
	{
		CameraAppliedLen = FMath::FInterpConstantTo(CameraAppliedLen, SafeLen, DeltaTime, CameraOutRate);
	}
	else if (bCameraBlocked)
	{
		CameraAppliedLen = FMath::FInterpConstantTo(CameraAppliedLen, SafeLen, DeltaTime, CameraInRate);
	}
	else
	{
		CameraAppliedLen = FMath::FInterpTo(CameraAppliedLen, SafeLen, DeltaTime, CameraZoomSpeed);
	}
	SpringArm->TargetArmLength = CameraAppliedLen;

	if (bDebugCamera && GEngine)
	{
		const FVector PivotLoc = SpringArm->GetComponentLocation();
		const FQuat PivotQuat = SpringArm->GetComponentQuat();
		const FVector ExpectedCam = PivotLoc - PivotQuat.GetForwardVector() * CameraAppliedLen
			+ PivotQuat.RotateVector(SpringArm->SocketOffset);
		const float Expected = FVector::Dist(PivotLoc, ExpectedCam);
		const float Real = FVector::Dist(PivotLoc, SpringArm->GetSocketLocation(USpringArmComponent::SocketName));
		const bool bArmCut = Real < Expected - 20.f;

		GEngine->AddOnScreenDebugMessage(2, 0.f, bArmCut ? FColor::Red : FColor::Yellow,
			FString::Printf(TEXT("Camara  pedida %.0f  segura %.0f  aplicada %.0f  real %.0f  cabeceo %.0f  %s"),
				CameraDesiredLen, SafeLen, CameraAppliedLen, Real, CameraPitch,
				bArmCut ? TEXT("<< EL BRAZO LA RECORTA") : TEXT("ok")));
		GEngine->AddOnScreenDebugMessage(3, 0.f, FColor::Orange,
			FString::Printf(TEXT("Camara bloqueada por: %s %s"), *CamBlockedBy,
				bCamStartPenetrating ? TEXT("(empieza dentro, ignorado)") : TEXT("")));
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Cyan,
			FString::Printf(TEXT("Vel: %.0f  Vida: %.0f/%.0f  Energia: %.1f/%.1f  %s  Vuelta %d (%.0f%% de %.0f m)  Dist: %.0f m"),
				CurrentSpeed, Health, MaxHealth, WallEnergy, MaxWallEnergy,
				bBoostActive ? TEXT("BOOST") : (bWallDescending ? TEXT("BAJADA") : (bWallRunning ? TEXT("PARED") : (bGrounded ? TEXT("SUELO") : TEXT("AIRE")))),
				GetCurrentLap(), GetLapProgress01() * 100.f, GetCurrentLapLengthMeters(), GetDistanceMeters()));
	}
}

void AHoverBall::UpdateHover(float DeltaTime, bool bGrounded, const FVector& GroundNormal, const FVector& Vel)
{
	const float FallAlpha = bGrounded ? 0.f : FMath::Clamp(-Vel.Z / 2000.f, 0.f, 1.f);
	const float TargetDeviation = -FallDip * FallAlpha;

	const float Accel = (TargetDeviation - HoverDeviation) * HoverStiffness - HoverVelocity * HoverDamping;
	HoverVelocity += Accel * DeltaTime;
	HoverDeviation += HoverVelocity * DeltaTime;

	if (HoverDeviation < -MaxDip)
	{
		HoverDeviation = -MaxDip;
		HoverVelocity = FMath::Max(HoverVelocity, 0.f);
	}
	else if (HoverDeviation > MaxRise)
	{
		HoverDeviation = MaxRise;
		HoverVelocity = FMath::Min(HoverVelocity, 0.f);
	}

	BoardMesh->SetRelativeLocation(BoardBaseLocation + FVector(0.f, 0.f, HoverDeviation));

	FQuat TargetQuat;
	if (bGrounded)
	{
		TargetQuat = FRotationMatrix::MakeFromZX(GroundNormal, FRotator(0.f, HeadingYaw, 0.f).Vector()).ToQuat();
	}
	else
	{
		const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Vel.Z, FMath::Max(Vel.Size2D(), 1.f)));
		TargetQuat = FRotator(FMath::Clamp(Pitch, -45.f, 45.f), HeadingYaw, 0.f).Quaternion();
	}
	BoardTilt = FQuat::Slerp(BoardTilt, TargetQuat, FMath::Clamp(DeltaTime * TiltSpeed, 0.f, 1.f));
	const FQuat Lean = FRotator(0.f, SmoothedYawOffset + DashSpinAngle, SmoothedBank).Quaternion();

	const FQuat PitchLean = FRotator(SmoothedBoardPitch, 0.f, 0.f).Quaternion();
	BoardMesh->SetWorldRotation(BoardTilt * PitchLean * Lean * BoardBaseRotation);

	LastVelocityZ = Vel.Z;
}

void AHoverBall::ApplyDashHits()
{
	if (DashDamage <= 0.f)
	{
		return;
	}

	if (!GameManager.IsValid())
	{
		GameManager = AHoverBashGameManager::Get(this);
	}
	if (!GameManager.IsValid())
	{
		return;
	}

	const FVector Pos = GetActorLocation();
	const float RadiusSq = DashHitRadius * DashHitRadius;

	for (const TWeakObjectPtr<AEnemyBase>& WeakEnemy : GameManager->GetEnemies())
	{
		AEnemyBase* Enemy = WeakEnemy.Get();
		if (!Enemy || Enemy->IsDead() || DashHitEnemies.Contains(WeakEnemy))
		{
			continue;
		}

		if (FVector::DistSquared(Pos, Enemy->GetActorLocation()) <= RadiusSq)
		{
			DashHitEnemies.Add(WeakEnemy);
			UGameplayStatics::ApplyDamage(Enemy, DashDamage, GetController(), this, UDamageType::StaticClass());
		}
	}
}

int32 AHoverBall::GetExperienceToNextLevel() const
{
	const float Needed = static_cast<float>(ExperienceFirstLevel) * FMath::Pow(ExperienceGrowth, static_cast<float>(Level - 1));
	return FMath::Max(1, FMath::RoundToInt(Needed));
}

float AHoverBall::GetExperiencePercent() const
{
	return FMath::Clamp(static_cast<float>(Experience) / static_cast<float>(GetExperienceToNextLevel()), 0.f, 1.f);
}

void AHoverBall::AddExperience(int32 Amount)
{
	if (bDead || Amount <= 0)
	{
		return;
	}

	Experience += Amount;
	while (Experience >= GetExperienceToNextLevel())
	{
		Experience -= GetExperienceToNextLevel();
		++Level;
		OnLevelUp(Level);
	}
}

void AHoverBall::HandleDeath()
{
	const FVector DeathVelocity = Sphere->GetPhysicsLinearVelocity();

	SteerInput = 0.f;
	bDriftHeld = false;
	bBoostHeld = false;
	bBoostActive = false;
	bJumpQueued = false;
	bWallRunning = false;
	bWallDescending = false;
	DashQueued = 0;

	Sphere->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Sphere->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	Sphere->SetSimulatePhysics(false);
	Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BoardMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	BoardMesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	BoardMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BoardMesh->SetUseCCD(true);
	BoardMesh->SetEnableGravity(true);
	BoardMesh->SetSimulatePhysics(true);
	BoardMesh->SetPhysicsLinearVelocity(DeathVelocity * DeathBoardSpeedScale + FVector(0.f, 0.f, DeathBoardKick));
	BoardMesh->SetPhysicsAngularVelocityInDegrees(
		FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * DeathBoardSpin);

	HideWorldForDeath();
}

void AHoverBall::HideWorldForDeath()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Other = *It;
		if (Other == this || Other->IsA<ALight>() || Other->IsA<ASkyLight>() || Other->IsA<AController>()
			|| Other->IsA<APlayerCameraManager>() || Other->IsA<AHoverBashGameManager>())
		{
			continue;
		}

		Other->SetActorHiddenInGame(true);
		Other->ForEachComponent<USceneComponent>(false, [](USceneComponent* Component)
			{
				Component->SetVisibility(false, false);
			});
	}
}

void AHoverBall::TickDead(float DeltaTime)
{
	const FVector Target = BoardMesh->GetComponentLocation() + FVector(0.f, 0.f, PivotHeight);
	CameraPivot->SetWorldLocation(FMath::VInterpTo(CameraPivot->GetComponentLocation(), Target, DeltaTime, DeathCameraFollowSpeed));
}