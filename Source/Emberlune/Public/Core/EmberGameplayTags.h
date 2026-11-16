// Emberlune - native gameplay tags. Event keys are fixed here so that publishers and subscribers never use raw strings.

#pragma once

#include "NativeGameplayTags.h"

namespace EmberTags
{
	/** Root of all game events. Subscribing to this receives every event. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event);
	/** An interactable object was used. TargetId = AInteractableActor::TargetId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact);
	/** The player reached a location marker. TargetId = ALocationMarker::LocationId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Location_Reached);
	/** A player dialogue ended. TargetId = ANPCCharacter::NPCId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Dialogue_Ended);
	/** A dialogue response offers a quest. TargetId = QuestId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Quest_Accept);
	/** A dialogue response reports a quest. TargetId = QuestId. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Quest_Report);
}
