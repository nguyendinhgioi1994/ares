auto LSPC::render(n9 y) -> void {
  auto output = screen->pixels().data() + y * 320;
  auto backdrop = io.shadow << 16 | pram[io.pramBank << 12 | 0xfff];
  for(u32 x : range(320)) {
    output[x] = backdrop;
  }

  n9 sx = 0;
  n9 sy = 0;
  n6 sh = 0;
  n4 hshrink = ~0;
  n8 vshrink = ~0;

  for(u32 sprite : range(381)) {
    n16 sattributes = vram[0x8000 | sprite];
    n16 yattributes = vram[0x8200 | sprite];
    n16 xattributes = vram[0x8400 | sprite];

    if(auto sticky = yattributes.bit(6)) {
      sx += hshrink + 1;
    } else {
      vshrink = sattributes.bit(0,7);
      sx = xattributes.bit(7,15);
      sh = yattributes.bit(0, 5);
      sy = yattributes.bit(7,15);
    }
    hshrink = sattributes.bit(8,11);

    n9 ry = y - (496 + 16 - sy);
    if(sh == 0) continue;
    if(sh >= 33) sh = 32;  //todo: loop borders when shrinking
    if(sx >= 320 && sx + 15 <= 511) continue;
    if(ry >= sh * 16) continue;

    switch(ry >> 8) {
    case 0: ry = vscale[vshrink][n8( ry)] ^ 0x000; break;
    case 1: ry = vscale[vshrink][n8(~ry)] ^ 0x1ff; break;
    }

    n20 tileNumber = vram[sprite << 6 | ry >> 3 & ~1 | 0];
    n16 attributes = vram[sprite << 6 | ry >> 3 & ~1 | 1];
    n4  hflip      = attributes.bit(0) ? 15 : 0;
    n1  vflip      = attributes.bit(1);
    n2  animate    = attributes.bit(2,3);
    n8  palette    = attributes.bit(8,15);

    tileNumber.bit(16,19) = attributes.bit(4,7);
    if(vflip) ry ^= sh * 16 - 1;
    switch(animate * !animation.disable) {
    case 0: break;
    case 1: tileNumber.bit(0,1) = animation.frame.bit(0,1); break;
    case 2: tileNumber.bit(0,2) = animation.frame.bit(0,2); break;
    case 3: tileNumber.bit(0,2) = animation.frame.bit(0,2); break;
    }

    n13 pramAddress = io.pramBank << 12 | palette << 4;
    n27 tileAddress = (tileNumber << 5 | ry & 15) << 2;

    n16 d0 = cartridge.readC(tileAddress + 0) << 8 | cartridge.readC(tileAddress + 64 + 0) << 0;
    n16 d1 = cartridge.readC(tileAddress + 2) << 8 | cartridge.readC(tileAddress + 64 + 2) << 0;
    n16 d2 = cartridge.readC(tileAddress + 1) << 8 | cartridge.readC(tileAddress + 64 + 1) << 0;
    n16 d3 = cartridge.readC(tileAddress + 3) << 8 | cartridge.readC(tileAddress + 64 + 3) << 0;

    n9  px = 0;
    n4  bx = hflip;
    for(u32 x : range(16)) {
      if(hscale[hshrink][x]) {
        n9 rx = sx + px++;
        if (rx >= 320) continue;

        n4 color;
        color.bit(0) = d0.bit(bx);
        color.bit(1) = d1.bit(bx);
        color.bit(2) = d2.bit(bx);
        color.bit(3) = d3.bit(bx);
        if (color) {
          output[rx] = io.shadow << 16 | pram[pramAddress | color];
        }
      }
      bx += hflip ? -1 : 1;
    }
  }

  //Cartridges with an S ROM larger than 128 KiB page the fix layer (MAME neosprite_base_device::
  //draw_fixed_layer). Type 1 (Garou, Metal Slug 3 and most CMC games) keeps one bank per row in a
  //table written into fix RAM columns 40 and 44; type 2 (KOF2000, SVC, KOF2003) packs two bank bits
  //per tile into the same area.
  const bool cartridgeFix = !(cpu.io.fixSelect == 0 && system.srom);
  const u32 bankType = cartridgeFix && cartridge.board && cartridge.board->staticSize > 0x20000
                     ? cartridge.board->fixedBankType : 0;
  const u32 row = y >> 3;
  u32 rowBank = 0;
  if(bankType == 1) {
    u32 offsets[34] = {};
    u32 bank = 0;
    u32 k = 0;
    u32 line = 0;
    while(line < 32) {
      if(vram[0x7500 + k] == 0x0200 && (vram[0x7580 + k] & 0xff00) == 0xff00) {
        bank = vram[0x7580 + k] & 3;
        offsets[line++] = bank;
      }
      offsets[line++] = bank;
      k += 2;
    }
    rowBank = offsets[(row - 2) & 31] ^ 3;
  }

  for(u32 x : range(320)) {
    n16 attributes  = vram[0x7000 + (x >> 3) * 0x20 + (y >> 3)];
    n12 tileNumber  = attributes.bit( 0,11);
    n4  palette     = attributes.bit(12,15);
    n13 pramAddress = io.pramBank << 12 | palette << 4;
    n17 tileAddress = tileNumber << 5 | x << 2 & 24 ^ 16 | y & 7;
    u32 bank = 0;
    if(bankType == 1) bank = rowBank;
    if(bankType == 2) {
      u32 column = x >> 3;
      bank = ((vram[0x7500 + ((row - 1) & 31) + 32 * (column / 6)] >> (5 - column % 6) * 2) & 3) ^ 3;
    }
    //REG_BRDFIX/REG_CRTFIX select which fix ROM feeds this layer: the MVS board's own
    //SFIX (used for BIOS menus and the service screens) or the cartridge S ROM (used by
    //the game). Ignoring the select draws BIOS text out of the game's tiles.
    n8  tileData    = !cartridgeFix
                    ? system.srom[tileAddress >> 1].byte(tileAddress & 1)
                    : cartridge.readS(bank << 17 | tileAddress);
    n4  color       = tileData >> (x & 1) * 4;
    if(color) {
      output[x] = io.shadow << 16 | pram[pramAddress | color];
    }
  }
}
