#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "RoadActor.generated.h"

class UMaterialInterface;
class USceneComponent;

// Una fila del camino (el centro de la carretera en un punto)
struct FRoadRow
{
	FVector Center = FVector::ZeroVector;
	float Yaw = 0.f;
	float Along = 0.f; // distancia (cm) recorrida a lo largo del camino desde el inicio
	float Param = 0.f; // coordenada del ruido de giro (avanza más despacio en las curvas alargadas)
};

UCLASS()
class HOVERBASH_API ARoadActor : public AActor
{
	GENERATED_BODY()

public:
	ARoadActor();
	virtual void Tick(float DeltaTime) override;

	// Regenera el terreno desde cero (en el editor muestra una vista previa)
	UFUNCTION(CallInEditor, Category = "Road")
	void Generate();

	// Distancia (cm) recorrida a lo largo del camino hasta el punto más cercano a esa posición
	UFUNCTION(BlueprintCallable, Category = "Road")
	float GetProgressAtLocation(const FVector& WorldLocation) const;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(VisibleAnywhere)
	USceneComponent* RoadRoot;

	// --- Generación por tramos (chunks) ---
	// Segmentos por tramo. Cada tramo es una malla independiente.
	UPROPERTY(EditAnywhere, Category = "Road|Streaming", meta = (ClampMin = "2", ClampMax = "50"))
	int32 ChunkSegments = 10;

	// Cuántos tramos se mantienen generados por delante del jugador
	UPROPERTY(EditAnywhere, Category = "Road|Streaming", meta = (ClampMin = "2", ClampMax = "60"))
	int32 ChunksAhead = 12;

	// Cuántos tramos se conservan por detrás (el resto se borra)
	UPROPERTY(EditAnywhere, Category = "Road|Streaming", meta = (ClampMin = "0", ClampMax = "20"))
	int32 ChunksBehind = 2;

	// Máximo de tramos nuevos por frame (evita tirones)
	UPROPERTY(EditAnywhere, Category = "Road|Streaming", meta = (ClampMin = "1", ClampMax = "10"))
	int32 MaxChunksPerTick = 1;

	// --- Trazado ---
	UPROPERTY(EditAnywhere, Category = "Road")
	float SegmentLength = 500.f;

	// Ancho del suelo plano por el que se juega
	UPROPERTY(EditAnywhere, Category = "Road")
	float RoadWidth = 1800.f;

	// Grosor del bloque bajo el suelo (evita que la bola atraviese la malla)
	UPROPERTY(EditAnywhere, Category = "Road")
	float RoadThickness = 150.f;

	// Grados que gira el camino por segmento en las curvas más fuertes.
	// Si la curva sería demasiado cerrada para el cañón, se mantiene el ángulo pero se ALARGA el terreno
	// (más segmentos para la misma curva), así las paredes nunca se solapan.
	UPROPERTY(EditAnywhere, Category = "Road", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float MaxTurnPerSegment = 4.f;

	// Margen sobre el radio mínimo de curva que necesita el cañón (1.5 = 50% de margen).
	// Más alto = curvas más largas y suaves. Por debajo de 1.2 las paredes interiores se comprimen mucho.
	UPROPERTY(EditAnywhere, Category = "Road", meta = (ClampMin = "1.2", ClampMax = "4.0"))
	float CurveSafety = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Road")
	float NoiseScale = 0.13f;

	UPROPERTY(EditAnywhere, Category = "Road")
	int32 Seed = 1337;

	// --- Subidas y bajadas ---
	// Altura máxima (cm) que sube o baja el camino respecto al inicio
	UPROPERTY(EditAnywhere, Category = "Road|Hills")
	float HillAmplitude = 2500.f;

	// Cuanto mayor, más rápido cambian las pendientes (colinas más cortas y empinadas)
	UPROPERTY(EditAnywhere, Category = "Road|Hills")
	float HillScale = 0.04f;

	// Segmentos iniciales en los que el terreno se mantiene casi plano
	UPROPERTY(EditAnywhere, Category = "Road|Hills")
	float HillStartSegments = 12.f;

	// --- Paredes del cañón ---
	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float WallHeight = 6000.f;

	// Cuánto se separa la pared (en horizontal) desde el borde del suelo hasta su cima
	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float WallLean = 2500.f;

	// 1 = rampa recta. 2 = curva suave abajo y casi vertical arriba (recomendado)
	UPROPERTY(EditAnywhere, Category = "Road|Walls", meta = (ClampMin = "1.0", ClampMax = "4.0"))
	float WallCurve = 2.f;

	// Puntos por pared (más puntos = pared más redondeada e irregular)
	UPROPERTY(EditAnywhere, Category = "Road|Walls", meta = (ClampMin = "2", ClampMax = "30"))
	int32 WallPoints = 10;

	// Irregularidad de la roca (0 = pared lisa, 0.9 = muy irregular). Nunca crea salientes ni pliegues.
	UPROPERTY(EditAnywhere, Category = "Road|Walls", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float WallIrregularity = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float WallNoiseScale = 0.15f;

	// Variación (0-1) de la altura de la pared a lo largo del camino
	UPROPERTY(EditAnywhere, Category = "Road|Walls", meta = (ClampMin = "0.0", ClampMax = "0.8"))
	float WallHeightVariation = 0.2f;

	// Repisa plana en lo alto de la pared
	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float LedgeWidth = 1500.f;

	// Muro vertical al final de la repisa para que el jugador no pueda salir del cañón
	UPROPERTY(EditAnywhere, Category = "Road|Walls")
	float RimHeight = 3000.f;

	// --- Material ---
	// Tamaño en cm que ocupa una repetición de la textura
	UPROPERTY(EditAnywhere, Category = "Road|Material")
	float TileSize = 400.f;

	// Si el normal map se ve con el relieve invertido, prueba esto
	UPROPERTY(EditAnywhere, Category = "Road|Material")
	bool bFlipTangentY = false;

	// Si alguna cara se ve del revés, marca esto: se regenera al instante
	UPROPERTY(EditAnywhere, Category = "Road")
	bool bFlipWinding = false;

	UPROPERTY(EditAnywhere, Category = "Road|Material")
	UMaterialInterface* RoadMaterial;

private:
	// --- Camino ---
	void ExtendPathTo(int32 TargetRow);

	// Distancia lateral máxima desde el centro hasta el borde exterior del cañón (cm)
	float GetMaxLateralExtent() const;
	const FRoadRow& RowAt(int32 GlobalRow) const;
	int32 LastRowIndex() const { return RowBase + Rows.Num() - 1; }
	int32 FindNearestRowLocal(const FVector& LocalPos) const;

	// --- Tramos ---
	void ResetAll();
	void BuildChunk(int32 ChunkIndex);
	void UpdateChunks(int32 PlayerChunk);

	// --- Malla ---
	// Perfil de la sección transversal (X = lateral, Y = altura), de izquierda a derecha
	void BuildProfile(int32 Row, TArray<FVector2D>& OutProfile) const;
	void AddRoadRow(const FVector& Center, const FVector& Forward, const FVector& Right,
		float Along, const TArray<FVector2D>& Profile);
	void AddQuad(int32 A, int32 B, int32 C, int32 D);

	// Filas del camino que siguen existiendo. Rows[0] es la fila global RowBase.
	TArray<FRoadRow> Rows;
	int32 RowBase = 0;

	// Un componente de malla por tramo (clave = índice global del tramo)
	UPROPERTY(Transient)
	TMap<int32, UProceduralMeshComponent*> ChunkMeshes;

	// Datos temporales mientras se construye un tramo
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
};