"""
Name:        extract_layout.py
Description: writes runtime/src/extract_layout.c, what the game's first run needs to make its assets pack
             out of the player's ROM set (runtime/src/extract.c), from the folder extract_assets.py writes
             and the pack the game makes of it
Version:     0.2.0
Created:     29-10-2026
Modified:    19-12-2026
Author:      Sebastian Toyos

Usage: py tools/extract_layout.py [ASSETS [PACK [ROM]]]
    ASSETS: the folder extract_assets.py wrote (assets/ if none); PACK: the pack the game makes of it
    (orunners_assets_check --pack ASSETS PACK; ASSETS/../outrunners.assets if none); ROM: the ROM set
    (rom/orunners.zip if none), to tell the bytes the pack holds in place of the ROM's.

Positions, names and the decompilation's numbers only, as assets.json, no byte of the ROM:
- every piece of ASSETS/data/layout.json and ASSETS/sound/data/layout.json but the code (the C replaces it,
  and the game does not load it), with its address, its size and its name, in the layouts' order: the
  pack's pieces;
- the links of their values (runtime/src/assets.c's piece_link), in the pack's order: a function's number,
  an array's index, or a record (whose pointer is the ROM's own, so the table leaves it out), and how many
  bytes of the value the piece holds in place of the ROM's;
- the other bytes the pieces hold in place of the ROM's (the devices' places of setups' values), as values;
- where the pieces' values lie (their units: runs of values of a width, "4x30 2 1x3"), for those wider than
  a byte;
- the sound program's names (sound/data/names.txt's, as the pack has them), by which the sound finds its tables;
- the stretches of the sprite chips' words the pack keeps (its blocks), and the samples of pcm_samples.txt.
The table follows the assets: when they change (symbols.txt, sound_symbols.txt, src/ram.h, read_crossings.txt,
asset_links.txt, the decompilation's tables), extract_assets.py, the pack and then this write it again, and
orunners_assets_check compares the first run's pack with the folder's. It checks that the ROM's bytes, the
links and the values give the pack's pieces back, and writes the file only when its table changes.
"""
import json
import re
import textwrap
import struct
import sys
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import orunners_rom  # noqa: E402

TARGET = ROOT / "runtime" / "src" / "extract_layout.c"
REGIONS = [("program", "data", "the V70's program space"), ("sound", "sound/data", "the sound program's chip")]
LINK_RECORD = 1
TILE_COUNT = 0x8000
SOUNDS = 0x200
WAV_NAME = 128

HEADER = """/**
 *    Name:        extract_layout.c
 *    Description: what the first run needs to make its assets pack out of the player's ROM set (extract.c),
 *                 without a byte of the ROM
 *    Version:     0.2.0
 *    Created:     29-10-2026
 *    Modified:    {modified}
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    Written by tools/extract_layout.py from the folder extract_assets.py writes and the pack the game makes of
 *    it: positions, names and the decompilation's numbers only, as assets.json, no byte of the ROM. Each
 *    region's pieces in the order of their addresses, the code left out (the C replaces it); their links and
 *    the values they hold in place of the ROM's, in the pack's order; the sprite words the pack keeps; the
 *    samples of pcm_samples.txt.
 */
"""


def is_code(piece_format):
    """Whether a piece of this format is code: the game does not load it (runtime/src/assets.c is_code)."""
    return piece_format == "kept" or piece_format.endswith("_code")


class Pack:
    """An assets pack's bytes, read in order (runtime/src/assets_pack.c's format)."""

    def __init__(self, path):
        self.bytes = Path(path).read_bytes()
        self.at = 0
        if self.take(4) != b"ORAP" or self.u32() != 2:
            raise SystemExit(f"{path}: not an assets pack of version 2")
        self.u32()    # (the game's tables)
        self.u32()    # (its maker's: 0 from a folder)

    def u32(self):
        value = struct.unpack_from("<I", self.bytes, self.at)[0]
        self.at += 4
        return value

    def take(self, size):
        data = self.bytes[self.at:self.at + size]
        self.at += size + (4 - size % 4) % 4
        return data


def layout_pieces(assets, folder):
    """The layout's pieces but the code: (address, size, name) in its order."""
    layout = json.loads((assets / folder / "layout.json").read_text(encoding="ascii"))
    pieces = []
    for piece in layout["pieces"]:
        if is_code(piece.get("format", "")):
            continue
        if not re.fullmatch(r"[A-Za-z0-9_.]+", piece["name"]):
            raise SystemExit(f"{folder}/layout.json: a name this table cannot hold: {piece['name']!r}")
        pieces.append((int(piece["address"], 16), piece["size"], piece["name"]))
    return pieces


