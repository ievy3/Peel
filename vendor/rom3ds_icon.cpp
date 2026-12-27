// From ievy3/PeeledOS v8.6, ui/src/rom3ds_icon.cpp (MIT).
#include "rnds/RndsRaster.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <zstd.h>

namespace banana
{
	namespace
	{
		constexpr uint64_t Sector = 0x200;
		constexpr size_t IconSide = 48, SmdhSize = 0x36c0, LargeIcon = 0x24c0;

		bool fits(uint64_t offset, uint64_t length, uint64_t size)
		{
			return offset <= size && length <= size - offset;
		}

		uint16_t le16(const uint8_t* p)
		{
			return p[0] | uint16_t(p[1]) << 8;
		}

		uint32_t le32(const uint8_t* p)
		{
			return le16(p) | uint32_t(le16(p + 2)) << 16;
		}

		uint64_t le64(const uint8_t* p)
		{
			return le32(p) | uint64_t(le32(p + 4)) << 32;
		}

		// A Z3DS file wraps independent Zstandard frames and a seek table. Only unpack frames that contain icon data.
		class RomImage
		{
			struct Frame { uint64_t offset, packedOffset; uint32_t size, packedSize; };
			std::ifstream file;
			uint64_t fileSize = 0, imageSize = 0;
			std::vector<Frame> frames;
			std::vector<uint8_t> decoded;
			size_t decodedFrame = size_t(-1);

			bool readFile(uint64_t offset, uint8_t* buffer, size_t length)
			{
				if (!fits(offset, length, fileSize)) return false;
				file.clear();
				file.seekg(static_cast<std::streamoff>(offset));
				return bool(file.read(reinterpret_cast<char*>(buffer), length));
			}

			bool openCompressed(const uint8_t* header)
			{
				const uint64_t headerSize = le16(header + 10);
				const uint64_t firstFrame = headerSize + le32(header + 12);
				const uint64_t packedSize = le64(header + 16);
				if (header[8] != 1 || headerSize < 32 || packedSize < 17 || !fits(firstFrame, packedSize, fileSize)) return false;
				std::array<uint8_t, 9> footer;
				if (!readFile(firstFrame + packedSize - footer.size(), footer.data(), footer.size())) return false;
				const uint32_t frameCount = le32(footer.data());
				if (!frameCount || frameCount > (1u << 17) || (footer[4] & 0x7c) || le32(footer.data() + 5) != 0x8f92eab1) return false;
				const size_t entrySize = (footer[4] & 0x80) ? 12 : 8;
				const size_t tableSize = 8 + frameCount * entrySize + footer.size();
				if (tableSize > packedSize) return false;
				const uint64_t tableOffset = firstFrame + packedSize - tableSize;
				std::vector<uint8_t> table(tableSize - footer.size());
				if (!readFile(tableOffset, table.data(), table.size()) || le32(table.data()) != 0x184d2a5e ||
					le32(table.data() + 4) != tableSize - 8) return false;

				const uint64_t fullSize = le64(header + 24);
				uint64_t offset = 0, packedOffset = firstFrame;
				for (size_t i = 0; i < frameCount; ++i)
				{
					const uint8_t* entry = table.data() + 8 + i * entrySize;
					const uint32_t packed = le32(entry), plain = le32(entry + 4);
					if (!packed || !fits(packedOffset, packed, tableOffset) || !fits(offset, plain, fullSize)) return false;
					if (plain) frames.push_back({ offset, packedOffset, plain, packed });
					packedOffset += packed;
					offset += plain;
				}
				if (offset != fullSize || packedOffset != tableOffset) return false;
				imageSize = fullSize;
				return true;
			}

			bool decodeFrame(size_t index)
			{
				if (index == decodedFrame) return true;
				const Frame& frame = frames[index];
				// The normal Azahar frame is 256 KiB. Avoid large allocations while browsing an unusually packed ROM.
				if (frame.size > (32u << 20) || frame.packedSize > ZSTD_compressBound(frame.size)) return false;
				std::vector<uint8_t> packed(frame.packedSize);
				if (!readFile(frame.packedOffset, packed.data(), packed.size())) return false;
				decodedFrame = size_t(-1);
				decoded.resize(frame.size);
				if (ZSTD_decompress(decoded.data(), decoded.size(), packed.data(), packed.size()) != decoded.size()) return false;
				decodedFrame = index;
				return true;
			}

		public:
			explicit RomImage(const std::string& path) : file(path, std::ios::binary | std::ios::ate)
			{
				const auto length = file.tellg();
				if (length < 0) return;
				fileSize = imageSize = static_cast<uint64_t>(length);
				std::array<uint8_t, 32> header;
				if (readFile(0, header.data(), header.size()) && !std::memcmp(header.data(), "Z3DS", 4))
					if (!openCompressed(header.data())) imageSize = 0;
			}

			uint64_t size() const { return imageSize; }

			bool read(uint64_t offset, uint8_t* buffer, size_t length)
			{
				if (!fits(offset, length, imageSize)) return false;
				if (frames.empty()) return readFile(offset, buffer, length);
				while (length)
				{
					auto it = std::upper_bound(frames.begin(), frames.end(), offset,
						[](uint64_t pos, const Frame& frame) { return pos < frame.offset; });
					const size_t index = std::distance(frames.begin(), it) - 1;
					if (!decodeFrame(index)) return false;
					const size_t start = offset - frames[index].offset;
					const size_t take = std::min(length, decoded.size() - start);
					std::memcpy(buffer, decoded.data() + start, take);
					buffer += take;
					offset += take;
					length -= take;
				}
				return true;
			}
		};

