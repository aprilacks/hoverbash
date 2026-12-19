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
struct FInputActionValue;

UCLASS()
class HOVERBASH_API AHoverBall : public APawn
{
	GENERATED_BODY()

public:
	AHoverBall();
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// Sistema de daño estándar de Unreal: UGameplayStatics::ApplyDamage(Jugador, ...)
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
		class AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Rider|Progress")
	float GetDistanceMeters() const { return DistanceTravelledCm / 100.f; }

	// --- Energía de pared (para la UI) ---
	UFUNCTION(BlueprintPure, Category = "Rider|Wall")
	float GetWallEnergy() const { return WallEnergy; }

	UFUNCTION(BlueprintPure, Category = "Rider|Wall")
	float GetWallEnergyPercent() const { return MaxWallEnergy > 0.f ? WallEnergy / MaxWallEnergy : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Rider|Wall")
	bool IsWallRunning() const { return bWallRunning; }

	// --- Vida (para la UI y para los items) ---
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

	// Cambia la vida máxima (por ejemplo, desde un item). Con bKeepRatio mantiene el % de vida actual.
	UFUNCTION(BlueprintCallable, Category = "Rider|Stats")
	void SetMaxHealth(float NewMaxHealth, bool bKeepRatio);

	// Se llama una sola vez cuando la vida llega a 0 (aquí irá el game over)
	UFUNCTION(BlueprintImplementableEvent, Category = "Rider|Stats")
	void OnDied();

	// --- Vueltas (para la UI) ---
	// Vuelta actual, empezando en 1
	UFUNCTION(BlueprintPure, Category = "Rider|Laps")
	int32 GetCurrentLap() const { return CompletedLaps + 1; }

	// Avance dentro de la vuelta actual, de 0 a 1
	UFUNCTION(BlueprintPure, Category = "Rider|Laps")
	float GetLapProgress01() const;

	// Longitud de la vuelta actual en metros
	UFUNCTION(BlueprintPure, Category = "Rider|Laps")
	float GetCurrentLapLengthMeters() const { return CurrentLapLength / 100.f; }

	// Se llama al completar una vuelta. NewLapNumber es la vuelta que empieza ahora.
	UFUNCTION(BlueprintImplementableEvent, Category = "Rider|Laps")
	void OnLapCompleted(int32 NewLapNumber);

protected:
	virtual void BeginPlay() override;

	// Cuerpo físico
	UPROPERTY(VisibleAnywhere)
	USphereComponent* Sphere;

	// Raíz visual: sigue a la bola pero solo gira con el rumbo (no rueda)
	UPROPERTY(VisibleAnywhere)
	USceneComponent* VisualRoot;

	// Punto del que cuelga la cámara: sigue a la bola pero con la altura suavizada y siempre por encima del suelo
	UPROPERTY(VisibleAnywhere)
	USceneComponent* CameraPivot;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* BoardMesh;

	UPROPERTY(VisibleAnywhere)
	USpringArmComponent* SpringArm;

	UPROPERTY(VisibleAnywhere)
	UCameraComponent* Camera;

	// --- Estadísticas ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rider|Stats", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Stats")
	float Health = 100.f;

	// --- Vueltas ---
	// Longitud de la primera vuelta, en cm de camino recorrido (120000 = 1,2 km)
	UPROPERTY(EditAnywhere, Category = "Rider|Laps", meta = (ClampMin = "100.0"))
	float LapBaseLength = 120000.f;

	// Cada vuelta mide esto multiplicado por la anterior (1.3 = un 30% más larga cada vez)
	UPROPERTY(EditAnywhere, Category = "Rider|Laps", meta = (ClampMin = "1.0"))
	float LapGrowth = 1.3f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Laps")
	int32 CompletedLaps = 0;

	// Mayor avance (cm) alcanzado a lo largo del camino. Ir hacia atrás no resta.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Laps")
	float RaceProgressCm = 0.f;

	// --- Velocidad ---
	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float MaxSpeed = 3000.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float Acceleration = 900.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float BrakeDeceleration = 2500.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float Drag = 400.f;

	// Cuánto cambia la velocidad objetivo por pendiente (cuesta arriba frena, abajo acelera)
	UPROPERTY(EditAnywhere, Category = "Rider|Speed")
	float SlopeSpeedEffect = 3000.f;

	// --- Giro ---
	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float TurnRate = 90.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float HighSpeedTurnScale = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float NormalGrip = 360.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Turn")
	float AirTurnScale = 0.5f;

	// --- Drift y turbo ---
	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftMinSpeed = 1200.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftTurnRate = 140.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftGrip = 70.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftSpeedFactor = 0.85f;

	// Solo se usa si bDriftGivesBoost está activado
	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float DriftChargeTime = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float BoostSpeedBonus = 1500.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	float BoostDuration = 1.5f;

	// Si está desactivado, el drift ya NO da turbo al soltarlo (solo da energía de pared)
	UPROPERTY(EditAnywhere, Category = "Rider|Drift")
	bool bDriftGivesBoost = false;

	// --- Energía y wallrun ---
	// Energía máxima, medida en segundos de wallrun
	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float MaxWallEnergy = 5.f;

	// Energía con la que empiezas (útil para probar sin tener que driftear)
	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float StartingWallEnergy = 3.f;

	// Energía que se gana por segundo mientras driftas en el suelo
	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float DriftEnergyGain = 1.f;

	// Energía que se gasta por segundo mientras corres por una pared
	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallEnergyDrain = 1.f;

	// Una superficie con normal.Z por debajo de esto cuenta como "pared" (0.7 = unos 45 grados)
	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WalkableNormalZ = 0.7f;

	// Por debajo de esto es un muro casi vertical: no se puede pisar ni con energía
	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallMinNormalZ = 0.15f;

	// Distancia extra (cm) a la que se detecta una pared cercana
	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallProbeDistance = 60.f;

	// Cuántos rayos alrededor de la bola buscan paredes
	UPROPERTY(EditAnywhere, Category = "Rider|Wall", meta = (ClampMin = "4", ClampMax = "16"))
	int32 WallProbeCount = 8;

	// Fuerza que pega la bola a la pared (mayor que en el suelo)
	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallStickAccel = 1500.f;

	// Cuánto afecta la pendiente a la velocidad en pared (1 = igual que en el suelo)
	UPROPERTY(EditAnywhere, Category = "Rider|Wall")
	float WallSlopeEffectScale = 0.5f;

	// --- Dash lateral (clic izquierdo / derecho) ---
	// Velocidad lateral inicial (decae hasta 0 durante el dash)
	UPROPERTY(EditAnywhere, Category = "Rider|Dash")
	float DashSpeed = 1800.f;

	// Distancia aproximada = DashSpeed * DashDuration / 2
	UPROPERTY(EditAnywhere, Category = "Rider|Dash")
	float DashDuration = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Rider|Dash")
	float DashCooldown = 0.6f;

	// Giro visual de la tabla durante el dash (720 = dos vueltas completas)
	UPROPERTY(EditAnywhere, Category = "Rider|Dash")
	float DashSpinDegrees = 720.f;

	// --- Física ---
	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float JumpSpeed = 900.f;

	// Gravedad extra mientras vuelas (1 = el doble de gravedad en total)
	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float ExtraGravityScale = 1.f;

	// Fuerza que pega la bola al suelo en tierra
	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float GroundStickAccel = 600.f;

	// Margen del rayo de suelo por debajo de la bola
	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float GroundCheckExtra = 30.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Physics")
	float AirControlAccel = 600.f;

	// --- Efecto hoverboard (solo visual) ---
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

	// --- Camera during drift ---
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float DriftArmLength = 420.f; // camera distance while drifting (normal = the SpringArm's own length)

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float DriftFOVOffset = -12.f; // degrees subtracted from the FOV while drifting

	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraZoomSpeed = 4.f;

	// Radio de la esfera con la que la cámara comprueba si choca con el terreno
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraProbeSize = 30.f;

	// Altura (cm) del pivote de la cámara sobre el centro de la bola
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float PivotHeight = 80.f;

	// El pivote nunca baja de esta altura (cm) sobre el centro de la bola, así no se mete en el terreno
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float PivotMinHeight = 30.f;

	// Suavizado de la altura del pivote (bajo = más suave, pero tarda más en seguir las cuestas)
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float PivotZSpeed = 8.f;

	// La cámara nunca se acerca al jugador por debajo de esta distancia (cm)
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraMinArmLength = 120.f;

	// Velocidad máxima (cm/s) a la que la cámara se acerca al jugador cuando hay terreno de por medio.
	// Es una velocidad constante, así que nunca "salta": 2500 = recorrer 450 cm en unos 0,2 s
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraInRate = 2500.f;

	// Velocidad máxima (cm/s) a la que se aleja al quedar libre (bajo = más suave, evita el vaivén)
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraOutRate = 300.f;

	// Cuánto sigue la cámara la pendiente del suelo (0 = nada, 1 = completa). Evita chocar con el terreno en las bajadas
	UPROPERTY(EditAnywhere, Category = "Rider|Camera", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CameraSlopeFollow = 0.8f;

	// Pendiente máxima (grados) que sigue la cámara
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraMaxSlopePitch = 40.f;

	// Suavizado del cabeceo de la cámara (bajo = más suave)
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraPitchSpeed = 4.f;

	// Con qué rapidez la cámara sigue el giro de la tabla (bajo = más suave; 0 = pegada al rumbo)
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	float CameraYawSpeed = 6.f;

	// Muestra en pantalla (amarillo) las longitudes de la cámara; sale en rojo si el brazo de Unreal la está recortando
	UPROPERTY(EditAnywhere, Category = "Rider|Camera")
	bool bDebugCamera = true;

	// --- Board lean ---
	// Roll in degrees when turning normally (negative value = lean the other way)
	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float MaxBankAngle = 18.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float DriftBankAngle = 32.f;

	// How far the board points into the turn while drifting
	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float DriftVisualYaw = 25.f;

	UPROPERTY(EditAnywhere, Category = "Rider|Lean")
	float LeanSpeed = 6.f;

	// --- Progreso ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Progress")
	float DistanceTravelledCm = 0.f;

	// --- Estado de la energía (solo lectura) ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rider|Wall")
	float WallEnergy = 0.f;

private:
	void EndDrift();
	void UpdateHover(float DeltaTime, bool bGrounded, const FVector& GroundNormal, const FVector& Vel);

	// Busca la superficie bajo/junto a la bola. Devuelve true y su normal si hay alguna.
	// Con bAllowWall también busca paredes alrededor de la bola.
	bool FindSurface(const FVector& Pos, float Radius, bool bAllowWall, FVector& OutNormal) const;

	// Enhanced Input
	void BuildInputMapping();
	void OnSteer(const FInputActionValue& Value);
	void OnSteerReleased();
	void OnBrakePressed();
	void OnBrakeReleased();
	void OnDriftPressed();
	void OnDriftReleased();
	void OnJumpPressed();
	void OnDashLeftPressed();
	void OnDashRightPressed();

	UPROPERTY(Transient)
	UInputMappingContext* InputContext = nullptr;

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

	float SteerInput = 0.f;
	bool bBrakeHeld = false;
	bool bDriftHeld = false;
	bool bJumpQueued = false;

	float HeadingYaw = 0.f;
	float CurrentSpeed = 0.f;
	float DriftCharge = 0.f;
	float DriftDir = 0.f;
	float BoostTimeLeft = 0.f;
	bool bDrifting = false;
	bool bWasGrounded = false;
	float JumpGraceTime = 0.f;
	FVector MoveDir = FVector::ZeroVector;

	// Vida
	bool bDead = false;

	// Vueltas
	TWeakObjectPtr<ARoadActor> Road;
	float CurrentLapLength = 0.f;
	float LapStartCm = 0.f;
	float LapEndCm = 0.f;

	// Dash
	int32 DashQueued = 0;          // -1 izquierda, +1 derecha, 0 nada
	float DashSign = 0.f;
	float DashTimeLeft = 0.f;
	float DashCooldownLeft = 0.f;
	float DashSpinAngle = 0.f;
	FVector DashHorizDir = FVector::ZeroVector;

	// Wallrun
	bool bWallRunning = false;
	FVector SurfaceNormal = FVector::UpVector; // última normal de pared (para seguir pegado a ella)

	float HoverDeviation = 0.f;
	float HoverVelocity = 0.f;
	float LastVelocityZ = 0.f;
	FVector BoardBaseLocation = FVector::ZeroVector;
	FQuat BoardBaseRotation = FQuat::Identity;
	FQuat BoardTilt = FQuat::Identity;

	float BaseArmLength = 600.f;
	float CameraPivotZ = 0.f;       // altura suavizada del pivote de la cámara
	float CameraYaw = 0.f;          // rumbo suavizado de la cámara
	float CameraPitch = 0.f;        // cabeceo suavizado de la cámara (sigue la pendiente del suelo)
	float CameraDesiredLen = 600.f; // longitud pedida (zoom del drift), sin tener en cuenta el terreno
	float CameraAppliedLen = 600.f; // longitud realmente aplicada, ya limitada y suavizada por el terreno
	float SmoothedBank = 0.f;
	float SmoothedYawOffset = 0.f;

	FVector LastPos = FVector::ZeroVector;
	bool bHasLastPos = false;
};