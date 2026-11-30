/**
 * @file ALandscape.h
 * @brief 하이트맵 지형의 설정과 하이트맵을 소유하고 지형 컴포넌트를 배치하는 액터입니다.
 * @ingroup Engine
 */

#pragma once

#include "Asset/FHeightmap.h"
#include "Core/Literals/QuantityTypes.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/AActor.h"
#include "ALandscape.generated.h"

namespace Engine {

    class ULandscapeComponent;

    /**
     * @brief 하이트맵과 지형 설정을 소유하고, 지형을 같은 크기의 ULandscapeComponent로 나누어 배치하는 액터입니다.
     * @details 언리얼 ALandscapeProxy의 간소화 버전입니다. 지형은 ComponentCountX × ComponentCountY개의 컴포넌트로 나뉘며,
     *          컴포넌트 하나는 NumSubsections × NumSubsections개의 서브섹션(각 SubsectionSizeQuads × SubsectionSizeQuads 쿼드)으로 이루어집니다.
     *          언리얼과 같이 지형 로컬 원점은 첫 정점이며, 컴포넌트는 SectionBase로 자기 위치를 가집니다.
     *
     *          언리얼과 달리 컴포넌트마다 하이트맵 텍스처를 두지 않고, 액터가 CPU 하이트맵 하나를 보관해 모든 컴포넌트가 참조합니다.
     *          하이트맵·섹션 크기·섹션 구성·컴포넌트 수는 생성할 때 정하며 이후에는 바꾸지 않습니다. 정점 간격·최대 높이·머티리얼은 바꿀 수 있습니다.
     * @ingroup Engine
     */
    UCLASS()
    class ALandscape final : public Engine::AActor {
        GENERATED_BODY()

    public:
        /**
         * @brief 지형 한 축의 최대 컴포넌트 수입니다.
         */
        static constexpr Uint32 MaxComponentCount{64};

    public:
        /**
         * @brief 간격 1m, 최대 높이 512m(언리얼 기본 스케일 Z 100과 같은 범위), 64쿼드 섹션, 컴포넌트당 1×1 섹션, 컴포넌트 1개이고 하이트맵이 없는 지형 액터를 구성합니다.
         */
        ALandscape();

        /**
         * @brief 지형 액터를 정리합니다.
         */
        ~ALandscape() override;

    public:
        /**
         * @brief 지형 컴포넌트가 따라갈 루트 컴포넌트를 추가합니다.
         * @return 컴포넌트가 없던 액터에 추가하면 true입니다.
         */
        bool InitializeDefaultComponents() override;

        /**
         * @brief 현재 설정에 맞게 지형 컴포넌트를 만듭니다.
         * @details 새 랜드스케이프를 만들 때 한 번 호출합니다. 컴포넌트는 행 우선 순서로 LandscapeComponent_X_Y 이름을 가집니다.
         * @return 지형 컴포넌트가 없던 액터에 모든 컴포넌트를 추가하면 true입니다.
         */
        bool CreateComponents();

        /**
         * @brief 이 액터가 소유한 지형 컴포넌트를 반환합니다.
         * @return 지형 컴포넌트의 비소유 주소 목록입니다.
         */
        Core::TArray<Engine::ULandscapeComponent*> GetLandscapeComponents() const;

        /**
         * @brief 하이트맵의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며, 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetHeightmapPath() const;

        /**
         * @brief 하이트맵 경로를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
         * @param Path 콘텐츠 폴더 기준의 16bit 흑백 PNG 경로입니다.
         * @return 반영하면 true입니다.
         */
        bool SetHeightmapPath(const Core::FString& Path);

        /**
         * @brief 서브섹션 한 변의 쿼드 수를 반환합니다.
         * @return 8부터 256 사이의 2의 거듭제곱입니다.
         */
        Uint32 GetSubsectionSizeQuads() const;

        /**
         * @brief 서브섹션 한 변의 쿼드 수를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
         * @details 언리얼 새 랜드스케이프 창의 섹션 크기에 대응합니다. 언리얼의 2^n - 1 대신 Geo-mipmapping에 맞는 2^n 쿼드를 사용합니다.
         * @param SubsectionSizeQuads LandscapeDataAccess::IsValidSubsectionSizeQuads를 만족하는 쿼드 수입니다.
         * @return 반영하면 true입니다.
         */
        bool SetSubsectionSizeQuads(Uint32 SubsectionSizeQuads);

        /**
         * @brief 컴포넌트 한 축의 서브섹션 수를 반환합니다.
         * @return 1 또는 2입니다.
         */
        Uint32 GetNumSubsections() const;

        /**
         * @brief 컴포넌트 한 축의 서브섹션 수를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
         * @details 언리얼 새 랜드스케이프 창의 컴포넌트별 섹션(1×1 또는 2×2)에 대응합니다.
         * @param NumSubsections 1 또는 2입니다.
         * @return 반영하면 true입니다.
         */
        bool SetNumSubsections(Uint32 NumSubsections);

        /**
         * @brief X축 컴포넌트 수를 반환합니다.
         * @return X축 컴포넌트 수입니다.
         */
        Uint32 GetComponentCountX() const;

        /**
         * @brief X축 컴포넌트 수를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
         * @param ComponentCountX 1 이상 MaxComponentCount 이하입니다.
         * @return 반영하면 true입니다.
         */
        bool SetComponentCountX(Uint32 ComponentCountX);

        /**
         * @brief Y축 컴포넌트 수를 반환합니다.
         * @return Y축 컴포넌트 수입니다.
         */
        Uint32 GetComponentCountY() const;

