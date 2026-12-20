#include "MapReport.h"
#include "SMapCanvas.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/Commands.h"
#include "Framework/Notifications/NotificationManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "LevelEditor.h"
#include "IAssetViewport.h"
#include "Containers/Ticker.h"
#include "Widgets/SOverlay.h"
#include "ToolMenus.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "MapReports"
namespace MapReports
{
static void Browse(const FString& Path)
{
    if (IFileManager::Get().MakeDirectory(*Path,true))
        FPlatformProcess::ExploreFolder(*Path);
    else
        FSlateNotificationManager::Get().AddNotification(FNotificationInfo(FText::FromString(TEXT("Cannot open ") + Path)));
}

static TWeakPtr<SWindow> Current;
static void Notify(const FString& Text)
{
    FNotificationInfo Info(FText::FromString(Text));
    Info.ExpireDuration = 5.f;
    FSlateNotificationManager::Get().AddNotification(Info);
}

void Show(TSharedRef<FShot> Shot)
{
    auto Canvas = SNew(SMapCanvas,Shot);
    if (!Canvas->Ready()) { Notify(TEXT("Unable to create the preview texture.")); return; }
    auto Window = SNew(SWindow)
        .Title(LOCTEXT("Title","Map Reports   /   New issue"))
        .ClientSize(FVector2D(1040,730)).MinWidth(650).MinHeight(490)
        .SupportsMinimize(false).AutoCenter(EAutoCenter::PreferredWorkArea);
    Current = Window;
    auto Note = SNew(SMultiLineEditableTextBox)
        .AutoWrapText(true).HintText(LOCTEXT("Prompt","Describe the problem and what you expected to see..."));
    auto Message = SNew(STextBlock).AutoWrapText(true);
    auto Shape = [Canvas,Shot](bool Round, const FText& Label)
    {
        return SNew(SButton).Text(Label).ContentPadding(FMargin(15,6))
            .ButtonColorAndOpacity_Lambda([Canvas,Round,Shot]{
                return !Shot->bPicking && Canvas->bRound==Round ? FLinearColor(.02f,1.4f,4.f) : FLinearColor::White;
            }).OnClicked_Lambda([Canvas,Round,Shot]{ Shot->bPicking=false; Shot->bMiss=false; Canvas->bRound=Round; return FReply::Handled(); });
    };
    auto Remove = [Canvas](bool All, const FText& Label)
    {
        return SNew(SButton).Text(Label).ContentPadding(FMargin(12,6))
            .IsEnabled_Lambda([Canvas]{return !Canvas->Marks.IsEmpty();})
            .OnClicked_Lambda([Canvas,All]{
                if (All) Canvas->Marks.Reset();
                else if (!Canvas->Marks.IsEmpty()) Canvas->Marks.Pop();
                Canvas->Invalidate(EInvalidateWidgetReason::Paint);
                return FReply::Handled();
            });
    };
    const FString Location = FString::Printf(TEXT("%s    /    %s    /    %d x %d px     |     Camera (cm)    X %.1f    Y %.1f    Z %.1f"),
        *FPaths::GetCleanFilename(Shot->Map),*Shot->Mode,Shot->Size.X,Shot->Size.Y,Shot->Camera.X,Shot->Camera.Y,Shot->Camera.Z);
    TWeakPtr<SWindow> Weak = Window;
    auto Submit = SNew(SButton).Text(LOCTEXT("Validate","Validate report"))
        .ToolTipText(LOCTEXT("SaveHelp","Identify a prop, add a note or mark, then save both screenshots and the report locally."))
        .ContentPadding(FMargin(16,7)).ButtonStyle(FAppStyle::Get(),"PrimaryButton")
        .IsEnabled_Lambda([Note,Canvas,Shot]{return Shot->Target.Valid() || !Canvas->Marks.IsEmpty() || !Note->GetText().IsEmptyOrWhitespace();})
        .OnClicked_Lambda([Shot,Canvas,Note,Message,Weak]{
            if (!Shot->Target.Valid() && Canvas->Marks.IsEmpty() && Note->GetText().IsEmptyOrWhitespace()) return FReply::Handled();
            FString Folder,Error;
            if (!Save(*Shot,Canvas->Marks,Note->GetText().ToString().TrimStartAndEnd(),Folder,Error))
            {
                Message->SetText(FText::FromString(Error));
                return FReply::Handled();
            }
            if (auto W = Weak.Pin()) W->RequestDestroyWindow();
            FNotificationInfo Info(LOCTEXT("Saved","Map report saved locally"));
            Info.ExpireDuration = 10.f;
            Info.HyperlinkText = LOCTEXT("View","Open report folder");
            Info.Hyperlink = FSimpleDelegate::CreateLambda([Folder]{Browse(Folder);});
            Info.ButtonDetails.Add(FNotificationButtonInfo(LOCTEXT("Copy","Copy path"),
                LOCTEXT("CopyHelp","Copy the report path for your agent"),
                FSimpleDelegate::CreateLambda([Folder]{
                    FPlatformApplicationMisc::ClipboardCopy(*(Folder / TEXT("report.json")));
                }), SNotificationItem::CS_None));
            FSlateNotificationManager::Get().AddNotification(Info);
            return FReply::Handled();
        });
    Window->SetContent(
        SNew(SBorder).Padding(14).BorderImage(FAppStyle::GetBrush("Brushes.Panel"))
        [
            SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[Shape(false,LOCTEXT("Rect","Rectangle"))]
                +SHorizontalBox::Slot().AutoWidth().Padding(4,0)[Shape(true,LOCTEXT("Round","Ellipse"))]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(8,0)
                [ SNew(STextBlock).Text(LOCTEXT("Hint","Drag to draw. Hold Shift for a square or circle.")).AutoWrapText(true) ]
                +SHorizontalBox::Slot().AutoWidth().Padding(4,0)[Remove(false,LOCTEXT("Undo","Undo"))]
                +SHorizontalBox::Slot().AutoWidth()[Remove(true,LOCTEXT("Clear","Clear all"))]
            ]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,9)
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()
                [SNew(SButton).Text(LOCTEXT("Aim","Identify prop")).ContentPadding(FMargin(12,5))
                    .ToolTipText(LOCTEXT("AimHint","Use the center of the captured view."))
                    .OnClicked_Lambda([Shot,Canvas]{ Shot->Aim(); Canvas->Invalidate(EInvalidateWidgetReason::Paint); return FReply::Handled(); })]
                +SHorizontalBox::Slot().AutoWidth().Padding(4,0)
                [SNew(SButton).Text(LOCTEXT("Pick","Pick in image")).ContentPadding(FMargin(12,5))
                    .Visibility(Shot->PickMap.IsEmpty()?EVisibility::Collapsed:EVisibility::Visible)
                    .ButtonColorAndOpacity_Lambda([Shot]{return Shot->bPicking ? FLinearColor(.02f,1.4f,4.f) : FLinearColor::White;})
                    .OnClicked_Lambda([Shot]{ Shot->bPicking=!Shot->bPicking; Shot->bMiss=false; return FReply::Handled(); })]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(8,0)
                [SNew(STextBlock).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                    .ColorAndOpacity(FLinearColor::FromSRGBColor(PinColor))
                    .ToolTipText_Lambda([Shot]{return FText::FromString(Shot->Target.Path + TEXT("\n") + Shot->Target.Mesh);})
                    .Text_Lambda([Shot]{
                        if (Shot->bMiss) return Shot->bPicking ? LOCTEXT("Miss","No prop here. Click another spot.") : LOCTEXT("MissPlay","No target found. Aim again and recapture.");
                        if (Shot->bPicking) return LOCTEXT("PickHint","Click the prop in the screenshot.");
                        if (Shot->Target.Valid()) return FText::FromString(Shot->Target.Display());
                        return LOCTEXT("NoTarget","Identify the prop at the center of the view.");
                    })]
                +SHorizontalBox::Slot().AutoWidth()
                [SNew(SButton).Text(LOCTEXT("Unpin","Remove prop")).ContentPadding(FMargin(10,5))
                    .Visibility_Lambda([Shot]{return Shot->Target.Valid()?EVisibility::Visible:EVisibility::Collapsed;})
                    .OnClicked_Lambda([Shot,Canvas]{ Shot->Target={}; Shot->bPicking=Shot->bMiss=false; Canvas->Invalidate(EInvalidateWidgetReason::Paint); return FReply::Handled(); })]
            ]
            +SVerticalBox::Slot().FillHeight(1)
            [
                SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush"))
                .BorderBackgroundColor(FLinearColor(.008f,.009f,.012f)).Padding(0)[Canvas]
            ]
            +SVerticalBox::Slot().AutoHeight().Padding(0,8)
            [SNew(STextBlock).Text(FText::FromString(Location)).ToolTipText(FText::FromString(Shot->Map)).AutoWrapText(true)]
            +SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(82)[Note]]
            +SVerticalBox::Slot().AutoHeight().Padding(0,10,0,0)
            [
                SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [SNew(SButton).Text(LOCTEXT("Browse","Open reports")).OnClicked_Lambda([]{Browse(Root());return FReply::Handled();})]
                +SHorizontalBox::Slot().FillWidth(1).Padding(8,0).VAlign(VAlign_Center)[Message]
                +SHorizontalBox::Slot().AutoWidth().Padding(6,0)
                [SNew(SButton).Text(LOCTEXT("Cancel","Cancel")).ContentPadding(FMargin(14,7))
                    .OnClicked_Lambda([Weak]{ if (auto W=Weak.Pin()) W->RequestDestroyWindow(); return FReply::Handled(); })]
                +SHorizontalBox::Slot().AutoWidth()[Submit]
            ]
        ]);
    FSlateApplication::Get().AddWindow(Window);
}

