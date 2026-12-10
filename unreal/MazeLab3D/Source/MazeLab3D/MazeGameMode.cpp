#include "MazeDungeon.h"
#include "Engine/World.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "TimerManager.h"
#include "UnrealClient.h"

AMazeDungeonGameMode::AMazeDungeonGameMode() {
    DefaultPawnClass = nullptr;
    bStartPlayersAsSpectators = true;
}
void AMazeDungeonGameMode::BeginPlay() {
    Super::BeginPlay();
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC)
        return;
    FString Path;
    FParse::Value(FCommandLine::Get(), TEXT("MazeSession="), Path);
    if (Path.IsEmpty()) {
        FFileHelper::LoadFileToString(Path, *(FPaths::ProjectSavedDir() / TEXT("LastSession.txt")));
        Path.TrimStartAndEndInline();
    }
    Dungeon = GetWorld()->SpawnActor<AMazeDungeon>();
    if (Dungeon->LoadSession(Path)) {
        Dungeon->BuildDungeon();
        Explorer = GetWorld()->SpawnActor<AMazeExplorer>();
        Explorer->Dungeon = Dungeon;
        PC->Possess(Explorer);
        PC->SetInputMode(FInputModeGameOnly());
        PC->bShowMouseCursor = false;
        if (Dungeon->AlgorithmView)
            Explorer->SetupOrbit();
        else
            Explorer->ResetRun();
        UE_LOG(LogTemp, Display, TEXT("MazeLab: %dx%d x %d floors, seed %u, %d specials. Session %s"),
               Dungeon->Maze.rows(), Dungeon->Maze.cols(), Dungeon->Maze.floors(), Dungeon->Maze.seed,
               int(Dungeon->Maze.specials().size()), *Path);
    } else {
        UE_LOG(LogTemp, Error, TEXT("MazeLab: %s (%s)"), *Dungeon->Error, *Path);
    }
    GAreScreenMessagesEnabled = false;
    Overlay = CreateWidget<UMazeOverlay>(PC, UMazeOverlay::StaticClass());
    Overlay->Dungeon = Dungeon;
    Overlay->Explorer = Explorer;
    Overlay->AddToViewport();
    if (FParse::Param(FCommandLine::Get(), TEXT("MazeSmokeTest"))) {
        FTimerHandle Handle;
        GetWorldTimerManager().SetTimer(Handle, this, &AMazeDungeonGameMode::SmokeTest, 9.f, false);
    }
}
void AMazeDungeonGameMode::SmokeTest() {
    using namespace mazelab;
    bool Ok = Dungeon->Ready && Explorer && Overlay->IsInViewport();
    FString Route, Report;
    FParse::Value(FCommandLine::Get(), TEXT("MazeRoute="), Route);
    if (Ok && !Dungeon->AlgorithmView) {
        const auto YawStart = Explorer->GetActorRotation().Yaw;
        Explorer->LookX(25);
        Explorer->LookY(10);
        const auto YawDelta = FMath::FindDeltaAngleDegrees(YawStart, Explorer->GetActorRotation().Yaw);
        Ok &= FMath::IsNearlyEqual(YawDelta, 4.8, .001) &&
              FMath::IsNearlyEqual(Explorer->Pitch, 1.92f, .001f);
        Report += FString::Printf(TEXT("Explore look yaw=%.2f pitch=%.2f\n"), YawDelta, Explorer->Pitch);
        Explorer->ResetRun();
    }
    if (Ok && Dungeon->Maze.floors() > 1) {
        Ok &= Dungeon->FloorMaps.Num() == 4 && Dungeon->Maze.validateBase().valid;
        Ok &= !Dungeon->ReferencePath.empty() && !Dungeon->ShowSolution;
        Dungeon->ToggleSolution();
        Ok &= Dungeon->ShowSolution;
        if (Dungeon->AlgorithmView) {
            Ok &= !Dungeon->Trace.IsEmpty() && Dungeon->TraceCursor == 0;
            const auto OrbitStart = Explorer->GetActorLocation();
            const auto ViewStart = Explorer->GetActorRotation();
            Explorer->LookX(25);
            Explorer->LookY(10);
            const auto ViewTurned = Explorer->GetActorRotation();
            const auto YawDelta = FMath::FindDeltaAngleDegrees(ViewStart.Yaw, ViewTurned.Yaw);
            const auto PitchDelta = FMath::FindDeltaAngleDegrees(ViewStart.Pitch, ViewTurned.Pitch);
            Ok &= FMath::IsNearlyEqual(YawDelta, 9.9, .001) &&
                  FMath::IsNearlyEqual(PitchDelta, 3.96, .001);
            Report += FString::Printf(TEXT("AlgorithmView look yaw=%.2f pitch=%.2f\n"), YawDelta, PitchDelta);
            const auto OrbitTurned = Explorer->GetActorLocation();
            Explorer->Zoom(1);
            Ok &= !OrbitTurned.Equals(OrbitStart) && !Explorer->GetActorLocation().Equals(OrbitTurned);
            Explorer->StepPlayback();
            Ok &= Dungeon->TraceCursor == 1 && !Dungeon->Playing;
            Explorer->Faster();
            Ok &= Dungeon->PlaybackSpeed == 2;
            Explorer->TogglePlayback();
            Dungeon->TickPlayback(.15f);
            Ok &= Dungeon->Playing && Dungeon->TraceCursor > 1;
            Explorer->TogglePlayback();
            const auto PausedAt = Dungeon->TraceCursor;
            Dungeon->TickPlayback(.15f);
            Ok &= !Dungeon->Playing && Dungeon->TraceCursor == PausedAt;
            Explorer->Slower();
            Ok &= Dungeon->PlaybackSpeed == 1;
            Explorer->ResetRun();
            Ok &= !Dungeon->Playing && !Dungeon->ShowSolution && Dungeon->TraceCursor == 0;
            bool CrossFloorEvent = false;
            while (Dungeon->TraceCursor < Dungeon->Trace.Num()) {
                Explorer->StepPlayback();
                if (Dungeon->CurrentSearchMove)
                    CrossFloorEvent |= Dungeon->CurrentSearchMove->from.pos.floor !=
                                       Dungeon->CurrentSearchMove->after.pos.floor;
            }
            Dungeon->TickPlayback(0);
            Ok &= CrossFloorEvent;
            Explorer->ToggleSolution();
            Ok &= Dungeon->ShowSolution && !Dungeon->Playing;
            Report += FString::Printf(TEXT("AlgorithmView events=%d steps=%lld cost=%lld\n"),
                                      Dungeon->TraceCursor, Dungeon->SearchSteps, Dungeon->SearchCost);
        } else {
            int Up = 0, Down = 0, Teleports = 0, Reversed = 0;
            const bool Preview = FParse::Param(FCommandLine::Get(), TEXT("MazeStairShot"));
            FVector PreviewPosition = FVector::ZeroVector;
            FRotator PreviewRotation = FRotator::ZeroRotator;
            SearchState PreviewState;
            bool RoundTrip = false;
            for (const auto& Step : Dungeon->ReferencePath) {
                if (!Step.stair)
                    continue;
                const auto From = Step.from.pos, To = Step.entered;
                const Direction DirectionUp = From.row < To.row ? Direction::Down :
                                              From.row > To.row ? Direction::Up :
                                              From.col < To.col ? Direction::Right : Direction::Left;
                const Direction DirectionBack = DirectionUp == Direction::Up ? Direction::Down :
                                                DirectionUp == Direction::Down ? Direction::Up :
                                                DirectionUp == Direction::Right ? Direction::Left : Direction::Right;
                Dungeon->State = Step.from;
                Explorer->SetActorLocation(Dungeon->Center(From));
                RoundTrip = Explorer->WalkTest(DirectionUp) && Dungeon->State.pos.floor == To.floor &&
                            Dungeon->FloorMaps[To.floor] && Explorer->WalkTest(DirectionBack) &&
                            Dungeon->State == Step.from && Dungeon->FloorMaps[From.floor] &&
                            Dungeon->Steps == 2 && Dungeon->Cost == 6;
                Explorer->ResetRun();
                if (!Dungeon->ShowSolution)
                    Dungeon->ToggleSolution();
                break;
            }
            Ok &= RoundTrip && Dungeon->ShowSolution;
            for (const auto& Step : Dungeon->ReferencePath) {
                const auto From = Step.from.pos, To = Step.entered;
                const Direction Dir = From.row < To.row ? Direction::Down :
                                      From.row > To.row ? Direction::Up :
                                      From.col < To.col ? Direction::Right : Direction::Left;
                const bool XAxis = From.col != To.col;
                const double Sign = To.col < From.col || To.row < From.row ? -1 : 1;
                const int64 Before = Dungeon->Steps, PreviousCost = Dungeon->Cost;
                if (Step.stair) {
                    const auto Start = Explorer->GetActorLocation();
                    for (int I = 0; I < 14; ++I)
                        Explorer->MoveAxis(Sign * 10, XAxis);
                    const auto Mid = Explorer->GetActorLocation();
                    Ok &= Explorer->OnStair() && Dungeon->State == Step.from &&
                          Dungeon->Steps == Before && Dungeon->Cost == PreviousCost &&
                          !FMath::IsNearlyEqual(Start.Z, Mid.Z) &&
                          FMath::Abs(Mid.Z - Start.Z) < Dungeon->FloorSpacing();
                    if (Preview && Reversed == 0) {
                        PreviewPosition = Mid;
                        PreviewState = Step.from;
                        PreviewRotation = (Dungeon->Center(To) - Dungeon->Center(From)).Rotation();
                        PreviewRotation.Pitch = 14;
                    }
                    for (int I = 0; I < 14; ++I)
                        Explorer->MoveAxis(-Sign * 10, XAxis);
                    Ok &= !Explorer->OnStair() && Dungeon->State == Step.from &&
                          Dungeon->Steps == Before && Dungeon->Cost == PreviousCost &&
                          Explorer->GetActorLocation().Equals(Start, .1);
                    ++Reversed;
                    Up += To.floor > From.floor;
                    Down += To.floor < From.floor;
                }
                Teleports += Step.teleported && Step.after.pos.floor != From.floor;
                Ok &= Explorer->WalkTest(Dir) && Dungeon->State == Step.after &&
                      Dungeon->Steps == Before + 1 && Dungeon->Cost == PreviousCost + Step.cost;
                if (!Ok) {
                    Report += FString::Printf(TEXT("Failed action at step %lld, floor %d (%d,%d)\n"),
                                              Before, From.floor + 1, From.row, From.col);
                    break;
                }
            }
            Ok &= Up > 0 && Dungeon->Won && Dungeon->Steps == Dungeon->SearchSteps &&
                  Dungeon->Cost == Dungeon->SearchCost;
            Report += FString::Printf(TEXT("Explore up=%d down=%d reverse=%d crossFloorPortals=%d steps=%lld cost=%lld\n"),
                                      Up, Down, Reversed, Teleports, Dungeon->Steps, Dungeon->Cost);
            Explorer->ResetRun();
            Ok &= !Explorer->OnStair() && Dungeon->Steps == 0 && Dungeon->Cost == 0 &&
                  Dungeon->State == StateTransition::initialState(Dungeon->Maze) &&
                  Explorer->GetActorLocation().Equals(Dungeon->Center(Dungeon->Maze.start));
            if (Preview && Reversed > 0) {
                Explorer->SetActorLocationAndRotation(PreviewPosition, PreviewRotation);
                Dungeon->State = PreviewState;
            }
        }
    } else if (Ok) {
        Ok &= Dungeon->Icons.Num() == 16;
        for (auto* Icon : Dungeon->Icons)
            Ok &= Icon != nullptr;
        Ok &= Dungeon->ModuleBatches.Num() > 3;
    }
    if (Ok && Dungeon->Maze.floors() == 1) {
        for (TCHAR C : Route) {
            const Direction D = C == 'R'   ? Direction::Right
                                : C == 'L' ? Direction::Left
                                : C == 'U' ? Direction::Up
                                           : Direction::Down;
            const auto Expected = StateTransition::tryMove(Dungeon->Maze, Dungeon->State, D);
            const auto OldCost = Dungeon->Cost, OldSteps = Dungeon->Steps;
            const auto Before = Dungeon->State;
            bool Moved = Explorer->WalkTest(D);
            Ok &= Moved == Expected.has_value() &&
                  Dungeon->State == (Expected ? Expected->after : Before) &&
                  Dungeon->Cost == OldCost + (Expected ? Expected->cost : 0) &&
                  Dungeon->Steps == OldSteps + int(Moved);
            for (const auto& B : Dungeon->Blockers) {
                const auto& E = B.Key;
                bool Open = ((E.kind == SpecialKind::Door ? Dungeon->State.keysMask
                                                          : Dungeon->State.switchesMask) &
                             (1u << E.id)) != 0;
                Ok &= (B.Value->GetCollisionEnabled() == ECollisionEnabled::NoCollision) == Open;
            }
            const auto& S = Dungeon->State;
            Report += FString::Printf(TEXT("%c %d,%d keys=%u switches=%u steps=%lld cost=%lld\n"),
                                      C, S.pos.row, S.pos.col, S.keysMask, S.switchesMask,
                                      Dungeon->Steps, Dungeon->Cost);
            if (!Ok)
                break;
        }
        if (FParse::Param(FCommandLine::Get(), TEXT("ExpectExit")))
            Ok &= Dungeon->Won;
        const auto FinalState = Dungeon->State;
        const auto FinalSteps = Dungeon->Steps, FinalCost = Dungeon->Cost;
        Explorer->ResetRun();
        Ok &= Dungeon->State == StateTransition::initialState(Dungeon->Maze) && !Dungeon->Steps &&
              !Dungeon->Cost &&
              Explorer->GetActorLocation().Equals(Dungeon->Center(Dungeon->Maze.start));
        for (auto& V : Dungeon->Specials)
            Ok &= FMath::IsNearlyZero(V.Open);
        if (FParse::Param(FCommandLine::Get(), TEXT("MazeVictoryShot"))) {
            Dungeon->State = FinalState;
            Dungeon->Steps = FinalSteps;
            Dungeon->Cost = FinalCost;
            Dungeon->Won = StateTransition::isGoal(Dungeon->Maze, FinalState);
            Explorer->SetActorLocation(Dungeon->Center(FinalState.pos));
        }
    }
    Report += (Ok ? TEXT("PASS") : TEXT("FAIL ") + Dungeon->Error);
    FString ReportFile = FPaths::ProjectSavedDir() / TEXT("MazeSmoke.txt");
    FParse::Value(FCommandLine::Get(), TEXT("MazeReport="), ReportFile);
    FFileHelper::SaveStringToFile(Report, *ReportFile);
    UE_LOG(LogTemp, Display, TEXT("MazeLab smoke: %s"), *Report);
    FString Shot = TEXT("MazeLabViewport.png");
    FParse::Value(FCommandLine::Get(), TEXT("MazeScreenshot="), Shot);
    FScreenshotRequest::RequestScreenshot(Shot, true, false);
    FTimerHandle Handle;
    GetWorldTimerManager().SetTimer(
        Handle, FTimerDelegate::CreateLambda([] { FPlatformMisc::RequestExit(false); }), 2.f,
        false);
}
