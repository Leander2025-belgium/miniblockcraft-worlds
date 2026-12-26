#include "Genesis/Gameplay.h"
#include "Genesis/Architecture.h"

#include <cctype>
#include <cstdio>
#include <set>

namespace genesis
{
namespace
{
// Game seconds per real second assumed for job pay (WorldClock default).
constexpr double kDefaultTimeScale = 30.0;

double Dist(const Vec2& A, const Vec2& B)
{
	return std::hypot(A.X - B.X, A.Y - B.Y);
}

std::string Lower(std::string S)
{
	for (char& C : S) C = char(std::tolower(static_cast<unsigned char>(C)));
	return S;
}

Vec2 ClampToRect(const Vec2& P, const Rect& R)
{
	return {Clamp(P.X, R.MinX, R.MaxX), Clamp(P.Y, R.MinY, R.MaxY)};
}

bool StrictlyInside(const Vec2& P, const Rect& R, double Margin)
{
	return P.X > R.MinX + Margin && P.X < R.MaxX - Margin && P.Y > R.MinY + Margin && P.Y < R.MaxY - Margin;
}

std::string FormatGameTime(double GameTimeS)
{
	const int64_t T = int64_t(GameTimeS);
	char Buf[32];
	std::snprintf(Buf, sizeof(Buf), "dag %lld %02d:%02d", static_cast<long long>(T / 86400 + 1), int((T % 86400) / 3600),
		int((T % 3600) / 60));
	return Buf;
}

struct Hours
{
	double Open, Close;
};
Hours OpeningHours(PoiKind K)
{
	switch (K)
	{
	case PoiKind::Supermarket: return {8.0, 21.0};
	case PoiKind::Clothing: return {10.0, 18.0};
	case PoiKind::Electronics: return {10.0, 19.0};
	case PoiKind::Restaurant: return {11.5, 23.0};
	case PoiKind::Cafe: return {7.0, 19.0};
	case PoiKind::Dealership: return {9.0, 18.0};
	case PoiKind::RepairShop: return {8.0, 18.0};
	case PoiKind::Cinema: return {12.0, 24.0};
	case PoiKind::Nightclub: return {22.0, 5.0};
	case PoiKind::Mall: return {10.0, 20.0};
	case PoiKind::Bank: return {9.0, 17.0};
	default: return {0.0, 0.0}; // always open
	}
}

const char* const kShopNames[] = {"Versmarkt", "Kustbakker", "Het Pakhuis", "Mode Marina", "Lumen", "Atelier Noord", "Groene Kruidenier",
	"Stadsboetiek", "Circuit", "Bij Anouk", "De Haven", "Zuiderlicht"};
} // namespace

std::string FormatVc(Cents Amount)
{
	const bool bNeg = Amount < 0;
	const uint64_t A = uint64_t(bNeg ? -Amount : Amount);
	std::string Whole = std::to_string(A / 100);
	std::string Grouped;
	for (size_t I = 0; I < Whole.size(); ++I)
	{
		if (I > 0 && (Whole.size() - I) % 3 == 0) Grouped += '.';
		Grouped += Whole[I];
	}
	char Frac[8];
	std::snprintf(Frac, sizeof(Frac), ",%02d", int(A % 100));
	return (bNeg ? "-" : "") + Grouped + Frac + " VC";
}

const char* PoiKindName(PoiKind K)
{
	static const char* const Names[] = {"supermarkt", "kledingwinkel", "elektronica", "restaurant", "café", "autodealer", "garage",
		"tankstation", "politiebureau", "ziekenhuis", "hotel", "station", "bioscoop", "nachtclub", "winkelcentrum", "bank", "woning"};
	static_assert(sizeof(Names) / sizeof(Names[0]) == size_t(PoiKind::Count), "names");
	return size_t(K) < size_t(PoiKind::Count) ? Names[size_t(K)] : "?";
}

std::string Poi::Address() const
{
	return Street + " " + std::to_string(HouseNumber);
}

// ---------------------------------------------------------------------------------
CityDirectory CityDirectory::Build(const DistrictPlan& Plan, const RoadNetwork& Net)
{
	CityDirectory D;
	struct Pick
	{
		int32_t Lot;
		PoiKind Kind;
	};
	std::vector<Pick> Picks;
	std::set<int32_t> Used;
	auto Take = [&](int32_t L, PoiKind K)
	{
		if (Used.insert(L).second) Picks.push_back({L, K});
	};
	const int32_t N = int32_t(Plan.Lots.size());
	// Buildings that are what they are.
	for (int32_t I = 0; I < N; ++I)
	{
		switch (Plan.Lots[size_t(I)].Use)
		{
		case BuildingUse::Station: Take(I, PoiKind::Station); break;
		case BuildingUse::Mall: Take(I, PoiKind::Mall); break;
		case BuildingUse::Hotel: Take(I, PoiKind::Hotel); break;
		case BuildingUse::Hospital: Take(I, PoiKind::Hospital); break;
		case BuildingUse::Police: Take(I, PoiKind::Police); break;
		case BuildingUse::Cinema: Take(I, PoiKind::Cinema); break;
		case BuildingUse::Nightclub: Take(I, PoiKind::Nightclub); break;
		case BuildingUse::Restaurant: Take(I, PoiKind::Restaurant); break;
		case BuildingUse::Cafe: Take(I, PoiKind::Cafe); break;
		case BuildingUse::ParkingGarage: Take(I, PoiKind::RepairShop); break;
		default: break;
		}
	}
	// Ground-floor shops of mixed-use buildings: the largest ones in the retail and business zones
	// host the dealerships, a bank and fuel stations; the rest gets a mix of everyday shops.
	std::vector<int32_t> ShopLots;
	for (int32_t I = 0; I < N; ++I)
		if (Plan.Lots[size_t(I)].bGroundFloorShops && !Used.count(I)) ShopLots.push_back(I);
	auto Largest = [&](Zone Z, int32_t Count, PoiKind K)
	{
		std::vector<int32_t> C;
		for (int32_t L : ShopLots)
			if (!Used.count(L) && Plan.Lots[size_t(L)].LotZone == Z) C.push_back(L);
		std::sort(C.begin(), C.end(), [&](int32_t A, int32_t B)
			{
				const double Aa = Plan.Lots[size_t(A)].Footprint.Area(), Ba = Plan.Lots[size_t(B)].Footprint.Area();
				return Aa != Ba ? Aa > Ba : A < B;
			});
		for (int32_t K2 = 0; K2 < Count && K2 < int32_t(C.size()); ++K2) Take(C[size_t(K2)], K);
	};
	Largest(Zone::Retail, 2, PoiKind::Dealership);
	Largest(Zone::Business, 2, PoiKind::Bank);
	Largest(Zone::HistoricCore, 2, PoiKind::FuelStation);
	Largest(Zone::Retail, 1, PoiKind::FuelStation);
	Largest(Zone::HistoricCore, 1, PoiKind::RepairShop);
	static const PoiKind Mix[] = {PoiKind::Supermarket, PoiKind::Cafe, PoiKind::Clothing, PoiKind::Restaurant, PoiKind::Electronics,
		PoiKind::Supermarket, PoiKind::Clothing, PoiKind::Cafe};
	int32_t K = 0;
	for (size_t I = 0; I < ShopLots.size(); I += 4) // every fourth shopfront is a modelled shop
		if (!Used.count(ShopLots[I])) Take(ShopLots[I], Mix[size_t(K++) % (sizeof(Mix) / sizeof(Mix[0]))]);
	// Homes.
	for (int32_t I = 0; I < N; ++I)
	{
		const BuildingUse U = Plan.Lots[size_t(I)].Use;
		if (U == BuildingUse::Apartments || U == BuildingUse::Townhouse || U == BuildingUse::Villa) Take(I, PoiKind::Home);
	}

	// Entrances, kerbs and streets.
	for (const Pick& P : Picks)
	{
		const Lot& L = Plan.Lots[size_t(P.Lot)];
		// The front door is on a side of the lot that lies on the edge of its block (the street
		// side). Lots in the middle of a block (courtyard buildings) have no street address.
		const Rect& F = L.Footprint;
		const Rect Bb = L.BlockIndex >= 0 ? Plan.Blocks[size_t(L.BlockIndex)].Bounds : F;
		struct Side
		{
			Vec2 Mid, Out;
			double Len;
		};
		std::vector<Side> Sides;
		const double Tol = 0.6;
		if (std::fabs(F.MinY - Bb.MinY) < Tol) Sides.push_back({{(F.MinX + F.MaxX) * 0.5, F.MinY}, {0, -1}, F.Width()});
		if (std::fabs(F.MaxY - Bb.MaxY) < Tol) Sides.push_back({{(F.MinX + F.MaxX) * 0.5, F.MaxY}, {0, 1}, F.Width()});
		if (std::fabs(F.MinX - Bb.MinX) < Tol) Sides.push_back({{F.MinX, (F.MinY + F.MaxY) * 0.5}, {-1, 0}, F.Height()});
		if (std::fabs(F.MaxX - Bb.MaxX) < Tol) Sides.push_back({{F.MaxX, (F.MinY + F.MaxY) * 0.5}, {1, 0}, F.Height()});
		int32_t BestE = -1;
		double BestS = 0.0, BestScore = 1e18;
		Vec2 BestKerb, BestDoor;
		for (const Side& Sd : Sides)
		{
			// Probe just beyond the sidewalk, then take the outer lane of the road on this side.
			const Vec2 Probe{Sd.Mid.X + Sd.Out.X * 8.0, Sd.Mid.Y + Sd.Out.Y * 8.0};
			double S = 0.0;
			const int32_t E = Net.NearestEdge(Probe, &S);
			if (E < 0) continue;
			const NetEdge& Ed = Net.Edges()[size_t(E)];
			if (std::fabs(Ed.Dir.X * Sd.Out.X + Ed.Dir.Y * Sd.Out.Y) > 0.3) continue; // road must run along this side
			Vec2 Kerb = Net.LanePoint(E, Ed.Lanes - 1, Clamp(S, 1.0, (std::max)(1.0, Ed.LengthM - 1.0)));
			int32_t KerbEdge = E;
			if (Ed.Reverse >= 0)
			{
				const NetEdge& Rv = Net.Edges()[size_t(Ed.Reverse)];
				const Vec2 Alt = Net.LanePoint(Ed.Reverse, Rv.Lanes - 1, Clamp(Rv.LengthM - S, 1.0, (std::max)(1.0, Rv.LengthM - 1.0)));
				if (Dist(Alt, Sd.Mid) < Dist(Kerb, Sd.Mid))
				{
					Kerb = Alt;
					KerbEdge = Ed.Reverse;
				}
			}
			// Prefer the bigger road (shops, landmarks) and a long frontage.
			const double Score = Dist(Kerb, Sd.Mid) - 4.0 * (3 - int32_t(Ed.Class)) - 0.05 * Sd.Len;
			if (Score < BestScore)
			{
				BestScore = Score;
				BestE = KerbEdge;
				BestS = S;
				BestKerb = Kerb;
				BestDoor = {Sd.Mid.X + Sd.Out.X * 1.0, Sd.Mid.Y + Sd.Out.Y * 1.0};
			}
		}
		if (BestE < 0) continue;
		(void)BestS;
		const NetEdge& Ed = Net.Edges()[size_t(BestE)];
		Poi Pi;
		Pi.Kind = P.Kind;
		Pi.LotIndex = P.Lot;
		Pi.Kerb = BestKerb;
		Pi.Entrance = BestDoor;
		Pi.Street = Ed.Street >= 0 ? Net.StreetNames()[size_t(Ed.Street)] : std::string("Onbekende straat");
		const Hours H = OpeningHours(P.Kind);
		Pi.OpenHour = H.Open;
		Pi.CloseHour = H.Close;
		// Names: modelled buildings keep the architect's name, shops get a brand name.
		switch (P.Kind)
		{
		case PoiKind::Station: Pi.Name = "Munkbay Centraal"; break;
		case PoiKind::Police: Pi.Name = "Politiebureau " + Pi.Street; break;
		case PoiKind::Hospital: Pi.Name = "Sint-Anna Ziekenhuis"; break;
		case PoiKind::Dealership: Pi.Name = D.List.empty() || D.OfKind(PoiKind::Dealership).empty() ? "Zenvo Munkbay" : "Greenline Bedrijfswagens"; break;
		case PoiKind::RepairShop: Pi.Name = "Garage " + Pi.Street; break;
		case PoiKind::FuelStation: Pi.Name = "VoltFuel " + Pi.Street; break;
		case PoiKind::Bank: Pi.Name = "ViridBank"; break;
		case PoiKind::Home: Pi.Name = Pi.Street; break;
		case PoiKind::Hotel:
		case PoiKind::Restaurant:
		case PoiKind::Cafe:
		case PoiKind::Cinema:
		case PoiKind::Nightclub:
		case PoiKind::Mall: Pi.Name = DesignBuilding(L, P.Lot, Plan.Spec.Seed).Name; break;
		default:
		{
			const size_t Ni = size_t(HashCombine(uint64_t(P.Lot), Plan.Spec.Seed) % (sizeof(kShopNames) / sizeof(kShopNames[0])));
			Pi.Name = std::string(kShopNames[Ni]) + " (" + PoiKindName(P.Kind) + ")";
		}
		}
		Pi.Id = int32_t(D.List.size());
		D.List.push_back(Pi);
	}

	// House numbers: odd on one side, even on the other, increasing along the street.
	struct Key
	{
		double Coord;
		int32_t Side, Poi;
	};
	std::map<std::string, std::vector<Key>> ByStreet;
	std::map<std::string, double> StreetMin;
	for (const Poi& P : D.List)
	{
		const Lot& L = Plan.Lots[size_t(P.LotIndex)];
		const int32_t E = Net.NearestEdge(P.Kerb);
		Vec2 Dir = Net.Edges()[size_t(E)].Dir;
		if (Dir.X < -0.5 || (std::fabs(Dir.X) <= 0.5 && Dir.Y < 0.0)) Dir = {-Dir.X, -Dir.Y};
		const Vec2 C = L.Footprint.Center();
		const double Coord = C.X * Dir.X + C.Y * Dir.Y;
		const Vec2 A = Net.Edges()[size_t(E)].A;
		const double Cross = Dir.X * (C.Y - A.Y) - Dir.Y * (C.X - A.X);
		ByStreet[P.Street].push_back({Coord, Cross > 0.0 ? 1 : 0, P.Id});
		auto It = StreetMin.find(P.Street);
		if (It == StreetMin.end() || Coord < It->second) StreetMin[P.Street] = Coord;
	}
	for (auto& [Street, Keys] : ByStreet)
	{
		std::sort(Keys.begin(), Keys.end(), [](const Key& A, const Key& B) { return A.Coord != B.Coord ? A.Coord < B.Coord : A.Poi < B.Poi; });
		int32_t Prev[2] = {-1, 0};
		for (const Key& Kk : Keys)
		{
			const int32_t Base = Kk.Side == 1 ? 1 : 2;
			int32_t Num = Base + 2 * int32_t((Kk.Coord - StreetMin[Street]) / 12.0);
			if (Num <= Prev[Kk.Side]) Num = Prev[Kk.Side] + 2;
			Prev[Kk.Side] = Num;
			D.List[size_t(Kk.Poi)].HouseNumber = Num;
		}
	}
	return D;
}

std::vector<const Poi*> CityDirectory::OfKind(PoiKind K) const
{
	std::vector<const Poi*> Out;
	for (const Poi& P : List)
		if (P.Kind == K) Out.push_back(&P);
	return Out;
}

const Poi* CityDirectory::Nearest(PoiKind K, const Vec2& P) const
{
	const Poi* Best = nullptr;
	double Bd = 1e18;
	for (const Poi& Q : List)
		if (Q.Kind == K && Dist(Q.Entrance, P) < Bd)
		{
			Bd = Dist(Q.Entrance, P);
			Best = &Q;
		}
	return Best;
}

std::vector<const Poi*> CityDirectory::Search(const std::string& Text) const
{
	const std::string Q = Lower(Text);
	std::vector<const Poi*> Out;
	if (Q.empty()) return Out;
	for (const Poi& P : List)
	{
		if (P.Kind == PoiKind::Home) continue; // private addresses are not listed
		if (Lower(P.Name).find(Q) != std::string::npos || Lower(P.Street).find(Q) != std::string::npos ||
			Lower(PoiKindName(P.Kind)).find(Q) != std::string::npos)
			Out.push_back(&P);
	}
	return Out;
}

bool CityDirectory::IsOpen(const Poi& P, double HourOfDay)
{
	const double H = std::fmod(std::fmod(HourOfDay, 24.0) + 24.0, 24.0);
	if (P.OpenHour == P.CloseHour) return true;
	if (P.OpenHour < P.CloseHour) return H >= P.OpenHour && H < P.CloseHour;
	return H >= P.OpenHour || H < P.CloseHour; // past midnight
}

std::string CityDirectory::Validate(const DistrictPlan& Plan, const RoadNetwork& Net) const
{
	static const PoiKind Needed[] = {PoiKind::Supermarket, PoiKind::Clothing, PoiKind::Electronics, PoiKind::Restaurant, PoiKind::Cafe,
		PoiKind::Dealership, PoiKind::RepairShop, PoiKind::FuelStation, PoiKind::Police, PoiKind::Hospital, PoiKind::Hotel,
		PoiKind::Station, PoiKind::Bank, PoiKind::Home};
	for (PoiKind K : Needed)
		if (OfKind(K).empty()) return std::string("geen ") + PoiKindName(K);
	std::set<std::string> Addresses;
	for (const Poi& P : List)
	{
		if (P.Street.empty() || P.HouseNumber <= 0) return P.Name + ": geen adres";
		if (!Addresses.insert(P.Address()).second) return "dubbel adres " + P.Address();
		if (Dist(P.Entrance, P.Kerb) > 30.0) return P.Name + ": ingang ver van de stoeprand";
		const Rect& F = Plan.Lots[size_t(P.LotIndex)].Footprint;
		if (StrictlyInside(P.Entrance, F, 0.0)) return P.Name + ": ingang binnen het gebouw";
		if (Dist(ClampToRect(P.Entrance, F), P.Entrance) > 1.5) return P.Name + ": ingang los van het gebouw";
		for (size_t I = 0; I < Plan.Lots.size(); ++I)
			if (int32_t(I) != P.LotIndex && StrictlyInside(P.Entrance, Plan.Lots[I].Footprint, 0.05))
				return P.Name + ": ingang ligt in een ander gebouw";
		double S = 0.0;
		const int32_t E = Net.NearestEdge(P.Kerb, &S);
		if (E < 0) return P.Name + ": geen weg";
		const NetEdge& Ed = Net.Edges()[size_t(E)];
		double Off = 1e9;
		for (int32_t L = 0; L < Ed.Lanes; ++L) Off = (std::min)(Off, Dist(Net.LanePoint(E, L, Clamp(S, 0.0, Ed.LengthM)), P.Kerb));
		if (Off > 1.0) return P.Name + ": stoeprand ligt niet op een rijstrook";
	}
	return {};
}

// ---------------------------------------------------------------------------------
const std::vector<ShopItem>& Catalog(PoiKind Shop)
{
	using IC = ItemCategory;
	static const std::vector<ShopItem> Empty;
	static const std::vector<ShopItem> Super = {{"food.water", "Fles water", IC::Drink, 120}, {"food.bread", "Desembrood", IC::Food, 240},
		{"food.sandwich", "Broodje kaas", IC::Food, 390}, {"food.apples", "Appels (1 kg)", IC::Food, 280},
		{"food.soda", "Frisdrank", IC::Drink, 160}, {"food.salad", "Maaltijdsalade", IC::Food, 550}};
	static const std::vector<ShopItem> Clothes = {{"clothing.tshirt", "T-shirt", IC::Clothing, 1995}, {"clothing.jeans", "Jeans", IC::Clothing, 5995},
		{"clothing.jacket", "Regenjas", IC::Clothing, 12900}, {"clothing.sneakers", "Sneakers", IC::Clothing, 8995},
		{"clothing.sunglasses", "Zonnebril", IC::Clothing, 3495}};
	static const std::vector<ShopItem> Tech = {{"phone.lumen_x", "Smartphone Lumen X", IC::Electronics, 64900},
		{"tech.earbuds", "Draadloze oordopjes", IC::Electronics, 7900}, {"tech.powerbank", "Powerbank", IC::Electronics, 2995},
		{"tech.laptop", "Laptop", IC::Electronics, 109900}};
	static const std::vector<ShopItem> Rest = {{"food.dish_of_day", "Dagschotel", IC::Food, 1750}, {"food.pasta", "Pasta", IC::Food, 1550},
		{"food.fish", "Vis van de dag", IC::Food, 2450}, {"food.dessert", "Dessert", IC::Food, 750}, {"food.wine", "Glas wijn", IC::Drink, 550}};
	static const std::vector<ShopItem> Coffee = {{"food.coffee", "Koffie", IC::Drink, 280}, {"food.cappuccino", "Cappuccino", IC::Drink, 340},
		{"food.croissant", "Croissant", IC::Food, 220}, {"food.tea", "Thee", IC::Drink, 240}, {"food.club", "Clubsandwich", IC::Food, 650}};
	static const std::vector<ShopItem> Fuel = {{"fuel.litre", "Benzine (liter)", IC::Fuel, 189}, {"fuel.kwh", "Snelladen (kWh)", IC::Fuel, 45},
		{"food.coffee", "Koffie", IC::Drink, 250}, {"car.screenwash", "Ruitensproeiervloeistof", IC::Repair, 495}};
	static const std::vector<ShopItem> Repair = {{"car.wash", "Wasstraat", IC::Service, 1250}, {"car.oil", "Olie verversen", IC::Repair, 4900}};
	static const std::vector<ShopItem> Cinema = {{"ticket.cinema", "Bioscoopkaartje", IC::Ticket, 1250}, {"food.popcorn", "Popcorn", IC::Food, 550}};
	static const std::vector<ShopItem> Club = {{"ticket.club", "Entree", IC::Ticket, 1500}, {"food.cocktail", "Cocktail", IC::Drink, 800}};
	static const std::vector<ShopItem> Hotel = {{"hotel.night", "Hotelkamer (1 nacht)", IC::Service, 12900}, {"food.breakfast", "Ontbijt", IC::Food, 1800}};
	static const std::vector<ShopItem> Station = {{"ticket.day", "OV-dagkaart Munkbay", IC::Ticket, 850}, {"food.coffee", "Koffie", IC::Drink, 290}};
	static const std::vector<ShopItem> Mall = [&]
	{
		std::vector<ShopItem> M = Clothes;
		M.insert(M.end(), Tech.begin(), Tech.end());
		M.insert(M.end(), Coffee.begin(), Coffee.end());
		return M;
	}();
	switch (Shop)
	{
	case PoiKind::Supermarket: return Super;
	case PoiKind::Clothing: return Clothes;
	case PoiKind::Electronics: return Tech;
	case PoiKind::Restaurant: return Rest;
	case PoiKind::Cafe: return Coffee;
	case PoiKind::FuelStation: return Fuel;
	case PoiKind::RepairShop: return Repair;
	case PoiKind::Cinema: return Cinema;
	case PoiKind::Nightclub: return Club;
	case PoiKind::Hotel: return Hotel;
	case PoiKind::Station: return Station;
	case PoiKind::Mall: return Mall;
	default: return Empty;
	}
}

bool Inventory::Remove(const std::string& Id, int32_t Num)
{
	auto It = Items.find(Id);
	if (Num <= 0 || It == Items.end() || It->second < Num) return false;
	It->second -= Num;
	if (It->second == 0) Items.erase(It);
	return true;
}

int32_t Inventory::Count(const std::string& Id) const
{
	auto It = Items.find(Id);
	return It == Items.end() ? 0 : It->second;
}

ShopResult BuyItem(Wallet& W, Inventory& Inv, const Poi& Shop, const std::string& ItemId, int32_t Quantity, double HourOfDay,
	double GameTimeS)
{
	if (Quantity <= 0 || Quantity > 99) return ShopResult::InvalidQuantity;
	if (!CityDirectory::IsOpen(Shop, HourOfDay)) return ShopResult::Closed;
	for (const ShopItem& It : Catalog(Shop.Kind))
	{
		if (It.Id != ItemId) continue;
		TxCategory Cat = TxCategory::Purchase;
		if (It.Category == ItemCategory::Food || It.Category == ItemCategory::Drink) Cat = TxCategory::Food;
		else if (It.Category == ItemCategory::Ticket && Shop.Kind == PoiKind::Station) Cat = TxCategory::Transit;
		else if (Shop.Kind == PoiKind::Hotel && It.Category == ItemCategory::Service) Cat = TxCategory::Hotel;
		const std::string Memo = std::to_string(Quantity) + "x " + It.Name + " (" + Shop.Name + ")";
		if (W.Spend(It.Price * Quantity, Cat, Memo, GameTimeS) != TxResult::Ok) return ShopResult::InsufficientFunds;
		Inv.Add(ItemId, Quantity);
		return ShopResult::Ok;
	}
	return ShopResult::UnknownItem;
}

// ---------------------------------------------------------------------------------
OwnedVehicle* Garage::Find(const std::string& Plate)
{
	for (OwnedVehicle& V : List)
		if (V.Plate == Plate) return &V;
	return nullptr;
}

TxResult Garage::Buy(Wallet& W, const VehicleSpec& S, const Poi& Dealer, double GameTimeS, std::string* OutPlate)
{
	if (Dealer.Kind != PoiKind::Dealership || S.PriceCents <= 0) return TxResult::InvalidAmount;
	// Plates "GI-123-AB": digits and letters walk through their ranges with coprime steps.
	int32_t Next = Serial + 1;
	char Plate[16];
	for (;;)
	{
		std::snprintf(Plate, sizeof(Plate), "GI-%03d-%c%c", 100 + (Next * 37) % 900, char('A' + (Next / 26) % 26), char('A' + Next % 26));
		if (!Find(Plate)) break;
		++Next;
	}
	const TxResult Res = W.BuyAsset({S.Id + "#" + Plate, S.PriceCents}, TxCategory::Vehicle, GameTimeS);
	if (Res != TxResult::Ok) return Res;
	Serial = Next;
	OwnedVehicle V;
	V.VehicleId = S.Id;
	V.Plate = Plate;
	V.ParkedAt = Dealer.Kerb;
	List.push_back(V);
	if (OutPlate) *OutPlate = Plate;
	return TxResult::Ok;
}

Cents Garage::ResaleValue(const OwnedVehicle& V) const
{
	const VehicleSpec* S = FindVehicle(V.VehicleId);
	if (!S) return 0;
	VehicleDamage D;
	D.Restore(V.DamageZones, V.EngineDamage);
	const double Price = double(S->PriceCents);
	double Value = 0.55 * Price - 0.1 * Price * Clamp01(V.Odometer / 150000.0) - double(D.Effects(*S).RepairCostCents);
	Value = (std::max)(Value, 0.05 * Price);
	return Cents(Value / 100.0) * 100; // whole VC
}

TxResult Garage::Sell(Wallet& W, const std::string& Plate, double GameTimeS)
{
	for (size_t I = 0; I < List.size(); ++I)
	{
		if (List[I].Plate != Plate) continue;
		const VehicleSpec* S = FindVehicle(List[I].VehicleId);
		if (!S) return TxResult::NotOwned;
		const double Factor = double(ResaleValue(List[I])) / double(S->PriceCents);
		const TxResult Res = W.SellAsset(S->Id + "#" + Plate, Factor, GameTimeS);
		if (Res == TxResult::Ok) List.erase(List.begin() + std::ptrdiff_t(I));
		return Res;
	}
	return TxResult::NotOwned;
}

TxResult Garage::Repair(Wallet& W, const std::string& Plate, double GameTimeS)
{
	OwnedVehicle* V = Find(Plate);
	if (!V) return TxResult::NotOwned;
	const VehicleSpec* S = FindVehicle(V->VehicleId);
	if (!S) return TxResult::NotOwned;
	VehicleDamage D;
	D.Restore(V->DamageZones, V->EngineDamage);
	const Cents Cost = D.Effects(*S).RepairCostCents;
	if (Cost == 0) return TxResult::Ok;
	const TxResult Res = W.Spend(Cost, TxCategory::Vehicle, "reparatie " + S->Name + " " + Plate, GameTimeS);
	if (Res != TxResult::Ok) return Res;
	for (double& Z : V->DamageZones) Z = 0.0;
	V->EngineDamage = 0.0;
	return TxResult::Ok;
}

TxResult Garage::Recover(Wallet& W, const std::string& Plate, double GameTimeS)
{
	OwnedVehicle* V = Find(Plate);
	if (!V) return TxResult::NotOwned;
	if (!V->bImpounded) return TxResult::InvalidAmount;
	const TxResult Res = W.Spend(25000, TxCategory::Fine, "wegsleep- en stallingskosten " + Plate, GameTimeS);
	if (Res == TxResult::Ok) V->bImpounded = false;
	return Res;
}

// ---------------------------------------------------------------------------------
PropertyMarket PropertyMarket::Build(const DistrictPlan& Plan, const CityDirectory& Dir)
{
	PropertyMarket M;
	std::map<int32_t, const Poi*> HomeOf;
	for (const Poi& P : Dir.Pois())
		if (P.Kind == PoiKind::Home) HomeOf[P.LotIndex] = &P;
	auto PricePerM2 = [](Zone Z) -> double
	{
		switch (Z)
		{
		case Zone::LuxuryResidential: return 9200.0;
		case Zone::Marina: return 8500.0;
		case Zone::Beach: return 7800.0;
		case Zone::HistoricCore: return 6200.0;
		case Zone::Business: return 5600.0;
		case Zone::Retail: return 4800.0;
		case Zone::Residential: return 3900.0;
		default: return 4500.0;
		}
	};
	auto RoundPrice = [](double Vc) { return Cents(std::lround(Vc / 1000.0)) * 1000 * 100; };
	for (const auto& Entry : HomeOf)
	{
		const int32_t LotIdx = Entry.first;
		const Poi* P = Entry.second;
		const Lot& L = Plan.Lots[size_t(LotIdx)];
		const double Area = L.Footprint.Area();
		const double Ppm = PricePerM2(L.LotZone);
		auto Add = [&](const std::string& Id, const std::string& Title, int32_t Floor, double UnitArea, double Premium)
		{
			PropertyListing Li;
			Li.Id = Id;
			Li.LotIndex = LotIdx;
			Li.Title = Title;
			Li.Address = P->Address();
			Li.Floor = Floor;
			Li.AreaM2 = std::round(UnitArea);
			Li.Bedrooms = int32_t(Clamp(std::floor(UnitArea / 28.0), 1.0, 5.0));
			Li.Price = RoundPrice(Li.AreaM2 * Ppm * Premium);
			Li.MonthlyCharges = Cents(double(Li.Price) * 0.0012 / 100.0) * 100;
			Li.Entrance = P->Entrance;
			Li.LotZone = L.LotZone;
			M.List.push_back(Li);
		};
		if (L.Use == BuildingUse::Apartments)
		{
			const int32_t Floors = (std::max)(1, L.Floors);
			const int32_t PerFloor = int32_t(Clamp(std::floor(Area / 95.0), 2.0, 8.0));
			const double UnitArea = Area * 0.78 / PerFloor;
			std::set<int32_t> Chosen;
			const int32_t Top = (std::max)(0, Floors - 1);
			for (int32_t F : {1, Floors / 3, (2 * Floors) / 3, Top}) Chosen.insert(Floors > 1 ? (std::max)(1, (std::min)(F, Top)) : 0);
			for (int32_t F : Chosen)
			{
				const char Letter = char('A' + (LotIdx + F) % PerFloor);
				const std::string Unit = std::to_string(F) + Letter;
				const double Premium = (1.0 + 0.012 * F) * (F == Top && Floors > 3 ? 1.1 : 1.0);
				Add("property." + std::to_string(LotIdx) + "_" + Unit, "Appartement " + Unit, F, UnitArea, Premium);
			}
		}
		else if (L.Use == BuildingUse::Townhouse)
			Add("property." + std::to_string(LotIdx), "Herenhuis", 0, Area * (std::max)(1, L.Floors) * 0.85, 1.05);
		else
			Add("property." + std::to_string(LotIdx), "Villa", 0, Area * (std::max)(1, L.Floors) * 0.8, 1.25);
	}
	return M;
}

const PropertyListing* PropertyMarket::Find(const std::string& Id) const
{
	for (const PropertyListing& L : List)
		if (L.Id == Id) return &L;
	return nullptr;
}

std::vector<const PropertyListing*> PropertyMarket::Affordable(Cents Budget) const
{
	std::vector<const PropertyListing*> Out;
	for (const PropertyListing& L : List)
		if (L.Price <= Budget) Out.push_back(&L);
	std::sort(Out.begin(), Out.end(), [](const PropertyListing* A, const PropertyListing* B) { return A->Price != B->Price ? A->Price < B->Price : A->Id < B->Id; });
	return Out;
}

TxResult PropertyMarket::Buy(Wallet& W, const std::string& Id, double GameTimeS)
{
	const PropertyListing* L = Find(Id);
	if (!L) return TxResult::InvalidAmount;
	const TxResult Res = W.BuyAsset({Id, L->Price}, TxCategory::Property, GameTimeS);
	if (Res == TxResult::Ok && Home.empty()) Home = Id;
	return Res;
}

TxResult PropertyMarket::Sell(Wallet& W, const std::string& Id, double GameTimeS)
{
	const TxResult Res = W.SellAsset(Id, 0.92, GameTimeS);
	if (Res == TxResult::Ok && Home == Id) Home.clear();
	return Res;
}

bool PropertyMarket::SetHome(const Wallet& W, const std::string& Id)
{
	if (!W.Owns(Id) || !Find(Id)) return false;
	Home = Id;
	return true;
}

// ---------------------------------------------------------------------------------
uint32_t MissionSystem::Offer(Mission M)
{
	M.Id = NextId++;
	M.State = MissionState::Offered;
	M.Current = 0;
	M.ElapsedS = 0.0;
	M.DwellTimer = 0.0;
	M.DamageTaken = 0.0;
	List.push_back(std::move(M));
	return List.back().Id;
}

bool MissionSystem::Accept(uint32_t Id, const PlayerSnapshot& P)
{
	if (ActiveIndex >= 0) return false;
	for (size_t I = 0; I < List.size(); ++I)
	{
		Mission& M = List[I];
		if (M.Id != Id || M.State != MissionState::Offered) continue;
		if (M.bNeedsVehicle && !P.bInVehicle) return false;
		M.State = MissionState::Active;
		ActiveIndex = int32_t(I);
		LastCondition = P.VehicleCondition;
		return true;
	}
	return false;
}

void MissionSystem::Abandon(uint32_t Id)
{
	if (ActiveIndex >= 0 && List[size_t(ActiveIndex)].Id == Id)
	{
		List[size_t(ActiveIndex)].State = MissionState::Failed;
		List[size_t(ActiveIndex)].FailReason = "Afgebroken";
		ActiveIndex = -1;
	}
}

const Mission* MissionSystem::Active() const
{
	return ActiveIndex >= 0 ? &List[size_t(ActiveIndex)] : nullptr;
}

const Mission* MissionSystem::Find(uint32_t Id) const
{
	for (const Mission& M : List)
		if (M.Id == Id) return &M;
	return nullptr;
}

int32_t MissionSystem::CompletedCount(MissionKind K) const
{
	int32_t N = 0;
	for (const Mission& M : List) N += (M.Kind == K && M.State == MissionState::Completed);
	return N;
}

std::vector<MissionEvent> MissionSystem::Tick(double Dt, const PlayerSnapshot& P, Wallet& W, double GameTimeS)
{
	std::vector<MissionEvent> Ev;
	if (ActiveIndex < 0) return Ev;
	Mission& M = List[size_t(ActiveIndex)];
	M.ElapsedS += Dt;
	if (M.bNeedsVehicle && P.bInVehicle)
	{
		if (P.VehicleCondition < LastCondition) M.DamageTaken += LastCondition - P.VehicleCondition;
		LastCondition = P.VehicleCondition;
	}
	auto Fail = [&](const char* Why)
	{
		M.State = MissionState::Failed;
		M.FailReason = Why;
		Ev.push_back({MissionEvent::Type::Failed, M.Id, std::string("Mislukt: ") + Why, 0});
		ActiveIndex = -1;
	};
	if (P.bArrested) { Fail("gearresteerd"); return Ev; }
	if (M.TimeLimitS > 0.0 && M.ElapsedS > M.TimeLimitS) { Fail("te laat"); return Ev; }
	if (M.bNeedsVehicle && P.bInVehicle && P.VehicleCondition < 0.15) { Fail("voertuig zwaar beschadigd"); return Ev; }
	if (M.Kind == MissionKind::Taxi && M.Current > 1 && P.WantedStars >= 2) { Fail("de klant is geschrokken uitgestapt"); return Ev; }

	const Objective& O = M.Objectives[M.Current];
	const bool bInside = Dist(P.Position, O.Target) <= O.RadiusM;
	bool bDone = false;
	switch (O.Kind)
	{
	case ObjectiveKind::GoTo: bDone = bInside; break;
	case ObjectiveKind::StopAt: bDone = bInside && P.SpeedMs < 1.0; break;
	case ObjectiveKind::Dwell:
		if (bInside && P.SpeedMs < 1.0) M.DwellTimer += Dt;
		else M.DwellTimer = 0.0;
		bDone = M.DwellTimer >= O.DwellS;
		break;
	case ObjectiveKind::LoseWanted: bDone = P.WantedStars == 0; break;
	}
	if (!bDone) return Ev;
	Ev.push_back({MissionEvent::Type::ObjectiveDone, M.Id, O.Text, 0});
	++M.Current;
	M.DwellTimer = 0.0;
	if (M.Current < M.Objectives.size()) return Ev;

	// Pay-out.
	double Pay = double(M.Reward);
	if (M.Kind == MissionKind::Taxi)
	{
		if (M.TimeLimitS > 0.0 && M.ElapsedS < 0.6 * M.TimeLimitS && M.DamageTaken < 0.03) Pay *= 1.15; // tip
		Pay *= 1.0 - (std::min)(0.8, 3.0 * M.DamageTaken);
	}
	if (M.bFragileCargo) Pay *= 1.0 - (std::min)(1.0, 4.0 * M.DamageTaken);
	const Cents Paid = Cents(std::lround(Pay));
	M.State = MissionState::Completed;
	M.Paid = Paid;
	if (Paid > 0)
	{
		const bool bJob = M.Kind == MissionKind::Taxi || M.Kind == MissionKind::Delivery || M.Kind == MissionKind::BusShift;
		W.Earn(Paid, bJob ? TxCategory::Wage : TxCategory::Mission, M.Title, GameTimeS);
	}
	Ev.push_back({MissionEvent::Type::Completed, M.Id, "Voltooid: " + M.Title, Paid});
	ActiveIndex = -1;
	return Ev;
}

Cents TaxiFare(double DistanceM, double EtaS)
{
	const double C = 350.0 + 210.0 * DistanceM / 1000.0 + 40.0 * EtaS / 60.0;
	return Cents(std::lround(C / 10.0)) * 10;
}

namespace
{
const Poi* PickPoi(const CityDirectory& Dir, Rng& R, const Vec2& From, double MinD, double MaxD, bool bHomes, bool bOthers,
	const std::vector<PoiKind>& Only = {})
{
	std::vector<const Poi*> C;
	for (const Poi& P : Dir.Pois())
	{
		const bool bHome = P.Kind == PoiKind::Home;
		if ((bHome && !bHomes) || (!bHome && !bOthers)) continue;
		if (!Only.empty() && std::find(Only.begin(), Only.end(), P.Kind) == Only.end()) continue;
		const double D = Dist(P.Kerb, From);
		if (D >= MinD && D <= MaxD) C.push_back(&P);
	}
	if (C.empty()) return nullptr;
	return C[size_t(R.RangeInt(0, int32_t(C.size()) - 1))];
}

Objective Obj(ObjectiveKind K, const Vec2& T, double Radius, double DwellS, std::string Text)
{
	Objective O;
	O.Kind = K;
	O.Target = T;
	O.RadiusM = Radius;
	O.DwellS = DwellS;
	O.Text = std::move(Text);
	return O;
}
} // namespace

Mission MakeTaxiFare(const CityDirectory& Dir, const RoadNetwork& Net, Rng& R, const Vec2& Near)
{
	Mission M;
	M.Kind = MissionKind::Taxi;
	M.Giver = "Munkbay Taxi Centrale";
	M.Profession = "taxi";
	M.bNeedsVehicle = true;
	for (int32_t Attempt = 0; Attempt < 50; ++Attempt)
	{
		const Poi* From = PickPoi(Dir, R, Near, 0.0, 900.0, true, true);
		if (!From) From = PickPoi(Dir, R, Near, 0.0, 1e9, true, true);
		const Poi* To = From ? PickPoi(Dir, R, From->Kerb, 700.0, 2500.0, true, true) : nullptr;
		if (!From || !To) continue;
		const GpsRoute Ride = Net.PlanRoute(From->Kerb, To->Kerb);
		const GpsRoute Approach = Net.PlanRoute(Near, From->Kerb);
		if (!Ride.bFound || !Approach.bFound) continue;
		const std::string Dest = To->Kind == PoiKind::Home ? To->Address() : To->Name + ", " + To->Address();
		M.Title = "Taxirit naar " + Dest;
		M.Objectives.push_back(Obj(ObjectiveKind::StopAt, From->Kerb, 14.0, 0.0,
			"Haal de klant op: " + (From->Kind == PoiKind::Home ? From->Address() : From->Name + ", " + From->Address())));
		M.Objectives.push_back(Obj(ObjectiveKind::Dwell, From->Kerb, 14.0, 4.0, "Wacht tot de klant is ingestapt"));
		M.Objectives.push_back(Obj(ObjectiveKind::StopAt, To->Kerb, 14.0, 0.0, "Breng de klant naar " + Dest));
		M.Objectives.push_back(Obj(ObjectiveKind::Dwell, To->Kerb, 14.0, 3.0, "De klant betaalt en stapt uit"));
		M.Reward = TaxiFare(Ride.DistanceM, Ride.EtaS);
		M.TimeLimitS = (Approach.EtaS + Ride.EtaS) * 1.8 + 90.0;
		return M;
	}
	return M; // no objectives: caller treats it as "no fare available"
}

Mission MakeDelivery(const CityDirectory& Dir, const RoadNetwork& Net, Rng& R, const Vec2& Near)
{
	Mission M;
	M.Kind = MissionKind::Delivery;
	M.Giver = "SnelKoerier Munkbay";
	M.Profession = "delivery";
	M.bNeedsVehicle = true;
	for (int32_t Attempt = 0; Attempt < 50; ++Attempt)
	{
		const Poi* Shop = PickPoi(Dir, R, Near, 0.0, 1000.0, false, true, {PoiKind::Supermarket, PoiKind::Electronics, PoiKind::Restaurant});
		if (!Shop) Shop = PickPoi(Dir, R, Near, 0.0, 1e9, false, true, {PoiKind::Supermarket, PoiKind::Electronics, PoiKind::Restaurant});
		const Poi* Home = Shop ? PickPoi(Dir, R, Shop->Kerb, 500.0, 2000.0, true, false) : nullptr;
		if (!Shop || !Home) continue;
		const GpsRoute A = Net.PlanRoute(Near, Shop->Kerb), B = Net.PlanRoute(Shop->Kerb, Home->Kerb);
		if (!A.bFound || !B.bFound) continue;
		M.bFragileCargo = Shop->Kind == PoiKind::Electronics;
		M.Title = std::string(M.bFragileCargo ? "Breekbaar pakket" : "Bezorging") + " naar " + Home->Address();
		M.Objectives.push_back(Obj(ObjectiveKind::StopAt, Shop->Kerb, 14.0, 0.0, "Haal de bestelling op bij " + Shop->Name));
		M.Objectives.push_back(Obj(ObjectiveKind::Dwell, Shop->Kerb, 14.0, 5.0, "Inladen"));
		M.Objectives.push_back(Obj(ObjectiveKind::StopAt, Home->Kerb, 14.0, 0.0, "Lever af bij " + Home->Address()));
		M.Objectives.push_back(Obj(ObjectiveKind::Dwell, Home->Kerb, 14.0, 5.0, "Afleveren"));
		M.Reward = Cents(std::lround((600.0 + 160.0 * B.DistanceM / 1000.0) * (M.bFragileCargo ? 1.3 : 1.0) / 10.0)) * 10;
		M.TimeLimitS = (A.EtaS + B.EtaS) * 1.8 + 120.0;
		return M;
	}
	return M;
}

Mission MakeBusShift(const CityDirectory& Dir, const RoadNetwork& Net, Rng& R, int32_t Stops)
{
	Mission M;
	M.Kind = MissionKind::BusShift;
	M.Giver = "Greenline Dienstleiding";
	M.Profession = "bus_driver";
	M.bNeedsVehicle = true;
	const auto Stations = Dir.OfKind(PoiKind::Station);
	if (Stations.empty() || Stops < 2) return M;
	Vec2 At = Stations[0]->Kerb;
	std::set<int32_t> UsedPois;
	double Eta = 0.0;
	std::vector<std::pair<const Poi*, double>> Seq;
	for (int32_t K = 0; K < Stops; ++K)
	{
		const Poi* Next = nullptr;
		GpsRoute Leg;
		for (int32_t Attempt = 0; Attempt < 40 && !Next; ++Attempt)
		{
			const Poi* C = PickPoi(Dir, R, At, 300.0, 700.0, false, true);
			if (!C || UsedPois.count(C->Id)) continue;
			Leg = Net.PlanRoute(At, C->Kerb);
			if (Leg.bFound) Next = C;
		}
		if (!Next) break;
		UsedPois.insert(Next->Id);
		Eta += Leg.EtaS;
		Seq.push_back({Next, Leg.EtaS});
		At = Next->Kerb;
	}
	if (int32_t(Seq.size()) < Stops) return Mission{};
	M.Title = "Busdienst lijn " + std::to_string(10 + R.RangeInt(0, 39)) + " (" + std::to_string(Stops) + " haltes)";
	M.Objectives.push_back(Obj(ObjectiveKind::Dwell, Stations[0]->Kerb, 18.0, 8.0, "Vertrek vanaf Munkbay Centraal"));
	for (size_t I = 0; I < Seq.size(); ++I)
		M.Objectives.push_back(Obj(ObjectiveKind::Dwell, Seq[I].first->Kerb, 15.0, 8.0,
			"Halte " + Seq[I].first->Street + " (" + std::to_string(I + 1) + "/" + std::to_string(Seq.size()) + ")"));
	const double ShiftS = Eta * 1.2 + 8.0 * double(Stops + 1);
	M.Reward = Cents(std::lround(double(HourlyWage("bus_driver")) * ShiftS * kDefaultTimeScale / 3600.0 / 10.0)) * 10 + 300 * Stops;
	M.TimeLimitS = Eta * 1.6 + 8.0 * double(Stops + 1) + 120.0;
	return M;
}

std::vector<Mission> StoryMissions(const CityDirectory& Dir)
{
	std::vector<Mission> Out;
	const auto Station = Dir.OfKind(PoiKind::Station);
	if (Station.empty()) return Out;
	const Vec2 S = Station[0]->Entrance;
	{
		Mission M;
		M.Kind = MissionKind::Story;
		M.Title = "Welkom in Munkbay";
		M.Giver = "Mira (Gemeente Munkbay)";
		M.Objectives.push_back(Obj(ObjectiveKind::GoTo, S, 15.0, 0.0, "Loop naar de grote hal van Munkbay Centraal"));
		if (const Poi* E = Dir.Nearest(PoiKind::Electronics, S))
			M.Objectives.push_back(Obj(ObjectiveKind::GoTo, E->Entrance, 8.0, 0.0, "Koop een telefoon bij " + E->Name + ", " + E->Address()));
		M.Reward = 15000;
		Out.push_back(M);
	}
	if (const Poi* D = Dir.Nearest(PoiKind::Dealership, S))
	{
		Mission M;
		M.Kind = MissionKind::Story;
		M.Title = "Een eigen auto";
		M.Giver = "Zenvo Munkbay";
		M.Objectives.push_back(Obj(ObjectiveKind::GoTo, D->Entrance, 8.0, 0.0, "Bezoek de showroom: " + D->Address()));
		M.Reward = 5000;
		Out.push_back(M);
	}
	const Poi* Fuel = Dir.Nearest(PoiKind::FuelStation, S);
	const Poi* Police = Dir.Nearest(PoiKind::Police, S);
	if (Fuel && Police)
	{
		Mission M;
		M.Kind = MissionKind::Story;
		M.Title = "Rijles in de stad";
		M.Giver = "Rijschool Kustlijn";
		M.bNeedsVehicle = true;
		M.Objectives.push_back(Obj(ObjectiveKind::StopAt, Fuel->Kerb, 12.0, 0.0, "Tank bij " + Fuel->Name));
		M.Objectives.push_back(Obj(ObjectiveKind::StopAt, Police->Kerb, 12.0, 0.0, "Meld je bij het " + Police->Name));
		M.Objectives.push_back(Obj(ObjectiveKind::LoseWanted, Police->Kerb, 0.0, 0.0, "Rijd zonder overtredingen"));
		M.Reward = 25000;
		M.TimeLimitS = 900.0;
		Out.push_back(M);
	}
	return Out;
}

// ---------------------------------------------------------------------------------
const char* OffenceNameNl(Offence O)
{
	switch (O)
	{
	case Offence::Speeding: return "snelheidsovertreding";
	case Offence::RedLight: return "door rood rijden";
	case Offence::HitVehicle: return "aanrijding";
	case Offence::HitPedestrian: return "aanrijding met een voetganger";
	case Offence::VehicleTheft: return "voertuigdiefstal";
	case Offence::HitPolice: return "aanval op de politie";
	case Offence::Evading: return "vluchten voor de politie";
	}
	return "?";
}

void WantedSystem::SetHeat(double H)
{
	HeatValue = Clamp(H, 0.0, 5.99);
	StarCount = int32_t(std::floor(HeatValue));
}

void WantedSystem::Clear()
{
	SetHeat(0.0);
	Unseen = 0.0;
}

void WantedSystem::Report(Offence O, const Vec2& Where, bool bPoliceWitness, double GameTimeS, double OverLimitKmh)
{
	const int32_t Before = StarCount;
	double Add = 0.0;
	switch (O)
	{
	case Offence::Speeding:
		if (bPoliceWitness && OverLimitKmh > 0.0)
		{
			const Cents Amount = 5000 + Cents(std::lround(OverLimitKmh)) * 600;
			char Buf[96];
			std::snprintf(Buf, sizeof(Buf), "Snelheidsovertreding: %.0f km/h te snel", OverLimitKmh);
			Fines.push_back({O, Amount, GameTimeS, Buf});
			if (OverLimitKmh > 40.0) Add = 1.0; // reckless driving in front of the police
		}
		break;
	case Offence::RedLight:
		if (bPoliceWitness) Fines.push_back({O, 14000, GameTimeS, "Door rood licht gereden"});
		break;
	case Offence::HitVehicle: Add = bPoliceWitness ? 1.0 : 0.25; break;
	case Offence::HitPedestrian: Add = bPoliceWitness ? 2.0 : 1.2; break;
	case Offence::VehicleTheft: Add = bPoliceWitness ? 2.0 : 0.5; break;
	case Offence::HitPolice: Add = 3.0; break;
	case Offence::Evading: Add = 1.0; break;
	}
	if (Add <= 0.0) return;
	SetHeat(HeatValue + Add);
	if (StarCount > 0 && (bPoliceWitness || StarCount > Before))
	{
		Known = Where;
		Unseen = 0.0;
	}
}

void WantedSystem::Tick(double Dt, const Vec2& PlayerPos, bool bSeen)
{
	if (StarCount == 0)
	{
		SetHeat(HeatValue - 0.02 * Dt); // minor incidents are forgotten
		return;
	}
	if (bSeen)
	{
		Unseen = 0.0;
		Known = PlayerPos;
		return;
	}
	Unseen += Dt;
	if (Unseen >= CooldownS()) Clear();
}

// ---------------------------------------------------------------------------------
PoliceDispatch::PoliceDispatch(const RoadNetwork& InNet, const CityDirectory& Dir, uint64_t Seed)
	: Roads(InNet), Directory(Dir), R(Seed)
{
	const auto Stations = Directory.OfKind(PoiKind::Police);
	const Vec2 Home = Stations.empty() ? Vec2{} : Stations[0]->Kerb;
	Spawn(Home, true);
	Spawn(Home, true);
}

void PoliceDispatch::Spawn(const Vec2& AwayFrom, bool bPatrol)
{
	const auto& E = Roads.Edges();
	int32_t Pick = -1;
	for (int32_t Attempt = 0; Attempt < 200 && Pick < 0; ++Attempt)
	{
		const int32_t C = R.RangeInt(0, int32_t(E.size()) - 1);
		const Vec2 Mid{(E[size_t(C)].A.X + E[size_t(C)].B.X) * 0.5, (E[size_t(C)].A.Y + E[size_t(C)].B.Y) * 0.5};
		const double D = Dist(Mid, AwayFrom);
		if (E[size_t(C)].LengthM < 10.0) continue;
		if (bPatrol ? D > 150.0 : (D > 250.0 && D < 650.0)) Pick = C;
	}
	if (Pick < 0) Pick = R.RangeInt(0, int32_t(E.size()) - 1);
	PoliceUnit U;
	U.Id = NextId++;
	U.Edge = Pick;
	U.S = 0.0;
	U.V = E[size_t(Pick)].SpeedLimitMs * (bPatrol ? 0.6 : 1.0);
	U.State = bPatrol ? PoliceState::Patrol : PoliceState::Respond;
	U.Path = {Pick};
	U.Pos = Roads.LanePoint(Pick, 0, 0.0);
	UnitList.push_back(U);
}

void PoliceDispatch::Retarget(PoliceUnit& U, const Vec2& Goal)
{
	const int32_t G = Roads.NearestEdge(Goal);
	std::vector<int32_t> P = G >= 0 ? Roads.Route(U.Edge, G) : std::vector<int32_t>{};
	if (P.empty() || P.front() != U.Edge) P = {U.Edge};
	U.Path = std::move(P);
	U.PathPos = 0;
}

bool PoliceDispatch::CanSee(const Vec2& From, int32_t FromEdge, const Vec2& Target) const
{
	const double D = Dist(From, Target);
	if (D < 45.0) return true;
	if (D > 200.0 || FromEdge < 0) return false;
	const int32_t Te = Roads.NearestEdge(Target);
	if (Te < 0) return false;
	const NetEdge& A = Roads.Edges()[size_t(FromEdge)];
	if (A.Street < 0 || Roads.Edges()[size_t(Te)].Street != A.Street) return false;
	// Along the same straight street: lateral offset from its centre line.
	const double Lat = std::fabs(A.Dir.X * (Target.Y - A.A.Y) - A.Dir.Y * (Target.X - A.A.X));
	return Lat < 14.0;
}

PursuitOutcome PoliceDispatch::Tick(double Dt, WantedSystem& Wanted, const Vec2& PlayerPos, double PlayerSpeedMs, Wallet& W,
	double GameTimeS)
{
	PursuitOutcome Out;
	const auto& E = Roads.Edges();
	bool bAnySees = false;
	for (PoliceUnit& U : UnitList)
	{
		U.bSeesPlayer = CanSee(U.Pos, U.Edge, PlayerPos);
		bAnySees |= U.bSeesPlayer;
	}
	const int32_t StarsBefore = Wanted.Stars();
	Wanted.Tick(Dt, PlayerPos, bAnySees && StarsBefore > 0);
	const int32_t Stars = Wanted.Stars();

	// Fleet size follows the wanted level.
	const int32_t Want = DesiredUnits(Stars);
	if (int32_t(UnitList.size()) < Want) Spawn(PlayerPos, Stars == 0);
	else if (int32_t(UnitList.size()) > Want && Stars == 0)
	{
		for (size_t I = UnitList.size(); I-- > 0 && int32_t(UnitList.size()) > Want;)
			if (!UnitList[I].bSeesPlayer && Dist(UnitList[I].Pos, PlayerPos) > 300.0) UnitList.erase(UnitList.begin() + std::ptrdiff_t(I));
	}

	double PlayerS = 0.0;
	const int32_t PlayerEdge = Roads.NearestEdge(PlayerPos, &PlayerS);
	for (PoliceUnit& U : UnitList)
	{
		PoliceState NewState;
		if (Stars == 0) NewState = PoliceState::Patrol;
		else if (U.bSeesPlayer) NewState = PoliceState::Pursue;
		else NewState = (U.State == PoliceState::Pursue || U.State == PoliceState::Search) ? PoliceState::Search : PoliceState::Respond;
		if (NewState != U.State) U.RetargetS = 0.0;
		U.State = NewState;
		U.RetargetS -= Dt;
		const bool bArrived = U.PathPos + 1 >= U.Path.size() && U.S >= E[size_t(U.Edge)].LengthM - 0.5;
		if (U.RetargetS <= 0.0 || bArrived)
		{
			Vec2 Goal;
			switch (U.State)
			{
			case PoliceState::Pursue:
				Goal = PlayerPos;
				U.RetargetS = 1.0;
				break;
			case PoliceState::Respond:
				Goal = Wanted.LastKnown();
				U.RetargetS = 6.0;
				break;
			case PoliceState::Search:
			{
				const double A = R.Range(0.0, kTwoPi), Rr = R.Range(0.0, Wanted.SearchRadiusM());
				Goal = {Wanted.LastKnown().X + std::cos(A) * Rr, Wanted.LastKnown().Y + std::sin(A) * Rr};
				U.RetargetS = 8.0;
				break;
			}
			default:
			{
				const NetEdge& Re = E[size_t(R.RangeInt(0, int32_t(E.size()) - 1))];
				Goal = Re.A;
				U.RetargetS = 60.0;
			}
			}
			Retarget(U, Goal);
		}
		// Speed: patrol below the limit, emergencies well above it.
		const NetEdge& Ed = E[size_t(U.Edge)];
		double Factor = 0.8;
		if (U.State == PoliceState::Respond) Factor = 1.5;
		else if (U.State == PoliceState::Search) Factor = 1.2;
		else if (U.State == PoliceState::Pursue) Factor = 1.9;
		double Target = (std::min)(36.0, Ed.SpeedLimitMs * Factor);
		if (U.State == PoliceState::Pursue && U.Edge == PlayerEdge)
		{
			const double Gap = PlayerS - U.S;
			if (Gap > 0.0 && Gap < 40.0) Target = (std::max)(PlayerSpeedMs, (Gap - 5.0) * 0.8);
		}
		const bool bLastEdge = U.PathPos + 1 >= U.Path.size();
		if (bLastEdge) Target = (std::min)(Target, (std::max)(0.0, (Ed.LengthM - U.S) * 0.7));
		U.V = Target > U.V ? (std::min)(Target, U.V + 5.0 * Dt) : (std::max)(Target, U.V - 8.0 * Dt);
		U.S += U.V * Dt;
		while (U.S >= E[size_t(U.Edge)].LengthM)
		{
			if (U.PathPos + 1 < U.Path.size())
			{
				U.S -= E[size_t(U.Edge)].LengthM;
				++U.PathPos;
				U.Edge = U.Path[U.PathPos];
			}
			else
			{
				U.S = E[size_t(U.Edge)].LengthM;
				U.V = 0.0;
				break;
			}
		}
		U.Pos = Roads.LanePoint(U.Edge, 0, Clamp(U.S, 0.0, E[size_t(U.Edge)].LengthM));
	}

	// Arrest: a unit right next to a player who has stopped.
	bool bClose = false;
	for (const PoliceUnit& U : UnitList) bClose |= Dist(U.Pos, PlayerPos) < 9.0;
	if (Stars > 0 && bClose && PlayerSpeedMs < 1.5) BustTimer += Dt;
	else BustTimer = (std::max)(0.0, BustTimer - Dt);
	if (BustTimer >= 2.5)
	{
		const Cents Fine = (std::min)(Cents(40000) * Stars, W.GetBalance());
		if (Fine > 0) W.Spend(Fine, TxCategory::Fine, "Boete na arrestatie", GameTimeS);
		Out.bBusted = true;
		Out.Fine = Fine;
		const Poi* Station = Directory.Nearest(PoiKind::Police, PlayerPos);
		Out.ReleasedAt = Station ? Station->Entrance : PlayerPos;
		Wanted.Clear();
		BustTimer = 0.0;
		for (PoliceUnit& U : UnitList)
		{
			U.State = PoliceState::Patrol;
			U.RetargetS = 0.0;
		}
	}
	else if (PrevStars > 0 && Wanted.Stars() == 0)
		Out.bEscaped = true;
	PrevStars = Wanted.Stars();
	return Out;
}

// ---------------------------------------------------------------------------------
const char* PhoneAppNameNl(PhoneApp A)
{
	static const char* const Names[] = {"Kaart", "Navigatie", "Bank", "Berichten", "Banen", "Autodealer", "Woningen", "Weer", "OV", "Camera",
		"Instellingen"};
	static_assert(sizeof(Names) / sizeof(Names[0]) == size_t(PhoneApp::Count), "names");
	return size_t(A) < size_t(PhoneApp::Count) ? Names[size_t(A)] : "?";
}

void Phone::Receive(PhoneMessage M)
{
	Messages.push_back(std::move(M));
}

int32_t Phone::Unread() const
{
	int32_t N = 0;
	for (const PhoneMessage& M : Messages) N += !M.bRead;
	return N;
}

void Phone::MarkAllRead()
{
	for (PhoneMessage& M : Messages) M.bRead = true;
}

std::vector<std::string> Phone::BankLines(const Wallet& W, size_t MaxLines)
{
	std::vector<std::string> Out;
	Out.push_back("Saldo: " + FormatVc(W.GetBalance()));
	const auto& L = W.GetLedger();
	for (size_t I = L.size(); I-- > 0 && Out.size() <= MaxLines;)
	{
		const Transaction& T = L[I];
		Out.push_back(FormatGameTime(T.GameTimeS) + "  " + (T.Amount > 0 ? "+" : "") + FormatVc(T.Amount) + "  " + T.Memo);
	}
	return Out;
}

void Phone::DeliverFines(std::vector<Fine>& Fines, Wallet& W)
{
	std::vector<Fine> Unpaid;
	for (const Fine& F : Fines)
	{
		PhoneMessage M;
		M.From = "Politie Munkbay";
		M.GameTimeS = F.GameTimeS;
		if (W.Spend(F.Amount, TxCategory::Fine, F.Text, F.GameTimeS) == TxResult::Ok)
			M.Text = "Boete betaald: " + F.Text + " (" + FormatVc(F.Amount) + ")";
		else
		{
			M.Text = "Boete open: " + F.Text + " (" + FormatVc(F.Amount) + "), onvoldoende saldo";
			Unpaid.push_back(F);
		}
		Receive(M);
	}
	Fines = std::move(Unpaid);
}

void Phone::Tick(double GameDt, bool bScreenOn)
{
	const double HoursPerCharge = bScreenOn ? 8.0 : 30.0;
	Battery = Clamp01(Battery - GameDt / (HoursPerCharge * 3600.0));
}

// ---------------------------------------------------------------------------------
WorldMap WorldMap::Build(const DistrictPlan& Plan, const RoadNetwork& Net, const CityDirectory& Dir)
{
	(void)Dir;
	WorldMap M;
	M.NetPtr = &Net;
	M.World = {0.0, 0.0, Plan.Spec.SizeXM, Plan.Spec.SizeYM};
	// One label per street, at the middle of its length, rotated along the street.
	const auto& E = Net.Edges();
	for (int32_t S = 0; S < int32_t(Net.StreetNames().size()); ++S)
	{
		std::vector<int32_t> Parts;
		double Total = 0.0;
		for (int32_t I = 0; I < int32_t(E.size()); ++I)
			if (E[size_t(I)].Street == S && (E[size_t(I)].Reverse < 0 || I < E[size_t(I)].Reverse))
			{
				Parts.push_back(I);
				Total += E[size_t(I)].LengthM;
			}
		if (Parts.empty()) continue;
		const Vec2 D0 = E[size_t(Parts[0])].Dir;
		std::sort(Parts.begin(), Parts.end(), [&](int32_t A, int32_t B)
			{
				const Vec2& Pa = E[size_t(A)].A;
				const Vec2& Pb = E[size_t(B)].A;
				return Pa.X * D0.X + Pa.Y * D0.Y < Pb.X * D0.X + Pb.Y * D0.Y;
			});
		double Acc = 0.0;
		MapLabel L;
		L.Text = Net.StreetNames()[size_t(S)];
		for (int32_t P : Parts)
		{
			const NetEdge& Ed = E[size_t(P)];
			if (Acc + Ed.LengthM >= Total * 0.5)
			{
				const double T = (Total * 0.5 - Acc) / (std::max)(Ed.LengthM, 1e-6);
				L.Pos = {Lerp(Ed.A.X, Ed.B.X, T), Lerp(Ed.A.Y, Ed.B.Y, T)};
				double Ang = RadToDeg(std::atan2(Ed.Dir.Y, Ed.Dir.X));
				if (Ang > 90.0) Ang -= 180.0;
				if (Ang <= -90.0) Ang += 180.0;
				L.AngleDeg = Ang;
				L.Priority = Ed.Class == RoadClass::Street ? 2 : (Ed.Class == RoadClass::Avenue ? 1 : 0);
				break;
			}
			Acc += Ed.LengthM;
		}
		M.Streets.push_back(L);
	}
	// Zone labels at the centroid of the zone's blocks.
	for (int32_t Z = 0; Z < int32_t(Zone::Count); ++Z)
	{
		double X = 0.0, Y = 0.0, W = 0.0;
		for (const Block& B : Plan.Blocks)
			if (int32_t(B.BlockZone) == Z)
			{
				const double A = B.Bounds.Area();
				X += B.Bounds.Center().X * A;
				Y += B.Bounds.Center().Y * A;
				W += A;
			}
		if (W <= 0.0) continue;
		MapLabel L;
		L.Text = ZoneName(Zone(Z));
		L.Pos = {X / W, Y / W};
		M.Zones.push_back(L);
	}
	return M;
}

Vec2 WorldMap::ToMap(const Vec2& P) const
{
	return {(P.X - World.MinX) / World.Width(), (World.MaxY - P.Y) / World.Height()};
}

Vec2 WorldMap::ToWorld(const Vec2& M) const
{
	return {World.MinX + M.X * World.Width(), World.MaxY - M.Y * World.Height()};
}

GpsRoute WorldMap::SetWaypoint(const Vec2& From, const Vec2& To)
{
	Current = NetPtr ? NetPtr->PlanRoute(From, To) : GpsRoute{};
	return Current;
}
} // namespace genesis
