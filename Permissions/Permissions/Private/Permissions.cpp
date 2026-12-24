#include "../Public/Permissions.h"

#include "Main.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_set>

struct PermissionCallback
{
	PermissionCallback(FString command, bool onlyCheckOnline, bool cacheBySteamId, bool cacheByTribe, std::function<TArray<FString>(const FString&, int*)> callback)
		: command(std::move(command)),
		cacheBySteamId(std::move(cacheBySteamId)),
		cacheByTribe(std::move(cacheByTribe)),
		onlyCheckOnline(std::move(onlyCheckOnline)),
		callback(std::move(callback))
	{
	}

	FString command;
	bool cacheBySteamId, cacheByTribe, onlyCheckOnline;
	std::function<TArray<FString>(const FString&, int*)> callback;
};

struct PermissionGroupUpdatedCallback
{
	PermissionGroupUpdatedCallback(FString CallbackName, std::function<void(const FString&, int)> callback)
		: SubscriberUID(std::move(CallbackName)),
		callback(std::move(callback))
	{
	}

	FString SubscriberUID;
	std::function<void(const FString&, int)> callback;
};

struct PermissionGroupUpdatedDetailedCallback
{
	PermissionGroupUpdatedDetailedCallback(FString CallbackName, std::function<void(const FString&, int, const FString&, bool, bool, bool)> callback)
		: SubscriberUID(std::move(CallbackName)),
		callback(std::move(callback))
	{
	}

	FString SubscriberUID;
	std::function<void(const FString&, int, const FString&, bool, bool, bool)> callback;
};

namespace Permissions
{
	// Returned by the exported functions when Permissions failed to start: callers get an error or an
	// empty list (no groups, so permission checks fail closed) instead of a crash.
	std::optional<std::string> NotRunning()
	{
		return "Permissions is not running (see the Permissions log)";
	}

	std::atomic<DWORD> callback_thread_id{0};
	std::mutex notifications_mutex;
	std::deque<std::function<void()>> queued_notifications;

	void SetPermissionCallbackThread()
	{
		callback_thread_id.store(GetCurrentThreadId());
	}

	bool IsPermissionCallbackThread()
	{
		return callback_thread_id.load() == GetCurrentThreadId();
	}

	void RequirePermissionCallbackThread()
	{
		if (!IsPermissionCallbackThread())
			throw std::runtime_error("Permissions callback registration must run on the game thread");
	}

	// Removing is a no-op once Permissions has stopped (another plugin may unload after it)
	bool CanRemoveRegistration()
	{
		if (callback_thread_id.load() == 0)
			return false;
		RequirePermissionCallbackThread();
		return true;
	}

	// A subscriber or callback belongs to another plugin: an exception from it is logged, not passed on.
	// Logged once per name: a broken callback would otherwise fill the log on every group lookup.
	std::unordered_set<std::string> reported_subscribers;

	void ReportSubscriberError(const FString& name, const char* what)
	{
		const std::string key = name.ToString();
		if (!reported_subscribers.insert(key).second)
			return;
		Log::GetLog()->warn("Permissions subscriber '{}' threw: {} (further errors from it are not logged)", key,
			what ? what : "unknown exception");
	}

	template <typename F>
	void CallSubscriber(const FString& name, F&& call)
	{
		try
		{
			call();
		}
		catch (const std::exception& error)
		{
			ReportSubscriberError(name, error.what());
		}
		catch (...)
		{
			ReportSubscriberError(name, nullptr);
		}
	}

	void DrainPermissionNotifications()
	{
		std::deque<std::function<void()>> queued;
		{
			std::lock_guard lock(notifications_mutex);
			queued.swap(queued_notifications);
		}
		for (auto& event : queued)
			event();
	}

	// Iterating a copy keeps the loop valid if a callback adds or removes registrations; each entry is
	// checked again before it's called, so one removed during the loop is skipped.
	template <typename Entry>
	std::vector<std::weak_ptr<Entry>> SnapshotCallbacks(const std::vector<std::shared_ptr<Entry>>& callbacks)
	{
		return {callbacks.begin(), callbacks.end()};
	}

