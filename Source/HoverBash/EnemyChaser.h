#pragma once

#include "CoreMinimal.h"
#include "EnemyBase.h"
#include "EnemyChaser.generated.h"

UCLASS(Blueprintable)
class HOVERBASH_API AEnemyChaser : public AEnemyBase
{
	GENERATED_BODY()

public:
	AEnemyChaser();

	UFUNCTION(BlueprintPure, Category = "Enemy|Chaser")
	bool IsAttached() const { return bAttached; }

	UFUNCTION(BlueprintPure, Category = "Enemy|Chaser")
	bool IsFallingBack() const { return bFallingBack; }

protected:
	virtual void UpdateMovement(float DeltaTime) override;

	virtual void ChasePlayer(float DeltaTime);
	virtual void FollowPlayerAttached(float DeltaTime);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float LeadTime = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float ClosingGain = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float MaxChaseSpeed = 12000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float OvertakeTolerance = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float FallBackResumeDistance = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float FallBackSpeed = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float AttachDistance = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float DetachDistance = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float AttachRadius = 80.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Chaser", meta = (ClampMin = "0"))
	float AttachFollowSpeed = 15.f;

private:
	bool bAttached = false;
	bool bFallingBack = false;
	FVector AttachOffset = FVector::ZeroVector;
};