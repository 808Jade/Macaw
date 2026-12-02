/**
 * @file UHeightFieldAsset.cpp
 * @brief 지형 컴포넌트별 사전 쿠킹된 PhysX 높이 필드 바이너리 에셋의 구현입니다.
 * @ingroup Asset
 */

#include "Asset/UHeightFieldAsset.h"

#include <cstring>
#include <limits>
#include <utility>

namespace Asset {

    namespace {
        constexpr Core::TStaticArray<Uint8, 4> HeightFieldMagic{'M', 'C', 'H', 'F'};
        constexpr Uint32 HeightFieldFormatVersion{1};
        constexpr Uint32 MaxCookedComponents{64 * 64};

        template <typename T>
        void AppendPod(Core::TArray<Uint8>& Buffer, const T& Value) {
            const std::size_t Offset{Buffer.size()};
            Buffer.resize(Offset + sizeof(T));
            std::memcpy(Buffer.data() + Offset, &Value, sizeof(T));
        }

        template <typename T>
        bool ReadPod(std::span<const Uint8> Payload, std::size_t& Offset, T& OutValue) {
            if (Offset + sizeof(T) > Payload.size()) {
                return false;
            }

            std::memcpy(&OutValue, Payload.data() + Offset, sizeof(T));
            Offset += sizeof(T);

            return true;
        }
    }

    Asset::UHeightFieldAsset::UHeightFieldAsset() = default;
    Asset::UHeightFieldAsset::~UHeightFieldAsset() = default;

    void Asset::UHeightFieldAsset::SetLayout(Uint32 SubsectionSizeQuads, Uint32 NumSubsections, Uint32 ComponentCountX, Uint32 ComponentCountY, bool Flat) {
        mSubsectionSizeQuads = SubsectionSizeQuads;
        mNumSubsections = NumSubsections;
        mComponentCountX = ComponentCountX;
        mComponentCountY = ComponentCountY;
        mFlat = Flat;
        mComponents.clear();
    }

    bool Asset::UHeightFieldAsset::AddComponent(Uint32 SectionBaseX, Uint32 SectionBaseY, Core::TArray<Uint8> CookedData) {
        if (CookedData.empty() || CookedData.size() > static_cast<std::size_t>(std::numeric_limits<Uint32>::max())) {
            return false;
        }

        mComponents.push_back({SectionBaseX, SectionBaseY, std::move(CookedData)});

        return true;
    }

    bool Asset::UHeightFieldAsset::MatchesLayout(Uint32 SubsectionSizeQuads, Uint32 NumSubsections, Uint32 ComponentCountX, Uint32 ComponentCountY, bool Flat) const {
        return IsValid() &&
            mSubsectionSizeQuads == SubsectionSizeQuads &&
            mNumSubsections == NumSubsections &&
            mComponentCountX == ComponentCountX &&
            mComponentCountY == ComponentCountY &&
            mFlat == Flat;
    }

    std::span<const Uint8> Asset::UHeightFieldAsset::FindComponentData(Uint32 SectionBaseX, Uint32 SectionBaseY) const {
        for (const Asset::FCookedHeightFieldComponent& Entry : mComponents) {
            if (Entry.mSectionBaseX == SectionBaseX && Entry.mSectionBaseY == SectionBaseY) {
                return Entry.mCookedData;
            }
        }

        return {};
    }

    std::size_t Asset::UHeightFieldAsset::GetComponentCount() const {
        return mComponents.size();
    }

    std::size_t Asset::UHeightFieldAsset::GetTotalCookedBytes() const {
        std::size_t Total{};

        for (const Asset::FCookedHeightFieldComponent& Entry : mComponents) {
            Total += Entry.mCookedData.size();
        }

        return Total;
    }

    bool Asset::UHeightFieldAsset::IsValid() const {
        return mSubsectionSizeQuads > 0 && mNumSubsections > 0 && mComponentCountX > 0 && mComponentCountY > 0 && !mComponents.empty();
    }