	template <typename Entry>
	bool StillRegistered(const std::vector<std::shared_ptr<Entry>>& callbacks, const std::shared_ptr<Entry>& entry)
	{
		return entry && std::find(callbacks.begin(), callbacks.end(), entry) != callbacks.end();
	}

#pragma region Subscribers
	std::vector<std::shared_ptr<PermissionGroupUpdatedCallback>> permissionGroupUpdatedSubscribers;
	std::vector<std::shared_ptr<PermissionGroupUpdatedDetailedCallback>> permissionGroupUpdatedDetailedSubscribers;

	/// <summary>
	/// Subscribes to the PermissionGroupUpdatedCallback
	///
	/// CallbackName is a unique identifier for the subscriber to be able to unsubscribe using a combination of PluginName and ServerID is recommended
	/// </summary>
	/// <param name="CallbackName"></param>
	/// <param name="callback"></param>
	void SubscribePermissionGroupUpdatedCallback(FString CallbackName, const std::function<void(const FString&, int)>& callback)
	{
		RequirePermissionCallbackThread();
		permissionGroupUpdatedSubscribers.push_back(std::make_shared<PermissionGroupUpdatedCallback>(CallbackName, callback));
	}

	/// <summary>
	/// Removes the subscriber from the list of subscribers
	/// </summary>
	/// <param name="CallbackName"></param>
	void UnSubscribePermissionGroupUpdatedCallback(FString CallbackName)
	{
		if (!CanRemoveRegistration())
			return;
		auto iter = std::find_if(permissionGroupUpdatedSubscribers.begin(), permissionGroupUpdatedSubscribers.end(),
			[&CallbackName](const std::shared_ptr<PermissionGroupUpdatedCallback>& data) -> bool {return data->SubscriberUID == CallbackName; });

		if (iter != permissionGroupUpdatedSubscribers.end())
			permissionGroupUpdatedSubscribers.erase(iter);
	}

	/// <summary>
	/// Processes the list of subscribers and notifies them of the change
	/// </summary>
	/// <param name="eos_id"></param>
	/// <param name="tribeid"></param>
	void NotifySubscribers(const FString& eos_id, int tribeid)
	{
		if (!IsPermissionCallbackThread())
		{
			std::lock_guard lock(notifications_mutex);
			if (callback_thread_id.load() != 0)
				queued_notifications.emplace_back([eos_id, tribeid] { NotifySubscribers(eos_id, tribeid); });
			return;
		}
		for (const auto& entry : SnapshotCallbacks(permissionGroupUpdatedSubscribers))
		{
			const auto subscriber = entry.lock();
			if (StillRegistered(permissionGroupUpdatedSubscribers, subscriber))
				CallSubscriber(subscriber->SubscriberUID, [&] { subscriber->callback(eos_id, tribeid); });
		}
	}

	/// <summary>
	/// Subscribes to the PermissionGroupUpdatedDetailedCallback
	///
	/// CallbackName is a unique identifier for the subscriber to be able to unsubscribe using a combination of PluginName and ServerID is recommended
	/// </summary>
	/// <param name="CallbackName"></param>
	/// <param name="callback"></param>
	void SubscribePermissionGroupUpdatedDetailedCallback(FString CallbackName, const std::function<void(const FString&, int, const FString&, bool, bool, bool)>& callback)
	{
		RequirePermissionCallbackThread();
		permissionGroupUpdatedDetailedSubscribers.push_back(std::make_shared<PermissionGroupUpdatedDetailedCallback>(CallbackName, callback));
	}

	/// <summary>
	/// Removes the subscriber from the list of detailed-subscribers
	/// </summary>
	/// <param name="CallbackName"></param>
	void UnSubscribePermissionGroupUpdatedDetailedCallback(FString CallbackName)
	{
		if (!CanRemoveRegistration())
			return;
		auto iter = std::find_if(permissionGroupUpdatedDetailedSubscribers.begin(), permissionGroupUpdatedDetailedSubscribers.end(),
			[&CallbackName](const std::shared_ptr<PermissionGroupUpdatedDetailedCallback>& data) -> bool {return data->SubscriberUID == CallbackName; });

		if (iter != permissionGroupUpdatedDetailedSubscribers.end())
			permissionGroupUpdatedDetailedSubscribers.erase(iter);
	}

