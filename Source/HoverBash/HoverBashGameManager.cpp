#include "HoverBashGameManager.h"
#include "HoverBall.h"
#include "RoadActor.h"
#include "EnemyBase.h"
#include "Engine/GameViewportClient.h"
#include "Styling/CoreStyle.h"
#include "Types/SlateEnums.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Text/STextBlock.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "CollisionQueryParams.h"

AHoverBashGameManager::AHoverBashGameManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

AHoverBashGameManager* AHoverBashGameManager::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || !World->IsGameWorld())
	{
		return nullptr;
	}

	for (TActorIterator<AHoverBashGameManager> It(World); It; ++It)
	{
		return *It;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AHoverBashGameManager>(AHoverBashGameManager::StaticClass(), FTransform::Identity, Params);
}

void AHoverBashGameManager::BeginPlay()
{
	Super::BeginPlay();
	RefreshReferences();
	CreateExperienceBar();
}

void AHoverBashGameManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	DestroyExperienceBar();
	DestroyDeathScreen();
	Super::EndPlay(EndPlayReason);
}

void AHoverBashGameManager::RegisterEnemy(AEnemyBase* Enemy)
{
	if (!Enemy)
	{
		return;
	}

	Enemies.AddUnique(Enemy);
	Enemy->OnEnemyDied.AddUniqueDynamic(this, &AHoverBashGameManager::HandleEnemyDied);
}

void AHoverBashGameManager::UnregisterEnemy(AEnemyBase* Enemy)
{
	if (Enemy)
	{
		Enemy->OnEnemyDied.RemoveDynamic(this, &AHoverBashGameManager::HandleEnemyDied);
	}

	Enemies.RemoveAll([Enemy](const TWeakObjectPtr<AEnemyBase>& Entry)
		{
			return !Entry.IsValid() || Entry.Get() == Enemy;
		});
}

int32 AHoverBashGameManager::GetEnemyCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AEnemyBase>& Entry : Enemies)
	{
		if (Entry.IsValid() && !Entry->IsDead())
		{
			++Count;
		}
	}
	return Count;
}

void AHoverBashGameManager::HandleEnemyDied(AEnemyBase* Enemy, int32 ExperienceValue)
{
	if (AHoverBall* Player = GetPlayer())
	{
		Player->AddExperience(ExperienceValue);
	}
}

void AHoverBashGameManager::CreateExperienceBar()
{
	if (!bShowExperienceBar || ExperienceBarWidget.IsValid() || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	TWeakObjectPtr<AHoverBashGameManager> WeakThis(this);

	ExperienceBarWidget =
		SNew(SBox)
		.Visibility(EVisibility::HitTestInvisible)
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Top)
		[
			SNew(SBox)
				.HeightOverride(ExperienceBarHeight)
				[
					SNew(SOverlay)
						+ SOverlay::Slot()
						[
							SNew(SProgressBar)
								.Percent_Lambda([WeakThis]() -> TOptional<float>
									{
										const AHoverBashGameManager* Manager = WeakThis.Get();
										const AHoverBall* Player = Manager ? Manager->GetPlayer() : nullptr;
										return Player ? Player->GetExperiencePercent() : 0.f;
									})
								.FillColorAndOpacity(FSlateColor(ExperienceBarColor))
						]
					+ SOverlay::Slot()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
								.Text_Lambda([WeakThis]() -> FText
									{
										const AHoverBashGameManager* Manager = WeakThis.Get();
										const AHoverBall* Player = Manager ? Manager->GetPlayer() : nullptr;
										if (!Player)
										{
											return FText::GetEmpty();
										}
										return FText::FromString(FString::Printf(TEXT("Nivel %d   %d / %d"),
											Player->GetLevel(), Player->GetExperience(), Player->GetExperienceToNextLevel()));
									})
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
						]
				]
		];

	GEngine->GameViewport->AddViewportWidgetContent(ExperienceBarWidget.ToSharedRef(), 10);
}

