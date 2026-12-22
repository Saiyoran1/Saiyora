#pragma once
#include "CoreMinimal.h"
#include "BuffEnums.h"
#include "CombatStructs.h"
#include "DamageEnums.h"
#include "CombatLogStructs.generated.h"

struct FPlaneSwapEvent;
class UCombatStatusComponent;
struct FPendingResurrection;
class UDamageHandler;
struct FHealthEvent;
class UCombatLogComponent;
struct FBuffRemoveEvent;
struct FBuffApplyEvent;

USTRUCT()
struct FLoggedEventSource
{
	GENERATED_BODY()

	UPROPERTY()
	ECombatEventSourceType Type = ECombatEventSourceType::None;
	UPROPERTY()
	TSubclassOf<UObject> SourceClass = nullptr;

	FString ToString() const;

	FLoggedEventSource() {}
	FLoggedEventSource(const UObject* InSource);
};

//Base struct for all the log event types, since all events need an ID, timestamp, name, and logged flag.
USTRUCT()
struct FCombatLogEvent
{
	GENERATED_BODY()
	
	UPROPERTY()
	int EventID = -1;
	UPROPERTY()
	float Timestamp = -1.0f;
	mutable bool bLogged = false;

	virtual const TCHAR* GetEventName() const { return TEXT("INVALID"); }
	virtual bool Write(const UCombatLogComponent* LogComponent, FString& OutLog) const
	{
		checkf(false, TEXT("Tried to write a base-class combat log event to the log."));
		return false;
	}

	FCombatLogEvent() {}
	FCombatLogEvent(const int InID, const float InTime) : EventID(InID), Timestamp(InTime) {}
	virtual ~FCombatLogEvent() {}
};

USTRUCT()
struct FLoggedBuffApplyEvent : public FCombatLogEvent
{
	GENERATED_BODY()

	//The actor the buff was applied to.
	UPROPERTY()
	FCombatantID AppliedTo = FCombatantID();
	//The plane of the actor the buff was applied to, at application time.
	UPROPERTY()
	ESaiyoraPlane TargetPlane = ESaiyoraPlane::Both;

	//The actor the buff was applied by.
	UPROPERTY()
	FCombatantID AppliedBy = FCombatantID();
	//The plane of the actor the buff was applied by, at application time.
	UPROPERTY()
	ESaiyoraPlane OriginPlane = ESaiyoraPlane::Both;

	//The source of the buff, usually an ability, but can be anything
	UPROPERTY()
	FLoggedEventSource Source = FLoggedEventSource();

	//Whether this was a new application, stack, or refresh.
	UPROPERTY()
	EBuffApplyAction ActionTaken = EBuffApplyAction::Failed;
	//The buff class affected
	UPROPERTY()
	TSubclassOf<UBuff> BuffClass = nullptr;
	//The buff instance's stacks before this event
	UPROPERTY()
	int32 PreviousStacks = 0;
	//The buff instance's stacks after this event
	UPROPERTY()
	int32 NewStacks = 0;
	//The buff instance's remaining duration before this event
	UPROPERTY()
	float PreviousDuration = 0.0f;
	//The buff instance's remaining duration after this event
	UPROPERTY()
	float NewDuration = 0.0f;
	
	FLoggedBuffApplyEvent() {}
	FLoggedBuffApplyEvent(const FBuffApplyEvent& InEvent, const int InID, const float InTime);

	virtual bool Write(const UCombatLogComponent* LogComponent, FString& OutLog) const override;
	virtual const TCHAR* GetEventName() const override { return TEXT("BUFF_APPLY"); }
};

USTRUCT()
struct FLoggedBuffRemoveEvent : public FCombatLogEvent
{
	GENERATED_BODY()
	
	//The buff class affected.
	UPROPERTY()
	TSubclassOf<UBuff> BuffClass = nullptr;
	//The actor that originally applied this buff.
	UPROPERTY()
	FCombatantID AppliedBy = FCombatantID();
	//The actor the buff was applied to before being removed.
	UPROPERTY()
	FCombatantID RemovedFrom = FCombatantID();
	//A generic reason for why the buff was removed.
	UPROPERTY()
	EBuffExpireReason ExpireReason = EBuffExpireReason::Invalid;

	FLoggedBuffRemoveEvent() {}
	FLoggedBuffRemoveEvent(const FBuffRemoveEvent& InEvent, const int InID, const float InTime);

	virtual bool Write(const UCombatLogComponent* LogComponent, FString& OutLog) const override;
	virtual const TCHAR* GetEventName() const override { return TEXT("BUFF_REMOVE"); }
};

USTRUCT()
struct FLoggedHealthEvent : public FCombatLogEvent
{
	GENERATED_BODY()

