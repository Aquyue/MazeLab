#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "Blueprint/UserWidget.h"
#include "common/Maze.h"
#include "search/StateTransition.h"
#include "gui/MechanismFeedback.h"
#include "MazeDungeon.generated.h"
class UInstancedStaticMeshComponent;
class UCapsuleComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UTexture2D;
class FJsonObject;
struct FMazeItemVisual {
    mazelab::SpecialElement Item;
    UStaticMeshComponent* Mesh = nullptr;
    FTransform Home;
    float Open = 0;
    bool Moving = true;
};
enum class EMazeTraceKind : uint8 { Discover, Parent, Expand, Backtrack };
struct FMazeTraceEvent {
    mazelab::SearchState State;
    int64 StateId = 0;
    int64 ParentId = -1;
    EMazeTraceKind Kind = EMazeTraceKind::Discover;
};
struct FMazeTraceCell {
    int Frontier = 0, Visited = 0, Backtracked = 0;
};
UCLASS()
class MAZELAB3D_API AMazeDungeon : public AActor {
    GENERATED_BODY()
  public:
    AMazeDungeon();
    bool LoadSession(const FString& File);
    void BuildDungeon();
    void BuildItems();
    UStaticMeshComponent* Module(FString Name, FVector Position, FVector Size,
                                 FRotator Rotation = FRotator::ZeroRotator, bool Instanced = true);
    virtual void Tick(float Delta) override;
    void UpdateContext(const FVector& Eye, const FVector& Forward);
    bool Visible(mazelab::Position Target, FVector Eye) const;
    FString Context;
    std::optional<mazelab::MechanismFeedback> Feedback;
    double FeedbackUntil = 0;
    UPROPERTY() TMap<FString, UInstancedStaticMeshComponent*> ModuleBatches;
    TSharedPtr<FJsonObject> Profile;
    TArray<TPair<UStaticMeshComponent*, FTransform>> Flames;
    TArray<TPair<UStaticMeshComponent*, FVector>> PortalSparks;
    UPROPERTY() TArray<UTexture2D*> Icons;
    void UpdateLights(FVector Eye);
    TArray<FVector> TorchPositions;
    UPROPERTY() TArray<class UPointLightComponent*> TorchLights;
    void Restart();
    void Commit(const mazelab::Move& Step);
    void Notice(FString Message);
    UPROPERTY() UStaticMesh* StoneMesh = nullptr;
    void RefreshMechanisms();
    FVector Center(mazelab::Position P) const;
    mazelab::Position Cell(const FVector& P) const;
    double FloorSpacing() const;
    FVector Ground(mazelab::Position P) const { return Center(P) - FVector(0, 0, 88); }
    FVector StairPoint(const mazelab::StairConnection&, double Alpha) const;
    bool LoadPlayback(const FString& File);
    void BuildOverview();
    void BuildSolution();
    void ToggleSolution();
    void ResetPlayback();
    void StepPlayback();
    void TickPlayback(float Delta);
    bool AlgorithmView = false, ShowSolution = false, TraceTruncated = false;
    bool Playing = false;
    FString Algorithm, SearchStatus, SearchMessage;
    int64 SearchSteps = 0, SearchCost = 0, SearchVisited = 0;
    double SearchMs = 0, PlaybackSpeed = 1, PlaybackCredit = 0;
    int TraceCursor = 0;
    TArray<FMazeTraceEvent> Trace;
    std::optional<mazelab::SearchState> CurrentSearchState;
    std::vector<mazelab::Move> ReferencePath;
    FString Notification = TEXT("Find the exit");
    FString SessionFile, Error;
    double NoticeUntil = 0;
    float CellSize = 400, WallHeight = 340;
    mazelab::Maze Maze{1, 1};
    mazelab::SearchState State;
    int64 Steps = 0, Cost = 0;
    bool Ready = false, Won = false;
    TSharedPtr<FJsonObject> Session;
    UPROPERTY() TArray<UTexture2D*> FloorMaps;
    UPROPERTY() TArray<UInstancedStaticMeshComponent*> Instances;
    UPROPERTY() TArray<UStaticMeshComponent*> Objects;
    TArray<FMazeItemVisual> Specials;
    std::vector<mazelab::SpecialElement> Items;
    TArray<TPair<mazelab::SpecialElement, class UBoxComponent*>> Blockers;

