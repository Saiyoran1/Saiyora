#include "CombatStatusComponent.h"
#include "AbilityFunctionLibrary.h"
#include "Buff.h"
#include "CombatDebugOptions.h"
#include "CombatLogComponent.h"
#include "SaiyoraCombatInterface.h"
#include "SaiyoraCombatLibrary.h"
#include "SaiyoraGameState.h"
#include "SaiyoraPlayerCharacter.h"
#include "UnrealNetwork.h"
#include "WidgetComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "FloatingName.h"
#include "SaiyoraDevSettings.h"
#include "ThreatHandler.h"
#include "GameFramework/PlayerState.h"

TMap<int32, UCombatStatusComponent*> UCombatStatusComponent::StencilValues = TMap<int32, UCombatStatusComponent*>();

#pragma region Setup

UCombatStatusComponent::UCombatStatusComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
	bWantsInitializeComponent = true;
	SetRenderCustomDepth(false);
}

void UCombatStatusComponent::GetLifetimeReplicatedProps(::TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(UCombatStatusComponent, CurrentPlane);
	DOREPLIFETIME_CONDITION(UCombatStatusComponent, bPlayerPlaneSwapInputRestricted, COND_OwnerOnly);
	DOREPLIFETIME(UCombatStatusComponent, CombatantID);
}

void UCombatStatusComponent::InitializeComponent()
{
	Super::InitializeComponent();

	if (!GetWorld() || !GetWorld()->IsGameWorld())
	{
		return;
	}
	
	SetCollisionProfileName(FSaiyoraCollision::P_NoCollision);
	CurrentPlane = DefaultPlane;
	ThreatHandlerRef = ISaiyoraCombatInterface::Execute_GetThreatHandler(GetOwner());
}

void UCombatStatusComponent::BeginPlay()
{
	Super::BeginPlay();
	checkf(GetOwner()->Implements<USaiyoraCombatInterface>(), TEXT("Owner does not implement combat interface, but has Combat Status Component."));
	GameStateRef = Cast<ASaiyoraGameState>(GetWorld()->GetGameState());
	checkf(IsValid(GameStateRef), TEXT("Invalid GameStateRef in Combat Status Component!"));
	
	//If the owner is a player, we get the combat name from the player state's player name.
	if (const ASaiyoraPlayerCharacter* PlayerOwner = Cast<ASaiyoraPlayerCharacter>(GetOwner()))
	{
		bOwnerIsPlayer = true;
		if (IsValid(PlayerOwner->GetPlayerState()))
		{
			CombatName = FText::FromString(PlayerOwner->GetPlayerState()->GetPlayerName());
			if (GetOwnerRole() == ROLE_Authority)
			{
				CombatantID = GameStateRef->GetCombatLog()->RegisterCombatant(this);
			}
		}
		//If we don't have a valid player state here, we will wait to register with the combat log until we do.
		//Otherwise, we won't have a valid name in the log.
	}
	else if (GetOwnerRole() == ROLE_Authority)
	{
		CombatantID = GameStateRef->GetCombatLog()->RegisterCombatant(this);
	}
	
	//Check to see if the local player is already valid.
	const ASaiyoraPlayerCharacter* LocalPlayer = USaiyoraCombatLibrary::GetLocalSaiyoraPlayer(this);
	if (IsValid(LocalPlayer))
	{
		//If the local player is valid, we setup our name widget to face correctly toward his camera, and bind a function to update rendering when he swaps planes.
		LocalPlayerStatusComponent = ISaiyoraCombatInterface::Execute_GetCombatStatusComponent(LocalPlayer);
		if (IsValid(LocalPlayerStatusComponent))
		{
			LocalPlayerStatusComponent->OnPlaneSwapped.AddDynamic(this, &UCombatStatusComponent::OnLocalPlayerPlaneSwap);
		}
		SetupNameWidget(LocalPlayer);
	}
	else
	{
		//If the local player isn't valid, bind to the GameState to get callbacks when players are added, until we get a valid local player.
		GameStateRef->OnPlayerAdded.AddDynamic(this, &UCombatStatusComponent::OnPlayerAdded);
	}
	//Initial setting of outline and plane material and collision profile.
	UpdateOwnerCustomRendering();
	UpdateOwnerPlaneCollision();
	if (bOwnerIsPlayer && GetOwnerRole() == ROLE_Authority)
	{
		RecalculatePlayerPlaneSwapInputRestricted();
	}
}

