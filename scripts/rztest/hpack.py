"""RFC 7541 HPACK decoder and encoder for RetroZilla H2 test server (Card 243).

Implements a full RFC 7541 decoder (static table, FIFO dynamic table with size
updates, integer decoding, and Appendix B Huffman decoding with EOS padding
validation) plus a simple literal-without-indexing encoder.

Python 3 standard library only.
"""

from __future__ import annotations

STATIC_TABLE = (
    (":authority", ""),
    (":method", "GET"),
    (":method", "POST"),
    (":path", "/"),
    (":path", "/index.html"),
    (":scheme", "http"),
    (":scheme", "https"),
    (":status", "200"),
    (":status", "204"),
    (":status", "206"),
    (":status", "304"),
    (":status", "400"),
    (":status", "404"),
    (":status", "500"),
    ("accept-charset", ""),
    ("accept-encoding", "gzip, deflate"),
    ("accept-language", ""),
    ("accept-ranges", ""),
    ("accept", ""),
    ("access-control-allow-origin", ""),
    ("age", ""),
    ("allow", ""),
    ("authorization", ""),
    ("cache-control", ""),
    ("content-disposition", ""),
    ("content-encoding", ""),
    ("content-language", ""),
    ("content-length", ""),
    ("content-location", ""),
    ("content-range", ""),
    ("content-type", ""),
    ("cookie", ""),
    ("date", ""),
    ("etag", ""),
    ("expect", ""),
    ("expires", ""),
    ("from", ""),
    ("host", ""),
    ("if-match", ""),
    ("if-modified-since", ""),
    ("if-none-match", ""),
    ("if-range", ""),
    ("if-unmodified-since", ""),
    ("last-modified", ""),
    ("link", ""),
    ("location", ""),
    ("max-forwards", ""),
    ("proxy-authenticate", ""),
    ("proxy-authorization", ""),
    ("range", ""),
    ("referer", ""),
    ("refresh", ""),
    ("retry-after", ""),
    ("server", ""),
    ("set-cookie", ""),
    ("strict-transport-security", ""),
    ("transfer-encoding", ""),
    ("user-agent", ""),
    ("vary", ""),
    ("via", ""),
    ("www-authenticate", ""),
)

