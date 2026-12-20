#include "MapReport.h"
#include "Camera/PlayerCameraManager.h"
#include "EditorViewportClient.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "IAssetViewport.h"
#include "LevelEditor.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"

namespace MapReports
{
FString Root()
{
    return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("MapReports"));
}

bool Capture(FShot& S, FString& Error)
{
    auto Active = FModuleManager::LoadModuleChecked<FLevelEditorModule>("LevelEditor").GetFirstActiveViewport();
    FViewport* V = Active ? Active->GetActiveViewport() : nullptr;
    UWorld* World = V && V->GetClient() ? V->GetClient()->GetWorld() : nullptr;
    if (!World || !V->GetRenderTargetTexture().IsValid())
    {
        Error = TEXT("Focus a rendered Level Editor viewport and try again.");
        return false;
    }
    S.Size = V->GetRenderTargetTextureSizeXY();
    if (S.Size.GetMin() < 8 || S.Size.GetMax() > 16384 || int64(S.Size.X)*S.Size.Y > 40000000)
    {
        Error = TEXT("Resize the viewport to between 8 pixels per side and 40 megapixels.");
        return false;
    }
    S.Time = FDateTime::UtcNow();
    S.Map = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
    FEditorViewportClient& Client = Active->GetAssetViewportClient();
    if (V->GetClient() == &Client)
    {
        S.Mode = World->WorldType == EWorldType::PIE ? TEXT("simulate") : TEXT("editor");
        S.Camera = Client.GetViewLocation();
        S.Rotation = Client.GetViewRotation();
        S.FOV = Client.ViewFOV;
        S.OrthoZoom = Client.GetOrthoZoom();
        S.Projection = Client.IsPerspective() ? TEXT("perspective") : TEXT("orthographic");
    }
    else
    {
        APlayerController* PC = World->GetFirstPlayerController();
        if (!PC || !PC->PlayerCameraManager || World->GetGameViewport() != V->GetClient())
        {
            Error = TEXT("Use the level viewport or Play > Selected Viewport with a player camera.");
            return false;
        }
        S.Mode = TEXT("play_in_editor");
        const auto& POV = PC->PlayerCameraManager->GetCameraCacheView();
        S.Projection = POV.ProjectionMode == ECameraProjectionMode::Perspective ? TEXT("perspective") : TEXT("orthographic");
        S.Camera = POV.Location;
        S.Rotation = POV.Rotation;
        S.FOV = POV.FOV;
        S.OrthoZoom = POV.OrthoWidth;
        if (APawn* Pawn = PC->GetPawn()) S.Pawn = Pawn->GetActorLocation();
    }
    if (!GetViewportScreenShot(V, S.Pixels) || S.Pixels.Num() != S.Size.X*S.Size.Y)
    {
        Error = TEXT("Could not read the viewport. Wait for rendering to finish and try again.");
        return false;
    }
    for (auto& Pixel : S.Pixels) Pixel.A = 255;
    SnapshotProps(*Active,S);
    return true;
}

TArray<FVector2f> FMark::Outline() const
{
    const FVector2f A = Low(), B = High();
    if (!bRound) return { A, {B.X,A.Y}, B, {A.X,B.Y}, A };
    TArray<FVector2f> Points;
    const FVector2f Center = (A+B)*.5f, Radii = (B-A)*.5f;
    const int32 Count = FMath::Clamp(FMath::CeilToInt(Radii.GetMax()*.5f), 48, 512);
    for (int32 I=0; I<Count; ++I)
    {
        const float T = UE_TWO_PI*I/Count;
        Points.Add(Center + Radii*FVector2f(FMath::Cos(T), FMath::Sin(T)));
    }
    const FVector2f First = Points[0];
    Points.Add(First);
    return Points;
}

