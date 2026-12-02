/**
 * @file APlayerStart.h
 * @brief 레벨 진입 시 플레이어가 시작할 위치와 방향을 지정하는 액터입니다.
 * @ingroup Engine
 */

#pragma once

#include "Core/ReflectionMacros.h"
#include "Engine/AActor.h"
#include "APlayerStart.generated.h"

namespace Engine {

    class UCapsuleComponent;

    /**
     * @brief 플레이어의 시작 위치·회전과 진입 지점을 구분하는 태그를 보관하는 액터입니다.
     * @details 언리얼 APlayerStart에 대응합니다. 레벨에 여러 개를 두고 PlayerStartTag로 진입 지점을 구분할 수 있습니다.
     * @ingroup Engine
     */
    UCLASS()
    class APlayerStart final : public Engine::AActor {
        GENERATED_BODY()

    public:
        /**
         * @brief 컴포넌트가 없는 시작 지점 액터를 구성합니다.
         */
        APlayerStart();

        /**
         * @brief 시작 지점 액터를 정리합니다.
         */
        ~APlayerStart() override;

    public:
        /**
         * @brief 충돌하지 않는 시작 위치 표시용 기본 캡슐 컴포넌트를 추가합니다.
         * @return 컴포넌트가 없던 액터에 추가하면 true입니다.
         */
        bool InitializeDefaultComponents() override;

        /**
         * @brief 시작 위치와 크기를 표시하는 기본 캡슐 컴포넌트를 반환합니다.
         * @return 액터가 소유한 컴포넌트의 비소유 주소이며, 없으면 nullptr입니다.
         */
        Engine::UCapsuleComponent* GetCapsuleComponent() const;

        /**
         * @brief 진입 지점을 구분하는 태그를 반환합니다.
         * @return UTF-8 태그 문자열이며, 지정하지 않았으면 비어 있습니다.
         */
        const Core::FString& GetPlayerStartTag() const;

        /**
         * @brief 진입 지점을 구분하는 태그를 설정합니다.
         * @param[in] Tag 레벨 전환 시 목적지 시작 지점을 선택할 태그입니다.
         * @return 항상 true입니다.
         */
        bool SetPlayerStartTag(const Core::FString& Tag);

    private:
        /**
         * @brief 레벨 전환 시 여러 PlayerStart 중 목적지 진입 지점을 선택할 때 비교하는 태그입니다.
         */
        UPROPERTY(Edit, Serialize, Category = "PlayerStart", Getter = GetPlayerStartTag, Setter = SetPlayerStartTag)
        Core::FString mPlayerStartTag{};
    };

}
