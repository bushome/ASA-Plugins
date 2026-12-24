#pragma once

// The bundled mysql++11 wrapper passes size_t lengths to the C API's unsigned long parameters.
#pragma warning(push)
#pragma warning(disable: 4267)
#include <mysql++11.h>
#pragma warning(pop)

#include "IDatabase.h"
#include "MysqlOutage.h"

#include <atomic>
#include <limits>
#include <sstream>

/**
 * \brief MySQL / MariaDB backend.
 *
 * Every value goes to the server as a bound parameter of a prepared statement, never as text in the
 * query, so nothing needs escaping. Only the table names (from the config) are part of the query text.
 * Statements are prepared per call: no cached statement can go stale when the connection reconnects.
 * While the server can't be reached every call fails at once (see MysqlOutage.h).
 */
class MySql : public IDatabase
{
public:
	/**
	 * \param ssl Use TLS when the server supports it; without TLS on the server the connection is plain.
	 * \param ssl_verify Require TLS and verify the server's certificate; the connection fails otherwise.
	 */
	explicit MySql(std::string server, std::string username, std::string password, std::string db_name,
		std::string table_players, const int port, std::string table_log, bool ssl = true, bool ssl_verify = false)
		: table_players_(move(table_players)), table_log_(move(table_log))
	{
		// For the log. Never add the password
		target_ = fmt::format("MySQL/MariaDB database '{}' on {}:{}", db_name, server, port);

		options_.server = move(server);
		options_.username = move(username);
		options_.password = move(password);
		options_.dbname = move(db_name);
		options_.autoreconnect = true;
		options_.port = port;
		// MariaDB Connector/C: "enforce" asks for TLS, but only fails without it when the certificate
		// must be verified. ssl_verify alone also turns TLS on.
		options_.ssl_enforce = ssl || ssl_verify;
		options_.ssl_verify_server_cert = ssl_verify;
		ArkShop::MysqlOutage::UseShortTimeouts(options_);
		transferOptions_ = options_;
		// A reconnect during a trade would lose the transaction and could leave a later update in autocommit.
		transferOptions_.autoreconnect = false;
		outage_.Configure(options_, target_);

		std::string error;
		switch (Open(setup_seconds_at_start, error))
		{
		case OpenResult::Ready:
			break;
		case OpenResult::Unreachable:
			outage_.Begin(error + ". Check the Mysql settings in config.json if this doesn't pass");
			if (ssl_verify)
				Log::GetLog()->error("MysqlSSLVerify is on: the server must support TLS and its certificate must be trusted by this machine.");
			break;
		case OpenResult::Unusable:
			usable_ = false;
			break;
		}
	}

	bool IsReady() const override
	{
		return usable_;
	}

	bool IsAvailable() const override
	{
		return usable_ && !outage_.Active();
	}

	bool Poll() override
	{
		if (!usable_ || !outage_.Answered())
			return false;

		std::string error;
		switch (Open(ArkShop::MysqlOutage::timeout_seconds, error))
		{
		case OpenResult::Ready:
			outage_.End();
			return true;
		case OpenResult::Unreachable:
			outage_.Again(error);
			return false;
		default:
			usable_ = false; // logged; only a change in the database or the config helps
			return false;
		}
	}

