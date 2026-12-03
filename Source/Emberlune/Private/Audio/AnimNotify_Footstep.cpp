#include "Audio/AnimNotify_Footstep.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Audio/FootstepComponent.h"

void UAnimNotify_Footstep::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	// 애니메이션 에디터 미리보기처럼 컴포넌트가 없는 곳에서는 조용함.
	const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (UFootstepComponent* Footsteps = Owner ? Owner->FindComponentByClass<UFootstepComponent>() : nullptr)
	{
		Footsteps->HandleStep();
	}
}
