/**
 * @file FGameViewportClient.cpp
 * @brief 실행 월드의 활성 카메라 선택과 입력·뷰포트 갱신에 대한 구현입니다.
 * @ingroup Engine
 */

#include "Engine/FGameViewportClient.h"
#include "Engine/Engine.h"
#include "Engine/UWorld.h"
#include "Engine/Component/UCameraComponent.h"
#include "Engine/APlayerCameraManager.h"
#include "Engine/FSceneViewport.h"
#include "Core/Input.h"
#include "Core/Math/FRay.h"
#include "Engine/FSceneViewFamily.h"
#include "Engine/FPrimitiveDrawInterface.h"
#include "Engine/PhysicsBodyDrawing.h"
#include "RenderCore/IRendererModule.h"

namespace Engine {

    /**
     * @brief 전달받은 설정과 의존성으로 FGameViewportClient의 초기 상태를 구성합니다.
     */
    Engine::FGameViewportClient::FGameViewportClient(Engine::UEngine* Engine)
		: mEngine{Engine} {
    }

    /**
     * @brief 엔진에서 월드 핸들을 검증하고 실행 뷰포트의 대상을 교체합니다.
     */
    bool Engine::FGameViewportClient::SetWorld(Engine::FWorldHandle World) {
        const Engine::UWorld* Target{mEngine != nullptr ? mEngine->GetWorld(World) : nullptr};

        if (World.IsValid() && (Target == nullptr || (Target->GetWorldType() != Engine::EWorldType::Game && Target->GetWorldType() != Engine::EWorldType::PIE))) {
            return false;
        }

        mWorld = World;

        return true;
    }

    /**
     * @brief 이 클라이언트가 그리는 월드의 핸들을 반환합니다.
     */
    Engine::FWorldHandle Engine::FGameViewportClient::GetWorldHandle() const {
        return mWorld;
    }

    /**
     * @brief 실행 월드의 활성 카메라로 뷰포트 크기에 맞는 장면 뷰를 계산합니다.
     */
    bool Engine::FGameViewportClient::CalcSceneView(const FVector2& Size, Engine::FSceneView& View) const {
        const Engine::UWorld* World{mEngine != nullptr ? mEngine->GetWorld(mWorld) : nullptr};
        const Engine::APlayerCameraManager* CameraManager{World != nullptr ? World->GetPlayerCameraManager() : nullptr};

        if (CameraManager != nullptr && CameraManager->HasCameraCache()) {
            return CameraManager->GetCameraCacheView().CalcSceneView(Size, View);
        }

        const Engine::UCameraComponent* Camera{World != nullptr ? World->GetActiveCamera() : nullptr};

        return Camera != nullptr && Camera->GetCameraView(Size, View);
    }

    bool Engine::FGameViewportClient::Deproject(const FVector2& Position, const FVector2& Size, FRay& Ray) const {
        if (!Position.IsFinite() || !Size.IsFinite() || Position.x < 0.0f || Position.y < 0.0f || Position.x >= Size.x || Position.y >= Size.y) {
            return false;
        }

        Engine::FSceneView View{};
        FRay Result{};
        if (!CalcSceneView(Size, View) || !View.Deproject(Position, Result)) {
            return false;
        }

        Ray = Result;
        return true;
    }

    bool Engine::FGameViewportClient::IsMouseCursorVisible() const {
        const Engine::UWorld* World{mEngine != nullptr ? mEngine->GetWorld(mWorld) : nullptr};
        return World != nullptr && World->IsMouseCursorVisible();
    }

    void Engine::FGameViewportClient::SetDepthOfFieldShowFlag(bool Enabled) {
        mShowDepthOfField = Enabled;
    }

    void Engine::FGameViewportClient::SetPhysicsBodiesView(bool Enabled, float LineThickness) {
        mPhysicsBodyLineThickness = Enabled ? LineThickness : 0.0f;
    }

    /**
     * @brief 월드의 내비메시를 뷰포트에 겹쳐 그릴지 설정합니다.
     */
    void Engine::FGameViewportClient::SetNavMeshView(bool Enabled, float LineThickness) {
        mNavMeshLineThickness = Enabled ? LineThickness : 0.0f;
    }

    /**
     * @brief 게임 뷰포트가 연결된 월드에 프레임 입력을 전달합니다.
     */
    void Engine::FGameViewportClient::ProcessInput(const Core::FInput& Input, float DeltaTime, const FVector2& Size, const FVector2& ImageOrigin, const FVector2& ImageSize) {
        Engine::UWorld* World{mEngine != nullptr ? mEngine->GetWorld(mWorld) : nullptr};

        if (World != nullptr) {
            FRay Ray{};
            bool HasRay{};
            if (Input.WasPressed(Core::EKey::MouseLeft, Core::EInputRoute::Game) && ImageSize.x > 0.0f && ImageSize.y > 0.0f && ImageSize.IsFinite()) {
                const FVector2 Click{Input.GetMouseLeftPressPosition(Core::EInputRoute::Game) - ImageOrigin};
                const FVector2 Pixel{Click.x * Size.x / ImageSize.x, Click.y * Size.y / ImageSize.y};
                HasRay = Deproject(Pixel, Size, Ray);
            }
            World->Input(Input, DeltaTime, HasRay ? &Ray : nullptr);
        }
    }

    /**
     * @brief 뷰포트 또는 패널의 현재 내용을 그립니다.
     */
    void Engine::FGameViewportClient::Draw(Engine::FSceneViewport* Viewport) {
        Engine::UWorld* World{mEngine != nullptr ? mEngine->GetWorld(mWorld) : nullptr};
        RenderCore::IRendererModule* Renderer{mEngine != nullptr ? mEngine->GetRenderer() : nullptr};
        Engine::FSceneView View{};

        if (Viewport == nullptr || World == nullptr || World->GetScene() == nullptr || Renderer == nullptr || !CalcSceneView(Viewport->GetSize(), View)) {
            return;
        }

        Engine::FSceneViewFamily Family{World->GetScene(), Viewport->GetRenderTarget(), View, nullptr};
        Engine::FPrimitiveDrawInterface Overlay{};
        Family.mShowFlags.mDepthOfField = mShowDepthOfField;

        if (mPhysicsBodyLineThickness > 0.0f) {
            Engine::PhysicsBodyDrawing::DrawWorldBodies(Overlay, *World, mPhysicsBodyLineThickness);
            Family.mEditorElements = &Overlay;
            Family.mViewMode = Engine::EViewMode::PhysicsBodies;
        }

        if (mNavMeshLineThickness > 0.0f && World->GetNavMesh().IsValid()) {
            // 실행 중에 타일이 바뀌면 번호가 달라지므로, 바뀐 프레임에만 형상을 다시 만듭니다.
            if (!(mNavMeshWorld == mWorld) || mNavMeshRevision != World->GetNavMesh().GetRevision()) {
                mNavMeshGeometry = World->GetNavMesh().GetDebugGeometry();
                mNavMeshWorld = mWorld;
                mNavMeshRevision = World->GetNavMesh().GetRevision();
            }

            mNavMeshGeometry.Draw(Overlay, mNavMeshLineThickness);
            Family.mEditorElements = &Overlay;
            // 에디터 요소를 연결하면 렌더러가 조명과 안개 아이콘도 함께 그립니다. 시연에서는 내비메시 오버레이만 보이게 끕니다.
            Family.mShowFlags.mLightIcons = false;
            Family.mShowFlags.mFogIcons = false;
        }

        Renderer->BeginRenderingViewFamily(Family);
    }

}
