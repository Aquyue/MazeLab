#include "MazeDungeon.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"

using namespace mazelab;

namespace {
constexpr float ExploreLookSpeed = .192f;
constexpr double OrbitLookSpeed = .396;
}

AMazeExplorer::AMazeExplorer() {
    PrimaryActorTick.bCanEverTick = true;
    Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Body"));
    Capsule->InitCapsuleSize(32, 88);
    // The wall grid is authoritative. Decorative meshes never change reachable cells.
    Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetRootComponent(Capsule);
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Camera->SetupAttachment(Capsule);
    Camera->SetRelativeLocation(FVector(0, 0, 72));
    Camera->SetFieldOfView(89);
    auto* Fill = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lantern"));
    Fill->SetupAttachment(Camera);
    Fill->SetLightColor(FLinearColor(.52, .67, 1));
    Fill->SetIntensity(9000);
    Fill->SetAttenuationRadius(800);
    Fill->SetCastShadows(false);
}

void AMazeExplorer::SetupPlayerInputComponent(UInputComponent* Input) {
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxis("Forward");
    Input->BindAxis("Strafe");
    Input->BindAxis("LookX", this, &AMazeExplorer::LookX);
    Input->BindAxis("LookY", this, &AMazeExplorer::LookY);
    Input->BindAction("Restart", IE_Pressed, this, &AMazeExplorer::ResetRun);
    Input->BindAction("ReleaseMouse", IE_Pressed, this, &AMazeExplorer::ExitGame);
    Input->BindKey(EKeys::H, IE_Pressed, this, &AMazeExplorer::ToggleSolution);
    Input->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AMazeExplorer::TogglePlayback);
    Input->BindKey(EKeys::Right, IE_Pressed, this, &AMazeExplorer::StepPlayback);
    Input->BindKey(EKeys::LeftBracket, IE_Pressed, this, &AMazeExplorer::Slower);
    Input->BindKey(EKeys::RightBracket, IE_Pressed, this, &AMazeExplorer::Faster);
    Input->BindAxisKey(EKeys::MouseWheelAxis, this, &AMazeExplorer::Zoom);
}
void AMazeExplorer::LookX(float V) {
    if (Dungeon && Dungeon->AlgorithmView) {
        OrbitYaw += V * OrbitLookSpeed;
        if (V != 0)
            ApplyOrbit();
        return;
    }
    AddActorLocalRotation(FRotator(0, V * ExploreLookSpeed, 0));
}
void AMazeExplorer::LookY(float V) {
    if (Dungeon && Dungeon->AlgorithmView) {
        OrbitPitch = FMath::Clamp(OrbitPitch + V * OrbitLookSpeed, -79., -12.);
        if (V != 0)
            ApplyOrbit();
        return;
    }
    Pitch = FMath::Clamp(Pitch + V * ExploreLookSpeed, -80.f, 80.f);
    Camera->SetRelativeRotation(FRotator(Pitch, 0, 0));
}
void AMazeExplorer::ExitGame() {
    UKismetSystemLibrary::QuitGame(this, Cast<APlayerController>(GetController()),
                                   EQuitPreference::Quit, false);
}
void AMazeExplorer::ResetRun() {
    if (!Dungeon || !Dungeon->Ready)
        return;
    if (Dungeon->AlgorithmView) {
        Dungeon->ResetPlayback();
        return;
    }
    ActiveStair.reset();
    Dungeon->Restart();
    Pitch = 0;
    Camera->SetRelativeRotation(FRotator::ZeroRotator);
    const auto Start = Dungeon->State.pos;
    SetActorLocation(Dungeon->Center(Start));
    SetActorRotation(FRotator::ZeroRotator);
    int Best = 0;
    for (auto D : {Direction::Right, Direction::Down, Direction::Left, Direction::Up}) {
        int Depth = 0;
        auto Probe = Dungeon->State;
        while (Depth < 6) {
            auto Step = StateTransition::tryMove(Dungeon->Maze, Probe, D);
            if (!Step)
                break;
            ++Depth;
            if (Step->teleported)
                break;
            Probe = Step->after;
        }
        if (Depth > Best) {
            SetActorRotation((Dungeon->Center(adjacent(Start, D)) - GetActorLocation()).Rotation());
            Best = Depth;
        }
    }
}
void AMazeExplorer::SetupOrbit() {
    Camera->SetRelativeLocation(FVector::ZeroVector);
    Camera->SetFieldOfView(64);
    OrbitTarget = FVector(Dungeon->Maze.cols() * Dungeon->CellSize * .5,
                          Dungeon->Maze.rows() * Dungeon->CellSize * .5,
                          (Dungeon->Maze.floors() - 1) * Dungeon->FloorSpacing() * .5);
    OrbitExtent = FMath::Max(2000., OrbitTarget.Size() * 2);
    OrbitDistance = OrbitExtent * 1.56;
    ApplyOrbit();
}
void AMazeExplorer::ApplyOrbit() {
    const FRotator View(OrbitPitch, OrbitYaw, 0);
    SetActorLocationAndRotation(OrbitTarget - View.Vector() * OrbitDistance, View);
}
void AMazeExplorer::Zoom(float Value) {
    if (Dungeon && Dungeon->AlgorithmView && Value != 0) {
        OrbitDistance = FMath::Clamp(OrbitDistance * FMath::Pow(.86, Value),
                                     OrbitExtent * .36, OrbitExtent * 2.8);
        ApplyOrbit();
    }
}
void AMazeExplorer::TogglePlayback() {
    if (Dungeon && Dungeon->AlgorithmView && Dungeon->TraceCursor < Dungeon->Trace.Num())
        Dungeon->Playing = !Dungeon->Playing;
}
void AMazeExplorer::StepPlayback() {
    if (Dungeon && Dungeon->AlgorithmView) {
        Dungeon->Playing = false;
        Dungeon->StepPlayback();
    }
}
void AMazeExplorer::Slower() {
    if (Dungeon && Dungeon->AlgorithmView)
        Dungeon->PlaybackSpeed = FMath::Max(.25, Dungeon->PlaybackSpeed * .5);
}
void AMazeExplorer::Faster() {
    if (Dungeon && Dungeon->AlgorithmView)
        Dungeon->PlaybackSpeed = FMath::Min(8., Dungeon->PlaybackSpeed * 2);
}
void AMazeExplorer::ToggleSolution() {
    if (Dungeon)
        Dungeon->ToggleSolution();
}
void AMazeExplorer::Tick(float Delta) {
    Super::Tick(Delta);
    if (!Dungeon || !Dungeon->Ready || !IsLocallyControlled())
        return;
    if (Dungeon->AlgorithmView) {
        Dungeon->TickPlayback(Delta);
        return;
    }
    if (ActiveStair)
        Dungeon->Context = FString::Printf(TEXT("STAIRS   |   Floor %d"),
                                           ActiveStair->after.pos.floor + 1);
    else
        Dungeon->UpdateContext(Camera->GetComponentLocation(), Camera->GetForwardVector());
    if (Dungeon->Won)
        return;
    auto Velocity = GetActorForwardVector() * GetInputAxisValue("Forward") +
                    GetActorRightVector() * GetInputAxisValue("Strafe");
    auto Travel = Velocity.GetClampedToMaxSize(1.0) * FMath::Min(Delta, .15f) * 440;
    const int N = FMath::Max(1, FMath::CeilToInt(Travel.Size() / 12.0));
    for (int I = 0; I < N; ++I)
        if (!MoveAxis(Travel.X / N, true) || !MoveAxis(Travel.Y / N, false))
            break;
}

