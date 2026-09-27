//Run-time side of protected cartridges whose ROMs mia has already descrambled: SMA bank switching
//and random number generator, PVC work RAM with its colour packer and bank register, the KOF98
//header overlay, and two bootleg variants.
//
//Ported from MAME src/devices/bus/neogeo/prot_sma.cpp, prot_pvc.cpp, prot_kof98.cpp,
//prot_misc.cpp, boot_misc.cpp and the handler wiring in src/mame/snk/neogeo.cpp
//(license: BSD-3-Clause; copyright-holders: S. Smith, David Haywood, Fabio Priuli, Razoola, Mr.K).

struct Protected : Interface {
  enum class Kind : u32 { Kof98, Kof99, Garou, GarouH, MSlug3, MSlug3A, Kof2000, Pvc, MS5Plus, Kog };

  Protected(Cartridge& cartridge, Kind kind) : Interface(cartridge), kind(kind) {}

  Memory::Readable<n16> prom;
  Memory::Readable<n8 > mrom;
  Memory::Readable<n8 > crom;
  Memory::Readable<n8 > srom;
  Memory::Readable<n8 > vromA;
  Memory::Readable<n8 > vromB;
  Memory::Writable<n16> pvcRam;

  auto load() -> void override {
    Interface::load(prom, "program.rom");
    Interface::load(mrom, "music.rom");
    Interface::load(crom, "character.rom");
    Interface::load(srom, "static.rom");
    Interface::load(vromA, "voice-a.rom");
    Interface::load(vromB, "voice-b.rom");
    if(kind == Kind::Pvc) pvcRam.allocate(0x2000 >> 1, 0);
    if(kind == Kind::Kof98) {
      kof98Header[0] = prom[0x100 >> 1];
      kof98Header[1] = prom[0x102 >> 1];
    }
  }

  auto unload() -> void override {
    prom.reset();
    mrom.reset();
    crom.reset();
    srom.reset();
    vromA.reset();
    vromB.reset();
    pvcRam.reset();
  }

  auto isSma() const -> bool {
    return kind == Kind::Kof99 || kind == Kind::Garou || kind == Kind::GarouH
        || kind == Kind::MSlug3 || kind == Kind::MSlug3A || kind == Kind::Kof2000;
  }

  auto readP(n1 upper, n1 lower, n24 address, n16 data) -> n16 override {
    if(address <= 0x0fffff) {
      if(kind == Kind::Kof98 && address >= 0x000100 && address <= 0x000103) return kof98Read(address);
      //Title language jumper on the King of Gladiator PCB (1 = English).
      if(kind == Kind::Kog && address >= 0x0ffffe) return 0xff01;
      return prom[address >> 1];
    }
    if(address < 0x200000 || address > 0x2fffff) return data;

    if(isSma()) {
      if(address == 0x2fe446) return 0x9a37;
      if(smaRandomAddress(address)) return smaRandom();
    }
    if(kind == Kind::Pvc && address >= 0x2fe000) return pvcRam[(address - 0x2fe000) >> 1];
    if(kind == Kind::MS5Plus && address >= 0x2ffff0) return 0x00a0;
    return prom[(bankBase + (address - 0x200000)) >> 1];
  }

  auto writeP(n1 upper, n1 lower, n24 address, n16 data) -> void override {
    if(address < 0x200000 || address > 0x2fffff) return;

    if(kind == Kind::Kof98 && address == 0x20aaaa) {
      if(data == 0x0090) kof98State = 1;
      if(data == 0x00f0) kof98State = 2;
      return;
    }
    if(kind == Kind::Pvc && address >= 0x2fe000) return pvcWrite(upper, lower, (address - 0x2fe000) >> 1, data);
    if(kind == Kind::MS5Plus && address >= 0x2ffff0) {
      u32 offset = (address - 0x2ffff0) >> 1;
      if(offset == 0 && data == 0x00a0) bankBase = 0xa0;
      else if(offset == 2) bankBase = (data >> 4) * 0x100000;
      return;
    }
    if(isSma() && address == smaBankAddress()) {
      bankBase = smaBankBase(data);
      return;
    }
    if(address >= 0x2ffff0) standardBankSelect(data);
  }

  auto readM(n32 address) -> n8 override { return mrom[address]; }
  auto readC(n32 address) -> n8 override { return crom[address]; }
  auto readS(n32 address) -> n8 override { return srom[address]; }
  auto readVA(n32 address) -> n8 override { return vromA[address]; }
  auto readVB(n32 address) -> n8 override { return vromB ? vromB[address] : vromA[address]; }

  auto power() -> void override {
    bankBase = 0x100000;
    smaRng = 0x2345;
    kof98State = 0;
    for(u32 address : range(pvcRam.size())) pvcRam[address] = 0;
  }

  auto serialize(serializer& s) -> void override {
    s(bankBase);
    s(smaRng);
    s(kof98State);
    if(kind == Kind::Pvc) s(pvcRam);
  }

  //MAME neogeo_base_state::write_banksel.
  auto standardBankSelect(n16 data) -> void {
    u32 size = prom.size() * 2;
    if(size <= 0x100000 && (data & 7)) return;
    u32 bank = data & 7;
    if((bank + 1) * 0x100000 >= size) bank = 0;
    bankBase = (bank + 1) * 0x100000;
  }

