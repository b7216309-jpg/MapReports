#pragma once
#include "MapReport.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"
#include "UObject/StrongObjectPtr.h"

namespace MapReports
{
class SMapCanvas final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMapCanvas) {}
    SLATE_END_ARGS()
    TArray<FMark> Marks;
    bool bRound = false;
    void Construct(const FArguments&, TSharedRef<FShot> InShot)
    {
        Shot = InShot;
        Size = FVector2f(Shot->Size.X, Shot->Size.Y);
        const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Shot->Pixels.GetData()),
            int64(Shot->Pixels.Num())*sizeof(FColor));
        Texture.Reset(UTexture2D::CreateTransient(Shot->Size.X,Shot->Size.Y,PF_B8G8R8A8,NAME_None,Bytes));
        if (Texture.IsValid())
        {
            Texture->SRGB = true;
            Texture->UpdateResource();
            Brush.SetResourceObject(Texture.Get());
            Brush.DrawAs = ESlateBrushDrawType::Image;
            Brush.ImageSize = Size;
        }
        SetCursor(EMouseCursor::Crosshairs);
        SetClipping(EWidgetClipping::ClipToBounds);
    }
    bool Ready() const { return Texture.IsValid(); }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(640,360); }

    struct FFit
    {
        FVector2f Offset;
        float Scale;
    };
    FFit Fit(const FGeometry& G) const
    {
        const FVector2f Available(G.GetLocalSize());
        const float Scale = FMath::Max(.0001f,(Available/Size).GetMin());
        return {(Available-Size*Scale)*.5f,Scale};
    }
    FVector2f Point(const FGeometry& G, const FPointerEvent& E) const
    {
        const auto Frame = Fit(G);
        return (FVector2f(G.AbsoluteToLocal(E.GetScreenSpacePosition()))-Frame.Offset)/Frame.Scale;
    }
    void Update(FVector2f P, bool bEqual)
    {
        P = P.ComponentMax(FVector2f::ZeroVector).ComponentMin(Size);
        if (bEqual)
        {
            const auto D = P-Draft.Start;
            const float Side = FMath::Min(FMath::Abs(D.X),FMath::Abs(D.Y));
            P = Draft.Start + FVector2f(FMath::Sign(D.X),FMath::Sign(D.Y))*Side;
        }
        Draft.End = P;
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E) override
    {
        const auto P = Point(G,E);
        if (E.GetEffectingButton()!=EKeys::LeftMouseButton || P.GetMin()<0 || (Size-P).GetMin()<0)
            return FReply::Unhandled();
        if (Shot->bPicking)
        {
            Shot->Pick(P);
            Invalidate(EInvalidateWidgetReason::Paint);
            return FReply::Handled();
        }
        Draft = {P,P,bRound};
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E) override
    {
        if (!HasMouseCapture()) return FReply::Unhandled();
        Update(Point(G,E),E.IsShiftDown());
        return FReply::Handled();
    }
    virtual FReply OnMouseButtonUp(const FGeometry& G,const FPointerEvent& E) override
    {
        if (!HasMouseCapture() || E.GetEffectingButton()!=EKeys::LeftMouseButton) return FReply::Unhandled();
        Update(Point(G,E),E.IsShiftDown());
        if ((Draft.High()-Draft.Low()).GetMin() >= 2.f) Marks.Add(Draft);
        return FReply::Handled().ReleaseMouseCapture();
    }
    virtual void OnMouseCaptureLost(const FCaptureLostEvent&) override
    {
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
    {
        const auto Frame = Fit(G);
        const auto Geo = G.ToPaintGeometry(Size*Frame.Scale,FSlateLayoutTransform(Frame.Offset));
        FSlateDrawElement::MakeBox(Out, Layer, Geo, &Brush);
        auto Draw = [&](const FMark& Mark,FColor Color=Ink)
        {
            if ((Mark.High()-Mark.Low()).GetMin()<2.f) return;
            auto Path = Mark.Outline();
            for (auto& P : Path) P *= Frame.Scale;
            const float W = FMath::Max(2.f,Shot->Stroke()*Frame.Scale);
            FSlateDrawElement::MakeLines(Out,++Layer,Geo,Path,ESlateDrawEffect::None,FLinearColor::Black,true,W*1.75f);
            FSlateDrawElement::MakeLines(Out,++Layer,Geo,MoveTemp(Path),ESlateDrawEffect::None,FLinearColor::FromSRGBColor(Color),true,W);
        };
        for (const auto& Mark : Marks) Draw(Mark);
        if (HasMouseCapture()) Draw(Draft);
        if (Shot->Target.Valid()) Draw(Shot->Pin(),PinColor);
        return Layer;
    }
private:
    TSharedPtr<FShot> Shot;
    TStrongObjectPtr<UTexture2D> Texture;
    FSlateBrush Brush;
    FVector2f Size;
    FMark Draft{};
};
}
