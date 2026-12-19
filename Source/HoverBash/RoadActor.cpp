#include "RoadActor.h"
#include "ProceduralMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// Proyecta el punto P (en 2D) sobre el segmento AB. Devuelve t en [0,1] y la distancia al cuadrado.
	void ProjectOnSegment2D(const FVector& P, const FVector& A, const FVector& B, float& OutT, double& OutDistSq)
	{
		const double ABx = B.X - A.X;
		const double ABy = B.Y - A.Y;
		const double APx = P.X - A.X;
		const double APy = P.Y - A.Y;
		const double LenSq = ABx * ABx + ABy * ABy;

		double T = 0.0;
		if (LenSq > KINDA_SMALL_NUMBER)
		{
			T = FMath::Clamp((APx * ABx + APy * ABy) / LenSq, 0.0, 1.0);
		}
		OutT = static_cast<float>(T);

		const double Cx = A.X + ABx * T;
		const double Cy = A.Y + ABy * T;
		OutDistSq = (P.X - Cx) * (P.X - Cx) + (P.Y - Cy) * (P.Y - Cy);
	}
}

ARoadActor::ARoadActor()
{
	PrimaryActorTick.bCanEverTick = true;

	RoadRoot = CreateDefaultSubobject<USceneComponent>(TEXT("RoadRoot"));
	SetRootComponent(RoadRoot);
}

void ARoadActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Generate(); // vista previa en el editor
}

void ARoadActor::BeginPlay()
{
	Super::BeginPlay();
	Generate(); // empezamos siempre desde cero al dar a Play
}

// ---------------------------------------------------------------------
// Camino
// ---------------------------------------------------------------------

const FRoadRow& ARoadActor::RowAt(int32 GlobalRow) const
{
	const int32 Clamped = FMath::Clamp(GlobalRow, RowBase, LastRowIndex());
	return Rows[Clamped - RowBase];
}

float ARoadActor::GetMaxLateralExtent() const
{
	// Peor caso: suelo + pared con todos los pasos al máximo de irregularidad + repisa
	return RoadWidth * 0.5f + WallLean * (1.f + WallIrregularity) + LedgeWidth;
}

// Añade filas al final del camino hasta llegar a TargetRow.
// El camino es siempre el mismo para una semilla (se genera en orden desde la fila 0).
//
// Radio mínimo: si el giro pedido por segmento haría una curva más cerrada que el cañón (el interior de
// la curva se solaparía), se limita el giro de ESTA fila y la coordenada del ruido avanza más despacio.
// Así se conserva el ángulo total de la curva, pero repartido en más filas: el terreno se alarga.
void ARoadActor::ExtendPathTo(int32 TargetRow)
{
	if (Rows.Num() == 0)
	{
		Rows.Add(FRoadRow());
		RowBase = 0;
	}

	while (LastRowIndex() < TargetRow)
	{
		const int32 i = LastRowIndex() + 1;
		const FRoadRow Last = Rows.Last(); // copia: Add puede reubicar el array

		FRoadRow NewRow;

		// Giro pedido (grados por unidad de ruido) y giro máximo que admite una fila sin solapar paredes
		const float TurnRate = FMath::PerlinNoise1D((Last.Param + 1.f) * NoiseScale + Seed * 0.137f) * MaxTurnPerSegment;
		const float MinRadius = FMath::Max(GetMaxLateralExtent() * CurveSafety, 1.f);
		const float MaxTurnPerRow = FMath::RadiansToDegrees(SegmentLength / MinRadius);

		float Advance = 1.f;
		if (FMath::Abs(TurnRate) > MaxTurnPerRow)
		{
			Advance = MaxTurnPerRow / FMath::Abs(TurnRate);
		}

		NewRow.Yaw = Last.Yaw + TurnRate * Advance;
		NewRow.Param = Last.Param + Advance;

		const FVector Step = FRotator(0.f, NewRow.Yaw, 0.f).Vector() * SegmentLength;
		NewRow.Center = Last.Center;
		NewRow.Center.X += Step.X;
		NewRow.Center.Y += Step.Y;

		// Las colinas aparecen poco a poco al principio para que la salida sea plana
		const float HillBlend = FMath::SmoothStep(0.f, FMath::Max(HillStartSegments, 1.f), static_cast<float>(i));
		NewRow.Center.Z = HillBlend * HillAmplitude * FMath::PerlinNoise1D(i * HillScale + Seed * 0.291f);

		NewRow.Along = Last.Along + static_cast<float>((NewRow.Center - Last.Center).Size());
		Rows.Add(NewRow);
	}
}