  auto kof98Read(n24 address) -> n16 {
    bool first = address < 0x000102;
    if(kof98State == 1) return first ? 0x00c2 : 0x00fd;
    if(kof98State == 2) return first ? 0x4e45 : 0x4f2d;
    return kof98Header[first ? 0 : 1];
  }

  auto smaBankAddress() const -> u32 {
    switch(kind) {
    case Kind::Kof99:   return 0x2ffff0;
    case Kind::Garou:   return 0x2fffc0;
    case Kind::GarouH:  return 0x2fffc0;
    case Kind::MSlug3:  return 0x2fffe4;
    case Kind::MSlug3A: return 0x2fffe4;
    case Kind::Kof2000: return 0x2fffec;
    default:            return 0;
    }
  }

  auto smaRandomAddress(u32 address) const -> bool {
    switch(kind) {
    case Kind::Kof99:   return address == 0x2ffff8 || address == 0x2ffffa;
    case Kind::Garou:   return address == 0x2fffcc || address == 0x2ffff0;
    case Kind::GarouH:  return address == 0x2fffcc || address == 0x2ffff0;
    case Kind::Kof2000: return address == 0x2fffd8 || address == 0x2fffda;
    default:            return false;
    }
  }

  //Correct for KOF99 per MAME; the other SMA games are assumed to share it.
  auto smaRandom() -> n16 {
    u16 old = smaRng;
    u16 newbit = ((smaRng >> 2) ^ (smaRng >> 3) ^ (smaRng >> 5) ^ (smaRng >> 6)
               ^ (smaRng >> 7) ^ (smaRng >> 11) ^ (smaRng >> 12) ^ (smaRng >> 15)) & 1;
    smaRng = (smaRng << 1) | newbit;
    return old;
  }

  static auto bitswap6(u32 value, u32 b5, u32 b4, u32 b3, u32 b2, u32 b1, u32 b0) -> u32 {
    return (value >> b5 & 1) << 5 | (value >> b4 & 1) << 4 | (value >> b3 & 1) << 3
         | (value >> b2 & 1) << 2 | (value >> b1 & 1) << 1 | (value >> b0 & 1);
  }

