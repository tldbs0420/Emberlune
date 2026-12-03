// Emberlune - Presentation 계층. 애니메이션 시퀀스에서 발이 땅에 닿는 프레임에 놓는 노티파이.
// 어떤 소리를 낼지는 캐릭터의 UFootstepComponent가 바닥 재질을 보고 정함.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_Footstep.generated.h"

UCLASS(meta = (DisplayName = "Ember Footstep"))
class UAnimNotify_Footstep : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override { return TEXT("Footstep"); }
};
