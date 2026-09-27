// Neo Geo cartridge protection: load-time descrambling of program, sound and graphics ROMs.
//
// Ported from MAME src/devices/bus/neogeo/prot_sma.cpp, prot_pvc.cpp, prot_pcm2.cpp,
// prot_kof2k2.cpp, prot_kof98.cpp and prot_misc.cpp.
//   license: BSD-3-Clause
//   copyright-holders: S. Smith, David Haywood, Fabio Priuli, Razoola, Mr.K
//
// Byte order: MAME runs these routines on a 68000 region already converted to the host's native
// word order, which on every host MAME ships for is little-endian (hence BYTE_XOR_LE(i) == i ^ 1
// throughout the originals). mia keeps the program ROM in 68000 (big-endian) order, so callers
// swap it to little-endian with toLittleEndianWords() first and swap it back afterwards. Word
// access below goes through Words, which spells out little-endian byte composition, so the result
// does not depend on the byte order of the machine running mia.

namespace NeoGeoProt {

template<typename... Bits>
constexpr auto bitswap(u32 value, Bits... bits) -> u32 {
  u32 result = 0;
  ((result = result << 1 | (value >> bits & 1)), ...);
  return result;
}

inline auto swapWordBytes(std::vector<u8>& data) -> void {
  for(size_t i = 0; i + 1 < data.size(); i += 2) std::swap(data[i], data[i + 1]);
}

struct Words {
  u8* data;
  auto operator()(u32 index) const -> u16 { return data[index * 2] | data[index * 2 + 1] << 8; }
  auto set(u32 index, u16 value) const -> void {
    data[index * 2] = value;
    data[index * 2 + 1] = value >> 8;
  }
};

inline auto byteXorLE(u32 index) -> u32 { return index ^ 1; }

inline auto require(std::vector<u8>& data, size_t size) -> void {
  if(data.size() < size) data.resize(size);
}

//---------------------------------------------------------------------------------------------
// SMA (kof99, garou, garouh, mslug3, mslug3a, kof2000)

inline auto smaDataSwap(std::vector<u8>& p, auto swap) -> void {
  Words rom{p.data() + 0x100000};
  for(u32 i = 0; i < 0x800000 / 2; i++) rom.set(i, swap(rom(i)));
}

inline auto smaBankedAddressSwap(std::vector<u8>& p, u32 limit, u32 blockWords, auto swap) -> void {
  Words rom{p.data() + 0x100000};
  std::vector<u16> buffer(blockWords);
  for(u32 i = 0; i < limit / 2; i += blockWords) {
    for(u32 j = 0; j < blockWords; j++) buffer[j] = rom(i + j);
    for(u32 j = 0; j < blockWords; j++) rom.set(i + j, buffer[swap(j)]);
  }
}

inline auto smaFixedRelocate(std::vector<u8>& p, u32 source, auto swap) -> void {
  Words rom{p.data()};
  for(u32 i = 0; i < 0x0c0000 / 2; i++) rom.set(i, rom(source / 2 + swap(i)));
}

inline auto kof99Decrypt68k(std::vector<u8>& p) -> void {
  require(p, 0x900000);
  smaDataSwap(p, [](u32 v) { return bitswap(v, 13,7,3,0,9,4,5,6,1,12,8,14,10,11,2,15); });
  smaBankedAddressSwap(p, 0x600000, 0x800 / 2, [](u32 j) { return bitswap(j, 6,2,4,9,8,3,1,7,0,5); });
  smaFixedRelocate(p, 0x700000, [](u32 i) { return bitswap(i, 18,11,6,14,17,16,5,8,10,12,0,4,3,2,7,9,15,13,1); });
}

inline auto garouDecrypt68k(std::vector<u8>& p) -> void {
  require(p, 0x900000);
  smaDataSwap(p, [](u32 v) { return bitswap(v, 13,12,14,10,8,2,3,1,5,9,11,4,15,0,6,7); });
  smaFixedRelocate(p, 0x710000, [](u32 i) { return bitswap(i, 18,4,5,16,14,7,9,6,13,17,15,3,1,2,12,11,8,10,0); });
  smaBankedAddressSwap(p, 0x800000, 0x8000 / 2, [](u32 j) { return bitswap(j, 9,4,8,3,13,6,2,7,0,12,1,11,10,5); });
}

inline auto garouhDecrypt68k(std::vector<u8>& p) -> void {
  require(p, 0x900000);
  smaDataSwap(p, [](u32 v) { return bitswap(v, 14,5,1,11,7,4,10,15,3,12,8,13,0,2,9,6); });
  smaFixedRelocate(p, 0x7f8000, [](u32 i) { return bitswap(i, 18,5,16,11,2,6,7,17,3,12,8,14,4,0,9,1,10,15,13); });
  smaBankedAddressSwap(p, 0x800000, 0x8000 / 2, [](u32 j) { return bitswap(j, 12,8,1,7,11,3,13,10,6,9,5,4,0,2); });
}

inline auto mslug3Decrypt68k(std::vector<u8>& p) -> void {
  require(p, 0x900000);
  smaDataSwap(p, [](u32 v) { return bitswap(v, 4,11,14,3,1,13,0,7,2,8,12,15,10,9,5,6); });
  smaFixedRelocate(p, 0x5d0000, [](u32 i) { return bitswap(i, 18,15,2,1,13,3,0,9,6,16,4,11,5,7,12,17,14,10,8); });
  smaBankedAddressSwap(p, 0x800000, 0x10000 / 2, [](u32 j) { return bitswap(j, 2,11,0,14,6,4,13,8,9,3,10,7,5,12,1); });
}

inline auto mslug3aDecrypt68k(std::vector<u8>& p) -> void {
  require(p, 0x900000);
  smaDataSwap(p, [](u32 v) { return bitswap(v, 2,11,12,14,9,3,1,4,13,7,6,8,10,15,0,5); });
  smaFixedRelocate(p, 0x5d0000, [](u32 i) { return bitswap(i, 18,1,16,14,7,17,5,8,4,15,6,3,2,0,13,10,12,9,11); });
  smaBankedAddressSwap(p, 0x800000, 0x10000 / 2, [](u32 j) { return bitswap(j, 12,0,11,3,4,13,6,8,14,7,5,2,10,9,1); });
}

inline auto kof2000Decrypt68k(std::vector<u8>& p) -> void {
  require(p, 0x900000);
  smaDataSwap(p, [](u32 v) { return bitswap(v, 12,8,11,3,15,14,7,0,10,13,6,5,9,2,1,4); });
  smaBankedAddressSwap(p, 0x63a000, 0x800 / 2, [](u32 j) { return bitswap(j, 4,1,3,8,6,2,7,0,9,5); });
  smaFixedRelocate(p, 0x73a000, [](u32 i) { return bitswap(i, 18,8,4,15,13,3,14,16,2,6,17,7,12,10,0,5,11,1,9); });
}

//---------------------------------------------------------------------------------------------
// PVC (mslug5, svc, kof2003, kof2003h)

inline auto pvcXorAndSwap(u8* rom, u32 end, const u8* xor2, auto swap) -> void {
  for(u32 i = 0x100000; i < end; i++) rom[i] ^= xor2[byteXorLE(i) % 0x20];
  for(u32 i = 0x100000; i < end; i += 4) {
    u16 rom16 = rom[byteXorLE(i + 1)] | rom[byteXorLE(i + 2)] << 8;
    rom16 = swap(rom16);
    rom[byteXorLE(i + 1)] = rom16 & 0xff;
    rom[byteXorLE(i + 2)] = rom16 >> 8;
  }
}

// Shared tail of mslug5 and svc: descramble in place, then move the last megabyte to 0x100000.
inline auto pvcDescramble8(std::vector<u8>& p, auto bankSwap, u32 midXor, auto midSwap) -> void {
  u8* rom = p.data();
  std::vector<u8> buf(0x800000);
  memcpy(&buf[0], rom, 0x800000);
  for(u32 i = 0; i < 0x0100000 / 0x10000; i++) {
    u32 ofst = (i & 0xf0) + bankSwap(i & 0x0f);
    memcpy(&rom[i * 0x10000], &buf[ofst * 0x10000], 0x10000);
  }
  for(u32 i = 0x100000; i < 0x800000; i += 0x100) {
    u32 ofst = (i & 0xf000ff) + ((i & 0x000f00) ^ midXor) + (midSwap((i & 0x0ff000) >> 12) << 12);
    memcpy(&rom[i], &buf[ofst], 0x100);
  }
  memcpy(&buf[0], rom, 0x800000);
  memcpy(&rom[0x100000], &buf[0x700000], 0x100000);
  memcpy(&rom[0x200000], &buf[0x100000], 0x600000);
}

inline auto mslug5Decrypt68k(std::vector<u8>& p) -> void {
  static const u8 xor1[0x20] = {0xc2,0x4b,0x74,0xfd,0x0b,0x34,0xeb,0xd7,0x10,0x6d,0xf9,0xce,0x5d,0xd5,0x61,0x29,0xf5,0xbe,0x0d,0x82,0x72,0x45,0x0f,0x24,0xb3,0x34,0x1b,0x99,0xea,0x09,0xf3,0x03};
  static const u8 xor2[0x20] = {0x36,0x09,0xb0,0x64,0x95,0x0f,0x90,0x42,0x6e,0x0f,0x30,0xf6,0xe5,0x08,0x30,0x64,0x08,0x04,0x00,0x2f,0x72,0x09,0xa0,0x13,0xc9,0x0b,0xa0,0x3e,0xc2,0x00,0x40,0x2b};
  require(p, 0x800000);
  u8* rom = p.data();
  for(u32 i = 0; i < 0x100000; i++) rom[i] ^= xor1[byteXorLE(i) % 0x20];
  pvcXorAndSwap(rom, 0x800000, xor2, [](u32 v) { return bitswap(v, 15,14,13,12,10,11,8,9,6,7,4,5,3,2,1,0); });
  pvcDescramble8(p, [](u32 v) { return bitswap(v, 7,6,5,4,1,0,3,2); }, 0x00700,
                 [](u32 v) { return bitswap(v, 5,4,7,6,1,0,3,2); });
}

inline auto svcDecrypt68k(std::vector<u8>& p) -> void {
  static const u8 xor1[0x20] = {0x3b,0x6a,0xf7,0xb7,0xe8,0xa9,0x20,0x99,0x9f,0x39,0x34,0x0c,0xc3,0x9a,0xa5,0xc8,0xb8,0x18,0xce,0x56,0x94,0x44,0xe3,0x7a,0xf7,0xdd,0x42,0xf0,0x18,0x60,0x92,0x9f};
  static const u8 xor2[0x20] = {0x69,0x0b,0x60,0xd6,0x4f,0x01,0x40,0x1a,0x9f,0x0b,0xf0,0x75,0x58,0x0e,0x60,0xb4,0x14,0x04,0x20,0xe4,0xb9,0x0d,0x10,0x89,0xeb,0x07,0x30,0x90,0x50,0x0e,0x20,0x26};
  require(p, 0x800000);
  u8* rom = p.data();
  for(u32 i = 0; i < 0x100000; i++) rom[i] ^= xor1[byteXorLE(i) % 0x20];
  pvcXorAndSwap(rom, 0x800000, xor2, [](u32 v) { return bitswap(v, 15,14,13,12,10,11,8,9,6,7,4,5,3,2,1,0); });
  pvcDescramble8(p, [](u32 v) { return bitswap(v, 7,6,5,4,2,3,0,1); }, 0x00a00,
                 [](u32 v) { return bitswap(v, 4,5,6,7,1,0,3,2); });
}

// kof2003 and kof2003h: 9 MiB program with the extra megabyte XORed from the banked area.
inline auto kof2003Common(std::vector<u8>& p, const u8* xor1, const u8* xor2, auto dataSwap,
                          auto bankSwap, u32 midXor, auto midSwap) -> void {
  require(p, 0x900000);
  u8* rom = p.data();
  std::vector<u8> buf(0x900000);
  for(u32 i = 0; i < 0x100000; i++) rom[0x800000 + i] ^= rom[0x100002 | i];
  for(u32 i = 0; i < 0x100000; i++) rom[i] ^= xor1[byteXorLE(i) % 0x20];
  pvcXorAndSwap(rom, 0x800000, xor2, dataSwap);
  for(u32 i = 0; i < 0x0100000 / 0x10000; i++) {
    u32 ofst = (i & 0xf0) + bankSwap(i & 0x0f);
    memcpy(&buf[i * 0x10000], &rom[ofst * 0x10000], 0x10000);
  }
  for(u32 i = 0x100000; i < 0x900000; i += 0x100) {
    u32 ofst = (i & 0xf000ff) + ((i & 0x000f00) ^ midXor) + (midSwap((i & 0x0ff000) >> 12) << 12);
    memcpy(&buf[i], &rom[ofst], 0x100);
  }
  memcpy(&rom[0x000000], &buf[0x000000], 0x100000);
  memcpy(&rom[0x100000], &buf[0x800000], 0x100000);
  memcpy(&rom[0x200000], &buf[0x100000], 0x700000);
}

inline auto kof2003Decrypt68k(std::vector<u8>& p) -> void {
  static const u8 xor1[0x20] = {0x3b,0x6a,0xf7,0xb7,0xe8,0xa9,0x20,0x99,0x9f,0x39,0x34,0x0c,0xc3,0x9a,0xa5,0xc8,0xb8,0x18,0xce,0x56,0x94,0x44,0xe3,0x7a,0xf7,0xdd,0x42,0xf0,0x18,0x60,0x92,0x9f};
  static const u8 xor2[0x20] = {0x2f,0x02,0x60,0xbb,0x77,0x01,0x30,0x08,0xd8,0x01,0xa0,0xdf,0x37,0x0a,0xf0,0x65,0x28,0x03,0xd0,0x23,0xd3,0x03,0x70,0x42,0xbb,0x06,0xf0,0x28,0xba,0x0f,0xf0,0x7a};
  kof2003Common(p, xor1, xor2,
    [](u32 v) { return bitswap(v, 15,14,13,12,5,4,7,6,9,8,11,10,3,2,1,0); },
    [](u32 v) { return bitswap(v, 7,6,5,4,0,1,2,3); }, 0x00800,
    [](u32 v) { return bitswap(v, 4,5,6,7,1,0,3,2); });
}

inline auto kof2003hDecrypt68k(std::vector<u8>& p) -> void {
  static const u8 xor1[0x20] = {0xc2,0x4b,0x74,0xfd,0x0b,0x34,0xeb,0xd7,0x10,0x6d,0xf9,0xce,0x5d,0xd5,0x61,0x29,0xf5,0xbe,0x0d,0x82,0x72,0x45,0x0f,0x24,0xb3,0x34,0x1b,0x99,0xea,0x09,0xf3,0x03};
  static const u8 xor2[0x20] = {0x2b,0x09,0xd0,0x7f,0x51,0x0b,0x10,0x4c,0x5b,0x07,0x70,0x9d,0x3e,0x0b,0xb0,0xb6,0x54,0x09,0xe0,0xcc,0x3d,0x0d,0x80,0x99,0x87,0x03,0x90,0x82,0xfe,0x04,0x20,0x18};
  kof2003Common(p, xor1, xor2,
    [](u32 v) { return bitswap(v, 15,14,13,12,10,11,8,9,6,7,4,5,3,2,1,0); },
    [](u32 v) { return bitswap(v, 7,6,5,4,1,0,3,2); }, 0x00400,
    [](u32 v) { return bitswap(v, 6,7,4,5,0,1,2,3); });
}

//---------------------------------------------------------------------------------------------
// NEO-PCM2 (ADPCM-A sample ROM)

inline auto pcm2Decrypt(std::vector<u8>& v, u32 value) -> void {
  // Moves whole words only, so the result is independent of word byte order.
  u8* rom = v.data();
  u32 words = v.size() / 2;
  std::vector<u8> buffer(value);
  for(u32 i = 0; i + value / 2 <= words; i += value / 2) {
    memcpy(buffer.data(), rom + i * 2, value);
    for(u32 j = 0; j < value / 2; j++) {
      u32 from = j ^ (value / 4);
      rom[(i + j) * 2]     = buffer[from * 2];
      rom[(i + j) * 2 + 1] = buffer[from * 2 + 1];
    }
  }
}

inline auto pcm2Swap(std::vector<u8>& v, u32 value) -> void {
  static const u32 addrs[7][2] = {
    {0x000000,0xa5000}, {0xffce20,0x01000}, {0xfe2cf6,0x4e001}, {0xffac28,0xc2000},
    {0xfeb2c0,0x0a000}, {0xff14ea,0xa7001}, {0xffb440,0x02000}};
  static const u8 xordata[7][8] = {
    {0xf9,0xe0,0x5d,0xf3,0xea,0x92,0xbe,0xef}, {0xc4,0x83,0xa8,0x5f,0x21,0x27,0x64,0xaf},
    {0xc3,0xfd,0x81,0xac,0x6d,0xe7,0xbf,0x9e}, {0xc3,0xfd,0x81,0xac,0x6d,0xe7,0xbf,0x9e},
    {0xcb,0x29,0x7d,0x43,0xd2,0x3a,0xc2,0xb4}, {0x4b,0xa4,0x63,0x46,0xf0,0x91,0xea,0x62},
    {0x4b,0xa4,0x63,0x46,0xf0,0x91,0xea,0x62}};
  require(v, 0x1000000);
  std::vector<u8> buf(v.begin(), v.begin() + 0x1000000);
  u8* src = v.data();
  for(u32 i = 0; i < 0x1000000; i++) {
    u32 j = bitswap(i, 23,22,21,20,19,18,17,0,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,16);
    j ^= addrs[value][1];
    u32 d = (i + addrs[value][0]) & 0xffffff;
    src[j] = buf[d] ^ xordata[value][j & 7];
  }
}

//---------------------------------------------------------------------------------------------
// KOF2002-type block scrambles (kof2002, kf2k2pls, matrim, samsho5, samsh5sp)

inline auto blockSwap(std::vector<u8>& p, u32 base, const u32* sec, u32 count, u32 block) -> void {
  require(p, base + count * block);
  std::vector<u8> dst(p.begin() + base, p.begin() + base + count * block);
  for(u32 i = 0; i < count; i++) memcpy(p.data() + base + i * block, &dst[sec[i]], block);
}

inline auto kof2002Decrypt68k(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x100000,0x280000,0x300000,0x180000,0x000000,0x380000,0x200000,0x080000};
  blockSwap(p, 0x100000, sec, 8, 0x80000);
}