void AHoverBashGameManager::DestroyExperienceBar()
{
	if (ExperienceBarWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(ExperienceBarWidget.ToSharedRef());
		}
		ExperienceBarWidget.Reset();
	}
}

void AHoverBashGameManager::RefreshReferences()
{
	if (!CachedPlayer.IsValid())
	{
		CachedPlayer = Cast<AHoverBall>(UGameplayStatics::GetPlayerPawn(this, 0));
	}

	if (!CachedRoad.IsValid())
	{
		CachedRoad = Cast<ARoadActor>(UGameplayStatics::GetActorOfClass(this, ARoadActor::StaticClass()));
	}
}

void AHoverBashGameManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateDeathScreen();

	if (!CachedPlayer.IsValid() || !CachedRoad.IsValid())
	{
		RefreshTimer -= DeltaTime;
		if (RefreshTimer <= 0.f)
		{
			RefreshReferences();
			RefreshTimer = RefreshInterval;
		}
	}

	if (bDebugManager && GEngine && HasPlayer())
	{
		GEngine->AddOnScreenDebugMessage(20, 0.f, FColor::Yellow,
			FString::Printf(TEXT("Manager: jugador %s  vel %.0f  progreso %.0f  lateral %.0f  semilla %d  camino %s"),
				*GetPlayerLocation().ToCompactString(), GetPlayerSpeed(), GetPlayerProgress(),
				GetPlayerLateralOffset(), GetTerrainSeed(), HasRoad() ? TEXT("si") : TEXT("no")));
	}
}

AHoverBall* AHoverBashGameManager::GetPlayer() const
{
	if (!CachedPlayer.IsValid())
	{
		CachedPlayer = Cast<AHoverBall>(UGameplayStatics::GetPlayerPawn(this, 0));
	}
	return CachedPlayer.Get();
}

bool AHoverBashGameManager::HasPlayer() const
{
	return GetPlayer() != nullptr;
}

FVector AHoverBashGameManager::GetPlayerLocation() const
{
	const AHoverBall* Player = GetPlayer();
	return Player ? Player->GetActorLocation() : FVector::ZeroVector;
}

FVector AHoverBashGameManager::GetPlayerVelocity() const
{
	const AHoverBall* Player = GetPlayer();
	return Player ? Player->GetVelocity() : FVector::ZeroVector;
}

float AHoverBashGameManager::GetPlayerSpeed() const
{
	return GetPlayerVelocity().Size();
}

FVector AHoverBashGameManager::GetPlayerDirection() const
{
	const AHoverBall* Player = GetPlayer();
	if (!Player)
	{
		return FVector::ForwardVector;
	}

	const FVector Velocity = Player->GetVelocity();
	if (Velocity.SizeSquared() > 100.f)
	{
		return Velocity.GetSafeNormal();
	}
	return Player->GetActorForwardVector();
}

FVector AHoverBashGameManager::PredictPlayerLocation(float Seconds) const
{
	return GetPlayerLocation() + GetPlayerVelocity() * Seconds;
}

float AHoverBashGameManager::GetPlayerProgress() const
{
	return GetProgressAtLocation(GetPlayerLocation());
}

float AHoverBashGameManager::GetPlayerLateralOffset() const
{
	return GetLateralOffsetAtLocation(GetPlayerLocation());
}

ARoadActor* AHoverBashGameManager::GetRoad() const
{
	return CachedRoad.Get();
}

bool AHoverBashGameManager::HasRoad() const
{
	return CachedRoad.IsValid();
}

int32 AHoverBashGameManager::GetTerrainSeed() const
{
	const ARoadActor* Road = CachedRoad.Get();
	return Road ? Road->GetSeed() : 0;
}

float AHoverBashGameManager::GetRoadWidth() const
{
	const ARoadActor* Road = CachedRoad.Get();
	return Road ? Road->GetRoadWidth() : 0.f;
}