	/// <summary>
	/// Processes the list of detailed-subscribers and notifies them of the change
	/// </summary>
	/// <param name="eosId"></param>
	/// <param name="tribeId"></param>
	/// <param name="groupChanged"></param>
	/// <param name="bAddedGroup"></param>
	/// <param name="bIsTimedGroup"></param>
	/// <param name="bIsTribeGroup"></param>
	void NotifySubscribersDetailed(const FString& eosId, int tribeId, const FString& groupChanged, bool bAddedGroup, bool bIsTimedGroup, bool bIsTribeGroup)
	{
		if (!IsPermissionCallbackThread())
		{
			std::lock_guard lock(notifications_mutex);
			if (callback_thread_id.load() != 0)
				queued_notifications.emplace_back([=] { NotifySubscribersDetailed(eosId, tribeId, groupChanged, bAddedGroup, bIsTimedGroup, bIsTribeGroup); });
			return;
		}
		for (const auto& entry : SnapshotCallbacks(permissionGroupUpdatedDetailedSubscribers))
		{
			const auto subscriber = entry.lock();
			if (StillRegistered(permissionGroupUpdatedDetailedSubscribers, subscriber))
				CallSubscriber(subscriber->SubscriberUID, [&] { subscriber->callback(eosId, tribeId, groupChanged, bAddedGroup, bIsTimedGroup, bIsTribeGroup); });
		}
	}

#pragma endregion Subscribers

	std::vector<std::shared_ptr<PermissionCallback>> playerPermissionCallbacks;
	void AddPlayerPermissionCallback(FString CallbackName, bool onlyCheckOnline, bool cacheBySteamId, bool cacheByTribe, const std::function<TArray<FString>(const FString&, int*)>& callback) {
		RequirePermissionCallbackThread();
		playerPermissionCallbacks.push_back(std::make_shared<PermissionCallback>(CallbackName, onlyCheckOnline, cacheBySteamId, cacheByTribe, callback));
	}
	void RemovePlayerPermissionCallback(FString CallbackName) {
		if (!CanRemoveRegistration())
			return;
		auto iter = std::find_if(playerPermissionCallbacks.begin(), playerPermissionCallbacks.end(),
			[&CallbackName](const std::shared_ptr<PermissionCallback>& data) -> bool {return data->command == CallbackName; });

		if (iter != playerPermissionCallbacks.end())
		{
			playerPermissionCallbacks.erase(iter);
		}
	}
	void ClearPermissionCallbacks()
	{
		callback_thread_id.store(0);
		{
			std::lock_guard lock(notifications_mutex);
			queued_notifications.clear();
		}
		reported_subscribers.clear();
		permissionGroupUpdatedSubscribers.clear();
		permissionGroupUpdatedDetailedSubscribers.clear();
		playerPermissionCallbacks.clear();
	}

	TArray<FString> GetCallbackGroups(const FString& eos_id, int tribeId, bool isOnline) {
		TArray<FString> groups;
		if (!database || !IsPermissionCallbackThread())
			return groups;
		for (const auto& entry : SnapshotCallbacks(playerPermissionCallbacks))
		{
			const auto permissionCallback = entry.lock();
			if (!StillRegistered(playerPermissionCallbacks, permissionCallback) || (permissionCallback->onlyCheckOnline && !isOnline))
				continue;

			// Each callback has its own cache entry, so one callback's cached result can't stand in for another's.
			TArray<FString> callbackGroups;
			bool cached = false;
			if (permissionCallback->cacheBySteamId)
				cached = database->GetCachedPlayerCallbackGroups(eos_id, permissionCallback->command, callbackGroups);
			if (!cached && permissionCallback->cacheByTribe && tribeId > 0)
				cached = database->GetCachedTribeCallbackGroups(tribeId, permissionCallback->command, callbackGroups);

			if (!cached)
			{
				// The callback may fill in the tribe id (it gets a pointer), so the tribe cache uses the value after the call.
				int callbackTribeId = tribeId;
				bool answered = false;
				CallSubscriber(permissionCallback->command, [&]
				{
					callbackGroups = permissionCallback->callback(eos_id, &callbackTribeId);
					answered = true;
				});
				if (!answered)
					continue;
				if (permissionCallback->cacheBySteamId)
					database->UpdatePlayerGroupCallbacks(eos_id, permissionCallback->command, callbackGroups);
				if (permissionCallback->cacheByTribe && callbackTribeId > 0)
					database->UpdateTribeGroupCallbacks(callbackTribeId, permissionCallback->command, callbackGroups);
			}

			for (const auto& group : callbackGroups)
				groups.AddUnique(group);
		}
		return groups;
	}

