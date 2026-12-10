// ViridCoin (VC) economy: integer cents, an append-only ledger, purchases of vehicles
// and property, wages from jobs and daily settlement of player-owned businesses.
#pragma once

#include "Genesis/Common.h"
#include <string>
#include <vector>

namespace genesis
{
using Cents = int64_t; // 1 VC = 100 cents; never floating point for money

enum class TxCategory : uint8_t { Wage, Mission, Purchase, Sale, Property, Vehicle, Transit, Business, Fine, Food, Hotel, Other };

struct Transaction
{
	uint64_t Id = 0;
	double GameTimeS = 0.0;
	Cents Amount = 0; // positive = income
	TxCategory Category = TxCategory::Other;
	std::string Memo;
	Cents BalanceAfter = 0;
};

enum class TxResult : uint8_t { Ok, InsufficientFunds, InvalidAmount, AlreadyOwned, NotOwned };

struct Asset
{
	std::string Id;       // e.g. "vehicle.zenvo_gt" or "property.marina_loft_12"
	Cents PurchasePrice = 0;
};

struct Business
{
	std::string Id;
	Cents DailyRevenueBase = 0;
	Cents DailyCosts = 0;
	int32_t Level = 1;      // upgrades raise revenue
	double Reputation = 0.5; // 0..1
};

class Wallet
{
public:
	explicit Wallet(Cents Start = 500000) : Balance(Start) {}

	Cents GetBalance() const { return Balance; }
	TxResult Earn(Cents Amount, TxCategory Cat, const std::string& Memo, double Time);
	TxResult Spend(Cents Amount, TxCategory Cat, const std::string& Memo, double Time);

	TxResult BuyAsset(const Asset& A, TxCategory Cat, double Time);
	TxResult SellAsset(const std::string& AssetId, double ResaleFactor, double Time);
	bool Owns(const std::string& AssetId) const;
	const std::vector<Asset>& GetAssets() const { return Assets; }

	void AddBusiness(const Business& B) { Businesses.push_back(B); }
	std::vector<Business>& GetBusinesses() { return Businesses; }
	// Pays out every business for one game day; weather/economy factor scales revenue.
	Cents SettleBusinessDay(double DemandFactor, double Time);

	const std::vector<Transaction>& GetLedger() const { return Ledger; }
	// Sum of all ledger amounts + starting balance must equal the balance.
	bool VerifyLedger(Cents StartingBalance) const;

	void RestoreForLoad(Cents InBalance, std::vector<Asset> InAssets, std::vector<Business> InBusinesses);

private:
	void Record(Cents Amount, TxCategory Cat, const std::string& Memo, double Time);
	Cents Balance;
	uint64_t NextId = 1;
	std::vector<Transaction> Ledger;
	std::vector<Asset> Assets;
	std::vector<Business> Businesses;
};

// Hourly wages per profession in cents (phase-1 values, tuned later).
Cents HourlyWage(const std::string& Profession);
} // namespace genesis