int32 ARoadActor::FindNearestRowLocal(const FVector& LocalPos) const
{
	int32 Best = RowBase;
	double BestSq = TNumericLimits<double>::Max();
	for (int32 k = 0; k < Rows.Num(); ++k)
	{
		const double Sq = FVector::DistSquared2D(Rows[k].Center, LocalPos);
		if (Sq < BestSq)
		{
			BestSq = Sq;
			Best = RowBase + k;
		}
	}
	return Best;
}

float ARoadActor::GetProgressAtLocation(const FVector& WorldLocation) const
{
	if (Rows.Num() < 2)
	{
		return 0.f;
	}

	const FVector P = GetActorTransform().InverseTransformPosition(WorldLocation);
	const int32 Nearest = FindNearestRowLocal(P);
	const int32 Last = LastRowIndex();

	float BestAlong = RowAt(Nearest).Along;
	double BestDistSq = TNumericLimits<double>::Max();

	// Probamos los dos segmentos que tocan la fila más cercana
	for (int32 Seg = Nearest - 1; Seg <= Nearest; ++Seg)
	{
		if (Seg < RowBase || Seg + 1 > Last)
		{
			continue;
		}
		const FRoadRow& A = RowAt(Seg);
		const FRoadRow& B = RowAt(Seg + 1);

		float T = 0.f;
		double DistSq = 0.0;
		ProjectOnSegment2D(P, A.Center, B.Center, T, DistSq);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			BestAlong = FMath::Lerp(A.Along, B.Along, T);
		}
	}
	return BestAlong;
}

// ---------------------------------------------------------------------
// Tramos
// ---------------------------------------------------------------------

void ARoadActor::ResetAll()
{
	for (auto& Pair : ChunkMeshes)
	{
		if (IsValid(Pair.Value))
		{
			Pair.Value->DestroyComponent();
		}
	}
	ChunkMeshes.Empty();
	Rows.Empty();
	RowBase = 0;
}

void ARoadActor::Generate()
{
	ResetAll();

	for (int32 c = 0; c <= ChunksAhead; ++c)
	{
		BuildChunk(c);
	}
}

// Mantiene generados los tramos [PlayerChunk - ChunksBehind, PlayerChunk + ChunksAhead]
void ARoadActor::UpdateChunks(int32 PlayerChunk)
{
	const int32 K = FMath::Max(ChunkSegments, 1);
	const int32 First = FMath::Max(0, PlayerChunk - ChunksBehind);
	const int32 Last = PlayerChunk + ChunksAhead;

	// Borrar lo que quedó detrás
	for (auto It = ChunkMeshes.CreateIterator(); It; ++It)
	{
		if (It.Key() < First)
		{
			if (IsValid(It.Value()))
			{
				It.Value()->DestroyComponent();
			}
			It.RemoveCurrent();
		}
	}

	// Generar lo que falta por delante (pocos por frame para no dar tirones)
	int32 Built = 0;
	for (int32 c = First; c <= Last && Built < FMath::Max(MaxChunksPerTick, 1); ++c)
	{
		if (!ChunkMeshes.Contains(c))
		{
			// Si ya olvidamos las filas de ese tramo (el jugador retrocedió mucho), no se puede reconstruir bien
			if (RowBase > 0 && c * K - 1 < RowBase)
			{
				continue;
			}
			BuildChunk(c);
			++Built;
		}
	}

	// Olvidar las filas del camino que ya nadie necesita (dejamos una de margen)
	const int32 KeepFrom = FMath::Max(0, First * K - 1);
	const int32 ToRemove = KeepFrom - RowBase;
	if (ToRemove > 0 && ToRemove < Rows.Num())
	{
		Rows.RemoveAt(0, ToRemove);
		RowBase += ToRemove;
	}
}

void ARoadActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return;
	}

	const FVector Local = GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation());
	const int32 PlayerRow = FindNearestRowLocal(Local);
	const int32 PlayerChunk = PlayerRow / FMath::Max(ChunkSegments, 1);

	UpdateChunks(PlayerChunk);
}

// ---------------------------------------------------------------------
// Malla
// ---------------------------------------------------------------------

// Un quad con los vértices dados (mismo orden que usabas antes)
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

