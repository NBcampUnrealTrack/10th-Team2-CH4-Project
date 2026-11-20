// 26/11/13 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDFindLobbySubsystem.h"

// Advanced Sessions include
#include "Kismet/BlueprintAsyncActionBase.h"

// UObject include
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"


// Lobby Methods
//
// Find Lobby
bool UDDFindLobbySubsystem::FindAdvancedSessions(APlayerController* Player)
{
	//PlayerController Check
	if (!Player)
	{
		return false;
	}

	//Plugin Check
	UClass* ProxyClass = FindObject<UClass>(nullptr,
		TEXT("/Script/AdvancedSessions.FindSessionsCallbackProxyAdvanced")
	);

	if (!ProxyClass)
	{
		return false;
	}

	UFunction* FindFunction =
		ProxyClass->FindFunctionByName(TEXT("FindSessionsAdvanced"));

	if (!FindFunction)
	{
		return false;
	}

	FStructOnScope Params(FindFunction);
	void* ParamData = Params.GetStructMemory();

	// Lamda
	//
	// Object
	auto SetObjectParam = [&](const TCHAR* Name, UObject* Value)
		{
			if (FObjectPropertyBase* Property =
				FindFProperty<FObjectPropertyBase>(FindFunction, FName(Name)))
			{
				Property->SetObjectPropertyValue_InContainer(ParamData, Value);
			}
		};
	//
	// Int
	auto SetIntParam = [&](const TCHAR* Name, int32 Value)
		{
			if (FIntProperty* Property =
				FindFProperty<FIntProperty>(FindFunction, FName(Name)))
			{
				Property->SetPropertyValue_InContainer(ParamData, Value);
			}
		};
	//
	// Bool
	auto SetBoolParam = [&](const TCHAR* Name, bool Value)
		{
			if (FBoolProperty* Property =
				FindFProperty<FBoolProperty>(FindFunction, FName(Name)))
			{
				Property->SetPropertyValue_InContainer(ParamData, Value);
			}
		};

	// Object Set
	SetObjectParam(TEXT("WorldContextObject"), Player);
	SetObjectParam(TEXT("PlayerController"), Player);

	// Int Set
	SetIntParam(TEXT("MaxResults"), 100);
	SetIntParam(TEXT("ServerTypeToSearch"), 0);

	// Bool Set
	SetBoolParam(TEXT("bUseLAN"), false);
	SetBoolParam(TEXT("bUseLobbies"), true);
	SetBoolParam(TEXT("bUsePresence"), true);

	UObject* ClassDefaultObject = ProxyClass->GetDefaultObject();
	ClassDefaultObject->ProcessEvent(FindFunction, ParamData);

	FObjectPropertyBase* ReturnProperty =
		FindFProperty<FObjectPropertyBase>(
			FindFunction,
			FName(TEXT("ReturnValue"))
		);

	if (!ReturnProperty)
	{
		return false;
	}

	UObject* ProxyObject =
		ReturnProperty->GetObjectPropertyValue_InContainer(ParamData);

	if (!ProxyObject)
	{
		return false;
	}

	FindSessionsProxy = ProxyObject;

	if (FMulticastDelegateProperty* SuccessProperty =
		FindFProperty<FMulticastDelegateProperty>(
			ProxyClass,
			FName(TEXT("OnSuccess"))
		))
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(
				UDDFindLobbySubsystem,
				OnFindSessionsSuccess
			)
		);

		SuccessProperty->AddDelegate(Delegate, ProxyObject);
	}

	if (FMulticastDelegateProperty* FailureProperty =
		FindFProperty<FMulticastDelegateProperty>(
			ProxyClass,
			FName(TEXT("OnFailure"))
		))
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(
				UDDFindLobbySubsystem,
				OnFindSessionsFailure
			)
		);

		FailureProperty->AddDelegate(Delegate, ProxyObject);
	}

	if (UBlueprintAsyncActionBase* AsyncAction =
		Cast<UBlueprintAsyncActionBase>(ProxyObject))
	{
		AsyncAction->Activate();
		return true;
	}

	return false;

}
//
// Get Steam Friend
bool UDDFindLobbySubsystem::GetSteamFriends(APlayerController* Player)
{

	if (!IsValid(Player) ||
		!Player->IsLocalController())
	{
		return false;
	}

	if (GetFriendProxy)
	{
		return false;
	}

	UClass* ProxyClass = FindObject<UClass>(nullptr,
		TEXT("/Script/AdvancedSessions.GetFriendsCallbackProxy"));

	if (!ProxyClass)
	{
		return false;
	}

	UFunction* GetFriendsFunction =
		ProxyClass->FindFunctionByName(TEXT("GetAndStoreFriendsList"));

	if (!GetFriendsFunction)
	{
		return false;
	}

	FStructOnScope Params(GetFriendsFunction);
	void* ParamData = Params.GetStructMemory();

	// Lamda
	//
	// Object
	auto SetObjectParam = [&](const TCHAR* Name, UObject* Value)
		{
			if (FObjectPropertyBase* Property =
				FindFProperty<FObjectPropertyBase>(GetFriendsFunction, FName(Name)))
			{
				Property->SetObjectPropertyValue_InContainer(ParamData, Value);
			}
		};

	SetObjectParam(TEXT("WorldContextObject"), Player);
	SetObjectParam(TEXT("PlayerController"), Player);

	UObject* ClassDefaultObject = ProxyClass->GetDefaultObject();
	ClassDefaultObject->ProcessEvent(GetFriendsFunction, ParamData);

	FObjectPropertyBase* ReturnProperty =
		FindFProperty<FObjectPropertyBase>(
			GetFriendsFunction,
			FName(TEXT("ReturnValue"))
		);

	if (!ReturnProperty)
	{
		return false;
	}

	UObject* ProxyObject =
		ReturnProperty->GetObjectPropertyValue_InContainer(ParamData);

	if (!ProxyObject)
	{
		return false;
	}

	GetFriendProxy = ProxyObject;

	if (FMulticastDelegateProperty* SuccessProperty =
		FindFProperty<FMulticastDelegateProperty>(
			ProxyClass,
			FName(TEXT("OnSuccess"))
		))
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(
				UDDFindLobbySubsystem,
				OnGetFriendsSuccess
			)
		);

		SuccessProperty->AddDelegate(Delegate, ProxyObject);
	}

	if (FMulticastDelegateProperty* FailureProperty =
		FindFProperty<FMulticastDelegateProperty>(
			ProxyClass,
			FName(TEXT("OnFailure"))
		))
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(
				UDDFindLobbySubsystem,
				OnGetFriendsFailure
			)
		);

		FailureProperty->AddDelegate(Delegate, ProxyObject);
	}

	if (UBlueprintAsyncActionBase* AsyncAction =
		Cast<UBlueprintAsyncActionBase>(ProxyObject))
	{
		AsyncAction->Activate();
		return true;
	}
	else
	{
		GetFriendProxy = nullptr;
		return false;
	}
	return false;
}
//
// Find All Friend Lobby
bool UDDFindLobbySubsystem::FindAllFriendSessions(
	APlayerController* Player)
{

	// 로컬 플레이어 확인
	if (!IsValid(Player) ||
		!Player->IsLocalController())
	{
		return false;
	}

	// 이미 전체 검색 중인지 확인
	if (bSearchingAllFriendSessions || FindFriendSessionProxy)
	{
		return false;
	}

	// 친구 목록 확인
	if (FoundFriends.IsEmpty())
	{
		return false;
	}

	// 검색 상태 설정
	FriendSessionSearchController = Player;
	CurrentFriendSearchIndex = 0;
	bSearchingAllFriendSessions = true;

	FindNextFriendSession();
	return true;
}
//
// Find All Lobby
bool UDDFindLobbySubsystem::FindAllSessions(APlayerController* Player)
{
	// 로컬 플레이어 확인
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// 이미 통합 검색 중인지 확인
	if (bSearchingAllSessions)
	{
		return false;
	}

	// 검색 결과 초기화
	FoundSessions.Reset();
	FoundSessionFriendIndices.Reset();
	FoundFriends.Reset();
	bAnySearchFailed = false;

	// 검색 상태 초기화
	bSearchingAllSessions = true;
	bPublicSearchComplete = false;
	bFriendSearchComplete = false;

	// 친구 검색에 사용할 플레이어 컨트롤러 저장
	FriendSessionSearchController = Player;

	// 일반 세션 검색 시작
	if (!FindAdvancedSessions(Player))
	{
		bPublicSearchComplete = true;
	}

	// Steam 친구 목록 검색 시작
	if (!GetSteamFriends(Player))
	{
		bFriendSearchComplete = true;
	}

	// 검색 완료 여부 확인
	CheckAllSessionsSearchComplete();

	return true;
}
//
// Check All Search Complete
void UDDFindLobbySubsystem::CheckAllSessionsSearchComplete()
{
	if (!bSearchingAllSessions)
	{
		return;
	}

	if (!bPublicSearchComplete || !bFriendSearchComplete)
	{
		return;
	}

	// 전체 검색 완료
	bSearchingAllSessions = false;
	OnLobbySearchCompleted.Broadcast(!bAnySearchFailed, FoundSessions);

}
// 
// Find Friend Lobby
bool UDDFindLobbySubsystem::FindFriendSessions(
	APlayerController* Player,
	int32 FriendIndex)
{
	// 플레이어 컨트롤러 확인
	if (!IsValid(Player) ||
		!Player->IsLocalController())
	{
		return false;
	}

	// 친구 인덱스 확인
	if (!FoundFriends.IsValidIndex(FriendIndex))
	{
		return false;
	}

	// 중복 검색 방지
	if (FindFriendSessionProxy)
	{
		return false;
	}

	const FBPFriendInfo& Friend = FoundFriends[FriendIndex];

	// Steam ID 확인
	if (!Friend.UniqueNetId.IsValid())
	{
		return false;
	}

	// 현재 검색 대상 친구 기록
	CurrentFriendSearchIndex = FriendIndex;

	// 단일 친구 검색이라면 이전 검색 결과 초기화
	if (!bSearchingAllFriendSessions)
	{
		FoundSessionFriendIndices.Reset();
	}


	// 친구 세션 조회 클래스
	UClass* ProxyClass = FindObject<UClass>(
		nullptr,
		TEXT("/Script/AdvancedSessions.FindFriendSessionCallbackProxy")
	);

	if (!ProxyClass)
	{
		return false;
	}

	// 친구 세션 조회 함수
	UFunction* FindFunction =
		ProxyClass->FindFunctionByName(TEXT("FindFriendSession"));

	if (!FindFunction)
	{
		return false;
	}

	// 함수 매개변수 공간 생성
	FStructOnScope Params(FindFunction);
	void* ParamData = Params.GetStructMemory();

	// WorldContextObject 설정
	if (FObjectPropertyBase* Property =
		FindFProperty<FObjectPropertyBase>(
			FindFunction,
			FName(TEXT("WorldContextObject"))
		))
	{
		Property->SetObjectPropertyValue_InContainer(
			ParamData,
			Player
		);
	}

	// PlayerController 설정
	if (FObjectPropertyBase* Property =
		FindFProperty<FObjectPropertyBase>(
			FindFunction,
			FName(TEXT("PlayerController"))
		))
	{
		Property->SetObjectPropertyValue_InContainer(
			ParamData,
			Player
		);
	}

	// FriendUniqueNetId 구조체 설정
	FStructProperty* FriendIdProperty =
		FindFProperty<FStructProperty>(
			FindFunction,
			FName(TEXT("FriendUniqueNetId"))
		);

	if (!FriendIdProperty)
	{
		return false;
	}

	void* FriendIdData =
		FriendIdProperty->ContainerPtrToValuePtr<void>(ParamData);

	FriendIdProperty->Struct->CopyScriptStruct(
		FriendIdData,
		&Friend.UniqueNetId
	);

	// 함수 호출
	UObject* ClassDefaultObject = ProxyClass->GetDefaultObject();
	ClassDefaultObject->ProcessEvent(FindFunction, ParamData);

	// 반환 객체 확인
	FObjectPropertyBase* ReturnProperty =
		FindFProperty<FObjectPropertyBase>(
			FindFunction,
			FName(TEXT("ReturnValue"))
		);

	if (!ReturnProperty)
	{
		return false;
	}

	UObject* ProxyObject =
		ReturnProperty->GetObjectPropertyValue_InContainer(ParamData);

	if (!ProxyObject)
	{
		return false;
	}

	FindFriendSessionProxy = ProxyObject;

	// 성공 이벤트 연결
	if (FMulticastDelegateProperty* SuccessProperty =
		FindFProperty<FMulticastDelegateProperty>(
			ProxyClass,
			FName(TEXT("OnSuccess"))
		))
	{
		FScriptDelegate Delegate;

		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(
				UDDFindLobbySubsystem,
				OnFindFriendSessionSuccess
			)
		);

		SuccessProperty->AddDelegate(Delegate, ProxyObject);
	}

	// 실패 이벤트 연결
	if (FMulticastDelegateProperty* FailureProperty =
		FindFProperty<FMulticastDelegateProperty>(
			ProxyClass,
			FName(TEXT("OnFailure"))
		))
	{
		FScriptDelegate Delegate;

		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(
				UDDFindLobbySubsystem,
				OnFindFriendSessionFailure
			)
		);

		FailureProperty->AddDelegate(Delegate, ProxyObject);
	}

	// 비동기 작업 시작
	if (UBlueprintAsyncActionBase* AsyncAction =
		Cast<UBlueprintAsyncActionBase>(ProxyObject))
	{
		AsyncAction->Activate();
		return true;
	}
	else
	{
		FindFriendSessionProxy = nullptr;
		return false;
	}
}
//
// Next Friend
void UDDFindLobbySubsystem::FindNextFriendSession()
{
	if (!bSearchingAllFriendSessions)
	{
		return;
	}

	// 플레이어 컨트롤러 유효성 확인
	if (!IsValid(FriendSessionSearchController))
	{
		bSearchingAllFriendSessions = false;
		FriendSessionSearchController = nullptr;
		CurrentFriendSearchIndex = INDEX_NONE;

		// 친구 검색 완료 처리
		bFriendSearchComplete = true;
		CheckAllSessionsSearchComplete();

		return;
	}

	// 다음 검색 대상 찾기
	while (CurrentFriendSearchIndex < FoundFriends.Num())
	{
		const FBPFriendInfo& Friend =
			FoundFriends[CurrentFriendSearchIndex];

		// Steam ID 유효성 확인
		if (!Friend.UniqueNetId.IsValid())
		{
			++CurrentFriendSearchIndex;
			continue;
		}

		// 다음 친구 검색 시작
		if (FindFriendSessions(
			FriendSessionSearchController,
			CurrentFriendSearchIndex))
		{
			// 비동기 검색이 시작되었으므로 콜백에서 다음 진행
			return;
		}

		// 검색 시작 실패 시 다음 친구로 이동
		++CurrentFriendSearchIndex;
	}

	// 모든 친구 검색 완료
	bSearchingAllFriendSessions = false;
	FriendSessionSearchController = nullptr;
	CurrentFriendSearchIndex = INDEX_NONE;

	// 친구 검색 완료 처리
	bFriendSearchComplete = true;

	// 전체 검색 완료 확인
	CheckAllSessionsSearchComplete();
}



