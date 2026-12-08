#include "MazeDungeon.h"
#include "common/MazeIO.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

using namespace mazelab;
AMazeDungeon::AMazeDungeon() {
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Origin")));
}
FVector AMazeDungeon::Center(Position P) const {
    return {(P.col + .5) * CellSize, (P.row + .5) * CellSize, 88 + P.floor * FloorSpacing()};
}
double AMazeDungeon::FloorSpacing() const {
    return AlgorithmView ? FMath::Max(1100., .42 * CellSize * FMath::Max(Maze.rows(), Maze.cols()))
                         : 365.;
}
FVector AMazeDungeon::StairPoint(const StairConnection& Stair, double Alpha) const {
    return FMath::Lerp(Ground(Stair.lower), Ground(Stair.upper), Alpha);
}
Position AMazeDungeon::Cell(const FVector& P) const {
    return {FMath::FloorToInt32(P.Y / CellSize), FMath::FloorToInt32(P.X / CellSize),
            FMath::FloorToInt32(P.Z / FloorSpacing())};
}
bool AMazeDungeon::LoadSession(const FString& File) {
    SessionFile = File;
    FString Doc, Body, Mode, MazeName, MapName;
    double Version = 0;
    Error = TEXT("Open a 3D session from MazeLab.");
    if (File.IsEmpty() || !FFileHelper::LoadFileToString(Doc, *File) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Doc), Session) || !Session ||
        !Session->TryGetNumberField(TEXT("version"), Version) || (Version != 1 && Version != 2) ||
        !Session->TryGetStringField(TEXT("startMode"), Mode) || Mode != TEXT("restart") ||
        !Session->TryGetStringField(TEXT("maze"), MazeName) || MazeName != TEXT("maze.json"))
        return false;
    const auto Folder = FPaths::GetPath(File);
    Error = TEXT("Cannot read maze.json");
    if (!FFileHelper::LoadFileToString(Body, *(Folder / MazeName)))
        return false;
    auto Result = MazeIO::parse(TCHAR_TO_UTF8(*Body));
    if (!Result) {
        UE_LOG(LogTemp, Warning, TEXT("Could not parse maze.json: %s"), UTF8_TO_TCHAR(Result.message.c_str()));
        Error = TEXT("The maze data is invalid. Export a new session from MazeLab.");
        return false;
    }
    Maze = std::move(*Result.maze);
    if (Version == 1 && Maze.floors() != 1)
        return false;
    if (Version == 2) {
        FString PlaybackName;
        Error = TEXT("Invalid search playback");
        if (!Session->TryGetStringField(TEXT("mode"), Mode) ||
            (Mode != TEXT("Explore") && Mode != TEXT("AlgorithmView")) ||
            !Session->TryGetStringField(TEXT("playback"), PlaybackName) ||
            PlaybackName != TEXT("playback.json") || !LoadPlayback(Folder / PlaybackName))
            return false;
        AlgorithmView = Mode == TEXT("AlgorithmView");
    }
    Error = TEXT("Missing or incompatible minimap PNG");
    const TArray<TSharedPtr<FJsonValue>>* Maps = nullptr;
    if (Version == 2 && (!Session->TryGetArrayField(TEXT("maps"), Maps) ||
                         Maps->Num() != Maze.floors()))
        return false;
    for (int Floor = 0; Floor < Maze.floors(); ++Floor) {
        const FString Expected = Maze.floors() == 1 ? TEXT("map.png") :
                                   FString::Printf(TEXT("map-%d.png"), Floor);
        if (Version == 1) {
            if (!Session->TryGetStringField(TEXT("map"), MapName))
                return false;
        } else if (!(*Maps)[Floor]->TryGetString(MapName))
            return false;
        if (MapName != Expected)
            return false;
        auto* Texture = FImageUtils::ImportFileAsTexture2D(Folder / MapName);
        if (!Texture || Texture->GetSizeX() != 24 * Maze.cols() ||
            Texture->GetSizeY() != 24 * Maze.rows())
            return false;
        FloorMaps.Add(Texture);
    }
    for (int K = 0; K < 8; ++K)
        for (int S = 0; S < 2; ++S)
            Icons.Add(FImageUtils::ImportFileAsTexture2D(
                FPaths::ProjectContentDir() /
                FString::Printf(TEXT("UI/Icons/icon_%d_%d.png"), K, S)));
    Error.Empty();
    Ready = true;
    Restart();
    return true;
}
void AMazeDungeon::Notice(FString Message) {
    Notification = MoveTemp(Message);
    NoticeUntil = GetWorld()->GetTimeSeconds() + 2.2;
}
void AMazeDungeon::Restart() {
    State = StateTransition::initialState(Maze);
    Feedback.reset();
    FeedbackUntil = 0;
    Context.Empty();
    for (auto& V : Specials) {
        V.Open = 0;
        V.Mesh->SetRelativeTransform(V.Home);
        V.Mesh->SetVisibility(true);
    }
    UpdateLights(Center(State.pos));
    Steps = Cost = 0;
    Won = StateTransition::isGoal(Maze, State);
    Notice(TEXT("Find the exit"));
    RefreshMechanisms();
}
void AMazeDungeon::Commit(const mazelab::Move& Step) {
    check(State == Step.from);
    State = Step.after;
    UpdateLights(Center(State.pos));
    ++Steps;
    Cost += Step.cost;
    Won = StateTransition::isGoal(Maze, State);
    Feedback = feedbackForMove(Maze, Step);
    if (Feedback) {
        FeedbackUntil = GetWorld()->GetTimeSeconds() + 1.4;
        Notice(UTF8_TO_TCHAR(Feedback->text.c_str()));
    }
    if (Won)
        Notice(TEXT("MAZE COMPLETED"));
    RefreshMechanisms();
}
void AMazeDungeon::RefreshMechanisms() {
    for (auto& B : Blockers) {
        const auto& E = B.Key;
        bool Open = ((E.kind == SpecialKind::Door ? State.keysMask : State.switchesMask) &
                     (1u << E.id)) != 0;
        B.Value->SetCollisionEnabled(Open ? ECollisionEnabled::NoCollision
                                          : ECollisionEnabled::QueryAndPhysics);
    }
    for (auto& V : Specials) {
        const auto& E = V.Item;
        if (E.kind == SpecialKind::Key)
            V.Mesh->SetVisibility(!(State.keysMask & (1u << E.id)));
    }
}
