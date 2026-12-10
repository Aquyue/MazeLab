#include "MazeDungeon.h"
#include "MazeOverviewPalette.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

using namespace mazelab;
namespace {
bool ReadPosition(const TSharedPtr<FJsonValue>& Value, const Maze& Model, Position& Pos) {
    const TArray<TSharedPtr<FJsonValue>>* Parts = nullptr;
    if (!Value || !Value->TryGetArray(Parts) || Parts->Num() != 3)
        return false;
    int* Coordinates[] = {&Pos.row, &Pos.col, &Pos.floor};
    for (int I = 0; I < 3; ++I) {
        double Number = 0;
        if (!(*Parts)[I]->TryGetNumber(Number) || Number < 0 || Number > 59 ||
            Number != FMath::TruncToInt(Number))
            return false;
        *Coordinates[I] = int(Number);
    }
    return Model.contains(Pos);
}
bool ReadState(const TSharedPtr<FJsonObject>& Object, const Maze& Model, SearchState& State) {
    int32 Keys = 0, Switches = 0;
    int64 Id = 0;
    if (!Object || !ReadPosition(Object->TryGetField(TEXT("pos")), Model, State.pos) ||
        !Object->TryGetNumberField(TEXT("keys"), Keys) ||
        !Object->TryGetNumberField(TEXT("switches"), Switches) ||
        !Object->TryGetNumberField(TEXT("id"), Id) ||
        Keys < 0 || Keys > 15 || Switches < 0 || Switches > 15)
        return false;
    State.keysMask = Keys;
    State.switchesMask = Switches;
    return Id == int64(stateId(State));
}
}

bool AMazeDungeon::LoadPlayback(const FString& File) {
    FString Body;
    TSharedPtr<FJsonObject> Data;
    const TArray<TSharedPtr<FJsonValue>> *Events = nullptr, *States = nullptr, *Actions = nullptr;
    int64 Ns = 0;
    if (!FFileHelper::LoadFileToString(Body, *File) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), Data) || !Data ||
        !Data->TryGetStringField(TEXT("algorithm"), Algorithm) ||
        !Data->TryGetStringField(TEXT("status"), SearchStatus) ||
        !Data->TryGetStringField(TEXT("message"), SearchMessage) ||
        !Data->TryGetBoolField(TEXT("traceTruncated"), TraceTruncated) ||
        !Data->TryGetNumberField(TEXT("steps"), SearchSteps) ||
        !Data->TryGetNumberField(TEXT("cost"), SearchCost) ||
        !Data->TryGetNumberField(TEXT("expanded"), SearchVisited) ||
        !Data->TryGetNumberField(TEXT("elapsedNs"), Ns) ||
        !Data->TryGetArrayField(TEXT("events"), Events) ||
        !Data->TryGetArrayField(TEXT("states"), States) ||
        !Data->TryGetArrayField(TEXT("actions"), Actions))
        return false;
    SearchMs = Ns / 1e6;
    int64 LastSequence = -1;
    for (const auto& Value : *Events) {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        FString Kind;
        int64 Sequence = 0;
        FMazeTraceEvent Event;
        if (!Value->TryGetObject(Object) || !ReadState(*Object, Maze, Event.State) ||
            !(*Object)->TryGetStringField(TEXT("kind"), Kind) ||
            !(*Object)->TryGetNumberField(TEXT("sequence"), Sequence) ||
            Sequence <= LastSequence)
            return false;
        LastSequence = Sequence;
        Event.StateId = stateId(Event.State);
        (*Object)->TryGetNumberField(TEXT("parent"), Event.ParentId);
        if (Kind == TEXT("Parent")) Event.Kind = EMazeTraceKind::Parent;
        else if (Kind == TEXT("Expand")) Event.Kind = EMazeTraceKind::Expand;
        else if (Kind == TEXT("Backtrack")) Event.Kind = EMazeTraceKind::Backtrack;
        else if (Kind != TEXT("Discover")) return false;
        Trace.Add(Event);
    }
    if (SearchStatus != TEXT("Success"))
        return Actions->IsEmpty() && States->IsEmpty();
    if (Actions->Num() != SearchSteps || States->Num() != SearchSteps + 1)
        return false;
    const TSharedPtr<FJsonObject>* Object = nullptr;
    SearchState Here;
    if (!(*States)[0]->TryGetObject(Object) || !ReadState(*Object, Maze, Here) ||
        Here != StateTransition::initialState(Maze))
        return false;
    int64 VerifiedCost = 0;
    for (int I = 0; I < Actions->Num(); ++I) {
        SearchState After;
        Position Entered;
        FString Kind;
        int64 FromId = 0, AfterId = 0;
        int32 Price = 0;
        if (!(*States)[I + 1]->TryGetObject(Object) || !ReadState(*Object, Maze, After) ||
            !(*Actions)[I]->TryGetObject(Object) ||
            !ReadPosition((*Object)->TryGetField(TEXT("entered")), Maze, Entered) ||
            !(*Object)->TryGetStringField(TEXT("kind"), Kind) ||
            !(*Object)->TryGetNumberField(TEXT("cost"), Price) ||
            !(*Object)->TryGetNumberField(TEXT("from"), FromId) ||
            !(*Object)->TryGetNumberField(TEXT("after"), AfterId) ||
            FromId != int64(stateId(Here)) || AfterId != int64(stateId(After)))
            return false;
        bool Found = false;
        for (const auto& Step : StateTransition::neighbors(Maze, Here)) {
            const TCHAR* Expected = Step.stair ? TEXT("Stair") :
                                    Step.teleported ? TEXT("Teleport") : TEXT("Walk");
            if (Step.entered == Entered && Step.after == After && Step.cost == Price && Kind == Expected) {
                ReferencePath.push_back(Step);
                Found = true;
                break;
            }
        }
        if (!Found)
            return false;
        Here = After;
        VerifiedCost += Price;
    }
    return VerifiedCost == SearchCost && StateTransition::isGoal(Maze, Here);
}