// Friend Session Serch Callback Methods
//
// Friend Session Serch Success Callback
void UDDFindLobbySubsystem::OnFindFriendSessionSuccess(
	const TArray<FBlueprintSessionResult>& Results
)
{
	const int32 FriendIndex = CurrentFriendSearchIndex;

	for (const FBlueprintSessionResult& Result : Results)
	{
		FoundSessions.Add(Result);
		FoundSessionFriendIndices.Add(FriendIndex);
	}

	FindFriendSessionProxy = nullptr;

	if (bSearchingAllFriendSessions)
	{
		++CurrentFriendSearchIndex;
		FindNextFriendSession();
	}
	else
	{
		CurrentFriendSearchIndex = INDEX_NONE;
	}
}
//
// Friend Session Serch Failure Callback
void UDDFindLobbySubsystem::OnFindFriendSessionFailure(
	const TArray<FBlueprintSessionResult>& Results
)
{
	FindFriendSessionProxy = nullptr;

	if (bSearchingAllFriendSessions)
	{
		++CurrentFriendSearchIndex;
		FindNextFriendSession();
	}
	else
	{
		CurrentFriendSearchIndex = INDEX_NONE;
	}
}




// Find Callback Methods
//
// Find Success Callback
void UDDFindLobbySubsystem::OnFindSessionsSuccess(
	const TArray<FBlueprintSessionResult>& Results
)
{
	for (const FBlueprintSessionResult& Result : Results)
	{
		FoundSessions.Add(Result);
		FoundSessionFriendIndices.Add(INDEX_NONE);
	}

	FindSessionsProxy = nullptr;

	// 통합 검색 중이면 일반 세션 검색 완료 처리
	if (bSearchingAllSessions)
	{
		bPublicSearchComplete = true;
		CheckAllSessionsSearchComplete();
	}
}
//
// Find Failure Callback
void UDDFindLobbySubsystem::OnFindSessionsFailure(
	const TArray<FBlueprintSessionResult>& Results)
{
	FindSessionsProxy = nullptr;
	bAnySearchFailed = true;
	// 통합 검색 중이면 일반 세션 검색 완료 처리
	if (bSearchingAllSessions)
	{
		bPublicSearchComplete = true;
		CheckAllSessionsSearchComplete();
	}
}

// Friend Callback Methods
//
// Frind Success Callback
void UDDFindLobbySubsystem::OnGetFriendsSuccess(
	const TArray<FBPFriendInfo>& Results
)
{
	FoundFriends = Results;

	GetFriendProxy = nullptr;

	// 통합 검색 중이면 친구 세션 검색 시작
	if (bSearchingAllSessions)
	{
		if (!FindAllFriendSessions(FriendSessionSearchController))
		{
			bFriendSearchComplete = true;
			CheckAllSessionsSearchComplete();
		}
	}
}
//
// Friend Failure Callback
void UDDFindLobbySubsystem::OnGetFriendsFailure(
	const TArray<FBPFriendInfo>& Results
)
{
	FoundFriends.Reset();
	GetFriendProxy = nullptr;

	if (bSearchingAllSessions)
	{
		bFriendSearchComplete = true;
		CheckAllSessionsSearchComplete();
	}
}
