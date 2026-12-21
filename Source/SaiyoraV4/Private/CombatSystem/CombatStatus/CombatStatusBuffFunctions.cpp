#include "CombatStatusBuffFunctions.h"
#include "Buff.h"
#include "CombatStatusComponent.h"
#include "SaiyoraCombatInterface.h"

UPlaneSwapRestrictionFunction::UPlaneSwapRestrictionFunction()
{
	SetDelegateProperty(GET_MEMBER_NAME_CHECKED(UPlaneSwapRestrictionFunction, Restriction));
}

void UPlaneSwapRestrictionFunction::OnApply(const FBuffApplyEvent& ApplyEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	TargetHandler = ISaiyoraCombatInterface::Execute_GetCombatStatusComponent(GetOwningBuff()->GetAppliedTo());
	if (!IsValid(TargetHandler))
	{
		return;
	}
	bSuccess = TargetHandler->AddPlaneSwapRestriction(Restriction);
}

void UPlaneSwapRestrictionFunction::OnRemove(const FBuffRemoveEvent& RemoveEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	if (!IsValid(TargetHandler) || !bSuccess)
	{
		return;
	}
	TargetHandler->RemovePlaneSwapRestriction(Restriction);
}