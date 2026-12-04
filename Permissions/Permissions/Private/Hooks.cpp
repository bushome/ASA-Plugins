#include "Hooks.h"

#include "Main.h"

namespace Permissions::Hooks
{
	DECLARE_HOOK(AShooterGameMode_HandleNewPlayer, bool, AShooterGameMode*, AShooterPlayerController*, UPrimalPlayerData*, AShooterCharacter*, bool);
	DECLARE_HOOK(AShooterPlayerController_ClientNotifyAdmin, void, AShooterPlayerController*);

	bool Hook_AShooterGameMode_HandleNewPlayer(AShooterGameMode* _this, AShooterPlayerController* new_player, UPrimalPlayerData* player_data, AShooterCharacter* player_character, bool is_from_login)
	{
		FString eos_id;
		new_player->GetUniqueNetIdAsString(&eos_id);

		if (!database->IsPlayerExists(*eos_id))
		{
			const bool added = database->AddPlayer(*eos_id);
			if (!added)
			{
				Log::GetLog()->error("({} {}) Couldn't add player", __FILE__, __FUNCTION__);
			}
		}

		return AShooterGameMode_HandleNewPlayer_original(_this, new_player, player_data, player_character,
			is_from_login);
	}

	void Hook_AShooterPlayerController_ClientNotifyAdmin(AShooterPlayerController* player_controller)
	{
		FString eos_id;
		player_controller->GetUniqueNetIdAsString(&eos_id);

		// Go through the public AddPlayerToGroup so subscribers to the group-updated callbacks are told,
		// the same as for Permissions.Add.
		if (!IsPlayerInGroup(eos_id, "Admins"))
		{
			if (const auto error = Permissions::AddPlayerToGroup(eos_id, FString("Admins")))
				Log::GetLog()->error("({} {}) Couldn't add admin {} to Admins: {}", __FILE__, __FUNCTION__, eos_id.ToString(), *error);
		}

		AShooterPlayerController_ClientNotifyAdmin_original(player_controller);
	}

	namespace
	{
		constexpr auto login = "AShooterGameMode.HandleNewPlayer_Implementation(AShooterPlayerController*,UPrimalPlayerData*,AShooterCharacter*,bool)";
		constexpr auto notify_admin = "AShooterPlayerController.ClientNotifyAdmin()";
		bool login_installed = false;
		bool admin_installed = false;
	}

	void Init()
	{
		if (login_installed && admin_installed)
			return;

		auto& hooks = AsaApi::GetHooks();
		login_installed = hooks.SetHook(login, &Hook_AShooterGameMode_HandleNewPlayer, &AShooterGameMode_HandleNewPlayer_original);
		if (login_installed)
			admin_installed = hooks.SetHook(notify_admin, &Hook_AShooterPlayerController_ClientNotifyAdmin, &AShooterPlayerController_ClientNotifyAdmin_original);
		if (!admin_installed)
		{
			Unload();
			throw std::runtime_error("Permissions could not install the login and admin notification hooks");
		}
	}

	void Unload()
	{
		auto& hooks = AsaApi::GetHooks();
		if (admin_installed)
			hooks.DisableHook(notify_admin, &Hook_AShooterPlayerController_ClientNotifyAdmin);
		if (login_installed)
			hooks.DisableHook(login, &Hook_AShooterGameMode_HandleNewPlayer);
		admin_installed = login_installed = false;
	}
}