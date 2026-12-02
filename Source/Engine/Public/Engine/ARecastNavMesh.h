/**
 * @file ARecastNavMesh.h
 * @brief 빌드한 내비메시를 보관하는 액터입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"
#include "Engine/Navigation/FNavMesh.h"
#include "ARecastNavMesh.generated.h"

namespace Engine {

    /**
     * @brief 월드의 내비메시를 소유하는 액터입니다.
     * @details 내비메시를 처음 빌드할 때 월드가 영속 레벨에 만듭니다. 타일 데이터를 씬에 저장하고 복제에도 넘기므로
     * 불러오거나 Play할 때 다시 빌드하지 않습니다. 지형, 메시, 볼륨을 바꾼 뒤에는 직접 다시 빌드해야 반영됩니다.
     * 여럿이면 영속 레벨의 첫 액터를 사용합니다.
     * @ingroup Engine
     */
    UCLASS()
    class ARecastNavMesh final : public Engine::AActor {
        GENERATED_BODY()

    public:
        /**
         * @brief 빈 내비메시 액터를 구성합니다.
         */
        ARecastNavMesh();

        /**
         * @brief 소유한 내비메시와 함께 액터를 정리합니다.
         */
        ~ARecastNavMesh() override;

    public:
        /**
         * @brief 에디터에서 선택하고 다룰 수 있도록 루트 컴포넌트를 추가합니다.
         * @return 컴포넌트가 없던 액터에 추가하면 true입니다.
         */
        bool InitializeDefaultComponents() override;

        /**
         * @brief 액터 속성과 내비메시 데이터를 저장하거나 불러옵니다.
         * @param[in,out] Archive 모드에 따라 값을 읽거나 쓸 아카이브입니다.
         */
        void Serialize(Core::FArchive& Archive) override;

        /**
         * @brief 소유한 내비메시를 반환합니다.
         * @return 빌드하지 않았으면 IsValid()가 false인 내비메시입니다.
         */
        const Engine::FNavMesh& GetNavMesh() const;

        /**
         * @brief 내비메시를 교체합니다.
         * @param NavMesh 소유권을 가져올 내비메시입니다. 빈 값이면 보관한 것을 버립니다.
         */
        void SetNavMesh(Engine::FNavMesh NavMesh);

    private:
        /**
         * @brief 빌드한 내비메시이며 Serialize에서 직접 저장합니다.
         */
        Engine::FNavMesh mNavMesh{};
    };

}
