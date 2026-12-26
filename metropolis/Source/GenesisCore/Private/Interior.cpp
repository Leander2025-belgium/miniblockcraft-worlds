#include "Genesis/Interior.h"

#include <cstdio>
#include <map>

namespace genesis
{
const char* RoomKindName(RoomKind K)
{
	static const char* const N[] = {"Lobby", "Corridor", "CoreLobby", "Stairwell", "LiftShaft", "HotelRoom", "Bathroom", "Hall",
		"Living", "Bedroom", "Kitchen", "OpenOffice", "MeetingRoom", "Dining", "CommercialKitchen", "Shop", "Storage", "Garage"};
	return size_t(K) < sizeof(N) / sizeof(N[0]) ? N[size_t(K)] : "?";
}

const char* FurnitureKindName(FurnitureKind K)
{
	static const char* const N[] = {"Bed", "Nightstand", "Wardrobe", "Sofa", "CoffeeTable", "DiningSet", "DeskSet", "Shelf",
		"KitchenCounter", "Fridge", "Toilet", "Sink", "Shower", "ReceptionDesk", "Plant", "FloorLamp", "TvUnit", "BarCounter",
		"RestaurantTable", "DisplayShelf", "Checkout", "MeetingTable", "Bench", "ParkingBay", "Pillar"};
	return size_t(K) < sizeof(N) / sizeof(N[0]) ? N[size_t(K)] : "?";
}

const FloorInterior* InteriorPlan::FindLevel(int32_t Level) const
{
	for (const FloorInterior& F : Floors)
		if (F.Level == Level) return &F;
	return nullptr;
}

namespace
{
constexpr double kWall = 0.15;      // partition thickness
constexpr double kCoreWall = 0.25;  // stair/lift walls
constexpr double kDoor = 1.1;
constexpr double kWideDoor = 1.8;
constexpr double kBasementH = 3.2;
constexpr double kStairWidth = 2.6; // two 1.2 m flights + 0.2 m central wall
constexpr double kFlight = 1.2;
constexpr double kLanding = 1.2;
constexpr double kTread = 0.28;
constexpr double kCoreLobby = 2.2;
constexpr double kCoreWidth = 5.8;

// ---------------------------------------------------------------------------------------------
// Local frame: u along the long axis of the floor plate, v across it.
// ---------------------------------------------------------------------------------------------
struct Frame
{
	Rect Inner;
	bool bSwap = false; // u runs along plan Y
	double L = 0.0, S = 0.0;

