/**
 * @file UNavModifierComponent.h
 * @brief 내비메시에서 걸을 수 없게 막을 영역을 정하는 상자 컴포넌트입니다.
 * @ingroup Engine
 */

#pragma once

#include "Engine/Component/UBoxComponent.h"
#include "Engine/Navigation/FNavGeometry.h"
#include "UNavModifierComponent.generated.h"

namespace Engine {

    /**
     * @brief 상자와 겹치는 바닥을 내비메시에서 막는 컴포넌트입니다.
     * @details 구울 때는 영역을 막은 채로 만들고, 실행 중에 움직이거나 생기거나 사라지면 가만히 있게 된 뒤 영향이 닿는 타일만 다시 만듭니다.
     * 돌아간 상자는 돌아간 모양 그대로 바닥에서 차지하는 자리만 막습니다. 높이는 상자의 높이 범위를 기준으로 하므로, 기운 상자 아래의 바닥도 그 범위에 들면 막힙니다.
     * 막힌 바닥은 캐릭터 반지름만큼 둘레까지 걸을 수 없습니다. 지형과 메시가 바뀌는 것은 반영하지 않습니다.
     * 상자가 영역보다 높이 떠 있으면 아래 바닥은 막지 않습니다.
     * @ingroup Engine
     */
    UCLASS()
    class UNavModifierComponent final : public Engine::UBoxComponent {
        GENERATED_BODY()

    public:
        /**
         * @brief 충돌과 겹침 감지를 끈 상자로 구성합니다.
         */
        UNavModifierComponent();

        /**
         * @brief 월드의 내비 수정자 목록에서 빠진 뒤 등록을 해제합니다.
         */
        void UnregisterComponent() override;

        /**
         * @brief 월드에서 본 상자의 중심, 로컬 축별 반길이, 회전을 반환합니다.
         * @return 내비메시를 막을 회전한 상자입니다.
         */
        Engine::FNavBlockerBox GetBlockerBox() const;

    private:
        /**
         * @brief 월드의 내비 수정자 목록에 등록합니다.
         */
        void OnRegister() override;
    };

}
