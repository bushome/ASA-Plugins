#include "StoreSell.h"

#include <Points.h>

#include "ArkShop.h"
#include "Guard.h"
#include "DBHelper.h"
#include "ShopLog.h"
#include <ArkShopUIHelper.h>
#include "Tools.h"

#include <algorithm>
#include <exception>
#include <memory>
#include <stdexcept>

namespace ArkShop::StoreSell
{
	namespace
	{
		struct Stack
		{
			FItemNetID id;
			int quantity;
		};

		struct DeleteItemSnapshot
		{
			void operator()(FItemNetInfo* snapshot) const noexcept
			{
				AsaApi::IApiUtils::FreeStruct(snapshot);
			}
		};

		struct SoldStack
		{
			Stack original;
			int take;
			std::unique_ptr<FItemNetInfo, DeleteItemSnapshot> snapshot;
		};

		bool SameId(const FItemNetID& first, const FItemNetID& second)
		{
			return first.ItemID1 == second.ItemID1 && first.ItemID2 == second.ItemID2;
		}

		void SetStackQuantity(UPrimalInventoryComponent* inventory, UPrimalItem* item, int quantity)
		{
			item->SetQuantity(quantity, true);
			inventory->NotifyClientsItemStatus(item, false, false, true, false, false, nullptr, nullptr, false, false, true, false);
		}

		bool MatchesReward(UPrimalItem* item, const ResolvedItem& reward)
		{
			return item && item->ClassPrivateField() == reward.item_class && item->bIsBlueprint()() == reward.spec.force_blueprint;
		}

		long long CountReward(UPrimalInventoryComponent* inventory, const ResolvedItem& reward)
		{
			long long quantity = 0;
			for (auto* item : inventory->InventoryItemsField())
			{
				if (MatchesReward(item, reward))
					quantity += item->GetItemQuantity();
			}
			return quantity;
		}

		bool RemoveRewardAdditions(UPrimalInventoryComponent* inventory, const std::vector<ResolvedItem>& rewards,
			const std::vector<Stack>& original)
		{
			std::vector<Stack> added;
			for (auto* item : inventory->InventoryItemsField())
			{
				if (!std::any_of(rewards.begin(), rewards.end(), [item](const ResolvedItem& reward) { return MatchesReward(item, reward); }))
					continue;
				const auto id = item->ItemIDField();
				const auto before = std::find_if(original.begin(), original.end(),
					[&id](const Stack& stack) { return SameId(stack.id, id); });
				const int prior = before == original.end() ? 0 : before->quantity;
				if (item->GetItemQuantity() > prior)
					added.push_back({id, prior});
			}
			bool restored = true;
			for (auto& reward : added)
			{
				if (reward.quantity == 0)
				{
					inventory->RemoveItem(&reward.id, false, false, true, false);
					restored = (inventory->FindItem(&reward.id, false, true, nullptr) == nullptr) && restored;
				}
				else
				{
					if (auto* item = inventory->FindItem(&reward.id, false, true, nullptr))
						SetStackQuantity(inventory, item, reward.quantity);
					auto* item = inventory->FindItem(&reward.id, false, true, nullptr);
					restored = (item && item->GetItemQuantity() == reward.quantity) && restored;
				}
			}
			return restored;
		}

		bool RestoreSoldItems(UPrimalInventoryComponent* inventory, AShooterCharacter* character, std::vector<SoldStack>& stacks)
		{
			bool restored = true;
			for (auto& stack : stacks)
			{
				if (auto* item = inventory->FindItem(&stack.original.id, false, true, nullptr))
				{
					if (item->GetItemQuantity() != stack.original.quantity)
						SetStackQuantity(inventory, item, stack.original.quantity);
					restored = (item->GetItemQuantity() == stack.original.quantity) && restored;
				}
				else
				{
					auto* replacement = inventory->AddItem(stack.snapshot.get(), false, false, true, nullptr, true,
						true, false, character, true, false, false, false, true, false);
					if (!replacement)
					{
						auto* dropped = UPrimalInventoryComponent::StaticDropItem(character, stack.snapshot.get(),
							nullptr, nullptr, false, nullptr, nullptr, true, false, false, true, nullptr, nullptr, nullptr, 0.f);
						restored = (dropped != nullptr) && restored;
					}
					else
					{
						restored = (replacement->GetItemQuantity() == stack.original.quantity) && restored;
					}
				}
			}
			return restored;
		}
	}

