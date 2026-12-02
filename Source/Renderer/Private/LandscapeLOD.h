/**
 * @file LandscapeLOD.h
 * @brief LandscapeComponent의 화면 크기로 Geo-mipmapping LOD를 고르는 함수입니다.
 * @ingroup Renderer
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"

struct FBox;

namespace Engine {
    struct FLandscapeSceneProxyData;
    struct FSceneView;
}

namespace Renderer {

    /**
     * @brief 언리얼 랜드스케이프와 같은 화면 크기 기준으로 컴포넌트 LOD를 고릅니다.
     * @details 실수 LOD를 floor한 정수 LOD로 인덱스 구간을 고르고, 소수부만큼 정점을 다음 LOD 위치로 옮겨(모핑) LOD가 바뀔 때 튀지 않게 합니다.
     *          언리얼은 실수 LOD를 정점마다 다시 계산해 경계 근처에서 이웃 LOD로 섞지만, 여기서는 컴포넌트 내부와 네 변에 하나씩만 씁니다.
     *          FOV가 고정이면 화면 크기는 (상수) × 반지름 ÷ 거리이므로 거리 기준 LOD와 같고, 줌으로 FOV가 좁아지면 멀리 있는 컴포넌트도 세밀해집니다.
     * @ingroup Renderer
     */
    namespace LandscapeLOD {

        /**
         * @brief 경계 상자를 감싸는 구가 화면에서 차지하는 크기의 제곱을 구합니다.
         * @details 언리얼 ComputeBoundsScreenRadiusSquared와 같은 식입니다.
         *          s = max(0.5·P[0][0], 0.5·P[1][1]) · R ÷ d이며, R은 상자 대각선의 절반, d는 카메라에서 상자 중심까지의 거리입니다.
         *          직교 투영이면 거리로 나누지 않습니다.
         * @param[in] View 투영 행렬과 카메라 위치를 가진 뷰입니다.
         * @param[in] Bounds 컴포넌트의 월드 경계 상자입니다.
         * @return 화면 크기의 제곱입니다.
         */
        float ComputeScreenSizeSquared(const Engine::FSceneView& View, const FBox& Bounds);

        /**
         * @brief 화면 크기의 제곱으로 실수 LOD를 구합니다.
         * @details 언리얼 ComputeLODFromScreenSize와 같은 식입니다. LOD1 = LOD0 ÷ LOD0DistributionSetting, Dist = LODDistributionSetting일 때
         *          s ≥ LOD0이면 0, LOD1 < s < LOD0이면 (LOD0² − s²) ÷ (LOD0² − LOD1²), 그 아래는 1 + log_(Dist²)(LOD1² ÷ s²)입니다.
         *          제곱끼리 비교하므로 제곱근이 필요 없습니다.
         * @param[in] Landscape LOD 설정을 가진 프록시 데이터입니다.
         * @param ScreenSizeSquared ComputeScreenSizeSquared의 결과입니다.
         * @param LastLOD 컴포넌트의 마지막 LOD 번호입니다.
         * @return 0부터 LastLOD까지의 실수 LOD입니다.
         */
        float ComputeLODFromScreenSize(const Engine::FLandscapeSceneProxyData& Landscape, float ScreenSizeSquared, Uint32 LastLOD);

        /**
         * @brief ForcedLOD와 체커보드 설정을 반영해 컴포넌트를 그릴 실수 LOD를 고릅니다.
         * @details ForcedLOD가 0 이상이면 그 LOD를(체커보드면 짝수 칸은 LOD 0) 소수부 없이, 아니면 화면 크기로 구한 실수 LOD를 씁니다.
         *          호출하는 쪽이 floor로 인덱스 구간을 고르고, 소수부는 정점 셰이더의 LOD 모핑 비율로 씁니다.
         * @param[in] Landscape 컴포넌트 배치와 LOD 설정을 가진 프록시 데이터입니다.
         * @param[in] View LOD를 고를 카메라 뷰입니다.
         * @param[in] Bounds 컴포넌트의 월드 경계 상자입니다.
         * @param LODCount 공유 인덱스 버퍼의 LOD 단계 수이며 1 이상입니다.
         * @return 0부터 LODCount - 1까지의 실수 LOD입니다.
         */
        float SelectLOD(const Engine::FLandscapeSceneProxyData& Landscape, const Engine::FSceneView& View, const FBox& Bounds, Uint32 LODCount);

    }

}
