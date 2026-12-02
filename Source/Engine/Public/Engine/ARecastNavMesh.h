/**
 * @file ARecastNavMesh.h
 * @brief 빌드한 내비메시를 보관하는 액터입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"
#include "Engine/Navigation/FNavMesh.h"
#include "Engine/Navigation/FNavMeshBuildSettings.h"

#include <memory>

#include "ARecastNavMesh.generated.h"

namespace Engine {

    class FNavTileBuilder;

    /**
     * @brief 월드의 내비메시를 소유하는 액터입니다.
     * @details 내비메시를 처음 빌드할 때 월드가 영속 레벨에 만듭니다. 타일 데이터를 씬에 저장하고 복제에도 넘기므로
     * 불러오거나 Play할 때 다시 빌드하지 않습니다. 지형, 메시, 볼륨, 아래의 에이전트·복셀 설정을 바꾼 뒤에는 직접 다시 빌드해야 반영됩니다.
     * 설정은 레벨마다 이 액터에 두며, 구운 내비메시는 구울 때 쓴 설정을 함께 보관해 실행 중 타일 재빌드가 같은 값을 씁니다.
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

        /**
         * @brief 타일을 다시 만들기 위해 내비메시를 고칠 수 있게 반환합니다.
         * @return 소유한 내비메시의 참조입니다.
         */
        Engine::FNavMesh& GetMutableNavMesh();

        /**
         * @brief 실행 중 타일을 다시 만들 때 쓰는 빌더를 반환합니다.
         * @return 비소유 주소이며, 아직 만들지 않았거나 내비메시를 교체했으면 nullptr입니다.
         */
        Engine::FNavTileBuilder* GetTileBuilder() const;

        /**
         * @brief 타일을 다시 만들 때 쓸 빌더를 보관합니다.
         * @param Builder 소유권을 가져올 빌더입니다. 저장하거나 복제하지 않습니다.
         */
        void SetTileBuilder(std::unique_ptr<Engine::FNavTileBuilder> Builder);

        /**
         * @brief 다음에 빌드할 때 쓸 설정을 모아 반환합니다.
         * @return 에이전트 크기와 복셀 정밀도입니다. 이미 구운 내비메시의 설정은 GetNavMesh().GetBuildSettings()입니다.
         */
        Engine::FNavMeshBuildSettings GetBuildSettings() const;

        /**
         * @brief 에이전트 반지름을 반환합니다.
         * @return 벽에서 띄울 캐릭터 반지름입니다.
         */
        Core::FLength GetAgentRadius() const;

        /**
         * @brief 에이전트 반지름을 설정합니다.
         * @param[in] Radius 캡슐 반지름에 접촉 여유를 더한 값이며, 0 이상의 유한한 값이어야 합니다.
         * @return 값이 유효해 적용했으면 true입니다.
         */
        bool SetAgentRadius(Core::FLength Radius);

        /**
         * @brief 에이전트 키를 반환합니다.
         * @return 지나갈 수 있는 최소 천장 높이입니다.
         */
        Core::FLength GetAgentHeight() const;

        /**
         * @brief 에이전트 키를 설정합니다.
         * @param[in] Height 0보다 큰 유한한 값이어야 합니다.
         * @return 값이 유효해 적용했으면 true입니다.
         */
        bool SetAgentHeight(Core::FLength Height);

        /**
         * @brief 오르내릴 수 있는 턱의 최대 높이를 반환합니다.
         */
        Core::FLength GetAgentMaxClimb() const;

        /**
         * @brief 오르내릴 수 있는 턱의 최대 높이를 설정합니다.
         * @param[in] MaxClimb 0 이상의 유한한 값이어야 합니다.
         * @return 값이 유효해 적용했으면 true입니다.
         */
        bool SetAgentMaxClimb(Core::FLength MaxClimb);

        /**
         * @brief 걸을 수 있는 최대 경사를 반환합니다.
         */
        Core::FAngle GetAgentMaxSlope() const;

        /**
         * @brief 걸을 수 있는 최대 경사를 설정합니다.
         * @param[in] MaxSlope 0도 이상 90도 미만이어야 합니다.
         * @return 값이 유효해 적용했으면 true입니다.
         */
        bool SetAgentMaxSlope(Core::FAngle MaxSlope);

        /**
         * @brief 수평 복셀 한 변의 길이를 반환합니다.
         */
        Core::FLength GetCellSize() const;

        /**
         * @brief 수평 복셀 한 변의 길이를 설정합니다.
         * @param[in] CellSize 0보다 큰 유한한 값이어야 합니다.
         * @return 값이 유효해 적용했으면 true입니다.
         */
        bool SetCellSize(Core::FLength CellSize);

        /**
         * @brief 복셀의 높이를 반환합니다.
         */
        Core::FLength GetCellHeight() const;

        /**
         * @brief 복셀의 높이를 설정합니다.
         * @param[in] CellHeight 0보다 큰 유한한 값이어야 합니다.
         * @return 값이 유효해 적용했으면 true입니다.
         */
        bool SetCellHeight(Core::FLength CellHeight);

        /**
         * @brief 타일 한 변의 복셀 수를 반환합니다.
         */
        Uint32 GetTileSize() const;

        /**
         * @brief 타일 한 변의 복셀 수를 설정합니다.
         * @param[in] TileSize 16 이상 1024 이하여야 합니다.
         * @return 값이 유효해 적용했으면 true입니다.
         */
        bool SetTileSize(Uint32 TileSize);

        /**
         * @brief 길찾기 한 번이 방문할 수 있는 노드 수를 반환합니다.
         * @return 0이면 폴리곤 수에 맞춥니다.
         */
        Uint32 GetMaxSearchNodes() const;

        /**
         * @brief 길찾기 한 번이 방문할 수 있는 노드 수를 설정합니다.
         * @param[in] MaxSearchNodes 0이면 폴리곤 수에 맞추고, 아니면 그 값으로 제한합니다. 다음에 빌드할 때부터 적용됩니다.
         * @return 항상 true입니다.
         */
        bool SetMaxSearchNodes(Uint32 MaxSearchNodes);

    private:
        /**
         * @brief 빌드한 내비메시이며 Serialize에서 직접 저장합니다.
         */
        Engine::FNavMesh mNavMesh{};

        /**
         * @brief 변환해 둔 형상으로 타일 하나씩 다시 만드는 빌더이며, 처음 필요할 때 만들고 내비메시를 교체하면 버립니다.
         */
        std::unique_ptr<Engine::FNavTileBuilder> mTileBuilder{};

        /**
         * @brief 벽에서 띄울 캐릭터 반지름입니다. 캡슐 반지름에 접촉 여유를 더한 값으로 맞춥니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Navigation Build", Getter = GetAgentRadius, Setter = SetAgentRadius)
        Core::FLength mAgentRadius{};

        /**
         * @brief 지나갈 수 있는 최소 천장 높이인 캐릭터 키입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Navigation Build", Getter = GetAgentHeight, Setter = SetAgentHeight)
        Core::FLength mAgentHeight{};

        /**
         * @brief 오르내릴 수 있는 턱의 최대 높이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Navigation Build", Getter = GetAgentMaxClimb, Setter = SetAgentMaxClimb)
        Core::FLength mAgentMaxClimb{};

        /**
         * @brief 걸을 수 있는 최대 경사입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Navigation Build", Getter = GetAgentMaxSlope, Setter = SetAgentMaxSlope)
        Core::FAngle mAgentMaxSlope{};

        /**
         * @brief 수평 복셀 한 변의 길이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Navigation Build", Getter = GetCellSize, Setter = SetCellSize)
        Core::FLength mCellSize{};

        /**
         * @brief 복셀의 높이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Navigation Build", Getter = GetCellHeight, Setter = SetCellHeight)
        Core::FLength mCellHeight{};

        /**
         * @brief 타일 한 변의 복셀 수입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Navigation Build", Getter = GetTileSize, Setter = SetTileSize)
        Uint32 mTileSize{};

        /**
         * @brief 길찾기 한 번이 방문할 수 있는 노드 수이며, 0이면 폴리곤 수에 맞춥니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Navigation Query", Getter = GetMaxSearchNodes, Setter = SetMaxSearchNodes)
        Uint32 mMaxSearchNodes{};
    };

}