# RFC 7541 Appendix B Huffman code table (256 byte symbols + EOS at 256).
_HUFF_TABLE = (
    (0x1FF8, 13), (0x7FFFD8, 23), (0xFFFFFE2, 28), (0xFFFFFE3, 28),
    (0xFFFFFE4, 28), (0xFFFFFE5, 28), (0xFFFFFE6, 28), (0xFFFFFE7, 28),
    (0xFFFFFE8, 28), (0xFFFFEA, 24), (0x3FFFFFFC, 30), (0xFFFFFE9, 28),
    (0xFFFFFEA, 28), (0x3FFFFFFD, 30), (0xFFFFFEB, 28), (0xFFFFFEC, 28),
    (0xFFFFFED, 28), (0xFFFFFEE, 28), (0xFFFFFEF, 28), (0xFFFFFF0, 28),
    (0xFFFFFF1, 28), (0xFFFFFF2, 28), (0x3FFFFFFE, 30), (0xFFFFFF3, 28),
    (0xFFFFFF4, 28), (0xFFFFFF5, 28), (0xFFFFFF6, 28), (0xFFFFFF7, 28),
    (0xFFFFFF8, 28), (0xFFFFFF9, 28), (0xFFFFFFA, 28), (0xFFFFFFB, 28),
    (0x14, 6), (0x3F8, 10), (0x3F9, 10), (0xFFA, 12),
    (0x1FF9, 13), (0x15, 6), (0xF8, 8), (0x7FA, 11),
    (0x3FA, 10), (0x3FB, 10), (0xF9, 8), (0x7FB, 11),
    (0xFA, 8), (0x16, 6), (0x17, 6), (0x18, 6),
    (0x0, 5), (0x1, 5), (0x2, 5), (0x19, 6),
    (0x1A, 6), (0x1B, 6), (0x1C, 6), (0x1D, 6),
    (0x1E, 6), (0x1F, 6), (0x5C, 7), (0xFB, 8),
    (0x7FFC, 15), (0x20, 6), (0xFFB, 12), (0x3FC, 10),
    (0x1FFA, 13), (0x21, 6), (0x5D, 7), (0x5E, 7),
    (0x5F, 7), (0x60, 7), (0x61, 7), (0x62, 7),
    (0x63, 7), (0x64, 7), (0x65, 7), (0x66, 7),
    (0x67, 7), (0x68, 7), (0x69, 7), (0x6A, 7),
    (0x6B, 7), (0x6C, 7), (0x6D, 7), (0x6E, 7),
    (0x6F, 7), (0x70, 7), (0x71, 7), (0x72, 7),
    (0xFC, 8), (0x73, 7), (0xFD, 8), (0x1FFB, 13),
    (0x7FFF0, 19), (0x1FFC, 13), (0x3FFC, 14), (0x22, 6),
    (0x7FFD, 15), (0x3, 5), (0x23, 6), (0x4, 5),
    (0x24, 6), (0x5, 5), (0x25, 6), (0x26, 6),
    (0x27, 6), (0x6, 5), (0x74, 7), (0x75, 7),
    (0x28, 6), (0x29, 6), (0x2A, 6), (0x7, 5),
    (0x2B, 6), (0x76, 7), (0x2C, 6), (0x8, 5),
    (0x9, 5), (0x2D, 6), (0x77, 7), (0x78, 7),
    (0x79, 7), (0x7A, 7), (0x7B, 7), (0x7FFE, 15),
    (0x7FC, 11), (0x3FFD, 14), (0x1FFD, 13), (0xFFFFFFC, 28),
    (0xFFFE6, 20), (0x3FFFD2, 22), (0xFFFE7, 20), (0xFFFE8, 20),
    (0x3FFFD3, 22), (0x3FFFD4, 22), (0x3FFFD5, 22), (0x7FFFD9, 23),
    (0x3FFFD6, 22), (0x7FFFDA, 23), (0x7FFFDB, 23), (0x7FFFDC, 23),
    (0x7FFFDD, 23), (0x7FFFDE, 23), (0xFFFFEB, 24), (0x7FFFDF, 23),
    (0xFFFFEC, 24), (0xFFFFED, 24), (0x3FFFD7, 22), (0x7FFFE0, 23),
    (0xFFFFEE, 24), (0x7FFFE1, 23), (0x7FFFE2, 23), (0x7FFFE3, 23),
    (0x7FFFE4, 23), (0x1FFFDC, 21), (0x3FFFD8, 22), (0x7FFFE5, 23),
    (0x3FFFD9, 22), (0x7FFFE6, 23), (0x7FFFE7, 23), (0xFFFFEF, 24),
    (0x3FFFDA, 22), (0x1FFFDD, 21), (0xFFFE9, 20), (0x3FFFDB, 22),
    (0x3FFFDC, 22), (0x7FFFE8, 23), (0x7FFFE9, 23), (0x1FFFDE, 21),
    (0x7FFFEA, 23), (0x3FFFDD, 22), (0x3FFFDE, 22), (0xFFFFF0, 24),
    (0x1FFFDF, 21), (0x3FFFDF, 22), (0x7FFFEB, 23), (0x7FFFEC, 23),
    (0x1FFFE0, 21), (0x1FFFE1, 21), (0x3FFFE0, 22), (0x1FFFE2, 21),
    (0x7FFFED, 23), (0x3FFFE1, 22), (0x7FFFEE, 23), (0x7FFFEF, 23),
    (0xFFFEA, 20), (0x3FFFE2, 22), (0x3FFFE3, 22), (0x3FFFE4, 22),
    (0x7FFFF0, 23), (0x3FFFE5, 22), (0x3FFFE6, 22), (0x7FFFF1, 23),
    (0x3FFFFE0, 26), (0x3FFFFE1, 26), (0xFFFEB, 20), (0x7FFF1, 19),
    (0x3FFFE7, 22), (0x7FFFF2, 23), (0x3FFFE8, 22), (0x1FFFFEC, 25),
    (0x3FFFFE2, 26), (0x3FFFFE3, 26), (0x3FFFFE4, 26), (0x7FFFFDE, 27),
    (0x7FFFFDF, 27), (0x3FFFFE5, 26), (0xFFFFF1, 24), (0x1FFFFED, 25),
    (0x7FFF2, 19), (0x1FFFE3, 21), (0x3FFFFE6, 26), (0x7FFFFE0, 27),
    (0x7FFFFE1, 27), (0x3FFFFE7, 26), (0x7FFFFE2, 27), (0xFFFFF2, 24),
    (0x1FFFE4, 21), (0x1FFFE5, 21), (0x3FFFFE8, 26), (0x3FFFFE9, 26),
    (0xFFFFFFD, 28), (0x7FFFFE3, 27), (0x7FFFFE4, 27), (0x7FFFFE5, 27),
    (0xFFFEC, 20), (0xFFFFF3, 24), (0xFFFED, 20), (0x1FFFE6, 21),
    (0x3FFFE9, 22), (0x1FFFE7, 21), (0x1FFFE8, 21), (0x7FFFF3, 23),
    (0x3FFFEA, 22), (0x3FFFEB, 22), (0x1FFFFEE, 25), (0x1FFFFEF, 25),
    (0xFFFFF4, 24), (0xFFFFF5, 24), (0x3FFFFEA, 26), (0x7FFFF4, 23),
    (0x3FFFFEB, 26), (0x7FFFFE6, 27), (0x3FFFFEC, 26), (0x3FFFFED, 26),
    (0x7FFFFE7, 27), (0x7FFFFE8, 27), (0x7FFFFE9, 27), (0x7FFFFEA, 27),
    (0x7FFFFEB, 27), (0xFFFFFFE, 28), (0x7FFFFEC, 27), (0x7FFFFED, 27),
    (0x7FFFFEE, 27), (0x7FFFFEF, 27), (0x7FFFFF0, 27), (0x3FFFFEE, 26),
    (0x3FFFFFFF, 30),
)


