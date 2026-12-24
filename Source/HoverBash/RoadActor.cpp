#include "RoadActor.h"
#include "ProceduralMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace
{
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
	Generate();
}

void ARoadActor::BeginPlay()
{
	Super::BeginPlay();
	Generate();
}

const FRoadRow& ARoadActor::RowAt(int32 GlobalRow) const
{
	const int32 Clamped = FMath::Clamp(GlobalRow, RowBase, LastRowIndex());
	return Rows[Clamped - RowBase];
}

float ARoadActor::GetMaxLateralExtent() const
{
	return RoadWidth * 0.5f + WallLean * (1.f + WallIrregularity) + LedgeWidth;
}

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
		const FRoadRow Last = Rows.Last();

		FRoadRow NewRow;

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

bool ARoadActor::GetRoadFrameAtLocation(const FVector& WorldLocation, FVector& OutCenter, FVector& OutForward) const
{
	if (Rows.Num() < 2)
	{
		return false;
	}

	const FTransform& Xf = GetActorTransform();
	const FVector P = Xf.InverseTransformPosition(WorldLocation);
	const int32 Nearest = FindNearestRowLocal(P);
	const int32 Last = LastRowIndex();

	FVector BestCenter = RowAt(Nearest).Center;
	FVector BestDir = FVector::ZeroVector;
	double BestDistSq = TNumericLimits<double>::Max();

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
			BestCenter = FMath::Lerp(A.Center, B.Center, T);
			BestDir = B.Center - A.Center;
		}
	}

	BestDir.Z = 0.f;
	BestDir = Xf.TransformVectorNoScale(BestDir);
	BestDir.Z = 0.f;
	if (BestDir.IsNearlyZero())
	{
		return false;
	}

	OutCenter = Xf.TransformPosition(BestCenter);
	OutForward = BestDir.GetSafeNormal();
	return true;
}

float ARoadActor::GetLateralOffsetAtLocation(const FVector& WorldLocation) const
{
	FVector Center;
	FVector Forward;
	if (!GetRoadFrameAtLocation(WorldLocation, Center, Forward))
	{
		return 0.f;
	}

	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const FVector Delta = WorldLocation - Center;
	return static_cast<float>(Delta.X * Right.X + Delta.Y * Right.Y);
}

bool ARoadActor::GetRoadSampleAtDistance(float Along, float LateralOffset, FVector& OutLocation, FVector& OutForward)
{
	if (Rows.Num() < 2)
	{
		return false;
	}

	const float TargetAlong = FMath::Max(Along, Rows[0].Along);
	if (TargetAlong - Rows.Last().Along > 200000.f)
	{
		return false;
	}

	int32 Guard = 0;
	while (Rows.Last().Along < TargetAlong && Guard < 64)
	{
		const int32 Missing = FMath::CeilToInt((TargetAlong - Rows.Last().Along) / FMath::Max(SegmentLength, 1.f));
		ExtendPathTo(LastRowIndex() + FMath::Max(1, Missing));
		++Guard;
	}

	int32 Lo = 0;
	int32 Hi = Rows.Num() - 1;
	while (Lo < Hi)
	{
		const int32 Mid = (Lo + Hi) / 2;
		if (Rows[Mid].Along < TargetAlong)
		{
			Lo = Mid + 1;
		}
		else
		{
			Hi = Mid;
		}
	}

	const int32 B = FMath::Max(Lo, 1);
	const FRoadRow& RowA = Rows[B - 1];
	const FRoadRow& RowB = Rows[B];
	const float Span = RowB.Along - RowA.Along;
	const float T = Span > KINDA_SMALL_NUMBER ? FMath::Clamp((TargetAlong - RowA.Along) / Span, 0.f, 1.f) : 0.f;

	const FVector Center = FMath::Lerp(RowA.Center, RowB.Center, T);
	FVector Dir = RowB.Center - RowA.Center;
	Dir.Z = 0.f;
	if (Dir.IsNearlyZero())
	{
		return false;
	}
	Dir = Dir.GetSafeNormal();

	const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir);
	const FTransform& Xf = GetActorTransform();

	OutLocation = Xf.TransformPosition(Center + Right * LateralOffset);
	FVector Forward = Xf.TransformVectorNoScale(Dir);
	Forward.Z = 0.f;
	OutForward = Forward.GetSafeNormal();
	return true;
}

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
	ChunksBuiltTotal = 0;
	ChunksDeletedTotal = 0;
}

void ARoadActor::Generate()
{
	ResetAll();

	for (int32 c = 0; c <= ChunksAhead; ++c)
	{
		BuildChunk(c);
	}
}

