#include "Buff.h"
#include "BuffFunctionality.h"
#include "UnrealNetwork.h"
#include "BuffHandler.h"
#include "CombatDebugOptions.h"
#include "CombatLogComponent.h"
#include "SaiyoraCombatInterface.h"
#include "SaiyoraCombatLibrary.h"
#include "SaiyoraDevSettings.h"
#include "SaiyoraGameState.h"

#pragma region Initialization

UWorld* UBuff::GetWorld() const
{
    if (!HasAnyFlags(RF_ClassDefaultObject))
    {
        return GetOuter()->GetWorld();
    }
    return nullptr;
}

#if WITH_EDITOR
void UBuff::PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent)
{
    UObject::PostEditChangeProperty(PropertyChangedEvent);

    //Enforce uniqueness among buff functions that require it.
    if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(UBuff, BuffFunctionObjects))
    {
        for (int i = 0; i < BuffFunctionObjects.Num(); i++)
        {
            UBuffFunction* BuffFunction = BuffFunctionObjects[i];
            if (IsValid(BuffFunction) && BuffFunction->IsUnique())
            {
                for (int j = i - 1; j >= 0; j--)
                {
                    UBuffFunction* CheckAgainst = BuffFunctionObjects[j];
                    if (IsValid(CheckAgainst) && CheckAgainst->GetClass() == BuffFunction->GetClass())
                    {
                        BuffFunctionObjects[i] = nullptr;
                        break;
                    }
                }
            }
        }
    }
}
#endif

bool UBuff::HasAuthority() const
{
    const AActor* OuterActor = GetTypedOuter<AActor>();
    return IsValid(OuterActor) && OuterActor->HasAuthority();
}

void UBuff::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(UBuff, CreationEvent);
    DOREPLIFETIME(UBuff, LastApplyEvent);
    DOREPLIFETIME(UBuff, RemovalEvent);
}

void UBuff::InitializeBuff(FBuffApplyEvent& Event, UBuffHandler* NewHandler, const bool bIgnoreRestrictions, const EBuffApplicationOverrideType StackOverrideType,
        const int32 OverrideStacks, const EBuffApplicationOverrideType RefreshOverrideType, const float OverrideDuration)
{
    if (Status != EBuffStatus::Spawning || !IsValid(NewHandler))
    {
        return;
    }
    GameStateRef = GetWorld()->GetGameState<ASaiyoraGameState>();
    Handler = NewHandler;
    Event.ActionTaken = EBuffApplyAction::NewBuff;
    
    //Setup buff stacks
    Event.PreviousStacks = 0;
    switch (StackOverrideType)
    {
    case EBuffApplicationOverrideType::None :
        CurrentStacks = FMath::Clamp(DefaultInitialStacks, 1, MaximumStacks);
        break;
    case EBuffApplicationOverrideType::Replace :
        CurrentStacks = FMath::Clamp(OverrideStacks, 1, MaximumStacks);
        break;
    case EBuffApplicationOverrideType::Add :
        CurrentStacks = FMath::Clamp(DefaultInitialStacks + OverrideStacks, 1, MaximumStacks);
        break;
    default :
        CurrentStacks = FMath::Clamp(DefaultInitialStacks, 1, MaximumStacks);
        break;
    }
    Event.NewStacks = CurrentStacks;
    
    //Setup buff duration
    LastRefreshTime = GameStateRef->GetServerWorldTimeSeconds();
    Event.NewApplyTime = LastRefreshTime;
    Event.PreviousDuration = 0.0f;
    if (bFiniteDuration)
    {
        switch (RefreshOverrideType)
        {
        case EBuffApplicationOverrideType::None :
            Event.NewDuration = FMath::Clamp(DefaultInitialDuration, MinimumBuffDuration, MaximumDuration);
            break;
        case EBuffApplicationOverrideType::Replace :
            Event.NewDuration = FMath::Clamp(OverrideDuration, MinimumBuffDuration, MaximumDuration);
            break;
        case EBuffApplicationOverrideType::Add :
            Event.NewDuration = FMath::Clamp(DefaultInitialDuration + OverrideDuration, MinimumBuffDuration, MaximumDuration);
            break;
        default :
            Event.NewDuration = FMath::Clamp(DefaultInitialDuration, MinimumBuffDuration, MaximumDuration);
            break;
        }
        ExpireTime = LastRefreshTime + Event.NewDuration;
        ResetExpireTimer();
    }
    else
    {
        Event.NewDuration = 0.0f;
        ExpireTime = 0.0f;
    }
    
    CreationEvent = Event;
    bUndispellable = bIgnoreRestrictions;

    //Initial setup for buff function objects
    for (UBuffFunction* BuffFunction : BuffFunctionObjects)
    {
        if (IsValid(BuffFunction))
        {
            BuffFunction->InitializeBuffFunction(this);
        }
    }
    
    Status = EBuffStatus::Active;

    //Debug logging for this buff application.
    DEBUG_LOG_BUFF_APPLY(Handler, Event);
    //Combat logging for this buff application.
    GameStateRef->GetCombatLog()->LogBuffApplyEvent(Event);

    //Add ourselves to the handler arrays of the actor we are applied to and the actor we were applied by
    Handler->NotifyOfNewIncomingBuff(CreationEvent);
    //Run OnApply logic for buff function structs
    for (UBuffFunction* BuffFunction : BuffFunctionObjects)
    {
        if (BuffFunction)
        {
            BuffFunction->OnApply(CreationEvent);
        }
    }
    //Run child class OnApply logic
    OnApply(CreationEvent);
}

