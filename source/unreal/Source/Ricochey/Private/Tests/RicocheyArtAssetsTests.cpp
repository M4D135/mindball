#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "RicocheySurfaceCatalog.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRicocheyArtAssetsTest,
    "Ricochey.Art.ProductionMeshes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRicocheyArtAssetsTest::RunTest(const FString& Parameters)
{
    const TCHAR* Paths[] = {
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyBall.SM_RicocheyBall"),
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPaddleBeam.SM_RicocheyPaddleBeam"),
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPickup.SM_RicocheyPickup"),
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyCylinder.SM_RicocheyCylinder"),
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyCone.SM_RicocheyCone"),
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPyramid.SM_RicocheyPyramid"),
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyMagnetBody.SM_RicocheyMagnetBody"),
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyMagnetTips.SM_RicocheyMagnetTips"),
    };
    for (const TCHAR* Path : Paths)
    {
        UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
        TestNotNull(FString::Printf(TEXT("Production mesh loads: %s"), Path), Mesh);
        if (Mesh != nullptr)
        {
            const FVector Extent = Mesh->GetBounds().BoxExtent;
            TestTrue(FString::Printf(TEXT("Production mesh has valid bounds: %s"), Path),
                Extent.X > 0.1f && Extent.Y > 0.1f && Extent.Z > 0.1f);
        }
    }
    const TCHAR* MaterialPaths[] = {
        TEXT("/Game/Materials/M_RicocheyNeon.M_RicocheyNeon"),
        TEXT("/Game/Materials/M_RicocheyBall.M_RicocheyBall"),
        TEXT("/Game/Materials/M_RicocheyPaddle.M_RicocheyPaddle"),
        TEXT("/Game/Materials/M_RicocheyGlass.M_RicocheyGlass"),
        TEXT("/Game/Materials/M_RicocheyShell.M_RicocheyShell"),
        TEXT("/Game/Materials/M_RicocheySurface.M_RicocheySurface"),
    };
    for (const TCHAR* Path : MaterialPaths)
    {
        TestNotNull(FString::Printf(TEXT("Production material loads: %s"), Path),
            LoadObject<UMaterialInterface>(nullptr, Path));
    }
    UMaterialInterface* BallMaterial = LoadObject<UMaterialInterface>(
        nullptr, TEXT("/Game/Materials/M_RicocheyBall.M_RicocheyBall"));
    if (BallMaterial != nullptr)
    {
        float Roughness = 1.0f;
        float MirrorStrength = 0.0f;
        UTexture* MirrorCube = nullptr;
        TestTrue(TEXT("Mirror ball exposes Roughness"),
            BallMaterial->GetScalarParameterValue(
                FHashedMaterialParameterInfo(TEXT("Roughness")), Roughness));
        TestTrue(TEXT("Mirror ball is optically polished"), Roughness <= 0.012f);
        TestTrue(TEXT("Mirror ball exposes MirrorStrength"),
            BallMaterial->GetScalarParameterValue(
                FHashedMaterialParameterInfo(TEXT("MirrorStrength")), MirrorStrength));
        TestTrue(TEXT("Mirror contribution is visible"), MirrorStrength >= 0.75f);
        TestTrue(TEXT("Mirror ball exposes a cubemap fallback"),
            BallMaterial->GetTextureParameterValue(
                FHashedMaterialParameterInfo(TEXT("MirrorCube")), MirrorCube));
        TestNotNull(TEXT("Mirror cubemap fallback is valid"), MirrorCube);
    }
    UStaticMesh* Ball = LoadObject<UStaticMesh>(
        nullptr, TEXT("/Game/Ricochey/Art/Production/SM_RicocheyBall.SM_RicocheyBall"));
    if (Ball != nullptr)
    {
        const FVector Extent = Ball->GetBounds().BoxExtent;
        TestTrue(TEXT("Original ball source bounds are 100 cm"),
            Extent.X >= 49.5f && Extent.X <= 50.5f
            && Extent.Y >= 49.5f && Extent.Y <= 50.5f
            && Extent.Z >= 49.5f && Extent.Z <= 50.5f);
    }
    UStaticMesh* PaddleBeam = LoadObject<UStaticMesh>(
        nullptr, TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPaddleBeam.SM_RicocheyPaddleBeam"));
    if (PaddleBeam != nullptr)
    {
        const FVector Extent = PaddleBeam->GetBounds().BoxExtent;
        TestTrue(TEXT("Paddle beam source bounds are 100 cm"),
            Extent.X >= 49.5f && Extent.X <= 50.5f
            && Extent.Y >= 49.5f && Extent.Y <= 50.5f
            && Extent.Z >= 49.5f && Extent.Z <= 50.5f);
    }
    const TCHAR* ShapePaths[] = {
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyCylinder.SM_RicocheyCylinder"),
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyCone.SM_RicocheyCone"),
        TEXT("/Game/Ricochey/Art/Production/SM_RicocheyPyramid.SM_RicocheyPyramid"),
    };
    for (const TCHAR* Path : ShapePaths)
    {
        UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, Path);
        if (Shape != nullptr)
        {
            const FVector Extent = Shape->GetBounds().BoxExtent;
            TestTrue(FString::Printf(TEXT("Obstacle source bounds are 100 cm: %s"), Path),
                Extent.X >= 49.5f && Extent.X <= 50.5f
                && Extent.Y >= 49.5f && Extent.Y <= 50.5f
                && Extent.Z >= 49.5f && Extent.Z <= 50.5f);
        }
    }
    for (const FName Token : FRicocheySurfaceCatalog::Tokens())
    {
        for (const TCHAR* Suffix : {TEXT("BC"), TEXT("N"), TEXT("ORME")})
        {
            const FString Path = FRicocheySurfaceCatalog::TextureObjectPath(Token, Suffix);
            TestNotNull(
                FString::Printf(TEXT("Surface map loads: %s"), *Path),
                LoadObject<UTexture2D>(nullptr, *Path));
        }
    }
    return true;
}

#endif
