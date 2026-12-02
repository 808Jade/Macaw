/**
 * @file APlayerStart.cpp
 * @brief 플레이어 시작 지점 액터의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/APlayerStart.h"
#include "Core/Literals/UnitLiterals.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/Component/UCapsuleComponent.h"

#include <utility>

using namespace Core::Literals;

namespace Engine {

    /**
     * @brief 컴포넌트가 없는 시작 지점 액터를 구성합니다.
     */
    Engine::APlayerStart::APlayerStart() = default;

    /**
     * @brief 시작 지점 액터를 정리합니다.
     */
    Engine::APlayerStart::~APlayerStart() = default;

    /**
     * @brief 충돌하지 않는 시작 위치 표시용 기본 캡슐 컴포넌트를 추가합니다.
     */
    bool Engine::APlayerStart::InitializeDefaultComponents() {
        if (!GetComponents().empty()) {
            return false;
        }

        auto Capsule{CoreUObject::NewObject<Engine::UCapsuleComponent>()};
        Capsule->SetName("StartCapsule");
        // 시작 지점 표시용이므로 물리 충돌과 겹침 이벤트를 모두 끕니다.
        Capsule->SetCollisionPreset(PhysicsRuntime::ECollisionPreset::NoCollision);
        Capsule->SetGenerateOverlapEvents(false);
        Capsule->SetCapsuleSize(0.4_m, 0.9_m);
        Capsule->SetShapeColor(FVector4{0.2f, 0.85f, 0.45f, 1.0f});

        return AddComponent(std::move(Capsule));
    }

    /**
     * @brief 시작 위치와 크기를 표시하는 기본 캡슐 컴포넌트를 반환합니다.
     */
    Engine::UCapsuleComponent* Engine::APlayerStart::GetCapsuleComponent() const {
        return static_cast<Engine::UCapsuleComponent*>(FindDefaultComponent(Engine::UCapsuleComponent::StaticClass(), Core::FName{"StartCapsule"}));
    }

    /**
     * @brief 진입 지점을 구분하는 태그를 반환합니다.
     */
    const Core::FString& Engine::APlayerStart::GetPlayerStartTag() const {
        return mPlayerStartTag;
    }

    /**
     * @brief 진입 지점을 구분하는 태그를 설정합니다.
     */
    bool Engine::APlayerStart::SetPlayerStartTag(const Core::FString& Tag) {
        mPlayerStartTag = Tag;

        return true;
    }

}
