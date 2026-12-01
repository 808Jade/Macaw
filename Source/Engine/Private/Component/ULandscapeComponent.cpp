/**
 * @file ULandscapeComponent.cpp
 * @brief 하이트맵 지형 컴포넌트의 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Engine/Component/ULandscapeComponent.h"
#include "Asset/FAssetManager.h"
#include "Asset/FHeightmap.h"
#include "Asset/FLandscapeMeshBuilder.h"
#include "Asset/UMaterial.h"
#include "Asset/UStaticMesh.h"
#include "Asset/UTexture2D.h"
#include "Core/Base/ErrorHandler.h"
#include "Core/FilePath.h"
#include "Core/Literals/UnitLiterals.h"
#include "CoreUObject/Reflection/NewObject.h"
#include "Engine/UWorld.h"
#include "PhysicsRuntime/UBodySetup.h"
#include "RenderCore/Shader/UShader.h"

#include <cstdint>
#include <utility>

namespace Engine {

    using namespace Core::Literals;

    namespace {

        /**
         * @brief 슬롯 종류에 맞는 색 공간으로 텍스처를 읽습니다. 스플랫 맵과 노멀은 선형, Albedo는 sRGB입니다.
         */
        Asset::UTexture2D* LoadSlotTexture(Asset::FAssetManager* Assets, Index_t Slot, const Core::FString& Path) {
            if (Assets == nullptr || Path.empty()) {
                return nullptr;
            }

            Core::FString Error{};
            const std::filesystem::path AssetPath{Core::FilePath::FromUtf8(Path)};
            const bool Albedo{Slot >= 1 && Slot <= 4};
            Asset::UTexture2D* Texture{Albedo ? Assets->LoadTexture(AssetPath, Error) : Assets->LoadLinearTexture(AssetPath, Error)};

            if (Texture == nullptr) {
                Core::ErrorHandler::Report("Landscape", "Cannot load splat texture '" + Path + "': " + Error, Core::ErrorHandler::EErrorLevel::Warning);
            }

            return Texture;
        }

    }

    /**
     * @brief 간격 1m, 최대 높이 20m이고 하이트맵이 없는 컴포넌트를 구성합니다.
     */
    Engine::ULandscapeComponent::ULandscapeComponent()
        : mCellSize{1_m},
          mMaxHeight{20_m},
          mTileLength0{4_m},
          mTileLength1{4_m},
          mTileLength2{4_m},
          mTileLength3{4_m} {
    }

    /**
     * @brief 소유한 지형 메시를 해제합니다.
     */
    Engine::ULandscapeComponent::~ULandscapeComponent() = default;

    /**
     * @brief 기본 프리미티브 종류를 반환합니다.
     */
    Engine::EPrimitiveType Engine::ULandscapeComponent::GetPrimitiveType() const {
        return Engine::EPrimitiveType::Cube;
    }

    /**
     * @brief 하이트맵의 콘텐츠 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetHeightmapPath() const {
        return mHeightmapPath;
    }

    /**
     * @brief 하이트맵을 바꾸고 지형 메시를 다시 만듭니다.
     */
    bool Engine::ULandscapeComponent::SetHeightmapPath(const Core::FString& Path) {
        if (Path.find('\0') != Core::FString::npos) {
            return false;
        }

        if (mHeightmapPath == Path && (Path.empty() || mHasMesh)) {
            return true;
        }

        // 역직렬화처럼 에셋 관리자가 아직 없으면 경로만 저장하고, 등록할 때 ResolveMesh가 메시를 만듭니다.
        const bool CanLoad{GetWorld() != nullptr && GetWorld()->GetAssets() != nullptr};

        if (!Path.empty() && CanLoad) {
            if (!BuildMesh(Path)) {
                return false;
            }

            mHasMesh = true;
        } else {
            mHasMesh = false;
            mLandscapeBodySetup.reset();
        }

        mHeightmapPath = Path;
        MarkRenderStateDirty();
        RecreatePhysicsState();

        return true;
    }

    /**
     * @brief 이웃한 정점 사이의 수평 간격을 반환합니다.
     */
    Core::FLength Engine::ULandscapeComponent::GetCellSize() const {
        return mCellSize;
    }

    /**
     * @brief 정점 간격을 바꾸고 지형 메시를 다시 만듭니다.
     */
    bool Engine::ULandscapeComponent::SetCellSize(Core::FLength CellSize) {
        if (!CellSize.IsFinite() || CellSize <= 0_m) {
            return false;
        }

        if (mCellSize != CellSize) {
            mCellSize = CellSize;
            ResolveMesh();
        }

        return true;
    }

    /**
     * @brief 하이트맵 값 65535에 대응하는 높이를 반환합니다.
     */
    Core::FLength Engine::ULandscapeComponent::GetMaxHeight() const {
        return mMaxHeight;
    }

    /**
     * @brief 최대 높이를 바꾸고 지형 메시를 다시 만듭니다.
     */
    bool Engine::ULandscapeComponent::SetMaxHeight(Core::FLength MaxHeight) {
        if (!MaxHeight.IsFinite() || MaxHeight < 0_m) {
            return false;
        }

        if (mMaxHeight != MaxHeight) {
            mMaxHeight = MaxHeight;
            ResolveMesh();
        }

        return true;
    }

    /**
     * @brief 만들어진 지형 메시를 반환합니다.
     */
    Asset::UStaticMesh* Engine::ULandscapeComponent::GetStaticMesh() const {
        return mHasMesh ? mLandscapeMesh.get() : nullptr;
    }

    /**
     * @brief 지형의 CPU 메시 데이터를 반환합니다.
     */
    const Asset::FMeshData& Engine::ULandscapeComponent::GetMeshData() const {
        if (mHasMesh) {
            return mLandscapeMesh->GetMeshData();
        }

        static const Asset::FMeshData EmptyMesh{};

        return EmptyMesh;
    }

    /**
     * @brief 현재 지형 메시의 충돌 셋업을 반환합니다.
     */
    const PhysicsRuntime::UBodySetup* Engine::ULandscapeComponent::GetBodySetup() const {
        return mHasMesh ? mLandscapeBodySetup.get() : nullptr;
    }

    /**
     * @brief 현재 설정으로 하이트맵을 읽어 지형 메시를 다시 만듭니다.
     */
    bool Engine::ULandscapeComponent::ResolveMesh() {
        ResolveSplatTextures();
        mHasMesh = !mHeightmapPath.empty() && BuildMesh(mHeightmapPath);

        if (!mHasMesh) {
            mLandscapeBodySetup.reset();
        }

        MarkRenderStateDirty();
        RecreatePhysicsState();

        return mHeightmapPath.empty() || mHasMesh;
    }

    /**
     * @brief 그릴 지형 메시가 있는지 반환합니다.
     */
    bool Engine::ULandscapeComponent::ShouldCreateRenderState() const {
        // 메시 없는 프록시는 렌더러가 기본 프리미티브로 대신 그리므로 만들지 않습니다.
        return mHasMesh;
    }

    /**
     * @brief 지정한 하이트맵과 현재 크기 설정으로 지형 메시를 만듭니다.
     */
    bool Engine::ULandscapeComponent::BuildMesh(const Core::FString& Path) {
        Asset::FAssetManager* Assets{GetWorld() != nullptr ? GetWorld()->GetAssets() : nullptr};

        if (Assets == nullptr) {
            return false;
        }

        Core::FString Error{};
        const auto ResolvedPath{Assets->ResolvePath(Core::FilePath::FromUtf8(Path), Error)};
        Asset::FHeightmap Heightmap{};
        Asset::FMeshData MeshData{};

        if (ResolvedPath.empty() || !Heightmap.LoadFromFile(ResolvedPath, Error) || !Asset::FLandscapeMeshBuilder::Build(Heightmap, mCellSize, mMaxHeight, MeshData, Error)) {
            Core::ErrorHandler::Report("Landscape", "Cannot build the landscape from '" + Path + "': " + Error, Core::ErrorHandler::EErrorLevel::Warning);

            return false;
        }

        // 거부하지 않고 읽되, 품질이 낮을 수 있는 입력은 경고합니다.
        if (Heightmap.GetSourceBitDepth() < 16) {
            Core::ErrorHandler::Report("Landscape", "The heightmap '" + Path + "' is 8-bit; 16-bit is preferred. The terrain will show steps of MaxHeight / 255", Core::ErrorHandler::EErrorLevel::Warning);
        }

        if (Heightmap.GetSourceChannels() != 1) {
            Core::ErrorHandler::Report("Landscape", "The heightmap '" + Path + "' is not single-channel grayscale; it was converted to luminance", Core::ErrorHandler::EErrorLevel::Warning);
        }

        auto NewMesh{mLandscapeMesh == nullptr ? CoreUObject::NewObject<Asset::UStaticMesh>() : nullptr};
        Asset::UStaticMesh* Mesh{NewMesh != nullptr ? NewMesh.get() : mLandscapeMesh.get()};

        if (!Mesh->SetMeshData(std::move(MeshData))) {
            Core::ErrorHandler::Report("Landscape", "The landscape mesh from '" + Path + "' is invalid", Core::ErrorHandler::EErrorLevel::Warning);

            return false;
        }

        if (NewMesh != nullptr) {
            NewMesh->SetName("LandscapeMesh");
            NewMesh->SetOuter(this);
            mLandscapeMesh = std::move(NewMesh);
        }

        if (mLandscapeBodySetup == nullptr) {
            mLandscapeBodySetup = CoreUObject::NewObject<PhysicsRuntime::UBodySetup>();
            mLandscapeBodySetup->SetName("LandscapeBodySetup");
            mLandscapeBodySetup->SetOuter(this);
        }

        const Asset::FMeshData& Data{Mesh->GetMeshData()};
        mLandscapeBodySetup->SetTriangleMesh(Data.GetPositions(), Data.GetIndices());

        const Uint32 CountX{Heightmap.GetWidth()};
        const Uint32 CountY{Heightmap.GetHeight()};
        Core::TArray<std::uint16_t> Heights{};
        Heights.reserve(static_cast<std::size_t>(CountX) * CountY);

        for (Uint32 Y{}; Y < CountY; ++Y) {
            for (Uint32 X{}; X < CountX; ++X) {
                Heights.push_back(Heightmap.GetValue(X, Y));
            }
        }

        mLandscapeBodySetup->SetHeightField(CountX, CountY, std::move(Heights), mCellSize, mMaxHeight);

        return true;
    }

    /**
     * @brief 스플랫 맵(네 레이어 가중치 RGBA) 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetSplatMapPath() const {
        return mSplatMapPath;
    }

    /**
     * @brief 스플랫 맵(네 레이어 가중치 RGBA) 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ULandscapeComponent::SetSplatMapPath(const Core::FString& Path) {
        return SetTexturePathAt(0, Path);
    }

    /**
     * @brief 레이어 0 Albedo 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetLayer0AlbedoPath() const {
        return mLayer0AlbedoPath;
    }

    /**
     * @brief 레이어 0 Albedo 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ULandscapeComponent::SetLayer0AlbedoPath(const Core::FString& Path) {
        return SetTexturePathAt(1, Path);
    }

    /**
     * @brief 레이어 1 Albedo 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetLayer1AlbedoPath() const {
        return mLayer1AlbedoPath;
    }

    /**
     * @brief 레이어 1 Albedo 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ULandscapeComponent::SetLayer1AlbedoPath(const Core::FString& Path) {
        return SetTexturePathAt(2, Path);
    }

    /**
     * @brief 레이어 2 Albedo 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetLayer2AlbedoPath() const {
        return mLayer2AlbedoPath;
    }

    /**
     * @brief 레이어 2 Albedo 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ULandscapeComponent::SetLayer2AlbedoPath(const Core::FString& Path) {
        return SetTexturePathAt(3, Path);
    }

    /**
     * @brief 레이어 3 Albedo 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetLayer3AlbedoPath() const {
        return mLayer3AlbedoPath;
    }

    /**
     * @brief 레이어 3 Albedo 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ULandscapeComponent::SetLayer3AlbedoPath(const Core::FString& Path) {
        return SetTexturePathAt(4, Path);
    }

    /**
     * @brief 레이어 0 노멀 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetLayer0NormalPath() const {
        return mLayer0NormalPath;
    }

    /**
     * @brief 레이어 0 노멀 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ULandscapeComponent::SetLayer0NormalPath(const Core::FString& Path) {
        return SetTexturePathAt(5, Path);
    }

    /**
     * @brief 레이어 1 노멀 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetLayer1NormalPath() const {
        return mLayer1NormalPath;
    }

    /**
     * @brief 레이어 1 노멀 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ULandscapeComponent::SetLayer1NormalPath(const Core::FString& Path) {
        return SetTexturePathAt(6, Path);
    }

    /**
     * @brief 레이어 2 노멀 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetLayer2NormalPath() const {
        return mLayer2NormalPath;
    }

    /**
     * @brief 레이어 2 노멀 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ULandscapeComponent::SetLayer2NormalPath(const Core::FString& Path) {
        return SetTexturePathAt(7, Path);
    }

    /**
     * @brief 레이어 3 노멀 텍스처 경로를 반환합니다.
     */
    const Core::FString& Engine::ULandscapeComponent::GetLayer3NormalPath() const {
        return mLayer3NormalPath;
    }

    /**
     * @brief 레이어 3 노멀 텍스처를 바꾸고 렌더 상태를 갱신합니다.
     */
    bool Engine::ULandscapeComponent::SetLayer3NormalPath(const Core::FString& Path) {
        return SetTexturePathAt(8, Path);
    }

    /**
     * @brief 슬롯 번호에 해당하는 경로 멤버를 반환합니다.
     */
    Core::FString& Engine::ULandscapeComponent::PathSlot(Index_t Slot) {
        const Core::TStaticArray<Core::FString*, 9> Slots{&mSplatMapPath, &mLayer0AlbedoPath, &mLayer1AlbedoPath, &mLayer2AlbedoPath, &mLayer3AlbedoPath, &mLayer0NormalPath, &mLayer1NormalPath, &mLayer2NormalPath, &mLayer3NormalPath};

        return *Slots[Slot];
    }

    /**
     * @brief 텍스처 슬롯 하나의 경로를 검증해 바꾸고 텍스처를 다시 해석합니다.
     */
    bool Engine::ULandscapeComponent::SetTexturePathAt(Index_t Slot, const Core::FString& Path) {
        if (Slot >= mTextures.size() || Path.find('\0') != Core::FString::npos) {
            return false;
        }

        const std::filesystem::path AssetPath{Core::FilePath::FromUtf8(Path).lexically_normal()};

        if (!Path.empty() && (Core::FilePath::GetContentMount(AssetPath) == Core::FilePath::EContentMount::Invalid || AssetPath.begin() == AssetPath.end() || *AssetPath.begin() == L".." || !AssetPath.has_filename() || AssetPath == L".")) {
            return false;
        }

        const Core::FString Normalized{Path.empty() ? Path : Core::FilePath::ToGenericUtf8(AssetPath)};
        Asset::FAssetManager* Assets{GetWorld() != nullptr ? GetWorld()->GetAssets() : nullptr};
        Asset::UTexture2D* Texture{LoadSlotTexture(Assets, Slot, Normalized)};

        // 역직렬화처럼 에셋 관리자가 아직 없으면 경로만 저장하고, 등록할 때 ResolveSplatTextures가 읽습니다.
        if (!Normalized.empty() && Assets != nullptr && Texture == nullptr) {
            return false;
        }

        PathSlot(Slot) = Normalized;
        mTextures[Slot] = Texture;
        MarkRenderStateDirty();

        return true;
    }

    /**
     * @brief 저장된 경로로 스플랫 텍스처 아홉 장을 에셋 관리자에서 다시 읽습니다.
     */
    void Engine::ULandscapeComponent::ResolveSplatTextures() {
        Asset::FAssetManager* Assets{GetWorld() != nullptr ? GetWorld()->GetAssets() : nullptr};

        for (Index_t Slot{}; Slot < mTextures.size(); ++Slot) {
            mTextures[Slot] = LoadSlotTexture(Assets, Slot, PathSlot(Slot));
        }

        MarkRenderStateDirty();
    }

    /**
     * @brief 레이어 반복 길이(m)를 반환합니다.
     */
    Core::FLength Engine::ULandscapeComponent::GetTileLength(Index_t Layer) const {
        const Core::TStaticArray<Core::FLength, 4> Lengths{mTileLength0, mTileLength1, mTileLength2, mTileLength3};

        return Layer < Lengths.size() ? Lengths[Layer] : 0_m;
    }

    /**
     * @brief 레이어 반복 길이(m)를 바꿉니다.
     */
    bool Engine::ULandscapeComponent::SetTileLength(Index_t Layer, Core::FLength Length) {
        if (Layer >= 4 || !Length.IsFinite() || Length <= 0_m) {
            return false;
        }

        Core::FLength& Target{Layer == 0 ? mTileLength0 : Layer == 1 ? mTileLength1 : Layer == 2 ? mTileLength2 : mTileLength3};

        if (Target != Length) {
            Target = Length;
            MarkRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 레이어 0 반복 길이를 반환합니다.
     */
    Core::FLength Engine::ULandscapeComponent::GetTileLength0() const {
        return mTileLength0;
    }

    /**
     * @brief 레이어 0 반복 길이를 바꿉니다.
     */
    bool Engine::ULandscapeComponent::SetTileLength0(Core::FLength Length) {
        return SetTileLength(0, Length);
    }

    /**
     * @brief 레이어 1 반복 길이를 반환합니다.
     */
    Core::FLength Engine::ULandscapeComponent::GetTileLength1() const {
        return mTileLength1;
    }

    /**
     * @brief 레이어 1 반복 길이를 바꿉니다.
     */
    bool Engine::ULandscapeComponent::SetTileLength1(Core::FLength Length) {
        return SetTileLength(1, Length);
    }

    /**
     * @brief 레이어 2 반복 길이를 반환합니다.
     */
    Core::FLength Engine::ULandscapeComponent::GetTileLength2() const {
        return mTileLength2;
    }

    /**
     * @brief 레이어 2 반복 길이를 바꿉니다.
     */
    bool Engine::ULandscapeComponent::SetTileLength2(Core::FLength Length) {
        return SetTileLength(2, Length);
    }

    /**
     * @brief 레이어 3 반복 길이를 반환합니다.
     */
    Core::FLength Engine::ULandscapeComponent::GetTileLength3() const {
        return mTileLength3;
    }

    /**
     * @brief 레이어 3 반복 길이를 바꿉니다.
     */
    bool Engine::ULandscapeComponent::SetTileLength3(Core::FLength Length) {
        return SetTileLength(3, Length);
    }

    /**
     * @brief 레이어 타일링 UV를 구하는 좌표 공간을 반환합니다.
     */
    Engine::ESplatTilingSpace Engine::ULandscapeComponent::GetTilingSpace() const {
        return mTilingSpace;
    }

    /**
     * @brief 레이어 타일링 UV를 구하는 좌표 공간을 바꿉니다.
     */
    bool Engine::ULandscapeComponent::SetTilingSpace(Engine::ESplatTilingSpace Space) {
        if (Space >= Engine::ESplatTilingSpace::Count) {
            return false;
        }

        if (mTilingSpace != Space) {
            mTilingSpace = Space;
            MarkRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 스플랫 디버그 표시 방식을 반환합니다.
     */
    Engine::ESplatDebugMode Engine::ULandscapeComponent::GetSplatDebugMode() const {
        return mSplatDebugMode;
    }

    /**
     * @brief 스플랫 디버그 표시 방식을 바꿉니다.
     */
    bool Engine::ULandscapeComponent::SetSplatDebugMode(Engine::ESplatDebugMode Mode) {
        if (Mode >= Engine::ESplatDebugMode::Count) {
            return false;
        }

        if (mSplatDebugMode != Mode) {
            mSplatDebugMode = Mode;
            MarkRenderStateDirty();
        }

        return true;
    }

    /**
     * @brief 머티리얼이 없을 때 쓰는 SplatBasic 머티리얼을 처음 필요할 때 만들어 반환합니다.
     */
    Asset::UMaterial* Engine::ULandscapeComponent::GetFallbackMaterial() const {
        if (mFallbackMaterial == nullptr) {
            auto Material{CoreUObject::NewObject<Asset::UMaterial>()};
            Material->SetName("SplatBasicFallback");
            Material->SetShader(RenderCore::UShader::GetSplatBasic());
            mFallbackMaterial = std::move(Material);
        }

        return mFallbackMaterial.get();
    }

    /**
     * @brief 기본 프록시에 스플랫 텍스처와 상수를 채우고, 머티리얼이 없으면 SplatBasic 머티리얼을 연결합니다.
     */
    Engine::FPrimitiveSceneProxy Engine::ULandscapeComponent::CreateSceneProxy() const {
        Engine::FPrimitiveSceneProxy Proxy{Engine::UMeshComponent::CreateSceneProxy()};

        if (!mHasMesh) {
            return Proxy;
        }

        if (Proxy.mMaterial == nullptr) {
            Proxy.mMaterial = GetFallbackMaterial();
        }

        Engine::FSplatSceneData Data{};
        Data.mSplatMap = mTextures[0];

        for (Index_t Layer{}; Layer < 4; ++Layer) {
            Data.mLayerAlbedo[Layer] = mTextures[1 + Layer];
            Data.mLayerNormal[Layer] = mTextures[5 + Layer];
        }

        Data.mTileLengths = {mTileLength0.GetBase(), mTileLength1.GetBase(), mTileLength2.GetBase(), mTileLength3.GetBase()};

        const FBox Bounds{GetMeshData().GetBounds()};
        Data.mTerrainSize = {Bounds.mMaximum.x - Bounds.mMinimum.x, Bounds.mMaximum.y - Bounds.mMinimum.y};
        Data.mTilingSpace = mTilingSpace;
        Data.mDebugMode = mSplatDebugMode;
        Proxy.mSplat = Data;

        return Proxy;
    }

}