inline auto samsho5Decrypt68k(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x000000,0x080000,0x700000,0x680000,0x500000,0x180000,0x200000,0x480000,
                            0x300000,0x780000,0x600000,0x280000,0x100000,0x580000,0x400000,0x380000};
  blockSwap(p, 0, sec, 16, 0x80000);
}

inline auto samsh5spDecrypt68k(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x000000,0x080000,0x500000,0x480000,0x600000,0x580000,0x700000,0x280000,
                            0x100000,0x680000,0x400000,0x780000,0x200000,0x380000,0x300000,0x180000};
  blockSwap(p, 0, sec, 16, 0x80000);
}

//---------------------------------------------------------------------------------------------
// KOF98

inline auto kof98Decrypt68k(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x000000,0x100000,0x000004,0x100004,0x10000a,0x00000a,0x10000e,0x00000e};
  static const u32 pos[] = {0x000,0x004,0x00a,0x00e};
  require(p, 0x600000);
  u8* src = p.data();
  std::vector<u8> dst(src, src + 0x200000);
  for(u32 i = 0x800; i < 0x100000; i += 0x200) {
    for(u32 j = 0; j < 0x100; j += 0x10) {
      for(u32 k = 0; k < 16; k += 2) {
        memcpy(&src[i+j+k],       &dst[i+j+sec[k/2]+0x100], 2);
        memcpy(&src[i+j+k+0x100], &dst[i+j+sec[k/2]],       2);
      }
      if(i >= 0x080000 && i < 0x0c0000) {
        for(u32 k = 0; k < 4; k++) {
          memcpy(&src[i+j+pos[k]],       &dst[i+j+pos[k]],       2);
          memcpy(&src[i+j+pos[k]+0x100], &dst[i+j+pos[k]+0x100], 2);
        }
      } else if(i >= 0x0c0000) {
        for(u32 k = 0; k < 4; k++) {
          memcpy(&src[i+j+pos[k]],       &dst[i+j+pos[k]+0x100], 2);
          memcpy(&src[i+j+pos[k]+0x100], &dst[i+j+pos[k]],       2);
        }
      }
    }
    memcpy(&src[i+0x000000], &dst[i+0x000000], 2);
    memcpy(&src[i+0x000002], &dst[i+0x100000], 2);
    memcpy(&src[i+0x000100], &dst[i+0x000100], 2);
    memcpy(&src[i+0x000102], &dst[i+0x100100], 2);
  }
  memmove(&src[0x100000], &src[0x200000], 0x400000);
}

