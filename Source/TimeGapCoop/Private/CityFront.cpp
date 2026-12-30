#include "CityFront.h"
#include "Blueprint/UserWidget.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

// The original UMG hierarchy retains keyboard focus, network bindings and click handlers.
void CityFront::Install(UUserWidget* Screen){
    if(!Screen)return;
    auto Element=[Screen](FName Key){return Screen->GetWidgetFromName(Key);};
    auto Photo=[&](FName Key){return Cast<UImage>(Element(Key));};
    auto Label=[&](FName Key){return Cast<UTextBlock>(Element(Key));};
    auto Off=[&](FName Key){if(auto* Child=Element(Key))Child->SetVisibility(ESlateVisibility::Collapsed);};
    auto Position=[&](FName Key,double X,double Y,double W,double H){
        if(UWidget* Child=Element(Key))if(auto* Slot=Cast<UCanvasPanelSlot>(Child->Slot)){
            Slot->SetPosition({X,Y});Slot->SetSize({W,H});
        }
    };
    auto Colour=[](const TCHAR* Hex){return FLinearColor::FromSRGBColor(FColor::FromHex(Hex));};
    const auto Paper=Colour(TEXT("F4F6EE")),Ink=Colour(TEXT("102533")),Teal=Colour(TEXT("76E2D6"));
    const auto Sun=Colour(TEXT("FFBE43")),Rule=Colour(TEXT("426275")),Pale=Colour(TEXT("BED3D8"));
    const auto Slate=Colour(TEXT("224255")),Void=Colour(TEXT("091B25"));
    auto Caption=[&](FName Key,const TCHAR* Text,FLinearColor Pigment,int32 Size=0){
        if(auto* Field=Label(Key)){
            if(Text)Field->SetText(FText::FromString(Text));
            Field->SetColorAndOpacity(FSlateColor(Pigment));
            Field->SetShadowOffset(FVector2D(0,0));
            if(Size>0){
                auto Font=Field->GetFont();Font.Size=Size;Field->SetFont(Font);
            }
        }
    };
    if(auto* View=Photo("WorkshopArtwork")){
        if(auto* Panorama=LoadObject<UTexture2D>(nullptr,TEXT("/Game/TimeGap/City/Maps/T_CityDay.T_CityDay"))){
            View->SetBrushFromTexture(Panorama,false);
            View->SetColorAndOpacity(FLinearColor::White);
        }
    }
    auto Card=[&](FName Key,FLinearColor Bg,double Radius,float Thickness,FLinearColor Edge){
        if(auto* Face=Photo(Key)){
            Face->SetBrush(FSlateRoundedBoxBrush(Bg,float(Radius),Edge,Thickness));
            Face->SetColorAndOpacity(FLinearColor::White);
        }
    };
    Off("PortalGlow");Off("Signal");Off("NetworkSignal");Off("PopupSection");
    if(auto* Shadow=Photo("MenuShade"))Shadow->SetColorAndOpacity({1.f,1.f,1.f,.42f});
    auto Background=Ink;Background.A=.963f;
    Card("MenuCardSurface",Background,25.,1.6f,Rule);
    Card("ConnectionDialogSurface",Ink,24.,1.5f,Rule);
    for(FName Key:{FName("StatusRule"),FName("MenuRule"),FName("PopupRule")})Card(Key,Rule,0,0,Rule);
    Position("Wordmark",23,19,431,84);
    Position("Subtitle",26,102,420,39);
    Position("Tag",26,150,420,31);
    Caption("Wordmark",TEXT("TIME GAP"),Paper);
    Caption("Subtitle",TEXT("Город роботов"),Sun,24);
    Caption("Tag",TEXT("46 залов   ·   1–4 игрока"),Pale,15);
    Caption("DirectLabel",TEXT("Прямое подключение"),Pale,13);
    Caption("Status",nullptr,Pale);
    Caption("PopupTitle",nullptr,Paper);
    Caption("PopupDetail",nullptr,Teal);
    for(const TCHAR* Key:{TEXT("Host"),TEXT("Find"),TEXT("Connect"),TEXT("Join"),TEXT("Cancel")}){
        FString Name=Key;
        const bool Primary=Name==TEXT("Host")||Name==TEXT("Join");
        const auto Fore=Primary?Ink:Paper;
        if(auto* Button=Cast<UButton>(Element(FName(Key)))){
            Off(FName(*(Name+"Base")));
            auto Style=Button->GetStyle();
            Style.SetNormal(FSlateRoundedBoxBrush(Primary?Sun:Slate,10.f,Primary?Sun:Rule,1.3f));
            Style.SetHovered(FSlateRoundedBoxBrush(Primary?Colour(TEXT("FFD275")):Colour(TEXT("275960")),10.f,Primary?Paper:Teal,1.5f));
            Style.SetPressed(FSlateRoundedBoxBrush(Primary?Teal:Void,10.f,Teal,1.4f));
            Style.SetNormalForeground(Fore).SetHoveredForeground(Fore).SetPressedForeground(Fore);
            Button->SetStyle(Style);Button->SetColorAndOpacity(FLinearColor::White);
            Button->SetBackgroundColor(FLinearColor::White);
            Caption(FName(*(Name+"Label")),nullptr,Fore);
        }
    }
    if(auto* Input=Cast<UEditableTextBox>(Element("Address"))){
        auto Style=Input->GetWidgetStyle();
        Style.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Void,10.f,Rule,1.3f));
        Style.SetBackgroundImageHovered(FSlateRoundedBoxBrush(Void,10.f,Pale,1.3f));
        Style.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Void,10.f,Teal,1.6f));
        Style.SetForegroundColor(Paper).SetPadding(FMargin(13,4));
        Style.SetBackgroundColor(FLinearColor::White);
        Input->SetWidgetStyle(Style);
        Input->SetHintText(FText::FromString(TEXT("IP-адрес хоста")));
    }
}
