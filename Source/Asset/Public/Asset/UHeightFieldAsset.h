/**
 * @file UHeightFieldAsset.h
 * @brief 지형 컴포넌트별 사전 쿠킹된 PhysX 높이 필드 바이너리를 보관하는 에셋입니다.
 * @ingroup Asset
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "CoreUObject/UObject.h"

#include <span>

#include "UHeightFieldAsset.generated.h"

namespace Asset {

    /**
     * @brief 지형 컴포넌트 하나의 사전 쿠킹된 PhysX 높이 필드 바이너리 항목입니다.
     * @ingroup Asset
     */
    struct FCookedHeightFieldComponent {
        Uint32 mSectionBaseX{};
        Uint32 mSectionBaseY{};
        Core::TArray<Uint8> mCookedData{};
    };

    /**
     * @brief 지형 전체 컴포넌트의 사전 쿠킹된 PhysX 높이 필드 바이너리를 순수 바이너리 에셋으로 저장·조회합니다.
     * @ingroup Asset
     */
    UCLASS()
    class UHeightFieldAsset : public CoreUObject::UObject {
        GENERATED_BODY()

    public:
        /**
         * @brief 비어 있는 하이트필드 에셋을 구성합니다.
         */
        UHeightFieldAsset();

        /**
         * @brief 하이트필드 에셋을 정리합니다.
         */
        ~UHeightFieldAsset() override;

    public:
        /**
         * @brief 쿠킹에 사용한 지형 격자 구성 메타데이터를 설정하고 기존 컴포넌트 데이터를 비웁니다.
         */
        void SetLayout(Uint32 SubsectionSizeQuads, Uint32 NumSubsections, Uint32 ComponentCountX, Uint32 ComponentCountY, bool Flat);

        /**
         * @brief 컴포넌트 하나의 쿠킹된 PhysX 높이 필드 바이너리를 추가합니다.
         * @return 유효한 비어 있지 않은 바이너리면 true입니다.
         */
        bool AddComponent(Uint32 SectionBaseX, Uint32 SectionBaseY, Core::TArray<Uint8> CookedData);

        /**
         * @brief 지정한 지형 격자 구성과 이 에셋이 일치하는지 확인합니다.
         */
        bool MatchesLayout(Uint32 SubsectionSizeQuads, Uint32 NumSubsections, Uint32 ComponentCountX, Uint32 ComponentCountY, bool Flat) const;

        /**
         * @brief 지정한 SectionBase에 해당하는 사전 쿠킹 바이트 뷰를 반환합니다.
         * @return 찾지 못하면 빈 뷰입니다.
         */
        std::span<const Uint8> FindComponentData(Uint32 SectionBaseX, Uint32 SectionBaseY) const;

        /** @brief 저장된 컴포넌트 수를 반환합니다. */
        std::size_t GetComponentCount() const;

        /** @brief 모든 컴포넌트의 쿠킹 바이트 합계를 반환합니다. */
        std::size_t GetTotalCookedBytes() const;

        /** @brief 하나 이상의 유효한 쿠킹 컴포넌트가 있는지 반환합니다. */
        bool IsValid() const;

        /**
         * @brief 에셋 메타데이터와 컴포넌트 쿠킹 바이트를 순수 바이너리 페이로드로 직렬화합니다.
         */
        bool SerializeBinary(Core::TArray<Uint8>& OutPayload, Core::FString& Error) const;

        /**
         * @brief 순수 바이너리 페이로드에서 에셋 메타데이터와 컴포넌트 쿠킹 바이트를 복원합니다.
         */
        bool DeserializeBinary(std::span<const Uint8> Payload, Core::FString& Error);

    private:
        Uint32 mSubsectionSizeQuads{};
        Uint32 mNumSubsections{};
        Uint32 mComponentCountX{};
        Uint32 mComponentCountY{};
        bool mFlat{};
        Core::TArray<Asset::FCookedHeightFieldComponent> mComponents{};
    };

}