//---------------------------------------------------------------------------------------------
// Bootleg cartridges (prot_misc.cpp)

inline auto cxDecrypt(std::vector<u8>& c) -> void {
  std::vector<u8> buf = c;
  for(u32 i = 0; i < c.size() / 0x40; i++) memcpy(&c[i * 0x40], &buf[(i ^ 1) * 0x40], 0x40);
}

inline auto sxDecrypt(std::vector<u8>& s, u32 value) -> void {
  if(value == 1) {
    std::vector<u8> buf = s;
    for(u32 i = 0; i + 0x10 <= s.size(); i += 0x10) {
      memcpy(&s[i], &buf[i + 8], 8);
      memcpy(&s[i + 8], &buf[i], 8);
    }
  } else if(value == 2) {
    for(auto& b : s) b = bitswap(b, 7,6,0,4,3,2,1,5);
  }
}

inline auto kof97oroDecode(std::vector<u8>& p) -> void {
  require(p, 0x500000);
  std::vector<u8> tmp(0x500000);
  for(u32 i = 0; i < 0x500000 / 2; i++) {
    u32 from = i ^ 0x7ffef;
    tmp[i * 2] = p[from * 2];
    tmp[i * 2 + 1] = p[from * 2 + 1];
  }
  memcpy(p.data(), tmp.data(), 0x500000);
}

