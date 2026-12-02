/**
 * @file ALandscape.h
 * @brief 하이트맵 지형의 설정과 하이트맵을 소유하고 지형 컴포넌트를 배치하는 액터입니다.
 * @ingroup Engine
 */

#pragma once

#include "Asset/FHeightmap.h"
#include "Core/Literals/QuantityTypes.h"
#include "Core/Math/FTransform.h"
#include "Core/Math/FVector.h"
#include "Core/Math/FVector4.h"
#include "Core/ReflectionMacros.h"
#include "Core/Types.h"
#include "Engine/AActor.h"
#include "CoreUObject/TObjectRef.h"
#include "Engine/ESplatDebugMode.h"
#include "Engine/ESplatTilingSpace.h"
#include "Engine/FSplatSceneData.h"

#include <memory>

#include "ALandscape.generated.h"

namespace Asset {
    class UHeightFieldAsset;
    class UMaterial;
    class UTexture2D;
}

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
         * @brief 사전 쿠킹된 PhysX 하이트필드 에셋의 콘텐츠 경로를 반환합니다.
         * @return UTF-8 경로이며, 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetCookedHeightFieldPath() const;

        /**
         * @brief 사전 쿠킹된 PhysX 하이트필드 에셋 경로를 바꾸고 컴포넌트 물리 셋업을 갱신합니다.
         * @param Path 콘텐츠 폴더 기준의 HeightField 에셋(.masset) 경로이며, 비우면 즉석 쿠킹으로 되돌립니다.
         * @return 반영하면 true입니다.
         */
        bool SetCookedHeightFieldPath(const Core::FString& Path);

        /**
         * @brief 현재 지형 구성과 일치하는 사전 쿠킹 하이트필드 에셋을 로드해 반환합니다.
         * @return 경로가 비었거나 로드 실패 또는 지형 격자 구성이 다르면 nullptr입니다.
         */
        const Asset::UHeightFieldAsset* GetCookedHeightField() const;

        /**
         * @brief 현재 지형의 모든 컴포넌트를 PhysX 하이트필드 바이너리로 오프라인 쿠킹해 에셋으로 저장하고 연결합니다.
         * @param AssetPath 저장할 Content 기준 .masset 경로입니다.
         * @param Error 실패 원인을 기록할 출력 문자열입니다.
         * @param OutCookedBytes 성공 시 총 쿠킹 바이트 수를 받으며 필요 없으면 nullptr입니다.
         * @return 저장과 컴포넌트 연결까지 성공하면 true입니다.
         */
        bool CookHeightFieldAsset(const Core::FString& AssetPath, Core::FString& Error, std::size_t* OutCookedBytes = nullptr);

        /**
         * @brief LOD 0으로 그리는 최소 화면 크기를 반환합니다.
         * @return 화면 크기이며, 컴포넌트 경계 구 반지름을 화면 높이의 절반에 대한 비율로 나타낸 값입니다.
         */
        float GetLOD0ScreenSize() const;

        /**
         * @brief LOD 0으로 그리는 최소 화면 크기를 바꿉니다.
         * @param LOD0ScreenSize 0보다 큰 유한한 값입니다. 클수록 LOD 0 구간이 좁아집니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetLOD0ScreenSize(float LOD0ScreenSize);

        /**
         * @brief LOD 1 경계를 정하는 나눗값을 반환합니다.
         * @return LOD 1 경계 화면 크기 = LOD0ScreenSize ÷ 이 값입니다.
         */
        float GetLOD0DistributionSetting() const;

        /**
         * @brief LOD 1 경계를 정하는 나눗값을 바꿉니다.
         * @param LOD0DistributionSetting 1보다 큰 유한한 값입니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetLOD0DistributionSetting(float LOD0DistributionSetting);

        /**
         * @brief LOD 1 이후 경계마다 화면 크기를 나누는 값을 반환합니다.
         * @return LOD 분포 값입니다.
         */
        float GetLODDistributionSetting() const;

        /**
         * @brief LOD 1 이후 경계마다 화면 크기를 나누는 값을 바꿉니다.
         * @param LODDistributionSetting 1보다 큰 유한한 값입니다. 클수록 높은 LOD로 늦게 내려갑니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetLODDistributionSetting(float LODDistributionSetting);

        /**
         * @brief 강제로 사용할 LOD를 반환합니다.
         * @return 0 이상이면 강제 LOD이고, -1이면 화면 크기로 고릅니다.
         */
        Int32 GetForcedLOD() const;

        /**
         * @brief 강제로 사용할 LOD를 바꿉니다. 컴포넌트의 마지막 LOD보다 크면 마지막 LOD로 그립니다.
         * @param ForcedLOD -1(자동) 또는 0부터 FLandscapeMeshBuilder::MaxLODCount - 1까지입니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetForcedLOD(Int32 ForcedLOD);

        /**
         * @brief 강제 LOD를 체커보드로 번갈아 적용하는지 반환합니다.
         * @return 체커보드로 적용하면 true입니다.
         */
        bool GetForcedLODCheckerboard() const;

        /**
         * @brief 강제 LOD를 체커보드로 번갈아 적용할지 바꿉니다.
         * @details 켜면 ForcedLOD가 0 이상일 때 (컴포넌트 X + Y)가 짝수인 컴포넌트는 LOD 0, 홀수인 컴포넌트는 ForcedLOD로 그립니다.
         *          이웃 컴포넌트의 LOD가 항상 달라지므로 경계의 crack을 시연할 때 씁니다.
         * @param ForcedLODCheckerboard 체커보드로 적용하려면 true입니다.
         * @return 항상 true입니다.
         */
        bool SetForcedLODCheckerboard(bool ForcedLODCheckerboard);

        /**
         * @brief LOD를 고정했는지 반환합니다.
         * @return LOD를 고정했으면 true입니다.
         */
        bool GetFreezeLOD() const;

        /**
         * @brief LOD 고정 여부를 바꿉니다.
         * @details 켜면 렌더러가 컴포넌트마다 다음에 고른 LOD를 기억해 두고, 카메라가 움직여도 그 LOD로 그립니다.
         *          멀리서 LOD가 갈린 상태를 고정한 뒤 경계로 다가가 볼 때 씁니다. ForcedLOD가 0 이상이면 ForcedLOD가 우선합니다.
         * @param FreezeLOD LOD를 고정하려면 true입니다.
         * @return 항상 true입니다.
         */
        bool SetFreezeLOD(bool FreezeLOD);

        /**
         * @brief 컴포넌트 경계를 이웃 LOD에 맞춰 잇는지 반환합니다.
         * @return 경계를 이으면 true입니다.
         */
        bool GetStitchEdges() const;

        /**
         * @brief 컴포넌트 경계를 이웃 LOD에 맞춰 이을지 바꿉니다.
         * @details 켜면 이웃보다 LOD가 낮은(고운) 컴포넌트가 그 변의 경계 정점을 이웃의 거친 격자로 붙여 crack을 막습니다.
         *          끄면 경계를 그대로 두어 crack before/after를 비교할 수 있습니다.
         * @param StitchEdges 경계를 이으려면 true입니다.
         * @return 항상 true입니다.
         */
        bool SetStitchEdges(bool StitchEdges);

        /**
         * @brief LOD가 바뀔 때 정점을 다음 LOD 위치로 옮겨 이어 주는지 반환합니다.
         * @return LOD 모핑을 쓰면 true입니다.
         */
        bool GetMorphLOD() const;

        /**
         * @brief LOD가 바뀔 때 정점을 다음 LOD 위치로 옮겨 이어 줄지 바꿉니다.
         * @details 켜면 실수 LOD의 소수부만큼 다음 LOD에 없는 정점을 다음 LOD 표면 위로 미리 옮겨, 인덱스 구간이 바뀌는 순간 모양이 튀지 않습니다.
         *          끄면 정수 LOD로만 그려 popping before/after를 비교할 수 있습니다.
         * @param MorphLOD LOD 모핑을 쓰려면 true입니다.
         * @return 항상 true입니다.
         */
        bool SetMorphLOD(bool MorphLOD);

        /**
         * @brief 지형 컴포넌트가 메시를 만들 때 사용하는 하이트맵을 반환하며, 아직 읽지 않았으면 읽습니다.
         * @return 하이트맵의 비소유 주소이며, 경로가 비었거나 읽을 수 없으면 nullptr입니다.
         */
        const Asset::FHeightmap* GetHeightmap();

        /**
         * @brief 월드 위치 바로 아래(또는 위) 지형 표면의 월드 Z 높이를 구합니다.
         * @details 언리얼 ALandscapeProxy::GetHeightAtLocation에 대응합니다. 언리얼은 충돌 레이캐스트로 구하지만,
         *          여기서는 월드 위치가 들어 있는 쿼드의 네 정점 높이를 bilinear 보간합니다.
         *          쿼드 안에서는 렌더 메시·물리 하이트필드의 두 삼각형 평면과 조금 다를 수 있으므로, 발 위치처럼 충돌과 정확히 맞아야 하는 곳은 물리 레이캐스트를 사용합니다.
         *          언리얼 지형과 같이 액터가 Z축으로만 회전한다고 가정하며, 기울어진 지형에서는 로컬 Z 방향으로 구한 값입니다.
         * @param[in] WorldLocation 높이를 구할 월드 위치이며 Z는 사용하지 않습니다.
         * @param[out] OutHeight 성공하면 지형 표면의 월드 Z 높이를 받습니다.
         * @return LandscapeComponent가 있고 하이트맵을 읽었으며 위치가 지형 범위 안이면 true입니다.
         */
        bool GetHeightAtLocation(const FVector& WorldLocation, float& OutHeight);

        /**
         * @brief 월드 위치 아래 지형 표면의 월드 법선을 구합니다.
         * @details 위치가 들어 있는 쿼드의 네 정점 법선(중앙 차분 법선)을 bilinear 보간한 뒤 월드 방향으로 바꿉니다.
         *          비균등 스케일에서도 표면에 수직이 되도록 법선 대신 두 접선을 변환해 외적합니다.
         *          경사 판정은 이 법선의 Z 성분(경사각의 코사인)과 걸을 수 있는 경사 기준을 비교하면 됩니다.
         * @param[in] WorldLocation 법선을 구할 월드 위치이며 Z는 사용하지 않습니다.
         * @param[out] OutNormal 성공하면 단위 길이의 월드 법선을 받습니다.
         * @return LandscapeComponent가 있고 하이트맵을 읽었으며 위치가 지형 범위 안이면 true입니다.
         */
        bool GetNormalAtLocation(const FVector& WorldLocation, FVector& OutNormal);

        /**
         * @brief 모든 LandscapeComponent의 LOD 0 메시를 정점이 겹치지 않는 하나의 월드 공간 삼각형 목록으로 내보냅니다.
         * @details 언리얼 내비게이션이 지형 충돌에서 모으는 지오메트리에 대응하며, NavMesh 빌드 입력으로 사용합니다.
         *          정점은 지형 전체 격자의 행 우선 순서((ComponentSizeQuads × ComponentCountX + 1) × (ComponentSizeQuads × ComponentCountY + 1)개)이고,
         *          컴포넌트 경계 정점은 한 번만 들어갑니다. 쿼드 분할 방향과 삼각형 감김 순서는 렌더 메시와 같습니다.
         *          좌표는 Z-up 월드 좌표이므로 Y-up 라이브러리에 넘길 때는 받는 쪽에서 축을 바꿉니다.
         * @param[out] OutVertices 성공하면 월드 정점 위치를 받습니다.
         * @param[out] OutIndices 성공하면 삼각형마다 정점 번호 3개를 받습니다.
         * @return LandscapeComponent가 있고 하이트맵을 읽었으면 true입니다.
         */
        bool GetLOD0Mesh(Core::TArray<FVector>& OutVertices, Core::TArray<Uint32>& OutIndices);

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
         * @brief 레이어의 타일링 변형 세기(0~1)를 반환합니다. 0이면 변형을 쓰지 않습니다.
         * @param Layer 레이어 번호 0~3입니다.
         */
        float GetTilingVariation(Index_t Layer) const;

        /**
         * @brief 레이어의 타일링 변형 세기를 바꿉니다.
         * @param Layer 레이어 번호 0~3입니다.
         * @param Strength 0~1 사이의 유한한 값입니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetTilingVariation(Index_t Layer, float Strength);

        /**
         * @brief 타일링 변형 노이즈 한 칸의 길이를 반환합니다.
         */
        Core::FLength GetVariationCellSize() const;

        /**
         * @brief 타일링 변형 노이즈 한 칸의 길이를 바꿉니다.
         * @return 0보다 큰 유한한 길이이면 true입니다.
         */
        bool SetVariationCellSize(Core::FLength Length);

        /**
         * @brief 타일링 변형의 두 번째 샘플 UV 회전 각도(도)를 반환합니다.
         */
        float GetVariationRotation() const;

        /**
         * @brief 타일링 변형의 두 번째 샘플 UV 회전 각도를 바꿉니다. 0이면 회전하지 않습니다.
         * @param Degrees 0~360 사이의 유한한 각도입니다.
         * @return 값이 유효해 반영하면 true입니다.
         */
        bool SetVariationRotation(float Degrees);

        /**
         * @brief 레이어 0 타일링 변형 세기를 반환합니다.
         */
        float GetTilingVariation0() const;

        /**
         * @brief 레이어 0 타일링 변형 세기를 바꿉니다.
         */
        bool SetTilingVariation0(float Strength);

        /**
         * @brief 레이어 1 타일링 변형 세기를 반환합니다.
         */
        float GetTilingVariation1() const;

        /**
         * @brief 레이어 1 타일링 변형 세기를 바꿉니다.
         */
        bool SetTilingVariation1(float Strength);

        /**
         * @brief 레이어 2 타일링 변형 세기를 반환합니다.
         */
        float GetTilingVariation2() const;

        /**
         * @brief 레이어 2 타일링 변형 세기를 바꿉니다.
         */
        bool SetTilingVariation2(float Strength);

        /**
         * @brief 레이어 3 타일링 변형 세기를 반환합니다.
         */
        float GetTilingVariation3() const;

        /**
         * @brief 레이어 3 타일링 변형 세기를 바꿉니다.
         */
        bool SetTilingVariation3(float Strength);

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

        /**
         * @brief LandscapeComponent 프록시에 넣을 스플랫 텍스처와 상수를 만듭니다.
         * @details 스플랫 맵은 메시 UV(하이트맵 전체 기준)로 샘플링하므로, 지형 크기는 컴포넌트 경계 상자가 아니라
         *          하이트맵 전체 범위((폭 - 1) × CellSize, (높이 - 1) × CellSize)입니다. 그래서 Local 타일링이 컴포넌트 경계에서 이어집니다.
         *          아직 읽지 않은 스플랫 텍스처는 에셋 관리자가 있으면 이때 읽습니다.
         * @return 스플랫 프록시 데이터입니다. 하이트맵이 없으면 지형 크기는 기본값입니다.
         */
        Engine::FSplatSceneData GetSplatSceneData();

        /**
         * @brief 스플랫 맵의 런타임 복사본을 만들어 이후 렌더에 쓰게 합니다.
         * @details PIE·게임 월드에서만 만들며, 에디터 월드는 거부합니다. 원본 텍스처는 에디터와 PIE가 공유하므로 건드리지 않습니다.
         *          복사본은 CPU 편집이 켜져 있어 PaintSplatTransfer로 고친 영역이 GPU에 바로 올라갑니다.
         * @return 복사본이 있거나 새로 만들었으면 true입니다.
         */
        bool EnsureRuntimeSplatMap();

        /**
         * @brief 런타임 스플랫 복사본이 있는지 반환합니다.
         */
        bool HasRuntimeSplatMap() const;

        /**
         * @brief 월드 위치를 스플랫 맵 UV(하이트맵 전체 기준 0~1)로 바꿉니다.
         * @param[in] WorldLocation 월드 위치이며 XY만 씁니다.
         * @param[out] OutU 가로 UV를 받습니다.
         * @param[out] OutV 세로 UV를 받습니다.
         * @return 위치가 하이트맵 범위 안이면 true입니다.
         */
        bool WorldToSplatUV(const FVector& WorldLocation, float& OutU, float& OutV);

        /**
         * @brief 월드 위치의 스플랫 가중치(레이어 0~3, 0~1)를 이중선형으로 읽습니다.
         * @details 런타임 복사본이 있으면 그것을, 없으면 원본 0단계 밉을 읽습니다.
         * @param[in] WorldLocation 월드 위치입니다.
         * @param[out] OutWeights x,y,z,w에 레이어 0,1,2,3 가중치를 받습니다.
         * @return 읽었으면 true입니다.
         */
        bool SampleSplatWeights(const FVector& WorldLocation, FVector4& OutWeights);

        /**
         * @brief 월드 위치 주변의 가중치를 한 레이어에서 다른 레이어로 옮깁니다.
         * @details 원 안 텍셀마다 smoothstep 감쇠를 곱한 만큼 FromLayer를 줄이고 ToLayer를 같은 양만큼 늘려 합을 유지합니다.
         * @param[in] WorldLocation 중심 월드 위치입니다.
         * @param[in] Radius 지형 로컬 길이 반지름입니다.
         * @param[in] FromLayer 줄일 레이어 0~3입니다.
         * @param[in] ToLayer 늘릴 레이어 0~3입니다.
         * @param[in] Amount 중심에서 옮길 비율 0~1입니다.
         * @return 런타임 복사본에 반영했으면 true입니다.
         */
        bool PaintSplatTransfer(const FVector& WorldLocation, Core::FLength Radius, Index_t FromLayer, Index_t ToLayer, float Amount);

        /**
         * @brief 머티리얼이 없을 때 쓰는 SplatBasic 머티리얼을 처음 필요할 때 만들어 반환합니다.
         */
        Asset::UMaterial* GetFallbackMaterial() const;

    private:
        /**
         * @brief 높이·법선 질의에 쓸 쿼드와 쿼드 안의 보간 비율을 구합니다.
         * @param[in] WorldLocation 질의할 월드 위치입니다.
         * @param[out] OutHeightmap 성공하면 지형의 하이트맵을 받습니다.
         * @param[out] OutVertexX 성공하면 쿼드의 첫 정점 X 좌표를 받습니다.
         * @param[out] OutVertexY 성공하면 쿼드의 첫 정점 Y 좌표를 받습니다.
         * @param[out] OutAlphaX 성공하면 쿼드 안의 X 보간 비율(0~1)을 받습니다.
         * @param[out] OutAlphaY 성공하면 쿼드 안의 Y 보간 비율(0~1)을 받습니다.
         * @return LandscapeComponent가 있고 하이트맵을 읽었으며 위치가 지형 범위 안이면 true입니다.
         */
        bool FindQueryQuad(const FVector& WorldLocation, const Asset::FHeightmap*& OutHeightmap, Uint32& OutVertexX, Uint32& OutVertexY, float& OutAlphaX, float& OutAlphaY);

        /**
         * @brief 하이트맵을 지형 가운데에 두는 정점→하이트맵 픽셀 오프셋을 구합니다.
         * @details ULandscapeComponent가 메시를 만들 때와 같은 LandscapeDataAccess::GetCenteredOffset 규칙입니다.
         * @param[in] Heightmap 지형의 하이트맵입니다.
         * @param[out] OutOffsetX X 하이트맵 오프셋을 받습니다.
         * @param[out] OutOffsetY Y 하이트맵 오프셋을 받습니다.
         */
        void GetHeightmapOffsets(const Asset::FHeightmap& Heightmap, Int32& OutOffsetX, Int32& OutOffsetY) const;

        /**
         * @brief 지형 로컬 공간을 월드 공간으로 바꾸는 루트 컴포넌트의 변환을 반환합니다.
         * @return 루트 컴포넌트의 월드 변환이며, 루트가 없으면 항등 변환입니다.
         */
        FTransform GetLandscapeTransform() const;
        /**
         * @brief 지형 컴포넌트의 렌더 프록시를 다시 만들어 바뀐 LOD 설정을 렌더러에 전달합니다.
         */
        void MarkComponentsRenderStateDirty();

        /**
         * @brief 지형 컴포넌트가 하나라도 있는지 반환합니다.
         * @return 지형 컴포넌트가 있으면 true입니다.
         */
        bool HasLandscapeComponents() const;

        /**
         * @brief 월드에 등록된 지형 컴포넌트의 메시를 모두 다시 만듭니다.
         */
        void RebuildComponents();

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
         * @brief 사전 쿠킹된 PhysX 하이트필드 바이너리 에셋의 콘텐츠 경로입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Landscape", Name = "CookedHeightField", Meta = (AssetType = "HeightField", EmptyLabel = "None (Runtime Cook)"), Getter = GetCookedHeightFieldPath, Setter = SetCookedHeightFieldPath)
        Core::FString mCookedHeightFieldPath{};

        /**
         * @brief LOD 0으로 그리는 최소 화면 크기입니다. 언리얼 LOD0ScreenSize와 같은 기본값 0.5입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "LOD", Getter = GetLOD0ScreenSize, Setter = SetLOD0ScreenSize)
        float mLOD0ScreenSize{0.5f};

        /**
         * @brief LOD 1 경계 화면 크기 = LOD0ScreenSize ÷ 이 값입니다. 언리얼 LOD0DistributionSetting과 같은 기본값 1.25입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "LOD", Getter = GetLOD0DistributionSetting, Setter = SetLOD0DistributionSetting)
        float mLOD0DistributionSetting{1.25f};

        /**
         * @brief LOD 1 이후 경계마다 화면 크기를 나누는 값입니다. 언리얼 LODDistributionSetting과 같은 기본값 3입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "LOD", Getter = GetLODDistributionSetting, Setter = SetLODDistributionSetting)
        float mLODDistributionSetting{3.0f};

        /**
         * @brief 0 이상이면 모든 컴포넌트를 이 LOD로 그리고, -1이면 화면 크기로 고릅니다. 언리얼 ForcedLOD에 대응합니다.
         */
        UPROPERTY(Edit, Serialize, Category = "LOD", Getter = GetForcedLOD, Setter = SetForcedLOD)
        Int32 mForcedLOD{-1};

        /**
         * @brief ForcedLOD를 체커보드로 번갈아 적용할지 나타냅니다. crack 시연용이며 언리얼에는 없습니다.
         */
        UPROPERTY(Edit, Serialize, Category = "LOD", Getter = GetForcedLODCheckerboard, Setter = SetForcedLODCheckerboard)
        bool mForcedLODCheckerboard{};

        /**
         * @brief 고른 LOD를 고정할지 나타냅니다. 언리얼 FreezeRendering의 LOD 고정을 지형에만 적용한 디버그 설정입니다.
         */
        UPROPERTY(Edit, Category = "LOD", Getter = GetFreezeLOD, Setter = SetFreezeLOD)
        bool mFreezeLOD{};

        /**
         * @brief 컴포넌트 경계를 이웃 LOD에 맞춰 이을지 나타냅니다. crack 비교용 디버그 설정이라 저장하지 않으며 항상 켜진 상태로 시작합니다.
         */
        UPROPERTY(Edit, Category = "LOD", Getter = GetStitchEdges, Setter = SetStitchEdges)
        bool mStitchEdges{true};

        /**
         * @brief LOD가 바뀔 때 정점을 다음 LOD 위치로 옮겨 이어 줄지 나타냅니다. popping 비교용 디버그 설정이라 저장하지 않으며 항상 켜진 상태로 시작합니다.
         */
        UPROPERTY(Edit, Category = "LOD", Getter = GetMorphLOD, Setter = SetMorphLOD)
        bool mMorphLOD{true};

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
         * @brief 레이어 0의 타일링 변형 세기(0~1)입니다. 0이면 꺼집니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer0Variation", Getter = GetTilingVariation0, Setter = SetTilingVariation0)
        float mTilingVariation0{0.0f};

        /**
         * @brief 레이어 1의 타일링 변형 세기(0~1)입니다. 0이면 꺼집니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer1Variation", Getter = GetTilingVariation1, Setter = SetTilingVariation1)
        float mTilingVariation1{0.0f};

        /**
         * @brief 레이어 2의 타일링 변형 세기(0~1)입니다. 0이면 꺼집니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer2Variation", Getter = GetTilingVariation2, Setter = SetTilingVariation2)
        float mTilingVariation2{0.0f};

        /**
         * @brief 레이어 3의 타일링 변형 세기(0~1)입니다. 0이면 꺼집니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "Layer3Variation", Getter = GetTilingVariation3, Setter = SetTilingVariation3)
        float mTilingVariation3{0.0f};

        /**
         * @brief 타일링 변형 노이즈 한 칸의 길이입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "VariationCellSize", Getter = GetVariationCellSize, Setter = SetVariationCellSize)
        Core::FLength mVariationCellSize{};

        /**
         * @brief 타일링 변형의 두 번째 샘플 UV 회전 각도(도, 0~360)입니다. 0이면 회전하지 않습니다.
         */
        UPROPERTY(Edit, Serialize, Category = "Splat", Name = "VariationRotation", Getter = GetVariationRotation, Setter = SetVariationRotation)
        float mVariationRotation{0.0f};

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
        * 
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

        /**
         * @brief 슬롯별로 해석한 텍스처의 비소유 주소입니다. 소유는 에셋 관리자 캐시입니다.
         */
        Core::TStaticArray<CoreUObject::TObjectRef<Asset::UTexture2D>, 9> mTextures{};

        /**
         * @brief 머티리얼이 없을 때 쓰는 SplatBasic 머티리얼이며 처음 필요할 때 만듭니다.
         */
        mutable std::unique_ptr<Asset::UMaterial> mFallbackMaterial{};

        /**
         * @brief 에셋 관리자가 있을 때 저장된 경로로 스플랫 텍스처를 한 번 읽었는지 나타냅니다.
         */
        bool mSplatTexturesResolved{};

        /**
         * @brief PIE·게임 중 편집하는 스플랫 맵 복사본이며 직렬화하지 않습니다. 소유는 이 액터입니다.
         */
        std::unique_ptr<Asset::UTexture2D> mRuntimeSplatMap{};
    };

}