	Vec2 ToPlan(double U, double V) const
	{
		return bSwap ? Vec2{Inner.MinX + V, Inner.MinY + U} : Vec2{Inner.MinX + U, Inner.MinY + V};
	}
	Vec2 ToUV(const Vec2& P) const
	{
		return bSwap ? Vec2{P.Y - Inner.MinY, P.X - Inner.MinX} : Vec2{P.X - Inner.MinX, P.Y - Inner.MinY};
	}
	Rect ToPlan(const Rect& R) const
	{
		const Vec2 A = ToPlan(R.MinX, R.MinY), B = ToPlan(R.MaxX, R.MaxY);
		return {(std::min)(A.X, B.X), (std::min)(A.Y, B.Y), (std::max)(A.X, B.X), (std::max)(A.Y, B.Y)};
	}
	double AngleToPlan(double Deg) const { return bSwap ? WrapDegrees(90.0 - Deg) : WrapDegrees(Deg); }
};

// Work-in-progress floor in UV space.
struct UVRoom
{
	RoomKind Kind;
	Rect R;
	int32_t Parent;
	std::string Label;
};
struct UVDoor
{
	bool bAlongU; // wall runs along u at v = Fixed
	double Fixed, Center, Width;
	bool bAuto;
};
struct UVSpan // opening without wall (and without door)
{
	bool bAlongU;
	double Fixed, From, To;
};
struct UVItem
{
	FurnitureKind Kind;
	Rect R;
	double H, FacingDeg;
	int32_t Room;
	bool bBlocking;
};

struct FloorBuild
{
	int32_t Level = 0;
	std::vector<UVRoom> Rooms;
	std::vector<UVDoor> Doors;
	std::vector<UVSpan> Open;
	std::vector<UVItem> Items;
	std::vector<WallSegment> ExtraWalls; // UV: basement perimeter
	int32_t Add(RoomKind K, const Rect& R, int32_t Parent = -1, const std::string& Label = "")
	{
		Rooms.push_back({K, R, Parent, Label});
		return int32_t(Rooms.size()) - 1;
	}
	int32_t RoomAt(double U, double V) const
	{
		for (int32_t I = int32_t(Rooms.size()) - 1; I >= 0; --I)
		{
			const Rect& R = Rooms[size_t(I)].R;
			if (U > R.MinX && U < R.MaxX && V > R.MinY && V < R.MaxY) return I;
		}
		return -1;
	}
};

// ---------------------------------------------------------------------------------------------
// Walkability raster (shared by furniture placement and validation)
// ---------------------------------------------------------------------------------------------
struct Grid
{
	double X0 = 0.0, Y0 = 0.0, Cell = 0.1;
	int32_t W = 0, H = 0;
	std::vector<uint8_t> Blocked;
	void Init(const Rect& R, double InCell)
	{
		Cell = InCell;
		X0 = R.MinX;
		Y0 = R.MinY;
		W = (std::max)(1, int32_t(std::ceil(R.Width() / Cell)));
		H = (std::max)(1, int32_t(std::ceil(R.Height() / Cell)));
		Blocked.assign(size_t(W) * size_t(H), 0);
	}
	size_t Idx(int32_t X, int32_t Y) const { return size_t(Y) * size_t(W) + size_t(X); }
	// Conservative: every cell the rectangle touches.
	void Fill(const Rect& R, uint8_t V)
	{
		const int32_t A = (std::max)(0, int32_t(std::floor((R.MinX - X0) / Cell)));
		const int32_t B = (std::min)(W - 1, int32_t(std::ceil((R.MaxX - X0) / Cell)) - 1);
		const int32_t C = (std::max)(0, int32_t(std::floor((R.MinY - Y0) / Cell)));
		const int32_t D = (std::min)(H - 1, int32_t(std::ceil((R.MaxY - Y0) / Cell)) - 1);
		for (int32_t Y = C; Y <= D; ++Y)
			for (int32_t X = A; X <= B; ++X) Blocked[Idx(X, Y)] = V;
	}
	// Cells whose centre lies inside (used to open the free area of rooms).
	void FillCentres(const Rect& R, uint8_t V)
	{
		const int32_t A = (std::max)(0, int32_t(std::ceil((R.MinX - X0) / Cell - 0.5)));
		const int32_t B = (std::min)(W - 1, int32_t(std::floor((R.MaxX - X0) / Cell - 0.5)));
		const int32_t C = (std::max)(0, int32_t(std::ceil((R.MinY - Y0) / Cell - 0.5)));
		const int32_t D = (std::min)(H - 1, int32_t(std::floor((R.MaxY - Y0) / Cell - 0.5)));
		for (int32_t Y = C; Y <= D; ++Y)
			for (int32_t X = A; X <= B; ++X) Blocked[Idx(X, Y)] = V;
	}
	bool CellOf(double Px, double Py, int32_t& X, int32_t& Y) const
	{
		X = int32_t(std::floor((Px - X0) / Cell));
		Y = int32_t(std::floor((Py - Y0) / Cell));
		return X >= 0 && Y >= 0 && X < W && Y < H;
	}
	// Grows blocked cells by Radius (the agent can not get its centre closer than that).
	void Erode(double Radius)
	{
		const int32_t Rc = int32_t(std::ceil(Radius / Cell - 1e-9));
		std::vector<std::pair<int32_t, int32_t>> Disc;
		for (int32_t Dy = -Rc; Dy <= Rc; ++Dy)
			for (int32_t Dx = -Rc; Dx <= Rc; ++Dx)
				if (double(Dx * Dx + Dy * Dy) * Cell * Cell <= Radius * Radius + 1e-12) Disc.push_back({Dx, Dy});
		std::vector<uint8_t> Out = Blocked;
		for (int32_t Y = 0; Y < H; ++Y)
			for (int32_t X = 0; X < W; ++X)
			{
				if (!Blocked[Idx(X, Y)]) continue;
				const bool bEdge = (X > 0 && !Blocked[Idx(X - 1, Y)]) || (X + 1 < W && !Blocked[Idx(X + 1, Y)]) ||
					(Y > 0 && !Blocked[Idx(X, Y - 1)]) || (Y + 1 < H && !Blocked[Idx(X, Y + 1)]);
				if (!bEdge) continue;
				for (const auto& O : Disc)
				{
					const int32_t Nx = X + O.first, Ny = Y + O.second;
					if (Nx >= 0 && Ny >= 0 && Nx < W && Ny < H) Out[Idx(Nx, Ny)] = 1;
				}
			}
		Blocked.swap(Out);
	}
	// 4-connected flood fill from (Sx,Sy); returns reached mask (empty if start blocked).
	std::vector<uint8_t> Flood(double Sx, double Sy) const
	{
		std::vector<uint8_t> Seen(Blocked.size(), 0);
		int32_t X = 0, Y = 0;
		if (!CellOf(Sx, Sy, X, Y) || Blocked[Idx(X, Y)]) return {};
		std::vector<int32_t> Stack{int32_t(Idx(X, Y))};
		Seen[Idx(X, Y)] = 1;
		while (!Stack.empty())
		{
			const int32_t I = Stack.back();
			Stack.pop_back();
			const int32_t Cx = I % W, Cy = I / W;
			const int32_t Nx[4] = {Cx - 1, Cx + 1, Cx, Cx};
			const int32_t Ny[4] = {Cy, Cy, Cy - 1, Cy + 1};
			for (int32_t K = 0; K < 4; ++K)
			{
				if (Nx[K] < 0 || Ny[K] < 0 || Nx[K] >= W || Ny[K] >= H) continue;
				const size_t J = Idx(Nx[K], Ny[K]);
				if (Seen[J] || Blocked[J]) continue;
				Seen[J] = 1;
				Stack.push_back(int32_t(J));
			}
		}
		return Seen;
	}
	// Is any cell within Radius of (Px,Py) reached?
	bool ReachedNear(const std::vector<uint8_t>& Seen, double Px, double Py, double Radius) const
	{
		if (Seen.empty()) return false;
		const int32_t Rc = int32_t(std::ceil(Radius / Cell));
		int32_t X = 0, Y = 0;
		CellOf(Px, Py, X, Y);
		for (int32_t Dy = -Rc; Dy <= Rc; ++Dy)
			for (int32_t Dx = -Rc; Dx <= Rc; ++Dx)
			{
				const int32_t Nx = X + Dx, Ny = Y + Dy;
				if (Nx < 0 || Ny < 0 || Nx >= W || Ny >= H) continue;
				if (Seen[Idx(Nx, Ny)]) return true;
			}
		return false;
	}
};

Rect Expand(const Rect& R, double D) { return {R.MinX - D, R.MinY - D, R.MaxX + D, R.MaxY + D}; }

// Door clearance zone inside a room: width of the door + margin, 1.2 m deep.
Rect DoorZone(const UVDoor& D, const Rect& Room)
{
	const double Half = D.Width * 0.5 + 0.2;
	if (D.bAlongU)
	{
		const bool bBelow = std::fabs(Room.MaxY - D.Fixed) < 1e-6; // room lies below the wall
		return bBelow ? Rect{D.Center - Half, D.Fixed - 1.3, D.Center + Half, D.Fixed}
					  : Rect{D.Center - Half, D.Fixed, D.Center + Half, D.Fixed + 1.3};
	}
	const bool bLeft = std::fabs(Room.MaxX - D.Fixed) < 1e-6;
	return bLeft ? Rect{D.Fixed - 1.3, D.Center - Half, D.Fixed, D.Center + Half}
				 : Rect{D.Fixed, D.Center - Half, D.Fixed + 1.3, D.Center + Half};
}

bool DoorTouchesRoom(const UVDoor& D, const Rect& R)
{
	if (D.bAlongU)
		return (std::fabs(R.MinY - D.Fixed) < 1e-6 || std::fabs(R.MaxY - D.Fixed) < 1e-6) && D.Center > R.MinX && D.Center < R.MaxX;
	return (std::fabs(R.MinX - D.Fixed) < 1e-6 || std::fabs(R.MaxX - D.Fixed) < 1e-6) && D.Center > R.MinY && D.Center < R.MaxY;
}

bool SpanTouchesRoom(const UVSpan& S, const Rect& R)
{
	if (S.bAlongU)
		return (std::fabs(R.MinY - S.Fixed) < 1e-6 || std::fabs(R.MaxY - S.Fixed) < 1e-6) && S.To > R.MinX && S.From < R.MaxX;
	return (std::fabs(R.MinX - S.Fixed) < 1e-6 || std::fabs(R.MaxX - S.Fixed) < 1e-6) && S.To > R.MinY && S.From < R.MaxY;
}

// Point just inside the room in front of a door / span.
Vec2 EntryPoint(bool bAlongU, double Fixed, double Center, const Rect& R)
{
	if (bAlongU) return {Center, std::fabs(R.MaxY - Fixed) < 1e-6 ? Fixed - 0.6 : Fixed + 0.6};
	return {std::fabs(R.MaxX - Fixed) < 1e-6 ? Fixed - 0.6 : Fixed + 0.6, Center};
}

struct FurnitureType
{
	double W, D, H;
	bool bBlocking;
};
FurnitureType TypeOf(FurnitureKind K)
{
	switch (K)
	{
	case FurnitureKind::Bed: return {1.6, 2.1, 0.6, true};
	case FurnitureKind::Nightstand: return {0.5, 0.45, 0.55, true};
	case FurnitureKind::Wardrobe: return {1.2, 0.62, 2.1, true};
	case FurnitureKind::Sofa: return {2.2, 0.95, 0.85, true};
	case FurnitureKind::CoffeeTable: return {1.1, 0.6, 0.45, true};
	case FurnitureKind::DiningSet: return {1.8, 1.6, 0.9, true};
	case FurnitureKind::DeskSet: return {1.6, 1.4, 1.0, true};
	case FurnitureKind::Shelf: return {1.0, 0.4, 2.0, true};
	case FurnitureKind::KitchenCounter: return {2.4, 0.65, 0.92, true};
	case FurnitureKind::Fridge: return {0.7, 0.7, 1.9, true};
	case FurnitureKind::Toilet: return {0.42, 0.7, 0.8, true};
	case FurnitureKind::Sink: return {0.6, 0.48, 0.9, true};
	case FurnitureKind::Shower: return {0.9, 0.9, 2.1, true};
	case FurnitureKind::ReceptionDesk: return {3.2, 0.9, 1.1, true};
	case FurnitureKind::Plant: return {0.5, 0.5, 1.4, true};
	case FurnitureKind::FloorLamp: return {0.4, 0.4, 1.7, true};
	case FurnitureKind::TvUnit: return {1.6, 0.45, 1.2, true};
	case FurnitureKind::BarCounter: return {4.0, 0.8, 1.1, true};
	case FurnitureKind::RestaurantTable: return {1.7, 1.7, 0.9, true};
	case FurnitureKind::DisplayShelf: return {2.0, 0.55, 1.8, true};
	case FurnitureKind::Checkout: return {1.8, 0.8, 1.0, true};
	case FurnitureKind::MeetingTable: return {3.6, 2.4, 0.9, true};
	case FurnitureKind::Bench: return {1.8, 0.5, 0.45, true};
	case FurnitureKind::ParkingBay: return {2.5, 5.0, 0.01, false};
	case FurnitureKind::Pillar: return {0.6, 0.6, 3.0, true};
	default: return {0.5, 0.5, 1.0, true};
	}
}

enum class Place : uint8_t { Wall, Centre };

class FurnishRoom
{
public:
	FurnishRoom(FloorBuild& InF, int32_t InRoom, double InRadius) : F(InF), RoomIndex(InRoom), Radius(InRadius)
	{
		Room = F.Rooms[size_t(RoomIndex)].R;
		Free = Expand(Room, -(kWall * 0.5 + 0.05));
		for (size_t I = 0; I < F.Rooms.size(); ++I)
			if (F.Rooms[I].Parent == RoomIndex) Obstacles.push_back(Expand(F.Rooms[I].R, kWall * 0.5 + 0.05));
		for (const UVDoor& D : F.Doors)
			if (DoorTouchesRoom(D, Room))
			{
				Obstacles.push_back(DoorZone(D, Room));
				Entries.push_back(EntryPoint(D.bAlongU, D.Fixed, D.Center, Room));
			}
		for (const UVSpan& S : F.Open)
			if (SpanTouchesRoom(S, Room))
			{
				const double C = ((std::max)(S.From, S.bAlongU ? Room.MinX : Room.MinY) + (std::min)(S.To, S.bAlongU ? Room.MaxX : Room.MaxY)) * 0.5;
				const Vec2 E = EntryPoint(S.bAlongU, S.Fixed, C, Room);
				Entries.push_back(E);
				Obstacles.push_back(Expand(Rect{E.X, E.Y, E.X, E.Y}, 0.8));
			}
		// Keep a margin around windows-free zones is not needed: shell windows sit above sills.
	}

	// Tries to place Count items; returns how many were placed.
	int32_t Try(FurnitureKind K, Place How, int32_t Count = 1)
	{
		const FurnitureType T = TypeOf(K);
		int32_t Placed = 0;
		for (int32_t N = 0; N < Count; ++N)
		{
			bool bOk = false;
			std::vector<std::pair<Rect, double>> Cands = How == Place::Wall ? WallCandidates(T) : CentreCandidates(T);
			for (const auto& C : Cands)
			{
				if (!Fits(C.first)) continue;
				UVItem It{K, C.first, T.H, C.second, RoomIndex, T.bBlocking};
				if (T.bBlocking && !StillWalkable(It)) continue;
				Items.push_back(It);
				F.Items.push_back(It);
				bOk = true;
				break;
			}
			if (!bOk) break;
			++Placed;
		}
		return Placed;
	}

