#include "Genesis/Traffic.h"

#include <cstdio>
#include <map>
#include <queue>

namespace genesis
{
const char* TurnNameNl(Turn T)
{
	switch (T)
	{
	case Turn::Straight: return "rechtdoor";
	case Turn::Left: return "linksaf";
	case Turn::Right: return "rechtsaf";
	case Turn::UTurn: return "keer om";
	default: return "?";
	}
}

namespace
{
constexpr double kLaneW = 3.4;
double Dist(const Vec2& A, const Vec2& B) { return std::hypot(A.X - B.X, A.Y - B.Y); }
Vec2 Add(const Vec2& A, const Vec2& B) { return {A.X + B.X, A.Y + B.Y}; }
Vec2 Sub(const Vec2& A, const Vec2& B) { return {A.X - B.X, A.Y - B.Y}; }
Vec2 Mul(const Vec2& A, double S) { return {A.X * S, A.Y * S}; }
double Dot2(const Vec2& A, const Vec2& B) { return A.X * B.X + A.Y * B.Y; }
double Cross2(const Vec2& A, const Vec2& B) { return A.X * B.Y - A.Y * B.X; }

int32_t LanesFor(RoadClass C)
{
	switch (C)
	{
	case RoadClass::CoastBoulevard: return 3;
	case RoadClass::Boulevard: return 3;
	case RoadClass::Avenue: return 2;
	default: return 1;
	}
}
double MedianFor(RoadClass C)
{
	switch (C)
	{
	case RoadClass::CoastBoulevard:
	case RoadClass::Boulevard: return 4.0;
	case RoadClass::Avenue: return 1.0;
	default: return 0.0;
	}
}
double SpeedFor(RoadClass C) { return C == RoadClass::Street ? 30.0 / 3.6 : 50.0 / 3.6; }

Leg LegOfDir(const Vec2& V)
{
	if (std::fabs(V.Y) >= std::fabs(V.X)) return V.Y > 0.0 ? Leg::North : Leg::South;
	return V.X > 0.0 ? Leg::East : Leg::West;
}
Leg OppositeLeg(Leg L) { return Leg((int32_t(L) + 2) % 4); }

Vec2 Bezier(const Vec2& A, const Vec2& B, const Vec2& C, double T)
{
	const double U = 1.0 - T;
	return {U * U * A.X + 2.0 * U * T * B.X + T * T * C.X, U * U * A.Y + 2.0 * U * T * B.Y + T * T * C.Y};
}
Vec2 BezierTangent(const Vec2& A, const Vec2& B, const Vec2& C, double T)
{
	return {2.0 * (1.0 - T) * (B.X - A.X) + 2.0 * T * (C.X - B.X), 2.0 * (1.0 - T) * (B.Y - A.Y) + 2.0 * T * (C.Y - B.Y)};
}

const char* const kBoulevards[] = {"Boulevard Munkbay", "Avenida del Sol", "Al Noor Boulevard", "Corniche Oost", "Boulevard des Palmiers",
	"Grand Canal Boulevard", "Boulevard Horizon", "Avenida Atl\xC3\xA1ntica"};
const char* const kAvenues[] = {"Palmlaan", "Avenue Lumi\xC3\xA8re", "Coral Avenue", "Magnolialaan", "Avenida Brisa", "Saffierlaan",
	"Jasmine Avenue", "Havenlaan", "Oleanderlaan", "Avenue des Arts", "Cypressenlaan", "Al Waha Avenue", "Lagunelaan", "Bayview Avenue",
	"Avenida Marina", "Zeewindlaan"};
const char* const kStreets[] = {"Molenstraat", "Zeemanstraat", "Ankerstraat", "Duinstraat", "Schelpstraat", "Calle Luna", "Rue des Artistes",
	"Vissersstraat", "Lantaarnstraat", "Zoutstraat", "Calle Coral", "Rue du Port", "Bloemenstraat", "Bakkerstraat", "Torenstraat",
	"Brugstraat", "Lindenstraat", "Pelikaanstraat", "Rozenstraat", "Meeuwenstraat", "Kabelstraat", "Calle Verde", "Rue des Lilas",
	"Koraalstraat", "Parelstraat", "Golfstraat", "Kompasstraat", "Zeilmakersstraat", "Oesterstraat", "Calle Sirena", "Rue Soleil",
	"Ebbestraat", "Vloedstraat", "Kaapstraat", "Lagunastraat", "Palmhof", "Hibiscusstraat", "Citroenstraat", "Mangostraat",
	"Calle Estrella", "Rue de la Plage", "Dennenstraat", "Kreekstraat", "Havenstraat", "Kadestraat", "Bootstraat", "Ruiterstraat"};
} // namespace

// ---------------------------------------------------------------------------------------------
// Road network
// ---------------------------------------------------------------------------------------------
RoadNetwork RoadNetwork::FromDistrict(const DistrictPlan& Plan)
{
	RoadNetwork N;
	N.NodeList.resize(Plan.Nodes.size());
	for (size_t I = 0; I < Plan.Nodes.size(); ++I) N.NodeList[I].P = Plan.Nodes[I];

	// Street names per straight line (collinear segments), deterministic by position.
	std::map<std::pair<int32_t, int64_t>, int32_t> LineIds;
	std::vector<std::pair<std::pair<int32_t, int64_t>, RoadClass>> LineKeys;
	std::vector<int32_t> SegStreet(Plan.Roads.size(), -1);
	for (size_t S = 0; S < Plan.Roads.size(); ++S)
	{
		const RoadSegment& R = Plan.Roads[S];
		const Vec2 A = Plan.Nodes[size_t(R.NodeA)], B = Plan.Nodes[size_t(R.NodeB)];
		const bool bVertical = std::fabs(A.X - B.X) < 1e-6;
		const std::pair<int32_t, int64_t> Key{bVertical ? 1 : 0, int64_t(std::llround(bVertical ? A.X : A.Y))};
		auto It = LineIds.find(Key);
		if (It == LineIds.end())
		{
			It = LineIds.emplace(Key, int32_t(LineKeys.size())).first;
			LineKeys.push_back({Key, R.Class});
		}
		SegStreet[S] = It->second;
	}
	{
		std::vector<int32_t> Order(LineKeys.size());
		for (size_t I = 0; I < Order.size(); ++I) Order[I] = int32_t(I);
		std::sort(Order.begin(), Order.end(), [&](int32_t A, int32_t B) { return LineKeys[size_t(A)].first < LineKeys[size_t(B)].first; });
		N.Streets.resize(LineKeys.size());
		size_t Bi = 0, Ai = 0, Si = 0;
		for (int32_t Id : Order)
		{
			const RoadClass C = LineKeys[size_t(Id)].second;
			std::string Name;
			if (C == RoadClass::CoastBoulevard) Name = "Ocean Boulevard";
			else if (C == RoadClass::Boulevard) Name = kBoulevards[Bi++ % (sizeof(kBoulevards) / sizeof(kBoulevards[0]))];
			else if (C == RoadClass::Avenue)
			{
				const size_t Count = sizeof(kAvenues) / sizeof(kAvenues[0]);
				Name = kAvenues[Ai % Count];
				if (Ai >= Count) Name += " " + std::to_string(Ai / Count + 1);
				++Ai;
			}
			else
			{
				const size_t Count = sizeof(kStreets) / sizeof(kStreets[0]);
				Name = kStreets[Si % Count];
				if (Si >= Count) Name += " " + std::to_string(Si / Count + 1);
				++Si;
			}
			N.Streets[size_t(Id)] = Name;
		}
	}

	// Node setbacks: room for the crossing roads and the pedestrian crossings in front of them.
	std::vector<double> MaxW(N.NodeList.size(), 0.0);
	std::vector<int32_t> Degree(N.NodeList.size(), 0);
	for (const RoadSegment& R : Plan.Roads)
	{
		for (int32_t Nd : {R.NodeA, R.NodeB})
		{
			MaxW[size_t(Nd)] = (std::max)(MaxW[size_t(Nd)], RoadWidthM(R.Class));
			++Degree[size_t(Nd)];
		}
	}
	for (size_t I = 0; I < N.NodeList.size(); ++I)
		N.NodeList[I].Setback = Degree[I] >= 3 ? MaxW[I] * 0.5 + 5.5 : (Degree[I] == 2 ? 1.0 : 3.0);

	for (size_t S = 0; S < Plan.Roads.size(); ++S)
	{
		const RoadSegment& R = Plan.Roads[S];
		for (int32_t Dir = 0; Dir < 2; ++Dir)
		{
			NetEdge E;
			E.From = Dir == 0 ? R.NodeA : R.NodeB;
			E.To = Dir == 0 ? R.NodeB : R.NodeA;
			E.Segment = int32_t(S);
			E.Class = R.Class;
			E.Lanes = LanesFor(R.Class);
			E.SpeedLimitMs = SpeedFor(R.Class);
			E.MedianM = MedianFor(R.Class);
			E.bTram = R.bTram;
			E.Street = SegStreet[S];
			const Vec2 P0 = N.NodeList[size_t(E.From)].P, P1 = N.NodeList[size_t(E.To)].P;
			const double Len = Dist(P0, P1);
			E.Dir = Mul(Sub(P1, P0), 1.0 / Len);
			double S0 = N.NodeList[size_t(E.From)].Setback, S1 = N.NodeList[size_t(E.To)].Setback;
			if (S0 + S1 > Len - 6.0) // very short link: shrink both stop-line setbacks
			{
				const double K = (std::max)(0.0, Len - 6.0) / (S0 + S1);
				S0 *= K;
				S1 *= K;
			}
			E.A = Add(P0, Mul(E.Dir, S0));
			E.B = Sub(P1, Mul(E.Dir, S1));
			E.LengthM = Len - S0 - S1;
			N.EdgeList.push_back(E);
		}
		const int32_t E0 = int32_t(N.EdgeList.size()) - 2;
		N.EdgeList[size_t(E0)].Reverse = E0 + 1;
		N.EdgeList[size_t(E0 + 1)].Reverse = E0;
	}
	for (size_t E = 0; E < N.EdgeList.size(); ++E)
	{
		N.NodeList[size_t(N.EdgeList[E].From)].Out.push_back(int32_t(E));
		N.NodeList[size_t(N.EdgeList[E].To)].In.push_back(int32_t(E));
	}
	return N;
}

double RoadNetwork::LaneOffset(int32_t Edge, int32_t Lane) const
{
	const NetEdge& E = EdgeList[size_t(Edge)];
	return E.MedianM * 0.5 + (double(Lane) + 0.5) * kLaneW;
}

Vec2 RoadNetwork::LanePoint(int32_t Edge, int32_t Lane, double S) const
{
	const NetEdge& E = EdgeList[size_t(Edge)];
	const Vec2 Right{E.Dir.Y, -E.Dir.X};
	return Add(Add(E.A, Mul(E.Dir, S)), Mul(Right, LaneOffset(Edge, Lane)));
}

Turn RoadNetwork::Classify(int32_t InEdge, int32_t OutEdge) const
{
	const NetEdge& A = EdgeList[size_t(InEdge)];
	const NetEdge& B = EdgeList[size_t(OutEdge)];
	if (A.Reverse == OutEdge) return Turn::UTurn;
	const double D = Dot2(A.Dir, B.Dir), C = Cross2(A.Dir, B.Dir);
	if (D > 0.7) return Turn::Straight;
	if (D < -0.7) return Turn::UTurn;
	return C > 0.0 ? Turn::Left : Turn::Right;
}

Leg RoadNetwork::LegToward(int32_t Node, int32_t OtherNode) const
{
	return LegOfDir(Sub(NodeList[size_t(OtherNode)].P, NodeList[size_t(Node)].P));
}

int32_t RoadNetwork::NearestEdge(const Vec2& P, double* OutS) const
{
	int32_t Best = -1;
	double BestD = 1e18, BestS = 0.0;
	for (size_t I = 0; I < EdgeList.size(); ++I)
	{
		const NetEdge& E = EdgeList[I];
		const double S = Clamp(Dot2(Sub(P, E.A), E.Dir), 0.0, E.LengthM);
		// Prefer the edge whose driving side the point is on.
		const Vec2 Q = LanePoint(int32_t(I), 0, S);
		const double D = Dist(P, Q);
		if (D < BestD)
		{
			BestD = D;
			Best = int32_t(I);
			BestS = S;
		}
	}
	if (OutS) *OutS = BestS;
	return Best;
}

std::vector<int32_t> RoadNetwork::Route(int32_t FromEdge, int32_t ToEdge) const
{
	if (FromEdge < 0 || ToEdge < 0) return {};
	if (FromEdge == ToEdge) return {FromEdge};
	const size_t N = EdgeList.size();
	std::vector<double> G(N, 1e18);
	std::vector<int32_t> Prev(N, -1);
	std::vector<uint8_t> Closed(N, 0);
	const double VMax = 50.0 / 3.6;
	const Vec2 Goal = EdgeList[size_t(ToEdge)].A;
	using Item = std::pair<double, int32_t>;
	std::priority_queue<Item, std::vector<Item>, std::greater<Item>> Open;
	G[size_t(FromEdge)] = 0.0;
	Open.push({Dist(EdgeList[size_t(FromEdge)].B, Goal) / VMax, FromEdge});
	while (!Open.empty())
	{
		const int32_t E = Open.top().second;
		Open.pop();
		if (Closed[size_t(E)]) continue;
		Closed[size_t(E)] = 1;
		if (E == ToEdge) break;
		const NetEdge& Ed = EdgeList[size_t(E)];
		const NetNode& Nd = NodeList[size_t(Ed.To)];
		for (int32_t F : Nd.Out)
		{
			if (F == Ed.Reverse && Nd.Out.size() > 1) continue; // U-turns only at dead ends
			const Turn T = Classify(E, F);
			const double Penalty = (T == Turn::Left ? 8.0 : T == Turn::Right ? 4.0 : T == Turn::UTurn ? 20.0 : 1.0) +
				(Nd.Signal >= 0 || Nd.In.size() >= 3 ? 6.0 : 0.0);
			const NetEdge& Fe = EdgeList[size_t(F)];
			const double Cost = G[size_t(E)] + Penalty + (Fe.LengthM + 2.0 * Nd.Setback) / Fe.SpeedLimitMs;
			if (Cost < G[size_t(F)])
			{
				G[size_t(F)] = Cost;
				Prev[size_t(F)] = E;
				Open.push({Cost + Dist(Fe.B, Goal) / VMax, F});
			}
		}
	}
	if (!Closed[size_t(ToEdge)]) return {};
	std::vector<int32_t> Path;
	for (int32_t E = ToEdge; E != -1; E = Prev[size_t(E)]) Path.push_back(E);
	std::reverse(Path.begin(), Path.end());
	return Path;
}

GpsRoute RoadNetwork::PlanRoute(const Vec2& From, const Vec2& To) const
{
	GpsRoute R;
	double S0 = 0.0, S1 = 0.0;
	const int32_t E0 = NearestEdge(From, &S0), E1 = NearestEdge(To, &S1);
	if (E0 < 0 || E1 < 0) return R;
	if (E0 == E1 && S1 >= S0)
		R.Edges = {E0};
	else
	{
		// Leave the start edge forward; if the target lies behind on the same edge, go around.
		std::vector<int32_t> Best;
		for (int32_t F : NodeList[size_t(EdgeList[size_t(E0)].To)].Out)
		{
			if (F == EdgeList[size_t(E0)].Reverse && NodeList[size_t(EdgeList[size_t(E0)].To)].Out.size() > 1) continue;
			std::vector<int32_t> P = Route(F, E1);
			if (!P.empty() && (Best.empty() || P.size() < Best.size())) Best = P;
		}
		if (Best.empty()) return R;
		R.Edges.push_back(E0);
		R.Edges.insert(R.Edges.end(), Best.begin(), Best.end());
	}
	R.bFound = true;
	const NetEdge& First = EdgeList[size_t(R.Edges.front())];
	R.Polyline.push_back(Add(First.A, Mul(First.Dir, S0)));
	double Along = 0.0;
	for (size_t I = 0; I < R.Edges.size(); ++I)
	{
		const NetEdge& E = EdgeList[size_t(R.Edges[I])];
		const bool bFirst = I == 0, bLast = I + 1 == R.Edges.size();
		const double Start = bFirst ? S0 : 0.0, End = bLast ? S1 : E.LengthM;
		if (!bFirst) R.Polyline.push_back(E.A);
		const Vec2 EndP = Add(E.A, Mul(E.Dir, End));
		R.Polyline.push_back(EndP);
		Along += (std::max)(0.0, End - Start);
		R.EtaS += (std::max)(0.0, End - Start) / (E.SpeedLimitMs * 0.75);
		if (!bLast)
		{
			const NetEdge& F = EdgeList[size_t(R.Edges[I + 1])];
			const NetNode& Nd = NodeList[size_t(E.To)];
			Along += 2.0 * Nd.Setback;
			R.EtaS += 2.0 * Nd.Setback / 8.0 + (Nd.Signal >= 0 ? 15.0 : 3.0);
			const Turn T = Classify(R.Edges[I], R.Edges[I + 1]);
			if (T != Turn::Straight || F.Street != E.Street)
			{
				GpsStep St;
				St.Action = T;
				St.Street = F.Street >= 0 ? Streets[size_t(F.Street)] : "";
				St.AtDistanceM = Along - Nd.Setback;
				St.Where = Nd.P;
				if (T == Turn::Straight) St.Text = "Ga rechtdoor, de weg heet nu " + St.Street;
				else if (T == Turn::UTurn) St.Text = "Keer om op de " + St.Street;
				else St.Text = std::string("Sla ") + TurnNameNl(T) + " de " + St.Street + " in";
				R.Steps.push_back(St);
			}
		}
	}
	R.DistanceM = Along;
	GpsStep Arrive;
	Arrive.Action = Turn::Straight;
	Arrive.AtDistanceM = Along;
	Arrive.Where = R.Polyline.back();
	Arrive.Street = EdgeList[size_t(R.Edges.back())].Street >= 0 ? Streets[size_t(EdgeList[size_t(R.Edges.back())].Street)] : "";
	Arrive.Text = "Bestemming bereikt op de " + Arrive.Street;
	R.Steps.push_back(Arrive);
	return R;
}

std::string RoadNetwork::Validate() const
{
	if (EdgeList.empty()) return "no edges";
	for (size_t I = 0; I < EdgeList.size(); ++I)
	{
		const NetEdge& E = EdgeList[I];
		if (E.LengthM < 5.0) return "edge shorter than 5 m between stop lines";
		if (E.Reverse < 0 || EdgeList[size_t(E.Reverse)].Reverse != int32_t(I)) return "reverse edge mismatch";
		if (E.Street < 0) return "edge without street name";
	}
	// Strong connectivity: forward and backward reachability from edge 0 with the turn rules.
	auto Reach = [&](bool bForward) {
		std::vector<uint8_t> Seen(EdgeList.size(), 0);
		std::vector<int32_t> Stack{0};
		Seen[0] = 1;
		while (!Stack.empty())
		{
			const int32_t E = Stack.back();
			Stack.pop_back();
			const NetEdge& Ed = EdgeList[size_t(E)];
			const NetNode& Nd = NodeList[size_t(bForward ? Ed.To : Ed.From)];
			for (int32_t F : bForward ? Nd.Out : Nd.In)
			{
				const NetEdge& Fe = EdgeList[size_t(F)];
				const bool bU = bForward ? (F == Ed.Reverse) : (Fe.Reverse == E);
				const size_t Fan = bForward ? Nd.Out.size() : NodeList[size_t(Fe.To)].Out.size();
				if (bU && Fan > 1) continue;
				if (!Seen[size_t(F)])
				{
					Seen[size_t(F)] = 1;
					Stack.push_back(F);
				}
			}
		}
		size_t N = 0;
		for (uint8_t S : Seen) N += S;
		return N;
	};
	if (Reach(true) != EdgeList.size() || Reach(false) != EdgeList.size()) return "road network not strongly connected";
	return "";
}

// ---------------------------------------------------------------------------------------------
// Sidewalks
// ---------------------------------------------------------------------------------------------
SidewalkGraph SidewalkGraph::FromDistrict(const DistrictPlan& Plan, const RoadNetwork& Net)
{
	SidewalkGraph G;
	const double Half = Plan.Spec.SidewalkM * 0.5;
	auto NodeAt = [&](const Vec2& P) {
		for (size_t I = 0; I < G.Nodes.size(); ++I)
			if (Dist(G.Nodes[I], P) < 0.5) return int32_t(I);
		G.Nodes.push_back(P);
		return int32_t(G.Nodes.size()) - 1;
	};
	std::vector<Rect> Rings;
	std::vector<std::vector<int32_t>> Corners;
	for (const Block& B : Plan.Blocks)
	{
		const Rect R{B.Bounds.MinX - Half, B.Bounds.MinY - Half, B.Bounds.MaxX + Half, B.Bounds.MaxY + Half};
		Rings.push_back(R);
		const int32_t C0 = NodeAt({R.MinX, R.MinY}), C1 = NodeAt({R.MaxX, R.MinY}), C2 = NodeAt({R.MaxX, R.MaxY}), C3 = NodeAt({R.MinX, R.MaxY});
		Corners.push_back({C0, C1, C2, C3});
		for (int32_t K = 0; K < 4; ++K)
		{
			WalkEdge E;
			E.A = Corners.back()[size_t(K)];
			E.B = Corners.back()[size_t((K + 1) % 4)];
			E.LengthM = Dist(G.Nodes[size_t(E.A)], G.Nodes[size_t(E.B)]);
			if (E.LengthM > 0.1) G.Edges.push_back(E);
		}
	}
	auto CrossesBlock = [&](const Vec2& A, const Vec2& B) {
		const double L = Dist(A, B);
		const int32_t Steps = (std::max)(2, int32_t(L / 1.0));
		for (int32_t S = 1; S < Steps; ++S)
		{
			const Vec2 P = Add(A, Mul(Sub(B, A), double(S) / double(Steps)));
			for (const Rect& R : Rings)
				if (P.X > R.MinX + 0.3 && P.X < R.MaxX - 0.3 && P.Y > R.MinY + 0.3 && P.Y < R.MaxY - 0.3) return true;
		}
		return false;
	};
	// Crossings: from each corner, the nearest aligned corner of another block in each direction.
	const size_t NN = G.Nodes.size();
	std::vector<std::vector<int32_t>> Owner(NN);
	for (size_t B = 0; B < Corners.size(); ++B)
		for (int32_t C : Corners[B]) Owner[size_t(C)].push_back(int32_t(B));
	auto SameBlock = [&](int32_t A, int32_t B) {
		for (int32_t X : Owner[size_t(A)])
			for (int32_t Y : Owner[size_t(B)])
				if (X == Y) return true;
		return false;
	};
	std::map<std::pair<int32_t, int32_t>, bool> Done;
	for (size_t I = 0; I < NN; ++I)
	{
		for (int32_t Dir = 0; Dir < 4; ++Dir)
		{
			int32_t Best = -1;
			double BestD = 1e18;
			for (size_t J = 0; J < NN; ++J)
			{
				if (I == J || SameBlock(int32_t(I), int32_t(J))) continue;
				const Vec2 D = Sub(G.Nodes[J], G.Nodes[I]);
				const bool bOk = (Dir == 0 && D.X > 1.0 && std::fabs(D.Y) < 0.5) || (Dir == 1 && D.X < -1.0 && std::fabs(D.Y) < 0.5) ||
					(Dir == 2 && D.Y > 1.0 && std::fabs(D.X) < 0.5) || (Dir == 3 && D.Y < -1.0 && std::fabs(D.X) < 0.5);
				if (!bOk) continue;
				const double L = std::hypot(D.X, D.Y);
				if (L < BestD)
				{
					BestD = L;
					Best = int32_t(J);
				}
			}
			if (Best < 0 || BestD > 60.0) continue;
			const std::pair<int32_t, int32_t> Key{(std::min)(int32_t(I), Best), (std::max)(int32_t(I), Best)};
			if (Done.count(Key)) continue;
			Done[Key] = true;
			if (CrossesBlock(G.Nodes[I], G.Nodes[size_t(Best)])) continue;
			WalkEdge E;
			E.A = int32_t(I);
			E.B = Best;
			E.LengthM = BestD;
			E.bCrossing = true;
			// Junction and crossed leg.
			const Vec2 Mid = Mul(Add(G.Nodes[I], G.Nodes[size_t(Best)]), 0.5);
			double ND = 1e18;
			for (size_t K = 0; K < Net.Nodes().size(); ++K)
			{
				const double D = Dist(Net.Nodes()[K].P, Mid);
				if (D < ND && Net.Nodes()[K].In.size() >= 3)
				{
					ND = D;
					E.RoadNode = int32_t(K);
				}
			}
			if (E.RoadNode >= 0 && ND <= BestD * 0.5 + 12.0)
			{
				const Vec2 C = Net.Nodes()[size_t(E.RoadNode)].P;
				const bool bAlongX = Dir < 2; // walking east-west crosses a north-south road
				E.CrossedLeg = bAlongX ? (Mid.Y > C.Y ? Leg::North : Leg::South) : (Mid.X > C.X ? Leg::East : Leg::West);
			}
			else
				continue; // only crossings at junctions (vehicles there know about them)
			G.Edges.push_back(E);
		}
	}
	G.Adjacent.assign(G.Nodes.size(), {});
	for (size_t E = 0; E < G.Edges.size(); ++E)
	{
		G.Adjacent[size_t(G.Edges[E].A)].push_back(int32_t(E));
		G.Adjacent[size_t(G.Edges[E].B)].push_back(int32_t(E));
	}
	G.Component.assign(G.Nodes.size(), -1);
	int32_t Comp = 0;
	for (size_t S = 0; S < G.Nodes.size(); ++S)
	{
		if (G.Component[S] >= 0) continue;
		std::vector<int32_t> Stack{int32_t(S)};
		G.Component[S] = Comp;
		while (!Stack.empty())
		{
			const int32_t N = Stack.back();
			Stack.pop_back();
			for (int32_t E : G.Adjacent[size_t(N)])
			{
				const int32_t O = G.Edges[size_t(E)].A == N ? G.Edges[size_t(E)].B : G.Edges[size_t(E)].A;
				if (G.Component[size_t(O)] < 0)
				{
					G.Component[size_t(O)] = Comp;
					Stack.push_back(O);
				}
			}
		}
		++Comp;
	}
	return G;
}

// ---------------------------------------------------------------------------------------------
// Simulation
// ---------------------------------------------------------------------------------------------
CitySim::CitySim(const RoadNetwork& InNet, const SidewalkGraph& InWalk, const CitySimSettings& InSettings)
	: NetRef(InNet), Walk(InWalk), Settings(InSettings), Random(InSettings.Seed), FourWay(Intersection::MakeFourWay())
{
	const auto& Nodes = NetRef.Nodes();
	Junctions.resize(Nodes.size());
	Signals.resize(Nodes.size());
	// Signalised: junctions of 3+ approaches where at least one road is wider than a street.
	for (size_t I = 0; I < Nodes.size(); ++I)
	{
		if (Nodes[I].In.size() < 3) continue;
		bool bMajor = false;
		for (int32_t E : Nodes[I].In) bMajor = bMajor || NetRef.Edges()[size_t(E)].Class != RoadClass::Street;
		if (!bMajor) continue;
		Signals[I] = std::make_unique<SignalController>(FourWay, SignalController::DefaultFourWayPlan());
		Signals[I]->SetActuated(true);
		// Offset the cycles so the city does not pulse in sync.
		const double Offset = Random.Range(0.0, 60.0);
		for (double T = 0.0; T < Offset; T += 0.5) Signals[I]->Tick(0.5);
	}

	// Vehicles: spread over the network, no overlaps.
	const auto& Edges = NetRef.Edges();
	std::vector<std::vector<double>> Used(Edges.size() * 3);
	for (int32_t I = 0; I < Settings.Vehicles; ++I)
	{
		SimVehicle V;
		V.Id = uint32_t(I + 1);
		const double K = Random.NextDouble();
		V.Kind = K < 0.08 ? VehicleKind::Bus : K < 0.2 ? VehicleKind::Taxi : K < 0.32 ? VehicleKind::Van : K < 0.4 ? VehicleKind::Scooter : VehicleKind::Car;
		V.LengthM = V.Kind == VehicleKind::Bus ? 12.0 : V.Kind == VehicleKind::Van ? 5.5 : V.Kind == VehicleKind::Scooter ? 2.0 : 4.6;
		V.DesireFactor = Random.Range(0.88, 1.08);
		for (int32_t Attempt = 0; Attempt < 200; ++Attempt)
		{
			const int32_t E = Random.RangeInt(0, int32_t(Edges.size()) - 1);
			const int32_t L = Random.RangeInt(0, Edges[size_t(E)].Lanes - 1);
			if (Edges[size_t(E)].LengthM < V.LengthM + 10.0) continue;
			const double S = Random.Range(V.LengthM + 2.0, Edges[size_t(E)].LengthM - 8.0);
			bool bFree = true;
			for (double O : Used[size_t(E) * 3 + size_t(L)]) bFree = bFree && std::fabs(O - S) > 20.0;
			if (!bFree) continue;
			Used[size_t(E) * 3 + size_t(L)].push_back(S);
			V.Edge = E;
			V.Lane = L;
			V.S = S;
			break;
		}
		if (V.Edge < 0) continue;
		V.Path = {V.Edge};
		PlanNewTrip(V);
		Cars.push_back(V);
	}

	// Pedestrians on the largest sidewalk component.
	std::vector<int32_t> CompSize;
	for (int32_t C : Walk.Component)
	{
		if (C >= int32_t(CompSize.size())) CompSize.resize(size_t(C) + 1, 0);
		++CompSize[size_t(C)];
	}
	for (int32_t I = 0; I < Settings.Pedestrians && !Walk.Edges.empty(); ++I)
	{
		SimPedestrian P;
		P.Id = uint32_t(I + 1);
		P.SpeedMs = Random.Range(1.1, 1.6);
		P.Lateral = Random.Range(-1.6, 1.6);
		for (int32_t Attempt = 0; Attempt < 100; ++Attempt)
		{
			const int32_t E = Random.RangeInt(0, int32_t(Walk.Edges.size()) - 1);
			const WalkEdge& We = Walk.Edges[size_t(E)];
			if (We.bCrossing || CompSize[size_t(Walk.Component[size_t(We.A)])] < 20) continue;
			P.Edge = E;
			P.bForward = Random.Chance(0.5);
			P.S = Random.Range(0.0, We.LengthM);
			break;
		}
		if (P.Edge < 0) continue;
		PlanWalk(P);
		Peds.push_back(P);
	}
}

void CitySim::SetPlayerObstacle(bool bActive, const Vec2& P, const Vec2& Velocity)
{
	bPlayer = bActive;
	PlayerP = P;
	PlayerV = Velocity;
}

int32_t CitySim::GroupFor(int32_t InEdge, int32_t OutEdge) const
{
	const NetEdge& A = NetRef.Edges()[size_t(InEdge)];
	const NetEdge& B = NetRef.Edges()[size_t(OutEdge)];
	const int32_t Node = A.To;
	const Leg In = NetRef.LegToward(Node, A.From);
	const Leg Out = NetRef.LegToward(Node, B.To);
	const int32_t L = int32_t(In);
	if (Out == OppositeLeg(In)) return L;
	if (int32_t(Out) == (L + 3) % 4) return 4 + L;
	if (int32_t(Out) == (L + 1) % 4) return 8 + L;
	return -1;
}

int32_t CitySim::ChooseLane(int32_t Edge, int32_t NextEdge) const
{
	const NetEdge& E = NetRef.Edges()[size_t(Edge)];
	if (E.Lanes <= 1 || NextEdge < 0) return 0;
	const Turn T = NetRef.Classify(Edge, NextEdge);
	if (T == Turn::Left || T == Turn::UTurn) return 0;
	if (T == Turn::Right) return E.Lanes - 1;
	return -1; // any
}

void CitySim::PlanNewTrip(SimVehicle& Vh)
{
	const auto& Edges = NetRef.Edges();
	for (int32_t Attempt = 0; Attempt < 8; ++Attempt)
	{
		const int32_t Dest = Random.RangeInt(0, int32_t(Edges.size()) - 1);
		if (Dest == Vh.Edge) continue;
		std::vector<int32_t> P = NetRef.Route(Vh.Edge, Dest);
		if (P.size() >= 2)
		{
			Vh.Path = std::move(P);
			Vh.PathPos = 0;
			break;
		}
	}
	if (Vh.Path.size() < 2 || Vh.Path[Vh.PathPos] != Vh.Edge)
	{
		// Fallback: any legal continuation.
		const NetNode& Nd = NetRef.Nodes()[size_t(Edges[size_t(Vh.Edge)].To)];
		int32_t F = Nd.Out.front();
		for (int32_t O : Nd.Out)
			if (O != Edges[size_t(Vh.Edge)].Reverse) F = O;
		Vh.Path = {Vh.Edge, F};
		Vh.PathPos = 0;
	}
	PrepareJunction(Vh);
}

void CitySim::PrepareJunction(SimVehicle& Vh) const
{
	const auto& Edges = NetRef.Edges();
	const int32_t Next = Vh.Path[Vh.PathPos + 1];
	Vh.NextEdge = Next;
	const Turn T = NetRef.Classify(Vh.Edge, Next);
	const NetEdge& Ne = Edges[size_t(Next)];
	Vh.NextLane = T == Turn::Left || T == Turn::UTurn ? 0 : T == Turn::Right ? Ne.Lanes - 1 : (std::min)(Vh.Lane, Ne.Lanes - 1);
	Vh.Group = GroupFor(Vh.Edge, Next);
	Vh.Indicator = int8_t(T == Turn::Left || T == Turn::UTurn ? -1 : T == Turn::Right ? 1 : 0);
	const NetEdge& E = Edges[size_t(Vh.Edge)];
	Vh.J0 = NetRef.LanePoint(Vh.Edge, Vh.Lane, E.LengthM);
	Vh.J2 = NetRef.LanePoint(Next, Vh.NextLane, 0.0);
	const double Den = Cross2(E.Dir, Ne.Dir);
	if (std::fabs(Den) > 0.2)
	{
		const double Tt = Cross2(Sub(Vh.J2, Vh.J0), Ne.Dir) / Den;
		Vh.J1 = Add(Vh.J0, Mul(E.Dir, Tt));
	}
	else if (T == Turn::UTurn)
		Vh.J1 = Add(Mul(Add(Vh.J0, Vh.J2), 0.5), Mul(E.Dir, 8.0));
	else
		Vh.J1 = Mul(Add(Vh.J0, Vh.J2), 0.5);
	double Len = 0.0;
	Vec2 Prev = Vh.J0;
	for (int32_t K = 1; K <= 12; ++K)
	{
		const Vec2 P = Bezier(Vh.J0, Vh.J1, Vh.J2, double(K) / 12.0);
		Len += Dist(Prev, P);
		Prev = P;
	}
	Vh.JLength = (std::max)(1.0, Len);
}

// Free space left on an exit lane after the vehicles already heading into it.
double CitySim::ExitSpace(int32_t Edge, int32_t Lane, int32_t Self) const
{
	double Space = NetRef.Edges()[size_t(Edge)].LengthM;
	for (size_t I = 0; I < Cars.size(); ++I)
	{
		const SimVehicle& O = Cars[I];
		if (int32_t(I) == Self) continue;
		if (!O.bInJunction && O.Edge == Edge && O.Lane == Lane) Space = (std::min)(Space, O.S - O.LengthM);
	}
	for (size_t I = 0; I < Cars.size(); ++I)
	{
		const SimVehicle& O = Cars[I];
		if (int32_t(I) == Self) continue;
		if ((O.bInJunction || O.bReserved) && O.NextEdge == Edge && O.NextLane == Lane) Space -= O.LengthM + 2.0;
	}
	return Space;
}

bool CitySim::TryReserve(int32_t Index)
{
	SimVehicle& Vh = Cars[size_t(Index)];
	const NetEdge& E = NetRef.Edges()[size_t(Vh.Edge)];
	const int32_t Node = E.To;
	JunctionState& J = Junctions[size_t(Node)];
	if (Signals[size_t(Node)] && Vh.Group >= 0)
	{
		const SignalAspect A = Signals[size_t(Node)]->GetAspect(Vh.Group);
		if (A == SignalAspect::Red) return false;
		// Amber: only a vehicle that can no longer stop comfortably goes on.
		if (A == SignalAspect::Amber && E.LengthM - Vh.S > Vh.V * Vh.V / (2.0 * 3.5) + 0.5) return false;
	}
	for (int32_t U : J.Users)
	{
		const SimVehicle& O = Cars[size_t(U)];
		const bool bSameStream = O.ResGroup == Vh.Group && O.ResGroup >= 0 && O.InEdge == Vh.Edge && O.InLane == Vh.Lane;
		if (bSameStream) continue; // platoon through the same movement from the same lane
		if (O.ResGroup < 0 || Vh.Group < 0 || FourWay.Conflict(O.ResGroup, Vh.Group) != ConflictLevel::None) return false;
		if (O.ResExitEdge == Vh.NextEdge && O.ResExitLane == Vh.NextLane) return false; // merge
	}
	const Leg In = NetRef.LegToward(Node, E.From);
	const Leg Out = NetRef.LegToward(Node, NetRef.Edges()[size_t(Vh.NextEdge)].To);
	if (J.CrossingPeds[int32_t(In)] > 0 || J.CrossingPeds[int32_t(Out)] > 0) return false;
	const double Need = (std::min)(Vh.LengthM + 2.5, NetRef.Edges()[size_t(Vh.NextEdge)].LengthM);
	if (ExitSpace(Vh.NextEdge, Vh.NextLane, Index) < Need) return false;
	ReleaseReservation(Index); // still clearing the previous junction (short link)
	Vh.bReserved = true;
	Vh.ResNode = Node;
	Vh.ResGroup = Vh.Group;
	Vh.ResExitEdge = Vh.NextEdge;
	Vh.ResExitLane = Vh.NextLane;
	Vh.InEdge = Vh.Edge;
	Vh.InLane = Vh.Lane;
	Vh.ResInLeg = In;
	Vh.ResOutLeg = Out;
	J.Users.push_back(Index);
	return true;
}

std::string CitySim::WhyBlocked(size_t Index) const
{
	const SimVehicle& Vh = Cars[Index];
	if (Vh.bInJunction || Vh.bReserved) return "";
	const NetEdge& E = NetRef.Edges()[size_t(Vh.Edge)];
	const int32_t Node = E.To;
	const JunctionState& J = Junctions[size_t(Node)];
	if (Signals[size_t(Node)] && Vh.Group >= 0 && Signals[size_t(Node)]->GetAspect(Vh.Group) != SignalAspect::Green) return "signal";
	for (int32_t U : J.Users)
	{
		const SimVehicle& O = Cars[size_t(U)];
		const bool bSameStream = O.ResGroup == Vh.Group && O.ResGroup >= 0 && O.InEdge == Vh.Edge && O.InLane == Vh.Lane;
		if (bSameStream) continue;
		if (O.ResGroup < 0 || Vh.Group < 0 || FourWay.Conflict(O.ResGroup, Vh.Group) != ConflictLevel::None)
			return "conflict with vehicle " + std::to_string(O.Id) + " group " + std::to_string(O.ResGroup);
		if (O.ResExitEdge == Vh.NextEdge && O.ResExitLane == Vh.NextLane) return "merge with vehicle " + std::to_string(O.Id);
	}
	const Leg In = NetRef.LegToward(Node, E.From);
	const Leg Out = NetRef.LegToward(Node, NetRef.Edges()[size_t(Vh.NextEdge)].To);
	if (J.CrossingPeds[int32_t(In)] > 0 || J.CrossingPeds[int32_t(Out)] > 0) return "pedestrians";
	const double Need = (std::min)(Vh.LengthM + 2.5, NetRef.Edges()[size_t(Vh.NextEdge)].LengthM);
	if (ExitSpace(Vh.NextEdge, Vh.NextLane, int32_t(Index)) < Need) return "exit lane full";
	return "";
}

void CitySim::ReleaseReservation(int32_t Index)
{
	SimVehicle& Vh = Cars[size_t(Index)];
	if (Vh.ResNode < 0) return;
	auto& Us = Junctions[size_t(Vh.ResNode)].Users;
	Us.erase(std::remove(Us.begin(), Us.end(), Index), Us.end());
	Vh.ResNode = -1;
}

SignalAspect CitySim::AspectFor(int32_t Node, int32_t Group) const
{
	if (Node < 0 || size_t(Node) >= Signals.size() || !Signals[size_t(Node)]) return SignalAspect::Green;
	return Signals[size_t(Node)]->GetAspect(Group);
}

Pose2 CitySim::VehiclePose(size_t Index) const
{
	const SimVehicle& V = Cars[Index];
	if (V.bInJunction)
	{
		const double T = Clamp01((V.JS - V.LengthM * 0.5) / V.JLength);
		const Vec2 P = Bezier(V.J0, V.J1, V.J2, (std::max)(0.0, T));
		const Vec2 D = BezierTangent(V.J0, V.J1, V.J2, (std::max)(0.0, T));
		return {P, RadToDeg(std::atan2(D.Y, D.X))};
	}
	const NetEdge& E = NetRef.Edges()[size_t(V.Edge)];
	return {NetRef.LanePoint(V.Edge, V.Lane, V.S - V.LengthM * 0.5), RadToDeg(std::atan2(E.Dir.Y, E.Dir.X))};
}

Pose2 CitySim::PedestrianPose(size_t Index) const
{
	const SimPedestrian& P = Peds[Index];
	const WalkEdge& E = Walk.Edges[size_t(P.Edge)];
	const Vec2 A = Walk.Nodes[size_t(P.bForward ? E.A : E.B)], B = Walk.Nodes[size_t(P.bForward ? E.B : E.A)];
	const Vec2 D = Mul(Sub(B, A), 1.0 / (std::max)(1e-6, E.LengthM));
	const Vec2 Side{D.Y, -D.X};
	const double Lat = E.bCrossing ? P.Lateral * 0.4 : P.Lateral;
	return {Add(Add(A, Mul(D, P.S)), Mul(Side, Lat)), RadToDeg(std::atan2(D.Y, D.X))};
}

void CitySim::Tick(double DeltaS, const TrafficConditions& C)
{
	// Sub-step for stability of the car-following model.
	double Left = DeltaS;
	while (Left > 1e-9)
	{
		const double Dt = (std::min)(Left, 0.1);
		Left -= Dt;
		Time += Dt;
		TickVehicles(Dt, C);
		TickPedestrians(Dt, C);
	}
}

void CitySim::TickVehicles(double Dt, const TrafficConditions& C)
{
	const auto& Edges = NetRef.Edges();
	// Lane buckets, front vehicle first.
	std::vector<std::vector<int32_t>> Buckets(Edges.size() * 3);
	auto Rebucket = [&]() {
		for (auto& B : Buckets) B.clear();
		for (size_t I = 0; I < Cars.size(); ++I)
			if (!Cars[I].bInJunction) Buckets[size_t(Cars[I].Edge) * 3 + size_t(Cars[I].Lane)].push_back(int32_t(I));
		for (auto& B : Buckets)
			std::sort(B.begin(), B.end(), [&](int32_t X, int32_t Y) { return Cars[size_t(X)].S > Cars[size_t(Y)].S; });
	};
	Rebucket();

	// Signal demand + controller update.
	for (auto& S : Signals)
		if (S)
			for (int32_t G = 0; G < 16; ++G) S->SetDemand(G, false);
	for (const SimVehicle& V : Cars)
	{
		if (V.bInJunction || V.Group < 0) continue;
		const NetEdge& E = Edges[size_t(V.Edge)];
		if (Signals[size_t(E.To)] && E.LengthM - V.S < 40.0) Signals[size_t(E.To)]->SetDemand(V.Group, true);
	}
	for (const SimPedestrian& P : Peds)
	{
		if (!P.bWaiting || P.Route.empty()) continue;
		const WalkEdge& We = Walk.Edges[size_t(P.Route.front())];
		if (We.RoadNode >= 0 && Signals[size_t(We.RoadNode)]) Signals[size_t(We.RoadNode)]->SetDemand(12 + int32_t(We.CrossedLeg), true);
	}
	for (auto& S : Signals)
		if (S) S->Tick(Dt);

	// Reservations: per lane, from the front, while the vehicles are inside their approach zone.
	for (JunctionState& J : Junctions)
		for (bool& W : J.VehicleWaits) W = false;
	for (auto& B : Buckets)
		for (int32_t Idx : B)
		{
			SimVehicle& V = Cars[size_t(Idx)];
			const NetEdge& E = Edges[size_t(V.Edge)];
			const double ToLine = E.LengthM - V.S;
			if (V.bReserved)
			{
				// The light changed: give the slot back if we can still stop comfortably, so the
				// next phase is not blocked by vehicles that are not in the junction yet.
				const SignalController* Sc = Signals[size_t(E.To)].get();
				if (Sc && V.Group >= 0 && Sc->GetAspect(V.Group) != SignalAspect::Green && ToLine > V.V * V.V / (2.0 * 3.0) + 1.0)
				{
					V.bReserved = false;
					ReleaseReservation(Idx);
					break;
				}
				continue;
			}
			const double Zone = (std::max)(10.0, V.V * V.V / (2.0 * 2.0) + 5.0);
			if (ToLine > Zone) break;
			if (!TryReserve(Idx))
			{
				// A vehicle that has waited a while gets the crosswalks it needs: no new pedestrians.
				if (V.WaitS > 4.0 && ToLine < 6.0)
				{
					JunctionState& J = Junctions[size_t(E.To)];
					J.VehicleWaits[int32_t(NetRef.LegToward(E.To, E.From))] = true;
					J.VehicleWaits[int32_t(NetRef.LegToward(E.To, Edges[size_t(V.NextEdge)].To))] = true;
				}
				break; // vehicles behind wait for this one
			}
		}

	const double A = 1.6, B = 2.2, S0 = 2.0;
	const double T = 1.3 * C.HeadwayFactor;
	auto Idm = [&](double V, double V0, double Gap, double DV) {
		const double Free = 1.0 - std::pow(V / (std::max)(0.1, V0), 4.0);
		if (Gap >= 1e8) return A * Free;
		const double SStar = S0 + (std::max)(0.0, V * T + V * DV / (2.0 * std::sqrt(A * B)));
		const double R = SStar / (std::max)(0.05, Gap);
		return A * (Free - R * R);
	};
	// Distance still to go to the start of the exit edge (reserved or crossing vehicles).
	auto Remaining = [&](const SimVehicle& V) {
		return V.bInJunction ? V.JLength - V.JS : Edges[size_t(V.Edge)].LengthM - V.S + V.JLength;
	};

	// 1) Accelerations from the state at the start of the step.
	std::vector<double> Acc(Cars.size(), 0.0);
	for (size_t I = 0; I < Cars.size(); ++I)
	{
		const SimVehicle& V = Cars[I];
		const NetEdge& E = Edges[size_t(V.Edge)];
		double V0 = E.SpeedLimitMs * V.DesireFactor * C.SpeedFactor;
		if (V.Kind == VehicleKind::Bus) V0 = (std::min)(V0, 12.0);
		double Gap = 1e9, LeadV = 0.0;
		auto Lead = [&](double G, double Lv) {
			if (G < Gap)
			{
				Gap = G;
				LeadV = Lv;
			}
		};
		if (!V.bInJunction)
		{
			const auto& Bk = Buckets[size_t(V.Edge) * 3 + size_t(V.Lane)];
			for (size_t K = 0; K < Bk.size(); ++K)
				if (Bk[K] == int32_t(I))
				{
					if (K > 0)
					{
						const SimVehicle& L = Cars[size_t(Bk[K - 1])];
						Lead(L.S - L.LengthM - V.S, L.V);
					}
					break;
				}
			if (!V.bReserved) Lead(E.LengthM - V.S, 0.0); // stop at the line
			else if (NetRef.Classify(V.Edge, V.NextEdge) != Turn::Straight && E.LengthM - V.S < 40.0)
				V0 = (std::min)(V0, 7.0 + (E.LengthM - V.S) * 0.2);
		}
		else
		{
			V0 = (std::min)(V0, NetRef.Classify(V.Edge, V.NextEdge) == Turn::Straight ? 12.0 : 7.0);
		}
		if (V.bReserved || V.bInJunction)
		{
			// Look through the junction: vehicles heading into the same exit lane, and its tail.
			const double Rem = Remaining(V);
			for (int32_t U : Junctions[size_t(Edges[size_t(V.Edge)].To)].Users)
			{
				const SimVehicle& O = Cars[size_t(U)];
				if (U == int32_t(I) || !(O.bReserved || O.bInJunction) || O.NextEdge != V.NextEdge || O.NextLane != V.NextLane) continue;
				const double ORem = Remaining(O);
				if (ORem < Rem) Lead(Rem - ORem - O.LengthM, O.V);
			}
			const auto& Nb = Buckets[size_t(V.NextEdge) * 3 + size_t(V.NextLane)];
			if (!Nb.empty())
			{
				const SimVehicle& Tail = Cars[size_t(Nb.back())];
				Lead(Rem + Tail.S - Tail.LengthM, Tail.V);
			}
			// Be able to stop at the next stop line too (matters on short links between junctions).
			Lead(Rem + Edges[size_t(V.NextEdge)].LengthM, 0.0);
		}
		// The player's vehicle (or body) ahead in our path.
		if (bPlayer)
		{
			const Pose2 Me = VehiclePose(I);
			const Vec2 H{std::cos(DegToRad(Me.HeadingDeg)), std::sin(DegToRad(Me.HeadingDeg))};
			const Vec2 Rel = Sub(PlayerP, Me.P);
			const double Ahead = Dot2(Rel, H), Lat = std::fabs(Cross2(H, Rel));
			if (Ahead > 0.0 && Ahead < 60.0 && Lat < 2.2) Lead(Ahead - V.LengthM * 0.5 - 2.4, (std::max)(0.0, Dot2(PlayerV, H)));
		}
		Acc[I] = (std::max)(-9.0, Idm(V.V, V0, Gap, V.V - LeadV));
	}

	// 2) Integrate.
	for (size_t I = 0; I < Cars.size(); ++I)
	{
		SimVehicle& V = Cars[I];
		const double NewV = V.V + Acc[I] * Dt;
		double Ds = 0.0;
		if (NewV < 0.0)
		{
			Ds = Acc[I] < 0.0 ? V.V * V.V / (-2.0 * Acc[I]) : 0.0;
			V.V = 0.0;
		}
		else
		{
			Ds = (V.V + NewV) * 0.5 * Dt;
			V.V = NewV;
		}
		V.Accel = Acc[I];
		V.bBraking = Acc[I] < -0.8 || (V.V < 0.3 && Acc[I] < 0.0);
		if (V.bInJunction) V.JS += Ds;
		else V.S += Ds;
		V.WaitS = V.V < 0.3 ? V.WaitS + Dt : 0.0;
		Stats.MaxWaitS = (std::max)(Stats.MaxWaitS, V.WaitS);
		SpeedSum += V.V;
		++SpeedSamples;
	}
	Stats.MeanSpeedMs = SpeedSamples ? SpeedSum / double(SpeedSamples) : 0.0;

	// 3) Transitions.
	for (size_t I = 0; I < Cars.size(); ++I)
	{
		SimVehicle& V = Cars[I];
		if (V.bInJunction)
		{
			if (V.JS < V.JLength) continue;
			// The reservation is kept (ResNode) until the rear bumper is out of the box.
			V.S = V.JS - V.JLength;
			V.Edge = V.NextEdge;
			V.Lane = V.NextLane;
			V.bInJunction = false;
			V.bReserved = false;
			V.Node = -1;
			++V.PathPos;
			if (V.PathPos + 1 >= V.Path.size())
			{
				++V.Trips;
				++Stats.VehicleTrips;
				PlanNewTrip(V);
			}
			else
				PrepareJunction(V);
			continue;
		}
		const NetEdge& E = Edges[size_t(V.Edge)];
		if (!V.bReserved && V.ResNode >= 0 && V.S >= V.LengthM) ReleaseReservation(int32_t(I));
		if (V.bReserved)
		{
			if (V.S >= E.LengthM)
			{
				V.bInJunction = true;
				V.Node = E.To;
				V.JS = V.S - E.LengthM;
			}
			continue;
		}
		// Lane change towards the lane needed for the next turn (never once committed).
		const int32_t Want = ChooseLane(V.Edge, V.NextEdge);
		if (Want >= 0 && Want != V.Lane && V.S < E.LengthM - 8.0)
		{
			const int32_t Target = V.Lane + (Want > V.Lane ? 1 : -1);
			bool bSafe = true;
			// Buckets may be stale for vehicles that left a junction earlier in this pass, so scan the
			// vehicles directly. The gap behind must cover the follower's headway and its braking
			// distance down to our speed.
			for (const SimVehicle& Ov : Cars)
			{
				if (&Ov == &V) continue;
				if (!Ov.bInJunction && Ov.Edge == V.Edge && Ov.Lane == Target)
				{
					const double Ahead = Ov.S - Ov.LengthM - V.S, Behind = V.S - V.LengthM - Ov.S;
					const double Closing = (std::max)(0.0, Ov.V * Ov.V - V.V * V.V) / (2.0 * B);
					if ((Ov.S >= V.S && Ahead < S0 + V.V * 0.8) || (Ov.S < V.S && Behind < S0 + Ov.V * 1.2 + Closing))
						bSafe = false;
					// Courtesy: never cut in front of somebody who has been queueing.
					if (Ov.S < V.S && Ov.WaitS > 5.0) bSafe = false;
				}
				// Vehicles about to come out of the junction behind into that lane.
				else if ((Ov.bInJunction || Ov.bReserved) && Ov.NextEdge == V.Edge && Ov.NextLane == Target)
				{
					const double Closing = (std::max)(0.0, Ov.V * Ov.V - V.V * V.V) / (2.0 * B);
					if (V.S - V.LengthM + Remaining(Ov) < S0 + Ov.V * 1.5 + Closing) bSafe = false;
				}
			}
			if (V.S < 12.0) bSafe = false;
			if (bSafe)
			{
				V.Lane = Target;
				PrepareJunction(V);
				Rebucket();
			}
		}
		if (V.S > E.LengthM + 0.5)
		{
			// Got past the stop line without permission: a modelling failure, counted by the tests.
			if (Signals[size_t(E.To)] && V.Group >= 0 && Signals[size_t(E.To)]->GetAspect(V.Group) == SignalAspect::Red)
				++Stats.RedLightEntries;
			else
				++Stats.ConflictingEntries;
		}
		if (V.S > E.LengthM)
		{
			V.S = E.LengthM;
			V.V = 0.0;
		}
		if (V.WaitS > 90.0 && E.LengthM - V.S < 6.0)
		{
			// Gridlock breaker: leave by another exit and replan from there.
			const NetNode& Nd = NetRef.Nodes()[size_t(E.To)];
			for (int32_t F : Nd.Out)
			{
				if (F == V.NextEdge || (F == E.Reverse && Nd.Out.size() > 1)) continue;
				V.Path = {V.Edge, F};
				V.PathPos = 0;
				PrepareJunction(V);
				++Stats.Reroutes;
				V.WaitS = 0.0;
				break;
			}
		}
	}

	// 4) Safety metrics: bumper-to-bumper gaps per lane, queues.
	Rebucket();
	for (const auto& Bk : Buckets)
	{
		int32_t Queue = 0;
		for (size_t K = 0; K < Bk.size(); ++K)
		{
			const SimVehicle& V = Cars[size_t(Bk[K])];
			if (V.V < 0.5) ++Queue;
			if (K > 0)
			{
				const SimVehicle& Lv = Cars[size_t(Bk[K - 1])];
				Stats.MinGapM = (std::min)(Stats.MinGapM, Lv.S - Lv.LengthM - V.S);
			}
		}
		Stats.MaxQueue = (std::max)(Stats.MaxQueue, Queue);
	}
}

void CitySim::PlanWalk(SimPedestrian& P)
{
	// Dijkstra over the sidewalk graph to a random node of the same component.
	const WalkEdge& Cur = Walk.Edges[size_t(P.Edge)];
	const int32_t StartNode = P.bForward ? Cur.B : Cur.A;
	const int32_t Comp = Walk.Component[size_t(StartNode)];
	int32_t Goal = -1;
	// City walks: mostly within ~800 m (shops, the station, the beach), occasionally further.
	const double Radius = Random.Chance(0.85) ? 800.0 : 1e9;
	for (int32_t Attempt = 0; Attempt < 80 && Goal < 0; ++Attempt)
	{
		const int32_t N = Random.RangeInt(0, int32_t(Walk.Nodes.size()) - 1);
		if (N != StartNode && Walk.Component[size_t(N)] == Comp && Dist(Walk.Nodes[size_t(N)], Walk.Nodes[size_t(StartNode)]) < Radius) Goal = N;
	}
	P.Route = {P.Edge};
	if (Goal < 0) return;
	std::vector<double> D(Walk.Nodes.size(), 1e18);
	std::vector<int32_t> Via(Walk.Nodes.size(), -1);
	using Item = std::pair<double, int32_t>;
	std::priority_queue<Item, std::vector<Item>, std::greater<Item>> Q;
	D[size_t(StartNode)] = 0.0;
	Q.push({0.0, StartNode});
	while (!Q.empty())
	{
		const auto [Dd, N] = Q.top();
		Q.pop();
		if (Dd > D[size_t(N)]) continue;
		if (N == Goal) break;
		for (int32_t E : Walk.Adjacent[size_t(N)])
		{
			const WalkEdge& We = Walk.Edges[size_t(E)];
			const int32_t O = We.A == N ? We.B : We.A;
			const double Cost = Dd + We.LengthM + (We.bCrossing ? 20.0 : 0.0);
			if (Cost < D[size_t(O)])
			{
				D[size_t(O)] = Cost;
				Via[size_t(O)] = E;
				Q.push({Cost, O});
			}
		}
	}
	if (Via[size_t(Goal)] < 0) return;
	std::vector<int32_t> Rev;
	for (int32_t N = Goal; N != StartNode;)
	{
		const int32_t E = Via[size_t(N)];
		Rev.push_back(E);
		N = Walk.Edges[size_t(E)].A == N ? Walk.Edges[size_t(E)].B : Walk.Edges[size_t(E)].A;
	}
	P.Route.insert(P.Route.end(), Rev.rbegin(), Rev.rend());
}

bool CitySim::PedMayCross(const WalkEdge& E) const
{
	if (E.RoadNode < 0) return false; // only marked crossings at junctions are used
	if (Junctions[size_t(E.RoadNode)].VehicleWaits[int32_t(E.CrossedLeg)]) return false;
	if (Signals[size_t(E.RoadNode)] && Signals[size_t(E.RoadNode)]->GetAspect(12 + int32_t(E.CrossedLeg)) != SignalAspect::Green)
		return false;
	// No vehicle crossing (or committed to cross) this leg's crosswalk.
	const auto& Edges = NetRef.Edges();
	for (int32_t U : Junctions[size_t(E.RoadNode)].Users)
	{
		const SimVehicle& V = Cars[size_t(U)];
		if (V.ResInLeg == E.CrossedLeg || V.ResOutLeg == E.CrossedLeg) return false;
	}
	if (!Signals[size_t(E.RoadNode)])
		for (const SimVehicle& V : Cars)
		{
			// Priority junction: also wait for a gap in approaching traffic on that leg.
			const NetEdge& Ve = Edges[size_t(V.Edge)];
			if (!V.bInJunction && Ve.To == E.RoadNode && Ve.LengthM - V.S < 25.0 && V.V > 1.0 &&
				NetRef.LegToward(E.RoadNode, Ve.From) == E.CrossedLeg)
				return false;
		}
	return true;
}

void CitySim::TickPedestrians(double Dt, const TrafficConditions& C)
{
	(void)C;
	for (size_t I = 0; I < Peds.size(); ++I)
	{
		SimPedestrian& P = Peds[I];
		if (P.Route.empty()) PlanWalk(P);
		const WalkEdge& E = Walk.Edges[size_t(P.Edge)];
		// Step aside / stop for the player.
		if (bPlayer)
		{
			const Pose2 Me = PedestrianPose(I);
			if (Dist(Me.P, PlayerP) < 1.2 && std::hypot(PlayerV.X, PlayerV.Y) > 0.5)
			{
				P.WaitS += Dt;
				continue;
			}
		}
		if (P.bWaiting)
		{
			const WalkEdge& Next = Walk.Edges[size_t(P.Route.front())];
			if (!PedMayCross(Next))
			{
				P.WaitS += Dt;
				continue;
			}
			// Start crossing.
			P.bWaiting = false;
			P.WaitS = 0.0;
			if (Next.RoadNode >= 0) ++Junctions[size_t(Next.RoadNode)].CrossingPeds[int32_t(Next.CrossedLeg)];
		}
		P.S += P.SpeedMs * Dt;
		if (P.S < E.LengthM) continue;
		// Arrived at the end of the edge.
		if (E.bCrossing && E.RoadNode >= 0) --Junctions[size_t(E.RoadNode)].CrossingPeds[int32_t(E.CrossedLeg)];
		const int32_t AtNode = P.bForward ? E.B : E.A;
		P.Route.erase(P.Route.begin());
		if (P.Route.empty())
		{
			++P.Trips;
			++Stats.PedestrianTrips;
			// Turn around along the current edge's node and plan the next walk.
			PlanWalk(P);
			P.Route.erase(P.Route.begin()); // drop the current edge
			if (P.Route.empty())
			{
				P.bForward = !P.bForward;
				P.S = 0.0;
				P.Route = {P.Edge};
				continue;
			}
		}
		const int32_t NextE = P.Route.front();
		const WalkEdge& Ne = Walk.Edges[size_t(NextE)];
		P.Edge = NextE;
		P.bForward = Ne.A == AtNode;
		P.S = 0.0;
		if (Ne.bCrossing)
		{
			// Wait at the kerb until allowed (checked next step, before moving).
			if (!PedMayCross(Ne))
			{
				P.bWaiting = true;
				continue;
			}
			if (Ne.RoadNode >= 0) ++Junctions[size_t(Ne.RoadNode)].CrossingPeds[int32_t(Ne.CrossedLeg)];
		}
	}
	// Safety metric: distance from pedestrians on crossings to vehicle centres.
	for (size_t I = 0; I < Peds.size(); ++I)
	{
		const SimPedestrian& P = Peds[I];
		if (P.bWaiting || !Walk.Edges[size_t(P.Edge)].bCrossing) continue;
		const Pose2 Pp = PedestrianPose(I);
		for (size_t K = 0; K < Cars.size(); ++K)
		{
			const Pose2 Vp = VehiclePose(K);
			const double D = Dist(Pp.P, Vp.P);
			if (D < 30.0) Stats.MinPedVehicleM = (std::min)(Stats.MinPedVehicleM, D);
		}
	}
}
} // namespace genesis
