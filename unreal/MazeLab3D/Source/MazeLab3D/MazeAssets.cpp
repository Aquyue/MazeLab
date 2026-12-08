#include "MazeDungeon.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"

UStaticMeshComponent* AMazeDungeon::Module(FString Name, FVector Position, FVector Size,
                                           FRotator Rotation, bool Instanced) {
    FString Path = TEXT("/Game/Dungeon/Meshes/") + Name + TEXT(".") + Name;
    const TSharedPtr<FJsonObject>* Entry = nullptr;
    if (Profile && Profile->TryGetObjectField(Name, Entry)) {
        FString Override;
        if ((*Entry)->TryGetStringField(TEXT("mesh"), Override))
            Path = Override;
    }
    auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
    if (!Mesh) {
        UE_LOG(LogTemp, Error, TEXT("Missing dungeon module %s"), *Path);
        return nullptr;
    }
    FBox B = Mesh->GetBoundingBox();
    FVector Scale = Size / B.GetSize().ComponentMax(FVector(.001));
    FTransform Transform(Rotation, Position - Rotation.RotateVector(B.GetCenter() * Scale), Scale);
    if (Instanced) {
        auto*& Batch = ModuleBatches.FindOrAdd(Name);
        if (!Batch) {
            Batch = NewObject<UInstancedStaticMeshComponent>(this);
            Batch->SetupAttachment(RootComponent);
            Batch->SetStaticMesh(Mesh);
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetCastShadow(true);
            Batch->SetCullDistances(6500, 8500);
            Batch->RegisterComponent();
        }
        Batch->AddInstance(Transform);
        return Batch;
    }
    auto* C = NewObject<UStaticMeshComponent>(this);
    C->SetupAttachment(RootComponent);
    C->SetStaticMesh(Mesh);
    C->SetWorldTransform(Transform);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->RegisterComponent();
    Objects.Add(C);
    return C;
}