	UPROPERTY()
	EHealthEventType EventType = EHealthEventType::None;
	UPROPERTY()
	EEventHitStyle HitStyle = EEventHitStyle::None;
	UPROPERTY()
	EElementalSchool School = EElementalSchool::None;
	
	UPROPERTY()
	FCombatantID AppliedTo = FCombatantID();
	UPROPERTY()
	ESaiyoraPlane AppliedToPlane = ESaiyoraPlane::Both;
	UPROPERTY()
	FCombatantID AppliedBy = FCombatantID();
	UPROPERTY()
	ESaiyoraPlane AppliedByPlane = ESaiyoraPlane::Both;
	
	UPROPERTY()
	FLoggedEventSource Source = FLoggedEventSource();
	
	UPROPERTY()
	float AppliedValue = 0.0f;
	UPROPERTY()
	float Absorbed = 0.0f;
	UPROPERTY()
	float Overflow = 0.0f;
	UPROPERTY()
	bool bKillingBlow = false;
	
	FLoggedHealthEvent() {}
	FLoggedHealthEvent(const FHealthEvent& InEvent, const int InID, const float InTime);

	virtual bool Write(const UCombatLogComponent* LogComponent, FString& OutLog) const override;
	virtual const TCHAR* GetEventName() const override { return TEXT("HEALTH"); }
};

USTRUCT()
struct FLoggedDeathEvent : public FCombatLogEvent
{
	GENERATED_BODY()

	UPROPERTY()
	FCombatantID AppliedTo = FCombatantID();
	UPROPERTY()
	int KillingBlowID = -1;

	FLoggedDeathEvent() {}
	FLoggedDeathEvent(const UDamageHandler* InAppliedTo, const int InKillingBlowID, const int InID, const float InTime);

	virtual bool Write(const UCombatLogComponent* LogComponent, FString& OutLog) const override;
	virtual const TCHAR* GetEventName() const override { return TEXT("DEATH"); }
};

USTRUCT()
struct FLoggedRespawnEvent : public FCombatLogEvent
{
	GENERATED_BODY()

	UPROPERTY()
	FCombatantID AppliedTo = FCombatantID();
	UPROPERTY()
	TSubclassOf<UBuff> ResurrectionSource;
	UPROPERTY()
	FCombatantID AppliedBy = FCombatantID();

	FLoggedRespawnEvent() {}
	FLoggedRespawnEvent(const UDamageHandler* InAppliedTo, const FPendingResurrection& InResurrection, const int InID, const float InTime);

	virtual bool Write(const UCombatLogComponent* LogComponent, FString& OutLog) const override;
	virtual const TCHAR* GetEventName() const override { return TEXT("RESPAWN"); }
};

USTRUCT()
struct FLoggedPlaneSwapEvent : public FCombatLogEvent
{
	GENERATED_BODY()

	UPROPERTY()
	FCombatantID AppliedTo = FCombatantID();
	UPROPERTY()
	ESaiyoraPlane PreviousPlane = ESaiyoraPlane::Neither;
	UPROPERTY()
	ESaiyoraPlane NewPlane = ESaiyoraPlane::Neither;
	UPROPERTY()
	FLoggedEventSource Source = FLoggedEventSource();

	FLoggedPlaneSwapEvent() {}
	FLoggedPlaneSwapEvent(const UCombatStatusComponent* InAppliedTo, const FPlaneSwapEvent& InEvent, const int InID, const float InTime);

	virtual bool Write(const UCombatLogComponent* LogComponent, FString& OutLog) const override;
	virtual const TCHAR* GetEventName() const override { return TEXT("PLANE_SWAP"); }
};

USTRUCT()
struct FCombatLogEventBatch
{
	GENERATED_BODY()

public:

	void Clear();
	bool HasData() const;
	
	FLoggedBuffApplyEvent& AddEvent(const FLoggedBuffApplyEvent& Event) { return BuffApplications.Add_GetRef(Event); }
	FLoggedBuffRemoveEvent& AddEvent(const FLoggedBuffRemoveEvent& Event) { return BuffRemovals.Add_GetRef(Event); }
	FLoggedHealthEvent& AddEvent(const FLoggedHealthEvent& Event) { return HealthEvents.Add_GetRef(Event); }
	FLoggedDeathEvent& AddEvent(const FLoggedDeathEvent& Event) { return DeathEvents.Add_GetRef(Event); }
	FLoggedRespawnEvent& AddEvent(const FLoggedRespawnEvent& Event) { return RespawnEvents.Add_GetRef(Event); }
	FLoggedPlaneSwapEvent& AddEvent(const FLoggedPlaneSwapEvent& Event) { return PlaneSwapEvents.Add_GetRef(Event); }

