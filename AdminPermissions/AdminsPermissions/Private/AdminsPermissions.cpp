#include "Permissions.h"
#include "Requests.h"
#include <API/ARK/Globals.h>

#include <ctime>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <utility>

#include <shellapi.h>

#include "json.hpp"

#pragma comment(lib, "AsaApi.lib")
#pragma comment(lib, "Permissions.lib")

namespace
{
	struct WebhookSettings
	{
		bool enabled;
		std::string url;
		std::string sender_name;
		std::string message;
	};

	struct Settings
	{
		bool print_to_chat;
		FString sender;
		FString no_permissions;
		std::string log_format;
		WebhookSettings webhook;
	};

	constexpr auto default_webhook_message =
		"[{timestamp}] {charactername} ({eos_id}) used /cheat {command} on {map} at {location}";
	std::unique_ptr<const Settings> settings;
}

std::string GetConfigPath()
{
	return API::Tools::GetCurrentDir() + "/ArkApi/Plugins/AdminsPermissions/config.json";
}

std::string GetTimestampString()
{
	std::time_t now = std::time(nullptr);
	std::tm local_time{};
	localtime_s(&local_time, &now);

	char time_buffer[32]{};
	std::strftime(time_buffer, sizeof(time_buffer), "%Y-%m-%d %H:%M:%S", &local_time);
	return time_buffer;
}

std::string GetMapNameString()
{
	int argc = 0;
	FString param(L"-serverkey=");
	FString map_name = L"Unknown";

	AShooterGameMode* game_mode = AsaApi::GetApiUtils().GetShooterGameMode();
	if (game_mode)
		game_mode->GetMapName(&map_name);

	const std::unique_ptr<LPWSTR, decltype(&LocalFree)> argv(
		CommandLineToArgvW(GetCommandLineW(), &argc), &LocalFree);
	if (argv)
	{
		for (int i = 0; i < argc; i++)
		{
			FString arg(argv.get()[i]);
			if (arg.Contains(param))
			{
				if (arg.RemoveFromStart(param))
				{
					map_name = arg;
					break;
				}
			}
		}

	}

	return API::Tools::Utf8Encode(*map_name);
}

std::string GetLocationString(AShooterPlayerController* player_controller)
{
	if (!player_controller)
		return "cheat spi 0 0 0";

	const FVector loc = player_controller->GetLocation();
	return fmt::format("cheat spi {:.2f} {:.2f} {:.2f}", loc.X, loc.Y, loc.Z);
}

void SendWebhook(const WebhookSettings& discord, AShooterPlayerController* player_controller, const FString& command)
{
	if (!discord.enabled)
		return;

	const FString character_name_f = AsaApi::IApiUtils::GetCharacterName(player_controller);
	const std::string character_name = API::Tools::Utf8Encode(*character_name_f);
	const std::string eos_id = player_controller ? player_controller->GetEOSId().ToString() : "";
	const std::string timestamp = GetTimestampString();
	const std::string map_name = GetMapNameString();
	const std::string location = GetLocationString(player_controller);
	const std::string command_text = API::Tools::Utf8Encode(*command);

	const auto message_content = fmt::format(
		discord.message,
		fmt::arg("eos_id", eos_id),
		fmt::arg("timestamp", timestamp),
		fmt::arg("charactername", character_name),
		fmt::arg("map", map_name),
		fmt::arg("location", location),
		fmt::arg("command", command_text));

	nlohmann::json payload;
	payload["content"] = message_content;
	// Player names and delegated command arguments are untrusted text, not mentions.
	payload["allowed_mentions"] = {{"parse", nlohmann::json::array()}};

	if (!discord.sender_name.empty())
		payload["username"] = discord.sender_name;

	const bool queued = API::Requests::Get().CreatePostRequest(
		discord.url,
		[](bool success, std::string, std::unordered_map<std::string, std::string>) noexcept
		{
			// Do not log the URL/token or response body.
			if (!success)
			{
				try { Log::GetLog()->warn("Discord command audit webhook delivery failed"); }
				catch (...) {} // Never unwind through the API's HTTP completion callback.
			}
		},
		payload.dump(),
		"application/json");
	if (!queued)
		Log::GetLog()->warn("Could not queue the Discord command audit webhook");
}

namespace
{
	class ScopedPrivileges
	{
	public:
		explicit ScopedPrivileges(AShooterPlayerController* player)
			: player_(GetWeakReference(player)), was_admin_(player->bIsAdmin()()), was_cheat_(player->bCheatPlayer()())
		{
		}

		// The guard must be fully constructed before changing either flag, so
		// a failure during elevation also unwinds through restoration.
		AShooterPlayerController* Elevate()
		{
			auto* player = player_.Get();
			if (!player)
				return nullptr;
			player->bIsAdmin() = true;
			player->bCheatPlayer() = true;
			return player;
		}
		~ScopedPrivileges() noexcept
		{
			bool failed = false;
			try
			{
				if (auto* player = player_.Get())
				{
					try { player->bCheatPlayer() = was_cheat_; }
					catch (...) { failed = true; }
					try { player->bIsAdmin() = was_admin_; }
					catch (...) { failed = true; }
				}
			}
			catch (...) { failed = true; }
			if (failed)
			{
				try { Log::GetLog()->critical("Failed to restore delegated administrator flags"); }
				catch (...) {}
			}
		}
		ScopedPrivileges(const ScopedPrivileges&) = delete;
		ScopedPrivileges& operator=(const ScopedPrivileges&) = delete;
	private:
		TWeakObjectPtr<AShooterPlayerController> player_;
		bool was_admin_;
		bool was_cheat_;
	};