void UCombatStatusComponent::OnPlayerStateChanged(const APlayerState* NewPlayerState)
{
	//If this is before BeginPlay, don't bother doing this, we'll do this check in BeginPlay anyway.
	if (!HasBegunPlay() || !IsValid(NewPlayerState))
	{
		return;
	}
	CombatName = FText::FromString(NewPlayerState->GetPlayerName());
	//Re-init the floating name widget so it shows our new name.
	if (IsValid(FloatingNameWidget))
	{
		FloatingNameWidget->Init(this);
	}
	//If we haven't registered with the combat log, do so now that we have a name.
	if (GetOwnerRole() == ROLE_Authority && !CombatantID.IsValid())
	{
		CombatantID = GameStateRef->GetCombatLog()->RegisterCombatant(this);
	}
}

void UCombatStatusComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	//Face the floating name widget to the local player's camera on Tick.
	if (IsValid(LocalPlayerCamera))
	{
		SetWorldRotation(UKismetMathLibrary::FindLookAtRotation(GetComponentLocation(), GetComponentLocation() - LocalPlayerCamera->GetForwardVector()));
	}
}

void UCombatStatusComponent::OnPlayerAdded(ASaiyoraPlayerCharacter* NewPlayer)
{
	//If we get a valid local player, we can set up the name widget to face his camera and bind to plane swapping to update the outline and plane material.
	if (IsValid(NewPlayer) && NewPlayer->IsLocallyControlled())
	{
		LocalPlayerStatusComponent = ISaiyoraCombatInterface::Execute_GetCombatStatusComponent(NewPlayer);
		if (IsValid(LocalPlayerStatusComponent))
		{
			LocalPlayerStatusComponent->OnPlaneSwapped.AddDynamic(this, &UCombatStatusComponent::OnLocalPlayerPlaneSwap);
			UpdateOwnerCustomRendering();
		}
		GameStateRef->OnPlayerAdded.RemoveDynamic(this, &UCombatStatusComponent::OnPlayerAdded);
		SetupNameWidget(NewPlayer);
	}
}

#pragma endregion
#pragma region Name

void UCombatStatusComponent::SetupNameWidget(const ASaiyoraPlayerCharacter* LocalPlayer)
{
	LocalPlayerCamera = LocalPlayer->Camera;
	if (IsValid(LocalPlayerCamera) && IsValid(NameWidgetClass))
	{
		FloatingNameWidget = CreateWidget<UFloatingName>(GetWorld(), NameWidgetClass);
		if (IsValid(FloatingNameWidget))
		{
			SetWidget(FloatingNameWidget);
			SetDrawAtDesiredSize(true);
			SetPivot(FVector2D(0.5f, 0.0f));
			FloatingNameWidget->Init(this);
			//Setup binding for showing/hiding combat name when entering combat as an NPC.
			if (GetCurrentFaction() != EFaction::Friendly && IsValid(ThreatHandlerRef))
			{
				ThreatHandlerRef->OnCombatChanged.AddDynamic(this, &UCombatStatusComponent::OnCombatChanged);
				OnCombatChanged(ThreatHandlerRef, ThreatHandlerRef->IsInCombat());
			}
		}
		FName SocketName = NAME_None;
		USceneComponent* SceneComponent = ISaiyoraCombatInterface::Execute_GetFloatingHealthSocket(GetOwner(), SocketName);
		if (IsValid(SceneComponent))
		{
			const FAttachmentTransformRules TransformRules = FAttachmentTransformRules(EAttachmentRule::SnapToTarget, EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, false);
			AttachToComponent(SceneComponent, TransformRules, SocketName);
		}
	}
}