	TArray<FString> GetPlayerGroups(const FString& eos_id)
	{
		if (!database)
			return {};
		TArray<FString> groups = database->GetPlayerGroups(eos_id);
		if (!IsPermissionCallbackThread())
			return groups;
		auto world = AsaApi::GetApiUtils().GetWorld();
		if (!world)
			return groups;
		auto shooter_pc = AsaApi::GetApiUtils().FindPlayerFromEOSID(eos_id);
		int tribeId = -1;
		bool isOnline = false;
		if (shooter_pc) {
			auto tribeData = GetTribeData(shooter_pc);
			isOnline = true;
			if (tribeData) {
				tribeId = tribeData->TribeIDField();
				auto tribeGroups = GetTribeGroups(tribeId);
				for (auto tribeGroup : tribeGroups)
				{
					if (!groups.Contains(tribeGroup))
					{
						groups.Add(tribeGroup);
					}
				}
				auto defaultTribeGroups = GetTribeDefaultGroups(tribeData);
				for (auto tribeGroup : defaultTribeGroups)
				{
					if (!groups.Contains(tribeGroup))
					{
						groups.Add(tribeGroup);
					}
				}
			}
		}
		auto callbackGroups = GetCallbackGroups(eos_id, tribeId, isOnline);
		for (auto group : callbackGroups)
		{
			if (!groups.Contains(group))
				groups.Add(group);
		}
		return groups;
	}

	TArray<FString> GetTribeGroups(int tribeId)
	{
		if (!database)
			return {};
		return database->GetTribeGroups(tribeId);
	}

	TArray<FString> GetGroupPermissions(const FString& group)
	{
		if (!database)
			return {};
		if (group.IsEmpty())
			return {};
		return database->GetGroupPermissions(group);
	}

	TArray<FString> GetAllGroups()
	{
		if (!database)
			return {};
		return database->GetAllGroups();
	}

	TArray<FString> GetGroupMembers(const FString& group)
	{
		if (!database)
			return {};
		return database->GetGroupMembers(group);
	}

	bool IsPlayerInGroup(const FString& eos_id, const FString& group)
	{
		TArray<FString> groups = GetPlayerGroups(eos_id);

		for (const auto& current_group : groups)
		{
			if (current_group == group)
				return true;
		}

		return false;
	}

	bool IsTribeInGroup(int tribeId, const FString& group)
	{
		TArray<FString> groups = GetTribeGroups(tribeId);

		for (const auto& current_group : groups)
		{
			if (current_group == group)
				return true;
		}

		return false;
	}