void UBuff::OnRep_CreationEvent()
{
    EARLY_OUT_DURING_TEARDOWN();
    if (Status != EBuffStatus::Spawning || CreationEvent.ActionTaken != EBuffApplyAction::NewBuff)
    {
        //The check for new buff is more to guard against replicating a default CreationEvent than anything else.
        return;
    }
    GameStateRef = GetWorld()->GetGameState<ASaiyoraGameState>();

    //Copy buff state from the replicated creation event
    CurrentStacks = CreationEvent.NewStacks;
    LastRefreshTime = CreationEvent.NewApplyTime;
    ExpireTime = CreationEvent.NewDuration + LastRefreshTime;

    //Initial setup for buff function structs
    for (UBuffFunction* BuffFunction : BuffFunctionObjects)
    {
        if (BuffFunction)
        {
            BuffFunction->InitializeBuffFunction(this);
        }
    }
    
    Status = EBuffStatus::Active;

    //Alert handlers of AppliedTo and AppliedBy to add us to their arrays locally
    if (IsValid(CreationEvent.AppliedTo) && CreationEvent.AppliedTo->Implements<USaiyoraCombatInterface>())
    {
        Handler = ISaiyoraCombatInterface::Execute_GetBuffHandler(CreationEvent.AppliedTo);
        if (IsValid(Handler))
        {
            //Debug logging for this buff's creation event.
            DEBUG_LOG_BUFF_APPLY(Handler, CreationEvent);
            Handler->NotifyOfNewIncomingBuff(CreationEvent);
        }
    }
    
    //Run OnApply logic for buff function structs
    for (UBuffFunction* BuffFunction : BuffFunctionObjects)
    {
        if (BuffFunction)
        {
            BuffFunction->OnApply(CreationEvent);
        }
    }
    //Run child class OnApply logic
    OnApply(CreationEvent);
    //If LastApplyEvent attempted to fire its OnRep before initialization, let it fire off now that we're set up.
    if (bPendingLastApplyEvent)
    {
        bPendingLastApplyEvent = false;
        OnRep_LastApplyEvent();
    }
}

#pragma endregion 
#pragma region Application

