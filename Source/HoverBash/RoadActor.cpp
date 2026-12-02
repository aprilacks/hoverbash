#include "RoadActor.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/CollisionProfile.h"

ARoadActor::ARoadActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	// Cocinado síncrono: la colisión existe desde el primer frame
	Mesh->bUseAsyncCooking = false;
	Mesh->bUseComplexAsSimpleCollision = true;
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
}

void ARoadActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Generate();
}

// Un quad con los vértices dados en sentido antihorario visto desde fuera
void ARoadActor::AddQuad(int32 A, int32 B, int32 C, int32 D)
{
	if (!bFlipWinding)
	{
		Triangles.Add(A); Triangles.Add(B); Triangles.Add(C);
		Triangles.Add(A); Triangles.Add(C); Triangles.Add(D);
	}
	else
	{
		Triangles.Add(A); Triangles.Add(C); Triangles.Add(B);
		Triangles.Add(A); Triangles.Add(D); Triangles.Add(C);
	}
}

// Añade 8 vértices por fila (cada cara tiene los suyos para tener normales duras):
// 0 arriba-izq, 1 arriba-der, 2 lado izq arriba, 3 lado izq abajo,
// 4 lado der arriba, 5 lado der abajo, 6 abajo-izq, 7 abajo-der
void ARoadActor::AddRoadRow(const FVector& Center, float Yaw, float V)
{
	const FVector Right = FRotator(0.f, Yaw, 0.f).RotateVector(FVector::RightVector);
	const FVector Down(0.f, 0.f, -RoadThickness);
	const FVector L = Center - Right * RoadWidth * 0.5f;
	const FVector R = Center + Right * RoadWidth * 0.5f;

	// Arriba
	Vertices.Add(L);        Normals.Add(FVector::UpVector);   UVs.Add(FVector2D(0.f, V));
	Vertices.Add(R);        Normals.Add(FVector::UpVector);   UVs.Add(FVector2D(1.f, V));
	// Lado izquierdo
	Vertices.Add(L);        Normals.Add(-Right);              UVs.Add(FVector2D(0.f, V));
	Vertices.Add(L + Down); Normals.Add(-Right);              UVs.Add(FVector2D(0.1f, V));
	// Lado derecho
	Vertices.Add(R);        Normals.Add(Right);               UVs.Add(FVector2D(0.f, V));
	Vertices.Add(R + Down); Normals.Add(Right);               UVs.Add(FVector2D(0.1f, V));
	// Abajo
	Vertices.Add(L + Down); Normals.Add(FVector::DownVector); UVs.Add(FVector2D(0.f, V));
	Vertices.Add(R + Down); Normals.Add(FVector::DownVector); UVs.Add(FVector2D(1.f, V));
}

void ARoadActor::Generate()
{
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

		const int32 Prev = (i - 1) * 8;
		const int32 Cur = i * 8;

		AddQuad(Prev + 0, Prev + 1, Cur + 1, Cur + 0); // arriba
		AddQuad(Cur + 3, Prev + 3, Prev + 2, Cur + 2); // lado izquierdo
		AddQuad(Prev + 5, Cur + 5, Cur + 4, Prev + 4); // lado derecho
		AddQuad(Prev + 6, Cur + 6, Cur + 7, Prev + 7); // abajo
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