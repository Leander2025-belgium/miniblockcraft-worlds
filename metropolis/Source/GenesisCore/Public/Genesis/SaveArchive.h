// Versioned, chunked, checksummed save format ("MBLG"). Little-endian on every platform.
// Unknown chunks are skipped, so newer saves stay loadable by older builds where possible
// and older saves are migrated forward.
#pragma once

#include "Genesis/Common.h"
#include "Genesis/Economy.h"
#include "Genesis/Weather.h"
#include <string>
#include <vector>

namespace genesis
{
uint32_t Crc32(const uint8_t* Data, size_t Size, uint32_t Seed = 0);

class ByteWriter
{
public:
	void U8(uint8_t V) { Bytes.push_back(V); }
	void U32(uint32_t V);
	void U64(uint64_t V);
	void I64(int64_t V) { U64(uint64_t(V)); }
	void F64(double V);
	void Str(const std::string& S);
	void Raw(const uint8_t* Data, size_t Size) { Bytes.insert(Bytes.end(), Data, Data + Size); }
	std::vector<uint8_t>& Data() { return Bytes; }
	const std::vector<uint8_t>& Data() const { return Bytes; }

private:
	std::vector<uint8_t> Bytes;
};

class ByteReader
{
public:
	ByteReader(const uint8_t* InData, size_t InSize) : Data(InData), Size(InSize) {}
	bool U8(uint8_t& V);
	bool U32(uint32_t& V);
	bool U64(uint64_t& V);
	bool I64(int64_t& V);
	bool F64(double& V);
	bool Str(std::string& S);
	bool Skip(size_t N);
	size_t Remaining() const { return Size - Pos; }
	size_t Position() const { return Pos; }

private:
	const uint8_t* Data;
	size_t Size;
	size_t Pos = 0;
};

struct InventoryItem
{
	std::string Id;
	int32_t Count = 0;
};

struct OutfitSlot
{
	std::string Slot; // "torso", "legs", "feet", "head", "accessory"
	std::string ItemId;
};

// Everything that defines a game in progress.
struct SaveGameData
{
	// player
	double PosX = 0.0, PosY = 0.0, PosZ = 0.0; // centimetres, Unreal world space (large-world coordinates)
	double Yaw = 0.0;
	double Health = 100.0;
	double Stamina = 100.0;
	bool bFirstPerson = false;
	std::string CurrentVehicleId; // empty = on foot
	std::vector<InventoryItem> Inventory;
	std::vector<OutfitSlot> Outfit;
	// world
	double GameTimeLocalS = 0.0;
	double TimeScale = 30.0;
	uint64_t WorldSeed = 1;
	WeatherState Weather;
	WeatherKind WeatherTarget = WeatherKind::Clear;
	uint64_t WeatherRngState = 0;
	double WeatherNextDecisionS = -1.0;
	// economy
	Cents Money = 0;
	std::vector<Asset> Assets;
	std::vector<Business> Businesses;
	// meta
	std::string SlotName;
	std::string BuildVersion;
};

constexpr uint32_t kSaveVersion = 2; // v1: no inventory/outfit chunk

enum class LoadResult : uint8_t { Ok, BadMagic, BadChecksum, Truncated, TooNew, Corrupt };
const char* LoadResultName(LoadResult R);

std::vector<uint8_t> SerializeSave(const SaveGameData& D, uint32_t Version = kSaveVersion);
LoadResult DeserializeSave(const std::vector<uint8_t>& Bytes, SaveGameData& Out, uint32_t* OutVersion = nullptr);
} // namespace genesis
