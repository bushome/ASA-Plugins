#include "../Public/DBHelper.h"

#include "Main.h"

namespace Permissions::DB
{
	bool IsPlayerExists(const FString& eos_id)
	{
		if (!database)
			return false;
		return database->IsPlayerExists(eos_id);
	}

	bool IsGroupExists(const FString& group)
	{
		if (!database)
			return false;
		return database->IsGroupExists(group);
	}
}
