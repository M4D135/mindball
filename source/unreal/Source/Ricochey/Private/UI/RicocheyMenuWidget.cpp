#include "UI/RicocheyMenuWidget.h"

#include "Brushes/SlateDynamicImageBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProperties.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "RicocheyModeCatalog.h"
#include "RicocheyPlayerController.h"
#include "RicocheyProgress.h"
#include "RicocheyStrings.h"
#include "RicocheySynthMusic.h"
#include "RicocheyUserSettings.h"
#include "Styling/CoreStyle.h"

// Les TouchStarted continuent d'être classés par le HUD visible. Une fois leur
// rôle connu, MOVE et END passent ici avant le routage/focus Slate. Sur iOS,
// cela garantit que lever le pouce AVANCER/BOOST est observé même si un autre
// doigt reste posé sur la raquette.
class FRicocheyTouchInputPreProcessor final : public IInputProcessor
{
public:
    explicit FRicocheyTouchInputPreProcessor(
        const TSharedRef<SRicocheyMenuWidget>& InWidget)
        : Widget(InWidget)
    {
    }

    virtual void Tick(
        const float DeltaTime,
        FSlateApplication& SlateApp,
        TSharedRef<ICursor> Cursor) override
    {
        static_cast<void>(DeltaTime);
        static_cast<void>(SlateApp);
        static_cast<void>(Cursor);
    }

    virtual bool HandleMouseMoveEvent(
        FSlateApplication& SlateApp,
        const FPointerEvent& MouseEvent) override
    {
        static_cast<void>(SlateApp);
        const TSharedPtr<SRicocheyMenuWidget> Pinned = Widget.Pin();
        return MouseEvent.IsTouchEvent()
            && Pinned.IsValid()
            && Pinned->PreProcessTouchMoved(MouseEvent);
    }

    virtual bool HandleMouseButtonDownEvent(
        FSlateApplication& SlateApp,
        const FPointerEvent& MouseEvent) override
    {
        static_cast<void>(SlateApp);
        const TSharedPtr<SRicocheyMenuWidget> Pinned = Widget.Pin();
        if (MouseEvent.IsTouchEvent() && Pinned.IsValid())
        {
            // Nettoyage précoce d'un PointerIndex recyclé. START reste non
            // consommé afin que le HUD visible choisisse son nouveau rôle.
            Pinned->PreProcessTouchStarted(MouseEvent);
        }
        return false;
    }

    virtual bool HandleMouseButtonUpEvent(
        FSlateApplication& SlateApp,
        const FPointerEvent& MouseEvent) override
    {
        static_cast<void>(SlateApp);
        const TSharedPtr<SRicocheyMenuWidget> Pinned = Widget.Pin();
        return MouseEvent.IsTouchEvent()
            && Pinned.IsValid()
            && Pinned->PreProcessTouchEnded(MouseEvent);
    }

    virtual const TCHAR* GetDebugName() const override
    {
        return TEXT("RicocheyTouchRouter");
    }

private:
    TWeakPtr<SRicocheyMenuWidget> Widget;
};

namespace
{
// Numero de build affiche sur l'ecran titre : une seule source de verite.
constexpr const TCHAR* RicocheyBuildLabel = TEXT("BUILD 200");

// Raccourci local vers la table 3 langues (langue active du joueur).
const TCHAR* Str(const ERicocheyText Text)
{
    return FRicocheyStrings::Get(Text);
}

bool UseMobileTouchUi()
{
#if UE_BUILD_SHIPPING
    return !FPlatformProperties::SupportsWindowedMode();
#else
    return !FPlatformProperties::SupportsWindowedMode()
        || FParse::Param(FCommandLine::Get(), TEXT("RicocheyMobileUiPreview"));
#endif
}

}

namespace
{
const FLinearColor Ink(0.88f, 0.96f, 1.00f, 1.00f);
const FLinearColor Muted(0.42f, 0.57f, 0.72f, 1.00f);
const FLinearColor Cyan(0.00f, 0.88f, 1.00f, 1.00f);
const FLinearColor Green(0.05f, 0.96f, 0.28f, 1.00f);
const FLinearColor Orange(1.00f, 0.50f, 0.00f, 1.00f);
const FLinearColor Magenta(1.00f, 0.00f, 0.56f, 1.00f);
const FLinearColor Violet(0.45f, 0.24f, 1.00f, 1.00f);
const FLinearColor BlackPanel(0.002f, 0.008f, 0.015f, 0.94f);

FVector2D NormalizeTouchPosition(
    const FGeometry& Geometry,
    const FVector2D& ScreenPosition)
{
    const FVector2D Local = Geometry.AbsoluteToLocal(ScreenPosition);
    const FVector2D Size = Geometry.GetLocalSize();
    return FVector2D(
        FMath::Clamp(Local.X / FMath::Max(1.0, Size.X), 0.0, 1.0),
        FMath::Clamp(Local.Y / FMath::Max(1.0, Size.Y), 0.0, 1.0));
}

#if !UE_BUILD_SHIPPING
TMap<int32, int32>& PendingTouchCaptureChecks()
{
    static TMap<int32, int32> Checks;
    return Checks;
}
#endif

FSlateFontInfo Font(const int32 Size, const bool bBold = false)
{
    return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), FMath::Max(6, Size));
}

struct FDrawCanvas
{
    const FGeometry& Geometry;
    FSlateWindowElementList& Elements;
    int32 Layer;
    float ScaleX;
    float ScaleY;
    float FontScale;

    FDrawCanvas(
        const FGeometry& InGeometry,
        FSlateWindowElementList& InElements,
        const int32 InLayer,
        const FVector2D& VirtualSize)
        : Geometry(InGeometry)
        , Elements(InElements)
        , Layer(InLayer)
        , ScaleX(InGeometry.GetLocalSize().X / FMath::Max(1.0, VirtualSize.X))
        , ScaleY(InGeometry.GetLocalSize().Y / FMath::Max(1.0, VirtualSize.Y))
        , FontScale(FMath::Min(ScaleX, ScaleY))
    {
    }

    FVector2D Point(const float X, const float Y) const
    {
        return FVector2D(X * ScaleX, Y * ScaleY);
    }

    FVector2D Size(const float X, const float Y) const
    {
        return FVector2D(X * ScaleX, Y * ScaleY);
    }

    FSlateRect Rect(const float X, const float Y, const float W, const float H) const
    {
        const FVector2D P = Point(X, Y);
        const FVector2D S = Size(W, H);
        return FSlateRect(P.X, P.Y, P.X + S.X, P.Y + S.Y);
    }

    void Box(const float X, const float Y, const float W, const float H, const FLinearColor& Color, const FSlateBrush* Brush = nullptr)
    {
        const FVector2D P = Point(X, Y);
        const FVector2D S = Size(W, H);
        FSlateDrawElement::MakeBox(
            Elements,
            Layer++,
            Geometry.ToPaintGeometry(
                FVector2f(static_cast<float>(S.X), static_cast<float>(S.Y)),
                FSlateLayoutTransform(FVector2f(static_cast<float>(P.X), static_cast<float>(P.Y)))),
            Brush != nullptr ? Brush : FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),
            ESlateDrawEffect::None,
            Color);
    }

    void Border(const float X, const float Y, const float W, const float H, const FLinearColor& Color, const float Thickness = 2.0f)
    {
        Box(X, Y, W, Thickness, Color);
        Box(X, Y + H - Thickness, W, Thickness, Color);
        Box(X, Y, Thickness, H, Color);
        Box(X + W - Thickness, Y, Thickness, H, Color);
    }

    void Text(const float X, const float Y, const FString& Value, const int32 SizePx, const FLinearColor& Color, const bool bBold = false)
    {
        const FVector2D P = Point(X, Y);
        const FSlateFontInfo Info = Font(FMath::RoundToInt(SizePx * FontScale), bBold);
        FSlateDrawElement::MakeText(
            Elements,
            Layer++,
            Geometry.ToPaintGeometry(FSlateLayoutTransform(FVector2f(static_cast<float>(P.X), static_cast<float>(P.Y)))),
            Value,
            Info,
            ESlateDrawEffect::None,
            Color);
    }

    void Centered(
        const float X,
        const float Y,
        const float W,
        const float H,
        const FString& Value,
        const int32 SizePx,
        const FLinearColor& Color,
        const bool bBold = false)
    {
        const FSlateFontInfo Info = Font(FMath::RoundToInt(SizePx * FontScale), bBold);
        const FVector2D Measured = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Value, Info);
        const FSlateRect R = Rect(X, Y, W, H);
        const float PX = static_cast<float>((R.Left + R.Right - Measured.X) * 0.5);
        const float PY = static_cast<float>((R.Top + R.Bottom - Measured.Y) * 0.5);
        FSlateDrawElement::MakeText(
            Elements,
            Layer++,
            Geometry.ToPaintGeometry(FSlateLayoutTransform(FVector2f(PX, PY))),
            Value,
            Info,
            ESlateDrawEffect::None,
            Color);
    }

    void Line(const TArray<FVector2D>& VirtualPoints, const FLinearColor& Color, const float Thickness = 1.0f)
    {
        TArray<FVector2f> Points;
        Points.Reserve(VirtualPoints.Num());
        for (const FVector2D& P : VirtualPoints)
        {
            const FVector2D Mapped = Point(P.X, P.Y);
            Points.Add(FVector2f(static_cast<float>(Mapped.X), static_cast<float>(Mapped.Y)));
        }
        FSlateDrawElement::MakeLines(
            Elements,
            Layer++,
            Geometry.ToPaintGeometry(),
            Points,
            ESlateDrawEffect::None,
            Color,
            true,
            Thickness * FontScale);
    }

    void Quad(
        const FVector2D& A,
        const FVector2D& B,
        const FVector2D& C,
        const FVector2D& D,
        const FLinearColor& Color)
    {
        QuadGradient(A, B, C, D, Color, Color, Color, Color);
    }

    void QuadGradient(
        const FVector2D& A,
        const FVector2D& B,
        const FVector2D& C,
        const FVector2D& D,
        const FLinearColor& ColorA,
        const FLinearColor& ColorB,
        const FLinearColor& ColorC,
        const FLinearColor& ColorD)
    {
        const FVector2D VirtualPoints[4] = {A, B, C, D};
        const FVector2D TexCoords[4] = {
            FVector2D(0.0f, 0.0f),
            FVector2D(1.0f, 0.0f),
            FVector2D(1.0f, 1.0f),
            FVector2D(0.0f, 1.0f),
        };
        const FLinearColor Colors[4] = {ColorA, ColorB, ColorC, ColorD};
        TArray<FSlateVertex> Vertices;
        Vertices.SetNumZeroed(4);
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const FVector2D Local = Point(VirtualPoints[Index].X, VirtualPoints[Index].Y);
            FSlateVertex& Vertex = Vertices[Index];
            Vertex.Position = FVector2f(Geometry.LocalToAbsolute(Local));
            Vertex.TexCoords[0] = static_cast<float>(TexCoords[Index].X);
            Vertex.TexCoords[1] = static_cast<float>(TexCoords[Index].Y);
            Vertex.TexCoords[2] = 1.0f;
            Vertex.TexCoords[3] = 1.0f;
            Vertex.Color = Colors[Index].ToFColor(false);
        }
        const TArray<SlateIndex> Indices = {0, 1, 2, 0, 2, 3};
        const FSlateBrush* Brush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
        FSlateDrawElement::MakeCustomVerts(
            Elements,
            Layer++,
            Brush->GetRenderingResource(),
            Vertices,
            Indices,
            nullptr,
            0,
            0);
    }

    void Circle(
        const float CenterX,
        const float CenterY,
        const float Radius,
        const int32 Segments,
        const FLinearColor& Color,
        const float Thickness = 1.0f)
    {
        TArray<FVector2D> Points;
        const int32 SafeSegments = FMath::Max(8, Segments);
        Points.Reserve(SafeSegments + 1);
        for (int32 Segment = 0; Segment <= SafeSegments; ++Segment)
        {
            const float Angle = 2.0f * PI * static_cast<float>(Segment) / static_cast<float>(SafeSegments);
            Points.Add(FVector2D(
                CenterX + FMath::Cos(Angle) * Radius,
                CenterY + FMath::Sin(Angle) * Radius));
        }
        Line(Points, Color, Thickness);
    }
};

void DrawFramedButton(
    FDrawCanvas& C,
    const float X,
    const float Y,
    const float W,
    const float H,
    const FString& Label,
    const FLinearColor& Accent,
    const int32 FontSize,
    const bool bSelected = false,
    const bool bEnabled = true)
{
    C.Box(X, Y, W, H, bSelected ? FLinearColor(Accent.R * 0.11f, Accent.G * 0.11f, Accent.B * 0.11f, 0.96f) : BlackPanel);
    C.Border(X, Y, W, H, bEnabled ? Accent : FLinearColor(0.16f, 0.20f, 0.25f, 1.0f), bSelected ? 3.0f : 1.5f);
    C.Box(X + 9.0f, Y + 5.0f, W - 18.0f, 1.0f, FLinearColor(0.72f, 0.84f, 0.94f, 0.55f));
    C.Centered(X, Y, W, H, Label, FontSize, bEnabled ? Ink : FLinearColor(0.35f, 0.38f, 0.40f), true);
}

const TCHAR* Localized(
    const TCHAR* French,
    const TCHAR* English,
    const TCHAR* Spanish)
{
    switch (FMath::Clamp(FRicocheyUserSettings::LanguageIndex, 0, 2))
    {
    case 1: return English;
    case 2: return Spanish;
    default: return French;
    }
}

void DrawCockpitDriveButton(
    FDrawCanvas& C,
    const FVector4& Bounds,
    const TCHAR* Label,
    const FLinearColor& Accent,
    const bool bPressed,
    const bool bBoost)
{
    const float PressOffset = bPressed ? 3.0f : 0.0f;
    const float X = Bounds.X + PressOffset;
    const float Y = Bounds.Y + PressOffset;
    const float W = Bounds.Z - PressOffset * 2.0f;
    const float H = Bounds.W - PressOffset * 2.0f;
    const FLinearColor Glow(Accent.R, Accent.G, Accent.B, bPressed ? 0.34f : 0.10f);
    const FLinearColor Edge(Accent.R, Accent.G, Accent.B, bPressed ? 1.0f : 0.72f);
    const FLinearColor FaceTop = bPressed
        ? FLinearColor(Accent.R * 0.48f, Accent.G * 0.48f, Accent.B * 0.48f, 0.92f)
        : FLinearColor(0.055f, 0.075f, 0.10f, 0.88f);
    const FLinearColor FaceBottom = bPressed
        ? FLinearColor(Accent.R * 0.20f, Accent.G * 0.20f, Accent.B * 0.20f, 0.92f)
        : FLinearColor(0.010f, 0.018f, 0.030f, 0.84f);

    // Emboitement mécanique large : la zone visuelle correspond réellement
    // à la zone tactile, sans petite poignée ni geste caché.
    C.Box(X - 5.0f, Y - 5.0f, W + 10.0f, H + 10.0f,
        FLinearColor(Glow.R, Glow.G, Glow.B, Glow.A * 0.55f));
    C.QuadGradient(
        FVector2D(X + 8.0f, Y),
        FVector2D(X + W - 8.0f, Y),
        FVector2D(X + W, Y + 9.0f),
        FVector2D(X, Y + 9.0f),
        FLinearColor(0.08f + Accent.R * 0.18f, 0.10f + Accent.G * 0.18f,
            0.14f + Accent.B * 0.18f, 0.82f),
        FLinearColor(0.08f + Accent.R * 0.18f, 0.10f + Accent.G * 0.18f,
            0.14f + Accent.B * 0.18f, 0.82f),
        FaceTop,
        FaceTop);
    C.QuadGradient(
        FVector2D(X, Y + 9.0f),
        FVector2D(X + W, Y + 9.0f),
        FVector2D(X + W - 7.0f, Y + H),
        FVector2D(X + 7.0f, Y + H),
        FaceTop,
        FaceTop,
        FaceBottom,
        FaceBottom);
    C.Border(X + 2.0f, Y + 7.0f, W - 4.0f, H - 11.0f, Edge, bPressed ? 3.0f : 1.7f);
    C.Box(X + 10.0f, Y + 12.0f, W - 20.0f, 3.0f,
        FLinearColor(Accent.R, Accent.G, Accent.B, bPressed ? 0.95f : 0.36f));
    C.Box(X + 8.0f, Y + H - 10.0f, 4.0f, 4.0f,
        FLinearColor(Accent.R, Accent.G, Accent.B, 0.62f));
    C.Box(X + W - 12.0f, Y + H - 10.0f, 4.0f, 4.0f,
        FLinearColor(Accent.R, Accent.G, Accent.B, 0.62f));

    const float CenterX = X + W * 0.5f;
    const float CenterY = Y + H * (bBoost ? 0.43f : 0.40f);
    const float Radius = FMath::Min(W, H) * (bBoost ? 0.26f : 0.22f);
    C.Circle(CenterX, CenterY, Radius + 8.0f, 36,
        FLinearColor(Accent.R, Accent.G, Accent.B, bPressed ? 0.88f : 0.30f),
        bPressed ? 3.2f : 1.4f);
    C.Circle(CenterX, CenterY, Radius, 36, Edge, bPressed ? 4.0f : 2.2f);
    if (bBoost)
    {
        C.Circle(CenterX, CenterY, Radius * 0.58f, 30,
            FLinearColor(1.0f, 0.84f, 0.36f, bPressed ? 1.0f : 0.62f),
            bPressed ? 3.0f : 1.5f);
        C.Centered(CenterX - Radius, CenterY - Radius * 0.72f,
            Radius * 2.0f, Radius * 1.44f, TEXT("✦"), bPressed ? 22 : 19,
            bPressed ? Ink : FLinearColor(1.0f, 0.68f, 0.20f), true);
    }
    else
    {
        for (int32 Chevron = 0; Chevron < 3; ++Chevron)
        {
            const float Offset = (Chevron - 1) * Radius * 0.42f;
            C.Line({
                FVector2D(CenterX - Radius * 0.55f, CenterY + Offset + Radius * 0.24f),
                FVector2D(CenterX, CenterY + Offset - Radius * 0.24f),
                FVector2D(CenterX + Radius * 0.55f, CenterY + Offset + Radius * 0.24f)},
                bPressed ? Ink : Edge,
                bPressed ? 3.6f : 2.1f);
        }
    }
    C.Centered(X + 5.0f, Y + H - 34.0f, W - 10.0f, 24.0f, Label,
        bBoost ? 12 : 9, bPressed ? Ink : Edge, true);
}

// Bonus actifs lus dans la simulation et affiches par le cockpit.
struct FRicocheyCockpitBonus
{
    bool bShield = false;
    float ScoreMultiplierTime = 0.0f;
    float PierceTime = 0.0f;
    float FastTime = 0.0f;
    float TwinTime = 0.0f;
    bool bTwinActive = false;
    int32 MultiBalls = 0;
};

struct FCockpitLayout
{
    float ConsoleTop = 0.0f;
    FVector4 AdvanceLeft = FVector4::Zero();
    FVector4 Boost = FVector4::Zero();
    FVector4 AdvanceRight = FVector4::Zero();
    FVector4 Pause = FVector4::Zero();
    FVector4 Quit = FVector4::Zero();
    FVector4 Editor = FVector4::Zero();
};

FCockpitLayout MakeCockpitLayout(
    const bool bPortrait,
    const float W,
    const float H)
{
    FCockpitLayout Layout;
    if (bPortrait)
    {
        // Console ALLEGEE (David 03/08 : « un peu moins imposant »).
        Layout.ConsoleTop = 858.0f;
        Layout.AdvanceLeft = FVector4(20.0f, 836.0f, 92.0f, 90.0f);
        Layout.Boost = FVector4((W - 112.0f) * 0.5f, 824.0f, 112.0f, 108.0f);
        Layout.AdvanceRight = FVector4(W - 112.0f, 836.0f, 92.0f, 90.0f);
        Layout.Editor = FVector4(16.0f, 782.0f, 68.0f, 26.0f);
        Layout.Pause = FVector4((W - 68.0f) * 0.5f, 782.0f, 68.0f, 26.0f);
        Layout.Quit = FVector4(8.0f, 8.0f, 24.0f, 24.0f);
        return Layout;
    }

    // Console ALLEGEE : elle mangeait ~30 % de la hauteur de jeu.
    Layout.ConsoleTop = 392.0f;
    Layout.AdvanceLeft = FVector4(24.0f, 360.0f, 140.0f, 66.0f);
    Layout.Boost = FVector4((W - 150.0f) * 0.5f, 350.0f, 150.0f, 84.0f);
    Layout.AdvanceRight = FVector4(W - 164.0f, 360.0f, 140.0f, 66.0f);
    Layout.Editor = FVector4(48.0f, 16.0f, 76.0f, 32.0f);
    Layout.Pause = FVector4((W - 72.0f) * 0.5f, 16.0f, 72.0f, 32.0f);
    Layout.Quit = FVector4(8.0f, 8.0f, 24.0f, 24.0f);
    return Layout;
}

