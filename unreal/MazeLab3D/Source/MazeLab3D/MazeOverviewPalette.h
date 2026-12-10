#pragma once
#include "CoreMinimal.h"

namespace MazeOverviewPalette {
struct Entry {
    const TCHAR* Label;
    const TCHAR* Material;
    // SDR color after world rendering. Slate draws the legend after the scene tonemapper.
    const TCHAR* Swatch;
};
inline constexpr Entry Unvisited{TEXT("Unvisited"), TEXT("*25303D"), TEXT("3E5875")};
inline constexpr Entry Frontier{TEXT("Frontier"), TEXT("*3474BD"), TEXT("87DAF2")};
inline constexpr Entry Visited{TEXT("Visited"), TEXT("*266A5A"), TEXT("6FCFBD")};
inline constexpr Entry Backtrack{TEXT("Backtrack"), TEXT("*C75F42"), TEXT("FFC99F")};
inline constexpr Entry Current{TEXT("Current"), TEXT("*EABD37"), TEXT("FEF7AA")};
inline constexpr Entry FinalPath{TEXT("Final Path"), TEXT("*4BE159"), TEXT("CAFDCB")};
inline constexpr Entry Stair{TEXT("Stair"), TEXT("*D88A22"), TEXT("FFE762")};
inline constexpr Entry Portal{TEXT("Portal"), TEXT("*8C58CA"), TEXT("E3C2F4")};
inline constexpr Entry Legend[] = {Unvisited, Frontier, Visited, Backtrack,
                                   Current, FinalPath, Stair, Portal};
}
