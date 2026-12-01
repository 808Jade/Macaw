/**
 * @file ANavMeshBoundsVolume.h
 * @brief 내비메시를 만들 영역을 지정하는 액터입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"
#include "ANavMeshBoundsVolume.generated.h"

namespace Engine {

    class UBoxComponent;

    /**
     * @brief 상자 안쪽에만 내비메시를 만들게 하는 액터입니다.
     * @details 영속 레벨에 하나도 없으면 내비메시를 만들지 않고, 여럿이면 합친 영역을 빌드합니다.
     * 회전한 상자는 월드 축에 정렬한 바깥 상자로 다룹니다. 옮기거나 크기를 바꾼 뒤에는 다시 빌드해야 반영됩니다.
     * @ingroup Engine
     */
    UCLASS()
    class ANavMeshBoundsVolume final : public Engine::AActor {
        GENERATED_BODY()

    public:
        /**
         * @brief 컴포넌트가 없는 볼륨 액터를 구성합니다.
         */
        ANavMeshBoundsVolume();

        /**
         * @brief 볼륨 액터를 정리합니다.
         */
        ~ANavMeshBoundsVolume() override;

    public:
        /**
         * @brief 충돌하지 않는 기본 상자 컴포넌트를 추가합니다.
         * @return 컴포넌트가 없던 액터에 추가하면 true입니다.
         */
        bool InitializeDefaultComponents() override;

        /**
         * @brief 영역을 정하는 기본 상자 컴포넌트를 반환합니다.
         * @return 액터가 소유한 컴포넌트의 비소유 주소이며, 없으면 nullptr입니다.
         */
        Engine::UBoxComponent* GetBoxComponent() const;
    };

}