void AMazeDungeon::Segment(UInstancedStaticMeshComponent* B, FVector From, FVector To, double Width) {
    const auto Along = To - From;
    Add(B, (From + To) * .5, {Along.Size(), Width, Width}, Along.Rotation());
}

void AMazeDungeon::BuildSolution() {
    if (ReferencePath.empty())
        return;
    auto* Route = Batch(MazeOverviewPalette::FinalPath.Material);
    auto* Portals = Batch(TEXT("*C891FF"));
    const FVector Lift(0, 0, AlgorithmView ? 44 : 15);
    for (const auto& Step : ReferencePath) {
        if (Step.stair && !AlgorithmView) {
            const auto& Stair = *Maze.stairAt(Step.from.pos);
            for (int T = 1; T <= 24; ++T) {
                auto A = StairPoint(Stair, (T - 1) / 24.);
                const auto B = StairPoint(Stair, T / 24.);
                A.Z = B.Z;
                Segment(Route, A + Lift, B + Lift, 9);
            }
        } else {
            Segment(Route, Ground(Step.from.pos) + Lift, Ground(Step.entered) + Lift,
                    AlgorithmView ? 26 : 11);
        }
        if (Step.teleported)
            for (auto P : {Step.entered, Step.after.pos}) {
                const auto At = Ground(P) + Lift * 1.25;
                for (int Sign : {-1, 1}) {
                    Add(Portals, At + FVector(Sign * 50, 0, 0), {11, 111, 10});
                    Add(Portals, At + FVector(0, Sign * 50, 0), {111, 11, 10});
                }
            }
    }
    for (auto* Component : {Route, Portals}) {
        Component->SetCullDistances(0, 0);
        Component->SetVisibility(false);
        Component->RegisterComponent();
        SolutionMeshes.Add(Component);
    }
}
void AMazeDungeon::ToggleSolution() {
    if (SolutionMeshes.IsEmpty())
        return;
    ShowSolution = !ShowSolution;
    for (auto* Component : SolutionMeshes)
        Component->SetVisibility(ShowSolution);
}