inline auto kf10thepDecrypt(std::vector<u8>& p) -> void {
  require(p, 0x800000);
  u8* rom = p.data();
  std::vector<u8> buf(0x100000);
  memcpy(&buf[0x000000], &rom[0x060000], 0x20000);
  memcpy(&buf[0x020000], &rom[0x100000], 0x20000);
  memcpy(&buf[0x040000], &rom[0x0e0000], 0x20000);
  memcpy(&buf[0x060000], &rom[0x180000], 0x20000);
  memcpy(&buf[0x080000], &rom[0x020000], 0x20000);
  memcpy(&buf[0x0a0000], &rom[0x140000], 0x20000);
  memcpy(&buf[0x0c0000], &rom[0x0c0000], 0x20000);
  memcpy(&buf[0x0e0000], &rom[0x1a0000], 0x20000);
  // MAME indexes uint16_t pointers here, but memcpy counts bytes: offsets are /2 words, sizes are not.
  memcpy(&buf[0x0002e0], &rom[0x0402e0], 0x6a);
  memcpy(&buf[0x0f92bc], &rom[0x0492bc], 0xb9e);
  memcpy(rom, buf.data(), 0x100000);
  Words w{rom};
  for(u32 i = 0xf92bc / 2; i < 0xf9e58 / 2; i++) {
    if(w(i) == 0x4eb9 && w(i + 1) == 0x0000) w.set(i + 1, 0x000f);
    if(w(i) == 0x4ef9 && w(i + 1) == 0x0000) w.set(i + 1, 0x000f);
  }
  w.set(0x00342 / 2, 0x000f);
  // memmove(&rom[0x100000/2], &rom[0x200000/2], 0x600000) on a uint16_t pointer: byte count.
  memmove(&rom[0x100000], &rom[0x200000], 0x600000);
}