class HpackError(ValueError):
    """Raised when an HPACK header block or Huffman string is malformed."""


def _build_huff_trie():
    # Node format: [child0_idx, child1_idx, sym_or_minus1]
    nodes = [[-1, -1, -1]]
    for sym, (code, nbits) in enumerate(_HUFF_TABLE):
        cur = 0
        for shift in range(nbits - 1, -1, -1):
            bit = (code >> shift) & 1
            nxt = nodes[cur][bit]
            if nxt < 0:
                nxt = len(nodes)
                nodes.append([-1, -1, -1])
                nodes[cur][bit] = nxt
            cur = nxt
        nodes[cur][2] = sym
    return nodes


_HUFF_TRIE = _build_huff_trie()


def huffman_decode(data: bytes) -> bytes:
    """Decode an RFC 7541 Appendix B Huffman-encoded byte string."""
    out = bytearray()
    cur = 0
    nbits_in_cur = 0
    all_ones = True
    trie = _HUFF_TRIE

    for byte in data:
        for shift in range(7, -1, -1):
            bit = (byte >> shift) & 1
            nxt = trie[cur][bit]
            if nxt < 0:
                raise HpackError("invalid Huffman code")
            cur = nxt
            nbits_in_cur += 1
            if bit == 0:
                all_ones = False
            sym = trie[cur][2]
            if sym >= 0:
                if sym == 256:
                    raise HpackError("EOS symbol in Huffman string")
                out.append(sym)
                cur = 0
                nbits_in_cur = 0
                all_ones = True

    if nbits_in_cur > 7:
        raise HpackError("Huffman padding longer than 7 bits")
    if nbits_in_cur > 0 and not all_ones:
        raise HpackError("non-EOS Huffman padding")
    return bytes(out)


def decode_int(data: bytes, pos: int, prefix_bits: int):
    """Decode an RFC 7541 Section 5.1 prefix integer starting at pos."""
    if pos >= len(data):
        raise HpackError("truncated integer")
    mask = (1 << prefix_bits) - 1
    val = data[pos] & mask
    pos += 1
    if val < mask:
        return val, pos
    shift = 0
    while True:
        if pos >= len(data):
            raise HpackError("truncated multi-byte integer")
        b = data[pos]
        pos += 1
        val += (b & 0x7F) << shift
        if (b & 0x80) == 0:
            break
        shift += 7
        if shift > 63:
            raise HpackError("integer overflow")
    return val, pos


def encode_int(val: int, prefix_bits: int, prefix_flags: int = 0) -> bytes:
    """Encode an RFC 7541 Section 5.1 prefix integer."""
    mask = (1 << prefix_bits) - 1
    if val < mask:
        return bytes([prefix_flags | val])
    out = bytearray([prefix_flags | mask])
    val -= mask
    while val >= 128:
        out.append((val & 0x7F) | 0x80)
        val >>= 7
    out.append(val)
    return bytes(out)