def written_width(data, rom, at, value):
    """How many bytes of 'value' (little endian) the piece holds at 'at' in place of the ROM's: 4, 2 or 0."""
    for width in (4, 2):
        if at + width <= len(data) and data[at:at + width] == value.to_bytes(4, "little")[:width] \
                and data[at:at + width] != rom[at:at + width]:
            return width
    return 0


def unit_runs(units, name):
    """A piece's units (runtime/src/assets.c's UNIT: each byte's value's width and its place in it, 0 a byte of its
    own) as runs of values of one width: "W" or "WxN", W the width, N how many; checked by making them again."""
    widths, at = [], 0
    while at < len(units):
        width = units[at] >> 4 if units[at] else 1
        if width < 1 or bytes(units[at:at + width]) != (bytes([0]) if width == 1 else bytes((width << 4) | place for place in range(width))):
            raise SystemExit(f"{name}+{at:X}: units this table cannot hold")
        widths.append(width)
        at += width
    runs = []
    for width in widths:
        if runs and runs[-1][0] == width:
            runs[-1][1] += 1
        else:
            runs.append([width, 1])
    return " ".join(f"{width}" if count == 1 else f"{width}x{count}" for width, count in runs)


def region_tables(region, where, folder, pieces, pack, rom):
    """The region's pieces, links, values and units (C lines), checked against the pack's pieces and the ROM."""
    count = pack.u32()
    if count != len(pieces):
        raise SystemExit(f"the pack has {count} pieces of {where}, {folder}/layout.json {len(pieces)}")
    links, values, units = [], [], []
    for index, (address, size, name) in enumerate(pieces):
        if (pack.u32(), pack.u32()) != (address, size):
            raise SystemExit(f"the pack's piece {index} of {where} is not {name} ({address:06X}, {size:X})")
        data = pack.take(size)
        original = rom[address:address + size]
        made = bytearray(original)
        for _ in range(pack.u32()):
            at, what, of, value = pack.u32(), pack.u32(), pack.u32(), pack.u32()
            if what == LINK_RECORD:
                if value != struct.unpack_from("<I", original, at)[0]:
                    raise SystemExit(f"{name}+{at:X}: a record's link that is not the ROM's pointer")
                width, value = 0, 0
            else:
                width = written_width(data, original, at, value)
                made[at:at + width] = value.to_bytes(4, "little")[:width]
            links.append(f"\t{{ {REGIONS.index((region, folder, where))}, {what}, {width}, {index}u, 0x{at:X}u, {of}u, {value}u }},")
        # (what no link writes: values of up to 4 bytes, little endian)
        at = 0
        while at < size:
            if made[at] == data[at]:
                at += 1
                continue
            width = 1
            while width < 4 and at + width < size and made[at + width] != data[at + width]:
                width += 1
            value = int.from_bytes(data[at:at + width], "little")
            made[at:at + width] = data[at:at + width]
            values.append(f"\t{{ {REGIONS.index((region, folder, where))}, {width}, {index}u, 0x{at:X}u, 0x{value:X}u }},")
            at += width
        if bytes(made) != data:
            raise SystemExit(f"{name}: the ROM's bytes, its links and its values do not give the pack's back")
        if pack.u32():
            runs = unit_runs(pack.take(size), name)
            if len(runs) > 60000:
                raise SystemExit(f"{name}: more units than a string of C holds")
            # (100 letters a line, the lines' strings one string to C)
            chunks = textwrap.wrap(runs, 100, break_on_hyphens=False)
            chunks = [chunk + " " for chunk in chunks[:-1]] + chunks[-1:]
            units.append(f"\t{{ {REGIONS.index((region, folder, where))}, {index}u, " + "\n\t\t".join(f'"{chunk}"' for chunk in chunks)
                         + " },")
    lines = [f"/* {where} ({folder}/layout.json) */", f"const extract_piece extract_{region}_pieces[] = {{"]
    lines += [f"\t{{ 0x{address:06X}u, 0x{size:X}u, \"{name}\" }}," for address, size, name in pieces]
    lines += ["};", f"const size_t extract_{region}_piece_count = sizeof(extract_{region}_pieces) / "
                    f"sizeof(extract_{region}_pieces[0]);"]
    return "\n".join(lines) + "\n", links, values, units


def sound_names(pack):
    """The sound program's names the pack holds, in its order (C lines)."""
    names = []
    for _ in range(pack.u32()):
        address, length = pack.u32(), pack.u32()
        name = pack.take(length).rstrip(b"\0").decode("ascii")
        if not re.fullmatch(r"[A-Za-z0-9_.+]+", name):
            raise SystemExit(f"sound/data/names.txt: a name this table cannot hold: {name!r}")
        names.append(f"\t{{ \"{name}\", 0x{address:06X}u }},")
    return names