void DrawCockpitFrame(
    FDrawCanvas& C,
    const float W,
    const float H,
    const bool bPortrait,
    const bool bTouchHud,
    const bool bAdvanceLeftActive,
    const bool bBoostActive,
    const bool bAdvanceRightActive,
    const float Speed,
    const bool bShield,
    const int32 Lives,
    const float StageTime,
    const int32 Combo,
    const float GateDistance,
    const FRicocheyCockpitBonus& Bonus,
    const FCockpitLayout& Layout)
{
    const FLinearColor HullBlack(0.004f, 0.006f, 0.009f, 0.99f);
    const FLinearColor HullDeep(0.013f, 0.018f, 0.023f, 0.99f);
    const FLinearColor HullDark(0.030f, 0.039f, 0.046f, 0.99f);
    const FLinearColor HullMid(0.085f, 0.100f, 0.108f, 0.99f);
    const FLinearColor Steel(0.28f, 0.32f, 0.34f, 0.96f);
    const FLinearColor Titanium(0.52f, 0.57f, 0.58f, 0.88f);
    const FLinearColor Edge(0.02f, 0.62f, 0.72f, 0.88f);
    const FLinearColor EdgeSoft(0.03f, 0.30f, 0.36f, 0.52f);
    const FLinearColor Hot(1.00f, 0.25f, 0.04f, 0.92f);
    const FLinearColor Amber(1.00f, 0.57f, 0.08f, 0.90f);
    const float Top = bPortrait ? 50.0f : 4.0f;
    const float TopH = bPortrait ? 74.0f : 52.0f;
    const float ConsoleTop = Layout.ConsoleTop;
    const float GlassStart = Top + TopH + (bPortrait ? 10.0f : 7.0f);
    const float CowlTop = ConsoleTop - (bPortrait ? 40.0f : 34.0f);
    // CADRE PLUS EPAIS (David 03/08 : « reduis l'ecran de jeu a la taille du
    // hud, ca doit pas continuer dessous »). Les montants et la casquette
    // encadrent maintenant franchement la verriere : la vue 3D est une
    // FENETRE nette, elle ne file plus jusqu'aux bords de l'ecran.
    const float Shoulder = bPortrait ? 40.0f : 96.0f;
    const float LowerInset = bPortrait ? 48.0f : 98.0f;

    if (bTouchHud)
    {
        // HUD mobile allégé : la coque suggère toujours un cockpit, mais ne
        // masque plus un quart de la piste. Les boutons sont dessinés après ce
        // cadre ; leurs hitboxes restent plus grandes que leur façade.
        const float SlimTop = bPortrait ? 52.0f : 5.0f;
        const float SlimTopH = bPortrait ? 46.0f : 38.0f;
        const FLinearColor RetroCyan(0.00f, 0.90f, 1.00f, 0.68f);
        const FLinearColor RetroMagenta(1.00f, 0.04f, 0.66f, 0.54f);
        const FLinearColor SlimDeep(0.003f, 0.007f, 0.018f, 0.46f);
        const FLinearColor SlimMid(0.020f, 0.030f, 0.070f, 0.30f);

        // Bandeau filaire, directement inspiré des afficheurs et cadres
        // vectoriels du jeu de 1990, recoloré en synthwave cyan/magenta.
        C.Box(0.0f, SlimTop, W, SlimTopH, SlimDeep);
        C.Line({
            FVector2D(8.0f, SlimTop + SlimTopH - 3.0f),
            FVector2D(28.0f, SlimTop + SlimTopH + 3.0f),
            FVector2D(W - 28.0f, SlimTop + SlimTopH + 3.0f),
            FVector2D(W - 8.0f, SlimTop + SlimTopH - 3.0f)},
            RetroCyan, 1.4f);
        C.Line({
            FVector2D(20.0f, SlimTop + SlimTopH + 1.0f),
            FVector2D(34.0f, SlimTop + SlimTopH + 6.0f),
            FVector2D(W - 34.0f, SlimTop + SlimTopH + 6.0f),
            FVector2D(W - 20.0f, SlimTop + SlimTopH + 1.0f)},
            RetroMagenta, 1.0f);

        // Deux montants filaires, sans panneaux opaques : le tunnel reste
        // visible jusque dans les coins et garde sa profondeur.
        C.Line({
            FVector2D(8.0f, SlimTop + SlimTopH - 2.0f),
            FVector2D(13.0f, SlimTop + SlimTopH + 12.0f),
            FVector2D(17.0f, ConsoleTop - 18.0f),
            FVector2D(5.0f, ConsoleTop + 5.0f)},
            RetroCyan, 1.2f);
        C.Line({
            FVector2D(W - 8.0f, SlimTop + SlimTopH - 2.0f),
            FVector2D(W - 13.0f, SlimTop + SlimTopH + 12.0f),
            FVector2D(W - 17.0f, ConsoleTop - 18.0f),
            FVector2D(W - 5.0f, ConsoleTop + 5.0f)},
            RetroMagenta, 1.2f);

        C.QuadGradient(
            FVector2D(0.0f, ConsoleTop + 8.0f),
            FVector2D(42.0f, ConsoleTop - 7.0f),
            FVector2D(W - 42.0f, ConsoleTop - 7.0f),
            FVector2D(W, ConsoleTop + 8.0f),
            FLinearColor(0.003f, 0.008f, 0.020f, 0.52f),
            SlimMid, SlimMid,
            FLinearColor(0.003f, 0.008f, 0.020f, 0.52f));
        C.Box(0.0f, ConsoleTop + 8.0f, W, H - ConsoleTop - 8.0f,
            FLinearColor(0.002f, 0.005f, 0.014f, 0.42f));
        C.Line({
            FVector2D(4.0f, ConsoleTop + 7.0f),
            FVector2D(44.0f, ConsoleTop - 5.0f),
            FVector2D(W - 44.0f, ConsoleTop - 5.0f),
            FVector2D(W - 4.0f, ConsoleTop + 7.0f)},
            RetroCyan, 1.4f);
        C.Line({
            FVector2D(18.0f, ConsoleTop + 11.0f),
            FVector2D(50.0f, ConsoleTop + 1.0f),
            FVector2D(W - 50.0f, ConsoleTop + 1.0f),
            FVector2D(W - 18.0f, ConsoleTop + 11.0f)},
            RetroMagenta, 1.0f);

        const FVector4 Bays[3] = {
            Layout.AdvanceLeft,
            Layout.Boost,
            Layout.AdvanceRight,
        };
        const bool ActiveBays[3] = {
            bAdvanceLeftActive,
            bBoostActive,
            bAdvanceRightActive,
        };
        for (int32 Bay = 0; Bay < 3; ++Bay)
        {
            const FVector4& Bounds = Bays[Bay];
            const FLinearColor BayEdge = ActiveBays[Bay]
                ? (Bay == 1 ? Hot : Edge)
                : (Bay == 1 ? RetroMagenta : RetroCyan);
            C.Box(
                Bounds.X - 7.0f,
                Bounds.Y - 7.0f,
                Bounds.Z + 14.0f,
                Bounds.W + 14.0f,
                FLinearColor(0.002f, 0.009f, 0.015f, 0.46f));
            C.Border(
                Bounds.X - 7.0f,
                Bounds.Y - 7.0f,
                Bounds.Z + 14.0f,
                Bounds.W + 14.0f,
                BayEdge,
                ActiveBays[Bay] ? 1.8f : 1.0f);
        }
        return;
    }

    // Auvent supérieur facetté : les aplats trapézoïdaux font lire une
    // coque vue depuis le siège, pas une barre d'interface.
    C.QuadGradient(
        FVector2D(0.0f, Top),
        FVector2D(W, Top),
        FVector2D(W - 18.0f, Top + TopH),
        FVector2D(18.0f, Top + TopH),
        HullMid, HullMid, HullBlack, HullBlack);
    C.QuadGradient(
        FVector2D(8.0f, Top + 7.0f),
        FVector2D(W - 8.0f, Top + 7.0f),
        FVector2D(W - 28.0f, Top + TopH - 9.0f),
        FVector2D(28.0f, Top + TopH - 9.0f),
        HullDark, HullDark, HullDeep, HullDeep);
    C.Box(18.0f, Top + 10.0f, W - 36.0f, 2.0f, Titanium);
    C.Box(22.0f, Top + 13.0f, W - 44.0f, 4.0f, HullMid);
    C.Box(24.0f, Top + 20.0f, W - 48.0f, TopH - 38.0f, HullDeep);
    C.Border(24.0f, Top + 20.0f, W - 48.0f, TopH - 38.0f, EdgeSoft, 1.2f);
    for (int32 Groove = 0; Groove < 5; ++Groove)
    {
        const float GrooveX = 34.0f + Groove * (W - 68.0f) / 5.0f;
        C.Box(GrooveX, Top + 14.0f, (W - 68.0f) / 10.0f, 1.0f,
            FLinearColor(0.68f, 0.72f, 0.72f, 0.16f));
    }
    const float SplitLeft = bPortrait ? 137.0f : 338.0f;
    const float SplitRight = bPortrait ? 303.0f : 708.0f;
    C.Box(SplitLeft, Top + 23.0f, 2.0f, TopH - 44.0f, Steel);
    C.Box(SplitRight, Top + 23.0f, 2.0f, TopH - 44.0f, Steel);
    for (int32 Screw = 0; Screw < 4; ++Screw)
    {
        const float ScrewX = Screw < 2 ? 12.0f + Screw * 14.0f : W - 26.0f + (Screw - 2) * 14.0f;
        C.Box(ScrewX, Top + 9.0f, 4.0f, 4.0f, Steel);
    }

    // Traverse basse de la verrière, plus large aux coins et affinée vers
    // le champ de vision.
    C.QuadGradient(
        FVector2D(0.0f, Top + TopH - 13.0f),
        FVector2D(W, Top + TopH - 13.0f),
        FVector2D(W - Shoulder, GlassStart),
        FVector2D(Shoulder, GlassStart),
        Steel, Steel, HullDeep, HullDeep);
    C.Line({
        FVector2D(3.0f, Top + TopH - 11.0f),
        FVector2D(W - 3.0f, Top + TopH - 11.0f)},
        Titanium, 1.0f);
    C.Line({
        FVector2D(8.0f, Top + TopH - 10.0f),
        FVector2D(Shoulder + 4.0f, GlassStart - 3.0f),
        FVector2D(W - Shoulder - 4.0f, GlassStart - 3.0f),
        FVector2D(W - 8.0f, Top + TopH - 10.0f)},
        EdgeSoft, 3.0f);
    C.Line({
        FVector2D(Shoulder + 4.0f, GlassStart - 3.0f),
        FVector2D(W - Shoulder - 4.0f, GlassStart - 3.0f)},
        Edge, 1.0f);

    // Montants de verrière épais, biseautés et convergents. Le centre reste
    // totalement transparent et conserve toute la zone tactile de raquette.
    C.QuadGradient(
        FVector2D(0.0f, Top + TopH - 10.0f),
        FVector2D(Shoulder, GlassStart),
        FVector2D(LowerInset, CowlTop + 3.0f),
        FVector2D(0.0f, ConsoleTop + 12.0f),
        HullMid, HullDark, HullDeep, HullBlack);
    C.QuadGradient(
        FVector2D(W, Top + TopH - 10.0f),
        FVector2D(W, ConsoleTop + 12.0f),
        FVector2D(W - LowerInset, CowlTop + 3.0f),
        FVector2D(W - Shoulder, GlassStart),
        HullMid, HullBlack, HullDeep, HullDark);
    C.QuadGradient(
        FVector2D(Shoulder - 9.0f, GlassStart),
        FVector2D(Shoulder, GlassStart),
        FVector2D(LowerInset, CowlTop + 3.0f),
        FVector2D(LowerInset - 10.0f, CowlTop + 12.0f),
        Titanium, Steel, HullDark, HullDeep);
    C.QuadGradient(
        FVector2D(W - Shoulder, GlassStart),
        FVector2D(W - Shoulder + 9.0f, GlassStart),
        FVector2D(W - LowerInset + 10.0f, CowlTop + 12.0f),
        FVector2D(W - LowerInset, CowlTop + 3.0f),
        Steel, Titanium, HullDeep, HullDark);
    C.Line({
        FVector2D(Shoulder + 1.0f, GlassStart + 2.0f),
        FVector2D(LowerInset + 1.0f, CowlTop)},
        Edge, 1.1f);
    C.Line({
        FVector2D(W - Shoulder - 1.0f, GlassStart + 2.0f),
        FVector2D(W - LowerInset - 1.0f, CowlTop)},
        Edge, 1.1f);
    for (int32 Brace = 0; Brace < 3; ++Brace)
    {
        const float T = (Brace + 1.0f) * 0.24f;
        const float Y = FMath::Lerp(GlassStart, CowlTop, T);
        const float InnerX = FMath::Lerp(Shoulder, LowerInset, T);
        C.Line({FVector2D(2.0f, Y - 8.0f), FVector2D(InnerX - 3.0f, Y + 7.0f)}, HullBlack, 7.0f);
        C.Line({FVector2D(W - 2.0f, Y - 8.0f), FVector2D(W - InnerX + 3.0f, Y + 7.0f)}, HullBlack, 7.0f);
        C.Line({FVector2D(4.0f, Y - 7.0f), FVector2D(InnerX - 5.0f, Y + 5.0f)}, Titanium, 1.4f);
        C.Line({FVector2D(W - 4.0f, Y - 7.0f), FVector2D(W - InnerX + 5.0f, Y + 5.0f)}, Titanium, 1.4f);
    }

    // Reflets très légers sur la verrière : juste assez pour donner une
    // surface, sans voiler les obstacles ni la balle.
    C.Line({
        FVector2D(Shoulder + 18.0f, GlassStart + 26.0f),
        FVector2D(LowerInset + 42.0f, CowlTop - 24.0f)},
        FLinearColor(0.55f, 0.94f, 1.0f, 0.10f), 1.0f);
    C.Line({
        FVector2D(W - Shoulder - 34.0f, GlassStart + 72.0f),
        FVector2D(W - LowerInset - 18.0f, CowlTop - 80.0f)},
        FLinearColor(0.55f, 0.94f, 1.0f, 0.08f), 1.0f);

    // Face et casquette du tableau de bord. Les deux trapèzes successifs
    // produisent une profondeur de plusieurs plans autour du pare-brise.
    C.Box(0.0f, ConsoleTop, W, H - ConsoleTop, HullBlack);
    C.Box(8.0f, ConsoleTop + 12.0f, W - 16.0f, H - ConsoleTop - 12.0f, HullDeep);
    C.QuadGradient(
        FVector2D(0.0f, ConsoleTop + 12.0f),
        FVector2D(LowerInset, CowlTop),
        FVector2D(W - LowerInset, CowlTop),
        FVector2D(W, ConsoleTop + 12.0f),
        HullBlack, Steel, Steel, HullBlack);
    C.QuadGradient(
        FVector2D(9.0f, ConsoleTop + 8.0f),
        FVector2D(LowerInset + 10.0f, CowlTop + 9.0f),
        FVector2D(W - LowerInset - 10.0f, CowlTop + 9.0f),
        FVector2D(W - 9.0f, ConsoleTop + 8.0f),
        HullDeep, HullDark, HullDark, HullDeep);
    C.Line({
        FVector2D(4.0f, ConsoleTop + 7.0f),
        FVector2D(LowerInset + 8.0f, CowlTop + 6.0f),
        FVector2D(W - LowerInset - 8.0f, CowlTop + 6.0f),
        FVector2D(W - 4.0f, ConsoleTop + 7.0f)},
        Titanium, 1.5f);
    C.Line({
        FVector2D(LowerInset + 12.0f, CowlTop + 8.0f),
        FVector2D(W - LowerInset - 12.0f, CowlTop + 8.0f)},
        Edge, 1.0f);
    const float Center = W * 0.5f;
    const float ShroudHalf = bPortrait ? 62.0f : 106.0f;
    C.QuadGradient(
        FVector2D(Center - ShroudHalf, CowlTop + 8.0f),
        FVector2D(Center + ShroudHalf, CowlTop + 8.0f),
        FVector2D(Center + ShroudHalf * 0.78f, ConsoleTop + 10.0f),
        FVector2D(Center - ShroudHalf * 0.78f, ConsoleTop + 10.0f),
        HullDark, HullDark, HullBlack, HullBlack);
    C.Line({
        FVector2D(Center - ShroudHalf + 8.0f, CowlTop + 12.0f),
        FVector2D(Center + ShroudHalf - 8.0f, CowlTop + 12.0f)},
        Amber, 1.4f);
    const float Speed01 = FMath::Clamp(Speed / 1400.0f, 0.0f, 1.0f);
    const float Life01 = FMath::Clamp(static_cast<float>(Lives) / 5.0f, 0.0f, 1.0f);

    // Bande de commandes encastrée. Les vrais boutons sont dessinés juste
    // après ce cadre et paraissent ainsi montés dans la console.
    if (bPortrait)
    {
        C.Box(11.0f, 714.0f, W - 22.0f, 42.0f, HullBlack);
        C.Border(11.0f, 714.0f, W - 22.0f, 42.0f, Steel, 1.0f);
        C.Text(24.0f, 724.0f, TEXT("FLIGHT"), 7, Titanium, true);
        C.Text(67.0f, 722.0f, FString::Printf(TEXT("%04d"), FMath::RoundToInt(Speed)), 10,
            Speed01 > 0.68f ? Amber : Edge, true);
        for (int32 Led = 0; Led < 3; ++Led)
        {
            C.Box(24.0f + Led * 13.0f, 744.0f, 8.0f, 3.0f,
                Led <= FMath::RoundToInt(Speed01 * 2.0f) ? Edge : FLinearColor(0.16f, 0.20f, 0.21f));
        }
        C.Text(273.0f, 724.0f, bShield ? TEXT("SHIELD") : TEXT("ARMOR"), 7, Titanium, true);
        C.Text(323.0f, 722.0f, bShield ? TEXT("ON") : TEXT("OK"), 9,
            bShield ? Green : Amber, true);
        C.Box(273.0f, 744.0f, 68.0f, 3.0f, FLinearColor(0.10f, 0.14f, 0.15f));
        C.Box(273.0f, 744.0f, 68.0f * FMath::Max(0.12f, Life01), 3.0f,
            Life01 < 0.4f ? Hot : bShield ? Green : Amber);
    }
    else
    {
        // Les deux ailes et le piédestal central donnent au tableau de bord
        // sa silhouette enveloppante en paysage. Les grappes AUX/COM occupent
        // les anciens grands vides entre les trois commandes principales.
        C.Quad(
            FVector2D(0.0f, ConsoleTop + 15.0f),
            FVector2D(24.0f, ConsoleTop + 4.0f),
            FVector2D(206.0f, ConsoleTop + 4.0f),
            FVector2D(242.0f, H),
            HullDark);
        C.Quad(
            FVector2D(W, ConsoleTop + 15.0f),
            FVector2D(W - 242.0f, H),
            FVector2D(W - 206.0f, ConsoleTop + 4.0f),
            FVector2D(W - 24.0f, ConsoleTop + 4.0f),
            HullDark);
        C.Quad(
            FVector2D(360.0f, H),
            FVector2D(388.0f, ConsoleTop + 4.0f),
            FVector2D(W - 388.0f, ConsoleTop + 4.0f),
            FVector2D(W - 360.0f, H),
            FLinearColor(0.018f, 0.040f, 0.058f, 0.98f));
        // AUX/COM etaient PUREMENT DECORATIFS (leur etat venait de
        // `(Toggle + Cluster) % 3`, un modulo de l'indice de boucle : aucune
        // donnee de jeu). Remplaces le 03/08 par l'affichage des BONUS ACTIFS,
        // avec leur temps restant : c'est la seule info que le joueur cherche
        // vraiment du regard pendant une partie.
        {
            struct FBonusSlot { const TCHAR* Label; float Remaining; float Total; bool bOn; };
            const FBonusSlot Slots[6] = {
                {TEXT("SHIELD"), Bonus.bShield ? 1.0f : 0.0f, 1.0f,  Bonus.bShield},
                {TEXT("SCORE X2"), Bonus.ScoreMultiplierTime, 12.0f,   Bonus.ScoreMultiplierTime > 0.0f},
                {TEXT("PIERCE"),    Bonus.PierceTime,           8.0f,   Bonus.PierceTime > 0.0f},
                {TEXT("FAST"),   Bonus.FastTime,             8.0f,   Bonus.FastTime > 0.0f},
                {TEXT("TWIN"),  Bonus.TwinTime,            14.0f,   Bonus.bTwinActive},
                {TEXT("MULTI"),    Bonus.MultiBalls > 0 ? 1.0f : 0.0f, 1.0f, Bonus.MultiBalls > 0},
            };
            // Bandeau place TOUT EN BAS : a ConsoleTop il passait DERRIERE
            // les trois baies (qui commencent plus haut) et etait illisible.
            // INTEGRE DANS LA CONSOLE (David 03/08 : « c'est trop laid ce
            // bandeau, integre les dans le cockpit »). Plus de barre flottante
            // en travers du jeu : les six temoins occupent les deux creux
            // laisses libres ENTRE les baies (l'emplacement des anciennes
            // grappes AUX/COM), au meme style que les panneaux du cockpit.
            const float SlotBayW = bPortrait ? 120.0f : 180.0f;
            const float SlotBayX0 = bPortrait ? 9.0f : 20.0f;
            const float SlotBayY = bPortrait ? 792.0f : 338.0f;
            const float SlotBayH = bPortrait ? 150.0f : 96.0f;
            // Creux gauche (entre baie 0 et baie centrale) et creux droit.
            const float GapL = SlotBayX0 + SlotBayW + (bPortrait ? 4.0f : 8.0f);
            const float GapR = (W + SlotBayW) * 0.5f + (bPortrait ? 4.0f : 8.0f);
            const float GapW = (W - SlotBayW) * 0.5f - SlotBayW - SlotBayX0 - (bPortrait ? 8.0f : 16.0f);
            const float CellH = (SlotBayH - 10.0f) / 3.0f;
            for (int32 Slot = 0; Slot < 6; ++Slot)
            {
                const FBonusSlot& B = Slots[Slot];
                const bool bRightSide = Slot >= 3;
                const float CX = (bRightSide ? GapR : GapL);
                const float CY = SlotBayY + 5.0f + (Slot % 3) * CellH;
                const FLinearColor Live = Slot == 0 ? Green : Slot == 1 ? Amber : Edge;
                // Plaque encastree : fond sombre, liseré, et allumage franc
                // quand le bonus est actif.
                C.Box(CX, CY, GapW, CellH - 4.0f,
                    B.bOn ? FLinearColor(Live.R * 0.14f, Live.G * 0.14f, Live.B * 0.14f, 0.97f)
                          : FLinearColor(0.008f, 0.014f, 0.018f, 0.94f));
                C.Border(CX, CY, GapW, CellH - 4.0f,
                    B.bOn ? Live : FLinearColor(0.12f, 0.16f, 0.19f), B.bOn ? 1.5f : 1.0f);
                // Diode d'etat a gauche, libelle a droite : lecture immediate.
                C.Box(CX + 5.0f, CY + CellH * 0.5f - 5.0f, 5.0f, 5.0f,
                    B.bOn ? Live : FLinearColor(0.18f, 0.22f, 0.25f));
                C.Text(CX + 15.0f, CY + CellH * 0.5f - 8.0f, B.Label, bPortrait ? 7 : 8,
                    B.bOn ? Live : FLinearColor(0.28f, 0.33f, 0.36f), true);
                // Temps restant : fine jauge au pied de la plaque.
                if (B.bOn && B.Total > 1.5f)
                {
                    const float Fill = FMath::Clamp(B.Remaining / B.Total, 0.0f, 1.0f);
                    // 2 px etaient illisibles en jeu : barre epaissie et
                    // posee sur un rail sombre pour la detacher.
                    C.Box(CX + 3.0f, CY + CellH - 9.0f, GapW - 6.0f, 4.0f,
                        FLinearColor(0.02f, 0.03f, 0.04f, 0.9f));
                    C.Box(CX + 3.0f, CY + CellH - 9.0f, (GapW - 6.0f) * Fill, 4.0f, Live);
                }
            }
        }
    }

    // DEGATS VISIBLES SUR LE VAISSEAU (David 03/08 : « on casse le vaisseau,
    // on l'abime quand on perd une vie »). Une balafre gravee par vie perdue,
    // PERSISTANTE, sur les montants du cockpit. Deterministe, discrete, et
    // sans revenir a la « vitre qui casse » deja rejetee comme ratee.
    {
        const int32 HullScars = FMath::Clamp(5 - Lives, 0, 5);
        // DEGRADATION PROGRESSIVE (David 03/08 : « le vaisseau doit se degrader
        // a force de perdre et se rapprocher de la fin »). Plus on perd, plus
        // le cockpit s'abime : voile de suie qui s'epaissit, liseres d'alerte
        // sur les montants, puis clignotement rouge quand la fin est proche.
        const float Wear = static_cast<float>(HullScars) / 5.0f;
        if (Wear > 0.0f)
        {
            // Suie / brulure sur le pourtour de la verriere : discrete au
            // premier degat, franche au dernier.
            const float Soot = 0.10f + Wear * 0.34f;
            C.Box(0.0f, 0.0f, W, bPortrait ? 26.0f : 18.0f,
                FLinearColor(0.05f, 0.01f, 0.0f, Soot * 0.55f));
            C.Box(0.0f, bPortrait ? 12.0f : 8.0f, bPortrait ? 30.0f : 22.0f, H,
                FLinearColor(0.06f, 0.01f, 0.0f, Soot * 0.45f));
            C.Box(W - (bPortrait ? 30.0f : 22.0f), bPortrait ? 12.0f : 8.0f,
                bPortrait ? 30.0f : 22.0f, H,
                FLinearColor(0.06f, 0.01f, 0.0f, Soot * 0.45f));
        }
        if (HullScars >= 3)
        {
            // Fin proche : pulsation rouge sur tout le cadre, rythme cardiaque.
            const float Pulse = 0.5f + 0.5f * FMath::Sin(StageTime * (2.2f + Wear * 4.5f));
            const float Alarm = (0.10f + 0.26f * Wear) * Pulse;
            C.Border(2.0f, 2.0f, W - 4.0f, H - 4.0f,
                FLinearColor(1.0f, 0.12f, 0.06f, Alarm), 3.0f + 3.0f * Wear);
        }
        for (int32 Scar = 0; Scar < HullScars; ++Scar)
        {
            const bool bLeft = (Scar % 2) == 0;
            const float ScarY = (bPortrait ? 250.0f : 130.0f) + Scar * (bPortrait ? 72.0f : 44.0f);
            const float ScarW = bPortrait ? 28.0f : 52.0f;
            const float ScarX = bLeft ? (bPortrait ? 10.0f : 22.0f) : W - ScarW - (bPortrait ? 10.0f : 22.0f);
            C.Line({
                FVector2D(ScarX, ScarY),
                FVector2D(ScarX + ScarW * 0.42f, ScarY + 7.0f),
                FVector2D(ScarX + ScarW * 0.68f, ScarY + 1.0f),
                FVector2D(ScarX + ScarW, ScarY + 9.0f)},
                FLinearColor(0.60f, 0.09f, 0.05f, 0.92f), 2.2f);
            C.Line({
                FVector2D(ScarX + 2.0f, ScarY + 2.5f),
                FVector2D(ScarX + ScarW * 0.44f, ScarY + 9.0f)},
                FLinearColor(1.0f, 0.40f, 0.14f, 0.50f), 1.0f);
        }
        if (HullScars >= 4)
        {
            C.Centered(0.0f, bPortrait ? 210.0f : 104.0f, W, 16.0f,
                TEXT("HULL CRITICAL"), bPortrait ? 11 : 12,
                FLinearColor(1.0f, 0.24f, 0.16f, 0.90f), true);
        }
    }

    // HUD COMPACT (David 03/08) : baies raccourcies et descendues, la vue
    // de jeu recupere la hauteur liberee.
    const float BayY = bPortrait ? 792.0f : 338.0f;
    const float BayH = bPortrait ? 150.0f : 96.0f;
    const float BayW = bPortrait ? 120.0f : 180.0f;
    const float BayX[3] = {
        bPortrait ? 9.0f : 20.0f,
        (W - BayW) * 0.5f,
        W - BayW - (bPortrait ? 9.0f : 20.0f),
    };
    const bool ActiveBays[3] = {
        bAdvanceLeftActive,
        bBoostActive,
        bAdvanceRightActive,
    };
    for (int32 Bay = 0; Bay < 3; ++Bay)
    {
        // Sur mobile, les trois baies sont de vraies commandes permanentes.
        // Sur ordinateur, elles conservent les instruments de bord détaillés.
        const bool bSelected = bTouchHud;
        const bool bBayActive = bTouchHud && ActiveBays[Bay];
        const float X = BayX[Bay];
        C.QuadGradient(
            FVector2D(X, BayY + 10.0f),
            FVector2D(X + 10.0f, BayY),
            FVector2D(X + BayW - 10.0f, BayY),
            FVector2D(X + BayW, BayY + 10.0f),
            bSelected ? EdgeSoft : Titanium,
            bSelected ? EdgeSoft : Titanium,
            bSelected ? HullDark : HullMid,
            bSelected ? HullDark : HullMid);
        C.QuadGradient(
            FVector2D(X, BayY + 10.0f),
            FVector2D(X + BayW, BayY + 10.0f),
            FVector2D(X + BayW, BayY + BayH),
            FVector2D(X, BayY + BayH),
            bSelected ? FLinearColor(0.010f, 0.045f, 0.054f, 0.99f) : HullDeep,
            bSelected ? FLinearColor(0.010f, 0.045f, 0.054f, 0.99f) : HullDeep,
            HullBlack,
            HullBlack);
        C.Border(X + 3.0f, BayY + 12.0f, BayW - 6.0f, BayH - 15.0f,
            bBayActive ? (Bay == 1 ? Hot : Edge)
                    : bSelected ? EdgeSoft : FLinearColor(0.24f, 0.28f, 0.29f, 0.82f),
            bBayActive ? 2.2f : bSelected ? 1.4f : 1.0f);
        C.Box(X + 13.0f, BayY + 15.0f, BayW - 26.0f, 2.0f,
            bBayActive
                ? Bay == 1 ? Hot : Edge
                : FLinearColor(0.42f, 0.47f, 0.48f, 0.44f));
        if (!bSelected)
        {
            const float LabelY = BayY + (bPortrait ? 21.0f : 17.0f);
            // Offsets resserres : le contenu doit tenir dans la baie
            // compacte, sinon les lignes se chevauchent.
            const float ContentTop = BayY + (bPortrait ? 34.0f : 28.0f);
            const float ContentBottom = BayY + BayH - 13.0f;
            if (Bay == 0)
            {
                C.Centered(X, LabelY, BayW, 14.0f, TEXT("SHIP STATUS"), bPortrait ? 7 : 8, Titanium, true);
                // CORRECTIF 03/08 (David : « le cockpit fais quelque chose de
                // plus utile, fonctionnel, lie au jeu »). PWR et LINK etaient
                // DECORATIFS : de simples formules sur la vitesse, sans aucun
                // lien avec la partie. Remplaces par deux vraies mesures :
                // le COMBO en cours et le TEMPS restant du stage.
                const float Combo01 = FMath::Clamp(static_cast<float>(Combo) / 20.0f, 0.0f, 1.0f);
                const float Time01 = FMath::Clamp(StageTime / 120.0f, 0.0f, 1.0f);
                const TCHAR* MeterLabels[4] = {TEXT("HULL"), TEXT("SHLD"), TEXT("COMBO"), TEXT("TIME")};
                const float MeterValues[4] = {
                    Life01,
                    bShield ? 1.0f : 0.08f,
                    Combo01,
                    Time01,
                };
                const float MeterStep = bPortrait ? 19.0f : 12.0f;
                const float BarX = X + (bPortrait ? 43.0f : 54.0f);
                const float BarW = X + BayW - 14.0f - BarX;
                for (int32 Meter = 0; Meter < 4; ++Meter)
                {
                    const float MeterY = ContentTop + Meter * MeterStep;
                    C.Text(X + 11.0f, MeterY - 3.0f, MeterLabels[Meter], bPortrait ? 7 : 8,
                        FLinearColor(0.48f, 0.57f, 0.59f, 0.88f), true);
                    C.Box(BarX, MeterY, BarW, 5.0f, FLinearColor(0.018f, 0.035f, 0.040f, 1.0f));
                    const FLinearColor MeterColor = Meter == 1 && bShield
                        ? FLinearColor(0.12f, 0.88f, 0.68f)
                        : Meter == 0 && MeterValues[Meter] < 0.4f ? Hot
                        : Meter == 2 ? Amber : Edge;
                    C.Box(BarX, MeterY, BarW * MeterValues[Meter], 5.0f, MeterColor);
                    C.Box(X + BayW - 10.0f, MeterY + 1.0f, 2.0f, 3.0f,
                        MeterValues[Meter] > 0.42f ? Green : Hot);
                }
                // VAISSEAU ABIME (David : « on casse le vaisseau, on l'abime
                // quand on perd une vie »). Chaque vie perdue grave une
                // BRECHE rouge sur la jauge de coque, et l'alerte s'allume.
                const int32 Damage = FMath::Clamp(5 - Lives, 0, 5);
                for (int32 Breach = 0; Breach < Damage; ++Breach)
                {
                    const float BreachX = BarX + BarW * (1.0f - (Breach + 0.5f) / 5.0f);
                    C.Box(BreachX - 2.0f, ContentTop - 1.0f, 4.0f, 7.0f,
                        FLinearColor(1.00f, 0.16f, 0.06f, 0.95f));
                    C.Line({
                        FVector2D(BreachX - 3.0f, ContentTop - 2.0f),
                        FVector2D(BreachX + 3.0f, ContentTop + 6.0f)},
                        FLinearColor(1.00f, 0.42f, 0.10f, 0.85f), 1.0f);
                }
                C.Centered(X, ContentBottom - 8.0f, BayW, 10.0f,
                    Damage > 0
                        ? FString::Printf(TEXT("L%02d  HULL -%d"), Lives, Damage)
                        : FString::Printf(TEXT("L%02d  %s"), Lives, bShield ? TEXT("SHIELD") : TEXT("ARMOR")),
                    bPortrait ? 7 : 8,
                    Damage > 0
                        ? FLinearColor(1.00f, 0.38f, 0.16f, 0.92f)
                        : FLinearColor(0.50f, 0.61f, 0.63f, 0.78f));
            }
            else if (Bay == 1)
            {
                // CORRECTIF 03/08 (David : « fais pas de choses inutiles »).
                // Le radar « TACTICAL » etait DECORATIF : un balayage anime et
                // deux blips a position FIXE, sans aucun lien avec la partie.
                // Remplace par la seule lecture qui compte en jeu : la distance
                // au prochain mur, avec une barre d'approche qui se remplit.
                C.Centered(X, LabelY, BayW, 14.0f, TEXT("APPROACH"), bPortrait ? 7 : 8, Titanium, true);
                const float GaugeX = X + 14.0f;
                const float GaugeW = BayW - 28.0f;
                // Offsets recalcules pour la baie COMPACTE : jauge, chiffre
                // et etat s'empilaient l'un sur l'autre (0400 / WALL AHEAD).
                const float GaugeY = ContentTop + (bPortrait ? 6.0f : 2.0f);
                const float GaugeH = bPortrait ? 12.0f : 9.0f;
                // 0 = mur colle au nez, 1 = horizon degage.
                const float Approach01 = FMath::Clamp(GateDistance / 3000.0f, 0.0f, 1.0f);
                const bool bImminent = Approach01 < 0.22f;
                C.Box(GaugeX, GaugeY, GaugeW, GaugeH, FLinearColor(0.014f, 0.030f, 0.035f, 1.0f));
                C.Box(GaugeX, GaugeY, GaugeW * (1.0f - Approach01), GaugeH,
                    bImminent ? Hot : Approach01 < 0.5f ? Amber : Edge);
                C.Border(GaugeX, GaugeY, GaugeW, GaugeH, EdgeSoft, 1.0f);
                C.Centered(X, GaugeY + GaugeH + (bPortrait ? 4.0f : 2.0f), BayW, 15.0f,
                    GateDistance > 0.0f
                        ? FString::Printf(TEXT("%04d"), FMath::RoundToInt(GateDistance))
                        : FString(TEXT("----")),
                    bPortrait ? 11 : 12, bImminent ? Hot : Ink, true);
                C.Centered(X, ContentBottom - 9.0f, BayW, 11.0f,
                    bImminent ? TEXT("WALL AHEAD") : TEXT("CLEAR"),
                    bPortrait ? 7 : 8,
                    bImminent ? Hot : FLinearColor(0.50f, 0.61f, 0.63f, 0.78f));
            }
            else
            {
                C.Centered(X, LabelY, BayW, 14.0f, TEXT("PROPULSION"), bPortrait ? 7 : 8, Titanium, true);
                C.Centered(X, ContentTop - 3.0f, BayW, 18.0f,
                    FString::Printf(TEXT("%04d"), FMath::RoundToInt(Speed)),
                    bPortrait ? 12 : 13, Speed01 > 0.68f ? Amber : Ink, true);
                constexpr int32 Segments = 7;
                const int32 ActiveSegments = FMath::CeilToInt(Speed01 * Segments);
                const float MeterTop = ContentTop + (bPortrait ? 24.0f : 20.0f);
                const float SegGap = bPortrait ? 5.0f : 3.0f;
                const float SegH = (ContentBottom - MeterTop - (Segments - 1) * SegGap) / Segments;
                for (int32 Segment = 0; Segment < Segments; ++Segment)
                {
                    const int32 FromBottom = Segments - Segment;
                    const bool bActive = FromBottom <= ActiveSegments;
                    const float SegmentY = MeterTop + Segment * (SegH + SegGap);
                    const FLinearColor SegmentColor = Segment < 2 ? Hot : Segment < 4 ? Amber : Edge;
                    const float SegmentInset = static_cast<float>(Segment) * (bPortrait ? 1.8f : 2.6f);
                    C.Box(X + 22.0f + SegmentInset, SegmentY, BayW - 44.0f - SegmentInset * 2.0f, SegH,
                        bActive
                            ? FLinearColor(SegmentColor.R, SegmentColor.G, SegmentColor.B, 0.88f)
                            : FLinearColor(SegmentColor.R, SegmentColor.G, SegmentColor.B, 0.08f));
                }
                C.Centered(X, ContentBottom - 11.0f, BayW, 10.0f,
                    Speed01 > 0.68f ? TEXT("BOOST ENVELOPE") : TEXT("THRUST NOMINAL"),
                    bPortrait ? 6 : 7, Speed01 > 0.68f ? Hot : EdgeSoft, true);
            }
        }
        C.Box(X + 5.0f, BayY + 13.0f, 3.0f, 3.0f, Steel);
        C.Box(X + BayW - 8.0f, BayY + 13.0f, 3.0f, 3.0f, Steel);
        C.Box(X + 5.0f, BayY + BayH - 8.0f, 3.0f, 3.0f, Steel);
        C.Box(X + BayW - 8.0f, BayY + BayH - 8.0f, 3.0f, 3.0f, Steel);
    }

    // Ligne d'état du vaisseau, avec un voyant bouclier réellement relié à
    // la simulation et un témoin orange au centre.
    const float LampY = bPortrait ? 944.0f : 430.0f;
    for (int32 Lamp = 0; Lamp < 7; ++Lamp)
    {
        C.Box(
            W * 0.5f - 42.0f + Lamp * 14.0f,
            LampY,
            7.0f,
            3.0f,
            Lamp == 0 && bShield
                ? Green
                : Lamp == 3 ? Amber : FLinearColor(0.00f, 0.72f, 0.90f, 0.64f));
    }
}

void DrawCockpitSwitch(
    FDrawCanvas& C,
    const float X,
    const float Y,
    const float W,
    const float H,
    const FString& Label,
    const FLinearColor& Accent,
    const int32 FontSize,
    const bool bEngaged = false)
{
    const FLinearColor Socket(0.002f, 0.007f, 0.012f, 0.99f);
    const FLinearColor Face = bEngaged
        ? FLinearColor(Accent.R * 0.13f, Accent.G * 0.13f, Accent.B * 0.13f, 0.99f)
        : FLinearColor(0.020f, 0.040f, 0.057f, 0.99f);
    C.Box(X - 3.0f, Y - 3.0f, W + 6.0f, H + 6.0f, Socket);
    C.Quad(
        FVector2D(X, Y + 4.0f),
        FVector2D(X + 6.0f, Y),
        FVector2D(X + W - 6.0f, Y),
        FVector2D(X + W, Y + 4.0f),
        FLinearColor(0.18f, 0.21f, 0.22f, 0.98f));
    C.Box(X, Y + 4.0f, W, H - 8.0f, Face);
    C.Quad(
        FVector2D(X, Y + H - 4.0f),
        FVector2D(X + W, Y + H - 4.0f),
        FVector2D(X + W - 6.0f, Y + H),
        FVector2D(X + 6.0f, Y + H),
        FLinearColor(0.006f, 0.014f, 0.022f, 1.0f));
    C.Border(X + 2.0f, Y + 5.0f, W - 4.0f, H - 10.0f,
        FLinearColor(Accent.R, Accent.G, Accent.B, bEngaged ? 0.95f : 0.54f), 1.0f);
    C.Box(X + 7.0f, Y + 8.0f, 5.0f, 3.0f,
        bEngaged ? Accent : FLinearColor(Accent.R, Accent.G, Accent.B, 0.42f));
    C.Box(X + W - 12.0f, Y + 8.0f, 5.0f, 3.0f,
        bEngaged ? Accent : FLinearColor(0.24f, 0.31f, 0.37f, 0.80f));
    C.Centered(X, Y + 2.0f, W, H - 4.0f, Label, FontSize, Ink, true);
}

void DrawRicocheyLogo(
    FDrawCanvas& C,
    const float X,
    const float Y,
    const float W,
    const float H,
    const int32 FontSize,
    const FLinearColor& CoreColor = Ink,
    const FLinearColor& StrokeColor = FLinearColor(0.0f, 0.73f, 1.0f, 0.96f),
    const FLinearColor& ShadowColor = FLinearColor(0.42f, 0.0f, 0.48f, 0.64f))
{
    // Slate n'a pas le contour de police du renderer Godot. Ces passes
    // compactes recreent son ombre violette, son liseré cyan et son coeur
    // blanc sans importer un second logo raster.
    C.Centered(X + 6.0f, Y + 5.0f, W, H, TEXT("RICOCHEY"), FontSize,
        ShadowColor, true);
    const FVector2D StrokeOffsets[] = {
        FVector2D(-3.0f, 0.0f), FVector2D(3.0f, 0.0f),
        FVector2D(0.0f, -3.0f), FVector2D(0.0f, 3.0f),
        FVector2D(-2.0f, -2.0f), FVector2D(2.0f, -2.0f),
        FVector2D(-2.0f, 2.0f), FVector2D(2.0f, 2.0f),
    };
    for (const FVector2D& Offset : StrokeOffsets)
    {
        C.Centered(X + Offset.X, Y + Offset.Y, W, H, TEXT("RICOCHEY"), FontSize,
            StrokeColor, true);
    }
    C.Centered(X, Y, W, H, TEXT("RICOCHEY"), FontSize, CoreColor, true);
}

float LedWidth(const int32 Digits, const float Height)
{
    return FMath::Max(1, Digits) * (Height * 0.58f + Height * 0.30f);
}

void DrawLedDigits(
    FDrawCanvas& C,
    const float X,
    const float Y,
    const FString& Value,
    const float Height,
    const FLinearColor& Color)
{
    static constexpr uint8 SegmentMasks[] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
    const float Width = Height * 0.58f;
    const float Gap = Height * 0.30f;
    const float Thickness = FMath::Max(1.25f, Height * 0.10f);
    float CursorX = X;
    for (const TCHAR Character : Value)
    {
        if (Character < TEXT('0') || Character > TEXT('9'))
        {
            CursorX += Width + Gap;
            continue;
        }
        const uint8 Mask = SegmentMasks[Character - TEXT('0')];
        const float MiddleY = Y + Height * 0.5f;
        const float BottomY = Y + Height;
        const FVector2D Starts[] = {
            FVector2D(CursorX, Y), FVector2D(CursorX + Width, Y), FVector2D(CursorX + Width, MiddleY),
            FVector2D(CursorX, BottomY), FVector2D(CursorX, MiddleY), FVector2D(CursorX, Y), FVector2D(CursorX, MiddleY)};
        const FVector2D Ends[] = {
            FVector2D(CursorX + Width, Y), FVector2D(CursorX + Width, MiddleY), FVector2D(CursorX + Width, BottomY),
            FVector2D(CursorX + Width, BottomY), FVector2D(CursorX, BottomY), FVector2D(CursorX, MiddleY), FVector2D(CursorX + Width, MiddleY)};
        for (int32 Segment = 0; Segment < 7; ++Segment)
        {
            const bool bOn = (Mask & (1 << Segment)) != 0;
            if (bOn)
            {
                C.Line({Starts[Segment], Ends[Segment]}, FLinearColor(Color.R, Color.G, Color.B, 0.14f), Thickness * 2.0f);
            }
            C.Line({Starts[Segment], Ends[Segment]}, bOn ? Color : FLinearColor(Color.R, Color.G, Color.B, 0.10f), Thickness);
        }
        CursorX += Width + Gap;
    }
}

void DrawChromeOrb(FDrawCanvas& C, const float CenterX, const float CenterY, const float Radius, const bool bActive)
{
    // BILLES DE VIE (David 03/08 : « il les faut belles, grosses, reflet etc,
    // comme celle du jeu, comme l'original »). Avant : trois glyphes « ● »
    // empiles, donc un disque PLAT. Desormais une vraie bille chrome dessinee
    // par anneaux concentriques : corps sombre, terminateur, remontee de
    // lumiere par le bas (reflet du sol, comme la boule du jeu), eclat
    // speculaire haut-gauche et lisere de bord — la signature du chrome.
    // 44 segments (au lieu de 22) : a cette taille la silhouette etait
    // visiblement facettee. Le cout reste negligeable (5 billes a l'ecran).
    const int32 Segments = 44;

    // Halo d'ambiance : la bille vivante irradie un peu sur le cockpit.
    if (bActive)
    {
        C.Circle(CenterX, CenterY, Radius * 1.34f, Segments,
            FLinearColor(0.10f, 0.62f, 1.0f, 0.20f), Radius * 0.42f);
    }

    // Corps : du sombre au bord vers un gris bleute au centre-bas.
    const int32 Rings = 9;   // degrade du corps plus continu
    for (int32 Ring = Rings; Ring >= 1; --Ring)
    {
        const float T = static_cast<float>(Ring) / static_cast<float>(Rings);
        const float R = Radius * T;
        const FLinearColor Shell = bActive
            ? FMath::Lerp(FLinearColor(0.58f, 0.72f, 0.88f), FLinearColor(0.03f, 0.06f, 0.13f), T)
            : FMath::Lerp(FLinearColor(0.16f, 0.18f, 0.22f), FLinearColor(0.02f, 0.03f, 0.05f), T);
        C.Circle(CenterX, CenterY, R, Segments, Shell, FMath::Max(1.0f, Radius * 0.22f));
    }

    if (bActive)
    {
        // Remontee de lumiere par le bas : c'est le reflet du sol qui donne
        // le volume, exactement comme sur la boule chrome du jeu.
        C.Circle(CenterX, CenterY + Radius * 0.34f, Radius * 0.56f, Segments,
            FLinearColor(0.20f, 0.52f, 0.86f, 0.55f), Radius * 0.26f);
        // Eclat speculaire haut-gauche, petit et franc.
        C.Circle(CenterX - Radius * 0.34f, CenterY - Radius * 0.36f, Radius * 0.20f, 20,
            FLinearColor(0.96f, 0.99f, 1.0f, 0.95f), Radius * 0.22f);
        // Lisere de bord : le chrome accroche toujours la lumiere au contour.
        C.Circle(CenterX, CenterY, Radius * 0.97f, Segments,
            FLinearColor(0.55f, 0.80f, 1.0f, 0.60f), FMath::Max(0.8f, Radius * 0.11f));
    }
    else
    {
        // Vie perdue : coque eteinte, juste un contour mat.
        C.Circle(CenterX, CenterY, Radius * 0.95f, Segments,
            FLinearColor(0.22f, 0.25f, 0.30f, 0.55f), FMath::Max(0.8f, Radius * 0.10f));
    }
}