void AMazeDungeon::BuildOverview() {
    auto* Base = Batch(MazeOverviewPalette::Unvisited.Material);
    auto* Wall = Batch(TEXT("*617286"));
    auto* Stairs = Batch(MazeOverviewPalette::Stair.Material);
    auto* Portals = Batch(MazeOverviewPalette::Portal.Material);
    auto* Marks = Batch(TEXT("*DCECEC"));
    for (int I = 0; I < Maze.slotCount(); ++I) {
        const auto P = Maze.position(I);
        if (!Maze.contains(P))
            continue;
        const auto At = Ground(P);
        Add(Base, At - FVector(0, 0, 12), {CellSize - 4, CellSize - 4, 24});
        for (const auto D : directions) {
            const auto Q = adjacent(P, D);
            if (!Maze.canMove(P, D) &&
                (!Maze.contains(Q) || D == Direction::Right || D == Direction::Down) &&
                (!Maze.stairAt(P) || Maze.stairAt(P) != Maze.stairAt(Q))) {
                const auto Along = (Ground(Q) - At) / CellSize;
                Add(Wall, At + Along * (CellSize / 2) + FVector(0, 0, 24),
                    {24, CellSize + 20, 48}, Along.Rotation());
            }
        }
    }
    for (const auto& Stair : Maze.stairs())
        Segment(Stairs, Ground(Stair.lower) + FVector(0, 0, 30),
                Ground(Stair.upper) + FVector(0, 0, 30), 18);
    for (const auto& E : Items) {
        const auto At = Ground(E.at) + FVector(0, 0, 49);
        Add(E.kind == SpecialKind::Portal ? Portals : Marks, At, {82, 82, 38},
            FRotator(0, 45, 0));
        if (E.kind == SpecialKind::Portal) {
            const auto Pair = Maze.portalPartner(E.at, E.id);
            if (Pair && E.at < *Pair) {
                const auto End = Ground(*Pair) + FVector(0, 0, 49);
                for (int I = 0; I < 20; ++I)
                    Segment(Portals, FMath::Lerp(At, End, I / 20.),
                            FMath::Lerp(At, End, (I + .42) / 20.), 13);
            }
        }
    }
    Add(Marks, Ground(Maze.start) + FVector(0, 0, 85), {130, 130, 105});
    Add(Stairs, Ground(Maze.goal) + FVector(0, 0, 85), {130, 130, 105});
    for (auto* Component : {Base, Wall, Stairs, Portals, Marks}) {
        Component->SetCullDistances(0, 0);
        Component->RegisterComponent();
    }
    // Each channel uses the dense grid index as its instance index, including hidden shafts.
    for (const auto& Entry : {MazeOverviewPalette::Frontier, MazeOverviewPalette::Visited,
                              MazeOverviewPalette::Backtrack, MazeOverviewPalette::Current}) {
        auto* Tiles = Batch(Entry.Material);
        Tiles->SetCullDistances(0, 0);
        for (int I = 0; I < Maze.slotCount(); ++I)
            Tiles->AddInstance(FTransform(FRotator::ZeroRotator, Ground(Maze.position(I)), FVector::ZeroVector));
        Tiles->RegisterComponent();
        TraceTiles.Add(Tiles);
    }
    TraceLink = Batch(MazeOverviewPalette::Current.Material);
    TraceLink->SetCullDistances(0, 0);
    TraceLink->RegisterComponent();
    TraceCells.SetNum(Maze.slotCount());
}
void AMazeDungeon::ResetPlayback() {
    Playing = false;
    PlaybackCredit = 0;
    TraceCursor = 0;
    CurrentTraceCell = INDEX_NONE;
    CurrentSearchState.reset();
    CurrentSearchMove.reset();
    TraceLinkDirty = true;
    for (const auto& Pair : ActiveStates)
        DirtyTraceCells.Add(Maze.index(Pair.Value.State.pos));
    ActiveStates.Empty();
    for (auto& Cell : TraceCells)
        Cell = {};
    UpdateTraceTiles();
    if (ShowSolution)
        ToggleSolution();
}
void AMazeDungeon::StepPlayback() {
    if (!Trace.IsValidIndex(TraceCursor)) {
        Playing = false;
        return;
    }
    const auto& Event = Trace[TraceCursor++];
    const int Slot = Maze.index(Event.State.pos);
    auto& Cell = TraceCells[Slot];
    auto* Previous = ActiveStates.Find(Event.StateId);
    if (Event.Kind == EMazeTraceKind::Parent) {
        if (Previous)
            Previous->ParentId = Event.ParentId;
        return;
    }
    auto Count = [&](EMazeTraceKind Kind, int Change) {
        if (Kind == EMazeTraceKind::Discover) Cell.Frontier += Change;
        else if (Kind == EMazeTraceKind::Expand) Cell.Visited += Change;
        else if (Kind == EMazeTraceKind::Backtrack) Cell.Backtracked += Change;
    };
    if (Previous)
        Count(Previous->Kind, -1);
    ActiveStates.Add(Event.StateId, Event);
    Count(Event.Kind, 1);
    DirtyTraceCells.Add(Slot);
    if (Event.Kind != EMazeTraceKind::Discover) {
        if (CurrentTraceCell != INDEX_NONE)
            DirtyTraceCells.Add(CurrentTraceCell);
        CurrentTraceCell = Slot;
        CurrentSearchState = Event.State;
        CurrentSearchMove.reset();
        if (const auto* Parent = ActiveStates.Find(Event.ParentId))
            for (const auto& Move : StateTransition::neighbors(Maze, Parent->State))
                if (Move.after == Event.State) {
                    CurrentSearchMove = Move;
                    break;
                }
        TraceLinkDirty = true;
    }
}
void AMazeDungeon::UpdateTraceTiles() {
    if (TraceLinkDirty) {
        TraceLinkDirty = false;
        TraceLink->ClearInstances();
        if (CurrentSearchMove) {
            const auto& Move = *CurrentSearchMove;
            const FVector Lift(0, 0, 62);
            Segment(TraceLink, Ground(Move.from.pos) + Lift, Ground(Move.entered) + Lift, 19);
            if (Move.teleported) {
                const FVector A = Ground(Move.entered) + Lift, B = Ground(Move.after.pos) + Lift;
                for (int I = 0; I < 16; ++I)
                    Segment(TraceLink, FMath::Lerp(A, B, I / 16.),
                            FMath::Lerp(A, B, (I + .43) / 16.), 21);
            }
        }
    }
    if (DirtyTraceCells.IsEmpty())
        return;
    for (int Slot : DirtyTraceCells) {
        const auto& Counts = TraceCells[Slot];
        const int Channel = Slot == CurrentTraceCell ? 3 : Counts.Frontier > 0 ? 0 :
                            Counts.Visited > 0 ? 1 : Counts.Backtracked > 0 ? 2 : -1;
        const auto At = Ground(Maze.position(Slot)) + FVector(0, 0, 8);
        for (int I = 0; I < TraceTiles.Num(); ++I)
            TraceTiles[I]->UpdateInstanceTransform(
                Slot, FTransform(FRotator::ZeroRotator, At,
                                 I == Channel ? FVector(3.48, 3.48, .12) : FVector::ZeroVector),
                false, false, true);
    }
    for (auto* Tiles : TraceTiles)
        Tiles->MarkRenderStateDirty();
    DirtyTraceCells.Empty();
}
void AMazeDungeon::TickPlayback(float Delta) {
    if (Playing) {
        PlaybackCredit += FMath::Min(Delta, .15f) * PlaybackSpeed * 75;
        const int Count = FMath::FloorToInt(PlaybackCredit);
        PlaybackCredit -= Count;
        for (int I = 0; I < Count && Playing; ++I)
            StepPlayback();
        if (TraceCursor >= Trace.Num())
            Playing = false;
    }
    UpdateTraceTiles();
}
