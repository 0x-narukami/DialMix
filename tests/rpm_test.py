"""Validate the portable RPM, then independently read its payload through libarchive."""
from pathlib import Path
from struct import unpack_from
import ctypes as c
import gzip
import hashlib
import os
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'packaging'))
from release import tree, put


def decode(raw, pos, region):
    assert raw[pos:pos+8] == bytes.fromhex('8eade80100000000')
    size, length = unpack_from('>2I', raw, pos+8)
    base = pos + 16 + size*16
    end = base + length
    assert unpack_from('>4I', raw, pos+16) == (region, 7, length-16, 16)
    assert unpack_from('>IIiI', raw, end-16) == (region, 7, -16*size, 16)
    result = {}
    for i in range(1, size):
        tag, kind, offset, n = unpack_from('>4I', raw, pos+16+16*i)
        assert tag not in result and 0 <= offset < length-16 and n > 0
        data = raw[base+offset:end-16]
        if kind in (3, 4):
            assert offset % (2 if kind == 3 else 4) == 0
            value = list(unpack_from('>' + str(n) + ('H' if kind == 3 else 'I'), data))
        elif kind == 7:
            value = data[:n]
        else:
            assert kind in (6, 8, 9)
            entries = data.split(b'\0', n)
            assert len(entries) == n + 1
            value = [v.decode() for v in entries[:-1]]
        result[tag] = value
    return end, result


def verify(file, stage):
    data = file.read_bytes()
    assert data.startswith(bytes.fromhex('edabeedb'))
    start, sig = decode(data, 96, 62)
    start = (start + 7) & ~7
    end, fields = decode(data, start, 63)
    assert fields[1000] == ['dialmix'] and fields[1014] == ['MIT'] and fields[1022] == ['x86_64']
    assert sig[272] == [hashlib.sha256(data[start:end]).hexdigest()]
    assert sig[1000] == [len(data)-start]
    assert fields[5092] == [hashlib.sha256(data[end:]).hexdigest()]
    archive = gzip.decompress(data[end:])
    assert fields[5097] == [hashlib.sha256(archive).hexdigest()]
    assert sig[1007] == [len(archive)]
    labels = [fields[1118][idx] + name for idx, name in zip(fields[1116], fields[1117])]
    assert labels == sorted(set(labels))
    expected = {p.relative_to(stage).as_posix() for p in stage.rglob('*') if not p.is_dir()}
    lib = c.CDLL('libarchive.so.13')
    ptr, string, integer = c.c_void_p, c.c_char_p, c.c_int
    def bind(name, result, *args):
        f = getattr(lib, 'archive_' + name)
        f.restype, f.argtypes = result, args
        return f
    handle = bind('read_new', ptr)()
    assert bind('read_support_filter_all', integer, ptr)(handle) >= -20
    assert bind('read_support_format_cpio', integer, ptr)(handle) == 0
    assert bind('read_open_filename', integer, ptr, string, c.c_size_t)(handle, os.fsencode(file), 16384) == 0
    entry = ptr()
    next_item = bind('read_next_header', integer, ptr, c.POINTER(ptr))
    path = bind('entry_pathname', string, ptr)
    symlink = bind('entry_symlink', string, ptr)
    read = bind('read_data', c.c_ssize_t, ptr, ptr, c.c_size_t)
    mode = bind('entry_mode', c.c_uint, ptr)
    for i, label in enumerate(labels):
        assert next_item(handle, c.byref(entry)) == 0
        name = path(entry).decode().removeprefix('./').rstrip('/')
        assert '/' + name == label and '..' not in Path(name).parts
        p = stage / name
        assert mode(entry) == fields[1030][i] == p.lstat().st_mode
        if p.is_dir():
            continue
        expected.remove(name)
        if p.is_symlink():
            assert os.readlink(p) == symlink(entry).decode() == fields[1036][i]
            continue
        size = fields[1028][i]
        buf = c.create_string_buffer(size)
        assert read(handle, buf, size) == size
        assert buf.raw == p.read_bytes(), name
        assert hashlib.sha256(buf.raw).hexdigest() == fields[1035][i]
    assert not expected and next_item(handle, c.byref(entry)) == 1
    assert bind('read_free', integer, ptr)(handle) == 0
    print('RPM metadata, SHA-256, modes, links and', len(labels), 'libarchive entries OK')


if __name__ == '__main__':
    os.umask(0o022)
    with tempfile.TemporaryDirectory() as work:
        stage = Path(work) / 'expected'
        tree(stage)
        put(root/'LICENSE', stage/'usr/share/licenses/dialmix')
        put(root/'THIRD_PARTY_NOTICES.md', stage/'usr/share/doc/dialmix')
        if len(sys.argv) > 1:
            package = Path(sys.argv[1])
        else:
            package = Path(work) / 'portable.rpm'
            subprocess.run([sys.executable, root/'packaging/rpm_v4.py', package], check=True)
        verify(package, stage)
