#include "UIBuffFunctions.h"
#include "Buff.h"
#include "PlayerHUD.h"

void UAbilityProcFunction::OnApply(const FBuffApplyEvent& ApplyEvent)
{
	const ASaiyoraPlayerCharacter* PlayerTarget = Cast<ASaiyoraPlayerCharacter>(GetOwningBuff()->GetAppliedTo());
	if (!IsValid(PlayerTarget) || !PlayerTarget->IsLocallyControlled())
	{
		return;
	}
	LocalPlayerHUD = PlayerTarget->GetPlayerHUD();
	if (!IsValid(LocalPlayerHUD))
	{
		return;
	}
	LocalPlayerHUD->AddAbilityProcs(GetOwningBuff(), AbilityClasses);
}

void UAbilityProcFunction::OnRemove(const FBuffRemoveEvent& RemoveEvent)
{
	if (!IsValid(LocalPlayerHUD))
	{
		return;
	}
	LocalPlayerHUD->RemoveAbilityProcs(GetOwningBuff(), AbilityClasses);
}