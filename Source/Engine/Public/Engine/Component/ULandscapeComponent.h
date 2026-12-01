/**
 * @file ULandscapeComponent.h
 * @brief 지형을 나눈 컴포넌트 하나의 메시를 그리는 컴포넌트입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/Component/UMeshComponent.h"
#include "Engine/EPrimitiveType.h"

#include <memory>

#include "ULandscapeComponent.generated.h"

namespace Engine {

    class ALandscape;

    /**
     * @brief ALandscape가 나눈 지형 컴포넌트 하나의 메시를 만들어 소유하는 컴포넌트입니다.
     * @details 언리얼 ULandscapeComponent에 대응하며 컬링과 LOD의 단위입니다. 자기 위치(SectionBase)만 저장하고,
     *          하이트맵과 지형 설정은 소유 ALandscape에서 읽습니다. 메시 경계 상자가 곧 이 컴포넌트의 경계 상자입니다.
     *          충돌은 LandscapeComponent마다 정적 바디 셋업 하나로 만들며, 컴포넌트 범위의 원본 높이 샘플로 만든 높이 필드를 우선 사용하고,
     *          높이 필드를 붙일 수 없으면 컴포넌트 메시의 정점과 인덱스로 만든 삼각형 메시를 사용합니다.
     *          스플랫 텍스처와 설정은 소유 ALandscape가 가지며, 프록시를 만들 때 읽어 옵니다.
     * @ingroup Engine
     */
    UCLASS()
    class ULandscapeComponent final : public Engine::UMeshComponent {
        GENERATED_BODY()

    public:
        /**
         * @brief SectionBase가 (0, 0)이고 메시가 없는 컴포넌트를 구성합니다.
         */
        ULandscapeComponent();

        /**
         * @brief 소유한 컴포넌트 메시를 해제합니다.
         */
        ~ULandscapeComponent() override;

    public:
        /**
         * @brief 기본 프리미티브 종류를 반환합니다.
         * @return 항상 Cube이며, 메시가 없으면 렌더 상태를 만들지 않으므로 그려지지 않습니다.
         */
        Engine::EPrimitiveType GetPrimitiveType() const override;

        /**
         * @brief 이 컴포넌트를 소유한 지형 액터를 반환합니다.
         * @return 소유 액터가 ALandscape이면 그 비소유 주소이며, 아니면 nullptr입니다.
         */
        Engine::ALandscape* GetLandscape() const;

        /**
         * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 X 쿼드 수를 반환합니다.
         * @return SectionBaseX입니다.
         */
        Uint32 GetSectionBaseX() const;

        /**
         * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 X 쿼드 수를 지정하고, 등록되어 있으면 메시를 다시 만듭니다.
         * @param SectionBaseX 컴포넌트 크기의 배수인 X 쿼드 수입니다.
         * @return 항상 true입니다.
         */
        bool SetSectionBaseX(Uint32 SectionBaseX);

        /**
         * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 Y 쿼드 수를 반환합니다.
         * @return SectionBaseY입니다.
         */
        Uint32 GetSectionBaseY() const;

        /**
         * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 Y 쿼드 수를 지정하고, 등록되어 있으면 메시를 다시 만듭니다.
         * @param SectionBaseY 컴포넌트 크기의 배수인 Y 쿼드 수입니다.
         * @return 항상 true입니다.
         */
        bool SetSectionBaseY(Uint32 SectionBaseY);

        /**
         * @brief 만들어진 컴포넌트 메시를 반환합니다.
         * @return 컴포넌트가 소유한 메시의 비소유 주소이며, 메시가 없으면 nullptr입니다.
         */
        Asset::UStaticMesh* GetStaticMesh() const override;

        /**
         * @brief 컴포넌트의 CPU 메시 데이터를 반환합니다.
         * @return 메시가 없으면 빈 데이터의 참조입니다.
         */
        const Asset::FMeshData& GetMeshData() const override;

        /**
         * @brief 컴포넌트의 정적 충돌 형상을 담은 바디 셋업을 반환합니다.
         * @return 컴포넌트 메시가 없으면 nullptr입니다.
         */
        const PhysicsRuntime::UBodySetup* GetBodySetup() const override;

        /**
         * @brief 소유 ALandscape의 하이트맵과 설정으로 컴포넌트 메시를 다시 만듭니다.
         * @return 메시를 만들면 true입니다.
         */
        bool ResolveMesh() override;

        /**
         * @brief 그릴 컴포넌트 메시가 있는지 반환합니다.
         * @return 컴포넌트 메시가 있으면 true입니다.
         */
        bool ShouldCreateRenderState() const override;

        /**
         * @brief 메시 컴포넌트의 프록시에 컴포넌트 배치, 소유 ALandscape의 LOD 설정과 스플랫 데이터를 더해 만듭니다.
         * @details 언리얼 FLandscapeComponentSceneProxy처럼 렌더러가 LandscapeComponent를 구분해 LOD를 고르고, 컬링·LOD 통계를 셀 수 있게 합니다.
         *          소유 ALandscape에 머티리얼이 없으면 SplatBasic 기본 머티리얼을 연결합니다.
         * @return 현재 상태를 담은 프록시입니다.
         */
        Engine::FPrimitiveSceneProxy CreateSceneProxy() const override;

    private:
        /**
         * @brief 소유 ALandscape에서 하이트맵과 설정을 읽어 컴포넌트 메시를 만듭니다.
         * @return 성공하면 true입니다. 실패하면 false이며 기존 메시를 바꾸지 않습니다.
         */
        bool BuildMesh();

    private:
        /**
         * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 X 쿼드 수입니다.
         */
        UPROPERTY(Serialize, ReadOnly, Category = "Landscape", Getter = GetSectionBaseX, Setter = SetSectionBaseX)
        Uint32 mSectionBaseX{};

        /**
         * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 Y 쿼드 수입니다.
         */
        UPROPERTY(Serialize, ReadOnly, Category = "Landscape", Getter = GetSectionBaseY, Setter = SetSectionBaseY)
        Uint32 mSectionBaseY{};

        /**
         * @brief 컴포넌트 메시입니다. 렌더 프록시가 주소를 참조하므로 한 번 만들면 객체를 유지하고 내용만 교체합니다.
         */
        std::unique_ptr<Asset::UStaticMesh> mLandscapeMesh{};

        /**
         * @brief 컴포넌트 범위의 높이 필드 샘플과 대체 삼각형 메시 데이터를 보관하는 정적 충돌 셋업입니다.
         */
        std::unique_ptr<PhysicsRuntime::UBodySetup> mLandscapeBodySetup{};

        /**
         * @brief 현재 설정에 해당하는 컴포넌트 메시가 있는지 나타냅니다.
         */
        bool mHasMesh{};
    };

}
