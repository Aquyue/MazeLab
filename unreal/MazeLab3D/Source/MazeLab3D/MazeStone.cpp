#include "MazeDungeon.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

namespace {
// A single chamfered, flat-shaded block is shared by every stone instance.
UStaticMesh* MakeStone(UObject* Owner) {
    FMeshDescription Desc;
    FStaticMeshAttributes A(Desc);
    A.Register();
    auto UV = A.GetVertexInstanceUVs();
    UV.SetNumChannels(1);
    auto Group = Desc.CreatePolygonGroup();
    A.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Stone");
    auto Face = [&](TArray<FVector3f> Points, FVector3f N) {
        N.Normalize();
        if (FVector3f::DotProduct(
                FVector3f::CrossProduct(Points[1] - Points[0], Points[2] - Points[0]), N) > 0)
            Swap(Points[0], Points[2]);
        const auto T = (Points[1] - Points[0]).GetSafeNormal();
        TArray<FVertexInstanceID> Ids;
        for (auto P : Points) {
            auto Vertex = Desc.CreateVertex();
            A.GetVertexPositions()[Vertex] = P;
            auto Id = Desc.CreateVertexInstance(Vertex);
            Ids.Add(Id);
            A.GetVertexInstanceNormals()[Id] = N;
            A.GetVertexInstanceTangents()[Id] = T;
            A.GetVertexInstanceBinormalSigns()[Id] = 1;
            UV.Set(Id, 0, FVector2f(P.Dot(T), P.Dot(FVector3f::CrossProduct(T, N))) * .01f);
        }
        for (int I = 2; I < Ids.Num(); ++I)
            Desc.CreateTriangle(Group, {Ids[0], Ids[I - 1], Ids[I]});
    };
    const FVector3f Axis[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (int I = 0; I < 3; ++I)
        for (float Sign : {-1.f, 1.f}) {
            auto N = Axis[I] * Sign, U = Axis[(I + 1) % 3], V = Axis[(I + 2) % 3];
            auto C = N * 50;
            Face({C - U * 46 - V * 46, C + U * 46 - V * 46, C + U * 46 + V * 46,
                  C - U * 46 + V * 46},
                 N);
            for (float Side : {-1.f, 1.f}) {
                auto B = U * Side, E = N * 50 + B * 46, F = N * 46 + B * 50;
                Face({E - V * 46, E + V * 46, F + V * 46, F - V * 46}, N + B);
            }
        }
    for (float X : {-1.f, 1.f})
        for (float Y : {-1.f, 1.f})
            for (float Z : {-1.f, 1.f})
                Face({{50 * X, 46 * Y, 46 * Z}, {46 * X, 50 * Y, 46 * Z}, {46 * X, 46 * Y, 50 * Z}},
                     {X, Y, Z});
    auto* Mesh = NewObject<UStaticMesh>(Owner);
    Mesh->GetStaticMaterials().Add(
        FStaticMaterial(UMaterial::GetDefaultMaterial(MD_Surface), TEXT("Stone")));
    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bFastBuild = true;
    Params.bBuildSimpleCollision = false;
    Params.bCommitMeshDescription = false;
    if (Mesh->BuildFromMeshDescriptions({&Desc}, Params))
        return Mesh;
    return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
}
void Tint(UStaticMeshComponent* Mesh, const TCHAR* Hex) {
    auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MazeLab/M_Masonry.M_Masonry"));
    if (!Base)
        Base = LoadObject<UMaterialInterface>(
            nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    auto* Mat = UMaterialInstanceDynamic::Create(Base, Mesh);
    const bool Glow = Hex[0] == '*';
    auto Color = FLinearColor::FromSRGBColor(FColor::FromHex(Glow ? Hex + 1 : Hex));
    Mat->SetVectorParameterValue(TEXT("Color"), Color);
    Mat->SetVectorParameterValue(TEXT("Glow"), Color * (Glow ? 2.25f : .22f));
    Mesh->SetMaterial(0, Mat);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCastShadow(false);
}
} // namespace
UInstancedStaticMeshComponent* AMazeDungeon::Batch(const TCHAR* Material) {
    if (!StoneMesh)
        StoneMesh = MakeStone(this);
    auto* B = NewObject<UInstancedStaticMeshComponent>(this);
    B->SetupAttachment(RootComponent);
    B->SetStaticMesh(StoneMesh);
    B->SetCullDistances(3000, 5200);
    Tint(B, Material);
    Instances.Add(B);
    return B;
}
void AMazeDungeon::Add(UInstancedStaticMeshComponent* B, const FVector& P, const FVector& Size,
                       const FRotator& R) {
    B->AddInstance(FTransform(R, P, Size / 100.0));
}
UStaticMeshComponent* AMazeDungeon::Object(const FVector& P, const FVector& Size,
                                           const TCHAR* Material, const TCHAR* Shape) {
    auto* Mesh = NewObject<UStaticMeshComponent>(this);
    Mesh->SetupAttachment(RootComponent);
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(
        nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
    Mesh->SetRelativeLocation(P);
    Mesh->SetRelativeScale3D(Size / 100.0);
    Tint(Mesh, Material);
    Mesh->RegisterComponent();
    Objects.Add(Mesh);
    return Mesh;
}
