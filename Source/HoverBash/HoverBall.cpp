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

AHoverBall::AHoverBall()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	// Cuerpo físico: la bola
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

	// Raíz visual: rotación absoluta, para que no ruede con la bola
	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(Sphere);
	VisualRoot->SetUsingAbsoluteRotation(true);

	// Tabla provisional (cubo achatado). Se cambia por tu modelo en el Blueprint.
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

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(VisualRoot);
	SpringArm->TargetArmLength = 600.f;
	SpringArm->SocketOffset = FVector(0.f, 0.f, 150.f);
	SpringArm->SetRelativeRotation(FRotator(-15.f, 0.f, 0.f));
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bInheritPitch = false;
	SpringArm->bInheritRoll = false;
	SpringArm->bDoCollisionTest = false;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 8.f;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraRotationLagSpeed = 6.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
}

void AHoverBall::BeginPlay()
{
	Super::BeginPlay();

	HeadingYaw = GetActorRotation().Yaw;
	VisualRoot->SetWorldRotation(FRotator(0.f, HeadingYaw, 0.f));

	// Respeta la posición/rotación que le hayas puesto a la tabla en el Blueprint
	BoardBaseLocation = BoardMesh->GetRelativeLocation();
	BoardBaseRotation = BoardMesh->GetRelativeRotation().Quaternion();
	BoardTilt = FRotator(0.f, HeadingYaw, 0.f).Quaternion();

	// Bola sin fricción: la velocidad la controlamos nosotros
	UPhysicalMaterial* Mat = NewObject<UPhysicalMaterial>(this);
	Mat->Friction = 0.f;
	Mat->StaticFriction = 0.f;
	Mat->Restitution = 0.f;
	Mat->bOverrideFrictionCombineMode = true;
	Mat->FrictionCombineMode = EFrictionCombineMode::Min;
	Sphere->SetPhysMaterialOverride(Mat);
	BaseArmLength = SpringArm->TargetArmLength;
}

// ---------------------------------------------------------------------
// Enhanced Input
// ---------------------------------------------------------------------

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

	InputContext->MapKey(BrakeAction, EKeys::S);
	InputContext->MapKey(BrakeAction, EKeys::Down);
	InputContext->MapKey(BrakeAction, EKeys::Gamepad_LeftTriggerAxis);

	InputContext->MapKey(DriftAction, EKeys::LeftShift);
	InputContext->MapKey(DriftAction, EKeys::Gamepad_RightShoulder);

	InputContext->MapKey(JumpAction, EKeys::SpaceBar);
	InputContext->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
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

// ---------------------------------------------------------------------
// Movimiento
// ---------------------------------------------------------------------

void AHoverBall::EndDrift()
{
	if (DriftCharge >= DriftChargeTime)
	{
		BoostTimeLeft = BoostDuration;
	}
	bDrifting = false;
	DriftCharge = 0.f;
}