	bool TryAddNewPlayer(const FString& eos_id) override
	{
		try
		{
			Execute(fmt::format("INSERT INTO {} (EosId, Kits) VALUES (?, '{{}}');", table_players_), eos_id.ToString());
			return true;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

	bool IsPlayerExists(const FString& eos_id) override
	{
		try
		{
			int64_t count = 0;
			return QueryValue(count, fmt::format("SELECT count(1) FROM {} WHERE EosId = ?;", table_players_), eos_id.ToString())
				&& count > 0;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

	std::optional<std::string> GetPlayerKits(const FString& eos_id) override
	{
		try
		{
			std::string kits_config;
			if (!QueryValue(kits_config, fmt::format("SELECT Kits FROM {} WHERE EosId = ?;", table_players_), eos_id.ToString())
				|| kits_config.empty())
			{
				return std::string("{}"); // no row, or an empty value
			}

			return kits_config;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return std::nullopt;
		}
	}

	bool UpdatePlayerKits(const FString& eos_id, const std::string& kits_data) override
	{
		try
		{
			Execute(fmt::format("UPDATE {} SET Kits = ? WHERE EosId = ?;", table_players_), kits_data, eos_id.ToString());
			return true;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

	bool DeleteAllKits() override
	{
		try
		{
			Execute(fmt::format("UPDATE {} SET Kits = '{{}}';", table_players_));
			return true;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

	int GetPoints(const FString& eos_id) override
	{
		try
		{
			int points = 0;
			QueryValue(points, fmt::format("SELECT Points FROM {} WHERE EosId = ?;", table_players_), eos_id.ToString());
			return points; // 0 when there is no row
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return 0;
		}
	}

	bool SetPoints(const FString& eos_id, int amount) override
	{
		try
		{
			Execute(fmt::format("UPDATE {} SET Points = ? WHERE EosId = ?;", table_players_), amount, eos_id.ToString());
			return true;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

	bool AddPoints(const FString& eos_id, int amount) override
	{
		if (amount < 0)
			return false;

		try
		{
			const auto changed = Execute(fmt::format("UPDATE {} SET Points = Points + ? WHERE EosId = ? AND Points <= ?;", table_players_),
				amount, eos_id.ToString(), (std::numeric_limits<int>::max)() - amount);
			return changed == 1;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

	bool SpendPoints(const FString& eos_id, int amount) override
	{
		if (amount < 0)
			return false;

		try
		{
			// One statement checks and takes the points, so two servers (or a purchase and a trade)
			// spending at the same time can't both pass a separate balance check and go negative
			const auto changed = Execute(fmt::format("UPDATE {} SET Points = Points - ? WHERE EosId = ? AND Points >= ?;", table_players_),
				amount, eos_id.ToString(), amount);
			if (changed != 1)
				return false; // not enough points, or no such player

			// Counted only once the points were actually taken
			AddTotalSpent(eos_id, amount);
			return true;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

	TransferResult TransferPoints(const FString& sender, const FString& recipient, int amount) override
	{
		if (amount <= 0 || sender == recipient)
			return TransferResult::Failed;

		std::lock_guard lock(transferMutex_);
		try
		{
			if (!IsAvailable())
				throw ArkShop::DatabaseUnavailable();
			if (!transferDb_.get_raw_connection() && !transferDb_.open(transferOptions_))
			{
				outage_.Begin(transferDb_.open_error());
				throw ArkShop::DatabaseUnavailable();
			}

			transferDb_.query("START TRANSACTION");
			const auto senderId = sender.ToString();
			int senderPoints = 0;
			// Open the player table in the transaction before checking its engine. This holds its metadata lock.
			if (!QueryValueOn(transferDb_, senderPoints,
				fmt::format("SELECT Points FROM {} WHERE EosId = ? FOR UPDATE;", table_players_), senderId)
				|| senderPoints < amount)
			{
				transferDb_.query("ROLLBACK");
				return TransferResult::InsufficientPoints;
			}

			int transactional = 0;
			QueryValueOn(transferDb_, transactional,
				"SELECT COUNT(*) FROM information_schema.TABLES AS t "
				"JOIN information_schema.ENGINES AS e ON t.ENGINE = e.ENGINE "
				"WHERE t.TABLE_SCHEMA = DATABASE() AND t.TABLE_NAME = ? AND e.TRANSACTIONS = 'YES';", table_players_);
			if (transactional != 1)
				throw std::runtime_error("the ArkShop players table must use a transactional storage engine for trades");

			const auto debited = ExecuteOn(transferDb_, fmt::format(
				"UPDATE {} SET Points = Points - ?, TotalSpent = LEAST(GREATEST(CAST(COALESCE(TotalSpent, 0) AS SIGNED), 0) + ?, ?) "
				"WHERE EosId = ? AND Points >= ?;", table_players_),
				amount, amount, (std::numeric_limits<int>::max)(), senderId, amount);
			const auto credited = ExecuteOn(transferDb_, fmt::format(
				"UPDATE {} SET Points = Points + ? WHERE EosId = ? AND Points <= ?;", table_players_),
				amount, recipient.ToString(), (std::numeric_limits<int>::max)() - amount);
			if (debited != 1 || credited != 1)
			{
				transferDb_.query("ROLLBACK");
				return TransferResult::Failed;
			}

			transferDb_.query("COMMIT");
			return TransferResult::Success;
		}
		catch (const std::exception& exception)
		{
			unsigned int code = 0;
			if (const auto* failed = dynamic_cast<const QueryError*>(&exception))
				code = failed->code;
			else if (const auto* prepare = dynamic_cast<const daotk::mysql::prepare_error*>(&exception))
				code = prepare->error_number();
			else if (const auto* query = dynamic_cast<const daotk::mysql::mysql_exception*>(&exception))
				code = query->error_number();
			// Closing rolls back an open transaction and lets the next trade open a fresh session.
			transferDb_.close();
			Log::GetLog()->error("ArkShop trade of {} points from {} to {} failed: {}", amount, sender.ToString(), recipient.ToString(), exception.what());
			if (ArkShop::MysqlOutage::IsConnectionError(code))
				outage_.Begin(exception.what());
			return TransferResult::Failed;
		}
	}

	/**
	 * \brief Adds to TotalSpent. A negative amount takes a refund off; never below 0.
	 */
	bool AddTotalSpent(const FString& eos_id, int amount) override
	{
		try
		{
			constexpr int max_total_spent = (std::numeric_limits<int>::max)();
			Execute(fmt::format("UPDATE {} SET TotalSpent = LEAST(GREATEST("
				"LEAST(GREATEST(CAST(COALESCE(TotalSpent, 0) AS SIGNED), 0), ?) + ?, 0), ?) WHERE EosId = ?;", table_players_),
				max_total_spent, amount, max_total_spent, eos_id.ToString());
			return true;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

	int GetTotalSpent(const FString& eos_id) override
	{
		try
		{
			int total_spent = 0;
			QueryValue(total_spent, fmt::format("SELECT LEAST(GREATEST(CAST(COALESCE(TotalSpent, 0) AS SIGNED), 0), ?) "
				"FROM {} WHERE EosId = ?;", table_players_), (std::numeric_limits<int>::max)(), eos_id.ToString());
			return total_spent; // 0 when there is no row
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return 0;
		}
	}

	bool DeleteAllPoints() override
	{
		try
		{
			Execute(fmt::format("UPDATE {} SET Points = 0;", table_players_));
			return true;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

	bool LogTransaction(const FString& eos_id, const std::string& item_name, int item_amount, int total_price, const std::string& server_id)
	{
		try
		{
			Execute(fmt::format("INSERT INTO {} (EosId, ItemName, ItemAmount, TotalPrice, ServersId) VALUES (?, ?, ?, ?, ?);", table_log_),
				eos_id.ToString(), item_name, item_amount, total_price, server_id);
			return true;
		}
		catch (const std::exception& exception)
		{
			LogError(__FUNCTION__, exception);
			return false;
		}
	}

private:
	enum class OpenResult { Ready, Unreachable, Unusable };

	// How long creating the tables may take when the server starts; nobody is playing yet.
	static constexpr unsigned int setup_seconds_at_start = 60;

	/**
	 * \brief Creates the tables if needed, then opens the connection the queries use.
	 */
	OpenResult Open(unsigned int setup_seconds, std::string& error)
	{
		db_.close(); // before open(), which would wait for an answer on the old connection first
		{
			daotk::mysql::connection setup;
			auto options = options_;
			options.autoreconnect = false;
			options.read_timeout = setup_seconds;
			options.init_command.clear();
			if (!setup.open(options))
			{
				error = setup.open_error();
				return OpenResult::Unreachable;
			}

			try
			{
				if (!SetupTables(setup))
					return OpenResult::Unusable;
			}
			catch (const std::exception& exception)
			{
				error = exception.what();
				if (ArkShop::MysqlOutage::IsConnectionError(setup.error_code()))
					return OpenResult::Unreachable;

				Log::GetLog()->critical("Failed to create the tables in {}: {}", target_, error);
				return OpenResult::Unusable;
			}
		}

		if (!db_.open(options_))
		{
			error = db_.open_error();
			return OpenResult::Unreachable;
		}

		Log::GetLog()->info("Using {}, table '{}'", target_, table_players_);
		return OpenResult::Ready;
	}

	// False, with the reason in the log, if the players table can't be used.
	bool SetupTables(daotk::mysql::connection& db)
	{
		db.query(fmt::format("CREATE TABLE IF NOT EXISTS {} ("
			"Id INT NOT NULL AUTO_INCREMENT,"
			"EosId VARCHAR(50) NOT NULL,"
			"Kits LONGTEXT NOT NULL,"
			"Points INT DEFAULT 0,"
			"TotalSpent INT DEFAULT 0,"
			"PRIMARY KEY(Id),"
			"UNIQUE INDEX EosId_UNIQUE (EosId ASC)) ENGINE=InnoDB;", table_players_));

		db.query(fmt::format("CREATE TABLE IF NOT EXISTS {} ("
			"Id INT NOT NULL AUTO_INCREMENT,"
			"EosId VARCHAR(50) NOT NULL,"
			"ItemName VARCHAR(255) NOT NULL,"
			"ItemAmount INT DEFAULT 1,"
			"TotalPrice INT DEFAULT 0,"
			"ServersId VARCHAR(100) NOT NULL DEFAULT '',"
			"BuyerDate DATETIME DEFAULT CURRENT_TIMESTAMP,"
			"PRIMARY KEY(Id),"
			"INDEX idx_eosid (EosId ASC));", table_log_));

		try
		{
			db.query(fmt::format("SELECT EosId FROM {} LIMIT 0;", table_players_));
		}
		catch (const std::exception& exception)
		{
			if (ArkShop::MysqlOutage::IsConnectionError(db.error_code()))
				throw;
			Log::GetLog()->critical("Table '{}' in {} can't be used by ArkShop for ASA: {}. ArkShop for ASE uses the same table "
				"name: give each game its own database, or set another MysqlPlayersTable in config.json.",
				table_players_, target_, exception.what());
			return false;
		}
		return true;
	}

	// An outage is logged once, when it starts, not for every query it stops.
	static void LogError(const char* function, const std::exception& exception)
	{
		if (dynamic_cast<const ArkShop::DatabaseUnavailable*>(&exception) == nullptr)
			Log::GetLog()->error("(MySQL {}) Unexpected DB error {}", function, exception.what());
	}

	// A statement the server received and that failed. Preparing one throws daotk::mysql::prepare_error.
	struct QueryError : std::runtime_error
	{
		QueryError(unsigned int code, const char* message) : std::runtime_error(message), code(code) {}
		unsigned int code;
	};

	template <typename T>
	static std::string Shown(const T& value)
	{
		std::ostringstream text;
		text << value;
		return text.str().size() > 100 ? text.str().substr(0, 100) + "..." : text.str();
	}

	/**
	 * \brief Prepares and runs a statement with the given values bound to its '?' placeholders.
	 *
	 * Throws on any error. Values are bound by reference, so temporaries passed in (eos_id.ToString())
	 * stay alive until the statement has run. Returns the number of rows changed.
	 */
	template <typename... Args>
	unsigned long long Execute(const std::string& sql, const Args&... args)
	{
		if (!IsAvailable())
			throw ArkShop::DatabaseUnavailable();

		try
		{
			return ExecuteOn(db_, sql, args...);
		}
		catch (const QueryError& exception)
		{
			if (ArkShop::MysqlOutage::IsConnectionError(exception.code))
			{
				std::string values;
				((values += (values.empty() ? "" : ", ") + Shown(args)), ...);
				Log::GetLog()->error("The connection was lost during a change; it may or may not have been saved: {} [{}]", sql, values);
				outage_.Begin(exception.what());
			}
			throw;
		}
		catch (const daotk::mysql::prepare_error& exception)
		{
			if (ArkShop::MysqlOutage::IsConnectionError(exception.error_number()))
				outage_.Begin(exception.what()); // nothing was changed
			throw;
		}
	}

	template <typename... Args>
	static unsigned long long ExecuteOn(daotk::mysql::connection& connection, const std::string& sql, const Args&... args)
	{
		daotk::mysql::prepared_stmt stmt(connection, sql);
		if constexpr (sizeof...(Args) > 0)
			stmt.bind_param(args...);

		if (!stmt.execute())
			throw QueryError(stmt.error_code(), stmt.error_message());

		return stmt.affected_rows();
	}

	/**
	 * \brief Prepares and runs a query and reads the first column of its first row into out.
	 *
	 * Throws on any error. Returns false, leaving out unchanged, if the query found no row.
	 */
	template <typename T, typename... Args>
	bool QueryValue(T& out, const std::string& sql, const Args&... args)
	{
		if (!IsAvailable())
			throw ArkShop::DatabaseUnavailable();

		try
		{
			return QueryValueOn(db_, out, sql, args...);
		}
		catch (const QueryError& exception)
		{
			if (ArkShop::MysqlOutage::IsConnectionError(exception.code))
				outage_.Begin(exception.what());
			throw;
		}
		catch (const daotk::mysql::prepare_error& exception)
		{
			if (ArkShop::MysqlOutage::IsConnectionError(exception.error_number()))
				outage_.Begin(exception.what());
			throw;
		}
	}

	template <typename T, typename... Args>
	static bool QueryValueOn(daotk::mysql::connection& connection, T& out, const std::string& sql, const Args&... args)
	{
		daotk::mysql::prepared_stmt stmt(connection, sql);
		if constexpr (sizeof...(Args) > 0)
			stmt.bind_param(args...);

		if (!stmt.execute())
			throw QueryError(stmt.error_code(), stmt.error_message());

		T value{};
		stmt.bind_result(value);

		if (!stmt.fetch())
		{
			if (stmt.error_code() != 0)
				throw QueryError(stmt.error_code(), stmt.error_message());

			return false; // no row
		}

		out = std::move(value);
		return true;
	}

	daotk::mysql::connection db_;
	daotk::mysql::connect_options transferOptions_;
	daotk::mysql::connection transferDb_;
	std::mutex transferMutex_;
	daotk::mysql::connect_options options_;
	std::string target_;
	std::atomic<bool> usable_{ true };
	std::string table_players_;
	std::string table_log_;
	ArkShop::MysqlOutage outage_; // last member: its thread ends before the rest is destroyed
};
