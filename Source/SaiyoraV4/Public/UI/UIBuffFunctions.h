#pragma once
#include "CoreMinimal.h"
#include "BuffFunctionality.h"
#include "UIBuffFunctions.generated.h"

class UPlayerHUD;
class UCombatAbility;

UCLASS()
class SAIYORAV4_API UAbilityProcFunction : public UBuffFunction
{
	GENERATED_BODY()

public:
	
	virtual void OnApply(const FBuffApplyEvent& ApplyEvent) override;
	virtual void OnRemove(const FBuffRemoveEvent& RemoveEvent) override;
	virtual bool IsUnique() const override { return true; }

private:
	
	UPROPERTY(EditAnywhere)
	TSet<TSubclassOf<UCombatAbility>> AbilityClasses;
	
	UPROPERTY()
	UPlayerHUD* LocalPlayerHUD = nullptr;
};