// Each substep is cardinal and shorter than the collision margin. A blocked axis
// still allows sliding along the other one. A portal or a win ends this tick.
bool AMazeExplorer::MoveAxis(float Distance, bool XAxis) {
    if (Dungeon->Won)
        return false;
    if (FMath::IsNearlyZero(Distance))
        return true;
    if (ActiveStair)
        return AdvanceStair(XAxis ? FVector(Distance, 0, 0) : FVector(0, Distance, 0));
    const auto D = XAxis ? (Distance > 0 ? Direction::Right : Direction::Left)
                         : (Distance > 0 ? Direction::Down : Direction::Up);
    const auto& S = Dungeon->State;
    auto Target = GetActorLocation();
    (XAxis ? Target.X : Target.Y) += Distance;
    const auto Offset = Target - Dungeon->Center(S.pos);
    const double Margin = Dungeon->CellSize * .5 - 56;
    const auto Step = StateTransition::tryMove(Dungeon->Maze, S, D);
    if (Step && Step->stair) {
        const auto Center = Dungeon->Center(S.pos);
        auto Across = Dungeon->Center(Step->after.pos) - Center;
        Across.Z = 0;
        const auto Along = Across.GetSafeNormal();
        const double Forward = FVector::DotProduct(Offset, Along);
        if (Forward > UE_KINDA_SMALL_NUMBER) {
            ActiveStair = *Step;
            StairStart = Target - Along * Forward;
            StairProgress = 0;
            return AdvanceStair(Along * Forward);
        }
    }
    if ((XAxis ? Offset.X : Offset.Y) * FMath::Sign(Distance) <= Margin) {
        SetActorLocation(Target);
        return true;
    }
    // Leave enough space around every grid corner for pillars and wall ends.
    if (FMath::Abs(XAxis ? Offset.Y : Offset.X) > Margin)
        return true;
    if (!Step) {
        if (Dungeon->Maze.canMove(S.pos, D)) {
            const auto& Item = Dungeon->Maze.cell(adjacent(S.pos, D)).special;
            if (Item) {
                Dungeon->Feedback = feedbackForBlockedMove(Dungeon->Maze, S, D);
                Dungeon->FeedbackUntil = GetWorld()->GetTimeSeconds() + .25;
                Dungeon->Notice(FString::Printf(
                    TEXT("Requires %s %d"),
                    Item->kind == SpecialKind::Door ? TEXT("Key") : TEXT("Switch"), Item->id + 1));
            }
        }
        return true;
    }
    if (Dungeon->Cell(Target) == S.pos) {
        SetActorLocation(Target);
        return true;
    }
    if (!Step->teleported) {
        // A side approach meets a stair landing on its flat half.
        if (const auto End = Dungeon->Maze.stairNeighbor(Step->after.pos)) {
            const auto Center = Dungeon->Center(Step->after.pos);
            auto In = Dungeon->Center(*End) - Center;
            In.Z = 0;
            if (FVector::DotProduct(Target - Center, In) > 0)
                return true;
        }
    }
    Dungeon->Commit(*Step);
    SetActorLocation(Step->teleported ? Dungeon->Center(Step->after.pos) : Target);
    return !Step->teleported && !Dungeon->Won;
}
bool AMazeExplorer::AdvanceStair(FVector Travel) {
    const auto Step = *ActiveStair;
    const auto Begin = Dungeon->Center(Step.from.pos);
    const auto End = Dungeon->Center(Step.after.pos);
    auto Along = End - Begin;
    Along.Z = 0;
    const double Distance = FVector::DotProduct(Travel, Along.GetSafeNormal());
    StairProgress = FMath::Clamp(StairProgress + Distance / Dungeon->CellSize, 0., 1.);
    if (FMath::IsNearlyZero(StairProgress, 1e-8))
        StairProgress = 0;
    if (FMath::IsNearlyEqual(StairProgress, 1., 1e-8))
        StairProgress = 1;
    const auto& Stair = *Dungeon->Maze.stairAt(Step.from.pos);
    const double Alpha = Step.from.pos == Stair.lower ? StairProgress : 1 - StairProgress;
    const auto Centerline = Dungeon->StairPoint(Stair, Alpha) + FVector(0, 0, 88);
    SetActorLocation(Centerline + (StairStart - Begin) * (1 - FMath::Min(1., StairProgress * 4)));
    if (StairProgress >= 1.) {
        ActiveStair.reset();
        Dungeon->Commit(Step);
        return false;
    }
    if (StairProgress <= 0. && Distance < 0)
        ActiveStair.reset();
    return true;
}

bool AMazeExplorer::WalkTest(Direction D) {
    const auto Before = Dungeon->Steps;
    const auto Sign = D == Direction::Up || D == Direction::Left ? -1 : 1;
    for (int I = 0; I < 40; ++I)
        if (!MoveAxis(Sign * Dungeon->CellSize / 40, D == Direction::Right || D == Direction::Left))
            break;
    return Dungeon->Steps == Before + 1 && Dungeon->Cell(GetActorLocation()) == Dungeon->State.pos;
}
