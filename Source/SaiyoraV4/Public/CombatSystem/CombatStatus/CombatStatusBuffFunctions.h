#pragma once
#include "CoreMinimal.h"
#include "BuffFunctionality.h"
#include "CombatStatusStructs.h"
#include "CombatStatusBuffFunctions.generated.h"

class UCombatStatusComponent;

//A buff function that restricts plane swapping while the buff is applied.
UCLASS()
class SAIYORAV4_API UPlaneSwapRestrictionFunction : public UBuffFunction
{
	GENERATED_BODY()

public:

	UPlaneSwapRestrictionFunction();
	virtual void OnApply(const FBuffApplyEvent& ApplyEvent) override;
	virtual void OnRemove(const FBuffRemoveEvent& RemoveEvent) override;
	virtual bool IsUnique() const override { return true; }

private:
	
	UPROPERTY(Transient)
	FPlaneSwapRestriction Restriction;
	UPROPERTY()
	UCombatStatusComponent* TargetHandler = nullptr;
	bool bSuccess = false;
};