	//Template function for iterating over all events (of all types) in event ID order.
	template <typename T>
	void ForEachCombatEvent(T&& Action) const
	{
		ECombatLogEventType NextEventType = ECombatLogEventType::None;
		int NextEventID = INT_MAX;
		int NextBuffApplyIdx = 0;
		int NextBuffRemoveIdx = 0;
		int NextHealthEventIdx = 0;
		int NextDeathEventIdx = 0;
		int NextRespawnEventIdx = 0;
		int NextPlaneSwapEventIdx = 0;
		while (BuffApplications.IsValidIndex(NextBuffApplyIdx)
			|| BuffRemovals.IsValidIndex(NextBuffRemoveIdx)
			|| HealthEvents.IsValidIndex(NextHealthEventIdx)
			|| DeathEvents.IsValidIndex(NextDeathEventIdx)
			|| RespawnEvents.IsValidIndex(NextRespawnEventIdx)
			|| PlaneSwapEvents.IsValidIndex(NextPlaneSwapEventIdx)
			/*OR Check all the different indexes for IsValidIndex*/)
		{
			NextEventType = ECombatLogEventType::None;
			NextEventID = INT_MAX;
		
			//Check each event array for which has the next ID.
			if (BuffApplications.IsValidIndex(NextBuffApplyIdx)
				&& BuffApplications[NextBuffApplyIdx].EventID < NextEventID)
			{
				NextEventID = BuffApplications[NextBuffApplyIdx].EventID;
				NextEventType = ECombatLogEventType::BuffApply;
			}
			if (BuffRemovals.IsValidIndex(NextBuffRemoveIdx)
				&& BuffRemovals[NextBuffRemoveIdx].EventID < NextEventID)
			{
				NextEventID = BuffRemovals[NextBuffRemoveIdx].EventID;
				NextEventType = ECombatLogEventType::BuffRemove;
			}
			if (HealthEvents.IsValidIndex(NextHealthEventIdx)
				&& HealthEvents[NextHealthEventIdx].EventID < NextEventID)
			{
				NextEventID = HealthEvents[NextHealthEventIdx].EventID;
				NextEventType = ECombatLogEventType::Health;
			}
			if (DeathEvents.IsValidIndex(NextDeathEventIdx)
				&& DeathEvents[NextDeathEventIdx].EventID < NextEventID)
			{
				NextEventID = DeathEvents[NextDeathEventIdx].EventID;
				NextEventType = ECombatLogEventType::Death;
			}
			if (RespawnEvents.IsValidIndex(NextRespawnEventIdx)
				&& RespawnEvents[NextRespawnEventIdx].EventID < NextEventID)
			{
				NextEventID = RespawnEvents[NextRespawnEventIdx].EventID;
				NextEventType = ECombatLogEventType::Respawn;
			}
			if (PlaneSwapEvents.IsValidIndex(NextPlaneSwapEventIdx)
				&& PlaneSwapEvents[NextPlaneSwapEventIdx].EventID < NextEventID)
			{
				NextEventID = PlaneSwapEvents[NextPlaneSwapEventIdx].EventID;
				NextEventType = ECombatLogEventType::PlaneSwap;
			}

			switch (NextEventType)
			{
			case ECombatLogEventType::BuffApply :
				Action(BuffApplications[NextBuffApplyIdx]);
				++NextBuffApplyIdx;
				break;
			case ECombatLogEventType::BuffRemove :
				Action(BuffRemovals[NextBuffRemoveIdx]);
				++NextBuffRemoveIdx;
				break;
			case ECombatLogEventType::Health :
				Action(HealthEvents[NextHealthEventIdx]);
				++NextHealthEventIdx;
				break;
			case ECombatLogEventType::Death :
				Action(DeathEvents[NextDeathEventIdx]);
				++NextDeathEventIdx;
				break;
			case ECombatLogEventType::Respawn :
				Action(RespawnEvents[NextRespawnEventIdx]);
				++NextRespawnEventIdx;
				break;
			case ECombatLogEventType::PlaneSwap :
				Action(PlaneSwapEvents[NextPlaneSwapEventIdx]);
				++NextPlaneSwapEventIdx;
				break;
			default :
				break;
			}
		}
	}

private:
	
	UPROPERTY()
	TArray<FLoggedBuffApplyEvent> BuffApplications;
	UPROPERTY()
	TArray<FLoggedBuffRemoveEvent> BuffRemovals;
	UPROPERTY()
	TArray<FLoggedHealthEvent> HealthEvents;
	UPROPERTY()
	TArray<FLoggedDeathEvent> DeathEvents;
	UPROPERTY()
	TArray<FLoggedRespawnEvent> RespawnEvents;
	UPROPERTY()
	TArray<FLoggedPlaneSwapEvent> PlaneSwapEvents;
};