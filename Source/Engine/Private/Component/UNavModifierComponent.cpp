/**
 * @file UNavModifierComponent.cpp
 * @brief 내비메시를 막는 영역 컴포넌트의 구현입니다.
 * @ingroup Engine
 */

#include "Engine/Component/UNavModifierComponent.h"
#include "Engine/UWorld.h"

namespace Engine {

    /**
     * @brief 충돌과 겹침 감지를 끈 상자로 구성합니다.
     */
    Engine::UNavModifierComponent::UNavModifierComponent() {
        // 영역을 표시할 뿐이므로 상자 컴포넌트의 기본인 겹침 감지도 끕니다.
        SetCollisionPreset(PhysicsRuntime::ECollisionPreset::NoCollision);
        SetGenerateOverlapEvents(false);
    }

    /**
     * @brief 월드의 내비 수정자 목록에서 빠진 뒤 등록을 해제합니다.
     */
    void Engine::UNavModifierComponent::UnregisterComponent() {
        if (Engine::UWorld* World{GetWorld()}) {
            World->UnregisterNavModifier(this);
        }

        Super::UnregisterComponent();
    }

    /**
     * @brief 월드에서 본 상자의 중심, 로컬 축별 반길이, 회전을 반환합니다.
     */
    Engine::FNavBlockerBox Engine::UNavModifierComponent::GetBlockerBox() const {
        return Engine::FNavBlockerBox{GetTransform().mLocation, GetScaledBoxExtent(), GetTransform().mRotation};
    }

    /**
     * @brief 월드의 내비 수정자 목록에 등록합니다.
     */
    void Engine::UNavModifierComponent::OnRegister() {
        // 부모의 OnRegister는 비어 있고 접근할 수 없으므로 호출하지 않습니다.
        if (Engine::UWorld* World{GetWorld()}) {
            World->RegisterNavModifier(this);
        }
    }

}
