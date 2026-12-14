# ppm2png.py <in.ppm> <out.png>: P6 PPM -> PNG with the standard library only (the project's venvs have no Pillow). Used by tools\phase2_play_manual.ps1.
import sys, struct, zlib

def main(src, dst):
    with open(src, 'rb') as f:
        data = f.read()
    # header: P6 <w> <h> <max> then one whitespace byte, then the pixels
    parts, i = [], 0
    while len(parts) < 4:
        while data[i:i + 1].isspace():
            i += 1
        if data[i:i + 1] == b'#':
            while data[i:i + 1] != b'\n':
                i += 1
            continue
        j = i
        while not data[j:j + 1].isspace():
            j += 1
        parts.append(data[i:j]); i = j
    i += 1
    if parts[0] != b'P6' or int(parts[3]) != 255:
        raise SystemExit('not an 8-bit P6 file: ' + src)
    w, h = int(parts[1]), int(parts[2])
    pix = data[i:i + 3 * w * h]
    if len(pix) != 3 * w * h:
        raise SystemExit('short file (still being written?): ' + src)
    raw = b''.join(b'\x00' + pix[y * 3 * w:(y + 1) * 3 * w] for y in range(h))
    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b'')
    with open(dst, 'wb') as f:
        f.write(png)

if __name__ == '__main__':
    if len(sys.argv) != 3:
        raise SystemExit('usage: ppm2png.py in.ppm out.png')
    main(sys.argv[1], sys.argv[2])