// Perfil de una fila, de izquierda a derecha. Con N = WallPoints, hay 2N + 6 puntos:
//   0            cima del muro izquierdo (rim)
//   1            borde exterior de la repisa izquierda
//   2 .. N+1     pared izquierda, de arriba (k = N) a abajo (k = 1)
//   N+2, N+3     bordes del suelo plano (izquierdo y derecho)
//   N+4 .. 2N+3  pared derecha, de abajo (k = 1) a arriba (k = N)
//   2N+4         borde exterior de la repisa derecha
//   2N+5         cima del muro derecho (rim)
void ARoadActor::BuildProfile(int32 Row, TArray<FVector2D>& Out) const
{
	const int32 N = FMath::Max(WallPoints, 2);
	const float Half = RoadWidth * 0.5f;

	Out.SetNum(2 * N + 6);

	// Suelo completamente plano: aquí no entra ningún ruido
	Out[N + 2] = FVector2D(-Half, 0.f);
	Out[N + 3] = FVector2D(Half, 0.f);

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float S = (Side == 0) ? -1.f : 1.f;

		// La altura de cada pared varía suavemente a lo largo del camino
		const float HeightScale = 1.f + WallHeightVariation
			* FMath::PerlinNoise1D(Row * 0.05f + Seed * 0.51f + Side * 37.f);
		const float TopHeight = WallHeight * HeightScale;

		float TopLat = Half;
		float TopH = 0.f;

		for (int32 k = 1; k <= N; ++k)
		{
			const float T = static_cast<float>(k) / N;

			// La pared avanza hacia fuera en pasos siempre positivos (entre 0.1x y 1.9x del paso medio),
			// así nunca se dobla sobre sí misma ni forma salientes bruscos
			const float Noise = FMath::Clamp(
				FMath::PerlinNoise1D(Row * WallNoiseScale + k * 0.35f + Seed * 0.21f + Side * 91.f), -1.f, 1.f);
			TopLat += (WallLean / N) * (1.f + WallIrregularity * Noise);
			TopH = TopHeight * FMath::Pow(T, WallCurve);

			const int32 Idx = (Side == 0) ? (2 + (N - k)) : (N + 3 + k);
			Out[Idx] = FVector2D(S * TopLat, TopH);
		}

		const int32 LedgeIdx = (Side == 0) ? 1 : (2 * N + 4);
		const int32 RimIdx = (Side == 0) ? 0 : (2 * N + 5);
		Out[LedgeIdx] = FVector2D(S * (TopLat + LedgeWidth), TopH);
		Out[RimIdx] = FVector2D(S * (TopLat + LedgeWidth), TopH + RimHeight);
	}
}

// Añade una fila de vértices: P puntos del perfil (superficie visible) + 6 de apoyo
// (suelo inferior y tapas laterales, con sus propias normales)
void ARoadActor::AddRoadRow(const FVector& Center, const FVector& Forward, const FVector& Right,
	float Along, const TArray<FVector2D>& Profile)
{
	const int32 P = Profile.Num();
	const FVector Up = FVector::UpVector;
	const float V = Along / TileSize;

	float Arc = 0.f; // longitud recorrida a lo largo del perfil, para que la textura no se estire

	for (int32 j = 0; j < P; ++j)
	{
		if (j > 0)
		{
			Arc += static_cast<float>(FVector2D::Distance(Profile[j], Profile[j - 1]));
		}

		const FVector Pos = Center + Right * Profile[j].X + Up * Profile[j].Y;

		// Tangente del perfil en este punto (diferencia entre vecinos)
		const FVector2D& A = Profile[FMath::Max(j - 1, 0)];
		const FVector2D& B = Profile[FMath::Min(j + 1, P - 1)];
		const FVector T = (Right * (B.X - A.X) + Up * (B.Y - A.Y)).GetSafeNormal();

		// Normal = perpendicular a la dirección de avance y a la tangente del perfil
		FVector Nrm = FVector::CrossProduct(Forward, T).GetSafeNormal();
		const FVector Inward = (j < P / 2) ? Right : -Right;
		if (Nrm.Z < -KINDA_SMALL_NUMBER
			|| (FMath::Abs(Nrm.Z) <= KINDA_SMALL_NUMBER && FVector::DotProduct(Nrm, Inward) < 0.f))
		{
			Nrm = -Nrm;
		}

		Vertices.Add(Pos);
		Normals.Add(Nrm);
		UVs.Add(FVector2D(Arc / TileSize, V));
		Tangents.Add(FProcMeshTangent(T, bFlipTangentY));
	}

	// --- Cara inferior y tapas laterales (no se ven, solo dan grosor a la colisión) ---
	const float OuterL = static_cast<float>(Profile[0].X);
	const float OuterR = static_cast<float>(Profile[P - 1].X);
	const FVector BottomL = Center + Right * OuterL - Up * RoadThickness;
	const FVector BottomR = Center + Right * OuterR - Up * RoadThickness;
	const FVector TopL = Center + Right * Profile[0].X + Up * Profile[0].Y;
	const FVector TopR = Center + Right * Profile[P - 1].X + Up * Profile[P - 1].Y;

	// Orden: BL (P), BR (P+1), LT (P+2), LB (P+3), RT (P+4), RB (P+5)
	Vertices.Add(BottomL); Normals.Add(FVector::DownVector); UVs.Add(FVector2D(0.f, V)); Tangents.Add(FProcMeshTangent(Right, false));
	Vertices.Add(BottomR); Normals.Add(FVector::DownVector); UVs.Add(FVector2D(1.f, V)); Tangents.Add(FProcMeshTangent(Right, false));
	Vertices.Add(TopL);    Normals.Add(-Right);              UVs.Add(FVector2D(0.f, V)); Tangents.Add(FProcMeshTangent(Up, false));
	Vertices.Add(BottomL); Normals.Add(-Right);              UVs.Add(FVector2D(0.1f, V)); Tangents.Add(FProcMeshTangent(Up, false));
	Vertices.Add(TopR);    Normals.Add(Right);               UVs.Add(FVector2D(0.f, V)); Tangents.Add(FProcMeshTangent(Up, false));
	Vertices.Add(BottomR); Normals.Add(Right);               UVs.Add(FVector2D(0.1f, V)); Tangents.Add(FProcMeshTangent(Up, false));
}

