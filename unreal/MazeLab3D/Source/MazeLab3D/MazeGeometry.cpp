#include "MazeDungeon.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Engine/PostProcessVolume.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

using namespace mazelab;
void AMazeDungeon::BuildDungeon() {
    FString Json;
    if (FFileHelper::LoadFileToString(
            Json, *(FPaths::ProjectContentDir() / TEXT("Data/dungeon_profile.json"))))
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Profile);
    FRandomStream R(int32(Maze.seed));
    Items = Maze.specials();
    if (AlgorithmView) {
        BuildOverview();
        BuildSolution();
        return;
    }
    const FVector Z(0, 0, 1);
    const bool Multi = Maze.floors() > 1;
    for (int Slot = 0; Slot < Maze.slotCount(); ++Slot) {
            const auto P = Maze.position(Slot);
            const int Row = P.row, Col = P.col;
            const auto* Stair = Maze.stairAt(P);
            FVector O = Ground(P);
            if (!Stair || P.floor == Stair->lower.floor) {
                Module(TEXT("floor_tile_large"), O - Z * 6, {400, 400, 18});
            } else if (P == Stair->upper) {
                const FVector Along = (Center(P) - Center(Stair->upperShaft())) / CellSize;
                Module(TEXT("floor_tile_large"), O + Along * (CellSize / 4) - Z * 6,
                       {CellSize / 2, CellSize, 18}, Along.Rotation());
            }
            if (!Stair || P.floor == Stair->upper.floor)
                Module(TEXT("floor_tile_large"), O + Z * (WallHeight + 8), {400, 400, 18},
                       FRotator(0, 0, 180));
            // Broken flagstones add shape and natural edges without blocking the grid.
            if (!Stair && (!Multi || (Row + Col + P.floor) % 3 == 0))
                for (int X : {-1, 1})
                    for (int Y : {-1, 1})
                        Module(R.RandRange(0, 1) ? TEXT("floor_tile_small_broken_A")
                                                 : TEXT("floor_tile_small_broken_B"),
                               O + FVector(X * 99, Y * 99, 0), {195, 195, 12},
                               FRotator(0, R.RandRange(0, 3) * 90, 0));
            bool Lit = false;
            for (auto D : directions) {
                const auto Next = adjacent(P, D);
                if (Stair && Stair == Maze.stairAt(Next))
                    continue;
                FVector Out = (Center(Next) - Center(P)) / CellSize;
                FVector B = O + Out * (CellSize / 2);
                FRotator Rot(0, Out.Rotation().Yaw - 90, 0);
                bool Own =
                    D == Direction::Right || D == Direction::Down || !Maze.inBounds(Next);
                if (!Maze.canMove(P, D)) {
                    if (Own)
                        Module(R.RandRange(0, 2) ? TEXT("wall") : TEXT("wall_cracked"),
                               B + Z * WallHeight / 2, {400, 42, WallHeight}, Rot);
                    if (Stair)
                        continue;
                    const bool NearStart = P.floor == Maze.start.floor &&
                        FMath::Abs(Row - Maze.start.row) + FMath::Abs(Col - Maze.start.col) <= 2;
                    if (!Lit && ((Row + Col * 3) % (Multi ? 19 : 4) == 0 || NearStart)) {
                        Lit = true;
                        Module(Multi ? TEXT("torch_lit") : TEXT("torch_mounted"),
                               B - Out * 39 + Z * 190, {32, 46, 85}, Rot);
                        for (int PlaneIndex = 0; PlaneIndex < (Multi ? 0 : 2); ++PlaneIndex) {
                            auto* Flame = Object(B - Out * 62 + Z * 235, {29, 57, 1},
                                                 TEXT("*FFB644"), TEXT("Plane"));
                            Flame->SetRelativeRotation(FRotator(0, Rot.Yaw + PlaneIndex * 90, 90));
                            if (auto* Fire = LoadObject<UMaterialInterface>(
                                    nullptr, TEXT("/Game/MazeLab/M_Flame.M_Flame")))
                                Flame->SetMaterial(0, Fire);
                        }
                        TorchPositions.Add(B - Out * 88 + Z * 224);
                    } else if ((Row * 3 + Col) % 9 == 0)
                        Module((Row + Col) % 2 ? TEXT("banner_patternA_red")
                                               : TEXT("banner_patternB_blue"),
                               B - Out * 30 + Z * 208, {95, 10, 145}, Rot);
                    if ((Row + Col * 5) % 6 == 0)
                        Module(TEXT("floor_tile_small_weeds_A"), B - Out * 35 + Z * 18,
                               {130, 65, 37}, Rot);
                } else if (Own && !Stair && !Maze.stairAt(Next) &&
                           (FMath::Abs(Row - Maze.start.row) + FMath::Abs(Col - Maze.start.col) <=
                                2 ||
                            R.RandRange(0, 4) == 0)) {
                    Module(TEXT("wall_doorway"), B + Z * WallHeight / 2, {400, 55, WallHeight},
                           Rot);
                }
            }
    }
    for (const auto& Stair : Maze.stairs()) {
        const FVector Along = (Ground(Stair.lowerShaft()) - Ground(Stair.lower)) / CellSize;
        TorchPositions.Add(StairPoint(Stair, .20) + Z * 215);
        constexpr int Treads = 24;
        for (int I = 0; I < Treads; ++I) {
            const FVector A = StairPoint(Stair, double(I) / Treads);
            const FVector B = StairPoint(Stair, double(I + 1) / Treads);
            const double Height = B.Z - Ground(Stair.lower).Z;
            auto At = (A + B) * .5;
            At.Z = B.Z - Height * .5;
            Module(TEXT("floor_tile_large"), At, {CellSize / Treads + .5, 352, Height},
                   Along.Rotation());
        }
    }
    auto* PP = GetWorld()->SpawnActor<APostProcessVolume>();
    PP->bUnbound = true;
    PP->Settings.bOverride_AmbientOcclusionIntensity = true;
    PP->Settings.AmbientOcclusionIntensity = .8;
    PP->Settings.bOverride_AmbientOcclusionRadius = true;
    PP->Settings.AmbientOcclusionRadius = 90;
    PP->Settings.bOverride_BloomIntensity = true;
    PP->Settings.BloomIntensity = .18;
    for (int I = 0; I < FMath::Min(8, TorchPositions.Num()); ++I) {
        auto* L = NewObject<UPointLightComponent>(this);
        L->SetupAttachment(RootComponent);
        L->SetLightColor(FLinearColor(1, .53, .23));
        L->SetIntensity(6800);
        L->SetAttenuationRadius(800);
        L->SetCastShadows(I < 2);
        L->ContactShadowLength = .08;
        L->RegisterComponent();
        TorchLights.Add(L);
    }
    UpdateLights(Center(Maze.start));
    BuildItems();
    BuildSolution();
}
void AMazeDungeon::UpdateLights(FVector Eye) {
    TorchPositions.Sort([&](const FVector& A, const FVector& B) {
        return FVector::DistSquared(A, Eye) < FVector::DistSquared(B, Eye);
    });
    for (int I = 0; I < TorchLights.Num(); ++I)
        TorchLights[I]->SetWorldLocation(TorchPositions[I]);
}
