#include "HoverRider.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

AHoverRider::AHoverRider()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessPlayer = EAutoReceiveInput::Player0;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->MaxAcceleration = 100000.f;
	Move->JumpZVelocity = 900.f;
	Move->GravityScale = 2.f;
	Move->AirControl = 0.2f;

	// Tabla provisional (un cubo achatado). Se sustituye por tu modelo en el Blueprint.
	BoardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BoardMesh"));
	BoardMesh->SetupAttachment(RootComponent);
	BoardMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoardMesh->SetRelativeLocation(FVector(0.f, 0.f, -80.f));
	BoardMesh->SetRelativeScale3D(FVector(1.5f, 0.6f, 0.08f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		BoardMesh->SetStaticMesh(CubeMesh.Object);
	}

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(RootComponent);
	SpringArm->TargetArmLength = 600.f;
	SpringArm->SocketOffset = FVector(0.f, 0.f, 150.f);
	SpringArm->SetRelativeRotation(FRotator(-15.f, 0.f, 0.f));
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bInheritPitch = false;
	SpringArm->bInheritRoll = false;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 8.f;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraRotationLagSpeed = 6.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
}

// ---------------------------------------------------------------------
// Enhanced Input
// ---------------------------------------------------------------------

void AHoverRider::BuildInputMapping()
{
	InputContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Rider"));

	SteerAction = NewObject<UInputAction>(this, TEXT("IA_Steer"));
	SteerAction->ValueType = EInputActionValueType::Axis1D;

	BrakeAction = NewObject<UInputAction>(this, TEXT("IA_Brake"));
	BrakeAction->ValueType = EInputActionValueType::Boolean;

	DriftAction = NewObject<UInputAction>(this, TEXT("IA_Drift"));
	DriftAction->ValueType = EInputActionValueType::Boolean;

	JumpAction = NewObject<UInputAction>(this, TEXT("IA_Jump"));
	JumpAction->ValueType = EInputActionValueType::Boolean;

	// Giro: D / flecha derecha = +1, A / flecha izquierda = -1, stick izquierdo del mando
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

	// Frenar
	InputContext->MapKey(BrakeAction, EKeys::S);
	InputContext->MapKey(BrakeAction, EKeys::Down);
	InputContext->MapKey(BrakeAction, EKeys::Gamepad_LeftTriggerAxis);

	// Derrapar
	InputContext->MapKey(DriftAction, EKeys::LeftShift);
	InputContext->MapKey(DriftAction, EKeys::Gamepad_RightShoulder);

	// Saltar
	InputContext->MapKey(JumpAction, EKeys::SpaceBar);
	InputContext->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
}

void AHoverRider::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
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
		EIC->BindAction(SteerAction, ETriggerEvent::Triggered, this, &AHoverRider::OnSteer);
		EIC->BindAction(SteerAction, ETriggerEvent::Completed, this, &AHoverRider::OnSteerReleased);

		EIC->BindAction(BrakeAction, ETriggerEvent::Started, this, &AHoverRider::OnBrakePressed);
		EIC->BindAction(BrakeAction, ETriggerEvent::Completed, this, &AHoverRider::OnBrakeReleased);

		EIC->BindAction(DriftAction, ETriggerEvent::Started, this, &AHoverRider::OnDriftPressed);
		EIC->BindAction(DriftAction, ETriggerEvent::Completed, this, &AHoverRider::OnDriftReleased);

		EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &AHoverRider::OnJumpPressed);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("HoverRider: el Input Component no es Enhanced. "
			"Revisa Project Settings > Engine > Input > Default Classes."));
	}
}

void AHoverRider::OnSteer(const FInputActionValue& Value) { SteerInput = Value.Get<float>(); }
void AHoverRider::OnSteerReleased() { SteerInput = 0.f; }
void AHoverRider::OnBrakePressed() { bBrakeHeld = true; }
void AHoverRider::OnBrakeReleased() { bBrakeHeld = false; }
void AHoverRider::OnDriftPressed() { bDriftHeld = true; }
void AHoverRider::OnDriftReleased() { bDriftHeld = false; }
void AHoverRider::OnJumpPressed() { Jump(); }

// ---------------------------------------------------------------------
// Movimiento
// ---------------------------------------------------------------------

void AHoverRider::EndDrift()
{
	if (DriftCharge >= DriftChargeTime)
	{
		BoostTimeLeft = BoostDuration;
	}
	bDrifting = false;
	DriftCharge = 0.f;
}

void AHoverRider::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsPlayerControlled())
	{
		return;
	}

	UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bGrounded = Move->IsMovingOnGround();

	const bool bBrake = bBrakeHeld;
	const bool bDriftKey = bDriftHeld;
	const float Steer = FMath::Clamp(SteerInput, -1.f, 1.f);

	// Si chocamos contra algo, la velocidad real baja: la igualamos
	const float ActualSpeed = Move->Velocity.Size2D();
	if (bGrounded && ActualSpeed < CurrentSpeed * 0.6f)
	{
		CurrentSpeed = ActualSpeed;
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

	// --- Velocidad ---
	float TargetSpeed = MaxSpeed * (bDrifting ? DriftSpeedFactor : 1.f);
	if (bBoosting)
	{
		TargetSpeed = MaxSpeed + BoostSpeedBonus;
	}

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

	// --- Giro (más lento a más velocidad, y nulo casi parado) ---
	const float SpeedAlpha = FMath::Clamp(CurrentSpeed / MaxSpeed, 0.f, 1.f);
	const float TurnScale = FMath::Lerp(1.f, HighSpeedTurnScale, SpeedAlpha)
		* FMath::Clamp(CurrentSpeed / 500.f, 0.f, 1.f);

	const float YawRate = bDrifting
		? (DriftDir * 0.6f + Steer * 0.4f) * DriftTurnRate * TurnScale
		: Steer * TurnRate * TurnScale;

	AddActorWorldRotation(FRotator(0.f, YawRate * DeltaTime, 0.f));

	// --- Inercia: la dirección de movimiento persigue a la de la tabla ---
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	if (MoveDir.IsNearlyZero())
	{
		MoveDir = Forward;
	}
	const float Grip = bDrifting ? DriftGrip : NormalGrip;
	MoveDir = FMath::VInterpNormalRotationTo(MoveDir, Forward, DeltaTime, Grip);
	MoveDir.Z = 0.f;
	MoveDir = MoveDir.GetSafeNormal();

	// --- Aplicar movimiento ---
	Move->MaxWalkSpeed = FMath::Max(CurrentSpeed, 1.f);
	AddMovementInput(MoveDir, 1.f);
	if (bGrounded)
	{
		Move->Velocity.X = MoveDir.X * CurrentSpeed;
		Move->Velocity.Y = MoveDir.Y * CurrentSpeed;
	}

	// --- Cámara: más FOV con más velocidad ---
	const float TargetFOV = FMath::Lerp(90.f, 115.f, SpeedAlpha);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaTime, 4.f));

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::Cyan,
			FString::Printf(TEXT("Speed: %.0f  Drift: %.1f/%.1f  Boost: %.1f"),
				CurrentSpeed, DriftCharge, DriftChargeTime, FMath::Max(BoostTimeLeft, 0.f)));
	}
}