// Draw the same polyline used by Slate, in original image coordinates.
static void StrokeLine(TArray<FColor>& Pixels, FIntPoint Size, const TArray<FVector2f>& Path, float Width, FColor Color)
{
    const float R = Width*.5f + .5f;
    for (int32 I=1; I<Path.Num(); ++I)
    {
        const FVector2f A = Path[I-1], B = Path[I], Delta = B-A;
        const float Denom = FMath::Max(Delta.SizeSquared(), UE_SMALL_NUMBER);
        const FVector2f Min = A.ComponentMin(B), Max = A.ComponentMax(B);
        const int32 X0 = FMath::Max(0, FMath::FloorToInt(Min.X-R));
        const int32 Y0 = FMath::Max(0, FMath::FloorToInt(Min.Y-R));
        const int32 X1 = FMath::Min(Size.X, FMath::CeilToInt(Max.X+R));
        const int32 Y1 = FMath::Min(Size.Y, FMath::CeilToInt(Max.Y+R));
        for (int32 Y=Y0; Y<Y1; ++Y)
        for (int32 X=X0; X<X1; ++X)
        {
            const FVector2f Offset = FVector2f(X+.5f,Y+.5f)-A;
            const float T = FMath::Clamp((Offset | Delta)/Denom, 0.f, 1.f);
            const float Coverage = R - (Offset-Delta*T).Size();
            if (Coverage <= 0) continue;
            FColor& Pixel = Pixels[Y*Size.X+X];
            if (Coverage >= 1) Pixel = Color;
            else
            {
                Pixel.R = FMath::RoundToInt(FMath::Lerp(float(Pixel.R),float(Color.R),Coverage));
                Pixel.G = FMath::RoundToInt(FMath::Lerp(float(Pixel.G),float(Color.G),Coverage));
                Pixel.B = FMath::RoundToInt(FMath::Lerp(float(Pixel.B),float(Color.B),Coverage));
            }
        }
    }
}

using FObj = TSharedRef<FJsonObject>;
static FObj VectorJson(const FVector& V)
{
    auto O = MakeShared<FJsonObject>();
    O->SetNumberField(TEXT("x"),V.X);
    O->SetNumberField(TEXT("y"),V.Y);
    O->SetNumberField(TEXT("z"),V.Z);
    return O;
}

