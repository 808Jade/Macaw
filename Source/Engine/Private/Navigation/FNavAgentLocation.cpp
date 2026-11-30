/**
 * @file FNavAgentLocation.cpp
 * @brief 길찾기에 사용할 액터 위치의 구현입니다.
 * @ingroup Engine
 */

#include "Core/Types.h"
#include "Engine/Navigation/FNavAgentLocation.h"
#include "CoreUObject/Reflection/Cast.h"
#include "Engine/AActor.h"
#include "Engine/Component/UMeshComponent.h"
#include "Engine/Component/UShapeComponent.h"

namespace Engine {

    /**
     * @brief 메시와 충돌 도형 경계의 바닥 중심을 반환합니다.
     */
    FVector Engine::FNavAgentLocation::FindFootLocation(const Engine::AActor& Actor) {
        FVector Minimum{};
        FVector Maximum{};
        bool HasBounds{};

        for (const auto& Component : Actor.GetComponents()) {
            // 빌보드와 텍스트는 몸이 아닌 표시용이라 경계에서 뺍니다.
            const Engine::UPrimitiveComponent* Body{CoreUObject::Cast<Engine::UMeshComponent>(Component.get())};

            if (Body == nullptr) {
                Body = CoreUObject::Cast<Engine::UShapeComponent>(Component.get());
            }

            if (Body == nullptr) {
                continue;
            }

            const FBox Bounds{Body->GetWorldBounds()};
            Minimum = HasBounds ? Minimum.Min(Bounds.mMinimum) : Bounds.mMinimum;
            Maximum = HasBounds ? Maximum.Max(Bounds.mMaximum) : Bounds.mMaximum;
            HasBounds = true;
        }

        if (!HasBounds) {
            return Actor.GetActorLocation();
        }

        return FVector{(Minimum.x + Maximum.x) * 0.5f, (Minimum.y + Maximum.y) * 0.5f, Minimum.z};
    }

}