inline auto kf2k5uniDecrypt(std::vector<u8>& p) -> void {
  require(p, 0x800000);
  u8* src = p.data();
  u8 dst[0x80];
  for(u32 i = 0; i < 0x800000; i += 0x80) {
    for(u32 j = 0; j < 0x80; j += 2) {
      u32 ofst = bitswap(j, 0,3,4,5,6,1,2,7);
      memcpy(&dst[j], src + i + ofst, 2);
    }
    memcpy(src + i, dst, 0x80);
  }
  memcpy(src, src + 0x600000, 0x100000);
}

inline auto kf2k5uniSxDecrypt(std::vector<u8>& s) -> void {
  for(u32 i = 0; i < 0x20000 && i < s.size(); i++) s[i] = bitswap(s[i], 4,5,6,7,0,1,2,3);
}

inline auto kf2k5uniMxDecrypt(std::vector<u8>& m) -> void {
  for(u32 i = 0; i < 0x30000 && i < m.size(); i++) m[i] = bitswap(m[i], 4,5,6,7,0,1,2,3);
}

inline auto kof2k4seDecrypt(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x300000,0x200000,0x100000,0x000000};
  blockSwap(p, 0x100000, sec, 4, 0x100000);
}

inline auto lans2004VxDecrypt(std::vector<u8>& v) -> void {
  for(u32 i = 0; i < 0xa00000 && i < v.size(); i++) v[i] = bitswap(v[i], 0,1,5,4,3,2,6,7);
}