#if !UE_BUILD_SHIPPING
FString ToolName(const ERicocheyEditorTool Tool)
{
    switch (Tool)
    {
    case ERicocheyEditorTool::Select: return TEXT("Selection");
    case ERicocheyEditorTool::Cube: return TEXT("Cube");
    case ERicocheyEditorTool::Wall: return TEXT("Mur");
    case ERicocheyEditorTool::Opening: return TEXT("Ouverture");
    case ERicocheyEditorTool::Loot: return TEXT("Loot");
    case ERicocheyEditorTool::Magnet: return TEXT("Aimant");
    case ERicocheyEditorTool::Finish: return TEXT("Arrivee");
    case ERicocheyEditorTool::Eraser: return TEXT("Gomme");
    default: return TEXT("Outil");
    }
}

void DrawEditorToolIcon(
    FDrawCanvas& C,
    const ERicocheyEditorTool Tool,
    const float X,
    const float Y,
    const float W,
    const float H,
    const FLinearColor& Color)
{
    const float CX = X + W * 0.5f;
    const float CY = Y + H * 0.5f;
    switch (Tool)
    {
    case ERicocheyEditorTool::Select:
        C.Line({{CX - 12.0f, CY - 11.0f}, {CX - 12.0f, CY + 10.0f}, {CX - 5.0f, CY + 4.0f},
            {CX + 2.0f, CY + 14.0f}}, Color, 2.4f);
        C.Line({{CX - 12.0f, CY - 11.0f}, {CX + 5.0f, CY - 1.0f}, {CX - 5.0f, CY + 4.0f}}, Color, 2.4f);
        break;
    case ERicocheyEditorTool::Cube:
        C.Line({{CX, CY - 13.0f}, {CX + 13.0f, CY - 5.0f}, {CX + 13.0f, CY + 9.0f},
            {CX, CY + 15.0f}, {CX - 13.0f, CY + 8.0f}, {CX - 13.0f, CY - 5.0f}, {CX, CY - 13.0f}}, Color, 2.0f);
        C.Line({{CX - 13.0f, CY - 5.0f}, {CX, CY + 2.0f}, {CX + 13.0f, CY - 5.0f}}, Color, 1.5f);
        C.Line({{CX, CY + 2.0f}, {CX, CY + 15.0f}}, Color, 1.5f);
        break;
    case ERicocheyEditorTool::Wall:
        C.Border(CX - 15.0f, CY - 12.0f, 30.0f, 25.0f, Color, 2.0f);
        C.Line({{CX - 5.0f, CY - 12.0f}, {CX - 5.0f, CY + 13.0f}}, Color, 1.3f);
        C.Line({{CX + 5.0f, CY - 12.0f}, {CX + 5.0f, CY + 13.0f}}, Color, 1.3f);
        break;
    case ERicocheyEditorTool::Opening:
        C.Border(CX - 16.0f, CY - 13.0f, 32.0f, 27.0f, Color, 2.0f);
        C.Border(CX - 7.0f, CY - 7.0f, 14.0f, 15.0f, Color, 1.5f);
        break;
    case ERicocheyEditorTool::Loot:
        C.Line({{CX, CY - 14.0f}, {CX + 12.0f, CY}, {CX, CY + 14.0f},
            {CX - 12.0f, CY}, {CX, CY - 14.0f}}, Color, 2.2f);
        C.Line({{CX - 6.0f, CY}, {CX + 6.0f, CY}}, Color, 1.4f);
        break;
    case ERicocheyEditorTool::Magnet:
        C.Line({{CX - 12.0f, CY - 11.0f}, {CX - 12.0f, CY + 3.0f}, {CX - 7.0f, CY + 11.0f},
            {CX, CY + 14.0f}, {CX + 7.0f, CY + 11.0f}, {CX + 12.0f, CY + 3.0f}, {CX + 12.0f, CY - 11.0f}}, Color, 4.0f);
        break;
    case ERicocheyEditorTool::Finish:
        C.Line({{CX - 9.0f, CY - 14.0f}, {CX - 9.0f, CY + 14.0f}}, Color, 2.4f);
        C.Line({{CX - 8.0f, CY - 13.0f}, {CX + 12.0f, CY - 8.0f}, {CX - 8.0f, CY - 1.0f}}, Color, 2.0f);
        C.Line({{CX - 15.0f, CY + 14.0f}, {CX + 2.0f, CY + 14.0f}}, Color, 2.0f);
        break;
    case ERicocheyEditorTool::Eraser:
        C.Line({{CX - 13.0f, CY + 7.0f}, {CX - 3.0f, CY - 12.0f}, {CX + 14.0f, CY - 3.0f},
            {CX + 4.0f, CY + 15.0f}, {CX - 13.0f, CY + 7.0f}}, Color, 2.4f);
        C.Line({{CX - 5.0f, CY + 2.0f}, {CX + 5.0f, CY + 8.0f}}, Color, 1.5f);
        break;
    default:
        break;
    }
}
#endif

#if !UE_BUILD_SHIPPING
void DrawMenuIcon(FDrawCanvas& C, const float X, const float Y, const FLinearColor& Color)
{
    C.Box(X, Y, 23.0f, 2.5f, Color);
    C.Box(X, Y + 8.0f, 23.0f, 2.5f, Color);
    C.Box(X, Y + 16.0f, 23.0f, 2.5f, Color);
}
#endif

void DrawPlayIcon(FDrawCanvas& C, const float X, const float Y, const FLinearColor& Color)
{
    C.Line({{X, Y}, {X + 18.0f, Y + 12.0f}, {X, Y + 24.0f}, {X, Y}}, Color, 2.8f);
}

void DrawLayoutSwitchIcon(FDrawCanvas& C, const float X, const float Y, const bool bPortrait, const FLinearColor& Color)
{
    if (bPortrait)
    {
        C.Border(X + 4.0f, Y, 9.0f, 18.0f, Color, 1.2f);
        C.Box(X + 6.0f, Y + 3.0f, 5.0f, 1.2f, Color);
        return;
    }
    C.Border(X, Y + 4.0f, 18.0f, 9.0f, Color, 1.2f);
    C.Box(X + 3.0f, Y + 6.0f, 1.2f, 5.0f, Color);
}

#if !UE_BUILD_SHIPPING
void DrawSaveIcon(FDrawCanvas& C, const float X, const float Y, const FLinearColor& Color)
{
    C.Line({{X + 10.0f, Y}, {X + 10.0f, Y + 17.0f}}, Color, 2.5f);
    C.Line({{X + 3.0f, Y + 11.0f}, {X + 10.0f, Y + 18.0f}, {X + 17.0f, Y + 11.0f}}, Color, 2.5f);
    C.Line({{X, Y + 24.0f}, {X, Y + 19.0f}, {X + 20.0f, Y + 19.0f}, {X + 20.0f, Y + 24.0f}}, Color, 2.0f);
}

void DrawCloseIcon(FDrawCanvas& C, const float X, const float Y, const FLinearColor& Color)
{
    C.Line({{X, Y}, {X + 20.0f, Y + 20.0f}}, Color, 3.0f);
    C.Line({{X + 20.0f, Y}, {X, Y + 20.0f}}, Color, 3.0f);
}
#endif

void DrawSynthwaveBackdrop(
    FDrawCanvas& C,
    const float Width,
    const float Height,
    const bool bPortrait,
    const FLinearColor& Accent)
{
    const float HorizonY = bPortrait ? 300.0f : 190.0f;
    const float SunCenterX = Width * 0.5f;
    const float SunCenterY = bPortrait ? 146.0f : 102.0f;
    const float SunRadius = bPortrait ? 116.0f : 96.0f;

    // Etoiles pixelisees deterministes : l'accueil garde exactement la meme
    // composition a chaque frame et ne scintille pas sous le texte.
    for (int32 StarIndex = 0; StarIndex < (bPortrait ? 30 : 42); ++StarIndex)
    {
        const float X = FMath::Fmod(31.0f + StarIndex * 137.0f, Width - 28.0f) + 14.0f;
        const float Y = FMath::Fmod(17.0f + StarIndex * 71.0f, HorizonY - 22.0f) + 8.0f;
        const float Size = StarIndex % 7 == 0 ? 2.0f : 1.0f;
        C.Box(X, Y, Size, Size, FLinearColor(0.66f, 0.86f, 1.0f, StarIndex % 5 == 0 ? 0.30f : 0.16f));
    }

    // Soleil a bandes original, construit en Slate. Il evoque une affiche VHS
    // sans importer ni recopier une image stock.
    const float StripStep = bPortrait ? 10.0f : 8.0f;
    for (float Offset = -SunRadius; Offset <= SunRadius; Offset += StripStep)
    {
        const float HalfWidth = FMath::Sqrt(FMath::Max(0.0f, SunRadius * SunRadius - Offset * Offset));
        const float Alpha = FMath::Lerp(0.10f, 0.24f, (Offset + SunRadius) / (SunRadius * 2.0f));
        const FLinearColor SunColor(
            1.0f,
            FMath::Lerp(0.42f, 0.03f, (Offset + SunRadius) / (SunRadius * 2.0f)),
            FMath::Lerp(0.03f, 0.58f, (Offset + SunRadius) / (SunRadius * 2.0f)),
            Alpha);
        C.Box(SunCenterX - HalfWidth, SunCenterY + Offset, HalfWidth * 2.0f,
            bPortrait ? 5.0f : 4.0f, SunColor);
    }

    // Grille d'horizon : lignes de fuite espacees de facon non lineaire pour
    // donner de la profondeur tout en restant derriere les panneaux opaques.
    for (int32 RayIndex = -8; RayIndex <= 8; ++RayIndex)
    {
        const float EndX = Width * 0.5f + RayIndex * Width * 0.105f;
        C.Line({FVector2D(Width * 0.5f, HorizonY), FVector2D(EndX, Height)},
            FLinearColor(Accent.R, Accent.G, Accent.B, 0.10f), 0.75f);
    }
    for (int32 LineIndex = 0; LineIndex <= 11; ++LineIndex)
    {
        const float T = static_cast<float>(LineIndex) / 11.0f;
        const float Y = HorizonY + FMath::Pow(T, 1.72f) * (Height - HorizonY);
        C.Box(0.0f, Y, Width, LineIndex == 11 ? 2.0f : 1.0f,
            FLinearColor(1.0f, 0.02f, 0.55f, LineIndex == 11 ? 0.22f : 0.09f));
    }
}
}

SRicocheyMenuWidget::~SRicocheyMenuWidget()
{
    if (TouchInputPreProcessor.IsValid()
        && FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().UnregisterInputPreProcessor(
            TouchInputPreProcessor);
    }
    TouchInputPreProcessor.Reset();
}

void SRicocheyMenuWidget::Construct(const FArguments& InArgs)
{
    PlayerController = InArgs._PlayerController;
#if !UE_BUILD_SHIPPING
    bEditorInspectorOpen = FParse::Param(FCommandLine::Get(), TEXT("RicocheyCaptureInspectorOpen"));
    bOptionsControlsOpen = FParse::Param(FCommandLine::Get(), TEXT("RicocheyCaptureControls"));
#endif
    const FString ArtRoot = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Ricochey/Art"));
    WideTitleBrush = MakeShared<FSlateDynamicImageBrush>(
        FName(*FPaths::Combine(ArtRoot, TEXT("ricochey_title_wide.png"))), FVector2D(1920.0f, 1080.0f));
    PortraitTitleBrush = MakeShared<FSlateDynamicImageBrush>(
        FName(*FPaths::Combine(ArtRoot, TEXT("ricochey_title_portrait.png"))), FVector2D(1080.0f, 1920.0f));
    ChildSlot[SNullWidget::NullWidget];
    SetCanTick(true);
}

void SRicocheyMenuWidget::Refresh()
{
    Invalidate(EInvalidateWidgetReason::PaintAndVolatility);
}

FVector2D SRicocheyMenuWidget::ComputeDesiredSize(float /*LayoutScaleMultiplier*/) const
{
    return FVector2D(1280.0f, 720.0f);
}

void SRicocheyMenuWidget::Tick(
    const FGeometry& AllottedGeometry,
    const double InCurrentTime,
    const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    if (!TouchInputPreProcessor.IsValid()
        && FSlateApplication::IsInitialized())
    {
        const TSharedRef<FRicocheyTouchInputPreProcessor> Processor =
            MakeShared<FRicocheyTouchInputPreProcessor>(SharedThis(this));
        FInputPreprocessorRegistrationKey Registration;
        Registration.Type = EInputPreProcessorType::PreGame;
        Registration.Priority = 0;
        if (FSlateApplication::Get().RegisterInputPreProcessor(
            Processor,
            Registration))
        {
            TouchInputPreProcessor = Processor;
        }
    }
#if !UE_BUILD_SHIPPING
    for (const TPair<int32, int32>& Check : PendingTouchCaptureChecks())
    {
        UE_LOG(
            LogTemp,
            Display,
            TEXT("[TouchCapture] idx=%d user=%d captured=%d"),
            Check.Key,
            Check.Value,
            HasMouseCaptureByUser(Check.Value, Check.Key) ? 1 : 0);
    }
    PendingTouchCaptureChecks().Reset();
#endif
    DemoPulseTime = FMath::Fmod(DemoPulseTime + InDeltaTime, 1000.0f);
    const FVector2D Size = AllottedGeometry.GetLocalSize();
    const bool bNowPortrait = Size.Y > Size.X;
    if (bNowPortrait != bPortrait)
    {
        bPortrait = bNowPortrait;
        Refresh();
    }
    const float InstantFps = InDeltaTime > 0.0001f ? 1.0f / InDeltaTime : 120.0f;
    SmoothedFps = FMath::Lerp(SmoothedFps, InstantFps, FMath::Clamp(InDeltaTime * 3.0f, 0.0f, 1.0f));

    // Animations HUD : odometre de score, pulses, banniere de stage, fondu
    // d'ecran. Lecture seule de la simulation, decroissances bornees.
    ScorePulseT = FMath::Max(0.0f, ScorePulseT - InDeltaTime / 0.30f);
    ComboPulseT = FMath::Max(0.0f, ComboPulseT - InDeltaTime / 0.35f);
    StageBannerT = FMath::Max(0.0f, StageBannerT - InDeltaTime / 1.80f);
    PerfectT = FMath::Max(0.0f, PerfectT - InDeltaTime / 0.90f);
    ScreenFadeT = FMath::Max(0.0f, ScreenFadeT - InDeltaTime / 0.28f);
    const ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner != nullptr)
    {
        const uint8 CurrentScreen = static_cast<uint8>(Owner->GetScreen());
        if (CurrentScreen != LastScreen)
        {
            if (LastScreen != 255)
            {
                ScreenFadeT = 1.0f;
            }
            LastScreen = CurrentScreen;
        }
        if (const ARicocheyTunnelPawn* Tunnel = Owner->GetTunnelPawn())
        {
            const FRicocheySimulationState& State = Tunnel->GetSimulationState();
            const bool bInRun = Owner->GetScreen() == ERicocheyScreen::Gameplay;
            if (bInRun)
            {
                if (State.Score < HudLastScore)
                {
                    SmoothedScore = static_cast<float>(State.Score);
                }
                else if (State.Score > HudLastScore)
                {
                    ScorePulseT = 1.0f;
                }
                const float Gap = static_cast<float>(State.Score) - SmoothedScore;
                SmoothedScore = Gap <= 0.0f
                    ? static_cast<float>(State.Score)
                    : FMath::Min(
                        static_cast<float>(State.Score),
                        SmoothedScore + (Gap * 7.0f + 240.0f) * InDeltaTime);
                if (State.Combo > HudLastCombo)
                {
                    ComboPulseT = 1.0f;
                }
                if (HudLastStage >= 0 && State.Stage != HudLastStage && !Owner->IsGameOverActive())
                {
                    StageBannerT = 1.0f;
                    BannerStage = State.Stage + 1;
                }
                if (Tunnel->GetCatchPulseAlpha() > 0.55f && Tunnel->WasLastCatchClutch())
                {
                    PerfectT = FMath::Max(PerfectT, 1.0f);
                }
                HudLastScore = State.Score;
                HudLastCombo = State.Combo;
                HudLastStage = State.Stage;
            }
            else
            {
                SmoothedScore = 0.0f;
                HudLastScore = 0;
                HudLastCombo = 0;
                HudLastStage = -1;
            }
        }
    }
}

int32 SRicocheyMenuWidget::OnPaint(
    const FPaintArgs& Args,
    const FGeometry& AllottedGeometry,
    const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements,
    const int32 LayerId,
    const FWidgetStyle& InWidgetStyle,
    const bool bParentEnabled) const
{
    HitRegions.Reset();
    const ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner == nullptr)
    {
        return LayerId;
    }
    switch (Owner->GetScreen())
    {
    case ERicocheyScreen::Title: return DrawTitleParity(AllottedGeometry, OutDrawElements, LayerId);
    case ERicocheyScreen::Gameplay: return DrawGameplay(AllottedGeometry, OutDrawElements, LayerId);
    case ERicocheyScreen::Map: return DrawMap(AllottedGeometry, OutDrawElements, LayerId);
    case ERicocheyScreen::Options: return DrawOptions(AllottedGeometry, OutDrawElements, LayerId);
#if !UE_BUILD_SHIPPING
    case ERicocheyScreen::Editor: return DrawEditor(AllottedGeometry, OutDrawElements, LayerId);
    case ERicocheyScreen::Admin: return DrawAdmin(AllottedGeometry, OutDrawElements, LayerId);
#endif
    default: return LayerId;
    }
}

int32 SRicocheyMenuWidget::DrawTitleBackground(
    const FGeometry& Geometry,
    FSlateWindowElementList& Elements,
    const int32 Layer,
    const float Shade) const
{
    FDrawCanvas C(Geometry, Elements, Layer, Geometry.GetLocalSize());
    const FSlateBrush* Brush = bPortrait ? PortraitTitleBrush.Get() : WideTitleBrush.Get();
    C.Box(0.0f, 0.0f, Geometry.GetLocalSize().X, Geometry.GetLocalSize().Y, FLinearColor::White, Brush);
    C.Box(0.0f, 0.0f, Geometry.GetLocalSize().X, Geometry.GetLocalSize().Y, FLinearColor(0.0f, 0.0f, 0.0f, Shade));
    return C.Layer;
}

int32 SRicocheyMenuWidget::DrawTitleParity(
    const FGeometry& Geometry,
    FSlateWindowElementList& Elements,
    int32 Layer) const
{
    Layer = DrawTitleBackground(Geometry, Elements, Layer, bPortrait ? 0.14f : 0.18f);
    ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner == nullptr)
    {
        return Layer;
    }

    const ERicocheyRunMode Selected = Owner->GetSelectedMode();
    const FRicocheyModeDefinition& Mode = FRicocheyModeCatalog::Definition(Selected);
    const TArray<FRicocheyModeDefinition>& MainModes = FRicocheyModeCatalog::MainModes();
    const bool bCanStart = FRicocheyModeCatalog::CanStart(Selected, Owner->IsFullGameUnlocked());
    const FRicocheyProgress& PlayerProgress = Owner->GetProgress();
    const int32 Episode1Cleared = PlayerProgress.HighestStageCleared(ERicocheyRunMode::Episode1);
    const int32 OverallRecord = FMath::Max(
        FMath::Max3(
            PlayerProgress.BestScore(ERicocheyRunMode::Episode1),
            PlayerProgress.BestScore(ERicocheyRunMode::Episode2),
            PlayerProgress.BestScore(ERicocheyRunMode::Episode3)),
        PlayerProgress.BestScore(ERicocheyRunMode::Infinite));
    const FString StatsLine1 = FString::Format(Str(ERicocheyText::RecordFormat), {OverallRecord});
    const FString StatsLine2 = FString::Format(Str(ERicocheyText::TitleStatsFormat),
        {Episode1Cleared, PlayerProgress.BestScore(ERicocheyRunMode::Infinite)});

    // Contenu du mode selectionne (donnees reelles de progression). Les
    // libelles viennent de la table 3 langues, le catalogue garde les regles.
    const FString HubKicker = FRicocheyStrings::ModeKicker(Selected);
    const FString HubTitle = FRicocheyStrings::ModeLabel(Selected);
    FString HubDetail;
    float Progress = -1.0f;
    FString ProgressLabel;
    switch (Selected)
    {
    case ERicocheyRunMode::Episode2:
    case ERicocheyRunMode::Episode3:
        HubDetail = Str(ERicocheyText::DetailInPreparation);
        break;
    case ERicocheyRunMode::Infinite:
        HubDetail = Owner->IsFullGameUnlocked()
            ? (PlayerProgress.BestScore(ERicocheyRunMode::Infinite) > 0
                ? FString::Format(Str(ERicocheyText::DetailInfiniteRecordFormat),
                    {PlayerProgress.BestScore(ERicocheyRunMode::Infinite)})
                : FString(Str(ERicocheyText::DetailInfinite)))
            : FString(Str(ERicocheyText::DetailFullGameOnly));
        break;
    case ERicocheyRunMode::Episode1:
    default:
        HubDetail = Episode1Cleared > 0
            ? FString::Format(Str(ERicocheyText::DetailResumeFormat),
                {FMath::Min(Episode1Cleared + 1, 50)})
            : FString(Str(ERicocheyText::DetailAimOpenings));
        Progress = FMath::Clamp(static_cast<float>(Episode1Cleared) / 50.0f, 0.0f, 1.0f);
        ProgressLabel = FString::Printf(TEXT("%d / 50"), Episode1Cleared);
        break;
    }

    // Palette de l'ecran titre refondu (spec dream team) : tout est centre
    // sur l'axe, le carrousel remplace la rangee de chips.
    const FLinearColor PanelFill(0.012f, 0.0f, 0.028f, 0.82f);
    const FLinearColor ArrowFill(0.012f, 0.0f, 0.032f, 0.72f);
    const FLinearColor LockedText(0.478f, 0.161f, 1.0f, 0.75f);
    const FLinearColor MutedBuild(0.22f, 0.33f, 0.48f);
    const int32 ModeCount = MainModes.Num();
    int32 SelectedModeIndex = 0;
    for (int32 Index = 0; Index < ModeCount; ++Index)
    {
        if (MainModes[Index].Mode == Selected)
        {
            SelectedModeIndex = Index;
        }
    }

    // Chevron trace au trait : fiable quel que soit le jeu de glyphes.
    auto DrawChevron = [](FDrawCanvas& C, const float X, const float Y, const float W,
        const float H, const bool bLeft, const FLinearColor& Color)
    {
        const float TipX = bLeft ? X + W * 0.36f : X + W * 0.64f;
        const float BaseX = bLeft ? X + W * 0.62f : X + W * 0.38f;
        C.Line({
            FVector2D(BaseX, Y + H * 0.28f),
            FVector2D(TipX, Y + H * 0.50f),
            FVector2D(BaseX, Y + H * 0.72f)}, Color, 3.0f);
    };

    auto DrawCarousel = [&](FDrawCanvas& C, const float CenterX,
        const float ArrowLeftX, const float ArrowY, const float ArrowW, const float ArrowH,
        const float PanelX, const float PanelY, const float PanelW, const float PanelH,
        const int32 TitleFont, const float BadgeY)
    {
        // Fleche gauche
        C.Box(ArrowLeftX, ArrowY, ArrowW, ArrowH, ArrowFill);
        C.Border(ArrowLeftX, ArrowY, ArrowW, ArrowH, FLinearColor(0.0f, 0.88f, 1.0f, 0.70f), 2.0f);
        DrawChevron(C, ArrowLeftX, ArrowY, ArrowW, ArrowH, true, Cyan);
        AddHit(C.Rect(ArrowLeftX, ArrowY, ArrowW, ArrowH), ERicocheyUiAction::ModeStep, -1);
        // Fleche droite (symetrique)
        const float ArrowRightX = 2.0f * CenterX - ArrowLeftX - ArrowW;
        C.Box(ArrowRightX, ArrowY, ArrowW, ArrowH, ArrowFill);
        C.Border(ArrowRightX, ArrowY, ArrowW, ArrowH, FLinearColor(0.0f, 0.88f, 1.0f, 0.70f), 2.0f);
        DrawChevron(C, ArrowRightX, ArrowY, ArrowW, ArrowH, false, Cyan);
        AddHit(C.Rect(ArrowRightX, ArrowY, ArrowW, ArrowH), ERicocheyUiAction::ModeStep, 1);
        // Panneau du mode
        C.Box(PanelX, PanelY, PanelW, PanelH, PanelFill);
        C.Border(PanelX, PanelY, PanelW, PanelH,
            bCanStart ? Mode.Accent : FLinearColor(0.478f, 0.161f, 1.0f, 0.55f), 2.0f);
        C.Centered(PanelX, PanelY, PanelW, PanelH, HubTitle, TitleFont,
            bCanStart ? Ink : LockedText, true);
        if (!bCanStart)
        {
            const float BadgeW = PanelW * 0.55f;
            const float BadgeX = CenterX - BadgeW * 0.5f;
            C.Box(BadgeX, BadgeY, BadgeW, 20.0f, FLinearColor(0.10f, 0.0f, 0.19f, 0.92f));
            C.Border(BadgeX, BadgeY, BadgeW, 20.0f, FLinearColor(1.0f, 0.50f, 0.0f, 0.60f), 1.0f);
            C.Centered(BadgeX, BadgeY, BadgeW, 20.0f, Str(ERicocheyText::Soon), 10, Orange, true);
        }
    };

    auto DrawDots = [&](FDrawCanvas& C, const float CenterX, const float Y)
    {
        const float Spacing = 28.0f;
        const float FirstCenter = CenterX - Spacing * (ModeCount - 1) * 0.5f;
        for (int32 Index = 0; Index < ModeCount; ++Index)
        {
            const float DotCenter = FirstCenter + Index * Spacing;
            const bool bActive = Index == SelectedModeIndex;
            if (bActive)
            {
                C.Box(DotCenter - 7.0f, Y - 2.0f, 14.0f, 14.0f,
                    FLinearColor(Mode.Accent.R, Mode.Accent.G, Mode.Accent.B, 0.30f));
                C.Box(DotCenter - 5.0f, Y, 10.0f, 10.0f, Mode.Accent);
            }
            else
            {
                C.Box(DotCenter - 5.0f, Y, 10.0f, 10.0f, FLinearColor(0.02f, 0.01f, 0.06f, 0.85f));
                C.Border(DotCenter - 5.0f, Y, 10.0f, 10.0f, FLinearColor(0.85f, 0.90f, 1.0f, 0.45f), 1.0f);
            }
            AddHit(C.Rect(DotCenter - 13.0f, Y - 8.0f, 26.0f, 26.0f), ERicocheyUiAction::Mode,
                static_cast<int32>(MainModes[Index].Mode));
        }
    };

    auto DrawCta = [&](FDrawCanvas& C, const float X, const float Y, const float W,
        const float H, const int32 FontSize)
    {
        if (bCanStart)
        {
            // CTA dominant : halo accent, coeur sombre, texte blanc — le
            // contraste tient meme sur les accents clairs (retour capture).
            C.Box(X - 6.0f, Y - 6.0f, W + 12.0f, H + 12.0f,
                FLinearColor(Mode.Accent.R, Mode.Accent.G, Mode.Accent.B, 0.32f));
            C.Box(X, Y, W, H,
                FLinearColor(Mode.Accent.R * 0.16f, Mode.Accent.G * 0.16f, Mode.Accent.B * 0.16f, 0.97f));
            C.Border(X, Y, W, H, Mode.Accent, 2.5f);
            C.Border(X + 4.0f, Y + 4.0f, W - 8.0f, H - 8.0f, FLinearColor(1.0f, 1.0f, 1.0f, 0.22f), 1.0f);
            C.Centered(X, Y, W, H, Str(ERicocheyText::Play), FontSize, Ink, true);
        }
        else
        {
            C.Box(X, Y, W, H, FLinearColor(0.078f, 0.031f, 0.125f, 0.90f));
            C.Border(X, Y, W, H, FLinearColor(0.478f, 0.161f, 1.0f, 0.50f), 2.0f);
            C.Centered(X, Y, W, H, Str(ERicocheyText::Soon), FMath::Max(10, FontSize - 4), Orange, true);
        }
        // Pas de zone de clic sur BIENTOT : un mode verrouille ne doit ni
        // sonner ni reagir (revue Codex).
        if (bCanStart)
        {
            AddHit(C.Rect(X, Y, W, H), ERicocheyUiAction::Play);
        }
    };

    auto DrawDetailBlock = [&](FDrawCanvas& C, const float CenterX, const float KickerY,
        const float DetailY, const float TrackY, const float TrackW, const float LabelY,
        const int32 KickerFont, const int32 DetailFont, const float ScrimW, const float ScrimBottom)
    {
        // Voile sombre : le texte et la progression restent lisibles sur
        // l'artwork lumineux du fond (retour capture v23).
        const float ScrimY = KickerY - 10.0f;
        C.Box(CenterX - ScrimW * 0.5f, ScrimY, ScrimW, ScrimBottom - ScrimY,
            FLinearColor(0.006f, 0.002f, 0.020f, 0.78f));
        C.Border(CenterX - ScrimW * 0.5f, ScrimY, ScrimW, ScrimBottom - ScrimY,
            FLinearColor(0.478f, 0.161f, 1.0f, 0.28f), 1.0f);
        C.Centered(CenterX - 400.0f, KickerY, 800.0f, 18.0f, HubKicker, KickerFont, Magenta, true);
        C.Centered(CenterX - 400.0f, DetailY, 800.0f, 24.0f, HubDetail, DetailFont,
            FLinearColor(0.91f, 0.94f, 1.0f));
        if (!bCanStart)
        {
            C.Centered(CenterX - 400.0f, TrackY, 800.0f, 18.0f,
                Str(ERicocheyText::AvailableSoon), DetailFont, Orange, true);
        }
        else if (Progress >= 0.0f)
        {
            const float TrackX = CenterX - TrackW * 0.5f;
            C.Box(TrackX, TrackY, TrackW, 12.0f, FLinearColor(0.07f, 0.03f, 0.16f, 0.9f));
            C.Border(TrackX, TrackY, TrackW, 12.0f, FLinearColor(0.478f, 0.161f, 1.0f, 0.45f), 1.0f);
            if (Progress > 0.0f)
            {
                C.Box(TrackX + 2.0f, TrackY + 2.0f,
                    FMath::Max(2.0f, (TrackW - 4.0f) * Progress), 8.0f, Mode.Accent);
            }
            C.Centered(CenterX - 400.0f, LabelY, 800.0f, 18.0f, ProgressLabel, 13,
                FLinearColor(0.91f, 0.94f, 1.0f, 0.85f));
        }
    };

    auto DrawFooter = [this](FDrawCanvas& C, const float CenterX, const float Y,
        const float Width, const float Gap, const float Height, const int32 FontSize)
    {
#if UE_BUILD_SHIPPING
        const TCHAR* Labels[] = {Str(ERicocheyText::FooterTutorial), Str(ERicocheyText::FooterMap),
            Str(ERicocheyText::FooterOptions)};
        const FLinearColor Colors[] = {FLinearColor(0.95f, 0.86f, 0.0f), Green, FLinearColor(0.48f, 0.58f, 1.0f)};
        constexpr int32 Count = 3;
#else
        // ATELIER + est un outil dev (non Shipping) : libelle non localise.
        const TCHAR* Labels[] = {Str(ERicocheyText::FooterTutorial), Str(ERicocheyText::FooterMap),
            TEXT("ATELIER +"), Str(ERicocheyText::FooterOptions)};
        const FLinearColor Colors[] = {FLinearColor(0.95f, 0.86f, 0.0f), Green, Cyan, FLinearColor(0.48f, 0.58f, 1.0f)};
        constexpr int32 Count = 4;
#endif
        const float StartX = CenterX - (Count * Width + (Count - 1) * Gap) * 0.5f;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const float X = StartX + Index * (Width + Gap);
            DrawFramedButton(C, X, Y, Width, Height, Labels[Index], Colors[Index],
                Index == 2 && Count == 4 ? FMath::Max(8, FontSize - 3) : FontSize);
            ERicocheyUiAction Action = ERicocheyUiAction::Options;
            if (Index == 0)
            {
                Action = ERicocheyUiAction::Tutorial;
            }
            else if (Index == 1)
            {
                Action = ERicocheyUiAction::Map;
            }
#if !UE_BUILD_SHIPPING
            else if (Index == 2)
            {
                Action = ERicocheyUiAction::Editor;
            }
#endif
            AddHit(C.Rect(X, Y, Width, Height), Action);
        }
    };

    if (bPortrait)
    {
        FDrawCanvas C(Geometry, Elements, Layer, FVector2D(440.0f, 956.0f));
        DrawRicocheyLogo(C, 40.0f, 96.0f, 360.0f, 78.0f, 48);
        C.Line({FVector2D(100.0f, 183.0f), FVector2D(340.0f, 183.0f)}, FLinearColor(0.478f, 0.161f, 1.0f, 0.55f), 2.0f);
        C.Line({FVector2D(130.0f, 190.0f), FVector2D(310.0f, 190.0f)}, FLinearColor(1.0f, 0.50f, 0.0f, 0.40f), 1.0f);
        C.Centered(20.0f, 208.0f, 400.0f, 20.0f, StatsLine1, 14, FLinearColor(0.91f, 0.94f, 1.0f, 0.92f));
        C.Centered(20.0f, 230.0f, 400.0f, 18.0f, StatsLine2, 12, Orange);
        if (FPlatformProperties::SupportsWindowedMode())
        {
            C.Box(358.0f, 254.0f, 64.0f, 24.0f, FLinearColor(0.0f, 0.02f, 0.04f, 0.72f));
            C.Border(358.0f, 254.0f, 64.0f, 24.0f, FLinearColor(0.55f, 0.0f, 0.42f, 0.52f), 1.0f);
            C.Text(365.0f, 258.0f, TEXT("D"), 9, Muted, true);
            DrawLayoutSwitchIcon(C, 398.0f, 257.0f, true, FLinearColor(0.0f, 0.82f, 0.72f, 0.75f));
            AddHit(C.Rect(358.0f, 254.0f, 64.0f, 24.0f), ERicocheyUiAction::Layout);
        }

        DrawCarousel(C, 220.0f,
            8.0f, 322.0f, 72.0f, 80.0f,
            92.0f, 314.0f, 256.0f, 96.0f,
            24, 296.0f);
        DrawDetailBlock(C, 220.0f, 432.0f, 454.0f, 488.0f, 300.0f, 510.0f, 11, 13, 396.0f, 572.0f);
        DrawDots(C, 220.0f, 548.0f);
        DrawCta(C, 40.0f, 600.0f, 360.0f, 72.0f, 28);
        DrawFooter(C, 220.0f, 830.0f, 96.0f, 8.0f, 48.0f, 12);
        C.Centered(0.0f, 920.0f, 440.0f, 14.0f, RicocheyBuildLabel, 10, MutedBuild);
        return C.Layer;
    }

    FDrawCanvas C(Geometry, Elements, Layer, FVector2D(1280.0f, 720.0f));
    DrawRicocheyLogo(C, 350.0f, 22.0f, 580.0f, 96.0f, 72);
    C.Line({FVector2D(460.0f, 127.0f), FVector2D(820.0f, 127.0f)}, FLinearColor(0.478f, 0.161f, 1.0f, 0.55f), 2.0f);
    C.Line({FVector2D(520.0f, 134.0f), FVector2D(760.0f, 134.0f)}, FLinearColor(1.0f, 0.50f, 0.0f, 0.40f), 1.0f);
    C.Centered(140.0f, 152.0f, 1000.0f, 22.0f, StatsLine1, 16, FLinearColor(0.91f, 0.94f, 1.0f, 0.92f));
    C.Centered(140.0f, 176.0f, 1000.0f, 20.0f, StatsLine2, 14, Orange);
    if (FPlatformProperties::SupportsWindowedMode())
    {
        C.Box(1196.0f, 91.0f, 52.0f, 23.0f, FLinearColor(0.0f, 0.02f, 0.04f, 0.75f));
        C.Border(1196.0f, 91.0f, 52.0f, 23.0f, FLinearColor(0.45f, 0.0f, 0.35f, 0.58f), 1.0f);
        C.Text(1204.0f, 96.0f, TEXT("D"), 9, Muted, true);
        DrawLayoutSwitchIcon(C, 1228.0f, 94.0f, false, FLinearColor(0.0f, 0.75f, 0.72f, 0.76f));
        AddHit(C.Rect(1196.0f, 91.0f, 52.0f, 23.0f), ERicocheyUiAction::Layout);
    }

    DrawCarousel(C, 640.0f,
        300.0f, 260.0f, 84.0f, 84.0f,
        404.0f, 254.0f, 472.0f, 96.0f,
        34, 236.0f);
    DrawDetailBlock(C, 640.0f, 368.0f, 392.0f, 428.0f, 400.0f, 450.0f, 12, 18, 640.0f, 508.0f);
    DrawDots(C, 640.0f, 484.0f);
    DrawCta(C, 392.0f, 520.0f, 496.0f, 68.0f, 30);
    DrawFooter(C, 640.0f, 620.0f, 180.0f, 16.0f, 48.0f, 14);
    C.Centered(0.0f, 688.0f, 1280.0f, 16.0f, RicocheyBuildLabel, 11, MutedBuild);
    return C.Layer;
}