void ARoadActor::UpdateChunks(int32 PlayerChunk)
{
	const int32 K = FMath::Max(ChunkSegments, 1);
	const int32 First = FMath::Max(0, PlayerChunk - ChunksBehind);
	const int32 Last = PlayerChunk + ChunksAhead;

	for (auto It = ChunkMeshes.CreateIterator(); It; ++It)
	{
		if (It.Key() < First)
		{
			if (IsValid(It.Value()))
			{
				It.Value()->DestroyComponent();
			}
			It.RemoveCurrent();
			++ChunksDeletedTotal;
		}
	}

	int32 Built = 0;
	for (int32 c = First; c <= Last && Built < FMath::Max(MaxChunksPerTick, 1); ++c)
	{
		if (!ChunkMeshes.Contains(c))
		{
			if (RowBase > 0 && c * K - 1 < RowBase)
			{
				continue;
			}
			BuildChunk(c);
			++Built;
		}
	}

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

	if (bDebugStreaming && GEngine)
	{
		int32 MinChunk = MAX_int32;
		int32 MaxChunk = MIN_int32;
		for (const TPair<int32, UProceduralMeshComponent*>& Pair : ChunkMeshes)
		{
			MinChunk = FMath::Min(MinChunk, Pair.Key);
			MaxChunk = FMath::Max(MaxChunk, Pair.Key);
		}
		GEngine->AddOnScreenDebugMessage(10, 0.f, FColor::Green,
			FString::Printf(TEXT("Terreno: jugador en tramo %d  |  vivos %d (del %d al %d)  |  construidos %d  borrados %d  |  filas en memoria %d"),
				PlayerChunk, ChunkMeshes.Num(), ChunkMeshes.Num() > 0 ? MinChunk : 0, ChunkMeshes.Num() > 0 ? MaxChunk : 0,
				ChunksBuiltTotal, ChunksDeletedTotal, Rows.Num()));
	}
}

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

void ARoadActor::BuildProfile(int32 Row, TArray<FVector2D>& Out) const
{
	const int32 N = FMath::Max(WallPoints, 2);
	const float Half = RoadWidth * 0.5f;

	Out.SetNum(2 * N + 6);

	Out[N + 2] = FVector2D(-Half, 0.f);
	Out[N + 3] = FVector2D(Half, 0.f);

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float S = (Side == 0) ? -1.f : 1.f;

		const float HeightScale = 1.f + WallHeightVariation
			* FMath::PerlinNoise1D(Row * 0.05f + Seed * 0.51f + Side * 37.f);
		const float TopHeight = WallHeight * HeightScale;

		float TopLat = Half;
		float TopH = 0.f;

		for (int32 k = 1; k <= N; ++k)
		{
			const float T = static_cast<float>(k) / N;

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

void ARoadActor::AddRoadRow(const FVector& Center, const FVector& Forward, const FVector& Right,
	float Along, const TArray<FVector2D>& Profile)
{
	const int32 P = Profile.Num();
	const FVector Up = FVector::UpVector;
	const float V = Along / TileSize;

	float Arc = 0.f;

	for (int32 j = 0; j < P; ++j)
	{
		if (j > 0)
		{
			Arc += static_cast<float>(FVector2D::Distance(Profile[j], Profile[j - 1]));
		}

		const FVector Pos = Center + Right * Profile[j].X + Up * Profile[j].Y;

		const FVector2D& A = Profile[FMath::Max(j - 1, 0)];
		const FVector2D& B = Profile[FMath::Min(j + 1, P - 1)];
		const FVector T = (Right * (B.X - A.X) + Up * (B.Y - A.Y)).GetSafeNormal();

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

	const float OuterL = static_cast<float>(Profile[0].X);
	const float OuterR = static_cast<float>(Profile[P - 1].X);
	const FVector BottomL = Center + Right * OuterL - Up * RoadThickness;
	const FVector BottomR = Center + Right * OuterR - Up * RoadThickness;
	const FVector TopL = Center + Right * Profile[0].X + Up * Profile[0].Y;
	const FVector TopR = Center + Right * Profile[P - 1].X + Up * Profile[P - 1].Y;

	Vertices.Add(BottomL); Normals.Add(FVector::DownVector); UVs.Add(FVector2D(0.f, V)); Tangents.Add(FProcMeshTangent(Right, false));
	Vertices.Add(BottomR); Normals.Add(FVector::DownVector); UVs.Add(FVector2D(1.f, V)); Tangents.Add(FProcMeshTangent(Right, false));
	Vertices.Add(TopL);    Normals.Add(-Right);              UVs.Add(FVector2D(0.f, V)); Tangents.Add(FProcMeshTangent(Up, false));
	Vertices.Add(BottomL); Normals.Add(-Right);              UVs.Add(FVector2D(0.1f, V)); Tangents.Add(FProcMeshTangent(Up, false));
	Vertices.Add(TopR);    Normals.Add(Right);               UVs.Add(FVector2D(0.f, V)); Tangents.Add(FProcMeshTangent(Up, false));
	Vertices.Add(BottomR); Normals.Add(Right);               UVs.Add(FVector2D(0.1f, V)); Tangents.Add(FProcMeshTangent(Up, false));
}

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

		for (int32 j = 0; j < P - 1; ++j)
		{
			AddQuad(PrevBase + j, PrevBase + j + 1, CurBase + j + 1, CurBase + j);
		}

		const int32 BL = P, BR = P + 1, LT = P + 2, LB = P + 3, RT = P + 4, RB = P + 5;
		AddQuad(PrevBase + BL, CurBase + BL, CurBase + BR, PrevBase + BR);
		AddQuad(CurBase + LB, PrevBase + LB, PrevBase + LT, CurBase + LT);
		AddQuad(PrevBase + RB, CurBase + RB, CurBase + RT, PrevBase + RT);
	}

	UProceduralMeshComponent* Comp = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
	Comp->bUseAsyncCooking = false;
	Comp->bUseComplexAsSimpleCollision = true;
	Comp->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Comp->SetupAttachment(RoadRoot);
	Comp->RegisterComponent();

	Comp->CreateMeshSection(
		0, Vertices, Triangles, Normals, UVs,
		TArray<FColor>(), Tangents,
		true);

	if (RoadMaterial)
	{
		Comp->SetMaterial(0, RoadMaterial);
	}

	ChunkMeshes.Add(ChunkIndex, Comp);
	++ChunksBuiltTotal;
}