    bool Asset::UHeightFieldAsset::SerializeBinary(Core::TArray<Uint8>& OutPayload, Core::FString& Error) const {
        OutPayload.clear();
        Error.clear();

        if (!IsValid() || mComponents.size() > MaxCookedComponents) {
            Error = "Invalid height field asset layout or component count";
            return false;
        }

        OutPayload.reserve(32 + GetTotalCookedBytes() + mComponents.size() * 12);

        for (Uint8 Byte : HeightFieldMagic) {
            OutPayload.push_back(Byte);
        }

        AppendPod(OutPayload, HeightFieldFormatVersion);
        AppendPod(OutPayload, mSubsectionSizeQuads);
        AppendPod(OutPayload, mNumSubsections);
        AppendPod(OutPayload, mComponentCountX);
        AppendPod(OutPayload, mComponentCountY);

        const Uint8 FlatFlag{mFlat ? Uint8{1} : Uint8{0}};
        AppendPod(OutPayload, FlatFlag);

        const Uint32 Count{static_cast<Uint32>(mComponents.size())};
        AppendPod(OutPayload, Count);

        for (const Asset::FCookedHeightFieldComponent& Entry : mComponents) {
            if (Entry.mCookedData.empty() || Entry.mCookedData.size() > static_cast<std::size_t>(std::numeric_limits<Uint32>::max())) {
                OutPayload.clear();
                Error = "Invalid cooked height field component data";
                return false;
            }

            AppendPod(OutPayload, Entry.mSectionBaseX);
            AppendPod(OutPayload, Entry.mSectionBaseY);

            const Uint32 ByteSize{static_cast<Uint32>(Entry.mCookedData.size())};
            AppendPod(OutPayload, ByteSize);

            const std::size_t Offset{OutPayload.size()};
            OutPayload.resize(Offset + Entry.mCookedData.size());
            std::memcpy(OutPayload.data() + Offset, Entry.mCookedData.data(), Entry.mCookedData.size());
        }

        return true;
    }

    bool Asset::UHeightFieldAsset::DeserializeBinary(std::span<const Uint8> Payload, Core::FString& Error) {
        Error.clear();

        std::size_t Offset{};
        Core::TStaticArray<Uint8, 4> Magic{};

        if (Payload.size() < Magic.size()) {
            Error = "Truncated height field asset payload";
            return false;
        }

        std::memcpy(Magic.data(), Payload.data(), Magic.size());
        Offset += Magic.size();

        Uint32 Version{};
        Uint32 SubsectionSizeQuads{};
        Uint32 NumSubsections{};
        Uint32 ComponentCountX{};
        Uint32 ComponentCountY{};
        Uint8 FlatFlag{};
        Uint32 Count{};

        if (Magic != HeightFieldMagic ||
            !ReadPod(Payload, Offset, Version) || Version != HeightFieldFormatVersion ||
            !ReadPod(Payload, Offset, SubsectionSizeQuads) ||
            !ReadPod(Payload, Offset, NumSubsections) ||
            !ReadPod(Payload, Offset, ComponentCountX) ||
            !ReadPod(Payload, Offset, ComponentCountY) ||
            !ReadPod(Payload, Offset, FlatFlag) ||
            !ReadPod(Payload, Offset, Count) ||
            Count == 0 || Count > MaxCookedComponents) {
            Error = "Invalid height field asset header or version";
            return false;
        }

        Core::TArray<Asset::FCookedHeightFieldComponent> Loaded{};
        Loaded.reserve(Count);

        for (Uint32 Index{}; Index < Count; ++Index) {
            Uint32 SectionBaseX{};
            Uint32 SectionBaseY{};
            Uint32 ByteSize{};

            if (!ReadPod(Payload, Offset, SectionBaseX) ||
                !ReadPod(Payload, Offset, SectionBaseY) ||
                !ReadPod(Payload, Offset, ByteSize) ||
                ByteSize == 0 || Offset + ByteSize > Payload.size()) {
                Error = "Truncated cooked height field component entry";
                return false;
            }

            Core::TArray<Uint8> Bytes(ByteSize);
            std::memcpy(Bytes.data(), Payload.data() + Offset, ByteSize);
            Offset += ByteSize;

            Loaded.push_back({SectionBaseX, SectionBaseY, std::move(Bytes)});
        }

        if (Offset != Payload.size()) {
            Error = "Unexpected trailing bytes in height field asset";
            return false;
        }

        mSubsectionSizeQuads = SubsectionSizeQuads;
        mNumSubsections = NumSubsections;
        mComponentCountX = ComponentCountX;
        mComponentCountY = ComponentCountY;
        mFlat = FlatFlag != 0;
        mComponents = std::move(Loaded);

        return IsValid();
    }

}
