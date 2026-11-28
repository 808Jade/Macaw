/**
 * @file ULandscapeComponent.h
 * @brief 하이트맵으로 만든 지형 메시를 그리는 컴포넌트입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Core/Literals/QuantityTypes.h"
#include "Engine/Component/UMeshComponent.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/EPrimitiveType.h"
#include "Engine/ESplatDebugMode.h"
#include "Engine/ESplatTilingSpace.h"
#include "Engine/FPrimitiveSceneProxy.h"

#include <memory>

#include "ULandscapeComponent.generated.h"

namespace Asset {
    class UMaterial;
    class UTexture2D;
}

namespace Engine {

    /**
     * @brief 8비트 또는 16비트 PNG 하이트맵에서 지형 메시와 정적 충돌 셋업을 만드는 컴포넌트입니다.
     * @details 하이트맵 경로와 크기 설정을 저장하며, 월드에 에셋 관리자가 연결되면 메시와 충돌 셋업을 다시 만듭니다.
     *          정적 충돌에는 원본 높이 샘플로 만든 높이 필드를 우선 사용합니다.
     *          높이 필드를 붙일 수 없으면 지형 메시의 정점과 인덱스로 만든 삼각형 메시를 사용합니다.
     * @ingroup Engine
     */
    UCLASS()
    class ULandscapeComponent final : public Engine::UMeshComponent {
        GENERATED_BODY()

    public:
        /**
         * @brief 간격 1m, 최대 높이 20m이고 하이트맵이 없는 컴포넌트를 구성합니다.
         */
        ULandscapeComponent();

        /**
         * @brief 소유한 지형 메시를 해제합니다.
         */
        ~ULandscapeComponent() override;

    public:
        /**
         * @brief 기본 프리미티브 종류를 반환합니다.
         * @return 항상 Cube이며, 지형 메시가 없으면 렌더 상태를 만들지 않으므로 그려지지 않습니다.
         */
        Engine::EPrimitiveType GetPrimitiveType() const override;

        /**
         * @brief 하이트맵의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며, 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetHeightmapPath() const;

        /**
         * @brief 하이트맵을 바꾸고 지형 메시를 다시 만듭니다.
         * @param Path 콘텐츠 폴더 기준의 PNG 경로입니다. 비우면 지형을 제거합니다.
         * @return 반영하면 true입니다. 월드에서 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetHeightmapPath(const Core::FString& Path);

        /**
         * @brief 이웃한 정점 사이의 수평 간격을 반환합니다.
         * @return 정점 간격입니다.
         */
        Core::FLength GetCellSize() const;

        /**
         * @brief 정점 간격을 바꾸고 지형 메시를 다시 만듭니다.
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
         * @brief 최대 높이를 바꾸고 지형 메시를 다시 만듭니다.
         * @param MaxHeight 0 이상의 높이입니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetMaxHeight(Core::FLength MaxHeight);

        /**
         * @brief 만들어진 지형 메시를 반환합니다.
         * @return 컴포넌트가 소유한 메시의 비소유 주소이며, 지형이 없으면 nullptr입니다.
         */
        Asset::UStaticMesh* GetStaticMesh() const override;

        /**
         * @brief 지형의 CPU 메시 데이터를 반환합니다.
         * @return 지형이 없으면 빈 데이터의 참조입니다.
         */
        const Asset::FMeshData& GetMeshData() const override;

        /**
         * @brief 지형의 정적 충돌 형상을 담은 바디 셋업을 반환합니다.
         * @return 지형 메시가 없으면 nullptr입니다.
         */
        const PhysicsRuntime::UBodySetup* GetBodySetup() const override;

        /**
         * @brief 현재 설정으로 하이트맵을 읽어 지형 메시를 다시 만듭니다.
         * @return 하이트맵 경로가 비어 있거나 메시를 만들면 true입니다.
         */
        bool ResolveMesh() override;

        /**
         * @brief 그릴 지형 메시가 있는지 반환합니다.
         * @return 지형 메시가 있으면 true입니다.
         */
        bool ShouldCreateRenderState() const override;

        /**
         * @brief 스플랫 맵(네 레이어 가중치 RGBA) 텍스처의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetSplatMapPath() const;

        /**
         * @brief 스플랫 맵(네 레이어 가중치 RGBA) 텍스처를 바꿉니다.
         * @param Path 콘텐츠 폴더 기준의 이미지 경로입니다. 비우면 중립 기본 텍스처를 씁니다.
         * @return 반영하면 true입니다. 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetSplatMapPath(const Core::FString& Path);

        /**
         * @brief 레이어 0 Albedo 텍스처의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetLayer0AlbedoPath() const;

        /**
         * @brief 레이어 0 Albedo 텍스처를 바꿉니다.
         * @param Path 콘텐츠 폴더 기준의 이미지 경로입니다. 비우면 중립 기본 텍스처를 씁니다.
         * @return 반영하면 true입니다. 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetLayer0AlbedoPath(const Core::FString& Path);

        /**
         * @brief 레이어 1 Albedo 텍스처의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetLayer1AlbedoPath() const;

        /**
         * @brief 레이어 1 Albedo 텍스처를 바꿉니다.
         * @param Path 콘텐츠 폴더 기준의 이미지 경로입니다. 비우면 중립 기본 텍스처를 씁니다.
         * @return 반영하면 true입니다. 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetLayer1AlbedoPath(const Core::FString& Path);

        /**
         * @brief 레이어 2 Albedo 텍스처의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetLayer2AlbedoPath() const;

        /**
         * @brief 레이어 2 Albedo 텍스처를 바꿉니다.
         * @param Path 콘텐츠 폴더 기준의 이미지 경로입니다. 비우면 중립 기본 텍스처를 씁니다.
         * @return 반영하면 true입니다. 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetLayer2AlbedoPath(const Core::FString& Path);

        /**
         * @brief 레이어 3 Albedo 텍스처의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetLayer3AlbedoPath() const;

        /**
         * @brief 레이어 3 Albedo 텍스처를 바꿉니다.
         * @param Path 콘텐츠 폴더 기준의 이미지 경로입니다. 비우면 중립 기본 텍스처를 씁니다.
         * @return 반영하면 true입니다. 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetLayer3AlbedoPath(const Core::FString& Path);

        /**
         * @brief 레이어 0 노멀 텍스처의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetLayer0NormalPath() const;

        /**
         * @brief 레이어 0 노멀 텍스처를 바꿉니다.
         * @param Path 콘텐츠 폴더 기준의 이미지 경로입니다. 비우면 중립 기본 텍스처를 씁니다.
         * @return 반영하면 true입니다. 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetLayer0NormalPath(const Core::FString& Path);

        /**
         * @brief 레이어 1 노멀 텍스처의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetLayer1NormalPath() const;

        /**
         * @brief 레이어 1 노멀 텍스처를 바꿉니다.
         * @param Path 콘텐츠 폴더 기준의 이미지 경로입니다. 비우면 중립 기본 텍스처를 씁니다.
         * @return 반영하면 true입니다. 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetLayer1NormalPath(const Core::FString& Path);

        /**
         * @brief 레이어 2 노멀 텍스처의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetLayer2NormalPath() const;

        /**
         * @brief 레이어 2 노멀 텍스처를 바꿉니다.
         * @param Path 콘텐츠 폴더 기준의 이미지 경로입니다. 비우면 중립 기본 텍스처를 씁니다.
         * @return 반영하면 true입니다. 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetLayer2NormalPath(const Core::FString& Path);

        /**
         * @brief 레이어 3 노멀 텍스처의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetLayer3NormalPath() const;

        /**
         * @brief 레이어 3 노멀 텍스처를 바꿉니다.
         * @param Path 콘텐츠 폴더 기준의 이미지 경로입니다. 비우면 중립 기본 텍스처를 씁니다.
         * @return 반영하면 true입니다. 파일을 읽을 수 없으면 false이며 기존 값을 유지합니다.
         */
        bool SetLayer3NormalPath(const Core::FString& Path);

        /**
         * @brief 레이어 0 반복 길이를 반환합니다.
         */
        Core::FLength GetTileLength0() const;

        /**
         * @brief 레이어 0 반복 길이를 바꿉니다.
         */
        bool SetTileLength0(Core::FLength Length);

        /**
         * @brief 레이어 1 반복 길이를 반환합니다.
         */
        Core::FLength GetTileLength1() const;

        /**
         * @brief 레이어 1 반복 길이를 바꿉니다.
         */
        bool SetTileLength1(Core::FLength Length);

        /**
         * @brief 레이어 2 반복 길이를 반환합니다.
         */
        Core::FLength GetTileLength2() const;

        /**
         * @brief 레이어 2 반복 길이를 바꿉니다.
         */
        bool SetTileLength2(Core::FLength Length);

        /**
         * @brief 레이어 3 반복 길이를 반환합니다.
         */
        Core::FLength GetTileLength3() const;

        /**
         * @brief 레이어 3 반복 길이를 바꿉니다.
         */
        bool SetTileLength3(Core::FLength Length);

        /**
         * @brief 레이어 타일링 UV를 구하는 좌표 공간을 반환합니다.
         */
        Engine::ESplatTilingSpace GetTilingSpace() const;

        /**
         * @brief 레이어 타일링 UV를 구하는 좌표 공간을 바꿉니다.
         * @return 값이 유효하면 true입니다.
         */
        bool SetTilingSpace(Engine::ESplatTilingSpace Space);

        /**
         * @brief 스플랫 디버그 표시 방식을 반환합니다.
         */
        Engine::ESplatDebugMode GetSplatDebugMode() const;

        /**
         * @brief 스플랫 디버그 표시 방식을 바꿉니다.
         * @return 값이 유효하면 true입니다.
         */
        bool SetSplatDebugMode(Engine::ESplatDebugMode Mode);

        /**
         * @brief 컴포넌트의 현재 상태를 복사한 프록시를 만들고, 머티리얼이 없으면 SplatBasic 머티리얼을, 스플랫 텍스처와 상수를 채웁니다.
         * @return 렌더러에 전달할 프리미티브 프록시입니다.
         */
        Engine::FPrimitiveSceneProxy CreateSceneProxy() const override;

        /**
         * @brief 레이어 텍스처 한 번 반복의 길이(m)를 반환합니다.
         * @param Layer 레이어 번호 0~3입니다.
         * @return 반복 길이이며 범위 밖 번호이면 0입니다.
         */
        Core::FLength GetTileLength(Index_t Layer) const;

        /**
         * @brief 레이어 텍스처 한 번 반복의 길이(m)를 바꿉니다.
         * @param Layer 레이어 번호 0~3입니다.
         * @param Length 0보다 큰 길이입니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetTileLength(Index_t Layer, Core::FLength Length);


    private:
        /**
         * @brief 지정한 하이트맵과 현재 크기 설정으로 지형 메시를 만듭니다.
         * @param Path 콘텐츠 폴더 기준의 PNG 경로입니다.
         * @return 성공하면 true입니다. 실패하면 false이며 기존 메시를 바꾸지 않습니다.
         */
        bool BuildMesh(const Core::FString& Path);

        /**
         * @brief 텍스처 슬롯 하나의 경로를 검증해 바꾸고 텍스처를 다시 해석합니다.
         * @param Slot 0 스플랫 맵, 1~4 레이어 Albedo, 5~8 레이어 노멀입니다.
         * @param Path 콘텐츠 폴더 기준 경로이며 비우면 기본 텍스처입니다.
         * @return 반영하면 true입니다. 에셋 관리자가 있는데 파일을 읽을 수 없으면 false입니다.
         */
        bool SetTexturePathAt(Index_t Slot, const Core::FString& Path);

        /**
         * @brief 저장된 경로로 스플랫 텍스처 아홉 장을 에셋 관리자에서 다시 읽습니다.
         */
        void ResolveSplatTextures();

        /**
         * @brief 슬롯 번호에 해당하는 경로 멤버를 반환합니다.
         */
        Core::FString& PathSlot(Index_t Slot);

        /**
         * @brief 머티리얼이 없을 때 쓰는 SplatBasic 머티리얼을 처음 필요할 때 만들어 반환합니다.
         */
        Asset::UMaterial* GetFallbackMaterial() const;

    private:
        /**
         * @brief 콘텐츠 폴더 기준의 하이트맵 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Landscape", Getter = GetHeightmapPath, Setter = SetHeightmapPath)
        Core::FString mHeightmapPath{};

        /**
         * @brief 정점 사이의 수평 간격입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Landscape", Getter = GetCellSize, Setter = SetCellSize)
        Core::FLength mCellSize{};

        /**
         * @brief 하이트맵 최댓값에 대응하는 높이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Landscape", Getter = GetMaxHeight, Setter = SetMaxHeight)
        Core::FLength mMaxHeight{};

        /**
         * @brief 스플랫 맵(네 레이어 가중치 RGBA) 텍스처의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "SplatMap", Meta = (AssetType = "Texture", EmptyLabel = "Default"), Getter = GetSplatMapPath, Setter = SetSplatMapPath)
        Core::FString mSplatMapPath{};

        /**
         * @brief 레이어 0 Albedo 텍스처의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer0Albedo", Meta = (AssetType = "Texture", EmptyLabel = "Default"), Getter = GetLayer0AlbedoPath, Setter = SetLayer0AlbedoPath)
        Core::FString mLayer0AlbedoPath{};

        /**
         * @brief 레이어 1 Albedo 텍스처의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer1Albedo", Meta = (AssetType = "Texture", EmptyLabel = "Default"), Getter = GetLayer1AlbedoPath, Setter = SetLayer1AlbedoPath)
        Core::FString mLayer1AlbedoPath{};

        /**
         * @brief 레이어 2 Albedo 텍스처의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer2Albedo", Meta = (AssetType = "Texture", EmptyLabel = "Default"), Getter = GetLayer2AlbedoPath, Setter = SetLayer2AlbedoPath)
        Core::FString mLayer2AlbedoPath{};

        /**
         * @brief 레이어 3 Albedo 텍스처의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer3Albedo", Meta = (AssetType = "Texture", EmptyLabel = "Default"), Getter = GetLayer3AlbedoPath, Setter = SetLayer3AlbedoPath)
        Core::FString mLayer3AlbedoPath{};

        /**
         * @brief 레이어 0 노멀 텍스처의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer0Normal", Meta = (AssetType = "Texture", EmptyLabel = "Default"), Getter = GetLayer0NormalPath, Setter = SetLayer0NormalPath)
        Core::FString mLayer0NormalPath{};

        /**
         * @brief 레이어 1 노멀 텍스처의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer1Normal", Meta = (AssetType = "Texture", EmptyLabel = "Default"), Getter = GetLayer1NormalPath, Setter = SetLayer1NormalPath)
        Core::FString mLayer1NormalPath{};

        /**
         * @brief 레이어 2 노멀 텍스처의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer2Normal", Meta = (AssetType = "Texture", EmptyLabel = "Default"), Getter = GetLayer2NormalPath, Setter = SetLayer2NormalPath)
        Core::FString mLayer2NormalPath{};

        /**
         * @brief 레이어 3 노멀 텍스처의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer3Normal", Meta = (AssetType = "Texture", EmptyLabel = "Default"), Getter = GetLayer3NormalPath, Setter = SetLayer3NormalPath)
        Core::FString mLayer3NormalPath{};

        /**
         * @brief 레이어 0 텍스처 한 번 반복의 길이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer0TileLength", Getter = GetTileLength0, Setter = SetTileLength0)
        Core::FLength mTileLength0{};

        /**
         * @brief 레이어 1 텍스처 한 번 반복의 길이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer1TileLength", Getter = GetTileLength1, Setter = SetTileLength1)
        Core::FLength mTileLength1{};

        /**
         * @brief 레이어 2 텍스처 한 번 반복의 길이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer2TileLength", Getter = GetTileLength2, Setter = SetTileLength2)
        Core::FLength mTileLength2{};

        /**
         * @brief 레이어 3 텍스처 한 번 반복의 길이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer3TileLength", Getter = GetTileLength3, Setter = SetTileLength3)
        Core::FLength mTileLength3{};

        /**
         * @brief 레이어 타일링 UV를 구하는 좌표 공간입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Getter = GetTilingSpace, Setter = SetTilingSpace)
        Engine::ESplatTilingSpace mTilingSpace{Engine::ESplatTilingSpace::Local};

        /**
         * @brief 최종 색 대신 보여 줄 스플랫 중간 값입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Getter = GetSplatDebugMode, Setter = SetSplatDebugMode)
        Engine::ESplatDebugMode mSplatDebugMode{Engine::ESplatDebugMode::None};

        /**
         * @brief 지형 메시입니다. 렌더 프록시가 주소를 참조하므로 한 번 만들면 객체를 유지하고 내용만 교체합니다.
         */
        std::unique_ptr<Asset::UStaticMesh> mLandscapeMesh{};

        /**
         * @brief 높이 필드의 원본 샘플과 대체 삼각형 메시 데이터를 보관하는 정적 충돌 셋업입니다.
         */
        std::unique_ptr<PhysicsRuntime::UBodySetup> mLandscapeBodySetup{};

        /**
         * @brief 현재 설정에 해당하는 지형 메시가 있는지 나타냅니다.
         */
        bool mHasMesh{};

        /**
         * @brief 슬롯별로 해석한 텍스처의 비소유 주소입니다. 소유는 에셋 관리자 캐시입니다.
         */
        Core::TStaticArray<CoreUObject::TObjectRef<Asset::UTexture2D>, 9> mTextures{};

        /**
         * @brief 머티리얼이 없을 때 쓰는 SplatBasic 머티리얼이며 처음 필요할 때 만듭니다.
         */
        mutable std::unique_ptr<Asset::UMaterial> mFallbackMaterial{};
    };

}