// Construye un tramo: las filas [Chunk * K, Chunk * K + K]. Tramos vecinos comparten la fila del borde,
// y como las normales y el perfil dependen solo del índice global de la fila, la unión es continua.
void ARoadActor::BuildChunk(int32 ChunkIndex)
{
	const int32 K = FMath::Max(ChunkSegments, 1);
	const int32 FirstRow = ChunkIndex * K;
	const int32 LastRow = FirstRow + K;

	ExtendPathTo(LastRow + 1);

	Vertices.Reset();
	Triangles.Reset();
	Normals.Reset();
	UVs.Reset();
	Tangents.Reset();

	TArray<FVector2D> Profile;

	for (int32 r = 0; r <= K; ++r)
	{
		const int32 G = FirstRow + r;
		const FRoadRow& Row = RowAt(G);
		const FVector PrevC = RowAt(G - 1).Center;
		const FVector NextC = RowAt(G + 1).Center;

		const FVector Forward = (NextC - PrevC).GetSafeNormal();
		const FVector Right = FRotator(0.f, Row.Yaw, 0.f).RotateVector(FVector::RightVector);

		BuildProfile(G, Profile);
		const int32 P = Profile.Num();
		const int32 VertsPerRow = P + 6;

		AddRoadRow(Row.Center, Forward, Right, Row.Along, Profile);

		if (r == 0)
		{
			continue;
		}

		const int32 PrevBase = (r - 1) * VertsPerRow;
		const int32 CurBase = r * VertsPerRow;

		// Superficie visible: un quad entre cada par de puntos del perfil
		for (int32 j = 0; j < P - 1; ++j)
		{
			AddQuad(PrevBase + j, PrevBase + j + 1, CurBase + j + 1, CurBase + j);
		}

		const int32 BL = P, BR = P + 1, LT = P + 2, LB = P + 3, RT = P + 4, RB = P + 5;
		AddQuad(PrevBase + BL, CurBase + BL, CurBase + BR, PrevBase + BR); // abajo
		AddQuad(CurBase + LB, PrevBase + LB, PrevBase + LT, CurBase + LT); // tapa izquierda
		AddQuad(PrevBase + RB, CurBase + RB, CurBase + RT, PrevBase + RT); // tapa derecha
	}

	// Un componente propio por tramo: así la colisión se recalcula solo para ese tramo
	UProceduralMeshComponent* Comp = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
	Comp->bUseAsyncCooking = false; // la colisión existe desde el primer frame
	Comp->bUseComplexAsSimpleCollision = true;
	Comp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Comp->SetupAttachment(RoadRoot);
	Comp->RegisterComponent();

	Comp->CreateMeshSection(
		0, Vertices, Triangles, Normals, UVs,
		TArray<FColor>(), Tangents,
		true /* crear colisión */);

	if (RoadMaterial)
	{
		Comp->SetMaterial(0, RoadMaterial);
	}

	ChunkMeshes.Add(ChunkIndex, Comp);
}