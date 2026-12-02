/**
 * @file FGameViewportClient.h
 * @brief 실행 월드의 활성 카메라 선택과 입력·뷰포트 갱신에 대한 선언입니다.
 * @ingroup Engine
 */

#pragma once

#include "Engine/FViewportClient.h"
#include "Core/Input.h"
#include "Engine/FWorldHandle.h"
#include "Engine/FSceneView.h"
#include "Engine/Navigation/FNavMeshDebugGeometry.h"

namespace Engine {

    class UEngine;

    /**
     * @brief 실행 월드의 활성 카메라 선택과 입력·뷰포트 갱신를 담당합니다.
     */
    class FGameViewportClient final : public Engine::FViewportClient {
    public:
        /**
         * @brief 전달받은 설정과 의존성으로 FGameViewportClient의 초기 상태를 구성합니다.
         * @param[in] Engine 월드 조회와 실행을 제공할 엔진의 비소유 주소입니다.
         */
        explicit FGameViewportClient(Engine::UEngine* Engine);

    public:
        /**
         * @brief 엔진에서 월드 핸들을 검증하고 실행 뷰포트의 대상을 교체합니다.
         * @param[in] World 클라이언트에 연결할 엔진 소유 월드의 세대 핸들입니다.
         * @return 요청한 처리를 완료하면 true, 실패하면 false입니다.
         */
        bool SetWorld(Engine::FWorldHandle World);

        /**
         * @brief 이 클라이언트가 그리는 월드의 핸들을 반환합니다.
         * @return 조회한 대상의 세대 핸들이며, 대상이 없으면 무효 핸들입니다.
         */
        Engine::FWorldHandle GetWorldHandle() const;

        /**
         * @brief 실행 월드의 활성 카메라로 뷰포트 크기에 맞는 장면 뷰를 계산합니다.
         * @param[in] Size 계산할 뷰포트의 가로·세로 픽셀 크기입니다.
         * @param[out] View 계산한 카메라 뷰·투영 상태를 받을 출력입니다.
         * @return 요청한 처리를 완료하면 true, 실패하면 false입니다.
         */
        bool CalcSceneView(const FVector2& Size, Engine::FSceneView& View) const;

        /**
         * @brief 게임 뷰포트 안의 픽셀 좌표를 월드 공간 광선으로 역투영합니다.
         * @param[in] Position 뷰포트 좌상단 기준 픽셀 좌표입니다.
         * @param[in] Size 뷰포트의 가로·세로 픽셀 크기입니다.
         * @param[out] Ray 성공 시 계산한 광선입니다.
         * @return 좌표가 뷰포트 안에 있고 역투영에 성공하면 true입니다.
         */
        bool Deproject(const FVector2& Position, const FVector2& Size, FRay& Ray) const;

        bool IsMouseCursorVisible() const;

        /** @brief 이 게임 뷰포트의 피사계 심도 표시 플래그를 설정합니다. */
        void SetDepthOfFieldShowFlag(bool Enabled);
        void SetPhysicsBodiesView(bool Enabled, float LineThickness);

        /**
         * @brief 월드의 내비메시를 뷰포트에 겹쳐 그릴지 설정합니다.
         * @param[in] Enabled true이면 매 프레임 현재 내비메시를 그립니다. 실행 중에 타일이 바뀌면 바뀐 모양을 따라갑니다.
         * @param[in] LineThickness 선 굵기의 기준값입니다.
         */
        void SetNavMeshView(bool Enabled, float LineThickness);

        /**
         * @brief 게임 뷰포트가 연결된 월드에 프레임 입력을 전달합니다.
         * @param[in] Input 키·마우스 상태를 조회할 공통 입력입니다.
         * @param[in] DeltaTime 프레임에서 진행할 초 단위 시간입니다.
         * @param[in] Size 렌더 타깃의 픽셀 크기입니다.
         * @param[in] ImageOrigin 입력 좌표계에서 뷰포트 이미지의 좌상단입니다.
         * @param[in] ImageSize 화면에 표시되는 뷰포트 이미지의 크기입니다.
         */
        void ProcessInput(const Core::FInput& Input, float DeltaTime, const FVector2& Size, const FVector2& ImageOrigin, const FVector2& ImageSize);

        /**
         * @brief 뷰포트 또는 패널의 현재 내용을 그립니다.
         * @param[in] Viewport 출력 타깃과 크기를 제공하는 뷰포트입니다.
         */
        void Draw(Engine::FSceneViewport* Viewport) override;

    private:
        /**
         * @brief 월드 조회와 실행을 제공하는 엔진의 비소유 주소입니다.
         */
        Engine::UEngine* mEngine{};

        /**
         * @brief 클라이언트가 사용하는 실행 월드의 세대 핸들입니다.
         */
        Engine::FWorldHandle mWorld{};
        bool mShowDepthOfField{true};
        float mPhysicsBodyLineThickness{};

        /**
         * @brief 내비메시를 겹쳐 그릴 선 굵기이며, 0이면 그리지 않습니다.
         */
        float mNavMeshLineThickness{};

        /**
         * @brief 마지막으로 그린 내비메시의 월드입니다. 월드가 바뀌면 형상을 다시 만듭니다.
         */
        Engine::FWorldHandle mNavMeshWorld{};

        /**
         * @brief mNavMeshGeometry를 만들 때의 내비메시 번호입니다. 번호가 달라지면 형상을 다시 만듭니다.
         */
        Uint32 mNavMeshRevision{};

        /**
         * @brief 마지막으로 만든 내비메시 도형이며, 번호가 같은 동안 재사용합니다.
         */
        Engine::FNavMeshDebugGeometry mNavMeshGeometry{};
    };

}
