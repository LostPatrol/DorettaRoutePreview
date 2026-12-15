// Editor-only declarations. Runtime objects and functions come from /Script/FSD.
#pragma once
#include "CoreMinimal.h"
#include "AIController.h"
#include "Components/StaticMeshComponent.h"
#include "StockEscort.generated.h"

UENUM(BlueprintType)
enum class EEscortMissionState : uint8
{
    Stationary, Moving, WaitingForFuel, FinalEvent, Finished, ShellCracked, VehicleDead, InGarage
};

UCLASS()
class AEscortMule : public APawn
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly)
    EEscortMissionState State;
};

UCLASS()
class AEscortMuleAIController : public AAIController
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure)
    void GetFullPath(TArray<FVector>& outPath) const { outPath.Reset(); }

};

UCLASS(meta=(BlueprintSpawnableComponent))
class UTerrainScannerStaticMesh : public UStaticMeshComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite)
    bool bVisibleAtBeginPlay;

    UPROPERTY(BlueprintReadOnly)
    bool bVisibleOnScanner;

    UFUNCTION(BlueprintCallable)
    void SetVisibleOnScanner(bool InShowOnScanner) {}
};

UCLASS()
class ATerrainScannerItem : public AActor
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly)
    bool IsLookingAtMap;
};