void UCombatStatusComponent::OnCombatChanged(UThreatHandler* Combatant, const bool bNewCombat)
{
	//Hide the name widget while in combat, show it outside of combat.
	if (!IsValid(GetWidget()))
	{
		return;
	}
	if (bNewCombat)
	{
		GetWidget()->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		GetWidget()->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

#pragma endregion
#pragma region Plane

FPlaneSwapEvent UCombatStatusComponent::PlaneSwap(const bool bIgnoreRestrictions, UObject* Source,
                                                const bool bToSpecificPlane, const ESaiyoraPlane TargetPlane)
{
	FPlaneSwapEvent Event;
	EARLY_OUT_DURING_TEARDOWN(Event);
	Event.EventID = USaiyoraCombatLibrary::GetUniqueCombatEventID();
	Event.Source = Source;
	Event.PreviousPlane = CurrentPlane;
	Event.NewPlane = bToSpecificPlane ? TargetPlane : USaiyoraCombatLibrary::GetOppositePlane(CurrentPlane);
	
	if (GetOwnerRole() != ROLE_Authority)
	{
		Event.FailReasons.AddUnique(EPlaneSwapFailReason::NetRole);
	}
	if (!bCanEverPlaneSwap)
	{
		Event.FailReasons.AddUnique(EPlaneSwapFailReason::CanNeverPlaneSwap);
	}
	if (Event.PreviousPlane == Event.NewPlane)
	{
		Event.FailReasons.AddUnique(EPlaneSwapFailReason::SamePlane);
	}
	if (Event.FailReasons.Num() > 0)
	{
		DEBUG_LOG_PLANE_SWAP_FAIL(this, Event);
		return Event;
	}
	
	FPlaneSwapRestriction Restriction;
	if (!bIgnoreRestrictions && CheckPlaneSwapRestricted(Event, Event.FailReasons, Restriction))
	{
		Event.Restriction = Restriction;
		DEBUG_LOG_PLANE_SWAP_FAIL(this, Event);
		return Event;
	}
	
	Event.bSuccess = true;
	CurrentPlane = Event.NewPlane;
	
	DEBUG_LOG_PLANE_SWAP(this, Event);
	GameStateRef->GetCombatLog()->LogPlaneSwapEvent(this, Event);
	
	OnPlaneSwapEvent.Broadcast(this, Event);
	OnRep_CurrentPlane();
	if (bOwnerIsPlayer)
	{
		RecalculatePlayerPlaneSwapInputRestricted();
	}
	
	return Event;
}

void UCombatStatusComponent::OnRep_CurrentPlane()
{
	OnPlaneSwapped.Broadcast(this);
	UpdateOwnerCustomRendering();
	UpdateOwnerPlaneCollision();
}

void UCombatStatusComponent::RecalculatePlayerPlaneSwapInputRestricted()
{
	const bool bWasRestricted = bPlayerPlaneSwapInputRestricted;
	FPlaneSwapEvent Event;
	Event.PreviousPlane = CurrentPlane;
	Event.NewPlane = USaiyoraCombatLibrary::GetOppositePlane(CurrentPlane);
	FPlaneSwapRestriction Restriction;
	bPlayerPlaneSwapInputRestricted = PlaneSwapRestrictions.IsRestricted(Restriction, Event);
	if (bWasRestricted != bPlayerPlaneSwapInputRestricted)
	{
		OnPlayerPlaneSwapInputRestrictionChanged.Broadcast(this);
	}
}

void UCombatStatusComponent::UpdateOwnerPlaneCollision()
{
	//This function specifically looks for the "Pawn" object type.
	//This is intended to cause collision with level geometry for the actual actor. Hitboxes handle their own collision profiles.
	TArray<UPrimitiveComponent*> Primitives;
	GetOwner()->GetComponents<UPrimitiveComponent>(Primitives);
	for (UPrimitiveComponent* Component : Primitives)
	{
		if (Component->GetCollisionObjectType() == ECC_Pawn)
		{
			switch (GetCurrentPlane())
			{
			case ESaiyoraPlane::Ancient :
				Component->SetCollisionProfileName(FSaiyoraCollision::P_AncientPawn);
				break;
			case ESaiyoraPlane::Modern :
				Component->SetCollisionProfileName(FSaiyoraCollision::P_ModernPawn);
				break;
			default :
				Component->SetCollisionProfileName(FSaiyoraCollision::P_Pawn);
			}
		}
	}
}

#pragma endregion
#pragma region Restrictions

bool UCombatStatusComponent::AddPlaneSwapRestriction(const FPlaneSwapRestriction& Restriction)
{
	EARLY_OUT_DURING_TEARDOWN(false);
	if (GetOwnerRole() != ROLE_Authority)
	{
		return false;
	}
	if (!Restriction.IsBound() || !Restriction.GetUObject()->IsA(UBuff::StaticClass()))
	{
		DEBUG_LOG_PLANE_SWAP_RESTRICTION_ADD_FAILED(this, Restriction, TEXT("Restriction not bound to UBuff function."));
		return false;
	}
	const bool bAdded = PlaneSwapRestrictions.Add(Restriction);
	if (bAdded)
	{
		DEBUG_LOG_PLANE_SWAP_RESTRICTION_ADDED(this, Restriction);
		if (bOwnerIsPlayer)
		{
			RecalculatePlayerPlaneSwapInputRestricted();
		}
	}
	else
	{
		DEBUG_LOG_PLANE_SWAP_RESTRICTION_ADD_FAILED(this, Restriction, TEXT("Duplicate restriction in list."));
	}
	return bAdded;
}

void UCombatStatusComponent::RemovePlaneSwapRestriction(const FPlaneSwapRestriction& Restriction)
{
	EARLY_OUT_DURING_TEARDOWN();
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	const int NumRemoved = PlaneSwapRestrictions.Remove(Restriction);
	if (NumRemoved > 0)
	{
		DEBUG_LOG_PLANE_SWAP_RESTRICTION_REMOVED(this, Restriction);
		if (bOwnerIsPlayer)
		{
			RecalculatePlayerPlaneSwapInputRestricted();
		}
	}
	else
	{
		DEBUG_LOG_PLANE_SWAP_RESTRICTION_REMOVE_FAILED(this, Restriction, TEXT("Restriction not found in list."));
	}
}

bool UCombatStatusComponent::CheckPlaneSwapRestricted(const FPlaneSwapEvent& Event, TArray<EPlaneSwapFailReason>& OutFailReasons, FPlaneSwapRestriction& OutRestriction)
{
	//Don't clear the OutFailReasons array, it might have fail reasons from before this point in the application process.
	bool bRestricted = false;
	//Check any custom restrictions first.
	if (PlaneSwapRestrictions.IsRestricted(OutRestriction, Event))
	{
		OutFailReasons.AddUnique(EPlaneSwapFailReason::Restriction);
		bRestricted = true;
	}
	//TODO: Additional checks against xplane geometry, however I want to do that.
	return bRestricted;
}

#pragma endregion 
#pragma region Rendering

void UCombatStatusComponent::UpdateOwnerCustomRendering()
{
	//This function gets an appropriate stencil value that will correspond to the correct faction and plane relationships with the local player.
	//It then sets all mesh components to use that stencil value and enables custom depth, to make the outline/plane material work.
	UpdateStencilValue();
	TArray<UMeshComponent*> Meshes;
	GetOwner()->GetComponents<UMeshComponent>(Meshes);
	Meshes.Remove(this);
	TArray<AActor*> AttachedActors;
	GetOwner()->GetAttachedActors(AttachedActors, false, true);
	for (AActor* AttachedActor : AttachedActors)
	{
		TArray<UMeshComponent*> AttachedMeshes;
		AttachedActor->GetComponents<UMeshComponent>(AttachedMeshes);
		Meshes.Append(AttachedMeshes);
	}
	for (UMeshComponent* Mesh : Meshes)
	{
		if (IsValid(Mesh))
		{
			Mesh->SetRenderCustomDepth(bUseCustomDepth);
			if (bUseCustomDepth)
			{
				Mesh->SetCustomDepthStencilValue(StencilValue);
			}
		}
	}
}

void UCombatStatusComponent::UpdateStencilValue()
{
	const int32 PreviousStencil = StencilValue;
	const bool bPreviouslyUsingCustomDepth = bUseCustomDepth;
	const bool bPreviouslyUsingDefaultID = bUsingDefaultID;
	//If we don't have a local player or don't know our faction or plane relationship to him, don't bother trying to set a good stencil value or make the materials work.
	if (!IsValid(LocalPlayerStatusComponent) || LocalPlayerStatusComponent == this)
	{
		StencilValue = DefaultStencil;
		bUseCustomDepth = false;
		bUsingDefaultID = true;
	}
	else
	{
		bUseCustomDepth = true;
		
		int32 RangeStart = DefaultStencil;
		int32 RangeEnd = DefaultStencil;
		int32 DefaultID = DefaultStencil;
		const bool bIsXPlane = UAbilityFunctionLibrary::IsXPlane(LocalPlayerStatusComponent->GetCurrentPlane(), GetCurrentPlane());
		//Find the correct range of values to check from our plane and faction relationship to the local player.
		switch (GetCurrentFaction())
		{
		case EFaction::Friendly :
			RangeStart = bIsXPlane ? FriendlyXPlaneStart : FriendlySamePlaneStart;
			RangeEnd = bIsXPlane ? FriendlyXPlaneEnd : FriendlySamePlaneEnd;
			DefaultID = bIsXPlane?  DefaultFriendlyXPlane : DefaultFriendlySamePlane;
			break;
		case EFaction::Neutral :
			RangeStart = bIsXPlane ? NeutralXPlaneStart : NeutralSamePlaneStart;
			RangeEnd = bIsXPlane ? NeutralXPlaneEnd : NeutralSamePlaneEnd;
			DefaultID = bIsXPlane ? DefaultNeutralXPlane : DefaultNeutralSamePlane;
			break;
		case EFaction::Enemy :
			RangeStart = bIsXPlane ? EnemyXPlaneStart : EnemySamePlaneStart;
			RangeEnd = bIsXPlane ? EnemyXPlaneEnd : EnemySamePlaneEnd;
			DefaultID = bIsXPlane ? DefaultEnemyXPlane : DefaultEnemySamePlane;
			break;
		default :
			break;
		}
		//If our current stencil value is outside the range, we need a new one.
		if (StencilValue < RangeStart || StencilValue > RangeEnd)
		{
			//Check if any IDs are free within the range.
			bool bFoundNewID = false;
			for (int32 i = RangeStart; i <= RangeEnd; i++)
			{
				if (!StencilValues.Contains(i))
				{
					StencilValues.Add(i, this);
					StencilValue = i;
					bFoundNewID = true;
					bUsingDefaultID = false;
					break;
				}
			}
			//If no IDs are free within the range, use the default ID for the range.
			//The default ID will work correctly in all cases except where we overlap another actor using the same default ID, in which case outlines won't appear where the two actors overlap.
			//This is a fairly minor problem and would require a large number of actors to all have the same plane and faction relationship to the local player while overlapping to occur.
			//The resulting issue is visually unappealing but not gamebreaking, so this seems like a decent approach rather than trying to find a way to identify different overlapping actors within the material itself.
			if (!bFoundNewID)
			{
				StencilValue = DefaultID;
				bUsingDefaultID = true;
			}
		}
	}
	//Free up the old stencil value if we aren't using it anymore and it wasn't a default ID.
	if (PreviousStencil != StencilValue && bPreviouslyUsingCustomDepth && StencilValues.Contains(PreviousStencil) && !bPreviouslyUsingDefaultID)
	{
		StencilValues.Remove(PreviousStencil);
	}
}

#pragma endregion
#pragma region DEBUG
#if !UE_BUILD_SHIPPING

void UCombatStatusComponent::DEBUG_DumpRestrictions(TArray<FString>& OutStrings) const
{
	OutStrings.Add(FString::Printf(L"---COMBAT STATUS COMPONENT PLANE SWAP RESTRICTION DUMP START---"));
	OutStrings.Add(FString::Printf(L"Handler for combatant \"%s\" has %i restrictions applied.", *USaiyoraCombatLibrary::GetCombatantName(GetOwner()), PlaneSwapRestrictions.Num()));
	for (const FPlaneSwapRestriction& Restriction : PlaneSwapRestrictions.GetRestrictionsList())
	{
		OutStrings.Add(USaiyoraCombatLibrary::DelegateToLogString(Restriction));
	}
	OutStrings.Add(FString::Printf(L"---COMBAT STATUS COMPONENT PLANE SWAP RESTRICTION DUMP END---"));
}

#endif
#pragma endregion 