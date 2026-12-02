/**
 * @file ARecastNavMesh.h
 * @brief 내비메시 빌드 설정과 구워진 Detour 타일 데이터를 소유·직렬화하는 액터입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/Literals/QuantityTypes.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/AActor.h"
#include "Engine/Navigation/FNavMesh.h"
#include "Engine/Navigation/FNavMeshBuildSettings.h"
#include "ARecastNavMesh.generated.h"

namespace Engine {

    /**
     * @brief 레벨의 Recast/Detour 내비메시 빌드 설정과 구워진 타일 데이터를 소유하는 액터입니다.
     * @details 언리얼 ARecastNavMesh에 대응합니다. 레벨에 저장되면 구워진 Detour 타일 바이트가 함께 직렬화되어,
     *          레벨 전환이나 PIE 복제 시 Recast 재빌드 없이 즉시 복원됩니다.
     * @ingroup Engine
     */
    UCLASS()
    class ARecastNavMesh : public Engine::AActor {
        GENERATED_BODY()

    public:
        /**
         * @brief 기본 빌드 설정과 빈 내비메시로 액터를 구성합니다.
         */
        ARecastNavMesh();

        /**
         * @brief 소유한 내비메시를 해제하고 액터를 정리합니다.
         */
        ~ARecastNavMesh() override;

    public:
        /**
         * @brief 빌드 설정과 구워진 내비메시 타일 데이터를 아카이브에 저장하거나 복원합니다.
         * @param[in,out] Archive 로드 또는 저장 모드에 따라 필드를 읽고 쓰는 아카이브입니다.
         */
        void Serialize(Core::FArchive& Archive) override;

        /**
         * @brief 이 액터의 프로퍼티로 구성한 내비메시 빌드 설정을 반환합니다.
         * @return Recast 빌더에 전달할 빌드 설정입니다.
         */
        Engine::FNavMeshBuildSettings GetBuildSettings() const;

        /**
         * @brief 소유한 내비메시를 읽기 전용으로 반환합니다.
         * @return 구워지거나 복원된 내비메시이며, 없으면 IsValid()가 false입니다.
         */
        const Engine::FNavMesh& GetNavMesh() const;

        /**
         * @brief 빌더가 결과를 기록할 수 있도록 소유한 내비메시 참조를 반환합니다.
         * @return 수정 가능한 내비메시 참조입니다.
         */
        Engine::FNavMesh& GetMutableNavMesh();

        /**
         * @brief 구워진 내비메시 데이터를 비웁니다.
         */
        void ClearNavMesh();

        /** @brief 수평 복셀 크기를 반환합니다. */
        Core::FLength GetCellSize() const;
        /** @brief 수평 복셀 크기를 설정합니다. */
        bool SetCellSize(Core::FLength CellSize);

        /** @brief 수직 복셀 높이를 반환합니다. */
        Core::FLength GetCellHeight() const;
        /** @brief 수직 복셀 높이를 설정합니다. */
        bool SetCellHeight(Core::FLength CellHeight);

        /** @brief 에이전트 반지름을 반환합니다. */
        Core::FLength GetAgentRadius() const;
        /** @brief 에이전트 반지름을 설정합니다. */
        bool SetAgentRadius(Core::FLength AgentRadius);

        /** @brief 에이전트 키를 반환합니다. */
        Core::FLength GetAgentHeight() const;
        /** @brief 에이전트 키를 설정합니다. */
        bool SetAgentHeight(Core::FLength AgentHeight);

        /** @brief 오를 수 있는 최대 단차를 반환합니다. */
        Core::FLength GetAgentMaxClimb() const;
        /** @brief 오를 수 있는 최대 단차를 설정합니다. */
        bool SetAgentMaxClimb(Core::FLength AgentMaxClimb);

        /** @brief 걸을 수 있는 최대 경사각을 반환합니다. */
        Core::FAngle GetAgentMaxSlope() const;
        /** @brief 걸을 수 있는 최대 경사각을 설정합니다. */
        bool SetAgentMaxSlope(Core::FAngle AgentMaxSlope);

        /** @brief 경로 탐색 최대 노드 수를 반환합니다. 0이면 폴리곤 수에 맞춥니다. */
        Uint32 GetMaxSearchNodes() const;
        /** @brief 경로 탐색 최대 노드 수를 설정합니다. */
        bool SetMaxSearchNodes(Uint32 MaxSearchNodes);

    private:
        /** @brief 수평 복셀 한 변의 길이입니다. */
        UPROPERTY(Edit, Serialize, Category = "Generation", Getter = GetCellSize, Setter = SetCellSize)
        Core::FLength mCellSize{};

        /** @brief 수직 복셀 높이입니다. */
        UPROPERTY(Edit, Serialize, Category = "Generation", Getter = GetCellHeight, Setter = SetCellHeight)
        Core::FLength mCellHeight{};

        /** @brief 벽에서 띄울 에이전트 반지름입니다. */
        UPROPERTY(Edit, Serialize, Category = "Generation", Getter = GetAgentRadius, Setter = SetAgentRadius)
        Core::FLength mAgentRadius{};

        /** @brief 지나갈 수 있는 최소 천장 높이인 에이전트 키입니다. */
        UPROPERTY(Edit, Serialize, Category = "Generation", Getter = GetAgentHeight, Setter = SetAgentHeight)
        Core::FLength mAgentHeight{};

        /** @brief 오르내릴 수 있는 턱의 최대 높이입니다. */
        UPROPERTY(Edit, Serialize, Category = "Generation", Getter = GetAgentMaxClimb, Setter = SetAgentMaxClimb)
        Core::FLength mAgentMaxClimb{};

        /** @brief 걸을 수 있는 최대 경사각입니다. */
        UPROPERTY(Edit, Serialize, Category = "Generation", Getter = GetAgentMaxSlope, Setter = SetAgentMaxSlope)
        Core::FAngle mAgentMaxSlope{};

        /** @brief 경로 탐색 한 번이 방문할 수 있는 노드 수이며, 0이면 폴리곤 수에 맞춥니다. */
        UPROPERTY(Edit, Serialize, Category = "Query", Getter = GetMaxSearchNodes, Setter = SetMaxSearchNodes)
        Uint32 mMaxSearchNodes{};

        /** @brief 이 액터가 소유하는 구워진 Detour 내비메시입니다. */
        Engine::FNavMesh mNavMesh{};
    };

}