		rnds::Bitmap smdhIcon(RomImage& image, uint64_t offset, uint64_t length, uint32_t* regions)
		{
			std::array<uint8_t, SmdhSize> smdh;
			if (length < smdh.size() || !fits(offset, length, image.size()) ||
				!image.read(offset, smdh.data(), smdh.size()) || std::memcmp(smdh.data(), "SMDH", 4)) return {};
			if (regions) { *regions=le32(smdh.data()+0x2018); return {}; }
			rnds::Bitmap icon;
			icon.w = icon.h = IconSide;
			icon.px.resize(IconSide * IconSide * 4);
			// The 48px SMDH icon uses RGB565, in 8px tiles with Morton order inside each tile.
			for (size_t y = 0; y < IconSide; ++y)
				for (size_t x = 0; x < IconSide; ++x)
				{
					const size_t tile = (y / 8) * (IconSide / 8) + x / 8;
					const size_t pixel = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) |
						((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
					const uint16_t rgb = le16(smdh.data() + LargeIcon + 2 * (tile * 64 + pixel));
					auto* out = icon.px.data() + 4 * (y * IconSide + x);
					const uint8_t r = rgb >> 11, g = (rgb >> 5) & 63, b = rgb & 31;
					out[0] = (r << 3) | (r >> 2);
					out[1] = (g << 2) | (g >> 4);
					out[2] = (b << 3) | (b >> 2);
					out[3] = 255;
				}
			return icon;
		}

		// The application NCCH header: the image itself (CXI) or the first NCSD partition.
		bool ncchHeader(const std::string& path, std::array<uint8_t, Sector>& h)
		{
			RomImage image(path);
			if (!image.read(0, h.data(), h.size())) return false;
			if (!std::memcmp(h.data() + 0x100, "NCSD", 4)) {
				const uint64_t start = le32(h.data() + 0x120) * Sector;
				if (!start || !le32(h.data() + 0x124) || !image.read(start, h.data(), h.size())) return false;
			}
			return !std::memcmp(h.data() + 0x100, "NCCH", 4);
		}
	}

	// Only inspect the selected title when settings open. ZCCI uses the same seek table as icons.
	uint64_t read3dsProgramId(const std::string& path)
	{
		std::array<uint8_t, Sector> h{};
		return ncchHeader(path, h) ? le64(h.data() + 0x118) : 0;
	}

	// Product code, e.g. "CTR-P-ABCE". Printable ASCII up to the first NUL, trailing spaces dropped, otherwise empty.
	// Also returns the program ID from the same header, so one lookup serves both.
	std::string readProductCode(const std::string& path, uint64_t* programId)
	{
		std::array<uint8_t, Sector> h{};
		if (programId) *programId = 0;
		if (!ncchHeader(path, h)) return {};
		if (programId) *programId = le64(h.data() + 0x118);
		std::string code;
		for (size_t i = 0; i < 16 && h[0x150 + i]; ++i)
		{
			if (h[0x150 + i] < 0x20 || h[0x150 + i] > 0x7e) return {};
			code += char(h[0x150 + i]);
		}
		while (!code.empty() && code.back() == ' ') code.pop_back();
		return code;
	}

	static rnds::Bitmap inspectIcon(const std::string& path, uint32_t* regions)
	{
		RomImage image(path);
		std::array<uint8_t, Sector> header;
		if (!image.read(0, header.data(), 44)) return {};
		if (!std::memcmp(header.data(), "3DSX", 4))
		{
			const uint16_t headerSize = le16(header.data() + 4);
			const uint32_t offset = le32(header.data() + 32);
			if (headerSize < 44 || offset < headerSize) return {};
			return smdhIcon(image, offset, le32(header.data() + 36), regions);
		}
		if (!image.read(0, header.data(), header.size())) return {};
		// An NCSD cartridge holds its application NCCH in the first partition. A CXI starts with that NCCH directly.
		uint64_t start = 0, limit = image.size();
		if (!std::memcmp(header.data() + 0x100, "NCSD", 4))
		{
			start = le32(header.data() + 0x120) * Sector;
			const uint64_t declaredSize = le32(header.data() + 0x124) * Sector;
			if (!start || start >= limit || declaredSize < header.size() || !image.read(start, header.data(), header.size())) return {};
			limit = std::min(limit - start, declaredSize);
		}
		if (std::memcmp(header.data() + 0x100, "NCCH", 4) || header[0x18e] > 15) return {};
		const uint64_t units = Sector << header[0x18e];
		limit = std::min(limit, le32(header.data() + 0x104) * units);
		const uint64_t exefs = le32(header.data() + 0x1a0) * units;
		const uint64_t exefsSize = le32(header.data() + 0x1a4) * units;
		if (exefs < Sector || exefsSize < Sector || !fits(exefs, exefsSize, limit) ||
			!image.read(start + exefs, header.data(), header.size())) return {};
		for (size_t entry = 0; entry < 0xa0; entry += 16)
		{
			if (std::memcmp(header.data() + entry, "icon\0\0\0", 8)) continue;
			const uint64_t offset = Sector + le32(header.data() + entry + 8);
			const uint64_t length = le32(header.data() + entry + 12);
			if (fits(offset, length, exefsSize)) return smdhIcon(image, start + exefs + offset, length, regions);
		}
		return {};
	}

    rnds::Bitmap read3dsIcon(const std::string& path) { return inspectIcon(path,nullptr); }
    uint32_t readRegionMask(const std::string& path) {
        uint32_t regions=0;
        inspectIcon(path,&regions);
        return regions;
    }
}
