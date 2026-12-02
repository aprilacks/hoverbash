#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RoadActor.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;

UCLASS()
class HOVERBASH_API ARoadActor : public AActor
{
	GENERATED_BODY()

public:
	ARoadActor();

	UFUNCTION(CallInEditor, Category = "Road")
	void Generate();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere)
	UProceduralMeshComponent* Mesh;

	UPROPERTY(EditAnywhere, Category = "Road")
	int32 NumSegments = 100;

	UPROPERTY(EditAnywhere, Category = "Road")
	float SegmentLength = 500.f;

	UPROPERTY(EditAnywhere, Category = "Road")
	float RoadWidth = 800.f;

	// Grados máximos que puede girar por segmento
	UPROPERTY(EditAnywhere, Category = "Road")
	float MaxTurnPerSegment = 6.f;

	UPROPERTY(EditAnywhere, Category = "Road")
	float NoiseScale = 0.13f;

	UPROPERTY(EditAnywhere, Category = "Road")
	int32 Seed = 1337;

	UPROPERTY(EditAnywhere, Category = "Road")
	UMaterialInterface* RoadMaterial;

private:
	void AddRoadRow(const FVector& Center, float Yaw, float V);

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
};