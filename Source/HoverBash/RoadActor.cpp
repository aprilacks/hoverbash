#include "RoadActor.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

ARoadActor::ARoadActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->bUseAsyncCooking = true;
}

void ARoadActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Generate();
}

// Añade 2 vértices (borde izquierdo y derecho) en una posición de la carretera
void ARoadActor::AddRoadRow(const FVector& Center, float Yaw, float V)
{
	const FVector Right = FRotator(0.f, Yaw, 0.f).RotateVector(FVector::RightVector);

	Vertices.Add(Center - Right * RoadWidth * 0.5f);
	Vertices.Add(Center + Right * RoadWidth * 0.5f);

	Normals.Add(FVector::UpVector);
	Normals.Add(FVector::UpVector);

	UVs.Add(FVector2D(0.f, V));
	UVs.Add(FVector2D(1.f, V));
}

void ARoadActor::Generate()
{
	UE_LOG(LogTemp, Warning, TEXT("Road Generate v3"));
	Mesh->ClearAllMeshSections();
	Vertices.Reset();
	Triangles.Reset();
	Normals.Reset();
	UVs.Reset();

	FVector Center = FVector::ZeroVector;
	float Yaw = 0.f;

	AddRoadRow(Center, Yaw, 0.f);

	for (int32 i = 1; i <= NumSegments; ++i)
	{
		// Giro suave con ruido Perlin
		const float Noise = FMath::PerlinNoise1D(i * NoiseScale + Seed * 0.137f);
		Yaw += Noise * MaxTurnPerSegment;

		Center += FRotator(0.f, Yaw, 0.f).Vector() * SegmentLength;
		AddRoadRow(Center, Yaw, static_cast<float>(i));

		// Unir la fila anterior con la nueva: 2 triángulos (sentido horario visto desde arriba)
		const int32 B = (i - 1) * 2;
		// Cara B (orden inverso)
		Triangles.Add(B);     Triangles.Add(B + 1); Triangles.Add(B + 2);
		Triangles.Add(B + 1); Triangles.Add(B + 3); Triangles.Add(B + 2);

	}

	Mesh->CreateMeshSection(
		0, Vertices, Triangles, Normals, UVs,
		TArray<FColor>(), TArray<FProcMeshTangent>(),
		true /* crear colisión */);

	if (RoadMaterial)
	{
		Mesh->SetMaterial(0, RoadMaterial);
	}
}