inline auto lans2004Decrypt68k(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x3,0x8,0x7,0xc,0x1,0xa,0x6,0xd};
  require(p, 0x600000);
  u8* src = p.data();
  std::vector<u8> dst(0x600000);
  for(u32 i = 0; i < 8; i++) memcpy(&dst[i * 0x20000], src + sec[i] * 0x20000, 0x20000);
  memcpy(&dst[0x0bbb00], src + 0x045b00, 0x001710);
  memcpy(&dst[0x02fff0], src + 0x1a92be, 0x000010);
  memcpy(&dst[0x100000], src + 0x200000, 0x400000);
  memcpy(src, dst.data(), 0x600000);
  Words rom{src};
  for(u32 i = 0xbbb00 / 2; i < 0xbe000 / 2; i++) {
    if((((rom(i) & 0xffbf) == 0x4eb9) || ((rom(i) & 0xffbf) == 0x43b9)) && rom(i + 1) == 0x0000) {
      rom.set(i + 1, 0x000b);
      rom.set(i + 2, rom(i + 2) + 0x6000);
    }
  }
  rom.set(0x2d15c / 2, 0x000b);
  rom.set(0x2d15e / 2, 0xbb00);
  rom.set(0x2d1e4 / 2, 0x6002);
  rom.set(0x2ea7e / 2, 0x6002);
  rom.set(0xbbcd0 / 2, 0x6002);
  rom.set(0xbbdf2 / 2, 0x6002);
  rom.set(0xbbe42 / 2, 0x6002);
}

inline auto samsho5bDecrypt68k(std::vector<u8>& p) -> void {
  u32 size = p.size();
  u8* rom = p.data();
  std::vector<u8> buf(rom, rom + size);
  for(u32 i = 0; i < size / 2; i++) {
    u32 ofst = bitswap(i & 0x000ff, 7,6,5,4,3,0,1,2);
    ofst += (i & 0xfffff00);
    ofst ^= 0x060005;
    memcpy(&rom[i * 2], &buf[ofst * 2], 2);
  }
  memcpy(buf.data(), rom, size);
  memcpy(&rom[0x000000], &buf[0x700000], 0x100000);
  memcpy(&rom[0x100000], &buf[0x000000], 0x700000);
}