int32 SRicocheyMenuWidget::DrawGameplay(
    const FGeometry& Geometry,
    FSlateWindowElementList& Elements,
    const int32 Layer) const
{
    const ARicocheyPlayerController* Owner = PlayerController.Get();
    const ARicocheyTunnelPawn* Tunnel = Owner != nullptr ? Owner->GetTunnelPawn() : nullptr;
    if (Tunnel == nullptr)
    {
        return Layer;
    }
    const FRicocheySimulationState& State = Tunnel->GetSimulationState();
    const float HudScale = Owner->IsLargeHudEnabled() ? 1.20f : 1.0f;
    const FVector2D Virtual = bPortrait ? FVector2D(440.0f, 956.0f) : FVector2D(956.0f, 440.0f);
    FDrawCanvas C(Geometry, Elements, Layer, Virtual);
    const float W = Virtual.X;
    const float H = Virtual.Y;
    const bool bNativeTouchUi = UseMobileTouchUi();
    const bool bAdvanceLeftActive = bMouseAdvanceHeld
        || CockpitTouchState.IsPressed(ERicocheyCockpitTouchButton::AdvanceLeft);
    const bool bAdvanceRightActive = bMouseAdvanceHeld
        || CockpitTouchState.IsPressed(ERicocheyCockpitTouchButton::AdvanceRight);
    const bool bBoostActive = bMouseBoostHeld
        || CockpitTouchState.IsPressed(ERicocheyCockpitTouchButton::Boost);
    const FCockpitLayout Cockpit = MakeCockpitLayout(bPortrait, W, H);

    // Flashs plein ecran pilotes par le pawn : impact positif (bleu),
    // danger (rouge, orange en mode daltonien), white-out de stage.
    const float ImpactFlash = Tunnel->GetImpactFlashAlpha();
    if (ImpactFlash > 0.004f)
    {
        C.Box(0.0f, 0.0f, W, H, FLinearColor(0.45f, 0.62f, 1.0f, ImpactFlash));
    }
    const float DangerFlash = Tunnel->GetDangerFlashAlpha();
    if (DangerFlash > 0.004f)
    {
        const FLinearColor DangerColor = Owner->IsColorAssistEnabled()
            ? FLinearColor(1.0f, 0.55f, 0.05f, DangerFlash)
            : FLinearColor(1.0f, 0.06f, 0.10f, DangerFlash);
        C.Box(0.0f, 0.0f, W, H, DangerColor);
    }
    const float ClearFlash = Tunnel->GetStageClearFlashAlpha();
    if (ClearFlash > 0.004f)
    {
        C.Box(0.0f, 0.0f, W, H, FLinearColor(0.92f, 0.97f, 1.0f, ClearFlash));
    }
    // Distance au prochain mur NON FRANCHI, dans le repere du joueur : c'est
    // la seule donnee tactique qui compte reellement en jeu (elle remplace le
    // radar decoratif). -1 si plus aucun mur devant.
    float CockpitGateDistance = -1.0f;
    {
        const FRicocheyLevelPack& Pack = Tunnel->GetLevelPack();
        const int32 StageIdx = Tunnel->GetCurrentStageIndex();
        if (Pack.IsValidIndex(StageIdx))
        {
            const FRicocheyStageData& CockpitStage = Pack.Stage(StageIdx);
            for (const FRicocheyGateData& CockpitGate : CockpitStage.Gates)
            {
                const float Ahead = CockpitGate.Z - static_cast<float>(State.Travel);
                if (Ahead > 0.0f)
                {
                    CockpitGateDistance = Ahead;
                    break;
                }
            }
        }
    }
    FRicocheyCockpitBonus CockpitBonus;
    CockpitBonus.bShield = State.bShield;
    CockpitBonus.ScoreMultiplierTime = State.ScoreMultiplierTime;
    CockpitBonus.PierceTime = State.PierceTime;
    CockpitBonus.FastTime = State.FastTime;
    CockpitBonus.TwinTime = State.TwinTime;
    CockpitBonus.bTwinActive = State.bTwinActive;
    CockpitBonus.MultiBalls = State.ExtraBalls.Num();
    DrawCockpitFrame(
        C,
        W,
        H,
        bPortrait,
        bNativeTouchUi,
        bAdvanceLeftActive,
        bBoostActive,
        bAdvanceRightActive,
        State.Speed,
        State.bShield,
        State.Lives,
        State.StageTime,
        State.Combo,
        CockpitGateDistance,
        CockpitBonus,
        Cockpit);

    const float TopY = bPortrait ? 72.0f : 20.0f;
    const float LeftMargin = bPortrait
        ? 22.0f
        : Owner->IsAdminActive() ? 104.0f : 34.0f;
    const int32 StageFont = FMath::RoundToInt((bPortrait ? 20.0f : 14.0f) * HudScale);
    C.Text(LeftMargin, TopY, FString::Format(Str(ERicocheyText::StageFormat), {State.Stage + 1}), StageFont,
        bPortrait ? FLinearColor(0.85f, 0.87f, 0.95f) : FLinearColor(0.35f, 0.44f, 0.57f));
    const float LifeRadius = (bPortrait ? 15.0f : 9.0f) * HudScale;
    const float LifeY = TopY + StageFont + (bPortrait ? 25.0f : 15.0f);
    const int32 ShownLives = FMath::Min(State.Lives, 9);
    for (int32 Life = 0; Life < FMath::Max(5, ShownLives); ++Life)
    {
        DrawChromeOrb(C, LeftMargin + LifeRadius + Life * LifeRadius * 2.16f, LifeY, LifeRadius, Life < ShownLives);
    }
    if (State.bShield)
    {
        // Bouclier actif : lisere cyan protecteur autour de la rangee de vies.
        const float ShieldWidth = FMath::Max(5, ShownLives) * LifeRadius * 2.16f + 6.0f;
        C.Border(LeftMargin - 4.0f, LifeY - LifeRadius - 4.0f, ShieldWidth,
            LifeRadius * 2.0f + 8.0f, FLinearColor(0.0f, 0.9f, 1.0f, 0.75f), 1.5f);
    }
    if (State.ScoreMultiplierTime > 0.0f)
    {
        // Bonus x2 : badge dore avec le temps restant.
        const float BadgeY = LifeY + LifeRadius * 2.0f + 8.0f;
        C.Box(LeftMargin, BadgeY, 76.0f, 20.0f, FLinearColor(0.12f, 0.08f, 0.0f, 0.85f));
        C.Border(LeftMargin, BadgeY, 76.0f, 20.0f, FLinearColor(1.0f, 0.72f, 0.10f, 0.85f), 1.0f);
        C.Centered(LeftMargin, BadgeY, 76.0f, 20.0f,
            FString::Format(Str(ERicocheyText::MultiplierFormat),
                {FMath::CeilToInt(State.ScoreMultiplierTime)}), 10,
            FLinearColor(1.0f, 0.85f, 0.35f), true);
    }

    if (FPlatformProperties::SupportsWindowedMode())
    {
        const float LayoutX = (W - 54.0f) * 0.5f;
        const float LayoutY = TopY + 16.0f;
        C.Box(LayoutX, LayoutY, 54.0f, 22.0f, FLinearColor(0.01f, 0.01f, 0.06f, 0.56f));
        C.Border(LayoutX, LayoutY, 54.0f, 22.0f, FLinearColor(0.44f, 0.0f, 0.38f, 0.46f), 1.0f);
        C.Text(LayoutX + 8.0f, LayoutY + 5.0f, TEXT("D"), 8, Muted, true);
        DrawLayoutSwitchIcon(C, LayoutX + 33.0f, LayoutY + 4.0f, bPortrait, FLinearColor(0.0f, 0.72f, 0.65f, 0.72f));
        AddHit(C.Rect(LayoutX, LayoutY, 54.0f, 22.0f), ERicocheyUiAction::Layout);
    }

    // Timer : passe en alerte pulsee sous 10 secondes.
    const FString Time = FString::Printf(TEXT("%03d"), FMath::Clamp(FMath::FloorToInt(State.StageTime), 0, 999));
    const float TimerHeight = (bPortrait ? 34.0f : 18.0f) * HudScale;
    const float TimerWidth = LedWidth(Time.Len(), TimerHeight);
    const bool bTimerUrgent = State.StageTime < 10.0f;
    const float UrgentPulse = bTimerUrgent
        ? 0.5f + 0.5f * FMath::Sin(State.StageTime * 9.0f)
        : 0.0f;
    const FLinearColor TimerColor = bTimerUrgent
        ? FMath::Lerp(FLinearColor(1.0f, 0.28f, 0.02f), FLinearColor(1.0f, 0.02f, 0.02f), UrgentPulse)
        : FLinearColor(1.0f, 0.28f, 0.02f);
    // BLOC DROIT STRUCTURE (David 03/08 : « en haut les score etc c mal foutu »).
    // Score et chrono etaient poses a des positions arbitraires (W*0.68 et
    // W-92) sans alignement ni libelle. Ils forment desormais un groupe cale
    // sur la MEME marge droite, chacun sous son intitule.
    const float RightMargin = bPortrait ? 22.0f : 26.0f;
    const float TimerX = W - RightMargin - TimerWidth;
    C.Text(TimerX, TopY - (bPortrait ? 12.0f : 9.0f), TEXT("TIME"), bPortrait ? 9 : 8,
        FLinearColor(0.52f, 0.62f, 0.66f, 0.85f), true);
    DrawLedDigits(C, TimerX, TopY + 2.0f, Time, TimerHeight, TimerColor);
    if (State.Combo > 1)
    {
        // Le multiplicateur gonfle a chaque prise et retombe doucement.
        const int32 ComboFont = FMath::RoundToInt(16.0f * (1.0f + 0.45f * ComboPulseT));
        const FLinearColor ComboColor = FMath::Lerp(Orange, FLinearColor(1.0f, 0.95f, 0.6f), ComboPulseT);
        C.Text(W - 88.0f, TopY + TimerHeight + 18.0f, FString::Printf(TEXT("×%d"), State.Combo), ComboFont, ComboColor, true);
    }

    // Odometre : le score affiche court apres le score reel sans le depasser.
    const int32 ShownScore = FMath::Min(State.Score, FMath::RoundToInt(SmoothedScore));
    const FString Score = FString::Printf(TEXT("%03d"), FMath::Clamp(ShownScore, 0, 9999999));
    const float ScoreHeight = (bPortrait ? 26.0f : 18.0f) * HudScale * (1.0f + 0.09f * ScorePulseT);
    const float ScoreWidth = LedWidth(Score.Len(), ScoreHeight);
    const float ScoreY = bPortrait ? 78.0f : 23.0f;
    // Le score se cale a GAUCHE du chrono, meme ligne de base : les deux
    // lectures forment un bloc, au lieu de flotter chacune de leur cote.
    const float ScoreX = bPortrait
        ? (W - ScoreWidth) * 0.5f
        : TimerX - ScoreWidth - 34.0f;
    const FLinearColor ScoreColor = State.Speed > 900.0f ? FLinearColor(1.0f, 0.42f, 0.0f) : FLinearColor(1.0f, 0.10f, 0.06f);
    // RECORD EN DIRECT (finition 03/08) : le meilleur score n'etait lu que
    // dans le menu. Le joueur ne savait donc pas, MANETTE EN MAIN, qu'il etait
    // en train de battre son record — le moment le plus fort d'un jeu d'arcade.
    const int32 BestSoFar = Owner->GetProgress().BestScore(Owner->GetSelectedMode());
    const bool bBeatingRecord = BestSoFar > 0 && State.Score > BestSoFar;
    if (!bPortrait)
    {
        C.Text(ScoreX, ScoreY - 9.0f,
            bBeatingRecord ? TEXT("NEW RECORD") : TEXT("SCORE"), 8,
            bBeatingRecord
                ? FMath::Lerp(FLinearColor(1.0f, 0.78f, 0.10f), FLinearColor(1.0f, 1.0f, 0.72f),
                      0.5f + 0.5f * FMath::Sin(State.StageTime * 6.0f))
                : FLinearColor(0.52f, 0.62f, 0.66f, 0.85f), true);
    }
    DrawLedDigits(C, ScoreX, ScoreY, Score, ScoreHeight, ScoreColor);
    if (PerfectT > 0.01f)
    {
        // Attrape PERFECT au bord du cadre : celebre sans bonus de score.
        const float PerfectAlpha = FMath::Min(1.0f, PerfectT * 1.6f);
        C.Centered((W - 260.0f) * 0.5f, bPortrait ? H * 0.36f : 130.0f, 260.0f, 30.0f,
            Str(ERicocheyText::Perfect), FMath::RoundToInt(24.0f + 5.0f * PerfectT),
            FLinearColor(1.0f, 0.95f, 0.55f, PerfectAlpha), true);
    }
    if (StageBannerT > 0.01f)
    {
        // Banniere de stage : entree rapide, sortie en fondu.
        const float BannerIn = FMath::Clamp((1.0f - StageBannerT) * 6.0f, 0.0f, 1.0f);
        const float BannerAlpha = FMath::Min(1.0f, StageBannerT * 2.6f) * BannerIn;
        const float BannerY = (bPortrait ? H * 0.27f : 96.0f) - (1.0f - BannerIn) * 26.0f;
        C.Centered((W - 340.0f) * 0.5f, BannerY, 340.0f, 44.0f,
            FString::Format(Str(ERicocheyText::StageFormat), {BannerStage}), 34,
            FLinearColor(0.85f, 0.94f, 1.0f, BannerAlpha), true);
    }
    // La vitre Shufflepuck est desormais un VRAI panneau 3D dans la scene
    // (fissures en geometrie, explosion en eclats) — rendue par le pawn,
    // plus rien a dessiner ici.

    // Chips des bonus a duree (oracle main.gd:590-595) : COLLE quand la
    // capture est armee ou la balle collee, PERCE et RAPIDE sur leur timer.
    {
        float ChipX = 16.0f;
        const float ChipY = bPortrait ? 150.0f : 78.0f;
        auto DrawChip = [&](const TCHAR* Label, const FLinearColor& ChipColor)
        {
            const float ChipWidth = 14.0f + 8.2f * FCString::Strlen(Label);
            C.Box(ChipX, ChipY, ChipWidth, 22.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.62f));
            C.Border(ChipX, ChipY, ChipWidth, 22.0f, ChipColor, 1.4f);
            C.Centered(ChipX, ChipY + 4.0f, ChipWidth, 14.0f, Label, 11, ChipColor, true);
            ChipX += ChipWidth + 8.0f;
        };
        if (State.GlueArmTime > 0.0f || State.bBallStuck)
        {
            DrawChip(Str(ERicocheyText::ChipGlue), FLinearColor(0.90f, 0.80f, 0.30f));
        }
        if (State.PierceTime > 0.0f)
        {
            DrawChip(Str(ERicocheyText::ChipPierce), FLinearColor(1.0f, 0.60f, 1.0f));
        }
        if (State.FastTime > 0.0f)
        {
            DrawChip(Str(ERicocheyText::ChipFast), FLinearColor(1.0f, 0.40f, 0.30f));
        }
        if (State.bTwinActive)
        {
            DrawChip(Str(ERicocheyText::ChipTwin), FLinearColor(1.0f, 0.72f, 0.35f));
        }
    }
    if (Owner->IsDemoActive())
    {
        // Attract : le bandeau DEMO se superpose au cockpit complet. Les
        // commandes restent visibles comme pendant une vraie partie ; la
        // moindre entrée rend néanmoins la main au titre avant toute action.
        const float Blink = 0.55f + 0.45f * FMath::Sin(DemoPulseTime * 4.0f);
        const float DemoW = 320.0f;
        const float DemoX = (W - DemoW) * 0.5f;
        const float DemoY = bPortrait ? H * 0.145f : 40.0f;
        C.Box(DemoX, DemoY, DemoW, 62.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.55f));
        C.Border(DemoX, DemoY, DemoW, 62.0f, FLinearColor(1.0f, 0.84f, 0.20f, Blink), 2.0f);
        C.Centered(DemoX, DemoY + 4.0f, DemoW, 34.0f, Str(ERicocheyText::Demo), 28,
            FLinearColor(1.0f, 0.84f, 0.20f, 0.35f + 0.65f * Blink), true);
        C.Centered(DemoX, DemoY + 40.0f, DemoW, 18.0f, Str(ERicocheyText::DemoPressKey), 11,
            FLinearColor(0.92f, 0.96f, 1.0f, 0.9f), true);
    }
#if !UE_BUILD_SHIPPING
    // Sur l'iPhone de test, PAUSE occupe volontairement le centre de la
    // traverse superieure. Le compteur de diagnostic n'apparait donc que
    // lorsque l'admin est actif, afin de garder le cockpit normal propre.
    if (!bNativeTouchUi || Owner->IsAdminActive())
    {
        // Deplace en bas a GAUCHE : centre, il se superposait au bouton PAUSE
        // (qui occupe volontairement le centre de la traverse superieure).
        // Sous la traverse haute, a gauche : zone vide, aucun chevauchement
        // (en bas il tombait sur la baie SHIP STATUS).
        C.Centered(6.0f, TopY + (bPortrait ? 96.0f : 62.0f), 120.0f, 14.0f,
            FString::Printf(TEXT("%d fps"), FMath::RoundToInt(SmoothedFps)), bPortrait ? 10 : 9,
            SmoothedFps >= 58.0f ? FLinearColor(0.40f, 1.0f, 0.50f) : FLinearColor(1.0f, 0.50f, 0.30f), true);
    }
#endif
#if !UE_BUILD_SHIPPING
    const FVector4 EditorButton = Cockpit.Editor;
#endif
    const FVector4 QuitButton = Cockpit.Quit;
#if !UE_BUILD_SHIPPING
    // L'atelier est une fonction admin, pas une commande de vol. Il ne
    // pollue plus le cockpit normal et réapparaît sous forme de switch DEV
    // après activation explicite du mode admin.
    if (Owner->IsAdminActive())
    {
        DrawCockpitSwitch(C, EditorButton.X, EditorButton.Y, EditorButton.Z, EditorButton.W,
            TEXT("DEV"), Cyan, bPortrait ? 8 : 9, true);
        AddHit(C.Rect(EditorButton.X - 6.0f, EditorButton.Y - 6.0f,
            EditorButton.Z + 12.0f, EditorButton.W + 12.0f), ERicocheyUiAction::GameplayEditor);
    }
#endif
    // Sortie discrète façon macOS, éloignée des commandes de vol. La pastille
    // reste minuscule mais sa zone tactile invisible est assez confortable.
    const float QuitCenterX = QuitButton.X + QuitButton.Z * 0.5f;
    const float QuitCenterY = QuitButton.Y + QuitButton.W * 0.5f;
    C.Circle(QuitCenterX, QuitCenterY, QuitButton.Z * 0.5f - 1.0f, 28,
        FLinearColor(0.36f, 0.004f, 0.008f, 0.98f), 4.0f);
    C.Circle(QuitCenterX, QuitCenterY, QuitButton.Z * 0.25f, 28,
        FLinearColor(1.0f, 0.18f, 0.16f, 1.0f), QuitButton.Z * 0.52f);
    const float CrossRadius = QuitButton.Z * 0.22f;
    C.Line({
        FVector2D(QuitCenterX - CrossRadius, QuitCenterY - CrossRadius),
        FVector2D(QuitCenterX + CrossRadius, QuitCenterY + CrossRadius)},
        FLinearColor(0.035f, 0.010f, 0.012f, 0.96f), 2.0f);
    C.Line({
        FVector2D(QuitCenterX + CrossRadius, QuitCenterY - CrossRadius),
        FVector2D(QuitCenterX - CrossRadius, QuitCenterY + CrossRadius)},
        FLinearColor(0.035f, 0.010f, 0.012f, 0.96f), 2.0f);
    AddHit(C.Rect(QuitButton.X - 6.0f, QuitButton.Y - 6.0f,
        QuitButton.Z + 12.0f, QuitButton.W + 12.0f), ERicocheyUiAction::GameplayQuit);
    const bool bShowDriveButtons = bNativeTouchUi
        && !Owner->IsGameplayPaused()
        && !Owner->IsGameOverActive()
        && !Owner->IsVictoryActive();
    const FVector4 PauseButton = Cockpit.Pause;
    DrawCockpitSwitch(
        C,
        PauseButton.X,
        PauseButton.Y,
        PauseButton.Z,
        PauseButton.W,
        Owner->IsGameplayPaused() ? TEXT("RUN") : TEXT("II"),
        FLinearColor(0.35f, 0.62f, 1.0f),
        bPortrait ? 9 : 10,
        Owner->IsGameplayPaused());

    if (bShowDriveButtons)
    {
        DrawCockpitDriveButton(
            C,
            Cockpit.AdvanceLeft,
            Str(ERicocheyText::Advance),
            FLinearColor(0.00f, 0.86f, 1.00f),
            bAdvanceLeftActive,
            false);
        DrawCockpitDriveButton(
            C,
            Cockpit.Boost,
            Str(ERicocheyText::Boost),
            FLinearColor(1.00f, 0.24f, 0.62f),
            bBoostActive,
            true);
        DrawCockpitDriveButton(
            C,
            Cockpit.AdvanceRight,
            Str(ERicocheyText::Advance),
            FLinearColor(0.00f, 0.86f, 1.00f),
            bAdvanceRightActive,
            false);

        // Les façades restent discrètes, mais les zones tactiles occupent la
        // totalité de la console basse. Les trois bandes sont continues : on
        // peut maintenir le pouce sans viser le dessin exact du bouton.
        //
        // CORRECTIF 18/07 : en paysage les bandes débordaient de 28 px VERS LE
        // HAUT, donc dans le terrain de jeu VISIBLE. Une raquette descendue
        // dans cette frange était inattrapable : le doigt posé DESSUS était
        // classé « UI », déclenchait AVANCE/BOOST et ne dirigeait pas — alors
        // que la règle est « un doigt posé sur la raquette la déplace ».
        // Les zones s'arrêtent maintenant au cowl dans les DEUX orientations.
        const float DriveHitTop = Cockpit.ConsoleTop;
        const float LeftRightBoundary = W / 3.0f;
        const float RightBoostBoundary = W * 2.0f / 3.0f;
        AddHit(
            C.Rect(0.0f, DriveHitTop, LeftRightBoundary, H - DriveHitTop),
            ERicocheyUiAction::GameplayAdvance,
            0);
        AddHit(
            C.Rect(
                LeftRightBoundary,
                DriveHitTop,
                RightBoostBoundary - LeftRightBoundary,
                H - DriveHitTop),
            ERicocheyUiAction::GameplayBoost);
        AddHit(
            C.Rect(
                RightBoostBoundary,
                DriveHitTop,
                W - RightBoostBoundary,
                H - DriveHitTop),
            ERicocheyUiAction::GameplayAdvance,
            1);
    }

    // PAUSE est enregistré après les grandes bandes de pilotage : dans leur
    // éventuel recouvrement (portrait), son petit switch garde la priorité.
    AddHit(
        C.Rect(PauseButton.X - 6.0f, PauseButton.Y - 6.0f,
            PauseButton.Z + 12.0f, PauseButton.W + 12.0f),
        ERicocheyUiAction::GameplayPause);
#if !UE_BUILD_SHIPPING
    if (Owner->IsAdminActive())
    {
        C.Box(W - 122.0f, 16.0f, 105.0f, 24.0f, FLinearColor(0.0f, 0.08f, 0.12f, 0.85f));
        C.Border(W - 122.0f, 16.0f, 105.0f, 24.0f, Cyan, 1.0f);
        C.Centered(W - 122.0f, 16.0f, 105.0f, 24.0f, Owner->IsGodMode() ? TEXT("ADMIN · GOD") : TEXT("ADMIN LOCAL"), 9, Ink, true);
    }
#endif
    if ((bNativeTouchUi || Owner->IsGamepadInputActive())
        && State.Stage == 0
        && State.StageTime > 134.0f)
    {
        const bool bGamepadHint = Owner->IsGamepadInputActive();
        const float HintY = Cockpit.ConsoleTop - 27.0f;
        const float HintW = bPortrait ? W - 32.0f : 520.0f;
        const float HintX = (W - HintW) * 0.5f;
        C.Box(HintX, HintY - 2.0f, HintW, 24.0f, FLinearColor(0.002f, 0.012f, 0.020f, 0.84f));
        C.Border(HintX, HintY - 2.0f, HintW, 24.0f, FLinearColor(0.00f, 0.56f, 0.72f, 0.38f), 1.0f);
        C.Centered(HintX, HintY, HintW, 20.0f,
            bGamepadHint
                ? Localized(
                    TEXT("STICK PILOTE  ·  A / RT AVANCE  ·  B / LT BOOST"),
                    TEXT("STICK STEERS  ·  A / RT DRIVE  ·  B / LT BOOST"),
                    TEXT("STICK PILOTA  ·  A / RT AVANZA  ·  B / LT TURBO"))
                : Localized(
                    TEXT("GLISSER POUR PILOTER  ·  AVANCE SUR LES COTES  ·  BOOST AU CENTRE"),
                    TEXT("DRAG TO STEER  ·  DRIVE ON EITHER SIDE  ·  BOOST IN THE CENTER"),
                    TEXT("DESLIZA PARA PILOTAR  ·  AVANZA A LOS LADOS  ·  TURBO AL CENTRO")),
            bPortrait ? 10 : 9,
            FLinearColor(0.62f, 0.84f, 0.94f, 0.66f), true);
    }

    // Ecran de victoire ULTIMATE LIGHT : l'episode entier est termine.
    if (Owner->IsVictoryActive())
    {
        C.Box(0.0f, 0.0f, W, H, FLinearColor(0.01f, 0.005f, 0.0f, 0.86f));
        AddHit(C.Rect(0.0f, 0.0f, W, H), ERicocheyUiAction::None);
        const float PanelWidth = bPortrait ? 396.0f : 560.0f;
        const float PanelHeight = bPortrait ? 340.0f : 300.0f;
        const float PanelX = (W - PanelWidth) * 0.5f;
        const float PanelY = (H - PanelHeight) * (bPortrait ? 0.40f : 0.44f);
        C.Box(PanelX - 6.0f, PanelY - 6.0f, PanelWidth + 12.0f, PanelHeight + 12.0f,
            FLinearColor(1.0f, 0.85f, 0.25f, 0.25f));
        C.Box(PanelX, PanelY, PanelWidth, PanelHeight, FLinearColor(0.03f, 0.02f, 0.0f, 0.97f));
        C.Border(PanelX, PanelY, PanelWidth, PanelHeight, FLinearColor(1.0f, 0.85f, 0.25f), 2.5f);
        C.Centered(PanelX, PanelY + 20.0f, PanelWidth, 34.0f, Str(ERicocheyText::VictoryTitle), bPortrait ? 26 : 30,
            FLinearColor(1.0f, 0.92f, 0.45f), true);
        C.Centered(PanelX, PanelY + 64.0f, PanelWidth, 20.0f, Str(ERicocheyText::VictorySubtitle), 12,
            FLinearColor(0.91f, 0.94f, 1.0f), true);
        const FString WinScore = FString::Printf(TEXT("%03d"), FMath::Clamp(Owner->GetGameOverScore(), 0, 9999999));
        const float WinHeight = 38.0f;
        const float WinWidth = LedWidth(WinScore.Len(), WinHeight);
        DrawLedDigits(C, PanelX + (PanelWidth - WinWidth) * 0.5f, PanelY + 98.0f, WinScore,
            WinHeight, FLinearColor(1.0f, 0.72f, 0.10f));
        C.Centered(PanelX, PanelY + 150.0f, PanelWidth, 20.0f,
            Str(Owner->WasGameOverRecord() ? ERicocheyText::NewRecord : ERicocheyText::WellDone),
            13, FLinearColor(1.0f, 0.85f, 0.25f), true);
        const float WinButtonY = PanelY + PanelHeight - 74.0f;
        const float WinButtonWidth = (PanelWidth - 54.0f) * 0.5f;
        DrawFramedButton(C, PanelX + 18.0f, WinButtonY, WinButtonWidth, 52.0f, Str(ERicocheyText::Retry),
            FLinearColor(0.10f, 1.0f, 0.45f), 16);
        AddHit(C.Rect(PanelX + 18.0f, WinButtonY, WinButtonWidth, 52.0f), ERicocheyUiAction::GameOverRetry);
        DrawFramedButton(C, PanelX + PanelWidth - WinButtonWidth - 18.0f, WinButtonY, WinButtonWidth, 52.0f,
            Str(ERicocheyText::Menu), FLinearColor(0.42f, 0.55f, 1.0f), 16);
        AddHit(C.Rect(PanelX + PanelWidth - WinButtonWidth - 18.0f, WinButtonY, WinButtonWidth, 52.0f),
            ERicocheyUiAction::GameOverMenu);
        return C.Layer;
    }

    // Ecran de fin de run : dessine en dernier, ses zones de clic priment
    // (la resolution des hits part du dernier ajoute).
    if (Owner->IsGameOverActive())
    {
        C.Box(0.0f, 0.0f, W, H, FLinearColor(0.0f, 0.0f, 0.02f, 0.84f));
        AddHit(C.Rect(0.0f, 0.0f, W, H), ERicocheyUiAction::None);
        const float PanelWidth = bPortrait ? 384.0f : 520.0f;
        const float PanelHeight = bPortrait ? 320.0f : 288.0f;
        const float PanelX = (W - PanelWidth) * 0.5f;
        const float PanelY = (H - PanelHeight) * (bPortrait ? 0.42f : 0.46f);
        C.Box(PanelX, PanelY, PanelWidth, PanelHeight, FLinearColor(0.008f, 0.004f, 0.03f, 0.97f));
        C.Border(PanelX, PanelY, PanelWidth, PanelHeight, FLinearColor(1.0f, 0.05f, 0.30f), 2.5f);
        C.Centered(PanelX, PanelY + 22.0f, PanelWidth, 40.0f, Str(ERicocheyText::GameOver), 34,
            FLinearColor(1.0f, 0.12f, 0.28f), true);
        C.Centered(PanelX, PanelY + 78.0f, PanelWidth, 22.0f,
            FString::Format(Str(ERicocheyText::StageFormat), {Owner->GetGameOverStage() + 1}), 14,
            FLinearColor(0.62f, 0.76f, 0.92f), true);
        const FString FinalScore = FString::Printf(TEXT("%03d"), FMath::Clamp(Owner->GetGameOverScore(), 0, 9999999));
        const float FinalHeight = 36.0f;
        const float FinalWidth = LedWidth(FinalScore.Len(), FinalHeight);
        DrawLedDigits(C, PanelX + (PanelWidth - FinalWidth) * 0.5f, PanelY + 108.0f, FinalScore,
            FinalHeight, FLinearColor(1.0f, 0.10f, 0.06f));
        const int32 BestScore = Owner->GetProgress().BestScore(Owner->GetSelectedMode());
        C.Centered(PanelX, PanelY + 156.0f, PanelWidth, 20.0f,
            Owner->WasGameOverRecord()
                ? FString(Str(ERicocheyText::NewRecord))
                : FString::Format(Str(ERicocheyText::RecordFormat), {BestScore}),
            13,
            Owner->WasGameOverRecord() ? FLinearColor(1.0f, 0.85f, 0.25f) : FLinearColor(0.52f, 0.64f, 0.82f),
            true);
        const float ButtonY = PanelY + PanelHeight - 74.0f;
        const float ButtonWidth = (PanelWidth - 54.0f) * 0.5f;
        DrawFramedButton(C, PanelX + 18.0f, ButtonY, ButtonWidth, 52.0f, Str(ERicocheyText::Retry),
            FLinearColor(0.10f, 1.0f, 0.45f), 18);
        AddHit(C.Rect(PanelX + 18.0f, ButtonY, ButtonWidth, 52.0f), ERicocheyUiAction::GameOverRetry);
        DrawFramedButton(C, PanelX + PanelWidth - ButtonWidth - 18.0f, ButtonY, ButtonWidth, 52.0f,
            Str(ERicocheyText::Menu), FLinearColor(0.42f, 0.55f, 1.0f), 18);
        AddHit(C.Rect(PanelX + PanelWidth - ButtonWidth - 18.0f, ButtonY, ButtonWidth, 52.0f),
            ERicocheyUiAction::GameOverMenu);
    }
    if (ScreenFadeT > 0.01f)
    {
        C.Box(0.0f, 0.0f, W, H, FLinearColor(0.0f, 0.0f, 0.0f, 0.75f * ScreenFadeT));
    }
    return C.Layer;
}

