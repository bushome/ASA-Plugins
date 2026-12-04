#include "Permissions.h"
#include "Requests.h"

#include <ctime>
#include <fstream>
#include <string_view>
#include <unordered_map>

#include <shellapi.h>

#include "json.hpp"

#pragma comment(lib, "AsaApi.lib")
#pragma comment(lib, "Permissions.lib")

nlohmann::json config;
bool registered = false;

std::string GetConfigPath()
{
	return API::Tools::GetCurrentDir() + "/ArkApi/Plugins/AdminsPermissions/config.json";
}

FString GetText(const std::string& str)
{
	return FString(API::Tools::Utf8Decode(config["Messages"].value(str, "No message")).c_str());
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
	LPWSTR* argv;
	int argc;
	int i;
	FString param(L"-serverkey=");
	FString map_name = L"Unknown";

	AShooterGameMode* game_mode = AsaApi::GetApiUtils().GetShooterGameMode();
	if (game_mode)
		game_mode->GetMapName(&map_name);

	argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (NULL != argv)
	{
		for (i = 0; i < argc; i++)
		{
			FString arg(argv[i]);
			if (arg.Contains(param))
			{
				if (arg.RemoveFromStart(param))
				{
					map_name = arg;
					break;
				}
			}
		}

		LocalFree(argv);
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

void SendWebhook(AShooterPlayerController* player_controller, const FString& command)
{
	const auto discord = config.value("DiscordWebhook", nlohmann::json::object());
	if (!discord.value("Enabled", false))
		return;

	const std::string webhook_url = discord.value("URL", "");
	if (webhook_url.empty())
	{
		Log::GetLog()->warn("DiscordWebhook.Enabled is true but DiscordWebhook.URL is empty");
		return;
	}

	const std::string webhook_template = discord.value(
		"Message",
		"[{timestamp}] {charactername} ({eos_id}) used /cheat {command} on {map} at {location}");

	const FString character_name_f = AsaApi::IApiUtils::GetCharacterName(player_controller);
	const std::string character_name = API::Tools::Utf8Encode(*character_name_f);
	const std::string eos_id = player_controller ? player_controller->GetEOSId().ToString() : "";
	const std::string timestamp = GetTimestampString();
	const std::string map_name = GetMapNameString();
	const std::string location = GetLocationString(player_controller);
	const std::string command_text = API::Tools::Utf8Encode(*command);

	std::string message_content;
	try
	{
		message_content = fmt::format(
			webhook_template,
			fmt::arg("eos_id", eos_id),
			fmt::arg("timestamp", timestamp),
			fmt::arg("charactername", character_name),
			fmt::arg("map", map_name),
			fmt::arg("location", location),
			fmt::arg("command", command_text));
	}
	catch (const std::exception& error)
	{
		Log::GetLog()->warn("Invalid DiscordWebhook.Message format: {}", error.what());
		return;
	}

	nlohmann::json payload;
	payload["content"] = message_content;

	const std::string sender_name = discord.value("SenderName", "");
	if (!sender_name.empty())
		payload["username"] = sender_name;

	API::Requests::Get().CreatePostRequest(
		webhook_url,
		[](bool, std::string, std::unordered_map<std::string, std::string>) {},
		payload.dump(),
		"application/json");
}

namespace
{
	class ScopedPrivileges
	{
	public:
		explicit ScopedPrivileges(AShooterPlayerController* player)
			: player_(GetWeakReference(player)), was_admin_(player->bIsAdmin()()), was_cheat_(player->bCheatPlayer()())
		{
			player->bIsAdmin() = true;
			player->bCheatPlayer() = true;
		}
		~ScopedPrivileges()
		{
			if (auto* player = player_.Get())
			{
				player->bIsAdmin() = was_admin_;
				player->bCheatPlayer() = was_cheat_;
			}
		}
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
		if (!player || !message)
			return;

		FString name;
		FString command;
		if (!ParseCommand(*message, name, command))
			return;

		const FString eos_id = player->GetEOSId();
		if (eos_id.IsEmpty() || !Permissions::IsPlayerHasPermission(eos_id, "Cheat." + name))
		{
			AsaApi::GetApiUtils().SendChatMessage(player, *GetText("Sender"), L"{}", *GetText("NoPermissions"));
			return;
		}

		auto* mode = AsaApi::GetApiUtils().GetShooterGameMode();
		if (!mode)
			return;
		auto player_ref = GetWeakReference(player);
		FString audit = FString::Format(*GetText("LogMsg"), *AsaApi::IApiUtils::GetCharacterName(player), *command);
		mode->PrintToGameplayLog(audit);
		try
		{
			if (auto* current = player_ref.Get())
				SendWebhook(current, command);
		}
		catch (const std::exception& error)
		{
			Log::GetLog()->warn("Could not queue the command audit webhook: {}", error.what());
		}
		if (auto* current = player_ref.Get())
		{
			const ScopedPrivileges privileges(current);
			FString result;
			static_cast<APlayerController*>(current)->ConsoleCommand(&result, &command, true);
		}
		if (config["PrintToChat"].get<bool>())
			AsaApi::GetApiUtils().SendServerMessageToAll(FColorList::Yellow, L"{}", *audit);
	}

	nlohmann::json ReadConfig()
	{
		std::ifstream file(GetConfigPath());
		if (!file)
			throw std::runtime_error("Can't open AdminsPermissions config.json");
		auto result = nlohmann::json::parse(file);
		(void)result.at("PrintToChat").get<bool>();
		const auto& messages = result.at("Messages");
		(void)messages.at("Sender").get<std::string>();
		(void)messages.at("NoPermissions").get<std::string>();
		const auto log_format = messages.at("LogMsg").get<std::string>();
		const auto example = fmt::format(log_format, "[player-name]", "[command-text]");
		if (example.find("[player-name]") == std::string::npos || example.find("[command-text]") == std::string::npos)
			throw std::runtime_error("Messages.LogMsg must include the player name and command text");

		const auto discord = result.value("DiscordWebhook", nlohmann::json::object());
		(void)discord.value("SenderName", std::string{});
		const auto url = discord.value("URL", std::string{});
		const auto format = discord.value("Message", std::string{});
		if (discord.value("Enabled", false))
		{
			if (url.empty())
				throw std::runtime_error("DiscordWebhook.URL is required when the webhook is enabled");
			(void)fmt::format(format, fmt::arg("eos_id", ""), fmt::arg("timestamp", ""),
			                  fmt::arg("charactername", ""), fmt::arg("map", ""),
			                  fmt::arg("location", ""), fmt::arg("command", ""));
		}
		return result;
	}
}

extern "C" __declspec(dllexport) void Plugin_Init()
{
	if (registered)
		return;
	Log::Get().Init("AdminsPermissions");
	auto next = ReadConfig();
	AsaApi::GetCommands().AddChatCommand("/cheat", &OnChatMessage);
	config.swap(next);
	registered = true;
}

extern "C" __declspec(dllexport) void Plugin_Unload()
{
	if (!registered)
		return;
	AsaApi::GetCommands().RemoveChatCommand("/cheat");
	registered = false;
	config.clear();
}
