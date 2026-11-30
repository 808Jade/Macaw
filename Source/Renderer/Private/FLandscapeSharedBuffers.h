/**
 * @file FLandscapeSharedBuffers.h
 * @brief 같은 서브섹션 구성의 LandscapeComponent가 함께 쓰는 LOD별 인덱스 버퍼입니다.
 * @ingroup Renderer
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "RenderCore/TIndexBuffer.h"

#include <d3d11.h>

namespace Renderer {

    /**
     * @brief 같은 서브섹션 구성의 LandscapeComponent가 함께 쓰는 LOD별 인덱스 버퍼입니다.
     * @details 언리얼 FLandscapeSharedBuffers의 간소화 버전입니다. 모든 컴포넌트의 정점 배치가 같으므로 LOD 인덱스는
     *          (SubsectionSizeQuads, NumSubsections)마다 한 벌만 만들면 됩니다. 언리얼은 LOD마다 인덱스 버퍼 객체를 따로 두지만,
     *          여기서는 버퍼 하나에 [LOD 0][LOD 1]...을 이어 붙이고 LOD별 (FirstIndex, IndexCount) 구간만 기록합니다.
     *          그리기는 컴포넌트 정점 버퍼에 이 인덱스 버퍼를 묶고 LOD 구간으로 DrawIndexed를 호출합니다.
     * @ingroup Renderer
     */
    class FLandscapeSharedBuffers {
    public:
        /**
         * @brief 한 LOD가 차지하는 인덱스 구간입니다.
         */
        struct FLODRange {
            /**
             * @brief 공유 인덱스 버퍼에서 이 LOD의 첫 인덱스 위치입니다.
             */
            Uint32 mFirstIndex{};

            /**
             * @brief 이 LOD의 인덱스 수입니다.
             */
            Uint32 mIndexCount{};
        };

        /**
         * @brief (SubsectionSizeQuads, NumSubsections)를 공유 버퍼 조회 키 하나로 묶습니다.
         * @param SubsectionSizeQuads 서브섹션 한 변의 쿼드 수입니다.
         * @param NumSubsections 컴포넌트 한 축의 서브섹션 수입니다.
         * @return 두 값을 합친 키입니다.
         */
        static Uint64 MakeKey(Uint32 SubsectionSizeQuads, Uint32 NumSubsections);

    public:
        /**
         * @brief 모든 LOD의 인덱스를 만들어 GPU 버퍼 하나에 올립니다.
         * @param[in] Device 인덱스 버퍼를 만들 Direct3D 장치입니다.
         * @param SubsectionSizeQuads LandscapeDataAccess::IsValidSubsectionSizeQuads를 만족하는 쿼드 수입니다.
         * @param NumSubsections 컴포넌트 한 축의 서브섹션 수이며 1 또는 2입니다.
         * @param[out] Error 실패 원인을 받을 오류 문자열입니다.
         * @return 버퍼를 만들면 true입니다.
         */
        bool Create(ID3D11Device* Device, Uint32 SubsectionSizeQuads, Uint32 NumSubsections, Core::FString& Error);

        /**
         * @brief 만든 LOD 단계 수를 반환합니다.
         * @return LOD 단계 수입니다.
         */
        Uint32 GetLODCount() const;

        /**
         * @brief 한 LOD의 인덱스 구간을 반환합니다.
         * @param LOD GetLODCount보다 작은 LOD 번호입니다.
         * @return 그 LOD의 인덱스 구간입니다.
         */
        const FLODRange& GetLODRange(Uint32 LOD) const;

        /**
         * @brief 공유 인덱스 버퍼를 입력 조립기에 묶습니다.
         * @param[in] Context 인덱스 버퍼를 묶을 장치 컨텍스트입니다.
         */
        void Bind(ID3D11DeviceContext* Context) const;

    private:
        /**
         * @brief 모든 LOD의 인덱스를 이어 붙인 32bit 인덱스 버퍼입니다.
         */
        RenderCore::TIndexBuffer<Uint32> mIndexBuffer{};

        /**
         * @brief LOD 번호 순서의 인덱스 구간입니다.
         */
        Core::TArray<FLODRange> mLODRanges{};
    };

}
