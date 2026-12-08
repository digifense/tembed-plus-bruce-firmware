#!/usr/bin/env python3
"""Golden tests for the Chameleon Ultra BLE CLI frame codec.

The firmware frame format (see ChameleonUltra source / iChameleonApp):
  request : [0x11, 0xEF] + cmd(be16) + len(be32) + LRC(cmd+len) + data + LRC(data)
  response: same framing, with data = status(be16) + cmd_echo(be16) + dlen(be32) + payload

LRC(x) = (-sum(x)) & 0xFF

Run:  python3 tools/test_chameleon_cli.py
Exit code 0 on success.
"""
import struct
import sys


def lrc(data: bytes) -> int:
    return (-sum(data)) & 0xFF


def build_frame(cmd: int, data: bytes = b"") -> bytes:
    header = b"\x11\xef" + struct.pack(">HI", cmd, len(data))
    return header + bytes([lrc(header[2:])]) + data + bytes([lrc(data)])


def build_response(cmd: int, status: int, echo: int, data: bytes = b"") -> bytes:
    """Build a CU response frame: body = status(be16)+echo(be16)+dlen(be32)+data."""
    body = struct.pack(">HHI", status, echo, len(data)) + data
    return build_frame(cmd, body)


def parse_response(raw: bytes):
    """Mirror of ChameleonCli::parseResponseFrame."""
    FRAME_HEADER_LEN = 9
    if raw is None or len(raw) < FRAME_HEADER_LEN + 1:
        raise ValueError("short")
    if raw[0] != 0x11 or raw[1] != 0xEF:
        raise ValueError("magic")
    if raw[8] != lrc(raw[2:8]):
        raise ValueError("header lrc")
    cmd = struct.unpack(">H", raw[2:4])[0]
    declared = struct.unpack(">I", raw[4:8])[0]
    body_len = len(raw) - FRAME_HEADER_LEN - 1
    if declared != body_len:
        raise ValueError("length mismatch")
    body = raw[FRAME_HEADER_LEN:FRAME_HEADER_LEN + body_len]
    if body[-1] != lrc(body[:-1]):
        raise ValueError("body lrc")
    status = struct.unpack(">H", body[0:2])[0]
    echo = struct.unpack(">H", body[2:4])[0]
    dlen = struct.unpack(">I", body[4:8])[0]
    data = body[8:8 + dlen]
    return cmd, status, echo, data


TESTS = []


def test(fn):
    TESTS.append(fn)
    return fn


@test
def t_lrc():
    assert lrc(b"") == 0x00
    assert lrc(b"\x03\xe9") == ((-0x3F2) & 0xFF) == 0x0E
    # two's complement identity: sum(bytes + [lrc]) % 256 == 0
    for d in (b"\x01", b"\xde\xad\xbe\xef", bytes(range(256))):
        assert (sum(d) + lrc(d)) % 256 == 0


@test
def t_build_battery():
    # GET_BATTERY_INFO (1025), no payload -> matches library writeCommand() output
    f = build_frame(1025)
    assert f.hex(" ") == "11 ef 04 01 00 00 00 00 fb 00", f.hex(" ")
    assert len(f) == 11


@test
def t_build_change_mode_reader():
    # CHANGE_DEVICE_MODE (1001) data=[0x01]
    f = build_frame(1001, b"\x01")
    hdr_lrc = lrc(bytes.fromhex("03 e9 00 00 00 01"))
    assert f == b"\x11\xef\x03\xe9\x00\x00\x00\x01" + bytes([hdr_lrc, 0x01, lrc(b"\x01")])
    assert len(f) == 12


@test
def t_build_enable_slot():
    # SET_SLOT_ENABLE (1006) data=[slot-1, freq, enable] slot=8 HF
    f = build_frame(1006, bytes([7, 2, 1]))
    assert struct.unpack(">H", f[2:4])[0] == 1006
    assert struct.unpack(">I", f[4:8])[0] == 3
    assert f[8] == lrc(f[2:8]) and f[-1] == lrc(f[9:-1])


@test
def t_parse_battery_response():
    # device replies GET_BATTERY_INFO status=SUCCESS(0x68) data=[level, voltage_be16]
    raw = build_response(1025, 0x68, 1025, bytes([87, 0x0F, 0xA0]))
    cmd, status, echo, data = parse_response(raw)
    assert (cmd, status, echo) == (1025, 0x68, 1025)
    assert data == bytes([87, 0x0F, 0xA0])
    assert data[0] == 87  # battery percent


@test
def t_parse_empty_data_response():
    raw = build_response(1001, 0x68, 1001)
    cmd, status, echo, data = parse_response(raw)
    assert (cmd, status, echo, data) == (1001, 0x68, 1001, b"")


@test
def t_parse_error_status():
    # DEVICE_MODE_ERROR = 0x66
    raw = build_response(2000, 0x66, 2000)
    _, status, _, _ = parse_response(raw)
    assert status == 0x66


@test
def t_rejects_bad_magic_and_lrc():
    good = build_response(1025, 0x68, 1025)
    bad_magic = bytearray(good); bad_magic[1] = 0xEE
    bad_lrc = bytearray(good); bad_lrc[8] ^= 0xFF
    bad_body = bytearray(good); bad_body[-1] ^= 0xFF
    short = good[:9]
    for b in (bytes(bad_magic), bytes(bad_lrc), bytes(bad_body), short):
        try:
            parse_response(b)
            raise AssertionError("should have been rejected: " + b.hex())
        except ValueError:
            pass


@test
def t_roundtrip_all_declared_commands():
    cmds = list(range(1000, 1038)) + list(range(2000, 2013)) + [3000, 3001] \
        + list(range(4000, 4031)) + [5000, 5001]
    for c in cmds:
        req = build_frame(c, b"\xAB\xCD")
        assert struct.unpack(">H", req[2:4])[0] == c
        # simulate a response to that command id
        rsp = build_response(c, 0x68, c, b"\xAB\xCD")
        cmd, status, echo, data = parse_response(rsp)
        assert (cmd, status, echo, data) == (c, 0x68, c, b"\xAB\xCD")


def main():
    failed = 0
    for fn in TESTS:
        try:
            fn()
            print(f"PASS {fn.__name__}")
        except Exception as e:
            failed += 1
            print(f"FAIL {fn.__name__}: {e}")
    print(f"{len(TESTS) - failed}/{len(TESTS)} tests passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
