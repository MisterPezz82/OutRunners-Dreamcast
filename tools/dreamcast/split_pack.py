# SPDX-License-Identifier: BSD-3-Clause
"""The Dreamcast disc's files from the game's assets pack (runtime/src/assets_pack.c, version 2):
core.assets  the pack without its graphics and samples (their names, each after its length, lengths and places stay), as the game
             built with ASSETS_SAMPLES_ELSEWHERE and ASSETS_LAYOUT_APART reads it
core.layout  the pieces' links and how their values lie, which only the loader reads and lets go
tiles.bin    the 32768 tiles, 256 pens each; sprites.bin, the sprite ROM's 16 MiB of words
pcm.bin      the 8 groups of 0x80000 samples one after another, signed 8-bit, -1 where no sample lies
sounds.bin   the 512 sounds: u32 place, u32 length, u32 whether it is both screens' (make_aica_pcm.py's)
Usage: split_pack.py PACK OUTPUT_FOLDER"""
import hashlib, json, struct, sys
from pathlib import Path

GROUPS, GROUP_SIZE, NAME = 8, 0x80000, 128


def fail(message):
    raise SystemExit(f'Error: {message}')


class Reader:
    def __init__(self, data):
        self.data, self.at = data, 0

    def bytes(self, size):
        """'size' bytes; the padding to 4 after them passed over"""
        end = self.at + size + (4 - size % 4) % 4
        if end > len(self.data):
            fail('the pack is cut short')
        found = self.data[self.at:self.at + size]
        self.at = end
        return found

    def u32(self, most=0xFFFFFFFF):
        value = struct.unpack('<I', self.bytes(4))[0]
        if value > most:
            fail('a count or a size is too large')
        return value


def main():
    if len(sys.argv) != 3:
        fail('Usage: split_pack.py PACK OUTPUT_FOLDER')
    source, out = Path(sys.argv[1]), Path(sys.argv[2])
    if not source.is_file():
        fail('no such pack')
    if out.exists():
        fail('the output folder exists')
    data = source.read_bytes()
    pack = Reader(data)
    if pack.bytes(4) != b'ORAP':
        fail('not an assets pack')
    if pack.u32() != 2:
        fail('a pack of another version')
    tables = pack.u32()
    pack.u32()    # its maker

    # the programs' data: pieces of (address, size, bytes, links, units), then the sound tables' names
    core, layout = bytearray(data[:pack.at]), bytearray()
    for _ in range(2):
        start = pack.at
        pieces = pack.u32(100000)
        core += data[start:pack.at]
        for _ in range(pieces):
            start = pack.at
            pack.u32()
            size = pack.u32(10000000)
            pack.bytes(size)
            middle = pack.at
            pack.bytes(16 * pack.u32(1000000))
            if pack.u32(1):
                pack.bytes(size)
            core += data[start:middle]
            layout += data[middle:pack.at]
    start = pack.at
    for _ in range(pack.u32(100000)):
        pack.u32()
        pack.bytes(pack.u32(100000))
    core += data[start:pack.at]

    present = pack.bytes(4096)
    tiles = bytearray(b'\x0f') * (32768 * 256)
    for tile in range(32768):
        if present[tile >> 3] >> (tile & 7) & 1:
            tiles[tile * 256:tile * 256 + 256] = pack.bytes(256)
    sprites = bytearray(b'\xff') * (16 << 20)
    for _ in range(pack.u32(100000)):
        first, count = pack.u32(), pack.u32()
        if first + count > len(sprites) // 4:
            fail('a sprite block lies past the sprites')
        sprites[first * 4:(first + count) * 4] = pack.bytes(count * 4)
    core += bytes(4096) + struct.pack('<I', 0)

    wavs = []
    count = pack.u32(100000)
    core += struct.pack('<I', count)
    for _ in range(count):
        name = pack.bytes(NAME)
        length = pack.u32(10000000)
        wavs.append(pack.bytes(length))
        name = name.rstrip(b'\0') + b'\0'
        core += struct.pack('<I', len(name)) + name + bytes(-len(name) % 4) + struct.pack('<I', length)
    rest = pack.at
    pcm = bytearray(b'\xff') * (GROUPS * GROUP_SIZE)
    places = [(pack.u32(), pack.u32(len(wavs) - 1)) for _ in range(pack.u32(100000))]
    for place, wav in places:
        # (a sample ends where the ROM's groups do)
        part = wavs[wav][:max(0, len(pcm) - place)]
        pcm[place:place + len(part)] = part
    sounds = bytearray()
    for _ in range(512):
        length, _loop, place = pack.u32(), pack.u32(), pack.u32()
        sounds += struct.pack('<III', place, length, 1 if pack.bytes(9)[8] else 0)
    if pack.at != len(data):
        fail('bytes left over at the end of the pack')
    core += data[rest:]

    out.mkdir(parents=True)
    about = {'tables_version': tables, 'note': 'made from the player\'s own ROM set: not to be shared', 'files': {}}
    for name, content in (('core.assets', core), ('core.layout', layout), ('tiles.bin', tiles), ('sprites.bin', sprites), ('pcm.bin', pcm),
                          ('sounds.bin', sounds)):
        (out / name).write_bytes(content)
        about['files'][name] = {'size': len(content), 'sha256': hashlib.sha256(content).hexdigest()}
    (out / 'metadata.json').write_text(json.dumps(about, indent=2))


if __name__ == '__main__':
    main()
