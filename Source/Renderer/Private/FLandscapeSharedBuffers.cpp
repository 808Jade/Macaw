/**
 * @file FLandscapeSharedBuffers.cpp
 * @brief 같은 서브섹션 구성의 LandscapeComponent가 함께 쓰는 LOD별 인덱스 버퍼의 구현입니다.
 * @ingroup Renderer
 */

#include "Core/Types.h"
#include "FLandscapeSharedBuffers.h"
#include "Asset/FLandscapeMeshBuilder.h"
#include "Asset/LandscapeDataAccess.h"

#include <utility>

namespace Renderer {

    /**
     * @brief (SubsectionSizeQuads, NumSubsections)를 공유 버퍼 조회 키 하나로 묶습니다.
     */
    Uint64 Renderer::FLandscapeSharedBuffers::MakeKey(Uint32 SubsectionSizeQuads, Uint32 NumSubsections) {
        return (static_cast<Uint64>(SubsectionSizeQuads) << 32) | NumSubsections;
    }

    /**
     * @brief 모든 LOD의 인덱스를 만들어 GPU 버퍼 하나에 올립니다.
     */
    bool Renderer::FLandscapeSharedBuffers::Create(ID3D11Device* Device, Uint32 SubsectionSizeQuads, Uint32 NumSubsections, Core::FString& Error) {
        const Uint32 LODCount{Asset::FLandscapeMeshBuilder::GetLODCount(SubsectionSizeQuads)};

        if (Device == nullptr || LODCount == 0 || NumSubsections == 0 || NumSubsections > Asset::LandscapeDataAccess::MaxNumSubsections) {
            Error = "Invalid landscape section layout";

            return false;
        }

        Core::TArray<Uint32> Indices{};
        Core::TArray<FLODRange> Ranges{};

        for (Uint32 LOD{}; LOD < LODCount; ++LOD) {
            const Uint32 FirstIndex{static_cast<Uint32>(Indices.size())};

            Asset::FLandscapeMeshBuilder::AppendLODIndices(SubsectionSizeQuads, NumSubsections, LOD, Indices);
            Ranges.push_back({FirstIndex, static_cast<Uint32>(Indices.size()) - FirstIndex});
        }

        RenderCore::TIndexBuffer<Uint32> IndexBuffer{};

        if (!IndexBuffer.Create(Device, Indices, Error)) {
            return false;
        }

        mIndexBuffer = std::move(IndexBuffer);
        mLODRanges = std::move(Ranges);

        return true;
    }

    /**
     * @brief 만든 LOD 단계 수를 반환합니다.
     */
    Uint32 Renderer::FLandscapeSharedBuffers::GetLODCount() const {
        return static_cast<Uint32>(mLODRanges.size());
    }

    /**
     * @brief 한 LOD의 인덱스 구간을 반환합니다.
     */
    const Renderer::FLandscapeSharedBuffers::FLODRange& Renderer::FLandscapeSharedBuffers::GetLODRange(Uint32 LOD) const {
        return mLODRanges[LOD];
    }

    /**
     * @brief 공유 인덱스 버퍼를 입력 조립기에 묶습니다.
     */
    void Renderer::FLandscapeSharedBuffers::Bind(ID3D11DeviceContext* Context) const {
        mIndexBuffer.Bind(Context);
    }

}
