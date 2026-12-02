/**
 * @file FNavGeometryCollector.cpp
 * @brief 내비메시 입력 형상 수집의 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Engine/Navigation/FNavGeometryCollector.h"
#include "Asset/FMeshData.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/AActor.h"
#include "Engine/ANavMeshBoundsVolume.h"
#include "Engine/Component/UBoxComponent.h"
#include "Engine/Component/UNavModifierComponent.h"
#include "Engine/Component/ULandscapeComponent.h"
#include "Engine/Component/UStaticMeshComponent.h"
#include "Engine/ULevel.h"
#include "Engine/UWorld.h"

#include <utility>

namespace Engine {

    /**
     * @brief 영속 레벨의 고정된 충돌 스태틱 메시와 지형, 내비메시 영역, 내비 수정자를 모읍니다.
     */
    Engine::FNavGeometry Engine::FNavGeometryCollector::Collect(const Engine::UWorld& World) {
        Engine::FNavGeometry Geometry{};
        const Engine::ULevel* Level{World.GetPersistentLevel()};

        if (Level == nullptr) {
            return Geometry;
        }

        for (const auto& Actor : Level->GetActors()) {
            if (Actor == nullptr) {
                continue;
            }

            if (const auto* Volume{CoreUObject::Cast<Engine::ANavMeshBoundsVolume>(Actor.get())}) {
                if (const Engine::UBoxComponent* Box{Volume->GetBoxComponent()}) {
                    Geometry.mBounds.push_back(Box->GetWorldBounds());
                }
            }

            for (const auto& Component : Actor->GetComponents()) {
                if (const auto* Mesh{CoreUObject::Cast<Engine::UStaticMeshComponent>(Component.get())}) {
                    // 움직이는 물체를 굽으면 옮겨진 뒤에도 그 자리가 막히거나 걸을 수 있는 곳으로 남습니다.
                    if (Mesh->IsCollisionEnabled() && Mesh->GetCollisionEnabled() != PhysicsRuntime::ECollisionEnabled::NoCollision && !Mesh->GetBodyInstance().ShouldSimulatePhysics()) {
                        Append(Mesh->GetMeshData(), Mesh->GetWorldMatrix(), Geometry);
                    }
                } else if (const auto* Modifier{CoreUObject::Cast<Engine::UNavModifierComponent>(Component.get())}) {
                    Geometry.mModifiers.push_back(Modifier->GetBlockerBox());
                } else if (const auto* Landscape{CoreUObject::Cast<Engine::ULandscapeComponent>(Component.get())}) {
                    // 지형은 아직 충돌 형상이 없으므로 충돌 설정만 확인하고 렌더 메시를 씁니다.
                    if (Landscape->GetCollisionEnabled() != PhysicsRuntime::ECollisionEnabled::NoCollision) {
                        Append(Landscape->GetMeshData(), Landscape->GetWorldMatrix(), Geometry);
                    }
                }
            }
        }

        return Geometry;
    }

    /**
     * @brief 메시 하나를 월드 변환해 이어 붙입니다.
     */
    bool Engine::FNavGeometryCollector::Append(const Asset::FMeshData& MeshData, const FMatrix& WorldMatrix, Engine::FNavGeometry& Geometry) {
        const Core::TArray<FVector>& Positions{MeshData.GetPositions()};
        const Core::TArray<Uint32>& Indices{MeshData.GetIndices()};

        if (Positions.empty() || Indices.empty() || Indices.size() % 3 != 0) {
            return false;
        }

        for (Uint32 Index : Indices) {
            if (Index >= Positions.size()) {
                return false;
            }
        }

        const Uint32 Base{static_cast<Uint32>(Geometry.mPositions.size())};
        // 음수 스케일은 삼각형의 앞뒤를 뒤집으므로 두 인덱스를 맞바꿔 바깥 법선을 유지합니다.
        const bool Mirrored{WorldMatrix.Determinant() < 0.0f};

        for (const FVector& Position : Positions) {
            Geometry.mPositions.push_back(WorldMatrix.TransformPosition(Position));
        }

        for (std::size_t Triangle{}; Triangle < Indices.size(); Triangle += 3) {
            Uint32 Second{Indices[Triangle + 1]};
            Uint32 Third{Indices[Triangle + 2]};

            if (Mirrored) {
                std::swap(Second, Third);
            }

            Geometry.mIndices.insert(Geometry.mIndices.end(), {Base + Indices[Triangle], Base + Second, Base + Third});
        }

        return true;
    }

}
