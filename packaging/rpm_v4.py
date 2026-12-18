"""Write an unsigned x86_64 RPM v4 for minimal build hosts without rpmbuild.

Only the script-free DialMix file tree is supported. Format references:
https://rpm.org/docs/latest/manual/format_v4.html
https://rpm.org/docs/latest/manual/format_header.html
"""
from hashlib import md5, sha1, sha256
from pathlib import Path
from struct import pack
import gzip
import os
import re
import sys
import tempfile
import time

from release import root, dist, tree, put

SHORT, INT, STRING, BIN, ARRAY, I18N = 3, 4, 6, 7, 8, 9


def pad(buf, alignment):
    buf.extend(bytes(-len(buf) % alignment))


def header(region, fields):
    data = bytearray()
    indexes = bytearray()
    for tag, (kind, value) in sorted(fields.items()):
        values = value if isinstance(value, list) else [value]
        count = len(values)
        if kind in (SHORT, INT):
            pad(data, 2 if kind == SHORT else 4)
            encoded = pack('>' + ('H' if kind == SHORT else 'I') * count, *values)
        elif kind == BIN:
            encoded, count = value, len(value)
        else:
            encoded = b''.join(item.encode('utf-8') + b'\0' for item in values)
        indexes.extend(pack('>4I', tag, kind, len(data), count))
        data.extend(encoded)
    # The immutable region spans all index entries, including its own.
    index = pack('>4I', region, BIN, len(data), 16) + indexes
    data.extend(pack('>IIiI', region, BIN, -len(index), 16))
    return pack('>8sII', bytes.fromhex('8eade80100000000'), len(index)//16, len(data)) + index + data


def cpio(buf, name, ino, mode, stamp, content):
    path = name.encode() + b'\0'
    fields = (ino, mode, 0, 0, 1, stamp, len(content), 0, 1, 0, 0, len(path), 0)
    buf.extend(b'070701' + ''.join(f'{v:08x}' for v in fields).encode() + path)
    pad(buf, 4)
    buf.extend(content)
    pad(buf, 4)


def package(stage, output):
    spec = (root / 'packaging/dialmix.spec').read_text(encoding='utf-8')
    def prop(name):
        return re.search('^' + name + r':\s+(.+)$', spec, re.M)[1].split('%')[0]
    version, release = prop('Version'), prop('Release')
    nvr = f'dialmix-{version}-{release}'
    stamp = int(os.getenv('SOURCE_DATE_EPOCH', time.time()))
    tree(stage)
    put(root/'LICENSE', stage/'usr/share/licenses/dialmix')
    put(root/'THIRD_PARTY_NOTICES.md', stage/'usr/share/doc/dialmix')
    paths = sorted([p for p in stage.rglob('*') if not p.is_dir() or
                    'dialmix' in p.relative_to(stage).parts],
                   key=lambda p: p.relative_to(stage).as_posix())
    sizes, modes, hashes, links, flags, dirs, indexes = [], [], [], [], [], [], []
    raw = bytearray()
    for i, p in enumerate(paths, 1):
        parent = '/' + p.parent.relative_to(stage).as_posix() + '/'
        if parent not in dirs:
            dirs.append(parent)
        indexes.append(dirs.index(parent))
        mode = p.lstat().st_mode
        link = os.readlink(p) if p.is_symlink() else ''
        content = link.encode() if link else b'' if p.is_dir() else p.read_bytes()
        sizes.append(len(content))
        modes.append(mode)
        links.append(link)
        hashes.append(sha256(content).hexdigest() if not link and p.is_file() else '')
        flags.append(128 if p.name == 'LICENSE' else 2 if p.name == 'THIRD_PARTY_NOTICES.md' else 0)
        cpio(raw, './' + p.relative_to(stage).as_posix(), i, mode, stamp, content)
    cpio(raw, 'TRAILER!!!', 0, 0, 0, b'')
    payload = gzip.compress(raw, compresslevel=9, mtime=0)
    n = len(paths)
    deps = re.findall(r'^Requires:\s+(.+)$', spec, re.M)
    assert deps[0] == 'python3 >= 3.10'
    deps[0] = 'python3'
    deps.extend(['libc.so.6()(64bit)', '/bin/sh'])
    recommendations = re.findall(r'^Recommends:\s+(.+)$', spec, re.M)
    fields = {
        100: (ARRAY, ['C']), 1000: (STRING, 'dialmix'), 1001: (STRING, version),
        1002: (STRING, release), 1004: (I18N, prop('Summary')),
        1005: (I18N, spec.split('%description')[1].split('%prep')[0].strip()),
        1006: (INT, stamp), 1009: (INT, sum(sizes)), 1014: (STRING, prop('License')),
        1016: (I18N, 'Applications/Multimedia'), 1021: (STRING, 'linux'), 1022: (STRING, 'x86_64'),
        1028: (INT, sizes), 1030: (SHORT, modes), 1033: (SHORT, [0]*n),
        1034: (INT, [stamp]*n), 1035: (ARRAY, hashes), 1036: (ARRAY, links),
        1037: (INT, flags), 1039: (ARRAY, ['root']*n), 1040: (ARRAY, ['root']*n),
        1044: (STRING, nvr + '.src.rpm'), 1045: (INT, [0xffffffff]*n),
        1047: (ARRAY, ['dialmix']), 1048: (INT, [12] + [0]*(len(deps)-1)),
        1049: (ARRAY, deps), 1050: (ARRAY, ['3.10'] + ['']*(len(deps)-1)),
        1095: (INT, [1]*n), 1096: (INT, list(range(1, n+1))), 1097: (ARRAY, ['']*n),
        1112: (INT, [8]), 1113: (ARRAY, [version + '-' + release]), 1116: (INT, indexes),
        1117: (ARRAY, [p.name for p in paths]), 1118: (ARRAY, dirs),
        1124: (STRING, 'cpio'), 1125: (STRING, 'gzip'), 1126: (STRING, '9'),
        5011: (INT, 8), 5046: (ARRAY, recommendations), 5047: (ARRAY, ['']*len(recommendations)),
        5048: (INT, [0]*len(recommendations)), 5062: (STRING, 'utf-8'),
        5092: (ARRAY, [sha256(payload).hexdigest()]), 5093: (INT, 8),
        5097: (ARRAY, [sha256(raw).hexdigest()])
    }
    main = header(63, fields)
    # RPM v4 includes legacy non-signature checksums alongside SHA-256.
    sig = bytearray(header(62, {
        269: (STRING, sha1(main, usedforsecurity=False).hexdigest()),
        272: (STRING, sha256(main).hexdigest()),
        1000: (INT, len(main) + len(payload)),
        1004: (BIN, md5(main + payload, usedforsecurity=False).digest()),
        1007: (INT, len(raw))
    }))
    pad(sig, 8)
    lead = pack('>4sBBHH66sHH16s', bytes.fromhex('edabeedb'), 3, 0, 0, 1, nvr.encode(), 1, 5, b'')
    output.write_bytes(lead + sig + main + payload)
    print('Unsigned RPM v4', output, len(paths), 'entries')


if __name__ == '__main__':
    os.umask(0o022)
    with tempfile.TemporaryDirectory() as work:
        package(Path(work), Path(sys.argv[1]) if len(sys.argv) > 1 else dist/'dialmix-4.2-1.x86_64.rpm')
