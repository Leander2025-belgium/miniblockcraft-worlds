#include "Genesis/SaveArchive.h"

#include <cstring>

namespace genesis
{
namespace
{
constexpr uint8_t kMagic[4] = {'M', 'B', 'L', 'G'};
constexpr uint32_t kMaxString = 1u << 20;
constexpr uint32_t kMaxCount = 1u << 20;

uint32_t Tag(const char T[5]) { return uint32_t(uint8_t(T[0])) | uint32_t(uint8_t(T[1])) << 8 | uint32_t(uint8_t(T[2])) << 16 | uint32_t(uint8_t(T[3])) << 24; }

void WriteChunk(ByteWriter& Out, const char T[5], const ByteWriter& Payload)
{
	Out.U32(Tag(T));
	Out.U32(uint32_t(Payload.Data().size()));
	Out.Raw(Payload.Data().data(), Payload.Data().size());
}
} // namespace

uint32_t Crc32(const uint8_t* Data, size_t Size, uint32_t Seed)
{
	uint32_t C = ~Seed;
	for (size_t I = 0; I < Size; ++I)
	{
		C ^= Data[I];
		for (int32_t K = 0; K < 8; ++K) C = (C >> 1) ^ (0xEDB88320u & (0u - (C & 1u)));
	}
	return ~C;
}

void ByteWriter::U32(uint32_t V)
{
	for (int32_t I = 0; I < 4; ++I) Bytes.push_back(uint8_t(V >> (8 * I)));
}
void ByteWriter::U64(uint64_t V)
{
	for (int32_t I = 0; I < 8; ++I) Bytes.push_back(uint8_t(V >> (8 * I)));
}
void ByteWriter::F64(double V)
{
	uint64_t Bits = 0;
	std::memcpy(&Bits, &V, sizeof(Bits));
	U64(Bits);
}
void ByteWriter::Str(const std::string& S)
{
	U32(uint32_t(S.size()));
	Raw(reinterpret_cast<const uint8_t*>(S.data()), S.size());
}

bool ByteReader::U8(uint8_t& V)
{
	if (Remaining() < 1) return false;
	V = Data[Pos++];
	return true;
}
bool ByteReader::U32(uint32_t& V)
{
	if (Remaining() < 4) return false;
	V = 0;
	for (int32_t I = 0; I < 4; ++I) V |= uint32_t(Data[Pos + size_t(I)]) << (8 * I);
	Pos += 4;
	return true;
}
bool ByteReader::U64(uint64_t& V)
{
	if (Remaining() < 8) return false;
	V = 0;
	for (int32_t I = 0; I < 8; ++I) V |= uint64_t(Data[Pos + size_t(I)]) << (8 * I);
	Pos += 8;
	return true;
}
bool ByteReader::I64(int64_t& V)
{
	uint64_t U = 0;
	if (!U64(U)) return false;
	V = int64_t(U);
	return true;
}
bool ByteReader::F64(double& V)
{
	uint64_t Bits = 0;
	if (!U64(Bits)) return false;
	std::memcpy(&V, &Bits, sizeof(V));
	return true;
}
bool ByteReader::Str(std::string& S)
{
	uint32_t N = 0;
	if (!U32(N) || N > kMaxString || Remaining() < N) return false;
	S.assign(reinterpret_cast<const char*>(Data + Pos), N);
	Pos += N;
	return true;
}
bool ByteReader::Skip(size_t N)
{
	if (Remaining() < N) return false;
	Pos += N;
	return true;
}

const char* LoadResultName(LoadResult R)
{
	switch (R)
	{
	case LoadResult::Ok: return "Ok";
	case LoadResult::BadMagic: return "BadMagic";
	case LoadResult::BadChecksum: return "BadChecksum";
	case LoadResult::Truncated: return "Truncated";
	case LoadResult::TooNew: return "TooNew";
	case LoadResult::Corrupt: return "Corrupt";
	}
	return "?";
}

std::vector<uint8_t> SerializeSave(const SaveGameData& D, uint32_t Version)
{
	ByteWriter Body;

	ByteWriter Meta;
	Meta.Str(D.SlotName);
	Meta.Str(D.BuildVersion);
	WriteChunk(Body, "META", Meta);

	ByteWriter Player;
	Player.F64(D.PosX);
	Player.F64(D.PosY);
	Player.F64(D.PosZ);
	Player.F64(D.Yaw);
	Player.F64(D.Health);
	Player.F64(D.Stamina);
	Player.U8(D.bFirstPerson ? 1 : 0);
	Player.Str(D.CurrentVehicleId);
	WriteChunk(Body, "PLYR", Player);

	if (Version >= 2)
	{
		ByteWriter Inv;
		Inv.U32(uint32_t(D.Inventory.size()));
		for (const InventoryItem& I : D.Inventory)
		{
			Inv.Str(I.Id);
			Inv.U32(uint32_t(I.Count));
		}
		Inv.U32(uint32_t(D.Outfit.size()));
		for (const OutfitSlot& O : D.Outfit)
		{
			Inv.Str(O.Slot);
			Inv.Str(O.ItemId);
		}
		WriteChunk(Body, "INVT", Inv);
	}

	ByteWriter World;
	World.F64(D.GameTimeLocalS);
	World.F64(D.TimeScale);
	World.U64(D.WorldSeed);
	const WeatherState& W = D.Weather;
	World.U8(uint8_t(W.Regime));
	const double Fields[] = {W.CloudCover, W.PrecipitationMmH, W.SnowFraction, W.FogDensity, W.VisibilityM, W.WindSpeedMs, W.WindGustMs,
		W.WindDirectionDeg, W.TemperatureC, W.RelativeHumidity, W.SurfaceWetness, W.PuddleAmount, W.SnowDepthCm, W.SnowCover, W.IceRisk};
	World.U32(uint32_t(sizeof(Fields) / sizeof(Fields[0])));
	for (double F : Fields) World.F64(F);
	World.U8(uint8_t(D.WeatherTarget));
	World.U64(D.WeatherRngState);
	World.F64(D.WeatherNextDecisionS);
	WriteChunk(Body, "WRLD", World);

	ByteWriter Eco;
	Eco.I64(D.Money);
	Eco.U32(uint32_t(D.Assets.size()));
	for (const Asset& A : D.Assets)
	{
		Eco.Str(A.Id);
		Eco.I64(A.PurchasePrice);
	}
	Eco.U32(uint32_t(D.Businesses.size()));
	for (const Business& B : D.Businesses)
	{
		Eco.Str(B.Id);
		Eco.I64(B.DailyRevenueBase);
		Eco.I64(B.DailyCosts);
		Eco.U32(uint32_t(B.Level));
		Eco.F64(B.Reputation);
	}
	WriteChunk(Body, "ECON", Eco);

	ByteWriter Out;
	Out.Raw(kMagic, 4);
	Out.U32(Version);
	Out.U32(uint32_t(Body.Data().size()));
	Out.Raw(Body.Data().data(), Body.Data().size());
	Out.U32(Crc32(Out.Data().data(), Out.Data().size()));
	return Out.Data();
}

LoadResult DeserializeSave(const std::vector<uint8_t>& Bytes, SaveGameData& Out, uint32_t* OutVersion)
{
	if (Bytes.size() < 16) return Bytes.size() >= 4 && std::memcmp(Bytes.data(), kMagic, 4) != 0 ? LoadResult::BadMagic : LoadResult::Truncated;
	if (std::memcmp(Bytes.data(), kMagic, 4) != 0) return LoadResult::BadMagic;

	ByteReader Header(Bytes.data() + 4, 8);
	uint32_t Version = 0, BodySize = 0;
	Header.U32(Version);
	Header.U32(BodySize);
	if (size_t(BodySize) + 16 != Bytes.size()) return LoadResult::Truncated;
	ByteReader CrcR(Bytes.data() + Bytes.size() - 4, 4);
	uint32_t Stored = 0;
	CrcR.U32(Stored);
	if (Crc32(Bytes.data(), Bytes.size() - 4) != Stored) return LoadResult::BadChecksum;
	if (Version > kSaveVersion) return LoadResult::TooNew;
	if (OutVersion) *OutVersion = Version;

	SaveGameData D; // defaults fill anything an older version does not contain
	ByteReader R(Bytes.data() + 12, BodySize);
	while (R.Remaining() > 0)
	{
		uint32_t ChunkTag = 0, ChunkSize = 0;
		if (!R.U32(ChunkTag) || !R.U32(ChunkSize) || R.Remaining() < ChunkSize) return LoadResult::Corrupt;
		const size_t End = R.Position() + ChunkSize;
		bool bOk = true;
		if (ChunkTag == Tag("META"))
		{
			bOk = R.Str(D.SlotName) && R.Str(D.BuildVersion);
		}
		else if (ChunkTag == Tag("PLYR"))
		{
			uint8_t Fp = 0;
			bOk = R.F64(D.PosX) && R.F64(D.PosY) && R.F64(D.PosZ) && R.F64(D.Yaw) && R.F64(D.Health) && R.F64(D.Stamina) && R.U8(Fp) &&
				R.Str(D.CurrentVehicleId);
			D.bFirstPerson = Fp != 0;
		}
		else if (ChunkTag == Tag("INVT"))
		{
			uint32_t N = 0;
			bOk = R.U32(N) && N <= kMaxCount;
			for (uint32_t I = 0; bOk && I < N; ++I)
			{
				InventoryItem It;
				uint32_t C = 0;
				bOk = R.Str(It.Id) && R.U32(C);
				It.Count = int32_t(C);
				D.Inventory.push_back(It);
			}
			bOk = bOk && R.U32(N) && N <= kMaxCount;
			for (uint32_t I = 0; bOk && I < N; ++I)
			{
				OutfitSlot O;
				bOk = R.Str(O.Slot) && R.Str(O.ItemId);
				D.Outfit.push_back(O);
			}
		}
		else if (ChunkTag == Tag("WRLD"))
		{
			uint8_t Regime = 0, TargetRegime = 0;
			uint32_t FieldCount = 0;
			bOk = R.F64(D.GameTimeLocalS) && R.F64(D.TimeScale) && R.U64(D.WorldSeed) && R.U8(Regime) && R.U32(FieldCount);
			double F[15] = {};
			for (uint32_t I = 0; bOk && I < FieldCount; ++I)
			{
				double V = 0.0;
				bOk = R.F64(V);
				if (I < 15) F[I] = V; // extra future fields are ignored
			}
			if (bOk && FieldCount >= 15)
			{
				WeatherState& W = D.Weather;
				W.CloudCover = F[0]; W.PrecipitationMmH = F[1]; W.SnowFraction = F[2]; W.FogDensity = F[3]; W.VisibilityM = F[4];
				W.WindSpeedMs = F[5]; W.WindGustMs = F[6]; W.WindDirectionDeg = F[7]; W.TemperatureC = F[8]; W.RelativeHumidity = F[9];
				W.SurfaceWetness = F[10]; W.PuddleAmount = F[11]; W.SnowDepthCm = F[12]; W.SnowCover = F[13]; W.IceRisk = F[14];
			}
			bOk = bOk && R.U8(TargetRegime) && R.U64(D.WeatherRngState) && R.F64(D.WeatherNextDecisionS);
			if (Regime >= uint8_t(WeatherKind::Count) || TargetRegime >= uint8_t(WeatherKind::Count)) bOk = false;
			D.Weather.Regime = WeatherKind(Regime);
			D.WeatherTarget = WeatherKind(TargetRegime);
		}
		else if (ChunkTag == Tag("ECON"))
		{
			uint32_t N = 0;
			bOk = R.I64(D.Money) && R.U32(N) && N <= kMaxCount;
			for (uint32_t I = 0; bOk && I < N; ++I)
			{
				Asset A;
				bOk = R.Str(A.Id) && R.I64(A.PurchasePrice);
				D.Assets.push_back(A);
			}
			bOk = bOk && R.U32(N) && N <= kMaxCount;
			for (uint32_t I = 0; bOk && I < N; ++I)
			{
				Business B;
				uint32_t Level = 0;
				bOk = R.Str(B.Id) && R.I64(B.DailyRevenueBase) && R.I64(B.DailyCosts) && R.U32(Level) && R.F64(B.Reputation);
				B.Level = int32_t(Level);
				D.Businesses.push_back(B);
			}
		}
		// Unknown chunk: skipped below.
		if (!bOk || R.Position() > End) return LoadResult::Corrupt;
		if (!R.Skip(End - R.Position())) return LoadResult::Corrupt;
	}

	// Migration v1 -> v2: v1 had no inventory; every player starts with a phone and a wallet.
	if (Version < 2 && D.Inventory.empty())
	{
		D.Inventory.push_back({"item.smartphone", 1});
		D.Inventory.push_back({"item.wallet", 1});
	}
	Out = D;
	return LoadResult::Ok;
}
} // namespace genesis