int32 SRicocheyMenuWidget::DrawMap(
    const FGeometry& Geometry,
    FSlateWindowElementList& Elements,
    int32 Layer) const
{
    Layer = DrawTitleBackground(Geometry, Elements, Layer, 0.78f);
    FDrawCanvas C(Geometry, Elements, Layer, FVector2D(1376.0f, 1032.0f));
    DrawRicocheyLogo(C, 335.0f, 53.0f, 706.0f, 130.0f, 77,
        FLinearColor(0.0f, 0.045f, 0.11f, 0.98f),
        FLinearColor(0.0f, 0.20f, 0.52f, 0.88f),
        FLinearColor(0.0f, 0.0f, 0.0f, 0.78f));
    C.Box(91.0f, 198.0f, 1194.0f, 697.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.95f));
    C.Border(97.0f, 205.0f, 1182.0f, 682.0f, Cyan, 2.0f);
    C.Centered(370.0f, 213.0f, 636.0f, 45.0f, Str(ERicocheyText::MapTitle), 32, Ink, true);

    // Donnees reelles : la carte reflete la progression sauvegardee.
    const ARicocheyPlayerController* MapOwner = PlayerController.Get();
    const int32 Cleared = MapOwner != nullptr
        ? MapOwner->GetProgress().HighestStageCleared(ERicocheyRunMode::Episode1)
        : 0;
    const int32 NextStage = FMath::Min(Cleared, 49);
    const int32 SelectedChapter = NextStage / 4;
    C.Centered(430.0f, 258.0f, 516.0f, 20.0f,
        FString::Format(Str(ERicocheyText::MapStatsFormat), {Cleared}),
        13, FLinearColor(0.32f, 0.66f, 1.0f));
    C.Box(112.0f, 284.0f, 1152.0f, 1.0f, FLinearColor(0.78f, 0.0f, 0.40f, 0.65f));
    const float CardW = 223.0f;
    const float CardH = 159.0f;
    auto CardPosition = [](const int32 Chapter)
    {
        const int32 Row = Chapter / 5;
        const int32 NaturalColumn = Chapter % 5;
        const int32 Column = Row % 2 == 1 ? 4 - NaturalColumn : NaturalColumn;
        return FVector2D(112.0f + Column * 232.0f, 293.0f + Row * 168.0f);
    };
    for (int32 Chapter = 0; Chapter < 12; ++Chapter)
    {
        const FVector2D Start = CardPosition(Chapter) + FVector2D(CardW * 0.5f, CardH * 0.5f);
        const FVector2D End = CardPosition(Chapter + 1) + FVector2D(CardW * 0.5f, CardH * 0.5f);
        const float Blend = static_cast<float>(Chapter) / 11.0f;
        const FLinearColor Path = FMath::Lerp(Cyan, Magenta, Blend);
        C.Line({Start, End}, FLinearColor(Path.R, Path.G, Path.B, 0.20f), 3.0f);
        C.Line({Start, End}, FLinearColor(Path.R, Path.G, Path.B, 0.42f), 1.0f);
    }
    for (int32 Chapter = 0; Chapter < 13; ++Chapter)
    {
        const FVector2D Position = CardPosition(Chapter);
        const float X = Position.X;
        const float Y = Position.Y;
        const int32 FirstIndex = Chapter * 4;
        const int32 LastIndex = FMath::Min(49, FirstIndex + 3);
        const int32 StageCount = LastIndex - FirstIndex + 1;
        const int32 ChapterCleared = FMath::Clamp(Cleared - FirstIndex, 0, StageCount);
        const bool bOpen = FirstIndex <= Cleared;
        const bool bSelected = Chapter == SelectedChapter;
        const FLinearColor Accent = bSelected ? Magenta : bOpen ? Green : FLinearColor(0.05f, 0.10f, 0.18f);
        C.Box(X, Y, CardW, CardH, FLinearColor(0.0f, 0.005f, 0.01f, 0.92f));
        C.Border(X, Y, CardW, CardH, Accent, bSelected ? 3.0f : 1.5f);
        C.Text(X + 11.0f, Y + 10.0f,
            FString::Format(Str(ERicocheyText::MapChapterFormat),
                {FString::Printf(TEXT("%02d"), Chapter + 1)}),
            21, bOpen ? Ink : FLinearColor(0.28f, 0.31f, 0.34f), true);
        C.Text(X + 11.0f, Y + 39.0f, FString::Printf(TEXT("S%d–%d"), FirstIndex + 1, LastIndex + 1), 13, bOpen ? Green : FLinearColor(0.09f, 0.14f, 0.20f));
        if (bOpen)
        {
            for (int32 Stage = 0; Stage < StageCount; ++Stage)
            {
                const float SX = X + 30.0f + Stage * 50.0f;
                const bool bStageCleared = FirstIndex + Stage < Cleared;
                const bool bStageNext = FirstIndex + Stage == NextStage;
                C.Centered(SX, Y + 83.0f, 35.0f, 18.0f, FString::FromInt(FirstIndex + Stage + 1), 11,
                    bStageCleared
                        ? FLinearColor(0.38f, 0.90f, 0.55f)
                        : bStageNext ? Ink : FLinearColor(0.38f, 0.56f, 0.80f));
                C.Box(SX + 14.0f, Y + 104.0f, 7.0f, 7.0f,
                    bStageCleared
                        ? Orange
                        : bStageNext ? Cyan : FLinearColor(0.12f, 0.15f, 0.20f));
            }
            C.Centered(X + 70.0f, Y + 126.0f, 100.0f, 18.0f,
                FString::Printf(TEXT("%d/%d"), ChapterCleared, StageCount), 13,
                FLinearColor(0.54f, 0.66f, 0.83f), true);
            C.Box(X + 9.0f, Y + 149.0f, CardW - 18.0f, 4.0f, FLinearColor(0.02f, 0.05f, 0.10f));
            C.Box(X + 9.0f, Y + 149.0f, (CardW - 18.0f) * ChapterCleared / FMath::Max(1, StageCount), 4.0f, Accent);
        }
        else
        {
            C.Border(X + CardW - 33.0f, Y + 18.0f, 17.0f, 15.0f, FLinearColor(0.12f, 0.18f, 0.27f), 1.5f);
            C.Line({{X + CardW - 29.0f, Y + 18.0f}, {X + CardW - 29.0f, Y + 14.0f},
                {X + CardW - 20.0f, Y + 14.0f}, {X + CardW - 20.0f, Y + 18.0f}},
                FLinearColor(0.12f, 0.18f, 0.27f), 1.5f);
            C.Centered(X + 65.0f, Y + 126.0f, 100.0f, 18.0f,
                FString::Printf(TEXT("0/%d"), StageCount), 13, FLinearColor(0.15f, 0.22f, 0.32f), true);
        }
    }
    const int32 BestEpisodeScore = MapOwner != nullptr
        ? MapOwner->GetProgress().BestScore(ERicocheyRunMode::Episode1)
        : 0;
    C.Centered(515.0f, 800.0f, 346.0f, 22.0f,
        FString::Format(Str(ERicocheyText::MapFooterFormat),
            {FString::Printf(TEXT("%02d"), SelectedChapter + 1), NextStage + 1, BestEpisodeScore}),
        13, FLinearColor(0.58f, 0.74f, 0.92f));
    DrawFramedButton(C, 111.0f, 827.0f, 390.0f, 50.0f, Str(ERicocheyText::Close), FLinearColor(0.42f, 0.55f, 1.0f), 20);
    DrawFramedButton(C, 510.0f, 827.0f, 754.0f, 50.0f,
        FString::Format(Str(ERicocheyText::MapPlayFormat), {NextStage + 1}), Green, 20);
    AddHit(C.Rect(111.0f, 827.0f, 390.0f, 50.0f), ERicocheyUiAction::Close);
    AddHit(C.Rect(510.0f, 827.0f, 754.0f, 50.0f), ERicocheyUiAction::MapPlay);
    return C.Layer;
}

int32 SRicocheyMenuWidget::DrawMobileOptions(
    const FGeometry& Geometry,
    FSlateWindowElementList& Elements,
    const int32 Layer) const
{
    const ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner == nullptr)
    {
        return Layer;
    }
    const bool bTall = Geometry.GetLocalSize().Y > Geometry.GetLocalSize().X;
    const FVector2D Virtual = bTall ? FVector2D(440.0f, 956.0f) : FVector2D(956.0f, 440.0f);
    FDrawCanvas C(Geometry, Elements, Layer, Virtual);
    const float W = Virtual.X;
    const float H = Virtual.Y;

    // Sur iPhone, Options est un vrai ecran : aucun petit panneau flottant,
    // aucune zone du menu titre ne reste interactive derriere.
    C.Box(0.0f, 0.0f, W, H, FLinearColor(0.001f, 0.004f, 0.013f, 0.995f));
    C.Box(0.0f, 0.0f, W, bTall ? 64.0f : 54.0f, FLinearColor(0.015f, 0.025f, 0.075f, 0.98f));
    C.Box(0.0f, bTall ? 62.0f : 52.0f, W, 2.0f, FLinearColor(0.0f, 0.82f, 1.0f, 0.74f));

    auto DrawAction = [this, &C](
        const float X,
        const float Y,
        const float ButtonW,
        const float ButtonH,
        const FString& Label,
        const FLinearColor& Color,
        const int32 FontSize,
        const ERicocheyUiAction Action,
        const int32 Parameter = 0,
        const bool bSelected = false)
    {
        DrawFramedButton(C, X, Y, ButtonW, ButtonH, Label, Color, FontSize, bSelected);
        AddHit(C.Rect(X, Y, ButtonW, ButtonH), Action, Parameter);
    };
    auto DrawOption = [&DrawAction](
        const float X,
        const float Y,
        const float ButtonW,
        const float ButtonH,
        const FString& Label,
        const FLinearColor& Color,
        const int32 FontSize,
        const ERicocheyOptionSetting Setting,
        const bool bSelected = false)
    {
        DrawAction(
            X,
            Y,
            ButtonW,
            ButtonH,
            Label,
            Color,
            FontSize,
            ERicocheyUiAction::Option,
            static_cast<int32>(Setting),
            bSelected);
    };
    auto DrawHeader = [this, &C, &DrawAction, W, bTall](
        const FString& Title,
        const bool bSubPage)
    {
        const float HeaderH = bTall ? 64.0f : 54.0f;
        C.Centered(62.0f, 7.0f, W - 124.0f, HeaderH - 14.0f, Title, bTall ? 25 : 23, Ink, true);
        if (bSubPage)
        {
            DrawAction(
                8.0f,
                8.0f,
                bTall ? 48.0f : 84.0f,
                HeaderH - 16.0f,
                TEXT("‹"),
                Cyan,
                26,
                ERicocheyUiAction::OptionsBack);
        }
        DrawAction(
            W - (bTall ? 56.0f : 92.0f),
            8.0f,
            bTall ? 48.0f : 84.0f,
            HeaderH - 16.0f,
            TEXT("×"),
            Magenta,
            24,
            ERicocheyUiAction::Close);
    };
    auto DrawSlider = [this, &C](
        const float X,
        const float Y,
        const float SliderW,
        const float SliderH,
        const FString& Label,
        const ERicocheyOptionSlider Slider,
        const float Fill,
        const int32 Percent,
        const float LabelW)
    {
        const int32 SliderIndex = static_cast<int32>(Slider);
        C.Text(X, Y + SliderH * 0.32f, Label, SliderH >= 48.0f ? 13 : 11,
            FLinearColor(0.72f, 0.90f, 1.0f), true);
        const float ButtonW = SliderH;
        const float MinusX = X + LabelW;
        const float BarX = MinusX + ButtonW + 4.0f;
        const float PlusX = X + SliderW - ButtonW;
        const float BarW = FMath::Max(30.0f, PlusX - BarX - 4.0f);
        DrawFramedButton(C, MinusX, Y, ButtonW, SliderH, TEXT("-"), Cyan, 17);
        AddHit(C.Rect(MinusX, Y, ButtonW, SliderH),
            ERicocheyUiAction::OptionSliderStep, SliderIndex * 2);
        C.Box(BarX, Y, BarW, SliderH, BlackPanel);
        C.Border(BarX, Y, BarW, SliderH, Cyan, 1.5f);
        const float SafeFill = FMath::Clamp(Fill, 0.0f, 1.0f);
        C.Box(BarX + 3.0f, Y + 3.0f, (BarW - 6.0f) * SafeFill, SliderH - 6.0f,
            FLinearColor(0.0f, 0.58f, 0.78f, 0.86f));
        C.Centered(BarX, Y, BarW, SliderH, FString::Printf(TEXT("%d%%"), Percent),
            SliderH >= 48.0f ? 13 : 11, Ink, true);
        AddHit(C.Rect(BarX, Y, BarW, SliderH),
            ERicocheyUiAction::OptionSliderSet, SliderIndex);
        DrawFramedButton(C, PlusX, Y, ButtonW, SliderH, TEXT("+"), Cyan, 17);
        AddHit(C.Rect(PlusX, Y, ButtonW, SliderH),
            ERicocheyUiAction::OptionSliderStep, SliderIndex * 2 + 1);
    };

    if (bOptionsControlsOpen)
    {
        DrawHeader(Localized(TEXT("COMMANDES"), TEXT("CONTROLS"), TEXT("CONTROLES")), true);
        const FString GestureHint = Localized(
            TEXT("Glissez la raquette d'un doigt. Maintenez un autre doigt sur une commande."),
            TEXT("Drag the paddle with one finger. Hold another finger on a command."),
            TEXT("Desliza la raqueta con un dedo. Manten otro dedo sobre un mando."));
        if (bTall)
        {
            C.Centered(12.0f, 76.0f, W - 24.0f, 34.0f, GestureHint, 11, Muted);
            C.Box(12.0f, 124.0f, W - 24.0f, 384.0f, BlackPanel);
            C.Border(12.0f, 124.0f, W - 24.0f, 384.0f, Cyan, 1.5f);
            C.Centered(18.0f, 142.0f, W - 36.0f, 24.0f,
                Localized(TEXT("PROPULSION DU COCKPIT"), TEXT("COCKPIT PROPULSION"),
                    TEXT("PROPULSION DE CABINA")),
                13, Ink, true);
            DrawCockpitDriveButton(C, FVector4(24.0f, 206.0f, 106.0f, 132.0f),
                Str(ERicocheyText::Advance), Cyan, false, false);
            DrawCockpitDriveButton(C, FVector4(151.0f, 184.0f, 138.0f, 176.0f),
                Str(ERicocheyText::Boost), Magenta, false, true);
            DrawCockpitDriveButton(C, FVector4(310.0f, 206.0f, 106.0f, 132.0f),
                Str(ERicocheyText::Advance), Cyan, false, false);
            C.Centered(22.0f, 382.0f, W - 44.0f, 24.0f,
                Localized(TEXT("AVANCER : bouton gauche OU bouton droit"),
                    TEXT("DRIVE: left OR right button"),
                    TEXT("AVANZAR: boton izquierdo O derecho")),
                11, Cyan, true);
            C.Centered(22.0f, 414.0f, W - 44.0f, 24.0f,
                Localized(TEXT("BOOST central : acceleration maximale"),
                    TEXT("Center BOOST: maximum acceleration"),
                    TEXT("TURBO central: aceleracion maxima")),
                11, Magenta, true);
            C.Centered(22.0f, 462.0f, W - 44.0f, 22.0f,
                Localized(TEXT("Les boutons restent actifs meme si le pouce derive."),
                    TEXT("Buttons remain active if your thumb drifts."),
                    TEXT("Los botones siguen activos si el pulgar se mueve.")),
                10, Green);
        }
        else
        {
            C.Centered(118.0f, 58.0f, W - 236.0f, 20.0f, GestureHint, 10, Muted);
            C.Box(18.0f, 88.0f, W - 36.0f, 298.0f, BlackPanel);
            C.Border(18.0f, 88.0f, W - 36.0f, 298.0f, Cyan, 1.5f);
            DrawCockpitDriveButton(C, FVector4(68.0f, 176.0f, 210.0f, 116.0f),
                Str(ERicocheyText::Advance), Cyan, false, false);
            DrawCockpitDriveButton(C, FVector4((W - 210.0f) * 0.5f, 150.0f, 210.0f, 158.0f),
                Str(ERicocheyText::Boost), Magenta, false, true);
            DrawCockpitDriveButton(C, FVector4(W - 278.0f, 176.0f, 210.0f, 116.0f),
                Str(ERicocheyText::Advance), Cyan, false, false);
            C.Centered(30.0f, 320.0f, W - 60.0f, 22.0f,
                Localized(TEXT("AVANCER DES DEUX COTES  ·  BOOST AU CENTRE"),
                    TEXT("DRIVE ON BOTH SIDES  ·  BOOST IN THE CENTER"),
                    TEXT("AVANZA A AMBOS LADOS  ·  TURBO AL CENTRO")),
                12, Ink, true);
            C.Centered(30.0f, 350.0f, W - 60.0f, 20.0f,
                Localized(TEXT("Maintenir = action continue · relacher = arret immediat"),
                    TEXT("Hold = continuous action · release = immediate stop"),
                    TEXT("Mantener = accion continua · soltar = parada inmediata")),
                10, Green);
        }
        return C.Layer;
    }

    if (bOptionsStyleOpen)
    {
        DrawHeader(Str(ERicocheyText::StyleTitle), true);
        const TCHAR* BallNames[] = {Str(ERicocheyText::BallSteel), Str(ERicocheyText::BallGold),
            Str(ERicocheyText::BallWood), Str(ERicocheyText::BallGlass), Str(ERicocheyText::BallPlasma)};
        const TCHAR* PaddleNames[] = {Str(ERicocheyText::PaddleWhite), Str(ERicocheyText::PaddleCyan),
            Str(ERicocheyText::PaddleAmber), Str(ERicocheyText::PaddleWood), Str(ERicocheyText::PaddleGreen)};
        const FLinearColor BallColors[] = {
            FLinearColor(0.47f, 0.59f, 0.86f), FLinearColor(0.90f, 0.74f, 0.35f),
            FLinearColor(0.67f, 0.47f, 0.27f), FLinearColor(0.59f, 0.86f, 0.92f),
            FLinearColor(0.75f, 0.43f, 0.94f)};
        const FLinearColor PaddleColors[] = {
            FLinearColor(0.89f, 0.89f, 0.91f), FLinearColor(0.47f, 0.86f, 1.0f),
            FLinearColor(0.94f, 0.71f, 0.31f), FLinearColor(0.67f, 0.47f, 0.27f),
            FLinearColor(0.47f, 0.94f, 0.55f)};
        auto DrawCosmeticRow = [this, Owner, &C, bTall](
            const bool bBall,
            const float RowY,
            const TCHAR* const* Names,
            const FLinearColor* Colors,
            const int32 Selected)
        {
            const float Margin = bTall ? 12.0f : 40.0f;
            const float Gap = bTall ? 5.0f : 9.0f;
            const float CardW = bTall ? 79.0f : 168.0f;
            const float CardH = bTall ? 178.0f : 132.0f;
            C.Text(Margin, RowY - 30.0f,
                Str(bBall ? ERicocheyText::StyleBall : ERicocheyText::StylePaddle),
                bTall ? 16 : 13, Cyan, true);
            for (int32 Index = 0; Index < 5; ++Index)
            {
                const float CardX = Margin + Index * (CardW + Gap);
                const bool bOwned = Index == 0 || Owner->IsAdminActive();
                const bool bSelected = Index == Selected;
                C.Box(CardX, RowY, CardW, CardH, BlackPanel);
                C.Border(CardX, RowY, CardW, CardH,
                    bOwned ? Colors[Index] : FLinearColor(0.20f, 0.24f, 0.30f),
                    bSelected ? 2.8f : 1.2f);
                C.Centered(CardX + 2.0f, RowY + 8.0f, CardW - 4.0f, 28.0f,
                    Names[Index], bTall ? 8 : 10, bOwned ? Ink : Muted, true);
                if (bBall)
                {
                    C.Centered(CardX, RowY + (bTall ? 43.0f : 34.0f), CardW,
                        bTall ? 66.0f : 54.0f, TEXT("●"), bTall ? 50 : 42,
                        bOwned ? Colors[Index] : FLinearColor(0.25f, 0.28f, 0.32f), true);
                }
                else
                {
                    C.Border(
                        CardX + CardW * 0.20f,
                        RowY + (bTall ? 60.0f : 48.0f),
                        CardW * 0.60f,
                        bTall ? 42.0f : 34.0f,
                        bOwned ? Colors[Index] : FLinearColor(0.25f, 0.28f, 0.32f),
                        bTall ? 4.0f : 3.0f);
                }
                C.Centered(CardX, RowY + CardH - 42.0f, CardW, 24.0f,
                    bSelected ? Str(ERicocheyText::StyleEquipped)
                              : bOwned ? Str(ERicocheyText::StyleOwned) : TEXT("🔒"),
                    bTall ? 8 : 9, bSelected ? Green : Muted, bSelected);
                AddHit(C.Rect(CardX, RowY, CardW, CardH), ERicocheyUiAction::OptionsCosmetic,
                    (bBall ? 0 : 10) + Index);
            }
        };
        if (bTall)
        {
            C.Centered(12.0f, 76.0f, W - 24.0f, 22.0f, Str(ERicocheyText::StyleNextHint), 11, Muted);
            DrawCosmeticRow(true, 142.0f, BallNames, BallColors, Owner->GetCosmeticBallStyle());
            DrawCosmeticRow(false, 410.0f, PaddleNames, PaddleColors, Owner->GetCosmeticPaddleStyle());
        }
        else
        {
            DrawCosmeticRow(true, 108.0f, BallNames, BallColors, Owner->GetCosmeticBallStyle());
            DrawCosmeticRow(false, 280.0f, PaddleNames, PaddleColors, Owner->GetCosmeticPaddleStyle());
        }
        return C.Layer;
    }

    if (bOptionsDataOpen)
    {
        DrawHeader(Str(ERicocheyText::DataTitle), true);
        const float PanelW = bTall ? W - 32.0f : 640.0f;
        const float PanelH = bTall ? 420.0f : 294.0f;
        const float PanelX = (W - PanelW) * 0.5f;
        const float PanelY = bTall ? 170.0f : 88.0f;
        C.Box(PanelX, PanelY, PanelW, PanelH, BlackPanel);
        C.Border(PanelX, PanelY, PanelW, PanelH, Cyan, 2.0f);
        C.Centered(PanelX, PanelY + 28.0f, PanelW, 30.0f, Str(ERicocheyText::DataSubtitle),
            bTall ? 16 : 14, Ink, true);
        C.Centered(PanelX, PanelY + 67.0f, PanelW, 22.0f, Str(ERicocheyText::DataCount),
            bTall ? 14 : 12, Orange);
        const float ButtonX = PanelX + (bTall ? 18.0f : 24.0f);
        const float ButtonW = PanelW - (bTall ? 36.0f : 48.0f);
        const float ButtonH = bTall ? 58.0f : 48.0f;
        DrawAction(ButtonX, PanelY + 110.0f, ButtonW, ButtonH,
            Str(bLocalTelemetryEnabled ? ERicocheyText::DataMeasuresOn : ERicocheyText::DataMeasuresOff),
            bLocalTelemetryEnabled ? Green : Muted, bTall ? 16 : 14,
            ERicocheyUiAction::OptionsDataToggle, 0, bLocalTelemetryEnabled);
        DrawAction(ButtonX, PanelY + 182.0f, ButtonW, ButtonH,
            Str(bLocalTelemetryCopied ? ERicocheyText::DataCopied : ERicocheyText::DataCopyJson),
            Cyan, bTall ? 16 : 14, ERicocheyUiAction::OptionsDataCopy);
        DrawAction(ButtonX, PanelY + 254.0f, ButtonW, ButtonH,
            Str(bLocalTelemetryClearArmed ? ERicocheyText::DataConfirm : ERicocheyText::DataClear),
            Orange, bTall ? 16 : 14, ERicocheyUiAction::OptionsDataClear);
        return C.Layer;
    }

    DrawHeader(Str(ERicocheyText::OptionsTitle), false);
    const float SensitivityFill =
        (FRicocheyUserSettings::Sensitivity - FRicocheyProgress::SensitivityMin)
        / (FRicocheyProgress::SensitivityMax - FRicocheyProgress::SensitivityMin);
    const int32 ActiveLanguage = FMath::Clamp(FRicocheyUserSettings::LanguageIndex, 0, 2);

    if (bTall)
    {
        DrawAction(16.0f, 78.0f, 144.0f, 48.0f,
            Localized(TEXT("COMMANDES"), TEXT("CONTROLS"), TEXT("CONTROLES")),
            Green, 13, ERicocheyUiAction::OptionsControls);
        DrawAction(168.0f, 78.0f, 120.0f, 48.0f, Str(ERicocheyText::TabStyle),
            Orange, 13, ERicocheyUiAction::OptionsStyle);
        DrawAction(296.0f, 78.0f, 128.0f, 48.0f, Str(ERicocheyText::TabData),
            Cyan, 13, ERicocheyUiAction::OptionsData);

        DrawOption(16.0f, 144.0f, 128.0f, 52.0f,
            Str(Owner->IsSoundEnabled() ? ERicocheyText::SoundOn : ERicocheyText::SoundOff),
            Green, 14, ERicocheyOptionSetting::ToggleSound, Owner->IsSoundEnabled());
        DrawOption(156.0f, 144.0f, 128.0f, 52.0f,
            Str(Owner->IsMusicEnabled() ? ERicocheyText::MusicOn : ERicocheyText::MusicOff),
            Green, 13, ERicocheyOptionSetting::ToggleMusic, Owner->IsMusicEnabled());
        DrawOption(296.0f, 144.0f, 128.0f, 52.0f,
            Str(Owner->IsVibrationEnabled() ? ERicocheyText::VibrationOn : ERicocheyText::VibrationOff),
            Green, 12, ERicocheyOptionSetting::ToggleVibration, Owner->IsVibrationEnabled());

        DrawOption(16.0f, 208.0f, 128.0f, 52.0f,
            Owner->IsColorAssistEnabled() ? Str(ERicocheyText::ColorAssistShort)
                                          : Str(ERicocheyText::ColorStandardShort),
            Orange, 12,
            Owner->IsColorAssistEnabled() ? ERicocheyOptionSetting::ColorStandard
                                          : ERicocheyOptionSetting::ColorAssist,
            Owner->IsColorAssistEnabled());
        DrawOption(156.0f, 208.0f, 128.0f, 52.0f,
            Owner->IsLargeHudEnabled() ? Str(ERicocheyText::HudLarge) : Str(ERicocheyText::HudNormal),
            Cyan, 13,
            Owner->IsLargeHudEnabled() ? ERicocheyOptionSetting::HudNormal : ERicocheyOptionSetting::HudLarge,
            Owner->IsLargeHudEnabled());
        DrawOption(296.0f, 208.0f, 128.0f, 52.0f,
            Owner->IsComfortFxEnabled() ? Str(ERicocheyText::FxComfort) : Str(ERicocheyText::FxNeon),
            Magenta, 12,
            Owner->IsComfortFxEnabled() ? ERicocheyOptionSetting::FxNeon : ERicocheyOptionSetting::FxComfort,
            Owner->IsComfortFxEnabled());

        DrawOption(16.0f, 272.0f, 198.0f, 52.0f, Str(ERicocheyText::QualityFluid),
            Cyan, 15, ERicocheyOptionSetting::QualityFluid, !Owner->IsHighQualityEnabled());
        DrawOption(226.0f, 272.0f, 198.0f, 52.0f, Str(ERicocheyText::QualityHigh),
            Cyan, 15, ERicocheyOptionSetting::QualityHigh, Owner->IsHighQualityEnabled());
        DrawOption(16.0f, 336.0f, 128.0f, 52.0f, Str(ERicocheyText::DifficultyCool),
            Violet, 14, ERicocheyOptionSetting::DifficultyCool, Owner->GetDifficulty() == 0);
        DrawOption(156.0f, 336.0f, 128.0f, 52.0f, Str(ERicocheyText::DifficultyNormal),
            Violet, 14, ERicocheyOptionSetting::DifficultyNormal, Owner->GetDifficulty() == 1);
        DrawOption(296.0f, 336.0f, 128.0f, 52.0f, Str(ERicocheyText::DifficultyHard),
            Violet, 14, ERicocheyOptionSetting::DifficultyHard, Owner->GetDifficulty() == 2);

        DrawSlider(16.0f, 414.0f, 408.0f, 48.0f, Str(ERicocheyText::SliderMusic),
            ERicocheyOptionSlider::MusicVolume, FRicocheyUserSettings::MusicVolume,
            FMath::RoundToInt(FRicocheyUserSettings::MusicVolume * 100.0f), 106.0f);
        DrawSlider(16.0f, 474.0f, 408.0f, 48.0f, Str(ERicocheyText::SliderSfx),
            ERicocheyOptionSlider::SfxVolume, FRicocheyUserSettings::SfxVolume,
            FMath::RoundToInt(FRicocheyUserSettings::SfxVolume * 100.0f), 106.0f);
        DrawSlider(16.0f, 534.0f, 408.0f, 48.0f, Str(ERicocheyText::SliderSensitivity),
            ERicocheyOptionSlider::Sensitivity, SensitivityFill,
            FMath::RoundToInt(FRicocheyUserSettings::Sensitivity * 100.0f), 106.0f);

        C.Text(16.0f, 606.0f, Str(ERicocheyText::LanguageLabel), 13, Cyan, true);
        const ERicocheyOptionSetting LanguageSettings[] = {
            ERicocheyOptionSetting::LanguageFrench,
            ERicocheyOptionSetting::LanguageEnglish,
            ERicocheyOptionSetting::LanguageSpanish};
        const ERicocheyText LanguageLabels[] = {
            ERicocheyText::LanguageFrench,
            ERicocheyText::LanguageEnglish,
            ERicocheyText::LanguageSpanish};
        for (int32 Language = 0; Language < 3; ++Language)
        {
            DrawOption(106.0f + Language * 106.0f, 594.0f, 98.0f, 48.0f,
                Str(LanguageLabels[Language]), Orange, 11,
                LanguageSettings[Language], ActiveLanguage == Language);
        }

        C.Box(16.0f, 664.0f, 408.0f, 104.0f, FLinearColor(0.005f, 0.026f, 0.048f, 0.96f));
        C.Border(16.0f, 664.0f, 408.0f, 104.0f, Green, 1.5f);
        C.Text(30.0f, 678.0f,
            Localized(TEXT("3 BOUTONS · BOOST CENTRAL"),
                TEXT("3 BUTTONS · CENTER BOOST"),
                TEXT("3 BOTONES · TURBO CENTRAL")),
            13, Ink, true);
        C.Text(30.0f, 708.0f,
            Localized(TEXT("Glisser la raquette · AVANCE des deux cotes"),
                TEXT("Drag paddle · DRIVE on both sides"),
                TEXT("Desliza raqueta · AVANZA a ambos lados")),
            11, FLinearColor(0.64f, 0.82f, 0.92f));
        DrawAction(286.0f, 718.0f, 124.0f, 38.0f,
            Localized(TEXT("REGLER"), TEXT("SET UP"), TEXT("AJUSTAR")),
            Green, 11, ERicocheyUiAction::OptionsControls);

        DrawOption(16.0f, H - 96.0f, 196.0f, 52.0f, Str(ERicocheyText::TabRestore),
            Green, 14, ERicocheyOptionSetting::ResetDefaults);
#if !UE_BUILD_SHIPPING
        if (Owner->IsAdminAvailable())
        {
            DrawAction(224.0f, H - 96.0f, 96.0f, 52.0f, TEXT("ADMIN"),
                Green, 12, ERicocheyUiAction::Admin);
            DrawAction(332.0f, H - 96.0f, 92.0f, 52.0f, Str(ERicocheyText::TabExit),
                Magenta, 12, ERicocheyUiAction::Close);
        }
        else
#endif
        {
            DrawAction(224.0f, H - 96.0f, 200.0f, 52.0f, Str(ERicocheyText::TabExit),
                Magenta, 14, ERicocheyUiAction::Close);
        }
        return C.Layer;
    }

    // iPhone paysage : toujours plein ecran, avec deux colonnes larges.
    DrawAction(16.0f, 64.0f, 150.0f, 42.0f,
        Localized(TEXT("COMMANDES"), TEXT("CONTROLS"), TEXT("CONTROLES")),
        Green, 12, ERicocheyUiAction::OptionsControls);
    DrawAction(174.0f, 64.0f, 118.0f, 42.0f, Str(ERicocheyText::TabStyle),
        Orange, 12, ERicocheyUiAction::OptionsStyle);
    DrawAction(300.0f, 64.0f, 118.0f, 42.0f, Str(ERicocheyText::TabData),
        Cyan, 12, ERicocheyUiAction::OptionsData);
    DrawOption(16.0f, 122.0f, 138.0f, 46.0f,
        Str(Owner->IsSoundEnabled() ? ERicocheyText::SoundOn : ERicocheyText::SoundOff),
        Green, 12, ERicocheyOptionSetting::ToggleSound, Owner->IsSoundEnabled());
    DrawOption(164.0f, 122.0f, 138.0f, 46.0f,
        Str(Owner->IsMusicEnabled() ? ERicocheyText::MusicOn : ERicocheyText::MusicOff),
        Green, 11, ERicocheyOptionSetting::ToggleMusic, Owner->IsMusicEnabled());
    DrawOption(312.0f, 122.0f, 138.0f, 46.0f,
        Str(Owner->IsVibrationEnabled() ? ERicocheyText::VibrationOn : ERicocheyText::VibrationOff),
        Green, 11, ERicocheyOptionSetting::ToggleVibration, Owner->IsVibrationEnabled());
    DrawOption(16.0f, 180.0f, 212.0f, 46.0f,
        Owner->IsComfortFxEnabled() ? Str(ERicocheyText::FxComfort) : Str(ERicocheyText::FxNeon),
        Magenta, 13,
        Owner->IsComfortFxEnabled() ? ERicocheyOptionSetting::FxNeon : ERicocheyOptionSetting::FxComfort,
        Owner->IsComfortFxEnabled());
    DrawOption(238.0f, 180.0f, 212.0f, 46.0f,
        Owner->IsColorAssistEnabled() ? Str(ERicocheyText::ColorAssistLong) : Str(ERicocheyText::ColorStandardLong),
        Orange, 12,
        Owner->IsColorAssistEnabled() ? ERicocheyOptionSetting::ColorStandard : ERicocheyOptionSetting::ColorAssist,
        Owner->IsColorAssistEnabled());
    DrawOption(16.0f, 238.0f, 212.0f, 46.0f, Str(ERicocheyText::QualityFluid),
        Cyan, 13, ERicocheyOptionSetting::QualityFluid, !Owner->IsHighQualityEnabled());
    DrawOption(238.0f, 238.0f, 212.0f, 46.0f, Str(ERicocheyText::QualityHigh),
        Cyan, 13, ERicocheyOptionSetting::QualityHigh, Owner->IsHighQualityEnabled());
    DrawOption(16.0f, 296.0f, 138.0f, 46.0f, Str(ERicocheyText::DifficultyCool),
        Violet, 12, ERicocheyOptionSetting::DifficultyCool, Owner->GetDifficulty() == 0);
    DrawOption(164.0f, 296.0f, 138.0f, 46.0f, Str(ERicocheyText::DifficultyNormal),
        Violet, 12, ERicocheyOptionSetting::DifficultyNormal, Owner->GetDifficulty() == 1);
    DrawOption(312.0f, 296.0f, 138.0f, 46.0f, Str(ERicocheyText::DifficultyHard),
        Violet, 12, ERicocheyOptionSetting::DifficultyHard, Owner->GetDifficulty() == 2);

    DrawSlider(494.0f, 122.0f, 446.0f, 46.0f, Str(ERicocheyText::SliderMusic),
        ERicocheyOptionSlider::MusicVolume, FRicocheyUserSettings::MusicVolume,
        FMath::RoundToInt(FRicocheyUserSettings::MusicVolume * 100.0f), 112.0f);
    DrawSlider(494.0f, 180.0f, 446.0f, 46.0f, Str(ERicocheyText::SliderSfx),
        ERicocheyOptionSlider::SfxVolume, FRicocheyUserSettings::SfxVolume,
        FMath::RoundToInt(FRicocheyUserSettings::SfxVolume * 100.0f), 112.0f);
    DrawSlider(494.0f, 238.0f, 446.0f, 46.0f, Str(ERicocheyText::SliderSensitivity),
        ERicocheyOptionSlider::Sensitivity, SensitivityFill,
        FMath::RoundToInt(FRicocheyUserSettings::Sensitivity * 100.0f), 112.0f);
    C.Text(494.0f, 306.0f, Str(ERicocheyText::LanguageLabel), 12, Cyan, true);
    const ERicocheyOptionSetting LandscapeLanguageSettings[] = {
        ERicocheyOptionSetting::LanguageFrench,
        ERicocheyOptionSetting::LanguageEnglish,
        ERicocheyOptionSetting::LanguageSpanish};
    const ERicocheyText LandscapeLanguageLabels[] = {
        ERicocheyText::LanguageFrench,
        ERicocheyText::LanguageEnglish,
        ERicocheyText::LanguageSpanish};
    for (int32 Language = 0; Language < 3; ++Language)
    {
        DrawOption(602.0f + Language * 112.0f, 294.0f, 104.0f, 46.0f,
            Str(LandscapeLanguageLabels[Language]), Orange, 10,
            LandscapeLanguageSettings[Language], ActiveLanguage == Language);
    }
    DrawOption(16.0f, 362.0f, 202.0f, 46.0f, Str(ERicocheyText::TabRestore),
        Green, 13, ERicocheyOptionSetting::ResetDefaults);
