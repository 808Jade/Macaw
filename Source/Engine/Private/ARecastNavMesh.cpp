/**
 * @file ARecastNavMesh.cpp
 * @brief 내비메시 보관 액터의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/ARecastNavMesh.h"
#include "Core/Archive.h"
#include "Engine/Component/USceneComponent.h"
#include "CoreUObject/Reflection/NewObject.h"

#include <utility>

namespace Engine {

    /**
     * @brief 빈 내비메시 액터를 구성합니다.
     */
    Engine::ARecastNavMesh::ARecastNavMesh() = default;

    /**
     * @brief 소유한 내비메시와 함께 액터를 정리합니다.
     */
    Engine::ARecastNavMesh::~ARecastNavMesh() = default;

    /**
     * @brief 루트 컴포넌트를 추가합니다.
     */
    bool Engine::ARecastNavMesh::InitializeDefaultComponents() {
        if (!GetComponents().empty()) {
            return false;
        }

        auto Root{CoreUObject::NewObject<Engine::USceneComponent>()};
        Root->SetName("Root");

        return AddComponent(std::move(Root));
    }

    /**
     * @brief 액터 속성과 내비메시 데이터를 저장하거나 불러옵니다.
     */
    void Engine::ARecastNavMesh::Serialize(Core::FArchive& Archive) {
        Super::Serialize(Archive);

        // 빌드하지 않은 액터와 이전 씬에는 데이터가 없습니다.
        const bool HasData{Archive.IsLoading() ? Archive.HasField("NavData") : mNavMesh.IsValid()};

        if (HasData && Archive.BeginObject("NavData")) {
            mNavMesh.Serialize(Archive);
            Archive.EndObject();
        }
    }

    /**
     * @brief 소유한 내비메시를 반환합니다.
     */
    const Engine::FNavMesh& Engine::ARecastNavMesh::GetNavMesh() const {
        return mNavMesh;
    }

    /**
     * @brief 내비메시를 교체합니다.
     */
    void Engine::ARecastNavMesh::SetNavMesh(Engine::FNavMesh NavMesh) {
        mNavMesh = std::move(NavMesh);
    }

}