def media_tables(pack):
    """The sprite blocks the pack keeps (C lines); its tiles and samples are checked by orunners_assets_check."""
    present = pack.take(TILE_COUNT // 8)
    for tile in range(TILE_COUNT):
        if (present[tile // 8] >> (tile % 8)) & 1:
            pack.at += 256
    blocks = []
    for _ in range(pack.u32()):
        first, count = pack.u32(), pack.u32()
        pack.at += count * 4
        blocks.append(f"\t{{ 0x{first:06X}u, 0x{count:X}u }},")
    return blocks


def sample_lines():
    """pcm_samples.txt's samples by their offsets (tools/pcm_samples.py reads them so)."""
    samples = []
    for number, line in enumerate((ROOT / "pcm_samples.txt").read_text(encoding="utf-8").splitlines(), 1):
        words = line.split("#", 1)[0].split()
        if not words or words[0] in ("page", "uses"):
            continue
        offset, length, name = int(words[0], 16), int(words[1], 16), words[2]
        if not re.fullmatch(r"[A-Za-z0-9_./]+", name) or len(name) >= WAV_NAME:
            raise SystemExit(f"pcm_samples.txt: line {number}: a name this table cannot hold: {name!r}")
        samples.append((offset, length, name))
    return [f"\t{{ 0x{offset:06X}u, 0x{length:X}u, \"{name}\" }}," for offset, length, name in sorted(samples)]


def array(kind, name, lines, what):
    comment = textwrap.wrap(f"/* {what} */", 116)
    comment = [comment[0]] + ["   " + line for line in comment[1:]]
    return "\n".join(comment + [f"const {kind} {name}[] = {{"] + lines
                     + ["};", f"const size_t {name[:-1] if name.endswith('s') else name}_count = sizeof({name}) / sizeof({name}[0]);"]) + "\n"


def main():
    assets = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "assets"
    pack = Pack(sys.argv[2] if len(sys.argv) > 2 else assets.parent / "outrunners.assets")
    rom = orunners_rom.load_set(sys.argv[3] if len(sys.argv) > 3 else ROOT / "rom" / "orunners.zip")
    regions = {"program": orunners_rom.build_program(rom), "sound": orunners_rom.build_sound(rom)}
    parts, links, values, units = [], [], [], []
    for region, folder, where in REGIONS:
        part, region_links, region_values, region_units = region_tables(region, where, folder,
                                                                         layout_pieces(assets, folder), pack,
                                                                         regions[region])
        parts.append(part)
        links += region_links
        values += region_values
        units += region_units
    names = sound_names(pack)
    blocks = media_tables(pack)
    body = "#include \"game/extract.h\"\n\n" + "\n".join(parts + [
        array("extract_link", "extract_links", links,
              "the links of the pieces' values, in the pack's order: region (0 the program's, 1 the sound's), what "
              "(assets.c's link_what), how many bytes of the value the piece holds in place of the ROM's, the piece, "
              "where in it, of what, which (a record's: 0, its pointer the ROM's own)"),
        array("extract_value", "extract_values", values,
              "the other values the pieces hold in place of the ROM's: region, how many bytes, the piece, where in "
              "it, the value (little endian)"),
        array("extract_units", "extract_unit_runs", units,
              "where the pieces' values wider than a byte lie, in the pack's order: region, the piece, its values one "
              "after another as runs of values of one width (W or WxN: N of W bytes; 1 a byte of its own)"),
        array("extract_name", "extract_sound_names", names,
              "the sound program's names (sound/data/names.txt's), in the order of the names: name, address"),
        array("extract_block", "extract_sprite_blocks", blocks,
              "the sprite chips' words the pack keeps, by stretches: the first word, how many"),
        array("extract_sample", "extract_samples", sample_lines(),
              "the samples of pcm_samples.txt, by their offsets in the MultiPCM's 4 MB: offset, length, name"),
    ])
    old = TARGET.read_text(encoding="ascii") if TARGET.exists() else ""
    print(f"{len(links)} links, {len(values)} values, {len(units)} pieces' units, {len(names)} sound names, "
          f"{len(blocks)} sprite blocks")
    if old.split(" */\n", 1)[-1] == body:
        print(f"{TARGET.relative_to(ROOT)}: as it was")
        return 0
    TARGET.write_text(HEADER.format(modified=date.today().strftime("%d-%m-%Y")) + body, encoding="ascii",
                      newline="\n")
    print(f"{TARGET.relative_to(ROOT)}: written")
    return 0


if __name__ == "__main__":
    sys.exit(main())