  auto smaBankBase(n16 sel) const -> u32 {
    static const u32 kof99[64] = {
      0x000000, 0x100000, 0x200000, 0x300000, 0x3cc000, 0x4cc000, 0x3f2000, 0x4f2000,
      0x407800, 0x507800, 0x40d000, 0x50d000, 0x417800, 0x517800, 0x420800, 0x520800,
      0x424800, 0x524800, 0x429000, 0x529000, 0x42e800, 0x52e800, 0x431800, 0x531800,
      0x54d000, 0x551000, 0x567000, 0x592800, 0x588800, 0x581800, 0x599800, 0x594800,
      0x598000,
    };
    static const u32 garou[64] = {
      0x000000, 0x100000, 0x200000, 0x300000, 0x280000, 0x380000, 0x2d0000, 0x3d0000,
      0x2f0000, 0x3f0000, 0x400000, 0x500000, 0x420000, 0x520000, 0x440000, 0x540000,
      0x498000, 0x598000, 0x4a0000, 0x5a0000, 0x4a8000, 0x5a8000, 0x4b0000, 0x5b0000,
      0x4b8000, 0x5b8000, 0x4c0000, 0x5c0000, 0x4c8000, 0x5c8000, 0x4d0000, 0x5d0000,
      0x458000, 0x558000, 0x460000, 0x560000, 0x468000, 0x568000, 0x470000, 0x570000,
      0x478000, 0x578000, 0x480000, 0x580000, 0x488000, 0x588000, 0x490000, 0x590000,
      0x5d0000, 0x5d8000, 0x5e0000, 0x5e8000, 0x5f0000, 0x5f8000, 0x600000,
    };
    static const u32 garouh[64] = {
      0x000000, 0x100000, 0x200000, 0x300000, 0x280000, 0x380000, 0x2d0000, 0x3d0000,
      0x2c8000, 0x3c8000, 0x400000, 0x500000, 0x420000, 0x520000, 0x440000, 0x540000,
      0x598000, 0x698000, 0x5a0000, 0x6a0000, 0x5a8000, 0x6a8000, 0x5b0000, 0x6b0000,
      0x5b8000, 0x6b8000, 0x5c0000, 0x6c0000, 0x5c8000, 0x6c8000, 0x5d0000, 0x6d0000,
      0x458000, 0x558000, 0x460000, 0x560000, 0x468000, 0x568000, 0x470000, 0x570000,
      0x478000, 0x578000, 0x480000, 0x580000, 0x488000, 0x588000, 0x490000, 0x590000,
      0x5d8000, 0x6d8000, 0x5e0000, 0x6e0000, 0x5e8000, 0x6e8000, 0x6e8000, 0x000000,
    };
    static const u32 mslug3[64] = {
      0x000000, 0x020000, 0x040000, 0x060000, 0x070000, 0x090000, 0x0b0000, 0x0d0000,
      0x0e0000, 0x0f0000, 0x120000, 0x130000, 0x140000, 0x150000, 0x180000, 0x190000,
      0x1a0000, 0x1b0000, 0x1e0000, 0x1f0000, 0x200000, 0x210000, 0x240000, 0x250000,
      0x260000, 0x270000, 0x2a0000, 0x2b0000, 0x2c0000, 0x2d0000, 0x300000, 0x310000,
      0x320000, 0x330000, 0x360000, 0x370000, 0x380000, 0x390000, 0x3c0000, 0x3d0000,
      0x400000, 0x410000, 0x440000, 0x450000, 0x460000, 0x470000, 0x4a0000, 0x4b0000,
      0x4c0000,
    };
    static const u32 mslug3a[64] = {
      0x000000, 0x030000, 0x040000, 0x070000, 0x080000, 0x0a0000, 0x0c0000, 0x0e0000,
      0x0f0000, 0x100000, 0x130000, 0x140000, 0x150000, 0x160000, 0x190000, 0x1a0000,
      0x1b0000, 0x1c0000, 0x1f0000, 0x200000, 0x210000, 0x220000, 0x250000, 0x260000,
      0x270000, 0x280000, 0x2b0000, 0x2c0000, 0x2d0000, 0x2e0000, 0x310000, 0x320000,
      0x330000, 0x340000, 0x370000, 0x380000, 0x390000, 0x3a0000, 0x3d0000, 0x3e0000,
      0x400000, 0x410000, 0x440000, 0x450000, 0x460000, 0x470000, 0x4a0000, 0x4b0000,
      0x4c0000,
    };
    static const u32 kof2000[64] = {
      0x000000, 0x100000, 0x200000, 0x300000, 0x3f7800, 0x4f7800, 0x3ff800, 0x4ff800,
      0x407800, 0x507800, 0x40f800, 0x50f800, 0x416800, 0x516800, 0x41d800, 0x51d800,
      0x424000, 0x524000, 0x523800, 0x623800, 0x526000, 0x626000, 0x528000, 0x628000,
      0x52a000, 0x62a000, 0x52b800, 0x62b800, 0x52d000, 0x62d000, 0x52e800, 0x62e800,
      0x618000, 0x619000, 0x61a000, 0x61a800,
    };
    switch(kind) {
    case Kind::Kof99:   return 0x100000 + kof99  [bitswap6(sel,  5, 12, 10,  8,  6, 14)];
    case Kind::Garou:   return 0x100000 + garou  [bitswap6(sel, 12, 14,  6,  7,  9,  5)];
    case Kind::GarouH:  return 0x100000 + garouh [bitswap6(sel, 13, 11,  2, 14,  8,  4)];
    case Kind::MSlug3:  return 0x100000 + mslug3 [bitswap6(sel,  9,  3,  6, 15, 12, 14)];
    case Kind::MSlug3A: return 0x100000 + mslug3a[bitswap6(sel, 11, 12,  6,  1,  3, 15)];
    case Kind::Kof2000: return 0x100000 + kof2000[bitswap6(sel,  5, 10,  3,  7, 14, 15)];
    default:            return bankBase;
    }
  }

  auto pvcWrite(n1 upper, n1 lower, u32 offset, n16 data) -> void {
    n16 value = pvcRam[offset];
    if(upper) value.byte(1) = data.byte(1);
    if(lower) value.byte(0) = data.byte(0);
    pvcRam[offset] = value;

    if(offset == 0xff0) {
      u16 pen = pvcRam[0xff0];
      u8 b = ((pen & 0x000f) << 1) | ((pen & 0x1000) >> 12);
      u8 g = ((pen & 0x00f0) >> 3) | ((pen & 0x2000) >> 13);
      u8 r = ((pen & 0x0f00) >> 7) | ((pen & 0x4000) >> 14);
      u8 s = (pen & 0x8000) >> 15;
      pvcRam[0xff1] = (g << 8) | b;
      pvcRam[0xff2] = (s << 8) | r;
    } else if(offset >= 0xff4 && offset <= 0xff5) {
      u16 gb = pvcRam[0xff4];
      u16 sr = pvcRam[0xff5];
      pvcRam[0xff6] = ((gb & 0x001e) >>  1) | ((gb & 0x1e00) >>  5) | ((sr & 0x001e) <<  7)
                    | ((gb & 0x0001) << 12) | ((gb & 0x0100) <<  5) | ((sr & 0x0001) << 14)
                    | ((sr & 0x0100) <<  7);
    }

    if(offset >= 0xff8) {
      u32 bank = (u16(pvcRam[0xff8]) >> 8) | (u16(pvcRam[0xff9]) << 8);
      pvcRam[0xff8] = (pvcRam[0xff8] & 0xfe00) | 0x00a0;
      pvcRam[0xff9] = pvcRam[0xff9] & 0x7fff;
      bankBase = bank + 0x100000;
    }
  }

  Kind kind;
  n32 bankBase = 0x100000;
  n16 smaRng = 0x2345;
  n8  kof98State;
  n16 kof98Header[2];
};