	// Regular rows of identical items (restaurants, offices, shops, garages) with guaranteed aisles.
	int32_t Rows(FurnitureKind K, double Aisle, double Gap)
	{
		const FurnitureType T = TypeOf(K);
		const Rect A = Expand(Free, -1.3);
		if (A.Width() < T.W || A.Height() < T.D) return 0;
		int32_t Placed = 0;
		const bool bRowsAlongU = A.Width() >= A.Height();
		const double RowPitch = (bRowsAlongU ? T.D : T.W) + Aisle;
		const double ColPitch = (bRowsAlongU ? T.W : T.D) + Gap;
		const double Span = bRowsAlongU ? A.Height() : A.Width();
		const double Run = bRowsAlongU ? A.Width() : A.Height();
		const int32_t NRows = (std::max)(0, int32_t((Span + Aisle) / RowPitch));
		const int32_t NCols = (std::max)(0, int32_t((Run + Gap) / ColPitch));
		std::vector<int32_t> PerRow;
		for (int32_t R = 0; R < NRows; ++R)
		{
			PerRow.push_back(0);
			for (int32_t C = 0; C < NCols; ++C)
			{
				Rect Fp;
				if (bRowsAlongU)
					Fp = {A.MinX + C * ColPitch, A.MinY + R * RowPitch, A.MinX + C * ColPitch + T.W, A.MinY + R * RowPitch + T.D};
				else
					Fp = {A.MinX + R * RowPitch, A.MinY + C * ColPitch, A.MinX + R * RowPitch + T.D, A.MinY + C * ColPitch + T.W};
				if (!Fits(Fp)) continue;
				UVItem It{K, Fp, T.H, bRowsAlongU ? 90.0 : 0.0, RoomIndex, T.bBlocking};
				Items.push_back(It);
				F.Items.push_back(It);
				++Placed;
				++PerRow.back();
			}
		}
		// One check for the whole arrangement; drop rows from the far end until nothing is blocked.
		while (Placed > 0 && T.bBlocking && !PerRow.empty() && !StillWalkable({}))
		{
			const size_t N = size_t(PerRow.back());
			PerRow.pop_back();
			Items.resize(Items.size() - N);
			F.Items.resize(F.Items.size() - N);
			Placed -= int32_t(N);
		}
		return Placed;
	}

private:
	bool Fits(const Rect& R) const
	{
		if (!Free.Contains(R)) return false;
		for (const Rect& O : Obstacles)
			if (O.Overlaps(R)) return false;
		for (const UVItem& I : Items)
			if (Expand(I.R, 0.05).Overlaps(R)) return false;
		return true;
	}

	std::vector<std::pair<Rect, double>> WallCandidates(const FurnitureType& T) const
	{
		std::vector<std::pair<Rect, double>> Out;
		const double Step = 0.25;
		// Sides: v-min (faces +v, 90), v-max (270), u-min (0), u-max (180). Longest walls first.
		for (int32_t Side = 0; Side < 4; ++Side)
		{
			const bool bAlong = Side < 2; // item runs along u
			const double Lo = bAlong ? Free.MinX : Free.MinY, Hi = bAlong ? Free.MaxX : Free.MaxY;
			const double Len = Hi - Lo - T.W;
			if (Len < 0.0) continue;
			const int32_t Steps = int32_t(Len / Step);
			for (int32_t K = 0; K <= Steps; ++K)
			{
				// From the middle of the wall outwards.
				const int32_t Off = (K + 1) / 2 * ((K % 2) ? 1 : -1);
				const double Pos = Lo + Len * 0.5 + Off * Step;
				if (Pos < Lo - 1e-9 || Pos > Lo + Len + 1e-9) continue;
				Rect R;
				double Facing = 0.0;
				switch (Side)
				{
				case 0: R = {Pos, Free.MinY, Pos + T.W, Free.MinY + T.D}; Facing = 90.0; break;
				case 1: R = {Pos, Free.MaxY - T.D, Pos + T.W, Free.MaxY}; Facing = 270.0; break;
				case 2: R = {Free.MinX, Pos, Free.MinX + T.D, Pos + T.W}; Facing = 0.0; break;
				default: R = {Free.MaxX - T.D, Pos, Free.MaxX, Pos + T.W}; Facing = 180.0; break;
				}
				Out.push_back({R, Facing});
			}
		}
		return Out;
	}

	std::vector<std::pair<Rect, double>> CentreCandidates(const FurnitureType& T) const
	{
		std::vector<std::pair<Rect, double>> Out;
		const Vec2 C = Free.Center();
		std::vector<std::pair<double, Vec2>> Pts;
		for (double Y = Free.MinY; Y <= Free.MaxY; Y += 0.25)
			for (double X = Free.MinX; X <= Free.MaxX; X += 0.25)
				Pts.push_back({(X - C.X) * (X - C.X) + (Y - C.Y) * (Y - C.Y), {X, Y}});
		std::sort(Pts.begin(), Pts.end(), [](const auto& A, const auto& B) { return A.first < B.first; });
		for (const auto& P : Pts)
		{
			Out.push_back({{P.second.X - T.W * 0.5, P.second.Y - T.D * 0.5, P.second.X + T.W * 0.5, P.second.Y + T.D * 0.5}, 90.0});
			Out.push_back({{P.second.X - T.D * 0.5, P.second.Y - T.W * 0.5, P.second.X + T.D * 0.5, P.second.Y + T.W * 0.5}, 0.0});
		}
		return Out;
	}

	// All entries connected and every blocking item's front reachable, with Extra tentatively placed.
	bool StillWalkable(const UVItem& Extra) const
	{
		if (Entries.empty()) return true;
		Grid G;
		G.Init(Room, 0.1);
		G.Fill(Room, 1);
		G.FillCentres(Expand(Room, -kWall * 0.5), 0);
		for (size_t I = 0; I < F.Rooms.size(); ++I)
			if (F.Rooms[I].Parent == RoomIndex) G.Fill(Expand(F.Rooms[I].R, kWall * 0.5), 1);
		auto Block = [&G](const UVItem& It) {
			if (It.bBlocking) G.Fill(It.R, 1);
		};
		for (const UVItem& It : Items) Block(It);
		const bool bHasExtra = Extra.R.Area() > 0.0;
		if (bHasExtra) Block(Extra);
		G.Erode(Radius + 0.06); // stricter than the final 5 cm validation
		// Entries sit 0.6 m inside the doorway; tolerate the erosion at the door frame.
		const std::vector<uint8_t> Seen = G.Flood(Entries[0].X, Entries[0].Y);
		if (Seen.empty()) return false;
		for (const Vec2& E : Entries)
			if (!G.ReachedNear(Seen, E.X, E.Y, 0.15)) return false;
		auto FrontOk = [&](const UVItem& It) {
			if (!It.bBlocking) return true;
			const double A = DegToRad(It.FacingDeg);
			const Vec2 C = It.R.Center();
			const double Half = (std::fabs(std::cos(A)) > 0.5 ? It.R.Width() : It.R.Height()) * 0.5;
			const Vec2 P{C.X + std::cos(A) * (Half + Radius + 0.15), C.Y + std::sin(A) * (Half + Radius + 0.15)};
			return G.ReachedNear(Seen, P.X, P.Y, 0.35);
		};
		for (const UVItem& It : Items)
			if (!FrontOk(It)) return false;
		return !bHasExtra || FrontOk(Extra);
	}