	bool ParseCommand(const FString& message, FString& name, FString& command)
	{
		constexpr std::wstring_view prefix = L"/cheat ";
		if (!message.StartsWith(prefix.data(), ESearchCase::IgnoreCase))
			return false;

		std::wstring_view text(*message, message.Len());
		text.remove_prefix(prefix.size());
		const auto start = text.find_first_not_of(L' ');
		if (start == text.npos)
			return false;
		text.remove_prefix(start);
		for (wchar_t ch : text)
		{
			if (ch < L' ' || (ch >= 0x7f && ch <= 0x9f) || ch == 0x2028 || ch == 0x2029 ||
			    ch == L'|' || ch == L';')
				return false;
		}
		const auto word = text.substr(0, text.find(L' '));
		if (word.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-") != text.npos)
			return false;
		name = FString(static_cast<int32>(word.size()), word.data());
		if (name.Equals(L"cheat", ESearchCase::IgnoreCase) || name.Equals(L"admincheat", ESearchCase::IgnoreCase) ||
		    name.Equals(L"exec", ESearchCase::IgnoreCase))
			return false;

		command = FString(static_cast<int32>(text.size()), text.data());
		return true;
	}

	void OnChatMessage(AShooterPlayerController* player, FString* message, int, int)
	{
		if (!player || !message || !Globals::IsInGameThread() || !settings)
			return;

		FString name;
		FString command;
		if (!ParseCommand(*message, name, command))
			return;

		const FString eos_id = player->GetEOSId();
		// ASA checks manifest dependencies after loading plugins, not in dependency order.
		// Fail closed at dispatch time without rejecting a valid boot-time load order.
		if (eos_id.IsEmpty() || !AsaApi::Tools::IsPluginLoaded("Permissions") ||
		    !Permissions::IsPlayerHasPermission(eos_id, "Cheat." + name))
		{
			AsaApi::GetApiUtils().SendChatMessage(player, settings->sender, L"{}", *settings->no_permissions);
			return;
		}

		auto* mode = AsaApi::GetApiUtils().GetShooterGameMode();
		if (!mode)
			return;
		auto player_ref = GetWeakReference(player);
		const bool print_to_chat = settings->print_to_chat;
		const auto player_name = API::Tools::Utf8Encode(*AsaApi::IApiUtils::GetCharacterName(player));
		const auto command_text = API::Tools::Utf8Encode(*command);
		FString audit(API::Tools::Utf8Decode(fmt::format(settings->log_format, player_name, command_text)).c_str());
		mode->PrintToGameplayLog(audit);
		try
		{
			if (auto* current = player_ref.Get())
				SendWebhook(settings->webhook, current, command);
		}
		catch (...)
		{
			// The gameplay audit has already been recorded. Neither logging nor
			// a failed webhook may prevent an otherwise-authorized command.
			try { Log::GetLog()->warn("Could not queue the command audit webhook"); }
			catch (...) {}
		}
		if (auto* current = player_ref.Get())
		{
			ScopedPrivileges privileges(current);
			if (auto* elevated = privileges.Elevate())
			{
				FString result;
				static_cast<APlayerController*>(elevated)->ConsoleCommand(&result, &command, true);
			}
		}
		if (print_to_chat)
			AsaApi::GetApiUtils().SendServerMessageToAll(FColorList::Yellow, L"{}", *audit);
	}

	Settings ReadConfig()
	{
		std::ifstream file(GetConfigPath());
		if (!file)
			throw std::runtime_error("Can't open AdminsPermissions config.json");
		const auto result = nlohmann::json::parse(file);
		const auto& messages = result.at("Messages");
		const auto discord = result.value("DiscordWebhook", nlohmann::json::object());
		Settings next{
			result.at("PrintToChat").get<bool>(),
			FString(API::Tools::Utf8Decode(messages.at("Sender").get<std::string>()).c_str()),
			FString(API::Tools::Utf8Decode(messages.at("NoPermissions").get<std::string>()).c_str()),
			messages.at("LogMsg").get<std::string>(),
			{discord.value("Enabled", false), discord.value("URL", std::string{}),
			 discord.value("SenderName", std::string{}), discord.value("Message", std::string(default_webhook_message))}
		};
		const auto example = fmt::format(next.log_format, "[player-name]", "[command-text]");
		if (example.find("[player-name]") == std::string::npos || example.find("[command-text]") == std::string::npos)
			throw std::runtime_error("Messages.LogMsg must include the player name and command text");

		if (next.webhook.enabled)
		{
			if (next.webhook.url.empty())
				throw std::runtime_error("DiscordWebhook.URL is required when the webhook is enabled");
			(void)fmt::format(next.webhook.message, fmt::arg("eos_id", ""), fmt::arg("timestamp", ""),
			                  fmt::arg("charactername", ""), fmt::arg("map", ""),
			                  fmt::arg("location", ""), fmt::arg("command", ""));
		}
		return next;
	}
}

extern "C" __declspec(dllexport) void Plugin_Init()
{
	if (settings)
		return;
	Log::Get().Init("AdminsPermissions");
	auto next = std::make_unique<const Settings>(ReadConfig());
	AsaApi::GetCommands().AddChatCommand("/cheat", &OnChatMessage);
	settings = std::move(next);
}

extern "C" __declspec(dllexport) void Plugin_Unload()
{
	if (!settings)
		return;
	AsaApi::GetCommands().RemoveChatCommand("/cheat");
	settings.reset();
}
