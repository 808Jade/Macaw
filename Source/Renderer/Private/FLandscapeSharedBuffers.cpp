/**
 * @file FLandscapeSharedBuffers.cpp
 * @brief 같은 서브섹션 구성의 LandscapeComponent가 함께 쓰는 LOD별 인덱스 버퍼의 구현입니다.
 * @ingroup Renderer
 */

#include "Core/Types.h"
#include "FLandscapeSharedBuffers.h"
#include "Asset/LandscapeDataAccess.h"
#include "Core/Base/ErrorHandler.h"

#include <utility>

namespace Renderer {

    /**
     * @brief (SubsectionSizeQuads, NumSubsections)를 공유 버퍼 조회 키 하나로 묶습니다.
     */
    Uint64 Renderer::FLandscapeSharedBuffers::MakeKey(Uint32 SubsectionSizeQuads, Uint32 NumSubsections) {
        return (static_cast<Uint64>(SubsectionSizeQuads) << 32) | NumSubsections;
    }

    /**
     * @brief 네 변이 내부와 같은 LOD인 모든 LOD의 인덱스를 만들어 GPU 버퍼 하나에 올립니다.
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

            Asset::FLandscapeMeshBuilder::AppendLODIndices(SubsectionSizeQuads, NumSubsections, Asset::FLandscapeComponentLOD::MakeUniform(LOD), Indices);
            Ranges.push_back({FirstIndex, static_cast<Uint32>(Indices.size()) - FirstIndex});
        }

        RenderCore::TIndexBuffer<Uint32> IndexBuffer{};

        if (!IndexBuffer.Create(Device, Indices, Error)) {
            return false;
        }

        mSubsectionSizeQuads = SubsectionSizeQuads;
        mNumSubsections = NumSubsections;
        mIndexBuffer = std::move(IndexBuffer);
        mLODRanges = std::move(Ranges);
        mVariants.clear();

        return true;
    }

    /**
     * @brief 만든 LOD 단계 수를 반환합니다.
     */
    Uint32 Renderer::FLandscapeSharedBuffers::GetLODCount() const {
        return static_cast<Uint32>(mLODRanges.size());
    }

    /**
     * @brief LOD 조합을 그릴 인덱스 버퍼와 구간을 반환하며, 경계를 잇는 변형이 처음 쓰이면 만듭니다.
     */
    Renderer::FLandscapeSharedBuffers::FDrawRange Renderer::FLandscapeSharedBuffers::GetDrawRange(ID3D11Device* Device, const Asset::FLandscapeComponentLOD& LOD) {
        const FLODRange& Uniform{mLODRanges[LOD.mLOD]};
        const FDrawRange UniformRange{&mIndexBuffer, Uniform.mFirstIndex, Uniform.mIndexCount};

        if (LOD.HasUniformEdges()) {
            return UniformRange;
        }

        auto [Found, Inserted]{mVariants.try_emplace(LOD.MakeKey())};
        FVariant& Variant{Found->second};

        if (Inserted) {
            Core::TArray<Uint32> Indices{};
            Core::FString Error{};

            Asset::FLandscapeMeshBuilder::AppendLODIndices(mSubsectionSizeQuads, mNumSubsections, LOD, Indices);

            // 실패한 변형도 빈 버퍼로 남겨 다시 만들지 않고, 경계를 잇지 않은 LOD 구간으로 대신 그립니다.
            if (Variant.mIndexBuffer.Create(Device, Indices, Error)) {
                Variant.mIndexCount = static_cast<Uint32>(Indices.size());
            } else {
                Core::ErrorHandler::Report("Renderer", "Cannot create landscape stitching indices: " + Error, Core::ErrorHandler::EErrorLevel::Warning);
            }
        }

        return Variant.mIndexCount != 0 ? FDrawRange{&Variant.mIndexBuffer, 0, Variant.mIndexCount} : UniformRange;
    }

}
