/**
 * @file FLandscapeSharedBuffers.h
 * @brief 같은 서브섹션 구성의 LandscapeComponent가 함께 쓰는 LOD별 인덱스 버퍼입니다.
 * @ingroup Renderer
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Asset/FLandscapeMeshBuilder.h"
#include "RenderCore/TIndexBuffer.h"

#include <d3d11.h>

namespace Renderer {

    /**
     * @brief 같은 서브섹션 구성의 LandscapeComponent가 함께 쓰는 LOD별 인덱스 버퍼입니다.
     * @details 언리얼 FLandscapeSharedBuffers의 간소화 버전입니다. 모든 컴포넌트의 정점 배치가 같으므로 LOD 인덱스는
     *          (SubsectionSizeQuads, NumSubsections)마다 한 벌만 만들면 됩니다. 언리얼은 LOD마다 인덱스 버퍼 객체를 따로 두지만,
     *          여기서는 버퍼 하나에 [LOD 0][LOD 1]...을 이어 붙이고 LOD별 (FirstIndex, IndexCount) 구간만 기록합니다.
     *
     *          이웃과 LOD가 달라 경계를 이어야 하는 컴포넌트는 (LOD, 네 변의 LOD) 조합마다 인덱스 변형이 필요합니다.
     *          모든 조합을 미리 만들면 섹션이 클 때 메모리가 너무 커지므로, 처음 쓰일 때 별도 버퍼로 만들어 캐시합니다.
     * @ingroup Renderer
     */
    class FLandscapeSharedBuffers {
    public:
        /**
         * @brief 한 번의 드로가 묶을 인덱스 버퍼와 인덱스 구간입니다.
         */
        struct FDrawRange {
            /**
             * @brief 묶을 인덱스 버퍼의 비소유 주소입니다.
             */
            const RenderCore::TIndexBuffer<Uint32>* mIndexBuffer{};

            /**
             * @brief 버퍼에서 그릴 첫 인덱스 위치입니다.
             */
            Uint32 mFirstIndex{};

            /**
             * @brief 그릴 인덱스 수입니다.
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
         * @brief 네 변이 내부와 같은 LOD인 모든 LOD의 인덱스를 만들어 GPU 버퍼 하나에 올립니다.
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
         * @brief LOD 조합을 그릴 인덱스 버퍼와 구간을 반환하며, 경계를 잇는 변형이 처음 쓰이면 만듭니다.
         * @details 네 변이 내부와 같은 LOD면 공유 버퍼의 LOD 구간을 반환합니다. 변형을 만들 수 없으면 경고를 한 번 남기고
         *          경계를 잇지 않은 LOD 구간으로 대신 그립니다.
         * @param[in] Device 변형 인덱스 버퍼를 만들 Direct3D 장치입니다.
         * @param LOD 모든 값이 GetLODCount보다 작고, 변의 LOD가 내부 LOD 이상인 LOD 조합입니다.
         * @return 드로에 쓸 인덱스 버퍼와 구간입니다.
         */
        FDrawRange GetDrawRange(ID3D11Device* Device, const Asset::FLandscapeComponentLOD& LOD);

    private:
        /**
         * @brief 경계를 잇는 인덱스 변형 하나입니다.
         */
        struct FVariant {
            /**
             * @brief 변형의 인덱스 버퍼이며, 만들지 못했으면 비어 있습니다.
             */
            RenderCore::TIndexBuffer<Uint32> mIndexBuffer{};

            /**
             * @brief 변형의 인덱스 수입니다.
             */
            Uint32 mIndexCount{};
        };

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
         * @brief 서브섹션 한 변의 쿼드 수입니다.
         */
        Uint32 mSubsectionSizeQuads{};

        /**
         * @brief 컴포넌트 한 축의 서브섹션 수입니다.
         */
        Uint32 mNumSubsections{};

        /**
         * @brief 네 변이 내부와 같은 모든 LOD의 인덱스를 이어 붙인 32bit 인덱스 버퍼입니다.
         */
        RenderCore::TIndexBuffer<Uint32> mIndexBuffer{};

        /**
         * @brief LOD 번호 순서의 인덱스 구간입니다.
         */
        Core::TArray<FLODRange> mLODRanges{};

        /**
         * @brief FLandscapeComponentLOD::MakeKey 키별 경계 잇기 인덱스 변형입니다.
         */
        Core::TMap<Uint32, FVariant> mVariants{};
    };

}