        /**
         * @brief Y축 컴포넌트 수를 지정합니다. 지형 컴포넌트를 만든 뒤에는 바꿀 수 없습니다.
         * @param ComponentCountY 1 이상 MaxComponentCount 이하입니다.
         * @return 반영하면 true입니다.
         */
        bool SetComponentCountY(Uint32 ComponentCountY);

        /**
         * @brief 컴포넌트 한 변의 쿼드 수를 반환합니다.
         * @return 서브섹션 쿼드 수 × 서브섹션 수입니다.
         */
        Uint32 GetComponentSizeQuads() const;

        /**
         * @brief 이웃한 정점 사이의 수평 간격을 반환합니다.
         * @return 정점 간격입니다.
         */
        Core::FLength GetCellSize() const;

        /**
         * @brief 정점 간격을 바꾸고 지형 컴포넌트의 메시를 다시 만듭니다.
         * @param CellSize 0보다 큰 정점 간격입니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetCellSize(Core::FLength CellSize);

        /**
         * @brief 하이트맵 값 65535에 대응하는 높이를 반환합니다.
         * @return 지형의 최대 높이입니다.
         */
        Core::FLength GetMaxHeight() const;

        /**
         * @brief 최대 높이를 바꾸고 지형 컴포넌트의 메시를 다시 만듭니다.
         * @param MaxHeight 0 이상의 높이입니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetMaxHeight(Core::FLength MaxHeight);

        /**
         * @brief 모든 지형 컴포넌트에 적용하는 머티리얼의 콘텐츠 경로를 반환합니다.
         * @return 머티리얼 경로이며, 비어 있으면 기본 머티리얼을 사용합니다.
         */
        const Core::FString& GetLandscapeMaterialPath() const;

        /**
         * @brief 모든 지형 컴포넌트에 적용하는 머티리얼을 바꿉니다.
         * @details 언리얼 ALandscapeProxy::LandscapeMaterial에 대응합니다.
         * @param Path 머티리얼의 콘텐츠 경로이며, 비우면 기본 머티리얼을 사용합니다.
         * @return 모든 컴포넌트에 반영하면 true입니다. 실패하면 기존 머티리얼을 유지합니다.
         */
        bool SetLandscapeMaterialPath(const Core::FString& Path);

        /**
         * @brief 지형 컴포넌트가 메시를 만들 때 사용하는 하이트맵을 반환하며, 아직 읽지 않았으면 읽습니다.
         * @return 하이트맵의 비소유 주소이며, 경로가 비었거나 읽을 수 없으면 nullptr입니다.
         */
        const Asset::FHeightmap* GetHeightmap();

    private:
        /**
         * @brief 지형 컴포넌트가 하나라도 있는지 반환합니다.
         * @return 지형 컴포넌트가 있으면 true입니다.
         */
        bool HasLandscapeComponents() const;

        /**
         * @brief 월드에 등록된 지형 컴포넌트의 메시를 모두 다시 만듭니다.
         */
        void RebuildComponents();

    private:
        /**
         * @brief 콘텐츠 폴더 기준의 하이트맵 경로입니다.
         */
        UPROPERTY(Serialize, ReadOnly, Category = "Landscape", Getter = GetHeightmapPath, Setter = SetHeightmapPath)
        Core::FString mHeightmapPath{};

        /**
         * @brief 서브섹션 한 변의 쿼드 수입니다.
         */
        UPROPERTY(Serialize, ReadOnly, Category = "Landscape", Getter = GetSubsectionSizeQuads, Setter = SetSubsectionSizeQuads)
        Uint32 mSubsectionSizeQuads{64};

        /**
         * @brief 컴포넌트 한 축의 서브섹션 수입니다.
         */
        UPROPERTY(Serialize, ReadOnly, Category = "Landscape", Getter = GetNumSubsections, Setter = SetNumSubsections)
        Uint32 mNumSubsections{1};

        /**
         * @brief X축 컴포넌트 수입니다.
         */
        UPROPERTY(Serialize, ReadOnly, Category = "Landscape", Getter = GetComponentCountX, Setter = SetComponentCountX)
        Uint32 mComponentCountX{1};

        /**
         * @brief Y축 컴포넌트 수입니다.
         */
        UPROPERTY(Serialize, ReadOnly, Category = "Landscape", Getter = GetComponentCountY, Setter = SetComponentCountY)
        Uint32 mComponentCountY{1};

        /**
         * @brief 이웃한 정점 사이의 수평 간격입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Landscape", Getter = GetCellSize, Setter = SetCellSize)
        Core::FLength mCellSize{};

        /**
         * @brief 하이트맵 값 65535에 대응하는 높이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Landscape", Getter = GetMaxHeight, Setter = SetMaxHeight)
        Core::FLength mMaxHeight{};

        /**
         * @brief 모든 지형 컴포넌트에 적용하는 머티리얼의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Landscape", Name = "LandscapeMaterial", Meta = (AssetType = "Material", EmptyLabel = "Use default material"), Getter = GetLandscapeMaterialPath, Setter = SetLandscapeMaterialPath)
        Core::FString mLandscapeMaterialPath{};

        /**
         * @brief 마지막으로 읽은 하이트맵입니다.
         */
        Asset::FHeightmap mHeightmap{};

        /**
         * @brief mHeightmap을 읽은 경로이며, 현재 경로와 다르면 다시 읽습니다.
         */
        Core::FString mLoadedHeightmapPath{};

        /**
         * @brief mLoadedHeightmapPath를 읽는 데 성공했는지 나타냅니다.
         */
        bool mHeightmapLoaded{};
    };

}
