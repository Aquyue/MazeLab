#include "MazeDungeon.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

using namespace mazelab;
namespace {
bool Active(const SpecialElement& E, const SearchState& S) {
    return ((E.kind == SpecialKind::Key || E.kind == SpecialKind::Door ? S.keysMask
                                                                       : S.switchesMask) &
            (1u << E.id)) != 0;
}
} // namespace
void AMazeDungeon::BuildItems() {
    const FVector Up(0, 0, 1);
    auto Label = [&](FVector At, FString Text, FRotator Rot, FColor Color) {
        auto* C = NewObject<UTextRenderComponent>(this);
        C->SetupAttachment(RootComponent);
        C->SetText(FText::FromString(Text));
        C->SetWorldSize(22);
        C->SetHorizontalAlignment(EHTA_Center);
        C->SetTextRenderColor(Color);
        C->SetWorldLocationAndRotation(At, Rot);
        C->RegisterComponent();
    };
    auto Track = [&](const SpecialElement& E, UStaticMeshComponent* C) {
        if (C)
            Specials.Add({E, C, C->GetRelativeTransform(), 0, true});
    };
    for (const auto& E : Items) {
        FVector O = Center(E.at) - Up * 88;
        auto First = Direction::Up;
        for (auto D : directions)
            if (Maze.canMove(E.at, D)) {
                First = D;
                break;
            }
        FVector Out = (Center(adjacent(E.at, First)) - Center(E.at)) / CellSize;
        FRotator Rot(0, Out.Rotation().Yaw - 90, 0);
        const FString Number = FString::FromInt(E.id + 1);
        if (E.kind == SpecialKind::Door || E.kind == SpecialKind::Gate) {
            auto* Barrier = NewObject<UBoxComponent>(this);
            Barrier->SetupAttachment(RootComponent);
            Barrier->SetBoxExtent({199, 199, 169});
            Barrier->SetRelativeLocation(O + Up * 170);
            Barrier->SetCollisionProfileName(TEXT("BlockAll"));
            Barrier->SetGenerateOverlapEvents(false);
            AddInstanceComponent(Barrier);
            Barrier->RegisterComponent();
            Blockers.Add({E, Barrier});
            for (auto D : directions)
                if (Maze.canMove(E.at, D)) {
                    FVector Dir = (Center(adjacent(E.at, D)) - Center(E.at)) / CellSize;
                    FRotator Facing(0, Dir.Rotation().Yaw - 90, 0);
                    FVector B = O + Dir * 200;
                    Track(E, Module(E.kind == SpecialKind::Door ? TEXT("wall_doorway_door")
                                                                : TEXT("wall_gated"),
                                    B + Up * 150, {350, 18, 300}, Facing, false));
                    // Lock and linked number remain visible while the door is operable.
                    if (E.kind == SpecialKind::Door) {
                        auto* Lock = Object(B - Dir * 17 + Up * 145, {22, 12, 30}, TEXT("E3BC60"));
                        Lock->SetWorldRotation(Facing);
                        Track(E, Lock);
                    }
                    Label(B + Dir * 22 + Up * 267, Number, Dir.Rotation(),
                          E.kind == SpecialKind::Door ? FColor(255, 224, 138)
                                                      : FColor(158, 214, 187));
                }
        } else if (E.kind == SpecialKind::Key) {
            auto* KeyMesh =
                Module(TEXT("key"), O + Up * 125, {62, 18, 30}, FRotator(0, 45, 0), false);
            if (KeyMesh) {
                if (auto* Gold = LoadObject<UMaterialInterface>(
                        nullptr, TEXT("/Game/MazeLab/M_KeyGold.M_KeyGold")))
                    KeyMesh->SetMaterial(0, Gold);
            }
            Track(E, KeyMesh);

        } else if (E.kind == SpecialKind::Switch) {
            Object(O + Up * 5, {145, 145, 10}, TEXT("424C59"));
            auto* Plate = Module(TEXT("floor_tile_large"), O + Up * 15, {119, 119, 12},
                                 FRotator::ZeroRotator, false);
            if (Plate) {
                auto* Base = LoadObject<UMaterialInterface>(
                    nullptr, TEXT("/Game/MazeLab/M_Masonry.M_Masonry"));
                Plate->SetMaterial(0, UMaterialInstanceDynamic::Create(Base, Plate));
            }
            Track(E, Plate);
            Label(O + Up * 39, TEXT("SWITCH ") + Number, FRotator(90, 0, 0), FColor(158, 214, 187));
        } else if (E.kind == SpecialKind::Trap) {
            Track(E, Module(TEXT("floor_tile_big_spikes"), O + Up * 19, {166, 166, 38},
                            FRotator::ZeroRotator, false));
        } else if (E.kind == SpecialKind::Portal) {
            // A single stone arch and a two-sided animated rune surface.
            Module(TEXT("wall_doorway"), O + Up * 145, {200, 44, 290}, Rot);
            auto* Surface = Object(O + Up * 142, {138, 6, 205}, TEXT("7858C5"));
            Surface->SetWorldRotation(Rot);
            if (auto* Material = LoadObject<UMaterialInterface>(
                    nullptr, TEXT("/Game/MazeLab/M_Portal.M_Portal")))
                Surface->SetMaterial(0, Material);
            Track(E, Surface);
            for (int I = 0; I < 8; ++I) {
                auto* Spark = Object(O + Up * 142, {3, 3, 3}, TEXT("*9FADFF"), TEXT("Sphere"));
                PortalSparks.Add({Spark, O + Up * 142});
            }
            Label(O + Up * 275, TEXT("PORTAL ") + Number, Out.Rotation(), FColor(170, 164, 255));
        }
    }
    FVector G = Center(Maze.goal) - Up * 88;
    Direction Face = Direction::Up;
    for (auto D : directions)
        if (Maze.canMove(Maze.goal, D)) {
            Face = D;
            break;
        }
    FVector Dir = (Center(adjacent(Maze.goal, Face)) - Center(Maze.goal)) / CellSize;
    FRotator Rot(0, Dir.Rotation().Yaw - 90, 0);
    Module(TEXT("wall_doorway"), G + Up * 145, {245, 42, 290}, Rot);
    auto* Exit = Object(G + Up * 140, {169, 7, 220}, TEXT("*D4A647"));
    Exit->SetWorldRotation(Rot);
    Label(G + Dir * 30 + Up * 265, TEXT("EXIT"), Dir.Rotation(),
          FColor(255, 218, 116));
    RefreshMechanisms();
}
void AMazeDungeon::Tick(float Delta) {
    Super::Tick(Delta);
    if (!Ready || AlgorithmView)
        return;
    const double T = GetWorld()->GetTimeSeconds();
    for (auto& V : Specials) {
        auto E = V.Item;
        if (E.kind == SpecialKind::Key) {
            V.Mesh->SetVisibility(!Active(E, State));
            V.Mesh->SetRelativeLocation(V.Home.GetLocation() +
                                        FVector(0, 0, 7 * FMath::Sin(T * 1.5)));
            V.Mesh->SetRelativeRotation(V.Home.Rotator() + FRotator(0, T * 28, 0));
        } else if (E.kind == SpecialKind::Door || E.kind == SpecialKind::Gate) {
            const float Target = Active(E, State) ? 1.f : 0.f;
            V.Open = FMath::FInterpConstantTo(V.Open, Target, Delta, 5.5);
            // Doors are traversable as soon as the matching key is held.
            V.Mesh->SetRelativeLocation(V.Home.GetLocation() + FVector(0, 0, V.Open * 335));
            V.Mesh->SetVisibility(V.Open < .99);
        } else if (E.kind == SpecialKind::Switch) {
            V.Mesh->SetRelativeLocation(V.Home.GetLocation() -
                                        FVector(0, 0, Active(E, State) ? 8 : 0));
            if (auto* Mat = Cast<UMaterialInstanceDynamic>(V.Mesh->GetMaterial(0))) {
                Mat->SetVectorParameterValue(TEXT("Color"), Active(E, State)
                                                                ? FLinearColor(.22, .62, .38)
                                                                : FLinearColor(.15, .22, .19));
                Mat->SetVectorParameterValue(TEXT("Glow"), Active(E, State)
                                                               ? FLinearColor(.03, .10, .04)
                                                               : FLinearColor::Black);
            }
        }
    }
    for (int I = 0; I < PortalSparks.Num(); ++I) {
        auto& P = PortalSparks[I];
        const double A = T * .9 + I * PI * .25;
        P.Key->SetRelativeLocation(
            P.Value + FVector(FMath::Cos(A) * 78, FMath::Sin(A) * 23, FMath::Sin(A) * 105));
    }
    for (int I = 0; I < TorchLights.Num(); ++I)
        TorchLights[I]->SetIntensity(
            6500 * (1 + .06 * FMath::Sin(T * 6 + I * 2) + .025 * FMath::Sin(T * 13 + I)));
    for (int I = 0; I < Flames.Num(); ++I) {
        auto& F = Flames[I];
        FVector S = F.Value.GetScale3D();
        S.Z *= 1 + .08 * FMath::Sin(T * 7 + I);
        F.Key->SetRelativeScale3D(S);
    }
}
bool AMazeDungeon::Visible(Position Target, FVector Eye) const {
    FVector Goal = Center(Target);
    int Count = FMath::CeilToInt(FVector::Dist2D(Eye, Goal) / 12);
    Position Last = Cell(Eye);
    if (Last.floor != Target.floor)
        return false;
    for (int I = 1; I <= Count; ++I) {
        Position Next = Cell(FMath::Lerp(Eye, Goal, double(I) / Count));
        if (Next != Last) {
            Direction D = Next.row < Last.row   ? Direction::Up
                          : Next.row > Last.row ? Direction::Down
                          : Next.col > Last.col ? Direction::Right
                                                : Direction::Left;
            if (adjacent(Last, D) != Next || !Maze.canMove(Last, D))
                return false;
            const auto& Obstacle = Maze.cell(Next).special;
            if (Next != Target && Obstacle && Obstacle->kind == SpecialKind::Door &&
                !Active(*Obstacle, State))
                return false;
            Last = Next;
        }
    }
    return true;
}
void AMazeDungeon::UpdateContext(const FVector& Eye, const FVector& Forward) {
    Context.Empty();
    float Best = -1;
    auto Consider = [&](Position P, FString Text) {
        FVector To = Center(P) - Eye;
        To.Z = 0;
        const double Dist = To.Size();
        if (Dist > CellSize * 1.45 || !Visible(P, Eye))
            return;
        FVector View = Forward;
        View.Z = 0;
        double Dot = FVector::DotProduct(To.GetSafeNormal(), View.GetSafeNormal());
        if (Dist > 100 && Dot < .30)
            return;
        float Score = Dot * 2 - Dist / CellSize;
        if (Score > Best) {
            Best = Score;
            Context = Text;
        }
    };
    for (const auto& E : Items) {
        FString N = FString::FromInt(E.id + 1), Text;
        switch (E.kind) {
        case SpecialKind::Key:
            if (Active(E, State))
                continue;
            Text = TEXT("KEY ") + N + TEXT("   |   Collect to unlock Door ") + N;
            break;
        case SpecialKind::Door:
            Text = TEXT("DOOR ") + N +
                   (Active(E, State) ? TEXT("   |   Unlocked - passage open")
                                     : TEXT("   |   Requires Key ") + N);
            break;
        case SpecialKind::Portal:
            Text = TEXT("PORTAL ") + N + TEXT("   |   Enter to teleport to its partner");
            break;
        case SpecialKind::Trap:
            Text = FString::Printf(TEXT("TRAP   |   Each entry adds +%d Cost"), E.penalty);
            break;
        case SpecialKind::Switch:
            Text = TEXT("SWITCH ") + N +
                   (Active(E, State) ? TEXT(" ON   |   Enter again to close Gate ")
                                     : TEXT(" OFF   |   Enter to open Gate ")) +
                   N;
            break;
        case SpecialKind::Gate:
            Text = TEXT("GATE ") + N +
                   (Active(E, State) ? TEXT("   |   Open - switch is ON")
                                     : TEXT("   |   Activate Switch ") + N);
            break;
        }
        Consider(E.at, Text);
    }
    Consider(Maze.goal, TEXT("EXIT   |   Reach this tile to complete the maze"));
    if (const auto* Stair = Maze.stairAt(State.pos)) {
        const auto Other = Maze.stairNeighbor(State.pos);
        if (Other)
            Consider(State.pos, FString::Printf(TEXT("STAIRS   |   %s to Floor %d"),
                     State.pos == Stair->lower ? TEXT("Up") : TEXT("Down"), Other->floor + 1));
    }
}
