/**
 * @file FPrimitiveSceneProxy.h
 * @brief 컴포넌트에서 복사한 식별자, 메시 종류, 월드 행렬과 경계 상자입니다.
 * @ingroup Engine
 */

#pragma once

#include "CoreUObject/TObjectRef.h"

#include "Core/ReflectionMacros.h"
#include "Core/Guid.h"
#include "Core/FRevision.h"
#include "Core/Math/FMatrix.h"
#include "Core/Math/FBox.h"
#include "Core/Types.h"
#include "Engine/EPrimitiveType.h"
#include "Engine/FDrawText.h"
#include "Engine/FDrawSprite.h"
#include "Engine/FSplatSceneData.h"
#include "PhysicsRuntime/FClothSimulData.h"

#include <memory>
#include <optional>

namespace Asset {
    class UStaticMesh;
    class USkeletalMesh;
    class UMaterial;
}

namespace Engine {
    struct FParticleRenderData;
}

namespace Engine {

    /**
     * @brief LandscapeComponent 프록시가 렌더러에 넘기는 컴포넌트 배치와 LOD 설정입니다.
     * @details 언리얼 FLandscapeComponentSceneProxy가 가진 SectionBase·서브섹션 구성·LOD 설정의 간소화 버전입니다.
     *          LOD 설정은 소유 ALandscape의 값을 복사합니다.
     * @ingroup Engine
     */
    struct FLandscapeSceneProxyData {
    public:
        /**
         * @brief 소유 ALandscape의 식별자입니다. 렌더러가 같은 지형의 이웃 컴포넌트를 찾을 때 씁니다.
         */
        Core::FGuid mLandscapeId{};

        /**
         * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 X 쿼드 수입니다.
         */
        Uint32 mSectionBaseX{};

        /**
         * @brief 지형의 첫 정점부터 이 컴포넌트의 첫 정점까지의 Y 쿼드 수입니다.
         */
        Uint32 mSectionBaseY{};

        /**
         * @brief 서브섹션 한 변의 쿼드 수입니다. 공유 인덱스 버퍼를 고르는 키입니다.
         */
        Uint32 mSubsectionSizeQuads{};

        /**
         * @brief 컴포넌트 한 축의 서브섹션 수입니다. 공유 인덱스 버퍼를 고르는 키입니다.
         */
        Uint32 mNumSubsections{1};

        /**
         * @brief 이 화면 크기 이상이면 LOD 0으로 그립니다. 언리얼 LOD0ScreenSize에 대응합니다.
         */
        float mLOD0ScreenSize{0.5f};

        /**
         * @brief LOD 1 경계 화면 크기 = LOD0ScreenSize ÷ 이 값입니다. 언리얼 LOD0DistributionSetting에 대응합니다.
         */
        float mLOD0DistributionSetting{1.25f};

        /**
         * @brief LOD 1 이후 경계마다 화면 크기를 이 값으로 나눕니다. 언리얼 LODDistributionSetting에 대응합니다.
         */
        float mLODDistributionSetting{3.0f};

        /**
         * @brief 0 이상이면 화면 크기와 무관하게 이 LOD로 그리고, -1이면 화면 크기로 고릅니다. 언리얼 ForcedLOD에 대응합니다.
         */
        Int32 mForcedLOD{-1};

        /**
         * @brief ForcedLOD가 0 이상일 때 컴포넌트를 체커보드로 번갈아 LOD 0과 ForcedLOD로 그릴지 나타냅니다. 이웃 LOD가 달라 생기는 crack 시연용입니다.
         */
        bool mForcedLODCheckerboard{};

        /**
         * @brief 처음 고른 LOD를 고정하고 카메라가 움직여도 바꾸지 않을지 나타냅니다. 언리얼 FreezeRendering의 LOD 고정에 대응합니다.
         */
        bool mFreezeLOD{};

        /**
         * @brief 이웃보다 고운 경계를 이웃의 거친 격자에 맞춰 crack을 막을지 나타냅니다. 끄면 crack을 그대로 보여 줍니다.
         */
        bool mStitchEdges{true};

        /**
         * @brief 실수 LOD의 소수부만큼 정점을 다음 LOD 위치로 옮겨 LOD 전환 popping을 없앨지 나타냅니다. 끄면 정수 LOD로만 그립니다.
         */
        bool mMorphLOD{true};
    };

    /**
     * @brief 컴포넌트에서 복사한 식별자, 메시 종류, 월드 행렬과 경계 상자입니다.
     * @ingroup Engine
     */
    struct FPrimitiveSceneProxy {
    public:

        /**
         * @brief 렌더 프리미티브의 영속 식별자입니다.
         */
        Core::FGuid mId{};

        /**
         * @brief 프리미티브 메시 종류입니다.
         */
        Engine::EPrimitiveType mPrimitive{Engine::EPrimitiveType::Cube};

        /**
         * @brief 프리미티브의 월드 변환 행렬입니다.
         */
        FMatrix mWorld{};

        /**
         * @brief 축 정렬 경계 상자입니다.
         */
        FBox mBounds{};

        /**
         * @brief 공통 드로에 사용할 형상이며 스켈레탈 메시에서는 바인드 형상입니다.
         */
        CoreUObject::TObjectRef<Asset::UStaticMesh> mMesh{};