	std::optional<std::string> AddPlayerToGroup(const FString& eos_id, const FString& group)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		auto returnvalue = database->AddPlayerToGroup(eos_id, group);
		NotifySubscribers(eos_id, 0);
		if (!returnvalue.has_value()) // no error occured
			NotifySubscribersDetailed(eos_id, 0, group, true, false, false);
		return returnvalue;
	}

	std::optional<std::string> RemovePlayerFromGroup(const FString& eos_id, const FString& group)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		auto returnvalue = database->RemovePlayerFromGroup(eos_id, group);
		NotifySubscribers(eos_id, 0);
		if (!returnvalue.has_value()) // no error occured
			NotifySubscribersDetailed(eos_id, 0, group, false, false, false);
		return returnvalue;
	}

	std::optional<std::string> AddPlayerToTimedGroup(const FString& eos_id, const FString& group, int secs, int delaySecs)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		auto returnvalue = database->AddPlayerToTimedGroup(eos_id, group, secs, delaySecs);
		NotifySubscribers(eos_id, 0);
		if(!returnvalue.has_value()) // no error occured
			NotifySubscribersDetailed(eos_id, 0, group, true, true, false);
		return returnvalue;
	}

	std::optional<std::string> RemovePlayerFromTimedGroup(const FString& eos_id, const FString& group)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		auto returnvalue = database->RemovePlayerFromTimedGroup(eos_id, group);
		NotifySubscribers(eos_id, 0);
		if (!returnvalue.has_value()) // no error occured
			NotifySubscribersDetailed(eos_id, 0, group, false, true, false);
		return returnvalue;
	}

	std::optional<std::string> AddTribeToGroup(int tribeId, const FString& group)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		auto returnvalue = database->AddTribeToGroup(tribeId, group);
		NotifySubscribers(L"", tribeId);
		if (!returnvalue.has_value()) // no error occured
			NotifySubscribersDetailed(L"", tribeId, group, true, false, true);
		return returnvalue;
	}

	std::optional<std::string> RemoveTribeFromGroup(int tribeId, const FString& group)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		auto returnvalue = database->RemoveTribeFromGroup(tribeId, group);
		NotifySubscribers(L"", tribeId);
		if (!returnvalue.has_value()) // no error occured
			NotifySubscribersDetailed(L"", tribeId, group, false, false, true);
		return returnvalue;
	}

	std::optional<std::string> AddTribeToTimedGroup(int tribeId, const FString& group, int secs, int delaySecs)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		auto returnvalue = database->AddTribeToTimedGroup(tribeId, group, secs, delaySecs);
		NotifySubscribers(L"", tribeId);
		if (!returnvalue.has_value()) // no error occured
			NotifySubscribersDetailed(L"", tribeId, group, true, true, true);
		return returnvalue;
	}

	std::optional<std::string> RemoveTribeFromTimedGroup(int tribeId, const FString& group)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		auto returnvalue = database->RemoveTribeFromTimedGroup(tribeId, group);
		NotifySubscribers(L"", tribeId);
		if (!returnvalue.has_value()) // no error occured
			NotifySubscribersDetailed(L"", tribeId, group, false, true, true);
		return returnvalue;
	}

	std::optional<std::string> AddGroup(const FString& group)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		return database->AddGroup(group);
	}

	std::optional<std::string> RemoveGroup(const FString& group)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		return database->RemoveGroup(group);
	}

	bool IsGroupHasPermission(const FString& group, const FString& permission)
	{
		// GetGroupPermissions returns nothing for a group that doesn't exist.
		return GetGroupPermissions(group).Contains(permission);
	}

	// Reads and parses each group's permission list once, checking for the permission and "*" together.
	static bool AnyGroupHasPermission(const TArray<FString>& groups, const FString& permission)
	{
		for (const auto& current_group : groups)
		{
			const TArray<FString> permissions = GetGroupPermissions(current_group);
			if (permissions.Contains(permission) || permissions.Contains(L"*"))
				return true;
		}

		return false;
	}

	bool IsPlayerHasPermission(const FString& eos_id, const FString& permission)
	{
		return AnyGroupHasPermission(GetPlayerGroups(eos_id), permission);
	}

	bool IsTribeHasPermission(int tribeId, const FString& permission)
	{
		return AnyGroupHasPermission(GetTribeGroups(tribeId), permission);
	}

	std::optional<std::string> GroupGrantPermission(const FString& group, const FString& permission)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		return database->GroupGrantPermission(group, permission);
	}

	std::optional<std::string> GroupRevokePermission(const FString& group, const FString& permission)
	{
		if (!database)
			return NotRunning();
		if (auto reason = database->UnavailableReason())
			return reason;
		return database->GroupRevokePermission(group, permission);
	}
}