#include "CombatStatusStructs.h"

#if	!UE_BUILD_SHIPPING
void FPlaneSwapEvent::DEBUG_ToString(FString& OutString) const
{
	OutString = FString::Printf(L"EventID: %i, Result: %s, PreviousPlane: %s, NewPlane: %s, Source: %s",
		EventID, bSuccess ? TEXT("SUCCESS") : TEXT("FAILURE"), *UEnum::GetDisplayValueAsText(PreviousPlane).ToString(),
		*UEnum::GetDisplayValueAsText(NewPlane).ToString(), *GetNameSafe(Source));
	if (!bSuccess)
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
		if (!Restriction.IsEmpty())
		{
			FString RestrictionString;
			Restriction.DEBUG_ToString(RestrictionString);
			OutString.Append(FString::Printf(L", Restriction: %s", *RestrictionString));
		}
	}
}
#endif