inline auto samsho5bVxDecrypt(std::vector<u8>& v) -> void {
  for(auto& b : v) b = bitswap(b, 0,1,5,4,3,2,6,7);
}

inline auto mslug5bVxDecrypt(std::vector<u8>& v) -> void {
  for(u32 i = 1; i < v.size(); i += 2) v[i] = bitswap(v[i], 3,2,4,1,5,0,6,7);
}

inline auto mslug5bCxDecrypt(std::vector<u8>& c) -> void {
  require(c, 0x4000000);
  std::vector<u8> buf = c;
  for(u32 i = 1; i < 128; i += 4) {
    memcpy(&c[i * 0x80000], &buf[(i + 1) * 0x80000], 0x80000);
    memcpy(&c[(i + 1) * 0x80000], &buf[i * 0x80000], 0x80000);
  }
}

inline auto kogDecrypt68k(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x3,0x8,0x7,0xc,0x1,0xa,0x6,0xd};
  require(p, 0x600000);
  u8* src = p.data();
  std::vector<u8> dst(0x600000);
  for(u32 i = 0; i < 8; i++) memcpy(&dst[i * 0x20000], src + sec[i] * 0x20000, 0x20000);
  memcpy(&dst[0x0007a6], src + 0x0407a6, 0x000006);
  memcpy(&dst[0x0007c6], src + 0x0407c6, 0x000006);
  memcpy(&dst[0x0007e6], src + 0x0407e6, 0x000006);
  memcpy(&dst[0x090000], src + 0x040000, 0x004000);
  memcpy(&dst[0x100000], src + 0x200000, 0x400000);
  memcpy(src, dst.data(), 0x600000);
  Words rom{src};
  for(u32 i = 0x90000 / 2; i < 0x94000 / 2; i++) {
    if(((rom(i) & 0xffbf) == 0x4eb9 || rom(i) == 0x43f9) && !rom(i + 1)) rom.set(i + 1, 0x0009);
    if(rom(i) == 0x4eb8) rom.set(i, 0x6100);
  }
  static const u32 patch[][2] = {
    {0x007a8,0x0009},{0x007c8,0x0009},{0x007e8,0x0009},{0x93408,0xf168},{0x9340c,0xfb7a},
    {0x924ac,0x0009},{0x9251c,0x0009},{0x93966,0xffda},{0x93974,0xffcc},{0x93982,0xffbe},
    {0x93990,0xffb0},{0x9399e,0xffa2},{0x939ac,0xff94},{0x939ba,0xff86},{0x939c8,0xff78},
    {0x939d4,0xfa5c},{0x939e0,0xfa50},{0x939ec,0xfa44},{0x939f8,0xfa38},{0x93a04,0xfa2c},
    {0x93a10,0xfa20},{0x93a1c,0xfa14},{0x93a28,0xfa08},{0x93a34,0xf9fc},{0x93a40,0xf9f0},
    {0x93a4c,0xfd14},{0x93a58,0xfd08},{0x93a66,0xf9ca},{0x93a72,0xf9be}};
  for(auto& entry : patch) rom.set(entry[0] / 2, entry[1]);
}

inline auto svcbootDecrypt68k(std::vector<u8>& p) -> void {
  static const u8 sec[] = {0x06,0x07,0x01,0x02,0x03,0x04,0x05,0x00};
  u32 size = p.size();
  u8* src = p.data();
  std::vector<u8> dst(size);
  for(u32 i = 0; i < size / 0x100000; i++) memcpy(&dst[i * 0x100000], &src[sec[i] * 0x100000], 0x100000);
  for(u32 i = 0; i < size / 2; i++) {
    u32 ofst = bitswap(i & 0x0000ff, 7,6,1,0,3,2,5,4);
    ofst += (i & 0xffff00);
    memcpy(&src[i * 2], &dst[ofst * 2], 2);
  }
}

inline auto svcbootCxDecrypt(std::vector<u8>& c) -> void {
  static const u8 idx_tbl[0x10] = {0,1,0,1,2,3,2,3,3,4,3,4,4,5,4,5};
  static const u8 bitswap4_tbl[6][4] = {{3,0,1,2},{2,3,0,1},{1,2,3,0},{0,1,2,3},{3,2,1,0},{3,0,2,1}};
  u32 size = c.size();
  std::vector<u8> dst = c;
  for(u32 i = 0; i < size / 0x80; i++) {
    u32 idx = idx_tbl[(i & 0xf00) >> 8];
    auto& t = bitswap4_tbl[idx];
    u32 ofst = bitswap(i & 0x0000ff, 7,6,5,4, t[3],t[2],t[1],t[0]);
    ofst += (i & 0xfffff00);
    memcpy(&c[i * 0x80], &dst[ofst * 0x80], 0x80);
  }
}