void UBuff::ApplyEvent(FBuffApplyEvent& ApplicationEvent, const EBuffApplicationOverrideType StackOverrideType,
        const int32 OverrideStacks, const EBuffApplicationOverrideType RefreshOverrideType, const float OverrideDuration)
{
    ApplicationEvent.AffectedBuff = this;
    ApplicationEvent.PreviousStacks = GetCurrentStacks();
    bool bStacked = false;
    if ((bStackable && CurrentStacks < MaximumStacks) || StackOverrideType != EBuffApplicationOverrideType::None)
    {
        switch (StackOverrideType)
        {
            case EBuffApplicationOverrideType::None :
                CurrentStacks = FMath::Clamp(CurrentStacks + DefaultStacksPerApply, 1, MaximumStacks);
                break;
            case EBuffApplicationOverrideType::Replace :
                CurrentStacks = FMath::Clamp(OverrideStacks, 1, MaximumStacks);
                break;
            case EBuffApplicationOverrideType::Add :
                CurrentStacks = FMath::Clamp(CurrentStacks + OverrideStacks, 1, MaximumStacks);
                break;
            default :
                CurrentStacks = FMath::Clamp(CurrentStacks + DefaultStacksPerApply, 1, MaximumStacks);
                break;
        }
        bStacked = true;
    }
    ApplicationEvent.NewStacks = CurrentStacks;
    ApplicationEvent.NewApplyTime = GameStateRef->GetServerWorldTimeSeconds();
    ApplicationEvent.PreviousDuration = GetRemainingTime();
    bool bRefreshed = false;
    if (bFiniteDuration && ((bRefreshable && GetRemainingTime() < MaximumDuration) || RefreshOverrideType != EBuffApplicationOverrideType::None))
    {
        LastRefreshTime = ApplicationEvent.NewApplyTime;
        switch (RefreshOverrideType)
        {
            case EBuffApplicationOverrideType::Replace :
                ExpireTime = LastRefreshTime + FMath::Clamp(OverrideDuration, MinimumBuffDuration, MaximumDuration);
                break;
            case EBuffApplicationOverrideType::Add :
                ExpireTime = LastRefreshTime + FMath::Clamp(GetRemainingTime() + OverrideDuration, MinimumBuffDuration, MaximumDuration);
                break;
            default :
                ExpireTime = LastRefreshTime + FMath::Clamp(GetRemainingTime() + DefaultDurationPerApply, MinimumBuffDuration, MaximumDuration);
                break;
        }
        ResetExpireTimer();
        bRefreshed = true;
    }
    ApplicationEvent.NewDuration = GetRemainingTime();
    ApplicationEvent.ActionTaken = bStacked ? (bRefreshed ? EBuffApplyAction::StackedAndRefreshed : EBuffApplyAction::Stacked) 
        : (bRefreshed ? EBuffApplyAction::Refreshed : EBuffApplyAction::Failed);
    if (ApplicationEvent.ActionTaken == EBuffApplyAction::Failed)
    {
        ApplicationEvent.FailReasons.AddUnique(EBuffApplyFailReason::NoStackRefreshOrDuplicate);
        return;
    }
    LastApplyEvent = ApplicationEvent;

    //Debug logging for this buff application.
    DEBUG_LOG_BUFF_APPLY(Handler, ApplicationEvent);
    //Combat logging for this buff application.
    GameStateRef->GetCombatLog()->LogBuffApplyEvent(ApplicationEvent);
    
    //Update buff functions
    for (UBuffFunction* BuffFunction : BuffFunctionObjects)
    {
        if (BuffFunction)
        {
            BuffFunction->OnChange(LastApplyEvent);
        }
    }
    OnApply(LastApplyEvent);
    OnUpdated.Broadcast(ApplicationEvent);
}

void UBuff::OnRep_LastApplyEvent()
{
    EARLY_OUT_DURING_TEARDOWN();
    if (Status != EBuffStatus::Active)
    {
        //Wait for CreationEvent replication to initialize the buff. This function will be called again if needed.
        bPendingLastApplyEvent = true;
        return;
    }
    //Check that we haven't already fired an OnRep for this event.
    if (LastApplyEventIDHandled == LastApplyEvent.EventID)
    {
        return;
    }
    LastApplyEventIDHandled = LastApplyEvent.EventID;
    
    CurrentStacks = LastApplyEvent.NewStacks;
    if (LastApplyEvent.ActionTaken == EBuffApplyAction::Refreshed || LastApplyEvent.ActionTaken == EBuffApplyAction::StackedAndRefreshed)
    {
        LastRefreshTime = LastApplyEvent.NewApplyTime;
        ExpireTime = LastApplyEvent.NewDuration + LastRefreshTime;
    }
    //Debug logging for this buff's most recent application.
    if (IsValid(Handler))
    {
        DEBUG_LOG_BUFF_APPLY(Handler, LastApplyEvent);
    }
    //Update buff functions
    for (UBuffFunction* BuffFunction : BuffFunctionObjects)
    {
        if (BuffFunction)
        {
            BuffFunction->OnChange(LastApplyEvent);
        }
    }
    OnApply(LastApplyEvent);
    OnUpdated.Broadcast(LastApplyEvent);
}

#pragma endregion
#pragma region Expiration

void UBuff::ResetExpireTimer()
{
    GetWorld()->GetTimerManager().ClearTimer(ExpireHandle);
    GetWorld()->GetTimerManager().SetTimer(ExpireHandle, this, &UBuff::CompleteExpireTimer, FMath::Max(MinimumBuffDuration, ExpireTime - LastRefreshTime));
}