#if !UE_BUILD_SHIPPING
    if (Owner->IsAdminAvailable())
    {
        DrawAction(230.0f, 362.0f, 104.0f, 46.0f, TEXT("ADMIN"),
            Green, 11, ERicocheyUiAction::Admin);
    }
#endif
    C.Text(494.0f, 374.0f,
        Localized(TEXT("AVANCE GAUCHE · BOOST CENTRE · AVANCE DROITE"),
            TEXT("LEFT DRIVE · CENTER BOOST · RIGHT DRIVE"),
            TEXT("AVANZA IZQ. · TURBO CENTRO · AVANZA DER.")),
        12, Green, true);
    return C.Layer;
}

int32 SRicocheyMenuWidget::DrawOptions(
    const FGeometry& Geometry,
    FSlateWindowElementList& Elements,
    int32 Layer) const
{
    // Godot conserve le vrai menu titre sous les panneaux Options/Style/Data.
    // Le fond reste donc lisible et les panneaux seuls portent l'opacité.
    Layer = DrawTitleBackground(Geometry, Elements, Layer, 0.16f);
    const ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner == nullptr)
    {
        return Layer;
    }
    if (UseMobileTouchUi())
    {
        return DrawMobileOptions(Geometry, Elements, Layer);
    }
#if !UE_BUILD_SHIPPING
    const bool bAdminAvailable = Owner->IsAdminAvailable();
#endif
    const bool bTall = Geometry.GetLocalSize().Y > Geometry.GetLocalSize().X;
    const FVector2D Virtual = bTall ? FVector2D(1032.0f, 1376.0f) : FVector2D(1280.0f, 720.0f);
    FDrawCanvas C(Geometry, Elements, Layer, Virtual);

    // Sous-couche du menu titre, calée sur la capture Godot 1032 x 1376.
    // Les hitboxes ne sont volontairement pas publiées tant qu'un panneau est ouvert.
    if (bTall)
    {
        DrawRicocheyLogo(C, 160.0f, 92.0f, 712.0f, 150.0f, 96);
        C.Line({{289.0f, 260.0f}, {743.0f, 260.0f}}, FLinearColor(0.38f, 0.16f, 1.0f, 0.58f), 2.0f);
        C.Line({{372.0f, 268.0f}, {660.0f, 268.0f}}, FLinearColor(1.0f, 0.58f, 0.0f, 0.46f));
        const FRicocheyProgress& UnderlayProgress = Owner->GetProgress();
        const int32 UnderlayCleared = UnderlayProgress.HighestStageCleared(ERicocheyRunMode::Episode1);
        const int32 UnderlayRecord = FMath::Max(
            UnderlayProgress.BestScore(ERicocheyRunMode::Episode1),
            UnderlayProgress.BestScore(ERicocheyRunMode::Infinite));
        C.Centered(300.0f, 278.0f, 432.0f, 28.0f,
            FString::Format(Str(ERicocheyText::RecordFormat), {UnderlayRecord}), 18,
            FLinearColor(0.58f, 0.72f, 0.90f));
        C.Centered(345.0f, 309.0f, 342.0f, 24.0f,
            FString::Format(Str(ERicocheyText::UnderlayEpisodeFormat), {UnderlayCleared}), 15, Orange);

        C.Box(143.0f, 993.0f, 746.0f, 190.0f, FLinearColor(0.002f, 0.008f, 0.015f, 0.94f));
        C.Border(143.0f, 993.0f, 746.0f, 190.0f, Cyan, 2.0f);
        C.Text(160.0f, 1004.0f, Str(ERicocheyText::KickerEpisode1), 9, Cyan, true);
        C.Text(160.0f, 1027.0f, Str(ERicocheyText::ModeEpisode1), 24, Ink, true);
        C.Text(160.0f, 1063.0f,
            FString::Format(Str(ERicocheyText::UnderlayProgressFormat), {UnderlayCleared}),
            10, FLinearColor(0.62f, 0.76f, 0.92f));
        C.Text(160.0f, 1092.0f, Str(ERicocheyText::UnderlayHint), 9, Cyan, true);
        const TCHAR* ModeLabels[] = {Str(ERicocheyText::ModeEpisode1), Str(ERicocheyText::ModeEpisode2),
            Str(ERicocheyText::ModeEpisode3), Str(ERicocheyText::ModeInfinite)};
        const FLinearColor ModeColors[] = {Cyan, Green, Orange, FLinearColor(0.70f, 0.18f, 0.92f)};
        for (int32 Index = 0; Index < 4; ++Index)
        {
            const float MX = 159.0f + Index * 181.0f;
            C.Box(MX, 1120.0f, 174.0f, 47.0f, FLinearColor(0.002f, 0.008f, 0.015f, 0.92f));
            C.Border(MX, 1120.0f, 174.0f, 47.0f, ModeColors[Index], Index == 0 ? 3.0f : 1.5f);
            C.Centered(MX, 1120.0f, 174.0f, 47.0f, ModeLabels[Index], 12,
                Index == 0 ? Ink : FLinearColor(0.52f, 0.56f, 0.60f), true);
        }
        C.Centered(466.0f, 1281.0f, 100.0f, 16.0f, RicocheyBuildLabel, 9, FLinearColor(0.22f, 0.33f, 0.48f));
    }
    else
    {
        DrawRicocheyLogo(C, 350.0f, 18.0f, 580.0f, 108.0f, 88);
    }

    if (bOptionsStyleOpen)
    {
        const float PanelW = bTall ? 720.0f : 720.0f;
        const float PanelH = bTall ? 420.0f : 420.0f;
        const float PanelX = (Virtual.X - PanelW) * 0.5f;
        const float PanelY = (Virtual.Y - PanelH) * 0.5f;
        C.Box(PanelX - 6.0f, PanelY - 6.0f, PanelW + 12.0f, PanelH + 12.0f,
            FLinearColor(0.18f, 0.96f, 1.0f, 0.06f));
        C.Box(PanelX, PanelY, PanelW, PanelH, FLinearColor(0.0f, 0.0f, 0.012f, 0.97f));
        C.Border(PanelX, PanelY, PanelW, PanelH, FLinearColor(0.30f, 0.92f, 1.0f, 0.90f), 2.0f);
        C.Centered(PanelX, PanelY + 12.0f, PanelW, 34.0f, Str(ERicocheyText::StyleTitle), 24, Ink, true);
        C.Centered(PanelX + 8.0f, PanelY + 48.0f, PanelW - 16.0f, 18.0f,
            Str(ERicocheyText::StyleNextHint), 12, FLinearColor(0.70f, 0.86f, 1.0f));

        const TCHAR* BallNames[] = {Str(ERicocheyText::BallSteel), Str(ERicocheyText::BallGold),
            Str(ERicocheyText::BallWood), Str(ERicocheyText::BallGlass), Str(ERicocheyText::BallPlasma)};
        const TCHAR* PaddleNames[] = {Str(ERicocheyText::PaddleWhite), Str(ERicocheyText::PaddleCyan),
            Str(ERicocheyText::PaddleAmber), Str(ERicocheyText::PaddleWood), Str(ERicocheyText::PaddleGreen)};
        const int32 BallPrices[] = {0, 200, 300, 450, 850};
        const int32 PaddlePrices[] = {0, 150, 300, 500, 750};
        const FLinearColor BallColors[] = {
            FLinearColor(0.47f, 0.59f, 0.86f), FLinearColor(0.90f, 0.74f, 0.35f),
            FLinearColor(0.67f, 0.47f, 0.27f), FLinearColor(0.59f, 0.86f, 0.92f),
            FLinearColor(0.75f, 0.43f, 0.94f)};
        const FLinearColor PaddleColors[] = {
            FLinearColor(0.89f, 0.89f, 0.91f), FLinearColor(0.47f, 0.86f, 1.0f),
            FLinearColor(0.94f, 0.71f, 0.31f), FLinearColor(0.67f, 0.47f, 0.27f),
            FLinearColor(0.47f, 0.94f, 0.55f)};
        auto DrawCosmeticRow = [this, Owner, &C, PanelX, PanelY](const bool bBall, const float RowY,
            const TCHAR* const* Names, const int32* Prices, const FLinearColor* Colors, const int32 Selected)
        {
            C.Text(PanelX + 12.0f, RowY,
                Str(bBall ? ERicocheyText::StyleBall : ERicocheyText::StylePaddle), 12,
                FLinearColor(0.72f, 0.90f, 1.0f), true);
            constexpr float Gap = 4.0f;
            constexpr float CardW = 136.0f;
            constexpr float CardH = 105.0f;
            for (int32 Index = 0; Index < 5; ++Index)
            {
                const float CardX = PanelX + 12.0f + Index * (CardW + Gap);
                const float CardY = RowY + 17.0f;
                const bool bOwned = Index == 0 || Owner->IsAdminActive();
                const bool bSelected = Index == Selected;
                const FLinearColor Border = bOwned ? Colors[Index] : FLinearColor(Colors[Index].R, Colors[Index].G, Colors[Index].B, 0.30f);
                C.Box(CardX, CardY, CardW, CardH, FLinearColor(0.006f, 0.012f, 0.028f, 0.96f));
                C.Border(CardX, CardY, CardW, CardH, Border, bSelected ? 2.5f : 1.4f);
                if (bSelected)
                {
                    C.Border(CardX - 2.0f, CardY - 2.0f, CardW + 4.0f, CardH + 4.0f,
                        FLinearColor(1.0f, 1.0f, 1.0f, 0.72f), 1.5f);
                }
                C.Centered(CardX, CardY + 7.0f, CardW, 18.0f, Names[Index], 12, bOwned ? Ink : Muted, true);
                if (bBall)
                {
                    C.Centered(CardX, CardY + 27.0f, CardW, 46.0f, TEXT("●"), 38,
                        bOwned ? Colors[Index] : FLinearColor(Colors[Index].R, Colors[Index].G, Colors[Index].B, 0.40f), true);
                    C.Centered(CardX + 4.0f, CardY + 29.0f, CardW - 16.0f, 25.0f, TEXT("•"), 18,
                        FLinearColor(1.0f, 1.0f, 1.0f, bOwned ? 0.78f : 0.30f), true);
                }
                else
                {
                    C.Border(CardX + 40.0f, CardY + 39.0f, 56.0f, 28.0f,
                        bOwned ? Colors[Index] : FLinearColor(Colors[Index].R, Colors[Index].G, Colors[Index].B, 0.40f), 4.0f);
                }
                const FString Status = bSelected
                    ? FString(Str(ERicocheyText::StyleEquipped))
                    : (bOwned
                        ? FString(Str(ERicocheyText::StyleOwned))
                        : FString::Format(Str(ERicocheyText::StylePriceFormat), {Prices[Index]}));
                C.Centered(CardX, CardY + 80.0f, CardW, 18.0f, Status, 10, bOwned ? Ink : Muted, bSelected);
                AddHit(C.Rect(CardX, CardY, CardW, CardH), ERicocheyUiAction::OptionsCosmetic,
                    (bBall ? 0 : 10) + Index);
            }
        };
        DrawCosmeticRow(true, PanelY + 72.0f, BallNames, BallPrices, BallColors, Owner->GetCosmeticBallStyle());
        DrawCosmeticRow(false, PanelY + 201.0f, PaddleNames, PaddlePrices, PaddleColors, Owner->GetCosmeticPaddleStyle());
        DrawFramedButton(C, PanelX + 245.0f, PanelY + 370.0f, 230.0f, 42.0f, Str(ERicocheyText::Back), Magenta, 15);
        AddHit(C.Rect(PanelX + 245.0f, PanelY + 370.0f, 230.0f, 42.0f), ERicocheyUiAction::OptionsBack);
        return C.Layer;
    }

    if (bOptionsDataOpen)
    {
        constexpr float PanelW = 440.0f;
        constexpr float PanelH = 248.0f;
        const float PanelX = (Virtual.X - PanelW) * 0.5f;
        const float PanelY = (Virtual.Y - PanelH) * 0.5f;
        C.Box(PanelX - 5.0f, PanelY - 5.0f, PanelW + 10.0f, PanelH + 10.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.32f));
        C.Box(PanelX, PanelY, PanelW, PanelH, FLinearColor(0.0f, 0.0f, 0.0f, 0.96f));
        C.Border(PanelX, PanelY, PanelW, PanelH, FLinearColor(0.30f, 0.92f, 1.0f, 0.88f), 2.0f);
        C.Centered(PanelX, PanelY + 10.0f, PanelW, 28.0f, Str(ERicocheyText::DataTitle), 21, FLinearColor(0.45f, 0.96f, 1.0f), true);
        C.Centered(PanelX, PanelY + 38.0f, PanelW, 20.0f, Str(ERicocheyText::DataSubtitle), 13,
            FLinearColor(0.78f, 0.86f, 0.92f));
        C.Centered(PanelX, PanelY + 58.0f, PanelW, 18.0f, Str(ERicocheyText::DataCount), 13, FLinearColor(1.0f, 0.82f, 0.30f));
        DrawFramedButton(C, PanelX + 14.0f, PanelY + 78.0f, PanelW - 28.0f, 42.0f,
            Str(bLocalTelemetryEnabled ? ERicocheyText::DataMeasuresOn : ERicocheyText::DataMeasuresOff),
            bLocalTelemetryEnabled ? Green : FLinearColor(0.72f, 0.74f, 0.84f), 15, bLocalTelemetryEnabled);
        AddHit(C.Rect(PanelX + 14.0f, PanelY + 78.0f, PanelW - 28.0f, 42.0f), ERicocheyUiAction::OptionsDataToggle);
        DrawFramedButton(C, PanelX + 14.0f, PanelY + 128.0f, 202.0f, 42.0f,
            Str(bLocalTelemetryCopied ? ERicocheyText::DataCopied : ERicocheyText::DataCopyJson),
            FLinearColor(0.72f, 0.78f, 1.0f), 14);
        DrawFramedButton(C, PanelX + 224.0f, PanelY + 128.0f, 202.0f, 42.0f,
            Str(bLocalTelemetryClearArmed ? ERicocheyText::DataConfirm : ERicocheyText::DataClear), Orange, 14);
        AddHit(C.Rect(PanelX + 14.0f, PanelY + 128.0f, 202.0f, 42.0f), ERicocheyUiAction::OptionsDataCopy);
        AddHit(C.Rect(PanelX + 224.0f, PanelY + 128.0f, 202.0f, 42.0f), ERicocheyUiAction::OptionsDataClear);
        DrawFramedButton(C, PanelX + 14.0f, PanelY + 178.0f, PanelW - 28.0f, 42.0f, Str(ERicocheyText::Back), Magenta, 15);
        AddHit(C.Rect(PanelX + 14.0f, PanelY + 178.0f, PanelW - 28.0f, 42.0f), ERicocheyUiAction::OptionsBack);
        return C.Layer;
    }

    auto DrawOption = [this, &C](const float X, const float Y, const float W, const float H,
        const FString& Label, const FLinearColor& Color, const int32 Font,
        const ERicocheyOptionSetting Setting, const bool bSelected = false)
    {
        DrawFramedButton(C, X, Y, W, H, Label, Color, Font, bSelected);
        AddHit(C.Rect(X, Y, W, H), ERicocheyUiAction::Option, static_cast<int32>(Setting));
    };

    // Valeurs courantes des sliders (statiques partagees, source unique).
    const float SensitivityFill =
        (FRicocheyUserSettings::Sensitivity - FRicocheyProgress::SensitivityMin)
        / (FRicocheyProgress::SensitivityMax - FRicocheyProgress::SensitivityMin);
    const int32 ActiveLanguage = FMath::Clamp(FRicocheyUserSettings::LanguageIndex, 0, 2);

    // Slider neon : libelle a gauche, barre cliquable (le clic fixe la valeur
    // a la position) entre deux boutons -/+ au meme cadre que les options.
    auto DrawSlider = [this, &C](const float X, const float Y, const float W, const float H,
        const ERicocheyText Label, const ERicocheyOptionSlider Slider,
        const float Fill, const int32 Percent, const float LabelW, const int32 LabelFont)
    {
        const int32 SliderIndex = static_cast<int32>(Slider);
        C.Text(X, Y + H * 0.5f - LabelFont * 0.7f, Str(Label), LabelFont,
            FLinearColor(0.72f, 0.90f, 1.0f), true);
        constexpr float ButtonW = 34.0f;
        const float MinusX = X + LabelW;
        const float BarX = MinusX + ButtonW + 4.0f;
        const float PlusX = X + W - ButtonW;
        const float BarW = PlusX - 4.0f - BarX;
        DrawFramedButton(C, MinusX, Y, ButtonW, H, TEXT("-"), Cyan, 16);
        AddHit(C.Rect(MinusX, Y, ButtonW, H), ERicocheyUiAction::OptionSliderStep, SliderIndex * 2);
        C.Box(BarX, Y, BarW, H, BlackPanel);
        C.Border(BarX, Y, BarW, H, Cyan, 1.5f);
        const float ClampedFill = FMath::Clamp(Fill, 0.0f, 1.0f);
        if (ClampedFill > 0.0f)
        {
            C.Box(BarX + 3.0f, Y + 3.0f, (BarW - 6.0f) * ClampedFill, H - 6.0f,
                FLinearColor(0.0f, 0.55f, 0.72f, 0.85f));
        }
        C.Centered(BarX, Y, BarW, H, FString::Printf(TEXT("%d%%"), Percent), 12, Ink, true);
        AddHit(C.Rect(BarX, Y, BarW, H), ERicocheyUiAction::OptionSliderSet, SliderIndex);
        DrawFramedButton(C, PlusX, Y, ButtonW, H, TEXT("+"), Cyan, 16);
        AddHit(C.Rect(PlusX, Y, ButtonW, H), ERicocheyUiAction::OptionSliderStep, SliderIndex * 2 + 1);
    };

    // Selecteur de langue : trois boutons exclusifs, application immediate.
    auto DrawLanguageButtons = [&DrawOption, ActiveLanguage](const float X, const float Y,
        const float ButtonW, const float Gap, const float H, const int32 FontSize)
    {
        const ERicocheyText Labels[] = {ERicocheyText::LanguageFrench,
            ERicocheyText::LanguageEnglish, ERicocheyText::LanguageSpanish};
        const ERicocheyOptionSetting Settings[] = {ERicocheyOptionSetting::LanguageFrench,
            ERicocheyOptionSetting::LanguageEnglish, ERicocheyOptionSetting::LanguageSpanish};
        for (int32 Index = 0; Index < 3; ++Index)
        {
            DrawOption(X + Index * (ButtonW + Gap), Y, ButtonW, H, Str(Labels[Index]),
                Orange, FontSize, Settings[Index], ActiveLanguage == Index);
        }
    };
    if (bTall)
    {
        // Panneau ÉLARGI en mobile (17/07) : occupait ~38% de la largeur (trop
        // petit sur téléphone) ; porté à ~65% et fontes agrandies en conséquence.
        // Layout horizontal ×1,7, recentré ; vertical inchangé (tient déjà).
        const float X = 181.0f;
        const float Y = 662.0f;
        const float W = 670.0f;
        const float H = 576.0f;
        C.Box(X, Y, W, H, FLinearColor(0.0f, 0.005f, 0.012f, 0.98f));
        C.Border(X, Y, W, H, FLinearColor(0.34f, 0.46f, 1.0f), 2.0f);
#if UE_BUILD_SHIPPING
        constexpr int32 TabCount = 4;
#else
        const int32 TabCount = bAdminAvailable ? 5 : 4;
#endif
        const float TabGap = 5.0f;
        const float TabWidth = (622.0f - TabGap * (TabCount - 1)) / TabCount;
        for (int32 Index = 0; Index < TabCount; ++Index)
        {
            const float BX = X + 24.0f + Index * (TabWidth + TabGap);
            const bool bRestore = Index == 0;
            const bool bStyle = Index == 1;
            const bool bData = Index == 2;
#if UE_BUILD_SHIPPING
            const bool bClose = Index == 3;
            DrawFramedButton(C, BX, Y + 12.0f, TabWidth, 46.0f,
                Str(bRestore ? ERicocheyText::TabRestore : bStyle ? ERicocheyText::TabStyle
                    : bData ? ERicocheyText::TabData : ERicocheyText::TabExit),
                bRestore ? Green : bStyle ? Orange : bData ? Cyan : Magenta, 15);
            AddHit(C.Rect(BX, Y + 12.0f, TabWidth, 46.0f),
                bRestore ? ERicocheyUiAction::Option : bStyle ? ERicocheyUiAction::OptionsStyle
                    : bData ? ERicocheyUiAction::OptionsData : ERicocheyUiAction::Close,
                bRestore ? static_cast<int32>(ERicocheyOptionSetting::ResetDefaults) : 0);
            static_cast<void>(bClose);
#else
            const bool bAdmin = bAdminAvailable && Index == 3;
            // ADMIN est un onglet dev (non Shipping) : libelle non localise.
            DrawFramedButton(C, BX, Y + 12.0f, TabWidth, 46.0f,
                bAdmin ? TEXT("ADMIN")
                    : Str(bRestore ? ERicocheyText::TabRestore : bStyle ? ERicocheyText::TabStyle
                        : bData ? ERicocheyText::TabData : ERicocheyText::TabExit),
                bRestore ? Green : bStyle ? Orange : bData ? Cyan : bAdmin ? Green : Magenta, TabCount > 4 ? 12 : 15);
            AddHit(C.Rect(BX, Y + 12.0f, TabWidth, 46.0f),
                bRestore ? ERicocheyUiAction::Option : bStyle ? ERicocheyUiAction::OptionsStyle
                    : bData ? ERicocheyUiAction::OptionsData : bAdmin ? ERicocheyUiAction::Admin : ERicocheyUiAction::Close,
                bRestore ? static_cast<int32>(ERicocheyOptionSetting::ResetDefaults) : 0);
#endif
        }
        DrawOption(X + 24.0f, Y + 62.0f, 197.0f, 46.0f, Str(Owner->IsSoundEnabled() ? ERicocheyText::SoundOn : ERicocheyText::SoundOff), Green, 17, ERicocheyOptionSetting::ToggleSound, Owner->IsSoundEnabled());
        DrawOption(X + 230.0f, Y + 62.0f, 197.0f, 46.0f, Str(Owner->IsMusicEnabled() ? ERicocheyText::MusicOn : ERicocheyText::MusicOff), Green, 16, ERicocheyOptionSetting::ToggleMusic, Owner->IsMusicEnabled());
        DrawOption(X + 436.0f, Y + 62.0f, 210.0f, 46.0f, Str(Owner->IsVibrationEnabled() ? ERicocheyText::VibrationOn : ERicocheyText::VibrationOff), Green, 16, ERicocheyOptionSetting::ToggleVibration, Owner->IsVibrationEnabled());
        DrawOption(X + 24.0f, Y + 116.0f, 150.0f, 46.0f, Str(ERicocheyText::ColorStandardShort), Cyan, 15, ERicocheyOptionSetting::ColorStandard, !Owner->IsColorAssistEnabled());
        DrawOption(X + 182.0f, Y + 116.0f, 150.0f, 46.0f, Str(ERicocheyText::ColorAssistShort), Orange, 15, ERicocheyOptionSetting::ColorAssist, Owner->IsColorAssistEnabled());
        DrawOption(X + 340.0f, Y + 116.0f, 150.0f, 46.0f, Str(ERicocheyText::HudNormal), Cyan, 15, ERicocheyOptionSetting::HudNormal, !Owner->IsLargeHudEnabled());
        DrawOption(X + 498.0f, Y + 116.0f, 148.0f, 46.0f, Str(ERicocheyText::HudLarge), Cyan, 15, ERicocheyOptionSetting::HudLarge, Owner->IsLargeHudEnabled());
        DrawOption(X + 24.0f, Y + 170.0f, 303.0f, 46.0f, Str(ERicocheyText::FxComfort), Magenta, 20, ERicocheyOptionSetting::FxComfort, Owner->IsComfortFxEnabled());
        DrawOption(X + 343.0f, Y + 170.0f, 303.0f, 46.0f, Str(ERicocheyText::FxNeon), Magenta, 20, ERicocheyOptionSetting::FxNeon, !Owner->IsComfortFxEnabled());
        // Toggle « 1 doigt / Normal » RETIRÉ (17/07) : contrôle unique désormais
        // (1 vise, 2 avancent, 3 boostent), plus de mode 1 doigt. La rangée
        // Qualité remonte pour ne pas laisser de trou.
        DrawOption(X + 24.0f, Y + 224.0f, 303.0f, 46.0f, Str(ERicocheyText::QualityFluid), Cyan, 20, ERicocheyOptionSetting::QualityFluid, !Owner->IsHighQualityEnabled());
        DrawOption(X + 343.0f, Y + 224.0f, 303.0f, 46.0f, Str(ERicocheyText::QualityHigh), Cyan, 20, ERicocheyOptionSetting::QualityHigh, Owner->IsHighQualityEnabled());
        // Volumes separes + sensibilite (le maitre SON OUI/NON reste au-dessus).
        DrawSlider(X + 24.0f, Y + 320.0f, 622.0f, 46.0f, ERicocheyText::SliderMusic,
            ERicocheyOptionSlider::MusicVolume, FRicocheyUserSettings::MusicVolume,
            FMath::RoundToInt(FRicocheyUserSettings::MusicVolume * 100.0f), 150.0f, 14);
        DrawSlider(X + 24.0f, Y + 372.0f, 622.0f, 46.0f, ERicocheyText::SliderSfx,
            ERicocheyOptionSlider::SfxVolume, FRicocheyUserSettings::SfxVolume,
            FMath::RoundToInt(FRicocheyUserSettings::SfxVolume * 100.0f), 150.0f, 14);
        DrawSlider(X + 24.0f, Y + 424.0f, 622.0f, 46.0f, ERicocheyText::SliderSensitivity,
            ERicocheyOptionSlider::Sensitivity, SensitivityFill,
            FMath::RoundToInt(FRicocheyUserSettings::Sensitivity * 100.0f), 150.0f, 13);
        // Rappel : la sensibilite ne concerne que la visee relative.
        C.Text(X + 24.0f, Y + 456.0f, Str(ERicocheyText::SensitivityHint), 10, Muted);
        C.Text(X + 24.0f, Y + 486.0f, Str(ERicocheyText::LanguageLabel), 14,
            FLinearColor(0.72f, 0.90f, 1.0f), true);
        DrawLanguageButtons(X + 190.0f, Y + 474.0f, 143.0f, 6.0f, 46.0f, 13);
        DrawOption(X + 24.0f, Y + 524.0f, 197.0f, 46.0f, Str(ERicocheyText::DifficultyCool), Violet, 19, ERicocheyOptionSetting::DifficultyCool, Owner->GetDifficulty() == 0);
        DrawOption(X + 236.0f, Y + 524.0f, 197.0f, 46.0f, Str(ERicocheyText::DifficultyNormal), Violet, 19, ERicocheyOptionSetting::DifficultyNormal, Owner->GetDifficulty() == 1);
        DrawOption(X + 449.0f, Y + 524.0f, 197.0f, 46.0f, Str(ERicocheyText::DifficultyHard), Violet, 19, ERicocheyOptionSetting::DifficultyHard, Owner->GetDifficulty() == 2);
        return C.Layer;
    }

    // Paysage : panneau elargi en deux colonnes — a gauche les options
    // historiques inchangees, a droite volumes/sensibilite/langue.
    const float X = 200.0f;
    const float Y = 140.0f;
    C.Box(X, Y, 880.0f, 500.0f, FLinearColor(0.0f, 0.004f, 0.01f, 0.98f));
    C.Border(X, Y, 880.0f, 500.0f, FLinearColor(0.34f, 0.46f, 1.0f), 2.0f);
    C.Centered(X, Y + 18.0f, 880.0f, 40.0f, Str(ERicocheyText::OptionsTitle), 28, Ink, true);
#if UE_BUILD_SHIPPING
    constexpr int32 TabCount = 4;
#else
    const int32 TabCount = bAdminAvailable ? 5 : 4;
