// Emberlune - 네이티브 게임플레이 태그. 이벤트 키를 여기서 고정해 발행자와 구독자가 문자열을 직접 쓰지 않게 함.

#pragma once

#include "NativeGameplayTags.h"

namespace EmberTags
{
	/** 모든 게임 이벤트의 루트. 이걸 구독하면 모든 이벤트를 받음. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event);
	/** 상호작용 오브젝트를 사용함. TargetId = AInteractableActor::TargetId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact);
	/** 플레이어가 위치 마커에 도착함. TargetId = ALocationMarker::LocationId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Location_Reached);
	/** 플레이어 대화가 끝남. TargetId = ANPCCharacter::NPCId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Dialogue_Ended);
	/** 대화 응답이 퀘스트를 제안함. TargetId = QuestId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Quest_Accept);
	/** 대화 응답이 퀘스트를 보고함. TargetId = QuestId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Quest_Report);
	/** 아이템을 주라는 요청 (줍기, 퀘스트 보상, 대화). TargetId = ItemId, Count = 개수. 인벤토리가 처리함. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Item_Grant);
	/** 인벤토리에 아이템이 실제로 들어옴. TargetId = ItemId, Count = 개수. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Item_Acquired);
	/** 아이템을 가져가라는 요청 (예: 모으기 퀘스트 보고). TargetId = ItemId, Count = 개수. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Item_Remove);
}
