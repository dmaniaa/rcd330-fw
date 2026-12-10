"""Small deterministic FAT32 volumes for the media HMI QEMU scenarios."""
import pathlib
import struct

SECTOR = 512
PARTITION_START = 2048
TOTAL_SECTORS = 129024  # 63 MiB; valid FAT32 cluster count with 1 sector/cluster.
RESERVED = 32
FAT_SECTORS = 1024
DATA_START = RESERVED + 2 * FAT_SECTORS
EOC = 0x0FFFFFFF


def _synchsafe(value):
    return bytes(((value >> 21) & 0x7f, (value >> 14) & 0x7f,
                  (value >> 7) & 0x7f, value & 0x7f))


def _text_frame(frame_id, text, encoding=0, version=3):
    if encoding == 1:
        value = b'\xff\xfe' + text.encode('utf-16le')
        terminator = b'\x00\x00'
    elif encoding == 3:
        value = text.encode('utf-8')
        terminator = b'\x00'
    else:
        value = text.encode('latin-1')
        terminator = b'\x00'
    payload = bytes((encoding,)) + value + terminator
    size = _synchsafe(len(payload)) if version == 4 else struct.pack('>I', len(payload))
    return frame_id.encode('ascii') + size + b'\x00\x00' + payload


def _mp3(title, artist, album, version=3, text_encoding=1):
    frames = b''.join((_text_frame('TIT2', title, text_encoding, version),
                       _text_frame('TPE1', artist, text_encoding, version),
                       _text_frame('TALB', album, text_encoding, version),
                       _text_frame('TLEN', '15000', 0, version)))
    tag = b'ID3' + bytes((version, 0, 0)) + _synchsafe(len(frames)) + frames
    # MPEG-1 Layer III, 128 kbit/s, 44.1 kHz, no CRC. Zero side-info/main-data
    # decodes as silence; frame duration is 1152/44100 seconds.
    frames = []
    for i in range(575):
        # 144 * 128000 / 44100 bytes per frame. The padding bit accounts
        # for the fractional byte without changing the advertised bitrate.
        size = ((i + 1) * 18432000 // 44100) - (i * 18432000 // 44100)
        frames.append(bytes((0xff, 0xfb, 0x90 | ((size - 417) << 1), 0x64)) + bytes(size - 4))
    # Info lives after the first frame's MPEG-1 stereo side information.
    # It gives duration readers a frame count without scanning the file.
    info = struct.pack('>4sIII', b'Info', 3, len(frames), sum(map(len, frames)))
    frames[0] = frames[0][:36] + info + frames[0][36 + len(info):]
    return tag + b''.join(frames)


def _short_name(name):
    if name in ('.', '..'):
        return name.encode('ascii').ljust(11, b' ')
    stem, dot, ext = name.partition('.')
    stem = stem.upper().encode('ascii')[:8].ljust(8, b' ')
    ext = ext.upper().encode('ascii')[:3].ljust(3, b' ')
    return stem + ext


def _dirent(name, attr, cluster=0, size=0):
    entry = bytearray(32)
    entry[:11] = _short_name(name)
    entry[11] = attr
    struct.pack_into('<H', entry, 20, (cluster >> 16) & 0xffff)
    struct.pack_into('<H', entry, 26, cluster & 0xffff)
    struct.pack_into('<I', entry, 28, size)
    return bytes(entry)


def _build(path, layout, root_files=()):
    """Write root files and (directory name, [(file name, bytes)]) entries."""
    image = bytearray((PARTITION_START + TOTAL_SECTORS) * SECTOR)
    mbr = memoryview(image)[:SECTOR]
    mbr[446 + 4] = 0x0c  # FAT32 LBA
    struct.pack_into('<I', mbr, 446 + 8, PARTITION_START)
    struct.pack_into('<I', mbr, 446 + 12, TOTAL_SECTORS)
    mbr[510:512] = b'\x55\xaa'
    volume = PARTITION_START * SECTOR
    bpb = memoryview(image)[volume:volume + SECTOR]
    bpb[0:3] = b'\xeb\x58\x90'
    bpb[3:11] = b'RCD330  '
    struct.pack_into('<H', bpb, 11, SECTOR)
    bpb[13] = 1
    struct.pack_into('<H', bpb, 14, RESERVED)
    bpb[16] = 2
    struct.pack_into('<H', bpb, 17, 0)  # FAT32 has no fixed root directory
    struct.pack_into('<H', bpb, 19, 0)
    bpb[21] = 0xf8
    struct.pack_into('<H', bpb, 22, 0)
    struct.pack_into('<I', bpb, 32, TOTAL_SECTORS)
    struct.pack_into('<I', bpb, 36, FAT_SECTORS)
    struct.pack_into('<H', bpb, 40, 0)
    struct.pack_into('<H', bpb, 42, 0)
    struct.pack_into('<I', bpb, 28, PARTITION_START)
    struct.pack_into('<I', bpb, 44, 2)
    struct.pack_into('<H', bpb, 48, 1)
    struct.pack_into('<H', bpb, 50, 6)
    bpb[64] = 0x80
    bpb[66] = 0x29
    struct.pack_into('<I', bpb, 67, 0x33003536)
    bpb[71:82] = b'RCD330MEDIA'
    bpb[82:90] = b'FAT32   '
    bpb[510:512] = b'\x55\xaa'

    fat = [0] * (FAT_SECTORS * SECTOR // 4)
    fat[0], fat[1], fat[2] = 0x0ffffff8, EOC, EOC
    next_cluster = 3

    def alloc(data):
        nonlocal next_cluster
        chunks = [data[i:i + SECTOR] for i in range(0, len(data), SECTOR)] or [b'']
        first = next_cluster
        chain = list(range(first, first + len(chunks)))
        next_cluster += len(chain)
        for i, cluster in enumerate(chain):
            fat[cluster] = chain[i + 1] if i + 1 < len(chain) else EOC
            offset = volume + (DATA_START + cluster - 2) * SECTOR
            image[offset:offset + len(chunks[i])] = chunks[i]
        return first, len(data)

    root = []
    for dirname, files in layout:
        dir_cluster = next_cluster
        next_cluster += 1
        fat[dir_cluster] = EOC
        entries = [_dirent('.', 0x10, dir_cluster), _dirent('..', 0x10, 2)]
        for filename, contents in files:
            first, size = alloc(contents)
            entries.append(_dirent(filename, 0x20, first, size))
        entries.append(bytes(32))
        offset = volume + (DATA_START + dir_cluster - 2) * SECTOR
        image[offset:offset + min(SECTOR, len(entries) * 32)] = b''.join(entries)[:SECTOR]
        root.append(_dirent(dirname, 0x10, dir_cluster))
    for filename, contents in root_files:
        first, size = alloc(contents)
        root.append(_dirent(filename, 0x20, first, size))
    root.append(bytes(32))
    root_offset = volume + (DATA_START + 2 - 2) * SECTOR
    image[root_offset:root_offset + len(root) * 32] = b''.join(root)

    fat_bytes = struct.pack('<%dI' % len(fat), *fat)
    for index in range(2):
        off = volume + (RESERVED + index * FAT_SECTORS) * SECTOR
        image[off:off + len(fat_bytes)] = fat_bytes
    fsinfo = memoryview(image)[volume + SECTOR:volume + 2 * SECTOR]
    struct.pack_into('<I', fsinfo, 0, 0x41615252)
    struct.pack_into('<I', fsinfo, 484, 0x61417272)
    struct.pack_into('<I', fsinfo, 488, TOTAL_SECTORS - DATA_START - (next_cluster - 2))
    struct.pack_into('<I', fsinfo, 492, next_cluster)
    fsinfo[508:512] = b'\x00\x00\x55\xaa'
    pathlib.Path(path).write_bytes(image)


def make_sd_image(path):
    _build(path, [
        ('ALBUM_A', [('TRACK001.MP3', _mp3('Morning Drive', 'Zoë', 'Album A')),
                     ('TRACK002.MP3', _mp3('Second Track', 'The Band', 'Album A'))]),
        ('ALBUM_B', [('TRACK003.MP3', _mp3('夜のドライブ', '山田', 'Album B')),
                     ('TRACK004.MP3', _mp3('Fourth Track', 'The Band', 'Album B'))]),
    ], [('ROOT0001.MP3', _mp3('Root Selection', 'Test Artist', 'Root Album'))])


def make_usb_image(path):
    _build(path, [('USB_DISK', [('USB00001.MP3', _mp3('USB Track 1', 'USB Artíst', 'USB Album', 4, 3)),
                                ('USB00002.MP3', _mp3('USB Track 2', 'USB Artist', 'USB Album', 4, 3))])])


def make_empty_image(path):
    _build(path, [])
