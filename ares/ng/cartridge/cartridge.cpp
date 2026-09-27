#include <ng/ng.hpp>

namespace ares::NeoGeo {

Cartridge& cartridge = cartridgeSlot.cartridge;
#include "board/board.cpp"
#include "slot.cpp"
#include "serialization.cpp"

auto Cartridge::allocate(Node::Port parent) -> Node::Peripheral {
  return node = parent->append<Node::Peripheral>("Neo Geo Cartridge");
}

auto Cartridge::connect() -> void {
  if(!node->setPak(pak = platform->pak(node))) return;

  information = {};
  information.title = pak->attribute("title");
  information.board = pak->attribute("board");

  using Kind = Board::Protected::Kind;
  auto protectedBoard = [&](Kind kind) { board = std::make_unique<Board::Protected>(*this, kind); };
  auto& name = information.board;
  if(name == "rom_mslugx") board = std::make_unique<Board::MSlugX>(*this);
  if(name == "cmc50_jockeygp") board = std::make_unique<Board::JockeyGP>(*this);
  if(name == "rom_kof98") protectedBoard(Kind::Kof98);
  if(name == "sma_kof99") protectedBoard(Kind::Kof99);
  if(name == "sma_garou") protectedBoard(Kind::Garou);
  if(name == "sma_garouh") protectedBoard(Kind::GarouH);
  if(name == "sma_mslug3") protectedBoard(Kind::MSlug3);
  if(name == "sma_mslug3a") protectedBoard(Kind::MSlug3A);
  if(name == "sma_kof2k") protectedBoard(Kind::Kof2000);
  if(name.beginsWith("pvc_") || name == "boot_svcboot" || name == "boot_svcsplus") protectedBoard(Kind::Pvc);
  if(name == "boot_ms5plus") protectedBoard(Kind::MS5Plus);
  if(name == "boot_kog") protectedBoard(Kind::Kog);
  if(!board) board = std::make_unique<Board::Rom>(*this);
  board->pak = pak;
  board->load();
  board->fixedBankType = fixedBankType(name);
  if(auto fp = pak->read("static.rom")) board->staticSize = fp->size();

  power();
}

//MAME get_fixed_bank_type() of the matching neogeo cart device.
auto Cartridge::fixedBankType(string name) -> u32 {
  if(name == "cmc50_kof2000n" || name == "sma_kof2k" || name == "k2k2_matrim") return 2;
  if(name == "pvc_svc" || name == "pvc_kf2k3" || name == "pvc_kf2k3h") return 2;
  if(name.beginsWith("cmc42_") || name.beginsWith("cmc50_") || name.beginsWith("sma_")) return 1;
  if(name == "pcm2_mslug4" || name == "pcm2_rotd" || name == "pcm2_pnyaa") return 1;
  if(name == "k2k2_samsh5" || name == "k2k2_sams5s" || name == "pvc_mslug5" || name == "boot_ms5plus") return 1;
  return 0;
}

auto Cartridge::disconnect() -> void {
  if(!node || !board) return;
  board->unload();
  board->pak.reset();
  board.reset();
  node.reset();
}

auto Cartridge::save() -> void {
  if(!node) return;
  if(board) board->save();
}

auto Cartridge::power() -> void {
  if(board) board->power();
}

auto Cartridge::readP(n1 upper, n1 lower, n24 address, n16 data) -> n16 {
  if(board) return board->readP(upper, lower, address, data);
  return data;
}

auto Cartridge::writeP(n1 upper, n1 lower, n24 address, n16 data) -> void {
  if(board) return board->writeP(upper, lower, address, data);
}

auto Cartridge::readM(n32 address) -> n8 {
 if(board) return board->readM(address);
 return 0xff;
}

auto Cartridge::readC(n32 address) -> n8 {
  if(board) return board->readC(address);
  return 0xff;
}

auto Cartridge::readS(n32 address) -> n8 {
  if(board) return board->readS(address);
  return 0xff;
}

auto Cartridge::readVA(n32 address) -> n8 {
  if(board) return board->readVA(address);
  return 0xff;
}

auto Cartridge::readVB(n32 address) -> n8 {
  if(board) return board->readVB(address);
  return 0xff;
}

}