  private:
    TMap<int64, FMazeTraceEvent> ActiveStates;
    TArray<FMazeTraceCell> TraceCells;
    TSet<int32> DirtyTraceCells;
    int CurrentTraceCell = INDEX_NONE;
    UPROPERTY() TArray<UInstancedStaticMeshComponent*> TraceTiles;
    UPROPERTY() TArray<UInstancedStaticMeshComponent*> SolutionMeshes;
    UPROPERTY() UInstancedStaticMeshComponent* TraceLink = nullptr;
    friend class AMazeDungeonGameMode;
    std::optional<mazelab::Move> CurrentSearchMove;
    bool TraceLinkDirty = false;
    void UpdateTraceTiles();
    void Segment(UInstancedStaticMeshComponent* Batch, FVector From, FVector To, double Width);
    UInstancedStaticMeshComponent* Batch(const TCHAR* Material);
    UStaticMeshComponent* Object(const FVector& P, const FVector& Scale, const TCHAR* Material,
                                 const TCHAR* Shape = TEXT("Cube"));
    void Add(UInstancedStaticMeshComponent* B, const FVector& P, const FVector& Scale,
             const FRotator& R = FRotator::ZeroRotator);
};
UCLASS()
class MAZELAB3D_API AMazeExplorer : public APawn {
    GENERATED_BODY()
  public:
    AMazeExplorer();
    virtual void Tick(float Delta) override;
    virtual void SetupPlayerInputComponent(UInputComponent*) override;
    bool MoveAxis(float Distance, bool XAxis);
    bool WalkTest(mazelab::Direction Direction);
    void ResetRun();
    void SetupOrbit();
    UPROPERTY() UCapsuleComponent* Capsule;
    UPROPERTY() UCameraComponent* Camera;
    UPROPERTY() AMazeDungeon* Dungeon = nullptr;
    void ExitGame();
    void LookX(float Value);
    void LookY(float Value);
    float Pitch = 0;
    bool OnStair() const { return ActiveStair.has_value(); }
  private:
    friend class AMazeDungeonGameMode;
    bool AdvanceStair(FVector Travel);
    std::optional<mazelab::Move> ActiveStair;
    FVector StairStart;
    double StairProgress = 0;
    FVector OrbitTarget;
    double OrbitYaw = 35, OrbitPitch = -39, OrbitDistance = 4000, OrbitExtent = 4000;
    void ApplyOrbit();
    void Zoom(float Value);
    void TogglePlayback();
    void Slower();
    void Faster();
    void StepPlayback();
    void ToggleSolution();
};
UCLASS()
class MAZELAB3D_API UMazeOverlay : public UUserWidget {
    GENERATED_BODY()
  public:
    UPROPERTY() AMazeDungeon* Dungeon = nullptr;
    UPROPERTY() AMazeExplorer* Explorer = nullptr;
    virtual int32 NativePaint(const FPaintArgs&, const FGeometry&, const FSlateRect&,
                              FSlateWindowElementList&, int32, const FWidgetStyle&,
                              bool) const override;
};
UCLASS()
class MAZELAB3D_API AMazeDungeonGameMode : public AGameModeBase {
    GENERATED_BODY()
  public:
    AMazeDungeonGameMode();
    virtual void BeginPlay() override;
    void SmokeTest();
    UPROPERTY() AMazeDungeon* Dungeon = nullptr;
    UPROPERTY() AMazeExplorer* Explorer = nullptr;
    UPROPERTY() UMazeOverlay* Overlay = nullptr;
};