	FloorBuild& F;
	int32_t RoomIndex;
	double Radius;
	Rect Room, Free;
	std::vector<Rect> Obstacles;
	std::vector<Vec2> Entries;
	std::vector<UVItem> Items;
};

void FurnishByKind(FloorBuild& F, int32_t RoomIndex, double Radius, BuildingUse Use)
{
	FurnishRoom R(F, RoomIndex, Radius);
	switch (F.Rooms[size_t(RoomIndex)].Kind)
	{
	case RoomKind::HotelRoom:
	case RoomKind::Bedroom:
		R.Try(FurnitureKind::Bed, Place::Wall);
		R.Try(FurnitureKind::Nightstand, Place::Wall, 2);
		R.Try(FurnitureKind::Wardrobe, Place::Wall);
		if (F.Rooms[size_t(RoomIndex)].Kind == RoomKind::HotelRoom)
		{
			R.Try(FurnitureKind::DeskSet, Place::Wall);
			R.Try(FurnitureKind::TvUnit, Place::Wall);
		}
		R.Try(FurnitureKind::FloorLamp, Place::Wall);
		break;
	case RoomKind::Bathroom:
		R.Try(FurnitureKind::Shower, Place::Wall);
		R.Try(FurnitureKind::Toilet, Place::Wall);
		R.Try(FurnitureKind::Sink, Place::Wall);
		break;
	case RoomKind::Living:
		R.Try(FurnitureKind::Sofa, Place::Wall);
		R.Try(FurnitureKind::TvUnit, Place::Wall);
		R.Try(FurnitureKind::CoffeeTable, Place::Centre);
		R.Try(FurnitureKind::DiningSet, Place::Centre);
		R.Try(FurnitureKind::Shelf, Place::Wall);
		R.Try(FurnitureKind::Plant, Place::Wall);
		R.Try(FurnitureKind::FloorLamp, Place::Wall);
		break;
	case RoomKind::Kitchen:
		R.Try(FurnitureKind::KitchenCounter, Place::Wall);
		R.Try(FurnitureKind::Fridge, Place::Wall);
		R.Try(FurnitureKind::DiningSet, Place::Centre);
		break;
	case RoomKind::Hall:
		R.Try(FurnitureKind::Plant, Place::Wall);
		break;
	case RoomKind::Lobby:
		if (Use == BuildingUse::Hotel || Use == BuildingUse::OfficeTower || Use == BuildingUse::Hospital || Use == BuildingUse::Police)
			R.Try(FurnitureKind::ReceptionDesk, Place::Wall);
		R.Try(FurnitureKind::Sofa, Place::Wall, 2);
		R.Try(FurnitureKind::Plant, Place::Wall, 4);
		R.Try(FurnitureKind::Bench, Place::Wall, 2);
		break;
	case RoomKind::OpenOffice:
		R.Try(FurnitureKind::Shelf, Place::Wall, 2);
		R.Try(FurnitureKind::Plant, Place::Wall, 2);
		R.Rows(FurnitureKind::DeskSet, 1.4, 0.3);
		break;
	case RoomKind::MeetingRoom:
		R.Try(FurnitureKind::TvUnit, Place::Wall);
		R.Try(FurnitureKind::MeetingTable, Place::Centre);
		R.Try(FurnitureKind::Plant, Place::Wall);
		break;
	case RoomKind::Dining:
		R.Try(FurnitureKind::BarCounter, Place::Wall);
		R.Rows(FurnitureKind::RestaurantTable, 1.3, 0.8);
		break;
	case RoomKind::CommercialKitchen:
		R.Try(FurnitureKind::KitchenCounter, Place::Wall, 6);
		R.Try(FurnitureKind::Fridge, Place::Wall, 2);
		break;
	case RoomKind::Shop:
		R.Try(FurnitureKind::Checkout, Place::Wall);
		R.Try(FurnitureKind::DisplayShelf, Place::Wall, 8);
		R.Rows(FurnitureKind::DisplayShelf, 1.6, 0.6);
		break;
	case RoomKind::Storage:
		R.Try(FurnitureKind::Shelf, Place::Wall, 6);
		break;
	case RoomKind::Garage:
		R.Rows(FurnitureKind::ParkingBay, 6.5, 0.0);
		break;
	default: break;
	}
}

// ---------------------------------------------------------------------------------------------
// Programmes
// ---------------------------------------------------------------------------------------------
enum class UnitKind : uint8_t { HotelRoom, Bedroom, Apartment, Office, Meeting, Shop, Dining, Kitchen, Storage };

struct Side
{
	double V0, V1;     // band
	double Vc;         // edge that touches the corridor
	bool bCorrAbove;   // corridor at V1 (true) or V0 (false)
};

std::string UnitLabel(UnitKind K, int32_t Level, int32_t N)
{
	char Buf[48];
	switch (K)
	{
	case UnitKind::HotelRoom: std::snprintf(Buf, sizeof(Buf), "Kamer %d%02d", Level, N); break;
	case UnitKind::Apartment: std::snprintf(Buf, sizeof(Buf), "Appartement %d%c", Level, char('A' + (N % 26))); break;
	case UnitKind::Shop: std::snprintf(Buf, sizeof(Buf), "Winkelunit %d.%d", Level, N); break;
	case UnitKind::Office: std::snprintf(Buf, sizeof(Buf), "Kantoor %d.%d", Level, N); break;
	default: std::snprintf(Buf, sizeof(Buf), "Ruimte %d.%d", Level, N); break;
	}
	return Buf;
}

double UnitWidth(UnitKind K)
{
	switch (K)
	{
	case UnitKind::HotelRoom: return 4.2;
	case UnitKind::Bedroom: return 4.0;
	case UnitKind::Apartment: return 9.0;
	case UnitKind::Office: return 14.0;
	case UnitKind::Meeting: return 6.0;
	case UnitKind::Shop: return 9.0;
	case UnitKind::Dining: return 16.0;
	case UnitKind::Kitchen: return 8.0;
	default: return 7.0;
	}
}

// Builds one unit (rooms + doors) inside [U0,U1] x side band, door to the corridor at Vc.
void BuildUnit(FloorBuild& F, UnitKind K, double U0, double U1, const Side& S, int32_t Number)
{
	const double W = U1 - U0, Depth = S.V1 - S.V0;
	// Helpers in "depth from corridor" terms: d = 0 at the corridor, d = Depth at the facade.
	auto Band = [&](double D0, double D1) {
		return S.bCorrAbove ? Rect{U0, S.V1 - D1, U1, S.V1 - D0} : Rect{U0, S.V0 + D0, U1, S.V0 + D1};
	};
	auto Sub = [&](double A0, double A1, double D0, double D1) {
		const Rect B = Band(D0, D1);
		return Rect{A0, B.MinY, A1, B.MaxY};
	};
	auto CorridorDoor = [&](double Uc, double Wd, bool bAuto) { F.Doors.push_back({true, S.Vc, Uc, Wd, bAuto}); };
	auto DepthLine = [&](double D) { return S.bCorrAbove ? S.V1 - D : S.V0 + D; };
	const std::string Label = UnitLabel(K, F.Level, Number);

	switch (K)
	{
	case UnitKind::HotelRoom:
	case UnitKind::Bedroom:
	{
		const int32_t Main = F.Add(K == UnitKind::HotelRoom ? RoomKind::HotelRoom : RoomKind::Bedroom, Band(0, Depth), -1, Label);
		const double Bw = (std::min)(2.2, W - 1.7);
		if (Bw >= 1.6 && Depth >= 5.0)
		{
			const Rect Bath = Sub(U0, U0 + Bw, 0.0, 2.4);
			F.Add(RoomKind::Bathroom, Bath, Main, Label + " badkamer");
			CorridorDoor(U0 + Bw + (W - Bw) * 0.5, kDoor, false);
			F.Doors.push_back({false, U0 + Bw, (Bath.MinY + Bath.MaxY) * 0.5, kDoor, false});
		}
		else
			CorridorDoor(U0 + W * 0.5, kDoor, false);
		break;
	}
	case UnitKind::Apartment:
	{
		if (Depth < 7.0 || W < 7.0)
		{
			const int32_t Main = F.Add(RoomKind::Living, Band(0, Depth), -1, Label);
			const double Bw = (std::min)(2.2, W - 1.7);
			if (Bw >= 1.6)
			{
				const Rect Bath = Sub(U0, U0 + Bw, 0.0, 2.4);
				F.Add(RoomKind::Bathroom, Bath, Main, Label + " badkamer");
				F.Doors.push_back({false, U0 + Bw, (Bath.MinY + Bath.MaxY) * 0.5, kDoor, false});
				CorridorDoor(U0 + Bw + (W - Bw) * 0.5, kDoor, false);
			}
			else
				CorridorDoor(U0 + W * 0.5, kDoor, false);
			break;
		}
		const double D1 = (std::min)(4.2, Depth * 0.45);
		const double A = U0 + W * 0.36, B = U0 + W * 0.62;
		F.Add(RoomKind::Kitchen, Sub(U0, A, 0.0, D1), -1, Label + " keuken");
		const int32_t Hall = F.Add(RoomKind::Hall, Sub(A, B, 0.0, D1), -1, Label + " hal");
		const Rect Bath = Sub(B, U1, 0.0, D1);
		F.Add(RoomKind::Bathroom, Bath, -1, Label + " badkamer");
		F.Add(RoomKind::Living, Sub(U0, B, D1, Depth), -1, Label + " woonkamer");
		F.Add(RoomKind::Bedroom, Sub(B, U1, D1, Depth), -1, Label + " slaapkamer");
		(void)Hall;
		CorridorDoor((A + B) * 0.5, kDoor, false);
		const double Line = DepthLine(D1);
		F.Doors.push_back({true, Line, (A + B) * 0.5, kDoor, false});             // hall -> living
		F.Doors.push_back({true, Line, U0 + (A - U0) * 0.5, kDoor, false});       // kitchen -> living
		F.Doors.push_back({false, B, (Bath.MinY + Bath.MaxY) * 0.5, kDoor, false}); // hall -> bathroom
		const Rect Bed = Sub(B, U1, D1, Depth);
		F.Doors.push_back({false, B, (Bed.MinY + Bed.MaxY) * 0.5, kDoor, false}); // living -> bedroom
		break;
	}
	case UnitKind::Office:
	case UnitKind::Meeting:
		F.Add(K == UnitKind::Office ? RoomKind::OpenOffice : RoomKind::MeetingRoom, Band(0, Depth), -1, Label);
		CorridorDoor(U0 + W * 0.5, K == UnitKind::Office ? kWideDoor : kDoor, K == UnitKind::Office);
		break;
	case UnitKind::Shop:
	{
		const int32_t Main = F.Add(RoomKind::Shop, Band(0, Depth), -1, Label);
		if (W >= 6.0 && Depth >= 6.0)
		{
			const Rect Store = Sub(U0, U0 + 2.6, 0.0, 2.6);
			F.Add(RoomKind::Storage, Store, Main, Label + " magazijn");
			F.Doors.push_back({false, U0 + 2.6, (Store.MinY + Store.MaxY) * 0.5, kDoor, false});
			CorridorDoor(U0 + 2.6 + (W - 2.6) * 0.5, kWideDoor, true);
		}
		else
			CorridorDoor(U0 + W * 0.5, kWideDoor, true);
		break;
	}
	case UnitKind::Dining:
		F.Add(RoomKind::Dining, Band(0, Depth), -1, Label);
		CorridorDoor(U0 + W * 0.5, kWideDoor, true);
		break;
	case UnitKind::Kitchen:
		F.Add(RoomKind::CommercialKitchen, Band(0, Depth), -1, Label);
		CorridorDoor(U0 + W * 0.5, kDoor, false);
		break;
	default:
		F.Add(RoomKind::Storage, Band(0, Depth), -1, Label);
		CorridorDoor(U0 + W * 0.5, kDoor, false);
		break;
	}
}

// Splits free intervals of a side into units of the programme's kinds.
void FillSide(FloorBuild& F, const Side& S, std::vector<std::pair<double, double>> Free, const std::vector<UnitKind>& Pattern,
	int32_t& Counter)
{
	size_t P = 0;
	for (const auto& Iv : Free)
	{
		double U = Iv.first;
		const double End = Iv.second;
		while (End - U > 2.5)
		{
			const UnitKind K = Pattern[P % Pattern.size()];
			double W = UnitWidth(K);
			const double Rest = End - U;
			if (Rest < W * 1.6) W = Rest; // absorb the remainder
			BuildUnit(F, K, U, U + W, S, ++Counter);
			U += W;
			++P;
		}
		if (End - U >= 1.6 && End - U <= 2.5)
		{
			// Too small for a unit: a storage closet opening onto the corridor (narrower gaps stay
			// technical space: walled off, not a room).
			F.Add(RoomKind::Storage, Rect{U, S.V0, End, S.V1}, -1, "Berging");
			F.Doors.push_back({true, S.Vc, (U + End) * 0.5, (std::min)(kDoor, End - U - 0.4), false});
		}
	}
}

std::vector<std::pair<double, double>> Subtract(double A, double B, const std::vector<std::pair<double, double>>& Cuts)
{
	std::vector<std::pair<double, double>> Out{{A, B}};
	for (const auto& C : Cuts)
	{
		std::vector<std::pair<double, double>> Next;
		for (const auto& I : Out)
		{
			if (C.second <= I.first || C.first >= I.second)
			{
				Next.push_back(I);
				continue;
			}
			if (C.first > I.first) Next.push_back({I.first, C.first});
			if (C.second < I.second) Next.push_back({C.second, I.second});
		}
		Out.swap(Next);
	}
	return Out;
}

struct Programme
{
	std::vector<UnitKind> SideA, SideB, Band;
	double CorridorW = 1.8;
	double MaxDepth = 12.0;
};

Programme ProgrammeFor(BuildingUse Use, int32_t Level)
{
	Programme P;
	const bool bGround = Level == 0;
	switch (Use)
	{
	case BuildingUse::Hotel:
		P.MaxDepth = 9.0;
		if (bGround) { P.SideA = {UnitKind::Dining}; P.SideB = {UnitKind::Kitchen, UnitKind::Shop, UnitKind::Storage}; }
		else { P.SideA = {UnitKind::HotelRoom}; P.SideB = {UnitKind::HotelRoom}; }
		P.Band = {UnitKind::Storage, UnitKind::Meeting};
		break;
	case BuildingUse::Apartments:
	case BuildingUse::Townhouse:
		P.SideA = {UnitKind::Apartment};
		P.SideB = {UnitKind::Apartment};
		P.Band = {UnitKind::Storage};
		break;
	case BuildingUse::MixedUse:
		if (bGround) { P.SideA = {UnitKind::Shop}; P.SideB = {UnitKind::Shop, UnitKind::Storage}; }
		else { P.SideA = {UnitKind::Apartment}; P.SideB = {UnitKind::Apartment, UnitKind::Office}; }
		P.Band = {UnitKind::Storage};
		break;
	case BuildingUse::Villa:
		P.CorridorW = 1.5;
		if (bGround) { P.SideA = {UnitKind::Apartment}; P.SideB = {UnitKind::Apartment}; }
		else { P.SideA = {UnitKind::Bedroom}; P.SideB = {UnitKind::Bedroom}; }
		P.Band = {UnitKind::Storage};
		break;
	case BuildingUse::Mall:
		P.CorridorW = 6.0;
		P.MaxDepth = 16.0;
		P.SideA = {UnitKind::Shop};
		P.SideB = {UnitKind::Shop, UnitKind::Shop, UnitKind::Dining};
		P.Band = {UnitKind::Shop, UnitKind::Dining};
		break;
	case BuildingUse::Restaurant:
	case BuildingUse::Cafe:
	case BuildingUse::Nightclub:
	case BuildingUse::Cinema:
	case BuildingUse::MarinaClub:
	case BuildingUse::BeachClub:
	case BuildingUse::ParkPavilion:
		P.CorridorW = 2.0;
		if (bGround) { P.SideA = {UnitKind::Dining}; P.SideB = {UnitKind::Kitchen, UnitKind::Storage}; }
		else { P.SideA = {UnitKind::Dining}; P.SideB = {UnitKind::Office, UnitKind::Storage}; }
		P.Band = {UnitKind::Storage};
		break;
	case BuildingUse::ParkingGarage:
		P.CorridorW = 2.4;
		P.SideA = {UnitKind::Storage};
		P.SideB = {UnitKind::Storage};
		P.Band = {UnitKind::Storage};
		break;
	default: // offices, hospital, police, fire station
		P.CorridorW = 2.2;
		P.MaxDepth = 14.0;
		if (bGround) { P.SideA = {UnitKind::Office}; P.SideB = {UnitKind::Meeting, UnitKind::Storage, UnitKind::Office}; }
		else { P.SideA = {UnitKind::Office}; P.SideB = {UnitKind::Meeting, UnitKind::Office}; }
		P.Band = {UnitKind::Office, UnitKind::Meeting, UnitKind::Storage};
		break;
	}
	return P;
}

enum class Layout : uint8_t { Single, Double, Racetrack };

struct Skeleton
{
	Layout Kind = Layout::Double;
	double Cw = 1.8;
	double StairLen = 0.0, CoreDepth = 0.0;
	Side A, B;                 // A may be unused for Single
	double CorrA0 = 0, CorrA1 = 0, CorrB0 = 0, CorrB1 = 0; // corridor bands (CorrB only for racetrack)
	double Band0 = 0, Band1 = 0;
	Rect CoreSlot;             // UV
	Rect CoreLobby, Stairwell, Lift;
	// Entrance
	int32_t EntranceEdge = 0;  // 0: v=0, 1: u=L, 2: v=S, 3: u=0
	double EntranceU = 0.0, EntranceV = 0.0;
	Rect LobbySlot;
	bool bHasLobbySlot = false;
};

} // namespace

std::string GenerateInterior(const InteriorSpec& Spec, InteriorPlan& Out)
{
	Out = InteriorPlan{};
	Out.Spec = Spec;
	if (Spec.Use == BuildingUse::Station) return "station interiors are built by StationLayout";
	if (Spec.LevelZ.size() < 2) return "need at least one floor";
	for (size_t I = 1; I < Spec.LevelZ.size(); ++I)
		if (Spec.LevelZ[I] - Spec.LevelZ[I - 1] < 2.8) return "floor height below 2.8 m";

	Frame Fr;
	Fr.Inner = Spec.Inner;
	Fr.bSwap = Spec.Inner.Height() > Spec.Inner.Width();
	Fr.L = Fr.bSwap ? Spec.Inner.Height() : Spec.Inner.Width();
	Fr.S = Fr.bSwap ? Spec.Inner.Width() : Spec.Inner.Height();
	const double L = Fr.L, S = Fr.S;

	// Stair geometry: even riser count so both flights start/end at the near end.
	double MaxH = 0.0;
	std::vector<double> Levels;
	for (int32_t B = Spec.BasementLevels; B >= 1; --B) Levels.push_back(-kBasementH * double(B));
	const int32_t AboveFloors = int32_t(Spec.LevelZ.size()) - 1;
	for (int32_t I = 0; I < AboveFloors; ++I) Levels.push_back(Spec.LevelZ[size_t(I)]);
	for (size_t I = 1; I < Levels.size(); ++I) MaxH = (std::max)(MaxH, Levels[I] - Levels[I - 1]);
	int32_t MaxN = int32_t(std::ceil(MaxH / 0.18 - 1e-9));
	if (MaxN % 2) ++MaxN;
	Skeleton K;
	K.StairLen = (MaxN > 0 ? double(MaxN / 2 - 1) * kTread : 0.0) + kLanding;
	K.CoreDepth = kCoreLobby + (std::max)(K.StairLen, 2.4) + 0.2;

	const Programme P0 = ProgrammeFor(Spec.Use, 0);
	K.Cw = P0.CorridorW;
	const double Need = (std::max)(K.CoreDepth, 4.0);
	const double DoubleSide = (S - K.Cw) * 0.5;
	if (L < kCoreWidth + 6.0) return "floor plate too short for a stair/lift core";
	if (DoubleSide >= Need && DoubleSide <= P0.MaxDepth + 0.5)
		K.Kind = Layout::Double;
	else if (DoubleSide > P0.MaxDepth + 0.5 && S - 2.0 * P0.MaxDepth - 2.0 * K.Cw >= Need)
		K.Kind = Layout::Racetrack;
	else if (DoubleSide > P0.MaxDepth + 0.5)
		K.Kind = Layout::Double;
	else if (S - K.Cw >= Need)
		K.Kind = Layout::Single;
	else
		return "floor plate too narrow";

	switch (K.Kind)
	{
	case Layout::Double:
		K.A = {0.0, DoubleSide, DoubleSide, true};
		K.CorrA0 = DoubleSide;
		K.CorrA1 = DoubleSide + K.Cw;
		K.B = {K.CorrA1, S, K.CorrA1, false};
		break;
	case Layout::Single:
		K.CorrA0 = 0.0;
		K.CorrA1 = K.Cw;
		K.B = {K.Cw, S, K.Cw, false};
		break;
	case Layout::Racetrack:
	{
		const double D = P0.MaxDepth;
		K.A = {0.0, D, D, true};
		K.CorrA0 = D;
		K.CorrA1 = D + K.Cw;
		K.Band0 = K.CorrA1;
		K.Band1 = S - D - K.Cw;
		K.CorrB0 = K.Band1;
		K.CorrB1 = S - D;
		K.B = {S - D, S, S - D, false};
		break;
	}
	}

	// Entrance edge in UV.
	{
		const Vec2 E = Fr.ToUV(Spec.Entrance);
		const double Dist[4] = {std::fabs(E.Y), std::fabs(E.X - L), std::fabs(E.Y - S), std::fabs(E.X)};
		int32_t Best = 0;
		for (int32_t I = 1; I < 4; ++I)
			if (Dist[I] < Dist[Best]) Best = I;
		if (Dist[Best] > 0.5) return "entrance not on the shell";
		K.EntranceEdge = Best;
		K.EntranceU = Clamp(E.X, 0.0, L);
		K.EntranceV = Clamp(E.Y, 0.0, S);
	}
	const bool bSingleCorridorEntrance = K.Kind == Layout::Single && K.EntranceEdge == 0;
	if (K.EntranceEdge == 1 || K.EntranceEdge == 3)
	{
		const double Dl = 7.0;
		K.LobbySlot = K.EntranceEdge == 3 ? Rect{0.0, 0.0, Dl, S} : Rect{L - Dl, 0.0, L, S};
		K.bHasLobbySlot = true;
	}
	else if (!bSingleCorridorEntrance)
	{
		const double Wl = Clamp(L * 0.25, 7.0, 14.0);
		double U0 = Clamp(K.EntranceU - Wl * 0.5, 0.0, L - Wl);
		const Side& Sd = K.EntranceEdge == 0 ? K.A : K.B;
		K.LobbySlot = {U0, Sd.V0, U0 + Wl, Sd.V1};
		K.bHasLobbySlot = true;
	}

	// Core: on side B (or in the band for racetracks), as far from the lobby as needed.
	{
		const double CoreV0 = K.Kind == Layout::Racetrack ? K.Band0 : K.B.V0;
		double Uc = L * 0.5;
		auto Clash = [&](double C) {
			const Rect Slot{C - kCoreWidth * 0.5, CoreV0, C + kCoreWidth * 0.5, CoreV0 + K.CoreDepth};
			if (C - kCoreWidth * 0.5 < 0.0 || C + kCoreWidth * 0.5 > L) return true;
			if (K.bHasLobbySlot && Expand(K.LobbySlot, 0.5).Overlaps(Slot)) return true;
			return false;
		};
		if (Clash(Uc))
		{
			bool bFound = false;
			for (double Off = 0.5; Off < L && !bFound; Off += 0.5)
				for (double Sign : {1.0, -1.0})
					if (!Clash(L * 0.5 + Sign * Off))
					{
						Uc = L * 0.5 + Sign * Off;
						bFound = true;
						break;
					}
			if (!bFound) return "no room for the core";
		}
		K.CoreSlot = {Uc - kCoreWidth * 0.5, CoreV0, Uc + kCoreWidth * 0.5, CoreV0 + K.CoreDepth};
		K.CoreLobby = {K.CoreSlot.MinX, CoreV0, K.CoreSlot.MaxX, CoreV0 + kCoreLobby};
		const double SV0 = CoreV0 + kCoreLobby;
		K.Stairwell = {K.CoreSlot.MinX + 0.2, SV0, K.CoreSlot.MinX + 0.2 + kStairWidth, SV0 + K.StairLen};
		K.Lift = {K.Stairwell.MaxX + 0.4, SV0, K.Stairwell.MaxX + 0.4 + 2.3, SV0 + 2.3};
		if (K.Lift.MaxX > K.CoreSlot.MaxX - 0.1) return "core too narrow";
	}

	Out.Core = Fr.ToPlan(K.CoreSlot);
	Out.Stairwell = Fr.ToPlan(K.Stairwell);
	Out.LiftShaft = Fr.ToPlan(K.Lift);
	Out.FloorOpening = Fr.ToPlan(Rect{K.Stairwell.MinX, K.Stairwell.MinY, K.Lift.MaxX, K.Stairwell.MaxY});

	// ------------------------------------------------------------------------------------------
	// Floors
	// ------------------------------------------------------------------------------------------
	for (size_t LI = 0; LI < Levels.size(); ++LI)
	{
		const bool bBasement = Levels[LI] < -1e-6;
		const int32_t Level = bBasement ? -int32_t(std::lround(-Levels[LI] / kBasementH)) : int32_t(LI) - Spec.BasementLevels;
		const double FloorZ = Levels[LI];
		const double NextZ = (LI + 1 < Levels.size()) ? Levels[LI + 1] : Spec.LevelZ.back();
		FloorBuild F;
		F.Level = Level;
		int32_t Counter = 0;
		const Programme Pr = ProgrammeFor(Spec.Use, Level);

		// Core rooms (all levels).
		auto AddCore = [&](int32_t Parent) {
			F.Add(RoomKind::CoreLobby, K.CoreLobby, Parent, "Liftlobby");
			F.Add(RoomKind::Stairwell, K.Stairwell, Parent, "Trappenhuis");
			F.Add(RoomKind::LiftShaft, K.Lift, Parent, "Lift");
			F.Open.push_back({true, K.Stairwell.MinY, K.Stairwell.MinX, K.Stairwell.MaxX});
			F.Doors.push_back({true, K.Lift.MinY, (K.Lift.MinX + K.Lift.MaxX) * 0.5, 1.1, true});
		};

		if (bBasement)
		{
			const int32_t G = F.Add(RoomKind::Garage, Rect{0.0, 0.0, L, S}, -1, "Parkeergarage -" + std::to_string(-Level));
			AddCore(G);
			// The open side of the core lobby faces the garage: it is reached through a door.
			F.Doors.push_back({true, K.CoreLobby.MinY, (K.CoreLobby.MinX + K.CoreLobby.MaxX) * 0.5, kWideDoor, true});
			// Retaining walls (UV, along the inner boundary).
			F.ExtraWalls.push_back({true, 0.0, 0.0, L, 0.3});
			F.ExtraWalls.push_back({true, S, 0.0, L, 0.3});
			F.ExtraWalls.push_back({false, 0.0, 0.0, S, 0.3});
			F.ExtraWalls.push_back({false, L, 0.0, S, 0.3});
		}
		else
		{
			// Corridors.
			const int32_t CorrA = F.Add(RoomKind::Corridor, Rect{0.0, K.CorrA0, L, K.CorrA1}, -1, "Gang");
			(void)CorrA;
			if (K.Kind == Layout::Racetrack)
			{
				F.Add(RoomKind::Corridor, Rect{0.0, K.CorrB0, L, K.CorrB1}, -1, "Gang");
				F.Add(RoomKind::Corridor, Rect{0.0, K.Band0, K.Cw, K.Band1}, -1, "Gang");
				F.Add(RoomKind::Corridor, Rect{L - K.Cw, K.Band0, L, K.Band1}, -1, "Gang");
				F.Open.push_back({true, K.Band0, 0.0, K.Cw});
				F.Open.push_back({true, K.Band1, 0.0, K.Cw});
				F.Open.push_back({true, K.Band0, L - K.Cw, L});
				F.Open.push_back({true, K.Band1, L - K.Cw, L});
			}
			AddCore(-1);
			// Core lobby opens onto the corridor.
			F.Open.push_back({true, K.CoreLobby.MinY, K.CoreLobby.MinX, K.CoreLobby.MaxX});

			// Lobby (ground floor).
			std::vector<std::pair<double, double>> CutsA, CutsB, CutsBand;
			const bool bLobby = Level == 0 && K.bHasLobbySlot;
			if (bLobby)
			{
				const int32_t Lb = F.Add(RoomKind::Lobby, K.LobbySlot, -1, "Lobby");
				(void)Lb;
				if (K.EntranceEdge == 1 || K.EntranceEdge == 3)
				{
					// End lobby spans the whole width; corridors end in it, side units start after it.
					const double Edge = K.EntranceEdge == 3 ? K.LobbySlot.MaxX : K.LobbySlot.MinX;
					F.Open.push_back({false, Edge, K.CorrA0, K.CorrA1});
					if (K.Kind == Layout::Racetrack) F.Open.push_back({false, Edge, K.CorrB0, K.CorrB1});
					// Shorten corridors so they meet the lobby (corridor rects were full length).
					for (UVRoom& R : F.Rooms)
						if (R.Kind == RoomKind::Corridor)
						{
							if (K.EntranceEdge == 3) R.R.MinX = (std::max)(R.R.MinX, Edge);
							else R.R.MaxX = (std::min)(R.R.MaxX, Edge);
						}
					// Racetrack cross corridors on the lobby side are replaced by the lobby itself.
					std::vector<UVRoom> Kept;
					for (const UVRoom& R : F.Rooms)
						if (!(R.Kind == RoomKind::Corridor && R.R.Width() <= 1e-6)) Kept.push_back(R);
					F.Rooms.swap(Kept);
					CutsA.push_back({K.LobbySlot.MinX, K.LobbySlot.MaxX});
					CutsB.push_back({K.LobbySlot.MinX, K.LobbySlot.MaxX});
					CutsBand.push_back({K.LobbySlot.MinX, K.LobbySlot.MaxX});
				}
				else
				{
					const Side& Sd = K.EntranceEdge == 0 ? K.A : K.B;
					F.Open.push_back({true, Sd.Vc, K.LobbySlot.MinX, K.LobbySlot.MaxX});
					(K.EntranceEdge == 0 ? CutsA : CutsB).push_back({K.LobbySlot.MinX, K.LobbySlot.MaxX});
				}
			}
			if (Level == 0)
			{
				// Keep the street entrance clear: furniture planning treats it like a doorway.
				const bool bAlong = K.EntranceEdge == 0 || K.EntranceEdge == 2;
				const double Fixed = K.EntranceEdge == 0 ? 0.0 : K.EntranceEdge == 2 ? S : K.EntranceEdge == 1 ? L : 0.0;
				const double C = bAlong ? K.EntranceU : K.EntranceV;
				F.Open.push_back({bAlong, Fixed, C - 1.2, C + 1.2});
			}
			if (K.Kind != Layout::Racetrack) CutsB.push_back({K.CoreSlot.MinX, K.CoreSlot.MaxX});
			else CutsBand.push_back({K.CoreSlot.MinX, K.CoreSlot.MaxX});

			// Units.
			if (K.Kind != Layout::Single) FillSide(F, K.A, Subtract(0.0, L, CutsA), Pr.SideA, Counter);
			FillSide(F, K.B, Subtract(0.0, L, CutsB), Pr.SideB, Counter);
			if (K.Kind == Layout::Racetrack)
			{
				const Side BandSide{K.Band0, K.Band1, K.Band0, false};
				std::vector<std::pair<double, double>> Cuts = CutsBand;
				Cuts.push_back({0.0, K.Cw});
				Cuts.push_back({L - K.Cw, L});
				FillSide(F, BandSide, Subtract(0.0, L, Cuts), Pr.Band, Counter);
			}

			// Space behind the core: a technical room reached from a neighbouring room, otherwise
			// left as a closed void (walled, not a room).
			const Side& CoreSide = K.Kind == Layout::Racetrack ? Side{K.Band0, K.Band1, K.Band0, false} : K.B;
			const double Behind0 = K.CoreSlot.MaxY;
			if (CoreSide.V1 - Behind0 >= 2.6)
			{
				const double Vm = (Behind0 + CoreSide.V1) * 0.5;
				const int32_t LeftN = F.RoomAt(K.CoreSlot.MinX - 0.3, Vm), RightN = F.RoomAt(K.CoreSlot.MaxX + 0.3, Vm);
				if (LeftN >= 0 || RightN >= 0)
				{
					F.Add(RoomKind::Storage, Rect{K.CoreSlot.MinX, Behind0, K.CoreSlot.MaxX, CoreSide.V1}, -1, "Technische ruimte");
					F.Doors.push_back({false, LeftN >= 0 ? K.CoreSlot.MinX : K.CoreSlot.MaxX, Vm, kDoor, false});
				}
			}
		}

		// Furniture, room by room (parents before children is irrelevant: children are obstacles).
		for (size_t R = 0; R < F.Rooms.size(); ++R) FurnishByKind(F, int32_t(R), Spec.AgentRadiusM, Spec.Use);

		// Convert to plan space.
		FloorInterior FI;
		FI.Level = Level;
		FI.FloorZ = FloorZ;
		FI.CeilingZ = NextZ - (LI + 1 < Levels.size() ? 0.3 : 0.0);
		for (const UVRoom& R : F.Rooms) FI.Rooms.push_back({R.Kind, Fr.ToPlan(R.R), R.Parent, R.Label});
		auto WallToPlan = [&](bool bAlongU, double Fixed, double From, double To, double Th) {
			WallSegment W;
			W.bAlongX = bAlongU != Fr.bSwap;
			const double FixedOff = W.bAlongX ? Spec.Inner.MinY : Spec.Inner.MinX;
			const double RunOff = W.bAlongX ? Spec.Inner.MinX : Spec.Inner.MinY;
			W.Fixed = FixedOff + Fixed;
			W.From = RunOff + From;
			W.To = RunOff + To;
			W.ThicknessM = Th;
			return W;
		};
		for (const UVDoor& D : F.Doors)
		{
			const WallSegment W = WallToPlan(D.bAlongU, D.Fixed, D.Center, D.Center, 0.0);
			DoorPlacement DP;
			DP.bAlongX = W.bAlongX;
			DP.Fixed = W.Fixed;
			DP.Center = W.From;
			DP.WidthM = D.Width;
			DP.HeightM = (std::min)(2.3, FI.CeilingZ - FloorZ - 0.2);
			DP.bAutomatic = D.bAuto;
			const Vec2 Pa = D.bAlongU ? Vec2{D.Center, D.Fixed - 0.3} : Vec2{D.Fixed - 0.3, D.Center};
			const Vec2 Pb = D.bAlongU ? Vec2{D.Center, D.Fixed + 0.3} : Vec2{D.Fixed + 0.3, D.Center};
			DP.RoomA = F.RoomAt(Pa.X, Pa.Y);
			DP.RoomB = F.RoomAt(Pb.X, Pb.Y);
			FI.Doors.push_back(DP);
		}

		// Walls: every room edge not on the shell, merged per line, minus doors and open spans.
		struct Key
		{
			bool bAlongU;
			int64_t Fixed;
			bool operator<(const Key& O) const { return bAlongU != O.bAlongU ? bAlongU < O.bAlongU : Fixed < O.Fixed; }
		};
		std::map<Key, std::vector<std::pair<double, double>>> Lines;
		std::map<Key, double> Thick;
		auto KeyOf = [](bool bU, double Fx) { return Key{bU, int64_t(std::llround(Fx * 1e6))}; };
		auto AddEdge = [&](bool bU, double Fx, double A, double B, double Th) {
			if (B - A < 1e-6) return;
			// Shell (above ground) or retaining walls (basement) already close the outline.
			if ((bU && (Fx < 1e-6 || Fx > S - 1e-6)) || (!bU && (Fx < 1e-6 || Fx > L - 1e-6))) return;
			const Key Ky = KeyOf(bU, Fx);
			Lines[Ky].push_back({A, B});
			Thick[Ky] = (std::max)(Thick[Ky], Th);
		};
		for (const UVRoom& R : F.Rooms)
		{
			const double Th = (R.Kind == RoomKind::Stairwell || R.Kind == RoomKind::LiftShaft) ? kCoreWall : kWall;
			AddEdge(true, R.R.MinY, R.R.MinX, R.R.MaxX, Th);
			AddEdge(true, R.R.MaxY, R.R.MinX, R.R.MaxX, Th);
			AddEdge(false, R.R.MinX, R.R.MinY, R.R.MaxY, Th);
			AddEdge(false, R.R.MaxX, R.R.MinY, R.R.MaxY, Th);
		}
		for (auto& Ln : Lines)
		{
			auto& Iv = Ln.second;
			std::sort(Iv.begin(), Iv.end());
			std::vector<std::pair<double, double>> Merged;
			for (const auto& I : Iv)
			{
				if (!Merged.empty() && I.first <= Merged.back().second + 1e-6) Merged.back().second = (std::max)(Merged.back().second, I.second);
				else Merged.push_back(I);
			}
			std::vector<std::pair<double, double>> Cuts;
			for (const UVDoor& D : F.Doors)
				if (D.bAlongU == Ln.first.bAlongU && KeyOf(D.bAlongU, D.Fixed).Fixed == Ln.first.Fixed)
					Cuts.push_back({D.Center - D.Width * 0.5, D.Center + D.Width * 0.5});
			for (const UVSpan& Sp : F.Open)
				if (Sp.bAlongU == Ln.first.bAlongU && KeyOf(Sp.bAlongU, Sp.Fixed).Fixed == Ln.first.Fixed) Cuts.push_back({Sp.From, Sp.To});
			const double Fixed = double(Ln.first.Fixed) * 1e-6;
			for (const auto& M : Merged)
				for (const auto& Piece : Subtract(M.first, M.second, Cuts))
					if (Piece.second - Piece.first > 0.05)
						FI.Walls.push_back(WallToPlan(Ln.first.bAlongU, Fixed, Piece.first, Piece.second, Thick[Ln.first]));
		}
		for (const WallSegment& W : F.ExtraWalls) FI.Walls.push_back(WallToPlan(W.bAlongX, W.Fixed, W.From, W.To, W.ThicknessM));

		for (const UVItem& It : F.Items)
			FI.Furniture.push_back({It.Kind, Fr.ToPlan(It.R), It.H, Fr.AngleToPlan(It.FacingDeg), It.Room, It.bBlocking});

		// Ceiling lights on a ~3.5 m grid per room (children excluded from parents is not needed:
		// the child's own lights sit inside it and the parent's may fall in it - skip those).
		for (size_t R = 0; R < F.Rooms.size(); ++R)
		{
			const UVRoom& Rm = F.Rooms[R];
			if (Rm.Kind == RoomKind::Stairwell || Rm.Kind == RoomKind::LiftShaft) continue;
			const int32_t Nx = (std::max)(1, int32_t(Rm.R.Width() / 3.5)), Ny = (std::max)(1, int32_t(Rm.R.Height() / 3.5));
			for (int32_t Y = 0; Y < Ny; ++Y)
				for (int32_t X = 0; X < Nx; ++X)
				{
					const double U = Rm.R.MinX + Rm.R.Width() * (double(X) + 0.5) / double(Nx);
					const double V = Rm.R.MinY + Rm.R.Height() * (double(Y) + 0.5) / double(Ny);
					if (F.RoomAt(U, V) != int32_t(R)) continue;
					const Vec2 Pp = Fr.ToPlan(U, V);
					const double Lm = Rm.Kind == RoomKind::Shop || Rm.Kind == RoomKind::OpenOffice ? 3000.0
						: Rm.Kind == RoomKind::Garage ? 2000.0 : 1200.0;
					FI.Lights.push_back({{Pp.X, Pp.Y, FI.CeilingZ - 0.05}, Lm});
				}
		}

		// Slab (not at ground level: the building shell provides that floor).
		if (Level != 0)
		{
			const Rect Hole = Out.FloorOpening;
			const Rect& O = Spec.Inner;
			auto Slab = [&](double X0, double Y0, double X1, double Y1) {
				if (X1 - X0 > 1e-6 && Y1 - Y0 > 1e-6) FI.Slabs.push_back({{X0, Y0, FloorZ - 0.3}, {X1, Y1, FloorZ}});
			};
			// The deepest basement floor is solid (nothing below it).
			if (LI == 0) Slab(O.MinX, O.MinY, O.MaxX, O.MaxY);
			else
			{
				Slab(O.MinX, O.MinY, O.MaxX, Hole.MinY);
				Slab(O.MinX, Hole.MaxY, O.MaxX, O.MaxY);
				Slab(O.MinX, Hole.MinY, Hole.MinX, Hole.MaxY);
				Slab(Hole.MaxX, Hole.MinY, O.MaxX, Hole.MaxY);
			}
		}
		const Vec2 Land{(K.Stairwell.MinX + K.Stairwell.MaxX) * 0.5, K.CoreLobby.MinY + kCoreLobby * 0.5};
		FI.CoreLanding = Fr.ToPlan(Land.X, Land.Y);
		FI.LiftDoor = Fr.ToPlan((K.Lift.MinX + K.Lift.MaxX) * 0.5, K.Lift.MinY);
		Out.Floors.push_back(std::move(FI));
		Out.LiftStopsZ.push_back(FloorZ);
	}

	// Stairs between consecutive levels (UV, then plan).
	for (size_t I = 1; I < Levels.size(); ++I)
	{
		const double Za = Levels[I - 1], H = Levels[I] - Za;
		int32_t N = int32_t(std::ceil(H / 0.18 - 1e-9));
		if (N % 2) ++N;
		const double Riser = H / double(N);
		Out.RiserM = (std::max)(Out.RiserM, Riser);
		const int32_t Half = N / 2;
		const double SV0 = K.Stairwell.MinY;
		const double Ls = SV0 + double(Half - 1) * kTread;
		const double LeftU0 = K.Stairwell.MinX, LeftU1 = LeftU0 + kFlight;
		const double RightU1 = K.Stairwell.MaxX, RightU0 = RightU1 - kFlight;
		auto Push = [&](double U0, double V0, double U1, double V1, double Top, double Th) {
			const Rect Pr = Fr.ToPlan(Rect{U0, V0, U1, V1});
			Out.StairSteps.push_back({{Pr.MinX, Pr.MinY, Top - Th}, {Pr.MaxX, Pr.MaxY, Top}});
		};
		for (int32_t S1 = 1; S1 <= Half - 1; ++S1)
			Push(LeftU0, SV0 + double(S1 - 1) * kTread, LeftU1, SV0 + double(S1) * kTread, Za + double(S1) * Riser, Riser + 0.12);
		Push(K.Stairwell.MinX, Ls, K.Stairwell.MaxX, Ls + kLanding, Za + double(Half) * Riser, 0.22);
		for (int32_t J = 1; J <= Half - 1; ++J)
			Push(RightU0, Ls - double(J) * kTread, RightU1, Ls - double(J - 1) * kTread, Za + double(Half + J) * Riser, Riser + 0.12);
	}
	if (Levels.size() > 1)
	{
		const Rect G = Fr.ToPlan(Rect{K.Stairwell.MinX + kFlight, K.Stairwell.MinY, K.Stairwell.MaxX - kFlight,
			K.Stairwell.MinY + K.StairLen - kLanding});
		Out.StairGuards.push_back({{G.MinX, G.MinY, Levels.front()}, {G.MaxX, G.MaxY, Spec.LevelZ.back()}});
	}
	return "";
}

std::string ValidateInterior(const InteriorPlan& P)
{
	const InteriorSpec& Sp = P.Spec;
	char Buf[256];
	// Stairs: comfortable and within the character's step height.
	if (P.Floors.size() > 1)
	{
		if (P.RiserM > 0.19 || P.RiserM < 0.12) return "stair riser outside 12-19 cm";
		const double Blondel = 2.0 * P.RiserM + P.TreadM;
		if (Blondel < 0.56 || Blondel > 0.68) return "stair fails 2R+T rule";
		for (const Box3& B : P.StairSteps)
			if (!Expand(P.Stairwell, 1e-6).Contains(Rect{B.Min.X, B.Min.Y, B.Max.X, B.Max.Y})) return "stair step outside stairwell";
	}
	for (const FloorInterior& F : P.Floors)
	{
		// Furniture inside its room and free of overlaps.
		for (size_t I = 0; I < F.Furniture.size(); ++I)
		{
			const FurnitureItem& A = F.Furniture[I];
			if (A.Room < 0 || size_t(A.Room) >= F.Rooms.size() || !F.Rooms[size_t(A.Room)].Bounds.Contains(A.Footprint))
				return "furniture outside its room";
			if (!A.bBlocking) continue;
			for (size_t J = I + 1; J < F.Furniture.size(); ++J)
				if (F.Furniture[J].bBlocking && F.Furniture[J].Footprint.Overlaps(A.Footprint)) return "furniture overlaps";
		}
		// Walkability raster at 5 cm.
		Grid G;
		G.Init(Sp.Inner, 0.05);
		G.Fill(Sp.Inner, 1);
		for (const RoomInfo& R : F.Rooms) G.FillCentres(R.Bounds, 0);
		for (const WallSegment& W : F.Walls)
		{
			const double H = W.ThicknessM * 0.5;
			G.Fill(W.bAlongX ? Rect{W.From, W.Fixed - H, W.To, W.Fixed + H} : Rect{W.Fixed - H, W.From, W.Fixed + H, W.To}, 1);
		}
		for (const FurnitureItem& It : F.Furniture)
			if (It.bBlocking) G.Fill(It.Footprint, 1);
		// Shell boundary acts as a wall.
		for (int32_t X = 0; X < G.W; ++X) G.Blocked[G.Idx(X, 0)] = G.Blocked[G.Idx(X, G.H - 1)] = 1;
		for (int32_t Y = 0; Y < G.H; ++Y) G.Blocked[G.Idx(0, Y)] = G.Blocked[G.Idx(G.W - 1, Y)] = 1;
		G.Erode(Sp.AgentRadiusM);

		Vec2 Start = F.CoreLanding;
		if (F.Level == 0)
		{
			// 0.8 m inside the entrance.
			const Rect& In = Sp.Inner;
			const Vec2 E = Sp.Entrance;
			const double Dx[4] = {E.Y - In.MinY, In.MaxX - E.X, In.MaxY - E.Y, E.X - In.MinX};
			int32_t Best = 0;
			for (int32_t K = 1; K < 4; ++K)
				if (Dx[K] < Dx[Best]) Best = K;
			const Vec2 Inward[4] = {{0, 1}, {-1, 0}, {0, -1}, {1, 0}};
			Start = {E.X + Inward[Best].X * 0.8, E.Y + Inward[Best].Y * 0.8};
		}
		const std::vector<uint8_t> Seen = G.Flood(Start.X, Start.Y);
		if (Seen.empty())
		{
			std::snprintf(Buf, sizeof(Buf), "level %d: start point blocked", F.Level);
			return Buf;
		}
		// Every room reached (a reached cell whose innermost room is this one).
		std::vector<uint8_t> RoomReached(F.Rooms.size(), 0);
		for (int32_t Y = 0; Y < G.H; ++Y)
			for (int32_t X = 0; X < G.W; ++X)
			{
				if (!Seen[G.Idx(X, Y)]) continue;
				const double Px = G.X0 + (double(X) + 0.5) * G.Cell, Py = G.Y0 + (double(Y) + 0.5) * G.Cell;
				for (int32_t R = int32_t(F.Rooms.size()) - 1; R >= 0; --R)
				{
					const Rect& B = F.Rooms[size_t(R)].Bounds;
					if (Px > B.MinX && Px < B.MaxX && Py > B.MinY && Py < B.MaxY)
					{
						RoomReached[size_t(R)] = 1;
						break;
					}
				}
			}
		for (size_t R = 0; R < F.Rooms.size(); ++R)
			if (!RoomReached[R])
			{
				std::snprintf(Buf, sizeof(Buf), "level %d: %s '%s' unreachable", F.Level, RoomKindName(F.Rooms[R].Kind), F.Rooms[R].Label.c_str());
				return Buf;
			}
		if (!G.ReachedNear(Seen, F.CoreLanding.X, F.CoreLanding.Y, 0.3)) return "stair/lift landing unreachable";
		for (const FurnitureItem& It : F.Furniture)
		{
			if (!It.bBlocking) continue;
			const double A = DegToRad(It.FacingDeg);
			const Vec2 C = It.Footprint.Center();
			const double Half = (std::fabs(std::cos(A)) > 0.5 ? It.Footprint.Width() : It.Footprint.Height()) * 0.5;
			const Vec2 Q{C.X + std::cos(A) * (Half + Sp.AgentRadiusM + 0.15), C.Y + std::sin(A) * (Half + Sp.AgentRadiusM + 0.15)};
			if (!G.ReachedNear(Seen, Q.X, Q.Y, 0.4))
			{
				std::snprintf(Buf, sizeof(Buf), "level %d: %s cannot be reached from its front", F.Level, FurnitureKindName(It.Kind));
				return Buf;
			}
		}
	}
	return "";
}
EnterableBuilding BuildEnterableBuilding(const Lot& L, int32_t LotIndex, uint64_t WorldSeed, int32_t HollowFloors)
{
	EnterableBuilding B;
	B.Design = DesignBuilding(L, LotIndex, WorldSeed);
	B.Options.HollowFloors = HollowFloors;
	B.Mesh = BuildBuildingMesh(B.Design, B.Options);
	if (B.Mesh.HollowTopZ <= 0.0 || B.Mesh.Doors.empty())
	{
		B.Error = "geen hol casco (gebouwvorm laat geen interieur toe)";
		B.Options.HollowFloors = 0;
		B.Mesh = BuildBuildingMesh(B.Design, B.Options);
		return B;
	}
	const double T = B.Options.WallThicknessM;
	const Rect& F = B.Design.Sections[0].Footprint;
	InteriorSpec S;
	S.Inner = Rect{F.MinX + T, F.MinY + T, F.MaxX - T, F.MaxY - T};
	S.Use = L.Use;
	const std::vector<double> Z = FloorLevelsZ(B.Design);
	for (int32_t I = 0; I <= HollowFloors && I < int32_t(Z.size()); ++I) S.LevelZ.push_back(Z[size_t(I)]);
	S.LevelZ.back() = B.Mesh.HollowTopZ;
	const DoorOpening& D = B.Mesh.Doors[0];
	S.Entrance = {D.Center.X - D.Outward.X * T, D.Center.Y - D.Outward.Y * T};
	S.BasementLevels = (std::min)(L.BasementLevels, 2);
	S.Seed = B.Design.Seed;
	B.Error = GenerateInterior(S, B.Plan);
	if (!B.Error.empty())
	{
		// No interior fits: close the shell again so nobody walks into an empty box.
		B.Options.HollowFloors = 0;
		B.Mesh = BuildBuildingMesh(B.Design, B.Options);
		return B;
	}
	if (S.BasementLevels > 0)
	{
		B.Options.bFloorCutout = true;
		B.Options.FloorCutout = B.Plan.FloorOpening;
		B.Mesh = BuildBuildingMesh(B.Design, B.Options);
	}
	return B;
}
} // namespace genesis
