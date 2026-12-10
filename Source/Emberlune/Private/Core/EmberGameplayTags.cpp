#include "Core/EmberGameplayTags.h"

namespace EmberTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event, "Event", "Root of all Emberlune game events.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Interact, "Event.Interact", "An interactable object was used.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Location_Reached, "Event.Location.Reached", "The player reached a location marker.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Dialogue_Ended, "Event.Dialogue.Ended", "A player dialogue with an NPC ended.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Quest_Accept, "Event.Quest.Accept", "A dialogue response gives a quest.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Quest_Report, "Event.Quest.Report", "A dialogue response reports a quest.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Item_Grant, "Event.Item.Grant", "Something gives the player an item (TargetId = ItemId).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Item_Acquired, "Event.Item.Acquired", "An item entered the inventory (TargetId = ItemId).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Item_Remove, "Event.Item.Remove", "Something takes items from the player (TargetId = ItemId).");
}