void AHoverBall::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsPlayerControlled())
	{
		return;
	}

	DeltaTime = FMath::Min(DeltaTime, 0.05f);

	const float Radius = Sphere->GetScaledSphereRadius();
	const FVector Pos = GetActorLocation();
	const FVector Vel = Sphere->GetPhysicsLinearVelocity();

	// --- Distancia recorrida ---
	if (bHasLastPos)
	{
		DistanceTravelledCm += FVector::Dist2D(Pos, LastPos);
	}
	LastPos = Pos;
	bHasLastPos = true;

	// --- Suelo: rayo hacia abajo desde el centro de la bola ---
	FHitResult GroundHit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BallGround), false, this);
	bool bGrounded = GetWorld()->LineTraceSingleByChannel(
		GroundHit, Pos, Pos - FVector(0.f, 0.f, Radius + GroundCheckExtra), ECC_Visibility, Params);

	if (JumpGraceTime > 0.f)
	{
		JumpGraceTime -= DeltaTime;
		bGrounded = false;
	}
	const FVector N = bGrounded ? FVector(GroundHit.ImpactNormal) : FVector::UpVector;

	// Aterrizaje: la tabla se hunde según la velocidad de caída
	if (bGrounded && !bWasGrounded)
	{
		HoverVelocity = -FMath::Max(-LastVelocityZ, 0.f) * LandingImpact;
	}
	bWasGrounded = bGrounded;

	// --- Salto ---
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

	const bool bBrake = bBrakeHeld;
	const bool bDriftKey = bDriftHeld;
	const float Steer = FMath::Clamp(SteerInput, -1.f, 1.f);

	// Si chocamos contra algo, la velocidad real baja: la igualamos
	const FVector VelN = N * FVector::DotProduct(Vel, N);
	const FVector VelT = Vel - VelN;
	if (bGrounded && VelT.Size() < CurrentSpeed * 0.6f)
	{
		CurrentSpeed = VelT.Size();
	}

	// --- Drift ---
	if (!bDrifting && bDriftKey && bGrounded && Steer != 0.f && CurrentSpeed > DriftMinSpeed)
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
		}
	}

	if (BoostTimeLeft > 0.f)
	{
		BoostTimeLeft -= DeltaTime;
	}
	const bool bBoosting = BoostTimeLeft > 0.f;

	// --- Turn: while drifting it turns hard towards the drift side; steering only fine-tunes it ---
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

	// --- Inercia: la dirección de movimiento persigue al rumbo de la tabla ---
	if (MoveDir.IsNearlyZero())
	{
		MoveDir = Forward;
	}
	MoveDir = FMath::VInterpNormalRotationTo(MoveDir, Forward, DeltaTime, bDrifting ? DriftGrip : NormalGrip);
	MoveDir.Z = 0.f;
	MoveDir = MoveDir.GetSafeNormal();

	// Dirección de avance pegada a la superficie (sube y baja con las pendientes)
	const FVector D = bGrounded
		? FVector::VectorPlaneProject(MoveDir, N).GetSafeNormal()
		: MoveDir;

	// --- Velocidad ---
	if (bGrounded)
	{
		float TargetSpeed = MaxSpeed * (bDrifting ? DriftSpeedFactor : 1.f);
		if (bBoosting)
		{
			TargetSpeed = MaxSpeed + BoostSpeedBonus;
		}
		// Cuesta arriba (D.Z > 0) baja la velocidad objetivo; cuesta abajo, sube
		TargetSpeed = FMath::Max(TargetSpeed - D.Z * SlopeSpeedEffect, 0.f);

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
		// En el aire conservamos la velocidad horizontal que llevemos
		CurrentSpeed = Vel.Size2D();
	}

	// --- Aplicar movimiento a la bola ---
	if (bGrounded && !bJumpedThisFrame)
	{
		// Controlamos la velocidad tangente al suelo; la componente normal la deja la física
		Sphere->SetPhysicsLinearVelocity(D * CurrentSpeed + VelN);
		Sphere->AddForce(-N * GroundStickAccel, NAME_None, true);
	}
	else if (!bGrounded)
	{
		const FVector Right = FRotator(0.f, HeadingYaw + 90.f, 0.f).Vector();
		Sphere->AddForce(Right * Steer * AirControlAccel, NAME_None, true);
		Sphere->AddForce(FVector(0.f, 0.f, GetWorld()->GetGravityZ() * ExtraGravityScale), NAME_None, true);
	}
	Sphere->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);

	// --- Board lean and visual yaw ---
	const float TurnInput = bDrifting ? DriftBlend : Steer;
	const float LeanSpeedScale = FMath::Clamp(CurrentSpeed / 800.f, 0.f, 1.f) * (bGrounded ? 1.f : 0.5f);
	const float TargetBank = TurnInput * (bDrifting ? DriftBankAngle : MaxBankAngle) * LeanSpeedScale;
	const float TargetYawOffset = bDrifting ? DriftDir * DriftVisualYaw : 0.f;
	SmoothedBank = FMath::FInterpTo(SmoothedBank, TargetBank, DeltaTime, LeanSpeed);
	SmoothedYawOffset = FMath::FInterpTo(SmoothedYawOffset, TargetYawOffset, DeltaTime, LeanSpeed);

	// --- Visual y cámara ---
	UpdateHover(DeltaTime, bGrounded, N, Vel);

	const float TargetFOV = FMath::Lerp(90.f, 115.f, SpeedAlpha) + (bDrifting ? DriftFOVOffset : 0.f);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaTime, CameraZoomSpeed));

	const float TargetArm = bDrifting ? DriftArmLength : BaseArmLength;
	SpringArm->TargetArmLength = FMath::FInterpTo(SpringArm->TargetArmLength, TargetArm, DeltaTime, CameraZoomSpeed);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Cyan,
			FString::Printf(TEXT("Speed: %.0f  Drift: %.1f/%.1f  Boost: %.1f  %s  Dist: %.0f m"),
				CurrentSpeed, DriftCharge, DriftChargeTime, FMath::Max(BoostTimeLeft, 0.f),
				bGrounded ? TEXT("SUELO") : TEXT("AIRE"), GetDistanceMeters()));
	}
}

void AHoverBall::UpdateHover(float DeltaTime, bool bGrounded, const FVector& GroundNormal, const FVector& Vel)
{
	// Muelle vertical: vuelve a su altura normal; en el aire baja un poco si cae rápido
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

	// Inclinación: en tierra sigue al suelo; en el aire, la trayectoria (morro arriba/abajo)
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
	const FQuat Lean = FRotator(0.f, SmoothedYawOffset, SmoothedBank).Quaternion();
	BoardMesh->SetWorldRotation(BoardTilt * Lean * BoardBaseRotation);

	LastVelocityZ = Vel.Z;
}