	bool SellItem(AShooterPlayerController* player_controller, const nlohmann::basic_json<>& item_entry,
		const FString& eos_id,
		int amount)
	{
		// Items given in exchange ("Gives", same fields as a shop item's "Items"), resolved before anything
		// is taken. "Give" is accepted too.
		const char* gives_key = item_entry.find("Gives") != item_entry.end() ? "Gives" : "Give";
		std::vector<ResolvedItem> gives;
		if (!ResolveItems(player_controller, item_entry, gives_key, amount, gives))
		{
			return false;
		}

		// Console commands run once per unit sold ("Commands", same fields as a command shop item: Command,
		// ExecuteAsAdmin, placeholders {eosid} {playerid} {tribeid}), formatted before anything is taken
		std::vector<ShopCommand> commands;
		const auto command_entries = item_entry.find("Commands");
		if (command_entries != item_entry.end() &&
			(!command_entries->is_array() || !BuildCommands(player_controller, eos_id, *command_entries, commands) ||
				std::any_of(commands.begin(), commands.end(), [](const ShopCommand& command) { return command.expected_output.IsEmpty(); })))
		{
			Log::GetLog()->error("ArkShop sale command requires an ExpectedOutput that confirms its reward");
			AsaApi::GetApiUtils().SendChatMessage(player_controller, GetText("Sender"), *ConfigErrorText());
			return false;
		}

		// Points paid out, in 64-bit so a large amount can't wrap around. May be 0 when the sale gives items
		// or runs commands instead.
		int price;
		if (!ArkShop::Tools::MultiplyAmount(item_entry.value("Price", 1), amount, price) || price < 0 ||
			(price == 0 && gives.empty() && commands.empty()))
		{
			return false;
		}

		const FString blueprint = FString(item_entry.value("Blueprint", "").c_str());
		int needed_amount;
		if (!ArkShop::Tools::MultiplyAmount(item_entry.value("Amount", 1), amount, needed_amount) || needed_amount <= 0)
		{
			return false;
		}

		AShooterCharacter* character = player_controller->GetPlayerCharacter();
		if (character == nullptr)
		{
			return false;
		}

		UPrimalInventoryComponent* inventory = character->MyInventoryComponentField();
		if (inventory == nullptr)
		{
			return false;
		}

		int remaining = needed_amount;
		std::vector<SoldStack> sold;
		for (auto* item : inventory->InventoryItemsField())
		{
			if (!item || !item->ClassPrivateField() || !item->bAllowRemovalFromInventory()() || item->bIsEngram()()
				|| AsaApi::GetApiUtils().GetItemBlueprint(item) != blueprint)
				continue;

			const int quantity = item->GetItemQuantity();
			if (quantity <= 0)
				continue;
			const int take = (std::min)(remaining, quantity);
			sold.push_back({{item->ItemIDField(), quantity}, take, {}});
			remaining -= take;
			if (remaining == 0)
				break;
		}
		if (remaining != 0)
		{
			AsaApi::GetApiUtils().SendChatMessage(player_controller, GetText("Sender"), *GetText("NotEnoughItems"),
				needed_amount - remaining, needed_amount);
			return false;
		}

		std::vector<Stack> before_rewards;
		bool giving_rewards = false;
		std::size_t attempted = 0;
		try
		{
			for (auto& stack : sold)
			{
				auto* item = inventory->FindItem(&stack.original.id, false, true, nullptr);
				if (!item || item->GetItemQuantity() != stack.original.quantity)
					throw std::runtime_error("sold stack changed before removal");
				// ASA exposes FItemNetInfo as an opaque wrapper. Allocate the reflected game struct.
				stack.snapshot.reset(AsaApi::IApiUtils::AllocateStruct<FItemNetInfo>());
				if (!stack.snapshot || !item->GetItemNetInfo(stack.snapshot.get(), false))
					throw std::runtime_error("couldn't capture the sold item for recovery");
				++attempted;
				if (stack.take == stack.original.quantity)
				{
					if (!inventory->RemoveItem(&stack.original.id, false, false, true, true)
						|| inventory->FindItem(&stack.original.id, false, true, nullptr))
						throw std::runtime_error("couldn't remove a sold stack");
				}
				else
				{
					SetStackQuantity(inventory, item, stack.original.quantity - stack.take);
					item = inventory->FindItem(&stack.original.id, false, true, nullptr);
					if (!item || item->GetItemQuantity() != stack.original.quantity - stack.take)
						throw std::runtime_error("couldn't remove the sold quantity");
				}
			}

			if (!gives.empty())
			{
				for (auto* item : inventory->InventoryItemsField())
				{
					if (item)
						before_rewards.push_back({item->ItemIDField(), item->GetItemQuantity()});
				}
				giving_rewards = true;
			}
			for (const auto& reward : gives)
			{
				const auto prior = CountReward(inventory, reward);
				GiveItems(inventory, {reward});
				if (CountReward(inventory, reward) - prior != reward.total_amount)
					throw std::runtime_error("couldn't deliver the full item reward");
			}

			for (int i = 0; i < amount && !commands.empty(); ++i)
			{
				if (!RunCommands(player_controller, commands, true))
					throw std::runtime_error("a sale command didn't confirm its reward");
			}

			if (price > 0 && !Points::AddPoints(price, eos_id))
				throw std::runtime_error("couldn't credit the sale points");
		}
		catch (...)
		{
			auto failure = std::current_exception();
			bool rewards_removed = false;
			bool items_restored = false;
			try
			{
				rewards_removed = !giving_rewards || RemoveRewardAdditions(inventory, gives, before_rewards);
			}
			catch (...)
			{
				// Still restore the sold items if reward cleanup failed.
			}
			try
			{
				sold.resize(attempted);
				items_restored = RestoreSoldItems(inventory, character, sold);
			}
			catch (...)
			{
				// Report failures to recover the inventory explicitly.
			}
			std::string reason = "unknown error";
			try { std::rethrow_exception(failure); }
			catch (const std::exception& error) { reason = error.what(); }
			catch (...) {}
			ShopLog::GetLog()->error("ArkShop sale failed for {} ({}, quantity {}): {}. Items recovered: {}. Reward items removed: {}.",
				eos_id.ToString(), blueprint.ToString(), needed_amount, reason, items_restored, rewards_removed);
			AsaApi::GetApiUtils().SendChatMessage(player_controller, GetText("Sender"), *GetText("SaleFailed",
				"Your sale could not be completed. Check your inventory and points before retrying, and contact an admin if anything is missing."));
			return false;
		}

		AsaApi::GetApiUtils().SendChatMessage(player_controller, GetText("Sender"), *GetText("SoldItems"));
		return true;
	}