class FCommands : public TCommands<FCommands>
{
public:
    FCommands() : TCommands<FCommands>("MapReports",LOCTEXT("Group","Map Reports"),NAME_None,FAppStyle::GetAppStyleSetName()) {}
    TSharedPtr<FUICommandInfo> Report, Names;
    virtual void RegisterCommands() override
    {
        UI_COMMAND(Names,"Show Prop Names","Show the actor under the center crosshair and include it in new reports",
            EUserInterfaceActionType::ToggleButton,FInputChord(EModifierKey::Control | EModifierKey::Alt,EKeys::F8));
        UI_COMMAND(Report,"Report Map Issue","Capture the active level viewport and mark an issue",
            EUserInterfaceActionType::Button,FInputChord(EModifierKey::Control | EModifierKey::Alt,EKeys::F9));
    }
};

class FModule final : public IModuleInterface
{
    TWeakPtr<FUICommandList> Actions;
    TWeakPtr<IAssetViewport> Attached;
    TSharedPtr<SOverlay> Overlay;
    TSharedPtr<STextBlock> Readout;
    FTSTicker::FDelegateHandle Timer;

    bool Enabled() const { return Timer.IsValid(); }
    void Detach()
    {
        if (auto V=Attached.Pin()) V->RemoveOverlayWidget(Overlay.ToSharedRef());
        Attached.Reset();
        Overlay.Reset();
        Readout.Reset();
    }
    void Stop()
    {
        if (Enabled()) FTSTicker::GetCoreTicker().RemoveTicker(Timer);
        Timer.Reset();
        Detach();
    }
    bool Refresh(float)
    {
        if (IsEngineExitRequested() || !FSlateApplication::IsInitialized() ||
            !FSlateApplication::Get().GetNormalExecutionAttribute().Get()) return true;
        auto* Level=FModuleManager::GetModulePtr<FLevelEditorModule>("LevelEditor");
        auto View=Level ? Level->GetFirstActiveViewport() : nullptr;
        if (View != Attached.Pin())
        {
            Detach();
            if (View)
            {
                Attached=View;
                Overlay=SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
                    +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                    [SNew(STextBlock).Text(FText::FromString(TEXT("+"))).Font(FCoreStyle::GetDefaultFontStyle("Bold",17))
                        .ColorAndOpacity(FLinearColor::FromSRGBColor(PinColor)).ShadowOffset(FVector2D(1,1)).ShadowColorAndOpacity(FLinearColor::Black)]
                    +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0,80,0,0)
                    [SNew(SBorder).BorderImage(FAppStyle::GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.01f,.014f,.02f,.9f))
                        .Padding(FMargin(10,5))[SAssignNew(Readout,STextBlock).ColorAndOpacity(FLinearColor::FromSRGBColor(PinColor))]];
                View->AddOverlayWidget(Overlay.ToSharedRef());
            }
        }
        if (View && Readout)
        {
            const FProp P=LiveAim(*View);
            Readout->SetText(P.Valid() ? FText::FromString(P.Display()) : LOCTEXT("EmptyAim","No target"));
        }
        return true;
    }
    void Toggle()
    {
        if (Enabled()) { Stop(); return; }
        Timer=FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this,&FModule::Refresh),.25f);
    }
    void Open()
    {
        if (auto W = Current.Pin()) { W->BringToFront(); return; }
        auto Shot = MakeShared<FShot>();
        FString Error;
        if (!Capture(*Shot,Error)) { Notify(Error); return; }
        if (Enabled()) Shot->Aim();
        Show(Shot);
    }
    void RegisterMenus()
    {
        FToolMenuOwnerScoped Owner(this);
        auto& Section = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Tools")->FindOrAddSection("MapReports",LOCTEXT("Section","Map Reports"));
        const FSlateIcon Icon(FAppStyle::GetAppStyleSetName(),"Sequencer.CreateCamera");
        auto Command = FCommands::Get().Report;
        Section.AddMenuEntryWithCommandList(Command,Actions.Pin(),TAttribute<FText>(),TAttribute<FText>(),Icon);
        const FSlateIcon PropIcon(FAppStyle::GetAppStyleSetName(),"LevelEditor.Tabs.Outliner");
        Section.AddMenuEntryWithCommandList(FCommands::Get().Names,Actions.Pin(),TAttribute<FText>(),TAttribute<FText>(),PropIcon);
        auto NamesButton = FToolMenuEntry::InitToolBarButton(FCommands::Get().Names,LOCTEXT("NamesShort","Prop names"),TAttribute<FText>(),PropIcon);
        NamesButton.SetCommandList(Actions.Pin());
        Section.AddMenuEntry("MapReports.Browse",LOCTEXT("OpenFolder","Open Map Reports Folder"),
            LOCTEXT("Reports","Browse local reports for this project"),FSlateIcon(),
            FUIAction(FExecuteAction::CreateLambda([]{Browse(Root());})));
        auto Button = FToolMenuEntry::InitToolBarButton(Command,LOCTEXT("Short","Report"),TAttribute<FText>(),Icon);
        Button.SetCommandList(Actions.Pin());
        UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User")->FindOrAddSection("MapReports").AddEntry(Button);
        UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.User")->FindOrAddSection("MapReports").AddEntry(NamesButton);
    }