inline auto svcplusDecrypt68k(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x00,0x03,0x02,0x05,0x04,0x01};
  u32 size = p.size();
  u8* src = p.data();
  std::vector<u8> dst(src, src + size);
  for(u32 i = 0; i < size / 2; i++) {
    u32 ofst = bitswap(i & 0xfffff, 0x17,0x16,0x15,0x14,0x13,0x00,0x01,0x02,
                                    0x0f,0x0e,0x0d,0x0c,0x0b,0x0a,0x09,0x08,
                                    0x07,0x06,0x05,0x04,0x03,0x10,0x11,0x12);
    ofst ^= 0x0f0007;
    ofst += (i & 0xff00000);
    memcpy(&src[i * 2], &dst[ofst * 2], 2);
  }
  memcpy(dst.data(), src, size);
  for(u32 i = 0; i < 6; i++) memcpy(&src[i * 0x100000], &dst[sec[i] * 0x100000], 0x100000);
}

inline auto svcplusHack(std::vector<u8>& p) -> void {
  Words{p.data()}.set(0x0f8016 / 2, 0x33c1);
}

inline auto svcplusaDecrypt68k(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x01,0x02,0x03,0x04,0x05,0x00};
  require(p, 0x600000);
  std::vector<u8> dst(p.begin(), p.begin() + 0x600000);
  for(u32 i = 0; i < 6; i++) memcpy(&p[i * 0x100000], &dst[sec[i] * 0x100000], 0x100000);
}

inline auto svcsplusDecrypt68k(std::vector<u8>& p) -> void {
  static const u32 sec[] = {0x06,0x07,0x01,0x02,0x03,0x04,0x05,0x00};
  u32 size = p.size();
  u8* src = p.data();
  std::vector<u8> dst(src, src + size);
  for(u32 i = 0; i < size / 2; i++) {
    u32 ofst = bitswap(i & 0x007fff, 0x0f,0x00,0x08,0x09,0x0b,0x0a,0x0c,0x0d,
                                     0x04,0x03,0x01,0x07,0x06,0x02,0x05,0x0e);
    ofst += (i & 0x078000);
    ofst += sec[(i & 0xf80000) >> 19] << 19;
    memcpy(&src[i * 2], &dst[ofst * 2], 2);
  }
}

inline auto svcsplusHack(std::vector<u8>& p) -> void {
  Words rom{p.data()};
  rom.set(0x9e90 / 2, 0x000f);
  rom.set(0x9e92 / 2, 0xc9c0);
  rom.set(0xa10c / 2, 0x4eb9);
  rom.set(0xa10e / 2, 0x000e);
  rom.set(0xa110 / 2, 0x9750);
}

inline auto kof2002bGfxDecrypt(u8* src, u32 size) -> void {
  static const u8 t[8][6] = {
    {0,8,7,6,2,1},{1,0,8,7,6,2},{2,1,0,8,7,6},{6,2,1,0,8,7},
    {7,6,2,1,0,8},{0,1,2,6,7,8},{2,1,0,6,7,8},{8,0,7,6,2,1}};
  std::vector<u8> dst(0x10000);
  for(u32 i = 0; i + 0x10000 <= size; i += 0x10000) {
    memcpy(dst.data(), src + i, 0x10000);
    for(u32 j = 0; j < 0x200; j++) {
      u32 n = (j & 0x38) >> 3;
      u32 ofst = bitswap(j, 15,14,13,12,11,10,9, t[n][0],t[n][1],t[n][2], 5,4,3, t[n][3],t[n][4],t[n][5]);
      memcpy(src + i + ofst * 128, &dst[j * 128], 128);
    }
  }
}

inline auto kf2k2mpDecrypt(std::vector<u8>& p) -> void {
  require(p, 0x800000);
  u8* src = p.data();
  u8 dst[0x80];
  memmove(src, src + 0x300000, 0x500000);
  for(u32 i = 0; i < 0x800000; i += 0x80) {
    for(u32 j = 0; j < 0x80 / 2; j++) {
      u32 ofst = bitswap(j, 6,7,2,3,4,5,0,1);
      memcpy(dst + j * 2, src + i + ofst * 2, 2);
    }
    memcpy(src + i, dst, 0x80);
  }
}

inline auto kf2k2mp2Decrypt(std::vector<u8>& p) -> void {
  require(p, 0x600000);
  u8* src = p.data();
  std::vector<u8> dst(0x600000);
  memcpy(&dst[0x000000], &src[0x1c0000], 0x040000);
  memcpy(&dst[0x040000], &src[0x140000], 0x080000);
  memcpy(&dst[0x0c0000], &src[0x100000], 0x040000);
  memcpy(&dst[0x100000], &src[0x200000], 0x400000);
  memcpy(src, dst.data(), 0x600000);
}

}