bool Save(const FShot& S, const TArray<FMark>& Marks, const FString& Note, FString& Folder, FString& Error)
{
    const FString Id = S.Time.ToString(TEXT("%Y%m%d-%H%M%SZ-")) + FGuid::NewGuid().ToString().Left(10);
    Folder = Root() / Id;
    auto& Files = IFileManager::Get();
    if (Files.DirectoryExists(*Folder) || !Files.MakeDirectory(*Folder,true))
    {
        Error = TEXT("Cannot create ") + Folder;
        return false;
    }
    auto WritePNG = [&](const TCHAR* Name, const TArray<FColor>& Pixels)
    {
        TArray64<uint8> Bytes;
        FImageUtils::PNGCompressImageArray(S.Size.X,S.Size.Y,Pixels,Bytes);
        return !Bytes.IsEmpty() && FFileHelper::SaveArrayToFile(Bytes, *(Folder / Name));
    };
    auto Data = MakeShared<FJsonObject>();
    Data->SetNumberField(TEXT("schema_version"),1);
    Data->SetStringField(TEXT("id"),Id);
    Data->SetStringField(TEXT("status"),TEXT("open"));
    Data->SetStringField(TEXT("project"),FApp::GetProjectName());
    Data->SetStringField(TEXT("captured_utc"),S.Time.ToIso8601());
    Data->SetStringField(TEXT("map"),S.Map);
    Data->SetStringField(TEXT("mode"),S.Mode);
    Data->SetStringField(TEXT("note"),Note);
    Data->SetObjectField(TEXT("camera_location_cm"), VectorJson(S.Camera));
    auto Rot = MakeShared<FJsonObject>();
    Rot->SetNumberField(TEXT("pitch"),S.Rotation.Pitch);
    Rot->SetNumberField(TEXT("yaw"),S.Rotation.Yaw);
    Rot->SetNumberField(TEXT("roll"),S.Rotation.Roll);
    Data->SetObjectField(TEXT("camera_rotation_deg"),Rot);
    Data->SetStringField(TEXT("projection"),S.Projection);
    if (S.Projection == TEXT("perspective")) Data->SetNumberField(TEXT("fov_deg"),S.FOV);
    else Data->SetNumberField(S.Mode == TEXT("play_in_editor") ? TEXT("ortho_width_cm") : TEXT("editor_ortho_zoom"),S.OrthoZoom);
    if (S.Pawn.IsSet()) Data->SetObjectField(TEXT("player_location_cm"),VectorJson(S.Pawn.GetValue()));
    Data->SetNumberField(TEXT("width_px"),S.Size.X);
    Data->SetNumberField(TEXT("height_px"),S.Size.Y);
    Data->SetStringField(TEXT("original"),TEXT("original.png"));
    Data->SetStringField(TEXT("annotated"),TEXT("marked.png"));
    Data->SetStringField(TEXT("annotation_coordinates"),TEXT("pixels from top left, x right, y down"));
    TArray<TSharedPtr<FJsonValue>> Shapes;
    TArray<FColor> Marked = S.Pixels;
    for (const FMark& Mark : Marks)
    {
        const auto Path = Mark.Outline();
        StrokeLine(Marked,S.Size,Path,S.Stroke()*1.75f,FColor(24,18,24));
        StrokeLine(Marked,S.Size,Path,S.Stroke(),Ink);
        const FVector2f A = Mark.Low(), Extent = Mark.High()-A;
        auto Shape = MakeShared<FJsonObject>();
        Shape->SetStringField(TEXT("shape"),Mark.bRound ? TEXT("ellipse") : TEXT("rectangle"));
        Shape->SetNumberField(TEXT("x"),A.X);
        Shape->SetNumberField(TEXT("y"),A.Y);
        Shape->SetNumberField(TEXT("width"),Extent.X);
        Shape->SetNumberField(TEXT("height"),Extent.Y);
        Shapes.Add(MakeShared<FJsonValueObject>(Shape));
    }
    Data->SetArrayField(TEXT("annotations"),Shapes);
    FString Json;
    FString Summary = FString::Printf(
        TEXT("# Map issue %s\n\n%s\n\n![Annotated view](marked.png)\n\n[Original](original.png) | [Camera and marks](report.json)\n\n")
        TEXT("- Map %s (%s)\n- Camera in cm %s\n- Rotation in degrees %s\n- Captured %s\n"),
        *Id,*Note,*S.Map,*S.Mode,*S.Camera.ToString(),*S.Rotation.ToString(),*S.Time.ToIso8601());
    if (S.Target.Valid())
    {
        const auto& P = S.Target;
        auto Prop = MakeShared<FJsonObject>();
        Prop->SetStringField(TEXT("actor_label"),P.Label);
        Prop->SetStringField(TEXT("actor_path"),P.Path);
        Prop->SetStringField(TEXT("actor_class"),P.Class);
        if (!P.Guid.IsEmpty()) Prop->SetStringField(TEXT("actor_guid"),P.Guid);
        Prop->SetObjectField(TEXT("actor_location_cm"),VectorJson(P.Location));
        if (!P.Component.IsEmpty()) Prop->SetStringField(TEXT("component"),P.Component);
        if (!P.Mesh.IsEmpty()) Prop->SetStringField(TEXT("mesh_asset"),P.Mesh);
        if (P.Instance>=0) Prop->SetNumberField(TEXT("instance_index"),P.Instance);
        Prop->SetNumberField(TEXT("x_px"),S.TargetPixel.X);
        Prop->SetNumberField(TEXT("y_px"),S.TargetPixel.Y);
        Prop->SetStringField(TEXT("method"),P.Impact.IsSet() ? TEXT("visibility_trace") : TEXT("editor_hit_proxy"));
        if (P.Impact.IsSet()) Prop->SetObjectField(TEXT("impact_cm"),VectorJson(P.Impact.GetValue()));
        Data->SetObjectField(TEXT("target_prop"),Prop);
        Summary += FString::Printf(TEXT("\n## Target (cyan ring)\n\n- Actor %s\n- Path %s\n- Class %s\n- Actor location in cm %s\n"),
            *P.Label,*P.Path,*P.Class,*P.Location.ToString());
        if (!P.Component.IsEmpty()) Summary += TEXT("- Component ") + P.Component + TEXT("\n");
        if (!P.Mesh.IsEmpty()) Summary += TEXT("- Mesh ") + P.Mesh + TEXT("\n");
        if (P.Instance>=0) Summary += FString::Printf(TEXT("- Instance %d\n"),P.Instance);
        const auto Ring = S.Pin().Outline();
        StrokeLine(Marked,S.Size,Ring,S.Stroke()*1.75f,FColor::Black);
        StrokeLine(Marked,S.Size,Ring,S.Stroke(),PinColor);
    }
    // Publish the manifest last. Agents only pick up completed reports.
    const auto UTF8 = FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM;
    if (FJsonSerializer::Serialize(Data,TJsonWriterFactory<>::Create(&Json)) &&
        WritePNG(TEXT("original.png"),S.Pixels) && WritePNG(TEXT("marked.png"),Marked) &&
        FFileHelper::SaveStringToFile(Summary,*(Folder / TEXT("report.md")),UTF8) &&
        FFileHelper::SaveStringToFile(Json,*(Folder / TEXT("report.tmp")),UTF8) &&
        Files.Move(*(Folder / TEXT("report.json")),*(Folder / TEXT("report.tmp")),false))
        return true;
    Error = TEXT("Save failed. Check free space and write access to ") + Root();
    Files.DeleteDirectory(*Folder,false,true);
    return false;
}
}
