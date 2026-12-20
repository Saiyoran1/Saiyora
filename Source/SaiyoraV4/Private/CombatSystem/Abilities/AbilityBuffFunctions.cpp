#include "AbilityBuffFunctions.h"
#include "AbilityComponent.h"
#include "Buff.h"
#include "CombatAbility.h"
#include "SaiyoraCombatInterface.h"

#pragma region Complex Ability Modifier

UComplexAbilityModifierFunction::UComplexAbilityModifierFunction()
{
	SetDelegateProperty(GET_MEMBER_NAME_CHECKED(UComplexAbilityModifierFunction, Modifier));
}

void UComplexAbilityModifierFunction::OnApply(const FBuffApplyEvent& ApplyEvent)
{
	TargetHandler = IsValid(GetOwningBuff()->GetAppliedTo()) && GetOwningBuff()->GetAppliedTo()->Implements<USaiyoraCombatInterface>()
		? ISaiyoraCombatInterface::Execute_GetAbilityComponent(GetOwningBuff()->GetAppliedTo()) : nullptr;
	if (!IsValid(TargetHandler))
	{
		return;
	}
	switch (ModifierType)
	{
	case EComplexAbilityModType::CastLength :
		TargetHandler->AddCastLengthModifier(Modifier);
		break;
	case EComplexAbilityModType::CooldownLength :
		TargetHandler->AddCooldownModifier(Modifier);
		break;
	case EComplexAbilityModType::GlobalCooldownLength :
		TargetHandler->AddGlobalCooldownModifier(Modifier);
		break;
	default :
		break;
	}
}

void UComplexAbilityModifierFunction::OnRemove(const FBuffRemoveEvent& RemoveEvent)
{
	if (!IsValid(TargetHandler))
	{
		return;
	}
	switch (ModifierType)
	{
	case EComplexAbilityModType::CastLength :
		TargetHandler->RemoveCastLengthModifier(Modifier);
		break;
	case EComplexAbilityModType::CooldownLength :
		TargetHandler->RemoveCooldownModifier(Modifier);
		break;
	case EComplexAbilityModType::GlobalCooldownLength :
		TargetHandler->RemoveGlobalCooldownModifier(Modifier);
		break;
	default :
		break;
	}
}

#pragma endregion 
#pragma region Simple Ability Modifier

void USimpleAbilityModifierFunction::OnApply(const FBuffApplyEvent& ApplyEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	const UAbilityComponent* AbilityHandler = ISaiyoraCombatInterface::Execute_GetAbilityComponent(GetOwningBuff()->GetAppliedTo());
	if (!IsValid(AbilityHandler))
	{
		return;
	}
	for (FSimpleAbilityModifier& Modifier : Modifiers)
	{
		Modifier.Ability = AbilityHandler->FindActiveAbility(Modifier.AbilityClass);
		if (!IsValid(Modifier.Ability))
		{
			continue;
		}
		Modifier.Modifier.BuffSource = GetOwningBuff();
		switch (Modifier.ModType)
		{
		case ESimpleAbilityModType::ChargeCost :
			Modifier.Handle = Modifier.Ability->AddChargeCostModifier(Modifier.Modifier);
			break;
		case ESimpleAbilityModType::MaxCharges :
			Modifier.Handle = Modifier.Ability->AddMaxChargeModifier(Modifier.Modifier);
			break;
		case ESimpleAbilityModType::ChargesPerCooldown :
			Modifier.Handle = Modifier.Ability->AddChargesPerCooldownModifier(Modifier.Modifier);
			break;
		default :
			break;
		}
	}
}

void USimpleAbilityModifierFunction::OnChange(const FBuffApplyEvent& ApplyEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	if (ApplyEvent.PreviousStacks == ApplyEvent.NewStacks)
	{
		return;
	}
	for (const FSimpleAbilityModifier& Modifier : Modifiers)
	{
		if (!IsValid(Modifier.Ability))
		{
			continue;
		}
		if (!Modifier.Modifier.bStackable)
		{
			continue;
		}
		switch (Modifier.ModType)
		{
		case ESimpleAbilityModType::ChargeCost :
			Modifier.Ability->UpdateChargeCostModifier(Modifier.Handle, Modifier.Modifier);
			break;
		case ESimpleAbilityModType::MaxCharges :
			Modifier.Ability->UpdateMaxChargeModifier(Modifier.Handle, Modifier.Modifier);
			break;
		case ESimpleAbilityModType::ChargesPerCooldown :
			Modifier.Ability->UpdateChargesPerCooldownModifier(Modifier.Handle, Modifier.Modifier);
			break;
		default :
			break;
		}
	}
}

void USimpleAbilityModifierFunction::OnRemove(const FBuffRemoveEvent& RemoveEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	for (const FSimpleAbilityModifier& Modifier : Modifiers)
	{
		if (!IsValid(Modifier.Ability))
		{
			continue;
		}
		switch (Modifier.ModType)
		{
		case ESimpleAbilityModType::ChargeCost :
			Modifier.Ability->RemoveChargeCostModifier(Modifier.Handle);
			break;
		case ESimpleAbilityModType::MaxCharges :
			Modifier.Ability->RemoveMaxChargeModifier(Modifier.Handle);
			break;
		case ESimpleAbilityModType::ChargesPerCooldown :
			Modifier.Ability->RemoveChargesPerCooldownModifier(Modifier.Handle);
			break;
		default :
			break;
		}
	}
}

#pragma endregion
#pragma region Ability Cost Modifier