def decode_string(data: bytes, pos: int):
    """Decode an RFC 7541 Section 5.2 string literal (raw or Huffman)."""
    if pos >= len(data):
        raise HpackError("truncated string header")
    huffman = bool(data[pos] & 0x80)
    length, pos = decode_int(data, pos, 7)
    end = pos + length
    if end > len(data):
        raise HpackError("truncated string payload")
    raw = data[pos:end]
    if huffman:
        raw = huffman_decode(raw)
    return raw.decode("latin1"), end


def encode_string(text: str) -> bytes:
    """Encode a plain (non-Huffman) HPACK string literal."""
    raw = text.encode("latin1")
    return encode_int(len(raw), 7, 0x00) + raw


class HpackDecoder:
    """Stateful RFC 7541 HPACK decoder with dynamic table."""

    def __init__(self, max_table_size: int = 4096):
        self.max_table_size = max_table_size
        self.allowed_max_table_size = max_table_size
        self.dynamic_table = []
        self.dynamic_size = 0

    def _entry_size(self, name: str, value: str) -> int:
        return len(name.encode("latin1")) + len(value.encode("latin1")) + 32

    def _evict(self):
        while self.dynamic_size > self.max_table_size and self.dynamic_table:
            old_name, old_val = self.dynamic_table.pop()
            self.dynamic_size -= self._entry_size(old_name, old_val)

    def _insert(self, name: str, value: str):
        sz = self._entry_size(name, value)
        if sz > self.max_table_size:
            self.dynamic_table.clear()
            self.dynamic_size = 0
            return
        self.dynamic_table.insert(0, (name, value))
        self.dynamic_size += sz
        self._evict()

    def _lookup(self, index: int):
        if index <= 0:
            raise HpackError("invalid HPACK index 0")
        if index <= len(STATIC_TABLE):
            return STATIC_TABLE[index - 1]
        dyn_idx = index - len(STATIC_TABLE) - 1
        if dyn_idx >= len(self.dynamic_table):
            raise HpackError("HPACK index out of range: %d" % index)
        return self.dynamic_table[dyn_idx]

    def set_max_table_size(self, new_max: int):
        self.allowed_max_table_size = new_max
        if self.max_table_size > new_max:
            self.max_table_size = new_max
            self._evict()

    def decode(self, block: bytes):
        """Decode a complete HPACK header block into a list of (name, value) tuples."""
        headers = []
        pos = 0
        n = len(block)
        allow_size_update = True

        while pos < n:
            b = block[pos]
            if b & 0x80:
                # 6.1 Indexed Header Field Representation
                allow_size_update = False
                idx, pos = decode_int(block, pos, 7)
                headers.append(self._lookup(idx))
            elif (b & 0xC0) == 0x40:
                # 6.2.1 Literal Header Field with Incremental Indexing
                allow_size_update = False
                idx, pos = decode_int(block, pos, 6)
                if idx > 0:
                    name = self._lookup(idx)[0]
                else:
                    name, pos = decode_string(block, pos)
                value, pos = decode_string(block, pos)
                self._insert(name, value)
                headers.append((name, value))
            elif (b & 0xE0) == 0x20:
                # 6.3 Dynamic Table Size Update
                if not allow_size_update:
                    raise HpackError("dynamic table size update after header field")
                new_size, pos = decode_int(block, pos, 5)
                if new_size > self.allowed_max_table_size:
                    raise HpackError("dynamic table size update exceeds limit")
                self.max_table_size = new_size
                self._evict()
            else:
                # 6.2.2 Literal without Indexing (0000xxxx) or 6.2.3 Never Indexed (0001xxxx)
                allow_size_update = False
                idx, pos = decode_int(block, pos, 4)
                if idx > 0:
                    name = self._lookup(idx)[0]
                else:
                    name, pos = decode_string(block, pos)
                value, pos = decode_string(block, pos)
                headers.append((name, value))

        return headers


def encode_headers(headers) -> bytes:
    """Encode a sequence of (name, value) pairs as literal-without-indexing HPACK."""
    out = bytearray()
    for name, value in headers:
        out.append(0x00)
        out.extend(encode_string(str(name).lower()))
        out.extend(encode_string(str(value)))
    return bytes(out)