public:
    virtual void StartupModule() override
    {
        if (IsRunningCommandlet() || !FSlateApplication::IsInitialized()) return;
        FCommands::Register();
        auto List = FModuleManager::LoadModuleChecked<FLevelEditorModule>("LevelEditor").GetGlobalLevelEditorActions();
        List->MapAction(FCommands::Get().Report,FExecuteAction::CreateRaw(this,&FModule::Open));
        List->MapAction(FCommands::Get().Names,FExecuteAction::CreateRaw(this,&FModule::Toggle),FCanExecuteAction(),
            FIsActionChecked::CreateRaw(this,&FModule::Enabled));
        Actions = List;
        UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this,&FModule::RegisterMenus));
    }
    virtual void ShutdownModule() override
    {
        if (!FCommands::IsRegistered()) return;
        Stop();
        if (auto List=Actions.Pin()) List->UnmapAction(FCommands::Get().Names);
        UToolMenus::UnRegisterStartupCallback(this);
        UToolMenus::UnregisterOwner(this);
        if (auto List=Actions.Pin()) List->UnmapAction(FCommands::Get().Report);
        FCommands::Unregister();
    }
};
}
#undef LOCTEXT_NAMESPACE
IMPLEMENT_MODULE(MapReports::FModule, MapReports)
