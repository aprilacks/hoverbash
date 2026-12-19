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

	// Pivote de la cámara: posición y rotación absolutas, las actualizamos nosotros en el Tick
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
	// El brazo hereda el cabeceo del pivote: así la cámara puede seguir la pendiente del suelo
	SpringArm->bInheritPitch = true;
	SpringArm->bInheritRoll = false;
	// La cámara choca con el terreno y se acerca al jugador en vez de atravesarlo
	// La colisión del brazo de Unreal está desactivada a propósito: coloca la cámara de golpe en el punto de choque
	// (eso es un "teletransporte"). La colisión la hacemos nosotros en el Tick, con velocidad de cambio limitada.
	SpringArm->bDoCollisionTest = false;
	SpringArm->ProbeChannel = ECC_Camera;
	SpringArm->ProbeSize = CameraProbeSize;
	// Sin retraso de posición: su origen "cortaba" las crestas de las colinas y podía quedar dentro del terreno
	SpringArm->bEnableCameraLag = false;
	// Sin retraso de rotación del brazo: el giro se suaviza en el pivote (CameraYawSpeed), así el barrido
	// de colisión de la cámara comprueba exactamente el mismo camino que usa el brazo
	SpringArm->bEnableCameraRotationLag = false;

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

	WallEnergy = FMath::Clamp(StartingWallEnergy, 0.f, MaxWallEnergy);

	// Por si has cambiado estos valores en el Blueprint
	SpringArm->ProbeSize = CameraProbeSize;
	CameraPivotZ = GetActorLocation().Z + PivotHeight;
	CameraYaw = HeadingYaw;
	CameraPivot->SetWorldLocation(GetActorLocation() + FVector(0.f, 0.f, PivotHeight));
	CameraPitch = 0.f;
	CameraPivot->SetWorldRotation(FRotator(0.f, CameraYaw, 0.f));
	CameraDesiredLen = BaseArmLength;
	CameraAppliedLen = BaseArmLength;

	// Vida
	Health = MaxHealth;
	bDead = false;

	// Vueltas: cada una mide LapGrowth veces la anterior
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

// ---------------------------------------------------------------------
// Vida y vueltas
// ---------------------------------------------------------------------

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

	DashLeftAction = NewObject<UInputAction>(this, TEXT("IA_DashLeft"));
	DashLeftAction->ValueType = EInputActionValueType::Boolean;

	DashRightAction = NewObject<UInputAction>(this, TEXT("IA_DashRight"));
	DashRightAction->ValueType = EInputActionValueType::Boolean;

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

	// Dash lateral: clic izquierdo = izquierda, clic derecho = derecha
	InputContext->MapKey(DashLeftAction, EKeys::LeftMouseButton);
	InputContext->MapKey(DashRightAction, EKeys::RightMouseButton);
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

		EIC->BindAction(DashLeftAction, ETriggerEvent::Started, this, &AHoverBall::OnDashLeftPressed);
		EIC->BindAction(DashRightAction, ETriggerEvent::Started, this, &AHoverBall::OnDashRightPressed);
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
void AHoverBall::OnDashLeftPressed() { DashQueued = -1; }
void AHoverBall::OnDashRightPressed() { DashQueued = 1; }

// ---------------------------------------------------------------------
// Movimiento
// ---------------------------------------------------------------------

void AHoverBall::EndDrift()
{
	// El turbo del drift es opcional: ahora el drift da energía de pared
	if (bDriftGivesBoost && DriftCharge >= DriftChargeTime)
	{
		BoostTimeLeft = BoostDuration;
	}
	bDrifting = false;
	DriftCharge = 0.f;
}

