#include "Player/EmberCameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UEmberCameraComponent::UEmberCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	// 이번 프레임에 캐릭터가 이동한 뒤.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	bUsePawnControlRotation = false;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);

	ThirdPersonMode = CreateDefaultSubobject<UThirdPersonCameraMode>(TEXT("ThirdPersonMode"));
	FirstPersonMode = CreateDefaultSubobject<UFirstPersonCameraMode>(TEXT("FirstPersonMode"));
}

void UEmberCameraComponent::BeginPlay()
{
	Super::BeginPlay();

	Modes.Reset();
	Modes.Add(TScriptInterface<ICameraMode>(ThirdPersonMode.Get()));
	Modes.Add(TScriptInterface<ICameraMode>(FirstPersonMode.Get()));

	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		// 기본 설정에서는 숨긴 뼈의 갱신이 멈춰, 머리를 따라가는 1인칭 카메라가 숨긴 순간의 위치에 굳음.
		if (USkeletalMeshComponent* Mesh = Character->GetMesh())
		{
			Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}

		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			AddTickPrerequisiteComponent(Movement);
		}
	}

	SwitchTo(0, true);
}

ECameraModeId UEmberCameraComponent::GetCurrentModeId() const
{
	return CurrentMode ? CurrentMode->GetModeId() : ECameraModeId::ThirdPerson;
}

void UEmberCameraComponent::ToggleMode()
{
	if (Modes.Num() > 0)
	{
		SwitchTo((CurrentModeIndex + 1) % Modes.Num(), false);
	}
}

void UEmberCameraComponent::AddZoom(float Amount)
{
	if (CurrentMode)
	{
		CurrentMode->AddZoom(Amount);
	}
}

void UEmberCameraComponent::SetModeById(ECameraModeId ModeId, bool bInstant)
{
	for (int32 Index = 0; Index < Modes.Num(); ++Index)
	{
		if (Modes[Index] && Modes[Index]->GetModeId() == ModeId)
		{
			SwitchTo(Index, bInstant);
			return;
		}
	}
}

void UEmberCameraComponent::SwitchTo(int32 ModeIndex, bool bInstant)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Modes.IsValidIndex(ModeIndex) || !Modes[ModeIndex])
	{
		return;
	}

	if (ModeIndex == CurrentModeIndex)
	{
		if (bInstant)
		{
			bIsBlending = false;
		}
		return;
	}

	if (CurrentMode)
	{
		CurrentMode->OnExit(Character);
	}

	CurrentModeIndex = ModeIndex;
	CurrentMode = Modes[ModeIndex];
	CurrentMode->OnEnter(Character);

	// 지금 카메라가 있는 위치에서부터 블렌드해서 입력을 반복해도 튀지 않게 함.
	if (bInstant || !bHasLastView || BlendTime <= 0.f)
	{
		bIsBlending = false;
		BlendAlpha = 1.f;
	}
	else
	{
		BlendFrom = LastView;
		BlendAlpha = 0.f;
		bIsBlending = true;
	}
}

void UEmberCameraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !CurrentMode)
	{
		return;
	}

	CurrentMode->UpdateMode(DeltaTime);

	FEmberCameraView Target;
	CurrentMode->ComputeView(Character, Target);

	FEmberCameraView Final = Target;
	if (bIsBlending)
	{
		BlendAlpha = FMath::Min(1.f, BlendAlpha + DeltaTime / BlendTime);
		const float Alpha = FMath::SmoothStep(0.f, 1.f, BlendAlpha);

		Final.Location = FMath::Lerp(BlendFrom.Location, Target.Location, Alpha);
		Final.Rotation = FQuat::Slerp(BlendFrom.Rotation.Quaternion(), Target.Rotation.Quaternion(), Alpha).Rotator();
		Final.FOV = FMath::Lerp(BlendFrom.FOV, Target.FOV, Alpha);

		if (BlendAlpha >= 1.f)
		{
			bIsBlending = false;
		}
	}

	SetWorldLocationAndRotation(Final.Location, Final.Rotation);
	SetFieldOfView(Final.FOV);
	UpdateHeadVisibility(Final.Location);

	LastView = Final;
	bHasLastView = true;
}

void UEmberCameraComponent::UpdateHeadVisibility(const FVector& CameraLocation)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (!Mesh || !Mesh->DoesSocketExist(HeadBone))
	{
		return;
	}

	// 머리 뼈는 목덜미에 있으므로 머리 중심은 조금 위. 경계에서 깜빡이지 않게 다시 보일 때는 더 멀어져야 함.
	const FVector HeadCenter = Mesh->GetSocketLocation(HeadBone) + FVector(0.f, 0.f, 8.f);
	const float Threshold = bHeadHidden ? HeadHideDistance + 6.f : HeadHideDistance;
	const bool bHide = FVector::Dist(CameraLocation, HeadCenter) < Threshold;
	if (bHide != bHeadHidden)
	{
		bHeadHidden = bHide;
		if (bHide)
		{
			Mesh->HideBoneByName(HeadBone, PBO_None);
		}
		else
		{
			Mesh->UnHideBoneByName(HeadBone);
		}
		SetShadowBodyActive(Mesh, bHide);
	}

	if (bHeadHidden && ShadowBody)
	{
		// 이번 프레임의 포즈를 바로 복사하므로 그림자가 한 프레임 늦지 않음.
		ShadowBody->CopyPoseFromSkeletalComponent(Mesh);
		ShadowBody->RefreshBoneTransforms();
	}
}

void UEmberCameraComponent::SetShadowBodyActive(USkeletalMeshComponent* Mesh, bool bActive)
{
	if (bActive && !ShadowBody)
	{
		// Leader Pose로 따라가게 하면 뼈 숨김까지 따라가 그림자에도 머리가 없으므로, 포즈만 복사하는 컴포넌트를 씀.
		ShadowBody = NewObject<UPoseableMeshComponent>(GetOwner(), TEXT("ShadowBody"), RF_Transient);
		ShadowBody->SetSkinnedAssetAndUpdate(Mesh->GetSkinnedAsset());
		for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
		{
			ShadowBody->SetMaterial(Index, Mesh->GetMaterial(Index));
		}
		ShadowBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShadowBody->SetGenerateOverlapEvents(false);
		ShadowBody->SetCanEverAffectNavigation(false);
		ShadowBody->PrimaryComponentTick.bStartWithTickEnabled = false;
		ShadowBody->bUseAttachParentBound = true;
		ShadowBody->SetHiddenInGame(true);
		ShadowBody->SetCastHiddenShadow(true);
		ShadowBody->SetupAttachment(Mesh);
		ShadowBody->RegisterComponent();
	}

	if (ShadowBody)
	{
		ShadowBody->SetCastShadow(bActive);
		Mesh->SetCastShadow(!bActive);
	}
}
