#include "UI/FloatingHealthBar.h"
#include "Buff.h"
#include "BuffHandler.h"
#include "CastBar.h"
#include "DamageHandler.h"
#include "FloatingBuffIcon.h"
#include "SaiyoraCombatInterface.h"
#include "SaiyoraCombatLibrary.h"
#include "SaiyoraPlayerCharacter.h"

void UFloatingHealthBar::Init(AActor* TargetActor)
{
	if (!IsValid(BuffIconClass))
	{
		UE_LOG(LogTemp, Warning, TEXT("Floating health bar tried to init with invalid buff icon class."));
		RemoveFromParent();
		return;
	}
	
	LocalPlayer = USaiyoraCombatLibrary::GetLocalSaiyoraPlayer(GetOwningPlayer()->GetWorld());
	if (!IsValid(LocalPlayer))
	{
		UE_LOG(LogTemp, Warning, TEXT("Floating health bar got a null local player during Init."));
		RemoveFromParent();
		return;
	}
	
	if (!IsValid(TargetActor) || !TargetActor->Implements<USaiyoraCombatInterface>())
	{
		UE_LOG(LogTemp, Warning, TEXT("Floating health bar tried to init with an invalid target actor, or its target actor didn't implement the combat interface."));
		RemoveFromParent();
		return;
	}
	
	UDamageHandler* TargetDamageHandler = ISaiyoraCombatInterface::Execute_GetDamageHandler(TargetActor);
	if (IsValid(TargetDamageHandler))
	{
		TargetDamageHandler->OnMaxHealthChanged.AddDynamic(this, &UFloatingHealthBar::UpdateHealth);
		TargetDamageHandler->OnHealthChanged.AddDynamic(this, &UFloatingHealthBar::UpdateHealth);
		TargetDamageHandler->OnAbsorbChanged.AddDynamic(this, &UFloatingHealthBar::UpdateAbsorb);
		TargetDamageHandler->OnLifeStatusChanged.AddDynamic(this, &UFloatingHealthBar::UpdateLifeStatus);
		UpdateHealth(TargetDamageHandler);
		UpdateAbsorb(TargetDamageHandler);
		UpdateLifeStatus(TargetDamageHandler);
	}
	else if (IsValid(HealthOverlay))
	{
		HealthOverlay->RemoveFromParent();
	}
	
	TargetBuffHandler = ISaiyoraCombatInterface::Execute_GetBuffHandler(TargetActor);
	if (IsValid(TargetBuffHandler))
	{
		TargetBuffHandler->OnIncomingBuffApplied.AddDynamic(this, &UFloatingHealthBar::OnIncomingBuffApplied);
	}
	else
	{
		if (IsValid(BuffBox))
		{
			BuffBox->RemoveFromParent();
		}
		if (IsValid(DebuffBox))
		{
			DebuffBox->RemoveFromParent();
		}
	}

	if (IsValid(CastBar))
	{
		CastBar->InitCastBar(TargetActor);
	}
}

#pragma region Health

void UFloatingHealthBar::UpdateHealth(UDamageHandler* Handler)
{
	const float NewPercent = Handler->GetMaxHealth() <= 0.0f ? 0.0f : FMath::Clamp(Handler->GetCurrentHealth() / Handler->GetMaxHealth(), 0.0f, 1.0f);
	if (IsValid(HealthBar))
	{
		HealthBar->SetPercent(NewPercent);
	}
	if (IsValid(HealthText))
	{
		FNumberFormattingOptions Options;
		Options.MaximumFractionalDigits = 0;
		HealthText->SetText(FText::AsNumber(FMath::RoundToInt(NewPercent * 100), &Options));
	}
}

void UFloatingHealthBar::UpdateAbsorb(UDamageHandler* Handler)
{
	const float NewPercent = Handler->GetMaxHealth() <= 0.0f ? 0.0f : FMath::Clamp(Handler->GetCurrentAbsorb() / Handler->GetMaxHealth(), 0.0f, 1.0f);
	if (IsValid(AbsorbBar))
	{
		AbsorbBar->SetPercent(NewPercent);
	}
}

void UFloatingHealthBar::UpdateLifeStatus(UDamageHandler* Handler)
{
	if (Handler->GetLifeStatus() != ELifeStatus::Alive)
	{
		RemoveFromParent();
	}
}

#pragma endregion
#pragma region Buffs

void UFloatingHealthBar::OnIncomingBuffApplied(const FBuffApplyEvent& Event)
{
	if (!IsValid(Event.AffectedBuff) || !Event.AffectedBuff->ShouldDisplayOnNameplate())
	{
		return;
	}
	UFloatingBuffIcon* BuffIcon = CreateWidget<UFloatingBuffIcon>(this, BuffIconClass);
	if (IsValid(BuffIcon))
	{
		UWrapBox* BoxToAddTo = Event.AffectedBuff->GetBuffType() == EBuffType::Buff ? BuffBox : DebuffBox;
		BoxToAddTo->AddChildToWrapBox(BuffIcon);
		BuffIcon->Init(Event.AffectedBuff);
	}
}

#pragma endregion