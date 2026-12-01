/**
 * @file ANavMeshBoundsVolume.cpp
 * @brief 내비메시 영역 액터의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/ANavMeshBoundsVolume.h"
#include "Core/Literals/UnitLiterals.h"
#include "Engine/Component/UBoxComponent.h"
#include "CoreUObject/Reflection/NewObject.h"

#include <utility>

using namespace Core::Literals;

namespace Engine {

    namespace {

        /**
         * @brief 새로 놓은 볼륨의 수평 반길이입니다.
         */
        constexpr float DefaultHalfWidth{(10.0_m).GetBase()};

        /**
         * @brief 새로 놓은 볼륨의 수직 반길이입니다.
         */
        constexpr float DefaultHalfHeight{(5.0_m).GetBase()};

    }

    /**
     * @brief 컴포넌트가 없는 볼륨 액터를 구성합니다.
     */
    Engine::ANavMeshBoundsVolume::ANavMeshBoundsVolume() = default;

    /**
     * @brief 볼륨 액터를 정리합니다.
     */
    Engine::ANavMeshBoundsVolume::~ANavMeshBoundsVolume() = default;

    /**
     * @brief 충돌하지 않는 기본 상자 컴포넌트를 추가합니다.
     */
    bool Engine::ANavMeshBoundsVolume::InitializeDefaultComponents() {
        if (!GetComponents().empty()) {
            return false;
        }

        auto Component{CoreUObject::NewObject<Engine::UBoxComponent>()};
        Component->SetName("BoundsComponent");
        // 영역을 표시할 뿐이므로 상자 컴포넌트의 기본인 겹침 감지도 끕니다.
        Component->SetCollisionPreset(PhysicsRuntime::ECollisionPreset::NoCollision);
        Component->SetGenerateOverlapEvents(false);
        Component->SetBoxExtent(FVector{DefaultHalfWidth, DefaultHalfWidth, DefaultHalfHeight});

        return AddComponent(std::move(Component));
    }

    /**
     * @brief 영역을 정하는 기본 상자 컴포넌트를 반환합니다.
     */
    Engine::UBoxComponent* Engine::ANavMeshBoundsVolume::GetBoxComponent() const {
        return static_cast<Engine::UBoxComponent*>(FindDefaultComponent(Engine::UBoxComponent::StaticClass(), Core::FName{"BoundsComponent"}));
    }

}