// Busca la superficie sobre la que está la bola.
// 1) Rayo hacia abajo (suelo y pendientes suaves).
// 2) Solo con energía: seguir pegado a la pared por la que ya ibas, o buscar una cerca con un anillo de rayos.
bool AHoverBall::FindSurface(const FVector& Pos, float Radius, bool bAllowWall, FVector& OutNormal) const
{
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BallSurface), false, this);
	FHitResult Hit;

	// 1) Suelo directo
	if (World->LineTraceSingleByChannel(Hit, Pos, Pos - FVector(0.f, 0.f, Radius + GroundCheckExtra), ECC_Visibility, Params))
	{
		OutNormal = FVector(Hit.ImpactNormal);
		return true;
	}

	if (!bAllowWall)
	{
		return false;
	}

	const float Reach = Radius + WallProbeDistance;

	// 2) Si ya corríamos por una pared, seguimos buscando en la dirección contraria a su normal
	if (bWallRunning)
	{
		if (World->LineTraceSingleByChannel(Hit, Pos, Pos - SurfaceNormal * Reach, ECC_Visibility, Params))
		{
			OutNormal = FVector(Hit.ImpactNormal);
			return true;
		}
	}

	// 3) Anillo de rayos alrededor de la bola (ligeramente hacia abajo): nos quedamos con el más cercano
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

	// Muerto: se ignoran los controles y la tabla frena (el game over real se hará en OnDied)
	if (bDead)
	{
		SteerInput = 0.f;
		bDriftHeld = false;
		bJumpQueued = false;
		DashQueued = 0;
		bBrakeHeld = true;
	}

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

	// --- Vueltas: el avance solo cuenta hacia delante a lo largo del camino ---
	if (ARoadActor* RoadActorPtr = Road.Get())
	{
		const float Progress = RoadActorPtr->GetProgressAtLocation(Pos);
		// El límite superior evita saltos raros si el camino pasa cerca de sí mismo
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

	// --- Superficie: suelo o, si hay energía, también paredes ---
	const bool bCanWallRun = WallEnergy > 0.f;
	FVector N = FVector::UpVector;
	bool bGrounded = FindSurface(Pos, Radius, bCanWallRun, N);

	// Casi vertical: es un muro, no una superficie sobre la que correr
	if (bGrounded && N.Z < WallMinNormalZ)
	{
		bGrounded = false;
	}
	// Pared empinada sin energía: no cuenta como suelo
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

	// Corriendo por pared: gasta energía con el tiempo
	bWallRunning = bGrounded && N.Z < WalkableNormalZ;
	if (bWallRunning)
	{
		SurfaceNormal = N;
		WallEnergy = FMath::Max(0.f, WallEnergy - WallEnergyDrain * DeltaTime);
	}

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

	// --- Dash lateral ---
	DashCooldownLeft = FMath::Max(0.f, DashCooldownLeft - DeltaTime);
	if (DashQueued != 0)
	{
		if (bGrounded && DashCooldownLeft <= 0.f && DashTimeLeft <= 0.f)
		{
			DashSign = static_cast<float>(DashQueued);
			DashHorizDir = FRotator(0.f, HeadingYaw + 90.f, 0.f).Vector() * DashSign;
			DashTimeLeft = FMath::Max(DashDuration, 0.01f);
			DashCooldownLeft = DashCooldown;
		}
		DashQueued = 0;
	}

	FVector DashVel = FVector::ZeroVector;
	if (DashTimeLeft > 0.f)
	{
		const float Duration = FMath::Max(DashDuration, 0.01f);
		DashTimeLeft = FMath::Max(0.f, DashTimeLeft - DeltaTime);
		const float Alpha = 1.f - DashTimeLeft / Duration; // 0 -> 1

		// Giro visual: 0 -> 720 grados, con arranque y final suaves
		DashSpinAngle = DashSign * DashSpinDegrees * FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f);

		if (bGrounded)
		{
			// Lateral a la tabla, pegado a la superficie, y frenando hasta 0
			const FVector DashDir = FVector::VectorPlaneProject(DashHorizDir, N).GetSafeNormal();
			DashVel = DashDir * DashSpeed * (1.f - Alpha);
		}
	}
	else
	{
		DashSpinAngle = 0.f;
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

	// --- Drift (solo en el suelo): carga energía de pared ---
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

	// La cámara sigue el rumbo con suavizado (por el camino más corto, sin saltos de 360)
	CameraYaw = FMath::RInterpTo(FRotator(0.f, CameraYaw, 0.f), HeadingRot, DeltaTime, CameraYawSpeed).Yaw;

	// --- Inercia: la dirección de movimiento persigue al rumbo de la tabla ---
	if (MoveDir.IsNearlyZero())
	{
		MoveDir = Forward;
	}
	MoveDir = FMath::VInterpNormalRotationTo(MoveDir, Forward, DeltaTime, bDrifting ? DriftGrip : NormalGrip);
	MoveDir.Z = 0.f;
	MoveDir = MoveDir.GetSafeNormal();

	// Dirección de avance pegada a la superficie (sube y baja con las pendientes; en pared, también)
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
		// En el aire conservamos la velocidad horizontal que llevemos
		CurrentSpeed = Vel.Size2D();
	}

	// --- Aplicar movimiento a la bola ---
	if (bGrounded && !bJumpedThisFrame)
	{
		// Controlamos la velocidad tangente a la superficie; la componente normal la deja la física
		Sphere->SetPhysicsLinearVelocity(D * CurrentSpeed + VelN + DashVel);
		Sphere->AddForce(-N * (bWallRunning ? WallStickAccel : GroundStickAccel), NAME_None, true);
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

	// --- Pivote de la cámara: sigue a la bola en X/Y; la altura se suaviza para no temblar con los baches ---
	// Nunca baja de PivotMinHeight sobre el centro de la bola, así el pivote no se mete en el terreno.
	CameraPivotZ = FMath::FInterpTo(CameraPivotZ, Pos.Z + PivotHeight, DeltaTime, PivotZSpeed);
	CameraPivotZ = FMath::Max(CameraPivotZ, Pos.Z + PivotMinHeight);
	CameraPivot->SetWorldLocation(FVector(Pos.X, Pos.Y, CameraPivotZ));

	// Cabeceo: la cámara sigue la pendiente del suelo (suavizada). En una bajada el terreno de atrás sube más
	// rápido que el rayo de la cámara y chocaba con el suelo; así el rayo va paralelo al terreno.
	const float GroundPitch = bGrounded
		? FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(static_cast<float>(D.Z), -1.f, 1.f)))
		: 0.f;
	const float TargetCamPitch = FMath::Clamp(GroundPitch * CameraSlopeFollow, -CameraMaxSlopePitch, CameraMaxSlopePitch);
	CameraPitch = FMath::FInterpTo(CameraPitch, TargetCamPitch, DeltaTime, CameraPitchSpeed);
	CameraPivot->SetWorldRotation(FRotator(CameraPitch, CameraYaw, 0.f));

	// --- Cámara: longitud pedida (zoom del drift), limitada y suavizada por el terreno ---
	const float WantedArm = bDrifting ? DriftArmLength : BaseArmLength;
	CameraDesiredLen = FMath::FInterpTo(CameraDesiredLen, WantedArm, DeltaTime, CameraZoomSpeed);

	// Barrido desde el jugador hacia donde quedaría la cámara: ¿hasta dónde se puede alejar sin tocar terreno?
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
				// El barrido empieza dentro de algo: no hay un punto de choque fiable, así que no tocamos la
				// longitud (antes esto pegaba la cámara al jugador de golpe)
				bCamStartPenetrating = true;
				SafeLen = FMath::Min(CameraAppliedLen, CameraDesiredLen);
			}
			else
			{
				SafeLen = FMath::Max(CameraDesiredLen * CamHit.Time, FMath::Min(CameraMinArmLength, CameraDesiredLen));
			}
		}
	}

	// Velocidades constantes: se acerca rápido pero sin saltos, y se aleja despacio (evita el vaivén)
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
		// Zoom del drift hacia dentro, sin terreno de por medio
		CameraAppliedLen = FMath::FInterpTo(CameraAppliedLen, SafeLen, DeltaTime, CameraZoomSpeed);
	}
	SpringArm->TargetArmLength = CameraAppliedLen;

	// Depuración: distancia que debería tener la cámara frente a la que tiene de verdad el brazo de Unreal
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
				bWallRunning ? TEXT("PARED") : (bGrounded ? TEXT("SUELO") : TEXT("AIRE")),
				GetCurrentLap(), GetLapProgress01() * 100.f, GetCurrentLapLengthMeters(), GetDistanceMeters()));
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
	const FQuat Lean = FRotator(0.f, SmoothedYawOffset + DashSpinAngle, SmoothedBank).Quaternion();
	BoardMesh->SetWorldRotation(BoardTilt * Lean * BoardBaseRotation);

	LastVelocityZ = Vel.Z;
}