#endif
    const float TabGap = 7.0f;
    const float TabWidth = (524.0f - TabGap * (TabCount - 1)) / TabCount;
    for (int32 Index = 0; Index < TabCount; ++Index)
    {
        const float BX = X + 18.0f + Index * (TabWidth + TabGap);
        const bool bRestore = Index == 0;
        const bool bStyle = Index == 1;
        const bool bData = Index == 2;
#if UE_BUILD_SHIPPING
        DrawFramedButton(C, BX, Y + 70.0f, TabWidth, 42.0f,
            Str(bRestore ? ERicocheyText::TabRestore : bStyle ? ERicocheyText::TabStyle
                : bData ? ERicocheyText::TabData : ERicocheyText::TabExit),
            bRestore ? Green : bStyle ? Orange : bData ? Cyan : Magenta, 10);
        AddHit(C.Rect(BX, Y + 70.0f, TabWidth, 42.0f),
            bRestore ? ERicocheyUiAction::Option : bStyle ? ERicocheyUiAction::OptionsStyle
                : bData ? ERicocheyUiAction::OptionsData : ERicocheyUiAction::Close,
            bRestore ? static_cast<int32>(ERicocheyOptionSetting::ResetDefaults) : 0);
#else
        const bool bAdmin = bAdminAvailable && Index == 3;
        // ADMIN est un onglet dev (non Shipping) : libelle non localise.
        DrawFramedButton(C, BX, Y + 70.0f, TabWidth, 42.0f,
            bAdmin ? TEXT("ADMIN")
                : Str(bRestore ? ERicocheyText::TabRestore : bStyle ? ERicocheyText::TabStyle
                    : bData ? ERicocheyText::TabData : ERicocheyText::TabExit),
            bRestore ? Green : bStyle ? Orange : bData ? Cyan : bAdmin ? Green : Magenta, 10);
        AddHit(C.Rect(BX, Y + 70.0f, TabWidth, 42.0f),
            bRestore ? ERicocheyUiAction::Option : bStyle ? ERicocheyUiAction::OptionsStyle
                : bData ? ERicocheyUiAction::OptionsData : bAdmin ? ERicocheyUiAction::Admin : ERicocheyUiAction::Close,
            bRestore ? static_cast<int32>(ERicocheyOptionSetting::ResetDefaults) : 0);
#endif
    }
    DrawOption(X + 18.0f, Y + 128.0f, 160.0f, 46.0f, Str(Owner->IsSoundEnabled() ? ERicocheyText::SoundOn : ERicocheyText::SoundOff), Green, 13, ERicocheyOptionSetting::ToggleSound, Owner->IsSoundEnabled());
    DrawOption(X + 188.0f, Y + 128.0f, 160.0f, 46.0f, Str(Owner->IsMusicEnabled() ? ERicocheyText::MusicOn : ERicocheyText::MusicOff), Green, 11, ERicocheyOptionSetting::ToggleMusic, Owner->IsMusicEnabled());
    DrawOption(X + 358.0f, Y + 128.0f, 160.0f, 46.0f, Str(Owner->IsVibrationEnabled() ? ERicocheyText::VibrationOn : ERicocheyText::VibrationOff), Green, 13, ERicocheyOptionSetting::ToggleVibration, Owner->IsVibrationEnabled());
    DrawOption(X + 18.0f, Y + 185.0f, 255.0f, 46.0f, Str(ERicocheyText::ColorStandardLong), Cyan, 15, ERicocheyOptionSetting::ColorStandard, !Owner->IsColorAssistEnabled());
    DrawOption(X + 285.0f, Y + 185.0f, 255.0f, 46.0f, Str(ERicocheyText::ColorAssistLong), Orange, 15, ERicocheyOptionSetting::ColorAssist, Owner->IsColorAssistEnabled());
    DrawOption(X + 18.0f, Y + 242.0f, 255.0f, 46.0f, Str(ERicocheyText::FxComfort), Magenta, 16, ERicocheyOptionSetting::FxComfort, Owner->IsComfortFxEnabled());
    DrawOption(X + 285.0f, Y + 242.0f, 255.0f, 46.0f, Str(ERicocheyText::FxNeon), Magenta, 16, ERicocheyOptionSetting::FxNeon, !Owner->IsComfortFxEnabled());
    // Le choix historique « un doigt / normal » n'a plus de sens : la
    // raquette et les trois boutons fixes sont désormais deux voies
    // indépendantes. On garde uniquement les réglages encore observables.
    DrawOption(X + 18.0f, Y + 299.0f, 124.0f, 46.0f, Str(ERicocheyText::HudNormal), Cyan, 13, ERicocheyOptionSetting::HudNormal, !Owner->IsLargeHudEnabled());
    DrawOption(X + 149.0f, Y + 299.0f, 124.0f, 46.0f, Str(ERicocheyText::HudLarge), Cyan, 13, ERicocheyOptionSetting::HudLarge, Owner->IsLargeHudEnabled());
    DrawOption(X + 285.0f, Y + 299.0f, 124.0f, 46.0f, Str(ERicocheyText::QualityFluid), Cyan, 14, ERicocheyOptionSetting::QualityFluid, !Owner->IsHighQualityEnabled());
    DrawOption(X + 416.0f, Y + 299.0f, 124.0f, 46.0f, Str(ERicocheyText::QualityHigh), Cyan, 14, ERicocheyOptionSetting::QualityHigh, Owner->IsHighQualityEnabled());
    DrawOption(X + 18.0f, Y + 373.0f, 166.0f, 50.0f, Str(ERicocheyText::DifficultyCool), Violet, 16, ERicocheyOptionSetting::DifficultyCool, Owner->GetDifficulty() == 0);
    DrawOption(X + 197.0f, Y + 373.0f, 166.0f, 50.0f, Str(ERicocheyText::DifficultyNormal), Violet, 16, ERicocheyOptionSetting::DifficultyNormal, Owner->GetDifficulty() == 1);
    DrawOption(X + 376.0f, Y + 373.0f, 166.0f, 50.0f, Str(ERicocheyText::DifficultyHard), Violet, 16, ERicocheyOptionSetting::DifficultyHard, Owner->GetDifficulty() == 2);

    // Colonne droite : separateur discret puis les nouveaux reglages.
    const float RX = X + 560.0f;
    C.Box(X + 551.0f, Y + 70.0f, 1.0f, 408.0f, FLinearColor(0.34f, 0.46f, 1.0f, 0.35f));
    DrawSlider(RX, Y + 128.0f, 302.0f, 46.0f, ERicocheyText::SliderMusic,
        ERicocheyOptionSlider::MusicVolume, FRicocheyUserSettings::MusicVolume,
        FMath::RoundToInt(FRicocheyUserSettings::MusicVolume * 100.0f), 92.0f, 11);
    DrawSlider(RX, Y + 185.0f, 302.0f, 46.0f, ERicocheyText::SliderSfx,
        ERicocheyOptionSlider::SfxVolume, FRicocheyUserSettings::SfxVolume,
        FMath::RoundToInt(FRicocheyUserSettings::SfxVolume * 100.0f), 92.0f, 11);
    DrawSlider(RX, Y + 242.0f, 302.0f, 46.0f, ERicocheyText::SliderSensitivity,
        ERicocheyOptionSlider::Sensitivity, SensitivityFill,
        FMath::RoundToInt(FRicocheyUserSettings::Sensitivity * 100.0f), 92.0f, 10);
    // Rappel : la sensibilite ne touche que la visee relative clavier/manette,
    // la souris et le tactile visent en absolu et restent intacts.
    C.Centered(RX, Y + 293.0f, 302.0f, 16.0f, Str(ERicocheyText::SensitivityHint), 9, Muted);
    C.Text(RX, Y + 320.0f, Str(ERicocheyText::LanguageLabel), 11,
        FLinearColor(0.72f, 0.90f, 1.0f), true);
    DrawLanguageButtons(RX, Y + 340.0f, 96.0f, 7.0f, 44.0f, 10);
    return C.Layer;
}

#if !UE_BUILD_SHIPPING
int32 SRicocheyMenuWidget::DrawEditor(
    const FGeometry& Geometry,
    FSlateWindowElementList& Elements,
    const int32 Layer) const
{
    const ARicocheyPlayerController* Owner = PlayerController.Get();
    const ARicocheyTunnelPawn* Tunnel = Owner != nullptr ? Owner->GetTunnelPawn() : nullptr;
    if (Tunnel == nullptr)
    {
        return Layer;
    }
    FDrawCanvas C(Geometry, Elements, Layer, FVector2D(1376.0f, 1032.0f));
    C.Box(8.0f, 8.0f, 1360.0f, 66.0f, FLinearColor(0.002f, 0.012f, 0.024f, 0.96f));
    C.Border(8.0f, 8.0f, 1360.0f, 66.0f, FLinearColor(0.12f, 0.30f, 0.38f, 0.88f), 1.0f);
    DrawFramedButton(C, 19.0f, 18.0f, 49.0f, 46.0f, TEXT(""), FLinearColor(0.18f, 0.28f, 0.38f), 1);
    DrawMenuIcon(C, 32.0f, 31.0f, Ink);
    C.Centered(92.0f, 22.0f, 1080.0f, 38.0f, Tunnel->GetEditorSelectionDescription(), 11,
        FLinearColor(0.48f, 0.70f, 0.86f));
    DrawFramedButton(C, 1198.0f, 18.0f, 48.0f, 46.0f, TEXT(""), Green, 1, true);
    DrawPlayIcon(C, 1214.0f, 29.0f, Ink);
    DrawFramedButton(C, 1253.0f, 18.0f, 48.0f, 46.0f, TEXT(""), FLinearColor(0.42f, 0.56f, 0.72f), 1);
    DrawSaveIcon(C, 1267.0f, 27.0f, Ink);
    DrawFramedButton(C, 1308.0f, 18.0f, 48.0f, 46.0f, TEXT(""), FLinearColor(1.0f, 0.05f, 0.08f), 1, true);
    DrawCloseIcon(C, 1322.0f, 31.0f, Ink);
    AddHit(C.Rect(1198.0f, 18.0f, 48.0f, 46.0f), ERicocheyUiAction::EditorTest);
    AddHit(C.Rect(1253.0f, 18.0f, 48.0f, 46.0f), ERicocheyUiAction::EditorSave);
    AddHit(C.Rect(1308.0f, 18.0f, 48.0f, 46.0f), ERicocheyUiAction::Close);

    const float BottomY = 827.0f;
    C.Box(10.0f, BottomY, 1356.0f, 200.0f, FLinearColor(0.002f, 0.012f, 0.024f, 0.94f));
    C.Border(10.0f, BottomY, 1356.0f, 200.0f, FLinearColor(0.18f, 0.34f, 0.42f, 0.85f), 1.0f);
    const ERicocheyEditorTool Tools[] = {ERicocheyEditorTool::Select, ERicocheyEditorTool::Cube,
        ERicocheyEditorTool::Wall, ERicocheyEditorTool::Opening, ERicocheyEditorTool::Loot,
        ERicocheyEditorTool::Magnet, ERicocheyEditorTool::Finish, ERicocheyEditorTool::Eraser};
    const float ToolW = 166.0f;
    for (int32 Index = 0; Index < 8; ++Index)
    {
        const float X = 20.0f + Index * 167.5f;
        const bool bSelected = Tunnel->GetEditorTool() == Tools[Index];
        C.Box(X, BottomY + 11.0f, ToolW, 55.0f, bSelected ? FLinearColor(0.02f, 0.22f, 0.78f, 0.96f) : FLinearColor(0.03f, 0.07f, 0.10f, 0.94f));
        DrawEditorToolIcon(C, Tools[Index], X, BottomY + 12.0f, ToolW, 32.0f, Ink);
        C.Centered(X, BottomY + 44.0f, ToolW, 20.0f, ToolName(Tools[Index]), 10, bSelected ? Ink : FLinearColor(0.48f, 0.66f, 0.88f));
        AddHit(C.Rect(X, BottomY + 11.0f, ToolW, 55.0f), ERicocheyUiAction::EditorTool, static_cast<int32>(Tools[Index]));
    }
    DrawFramedButton(C, 20.0f, BottomY + 82.0f, 88.0f, 48.0f, TEXT("<"), FLinearColor(0.25f, 0.38f, 0.48f), 24);
    DrawFramedButton(C, 120.0f, BottomY + 82.0f, 50.0f, 48.0f, TEXT("|<"), FLinearColor(0.25f, 0.38f, 0.48f), 14);
    AddHit(C.Rect(20.0f, BottomY + 82.0f, 88.0f, 48.0f), ERicocheyUiAction::EditorDepth, -300);
    AddHit(C.Rect(120.0f, BottomY + 82.0f, 50.0f, 48.0f), ERicocheyUiAction::EditorDepth, -100000);
    DrawFramedButton(C, 20.0f, BottomY + 144.0f, 50.0f, 42.0f, TEXT("UNDO"), FLinearColor(0.25f, 0.38f, 0.48f), 9);
    DrawFramedButton(C, 75.0f, BottomY + 144.0f, 50.0f, 42.0f, TEXT("REDO"), FLinearColor(0.25f, 0.38f, 0.48f), 9);
    AddHit(C.Rect(20.0f, BottomY + 144.0f, 50.0f, 42.0f), ERicocheyUiAction::EditorUndo);
    AddHit(C.Rect(75.0f, BottomY + 144.0f, 50.0f, 42.0f), ERicocheyUiAction::EditorRedo);
    C.Text(145.0f, BottomY + 154.0f, TEXT("Rapide"), 11, FLinearColor(0.58f, 0.63f, 0.68f));
    C.Box(194.0f, BottomY + 160.0f, 7.0f, 7.0f, Green);
    C.Centered(560.0f, BottomY + 89.0f, 260.0f, 28.0f,
        FString::Printf(TEXT("Niv %d   z %.0f%s"), Tunnel->GetEditorStageIndex() + 1, Tunnel->GetEditorDepth(), Tunnel->IsEditorDirty() ? TEXT("  *") : TEXT("")),
        13, Orange, true);
    const FString& Passability = Tunnel->GetEditorPassabilitySummary();
    const bool bPassable = Passability.StartsWith(TEXT("PASSAGE OK"));
    C.Centered(500.0f, BottomY + 116.0f, 360.0f, 18.0f, Passability, 11,
        bPassable ? Green : FLinearColor(1.0f, 0.12f, 0.08f), true);
    C.Centered(870.0f, BottomY + 116.0f, 100.0f, 18.0f,
        FString::Printf(TEXT("%d fps"), FMath::RoundToInt(SmoothedFps)), 11, Green);
    DrawFramedButton(C, 1003.0f, BottomY + 144.0f, 45.0f, 42.0f, TEXT("<"), FLinearColor(0.20f, 0.30f, 0.42f), 18);
    DrawFramedButton(C, 1153.0f, BottomY + 144.0f, 45.0f, 42.0f, TEXT(">"), FLinearColor(0.20f, 0.30f, 0.42f), 18);
    DrawFramedButton(C, 1207.0f, BottomY + 144.0f, 73.0f, 42.0f, TEXT("Niv -"), FLinearColor(0.20f, 0.30f, 0.42f), 13);
    DrawFramedButton(C, 1286.0f, BottomY + 144.0f, 70.0f, 42.0f, TEXT("Niv +"), FLinearColor(0.20f, 0.30f, 0.42f), 13);
    AddHit(C.Rect(1003.0f, BottomY + 144.0f, 45.0f, 42.0f), ERicocheyUiAction::EditorDepth, -300);
    AddHit(C.Rect(1153.0f, BottomY + 144.0f, 45.0f, 42.0f), ERicocheyUiAction::EditorDepth, 300);
    AddHit(C.Rect(1207.0f, BottomY + 144.0f, 73.0f, 42.0f), ERicocheyUiAction::EditorStage, -1);
    AddHit(C.Rect(1286.0f, BottomY + 144.0f, 70.0f, 42.0f), ERicocheyUiAction::EditorStage, 1);
    AddHit(C.Rect(0.0f, 74.0f, 1376.0f, BottomY - 74.0f), ERicocheyUiAction::EditorCanvas);

    FRicocheyEditorSelectionSnapshot Selection;
    if (Tunnel->GetEditorSelectionSnapshot(Selection))
    {
        const float InspectorX = 772.0f;
        const float InspectorY = 84.0f;
        const float InspectorW = 596.0f;
        const float InspectorH = 731.0f;
        const float PillX = bEditorInspectorOpen ? InspectorX - 40.0f : 1328.0f;
        const FLinearColor PillColor = bEditorInspectorOpen ? FLinearColor(0.16f, 0.28f, 0.40f) : FLinearColor(1.0f, 0.70f, 0.08f);
        DrawFramedButton(C, PillX, 459.0f, 40.0f, 114.0f, bEditorInspectorOpen ? TEXT(">") : TEXT("<"), PillColor, 20, !bEditorInspectorOpen);
        AddHit(C.Rect(PillX, 459.0f, 40.0f, 114.0f), ERicocheyUiAction::EditorInspector);

        if (bEditorInspectorOpen)
        {
            C.Box(InspectorX, InspectorY, InspectorW, InspectorH, FLinearColor(0.002f, 0.012f, 0.024f, 0.975f));
            C.Border(InspectorX, InspectorY, InspectorW, InspectorH, FLinearColor(0.17f, 0.35f, 0.46f, 0.96f), 1.5f);
            C.Text(InspectorX + 20.0f, InspectorY + 16.0f, TEXT("PROPRIETES"), 10, Muted, true);
            C.Text(InspectorX + 20.0f, InspectorY + 38.0f, Selection.Title, 17, Ink, true);
            C.Box(InspectorX + 20.0f, InspectorY + 68.0f, InspectorW - 40.0f, 1.0f, FLinearColor(0.18f, 0.34f, 0.44f));

            float RowY = InspectorY + 82.0f;
            auto DrawAdjustRow = [&](const FString& Label, const FString& Value,
                const ERicocheyEditorAdjustment Minus, const ERicocheyEditorAdjustment Plus)
            {
                C.Text(InspectorX + 20.0f, RowY + 12.0f, Label, 11, FLinearColor(0.58f, 0.72f, 0.86f));
                C.Centered(InspectorX + 194.0f, RowY + 5.0f, 178.0f, 36.0f, Value, 12, Ink, true);
                DrawFramedButton(C, InspectorX + InspectorW - 128.0f, RowY + 4.0f, 51.0f, 38.0f, TEXT("-"), FLinearColor(0.22f, 0.38f, 0.50f), 18);
                DrawFramedButton(C, InspectorX + InspectorW - 70.0f, RowY + 4.0f, 51.0f, 38.0f, TEXT("+"), FLinearColor(0.22f, 0.38f, 0.50f), 18);
                AddHit(C.Rect(InspectorX + InspectorW - 128.0f, RowY + 4.0f, 51.0f, 38.0f), ERicocheyUiAction::EditorAdjust, static_cast<int32>(Minus));
                AddHit(C.Rect(InspectorX + InspectorW - 70.0f, RowY + 4.0f, 51.0f, 38.0f), ERicocheyUiAction::EditorAdjust, static_cast<int32>(Plus));
                RowY += 49.0f;
            };

            if (Selection.bHasX) DrawAdjustRow(TEXT("Position X"), FString::Printf(TEXT("%.0f"), Selection.X),
                ERicocheyEditorAdjustment::MoveXNegative, ERicocheyEditorAdjustment::MoveXPositive);
            if (Selection.bHasY) DrawAdjustRow(TEXT("Position Y"), FString::Printf(TEXT("%.0f"), Selection.Y),
                ERicocheyEditorAdjustment::MoveYNegative, ERicocheyEditorAdjustment::MoveYPositive);
            DrawAdjustRow(TEXT("Position Z"), FString::Printf(TEXT("%.0f"), Selection.Z),
                ERicocheyEditorAdjustment::MoveZNegative, ERicocheyEditorAdjustment::MoveZPositive);
            if (Selection.bHasSize)
            {
                DrawAdjustRow(TEXT("Largeur X"), FString::Printf(TEXT("%.0f"), Selection.Width),
                    ERicocheyEditorAdjustment::WidthNegative, ERicocheyEditorAdjustment::WidthPositive);
                DrawAdjustRow(TEXT("Hauteur Y"), FString::Printf(TEXT("%.0f"), Selection.Height),
                    ERicocheyEditorAdjustment::HeightNegative, ERicocheyEditorAdjustment::HeightPositive);
            }
            if (Selection.bHasDepth) DrawAdjustRow(TEXT("Profondeur Z"), FString::Printf(TEXT("%.0f"), Selection.Depth),
                ERicocheyEditorAdjustment::DepthNegative, ERicocheyEditorAdjustment::DepthPositive);
            if (Selection.bHasRotation) DrawAdjustRow(TEXT("Rotation"), FString::Printf(TEXT("%.0f deg"), Selection.Rotation),
                ERicocheyEditorAdjustment::RotationNegative, ERicocheyEditorAdjustment::RotationPositive);

            if (Selection.bHasShape)
            {
                DrawFramedButton(C, InspectorX + 20.0f, RowY + 4.0f, InspectorW - 40.0f, 42.0f,
                    FString::Printf(TEXT("FORME   %s"), *Selection.Shape.ToUpper()), Cyan, 12);
                AddHit(C.Rect(InspectorX + 20.0f, RowY + 4.0f, InspectorW - 40.0f, 42.0f),
                    ERicocheyUiAction::EditorAdjust, static_cast<int32>(ERicocheyEditorAdjustment::CycleShape));
                RowY += 50.0f;
            }
            if (Selection.bHasLock)
            {
                DrawFramedButton(C, InspectorX + 20.0f, RowY + 4.0f, InspectorW - 40.0f, 42.0f,
                    Selection.bLocked ? TEXT("DEVERROUILLER") : TEXT("VERROUILLER"),
                    Selection.bLocked ? Orange : FLinearColor(0.35f, 0.52f, 0.72f), 12, Selection.bLocked);
                AddHit(C.Rect(InspectorX + 20.0f, RowY + 4.0f, InspectorW - 40.0f, 42.0f),
                    ERicocheyUiAction::EditorAdjust, static_cast<int32>(ERicocheyEditorAdjustment::ToggleLock));
                RowY += 50.0f;
            }

            const float ActionsY = FMath::Min(RowY + 6.0f, InspectorY + InspectorH - 74.0f);
            DrawFramedButton(C, InspectorX + 20.0f, ActionsY, 268.0f, 48.0f, TEXT("DUPLIQUER"), Green, 12);
            DrawFramedButton(C, InspectorX + 308.0f, ActionsY, 268.0f, 48.0f, TEXT("SUPPRIMER"), FLinearColor(1.0f, 0.05f, 0.08f), 12);
            AddHit(C.Rect(InspectorX + 20.0f, ActionsY, 268.0f, 48.0f), ERicocheyUiAction::EditorAdjust, static_cast<int32>(ERicocheyEditorAdjustment::Duplicate));
            AddHit(C.Rect(InspectorX + 308.0f, ActionsY, 268.0f, 48.0f), ERicocheyUiAction::EditorAdjust, static_cast<int32>(ERicocheyEditorAdjustment::Delete));
        }
    }
    return C.Layer;
}

int32 SRicocheyMenuWidget::DrawAdmin(
    const FGeometry& Geometry,
    FSlateWindowElementList& Elements,
    int32 Layer) const
{
    Layer = DrawTitleBackground(Geometry, Elements, Layer, 0.82f);
    const ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner == nullptr)
    {
        return Layer;
    }
    FDrawCanvas C(Geometry, Elements, Layer, FVector2D(1280.0f, 720.0f));
    const bool bUnlocked = Owner->IsAdminActive();
    const float X = 370.0f;
    const float Y = bUnlocked ? 42.0f : 170.0f;
    const float W = 540.0f;
    const float H = bUnlocked ? 636.0f : 380.0f;
    C.Box(X, Y, W, H, FLinearColor(0.002f, 0.008f, 0.022f, 0.99f));
    C.Border(X, Y, W, H, Cyan, 2.0f);
    C.Centered(X, Y + 22.0f, W, 48.0f, TEXT("ADMIN LOCAL"), 30, Ink, true);
    C.Centered(X + 25.0f, Y + 73.0f, W - 50.0f, 24.0f, TEXT("OUTILS DE TEST · AUCUNE PROGRESSION SAUVEE"), 12, Orange, true);
    C.Centered(X + 25.0f, Y + 99.0f, W - 50.0f, 24.0f, TEXT("DROITS COMPLETS · 50 STAGES · TOUS STYLES · EDITEUR"), 11, FLinearColor(0.38f, 1.0f, 0.68f), true);
    if (!bUnlocked)
    {
        C.Centered(X + 20.0f, Y + 143.0f, W - 40.0f, 28.0f,
            bAdminCodeRejected ? TEXT("CODE REFUSE") : TEXT("Entrez le code de developpement"), 14,
            bAdminCodeRejected ? FLinearColor(1.0f, 0.25f, 0.32f) : Ink, true);
        C.Box(X + 30.0f, Y + 190.0f, W - 60.0f, 52.0f, FLinearColor(0.01f, 0.03f, 0.06f));
        C.Border(X + 30.0f, Y + 190.0f, W - 60.0f, 52.0f, bAdminCodeFocused ? Cyan : FLinearColor(0.24f, 0.35f, 0.48f), 2.0f);
        const FString Bullets = AdminCodeInput.IsEmpty() ? TEXT("CODE ADMIN") : FString::ChrN(AdminCodeInput.Len(), TEXT('•'));
        C.Text(X + 47.0f, Y + 204.0f, Bullets, 16, AdminCodeInput.IsEmpty() ? Muted : Ink, true);
        AddHit(C.Rect(X + 30.0f, Y + 190.0f, W - 60.0f, 52.0f), ERicocheyUiAction::AdminCode);
        DrawFramedButton(C, X + 30.0f, Y + 255.0f, W - 60.0f, 50.0f, TEXT("DEVERROUILLER"), Green, 17, true);
        DrawFramedButton(C, X + 30.0f, Y + 314.0f, W - 60.0f, 45.0f, TEXT("FERMER"), FLinearColor(0.48f, 0.58f, 1.0f), 15);
        AddHit(C.Rect(X + 30.0f, Y + 255.0f, W - 60.0f, 50.0f), ERicocheyUiAction::AdminUnlock);
        AddHit(C.Rect(X + 30.0f, Y + 314.0f, W - 60.0f, 45.0f), ERicocheyUiAction::Close);
        return C.Layer;
    }

    C.Centered(X + 30.0f, Y + 135.0f, W - 60.0f, 30.0f, TEXT("MODE ADMIN ACTIF"), 16, Green, true);
    C.Text(X + 35.0f, Y + 188.0f, TEXT("STAGE"), 15, Ink, true);
    DrawFramedButton(C, X + 260.0f, Y + 174.0f, 52.0f, 48.0f, TEXT("−"), Cyan, 24);
    DrawFramedButton(C, X + 316.0f, Y + 174.0f, 112.0f, 48.0f, FString::FromInt(Owner->GetAdminStage()), Cyan, 19, true);
    DrawFramedButton(C, X + 432.0f, Y + 174.0f, 52.0f, 48.0f, TEXT("+"), Cyan, 24);
    AddHit(C.Rect(X + 260.0f, Y + 174.0f, 52.0f, 48.0f), ERicocheyUiAction::AdminStage, -1);
    AddHit(C.Rect(X + 432.0f, Y + 174.0f, 52.0f, 48.0f), ERicocheyUiAction::AdminStage, 1);
    DrawFramedButton(C, X + 30.0f, Y + 238.0f, W - 60.0f, 50.0f, TEXT("TESTER CE STAGE"), Green, 17, true);
    DrawFramedButton(C, X + 30.0f, Y + 298.0f, W - 60.0f, 50.0f,
        Owner->IsGodMode() ? TEXT("GOD MODE · VIES INFINIES  OUI") : TEXT("GOD MODE · VIES INFINIES  NON"),
        Owner->IsGodMode() ? Green : Orange, 16, Owner->IsGodMode());
    DrawFramedButton(C, X + 30.0f, Y + 358.0f, W - 60.0f, 50.0f, TEXT("EDITER LE BROUILLON EPISODE 1"), Cyan, 15);
    DrawFramedButton(C, X + 30.0f, Y + 418.0f, W - 60.0f, 50.0f, TEXT("RETOUR AU MENU COMPLET"), FLinearColor(0.48f, 0.58f, 1.0f), 15);
    DrawFramedButton(C, X + 30.0f, Y + 478.0f, W - 60.0f, 46.0f, TEXT("FERMER LE PANNEAU (F8)"), FLinearColor(0.48f, 0.58f, 1.0f), 14);
    DrawFramedButton(C, X + 30.0f, Y + 534.0f, W - 60.0f, 46.0f, TEXT("QUITTER LE MODE ADMIN"), Magenta, 14);
    AddHit(C.Rect(X + 30.0f, Y + 238.0f, W - 60.0f, 50.0f), ERicocheyUiAction::AdminTest);
    AddHit(C.Rect(X + 30.0f, Y + 298.0f, W - 60.0f, 50.0f), ERicocheyUiAction::AdminGod);
    AddHit(C.Rect(X + 30.0f, Y + 358.0f, W - 60.0f, 50.0f), ERicocheyUiAction::AdminEditor);
    AddHit(C.Rect(X + 30.0f, Y + 418.0f, W - 60.0f, 50.0f), ERicocheyUiAction::AdminTitle);
    AddHit(C.Rect(X + 30.0f, Y + 478.0f, W - 60.0f, 46.0f), ERicocheyUiAction::Close);
    AddHit(C.Rect(X + 30.0f, Y + 534.0f, W - 60.0f, 46.0f), ERicocheyUiAction::AdminDeactivate);
    return C.Layer;
}
#endif

void SRicocheyMenuWidget::AddHit(const FSlateRect& Rect, const ERicocheyUiAction Action, const int32 Parameter) const
{
    if (Action != ERicocheyUiAction::None)
    {
        HitRegions.Add({Rect, Action, Parameter});
    }
}

FReply SRicocheyMenuWidget::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    // Un toucher gameplay non géré par OnTouchStarted est reproposé comme
    // événement souris tactile. Il doit continuer jusqu'au SViewport.
    if (MouseEvent.IsTouchEvent())
    {
        return FReply::Unhandled();
    }
#if PLATFORM_IOS
    // Slate/UIKit duplique parfois un toucher en clic souris mais ne livre pas
    // toujours le MouseUp. Les gestes reels passent par OnTouchStarted/Ended :
    // absorber cette copie evite tout bouton d'avance ou de boost verrouille.
    static_cast<void>(MyGeometry);
    static_cast<void>(MouseEvent);
    bMouseAdvanceHeld = false;
    bMouseBoostHeld = false;
    PublishTouchActions();
    return FReply::Handled();
#else
    ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner != nullptr && Owner->ConsumeInputDuringDemo())
    {
        return FReply::Handled();
    }
    if (Owner != nullptr && Owner->GetScreen() == ERicocheyScreen::Gameplay)
    {
        const FKey Button = MouseEvent.GetEffectingButton();
        if (Button == EKeys::LeftMouseButton)
        {
            // Les commandes PC historiques sont prioritaires sur les gros
            // boutons tactiles. Les vrais boutons HUD restent cliquables.
            const FVector2D Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
            for (int32 Index = HitRegions.Num() - 1; Index >= 0; --Index)
            {
                const FRicocheyHitRegion& Region = HitRegions[Index];
                if (Region.Rect.ContainsPoint(Local)
                    && Region.Action != ERicocheyUiAction::GameplayAdvance
                    && Region.Action != ERicocheyUiAction::GameplayBoost)
                {
                    return ExecuteAction(
                        Region,
                        Local,
                        MyGeometry.GetLocalSize(),
                        INDEX_NONE,
                        false);
                }
            }
            // SANS CaptureMouse : la capture Slate privait le viewport des
            // mouvements et GELAIT la raquette pendant le clic maintenu
            // (David 16/07). Le curseur est confine a la fenetre en jeu, le
            // relachement arrive donc toujours au HUD plein ecran.
            bMouseAdvanceHeld = true;
            PublishTouchActions();
            return FReply::Handled();
        }
        if (Button == EKeys::RightMouseButton)
        {
            bMouseBoostHeld = true;
            PublishTouchActions();
            return FReply::Handled();
        }
    }
    // Hors gameplay : seuls les clics gauches actionnent l'interface. Les
    // clics droit/milieu sont ABSORBES pour ne jamais atteindre le viewport
    // (sa capture souris ne se rend pas et « perdait » le pointeur).
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
    {
        return FReply::Handled();
    }
    return HandlePointer(MyGeometry, MouseEvent.GetScreenSpacePosition());
#endif
}

FReply SRicocheyMenuWidget::OnMouseButtonDoubleClick(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    // Un double-clic se comporte comme un clic : sans cette route, Slate
    // envoyait l'evenement au viewport qui capturait la souris sans retour.
    return OnMouseButtonDown(MyGeometry, MouseEvent);
}

FReply SRicocheyMenuWidget::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    static_cast<void>(MyGeometry);
    if (MouseEvent.IsTouchEvent())
    {
        return FReply::Unhandled();
    }
#if PLATFORM_IOS
    static_cast<void>(MouseEvent);
    bMouseAdvanceHeld = false;
    bMouseBoostHeld = false;
    PublishTouchActions();
    return FReply::Handled();
#else
    const FKey Button = MouseEvent.GetEffectingButton();
    bool bChanged = false;
    if (Button == EKeys::LeftMouseButton && bMouseAdvanceHeld)
    {
        bMouseAdvanceHeld = false;
        bChanged = true;
    }
    if (Button == EKeys::RightMouseButton && bMouseBoostHeld)
    {
        bMouseBoostHeld = false;
        bChanged = true;
    }
    if (!bChanged)
    {
        return FReply::Unhandled();
    }
    PublishTouchActions();
    return FReply::Handled();
#endif
}

