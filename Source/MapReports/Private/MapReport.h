#pragma once
#include "CoreMinimal.h"

class IAssetViewport;
namespace MapReports
{
struct FMark
{
    FVector2f Start, End;
    bool bRound;
    FVector2f Low() const { return Start.ComponentMin(End); }
    FVector2f High() const { return Start.ComponentMax(End); }
    TArray<FVector2f> Outline() const;
};

struct FProp
{
    FString Label, Path, Class, Guid, Component, Mesh;
    FVector Location = FVector::ZeroVector;
    int32 Instance = INDEX_NONE;
    TOptional<FVector> Impact;
    bool Valid() const { return !Path.IsEmpty(); }
    FString Display() const;
};

struct FShot
{
    FIntPoint Size = FIntPoint::ZeroValue;
    TArray<FColor> Pixels;
    FString Map, Mode, Projection;
    FVector Camera = FVector::ZeroVector;
    FRotator Rotation = FRotator::ZeroRotator;
    TOptional<FVector> Pawn;
    float FOV = 0, OrthoZoom = 0;
    FDateTime Time;
    TArray<FColor> PickMap;
    TMap<FColor,FProp> Props;
    FProp Center, Target;
    FVector2f TargetPixel = FVector2f::ZeroVector;
    bool bMiss = false;
    bool bPicking = false;
    void Pick(FVector2f P);
    void Aim();
    FMark Pin() const;
    float Stroke() const { return FMath::Clamp(Size.GetMin() / 280.f, 2.f, 14.f); }
};

inline const FColor PinColor(34,225,247);
void SnapshotProps(IAssetViewport& Active,FShot& S);
FProp LiveAim(IAssetViewport& Active);
inline const FColor Ink(255, 75, 58);
FString Root();
bool Capture(FShot& Shot, FString& Error);
bool Save(const FShot& Shot, const TArray<FMark>& Marks, const FString& Note, FString& Folder, FString& Error);
void Show(TSharedRef<FShot> Shot);
}
