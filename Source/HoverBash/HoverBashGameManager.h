#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HoverBashGameManager.generated.h"

class AHoverBall;
class ARoadActor;
class AEnemyBase;
class SWidget;

UCLASS(Blueprintable)
class HOVERBASH_API AHoverBashGameManager : public AActor
{
	GENERATED_BODY()

public:
	AHoverBashGameManager();

	virtual void Tick(float DeltaTime) override;

	static AHoverBashGameManager* Get(const UObject* WorldContextObject);

	void RegisterEnemy(AEnemyBase* Enemy);
	void UnregisterEnemy(AEnemyBase* Enemy);
	const TArray<TWeakObjectPtr<AEnemyBase>>& GetEnemies() const { return Enemies; }

	UFUNCTION(BlueprintPure, Category = "Manager|Enemies")
	int32 GetEnemyCount() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Player")
	AHoverBall* GetPlayer() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Player")
	bool HasPlayer() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Player")
	FVector GetPlayerLocation() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Player")
	FVector GetPlayerVelocity() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Player")
	float GetPlayerSpeed() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Player")
	FVector GetPlayerDirection() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Player")
	FVector PredictPlayerLocation(float Seconds) const;

	UFUNCTION(BlueprintPure, Category = "Manager|Player")
	float GetPlayerProgress() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Player")
	float GetPlayerLateralOffset() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Terrain")
	ARoadActor* GetRoad() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Terrain")
	bool HasRoad() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Terrain")
	int32 GetTerrainSeed() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Terrain")
	float GetRoadWidth() const;

	UFUNCTION(BlueprintPure, Category = "Manager|Terrain")
	float GetProgressAtLocation(const FVector& Location) const;

	UFUNCTION(BlueprintPure, Category = "Manager|Terrain")
	float GetLateralOffsetAtLocation(const FVector& Location) const;

	UFUNCTION(BlueprintPure, Category = "Manager|Terrain")
	float GetDistanceAheadOfPlayer(const FVector& Location) const;

	UFUNCTION(BlueprintCallable, Category = "Manager|Terrain")
	bool GetRoadFrameAtLocation(const FVector& Location, FVector& OutCenter, FVector& OutForward) const;

	UFUNCTION(BlueprintCallable, Category = "Manager|Terrain")
	bool GetRoadSampleAtDistance(float Along, float LateralOffset, FVector& OutLocation, FVector& OutForward) const;

	UFUNCTION(BlueprintCallable, Category = "Manager|Terrain")
	bool GetGroundPoint(const FVector& Location, FVector& OutPoint, FVector& OutNormal) const;

	UFUNCTION(BlueprintPure, Category = "Manager|Terrain")
	bool IsOnRoad(const FVector& Location, float Margin = 0.f) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Manager|Ground", meta = (ClampMin = "0"))
	float GroundTraceUp = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Manager|Ground", meta = (ClampMin = "0"))
	float GroundTraceDown = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Manager|Refresh", meta = (ClampMin = "0.05"))
	float RefreshInterval = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Manager|Experience")
	bool bShowExperienceBar = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Manager|Experience", meta = (ClampMin = "4"))
	float ExperienceBarHeight = 22.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Manager|Experience")
	FLinearColor ExperienceBarColor = FLinearColor(0.15f, 0.55f, 1.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Manager|Debug")
	bool bDebugManager = false;

private:
	void RefreshReferences();
	void CreateExperienceBar();
	void DestroyExperienceBar();
	void UpdateDeathScreen();
	void CreateDeathScreen();
	void DestroyDeathScreen();

	UFUNCTION()
	void HandleEnemyDied(AEnemyBase* Enemy, int32 ExperienceValue);

	TArray<TWeakObjectPtr<AEnemyBase>> Enemies;
	TSharedPtr<SWidget> ExperienceBarWidget;
	TSharedPtr<SWidget> DeathWidget;

	mutable TWeakObjectPtr<AHoverBall> CachedPlayer;
	mutable TWeakObjectPtr<ARoadActor> CachedRoad;
	float RefreshTimer = 0.f;
};