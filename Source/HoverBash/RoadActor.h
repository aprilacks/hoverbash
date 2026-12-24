#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "RoadActor.generated.h"

class UMaterialInterface;
class USceneComponent;

struct FRoadRow
{
	FVector Center = FVector::ZeroVector;
	float Yaw = 0.f;
	float Along = 0.f;
	float Param = 0.f;
};

UCLASS()
class HOVERBASH_API ARoadActor : public AActor
{
	GENERATED_BODY()

public:
	ARoadActor();
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(CallInEditor, Category = "Road")
	void Generate();

	UFUNCTION(BlueprintCallable, Category = "Road")
	float GetProgressAtLocation(const FVector& WorldLocation) const;

	bool GetRoadFrameAtLocation(const FVector& WorldLocation, FVector& OutCenter, FVector& OutForward) const;

	bool GetRoadSampleAtDistance(float Along, float LateralOffset, FVector& OutLocation, FVector& OutForward);

	UFUNCTION(BlueprintCallable, Category = "Road")
	float GetLateralOffsetAtLocation(const FVector& WorldLocation) const;

	UFUNCTION(BlueprintPure, Category = "Road")
	int32 GetSeed() const { return Seed; }

	UFUNCTION(BlueprintPure, Category = "Road")
	float GetRoadWidth() const { return RoadWidth; }

	UFUNCTION(BlueprintPure, Category = "Road")
	float GetSegmentLength() const { return SegmentLength; }

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere)
	USceneComponent* RoadRoot;

	UPROPERTY(EditAnywhere, Category = "Road|Streaming", meta = (ClampMin = "2", ClampMax = "50"))
	int32 ChunkSegments = 10;

	UPROPERTY(EditAnywhere, Category = "Road|Streaming", meta = (ClampMin = "2", ClampMax = "60"))
	int32 ChunksAhead = 12;

	UPROPERTY(EditAnywhere, Category = "Road|Streaming", meta = (ClampMin = "0", ClampMax = "20"))
	int32 ChunksBehind = 2;

	UPROPERTY(EditAnywhere, Category = "Road|Streaming", meta = (ClampMin = "1", ClampMax = "10"))
	int32 MaxChunksPerTick = 1;

	UPROPERTY(EditAnywhere, Category = "Road|Streaming")
	bool bDebugStreaming = true;

	UPROPERTY(EditAnywhere, Category = "Road")
	float SegmentLength = 500.f;

	UPROPERTY(EditAnywhere, Category = "Road")
	float RoadWidth = 1800.f;

	UPROPERTY(EditAnywhere, Category = "Road")
	float RoadThickness = 150.f;

	UPROPERTY(EditAnywhere, Category = "Road", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float MaxTurnPerSegment = 4.f;

	UPROPERTY(EditAnywhere, Category = "Road", meta = (ClampMin = "1.2", ClampMax = "4.0"))
	float CurveSafety = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Road")
	float NoiseScale = 0.13f;

	UPROPERTY(EditAnywhere, Category = "Road")
	int32 Seed = 1337;

	UPROPERTY(EditAnywhere, Category = "Road|Hills")
	float HillAmplitude = 2500.f;

	UPROPERTY(EditAnywhere, Category = "Road|Hills")
	float HillScale = 0.04f;

	UPROPERTY(EditAnywhere, Category = "Road|Hills")
	float HillStartSegments = 12.f;

	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float WallHeight = 6000.f;

	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float WallLean = 2500.f;

	UPROPERTY(EditAnywhere, Category = "Road|Walls", meta = (ClampMin = "1.0", ClampMax = "4.0"))
	float WallCurve = 2.f;

	UPROPERTY(EditAnywhere, Category = "Road|Walls", meta = (ClampMin = "2", ClampMax = "30"))
	int32 WallPoints = 10;

	UPROPERTY(EditAnywhere, Category = "Road|Walls", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float WallIrregularity = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float WallNoiseScale = 0.15f;

	UPROPERTY(EditAnywhere, Category = "Road|Walls", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float WallHeightVariation = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float LedgeWidth = 1500.f;

	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float RimHeight = 3000.f;

	UPROPERTY(EditAnywhere, Category = "Road|Material")
	float TileSize = 400.f;

	UPROPERTY(EditAnywhere, Category = "Road|Material")
	bool bFlipTangentY = false;

	UPROPERTY(EditAnywhere, Category = "Road")
	bool bFlipWinding = false;

	UPROPERTY(EditAnywhere, Category = "Road|Material")
	UMaterialInterface* RoadMaterial;

private:

	void ExtendPathTo(int32 TargetRow);

	float GetMaxLateralExtent() const;
	const FRoadRow& RowAt(int32 GlobalRow) const;
	int32 LastRowIndex() const { return RowBase + Rows.Num() - 1; }
	int32 FindNearestRowLocal(const FVector& LocalPos) const;

	void ResetAll();
	void BuildChunk(int32 ChunkIndex);
	void UpdateChunks(int32 PlayerChunk);

	void BuildProfile(int32 Row, TArray<FVector2D>& OutProfile) const;
	void AddRoadRow(const FVector& Center, const FVector& Forward, const FVector& Right,
		float Along, const TArray<FVector2D>& Profile);
	void AddQuad(int32 A, int32 B, int32 C, int32 D);

	TArray<FRoadRow> Rows;
	int32 RowBase = 0;

	int32 ChunksBuiltTotal = 0;
	int32 ChunksDeletedTotal = 0;

	UPROPERTY(Transient)
	TMap<int32, UProceduralMeshComponent*> ChunkMeshes;

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
};