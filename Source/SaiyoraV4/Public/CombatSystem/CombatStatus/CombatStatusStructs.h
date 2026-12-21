#pragma once
#include "CoreMinimal.h"
#include "CombatEnums.h"
#include "CombatStructs.h"
#include "CombatStatusStructs.generated.h"

USTRUCT(BlueprintType)
struct FPlaneSwapEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool bSuccess = false;
	UPROPERTY(BlueprintReadOnly)
	TArray<EPlaneSwapFailReason> FailReasons;
	FCombatDelegateProxy Restriction;
	
	UPROPERTY(BlueprintReadOnly)
	ESaiyoraPlane PreviousPlane = ESaiyoraPlane::Neither;
	UPROPERTY(BlueprintReadOnly)
	ESaiyoraPlane NewPlane = ESaiyoraPlane::Neither;
	UPROPERTY(BlueprintReadOnly)
	UObject* Source = nullptr;

	UPROPERTY()
	int EventID = -1;

#if !UE_BUILD_SHIPPING
	void DEBUG_ToString(FString& OutString) const;
#endif
};

//Restriction function for conditionally preventing plane swaps.
DECLARE_DYNAMIC_DELEGATE_RetVal_OneParam(bool, FPlaneSwapRestriction, const FPlaneSwapEvent&, PlaneSwapEvent);
//Delegate for firing when a plane swap event happens. Includes the event struct.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FPlaneSwapEventNotification, UCombatStatusComponent*, Handler, const FPlaneSwapEvent&, PlaneSwapEvent);
//Delegate for firing when a combatant changes planes for any reason.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPlaneSwapNotification, UCombatStatusComponent*, Handler);