float AHoverBashGameManager::GetProgressAtLocation(const FVector& Location) const
{
	const ARoadActor* Road = CachedRoad.Get();
	return Road ? Road->GetProgressAtLocation(Location) : 0.f;
}

float AHoverBashGameManager::GetLateralOffsetAtLocation(const FVector& Location) const
{
	const ARoadActor* Road = CachedRoad.Get();
	return Road ? Road->GetLateralOffsetAtLocation(Location) : 0.f;
}

float AHoverBashGameManager::GetDistanceAheadOfPlayer(const FVector& Location) const
{
	if (!HasRoad())
	{
		FVector Direction = GetPlayerDirection();
		Direction.Z = 0.f;
		Direction = Direction.GetSafeNormal();
		return static_cast<float>(FVector::DotProduct(Location - GetPlayerLocation(), Direction));
	}

	return GetProgressAtLocation(Location) - GetPlayerProgress();
}

bool AHoverBashGameManager::GetRoadFrameAtLocation(const FVector& Location, FVector& OutCenter, FVector& OutForward) const
{
	const ARoadActor* Road = CachedRoad.Get();
	return Road && Road->GetRoadFrameAtLocation(Location, OutCenter, OutForward);
}

bool AHoverBashGameManager::GetRoadSampleAtDistance(float Along, float LateralOffset, FVector& OutLocation, FVector& OutForward) const
{
	ARoadActor* Road = CachedRoad.Get();
	return Road && Road->GetRoadSampleAtDistance(Along, LateralOffset, OutLocation, OutForward);
}

bool AHoverBashGameManager::GetGroundPoint(const FVector& Location, FVector& OutPoint, FVector& OutNormal) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ManagerGroundTrace), false);
	if (const AHoverBall* Player = GetPlayer())
	{
		Params.AddIgnoredActor(Player);
	}

	const FVector Start = Location + FVector(0.f, 0.f, GroundTraceUp);
	const FVector End = Location - FVector(0.f, 0.f, GroundTraceDown);

	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		OutPoint = Hit.ImpactPoint;
		OutNormal = Hit.ImpactNormal;
		return true;
	}
	return false;
}

bool AHoverBashGameManager::IsOnRoad(const FVector& Location, float Margin) const
{
	if (!HasRoad())
	{
		return false;
	}
	return FMath::Abs(GetLateralOffsetAtLocation(Location)) <= GetRoadWidth() * 0.5f - Margin;
}

void AHoverBashGameManager::UpdateDeathScreen()
{
	const AHoverBall* Player = GetPlayer();
	if (!Player || !Player->IsDead() || DeathWidget.IsValid())
	{
		return;
	}

	if (ExperienceBarWidget.IsValid())
	{
		ExperienceBarWidget->SetVisibility(EVisibility::Collapsed);
	}
	CreateDeathScreen();
}

void AHoverBashGameManager::CreateDeathScreen()
{
	const AHoverBall* Player = GetPlayer();
	if (!Player || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	const FText Summary = FText::FromString(FString::Printf(TEXT("Nivel %d   -   Vuelta %d   -   %.0f m"),
		Player->GetLevel(), Player->GetCurrentLap(), Player->GetDistanceMeters()));

	DeathWidget =
		SNew(SBox)
		.Visibility(EVisibility::HitTestInvisible)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
						.Text(FText::FromString(TEXT("HAS MUERTO")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 56))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 12.f, 0.f, 0.f)
				[
					SNew(STextBlock)
						.Text(Summary)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 22))
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(0.f, 24.f, 0.f, 0.f)
				[
					SNew(STextBlock)
						.Text(FText::FromString(TEXT("Pulsa R para reiniciar")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 28))
				]
		];

	GEngine->GameViewport->AddViewportWidgetContent(DeathWidget.ToSharedRef(), 20);
}

void AHoverBashGameManager::DestroyDeathScreen()
{
	if (DeathWidget.IsValid())
	{
		if (GEngine && GEngine->GameViewport)
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(DeathWidget.ToSharedRef());
		}
		DeathWidget.Reset();
	}
}