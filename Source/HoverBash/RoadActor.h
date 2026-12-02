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

	// Grosor del bloque de carretera (hacia abajo desde la superficie)
	UPROPERTY(EditAnywhere, Category = "Road")
	float RoadThickness = 150.f;

	// Grados máximos que puede girar por segmento
	UPROPERTY(EditAnywhere, Category = "Road")
	float MaxTurnPerSegment = 6.f;

	UPROPERTY(EditAnywhere, Category = "Road")
	float NoiseScale = 0.13f;

	UPROPERTY(EditAnywhere, Category = "Road")
	int32 Seed = 1337;

	// Si alguna cara se ve del revés, marca esto: se regenera al instante
	UPROPERTY(EditAnywhere, Category = "Road")
	bool bFlipWinding = false;

	UPROPERTY(EditAnywhere, Category = "Road")
	UMaterialInterface* RoadMaterial;

private:
	void AddRoadRow(const FVector& Center, float Yaw, float V);
	void AddQuad(int32 A, int32 B, int32 C, int32 D);

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
};