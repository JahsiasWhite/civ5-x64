"""Writes the 16 bytes that package keys are mixed with, read from the player's own game, to a source file."""
import hashlib
import struct
import sys

ADDRESS = 0x00A34180
SHA256 = "5a57110f0077c057ededa46df30debaf85498f59a7ff869e772200a8b05c92bd"


def main(exe, out):
    with open(exe, "rb") as file:
        data = file.read()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    count = struct.unpack_from("<H", data, pe + 6)[0]
    table = pe + 24 + struct.unpack_from("<H", data, pe + 20)[0]
    place = ADDRESS - struct.unpack_from("<I", data, pe + 52)[0]
    key = b""
    for i in range(count):
        _, start, size, offset = struct.unpack_from("<4I", data, table + 40 * i + 8)
        if start <= place < start + size:
            key = data[offset + place - start:][:16]
    if hashlib.sha256(key).hexdigest() != SHA256:
        sys.exit(f"{exe} isn't the version of the game this was made for.")
    with open(out, "w", newline="\n") as file:
        file.write("extern const unsigned char g_akKey_00625440[16] = {%s};\n" % ", ".join(map(str, key)))


main(*sys.argv[1:])
