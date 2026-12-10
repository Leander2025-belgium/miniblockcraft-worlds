#include "Genesis/Economy.h"

namespace genesis
{
void Wallet::Record(Cents Amount, TxCategory Cat, const std::string& Memo, double Time)
{
	Transaction T;
	T.Id = NextId++;
	T.GameTimeS = Time;
	T.Amount = Amount;
	T.Category = Cat;
	T.Memo = Memo;
	T.BalanceAfter = Balance;
	Ledger.push_back(T);
}

TxResult Wallet::Earn(Cents Amount, TxCategory Cat, const std::string& Memo, double Time)
{
	if (Amount <= 0) return TxResult::InvalidAmount;
	Balance += Amount;
	Record(Amount, Cat, Memo, Time);
	return TxResult::Ok;
}

TxResult Wallet::Spend(Cents Amount, TxCategory Cat, const std::string& Memo, double Time)
{
	if (Amount <= 0) return TxResult::InvalidAmount;
	if (Amount > Balance) return TxResult::InsufficientFunds;
	Balance -= Amount;
	Record(-Amount, Cat, Memo, Time);
	return TxResult::Ok;
}

bool Wallet::Owns(const std::string& AssetId) const
{
	for (const Asset& A : Assets)
		if (A.Id == AssetId) return true;
	return false;
}

TxResult Wallet::BuyAsset(const Asset& A, TxCategory Cat, double Time)
{
	if (Owns(A.Id)) return TxResult::AlreadyOwned;
	const TxResult R = Spend(A.PurchasePrice, Cat, "buy " + A.Id, Time);
	if (R == TxResult::Ok) Assets.push_back(A);
	return R;
}

TxResult Wallet::SellAsset(const std::string& AssetId, double ResaleFactor, double Time)
{
	for (size_t I = 0; I < Assets.size(); ++I)
	{
		if (Assets[I].Id != AssetId) continue;
		const Cents Price = Cents(double(Assets[I].PurchasePrice) * Clamp(ResaleFactor, 0.0, 1.0));
		Assets.erase(Assets.begin() + std::ptrdiff_t(I));
		if (Price > 0) Earn(Price, TxCategory::Sale, "sell " + AssetId, Time);
		return TxResult::Ok;
	}
	return TxResult::NotOwned;
}

Cents Wallet::SettleBusinessDay(double DemandFactor, double Time)
{
	Cents Net = 0;
	for (Business& B : Businesses)
	{
		const double Factor = Clamp(DemandFactor, 0.2, 2.0) * (0.6 + 0.8 * Clamp01(B.Reputation)) * (1.0 + 0.25 * (B.Level - 1));
		const Cents Revenue = Cents(double(B.DailyRevenueBase) * Factor);
		const Cents Profit = Revenue - B.DailyCosts;
		if (Profit > 0) Earn(Profit, TxCategory::Business, B.Id, Time);
		else if (Profit < 0)
		{
			// Losses are paid as far as the balance allows; the rest is written off (no debt in phase 1).
			const Cents Pay = (std::min)(-Profit, Balance);
			if (Pay > 0) Spend(Pay, TxCategory::Business, B.Id + " loss", Time);
			Net -= Pay;
			continue;
		}
		Net += Profit;
	}
	return Net;
}

bool Wallet::VerifyLedger(Cents StartingBalance) const
{
	Cents Sum = StartingBalance;
	for (const Transaction& T : Ledger)
	{
		Sum += T.Amount;
		if (Sum != T.BalanceAfter || Sum < 0) return false;
	}
	return Sum == Balance;
}

void Wallet::RestoreForLoad(Cents InBalance, std::vector<Asset> InAssets, std::vector<Business> InBusinesses)
{
	Balance = InBalance;
	Assets = std::move(InAssets);
	Businesses = std::move(InBusinesses);
	Ledger.clear();
}

Cents HourlyWage(const std::string& Profession)
{
	struct Entry
	{
		const char* Name;
		Cents Wage;
	};
	static const Entry Table[] = {{"taxi", 1800}, {"bus_driver", 2200}, {"tram_driver", 2300}, {"train_driver", 3100}, {"delivery", 1700},
		{"paramedic", 2600}, {"firefighter", 2800}, {"police", 2900}, {"pilot", 6500}, {"barista", 1500}};
	for (const Entry& E : Table)
		if (Profession == E.Name) return E.Wage;
	return 1400;
}
} // namespace genesis