void UAbilityCostModifierFunction::OnApply(const FBuffApplyEvent& ApplyEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	TargetHandler = ISaiyoraCombatInterface::Execute_GetAbilityComponent(GetOwningBuff()->GetAppliedTo());
	if (!IsValid(TargetHandler))
	{
		return;
	}
	for (FAbilityCostModifier& Modifier : Modifiers)
	{
		Modifier.Modifier.BuffSource = GetOwningBuff();
		if (Modifier.bSpecificAbility)
		{
			if (!IsValid(Modifier.AbilityClass))
			{
				continue;
			}
			Modifier.Ability = TargetHandler->FindActiveAbility(Modifier.AbilityClass);
			if (!IsValid(Modifier.Ability))
			{
				continue;
			}
			Modifier.Handle = Modifier.Ability->AddResourceCostModifier(Modifier.ResourceClass, Modifier.Modifier);
		}
		else
		{
			Modifier.Handle = TargetHandler->AddGenericResourceCostModifier(Modifier.ResourceClass, Modifier.Modifier);
		}
	}
}

void UAbilityCostModifierFunction::OnChange(const FBuffApplyEvent& ApplyEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	if (!IsValid(TargetHandler))
	{
		return;
	}
	if (ApplyEvent.PreviousStacks == ApplyEvent.NewStacks)
	{
		return;
	}
	for (const FAbilityCostModifier& Modifier : Modifiers)
	{
		if (!Modifier.Modifier.bStackable)
		{
			continue;
		}
		if (Modifier.bSpecificAbility)
		{
			if (!IsValid(Modifier.Ability))
			{
				continue;
			}
			Modifier.Ability->UpdateResourceCostModifier(Modifier.ResourceClass, Modifier.Handle, Modifier.Modifier);
		}
		else
		{
			TargetHandler->UpdateGenericResourceCostModifier(Modifier.ResourceClass, Modifier.Handle, Modifier.Modifier);
		}
	}
}

void UAbilityCostModifierFunction::OnRemove(const FBuffRemoveEvent& RemoveEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	if (!IsValid(TargetHandler))
	{
		return;
	}
	for (const FAbilityCostModifier& Modifier : Modifiers)
	{
		if (Modifier.bSpecificAbility)
		{
			if (!IsValid(Modifier.Ability))
			{
				continue;
			}
			Modifier.Ability->RemoveResourceCostModifier(Modifier.ResourceClass, Modifier.Handle);
		}
		else
		{
			TargetHandler->RemoveGenericResourceCostModifier(Modifier.ResourceClass, Modifier.Handle);
		}
	}
}

#pragma endregion
#pragma region Ability Class Restriction

void UAbilityClassRestrictionFunction::OnApply(const FBuffApplyEvent& ApplyEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	TargetComponent = ISaiyoraCombatInterface::Execute_GetAbilityComponent(GetOwningBuff()->GetAppliedTo());
	if (!IsValid(TargetComponent))
	{
		return;
	}
	for (const TSubclassOf<UCombatAbility> AbilityClass : RestrictClasses)
	{
		if (IsValid(AbilityClass))
		{
			TargetComponent->AddAbilityClassRestriction(GetOwningBuff(), AbilityClass);
		}
	}
}

void UAbilityClassRestrictionFunction::OnRemove(const FBuffRemoveEvent& RemoveEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	if (!IsValid(TargetComponent))
	{
		return;
	}
	for (const TSubclassOf<UCombatAbility> AbilityClass : RestrictClasses)
	{
		if (IsValid(AbilityClass))
		{
			TargetComponent->RemoveAbilityClassRestriction(GetOwningBuff(), AbilityClass);
		}
	}
}

#pragma endregion
#pragma region Ability Tag Restriction

void UAbilityTagRestrictionFunction::OnApply(const FBuffApplyEvent& ApplyEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	TargetComponent = ISaiyoraCombatInterface::Execute_GetAbilityComponent(GetOwningBuff()->GetAppliedTo());
	if (!IsValid(TargetComponent))
	{
		return;
	}
	TArray<FGameplayTag> Tags;
	RestrictTags.GetGameplayTagArray(Tags);
	for (const FGameplayTag Tag : Tags)
	{
		if (Tag.IsValid())
		{
			TargetComponent->AddAbilityTagRestriction(GetOwningBuff(), Tag);
		}
	}
}

void UAbilityTagRestrictionFunction::OnRemove(const FBuffRemoveEvent& RemoveEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	if (!IsValid(TargetComponent))
	{
		return;
	}
	TArray<FGameplayTag> Tags;
	RestrictTags.GetGameplayTagArray(Tags);
	for (const FGameplayTag Tag : Tags)
	{
		if (Tag.IsValid())
		{
			TargetComponent->RemoveAbilityTagRestriction(GetOwningBuff(), Tag);
		}
	}
}

#pragma endregion 
#pragma region Interrupt Restriction

UInterruptRestrictionFunction::UInterruptRestrictionFunction()
{
	SetDelegateProperty(GET_MEMBER_NAME_CHECKED(UInterruptRestrictionFunction, Restriction));
}

void UInterruptRestrictionFunction::OnApply(const FBuffApplyEvent& ApplyEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	TargetComponent = ISaiyoraCombatInterface::Execute_GetAbilityComponent(GetOwningBuff()->GetAppliedTo());
	if (!IsValid(TargetComponent))
	{
		return;
	}
	bSuccess = TargetComponent->AddInterruptRestriction(Restriction);
}

void UInterruptRestrictionFunction::OnRemove(const FBuffRemoveEvent& RemoveEvent)
{
	if (!GetOwningBuff()->HasAuthority())
	{
		return;
	}
	if (!IsValid(TargetComponent) || !bSuccess)
	{
		return;
	}
	TargetComponent->RemoveInterruptRestriction(Restriction);
}

#pragma endregion 