#include "BuffStructs.h"
#include "Buff.h"
#include "SaiyoraCombatLibrary.h"

#if !UE_BUILD_SHIPPING

void FBuffApplyEvent::DEBUG_ToString(FString& OutString) const
{
	OutString = FString::Printf(L"EventID: %i, BuffClass: %s, AffectedBuff: %s, ActionTaken: %s",
		EventID, *GetNameSafe(BuffClass), *GetNameSafe(AffectedBuff), *UEnum::GetDisplayValueAsText(ActionTaken).ToString());
	if (ActionTaken != EBuffApplyAction::Failed)
	{
		OutString.Append(FString::Printf(L", PreviousStacks: %i, NewStacks: %i, PreviousDuration: %.2f, NewDuration: %.2f, NewApplyTime: %.2f",
			PreviousStacks, NewStacks, PreviousDuration, NewDuration, NewApplyTime));
	}
	else
	{
		if (FailReasons.Num() > 0)
		{
			OutString.Append(", FailReasons: { ");
			for (int i = 0; i < FailReasons.Num(); i++)
			{
				if (i != 0)
				{
					OutString.Append(", ");
				}
				OutString.Append(*UEnum::GetDisplayValueAsText(FailReasons[i]).ToString());
			}
			OutString.Append(" }");
		}
		if (!IncomingRestriction.IsEmpty())
		{
			FString RestrictionString;
			IncomingRestriction.DEBUG_ToString(RestrictionString);
			OutString.Append(FString::Printf(L", IncomingRestriction: %s", *RestrictionString));
		}
		if (!OutgoingRestriction.IsEmpty())
		{
			FString RestrictionString;
			OutgoingRestriction.DEBUG_ToString(RestrictionString);
			OutString.Append(FString::Printf(L", OutgoingRestriction: %s", *RestrictionString));
		}
	}
	if (IsValid(AppliedBy))
	{
		OutString.Append(FString::Printf(L", AppliedBy: %s, OriginPlane: %s",
			*USaiyoraCombatLibrary::GetCombatantName(AppliedBy), *UEnum::GetDisplayValueAsText(OriginPlane).ToString()));
	}
	if (IsValid(AppliedTo))
	{
		OutString.Append(FString::Printf(L", AppliedTo: %s, TargetPlane: %s",
			*USaiyoraCombatLibrary::GetCombatantName(AppliedTo), *UEnum::GetDisplayValueAsText(TargetPlane).ToString()));
	}
	if (IsValid(Source))
	{
		OutString.Append(FString::Printf(L", Source: %s", *Source->GetName()));
	}
	if (CombatParams.Num() > 0)
	{
		OutString.Append(", Params: { ");
		for (int i = 0; i < CombatParams.Num(); i++)
		{
			if (i != 0)
			{
				OutString.Append(", ");
			}
			OutString.Append(USaiyoraCombatLibrary::CombatParamToString(CombatParams[i]));
		}
		OutString.Append(" }");
	}
}

void FBuffRemoveEvent::DEBUG_ToString(FString& OutString) const
{
	OutString = FString::Printf(L"EventID: %i, BuffClass: %s, AffectedBuff: %s, Result: %s, ExpireReason: %s",
		EventID, *GetNameSafe(IsValid(RemovedBuff) ? RemovedBuff->GetClass() : nullptr),
		*GetNameSafe(RemovedBuff),
		bResult ? TEXT("SUCCESS") : TEXT("FAILURE"),
		*UEnum::GetDisplayValueAsText(ExpireReason).ToString());
	if (IsValid(AppliedBy))
	{
		OutString.Append(FString::Printf(L", AppliedBy: %s", *USaiyoraCombatLibrary::GetCombatantName(AppliedBy)));
	}
	if (IsValid(RemovedFrom))
	{
		OutString.Append(FString::Printf(L", RemovedFrom: %s", *USaiyoraCombatLibrary::GetCombatantName(RemovedFrom)));
	}
	if (!bResult)
	{
		OutString.Append(", FailReasons: { ");
		for (int i = 0; i < FailReasons.Num(); i++)
		{
			if (i != 0)
			{
				OutString.Append(", ");
			}
			OutString.Append(*UEnum::GetDisplayValueAsText(FailReasons[i]).ToString());
		}
		OutString.Append(" }");
	}
}

#endif