FReply SRicocheyMenuWidget::OnTouchStarted(const FGeometry& MyGeometry, const FPointerEvent& InTouchEvent)
{
    const int32 PointerIndex = InTouchEvent.GetPointerIndex();
    if (PointerIndex == INDEX_NONE)
    {
        return FReply::Unhandled();
    }
    if (ARicocheyPlayerController* Owner = PlayerController.Get())
    {
        // UIKit réutilise rapidement les indices 0/1. Si un ancien END avait
        // été perdu, le nouveau START doit d'abord détruire son rôle périmé :
        // un doigt de raquette ne peut ainsi jamais hériter de BOOST.
        if (!TouchInputPreProcessor.IsValid())
        {
            ResetPointerForTouchStart(PointerIndex);
        }
        if (Owner->ConsumeInputDuringDemo())
        {
            return FReply::Handled();
        }
        const FVector2D Local = MyGeometry.AbsoluteToLocal(InTouchEvent.GetScreenSpacePosition());
        bool bStartsOnUi = false;
        ERicocheyUiAction TouchAction = ERicocheyUiAction::None;
        for (int32 Index = HitRegions.Num() - 1; Index >= 0; --Index)
        {
            if (HitRegions[Index].Rect.ContainsPoint(Local))
            {
                bStartsOnUi = true;
                TouchAction = HitRegions[Index].Action;
                break;
            }
        }
        // CORRECTIF 18/07 : EN PAUSE, aucun contact de gameplay ne doit passer.
        // Rien n'absorbait les touches hors boutons : on pouvait glisser la
        // raquette pendant la pause (et le geste reprenait au RUN). Les boutons
        // PAUSE et QUITTER gardent leur priorite car ils sont testes AVANT
        // (bStartsOnUi ci-dessus l'emporte sur ce garde).
        if (!bStartsOnUi && Owner->IsGameplayPaused())
        {
            return FReply::Handled();
        }
        // Le HUD recouvre entièrement le viewport : il reçoit START/MOVE/END
        // sans capture Slate. Chaque doigt est suivi uniquement par son
        // PointerIndex ; poser le doigt de raquette ne peut donc jamais voler
        // la capture ni couper un bouton AVANCER déjà maintenu.
        if (!bStartsOnUi)
        {
            CapturedGameplayTouchPointers.Add(PointerIndex);
            GameplayTouchesAwaitingFirstMove.Add(PointerIndex);
#if !UE_BUILD_SHIPPING
            UE_LOG(
                LogTemp,
                Display,
                TEXT("[TouchRouter] START idx=%d route=paddle"),
                PointerIndex);
#endif
#if !UE_BUILD_SHIPPING
            if (FRicocheyMobileControls::UsesExclusiveSlateCapture(
                ERicocheySlateTouchRole::Paddle))
            {
                PendingTouchCaptureChecks().Add(PointerIndex, InTouchEvent.GetUserIndex());
            }
#endif
            Owner->NotifyTouchStarted(
                PointerIndex,
                NormalizeTouchPosition(MyGeometry, InTouchEvent.GetScreenSpacePosition()),
                false);
            FReply Reply = FReply::Handled().PreventThrottling();
            if (FRicocheyMobileControls::UsesExclusiveSlateCapture(
                ERicocheySlateTouchRole::Paddle))
            {
                Reply = Reply.CaptureMouse(SharedThis(this));
            }
            return Reply;
        }
        const bool bDriveControl =
            TouchAction == ERicocheyUiAction::GameplayAdvance
            || TouchAction == ERicocheyUiAction::GameplayBoost;
        CapturedUiTouchPointers.Add(PointerIndex);
        if (bDriveControl)
        {
            CapturedDriveTouchPointers.Add(PointerIndex);
#if !UE_BUILD_SHIPPING
            UE_LOG(
                LogTemp,
                Display,
                TEXT("[TouchRouter] START idx=%d route=drive action=%s"),
                PointerIndex,
                TouchAction == ERicocheyUiAction::GameplayBoost
                    ? TEXT("boost")
                    : TEXT("advance"));
#endif
        }
        FReply Reply = HandlePointer(
            MyGeometry,
            InTouchEvent.GetScreenSpacePosition(),
            PointerIndex,
            true);
        if (Reply.IsEventHandled())
        {
            if (bDriveControl
                && !FRicocheyMobileControls::UsesExclusiveSlateCapture(
                    ERicocheySlateTouchRole::CockpitDrive))
            {
                return FReply::Handled()
                    .PreventThrottling();
            }
            return Reply;
        }
        CapturedUiTouchPointers.Remove(PointerIndex);
        CapturedDriveTouchPointers.Remove(PointerIndex);
    }
    return FReply::Unhandled();
}

FReply SRicocheyMenuWidget::OnTouchFirstMove(
    const FGeometry& MyGeometry,
    const FPointerEvent& InTouchEvent)
{
    return HandleTouchMove(MyGeometry, InTouchEvent, true);
}

FReply SRicocheyMenuWidget::OnTouchMoved(
    const FGeometry& MyGeometry,
    const FPointerEvent& InTouchEvent)
{
    return HandleTouchMove(MyGeometry, InTouchEvent, false);
}

FReply SRicocheyMenuWidget::HandleTouchMove(
    const FGeometry& MyGeometry,
    const FPointerEvent& InTouchEvent,
    const bool bFirstMove)
{
    const int32 PointerIndex = InTouchEvent.GetPointerIndex();
    if (PointerIndex == INDEX_NONE)
    {
        return FReply::Unhandled();
    }
    if (CapturedGameplayTouchPointers.Contains(PointerIndex))
    {
        if (ARicocheyPlayerController* Owner = PlayerController.Get())
        {
            const FVector2D Normalized = NormalizeTouchPosition(
                MyGeometry,
                InTouchEvent.GetScreenSpacePosition());
            const bool bWasAwaitingFirstMove =
                GameplayTouchesAwaitingFirstMove.Remove(PointerIndex) > 0;
            if (bFirstMove || bWasAwaitingFirstMove)
            {
                Owner->NotifyTouchFirstMove(PointerIndex, Normalized);
            }
            else
            {
                Owner->NotifyTouchMoved(PointerIndex, Normalized);
            }
        }
        return FReply::Handled().PreventThrottling();
    }
    if (!CapturedUiTouchPointers.Contains(PointerIndex))
    {
        return FReply::Unhandled();
    }
    // Un bouton de vol reste maintenu tant que son doigt n'est pas levé,
    // même si le pouce dérive visuellement hors de sa façade.
    return FReply::Handled().PreventThrottling();
}

FReply SRicocheyMenuWidget::OnTouchEnded(const FGeometry& MyGeometry, const FPointerEvent& InTouchEvent)
{
    const int32 PointerIndex = InTouchEvent.GetPointerIndex();
    if (CapturedGameplayTouchPointers.Contains(PointerIndex))
    {
        if (ARicocheyPlayerController* Owner = PlayerController.Get())
        {
            // UIKit joint parfois le dernier delta à END. L'appliquer avant le
            // retrait garantit une cible finale exacte et persistante.
            Owner->NotifyTouchMoved(
                PointerIndex,
                NormalizeTouchPosition(MyGeometry, InTouchEvent.GetScreenSpacePosition()));
        }
        ReleaseGameplayTouchPointer(PointerIndex, false);
        return FReply::Handled().PreventThrottling();
    }
    if (!CapturedUiTouchPointers.Contains(PointerIndex))
    {
        return FReply::Unhandled();
    }
    ReleaseTouchPointer(PointerIndex);
    // Un bouton de propulsion n'a pas pris la capture Slate. La relâcher ici
    // couperait la capture du doigt de raquette encore maintenu.
    return FReply::Handled().PreventThrottling();
}

void SRicocheyMenuWidget::OnFocusLost(const FFocusEvent& InFocusEvent)
{
    const bool bApplicationActive = !FSlateApplication::IsInitialized()
        || FSlateApplication::Get().IsActive();
#if !UE_BUILD_SHIPPING
    UE_LOG(
        LogTemp,
        Display,
        TEXT("[TouchFocus] LOST active=%d gameplay=%d ui=%d cockpit=%d"),
        bApplicationActive ? 1 : 0,
        CapturedGameplayTouchPointers.Num(),
        CapturedUiTouchPointers.Num(),
        CockpitTouchState.NumPressed());
#if PLATFORM_IOS
    FPlatformMisc::LowLevelOutputDebugStringf(
        TEXT("[TouchFocus] LOST active=%d gameplay=%d ui=%d cockpit=%d\n"),
        bApplicationActive ? 1 : 0,
        CapturedGameplayTouchPointers.Num(),
        CapturedUiTouchPointers.Num(),
        CockpitTouchState.NumPressed());
#endif
#endif
    // Un changement de focus interne n'est pas un TouchEnded. Les identités
    // tactiles survivent donc tant que l'application reste au premier plan.
    // La vraie désactivation est la seule transition autorisée à tout purger.
    CockpitTouchState.HandleSlateTransition(bApplicationActive);
    if (!bApplicationActive)
    {
        CancelTouchActions();
    }
    bMouseAdvanceHeld = false;
    bMouseBoostHeld = false;
    PublishTouchActions();
    SCompoundWidget::OnFocusLost(InFocusEvent);
}

void SRicocheyMenuWidget::OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
    const int32 PointerIndex = CaptureLostEvent.PointerIndex;
    const bool bApplicationActive = !FSlateApplication::IsInitialized()
        || FSlateApplication::Get().IsActive();
#if !UE_BUILD_SHIPPING
    UE_LOG(
        LogTemp,
        Display,
        TEXT("[TouchCapture] LOST idx=%d user=%d active=%d gameplay=%d ui=%d cockpit=%d"),
        PointerIndex,
        CaptureLostEvent.UserIndex,
        bApplicationActive ? 1 : 0,
        CapturedGameplayTouchPointers.Contains(PointerIndex) ? 1 : 0,
        CapturedUiTouchPointers.Contains(PointerIndex) ? 1 : 0,
        CockpitTouchState.NumPressed());
#if PLATFORM_IOS
    FPlatformMisc::LowLevelOutputDebugStringf(
        TEXT("[TouchCapture] LOST idx=%d active=%d gameplay=%d ui=%d cockpit=%d\n"),
        PointerIndex,
        bApplicationActive ? 1 : 0,
        CapturedGameplayTouchPointers.Contains(PointerIndex) ? 1 : 0,
        CapturedUiTouchPointers.Contains(PointerIndex) ? 1 : 0,
        CockpitTouchState.NumPressed());
#endif
#endif
    // Une perte de capture interne n'est jamais un doigt levé. Le HUD ne
    // demande plus de capture tactile, mais Slate peut encore notifier la
    // perte d'une ancienne/synthétique capture. Ne purger que si l'app quitte
    // réellement le premier plan.
    CockpitTouchState.HandleSlateTransition(bApplicationActive);
    if (!bApplicationActive)
    {
        CancelTouchActions();
    }
    bMouseAdvanceHeld = false;
    bMouseBoostHeld = false;
    PublishTouchActions();
    SCompoundWidget::OnMouseCaptureLost(CaptureLostEvent);
}

void SRicocheyMenuWidget::CancelTouchActions()
{
#if !UE_BUILD_SHIPPING
    UE_LOG(
        LogTemp,
        Display,
        TEXT("[TouchReset] CancelTouchActions gameplay=%d ui=%d advance=%d boost=%d"),
        CapturedGameplayTouchPointers.Num(),
        CapturedUiTouchPointers.Num(),
        CockpitTouchState.IsPressed(ERicocheyCockpitTouchButton::AdvanceLeft)
            || CockpitTouchState.IsPressed(ERicocheyCockpitTouchButton::AdvanceRight) ? 1 : 0,
        CockpitTouchState.IsPressed(ERicocheyCockpitTouchButton::Boost) ? 1 : 0);
#endif
    if (ARicocheyPlayerController* Owner = PlayerController.Get())
    {
        TArray<int32> GameplayPointers = CapturedGameplayTouchPointers.Array();
        GameplayPointers.Sort();
        for (const int32 PointerIndex : GameplayPointers)
        {
            Owner->NotifyTouchCaptureLost(PointerIndex);
        }
    }
    CapturedGameplayTouchPointers.Reset();
    GameplayTouchesAwaitingFirstMove.Reset();
    CapturedUiTouchPointers.Reset();
    CapturedDriveTouchPointers.Reset();
    CockpitTouchState.Reset();
    bMouseAdvanceHeld = false;
    bMouseBoostHeld = false;
    PublishTouchActions();
}

void SRicocheyMenuWidget::ReleaseTouchPointer(const int32 PointerIndex)
{
    CapturedUiTouchPointers.Remove(PointerIndex);
    CapturedDriveTouchPointers.Remove(PointerIndex);
    CockpitTouchState.Release(PointerIndex);
    PublishTouchActions();
}

void SRicocheyMenuWidget::ReleaseGameplayTouchPointer(
    const int32 PointerIndex,
    const bool bCaptureLost)
{
    if (CapturedGameplayTouchPointers.Remove(PointerIndex) == 0)
    {
        return;
    }
    GameplayTouchesAwaitingFirstMove.Remove(PointerIndex);
    if (ARicocheyPlayerController* Owner = PlayerController.Get())
    {
        if (bCaptureLost)
        {
            Owner->NotifyTouchCaptureLost(PointerIndex);
        }
        else
        {
            Owner->NotifyTouchEnded(PointerIndex);
        }
    }
}

void SRicocheyMenuWidget::ResetPointerForTouchStart(
    const int32 PointerIndex)
{
    const bool bHadGameplay =
        CapturedGameplayTouchPointers.Contains(PointerIndex);
    const bool bHadUi = CapturedUiTouchPointers.Contains(PointerIndex);
    const bool bHadDrive =
        CapturedDriveTouchPointers.Contains(PointerIndex);
    if (CapturedGameplayTouchPointers.Contains(PointerIndex))
    {
        ReleaseGameplayTouchPointer(PointerIndex, true);
    }
    GameplayTouchesAwaitingFirstMove.Remove(PointerIndex);
    CapturedUiTouchPointers.Remove(PointerIndex);
    CapturedDriveTouchPointers.Remove(PointerIndex);
    CockpitTouchState.Release(PointerIndex);
    PublishTouchActions();
#if !UE_BUILD_SHIPPING
    if (bHadGameplay || bHadUi || bHadDrive)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("[TouchRouter] RECYCLE idx=%d oldGameplay=%d oldUi=%d oldDrive=%d"),
            PointerIndex,
            bHadGameplay ? 1 : 0,
            bHadUi ? 1 : 0,
            bHadDrive ? 1 : 0);
    }
#endif
}

void SRicocheyMenuWidget::PreProcessTouchStarted(
    const FPointerEvent& TouchEvent)
{
    const int32 PointerIndex = TouchEvent.GetPointerIndex();
    if (PointerIndex != INDEX_NONE)
    {
        ResetPointerForTouchStart(PointerIndex);
    }
}

bool SRicocheyMenuWidget::PreProcessTouchMoved(
    const FPointerEvent& TouchEvent)
{
    const int32 PointerIndex = TouchEvent.GetPointerIndex();
    if (PointerIndex == INDEX_NONE)
    {
        return false;
    }
    if (CapturedDriveTouchPointers.Contains(PointerIndex))
    {
        // Un bouton reste tenu malgré une dérive du pouce. Seul END le coupe.
        return true;
    }
    if (!CapturedGameplayTouchPointers.Contains(PointerIndex))
    {
        return false;
    }

    const bool bFirstMove =
        GameplayTouchesAwaitingFirstMove.Contains(PointerIndex);
    return HandleTouchMove(
        GetCachedGeometry(),
        TouchEvent,
        bFirstMove).IsEventHandled();
}

bool SRicocheyMenuWidget::PreProcessTouchEnded(
    const FPointerEvent& TouchEvent)
{
    const int32 PointerIndex = TouchEvent.GetPointerIndex();
    if (PointerIndex == INDEX_NONE)
    {
        return false;
    }
    if (CapturedDriveTouchPointers.Contains(PointerIndex))
    {
#if !UE_BUILD_SHIPPING
        UE_LOG(
            LogTemp,
            Display,
            TEXT("[TouchRouter] END idx=%d route=drive"),
            PointerIndex);
#endif
        ReleaseTouchPointer(PointerIndex);
        return true;
    }
    if (!CapturedGameplayTouchPointers.Contains(PointerIndex))
    {
        return false;
    }

    if (ARicocheyPlayerController* Owner = PlayerController.Get())
    {
        const FVector2D Normalized = NormalizeTouchPosition(
            GetCachedGeometry(),
            TouchEvent.GetScreenSpacePosition());
        if (GameplayTouchesAwaitingFirstMove.Remove(PointerIndex) > 0)
        {
            Owner->NotifyTouchFirstMove(PointerIndex, Normalized);
        }
        else
        {
            Owner->NotifyTouchMoved(PointerIndex, Normalized);
        }
    }
#if !UE_BUILD_SHIPPING
    UE_LOG(
        LogTemp,
        Display,
        TEXT("[TouchRouter] END idx=%d route=paddle"),
        PointerIndex);
#endif
    ReleaseGameplayTouchPointer(PointerIndex, false);
    return true;
}

void SRicocheyMenuWidget::PublishTouchActions() const
{
    if (ARicocheyPlayerController* Owner = PlayerController.Get())
    {
        const bool bAdvanceLeft = bMouseAdvanceHeld
            || CockpitTouchState.IsPressed(ERicocheyCockpitTouchButton::AdvanceLeft);
        const bool bBoost = bMouseBoostHeld
            || CockpitTouchState.IsPressed(ERicocheyCockpitTouchButton::Boost);
        const bool bAdvanceRight = bMouseAdvanceHeld
            || CockpitTouchState.IsPressed(ERicocheyCockpitTouchButton::AdvanceRight);
#if !UE_BUILD_SHIPPING && PLATFORM_IOS
        if (!bHasPublishedTouchActions
            || bAdvanceLeft != bLastPublishedAdvanceLeft
            || bBoost != bLastPublishedBoost
            || bAdvanceRight != bLastPublishedAdvanceRight)
        {
            FPlatformMisc::LowLevelOutputDebugStringf(
                TEXT("[CockpitTouch] left=%d boost=%d right=%d ui=%d gameplay=%d\n"),
                bAdvanceLeft ? 1 : 0,
                bBoost ? 1 : 0,
                bAdvanceRight ? 1 : 0,
                CapturedUiTouchPointers.Num(),
                CapturedGameplayTouchPointers.Num());
        }
#endif
        bHasPublishedTouchActions = true;
        bLastPublishedAdvanceLeft = bAdvanceLeft;
        bLastPublishedBoost = bBoost;
        bLastPublishedAdvanceRight = bAdvanceRight;
        Owner->SetTouchCockpitButtons(
            bAdvanceLeft,
            bBoost,
            bAdvanceRight);
    }
}

FReply SRicocheyMenuWidget::HandlePointer(
    const FGeometry& Geometry,
    const FVector2D& ScreenPosition,
    const int32 PointerIndex,
    const bool bTouchPointer)
{
    const FVector2D Local = Geometry.AbsoluteToLocal(ScreenPosition);
    for (int32 Index = HitRegions.Num() - 1; Index >= 0; --Index)
    {
        const FRicocheyHitRegion& Region = HitRegions[Index];
        if (Region.Rect.ContainsPoint(Local))
        {
            return ExecuteAction(
                Region,
                Local,
                Geometry.GetLocalSize(),
                PointerIndex,
                bTouchPointer);
        }
    }
#if !UE_BUILD_SHIPPING
    bAdminCodeFocused = false;
#endif
    return FReply::Unhandled();
}

FReply SRicocheyMenuWidget::ExecuteAction(
    const FRicocheyHitRegion& Region,
    const FVector2D& LocalPosition,
    const FVector2D& WidgetSize,
    const int32 PointerIndex,
    const bool bTouchPointer)
{
    ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner == nullptr)
    {
        return FReply::Unhandled();
    }
#if UE_BUILD_SHIPPING
    // LocalPosition sert aux sliders Options dans toutes les configs,
    // WidgetSize reste inutilisee ici.
    static_cast<void>(WidgetSize);
#endif
    // Retour sonore des interactions : clic, confirmation ou retour selon
    // l'action ; les zones continues (visee, canvas, saisie) restent muettes.
    if (Region.Action != ERicocheyUiAction::None
        && Region.Action != ERicocheyUiAction::GameplayAdvance
        && Region.Action != ERicocheyUiAction::GameplayBoost
        && Region.Action != ERicocheyUiAction::GameplayThrottle
        && Region.Action != ERicocheyUiAction::EditorCanvas
        && Region.Action != ERicocheyUiAction::AdminCode)
    {
        if (ARicocheyTunnelPawn* Tunnel = Owner->GetTunnelPawn())
        {
            const bool bBack = Region.Action == ERicocheyUiAction::Close
                || Region.Action == ERicocheyUiAction::OptionsBack
                || Region.Action == ERicocheyUiAction::GameplayQuit
                || Region.Action == ERicocheyUiAction::GameOverMenu;
            const bool bConfirm = Region.Action == ERicocheyUiAction::Play
                || Region.Action == ERicocheyUiAction::MapPlay
                || Region.Action == ERicocheyUiAction::Tutorial
                || Region.Action == ERicocheyUiAction::GameOverRetry;
            Tunnel->PlayUiStinger(bBack
                ? ERicocheyStinger::UiBack
                : bConfirm ? ERicocheyStinger::UiConfirm : ERicocheyStinger::UiClick);
        }
    }
    switch (Region.Action)
    {
    case ERicocheyUiAction::None:
        // Voile bloquant de l'ecran de fin : absorbe le clic sans effet.
        break;
    case ERicocheyUiAction::GameOverRetry:
        Owner->DismissGameOver(true);
        break;
    case ERicocheyUiAction::GameOverMenu:
        Owner->DismissGameOver(false);
        break;
    case ERicocheyUiAction::ModeStep:
        Owner->StepMode(Region.Parameter);
        break;
    case ERicocheyUiAction::Mode:
        Owner->SelectMode(static_cast<ERicocheyRunMode>(Region.Parameter));
        break;
    case ERicocheyUiAction::Daily: Owner->SelectDaily(); break;
    case ERicocheyUiAction::Tutorial: Owner->StartTutorial(); break;
    case ERicocheyUiAction::Play: Owner->StartSelectedMode(); break;
    case ERicocheyUiAction::Map: Owner->ShowMap(); break;
#if !UE_BUILD_SHIPPING
    case ERicocheyUiAction::Editor: Owner->ShowEditor(); break;
#endif
    case ERicocheyUiAction::Options:
        bOptionsControlsOpen = false;
        bOptionsStyleOpen = false;
        bOptionsDataOpen = false;
        Owner->ShowOptions();
        break;
    case ERicocheyUiAction::OptionsControls:
        bOptionsControlsOpen = true;
        bOptionsStyleOpen = false;
        bOptionsDataOpen = false;
        Refresh();
        break;
    case ERicocheyUiAction::OptionsStyle:
        bOptionsControlsOpen = false;
        bOptionsStyleOpen = true;
        bOptionsDataOpen = false;
        Refresh();
        break;
    case ERicocheyUiAction::OptionsData:
        bOptionsControlsOpen = false;
        bOptionsStyleOpen = false;
        bOptionsDataOpen = true;
        bLocalTelemetryCopied = false;
        bLocalTelemetryClearArmed = false;
        Refresh();
        break;
    case ERicocheyUiAction::OptionsBack:
        bOptionsControlsOpen = false;
        bOptionsStyleOpen = false;
        bOptionsDataOpen = false;
        bLocalTelemetryCopied = false;
        bLocalTelemetryClearArmed = false;
        Refresh();
        break;
    case ERicocheyUiAction::OptionsDataToggle:
        bLocalTelemetryEnabled = !bLocalTelemetryEnabled;
        bLocalTelemetryCopied = false;
        bLocalTelemetryClearArmed = false;
        Refresh();
        break;
    case ERicocheyUiAction::OptionsDataCopy:
        FPlatformApplicationMisc::ClipboardCopy(
            bLocalTelemetryEnabled
                ? TEXT("{\"version\":1,\"enabled\":true,\"summaries\":[],\"count\":0}")
                : TEXT("{\"version\":1,\"enabled\":false,\"summaries\":[],\"count\":0}"));
        bLocalTelemetryCopied = true;
        bLocalTelemetryClearArmed = false;
        Refresh();
        break;
    case ERicocheyUiAction::OptionsDataClear:
        if (bLocalTelemetryClearArmed)
        {
            bLocalTelemetryClearArmed = false;
            bLocalTelemetryCopied = false;
        }
        else
        {
            bLocalTelemetryClearArmed = true;
            bLocalTelemetryCopied = false;
        }
        Refresh();
        break;
    case ERicocheyUiAction::OptionsCosmetic:
    {
        const int32 StyleIndex = Region.Parameter % 10;
        Owner->SelectCosmeticStyle(Region.Parameter < 10, StyleIndex);
        break;
    }
    case ERicocheyUiAction::OptionsThrottleStyle:
        Owner->SetThrottleStyle(Region.Parameter);
        break;
    case ERicocheyUiAction::OptionsThrottlePosition:
        Owner->SetThrottlePosition(Region.Parameter);
        break;
    case ERicocheyUiAction::Option:
        Owner->ApplyOption(static_cast<ERicocheyOptionSetting>(Region.Parameter));
        break;
    case ERicocheyUiAction::OptionSliderSet:
    {
        // Clic sur la barre : la position horizontale normalisee devient la
        // valeur (meme principe que le canvas editeur).
        const float T = static_cast<float>((LocalPosition.X - Region.Rect.Left)
            / FMath::Max(1.0, Region.Rect.Right - Region.Rect.Left));
        Owner->SetOptionSliderNormalized(static_cast<ERicocheyOptionSlider>(Region.Parameter), T);
        break;
    }
    case ERicocheyUiAction::OptionSliderStep:
        // Parameter = index slider * 2 + (0 moins / 1 plus), voir AddHit.
        Owner->StepOptionSlider(static_cast<ERicocheyOptionSlider>(Region.Parameter / 2),
            Region.Parameter % 2 == 0 ? -1 : 1);
        break;
    case ERicocheyUiAction::Layout: Owner->ToggleDesktopLayout(); break;
    case ERicocheyUiAction::Close:
        bOptionsControlsOpen = false;
        bOptionsStyleOpen = false;
        bOptionsDataOpen = false;
        Owner->CloseOverlay();
        break;
#if !UE_BUILD_SHIPPING
    case ERicocheyUiAction::Admin: Owner->ShowAdmin(); break;
#endif
    case ERicocheyUiAction::MapPlay:
        // La carte est celle de l'Episode 1 : le bouton JOUER y repart
        // toujours, au premier stage non termine (reprise auto).
        Owner->ReturnToMainMenu();
        Owner->SelectMode(ERicocheyRunMode::Episode1);
        Owner->StartSelectedMode();
        break;
#if !UE_BUILD_SHIPPING
    case ERicocheyUiAction::EditorTool:
        bEditorInspectorOpen = false;
        Owner->ChooseEditorTool(static_cast<ERicocheyEditorTool>(Region.Parameter));
        break;
    case ERicocheyUiAction::EditorCanvas:
    {
        const float NX = static_cast<float>((LocalPosition.X - Region.Rect.Left) / FMath::Max(1.0, Region.Rect.Right - Region.Rect.Left));
        const float NY = static_cast<float>((LocalPosition.Y - Region.Rect.Top) / FMath::Max(1.0, Region.Rect.Bottom - Region.Rect.Top));
        Owner->EditorCanvasClick(FVector2D(NX, NY));
        break;
    }
    case ERicocheyUiAction::EditorUndo: Owner->EditorUndo(); break;
    case ERicocheyUiAction::EditorRedo: Owner->EditorRedo(); break;
    case ERicocheyUiAction::EditorSave: Owner->EditorSave(); break;
    case ERicocheyUiAction::EditorTest: Owner->TestEditorStage(); break;
    case ERicocheyUiAction::EditorStage: Owner->EditorStepStage(Region.Parameter); break;
    case ERicocheyUiAction::EditorDepth: Owner->EditorStepDepth(static_cast<float>(Region.Parameter)); break;
    case ERicocheyUiAction::EditorInspector:
        bEditorInspectorOpen = !bEditorInspectorOpen;
        Refresh();
        break;
    case ERicocheyUiAction::EditorAdjust:
        Owner->EditorAdjustSelection(static_cast<ERicocheyEditorAdjustment>(Region.Parameter));
        if (static_cast<ERicocheyEditorAdjustment>(Region.Parameter) == ERicocheyEditorAdjustment::Delete)
        {
            bEditorInspectorOpen = false;
        }
        break;
    case ERicocheyUiAction::AdminCode:
        bAdminCodeFocused = true;
        return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
    case ERicocheyUiAction::AdminUnlock:
        bAdminCodeRejected = !Owner->SubmitAdminCode(AdminCodeInput);
        if (!bAdminCodeRejected)
        {
            AdminCodeInput.Reset();
            bAdminCodeFocused = false;
        }
        Refresh();
        break;
    case ERicocheyUiAction::AdminStage: Owner->StepAdminStage(Region.Parameter); break;
    case ERicocheyUiAction::AdminTest: Owner->TestAdminStage(); break;
    case ERicocheyUiAction::AdminGod: Owner->ToggleGodMode(); break;
    case ERicocheyUiAction::AdminEditor: Owner->ShowEditor(); break;
    case ERicocheyUiAction::AdminTitle: Owner->ReturnToMainMenu(); break;
    case ERicocheyUiAction::AdminDeactivate: Owner->DeactivateAdmin(); break;
    case ERicocheyUiAction::GameplayEditor: Owner->ShowEditor(); break;
#endif
    case ERicocheyUiAction::GameplayAdvance:
        if (bTouchPointer)
        {
            if (Region.Parameter == 0)
            {
                CockpitTouchState.Press(
                    PointerIndex,
                    ERicocheyCockpitTouchButton::AdvanceLeft);
            }
            else
            {
                CockpitTouchState.Press(
                    PointerIndex,
                    ERicocheyCockpitTouchButton::AdvanceRight);
            }
        }
        else
        {
            bMouseAdvanceHeld = true;
        }
        PublishTouchActions();
        break;
    case ERicocheyUiAction::GameplayBoost:
        if (bTouchPointer)
        {
            CockpitTouchState.Press(
                PointerIndex,
                ERicocheyCockpitTouchButton::Boost);
        }
        else
        {
            bMouseBoostHeld = true;
        }
        PublishTouchActions();
        break;
    case ERicocheyUiAction::GameplayThrottle:
        // Conservé uniquement pour relire d'anciennes préférences. Aucun
        // levier n'est désormais publié dans le HUD.
        break;
    case ERicocheyUiAction::GameplayPause: Owner->ToggleGameplayPause(); break;
    case ERicocheyUiAction::GameplayQuit: Owner->ReturnToMainMenu(); break;
    default: return FReply::Unhandled();
    }
    return FReply::Handled();
}

FReply SRicocheyMenuWidget::OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& InCharacterEvent)
{
#if UE_BUILD_SHIPPING
    static_cast<void>(MyGeometry);
    static_cast<void>(InCharacterEvent);
    return FReply::Unhandled();
#else
    const ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner == nullptr || Owner->GetScreen() != ERicocheyScreen::Admin || !bAdminCodeFocused || Owner->IsAdminActive())
    {
        return FReply::Unhandled();
    }
    const TCHAR Character = InCharacterEvent.GetCharacter();
    if (Character >= 32 && Character < 127 && AdminCodeInput.Len() < 64)
    {
        AdminCodeInput.AppendChar(Character);
        bAdminCodeRejected = false;
        Refresh();
        return FReply::Handled();
    }
    return FReply::Unhandled();
#endif
}

FReply SRicocheyMenuWidget::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    ARicocheyPlayerController* Owner = PlayerController.Get();
    if (Owner == nullptr)
    {
        return FReply::Unhandled();
    }
    if (Owner->ConsumeInputDuringDemo())
    {
        return FReply::Handled();
    }
#if !UE_BUILD_SHIPPING
    if (Owner->GetScreen() == ERicocheyScreen::Admin && bAdminCodeFocused && !Owner->IsAdminActive())
    {
        if (InKeyEvent.GetKey() == EKeys::BackSpace)
        {
            if (!AdminCodeInput.IsEmpty())
            {
                AdminCodeInput.LeftChopInline(1);
            }
            bAdminCodeRejected = false;
            Refresh();
            return FReply::Handled();
        }
        if (InKeyEvent.GetKey() == EKeys::Enter)
        {
            bAdminCodeRejected = !Owner->SubmitAdminCode(AdminCodeInput);
            if (!bAdminCodeRejected)
            {
                AdminCodeInput.Reset();
                bAdminCodeFocused = false;
            }
            Refresh();
            return FReply::Handled();
        }
    }
    if (Owner->GetScreen() == ERicocheyScreen::Editor)
    {
        const FKey Key = InKeyEvent.GetKey();
        if (InKeyEvent.IsControlDown() && Key == EKeys::Z)
        {
            Owner->EditorUndo();
            return FReply::Handled();
        }
        if (InKeyEvent.IsControlDown() && Key == EKeys::Y)
        {
            Owner->EditorRedo();
            return FReply::Handled();
        }
        if (InKeyEvent.IsControlDown() && Key == EKeys::S)
        {
            Owner->EditorSave();
            return FReply::Handled();
        }
        if (InKeyEvent.IsControlDown() && Key == EKeys::D)
        {
            Owner->EditorAdjustSelection(ERicocheyEditorAdjustment::Duplicate);
            return FReply::Handled();
        }
        if (Key == EKeys::Delete || Key == EKeys::BackSpace)
        {
            Owner->EditorAdjustSelection(ERicocheyEditorAdjustment::Delete);
            bEditorInspectorOpen = false;
            return FReply::Handled();
        }
        const FKey ToolKeys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
            EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight};
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(ToolKeys); ++Index)
        {
            if (Key == ToolKeys[Index])
            {
                bEditorInspectorOpen = false;
                Owner->ChooseEditorTool(static_cast<ERicocheyEditorTool>(Index));
                return FReply::Handled();
            }
        }
        if (Key == EKeys::Left)
        {
            Owner->EditorStepDepth(-300.0f);
            return FReply::Handled();
        }
        if (Key == EKeys::Right)
        {
            Owner->EditorStepDepth(300.0f);
            return FReply::Handled();
        }
        if (Key == EKeys::PageUp || Key == EKeys::PageDown)
        {
            Owner->EditorStepStage(Key == EKeys::PageUp ? 1 : -1);
            return FReply::Handled();
        }
        if (Key == EKeys::Enter)
        {
            Owner->TestEditorStage();
            return FReply::Handled();
        }
    }
#endif
    if (InKeyEvent.GetKey() == EKeys::Escape)
    {
        Owner->ReturnToMainMenu();
        return FReply::Handled();
    }
    return FReply::Unhandled();
}