	bool Sell(AShooterPlayerController* player_controller, const FString& item_id, int amount)
	{
		if (AsaApi::IApiUtils::IsPlayerDead(player_controller))
		{
			return false;
		}

		if (amount <= 0)
		{
			amount = 1;
		}

		if (!IsAmountAllowed(player_controller, amount))
		{
			return false;
		}

		bool success = false;

		const FString& eos_id = AsaApi::IApiUtils::GetEOSIDFromController(player_controller);

		if (DBHelper::IsPlayerExists(eos_id))
		{
			const auto& items_list = ConfigSection(config, "SellItems");

			auto item_entry_iter = items_list.find(item_id.ToString());
			if (item_entry_iter == items_list.end() || !item_entry_iter->is_object())
			{
				AsaApi::GetApiUtils().SendChatMessage(player_controller, GetText("Sender"),
					*GetText("WrongId"));
				return false;
			}

			const auto& item_entry = item_entry_iter.value();

			const std::string type = item_entry.value("Type", "");

			if (type == "item")
			{
				success = SellItem(player_controller, item_entry, eos_id, amount);
			}

			if (success)
			{
				const std::wstring log = fmt::format(TEXT("[{}] {}({}) Sold item: '{}' Amount: {}"),
					*ArkShop::SetMapName(),
					*AsaApi::IApiUtils::GetSteamName(player_controller), eos_id.ToString(),
					*item_id,
					amount);

				ShopLog::GetLog()->info(AsaApi::Tools::Utf8Encode(log));
				ArkShop::PostToDiscord(log);
			}
		}

		return success;
	}

	// Chat callbacks

