"""MD2 (RFC 1319) in pure Python, in place of pycryptodome's Crypto.Hash.MD2 for vpmu-patcher on the Steam Frame.

vpmu-patcher's vpxfile signs a table with the MD2 digest VPX checks (GameStg/MAC), through `from Crypto.Hash import MD2`. pycryptodome
has a native extension, and Python's hashlib has no MD2: this module answers that import with the same new() / update() / digest().
It is slow, but a table's signature only covers its information, script and settings, not its images and sounds.
"""

# The substitution table, from the digits of pi (RFC 1319; the same as VPX's src/utils/md2.cpp)
_S = (
    41, 46, 67, 201, 162, 216, 124, 1, 61, 54, 84, 161, 236, 240, 6, 19,
    98, 167, 5, 243, 192, 199, 115, 140, 152, 147, 43, 217, 188, 76, 130, 202,
    30, 155, 87, 60, 253, 212, 224, 22, 103, 66, 111, 24, 138, 23, 229, 18,
    190, 78, 196, 214, 218, 158, 222, 73, 160, 251, 245, 142, 187, 47, 238, 122,
    169, 104, 121, 145, 21, 178, 7, 63, 148, 194, 16, 137, 11, 34, 95, 33,
    128, 127, 93, 154, 90, 144, 50, 39, 53, 62, 204, 231, 191, 247, 151, 3,
    255, 25, 48, 179, 72, 165, 181, 209, 215, 94, 146, 42, 172, 86, 170, 198,
    79, 184, 56, 210, 150, 164, 125, 182, 118, 252, 107, 226, 156, 116, 4, 241,
    69, 157, 112, 89, 100, 113, 135, 32, 134, 91, 207, 101, 230, 45, 168, 2,
    27, 96, 37, 173, 174, 176, 185, 246, 28, 70, 97, 105, 52, 64, 126, 15,
    85, 71, 163, 35, 221, 81, 175, 58, 195, 92, 249, 206, 186, 197, 234, 38,
    44, 83, 13, 110, 133, 40, 132, 9, 211, 223, 205, 244, 65, 129, 77, 82,
    106, 220, 55, 200, 108, 193, 171, 250, 36, 225, 123, 8, 12, 189, 177, 74,
    120, 136, 149, 139, 227, 99, 232, 109, 233, 203, 213, 254, 59, 0, 29, 57,
    242, 239, 183, 14, 102, 88, 208, 228, 166, 119, 114, 248, 235, 117, 75, 10,
    49, 68, 80, 180, 143, 237, 31, 26, 219, 153, 141, 51, 159, 17, 131, 20)

digest_size = 16
block_size = 16


class _MD2:
    def __init__(self, data=None):
        self._state = [0] * 48
        self._checksum = [0] * 16
        self._buffer = b""
        if data:
            self.update(data)

    @staticmethod
    def _blocks(data, state, checksum):
        S = _S
        for offset in range(0, len(data), 16):
            block = data[offset:offset + 16]
            last = checksum[15]
            for j in range(16):
                last = checksum[j] = checksum[j] ^ S[block[j] ^ last]
            for j in range(16):
                b = block[j]
                state[16 + j] = b
                state[32 + j] = b ^ state[j]
            t = 0
            for j in range(18):
                for k in range(48):
                    t = state[k] = state[k] ^ S[t]
                t = (t + j) & 0xFF

    def update(self, data):
        data = self._buffer + bytes(data)
        whole = len(data) - len(data) % 16
        self._blocks(data[:whole], self._state, self._checksum)
        self._buffer = data[whole:]
        return self

    def copy(self):
        other = _MD2()
        other._state, other._checksum, other._buffer = list(self._state), list(self._checksum), self._buffer
        return other

    def digest(self):
        state, checksum = list(self._state), list(self._checksum)
        pad = 16 - len(self._buffer)
        self._blocks(self._buffer + bytes([pad]) * pad, state, checksum)
        self._blocks(bytes(checksum), state, checksum)
        return bytes(state[:16])

    def hexdigest(self):
        return self.digest().hex()


def new(data=None):
    return _MD2(data)
