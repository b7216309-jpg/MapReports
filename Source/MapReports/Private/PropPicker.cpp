#include "MapReport.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EditorViewportClient.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "IAssetViewport.h"
#include "UnrealClient.h"

namespace MapReports
{
FString FProp::Display() const
{
    FString Text = Label;
    const FString Name = FPaths::GetExtension(Mesh);
    if (!Name.IsEmpty() && Name != Label) Text += TEXT("   /   ") + Name;
    if (Instance >= 0) Text += FString::Printf(TEXT("   /   Instance %d"),Instance);
    return Text;
}

static FProp Describe(AActor* Actor,const UPrimitiveComponent* Component,int32 Instance = INDEX_NONE)
{
    FProp P;
    if (!IsValid(Actor)) return P;
    P.Label = Actor->GetActorLabel(false);
    if (P.Label.IsEmpty()) P.Label = Actor->GetName();
    P.Path = Actor->GetPathName();
    P.Class = Actor->GetClass()->GetPathName();
    P.Location = Actor->GetActorLocation();
    if (Actor->GetActorGuid().IsValid()) P.Guid = Actor->GetActorGuid().ToString(EGuidFormats::DigitsWithHyphens);
    if (IsValid(Component))
    {
        P.Component = Component->GetName();
        if (const auto* SM = Cast<UStaticMeshComponent>(Component))
        {
            if (SM->GetStaticMesh()) P.Mesh = SM->GetStaticMesh()->GetPathName();
            if (SM->IsA<UInstancedStaticMeshComponent>()) P.Instance = Instance;
        }
        else if (const auto* SK = Cast<USkeletalMeshComponent>(Component))
        {
            if (SK->GetSkeletalMeshAsset()) P.Mesh = SK->GetSkeletalMeshAsset()->GetPathName();
        }
    }
    return P;
}

static FProp FromColor(FColor Color)
{
    HHitProxy* H = GetHitProxyById(FHitProxyId(Color));
    if (auto* A = HitProxyCast<HActor>(H)) return Describe(A->Actor.Get(),A->PrimComponent.Get());
    if (auto* I = HitProxyCast<HInstancedStaticMeshInstance>(H))
    {
        if (IsValid(I->Component.Get())) return Describe(I->Component->GetOwner(),I->Component.Get(),I->InstanceIndex);
    }
    return {};
}

static const TArray<FColor>* EditorMap(FViewport* V)
{
    const FIntPoint Size = V->GetSizeXY();
    if (Size.GetMin()<8 || !V->GetRenderTargetTexture().IsValid() || Size != V->GetRenderTargetTextureSizeXY()) return nullptr;
    const auto& Data = V->GetRawHitProxyData(FIntRect(FIntPoint::ZeroValue,Size));
    return Data.Num() == int64(Size.X)*Size.Y ? &Data : nullptr;
}

FProp LiveAim(IAssetViewport& Active)
{
    auto* V = Active.GetActiveViewport();
    if (!V || !V->GetClient()) return {};
    if (V->GetClient() == &Active.GetAssetViewportClient())
    {
        const auto* Data = EditorMap(V);
        auto Size = V->GetSizeXY();
        if (!Data) return {};
        return FromColor((*Data)[Size.X*(Size.Y/2)+Size.X/2]);
    }
    auto* World = V->GetClient()->GetWorld();
    if (!World || World->GetGameViewport()!=V->GetClient()) return {};
    auto* PC = World->GetFirstPlayerController();
    if (!PC || !PC->PlayerCameraManager) return {};
    const auto& POV = PC->PlayerCameraManager->GetCameraCacheView();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(MapReportAim),true,PC->GetPawn());
    FHitResult Hit;
    if (!World->LineTraceSingleByChannel(Hit,POV.Location,POV.Location+POV.Rotation.Vector()*1000000.,
        ECC_Visibility,Params)) return {};
    FProp P = Describe(Hit.GetActor(),Hit.GetComponent(),Hit.Item);
    P.Impact = Hit.ImpactPoint;
    return P;
}

void SnapshotProps(IAssetViewport& Active,FShot& S)
{
    auto* V = Active.GetActiveViewport();
    if (V->GetClient() != &Active.GetAssetViewportClient())
    {
        S.Center = LiveAim(Active);
        return;
    }
    // Resolve each distinct proxy now. The viewport and its actors can change while the report is open.
    const auto* Data = EditorMap(V);
    if (!Data || Data->Num()!=S.Pixels.Num()) return;
    S.PickMap = *Data;
    FColor Previous;
    for (int32 I=0; I<S.PickMap.Num(); ++I)
    {
        const FColor Color = S.PickMap[I];
        if (I && Previous==Color) continue;
        Previous = Color;
        if (!S.Props.Contains(Color)) S.Props.Add(Color,FromColor(Color));
    }
    S.Center = S.Props.FindChecked(S.PickMap[S.Size.X*(S.Size.Y/2)+S.Size.X/2]);
}

void FShot::Aim()
{
    Target = Center;
    TargetPixel = FVector2f(Size.X/2,Size.Y/2);
    bMiss = !Target.Valid();
    bPicking = bMiss && !PickMap.IsEmpty();
}

void FShot::Pick(FVector2f P)
{
    const int32 X = FMath::FloorToInt(P.X), Y = FMath::FloorToInt(P.Y);
    if (X<0 || Y<0 || X>=Size.X || Y>=Size.Y || PickMap.IsEmpty()) return;
    TargetPixel = FVector2f(X,Y);
    Target = Props.FindChecked(PickMap[Y*Size.X+X]);
    bMiss = bPicking = !Target.Valid();
}

FMark FShot::Pin() const
{
    const FVector2f R(Stroke()*4.f,Stroke()*4.f);
    return {TargetPixel-R, TargetPixel+R, true};
}
}