	void ChatSell(AShooterPlayerController* player_controller, FString* message, int, int)
	{
		// Same checks as /buy and /kit
		if (!IsStoreEnabled(player_controller))
			return;

		if (ShouldPreventStoreUse(player_controller))
			return;

		TArray<FString> parsed;
		message->ParseIntoArray(parsed, L" ", true);

		if (parsed.IsValidIndex(1))
		{
			int amount = 0;

			if (parsed.IsValidIndex(2))
			{
				try
				{
					amount = std::stoi(*parsed[2]);
				}
				catch (const std::exception& exception)
				{
					Log::GetLog()->warn("({} {}) Parsing error {}", __FILE__, __FUNCTION__, exception.what());
					return;
				}
			}

			Sell(player_controller, parsed[1], amount);
		}
		else
		{
			AsaApi::GetApiUtils().SendChatMessage(player_controller, GetText("Sender"),
				*GetText("SellUsage"));
		}
	}

	void ShowItems(AShooterPlayerController* player_controller, FString* message, int, int senderPlatform)
	{
		const FString& eos_id = AsaApi::GetApiUtils().GetEOSIDFromController(player_controller);

		if (!eos_id.IsEmpty() && AsaApi::Tools::IsPluginLoaded("ArkShopUI") && ArkShopUI::CanUseMod(eos_id))
			return;

		TArray<FString> parsed;
		message->ParseIntoArray(parsed, L" ", true);

		int page = 0;

		if (parsed.IsValidIndex(1))
		{
			try
			{
				page = std::stoi(*parsed[1]) - 1;
			}
			catch (const std::exception&)
			{
				return;
			}
		}

		if (page < 0)
		{
			return;
		}

		const auto& items_list = ConfigSection(config, "SellItems");

		const auto& general = ConfigSection(config, "General");
		const int items_per_page = ItemsPerPage();
		const float display_time = general.value("ShopDisplayTime", 15.0f);
		const float text_size = general.value("ShopTextSize", 1.3f);

		const unsigned start_index = page * items_per_page;
		if (start_index >= items_list.size())
		{
			return;
		}

		auto start = items_list.begin();
		advance(start, start_index);

		FString store_str = "";

		for (auto iter = start; iter != items_list.end(); ++iter)
		{
			const size_t i = distance(items_list.begin(), iter);
			if (i == start_index + items_per_page)
			{
				break;
			}

			const auto& item = iter.value();
			if (!item.is_object())
				continue;

			const int price = item.value("Price", 0);
			const std::wstring description = AsaApi::Tools::Utf8Decode(item.value("Description", "No description"));

			store_str += FString::Format(*GetText("StoreListItem"), i + 1, description,
				AsaApi::Tools::Utf8Decode(iter.key()),
				price);
		}

		AsaApi::GetApiUtils().SendNotification(player_controller, FColorList::White, text_size, display_time, nullptr,
			*store_str);
	}

	// Console callbacks

	void ListInvItemsCmd(APlayerController* controller, FString* /*cmd*/, bool /*unused*/)
	{
		const auto shooter_controller = static_cast<AShooterPlayerController*>(controller);
		AShooterCharacter* character = shooter_controller->GetPlayerCharacter();
		if (!character)
		{
			return;
		}

		UPrimalInventoryComponent* inventory = character->MyInventoryComponentField();
		if (!inventory)
		{
			return;
		}

		TArray<UPrimalItem*> items = inventory->InventoryItemsField();
		for (UPrimalItem* item : items)
		{
			if (item->ClassPrivateField() != nullptr)
			{
				const FString item_bp = AsaApi::GetApiUtils().GetItemBlueprint(item);
				Log::GetLog()->info(item_bp.ToString());
			}
		}
	}

	void Init()
	{
		AsaApi::GetCommands().AddChatCommand(GetText("SellCmd"), Guard::Wrap<&ChatSell>);
		AsaApi::GetCommands().AddChatCommand(GetText("ShopSellCmd"), Guard::Wrap<&ShowItems>);

		AsaApi::GetCommands().AddConsoleCommand(L"ListInvItems", Guard::Wrap<&ListInvItemsCmd>);
	}

	void Unload()
	{
		AsaApi::GetCommands().RemoveChatCommand(GetText("SellCmd"));
		AsaApi::GetCommands().RemoveChatCommand(GetText("ShopSellCmd"));

		AsaApi::GetCommands().RemoveConsoleCommand(L"ListInvItems");
	}
} // namespace StoreSell // namespace ArkShop