struct NeoGeoMVS : System {
  auto name() -> string override { return "Neo Geo MVS"; }
  auto load(string location) -> LoadResult override;
  auto save(string location) -> bool override;
  auto endianSwap(std::vector<u8>&) -> void;
};

//the MVS motherboard carries three ROMs, not one: the 68K BIOS (SP1), the fix layer
//tiles the BIOS draws its own menus with (SFIX), and the Z80 sound program the BIOS
//uses before handing the sound hardware to the cartridge (SM1). REG_BRDFIX/REG_CRTFIX
//switch the fix and music buses between these and the cartridge; without SFIX and SM1
//the BIOS draws its text out of the cartridge's tiles and drives the cartridge's sound
//driver with the BIOS protocol, which is why boot screens appear as garbage.
auto NeoGeoMVS::load(string location) -> LoadResult {
  this->location = locate();
  pak = std::make_shared<vfs::directory>();

  if(location.iendsWith(".zip")) {
    Decode::ZIP archive;
    if(archive.open(location)) {
      for(auto& file : archive.file) {
        auto read = [&]() -> std::vector<u8> {
          auto extracted = archive.extract(file);
          std::vector<u8> memory;
          memory.resize(extracted.size());
          if(!extracted.empty()) memcpy(memory.data(), extracted.data(), extracted.size());
          return memory;
        };
        if(file.name == "sp-45.sp1") {
          auto memory = read();
          endianSwap(memory);  //SP1 dumps are stored byte-reversed
          pak->append("bios.rom", memory);
        }
        if(file.name == "sfix.sfix") {
          pak->append("static.rom", read());
        }
        if(file.name == "sm1.sm1") {
          pak->append("sound.rom", read());
        }
      }
    }
  } else {
    auto bios = Pak::read(location);
    endianSwap(bios);
    if(!bios.empty()) pak->append("bios.rom", bios);
  }

  //only the BIOS itself is mandatory: a board ROM set missing SFIX/SM1 still boots,
  //it just falls back to the cartridge for those buses as ares did previously.
  if(!pak->find("bios.rom")) return romNotFound;

  return successful;
}

auto NeoGeoMVS::save(string location) -> bool {
  return true;
}

auto NeoGeoMVS::endianSwap(std::vector<u8>& memory) -> void {
  for(u32 offset = 0; offset < memory.size(); offset += 2) {
    swap(memory[offset + 0], memory[offset + 1]);
  }
}