void UBuff::CompleteExpireTimer()
{
    GetWorld()->GetTimerManager().ClearTimer(ExpireHandle);
    Handler->RemoveBuff(this, EBuffExpireReason::TimedOut);
}

float UBuff::GetRemainingTime() const
{
    return bFiniteDuration ? FMath::Max(0.0f, ExpireTime - GameStateRef->GetServerWorldTimeSeconds()) : 0.0f;
}

void UBuff::TerminateBuff(const FBuffRemoveEvent& Event)
{
    if (HasAuthority())
    {
        RemovalEvent = Event;
    }
    if (bFiniteDuration)
    {
        GetWorld()->GetTimerManager().ClearTimer(ExpireHandle);
    }
    Status = EBuffStatus::Removed;

    DEBUG_LOG_BUFF_REMOVE(Handler, Event);
    if (HasAuthority())
    {
        GameStateRef->GetCombatLog()->LogBuffRemoveEvent(Event);
    }
    
    //Run BuffFunction OnRemove logic
    for (UBuffFunction* BuffFunction : BuffFunctionObjects)
    {
        if (BuffFunction)
        {
            BuffFunction->OnRemove(Event);
        }
    }
    //Run derived class OnRemove logic
    OnRemove(Event);
    //Notify handlers to remove this buff from their arrays
    Handler->NotifyOfIncomingBuffRemoval(Event);
    //Fire off delegate for external OnRemoved logic
    OnRemoved.Broadcast(Event);
}

void UBuff::OnRep_RemovalEvent()
{
    EARLY_OUT_DURING_TEARDOWN();
    if (!RemovalEvent.bResult || Status == EBuffStatus::Removed)
    {
        return;
    }
    TerminateBuff(RemovalEvent);
}

#pragma endregion
#pragma region Display

bool UBuff::ShouldDisplayOnPlayerHUD() const
{
    switch (PlayerHUDDisplay)
    {
    case EBuffDisplayOption::NoDisplay :
        return false;
    case EBuffDisplayOption::Display :
        return true;
    case EBuffDisplayOption::DisplayOnlyFromSelf :
        {
            if (const ASaiyoraPlayerCharacter* Player = Cast<ASaiyoraPlayerCharacter>(GetAppliedBy()))
            {
                return Player->IsLocallyControlled();
            }
            return false;
        }
    default :
        return true;
    }
}

bool UBuff::ShouldDisplayOnNameplate() const
{
    switch (NameplateDisplay)
    {
    case EBuffDisplayOption::NoDisplay :
        return false;
    case EBuffDisplayOption::Display :
        return true;
    case EBuffDisplayOption::DisplayOnlyFromSelf :
        {
            if (const ASaiyoraPlayerCharacter* Player = Cast<ASaiyoraPlayerCharacter>(GetAppliedBy()))
            {
                return Player->IsLocallyControlled();
            }
            return false;
        }
    default :
        return true;
    }
}

bool UBuff::ShouldDisplayOnPartyFrame() const
{
    switch (PartyFrameDisplay)
    {
    case EBuffDisplayOption::NoDisplay :
        return false;
    case EBuffDisplayOption::Display :
        return true;
    case EBuffDisplayOption::DisplayOnlyFromSelf :
        {
            if (const ASaiyoraPlayerCharacter* Player = Cast<ASaiyoraPlayerCharacter>(GetAppliedBy()))
            {
                return Player->IsLocallyControlled();
            }
            return false;
        }
    default :
        return true;
    }
}

#pragma endregion
#pragma region DEBUG
#if !UE_BUILD_SHIPPING

void UBuff::DEBUG_DumpBuffState(FString& OutString)
{
    FString CreationString;
    CreationEvent.DEBUG_ToString(CreationString);
    OutString = FString::Printf(L"Buff %s: Status: %s, Stacks: %i, Duration: %f, CreationEvent: %s",
        *GetName(), *UEnum::GetDisplayValueAsText(Status).ToString(), CurrentStacks, GetRemainingTime(), *CreationString);
    //Last apply event is default until the first stack/refresh, so don't include it if it hasn't actually been set.
    if (LastApplyEvent.ActionTaken != EBuffApplyAction::Failed)
    {
        FString LastApplyString;
        LastApplyEvent.DEBUG_ToString(LastApplyString);
        OutString.Append(FString::Printf(L", LastApplyEvent: %s", *LastApplyString));
    }
}

#endif
#pragma endregion 