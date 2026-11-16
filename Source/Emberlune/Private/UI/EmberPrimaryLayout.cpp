#include "UI/EmberPrimaryLayout.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

UCommonActivatableWidgetStack* UEmberPrimaryLayout::GetStack(EEmberUILayer Layer) const
{
	switch (Layer)
	{
	case EEmberUILayer::Game:
		return GameStack;
	case EEmberUILayer::Menu:
		return MenuStack;
	case EEmberUILayer::Modal:
		return ModalStack;
	}
	return nullptr;
}