        /**
         * @brief 스키닝할 공유 에셋이며 mMesh는 이 에셋의 바인드 형상을 가리킵니다.
         */
        CoreUObject::TObjectRef<Asset::USkeletalMesh> mSkeletalMesh{};

        /**
         * @brief 이 객체의 바인드 위치를 현재 메시 공간 위치로 옮기는 본 행렬입니다.
         */
        Core::TArray<FMatrix> mSkinMatrices{};

        /**
         * @brief 월드 행렬이 같아도 포즈 업로드와 그림자 무효화를 구분하는 개정입니다.
         */
        Core::FRevision mPoseRevision{};

        /**
         * @brief 천 에셋 번호별 마지막 천 시뮬레이션 결과이며, 천이 없으면 비어 있습니다.
         */
        Core::TMap<Index_t, PhysicsRuntime::FClothSimulData> mClothSimData{};

        /**
         * @brief 천 섹션 정점을 스키닝 위치와 시뮬레이션 위치 사이에서 섞는 비율이며 1이면 시뮬레이션 위치만 씁니다.
         */
        float mClothBlendWeight{};

        /**
         * @brief 천 결과가 같으면 입자 버퍼 업로드를 건너뛰도록 구분하는 개정입니다.
         */
        Core::FRevision mClothRevision{};

        /**
         * @brief 텍스트 컴포넌트가 그릴 텍스트 요청이며, 텍스트가 없는 프리미티브는 비어 있습니다.
         */
        std::optional<Engine::FDrawText> mText{};

        /**
         * @brief 연결된 머티리얼의 비소유 주소입니다.
         */
        CoreUObject::TObjectRef<Asset::UMaterial> mMaterial{};

        /**
         * @brief SubMesh의 재질 인덱스로 조회하는 슬롯별 비소유 재질 주소입니다.
         */
        Core::TArray<CoreUObject::TObjectRef<Asset::UMaterial>> mMaterials{};

        /**
         * @brief 스프라이트 전용 렌더 데이터입니다.
         */
        std::optional<Engine::FDrawSprite> mSprite{};

        /**
         * @brief 기본 UV에 곱할 셀 크기입니다.
         */
        FVector2 mUVScale{1.0f, 1.0f};

        /**
         * @brief 기본 UV에 더할 셀 원점입니다.
         */
        FVector2 mUVOffset{};

        /**
         * @brief 프리미티브의 그림자 생성 여부입니다.
         */
        bool mCastShadow{true};

        /**
         * @brief 프리미티브의 그림자 수신 여부입니다.
         */
        bool mReceiveShadow{true};

        /**
         * @brief 이 프리미티브가 데칼을 받는지 여부입니다.
         */
        bool mReceivesDecals{true};

        /**
         * @brief LandscapeComponent를 그리는 프리미티브의 배치와 LOD 설정이며, LandscapeComponent가 아니면 비어 있습니다.
         * @details 언리얼 FLandscapeComponentSceneProxy에 대응합니다. 렌더러는 값이 있으면 LOD를 골라 공유 인덱스 버퍼로 그리고, 컬링·LOD 통계를 따로 셉니다.
         */
        std::optional<Engine::FLandscapeSceneProxyData> mLandscape{};

        /**
         * @brief 파티클 컴포넌트가 매 Tick 만든 그리기 데이터이며 파티클이 아니면 비어 있습니다.
         */
        std::shared_ptr<const Engine::FParticleRenderData> mParticles{};

        /**
         * @brief 스플랫 지형이 렌더러에 넘기는 텍스처와 상수이며, 스플랫 지형이 아니면 비어 있습니다.
         */
        std::optional<Engine::FSplatSceneData> mSplat{};
    };

    /**
     * @brief 이미 장면에 있는 스켈레탈 프리미티브의 프록시를 다시 만들지 않고 포즈와 변환만 교체하는 갱신 데이터입니다.
     * @details 언리얼의 MarkRenderDynamicDataDirty 경로에 대응합니다. 애니메이션이 매 프레임 바꾸는 값만 담습니다.
     * @ingroup Engine
     */
    struct FPrimitivePoseUpdate {
    public:

        /**
         * @brief 프리미티브의 월드 변환 행렬입니다.
         */
        FMatrix mWorld{};

        /**
         * @brief 현재 포즈를 반영한 월드 경계 상자입니다.
         */
        FBox mBounds{};

        /**
         * @brief 이 객체의 바인드 위치를 현재 메시 공간 위치로 옮기는 본 행렬입니다.
         */
        Core::TArray<FMatrix> mSkinMatrices{};

        /**
         * @brief 포즈 업로드와 그림자 무효화를 구분하는 개정입니다.
         */
        Core::FRevision mPoseRevision{};

        /**
         * @brief 천 에셋 번호별 마지막 천 시뮬레이션 결과이며, 천이 없으면 비어 있습니다.
         */
        Core::TMap<Index_t, PhysicsRuntime::FClothSimulData> mClothSimData{};

        /**
         * @brief 천 섹션 정점을 스키닝 위치와 시뮬레이션 위치 사이에서 섞는 비율입니다.
         */
        float mClothBlendWeight{};

        /**
         * @brief 천 결과가 같으면 입자 버퍼 업로드를 건너뛰도록 구분하는 개정입니다.
         */
        Core::FRevision mClothRevision{};
    };

}
