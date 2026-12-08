#include "MazeDungeon.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include <set>

int32 UMazeOverlay::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull,
                                FSlateWindowElementList& Out, int32 Layer,
                                const FWidgetStyle& Style, bool Enabled) const {
    using namespace mazelab;
    using V = FVector2f;
    using C = FLinearColor;
    Layer = Super::NativePaint(Args, G, Cull, Out, Layer, Style, Enabled);
    if (!Dungeon)
        return Layer;
    V Size(G.GetLocalSize());
    C Gold(.91, .71, .34), Ivory(.95, .91, .79), Ink(.015, .022, .035, .94), Mint(.42, .82, .65);
    auto* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    auto Geo = [&](V P, V S) { return G.ToPaintGeometry(S, FSlateLayoutTransform(P)); };
    auto Box = [&](V P, V S, C Color) {
        FSlateDrawElement::MakeBox(Out, ++Layer, Geo(P, S), White, ESlateDrawEffect::None, Color);
    };
    auto Panel = [&](V P, V S) {
        Box(P, S, Gold * .65);
        Box(P + V(2, 2), S - V(4, 4), Ink);
        for (float X : {P.X, P.X + S.X - 4})
            for (float Y : {P.Y, P.Y + S.Y - 4})
                Box({X, Y}, {4, 4}, Gold);
    };
    static const auto Font = MakeShared<FCompositeFont>(
        NAME_None, FPaths::ProjectContentDir() / TEXT("UI/PixelifySans.ttf"), EFontHinting::Default,
        EFontLoadingPolicy::LazyLoad);
    auto Text = [&](V P, FString T, float H, C Color) {
        FSlateDrawElement::MakeText(Out, ++Layer, Geo(P, Size), T, FSlateFontInfo(Font, H),
                                    ESlateDrawEffect::None, Color);
    };
    auto Image = [&](V P, V S, UTexture2D* Texture, C Tint = C::White) {
        if (!Texture)
            return;
        FSlateBrush B;
        B.SetResourceObject(Texture);
        B.DrawAs = ESlateBrushDrawType::Image;
        FSlateDrawElement::MakeBox(Out, ++Layer, Geo(P, S), &B, ESlateDrawEffect::None, Tint);
    };
    auto Icon = [&](V P, float S, int Kind, bool On) {
        if (Dungeon->Icons.IsValidIndex(Kind * 2 + int(On)))
            Image(P, {S, S}, Dungeon->Icons[Kind * 2 + int(On)]);
    };
    Panel({22, 22}, {218, 56});
    Text({38, 28}, TEXT("MAZELAB"), 28, Gold);
    if (!Dungeon->Ready || !Explorer) {
        Text({25, 110}, Dungeon->Error + TEXT("  /  Esc to close"), 17, Ivory);
        return Layer;
    }
    if (Dungeon->AlgorithmView) {
        Panel({22, 88}, {360, 232});
        FString Algorithm = Dungeon->Algorithm;
        if (Algorithm == TEXT("BfsIterative")) Algorithm = TEXT("BFS (Iterative)");
        else if (Algorithm == TEXT("BfsRecursive")) Algorithm = TEXT("BFS (Recursive)");
        else if (Algorithm == TEXT("DfsIterative")) Algorithm = TEXT("DFS (Iterative)");
        else if (Algorithm == TEXT("DfsRecursive")) Algorithm = TEXT("DFS (Recursive)");
        else if (Algorithm == TEXT("AStar")) Algorithm = TEXT("A*");
        const bool Solved = Dungeon->SearchStatus == TEXT("Success");
        Text({38, 102}, Algorithm, 23, Gold);
        Text({38, 138}, FString::Printf(TEXT("Visited states  %lld  |  %.2f ms"),
             Dungeon->SearchVisited, Dungeon->SearchMs), 16, Ivory);
        Text({38, 166}, Solved
                 ? FString::Printf(TEXT("Steps  %lld   Total Cost  %lld"),
                                   Dungeon->SearchSteps, Dungeon->SearchCost)
                 : FString(TEXT("Steps  —   Total Cost  —")), 16, Ivory);
        Text({38, 194}, FString::Printf(TEXT("%s   %d / %d"),
             Dungeon->Playing ? TEXT("Playing") : TEXT("Paused"),
             Dungeon->TraceCursor, Dungeon->Trace.Num()), 16, Mint);
        if (Dungeon->CurrentSearchState) {
            const auto& State = *Dungeon->CurrentSearchState;
            Text({38, 222}, FString::Printf(TEXT("Floor %d  (%d,%d)    Keys %X / Switches %X"),
                 State.pos.floor + 1, State.pos.row, State.pos.col,
                 State.keysMask, State.switchesMask), 13, Ivory);
        }
        Text({38, 246}, Dungeon->TraceTruncated ? TEXT("Search trace truncated") :
             TEXT("Search trace complete"), 15, Gold);
        if (!Solved) {
            FString Status = Dungeon->SearchStatus;
            if (Status == TEXT("NoPath")) Status = TEXT("No Path");
            else if (Status == TEXT("InvalidInput")) Status = TEXT("Invalid Input");
            else if (Status == TEXT("InternalError")) Status = TEXT("Internal Error");
            else if (Status == TEXT("ResourceLimit")) {
                Status = TEXT("Resource Limit");
                if (Dungeon->SearchMessage.Contains(TEXT("maxRecursionDepth"))) Status = TEXT("Recursion Limit");
                else if (Dungeon->SearchMessage.Contains(TEXT("timeout"))) Status = TEXT("Timed Out");
            }
            Text({38, 276}, Status, 16, C(1, .46, .36));
        }
        Panel({22, Size.Y - 142}, {540, 120});
        Text({36, Size.Y - 132}, TEXT("SPACE Play / Pause     R Restart     RIGHT Step Forward"), 15, Ivory);
        Text({36, Size.Y - 106},
             FString::Printf(TEXT("[ / ] Playback Speed %.2fx     H %s Final Path"),
                             Dungeon->PlaybackSpeed, Dungeon->ShowSolution ? TEXT("Hide") : TEXT("Show")),
             15, Ivory);
        Text({36, Size.Y - 80}, TEXT("Mouse Orbit / Tilt     Wheel Zoom     Esc Return"), 15, Ivory);
        const TCHAR* Labels[] = {TEXT("Unvisited"), TEXT("Frontier"), TEXT("Visited"), TEXT("Backtrack"),
                                 TEXT("Current"), TEXT("Final Path"), TEXT("Stair"), TEXT("Portal")};
        const TCHAR* Colors[] = {TEXT("25303D"), TEXT("3474BD"), TEXT("266A5A"), TEXT("C75F42"),
                                 TEXT("EABD37"), TEXT("4BE159"), TEXT("D88A22"), TEXT("8C58CA")};
        const float X = Size.X - 184;
        Panel({X, 24}, {158, 217});
        for (int I = 0; I < UE_ARRAY_COUNT(Labels); ++I) {
            const float Y = 37 + I * 24;
            Box({X + 12, Y + 2}, {13, 13}, C(FColor::FromHex(Colors[I])));
            Text({X + 35, Y}, Labels[I], 14, Ivory);
        }
        return Layer;
    }
    const auto& Maze = Dungeon->Maze;
    const auto& S = Dungeon->State;
    const double Now = GetWorld()->GetTimeSeconds();
    const bool Flash = Now < Dungeon->FeedbackUntil && Dungeon->Feedback.has_value();
    const float MapSize = FMath::Min(Size.X * .29f, Size.Y * .37f);
    const float Unit = MapSize / FMath::Max(Maze.rows(), Maze.cols());
    const bool Multi = Maze.floors() > 1;
    const V Extent(Unit * Maze.cols(), Unit * Maze.rows()),
            Origin(Size.X - 34 - Extent.X, Multi ? 66 : 34);
    if (Multi)
        Text({Origin.X, 24}, FString::Printf(TEXT("Floor %d / %d"), S.pos.floor + 1, Maze.floors()),
             18, Gold);
    Panel(Origin - V(10, 10), Extent + V(20, 20));
    Image(Origin, Extent, Dungeon->FloorMaps[S.pos.floor]);
    auto Point = [&](Position P) { return Origin + V(P.col + .5f, P.row + .5f) * Unit; };
    if (Dungeon->ShowSolution) {
        for (const auto& Step : Dungeon->ReferencePath) {
            if (Step.from.pos.floor == S.pos.floor && Step.entered.floor == S.pos.floor) {
                TArray<V> Line{Point(Step.from.pos), Point(Step.entered)};
                FSlateDrawElement::MakeLines(Out, ++Layer, G.ToPaintGeometry(), Line,
                                             ESlateDrawEffect::None, Mint, true, 2.f);
            }
            if (Step.teleported)
                for (const auto P : {Step.entered, Step.after.pos})
                    if (P.floor == S.pos.floor)
                        Box(Point(P) - V(6, 6), {12, 12}, C(.76, .51, .96));
        }
        Text({Origin.X, Origin.Y + Extent.Y + 16},
             Maze.specials().empty() ? TEXT("Unique Solution") : TEXT("Reference Solution"), 14, Mint);
    }
    for (const auto& Stair : Maze.stairs())
        for (const auto P : {Stair.lower, Stair.upper})
            if (P.floor == S.pos.floor) {
                const auto Target = P == Stair.lower ? Stair.upper : Stair.lower;
                const auto At = Point(P);
                Box(At - V(5, 5), {10, 10}, Gold);
                Text(At + V(4, -12), FString::Printf(TEXT("%s%d"),
                     Target.floor > P.floor ? TEXT("+") : TEXT("-"), Target.floor + 1), 11, Gold);
            }
    auto Mark = [&](Position P, int Kind, bool On, int Id, bool Highlight) {
        if (P.floor != S.pos.floor)
            return;
        const V Center = Origin + V(P.col + .5f, P.row + .5f) * Unit;
        const float W = FMath::Clamp(Unit * .95f, 9.f, 22.f);
        Box(Center - V(W * .5f + 1, W * .5f + 1), {W + 2, W + 2}, C(.018, .028, .046, .96));
        if (Highlight) {
            const float Pulse = .40f + .45f * FMath::Abs(FMath::Sin(Now * 9));
            Box(Center - V(W * .5f + 3, W * .5f + 3), {W + 6, W + 6}, C(1, .78, .35, Pulse));
        }
        Icon(Center - V(W * .5f, W * .5f), W, Kind, On);
        if (Id >= 0 && Unit > 15)
            Text(Center + V(W * .25f, -W * .65f), FString::FromInt(Id + 1), 9, Gold);
    };
    Mark(Maze.start, 6, false, -1, false);
    Mark(Maze.goal, 7, Dungeon->Won, -1, Dungeon->Won);
    std::set<int> Kinds{6, 7};
    for (const auto& E : Dungeon->Items) {
        int K = int(E.kind);
        Kinds.insert(K);
        const auto Bit = E.kind == SpecialKind::Trap ? 0u : 1u << E.id;
        bool On = (E.kind == SpecialKind::Key || E.kind == SpecialKind::Door ? S.keysMask
                                                                             : S.switchesMask) &
                  Bit;
        if (E.kind == SpecialKind::Key && On)
            continue;
        bool Highlight = false;
        if (Flash) {
            const auto& F = *Dungeon->Feedback;
            Highlight = E.at == F.entered || E.at == F.after;
            for (auto P : F.related)
                Highlight |= E.at == P;
        }
        Mark(E.at, K, On, E.kind == SpecialKind::Trap ? -1 : E.id, Highlight);
    }
    // Player is drawn last, above every wall line and mechanism.
    const FVector Loc = Explorer->GetActorLocation(), Fwd = Explorer->GetActorForwardVector();
    const V P = Origin + V(Loc.X, Loc.Y) * (Unit / Dungeon->CellSize), F(Fwd.X, Fwd.Y),
            R(-F.Y, F.X);
    TArray<V> Arrow{P + F * 9, P - F * 6 + R * 5, P - F * 3, P - F * 6 - R * 5, P + F * 9};
    for (int I = 0; I < 2; ++I)
        FSlateDrawElement::MakeLines(Out, ++Layer, G.ToPaintGeometry(), Arrow,
                                     ESlateDrawEffect::None, I ? Gold : C::Black, true,
                                     I ? 2.5f : 5.f);
    // Only the types present in this map are listed.
    static const TCHAR* Names[] = {TEXT("Key"),    TEXT("Door"), TEXT("Portal"), TEXT("Trap"),
                                   TEXT("Switch"), TEXT("Gate"), TEXT("Start"),  TEXT("Exit")};
    const float LegendWidth = FMath::Max(Extent.X + 20, 230.f);
    V L(Size.X - 24 - LegendWidth, Origin.Y + Extent.Y + (Dungeon->ShowSolution ? 43 : 18));
    Panel(L, {LegendWidth, 26.f * FMath::CeilToInt(Kinds.size() / 2.f) + 15});
    int Index = 0;
    for (int Kind : Kinds) {
        V At = L + V(9 + (Index % 2) * (LegendWidth * .5f), 8 + (Index / 2) * 26);
        Icon(At, 21, Kind, false);
        Text(At + V(25, 1), Names[Kind], 13, Ivory);
        ++Index;
    }
    const float Bottom = Size.Y - 112;
    Panel({22, Bottom}, {365, 90});
    Text({38, Bottom + 10},
         FString::Printf(TEXT("STEPS  %lld     COST  %lld"), Dungeon->Steps, Dungeon->Cost), 18,
         Ivory);
    Text({38, Bottom + 49}, TEXT("KEYS"), 13, Gold);
    int N = 0;
    for (int I = 0; I < 4; ++I)
        if (S.keysMask & (1u << I)) {
            Icon({93.f + N * 31, Bottom + 44}, 25, 0, false);
            Text({110.f + N * 31, Bottom + 55}, FString::FromInt(I + 1), 10, Gold);
            ++N;
        }
    if (!N)
        Text({94, Bottom + 49}, TEXT("-"), 14, Ivory);
    FString Switches;
    for (int I = 0; I < 4; ++I)
        if (S.switchesMask & (1u << I))
            Switches += FString::FromInt(I + 1) + TEXT(" ");
    Text({220, Bottom + 49}, TEXT("SWITCH ") + (Switches.IsEmpty() ? TEXT("-") : Switches), 13,
         Mint);
    Text({Size.X - 322, Size.Y - 63}, TEXT("WASD Move  /  Mouse Look"), 13, Ivory);
    Text({Size.X - 322, Size.Y - 39}, TEXT("R Restart  /  Esc Return"), 13, Ivory);
    if (!Dungeon->ReferencePath.empty())
        Text({Size.X - 322, Size.Y - 86}, Dungeon->ShowSolution ? TEXT("H Hide Solution") :
             TEXT("H Show Solution"), 13, Ivory);
    else if (!Dungeon->SearchStatus.IsEmpty() && Dungeon->SearchStatus != TEXT("Success"))
        Text({Size.X - 322, Size.Y - 86}, TEXT("Reference search: ") + Dungeon->SearchStatus, 13, Gold);
    if (Dungeon->Won) {
        V At(Size.X * .5f - 215, Size.Y * .5f - 135);
        Panel(At, {430, 270});
        Text(At + V(30, 22), TEXT("MAZE COMPLETED"), 26, Gold);
        Text(At + V(32, 83), FString::Printf(TEXT("Total Steps   %lld"), Dungeon->Steps), 20,
             Ivory);
        Text(At + V(32, 119), FString::Printf(TEXT("Total Cost    %lld"), Dungeon->Cost), 20,
             Ivory);
        Text(At + V(32, 155), FString::Printf(TEXT("Keys Collected    %d"), N), 18, Mint);
        Text(At + V(32, 214), TEXT("R Restart   /   Esc Return"), 17, Gold);
    } else {
        auto Toast = [&](const FString& Message, float Y, C Color) {
            if (Message.IsEmpty())
                return;
            float Width = FMath::Min(Size.X - 50.f, FMath::Max(340.f, Message.Len() * 9.f + 36));
            V At((Size.X - Width) * .5f, Y);
            Panel(At, {Width, 51});
            Text(At + V(16, 13), Message, 16, Color);
        };
        Toast(Dungeon->Context, Size.Y - 185, Ivory);
        if (Now < Dungeon->NoticeUntil)
            Toast(Dungeon->Notification, Size.Y - (Dungeon->Context.IsEmpty() ? 185 : 244), Gold);
    }
    return Layer;
}
